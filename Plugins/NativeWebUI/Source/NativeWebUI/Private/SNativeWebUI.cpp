// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "SNativeWebUI.h"

#include "Dom/JsonValue.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "NativeWebUIBinding.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateUser.h"
#include "NativeWebUIDocument.h"
#include "NativeWebUIFonts.h"
#include "NativeWebUIInputConfig.h"
#include "NativeWebUIInputSubsystem.h"
#include "NativeWebUIInspector.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"
#include "NativeWebUITextInput.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace
{
	/** Changes when a font is loaded, so that every document lays out its text again. */
	uint32 GFontRevision = 0;

	/** Notes what moves the selection while an input event is handled. */
	using FInputCause = TGuardValue<TOptional<ENativeWebUIFocusCause>>;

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
#if WITH_NATIVEWEBUI_INSPECTOR
	, public FNativeWebUIInspectable
#endif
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
			// Every change of the selection sends one or both, to the elements that it enters or leaves.
			Context->AddEventListener("focus", this, true);
			Context->AddEventListener("blur", this, true);
		}
#if WITH_NATIVEWEBUI_INSPECTOR
		FNativeWebUIInspector::Register(*this);
#endif
	}

	virtual ~FView() override
	{
#if WITH_NATIVEWEBUI_INSPECTOR
		FNativeWebUIInspector::Unregister(*this);
#endif
		TextInput->Unregister();
		if (GetContext())
		{
			FNativeWebUIRuntime::Get()->GetRenderer().Release(*Context);
			Rml::RemoveContext(Name);
		}
	}

	/** RmlUi stops before the last widgets are destroyed when the engine exits. */
	Rml::Context* GetContext() const { return FNativeWebUIRuntime::IsRunning() ? Context : nullptr; }

#if WITH_NATIVEWEBUI_INSPECTOR
	virtual Rml::Context* GetInspectedContext() const override { return GetContext(); }
	virtual Rml::ElementDocument* GetInspectedDocument() const override { return GetContext() ? Document : nullptr; }
	virtual FNativeWebUIData& GetInspectedData() const override { return *Data; }
	virtual FNativeWebUILog& GetInspectedLog() override { return Output.Log; }
	virtual void MarkInspectedChanged() override { Output.bChanged = true; }
