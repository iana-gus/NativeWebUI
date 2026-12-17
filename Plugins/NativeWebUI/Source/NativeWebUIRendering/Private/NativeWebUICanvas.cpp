// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUICanvas.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "DynamicRHI.h"
#include "GlobalShader.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PipelineStateCache.h"
#include "PixelShaderUtils.h"
#include "RHIResourceUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderResource.h"
#include "RenderTargetPool.h"
#include "ShaderParameterStruct.h"

class FNativeWebUIRenderingModule final : public IModuleInterface
{
	virtual void StartupModule() override
	{
		AddShaderSourceDirectoryMapping(TEXT("/Plugin/NativeWebUI"),
			FPaths::Combine(IPluginManager::Get().FindPlugin(TEXT("NativeWebUI"))->GetBaseDir(), TEXT("Shaders")));
	}
};

IMPLEMENT_MODULE(FNativeWebUIRenderingModule, NativeWebUIRendering)

namespace
{
	constexpr EPixelFormat LayerFormat = PF_B8G8R8A8;
	/** Keeps the cost of a blur, which grows with its size, bearable. */
	constexpr float MaxBlurSigma = 100.0f;

	class FVertexDeclaration : public FRenderResource
	{
	public:
		virtual void InitRHI(FRHICommandListBase&) override
		{
			constexpr uint16 Stride = sizeof(FNativeWebUIVertex);
			Declaration = PipelineStateCache::GetOrCreateVertexDeclaration({
				FVertexElement(0, STRUCT_OFFSET(FNativeWebUIVertex, Position), VET_Float2, 0, Stride),
				FVertexElement(0, STRUCT_OFFSET(FNativeWebUIVertex, TexCoord), VET_Float2, 1, Stride),
				FVertexElement(0, STRUCT_OFFSET(FNativeWebUIVertex, Color), VET_Color, 2, Stride) });
		}
		virtual void ReleaseRHI() override { Declaration.SafeRelease(); }

		FVertexDeclarationRHIRef Declaration;
	};
	TGlobalResource<FVertexDeclaration> GVertexDeclaration;

