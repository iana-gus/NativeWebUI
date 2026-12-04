// SPDX-License-Identifier: MIT

#include "NativeWebUIDemoGameMode.h"

#include "Blueprint/WidgetTree.h"
#include "GameFramework/PlayerController.h"
#include "NativeWebUIWidget.h"

TSharedRef<SWidget> UNativeWebUIDemoScreen::RebuildWidget()
{
	if (!Document)
	{
		Document = WidgetTree->ConstructWidget<UNativeWebUIWidget>();
		Document->DocumentPath = TEXT("UI/Demo.rml");
		Document->OnElementClicked.AddDynamic(this, &UNativeWebUIDemoScreen::HandleElementClicked);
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
	Document->SetElementText(TEXT("count"), FText::AsNumber(Count));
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