#endif

	using FLoader = TFunction<Rml::ElementDocument*(Rml::Context&)>;

	bool Load(const FLoader& InLoader)
	{
		Loader = InLoader;
		Language = GetLanguage();
		TextRevision = FTextLocalizationManager::Get().GetTextRevision();
		Output.bHasTranslations = false;
		// Reports are about the document shown. The new one's selection is reported, even if an element of the same name had it.
		const FInputCause Cause(InputCause, ENativeWebUIFocusCause::Load);
		PendingFocus.Reset();
		ReportedFocus.Reset();
		ReportedHover.Reset();
		LastReported.Reset();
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
					Output.bChanged = true;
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

	/** Finds an element that is about to be changed. */
	Rml::Element* FindToChange(const FString& Id)
	{
		Output.bChanged = true;
		return Find(Id);
	}

	/** Lays out the document at a size and runs its animations, scripts and timers. Notes whether that may change the picture. */
	void Update(const Rml::Vector2i& Size, float Scale)
	{
		Rml::Context* Active = GetContext();
		if (!Active)
		{
			return;
		}
		const TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
		const uint32 BindingRevision = Data->GetBinding().GetRevision();
		// Animations, transitions, the blinking caret and smooth scrolling ask RmlUi for an update at a time, which may be now.
		const double Now = FPlatformTime::Seconds();
		if (Active->GetDimensions() != Size || Active->GetDensityIndependentPixelRatio() != Scale || BindingRevision != SeenBindingRevision
			|| GFontRevision != SeenFontRevision || Now >= NextUpdateTime)
		{
			Output.bChanged = true;
		}
		SeenBindingRevision = BindingRevision;
		SeenFontRevision = GFontRevision;
		Active->SetDimensions(Size);
		Active->SetDensityIndependentPixelRatio(Scale);
		Data->GetBinding().Flush(*Active);
		{
			// Styles, layout, and the document's scripts and timers.
			TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Update");
			Active->Update();
		}
		// Scrolls the element focused while loading into view, as showing the document would have, unless the selection has moved.
		if (FocusToScroll && Size.x > 1 && Size.y > 1)
		{
			Rml::Element* Focused = FocusToScroll->get();
			FocusToScroll.Reset();
			if (Focused && Focused == Active->GetFocusElement())
			{
				Focused->ScrollIntoView(false);
				Output.bChanged = true;
			}
		}
		NextUpdateTime = Now + Active->GetNextUpdateDelay();
		// Scripts' timers and values may have moved the selection.
		CheckFocus();
	}

	/**
	 * True if the picture must be recorded again. A change also records the next frame, since something a script changes during an
	 * update is laid out by the next update.
	 */
	bool TakeChanged()
	{
		const bool bChanged = Output.bChanged || bChangedLastFrame;
		bChangedLastFrame = Output.bChanged;
		Output.bChanged = false;
		return bChanged;
	}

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
		if (Event.GetId() == Rml::EventId::Focus || Event.GetId() == Rml::EventId::Blur)
		{
			// The selection is only read once the change is complete, after the call into RmlUi that made it.
			FocusChange = GetFocusCause(Event.GetTargetElement());
			return;
		}
		if (Event.GetId() == Rml::EventId::Keydown)
		{
			Adjust(Event);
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
	bool Process(FunctionType&& Function, bool bMayChange = true)
	{
		Rml::Context* Active = GetContext();
		if (!Active)
		{
			return false;
		}
		TGuardValue<FNativeWebUIOutput*> Guard(FNativeWebUIRuntime::Get()->Output, &Output);
		// Input and loading may change anything.
		Output.bChanged |= bMayChange;
		const bool bResult = Function(*Active);
		CheckFocus();
		return bResult;
	}

	/**
	 * Notes the element that the mouse is on, if the mouse really moved. Slate also sends moves while the mouse rests, as when the
	 * content under it changes, which do not count.
	 */
	void CheckHover(const FPointerEvent& Event)
	{
		const FVector2f Position(Event.GetScreenSpacePosition());
		const bool bMoved = LastMousePosition ? Position != *LastMousePosition : Position != FVector2f(Event.GetLastScreenSpacePosition());
		LastMousePosition = Position;
		if (!bMoved || !GetContext())
		{
			return;
		}
		// Moving within the element, such as onto its text, is not a new element.
		Rml::Element* Hovered = FindReported(Context->GetHoverElement());
		if (Hovered != Get(ReportedHover))
		{
			Set(ReportedHover, Hovered);
			Report(Hovered, ENativeWebUIFocusCause::Mouse);
		}
	}

	/** Forgets where the mouse was, so that moving onto the same element again counts. */
	void ForgetMouse()
	{
		ReportedHover.Reset();
		LastMousePosition.Reset();
	}

	void MoveMouse(const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const FVector2f Position = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) * Geometry.Scale;
		Process([&](Rml::Context& Active) {
			const Rml::Element* Hovered = Active.GetHoverElement();
			const bool bResult = Active.ProcessMouseMove(FMath::FloorToInt32(Position.X), FMath::FloorToInt32(Position.Y), GetModifiers(Event));
			// Moving over the same element changes nothing, unless something is being dragged. Events that scripts receive mark changes too.
			Output.bChanged |= Active.GetHoverElement() != Hovered || Event.GetPressedButtons().Num() > 0;
			return bResult;
		}, false);
	}

	/** Ends hover, as when the mouse leaves the widget. */
	void LeaveMouse()
	{
		ForgetMouse();
		Process([&](Rml::Context& Active) {
			const Rml::Element* Hovered = Active.GetHoverElement();
			const bool bResult = Active.ProcessMouseLeave();
			Output.bChanged |= Active.GetHoverElement() != Hovered;
			return bResult;
		}, false);
	}

	bool IsInteracting() const { return GetContext() && Context->IsMouseInteracting(); }

	bool HasHover() const { return GetContext() && Context->GetHoverElement(); }

	/**
	 * True if the user's cursor is hidden. While the player uses a gamepad, CommonUI hides it and moves it to the middle of the focused
	 * widget, which for a document is no element the player chose. Users without a cursor, such as a widget interaction component's,
	 * point without one.
	 */
	static bool IsCursorHidden(int32 UserIndex)
	{
		const TSharedPtr<FSlateUser> User = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUser(UserIndex) : nullptr;
		return User && !User->IsVirtualUser() && !User->IsCursorVisible();
	}

	/** The user whose pointer last moved over the widget. */
	int32 MouseUser = 0;

	/** Where a pointer event is in the document's pixels. */
	static Rml::Vector2f ToDocument(const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const FVector2f Position = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) * Geometry.Scale;
		return Rml::Vector2f(FMath::FloorToFloat(Position.X), FMath::FloorToFloat(Position.Y));
	}

	/** The finger the document follows, which is the first one to touch it. RmlUi treats each finger as the left mouse button. */
	TOptional<uint32> Touch;

