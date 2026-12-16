// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "NativeWebUIDemoScreen.generated.h"

/**
 * An empty user widget, as a Widget Blueprint would be, for tests that put a Native Web UI widget in it from C++. A widget component
 * needs a user widget; it cannot show a Native Web UI widget alone.
 */
UCLASS()
class UNativeWebUIDemoScreen : public UUserWidget
{
	GENERATED_BODY()
};
