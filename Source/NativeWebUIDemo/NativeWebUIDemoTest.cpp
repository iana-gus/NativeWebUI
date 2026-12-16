// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateUser.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/WidgetComponent.h"
#include "Components/WidgetInteractionComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/FileHelper.h"
#include "TextureResource.h"
#include "Misc/Paths.h"
#include "NativeWebUIDemoBeacon.h"
#include "NativeWebUIDemoScreen.h"
#include "NativeWebUIPauseMenu.h"
#include "NativeWebUIWidget.h"
#include "SNativeWebUI.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWindow.h"

namespace
{
	UNativeWebUIWidget* FindWidget(const TCHAR* Document)
	{
		for (UNativeWebUIWidget* Widget : TObjectRange<UNativeWebUIWidget>())
		{
			if (Widget->GetCachedWidget() && Widget->DocumentPath.EndsWith(Document))
			{
				return Widget;
			}
		}
		return nullptr;
	}

	FString GetMarkup(const TCHAR* ElementId)
	{
		const UNativeWebUIWidget* Widget = FindWidget(TEXT("HUD.rml"));
		return Widget ? StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget())->GetElementMarkup(ElementId) : FString();
	}

	void SaveScreenshot(const TCHAR* Name)
	{
		TArray<FColor> Pixels;
		FIntVector Size;
		if (FSlateApplication::Get().TakeScreenshot(GEngine->GameViewport->GetWindow().ToSharedRef(), Pixels, Size))
		{
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			FImageUtils::SaveImageByExtension(
				*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI") / Name), FImageView(Pixels.GetData(), Size.X, Size.Y));
		}
	}
}

