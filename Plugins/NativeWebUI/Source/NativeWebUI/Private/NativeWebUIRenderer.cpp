// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIRenderer.h"

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/IConsoleManager.h"
#include "Hash/CityHash.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "NativeWebUIMaterial.h"
#include "NativeWebUIMesh.h"
#include "NativeWebUIRuntime.h"
#include "NativeWebUISettings.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/ScopedTimers.h"
#include "RenderGraphBuilder.h"
#include "Rendering/DrawElements.h"
#include "RmlUi/Core/StyleSheetTypes.h"
#include "RenderingThread.h"
#include "Styling/SlateBrush.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include <atomic>

namespace
{
	/** The largest texture for an element with a box shadow, in pixels per side. Larger elements are distorted. */
	constexpr int32 MaxShadowSize = 4096;

	uint64 Pack(FIntPoint Point)
	{
		return static_cast<uint64>(static_cast<uint32>(Point.X)) << 32 | static_cast<uint32>(Point.Y);
	}
}

struct FNativeWebUIRenderer::FTexture
{
	/** Creates a texture from premultiplied sRGB. */
	static UTexture2D* Create(TConstArrayView64<uint8> Bgra, int32 Width, int32 Height)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bgra);
		if (Texture)
		{
			Texture->SRGB = false;
			Texture->NeverStream = true;
			Texture->UpdateResource();
		}
		return Texture;
	}

	/** One of these is set. */
	TStrongObjectPtr<UTexture2D> Texture;
	FNativeWebUISavedLayer SavedLayer;
	bool bIsAsset = false;
	/** Drawn by its owner, such as a material decorator, which counts each drawing in Version. */
	TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;
	uint64 Version = 0;
};

namespace
{
	/**
	 * An element whose backdrop-filter blurs. RmlUi blurs the document behind it; Slate blurs what was drawn behind the widget, such
	 * as the game. Positions are in the document's pixels.
	 */
	struct FBackdropBlur
	{
		FBox2f Box;
		/** Top left, top right, bottom right, bottom left. Zero for a transformed element, which is blurred in its bounding box. */
		FVector4f CornerRadius;
		/** What the element is clipped to by its ancestors, or Box. */
		FBox2f Clip;
		float Sigma = 0.0f;
	};

	/** The combined standard deviation of an element's backdrop blurs. Other backdrop filters only change the document. */
	float GetBackdropSigma(Rml::Element& Element)
	{
		const Rml::Property* Property = Element.GetProperty(Rml::PropertyId::BackdropFilter);
		const Rml::FiltersPtr Filters = Property && Property->unit == Rml::Unit::FILTER ? Property->Get<Rml::FiltersPtr>() : nullptr;
		if (!Filters)
		{
			return 0.0f;
		}
		float Variance = 0.0f;
		for (const Rml::FilterDeclaration& Filter : Filters->list)
		{
			if (Filter.type != "blur")
			{
				continue;
			}
			for (const auto& [Id, Value] : Filter.properties.GetProperties())
			{
				if (Rml::Any(Value.unit & Rml::Unit::LENGTH))
				{
					Variance += FMath::Square(Element.ResolveLength(Value.GetNumericValue()));
				}
			}
		}
		return FMath::Sqrt(Variance);
	}

	/** Opacity is applied to the blur's strength, as Slate's background blur does, so that a panel fading in blurs gradually. */
	void FindBackdropBlurs(Rml::Element& Element, float Opacity, TArray<FBackdropBlur>& OutBlurs)
	{
		const Rml::ComputedValues& Computed = Element.GetComputedValues();
		Opacity *= Computed.opacity();
		if (!Element.IsVisible() || Opacity <= 0.0f)
		{
			return;
		}
		Rml::Rectanglef Bounds;
		if (Computed.has_backdrop_filter() && Rml::ElementUtilities::GetBoundingBox(Bounds, &Element, Rml::BoxArea::Border))
		{
			FBackdropBlur Blur;
			Blur.Sigma = GetBackdropSigma(Element) * Opacity;
			Blur.Box = FBox2f(FVector2f(Bounds.Left(), Bounds.Top()), FVector2f(Bounds.Right(), Bounds.Bottom()));
			const Rml::Vector2f Size = Element.GetBox().GetSize(Rml::BoxArea::Border);
			if (FMath::IsNearlyEqual(Bounds.Width(), Size.x, 0.5f) && FMath::IsNearlyEqual(Bounds.Height(), Size.y, 0.5f))
			{
				const Rml::CornerSizes Radius = Computed.border_radius();
				Blur.CornerRadius = FVector4f(Radius[0], Radius[1], Radius[2], Radius[3]);
			}
			Rml::Rectanglei Clip;
			Blur.Clip = Rml::ElementUtilities::GetClippingRegion(&Element, Clip)
				? FBox2f(FVector2f(Clip.Left(), Clip.Top()), FVector2f(Clip.Right(), Clip.Bottom())).Overlap(Blur.Box)
				: Blur.Box;
			if (Blur.Sigma > 0.0f && Blur.Clip.GetArea() > 0.0f)
			{
				OutBlurs.Add(Blur);
			}
		}
		for (int32 Index = 0; Index < Element.GetNumChildren(); ++Index)
		{
			FindBackdropBlurs(*Element.GetChild(Index), Opacity, OutBlurs);
		}
	}

