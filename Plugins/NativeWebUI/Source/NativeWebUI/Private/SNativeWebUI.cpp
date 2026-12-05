// SPDX-License-Identifier: MIT

#include "SNativeWebUI.h"

#include "Dom/JsonValue.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "NativeWebUIBinding.h"
#include "NativeWebUIDocument.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"
#include "NativeWebUITextInput.h"

namespace
{
	int GetModifiers(const FInputEvent& Event)
	{
		return (Event.IsControlDown() ? Rml::Input::KM_CTRL : 0) | (Event.IsShiftDown() ? Rml::Input::KM_SHIFT : 0)
			| (Event.IsAltDown() ? Rml::Input::KM_ALT : 0) | (Event.IsCommandDown() ? Rml::Input::KM_META : 0)
			| (Event.AreCapsLocked() ? Rml::Input::KM_CAPSLOCK : 0);
	}

	int GetButtonIndex(const FKey& Button)
	{
		return Button == EKeys::RightMouseButton ? 1 : Button == EKeys::MiddleMouseButton ? 2 : 0;
	}

	Rml::Input::KeyIdentifier GetKey(const FKey& Key)
	{
		using namespace Rml::Input;
		static const TMap<FKey, KeyIdentifier> Keys = {
			{ EKeys::SpaceBar, KI_SPACE }, { EKeys::BackSpace, KI_BACK }, { EKeys::Tab, KI_TAB }, { EKeys::Enter, KI_RETURN },
			{ EKeys::Escape, KI_ESCAPE }, { EKeys::PageUp, KI_PRIOR }, { EKeys::PageDown, KI_NEXT }, { EKeys::End, KI_END },
			{ EKeys::Home, KI_HOME }, { EKeys::Left, KI_LEFT }, { EKeys::Up, KI_UP }, { EKeys::Right, KI_RIGHT }, { EKeys::Down, KI_DOWN },
			{ EKeys::Insert, KI_INSERT }, { EKeys::Delete, KI_DELETE },
			{ EKeys::A, KI_A }, { EKeys::C, KI_C }, { EKeys::V, KI_V }, { EKeys::X, KI_X }, { EKeys::Y, KI_Y }, { EKeys::Z, KI_Z },
		};
		const KeyIdentifier* Found = Keys.Find(Key);
		return Found ? *Found : KI_UNKNOWN;
	}
}

/** Keeps RmlUi types out of the public header. */
class SNativeWebUI::FView final : public Rml::EventListener
{
public:
	explicit FView(const TSharedRef<FNativeWebUIData>& InData)
		: Data(InData)
	{
		if (FNativeWebUIRuntime::Get())
		{
			static int32 NextId = 0;
			Name = ToRml(FString::Printf(TEXT("NativeWebUI_%d"), NextId++));
			Context = Rml::CreateContext(Name, Rml::Vector2i(1, 1), nullptr, &*TextInput);
			TextInput->SetContext(Context);
			Data->GetBinding().Attach(*Context);
			Context->AddEventListener("load", this, true);
		}
	}

	virtual ~FView() override
	{
		TextInput->Unregister();
		if (GetContext())
		{
			FNativeWebUIRuntime::Get()->GetRenderer().Release(*Context);
			Rml::RemoveContext(Name);
		}
	}

	/** RmlUi stops before the last widgets are destroyed when the engine exits. */
	Rml::Context* GetContext() const { return FNativeWebUIRuntime::IsRunning() ? Context : nullptr; }

	using FLoader = TFunction<Rml::ElementDocument*(Rml::Context&)>;

	bool Load(const FLoader& InLoader)
	{
		Loader = InLoader;
		Language = GetLanguage();
		TextRevision = FTextLocalizationManager::Get().GetTextRevision();
		Output.bHasTranslations = false;
#if WITH_EDITOR
		bIsPreview = FNativeWebUIRuntime::bIsLoadingPreview;
		SeenReload = LastReload;
#endif
		return Process([this](Rml::Context& Active) {
			Data->GetBinding().Flush(Active);
#if WITH_EDITOR
			// Stylesheets may have been edited since the last load.
			Rml::Factory::ClearStyleSheetCache();
#endif
			return SetDocument(Loader(Active));
		});
	}

