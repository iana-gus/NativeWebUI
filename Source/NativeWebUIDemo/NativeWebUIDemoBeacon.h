// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "NativeWebUIDemoBeacon.generated.h"

class UStaticMeshComponent;

/**
 * A tall amber pillar that the HUD's compass points to, with its distance. Place one in a level, or the player controller places
 * one near the start. Reaching it moves it on.
 */
UCLASS()
class ANativeWebUIDemoBeacon : public AActor
{
	GENERATED_BODY()

public:
	ANativeWebUIDemoBeacon();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Beacon")
	TObjectPtr<UStaticMeshComponent> Mesh;
};