#if WITH_EDITOR
	static inline uint32 LastReload = 0;
#endif

	/** True while the selected element is a text field, where most keys type. */
	bool IsTyping() { return GetContext() && IsTextField(GetContext()->GetFocusElement()); }

	/** The local player's input subsystem while the widget has a player's focus, or null, as in editor tools. */
	UNativeWebUIInputSubsystem* GetInputSubsystem() const { return InputSubsystem.Get(); }

	/** The asset that decides the keys now: the player's, which is this widget's own asset if it has one, or else its own. */
	const UNativeWebUIInputConfig* GetInputConfig() const
	{
		const UNativeWebUIInputSubsystem* Subsystem = GetInputSubsystem();
		return Subsystem ? Subsystem->GetConfig() : InputConfig.Get();
	}

	/**
	 * Gives the widget's own asset to the player's input subsystem while the widget has the player's focus. With no player, as in
	 * editor tools, makes the asset's keys Slate's navigation config for that user directly.
	 */
	void InstallNavigationConfig(int32 UserIndex)
	{
		if (InstalledUser.IsSet())
		{
			return;
		}
		InstalledUser = UserIndex;
		InputSubsystem = UNativeWebUIInputSubsystem::Find(UserIndex);
		if (UNativeWebUIInputSubsystem* Subsystem = GetInputSubsystem())
		{
			Subsystem->SetWidgetConfig(InputConfig.Get());
			return;
		}
		const TSharedPtr<FSlateUser> User = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUser(UserIndex) : nullptr;
		if (NavigationConfig && User)
		{
			PreviousUserConfig = User->GetUserNavigationConfig();
			User->SetUserNavigationConfig(NavigationConfig);
		}
	}

	void UninstallNavigationConfig()
	{
		if (!InstalledUser.IsSet())
		{
			return;
		}
		if (UNativeWebUIInputSubsystem* Subsystem = GetInputSubsystem())
		{
			if (Subsystem->GetConfig() == InputConfig.Get())
			{
				Subsystem->SetWidgetConfig(nullptr);
			}
		}
		else
		{
			const TSharedPtr<FSlateUser> User = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUser(*InstalledUser) : nullptr;
			if (User && NavigationConfig && User->GetUserNavigationConfig() == NavigationConfig)
			{
				User->SetUserNavigationConfig(PreviousUserConfig);
			}
		}
		InstalledUser.Reset();
		InputSubsystem.Reset();
		PreviousUserConfig.Reset();
	}

	/** The navigation config that decides which keys accept and go back for this key event. */
	TSharedRef<FNavigationConfig> GetNavigationConfig(const FInputEvent& Event) const
	{
		const TSharedPtr<FSlateUser> User = FSlateApplication::Get().GetUser(Event.GetUserIndex());
		if (TSharedPtr<FNavigationConfig> Config = User ? User->GetUserNavigationConfig() : nullptr)
		{
			return Config.ToSharedRef();
		}
		return NavigationConfig ? NavigationConfig.ToSharedRef() : FSlateApplication::Get().GetNavigationConfig();
	}

	FOnNativeWebUIElementClicked OnClicked;
	FOnNativeWebUIElementFocused OnFocused;
	FOnNativeWebUIElementAdjusted OnAdjusted;
	FOnNativeWebUIEvent OnEvent;
	/** What moves the selection while an input event is handled, or loading. Otherwise, scripts and the document itself move it. */
	TOptional<ENativeWebUIFocusCause> InputCause;
	/** Elements that the selection or the mouse reached, by id, for OnFocused at the next tick. */
	TArray<TPair<FString, ENativeWebUIFocusCause>> PendingFocus;
	TWeakObjectPtr<const UNativeWebUIInputConfig> InputConfig;
	/** Made from InputConfig. */
	TSharedPtr<FNavigationConfig> NavigationConfig;
	TOptional<int32> InstalledUser;
	TSharedPtr<FNavigationConfig> PreviousUserConfig;
	TWeakObjectPtr<UNativeWebUIInputSubsystem> InputSubsystem;
	/** The last keyboard key was one the document navigates with itself, so Slate's navigation from it is not repeated. */
	bool bKeyWasDocumentNavigation = true;
	FNativeWebUIOutput Output;
	const TSharedRef<FNativeWebUITextInput> TextInput = MakeShared<FNativeWebUITextInput>(Output);
	const TSharedRef<FNativeWebUIData> Data;

