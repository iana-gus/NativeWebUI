// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderTransform.h"
#include "RmlUiIncludes.h"

class FSlateWindowElementList;
struct FGeometry;

/**
 * Draws RmlUi geometry as ordinary Slate elements.
 *
 * Supports geometry, textures, rectangular clipping and transforms. RmlUi's optional layer features (filters, box shadows,
 * shader gradients and rounded clip masks) are not implemented.
 */
class FNativeWebUIRenderer final : public Rml::RenderInterface
{
public:
	FNativeWebUIRenderer();
	virtual ~FNativeWebUIRenderer() override;

	/** Draws a context into a Slate element list and returns the highest layer used. */
	int32 Paint(Rml::Context& Context, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId,
		const FLinearColor& InTint, ESlateDrawEffect DrawEffects);

	virtual Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> Vertices, Rml::Span<const int> Indices) override;
	virtual void RenderGeometry(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, Rml::TextureHandle TextureHandle) override;
	virtual void ReleaseGeometry(Rml::CompiledGeometryHandle Handle) override;
	virtual Rml::TextureHandle LoadTexture(Rml::Vector2i& OutSize, const Rml::String& Source) override;
	virtual Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> Source, Rml::Vector2i Size) override;
	virtual void ReleaseTexture(Rml::TextureHandle Handle) override;
	virtual void EnableScissorRegion(bool bEnable) override;
	virtual void SetScissorRegion(Rml::Rectanglei Region) override;
	virtual void SetTransform(const Rml::Matrix4f* Transform) override;

private:
	struct FTexture;

	void Flush();

	TUniquePtr<FTexture> White;

	// State below is only meaningful while painting.
	FSlateWindowElementList* Elements = nullptr;
	int32 Layer = 0;
	FSlateRenderTransform PixelToWindow;
	FColor Tint = FColor::White;
	ESlateDrawEffect Effects = ESlateDrawEffect::None;
	bool bScissor = false;
	FSlateRect Scissor;
	TOptional<Rml::Matrix4f> ElementTransform;

	// Consecutive geometry sharing a texture and clip is merged into one Slate element.
	const FTexture* BatchTexture = nullptr;
	TArray<FSlateVertex> BatchVertices;
	TArray<SlateIndex> BatchIndices;
};
