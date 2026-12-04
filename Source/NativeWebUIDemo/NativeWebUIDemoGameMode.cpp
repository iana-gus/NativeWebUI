// SPDX-License-Identifier: MIT

#include "NativeWebUIDemoGameMode.h"

#include "Blueprint/WidgetTree.h"
#include "Dom/JsonValue.h"
#include "GameFramework/PlayerController.h"
#include "NativeWebUIWidget.h"

TSharedRef<SWidget> UNativeWebUIDemoScreen::RebuildWidget()
{
	if (!Document)
	{
		Document = WidgetTree->ConstructWidget<UNativeWebUIWidget>();
		Document->DocumentPath = TEXT("UI/Demo.rml");
		Document->OnUIEvent.AddDynamic(this, &UNativeWebUIDemoScreen::HandleUIEvent);
		Document->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(86));
		Document->SetValue(TEXT("stamina"), MakeShared<FJsonValueNumber>(42));
		WidgetTree->RootWidget = Document;
	}
	return Super::RebuildWidget();
}

void UNativeWebUIDemoScreen::HandleUIEvent(const FString& EventName)
{
	if (EventName == TEXT("damage"))
	{
		const double Health = Document->GetValue(TEXT("health"))->AsNumber() - Document->GetValue(EventName)->AsNumber();
		Document->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(FMath::Max(0.0, Health)));
	}
}

void ANativeWebUIDemoGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		CreateWidget<UNativeWebUIDemoScreen>(Player)->AddToViewport();
		Player->SetShowMouseCursor(true);
		Player->SetInputMode(FInputModeGameAndUI());
	}
}
