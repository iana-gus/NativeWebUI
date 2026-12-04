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
		Document->OnElementClicked.AddDynamic(this, &UNativeWebUIDemoScreen::HandleElementClicked);
		Document->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(86));
		Document->SetValue(TEXT("stamina"), MakeShared<FJsonValueNumber>(42));
		Document->SetValue(TEXT("count"), MakeShared<FJsonValueNumber>(Count));
		WidgetTree->RootWidget = Document;
	}
	return Super::RebuildWidget();
}

void UNativeWebUIDemoScreen::HandleElementClicked(const FString& ElementId)
{
	if (ElementId == TEXT("increment"))
	{
		++Count;
	}
	else if (ElementId == TEXT("reset"))
	{
		Count = 0;
	}
	Document->SetValue(TEXT("count"), MakeShared<FJsonValueNumber>(Count));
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
