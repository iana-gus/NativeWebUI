// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"

namespace NativeWebUI
{
	/**
	 * Registers a TrueType or OpenType font for the font-family property of every document. Path is a file path or a path such as
	 * "/Game/UI/Fonts/Title.ttf". Returns false if the font could not be loaded.
	 */
	NATIVEWEBUI_API bool LoadFont(const FString& Path, const FString& Family, bool bBold = false, bool bItalic = false);
}