private:
	static FString GetLanguage() { return FInternationalization::Get().GetCurrentLanguage()->GetName(); }

	using FElementPointer = TOptional<Rml::ObserverPtr<Rml::Element>>;
	static Rml::Element* Get(const FElementPointer& Pointer) { return Pointer ? Pointer->get() : nullptr; }
	static void Set(FElementPointer& Pointer, Rml::Element* Element)
	{
		if (Element)
		{
			Pointer.Emplace(Element->GetObserverPtr());
		}
		else
		{
			Pointer.Reset();
		}
	}

	/**
	 * The element that reports the selection or the mouse being on this one: the nearest element at or above it that the selection
	 * can reach, as RmlUi's navigation decides, or that one's nearest ancestor with an id. Null if there is none.
	 */
	static Rml::Element* FindReported(Rml::Element* Element) { return FindIdentified(FindSelectable(Element)); }

	/** The nearest element at or above this one that the selection can reach, as RmlUi's navigation decides. */
	static Rml::Element* FindSelectable(Rml::Element* Element)
	{
		while (Element && (Element->GetComputedValues().tab_index() != Rml::Style::TabIndex::Auto
			|| Element->GetComputedValues().focus() == Rml::Style::Focus::None))
		{
			Element = Element->GetParentNode();
		}
		return Element;
	}

	/** The nearest element at or above this one that has an id. */
	static Rml::Element* FindIdentified(Rml::Element* Element)
	{
		while (Element && Element->GetId().empty())
		{
			Element = Element->GetParentNode();
		}
		return Element;
	}

	/**
	 * Left and right on a selected element styled nav-adjust: horizontal are the game's. They report the element, and the document does
	 * not navigate with them, as it does only after every listener has had the key. Text fields keep them for their cursor, and sliders
	 * take them before the document's listeners do. A key that the gamepad sends to leave a text field has the document as its target.
	 */
	void Adjust(Rml::Event& Event)
	{
		using namespace Rml::Input;
		const int Key = Event.GetParameter<int>("key_identifier", KI_UNKNOWN);
		Rml::Element* Selected = Key == KI_LEFT || Key == KI_RIGHT ? FindSelectable(Event.GetTargetElement()) : nullptr;
		const Rml::Property* Property = Selected && !IsTextField(Selected) ? Selected->GetProperty(FNativeWebUIRuntime::Get()->NavAdjustProperty) : nullptr;
		if (!Property || Property->Get<int>() != FNativeWebUIRuntime::NavAdjustHorizontal)
		{
			return;
		}
		Event.StopPropagation();
		if (const Rml::Element* Reported = FindIdentified(Selected))
		{
			OnAdjusted.ExecuteIfBound(FromRml(Reported->GetId()), Key == KI_LEFT ? ENativeWebUIAdjustDirection::Left : ENativeWebUIAdjustDirection::Right);
		}
	}

	/** What moved the selection: loading, else a running script, else the input being handled, else the document itself. */
	ENativeWebUIFocusCause GetFocusCause(Rml::Element* Target) const
	{
		if (InputCause == ENativeWebUIFocusCause::Load)
		{
			return ENativeWebUIFocusCause::Load;
		}
		// Every document is one, as the runtime makes them.
		const FNativeWebUIDocument* Owner = Target ? static_cast<const FNativeWebUIDocument*>(Target->GetOwnerDocument()) : nullptr;
		return Owner && Owner->IsScriptRunning() ? ENativeWebUIFocusCause::Script : InputCause.Get(ENativeWebUIFocusCause::Script);
	}

	/** Queues a report for OnFocused. */
	void Report(Rml::Element* Element, ENativeWebUIFocusCause Cause)
	{
		if (Element)
		{
			Set(LastReported, Element);
			PendingFocus.Emplace(FromRml(Element->GetId()), Cause);
		}
	}

	/** Reports the selection if it moved to another element since the last check. */
	void CheckFocus()
	{
		if (!FocusChange || !GetContext())
		{
			return;
		}
		const ENativeWebUIFocusCause Cause = *FocusChange;
		FocusChange.Reset();
		Rml::Element* Focused = FindReported(Context->GetFocusElement());
		if (Focused == Get(ReportedFocus))
		{
			return;
		}
		Set(ReportedFocus, Focused);
		// A click selects the element under the mouse, which was reported when the mouse reached it.
		if (Cause != ENativeWebUIFocusCause::Mouse || Focused != Get(LastReported))
		{
			Report(Focused, Cause);
		}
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
		SetLineBreaks();
		Document->AddEventListener(Rml::EventId::Click, this);
		// For nav-adjust. Scripts' listeners on the elements have the keys first.
		Document->AddEventListener(Rml::EventId::Keydown, this);
		// Runs the document's scripts. Showing it must not undo their choice of focused element.
		Document->UpdateDocument();
		const bool bHasFocus = Context->GetFocusElement() && Context->GetFocusElement()->GetOwnerDocument() == Document;
		// The focused element is scrolled into view by the first update at the widget's size. A document often loads before the
		// widget has a size, and a list laid out that small would open scrolled down.
		Document->Show(Rml::ModalFlag::None, bHasFocus ? Rml::FocusFlag::Keep : Rml::FocusFlag::Auto, Rml::ScrollFlag::None);
		FocusToScroll.Reset();
		Rml::Element* Focused = Context->GetFocusElement();
		if (Focused && Focused != Document && Focused->GetOwnerDocument() == Document)
		{
			FocusToScroll.Emplace(Focused->GetObserverPtr());
		}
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
	/** The element focused while the document loaded, until it is scrolled into view. Optional, as RmlUi exports no empty pointer. */
	TOptional<Rml::ObserverPtr<Rml::Element>> FocusToScroll;
	/** The selection changed since it was last checked, for this reason. */
	TOptional<ENativeWebUIFocusCause> FocusChange;
	/** The elements, from FindReported, that the selection and the mouse were last on, and the last one reported for either. */
	FElementPointer ReportedFocus;
	FElementPointer ReportedHover;
	FElementPointer LastReported;
	/** Where the pointer was at the widget's last mouse move, in screen space. */
	TOptional<FVector2f> LastMousePosition;
	FLoader Loader;
	FString Language;
	uint16 TextRevision = 0;
	uint32 SeenBindingRevision = 0;
	uint32 SeenFontRevision = 0;
	double NextUpdateTime = 0.0;
	bool bChangedLastFrame = true;
#if WITH_EDITOR
	bool bIsPreview = false;
	uint32 SeenReload = 0;
#endif
};

