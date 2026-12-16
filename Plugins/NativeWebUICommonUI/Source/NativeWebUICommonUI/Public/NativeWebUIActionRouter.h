// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "Input/CommonUIActionRouterBase.h"

#include "NativeWebUIActionRouter.generated.h"

/**
 * CommonUI's action router, with an analog cursor that leaves the gamepad's accept button to a focused Native Web UI page
 * (TNativeWebUIAnalogCursor). CommonUI makes it in place of its own router.
 *
 * A game with its own router, which CommonUI makes instead, can derive that router from this one. Otherwise this one steps aside,
 * and the game's router makes the cursor itself.
 */
UCLASS()
class NATIVEWEBUICOMMONUI_API UNativeWebUIActionRouter : public UCommonUIActionRouterBase
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

protected:
	virtual TSharedRef<FCommonAnalogCursor> MakeAnalogCursor() const override;
};