	/** Shows the current language and, in the editor, the current files. */
	void ReloadIfNeeded()
	{
		bool bReload = false;
		if (TextRevision != FTextLocalizationManager::Get().GetTextRevision())
		{
			TextRevision = FTextLocalizationManager::Get().GetTextRevision();
			const FString NewLanguage = GetLanguage();
			if (Language != NewLanguage)
			{
				Language = NewLanguage;
				bReload = Output.bHasTranslations;
				if (!bReload && GetContext() && Document)
				{
					Document->RemoveProperty("word-break");
					SetLineBreaks();
					Document->DispatchEvent("languagechange", Rml::Dictionary(), false, false);
				}
			}
		}
#if WITH_EDITOR
		bReload |= SeenReload != LastReload;
		const TGuardValue<bool> Guard(FNativeWebUIRuntime::bIsLoadingPreview, bIsPreview);
#endif
		if (bReload && Loader)
		{
			Load(FLoader(Loader));
		}
	}

	Rml::Element* Find(const FString& Id) const { return GetContext() && Document ? Document->GetElementById(ToRml(Id)) : nullptr; }

	/** Presses and releases a key, for buttons that act as one. Returns true if the document used it. */
	bool PressKey(Rml::Input::KeyIdentifier Key, int Modifiers = 0)
	{
		return Process([&](Rml::Context& Active) {
			const bool bDownPassed = Active.ProcessKeyDown(Key, Modifiers);
			return !(Active.ProcessKeyUp(Key, Modifiers) && bDownPassed);
		});
	}

	/** Moves the selection, or a selected slider or list, for a gamepad or other non-keyboard navigation. */
	bool Navigate(EUINavigation Direction)
	{
		using namespace Rml::Input;
		const KeyIdentifier Key = Direction == EUINavigation::Up ? KI_UP
			: Direction == EUINavigation::Down ? KI_DOWN
			: Direction == EUINavigation::Left ? KI_LEFT
			: Direction == EUINavigation::Right ? KI_RIGHT
			: Direction == EUINavigation::Next || Direction == EUINavigation::Previous ? KI_TAB
			: KI_UNKNOWN;
		const bool bShift = Direction == EUINavigation::Previous;
		if (Key == KI_UNKNOWN || !GetContext() || !Document)
		{
			return false;
		}
		if (!IsTextField(GetContext()->GetFocusElement()))
		{
			return PressKey(Key, bShift ? KM_SHIFT : 0);
		}
		// A text field keeps the arrow keys for its cursor, but a gamepad should leave it, so the document moves the selection.
		return Process([&](Rml::Context&) {
			Rml::Dictionary Parameters;
			Parameters["key_identifier"] = static_cast<int>(Key);
			Parameters["shift_key"] = bShift;
			return !Document->DispatchEvent(Rml::EventId::Keydown, Parameters);
		});
	}

	static bool IsTextField(const Rml::Element* Element)
	{
		if (!Element)
		{
			return false;
		}
		const Rml::String Type = Element->GetAttribute<Rml::String>("type", "text");
		return Element->GetTagName() == "textarea" || (Element->GetTagName() == "input" && (Type == "text" || Type == "password"));
	}

	/**
	 * Sends an event from the game to the selected element, or to the document if nothing in it is selected. It travels up to the
	 * innermost script listener. Returns true if a script received it.
	 */
	bool SendGameEvent(const FString& Type)
	{
		return Process([&](Rml::Context& Active) {
			Rml::Element* Target = Active.GetFocusElement();
			if (!Target || Target->GetOwnerDocument() != Document)
			{
				Target = Document;
			}
			Rml::Dictionary Parameters;
			Parameters[FNativeWebUIRuntime::GameEventParameter] = true;
			// Event names are lower case, as React's handler names become.
			return Target && !Target->DispatchEvent(ToRml(Type.ToLower()), Parameters, true, true);
		});
	}

	virtual void ProcessEvent(Rml::Event& Event) override
	{
		if (Event.GetId() == Rml::EventId::Load)
		{
			static_cast<FNativeWebUIDocument*>(Event.GetTargetElement())->SetData(Data);
			DeclareFormValues(*Event.GetTargetElement());
			return;
		}
		for (const Rml::Element* Element = Event.GetTargetElement(); Element; Element = Element->GetParentNode())
		{
			if (!Element->GetId().empty())
			{
				OnClicked.ExecuteIfBound(FromRml(Element->GetId()));
				return;
			}
		}
	}

	/** Runs a context call with RmlUi's reports directed to this view. Returns false if RmlUi has stopped. */
	template <typename FunctionType>
	bool Process(FunctionType&& Function)
	{
		Rml::Context* Active = GetContext();
		if (!Active)
		{
			return false;
		}
		TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
		return Function(*Active);
	}