	class FDrawVS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FDrawVS);
		SHADER_USE_PARAMETER_STRUCT(FDrawVS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER(FVector2f, InvTargetSize)
		END_SHADER_PARAMETER_STRUCT()
	};
	IMPLEMENT_GLOBAL_SHADER(FDrawVS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "DrawVS", SF_Vertex);

	class FDrawPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FDrawPS);
		SHADER_USE_PARAMETER_STRUCT(FDrawPS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_TEXTURE(Texture2D, FillTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, FillSampler)
			SHADER_PARAMETER(uint32, bLinearTexture)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, ClipTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, ClipSampler)
			SHADER_PARAMETER(FVector2f, InvClipSize)
			SHADER_PARAMETER(uint32, GradientType)
			SHADER_PARAMETER(uint32, bRepeating)
			SHADER_PARAMETER(float, GradientAngle)
			SHADER_PARAMETER(FVector2f, GradientStart)
			SHADER_PARAMETER(FVector2f, GradientEnd)
			SHADER_PARAMETER(uint32, NumStops)
			SHADER_PARAMETER_ARRAY(FVector4f, StopColors, [FNativeWebUIGradient::MaxStops])
			SHADER_PARAMETER_SCALAR_ARRAY(float, StopPositions, [FNativeWebUIGradient::MaxStops])
		END_SHADER_PARAMETER_STRUCT()

		static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Environment)
		{
			FGlobalShader::ModifyCompilationEnvironment(Parameters, Environment);
			Environment.SetDefine(TEXT("MAX_STOPS"), FNativeWebUIGradient::MaxStops);
		}
	};
	IMPLEMENT_GLOBAL_SHADER(FDrawPS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "DrawPS", SF_Pixel);

	BEGIN_SHADER_PARAMETER_STRUCT(FDrawParameters, )
		SHADER_PARAMETER_STRUCT_INCLUDE(FDrawVS::FParameters, VS)
		SHADER_PARAMETER_STRUCT_INCLUDE(FDrawPS::FParameters, PS)
		RDG_TEXTURE_ACCESS(SavedLayer, ERHIAccess::SRVGraphics)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()

	class FBlurPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlurPS);
		SHADER_USE_PARAMETER_STRUCT(FBlurPS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, SourceSampler)
			SHADER_PARAMETER(FVector2f, InvSourceSize)
			SHADER_PARAMETER(FVector4f, SourceBounds)
			SHADER_PARAMETER(FVector4f, Surroundings)
			SHADER_PARAMETER(FVector2f, Direction)
			SHADER_PARAMETER(float, Sigma)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()

		static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Environment)
		{
			FGlobalShader::ModifyCompilationEnvironment(Parameters, Environment);
			Environment.SetDefine(TEXT("MAX_BLUR_PIXELS"), 3.0f * MaxBlurSigma);
		}
	};
	IMPLEMENT_GLOBAL_SHADER(FBlurPS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "BlurPS", SF_Pixel);

	class FFilterPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FFilterPS);
		SHADER_USE_PARAMETER_STRUCT(FFilterPS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, SourceSampler)
			SHADER_PARAMETER(FVector2f, InvSourceSize)
			SHADER_PARAMETER(FVector4f, SourceBounds)
			SHADER_PARAMETER(FMatrix44f, Colors)
			SHADER_PARAMETER(FVector2f, Offset)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, MaskTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, MaskSampler)
			SHADER_PARAMETER(FVector2f, InvMaskSize)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()
	};
	IMPLEMENT_GLOBAL_SHADER(FFilterPS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "FilterPS", SF_Pixel);

	class FBlendPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlendPS);
		SHADER_USE_PARAMETER_STRUCT(FBlendPS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceTexture)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, ClipTexture)
			SHADER_PARAMETER_SAMPLER(SamplerState, ClipSampler)
			SHADER_PARAMETER(FVector2f, InvClipSize)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()
	};
	IMPLEMENT_GLOBAL_SHADER(FBlendPS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "BlendPS", SF_Pixel);

	class FFinishPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FFinishPS);
		SHADER_USE_PARAMETER_STRUCT(FFinishPS, FGlobalShader);
		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceTexture)
			SHADER_PARAMETER(FIntPoint, SourceSize)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()
	};
	IMPLEMENT_GLOBAL_SHADER(FFinishPS, "/Plugin/NativeWebUI/Private/NativeWebUI.usf", "FinishPS", SF_Pixel);

	FRHIBlendState* GetPremultipliedBlend()
	{
		return TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI();
	}

	FRHISamplerState* GetBilinearClamp()
	{
		return TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	}

	FRHISamplerState* GetPointClamp()
	{
		return TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	}

	FVector2f GetInverseSize(FRDGTextureRef Texture)
	{
		return FVector2f(1.0f, 1.0f) / FVector2f(Texture->Desc.Extent);
	}

	FRDGTextureRef CreateCleared(FRDGBuilder& GraphBuilder, const TCHAR* Name, FIntPoint Size, EPixelFormat Format, const FLinearColor& Color)
	{
		FRDGTextureRef Texture = GraphBuilder.CreateTexture(
			FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding(Color), TexCreate_RenderTargetable | TexCreate_ShaderResource), Name);
		AddClearRenderTargetPass(GraphBuilder, Texture, Color);
		return Texture;
	}
}

