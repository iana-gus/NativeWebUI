// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "NativeWebUIPauseMenu.generated.h"

class ANativeWebUIDemoBeacon;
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
 *
 * Also guides the player to a beacon: each frame it gives the HUD the camera's heading and the beacon's bearing and distance,
 * which the HUD's compass shows. North is the world's X axis and east its Y axis.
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

	/** The beacon the compass points to, once the player has a pawn. */
	ANativeWebUIDemoBeacon* GetBeacon() const { return Beacon; }

	/** Within this distance, in centimetres, the player has reached the beacon and it moves to the next point. */
	static constexpr double ReachDistance = 400.0;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	void OpenPauseMenu();

	/** Finds or places the beacon, moves it on when reached, and gives the HUD the values its compass shows. */
	void UpdateNavigation();

	/** Puts the beacon at the next point around where the player started, on the ground if there is any. */
	void MoveBeacon();

	/** The HUD document, found once it is on screen. */
	UNativeWebUIWidget* FindHUD();

	UPROPERTY()
	TObjectPtr<ANativeWebUIDemoBeacon> Beacon;

	TWeakObjectPtr<UNativeWebUIWidget> HUD;
	double NextHUDSearch = 0.0;
	FVector Start = FVector::ZeroVector;
	int32 BeaconPoint = 0;

	/** What the HUD was last given, so that unchanged values are not sent again. */
	TMap<FString, double> SentValues;

	/** Kept, so that the menu remembers its settings. */
	UPROPERTY()
	TObjectPtr<UNativeWebUIPauseMenu> PauseMenu;
};