	void MoveMouse(const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const FVector2f Position = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) * Geometry.Scale;
		Process([&](Rml::Context& Active) {
			return Active.ProcessMouseMove(FMath::FloorToInt32(Position.X), FMath::FloorToInt32(Position.Y), GetModifiers(Event));
		});
	}

	bool IsInteracting() const { return GetContext() && Context->IsMouseInteracting(); }

#if WITH_EDITOR
	static inline uint32 LastReload = 0;
#endif

	FOnNativeWebUIElementClicked OnClicked;
	FOnNativeWebUIEvent OnEvent;
	FNativeWebUIOutput Output;
	const TSharedRef<FNativeWebUITextInput> TextInput = MakeShared<FNativeWebUITextInput>(Output);
	const TSharedRef<FNativeWebUIData> Data;

private:
	static FString GetLanguage() { return FInternationalization::Get().GetCurrentLanguage()->GetName(); }

	bool SetDocument(Rml::ElementDocument* NewDocument)
	{
		if (!NewDocument)
		{
			return false;
		}
		if (Document)
		{
			Context->UnloadDocument(Document);
		}
		Document = NewDocument;
		SetLineBreaks();
		Document->AddEventListener(Rml::EventId::Click, this);
		// Runs the document's scripts. Showing it must not undo their choice of focused element.
		Document->UpdateDocument();
		const bool bHasFocus = Context->GetFocusElement() && Context->GetFocusElement()->GetOwnerDocument() == Document;
		Document->Show(Rml::ModalFlag::None, bHasFocus ? Rml::FocusFlag::Keep : Rml::FocusFlag::Auto);
		return true;
	}

	/** Chinese and Japanese have no spaces, the only places where RmlUi otherwise starts a new line. */
	void SetLineBreaks()
	{
		if (Language.StartsWith(TEXT("zh")) || Language.StartsWith(TEXT("ja")))
		{
			Document->SetProperty("word-break", "break-word");
		}
	}

	/** Form fields can only write to values that exist, so creates the missing ones from what the fields contain. */
	void DeclareFormValues(Rml::Element& Root)
	{
		Rml::ElementList Fields;
		Root.QuerySelectorAll(Fields, "[data-value]:not([data-for]), [data-checked]:not([data-for])");
		TMap<FString, TSharedPtr<FJsonValue>> Initial;
		for (Rml::Element* Field : Fields)
		{
			const bool bIsChecked = Field->HasAttribute("data-checked");
			const FString ValueName = FromRml(Field->GetAttribute<Rml::String>(bIsChecked ? "data-checked" : "data-value", ""));
			const Rml::ElementFormControl* Control = rmlui_dynamic_cast<Rml::ElementFormControl*>(Field);
			if (!Control || Data->GetValue(ValueName) || ValueName.Contains(TEXT(".")) || ValueName.Contains(TEXT("[")))
			{
				continue;
			}
			const bool bIsRadio = Field->GetAttribute<Rml::String>("type", "") == "radio";
			if (bIsChecked && !bIsRadio)
			{
				Initial.Add(ValueName, MakeShared<FJsonValueBoolean>(Field->HasAttribute("checked")));
			}
			else if (!bIsRadio || Field->HasAttribute("checked"))
			{
				Initial.Add(ValueName, MakeShared<FJsonValueString>(FromRml(Control->GetValue())));
			}
			else if (!Initial.Contains(ValueName))
			{
				Initial.Add(ValueName, MakeShared<FJsonValueString>(FString()));
			}
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Initial)
		{
			Data->SetValue(Pair.Key, Pair.Value);
		}
		Data->GetBinding().Flush(*Context);
	}

	Rml::String Name;
	Rml::Context* Context = nullptr;
	Rml::ElementDocument* Document = nullptr;
	FLoader Loader;
	FString Language;
	uint16 TextRevision = 0;
#if WITH_EDITOR
	bool bIsPreview = false;
	uint32 SeenReload = 0;
#endif
};

SNativeWebUI::SNativeWebUI() = default;
SNativeWebUI::~SNativeWebUI() = default;

void SNativeWebUI::Construct(const FArguments& InArgs)
{
	View = MakeUnique<FView>(InArgs._Data ? InArgs._Data.ToSharedRef() : MakeShared<FNativeWebUIData>());
	View->OnClicked = InArgs._OnElementClicked;
	View->OnEvent = InArgs._OnUIEvent;
	SetCanTick(true);
	ForceVolatile(true);
	SetClipping(EWidgetClipping::ClipToBounds);
	if (!InArgs._DocumentPath.IsEmpty())
	{
		LoadDocument(InArgs._DocumentPath);
	}
}