	/** Blurs what Slate drew behind a region, as SBackgroundBlur does. Sigma and positions are in window pixels. */
	void MakeBackdropBlur(FSlateWindowElementList& OutElements, int32 LayerId, const FSlateRenderTransform& ToWindow, const FBackdropBlur& Blur,
		float Sigma)
	{
		const auto Transform = [&ToWindow](const FBox2f& Box, TStaticArray<FVector2f, 4>& OutCorners)
		{
			OutCorners[0] = ToWindow.TransformPoint(Box.Min);
			OutCorners[1] = ToWindow.TransformPoint(FVector2f(Box.Max.X, Box.Min.Y));
			OutCorners[2] = ToWindow.TransformPoint(FVector2f(Box.Min.X, Box.Max.Y));
			OutCorners[3] = ToWindow.TransformPoint(Box.Max);
		};
		TStaticArray<FVector2f, 4> Corners;
		Transform(Blur.Box, Corners);
		const FBox2f Bounds(Corners.GetData(), 4);

		static const IConsoleVariable* MaxKernelSizeVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.BackgroundBlurMaxKernelSize"));
		static const IConsoleVariable* DownsampleVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.BackgroundBlurDownsample"));
		int32 KernelSize = FMath::RoundToInt32(Sigma * 3.0f);
		int32 Downsample = 0;
		if ((!DownsampleVariable || DownsampleVariable->GetInt() != 0) && KernelSize > 9)
		{
			Downsample = KernelSize >= 64 ? (KernelSize >= 96 ? 4 : 3) : 2;
			KernelSize /= Downsample;
		}
		KernelSize = FMath::Clamp(KernelSize | 1, 3, MaxKernelSizeVariable ? MaxKernelSizeVariable->GetInt() : 255);
		const FVector2f Size = Bounds.GetSize();
		const int32 Width = Downsample > 0 ? FMath::DivideAndRoundUp(FMath::RoundToInt32(Size.X), Downsample) : FMath::RoundToInt32(Size.X);
		const int32 Height = Downsample > 0 ? FMath::DivideAndRoundUp(FMath::RoundToInt32(Size.Y), Downsample) : FMath::RoundToInt32(Size.Y);
		if (Width <= 0 || Height <= 0)
		{
			return;
		}
		const float Scale = ToWindow.TransformVector(FVector2f(1.0f, 0.0f)).Size();
		const float Strength = FMath::Max(0.5f, Sigma) / FMath::Max(Downsample, 1);
		// Slate rounds the corners in the downsampled texture.
		const FVector4f CornerRadius = Blur.CornerRadius * Scale / FMath::Max(Downsample, 1);

		TStaticArray<FVector2f, 4> ClipCorners;
		Transform(Blur.Clip, ClipCorners);
		OutElements.PushClip(FSlateClippingZone(ClipCorners[0], ClipCorners[1], ClipCorners[2], ClipCorners[3]));
		FSlateDrawElement::MakePostProcessBlur(OutElements, LayerId, FPaintGeometry(Bounds.Min, Size, 1.0f),
			FVector4f(KernelSize, Strength, Width, Height), Downsample, CornerRadius);
		OutElements.PopClip();
	}
}

struct FNativeWebUIRenderer::FTarget
{
	FTarget()
		: Texture(NewObject<UTextureRenderTarget2D>())
	{
		Texture->RenderTargetFormat = RTF_RGBA8_SRGB;
		Texture->ClearColor = FLinearColor::Transparent;
		Brush.SetResourceObject(Texture.Get());
	}

	TStrongObjectPtr<UTextureRenderTarget2D> Texture;
	FSlateBrush Brush;
	uint64 DrawnHash = 0;

	/** Found when the document is recorded, and drawn every frame, since the game behind it changes. */
	TArray<FBackdropBlur> BackdropBlurs;

	/** What the last recording was made with. */
	FIntPoint RecordedSize = FIntPoint(-1, -1);
	const FTextureRenderTargetResource* RecordedResource = nullptr;
	uint64 RecordedResourceVersion = 0;
};

namespace
{
	double GPaintSeconds = 0.0;
	double GRecordSeconds = 0.0;
	std::atomic<uint64> GRenderThreadCycles = 0;
	std::atomic<uint64> GNumRenderThreadDraws = 0;

	TAutoConsoleVariable<bool> CVarRecordEveryFrame(TEXT("NativeWebUI.RecordEveryFrame"), false,
		TEXT("Records every document every frame, even when nothing in it changed. To check whether a screen that does not update is caused by skipping."));
}

FNativeWebUIRenderer::FNativeWebUIRenderer() = default;
FNativeWebUIRenderer::~FNativeWebUIRenderer() = default;