FNativeWebUICanvas::FNativeWebUICanvas(FRDGBuilder& InGraphBuilder, FIntPoint Size, int32 InNumSamples, TConstArrayView<FNativeWebUIVertex> Vertices,
	TConstArrayView<uint32> Indices)
	: GraphBuilder(InGraphBuilder)
	, NumSamples(InNumSamples)
	, NumVertices(Vertices.Num())
{
	ensure(NumSamples == GetSupportedSamples(NumSamples));
	if (!Indices.IsEmpty())
	{
		VertexBuffer = UE::RHIResourceUtils::CreateVertexBufferFromArray(GraphBuilder.RHICmdList, TEXT("NativeWebUI.Vertices"), EBufferUsageFlags::Volatile, Vertices);
		IndexBuffer = UE::RHIResourceUtils::CreateIndexBufferFromArray(GraphBuilder.RHICmdList, TEXT("NativeWebUI.Indices"), EBufferUsageFlags::Volatile, Indices);
	}
	PushLayer(Size);
	NoClip = CreateCleared(GraphBuilder, TEXT("NativeWebUI.NoClip"), FIntPoint(1, 1), LayerFormat, FLinearColor::White);
	Clip = NoClip;
	Mask = NoClip;
}

int32 FNativeWebUICanvas::GetSupportedSamples(int32 Requested)
{
	if (Requested <= 1 || !GDynamicRHI || !RHISupportsMSAA(GMaxRHIShaderPlatform) || !RHISupportsSeparateMSAAAndResolveTextures(GMaxRHIShaderPlatform))
	{
		return 1;
	}
	const uint32 Most = FMath::Min<uint32>(Requested, GDynamicRHI->RHIGetPlatformTextureMaxSampleCount());
	return Most > 1 ? 1 << FMath::FloorLog2(Most) : 1;
}

FNativeWebUICanvas::FTarget FNativeWebUICanvas::CreateTarget(const TCHAR* Name, const TCHAR* MultisampledName, FIntPoint Size, EPixelFormat Format,
	const FLinearColor& Color)
{
	FTarget Target;
	if (NumSamples == 1)
	{
		Target.Drawn = CreateCleared(GraphBuilder, Name, Size, Format, Color);
		Target.Resolved = Target.Drawn;
		return Target;
	}
	Target.Drawn = GraphBuilder.CreateTexture(
		FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding(Color), TexCreate_RenderTargetable, 1, NumSamples), MultisampledName);
	AddClearRenderTargetPass(GraphBuilder, Target.Drawn, Color);
	Target.Resolved = GraphBuilder.CreateTexture(
		FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding::None, TexCreate_ResolveTargetable | TexCreate_ShaderResource), Name);
	Target.bResolved = false;
	return Target;
}

FRDGTextureRef FNativeWebUICanvas::Resolve(FTarget& Target)
{
	if (!Target.bResolved)
	{
		// The render pass resolves its target when it ends, so the pass itself needs to do nothing.
		FRenderTargetParameters* Parameters = GraphBuilder.AllocParameters<FRenderTargetParameters>();
		Parameters->RenderTargets[0] = FRenderTargetBinding(Target.Drawn, Target.Resolved, ERenderTargetLoadAction::ELoad);
		GraphBuilder.AddPass(RDG_EVENT_NAME("NativeWebUI.Resolve"), Parameters, ERDGPassFlags::Raster, [](FRHICommandList&) {});
		Target.bResolved = true;
	}
	return Target.Resolved;
}

