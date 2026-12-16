// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIDemoBeacon.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ANativeWebUIDemoBeacon::ANativeWebUIDemoBeacon()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(Cylinder.Object);
	Mesh->SetMaterial(0, Material.Object);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The cylinder is a metre tall and wide, around its centre. This makes it 8 metres tall, standing on the actor's location.
	Mesh->SetRelativeScale3D(FVector(0.6, 0.6, 8.0));
	Mesh->SetRelativeLocation(FVector(0.0, 0.0, 400.0));
}

void ANativeWebUIDemoBeacon::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Amber = Mesh->CreateDynamicMaterialInstance(0))
	{
		Amber->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.45f, 0.08f));
	}
}