int32 FNativeWebUIRenderer::Paint(Rml::Context& Context, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId,
	const FLinearColor& Tint, ESlateDrawEffect DrawEffects, bool bMayHaveChanged)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Paint");
	FScopedDurationTimer PaintTimer(GPaintSeconds);
	const FIntPoint Size(Context.GetDimensions().x, Context.GetDimensions().y);
	TUniquePtr<FTarget>& Target = Targets.FindOrAdd(&Context);
	if (!Target)
	{
		Target = MakeUnique<FTarget>();
	}
	Target->Texture->ResizeTarget(Size.X, Size.Y);
	FTextureRenderTargetResource* Resource = Target->Texture->GameThread_GetRenderTargetResource();

	// Recording costs time on every frame, so it is skipped while nothing that affects the picture changed.
	// Materials drawn into their textures since the last paint must be recorded again.
	const bool bMaterialsDrawn = FNativeWebUIRuntime::Get()->GetMaterials().Paint(Context);
	const bool bRecord = bMayHaveChanged || bMaterialsDrawn || CVarRecordEveryFrame.GetValueOnGameThread() || Target->RecordedSize != Size
		|| Target->RecordedResource != Resource || Target->RecordedResourceVersion != ResourceVersion;
	if (bRecord)
	{
		// RmlUi's draw calls, recorded for the render thread.
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.Record");
		FScopedDurationTimer RecordTimer(GRecordSeconds);
		++NumRecordings;
		PaintedContext = &Context;
		bDrawsSlanted = false;
		Context.Render();
		Flush();
		PaintedContext = nullptr;
		// Multisampling smooths edges that are neither horizontal nor vertical. Others are smooth without it.
		NumSamples = bDrawsSlanted
			? FNativeWebUICanvas::GetSupportedSamples(static_cast<int32>(GetDefault<UNativeWebUISettings>()->SlantedEdgeAntiAliasing))
			: 1;
		Target->BackdropBlurs.Reset();
		if (FPlatformMisc::SupportsBackbufferSampling())
		{
			FindBackdropBlurs(*Context.GetRootElement(), 1.0f, Target->BackdropBlurs);
		}
		Target->RecordedSize = Size;
		Target->RecordedResource = Resource;
		Target->RecordedResourceVersion = ResourceVersion;

		AddToHash({ Pack(Size), reinterpret_cast<uint64>(Resource), ResourceVersion, static_cast<uint64>(NumSamples),
			CityHash64(reinterpret_cast<const char*>(Vertices.GetData()), Vertices.NumBytes()),
			CityHash64(reinterpret_cast<const char*>(Indices.GetData()), Indices.NumBytes()) });
	}
	if (bRecord && RecordingHash != Target->DrawnHash)
	{
		Target->DrawnHash = RecordingHash;
		ENQUEUE_RENDER_COMMAND(NativeWebUIPaint)(
			[Size, NumSamples = NumSamples, Resource, Commands = MoveTemp(Commands), Vertices = MoveTemp(Vertices), Indices = MoveTemp(Indices)](FRHICommandListImmediate& RHICmdList) mutable
			{
				// A new texture is cleared when the scene next renders, which would erase this drawing. Nothing draws it again
				// until the document changes, so clear it now instead.
				TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.RenderThread");
				const uint64 StartCycles = FPlatformTime::Cycles64();
				ON_SCOPE_EXIT
				{
					GRenderThreadCycles += FPlatformTime::Cycles64() - StartCycles;
					++GNumRenderThreadDraws;
				};
				Resource->FlushDeferredResourceUpdate(RHICmdList);
				FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("NativeWebUI"));
				FNativeWebUICanvas Canvas(GraphBuilder, Size, NumSamples, Vertices, Indices);
				for (FCommand& Command : Commands)
				{
					Command(Canvas);
				}
				Canvas.Finish(Resource->GetRenderTargetTexture());
				GraphBuilder.Execute();
			});
	}
	RecordingHash = 0;
	Commands.Reset();
	Vertices.Reset();
	Indices.Reset();
	Batch = FNativeWebUIDraw();
	BatchTexture = nullptr;

	// RmlUi lays out in physical pixels. Snap the origin to a pixel so text stays sharp.
	const FSlateRenderTransform& LocalToWindow = Geometry.GetAccumulatedRenderTransform();
	const FVector2f Origin(LocalToWindow.GetTranslation());
	const FSlateRenderTransform PixelToWindow = Concatenate(FSlateRenderTransform(1.0f / Geometry.Scale),
		FSlateRenderTransform(LocalToWindow.GetMatrix(), FVector2f(FMath::RoundToFloat(Origin.X), FMath::RoundToFloat(Origin.Y))));
	// The blurs go on a layer below the document, which is drawn over them.
	const float ToWindowScale = PixelToWindow.TransformVector(FVector2f(1.0f, 0.0f)).Size();
	for (const FBackdropBlur& Blur : Target->BackdropBlurs)
	{
		MakeBackdropBlur(OutElements, LayerId + 1, PixelToWindow, Blur, Blur.Sigma * ToWindowScale * Tint.A);
	}
	const int32 DocumentLayer = Target->BackdropBlurs.IsEmpty() ? LayerId + 1 : LayerId + 2;
	TArray<FSlateVertex> Corners;
	for (const FVector2f Corner : { FVector2f(0, 0), FVector2f(1, 0), FVector2f(1, 1), FVector2f(0, 1) })
	{
		Corners.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(PixelToWindow, Corner * FVector2f(Size), Corner, Tint.ToFColorSRGB()));
	}
	FSlateDrawElement::MakeCustomVerts(
		OutElements, DocumentLayer, Target->Brush.GetRenderingResource(), Corners, { 0, 1, 2, 0, 2, 3 }, nullptr, 0, 0, DrawEffects);
	return DocumentLayer;
}

