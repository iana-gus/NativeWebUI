// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIPauseMenu.h"

#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NativeWebUIDemoBeacon.h"
#include "UObject/UObjectIterator.h"
#include "Dom/JsonValue.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NativeWebUIWidget.h"
#include "UObject/ConstructorHelpers.h"

TSharedRef<SWidget> UNativeWebUIPauseMenu::RebuildWidget()
{
	if (!Document)
	{
		Document = WidgetTree->ConstructWidget<UNativeWebUIWidget>();
		Document->DocumentPath = TEXT("/Game/UI/PauseMenu/PauseMenu.rml");
		Document->OnUIEvent.AddDynamic(this, &UNativeWebUIPauseMenu::HandleUIEvent);
		Document->SetValue(TEXT("subtitles"), MakeShared<FJsonValueBoolean>(UGameplayStatics::AreSubtitlesEnabled()));
		// Keeps the arrow keys from selecting widgets behind the menu.
		Document->SetAllNavigationRules(EUINavigationRule::Stop, NAME_None);
		WidgetTree->RootWidget = Document;
	}
	return Super::RebuildWidget();
}

void UNativeWebUIPauseMenu::NativeConstruct()
{
	Super::NativeConstruct();
	APlayerController* Player = GetOwningPlayer();
	Player->SetPause(true);
	Player->SetShowMouseCursor(true);
	Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Document->GetCachedWidget()));
}

void UNativeWebUIPauseMenu::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->SetPause(false);
		Player->SetShowMouseCursor(false);
		Player->SetInputMode(FInputModeGameOnly());
	}
	Super::NativeDestruct();
}

void UNativeWebUIPauseMenu::HandleUIEvent(const FString& EventName)
{
	if (EventName == TEXT("resume"))
	{
		RemoveFromParent();
	}
	else if (EventName == TEXT("quit"))
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}
	else if (EventName == TEXT("volume"))
	{
		if (FAudioDeviceHandle Audio = GetWorld()->GetAudioDevice())
		{
			Audio->SetTransientPrimaryVolume(Document->GetValue(EventName)->AsNumber() / 100);
		}
	}
	else if (EventName == TEXT("subtitles"))
	{
		UGameplayStatics::SetSubtitlesEnabled(Document->GetValue(EventName)->AsBool());
	}
	else if (EventName == TEXT("playerName"))
	{
		GetOwningPlayer()->PlayerState->SetPlayerName(Document->GetValue(EventName)->AsString());
	}
}

ANativeWebUIDemoPlayerController::ANativeWebUIDemoPlayerController()
{
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> Context(TEXT("/Game/Input/IMC_Game.IMC_Game"));
	static ConstructorHelpers::FObjectFinder<UInputAction> Pause(TEXT("/Game/Input/IA_Pause.IA_Pause"));
	MappingContext = Context.Object;
	PauseAction = Pause.Object;
}

void ANativeWebUIDemoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (Input && MappingContext)
	{
		Input->AddMappingContext(MappingContext, 0);
	}
}

void ANativeWebUIDemoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent); Input && PauseAction)
	{
		Input->BindAction(PauseAction, ETriggerEvent::Started, this, &ANativeWebUIDemoPlayerController::OpenPauseMenu);
	}
}

void ANativeWebUIDemoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateNavigation();
}

void ANativeWebUIDemoPlayerController::UpdateNavigation()
{
	const APawn* Walker = GetPawn();
	if (!Walker)
	{
		return;
	}
	if (!Beacon)
	{
		// A beacon placed in the level comes first.
		for (TActorIterator<ANativeWebUIDemoBeacon> It(GetWorld()); It; ++It)
		{
			Beacon = *It;
			break;
		}
		if (!Beacon)
		{
			Start = Walker->GetActorLocation();
			Beacon = GetWorld()->SpawnActor<ANativeWebUIDemoBeacon>();
			MoveBeacon();
		}
	}

	const FVector ToBeacon = Beacon->GetActorLocation() - Walker->GetActorLocation();
	const double Distance = ToBeacon.Size2D();
	if (Distance < ReachDistance)
	{
		MoveBeacon();
		return;
	}

	UNativeWebUIWidget* Document = FindHUD();
	if (!Document)
	{
		return;
	}
	// Bearings are clockwise from north, as on a compass. Unreal's yaw already turns that way, from the X axis towards Y.
	const auto Bearing = [](double Yaw) { return FMath::Fmod(FMath::Fmod(Yaw, 360.0) + 360.0, 360.0); };
	const auto Send = [&](const TCHAR* Name, double Value) {
		const double* Sent = SentValues.Find(Name);
		if (!Sent || *Sent != Value)
		{
			SentValues.Add(Name, Value);
			Document->SetValue(Name, MakeShared<FJsonValueNumber>(Value));
		}
	};
	// Rounded, so that the HUD changes only as much as can be seen.
	Send(TEXT("heading"), FMath::RoundToDouble(Bearing(GetControlRotation().Yaw) * 10.0) / 10.0);
	Send(TEXT("objectiveBearing"), FMath::RoundToDouble(Bearing(FMath::RadiansToDegrees(FMath::Atan2(ToBeacon.Y, ToBeacon.X))) * 10.0) / 10.0);
	Send(TEXT("objectiveDistance"), FMath::RoundToDouble(Distance / 100.0));
}

void ANativeWebUIDemoPlayerController::MoveBeacon()
{
	// Points around the start, in centimetres: ahead and to the right, then to the left, then behind.
	static const FVector2D Points[] = { { 4000.0, 1500.0 }, { -1500.0, 4500.0 }, { -4000.0, -2500.0 } };
	const FVector2D Point = Points[BeaconPoint++ % UE_ARRAY_COUNT(Points)];
	FVector Location = Start + FVector(Point.X, Point.Y, 0.0);
	FHitResult Ground;
	const FCollisionQueryParams Query(TEXT("BeaconGround"), false, GetPawn());
	if (GetWorld()->LineTraceSingleByChannel(Ground, Location + FVector(0, 0, 5000), Location - FVector(0, 0, 20000), ECC_Visibility, Query))
	{
		Location = Ground.ImpactPoint;
	}
	Beacon->SetActorLocation(Location);
	if (UNativeWebUIWidget* Document = FindHUD(); Document && BeaconPoint > 1)
	{
		Document->SetValue(TEXT("objective"), MakeShared<FJsonValueString>(TEXT("Reach the next beacon")));
	}
}

UNativeWebUIWidget* ANativeWebUIDemoPlayerController::FindHUD()
{
	// Searching every object is slow, so it happens at most once a second until the HUD is found.
	const double Now = FPlatformTime::Seconds();
	if (!HUD.IsValid() && Now >= NextHUDSearch)
	{
		NextHUDSearch = Now + 1.0;
		for (TObjectIterator<UNativeWebUIWidget> It; It; ++It)
		{
			if (It->GetOwningPlayer() == this && It->DocumentPath.EndsWith(TEXT("/HUD/HUD.rml")))
			{
				HUD = *It;
				It->SetValue(TEXT("objective"), MakeShared<FJsonValueString>(TEXT("Reach the beacon")));
				SentValues.Reset();
				break;
			}
		}
	}
	return HUD.Get();
}

void ANativeWebUIDemoPlayerController::OpenPauseMenu()
{
	if (!PauseMenu)
	{
		PauseMenu = CreateWidget<UNativeWebUIPauseMenu>(this);
	}
	if (!PauseMenu->IsInViewport())
	{
		PauseMenu->AddToViewport(10);
	}
}