bool SNativeWebUI::LoadDocument(const FString& Path)
{
	return View->Load([Path](Rml::Context& Context) { return Context.LoadDocument(ToRml(Path)); });
}

#if WITH_EDITOR
void SNativeWebUI::ReloadDocuments()
{
	++FView::LastReload;
}
#endif

bool SNativeWebUI::LoadMarkup(const FString& Markup)
{
	return View->Load([Markup](Rml::Context& Context) { return Context.LoadDocumentFromMemory(ToRml(Markup), "inline.rml"); });
}

void SNativeWebUI::SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)
{
	View->Data->SetValue(Name, Value);
}

TSharedPtr<FJsonValue> SNativeWebUI::GetValue(const FString& Name) const
{
	return View->Data->GetValue(Name);
}

bool SNativeWebUI::SetElementText(const FString& ElementId, const FString& Text)
{
	Rml::Element* Element = View->Find(ElementId);
	if (Element)
	{
		// A text node, unlike markup, shows "{{" as it is.
		Element->SetInnerRML("");
		Element->AppendChild(Element->GetOwnerDocument()->CreateTextNode(ToRml(Text)));
	}
	return Element != nullptr;
}

bool SNativeWebUI::SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled)
{
	Rml::Element* Element = View->Find(ElementId);
	if (Element)
	{
		Element->SetClass(ToRml(ClassName), bEnabled);
	}
	return Element != nullptr;
}

bool SNativeWebUI::SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value)
{
	Rml::Element* Element = View->Find(ElementId);
	return Element && Element->SetProperty(ToRml(Property), ToRml(Value));
}

FString SNativeWebUI::GetElementMarkup(const FString& ElementId) const
{
	const Rml::Element* Element = View->Find(ElementId);
	return Element ? FromRml(Element->GetInnerRML()) : FString();
}

TOptional<FBox2f> SNativeWebUI::GetElementBounds(const FString& ElementId) const
{
	Rml::Element* Element = View->Find(ElementId);
	if (!Element)
	{
		return {};
	}
	const Rml::Vector2f Position = Element->GetAbsoluteOffset(Rml::BoxArea::Border);
	const Rml::Vector2f Size = Element->GetBox().GetSize(Rml::BoxArea::Border);
	return FBox2f(FVector2f(Position.x, Position.y), FVector2f(Position.x + Size.x, Position.y + Size.y));
}

bool SNativeWebUI::LoadFont(const FString& Path, const FString& Family, bool bBold, bool bItalic)
{
	FNativeWebUIRuntime* Runtime = FNativeWebUIRuntime::Get();
	return Runtime && Runtime->LoadFont(Path, Family, bBold, bItalic);
}

void SNativeWebUI::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	// A handler may remove this widget.
	const TSharedRef<SWidget> KeepAlive = AsShared();
	const TArray<TPair<FString, TSharedPtr<FJsonValue>>> Events = MoveTemp(View->Data->GetBinding().PendingEvents);
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Event : Events)
	{
		if (Event.Value)
		{
			View->Data->SetValue(Event.Key, Event.Value);
		}
		View->OnEvent.ExecuteIfBound(Event.Key);
	}

	View->ReloadIfNeeded();

	const FVector2f Size = FVector2f(Geometry.GetLocalSize()) * Geometry.Scale;
	View->Process([&](Rml::Context& Context) {
		Context.SetDimensions(Rml::Vector2i(FMath::Max(1, FMath::RoundToInt32(Size.X)), FMath::Max(1, FMath::RoundToInt32(Size.Y))));
		Context.SetDensityIndependentPixelRatio(Geometry.Scale);
		View->Data->GetBinding().Flush(Context);
		return Context.Update();
	});
	View->TextInput->Update(SharedThis(this), Geometry);
}

int32 SNativeWebUI::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	Rml::Context* Context = View->GetContext();
	if (!Context)
	{
		return LayerId;
	}
	const ESlateDrawEffect Effects = ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
	return FNativeWebUIRuntime::Get()->GetRenderer().Paint(
		*Context, Geometry, OutElements, LayerId, WidgetStyle.GetColorAndOpacityTint(), Effects);
}

FVector2D SNativeWebUI::ComputeDesiredSize(float) const
{
	// Documents fill the space given by their parent, like a page fills its window.
	return FVector2D::ZeroVector;
}

FReply SNativeWebUI::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	View->MoveMouse(Geometry, Event);
	return View->IsInteracting() ? FReply::Handled() : FReply::Unhandled();
}

