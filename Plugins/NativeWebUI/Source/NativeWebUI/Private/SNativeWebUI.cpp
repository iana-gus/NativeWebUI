// SPDX-License-Identifier: MIT

#include "SNativeWebUI.h"

#include "InputCoreTypes.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"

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
			// Gamepads drive RmlUi's spatial navigation through the equivalent keys.
			{ EKeys::Gamepad_DPad_Left, KI_LEFT }, { EKeys::Gamepad_DPad_Up, KI_UP }, { EKeys::Gamepad_DPad_Right, KI_RIGHT },
			{ EKeys::Gamepad_DPad_Down, KI_DOWN }, { EKeys::Gamepad_LeftStick_Left, KI_LEFT }, { EKeys::Gamepad_LeftStick_Up, KI_UP },
			{ EKeys::Gamepad_LeftStick_Right, KI_RIGHT }, { EKeys::Gamepad_LeftStick_Down, KI_DOWN },
			{ EKeys::Gamepad_FaceButton_Bottom, KI_RETURN },
		};
		const KeyIdentifier* Found = Keys.Find(Key);
		return Found ? *Found : KI_UNKNOWN;
	}
}

/** Keeps RmlUi types out of the public header. */
class SNativeWebUI::FView final : public Rml::EventListener
{
public:
	FView()
	{
		if (FNativeWebUIRuntime::Get())
		{
			static int32 NextId = 0;
			Name = ToRml(FString::Printf(TEXT("NativeWebUI_%d"), NextId++));
			Context = Rml::CreateContext(Name, Rml::Vector2i(1, 1));
		}
	}

	virtual ~FView() override
	{
		if (GetContext())
		{
			Rml::RemoveContext(Name);
		}
	}

	/** RmlUi stops before the last widgets are destroyed when the engine exits. */
	Rml::Context* GetContext() const { return FNativeWebUIRuntime::IsRunning() ? Context : nullptr; }

	/** Returns the context to load a document into. In the editor, also makes RmlUi re-read stylesheets edited since the last load. */
	Rml::Context* BeginLoad() const
	{
		Rml::Context* Active = GetContext();
#if WITH_EDITOR
		if (Active)
		{
			Rml::Factory::ClearStyleSheetCache();
		}
#endif
		return Active;
	}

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
		Document->AddEventListener(Rml::EventId::Click, this);
		Document->Show();
		return true;
	}

	Rml::Element* Find(const FString& Id) const { return GetContext() && Document ? Document->GetElementById(ToRml(Id)) : nullptr; }

	virtual void ProcessEvent(Rml::Event& Event) override
	{
		for (const Rml::Element* Element = Event.GetTargetElement(); Element; Element = Element->GetParentNode())
		{
			if (!Element->GetId().empty())
			{
				OnClicked.ExecuteIfBound(FromRml(Element->GetId()));
				return;
			}
		}
	}

	/** Runs a context call with cursor changes directed to this view. Returns false if RmlUi has stopped. */
	template <typename FunctionType>
	bool Process(FunctionType&& Function)
	{
		Rml::Context* Active = GetContext();
		if (!Active)
		{
			return false;
		}
		TGuardValue<FString*> Guard(FNativeWebUIRuntime::Get()->CursorTarget, &Cursor);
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

	FOnNativeWebUIElementClicked OnClicked;
	FString Cursor;

private:
	Rml::String Name;
	Rml::Context* Context = nullptr;
	Rml::ElementDocument* Document = nullptr;
};

SNativeWebUI::SNativeWebUI() = default;
SNativeWebUI::~SNativeWebUI() = default;

void SNativeWebUI::Construct(const FArguments& InArgs)
{
	View = MakeUnique<FView>();
	View->OnClicked = InArgs._OnElementClicked;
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
	Rml::Context* Context = View->BeginLoad();
	return Context && View->SetDocument(Context->LoadDocument(ToRml(Path)));
}

bool SNativeWebUI::LoadMarkup(const FString& Markup)
{
	Rml::Context* Context = View->BeginLoad();
	return Context && View->SetDocument(Context->LoadDocumentFromMemory(ToRml(Markup), "inline.rml"));
}

bool SNativeWebUI::SetElementText(const FString& ElementId, const FString& Text)
{
	Rml::Element* Element = View->Find(ElementId);
	if (Element)
	{
		Element->SetInnerRML(Rml::StringUtilities::EncodeRml(ToRml(Text)));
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
	const FVector2f Size = FVector2f(Geometry.GetLocalSize()) * Geometry.Scale;
	View->Process([&](Rml::Context& Context) {
		Context.SetDimensions(Rml::Vector2i(FMath::Max(1, FMath::RoundToInt32(Size.X)), FMath::Max(1, FMath::RoundToInt32(Size.Y))));
		Context.SetDensityIndependentPixelRatio(Geometry.Scale);
		return Context.Update();
	});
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
	const Rml::Input::KeyIdentifier Key = GetKey(Event.GetKey());
	const bool bConsumed = View->GetContext() && Key != Rml::Input::KI_UNKNOWN
		&& !View->Process([&](Rml::Context& Context) { return Context.ProcessKeyDown(Key, GetModifiers(Event)); });
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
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

FCursorReply SNativeWebUI::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	if (View->Cursor == TEXT("pointer"))
	{
		return FCursorReply::Cursor(EMouseCursor::Hand);
	}
	if (View->Cursor == TEXT("text"))
	{
		return FCursorReply::Cursor(EMouseCursor::TextEditBeam);
	}
	return FCursorReply::Unhandled();
}
