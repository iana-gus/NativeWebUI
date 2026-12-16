// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "NativeWebUICanvas.h"

/** Geometry ready to draw. */
struct FNativeWebUIMesh
{
	TArray<FNativeWebUIVertex> Vertices;
	TArray<int32> Indices;
	/** True if texture coordinates repeat the texture. */
	bool bTiled = false;

	/**
	 * Fades curved and diagonal outlines over one pixel, because documents are drawn without multisampling.
	 * The fade is centred on the outline, so straight edges that lie on pixel boundaries stay sharp. Meshes made only of
	 * axis-aligned shapes are left unchanged.
	 */
	void SmoothOutlines();
};