SNativeWebUI::SNativeWebUI() = default;
SNativeWebUI::~SNativeWebUI()
{
	if (View)
	{
		View->UninstallNavigationConfig();
	}
}

void SNativeWebUI::Construct(const FArguments& InArgs)
{
	View = MakeUnique<FView>(InArgs._Data ? InArgs._Data.ToSharedRef() : MakeShared<FNativeWebUIData>());
	View->OnClicked = InArgs._OnElementClicked;
	View->OnFocused = InArgs._OnElementFocused;
	View->OnAdjusted = InArgs._OnElementAdjusted;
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
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.LoadDocument");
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
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.LoadDocument");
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

bool SNativeWebUI::SetElementText(const FString& ElementId, const FText& Text)
{
	Rml::Element* Element = View->FindToChange(ElementId);
	if (Element)
	{
		// A text node, unlike markup, shows "{{" as it is.
		Element->SetInnerRML("");
		Element->AppendChild(Element->GetOwnerDocument()->CreateTextNode(ToRml(Text.ToString())));
	}
	return Element != nullptr;
}

bool SNativeWebUI::SetElementClass(const FString& ElementId, const FString& ClassName, bool bEnabled)
{
	Rml::Element* Element = View->FindToChange(ElementId);
	if (Element)
	{
		Element->SetClass(ToRml(ClassName), bEnabled);
	}
	return Element != nullptr;
}

bool SNativeWebUI::SetElementStyle(const FString& ElementId, const FString& Property, const FString& Value)
{
	Rml::Element* Element = View->FindToChange(ElementId);
	return Element && Element->SetProperty(ToRml(Property), ToRml(Value));
}

bool SNativeWebUI::SetElementMaterialParameter(const FString& ElementId, const FString& Parameter, float Value)
{
	Rml::Element* Element = View->FindToChange(ElementId);
	if (Element)
	{
		// Lower case, as attributes in markup are, so that this replaces one.
		Element->SetAttribute(ToRml(TEXT("material-") + Parameter.ToLower()), ToRml(FString::SanitizeFloat(Value)));
	}
	return Element != nullptr;
}

bool SNativeWebUI::SetElementMaterialColor(const FString& ElementId, const FString& Parameter, const FLinearColor& Value)
{
	Rml::Element* Element = View->FindToChange(ElementId);
	if (Element)
	{
		Element->SetAttribute(ToRml(TEXT("material-") + Parameter.ToLower()),
			ToRml(FString::Printf(TEXT("%g %g %g %g"), Value.R, Value.G, Value.B, Value.A)));
	}
	return Element != nullptr;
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

bool NativeWebUI::LoadFont(const FString& Path, const FString& Family, bool bBold, bool bItalic)
{
	FNativeWebUIRuntime* Runtime = FNativeWebUIRuntime::Get();
	++GFontRevision;
	return Runtime && Runtime->LoadFont(Path, Family, bBold, bItalic);
}

void SNativeWebUI::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Tick");
	// A handler may remove this widget.
	const TSharedRef<SWidget> KeepAlive = AsShared();
	// Waiting until now reports the selection that a document makes as it loads, also to handlers bound after the widget was made.
	const TArray<TPair<FString, ENativeWebUIFocusCause>> Focused = MoveTemp(View->PendingFocus);
	for (const TPair<FString, ENativeWebUIFocusCause>& Focus : Focused)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.OnElementFocused");
		View->OnFocused.ExecuteIfBound(Focus.Key, Focus.Value);
	}
	const TArray<TPair<FString, TSharedPtr<FJsonValue>>> Events = MoveTemp(View->Data->GetBinding().PendingEvents);
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Event : Events)
	{
		if (Event.Value)
		{
			View->Data->SetValue(Event.Key, Event.Value);
		}
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.OnUIEvent");
		View->OnEvent.ExecuteIfBound(Event.Key);
	}

	View->ReloadIfNeeded();

	// The hover also ends when the cursor is hidden where it is, as when the game hides it.
	if (IsHovered() && !View->Touch && !HasMouseCapture() && View->HasHover() && FView::IsCursorHidden(View->MouseUser))
	{
		View->LeaveMouse();
	}

	const FVector2f Size = FVector2f(Geometry.GetLocalSize()) * Geometry.Scale;
	View->Update(Rml::Vector2i(FMath::Max(1, FMath::RoundToInt32(Size.X)), FMath::Max(1, FMath::RoundToInt32(Size.Y))), Geometry.Scale);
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
	const int32 Layer = FNativeWebUIRuntime::Get()->GetRenderer().Paint(
		*Context, Geometry, OutElements, LayerId, WidgetStyle.GetColorAndOpacityTint(), Effects, View->TakeChanged());