void FNativeWebUICanvas::DrawTriangles(const FNativeWebUIDraw& Draw, FTarget& InTarget, FRDGTextureRef InClip, FRHIBlendState* BlendState)
{
	const FRDGTextureRef Target = InTarget.Drawn;
	FIntRect Region = Draw.Region;
	Region.Clip(FIntRect(FIntPoint::ZeroValue, Target->Desc.Extent));
	if (Region.IsEmpty() || !ensure(Draw.NumIndices >= 0) || Draw.NumIndices == 0)
	{
		return;
	}

	FDrawParameters* Parameters = GraphBuilder.AllocParameters<FDrawParameters>();
	Parameters->VS.InvTargetSize = GetInverseSize(Target);
	FDrawPS::FParameters& PS = Parameters->PS;
	PS.FillTexture = GWhiteTexture->TextureRHI;
	PS.FillSampler = GetBilinearClamp();
	if (Draw.SavedLayer)
	{
		Parameters->SavedLayer = GraphBuilder.RegisterExternalTexture(*Draw.SavedLayer);
		PS.FillTexture = (*Draw.SavedLayer)->GetRHI();
	}
	else if (Draw.Texture)
	{
		// A texture that is still loading has no contents yet.
		PS.FillTexture = Draw.Texture->TextureRHI ? Draw.Texture->TextureRHI : GTransparentBlackTexture->TextureRHI;
		PS.FillSampler = Draw.bPixelated
			? Draw.bTiled ? TStaticSamplerState<SF_Point, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI() : GetPointClamp()
			: Draw.bTiled ? TStaticSamplerState<SF_Trilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI()
				: TStaticSamplerState<SF_Trilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	}
	PS.bLinearTexture = Draw.bLinearTexture;
	PS.ClipTexture = InClip;
	PS.ClipSampler = GetPointClamp();
	PS.InvClipSize = GetInverseSize(InClip);
	// The shader loops over the stops, so their number must be set even without a gradient.
	static const FNativeWebUIGradient NoGradient;
	const FNativeWebUIGradient& Gradient = Draw.Gradient ? *Draw.Gradient : NoGradient;
	PS.GradientType = static_cast<uint32>(Gradient.Type);
	PS.bRepeating = Gradient.bRepeating;
	PS.GradientAngle = Gradient.Angle;
	PS.GradientStart = Gradient.Start;
	PS.GradientEnd = Gradient.End;
	PS.NumStops = Gradient.Stops.Num();
	for (int32 Index = 0; Index < Gradient.Stops.Num(); ++Index)
	{
		GET_SCALAR_ARRAY_ELEMENT(PS.StopPositions, Index) = Gradient.Stops[Index].Key;
		PS.StopColors[Index] = Gradient.Stops[Index].Value;
	}
	Parameters->RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad);

	GraphBuilder.AddPass(RDG_EVENT_NAME("NativeWebUI"), Parameters, ERDGPassFlags::Raster,
		[Parameters, Region, BlendState, Size = Target->Desc.Extent, Vertices = VertexBuffer, Indices = IndexBuffer, NumVertices = NumVertices,
			FirstIndex = Draw.FirstIndex, NumIndices = Draw.NumIndices](FRHICommandList& RHICmdList)
		{
			FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
			const TShaderMapRef<FDrawVS> VertexShader(ShaderMap);
			const TShaderMapRef<FDrawPS> PixelShader(ShaderMap);

			FGraphicsPipelineStateInitializer PipelineState;
			RHICmdList.ApplyCachedRenderTargets(PipelineState);
			PipelineState.BoundShaderState.VertexDeclarationRHI = GVertexDeclaration.Declaration;
			PipelineState.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
			PipelineState.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
			PipelineState.BlendState = BlendState;
			PipelineState.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
			PipelineState.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
			PipelineState.PrimitiveType = PT_TriangleList;
			SetGraphicsPipelineState(RHICmdList, PipelineState, 0);
			SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), Parameters->VS);
			SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), Parameters->PS);

			RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, Size.X, Size.Y, 1.0f);
			RHICmdList.SetScissorRect(true, Region.Min.X, Region.Min.Y, Region.Max.X, Region.Max.Y);
			RHICmdList.SetStreamSource(0, Vertices, 0);
			RHICmdList.DrawIndexedPrimitive(Indices, 0, 0, NumVertices, FirstIndex, NumIndices / 3, 1);
			RHICmdList.SetScissorRect(false, 0, 0, 0, 0);
		});
	InTarget.bResolved = InTarget.Drawn == InTarget.Resolved;
}

