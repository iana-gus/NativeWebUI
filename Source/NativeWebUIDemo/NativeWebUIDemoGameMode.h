// SPDX-License-Identifier: MIT

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "NativeWebUIDemoGameMode.generated.h"

class UNativeWebUIWidget;

/** Shows Content/UI/Demo.rml. Its buttons are React components in UI/Demo.tsx. */
UCLASS()
class UNativeWebUIDemoScreen : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleUIEvent(const FString& EventName);

	UPROPERTY()
	TObjectPtr<UNativeWebUIWidget> Document;
};

UCLASS()
class ANativeWebUIDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
};