Rml::TextureHandle FNativeWebUIRenderer::AddRenderTarget(UTextureRenderTarget2D& Target)
{
	FTexture* Texture = new FTexture();
	Texture->RenderTarget.Reset(&Target);
	return reinterpret_cast<Rml::TextureHandle>(Texture);
}

void FNativeWebUIRenderer::MarkRenderTargetDrawn(Rml::TextureHandle Texture)
{
	++reinterpret_cast<FTexture*>(Texture)->Version;
}

FNativeWebUIRenderStats FNativeWebUIRenderer::GetStats() const
{
	FNativeWebUIRenderStats Stats;
	Stats.PaintSeconds = GPaintSeconds;
	Stats.RecordSeconds = GRecordSeconds;
	Stats.NumRecordings = NumRecordings;
	Stats.RenderThreadSeconds = FPlatformTime::ToSeconds64(GRenderThreadCycles);
	Stats.NumRenderThreadDraws = GNumRenderThreadDraws;
	return Stats;
}

void FNativeWebUIRenderer::Release(const Rml::Context& Context)
{
	Targets.Remove(&Context);
}

void FNativeWebUIRenderer::AddToHash(TConstArrayView<uint64> Values)
{
	RecordingHash = CityHash64WithSeed(reinterpret_cast<const char*>(Values.GetData()), Values.NumBytes(), RecordingHash);
}

FIntRect FNativeWebUIRenderer::GetRegion() const
{
	return Scissor.Get(FIntRect(0, 0, MAX_int32, MAX_int32));
}

FNativeWebUIDraw FNativeWebUIRenderer::TakeBatch()
{
	FNativeWebUIDraw Draw = Batch;
	Draw.NumIndices = Indices.Num() - Batch.FirstIndex;
	Batch.FirstIndex = Indices.Num();
	return Draw;
}

void FNativeWebUIRenderer::Flush()
{
	if (Indices.Num() == Batch.FirstIndex)
	{
		return;
	}
	Batch.Region = GetRegion();
	const FNativeWebUIDraw Draw = TakeBatch();
	if (Draw.bClip && bInverseClip)
	{
		InverseClipped = FInverseClipped{ Commands.Num(), Draw };
	}
	// The number of loaded mips changes when a streamed texture becomes sharper.
	AddToHash({ Pack(Draw.Region.Min), Pack(Draw.Region.Max), static_cast<uint64>(Draw.FirstIndex), static_cast<uint64>(Draw.NumIndices), Draw.bClip,
		reinterpret_cast<uint64>(Draw.Texture), reinterpret_cast<uint64>(Draw.SavedLayer.Get()), reinterpret_cast<uint64>(Draw.Gradient.Get()),
		Draw.bTiled, BatchTexture && BatchTexture->Texture ? static_cast<uint64>(BatchTexture->Texture->GetNumResidentMips()) : 0,
		BatchTexture ? BatchTexture->Version : 0 });
	Commands.Add([Draw](FNativeWebUICanvas& Canvas) { Canvas.Draw(Draw); });
}

Rml::CompiledGeometryHandle FNativeWebUIRenderer::CompileGeometry(Rml::Span<const Rml::Vertex> InVertices, Rml::Span<const int> InIndices)
{
	FNativeWebUIMesh* Mesh = new FNativeWebUIMesh();
	Mesh->Vertices.Reserve(InVertices.size());
	for (const Rml::Vertex& Vertex : InVertices)
	{
		Mesh->Vertices.Add({ FVector2f(Vertex.position.x, Vertex.position.y), FVector2f(Vertex.tex_coord.x, Vertex.tex_coord.y),
			FColor(Vertex.colour.red, Vertex.colour.green, Vertex.colour.blue, Vertex.colour.alpha) });
		const FVector2f Outside = (Mesh->Vertices.Last().TexCoord - 0.5f).GetAbs();
		Mesh->bTiled |= Outside.GetMax() > 0.501f;
	}
	Mesh->Indices.Append(InIndices.data(), InIndices.size());
	Mesh->SmoothOutlines();
	return reinterpret_cast<Rml::CompiledGeometryHandle>(Mesh);
}

void FNativeWebUIRenderer::AddMesh(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, bool bClipShape)
{
	const FNativeWebUIMesh& Mesh = *reinterpret_cast<const FNativeWebUIMesh*>(Handle);
	const uint32 FirstVertex = Vertices.Num();
	bDrawsSlanted |= bSlantedTransform && ElementTransform.IsSet();
	for (FNativeWebUIVertex Vertex : Mesh.Vertices)
	{
		Vertex.Position += FVector2f(Translation.x, Translation.y);
		if (ElementTransform)
		{
			const Rml::Vector4f Transformed = *ElementTransform * Rml::Vector4f(Vertex.Position.X, Vertex.Position.Y, 0.0f, 1.0f);
			Vertex.Position = FVector2f(Transformed.x, Transformed.y) / Transformed.w;
		}
		if (bClipShape && Vertex.Color.A > 0)
		{
			Vertex.Color = FColor::White;
		}
		Vertices.Add(Vertex);
	}
	for (const int32 Index : Mesh.Indices)
	{
		Indices.Add(FirstVertex + Index);
	}
}

