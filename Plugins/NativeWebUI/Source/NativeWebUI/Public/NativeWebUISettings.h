// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "NativeWebUISettings.generated.h"

class UNativeWebUIInputConfig;

/** Project Settings > Plugins > Native Web UI. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Native Web UI"))
class NATIVEWEBUI_API UNativeWebUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNativeWebUISettings();

	/**
	 * Keys and buttons for every widget while the game runs, including ordinary UMG widgets, since it becomes each player's Slate
	 * navigation config. A Native Web UI widget can use another asset. Empty keeps Unreal's defaults. It is cooked with the game.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UNativeWebUIInputConfig> DefaultInput;

	/**
	 * The longest a document's JavaScript may run at once, in seconds: a script file, an event handler, a timer, or the promise
	 * callbacks after one of them. A script that runs longer is stopped and an error is logged, so that a mistake such as an endless
	 * loop cannot freeze the game. The document and its other scripts keep working. 0 removes the limit.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Scripts", meta = (ClampMin = "0", Units = "s"))
	float ScriptTimeLimit = 1.f;

	/**
	 * The most memory one document's JavaScript may use, in megabytes. Beyond it, the script that asks for more fails with an
	 * "out of memory" error. A document with React components needs about 1 MB to start. Applies to documents loaded afterwards.
	 * 0 removes the limit.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Scripts", meta = (ClampMin = "0", DisplayName = "Script Memory Limit (MB)"))
	int32 ScriptMemoryLimit = 64;

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	virtual void PostInitProperties() override;
};
