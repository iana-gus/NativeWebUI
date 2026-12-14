// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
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
	 * Draws the materials of a context that are new, animated or have new parameters. Returns true if it drew any. Game thread; call
	 * it before the context's recording is sent to the render thread.
	 */
	bool Draw(const Rml::Context& Context);

private:
	friend class FNativeWebUIMaterialDecorator;

	void DrawElement(FNativeWebUIMaterialElement& Element);

	FNativeWebUIRenderer& Renderer;
	TUniquePtr<Rml::DecoratorInstancer> Instancer;
	TUniquePtr<FWidgetRenderer> WidgetRenderer;
	TArray<FNativeWebUIMaterialElement*> Elements;
};