void FNativeWebUIRenderer::RenderGeometry(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, Rml::TextureHandle TextureHandle)
{
	const FTexture* Texture = reinterpret_cast<const FTexture*>(TextureHandle);
	const bool bTiled = reinterpret_cast<const FNativeWebUIMesh*>(Handle)->bTiled;
	if (Texture != BatchTexture || bTiled != Batch.bTiled || Batch.Gradient)
	{
		Flush();
		BatchTexture = Texture;
		Batch.Texture = !Texture ? nullptr
			: Texture->Texture ? Texture->Texture->GetResource()
			: Texture->RenderTarget ? Texture->RenderTarget->GetResource() : nullptr;
		Batch.SavedLayer = Texture ? Texture->SavedLayer : nullptr;
		Batch.bLinearTexture = Texture && Texture->bIsAsset;
		Batch.bPixelated = Batch.Texture && Texture->Texture && Texture->Texture->Filter == TF_Nearest;
		Batch.bTiled = bTiled;
		Batch.Gradient.Reset();
	}
	AddMesh(Handle, Translation, false);
}

void FNativeWebUIRenderer::ReleaseGeometry(Rml::CompiledGeometryHandle Handle)
{
	delete reinterpret_cast<FNativeWebUIMesh*>(Handle);
}

Rml::TextureHandle FNativeWebUIRenderer::LoadTexture(Rml::Vector2i& OutSize, const Rml::String& Source)
{
	const FString Path = FromRml(Source);
	UTexture2D* Texture = nullptr;

	FImage Image;
	const bool bIsAsset = FPaths::GetExtension(Path).IsEmpty();
	if (bIsAsset)
	{
		// "/Game/UI/T_Icon" refers to an imported texture asset.
		Texture = LoadObject<UTexture2D>(nullptr, *Path);
	}
	else if (FImageUtils::LoadImage(*FNativeWebUIRuntime::ResolvePath(Path), Image))
	{
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		for (FColor& Pixel : Image.AsBGRA8())
		{
			const auto Premultiply = [&Pixel](uint8 Value) { return static_cast<uint8>((Value * Pixel.A + 127) / 255); };
			Pixel = FColor(Premultiply(Pixel.R), Premultiply(Pixel.G), Premultiply(Pixel.B), Pixel.A);
		}
		Texture = FTexture::Create(Image.RawData, Image.SizeX, Image.SizeY);
	}

	if (!Texture)
	{
		return 0;
	}
	++ResourceVersion;
	OutSize = Rml::Vector2i(Texture->GetSizeX(), Texture->GetSizeY());
	return reinterpret_cast<Rml::TextureHandle>(new FTexture{ TStrongObjectPtr<UTexture2D>(Texture), nullptr, bIsAsset });
}

Rml::TextureHandle FNativeWebUIRenderer::GenerateTexture(Rml::Span<const Rml::byte> Source, Rml::Vector2i Size)
{
	TArray64<uint8> Bgra;
	Bgra.SetNumUninitialized(Source.size());
	for (size_t Offset = 0; Offset < Source.size(); Offset += 4)
	{
		Bgra[Offset] = Source[Offset + 2];
		Bgra[Offset + 1] = Source[Offset + 1];
		Bgra[Offset + 2] = Source[Offset];
		Bgra[Offset + 3] = Source[Offset + 3];
	}
	++ResourceVersion;
	UTexture2D* Texture = FTexture::Create(Bgra, Size.x, Size.y);
	return Texture ? reinterpret_cast<Rml::TextureHandle>(new FTexture{ TStrongObjectPtr<UTexture2D>(Texture) }) : 0;
}

void FNativeWebUIRenderer::ReleaseTexture(Rml::TextureHandle Handle)
{
	FTexture* Texture = reinterpret_cast<FTexture*>(Handle);
	if (Texture == BatchTexture)
	{
		Flush();
		BatchTexture = nullptr;
		Batch = FNativeWebUIDraw{ .FirstIndex = Batch.FirstIndex, .bClip = Batch.bClip };
	}
	++ResourceVersion;
	if (Texture->SavedLayer)
	{
		// The render thread owns the pool that the layer returns to.
		ENQUEUE_RENDER_COMMAND(NativeWebUIReleaseLayer)([Layer = MoveTemp(Texture->SavedLayer)](FRHICommandListImmediate&) mutable { Layer.Reset(); });
	}
	delete Texture;
}

void FNativeWebUIRenderer::EnableScissorRegion(bool bEnable)
{
	if (bEnable != Scissor.IsSet())
	{
		Flush();
		Scissor = bEnable ? FIntRect() : TOptional<FIntRect>();
	}
	if (bEnable && PaintedContext)
	{
		// RmlUi is about to limit the region to the viewport. That would squash the shadows of elements as wide as the screen, because
		// the region also sets the size of the texture that holds an element and its shadows.
		const Rml::Vector2i Size = PaintedContext->GetDimensions();
		PaintedContext->GetRenderManager().SetViewport({ FMath::Max(Size.x, MaxShadowSize), FMath::Max(Size.y, MaxShadowSize) });
	}
}

