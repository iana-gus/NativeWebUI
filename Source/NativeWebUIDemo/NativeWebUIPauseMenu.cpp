// SPDX-License-Identifier: MIT

#include "NativeWebUIPauseMenu.h"

#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
#include "Components/InputComponent.h"
#include "Dom/JsonValue.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NativeWebUIWidget.h"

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

FReply UNativeWebUIPauseMenu::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Gamepad_Special_Right && !Event.IsRepeat())
	{
		RemoveFromParent();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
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

void ANativeWebUIDemoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	for (const FKey& Key : { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right })
	{
		InputComponent->BindKey(Key, IE_Pressed, this, &ANativeWebUIDemoPlayerController::OpenPauseMenu);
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