#if WITH_NATIVEWEBUI_INSPECTOR
	return FNativeWebUIInspector::Paint(*View, Geometry, OutElements, Layer);
#else
	return Layer;
#endif
}

FVector2D SNativeWebUI::ComputeDesiredSize(float) const
{
	// Documents fill the space given by their parent, like a page fills its window.
	return FVector2D::ZeroVector;
}

FReply SNativeWebUI::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	View->MouseUser = Event.GetUserIndex();
	// A hidden cursor hovers nothing, so the document acts as if it had left. A button pressed there still clicks where it is.
	if (!Event.IsTouchEvent() && !HasMouseCapture() && FView::IsCursorHidden(Event.GetUserIndex()))
	{
		View->LeaveMouse();
		return FReply::Unhandled();
	}
	View->MoveMouse(Geometry, Event);
	View->CheckHover(Event);
	return View->IsInteracting() ? FReply::Handled() : FReply::Unhandled();
}

void SNativeWebUI::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	View->ForgetMouse();
	View->Process([](Rml::Context& Context) { return Context.ProcessMouseLeave(); });
}

FReply SNativeWebUI::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	View->MoveMouse(Geometry, Event);
	if (!View->IsInteracting())
	{
		return FReply::Unhandled();
	}
	View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseButtonDown(GetButtonIndex(Event.GetEffectingButton()), GetModifiers(Event));
	});
	// Clicking or touching a text field shows the on-screen keyboard where the platform has one.
	if (View->IsTyping())
	{
		View->TextInput->ShowVirtualKeyboard(Event.GetUserIndex());
	}
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SNativeWebUI::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Slate replaces the second press with this event; RmlUi detects double clicks itself.
	return OnMouseButtonDown(Geometry, Event);
}