void FNativeWebUIRenderer::SetScissorRegion(Rml::Rectanglei Region)
{
	const FIntRect NewScissor(Region.Left(), Region.Top(), Region.Right(), Region.Bottom());
	if (!Scissor || NewScissor != *Scissor)
	{
		Flush();
		Scissor = NewScissor;
	}
}

void FNativeWebUIRenderer::SetTransform(const Rml::Matrix4f* Transform)
{
	ElementTransform = Transform ? TOptional<Rml::Matrix4f>(*Transform) : TOptional<Rml::Matrix4f>();
	bSlantedTransform = false;
	if (Transform)
	{
		// The picture of a step of one pixel along each axis. Perspective is slanted unless it scales the plane evenly.
		const Rml::Vector4f Origin = *Transform * Rml::Vector4f(0.0f, 0.0f, 0.0f, 1.0f);
		const Rml::Vector4f X = *Transform * Rml::Vector4f(1.0f, 0.0f, 0.0f, 1.0f);
		const Rml::Vector4f Y = *Transform * Rml::Vector4f(0.0f, 1.0f, 0.0f, 1.0f);
		const float MaxW = 1e-6f * FMath::Abs(Origin.w);
		if (FMath::Abs(X.w - Origin.w) > MaxW || FMath::Abs(Y.w - Origin.w) > MaxW)
		{
			bSlantedTransform = true;
		}
		else
		{
			const FVector2f DX = FVector2f(X.x - Origin.x, X.y - Origin.y).GetAbs();
			const FVector2f DY = FVector2f(Y.x - Origin.x, Y.y - Origin.y).GetAbs();
			// Turning by less than this moves an edge by a tenth of a pixel over a thousand.
			constexpr float MaxSlope = 1e-4f;
			const bool bKeepsAxes = DX.Y <= MaxSlope * DX.X && DY.X <= MaxSlope * DY.Y;
			const bool bSwapsAxes = DX.X <= MaxSlope * DX.Y && DY.Y <= MaxSlope * DY.X;
			bSlantedTransform = !bKeepsAxes && !bSwapsAxes;
		}
	}
}

void FNativeWebUIRenderer::EnableClipMask(bool bEnable)
{
	if (bEnable != Batch.bClip)
	{
		Flush();
		Batch.bClip = bEnable;
	}
}

void FNativeWebUIRenderer::RenderToClipMask(Rml::ClipMaskOperation Operation, Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation)
{
	Flush();
	AddMesh(Handle, Translation, true);
	const int32 NumIndices = TakeBatch().NumIndices;
	const FNativeWebUIDraw Shape{ .FirstIndex = Batch.FirstIndex - NumIndices, .NumIndices = NumIndices,
		.Region = FIntRect(0, 0, MAX_int32, MAX_int32) };
	const ENativeWebUIClip Clip = Operation == Rml::ClipMaskOperation::Set ? ENativeWebUIClip::Set
		: Operation == Rml::ClipMaskOperation::SetInverse ? ENativeWebUIClip::SetInverse : ENativeWebUIClip::Intersect;
	bInverseClip = Clip == ENativeWebUIClip::SetInverse;
	AddToHash({ 'Clip', static_cast<uint64>(Clip), static_cast<uint64>(Shape.FirstIndex), static_cast<uint64>(Shape.NumIndices) });
	Commands.Add([Shape, Clip](FNativeWebUICanvas& Canvas) { Canvas.DrawClip(Shape, Clip); });
}

Rml::LayerHandle FNativeWebUIRenderer::PushLayer()
{
	Flush();
	InverseClipped.Reset();
	const Rml::Vector2i ContextSize = PaintedContext->GetDimensions();
	FIntPoint Size(ContextSize.x, ContextSize.y);
	Size = Scissor ? Size.ComponentMax(Scissor->Max) : Size;
	AddToHash({ 'Push', Pack(Size) });
	Commands.Add([Size](FNativeWebUICanvas& Canvas) { Canvas.PushLayer(Size); });
	return ++TopLayer;
}

