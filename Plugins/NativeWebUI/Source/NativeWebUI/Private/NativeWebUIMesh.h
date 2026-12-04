// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"

/** Geometry ready for Slate: positions in physical pixels and straight-alpha sRGB colours. */
struct FNativeWebUIMesh
{
	struct FVertex
	{
		FVector2f Position;
		FVector2f TexCoord;
		FColor Color;
	};

	TArray<FVertex> Vertices;
	TArray<int32> Indices;

	/**
	 * Fades curved and diagonal outlines over one pixel, because Slate draws without multisampling.
	 * The fade is centred on the outline, so straight edges that lie on pixel boundaries stay sharp. Meshes made only of
	 * axis-aligned shapes are left unchanged.
	 */
	void SmoothOutlines();
};
