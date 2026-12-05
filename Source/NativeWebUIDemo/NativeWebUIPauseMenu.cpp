// SPDX-License-Identifier: MIT

#include "NativeWebUIPauseMenu.h"

#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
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