FReply SNativeWebUI::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	const bool bHandled = HasMouseCapture() || View->IsInteracting();
	View->MoveMouse(Geometry, Event);
	View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseButtonUp(GetButtonIndex(Event.GetEffectingButton()), GetModifiers(Event));
	});
	return bHandled ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply SNativeWebUI::OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (View->Touch)
	{
		// Other fingers are ignored while one touches the document.
		return FReply::Handled();
	}
	// A tap that selects an element is the mouse's, which the finger replaces.
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	View->ForgetMouse();
	// As with the mouse, a touch on nothing that the document uses goes to the game.
	View->MoveMouse(Geometry, Event);
	if (!View->IsInteracting())
	{
		View->Process([](Rml::Context& Context) { return Context.ProcessMouseLeave(); }, false);
		return FReply::Unhandled();
	}
	View->Touch = Event.GetPointerIndex();
	const Rml::Touch Touch{ Event.GetPointerIndex(), FView::ToDocument(Geometry, Event) };
	View->Process([&](Rml::Context& Context) { return Context.ProcessTouchStart(Rml::TouchList{ Touch }, GetModifiers(Event)); });
	if (View->IsTyping())
	{
		View->TextInput->ShowVirtualKeyboard(Event.GetUserIndex());
	}
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SNativeWebUI::OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (View->Touch != Event.GetPointerIndex())
	{
		return View->Touch ? FReply::Handled() : FReply::Unhandled();
	}
	// Dragging scrolls the scrollable element under the finger, or drags what has drag set, and leaves a button without clicking it.
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	const Rml::Touch Touch{ Event.GetPointerIndex(), FView::ToDocument(Geometry, Event) };
	View->Process([&](Rml::Context& Context) { return Context.ProcessTouchMove(Rml::TouchList{ Touch }, GetModifiers(Event)); });
	return FReply::Handled();
}

FReply SNativeWebUI::OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (View->Touch != Event.GetPointerIndex())
	{
		return View->Touch ? FReply::Handled() : FReply::Unhandled();
	}
	View->Touch.Reset();
	// A quick flick keeps scrolling for a moment. Hover ends with the touch, since no pointer remains over the element.
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	const Rml::Touch Touch{ Event.GetPointerIndex(), FView::ToDocument(Geometry, Event) };
	View->Process([&](Rml::Context& Context) {
		const bool bResult = Context.ProcessTouchEnd(Rml::TouchList{ Touch }, GetModifiers(Event));
		Context.ProcessMouseLeave();
		return bResult;
	});
	return FReply::Handled().ReleaseMouseCapture();
}

void SNativeWebUI::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	SLeafWidget::OnMouseCaptureLost(Event);
	if (View->Touch && *View->Touch == static_cast<uint32>(Event.PointerIndex))
	{
		// Another widget took the finger, so the touch ends without a click.
		const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
		const Rml::Touch Touch{ *View->Touch, Rml::Vector2f(0.f) };
		View->Touch.Reset();
		View->Process([&](Rml::Context& Context) {
			// Leaving first keeps the release from clicking what the finger was on.
			Context.ProcessMouseLeave();
			return Context.ProcessTouchCancel(Rml::TouchList{ Touch });
		});
	}
}

FReply SNativeWebUI::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// While the cursor is hidden, CommonUI scrolls with the right stick at the middle of the widget. The wheel scrolls what is there,
	// which then has no hover.
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Mouse);
	const bool bCursorHidden = !HasMouseCapture() && FView::IsCursorHidden(Event.GetUserIndex());
	if (bCursorHidden)
	{
		View->MoveMouse(Geometry, Event);
	}
	// RmlUi scrolls down for positive values and returns false when an element consumed the event.
	const bool bConsumed = View->IsInteracting() && !View->Process([&](Rml::Context& Context) {
		return Context.ProcessMouseWheel(-Event.GetWheelDelta(), GetModifiers(Event));
	});
	if (bCursorHidden)
	{
		View->LeaveMouse();
	}
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
}

