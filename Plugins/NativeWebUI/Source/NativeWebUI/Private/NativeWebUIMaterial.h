// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "RmlUiIncludes.h"

class FNativeWebUIRenderer;
class FWidgetRenderer;
struct FNativeWebUIMaterialElement;

/**
 * decorator: material(/Game/UI/M_Frame) fills an element with a user-interface material. Slate draws the material into a texture as
 * large as the element, which the document then shows like an image, so clipping, filters and layers work as for any background.
 * Attributes named material-<parameter> set the material's parameters. A material marked animated is drawn again every frame;
 * others only when they appear, change size or get new parameters.
 */
class FNativeWebUIMaterials
{
public:
	explicit FNativeWebUIMaterials(FNativeWebUIRenderer& InRenderer);
	~FNativeWebUIMaterials();

	/**
	 * Draws the materials that are new, animated or have new parameters, in documents painted in the last frames. Slate cannot draw
	 * while it paints another widget, as it does in a widget component, so a ticker calls this once a frame, outside painting.
	 */
	void Draw();

	/**
	 * Notes that a document is being painted, and returns true if any of its materials were drawn since it last was, so that it must
	 * be recorded again. A material that appears is drawn on the next frame.
	 */
	bool Paint(const Rml::Context& Context);

private:
	friend class FNativeWebUIMaterialDecorator;

	void DrawElement(FNativeWebUIMaterialElement& Element);

	FNativeWebUIRenderer& Renderer;
	TUniquePtr<Rml::DecoratorInstancer> Instancer;
	TUniquePtr<FWidgetRenderer> WidgetRenderer;
	TArray<FNativeWebUIMaterialElement*> Elements;
	FTSTicker::FDelegateHandle Ticker;

	struct FPainted
	{
		uint64 Frame = 0;
		bool bMaterialsDrawn = false;
	};
	TMap<const Rml::Context*, FPainted> Painted;
};