void FNativeWebUICanvas::Draw(const FNativeWebUIDraw& Draw)
{
	DrawTriangles(Draw, Layers.Last(), Draw.bClip ? Clip : NoClip, GetPremultipliedBlend());
}

void FNativeWebUICanvas::DrawClip(const FNativeWebUIDraw& Draw, ENativeWebUIClip Operation)
{
	const bool bInverse = Operation == ENativeWebUIClip::SetInverse;
	FRDGTextureRef Previous = Operation == ENativeWebUIClip::Intersect ? Clip : NoClip;
	FTarget NewClip = CreateTarget(TEXT("NativeWebUI.Clip"), TEXT("NativeWebUI.MultisampledClip"), Layers.Last().Drawn->Desc.Extent, PF_R8,
		bInverse ? FLinearColor::White : FLinearColor::Transparent);
	DrawTriangles(Draw, NewClip, Previous, bInverse
		? TStaticBlendState<CW_RGBA, BO_Add, BF_Zero, BF_InverseSourceAlpha>::GetRHI()
		: GetPremultipliedBlend());
	// Resolved, the clip mask holds how much of each pixel the shape covers.
	Clip = Resolve(NewClip);
}

void FNativeWebUICanvas::PushLayer(FIntPoint Size)
{
	Layers.Add(CreateTarget(TEXT("NativeWebUI.Layer"), TEXT("NativeWebUI.MultisampledLayer"), Size, LayerFormat, FLinearColor::Transparent));
}

void FNativeWebUICanvas::PopLayer()
{
	Layers.Pop();
}

void FNativeWebUICanvas::DrawLayer(FRDGTextureRef Source, FTarget& Target, FIntRect Region, FRDGTextureRef InClip)
{
	FBlendPS::FParameters* Parameters = GraphBuilder.AllocParameters<FBlendPS::FParameters>();
	Parameters->SourceTexture = Source;
	Parameters->ClipTexture = InClip;
	Parameters->ClipSampler = GetPointClamp();
	Parameters->InvClipSize = GetInverseSize(InClip);
	Parameters->RenderTargets[0] = FRenderTargetBinding(Target.Drawn, ERenderTargetLoadAction::ELoad);
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("NativeWebUI.Blend"), TShaderMapRef<FBlendPS>(ShaderMap), Parameters, Region,
		GetPremultipliedBlend());
	Target.bResolved = Target.Drawn == Target.Resolved;
}

FRDGTextureRef FNativeWebUICanvas::ApplyFilter(const FNativeWebUIFilter& Filter, FRDGTextureRef Source, FIntRect Region, FColor Surroundings)
{
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Source->Desc.Extent, LayerFormat, FClearValueBinding::None,
		TexCreate_RenderTargetable | TexCreate_ShaderResource);
	const FVector4f SourceBounds(Region.Min.X + 0.5f, Region.Min.Y + 0.5f, Region.Max.X - 0.5f, Region.Max.Y - 0.5f);
	FRDGTextureRef Result = Source;

	// A blur on its own needs only the passes below.
	if (Filter.BlurSigma <= 0.0f || Filter.bShadow)
	{
		Result = GraphBuilder.CreateTexture(Desc, TEXT("NativeWebUI.Filter"));
		FRDGTextureRef MaskTexture = Filter.bMask ? Mask : NoClip;
		FFilterPS::FParameters* Parameters = GraphBuilder.AllocParameters<FFilterPS::FParameters>();
		Parameters->SourceTexture = Source;
		Parameters->SourceSampler = GetBilinearClamp();
		Parameters->InvSourceSize = GetInverseSize(Source);
		Parameters->SourceBounds = SourceBounds;
		Parameters->Colors = Filter.Colors;
		Parameters->Offset = Filter.Offset;
		Parameters->MaskTexture = MaskTexture;
		Parameters->MaskSampler = GetPointClamp();
		Parameters->InvMaskSize = GetInverseSize(MaskTexture);
		Parameters->RenderTargets[0] = FRenderTargetBinding(Result, ERenderTargetLoadAction::ENoAction);
		FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("NativeWebUI.Filter"), TShaderMapRef<FFilterPS>(ShaderMap), Parameters, Region);
	}

	for (const FVector2f Direction : { FVector2f(1.0f, 0.0f), FVector2f(0.0f, 1.0f) })
	{
		if (Filter.BlurSigma <= 0.0f)
		{
			break;
		}
		FRDGTextureRef Blurred = GraphBuilder.CreateTexture(Desc, TEXT("NativeWebUI.Blur"));
		FBlurPS::FParameters* Parameters = GraphBuilder.AllocParameters<FBlurPS::FParameters>();
		Parameters->SourceTexture = Result;
		Parameters->SourceSampler = GetBilinearClamp();
		Parameters->InvSourceSize = GetInverseSize(Result);
		Parameters->SourceBounds = SourceBounds;
		Parameters->Surroundings = FVector4f(Surroundings.ReinterpretAsLinear());
		Parameters->Direction = Direction;
		Parameters->Sigma = FMath::Min(Filter.BlurSigma, MaxBlurSigma);
		Parameters->RenderTargets[0] = FRenderTargetBinding(Blurred, ERenderTargetLoadAction::ENoAction);
		FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("NativeWebUI.Blur"), TShaderMapRef<FBlurPS>(ShaderMap), Parameters, Region);
		Result = Blurred;
	}

	if (Filter.bShadow)
	{
		FTarget Shadow{ Result, Result };
		DrawLayer(Source, Shadow, Region, NoClip);
	}
	return Result;
}

