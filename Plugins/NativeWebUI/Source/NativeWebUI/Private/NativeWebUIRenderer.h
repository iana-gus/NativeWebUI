// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "NativeWebUICanvas.h"
#include "Rendering/RenderingCommon.h"
#include "RmlUiIncludes.h"

class FSlateWindowElementList;
class UTextureRenderTarget2D;
struct FGeometry;

/** Running totals since the program started, for NativeWebUI.Benchmark. */
struct FNativeWebUIRenderStats
{
	/** Game thread time in Paint, including recording. */
	double PaintSeconds = 0.0;
	double RecordSeconds = 0.0;
	uint64 NumRecordings = 0;
	/** Render thread time preparing the GPU work for recordings that changed the drawing. */
	double RenderThreadSeconds = 0.0;
	uint64 NumRenderThreadDraws = 0;
};

/**
 * Draws RmlUi contexts. Records what RmlUi draws, draws it on the render thread with FNativeWebUICanvas, and gives Slate the result
 * as a texture. A recording that matches the last one is not drawn again.
 */
class FNativeWebUIRenderer final : public Rml::RenderInterface
{
public:
	FNativeWebUIRenderer();
	virtual ~FNativeWebUIRenderer() override;

	/**
	 * Draws a context into a Slate element list and returns the highest layer used. Unless bMayHaveChanged, or the size or a texture
	 * changed, the context is not recorded again and Slate shows the last drawing.
	 */
	int32 Paint(Rml::Context& Context, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId,
		const FLinearColor& Tint, ESlateDrawEffect DrawEffects, bool bMayHaveChanged);
	/** Frees what Paint keeps for a context. */
	void Release(const Rml::Context& Context);
	/** How many times Paint has recorded a context, for tests. */
	uint64 GetNumRecordings() const { return NumRecordings; }
	/** A texture for RenderGeometry that shows a render target, which its owner draws. Release it with ReleaseTexture. */
	Rml::TextureHandle AddRenderTarget(UTextureRenderTarget2D& Target);
	/** Notes that a render target was drawn again, so that the documents that show it are drawn again too. */
	void MarkRenderTargetDrawn(Rml::TextureHandle Texture);
	/** Game thread only. The render thread's totals include only work that has finished. */
	FNativeWebUIRenderStats GetStats() const;

	virtual Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> Vertices, Rml::Span<const int> Indices) override;
	virtual void RenderGeometry(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, Rml::TextureHandle TextureHandle) override;
	virtual void ReleaseGeometry(Rml::CompiledGeometryHandle Handle) override;
	virtual Rml::TextureHandle LoadTexture(Rml::Vector2i& OutSize, const Rml::String& Source) override;
	virtual Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> Source, Rml::Vector2i Size) override;
	virtual void ReleaseTexture(Rml::TextureHandle Handle) override;
	virtual void EnableScissorRegion(bool bEnable) override;
	virtual void SetScissorRegion(Rml::Rectanglei Region) override;
	virtual void SetTransform(const Rml::Matrix4f* Transform) override;
	virtual void EnableClipMask(bool bEnable) override;
	virtual void RenderToClipMask(Rml::ClipMaskOperation Operation, Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation) override;
	virtual Rml::LayerHandle PushLayer() override;
	virtual void CompositeLayers(Rml::LayerHandle Source, Rml::LayerHandle Destination, Rml::BlendMode BlendMode,
		Rml::Span<const Rml::CompiledFilterHandle> Filters) override;
	virtual void PopLayer() override;
	virtual Rml::TextureHandle SaveLayerAsTexture() override;
	virtual Rml::CompiledFilterHandle SaveLayerAsMaskImage() override;
	virtual Rml::CompiledFilterHandle CompileFilter(const Rml::String& Name, const Rml::Dictionary& Parameters) override;
	virtual void ReleaseFilter(Rml::CompiledFilterHandle Filter) override;
	virtual Rml::CompiledShaderHandle CompileShader(const Rml::String& Name, const Rml::Dictionary& Parameters) override;
	virtual void RenderShader(Rml::CompiledShaderHandle Shader, Rml::CompiledGeometryHandle Geometry, Rml::Vector2f Translation,
		Rml::TextureHandle Texture) override;
	virtual void ReleaseShader(Rml::CompiledShaderHandle Shader) override;

private:
	uint64 NumRecordings = 0;

	struct FTexture;
	struct FTarget;
	using FCommand = TUniqueFunction<void(FNativeWebUICanvas&)>;

	/** Adds values that affect the picture to RecordingHash. */
	void AddToHash(TConstArrayView<uint64> Values);
	void AddMesh(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, bool bClipShape);
	/** Adds the triangles since the last call to the recording, with the current appearance. */
	void Flush();
	FNativeWebUIDraw TakeBatch();
	FIntRect GetRegion() const;

	TMap<const Rml::Context*, TUniquePtr<FTarget>> Targets;
	/** Changes whenever a texture or gradient is created or released, because a new one can have the address of an old one. */
	uint64 ResourceVersion = 0;

	// State below is only meaningful while painting.
	Rml::Context* PaintedContext = nullptr;
	TArray<FCommand> Commands;
	uint64 RecordingHash = 0;
	TArray<FNativeWebUIVertex> Vertices;
	TArray<uint32> Indices;
	FNativeWebUIDraw Batch;
	const FTexture* BatchTexture = nullptr;
	TOptional<FIntRect> Scissor;
	TOptional<Rml::Matrix4f> ElementTransform;
	/** Whether ElementTransform turns edges away from the axes: a rotation, skew or perspective other than by right angles. */
	bool bSlantedTransform = false;
	/** Whether the recording draws anything under such a transform, which is then drawn with multisampling. */
	bool bDrawsSlanted = false;
	/** Samples per pixel for the recording, from bDrawsSlanted and the project setting. */
	int32 NumSamples = 1;
	Rml::LayerHandle TopLayer = 0;

	/** The last triangles drawn outside an inverse clip mask. See CompositeLayers. */
	struct FInverseClipped
	{
		int32 Command;
		FNativeWebUIDraw Draw;
	};
	TOptional<FInverseClipped> InverseClipped;
	bool bInverseClip = false;
};
