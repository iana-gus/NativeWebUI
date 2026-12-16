// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NativeWebUIPauseMenu.h"

#include "NativeWebUIDemoGameMode.generated.h"

/** Parent of BP_WebGameMode, whose HUD class shows Content/UI/HUD/WBP_HUD. Adds the pause menu. */
UCLASS()
class ANativeWebUIDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANativeWebUIDemoGameMode() { PlayerControllerClass = ANativeWebUIDemoPlayerController::StaticClass(); }
};