void FNativeWebUIRenderer::CompositeLayers(Rml::LayerHandle Source, Rml::LayerHandle Destination, Rml::BlendMode,
	Rml::Span<const Rml::CompiledFilterHandle> Filters)
{
	Flush();
	TArray<FNativeWebUIFilter> CopiedFilters;
	for (const Rml::CompiledFilterHandle Handle : Filters)
	{
		const FNativeWebUIFilter& Filter = CopiedFilters.Add_GetRef(*reinterpret_cast<const FNativeWebUIFilter*>(Handle));
		AddToHash({ CityHash64(reinterpret_cast<const char*>(&Filter.Colors), sizeof(Filter.Colors)), FMath::AsUInt(Filter.Offset.X),
			FMath::AsUInt(Filter.Offset.Y), FMath::AsUInt(Filter.BlurSigma), Filter.bMask, Filter.bShadow });
	}

	FColor Surroundings = FColor::Transparent;
	if (InverseClipped && CopiedFilters.Num() == 1 && CopiedFilters[0].BlurSigma > 0.0f && !CopiedFilters[0].bShadow)
	{
		// RmlUi clips a box shadow before blurring it as well as after, which leaves too little to blur next to the box. A browser
		// only clips it after blurring.
		FNativeWebUIDraw Draw = InverseClipped->Draw;
		if (bInverseClip)
		{
			Draw.bClip = false;
		}
		else
		{
			// For an inset shadow the clip mask is the hole in the shadow, which continues outside the box.
			Surroundings = Vertices[Indices[Draw.FirstIndex]].Color;
			const uint32 First = Vertices.Num();
			Draw.FirstIndex = Indices.Num();
			Draw.NumIndices = 6;
			const FBox2f Area(FVector2f(Draw.Region.Min), FVector2f(Draw.Region.Max));
			for (const FVector2f Corner : { Area.Min, FVector2f(Area.Max.X, Area.Min.Y), Area.Max, FVector2f(Area.Min.X, Area.Max.Y) })
			{
				Vertices.Add({ Corner, FVector2f::ZeroVector, Surroundings });
			}
			Indices.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
			Batch.FirstIndex = Indices.Num();
		}
		Commands[InverseClipped->Command] = [Draw](FNativeWebUICanvas& Canvas) { Canvas.Draw(Draw); };
		InverseClipped.Reset();
	}

	AddToHash({ 'Blnd', Source, Destination, Pack(GetRegion().Min), Pack(GetRegion().Max), Batch.bClip });
	Commands.Add([Source, Destination, Region = GetRegion(), bClip = Batch.bClip, Filters = MoveTemp(CopiedFilters), Surroundings](FNativeWebUICanvas& Canvas) {
		Canvas.Blend(Source, Destination, Region, bClip, Filters, Surroundings);
	});
}

void FNativeWebUIRenderer::PopLayer()
{
	Flush();
	InverseClipped.Reset();
	--TopLayer;
	AddToHash({ 'Pop' });
	Commands.Add([](FNativeWebUICanvas& Canvas) { Canvas.PopLayer(); });
}

Rml::TextureHandle FNativeWebUIRenderer::SaveLayerAsTexture()
{
	Flush();
	++ResourceVersion;
	FTexture* Texture = new FTexture{ nullptr, MakeShared<TRefCountPtr<IPooledRenderTarget>>() };
	Commands.Add([Region = GetRegion(), Destination = Texture->SavedLayer](FNativeWebUICanvas& Canvas) { Canvas.SaveLayer(Region, Destination); });
	return reinterpret_cast<Rml::TextureHandle>(Texture);
}

Rml::CompiledFilterHandle FNativeWebUIRenderer::SaveLayerAsMaskImage()
{
	// RmlUi blends with the mask before it saves another one.
	Flush();
	AddToHash({ 'Mask' });
	Commands.Add([](FNativeWebUICanvas& Canvas) { Canvas.SaveMask(); });
	return reinterpret_cast<Rml::CompiledFilterHandle>(new FNativeWebUIFilter{ .bMask = true });
}

Rml::CompiledFilterHandle FNativeWebUIRenderer::CompileFilter(const Rml::String& Name, const Rml::Dictionary& Parameters)
{
	FNativeWebUIFilter Filter;
	const float Value = FMath::Max(Rml::Get(Parameters, "value", 1.0f), 0.0f);
	const float Fraction = FMath::Min(Value, 1.0f);
	// The matrices are from the CSS Filter Effects specification.
	const FMatrix44f Identity = FMatrix44f::Identity;
	const FMatrix44f Gray(FPlane4f(0.213f, 0.213f, 0.213f, 0.0f), FPlane4f(0.715f, 0.715f, 0.715f, 0.0f), FPlane4f(0.072f, 0.072f, 0.072f, 0.0f),
		FPlane4f(0.0f, 0.0f, 0.0f, 1.0f));
	const auto ScaleAndAdd = [](float Scale, float Add) {
		return FMatrix44f(FPlane4f(Scale, 0.0f, 0.0f, 0.0f), FPlane4f(0.0f, Scale, 0.0f, 0.0f), FPlane4f(0.0f, 0.0f, Scale, 0.0f),
			FPlane4f(Add, Add, Add, 1.0f));
	};

	if (Name == "blur")
	{
		Filter.BlurSigma = Rml::Get(Parameters, "sigma", 0.0f);
	}
	else if (Name == "drop-shadow")
	{
		const Rml::Colourb Color = Rml::Get(Parameters, "color", Rml::Colourb());
		const Rml::Vector2f Offset = Rml::Get(Parameters, "offset", Rml::Vector2f(0.0f));
		const float Alpha = Color.alpha / 255.0f;
		const FPlane4f None(0.0f, 0.0f, 0.0f, 0.0f);
		Filter.Colors = FMatrix44f(None, None, None,
			FPlane4f(Color.red / 255.0f * Alpha, Color.green / 255.0f * Alpha, Color.blue / 255.0f * Alpha, Alpha));
		Filter.Offset = FVector2f(Offset.x, Offset.y);
		Filter.BlurSigma = Rml::Get(Parameters, "sigma", 0.0f);
		Filter.bShadow = true;
	}
	else if (Name == "brightness")
	{
		Filter.Colors = ScaleAndAdd(Value, 0.0f);
	}
	else if (Name == "contrast")
	{
		Filter.Colors = ScaleAndAdd(Value, 0.5f - 0.5f * Value);
	}
	else if (Name == "invert")
	{
		Filter.Colors = ScaleAndAdd(1.0f - 2.0f * Fraction, Fraction);
	}
	else if (Name == "opacity")
	{
		Filter.Colors = Identity * Fraction;
	}
	else if (Name == "grayscale")
	{
		Filter.Colors = Gray * Fraction + Identity * (1.0f - Fraction);
	}
	else if (Name == "saturate")
	{
		Filter.Colors = Gray * (1.0f - Value) + Identity * Value;
	}
	else if (Name == "sepia")
	{
		const FMatrix44f Sepia(FPlane4f(0.393f, 0.349f, 0.272f, 0.0f), FPlane4f(0.769f, 0.686f, 0.534f, 0.0f), FPlane4f(0.189f, 0.168f, 0.131f, 0.0f),
			FPlane4f(0.0f, 0.0f, 0.0f, 1.0f));
		Filter.Colors = Sepia * Fraction + Identity * (1.0f - Fraction);
	}
	else if (Name == "hue-rotate")
	{
		const float Angle = Rml::Get(Parameters, "value", 0.0f);
		const FMatrix44f Turn(FPlane4f(-0.213f, 0.143f, -0.787f, 0.0f), FPlane4f(-0.715f, 0.140f, 0.715f, 0.0f), FPlane4f(0.928f, -0.283f, 0.072f, 0.0f),
			FPlane4f(0.0f, 0.0f, 0.0f, 0.0f));
		Filter.Colors = Gray * (1.0f - FMath::Cos(Angle)) + Identity * FMath::Cos(Angle) + Turn * FMath::Sin(Angle);
	}
	else
	{
		return 0;
	}
	return reinterpret_cast<Rml::CompiledFilterHandle>(new FNativeWebUIFilter(Filter));
}

