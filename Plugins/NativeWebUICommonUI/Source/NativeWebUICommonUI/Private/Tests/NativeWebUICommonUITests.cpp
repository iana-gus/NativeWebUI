// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CommonGameViewportClient.h"
#include "CommonInputSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/CommonAnalogCursor.h"
#include "Input/CommonUIInputSettings.h"
#include "NativeWebUIActionRouter.h"
#include "SNativeWebUI.h"
#include "Tests/AutomationCommon.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

namespace
{
	/** A page and a button in the game viewport, and what the test changes, which it puts back for later tests in the same game. */
	struct FAcceptTestState
	{
		TSharedPtr<SNativeWebUI> Page;
		TSharedPtr<SButton> Button;
		TSharedPtr<SWidget> Content;
		FString PageClicked;
		bool bButtonClicked = false;
		bool bButtonClickedByCursor = false;

		TSharedPtr<SWidget> FocusBefore;
		FVector2D CursorBefore = FVector2D::ZeroVector;
		ECommonInputType InputTypeBefore = ECommonInputType::MouseAndKeyboard;
		EMouseCaptureMode CaptureBefore = EMouseCaptureMode::NoCapture;
		bool bRegisteredCursor = false;
	};
}

/**
 * Through CommonUI's cursor, the gamepad's accept button clicks a page's selected element, and still clicks other widgets as
 * CommonUI does. The cursor that CommonUI hides in the middle of the page hovers nothing. Run with -game, since CommonUI's router
 * belongs to a local player. In a game with its own router, this checks that router's cursor.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUICommonUIAcceptTest, "NativeWebUICommonUI.Accept",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUICommonUIAcceptTest::RunTest(const FString&)
{
	UGameViewportClient* Viewport = GEngine->GameViewport;
	ULocalPlayer* Player = Viewport && Viewport->GetGameInstance() ? Viewport->GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (!TestNotNull(TEXT("A local player"), Player))
	{
		return false;
	}
	const TArray<UCommonUIActionRouterBase*> Routers = Player->GetSubsystemArrayCopy<UCommonUIActionRouterBase>();
	if (!TestEqual(TEXT("CommonUI made one action router"), Routers.Num(), 1))
	{
		return false;
	}
	if (Routers[0]->IsA<UNativeWebUIActionRouter>())
	{
		AddInfo(TEXT("With the plugin's action router"));
	}
	else
	{
		AddInfo(FString::Printf(TEXT("With the game's action router, %s, which makes the cursor"), *Routers[0]->GetClass()->GetName()));
	}
	const TSharedPtr<FCommonAnalogCursor> Cursor = Routers[0]->GetCommonAnalogCursor();
	UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(Player);
	if (!TestTrue(TEXT("CommonUI's cursor and input"), Cursor && Input))
	{
		return false;
	}

	const TSharedRef<FAcceptTestState> State = MakeShared<FAcceptTestState>();
	const TWeakPtr<FAcceptTestState> WeakState = State;
	// The middle of the page is a button that the D-pad does not select.
	State->Page = SNew(SNativeWebUI).OnElementClicked_Lambda([WeakState](const FString& Id) { WeakState.Pin()->PageClicked = Id; });
	State->Page->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/><style>
		body { width: 100%; height: 100%; }
		button { position: absolute; height: 20%; }
		#first { left: 0; top: 0; width: 40%; }
		#second { left: 60%; top: 0; width: 40%; }
		#middle { left: 0; top: 40%; width: 100%; }
		#middle:hover { height: 30%; }
		</style></head><body>
		<button id="first" autofocus="">First</button>
		<button id="second">Second</button>
		<button id="middle">Middle</button>
		</body></rml>)"));
	// The button clicks when the mouse button goes down, while CommonUI marks its click as the gamepad's.
	State->Button = SNew(SButton).ClickMethod(EButtonClickMethod::MouseDown).OnClicked_Lambda([WeakState, Input] {
		WeakState.Pin()->bButtonClicked = true;
		WeakState.Pin()->bButtonClickedByCursor = Input->GetIsGamepadSimulatedClick();
		return FReply::Handled();
	});
	State->Content = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(400).HeightOverride(300)[State->Page.ToSharedRef()]]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(200).HeightOverride(60)[State->Button.ToSharedRef()]];
	Viewport->AddViewportWidgetContent(State->Content.ToSharedRef(), 1000);

	FSlateApplication& Slate = FSlateApplication::Get();
	const int32 User = Player->GetSlateUser()->GetUserIndex();
	State->FocusBefore = Slate.GetUserFocusedWidget(User);
	State->CursorBefore = Slate.GetCursorPos();
	State->InputTypeBefore = Input->GetCurrentInputType();
	// As in a menu, the game viewport does not hold the mouse, without which CommonUI's cursor does nothing.
	State->CaptureBefore = Viewport->GetMouseCaptureMode();
	Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
	Slate.ReleaseAllPointerCapture(User);
	// CommonUI only uses its cursor with its own game viewport client, as the game would. Here it may be Unreal's.
	if (GEngine->GameViewportClientClass->IsChildOf<UCommonGameViewportClient>())
	{
		AddInfo(TEXT("With CommonUI's game viewport client"));
	}
	else
	{
		AddInfo(TEXT("With Unreal's game viewport client, for which the test turns on CommonUI's cursor as CommonUI's client would"));
		State->bRegisteredCursor = Slate.RegisterInputPreProcessor(Cursor, UCommonUIInputSettings::Get().GetAnalogCursorSettings().PreprocessorRegistrationInfo);
	}
	Input->SetCurrentInputType(ECommonInputType::Gamepad);
	TestTrue(TEXT("The player uses a gamepad"), Input->GetCurrentInputType() == ECommonInputType::Gamepad);
	Slate.SetUserFocus(User, State->Page);

	const FKey Accept = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
	const auto Press = [User](const FKey& Key) {
		const FKeyEvent Event(Key, FModifierKeysState(), User, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	};
	// CommonUI's cursor moves to the focused widget when it ticks.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State, User, Accept, Press] {
		TestTrue(TEXT("The page has focus"), State->Page->HasUserFocus(User).IsSet());
		Press(EKeys::Gamepad_DPad_Right);
		Press(Accept);
		TestEqual(TEXT("The accept button clicks the page's selected element, not the middle of the page"), State->PageClicked, FString(TEXT("second")));

		// CommonUI hides the cursor for the gamepad and moves it to the middle of the focused page. The move reaches the page as Slate
		// sends it, with no distance moved, which keeps CommonUI on the gamepad.
		FSlateApplication& Slate = FSlateApplication::Get();
		TestFalse(TEXT("CommonUI hides the cursor for the gamepad"), Slate.GetUser(User)->IsCursorVisible());
		const FVector2D Middle = State->Page->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5f, 0.5f));
		Slate.ProcessMouseMoveEvent(FPointerEvent(User, FSlateApplication::CursorPointerIndex, Middle, Middle, TSet<FKey>(), EKeys::Invalid, 0,
			FModifierKeysState()));
	}, 0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State, User] {
		// Hovering makes the middle button taller than the others.
		const TOptional<FBox2f> First = State->Page->GetElementBounds(TEXT("first"));
		const TOptional<FBox2f> Middle = State->Page->GetElementBounds(TEXT("middle"));
		TestTrue(TEXT("The hidden cursor in the middle of the page hovers nothing"),
			First && Middle && FMath::IsNearlyEqual(Middle->GetSize().Y, First->GetSize().Y, 1.f));
		FSlateApplication::Get().SetUserFocus(User, State->Button);
	}, 0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State, User, Accept, Press, Cursor, Input = TWeakObjectPtr<UCommonInputSubsystem>(Input)] {
		Press(Accept);
		TestTrue(TEXT("CommonUI's cursor clicks other widgets with the accept button"), State->bButtonClicked && State->bButtonClickedByCursor);
		TestEqual(TEXT("The page saw none of it"), State->PageClicked, FString(TEXT("second")));

		FSlateApplication& Slate = FSlateApplication::Get();
		const FKeyEvent Event(Accept, FModifierKeysState(), User, false, 0, 0);
		Slate.SetUserFocus(User, State->Page);
		TestFalse(TEXT("A press on a page goes to the page"), Cursor->ShouldVirtualAcceptSimulateMouseButton(Event, IE_Pressed));
		Slate.SetUserFocus(User, State->Button);
		TestFalse(TEXT("and so does its release, after the focus moved"), Cursor->ShouldVirtualAcceptSimulateMouseButton(Event, IE_Released));
		TestTrue(TEXT("A press on another widget is a click"), Cursor->ShouldVirtualAcceptSimulateMouseButton(Event, IE_Pressed));
		Slate.SetUserFocus(User, State->Page);
		TestTrue(TEXT("and so is its release, after the focus moved"), Cursor->ShouldVirtualAcceptSimulateMouseButton(Event, IE_Released));

		UGameViewportClient* Viewport = GEngine->GameViewport;
		if (Input.IsValid())
		{
			Input->SetCurrentInputType(State->InputTypeBefore);
		}
		if (State->bRegisteredCursor)
		{
			Slate.UnregisterInputPreProcessor(Cursor);
		}
		Viewport->RemoveViewportWidgetContent(State->Content.ToSharedRef());
		Viewport->SetMouseCaptureMode(State->CaptureBefore);
		Slate.SetCursorPos(State->CursorBefore);
		if (State->FocusBefore)
		{
			Slate.SetUserFocus(User, State->FocusBefore);
		}
	}, 0.3f));
	return true;
}

namespace
{
	/** A page in the game viewport, what it reported, and what the test changes, which it puts back for later tests in the same game. */
	struct FSelectionTestState
	{
		TSharedPtr<SNativeWebUI> Page;
		TSharedPtr<SWidget> Content;
		/** What On Element Focused and On Element Adjusted reported. */
		TArray<FString> Selected;
		TArray<FString> Adjusted;

		TSharedPtr<SWidget> FocusBefore;
		FVector2D CursorBefore = FVector2D::ZeroVector;
		ECommonInputType InputTypeBefore = ECommonInputType::MouseAndKeyboard;
		EMouseCaptureMode CaptureBefore = EMouseCaptureMode::NoCapture;
		bool bRegisteredCursor = false;

		/** Returns what the page reported since the last call. */
		static FString Take(TArray<FString>& Reports)
		{
			const FString Taken = FString::Join(Reports, TEXT(","));
			Reports.Reset();
			return Taken;
		}
	};
}

