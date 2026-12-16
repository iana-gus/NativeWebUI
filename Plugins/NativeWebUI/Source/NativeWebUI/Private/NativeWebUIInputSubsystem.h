// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "NativeWebUIInputSubsystem.generated.h"

class FNavigationConfig;
class UInputMappingContext;
class UNativeWebUIInputConfig;

/**
 * For each local player while a game runs: adds the input asset's mapping context to the player's Enhanced Input, and makes the
 * asset, with the player's keys, the player's Slate navigation config. Updates it when Enhanced Input rebuilds its mappings, as
 * after the player remaps a key. A focused Native Web UI widget with its own asset replaces the project's asset meanwhile.
 */
UCLASS()
class UNativeWebUIInputSubsystem final : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** Returns the subsystem of the local player that uses this Slate user, or null, as for editor tools. */
	static UNativeWebUIInputSubsystem* Find(int32 SlateUserIndex);

	/** The focused widget's asset, or else the one in Project Settings. Can be null. */
	const UNativeWebUIInputConfig* GetConfig() const;

	/** Called with a widget's own asset when it receives focus, and with null when it loses focus. */
	void SetWidgetConfig(const UNativeWebUIInputConfig* Config);

private:
	UFUNCTION()
	void Apply();

	/** Enhanced Input keeps mapping contexts with the player controller's input, so they are added again for a new controller. */
	void AddMappingContext(const UNativeWebUIInputConfig* Config);

	UPROPERTY()
	TObjectPtr<const UNativeWebUIInputConfig> ProjectConfig;

	UPROPERTY()
	TObjectPtr<const UNativeWebUIInputConfig> WidgetConfig;

	UPROPERTY()
	TArray<TObjectPtr<const UInputMappingContext>> AddedContexts;

	/** What this subsystem gave Slate, and what the player had before. */
	TSharedPtr<FNavigationConfig> Installed;
	TSharedPtr<FNavigationConfig> Previous;
};