void FNativeWebUIRenderer::ReleaseFilter(Rml::CompiledFilterHandle Filter)
{
	delete reinterpret_cast<FNativeWebUIFilter*>(Filter);
}

Rml::CompiledShaderHandle FNativeWebUIRenderer::CompileShader(const Rml::String& Name, const Rml::Dictionary& Parameters)
{
	const auto GetVector = [&Parameters](const char* Key) {
		const Rml::Vector2f Value = Rml::Get(Parameters, Key, Rml::Vector2f(0.0f));
		return FVector2f(Value.x, Value.y);
	};
	++ResourceVersion;
	TSharedPtr<FNativeWebUIGradient> Gradient = MakeShared<FNativeWebUIGradient>();
	if (Name == "linear-gradient")
	{
		Gradient->Type = FNativeWebUIGradient::EType::Linear;
		Gradient->Start = GetVector("p0");
		Gradient->End = GetVector("p1");
	}
	else if (Name == "radial-gradient")
	{
		Gradient->Type = FNativeWebUIGradient::EType::Radial;
		Gradient->Start = GetVector("center");
		Gradient->End = GetVector("radius");
	}
	else if (Name == "conic-gradient")
	{
		Gradient->Type = FNativeWebUIGradient::EType::Conic;
		Gradient->Start = GetVector("center");
		Gradient->Angle = Rml::Get(Parameters, "angle", 0.0f);
	}
	else
	{
		return 0;
	}

	Gradient->bRepeating = Rml::Get(Parameters, "repeating", false);
	const auto Stops = Parameters.find("color_stop_list");
	if (Stops == Parameters.end() || Stops->second.GetType() != Rml::Variant::COLORSTOPLIST)
	{
		return 0;
	}
	for (const Rml::ColorStop& Stop : Stops->second.GetReference<Rml::ColorStopList>())
	{
		if (Gradient->Stops.Num() == FNativeWebUIGradient::MaxStops)
		{
			UE_LOG(LogNativeWebUI, Warning, TEXT("A gradient has more than %d colours. The rest are ignored."), FNativeWebUIGradient::MaxStops);
			break;
		}
		Gradient->Stops.Emplace(Stop.position.number, FVector4f(Stop.color.red, Stop.color.green, Stop.color.blue, Stop.color.alpha) / 255.0f);
	}
	return reinterpret_cast<Rml::CompiledShaderHandle>(new TSharedPtr<const FNativeWebUIGradient>(Gradient));
}

void FNativeWebUIRenderer::RenderShader(Rml::CompiledShaderHandle Shader, Rml::CompiledGeometryHandle Geometry, Rml::Vector2f Translation,
	Rml::TextureHandle)
{
	Flush();
	BatchTexture = nullptr;
	Batch = FNativeWebUIDraw{ .FirstIndex = Batch.FirstIndex, .bClip = Batch.bClip,
		.Gradient = *reinterpret_cast<const TSharedPtr<const FNativeWebUIGradient>*>(Shader) };
	AddMesh(Geometry, Translation, false);
}

void FNativeWebUIRenderer::ReleaseShader(Rml::CompiledShaderHandle Shader)
{
	++ResourceVersion;
	delete reinterpret_cast<TSharedPtr<const FNativeWebUIGradient>*>(Shader);
}