/**
 * Through CommonUI, with the gamepad, a page reports the element that the D-pad and the stick select, and why, and their left and right
 * on an element styled nav-adjust. The cursor that CommonUI hides in the middle of the page reports nothing, at rest or moving, and is
 * not what left and right adjust. Run with -game, as the accept test.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUICommonUISelectionTest, "NativeWebUICommonUI.Selection",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUICommonUISelectionTest::RunTest(const FString&)
{
	UGameViewportClient* Viewport = GEngine->GameViewport;
	ULocalPlayer* Player = Viewport && Viewport->GetGameInstance() ? Viewport->GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (!TestNotNull(TEXT("A local player"), Player))
	{
		return false;
	}
	const TArray<UCommonUIActionRouterBase*> Routers = Player->GetSubsystemArrayCopy<UCommonUIActionRouterBase>();
	const TSharedPtr<FCommonAnalogCursor> Cursor = Routers.Num() == 1 ? Routers[0]->GetCommonAnalogCursor() : nullptr;
	UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(Player);
	if (!TestTrue(TEXT("CommonUI's action router, cursor and input"), Cursor && Input))
	{
		return false;
	}

	const TSharedRef<FSelectionTestState> State = MakeShared<FSelectionTestState>();
	const TWeakPtr<FSelectionTestState> WeakState = State;
	State->Page = SNew(SNativeWebUI)
		.OnElementFocused_Lambda([WeakState](const FString& Id, ENativeWebUIFocusCause Cause) {
			WeakState.Pin()->Selected.Add(Id + TEXT(":") + StaticEnum<ENativeWebUIFocusCause>()->GetNameStringByValue(static_cast<int64>(Cause)));
		})
		.OnElementAdjusted_Lambda([WeakState](const FString& Id, ENativeWebUIAdjustDirection Direction) {
			WeakState.Pin()->Adjusted.Add(Id + TEXT(":") + StaticEnum<ENativeWebUIAdjustDirection>()->GetNameStringByValue(static_cast<int64>(Direction)));
		});
	// The middle of the page, where CommonUI keeps its hidden cursor, is a button that the D-pad does not select.
	State->Page->LoadMarkup(TEXT(R"(<rml><head><link type="text/rcss" href="/NativeWebUI/Base.rcss"/><style>
		body { width: 100%; height: 100%; }
		button { position: absolute; left: 0; width: 30%; height: 20%; }
		.adjust { nav-adjust: horizontal; }
		#first { top: 0; }
		#second { top: 25%; }
		#middle { left: 40%; top: 40%; width: 60%; }
		</style></head><body>
		<button id="first" autofocus="">First</button>
		<button id="second" class="adjust">Second</button>
		<button id="middle" class="adjust">Middle</button>
		</body></rml>)"));
	State->Content = SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top)[SNew(SBox).WidthOverride(400).HeightOverride(300)[State->Page.ToSharedRef()]];
	Viewport->AddViewportWidgetContent(State->Content.ToSharedRef(), 1000);

	FSlateApplication& Slate = FSlateApplication::Get();
	const int32 User = Player->GetSlateUser()->GetUserIndex();
	State->FocusBefore = Slate.GetUserFocusedWidget(User);
	State->CursorBefore = Slate.GetCursorPos();
	State->InputTypeBefore = Input->GetCurrentInputType();
	State->CaptureBefore = Viewport->GetMouseCaptureMode();
	Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
	Slate.ReleaseAllPointerCapture(User);
	if (!GEngine->GameViewportClientClass->IsChildOf<UCommonGameViewportClient>())
	{
		State->bRegisteredCursor = Slate.RegisterInputPreProcessor(Cursor, UCommonUIInputSettings::Get().GetAnalogCursorSettings().PreprocessorRegistrationInfo);
	}
	Input->SetCurrentInputType(ECommonInputType::Gamepad);
	Slate.SetUserFocus(User, State->Page);

	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State, User] {
		TestEqual(TEXT("The page reports the button that it selects as it loads"), State->Take(State->Selected), FString(TEXT("first:Load")));
		FSlateApplication& Slate = FSlateApplication::Get();
		const FKeyEvent Down(EKeys::Gamepad_DPad_Down, FModifierKeysState(), User, false, 0, 0);
		Slate.ProcessKeyDownEvent(Down);
		Slate.ProcessKeyUpEvent(Down);
		// Left and right on the second button, which is styled nav-adjust: the D-pad, once and held, and the stick.
		const FKeyEvent Right(EKeys::Gamepad_DPad_Right, FModifierKeysState(), User, false, 0, 0);
		Slate.ProcessKeyDownEvent(Right);
		Slate.ProcessKeyUpEvent(Right);
		Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Gamepad_DPad_Left, FModifierKeysState(), User, false, 0, 0));
		Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Gamepad_DPad_Left, FModifierKeysState(), User, true, 0, 0));
		Slate.ProcessKeyUpEvent(FKeyEvent(EKeys::Gamepad_DPad_Left, FModifierKeysState(), User, false, 0, 0));
		Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftX, FModifierKeysState(), User, false, 0, 0, 1.f));
		Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftX, FModifierKeysState(), User, false, 0, 0, 0.f));
		Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), User, false, 0, 0, 1.f));
		Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), User, false, 0, 0, 0.f));

		// CommonUI's hidden cursor in the middle of the page, as Slate sends it there, and moving, as the page would see it.
		TestFalse(TEXT("CommonUI hides the cursor for the gamepad"), Slate.GetUser(User)->IsCursorVisible());
		const FGeometry Geometry = State->Page->GetTickSpaceGeometry();
		const FVector2D Middle = Geometry.GetAbsolutePositionAtCoordinates(FVector2D(0.5f, 0.5f));
		Slate.ProcessMouseMoveEvent(FPointerEvent(User, FSlateApplication::CursorPointerIndex, Middle, Middle, TSet<FKey>(), EKeys::Invalid, 0,
			FModifierKeysState()));
		State->Page->OnMouseMove(Geometry, FPointerEvent(User, FSlateApplication::CursorPointerIndex, Middle + FVector2D(10, 0), Middle,
			TSet<FKey>(), EKeys::Invalid, 0, FModifierKeysState()));
	}, 0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State, User, Cursor, Input = TWeakObjectPtr<UCommonInputSubsystem>(Input)] {
		TestEqual(TEXT("The D-pad and the stick move the selection, and the hidden cursor reports nothing"), State->Take(State->Selected),
			FString(TEXT("second:Navigation,first:Navigation")));
		TestEqual(TEXT("Their left and right adjust the selected element, not the one under the hidden cursor"), State->Take(State->Adjusted),
			FString(TEXT("second:Right,second:Left,second:Left,second:Right")));

		FSlateApplication& Slate = FSlateApplication::Get();
		if (Input.IsValid())
		{
			Input->SetCurrentInputType(State->InputTypeBefore);
		}
		if (State->bRegisteredCursor)
		{
			Slate.UnregisterInputPreProcessor(Cursor);
		}
		UGameViewportClient* Viewport = GEngine->GameViewport;
		Viewport->RemoveViewportWidgetContent(State->Content.ToSharedRef());
		Viewport->SetMouseCaptureMode(State->CaptureBefore);
		Slate.SetCursorPos(State->CursorBefore);
		if (State->FocusBefore)
		{
			Slate.SetUserFocus(User, State->FocusBefore);
		}
	}, 0.3f));
	return true;
}

#endif