void SNativeWebUI::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);
	View->Process([](Rml::Context& Context) { return Context.ProcessMouseLeave(); });
}

FReply SNativeWebUI::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	View->MoveMouse(Geometry, Event);
	if (!View->IsInteracting())
	{
		return FReply::Unhandled();
	}
	View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseButtonDown(GetButtonIndex(Event.GetEffectingButton()), GetModifiers(Event));
	});
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SNativeWebUI::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Slate replaces the second press with this event; RmlUi detects double clicks itself.
	return OnMouseButtonDown(Geometry, Event);
}

FReply SNativeWebUI::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const bool bHandled = HasMouseCapture() || View->IsInteracting();
	View->MoveMouse(Geometry, Event);
	View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseButtonUp(GetButtonIndex(Event.GetEffectingButton()), GetModifiers(Event));
	});
	return bHandled ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply SNativeWebUI::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// RmlUi scrolls down for positive values and returns false when an element consumed the event.
	const bool bConsumed = View->IsInteracting() && !View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseWheel(-Event.GetWheelDelta(), GetModifiers(Event));
	});
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
}

FReply SNativeWebUI::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// Slate's navigation config decides which keys and buttons accept and go back, as it does for every widget.
	const EUINavigationAction Action = FSlateApplication::Get().GetNavigationActionFromKey(Event);
	// As with Unreal's buttons, holding a key does not accept or go back again. The key that opened a menu would otherwise close it
	// as soon as it repeats.
	if (Event.IsRepeat() && (Action == EUINavigationAction::Accept || Action == EUINavigationAction::Back))
	{
		return FReply::Unhandled();
	}
	if (Action == EUINavigationAction::Back && View->SendGameEvent(TEXT("cancel")))
	{
		return FReply::Handled();
	}
	using namespace Rml::Input;
	const KeyIdentifier Key = GetKey(Event.GetKey());
	if (Key != KI_UNKNOWN)
	{
		const bool bPassed = View->Process([&](Rml::Context& Context) { return Context.ProcessKeyDown(Key, GetModifiers(Event)); });
		return View->GetContext() && !bPassed ? FReply::Handled() : FReply::Unhandled();
	}
	// Buttons that are not keys, such as the gamepad's accept button, act as Enter does.
	return Action == EUINavigationAction::Accept && View->PressKey(KI_RETURN) ? FReply::Handled() : FReply::Unhandled();
}

FNavigationReply SNativeWebUI::OnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event)
{
	// The document has already had the arrow keys and Tab as keys. Otherwise, it moves the selection itself if it can, and the
	// widget's navigation rules decide what happens at its edges.
	if (Event.GetNavigationGenesis() != ENavigationGenesis::Keyboard && View->Navigate(Event.GetNavigationType()))
	{
		return FNavigationReply::Stop();
	}
	return SLeafWidget::OnNavigation(Geometry, Event);
}

bool SNativeWebUI::SendEvent(const FString& Name)
{
	return View->SendGameEvent(Name);
}

FReply SNativeWebUI::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const Rml::Input::KeyIdentifier Key = GetKey(Event.GetKey());
	const bool bConsumed = View->GetContext() && Key != Rml::Input::KI_UNKNOWN
		&& !View->Process([&](Rml::Context& Context) { return Context.ProcessKeyUp(Key, GetModifiers(Event)); });
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
}

FReply SNativeWebUI::OnKeyChar(const FGeometry& Geometry, const FCharacterEvent& Event)
{
	const TCHAR Character = Event.GetCharacter() == TEXT('\r') ? TEXT('\n') : Event.GetCharacter();
	if (!View->GetContext() || (Character < 32 && Character != TEXT('\n')) || Character == 127)
	{
		return FReply::Unhandled();
	}
	const bool bConsumed = !View->Process([&](Rml::Context& Context) {
		return Context.ProcessTextInput(static_cast<Rml::Character>(Character));
	});
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
}

void SNativeWebUI::OnFocusLost(const FFocusEvent& Event)
{
	SLeafWidget::OnFocusLost(Event);
	View->TextInput->Stop();
}

FCursorReply SNativeWebUI::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	if (View->Output.Cursor == TEXT("pointer"))
	{
		return FCursorReply::Cursor(EMouseCursor::Hand);
	}
	if (View->Output.Cursor == TEXT("text"))
	{
		return FCursorReply::Cursor(EMouseCursor::TextEditBeam);
	}
	return FCursorReply::Unhandled();
}