/** Changes the values shown by the HUD. Run with -game, since it needs the HUD in a game viewport. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIDemoTest, "NativeWebUIDemo.HUD",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIDemoTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		UNativeWebUIWidget* Widget = FindWidget(TEXT("HUD.rml"));
		if (!TestNotNull(TEXT("HUD is on screen"), Widget))
		{
			return;
		}
		SaveScreenshot(TEXT("HUDBefore.png"));
		Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(35));
		Widget->SetValue(TEXT("objective"), MakeShared<FJsonValueString>(TEXT("Reach the tower")));
	}, 3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		TestTrue(TEXT("Health"), GetMarkup(TEXT("health")).Contains(TEXT("35")));
		TestTrue(TEXT("Objective"), GetMarkup(TEXT("objective")).Contains(TEXT("Reach the tower")));
		SaveScreenshot(TEXT("HUDAfter.png"));
	}, 1.0f));
	return true;
}

/** The compass shows the beacon at the right bearing and distance as the player moves and turns. Run with -game. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIDemoNavigationTest, "NativeWebUIDemo.Navigation",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIDemoNavigationTest::RunTest(const FString&)
{
	struct FState
	{
		FVector BeaconBefore = FVector::ZeroVector;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const auto GetPlayer = [] { return Cast<ANativeWebUIDemoPlayerController>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()); };
	const auto GetNumber = [](const TCHAR* Name) {
		const UNativeWebUIWidget* Widget = FindWidget(TEXT("HUD.rml"));
		const TSharedPtr<FJsonValue> Value = Widget ? Widget->GetValue(Name) : nullptr;
		return Value ? Value->AsNumber() : -1.0;
	};

	// Ten metres south-west of the beacon, facing east.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, GetPlayer] {
		ANativeWebUIDemoPlayerController* Player = GetPlayer();
		if (!TestTrue(TEXT("The player has a pawn and a beacon"), Player && Player->GetPawn() && Player->GetBeacon()))
		{
			return;
		}
		const FVector Beacon = Player->GetBeacon()->GetActorLocation();
		Player->GetPawn()->SetActorLocation(Beacon - FVector(707.1, 707.1, -100.0));
		Player->SetControlRotation(FRotator(0.0, 90.0, 0.0));
	}, 2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, GetNumber] {
		TestEqual(TEXT("Heading"), GetNumber(TEXT("heading")), 90.0);
		TestEqual(TEXT("The beacon is to the north-east"), GetNumber(TEXT("objectiveBearing")), 45.0);
		TestEqual(TEXT("Distance in metres"), GetNumber(TEXT("objectiveDistance")), 10.0);
		TestTrue(TEXT("The compass shows the distance"), GetMarkup(TEXT("objective-marker")).Contains(TEXT("10 m")));
		TestTrue(TEXT("The marker is in view"), !GetMarkup(TEXT("compass")).Contains(TEXT("off")));
	}, 0.5f));

	// From 40 metres, looking a little to the left of the beacon, its marker is right of centre, above the pillar.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([GetPlayer] {
		ANativeWebUIDemoPlayerController* Player = GetPlayer();
		Player->GetPawn()->SetActorLocation(Player->GetBeacon()->GetActorLocation() - FVector(4000.0, 0.0, -100.0));
		Player->SetControlRotation(FRotator(0.0, -15.0, 0.0));
	}, 0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, GetNumber] {
		TestEqual(TEXT("The beacon is due north"), GetNumber(TEXT("objectiveBearing")), 0.0);
		TestEqual(TEXT("40 metres away"), GetNumber(TEXT("objectiveDistance")), 40.0);
		TestTrue(TEXT("The compass shows 40 m"), GetMarkup(TEXT("objective-marker")).Contains(TEXT("40 m")));
		SaveScreenshot(TEXT("NavigationAhead.png"));
	}, 0.5f));

	// Turned away, the marker waits at the end of the compass.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([GetPlayer] { GetPlayer()->SetControlRotation(FRotator(0.0, 225.0, 0.0)); }, 0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, GetNumber] {
		TestEqual(TEXT("Heading after turning"), GetNumber(TEXT("heading")), 225.0);
		TestTrue(TEXT("Behind the player, the marker is dimmed"), GetMarkup(TEXT("compass")).Contains(TEXT("off")));
	}, 0.5f));

	// Reaching the beacon moves it on.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([GetPlayer, State] {
		ANativeWebUIDemoPlayerController* Player = GetPlayer();
		State->BeaconBefore = Player->GetBeacon()->GetActorLocation();
		Player->GetPawn()->SetActorLocation(State->BeaconBefore + FVector(100.0, 0.0, 100.0));
	}, 0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, GetPlayer, GetNumber, State] {
		TestTrue(TEXT("The beacon moved"), FVector::Dist2D(GetPlayer()->GetBeacon()->GetActorLocation(), State->BeaconBefore) > 1000.0);
		TestTrue(TEXT("The distance is to the new beacon"), GetNumber(TEXT("objectiveDistance")) > 10.0);
		TestTrue(TEXT("Objective"), GetMarkup(TEXT("objective")).Contains(TEXT("next beacon")));
		SaveScreenshot(TEXT("Navigation.png"));
	}, 0.5f));
	return true;
}

/** Uses the pause menu with the keyboard, a gamepad and the mouse. Run with -game. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIPauseMenuTest, "NativeWebUIDemo.PauseMenu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIPauseMenuTest::RunTest(const FString&)
{
	static const TCHAR* Menu = TEXT("PauseMenu.rml");
	const auto Step = [](TFunction<void()> Function) {
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(MoveTemp(Function), 0.3f));
	};
	const auto Press = [Step](const FKey& Key) {
		Step([Key] {
			const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		});
	};
	// Holds a key long enough for it to repeat, as a player opening the menu might.
	const auto Hold = [Step](const FKey& Key) {
		Step([Key] { FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); });
		Step([Key] { FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, true, 0, 0)); });
		Step([Key] { FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, true, 0, 0)); });
		Step([Key] { FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); });
	};
	// Slate navigates by the stick's analog value, as with a real gamepad, and starts again once it returns to the middle.
	const auto Stick = [Step](const FKey& Axis, float Value) {
		Step([Axis, Value] {
			FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(Axis, FModifierKeysState(), 0, false, 0, 0, Value));
			FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(Axis, FModifierKeysState(), 0, false, 0, 0, 0));
		});
	};
	const auto Type = [Step](const FString& Text) {
		Step([Text] {
			for (const TCHAR Character : Text)
			{
				FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(Character, FModifierKeysState(), 0, false));
			}
		});
	};
	const auto Click = [Step](const TCHAR* ElementId) {
		Step([ElementId] {
			const UNativeWebUIWidget* Widget = FindWidget(Menu);
			const TSharedPtr<SNativeWebUI> Slate = Widget ? StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget()) : nullptr;
			if (const TOptional<FBox2f> Bounds = Slate ? Slate->GetElementBounds(ElementId) : TOptional<FBox2f>())
			{
				const FGeometry& Geometry = Slate->GetTickSpaceGeometry();
				const FVector2D Position(Geometry.LocalToAbsolute(Bounds->GetCenter() / Geometry.Scale));
				FSlateApplication::Get().ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, Position, Position, { EKeys::LeftMouseButton }, EKeys::LeftMouseButton, 0, FModifierKeysState()));
				FSlateApplication::Get().ProcessMouseButtonUpEvent(FPointerEvent(0, Position, Position, TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState()));
			}
		});
	};
	const auto CheckOpen = [this, Step](const TCHAR* What, bool bExpected) {
		Step([this, What, bExpected] {
			const APlayerController* Player = GEngine->GameViewport->GetWorld()->GetFirstPlayerController();
			TestEqual(What, FindWidget(Menu) != nullptr, bExpected);
			TestEqual(FString(What) + TEXT(": paused"), Player->IsPaused(), bExpected);
			TestEqual(FString(What) + TEXT(": mouse cursor"), Player->ShouldShowMouseCursor(), bExpected);
		});
	};
	const auto CheckPage = [this, Step](const TCHAR* What, const TCHAR* ElementId) {
		Step([this, What, ElementId] {
			const UNativeWebUIWidget* Widget = FindWidget(Menu);
			TestTrue(What, Widget && StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget())->GetElementBounds(ElementId).IsSet());
		});
	};
	const auto CheckValue = [this, Step](const TCHAR* Name, const TCHAR* Expected) {
		Step([this, Name, Expected] {
			const UNativeWebUIWidget* Widget = FindWidget(Menu);
			const TSharedPtr<FJsonValue> Value = Widget ? Widget->GetValue(Name) : nullptr;
			TestEqual(Name, Value ? Value->AsString() : FString(), FString(Expected));
		});
	};

	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		UGameplayStatics::SetSubtitlesEnabled(true);
		// Content/UI/DA_UIInput sends "togglePause" for the menu button, which closes the menu below.
		const ULocalPlayer* Player = GEngine->GameViewport->GetWorld()->GetFirstLocalPlayerFromController();
		const TSharedPtr<const FSlateUser> User = Player ? Player->GetSlateUser() : nullptr;
		const TSharedPtr<FNavigationConfig> Navigation = User ? User->GetUserNavigationConfig() : nullptr;
		TestTrue(TEXT("The player navigates with the input asset's keys"),
			Navigation && Navigation->KeyActionRules.FindRef(EKeys::Escape) == EUINavigationAction::Back);
	}, 2.0f));
	// The key that opens the menu repeats while it is held. The menu must not take that for Back.
	Hold(EKeys::Escape);
	CheckOpen(TEXT("Opened with Escape, and stays open while it is held"), true);
	// A document that has not changed since its first frame must still be on screen.
	Step([this] {
		const UNativeWebUIWidget* Widget = FindWidget(Menu);
		const TSharedPtr<SNativeWebUI> Slate = Widget ? StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget()) : nullptr;
		const TOptional<FBox2f> Bounds = Slate ? Slate->GetElementBounds(TEXT("panel")) : TOptional<FBox2f>();
		if (!TestTrue(TEXT("Menu panel"), Bounds.IsSet()))
		{
			return;
		}
		const FGeometry& Geometry = Slate->GetTickSpaceGeometry();
		const TSharedRef<SWindow> Window = GEngine->GameViewport->GetWindow().ToSharedRef();
		// Away from the center, where the HUD's crosshair is.
		const FVector2f Inside = Bounds->Min + Bounds->GetSize() * 0.25f;
		const FVector2D Point = Geometry.LocalToAbsolute(FVector2D(Inside / Geometry.Scale)) - Window->GetPositionInScreen();
		TArray<FColor> Pixels;
		FIntVector Size;
		if (TestTrue(TEXT("Screenshot"), FSlateApplication::Get().TakeScreenshot(Window, Pixels, Size)))
		{
			const FColor Pixel = Pixels[FMath::Clamp(FMath::RoundToInt32(Point.Y), 0, Size.Y - 1) * Size.X + FMath::Clamp(FMath::RoundToInt32(Point.X), 0, Size.X - 1)];
			// The panel is #10151f over a black scene.
			TestTrue(FString::Printf(TEXT("Menu is drawn before any other input (pixel %s)"), *Pixel.ToString()), Pixel.B > 20);
		}
	});
	Step([] { SaveScreenshot(TEXT("PauseMenu.png")); });

	// Gamepad: down to Settings, lower the volume twice, then turn off subtitles.
	Press(EKeys::Gamepad_DPad_Down);
	Press(EKeys::Gamepad_FaceButton_Bottom);
	CheckPage(TEXT("Settings opened with a gamepad"), TEXT("volume"));
	Stick(EKeys::Gamepad_LeftX, -1);
	Stick(EKeys::Gamepad_LeftX, -1);
	CheckValue(TEXT("volume"), TEXT("90"));
	Press(EKeys::Gamepad_DPad_Down);
	Press(EKeys::Gamepad_FaceButton_Bottom);
	CheckValue(TEXT("subtitles"), TEXT("false"));
	Step([this] { TestFalse(TEXT("Subtitles in the game"), UGameplayStatics::AreSubtitlesEnabled()); });

	// Keyboard: type a name, then correct its start.
	Press(EKeys::Down);
	Type(TEXT("nna"));
	Press(EKeys::Home);
	Type(TEXT("Jo"));
	CheckValue(TEXT("playerName"), TEXT("Jonna"));
	Press(EKeys::BackSpace);
	CheckValue(TEXT("playerName"), TEXT("Jnna"));
	Step([this] {
		TestEqual(TEXT("Name in the game"), GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->PlayerState->GetPlayerName(), FString(TEXT("Jnna")));
		SaveScreenshot(TEXT("PauseMenuSettings.png"));
	});
	// The menu stays on the same page when the language changes.
	Step([] {
		FPolyglotTextData Back(ELocalizedTextSourceCategory::Game, TEXT("PauseMenu"), TEXT("Back"), TEXT("Back"), TEXT("en"));
		Back.AddLocalizedString(TEXT("ja"), TEXT("戻る"));
		FTextLocalizationManager::Get().RegisterPolyglotTextData(Back);
		FInternationalization::Get().SetCurrentLanguage(TEXT("ja"));
	});
	Step([this] {
		const UNativeWebUIWidget* Widget = FindWidget(Menu);
		TestEqual(TEXT("Translated"), Widget ? StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget())->GetElementMarkup(TEXT("back")) : FString(), FString(TEXT("戻る")));
		SaveScreenshot(TEXT("PauseMenuJapanese.png"));
		FInternationalization::Get().SetCurrentLanguage(TEXT("en"));
	});
	Type(FString::ChrN(30, TEXT('x')));
	CheckValue(TEXT("playerName"), TEXT("Jxxxxxxxxxxxxxxxxnna"));
	Press(EKeys::Escape);
	CheckPage(TEXT("Escape goes back from a text field"), TEXT("resume"));
	Press(EKeys::Gamepad_FaceButton_Right);
	CheckOpen(TEXT("Closed with a gamepad"), false);

	// Mouse, and settings that are still there.
	Press(EKeys::Gamepad_Special_Right);
	CheckOpen(TEXT("Opened with a gamepad"), true);
	Click(TEXT("settings"));
	Click(TEXT("subtitles"));
	CheckValue(TEXT("subtitles"), TEXT("true"));
	CheckValue(TEXT("volume"), TEXT("90"));
	Click(TEXT("volume"));
	CheckValue(TEXT("volume"), TEXT("50"));
	Click(TEXT("back"));
	Press(EKeys::Up);
	Press(EKeys::Up);
	CheckOpen(TEXT("Arrow keys stay in the menu"), true);
	Click(TEXT("resume"));
	CheckOpen(TEXT("Closed with the mouse"), false);
	Press(EKeys::P);
	CheckOpen(TEXT("Keys reach the game again"), true);
	Press(EKeys::Gamepad_Special_Right);
	CheckOpen(TEXT("Closed with the menu button"), false);

	Hold(EKeys::Gamepad_Special_Right);
	CheckOpen(TEXT("Stays open while the menu button is held"), true);
	Press(EKeys::Gamepad_Special_Right);
	CheckOpen(TEXT("Closed after holding"), false);
	return true;
}

namespace
{
	/** The colour at a point of a widget component's texture. */
	FColor ReadWidgetComponent(UWidgetComponent& Component, int32 X, int32 Y)
	{
		UTextureRenderTarget2D* Target = Component.GetRenderTarget();
		FTextureRenderTargetResource* Resource = Target ? Target->GameThread_GetRenderTargetResource() : nullptr;
		TArray<FColor> Pixels;
		if (!Resource || !Resource->ReadPixels(Pixels) || X >= Target->SizeX || Y >= Target->SizeY)
		{
			return FColor::Magenta;
		}
		return Pixels[Y * Target->SizeX + X];
	}
}

