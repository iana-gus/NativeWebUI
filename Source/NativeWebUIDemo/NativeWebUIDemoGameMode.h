// SPDX-License-Identifier: MIT

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "NativeWebUIDemoGameMode.generated.h"

class UNativeWebUIWidget;

/** Shows Content/UI/Demo.rml and keeps a click counter in game code. */
UCLASS()
class UNativeWebUIDemoScreen : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleElementClicked(const FString& ElementId);

	UPROPERTY()
	TObjectPtr<UNativeWebUIWidget> Document;

	int32 Count = 0;
};

UCLASS()
class ANativeWebUIDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
};
