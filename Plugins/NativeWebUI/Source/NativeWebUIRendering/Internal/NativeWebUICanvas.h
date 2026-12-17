// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "RHIFwd.h"
#include "RenderGraphDefinitions.h"
#include "RendererInterface.h"

class FTexture;

/** Positions are in physical pixels. Colours are premultiplied sRGB. */
struct FNativeWebUIVertex
{
	FVector2f Position;
	FVector2f TexCoord;
	FColor Color;
};

struct FNativeWebUIGradient
{
	enum class EType : uint32
	{
		None,
		Linear, // From Start to End.
		Radial, // Around Start, with a radius of End.
		Conic   // Around Start, beginning at Angle.
	};
	static constexpr int32 MaxStops = 16;

	EType Type = EType::None;
	bool bRepeating = false;
	float Angle = 0.0f;
	FVector2f Start = FVector2f::ZeroVector;
	FVector2f End = FVector2f::ZeroVector;
	TArray<TPair<float, FVector4f>> Stops;
};

/** A copy of part of a layer, kept for later frames. Created on the game thread, filled and used on the render thread. */
using FNativeWebUISavedLayer = TSharedPtr<TRefCountPtr<IPooledRenderTarget>>;

/** Triangles with the same appearance. */
struct FNativeWebUIDraw
{
	int32 FirstIndex = 0;
	int32 NumIndices = 0;
	FIntRect Region;
	bool bClip = false;
	/** At most one of these fills the triangles. Without any, they have their vertices' colours. */
	const FTexture* Texture = nullptr;
	FNativeWebUISavedLayer SavedLayer;
	TSharedPtr<const FNativeWebUIGradient> Gradient;
	/** True for imported textures, which have straight alpha and are read as linear colours. */
	bool bLinearTexture = false;
	/** True for textures that show their pixels when enlarged. */
	bool bPixelated = false;
	/** True to repeat the texture outside its bounds. */
	bool bTiled = false;
};

/** Changes a layer before it is blended: first its colours, then its position, then its sharpness. */
struct FNativeWebUIFilter
{
	/** Each row is what red, green, blue or alpha turns into. Applies to premultiplied colours. */
	FMatrix44f Colors = FMatrix44f::Identity;
	FVector2f Offset = FVector2f::ZeroVector;
	float BlurSigma = 0.0f;
	/** True to multiply by the alpha of the layer passed to SaveMask. */
	bool bMask = false;
	/** True to draw the unchanged layer on top. */
	bool bShadow = false;
};

enum class ENativeWebUIClip : uint8
{
	Set,
	SetInverse,
	Intersect
};

/**
 * Draws one document. Render thread only.
 *
 * Layers hold premultiplied sRGB, because browsers blend in sRGB. Each layer covers the pixels from the document's top left corner,
 * so a position is the same pixel in every layer.
 *
 * With more than one sample per pixel, triangles are drawn into multisampled layers and clip masks, which are resolved to one
 * sample per pixel whenever they are read: blended, saved, used as a mask or clip, or finished.
 */
class NATIVEWEBUIRENDERING_API FNativeWebUICanvas
{
public:
	/** NumSamples must be one that GetSupportedSamples returns. */
	FNativeWebUICanvas(FRDGBuilder& InGraphBuilder, FIntPoint Size, int32 InNumSamples, TConstArrayView<FNativeWebUIVertex> Vertices,
		TConstArrayView<uint32> Indices);

	/** The most samples per pixel, up to Requested, that this GPU can draw documents with. */
	static int32 GetSupportedSamples(int32 Requested);

	void Draw(const FNativeWebUIDraw& Draw);
	/** Changes the area that draws and blends with bClip are limited to. */
	void DrawClip(const FNativeWebUIDraw& Draw, ENativeWebUIClip Operation);

	void PushLayer(FIntPoint Size);
	void PopLayer();
	/**
	 * Draws one layer over another, after applying filters to it. Layers are numbered from 0, the document itself.
	 * A blur continues Surroundings into the region, or if that is transparent, the colours at the region's edge.
	 */
	void Blend(int32 Source, int32 Destination, FIntRect Region, bool bClip, TConstArrayView<FNativeWebUIFilter> Filters, FColor Surroundings);
	/** Makes the top layer the mask for filters, even after it is popped. */
	void SaveMask();
	void SaveLayer(FIntRect Region, const FNativeWebUISavedLayer& Destination);

	/** Copies the document to a texture that Slate can draw like any other: sRGB with straight alpha. */
	void Finish(FRHITexture* Target);

private:
	/** A texture to draw to, and the same with one sample per pixel. They are one texture without multisampling. */
	struct FTarget
	{
		FRDGTextureRef Drawn = nullptr;
		FRDGTextureRef Resolved = nullptr;
		/** False after drawing to a multisampled texture, until it is resolved. */
		bool bResolved = true;
	};

	FTarget CreateTarget(const TCHAR* Name, const TCHAR* MultisampledName, FIntPoint Size, EPixelFormat Format, const FLinearColor& Color);
	/** Returns the target with one sample per pixel, resolving it first if needed. */
	FRDGTextureRef Resolve(FTarget& Target);
	void DrawTriangles(const FNativeWebUIDraw& Draw, FTarget& Target, FRDGTextureRef InClip, FRHIBlendState* BlendState);
	void DrawLayer(FRDGTextureRef Source, FTarget& Target, FIntRect Region, FRDGTextureRef InClip);
	FRDGTextureRef ApplyFilter(const FNativeWebUIFilter& Filter, FRDGTextureRef Source, FIntRect Region, FColor Surroundings);

	FRDGBuilder& GraphBuilder;
	int32 NumSamples = 1;
	FBufferRHIRef VertexBuffer;
	FBufferRHIRef IndexBuffer;
	uint32 NumVertices = 0;
	TArray<FTarget> Layers;
	FRDGTextureRef NoClip;
	FRDGTextureRef Clip;
	FRDGTextureRef Mask;
};