/**
 * A document in the world: a widget component in front of the player shows it, and a widget interaction component clicks it.
 * Run with -game.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIDemoWorldSpaceTest, "NativeWebUIDemo.WorldSpace",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIDemoWorldSpaceTest::RunTest(const FString&)
{
	struct FState
	{
		TWeakObjectPtr<AActor> Actor;
		TWeakObjectPtr<UWidgetComponent> Screen;
		TWeakObjectPtr<UWidgetInteractionComponent> Pointer;
		TArray<FString> Clicked;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	// Red until the panel is clicked, then blue. Clicks also reach the game as OnElementClicked.
	FFileHelper::SaveStringToFile(TEXT(R"(<rml><head><style>
		body { width: 100%; height: 100%; background-color: #202020; }
		#panel { position: absolute; left: 50px; top: 50px; right: 50px; bottom: 50px; background-color: #ff0000; }
		#panel:hover { border: 10px #00ff00; }
		#material { position: absolute; left: 5px; top: 5px; width: 40px; height: 40px; decorator: material(/NativeWebUI/Tests/M_NativeWebUITest); }
		#glass { position: absolute; right: 5px; bottom: 5px; width: 40px; height: 40px; backdrop-filter: blur(4px); }
		</style><script>
		ui.getElementById("panel").addEventListener("click", () => ui.getElementById("panel").setStyle("background-color", "#0000ff"));
		</script></head><body><div id="panel"/><div id="material"/><div id="glass"/></body></rml>)"), *(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/WorldSpace.rml")));

	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State] {
		UWorld* World = GEngine->GameViewport->GetWorld();
		APlayerController* Player = World->GetFirstPlayerController();
		if (!TestNotNull(TEXT("A player"), Player))
		{
			return;
		}
		FVector Eye;
		FRotator View;
		Player->GetPlayerViewPoint(Eye, View);
		const FRotator Facing(0.0, View.Yaw, 0.0);

		// A 400 by 200 screen, 3 metres ahead at eye height, facing the player.
		AActor* Actor = World->SpawnActor<AActor>();
		UWidgetComponent* Screen = NewObject<UWidgetComponent>(Actor);
		Actor->SetRootComponent(Screen);
		Screen->RegisterComponent();
		Screen->SetWorldLocationAndRotation(Eye + Facing.Vector() * 300.0, Facing + FRotator(0.0, 180.0, 0.0));
		Screen->SetDrawSize(FVector2D(400, 200));
		Screen->SetWorldScale3D(FVector(0.4));

		UUserWidget* Content = CreateWidget<UNativeWebUIDemoScreen>(Player);
		UNativeWebUIWidget* Document = Content->WidgetTree->ConstructWidget<UNativeWebUIWidget>();
		Document->DocumentPath = TEXT("../Saved/NativeWebUI/WorldSpace.rml");
		Content->WidgetTree->RootWidget = Document;
		Screen->SetWidget(Content);

		// Points from just ahead of the player's eyes at the screen's centre.
		UWidgetInteractionComponent* Pointer = NewObject<UWidgetInteractionComponent>(Actor);
		Pointer->RegisterComponent();
		Pointer->SetWorldLocationAndRotation(Eye + Facing.Vector() * 50.0, Facing);
		Pointer->InteractionDistance = 1000.0f;

		State->Actor = Actor;
		State->Screen = Screen;
		State->Pointer = Pointer;
	}, 3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State] {
		UWidgetComponent* Screen = State->Screen.Get();
		if (!TestNotNull(TEXT("The widget component exists"), Screen))
		{
			return;
		}
		const FColor Panel = ReadWidgetComponent(*Screen, 200, 100);
		TestTrue(FString::Printf(TEXT("The document is drawn into the component (%s)"), *Panel.ToString()), Panel.R > 200 && Panel.B < 40);
		const FColor Margin = ReadWidgetComponent(*Screen, 20, 100);
		TestTrue(FString::Printf(TEXT("with its layout (%s)"), *Margin.ToString()), Margin.R < 60);
		const FColor Hovered = ReadWidgetComponent(*Screen, 55, 100);
		TestTrue(FString::Printf(TEXT("The pointer hovers the panel (%s)"), *Hovered.ToString()), Hovered.G > 200 && Hovered.R < 40);
		const FColor Material = ReadWidgetComponent(*Screen, 25, 25);
		TestTrue(FString::Printf(TEXT("A material is drawn (%s)"), *Material.ToString()), Material.R > 200 && Material.G > 60 && Material.G < 200);
		SaveScreenshot(TEXT("WorldSpace.png"));

		UWidgetInteractionComponent* Pointer = State->Pointer.Get();
		TestTrue(TEXT("The pointer is over the component"), Pointer && Pointer->IsOverHitTestVisibleWidget());
		if (Pointer)
		{
			Pointer->PressPointerKey(EKeys::LeftMouseButton);
			Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
		}
	}, 1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, State] {
		UWidgetComponent* Screen = State->Screen.Get();
		if (Screen)
		{
			const FColor Panel = ReadWidgetComponent(*Screen, 200, 100);
			TestTrue(FString::Printf(TEXT("A click through the interaction component reaches the document (%s)"), *Panel.ToString()),
				Panel.B > 200 && Panel.R < 40);
			SaveScreenshot(TEXT("WorldSpaceClicked.png"));
		}
		if (AActor* Actor = State->Actor.Get())
		{
			Actor->Destroy();
		}
	}, 1.0f));
	return true;
}

#endif