FReply SNativeWebUI::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Navigation);
	// The input asset, or Slate's navigation config as for every widget, decides which keys and buttons accept and go back.
	const EUINavigationAction Action = View->GetNavigationConfig(Event)->GetNavigationActionFromKey(Event);
	// In a text field, a key that types a character types it, whatever else it is assigned to.
	const bool bTypes = View->IsTyping() && Event.GetCharacter() >= 32 && Event.GetCharacter() != 127;
	using namespace Rml::Input;
	const KeyIdentifier Key = GetKey(Event.GetKey());
	if (!Event.GetKey().IsGamepadKey())
	{
		View->bKeyWasDocumentNavigation = Key == KI_UP || Key == KI_DOWN || Key == KI_LEFT || Key == KI_RIGHT || Key == KI_TAB;
	}

	// As with Unreal's buttons, holding a key does not accept or go back again. The key that opened a menu would otherwise close it
	// as soon as it repeats.
	if (Event.IsRepeat() && (Action == EUINavigationAction::Accept || Action == EUINavigationAction::Back))
	{
		return FReply::Unhandled();
	}
	// Where the platform has an on-screen keyboard, the gamepad's accept button on a text field shows it, as with Unreal's text boxes.
	// Enter on a real keyboard keeps its meaning.
	if (Action == EUINavigationAction::Accept && Event.GetKey().IsGamepadKey() && View->IsTyping() && FNativeWebUITextInput::NeedsVirtualKeyboard()
		&& View->TextInput->ShowVirtualKeyboard(Event.GetUserIndex()))
	{
		return FReply::Handled();
	}
	if (Action == EUINavigationAction::Back && !bTypes && View->SendGameEvent(TEXT("cancel")))
	{
		return FReply::Handled();
	}
	if (Key != KI_UNKNOWN && !View->Process([&](Rml::Context& Context) { return Context.ProcessKeyDown(Key, GetModifiers(Event)); }))
	{
		return View->GetContext() ? FReply::Handled() : FReply::Unhandled();
	}
	if (bTypes)
	{
		// Keeps Slate from navigating with it.
		return FReply::Handled();
	}
	// Other accept keys and buttons, such as the gamepad's accept button, act as Enter does.
	if (Action == EUINavigationAction::Accept && Key != KI_RETURN && View->PressKey(KI_RETURN))
	{
		return FReply::Handled();
	}
	const UNativeWebUIInputConfig* Config = View->GetInputConfig();
	const UNativeWebUIInputSubsystem* Subsystem = View->GetInputSubsystem();
	const ULocalPlayer* Player = Subsystem ? Subsystem->GetLocalPlayer() : nullptr;
	const FString EventName = Config && !Event.IsRepeat() ? Config->GetEventName(Event.GetKey(), Player) : FString();
	if (!EventName.IsEmpty() && View->SendGameEvent(EventName))
	{
		return FReply::Handled();
	}
	// As for any widget that can have focus, a key that navigates becomes Slate's navigation, which OnNavigation receives: the D-pad,
	// and arrow keys the document did not use. Nothing else would do it when no parent can have focus, as in CommonUI's screens. The
	// keys are those that decide Accept and Back above: in editor tools, Slate itself would use the editor's, not the widget's asset.
	const EUINavigation Direction = View->GetNavigationConfig(Event)->GetNavigationDirectionFromKey(Event);
	if (Direction != EUINavigation::Invalid)
	{
		return FReply::Handled().SetNavigation(Direction, Event.GetKey().IsGamepadKey() ? ENavigationGenesis::Controller : ENavigationGenesis::Keyboard);
	}
	return FReply::Unhandled();
}

FNavigationReply SNativeWebUI::OnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event)
{
	// The document has already had the arrow keys and Tab as keys. Otherwise, it moves the selection itself if it can, and the
	// widget's navigation rules decide what happens at its edges.
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Navigation);
	const bool bDocumentHadKey = Event.GetNavigationGenesis() == ENavigationGenesis::Keyboard && View->bKeyWasDocumentNavigation;
	if (!bDocumentHadKey && View->Navigate(Event.GetNavigationType()))
	{
		return FNavigationReply::Stop();
	}
	return SLeafWidget::OnNavigation(Geometry, Event);
}

bool SNativeWebUI::SendEvent(const FString& Name)
{
	return View->SendGameEvent(Name);
}

void SNativeWebUI::SetInputConfig(const UNativeWebUIInputConfig* Config)
{
	if (View->InputConfig.Get() == Config && (View->NavigationConfig != nullptr) == (Config != nullptr))
	{
		return;
	}
	const TOptional<int32> User = View->InstalledUser;
	View->UninstallNavigationConfig();
	View->InputConfig = Config;
	View->NavigationConfig = Config ? Config->MakeNavigationConfig() : TSharedPtr<FNavigationConfig>();
	if (User.IsSet())
	{
		View->InstallNavigationConfig(*User);
	}
}

FReply SNativeWebUI::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Navigation);
	const Rml::Input::KeyIdentifier Key = GetKey(Event.GetKey());
	const bool bConsumed = View->GetContext() && Key != Rml::Input::KI_UNKNOWN
		&& !View->Process([&](Rml::Context& Context) { return Context.ProcessKeyUp(Key, GetModifiers(Event)); });
	return bConsumed ? FReply::Handled() : FReply::Unhandled();
}

FReply SNativeWebUI::OnKeyChar(const FGeometry& Geometry, const FCharacterEvent& Event)
{
	const FInputCause Cause(View->InputCause, ENativeWebUIFocusCause::Navigation);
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

FReply SNativeWebUI::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	View->InstallNavigationConfig(Event.GetUser());
	return SLeafWidget::OnFocusReceived(Geometry, Event);
}

void SNativeWebUI::OnFocusLost(const FFocusEvent& Event)
{
	View->UninstallNavigationConfig();
	SLeafWidget::OnFocusLost(Event);
	View->TextInput->Stop();
	View->TextInput->HideVirtualKeyboard();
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
