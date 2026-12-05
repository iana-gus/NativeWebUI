// SPDX-License-Identifier: MIT

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "NativeWebUIPauseMenu.generated.h"

class UNativeWebUIWidget;

/** Shows Content/UI/PauseMenu. The game is paused, and receives no input, while this is on screen. */
UCLASS()
class UNativeWebUIPauseMenu : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	/** Closes the menu with the gamepad's menu button, which the document does not use. */
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	UFUNCTION()
	void HandleUIEvent(const FString& EventName);

	UPROPERTY()
	TObjectPtr<UNativeWebUIWidget> Document;
};

/** Opens the pause menu with Escape, P or the gamepad's menu button. In the editor, Escape ends the session instead. */
UCLASS()
class ANativeWebUIDemoPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void SetupInputComponent() override;

private:
	void OpenPauseMenu();

	/** Kept, so that the menu remembers its settings. */
	UPROPERTY()
	TObjectPtr<UNativeWebUIPauseMenu> PauseMenu;
};
