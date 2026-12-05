// SPDX-License-Identifier: MIT

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "NativeWebUIPauseMenu.generated.h"

class UInputAction;
class UInputMappingContext;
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

private:
	UFUNCTION()
	void HandleUIEvent(const FString& EventName);

	UPROPERTY()
	TObjectPtr<UNativeWebUIWidget> Document;
};

/**
 * Opens the pause menu with the Pause action: Escape, P or the gamepad's menu button in Content/Input/IMC_Game. In the editor,
 * Escape ends the session instead.
 */
UCLASS()
class ANativeWebUIDemoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANativeWebUIDemoPlayerController();

	/** Added to the player when the game starts. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void OpenPauseMenu();

	/** Kept, so that the menu remembers its settings. */
	UPROPERTY()
	TObjectPtr<UNativeWebUIPauseMenu> PauseMenu;
};
