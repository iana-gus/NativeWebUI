// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "NativeWebUISettings.generated.h"

class UNativeWebUIInputConfig;

/** Samples per pixel for multisample anti-aliasing. There is no 2x: it leaves edges at 45 degrees in one direction as jagged as Off. */
UENUM()
enum class ENativeWebUIMultisampling : uint8
{
	Off = 1,
	MSAA4x = 4 UMETA(DisplayName = "4x MSAA"),
	MSAA8x = 8 UMETA(DisplayName = "8x MSAA"),
};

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

	/**
	 * Smooths the edges of elements that are rotated, skewed or turned in 3D. A document that shows any is drawn with this many samples
	 * per pixel, or as many as the graphics card can; documents without them are drawn as before. 8x draws thin lines at 45 degrees
	 * more evenly: copies of a line differ in weight by up to a quarter of a pixel, against three quarters at 4x and a whole pixel
	 * when Off. While such a document is drawn, it needs about 32 MB more GPU memory at 4x, or 64 MB at 8x, for 1920 by 1080 pixels,
	 * and more for filters and masks; Unreal reuses that memory once it is drawn. Applies from the next drawing.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendering")
	ENativeWebUIMultisampling SlantedEdgeAntiAliasing = ENativeWebUIMultisampling::MSAA4x;

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	virtual void PostInitProperties() override;
};