void FNativeWebUICanvas::Blend(int32 Source, int32 Destination, FIntRect Region, bool bClip, TConstArrayView<FNativeWebUIFilter> Filters, FColor Surroundings)
{
	FRDGTextureRef Result = Resolve(Layers[Source]);
	FTarget& Target = Layers[Destination];
	Region.Clip(FIntRect(FIntPoint::ZeroValue, Result->Desc.Extent));
	Region.Clip(FIntRect(FIntPoint::ZeroValue, Target.Drawn->Desc.Extent));
	if (Region.IsEmpty())
	{
		return;
	}
	for (const FNativeWebUIFilter& Filter : Filters)
	{
		Result = ApplyFilter(Filter, Result, Region, Surroundings);
	}
	DrawLayer(Result, Target, Region, bClip ? Clip : NoClip);
}

void FNativeWebUICanvas::SaveMask()
{
	Mask = Resolve(Layers.Last());
}

void FNativeWebUICanvas::SaveLayer(FIntRect Region, const FNativeWebUISavedLayer& Destination)
{
	const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Region.Size(), LayerFormat, FClearValueBinding::None,
		TexCreate_RenderTargetable | TexCreate_ShaderResource);
	*Destination = AllocatePooledTexture(Desc, TEXT("NativeWebUI.SavedLayer"));
	AddCopyTexturePass(GraphBuilder, Resolve(Layers.Last()), GraphBuilder.RegisterExternalTexture(*Destination), Region.Min, FIntPoint::ZeroValue,
		Region.Size());
}

void FNativeWebUICanvas::Finish(FRHITexture* Target)
{
	FRDGTextureRef TargetTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Target, TEXT("NativeWebUI.Document")));
	FFinishPS::FParameters* Parameters = GraphBuilder.AllocParameters<FFinishPS::FParameters>();
	Parameters->SourceTexture = Resolve(Layers[0]);
	Parameters->SourceSize = Parameters->SourceTexture->Desc.Extent;
	Parameters->RenderTargets[0] = FRenderTargetBinding(TargetTexture, ERenderTargetLoadAction::ENoAction);
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("NativeWebUI.Finish"), TShaderMapRef<FFinishPS>(ShaderMap), Parameters,
		FIntRect(FIntPoint::ZeroValue, TargetTexture->Desc.Extent));
}
