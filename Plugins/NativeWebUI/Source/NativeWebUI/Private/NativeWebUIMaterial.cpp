// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIMaterial.h"

#include "Algo/AllOf.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialDomain.h"
#include "MaterialShared.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"
#include "Styling/SlateBrush.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"

/** What a material decorator keeps for one element. */
struct FNativeWebUIMaterialElement
{
	explicit FNativeWebUIMaterialElement(Rml::Element& InElement)
		: Element(InElement.GetObserverPtr())
	{
	}

	Rml::ObserverPtr<Rml::Element> Element;
	const Rml::Context* Context = nullptr;
	bool bAnimated = false;
	bool bDrawn = false;
	/** False in the editor while some of the material's shaders are missing, which Slate compiles when it first needs them. */
	bool bComplete = true;
	FIntPoint Size = FIntPoint::ZeroValue;
	TStrongObjectPtr<UMaterialInstanceDynamic> Instance;
	TStrongObjectPtr<UTextureRenderTarget2D> Target;
	FSlateBrush Brush;
	TSharedPtr<SImage> Image;
	Rml::TextureHandle Texture = 0;
	Rml::CompiledGeometryHandle Geometry = 0;
	/** The material- attributes last applied, to notice changes. */
	TArray<TPair<Rml::String, Rml::String>> Parameters;
};

namespace
{
	constexpr const char* ParameterPrefix = "material-";

	TArray<TPair<Rml::String, Rml::String>> GetParameters(Rml::Element& Element)
	{
		TArray<TPair<Rml::String, Rml::String>> Parameters;
		for (const auto& [Name, Value] : Element.GetAttributes())
		{
			if (Name.size() > strlen(ParameterPrefix) && Name.compare(0, strlen(ParameterPrefix), ParameterPrefix) == 0)
			{
				Parameters.Emplace(Name.substr(strlen(ParameterPrefix)), Value.Get<Rml::String>());
			}
		}
		Parameters.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
		return Parameters;
	}

	/** A number sets a scalar parameter. "#rrggbb" and "#rrggbbaa" are sRGB colours; three or four numbers are a linear colour. */
	void ApplyParameter(UMaterialInstanceDynamic& Instance, const FString& Name, const FString& Value)
	{
		const FString Trimmed = Value.TrimStartAndEnd();
		if (Trimmed.StartsWith(TEXT("#")))
		{
			Instance.SetVectorParameterValue(*Name, FLinearColor(FColor::FromHex(Trimmed)));
			return;
		}
		TArray<FString> Parts;
		Trimmed.Replace(TEXT(","), TEXT(" ")).ParseIntoArrayWS(Parts);
		if (Parts.Num() == 1 && FCString::IsNumeric(*Parts[0]))
		{
			Instance.SetScalarParameterValue(*Name, FCString::Atof(*Parts[0]));
		}
		else if ((Parts.Num() == 3 || Parts.Num() == 4) && Algo::AllOf(Parts, [](const FString& Part) { return FCString::IsNumeric(*Part); }))
		{
			Instance.SetVectorParameterValue(*Name, FLinearColor(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]),
				Parts.Num() == 4 ? FCString::Atof(*Parts[3]) : 1.0f));
		}
		else
		{
			FNativeWebUIRuntime::Report(ELogVerbosity::Warning, FString::Printf(
				TEXT("The material parameter %s%s has the value '%s', which is not a number or a colour."), *FromRml(ParameterPrefix), *Name, *Value));
		}
	}
}

class FNativeWebUIMaterialDecorator final : public Rml::Decorator
{
public:
	FNativeWebUIMaterialDecorator(FNativeWebUIMaterials& InOwner, UMaterialInterface& InMaterial, bool bInAnimated)
		: Owner(InOwner), Material(&InMaterial), bAnimated(bInAnimated)
	{
	}

	virtual Rml::DecoratorDataHandle GenerateElementData(Rml::Element* Element, Rml::BoxArea PaintArea) const override
	{
		const Rml::RenderBox Box = Element->GetRenderBox(PaintArea);
		const Rml::Vector2f FillSize = Box.GetFillSize();
		const FIntPoint Size(FMath::CeilToInt32(FillSize.x), FMath::CeilToInt32(FillSize.y));
		if (Size.X <= 0 || Size.Y <= 0 || !Element->GetContext())
		{
			return INVALID_DECORATORDATAHANDLE;
		}
		UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, true);
		if (!Target)
		{
			return INVALID_DECORATORDATAHANDLE;
		}

		FNativeWebUIMaterialElement* Data = new FNativeWebUIMaterialElement(*Element);
		Data->Context = Element->GetContext();
		Data->bAnimated = bAnimated;
		Data->Size = Size;
		Data->Instance.Reset(UMaterialInstanceDynamic::Create(Material.Get(), GetTransientPackage()));
		Data->Target.Reset(Target);
		Data->Brush.SetResourceObject(Data->Instance.Get());
		Data->Brush.ImageSize = FVector2D(Size);
		Data->Image = SNew(SImage).Image(&Data->Brush);

		FNativeWebUIRenderer& Renderer = Owner.Renderer;
		Data->Texture = Renderer.AddRenderTarget(*Target);
		// The background's shape follows border-radius. The texture covers the fill area.
		Rml::Mesh Mesh;
		const Rml::byte Alpha = static_cast<Rml::byte>(Element->GetComputedValues().opacity() * 255.0f);
		Rml::MeshUtilities::GenerateBackground(Mesh, Box, Rml::ColourbPremultiplied(Alpha, Alpha));
		const Rml::Vector2f Offset = Box.GetFillOffset();
		for (Rml::Vertex& Vertex : Mesh.vertices)
		{
			Vertex.tex_coord = (Vertex.position - Offset) / Rml::Vector2f(static_cast<float>(Size.X), static_cast<float>(Size.Y));
		}
		Data->Geometry = Renderer.CompileGeometry(Rml::Span<const Rml::Vertex>(Mesh.vertices.data(), Mesh.vertices.size()),
			Rml::Span<const int>(Mesh.indices.data(), Mesh.indices.size()));
		Owner.Elements.Add(Data);
		return reinterpret_cast<Rml::DecoratorDataHandle>(Data);
	}

	virtual void ReleaseElementData(Rml::DecoratorDataHandle Handle) const override
	{
		FNativeWebUIMaterialElement* Data = reinterpret_cast<FNativeWebUIMaterialElement*>(Handle);
		Owner.Elements.RemoveSingle(Data);
		Owner.Renderer.ReleaseGeometry(Data->Geometry);
		Owner.Renderer.ReleaseTexture(Data->Texture);
		delete Data;
	}

	virtual void RenderElement(Rml::Element* Element, Rml::DecoratorDataHandle Handle) const override
	{
		const FNativeWebUIMaterialElement* Data = reinterpret_cast<const FNativeWebUIMaterialElement*>(Handle);
		Owner.Renderer.RenderGeometry(Data->Geometry, Element->GetAbsoluteOffset(Rml::BoxArea::Border), Data->Texture);
	}

private:
	FNativeWebUIMaterials& Owner;
	TStrongObjectPtr<UMaterialInterface> Material;
	bool bAnimated;
};

class FNativeWebUIMaterialInstancer final : public Rml::DecoratorInstancer
{
public:
	explicit FNativeWebUIMaterialInstancer(FNativeWebUIMaterials& InOwner)
		: Owner(InOwner)
	{
		PathId = RegisterProperty("material", "").AddParser("string").GetId();
		ModeId = RegisterProperty("mode", "static").AddParser("keyword", "static, animated").GetId();
		RegisterShorthand("decorator", "material, mode", Rml::ShorthandType::FallThrough);
	}

	virtual Rml::SharedPtr<Rml::Decorator> InstanceDecorator(const Rml::String&, const Rml::PropertyDictionary& Properties,
		const Rml::DecoratorInstancerInterface&) override
	{
		const Rml::Property* Path = Properties.GetProperty(PathId);
		const Rml::Property* Mode = Properties.GetProperty(ModeId);
		FString AssetPath = Path ? FromRml(Path->Get<Rml::String>()).TrimStartAndEnd() : FString();
		// "/Game/UI/M_Frame" names the asset M_Frame in that package.
		if (!AssetPath.IsEmpty() && !AssetPath.Contains(TEXT(".")))
		{
			AssetPath += TEXT(".") + FPackageName::GetShortName(AssetPath);
		}
		UMaterialInterface* Material = AssetPath.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Material)
		{
			FNativeWebUIRuntime::Report(ELogVerbosity::Warning, FString::Printf(TEXT("Could not load the material '%s'."), *AssetPath));
			return nullptr;
		}
		if (!Material->GetMaterial() || Material->GetMaterial()->MaterialDomain != MD_UI)
		{
			FNativeWebUIRuntime::Report(ELogVerbosity::Warning, FString::Printf(
				TEXT("The material '%s' cannot be drawn, because its Material Domain is not User Interface."), *AssetPath));
			return nullptr;
		}
		return Rml::MakeShared<FNativeWebUIMaterialDecorator>(Owner, *Material, Mode && Mode->Get<int>() == 1);
	}

private:
	FNativeWebUIMaterials& Owner;
	Rml::PropertyId PathId;
	Rml::PropertyId ModeId;
};

FNativeWebUIMaterials::FNativeWebUIMaterials(FNativeWebUIRenderer& InRenderer)
	: Renderer(InRenderer)
	, Instancer(MakeUnique<FNativeWebUIMaterialInstancer>(*this))
{
	Rml::Factory::RegisterDecoratorInstancer("material", Instancer.Get());
	Ticker = FTSTicker::GetCoreTicker().AddTicker(TEXT("NativeWebUI.Materials"), 0.0f, [this](float) {
		Draw();
		return true;
	});
}

FNativeWebUIMaterials::~FNativeWebUIMaterials()
{
	FTSTicker::RemoveTicker(Ticker);
}

bool FNativeWebUIMaterials::Paint(const Rml::Context& Context)
{
	FPainted& Document = Painted.FindOrAdd(&Context);
	Document.Frame = GFrameCounter;
	const bool bMaterialsDrawn = Document.bMaterialsDrawn;
	Document.bMaterialsDrawn = false;
	return bMaterialsDrawn;
}

void FNativeWebUIMaterials::Draw()
{
	for (FNativeWebUIMaterialElement* Data : Elements)
	{
		Rml::Element* Element = Data->Element.get();
		FPainted* Document = Painted.Find(Data->Context);
		// A document that is not on screen, or that its widget component draws less often, keeps its textures as they are.
		if (!Element || !Document || Document->Frame + 2 < GFrameCounter)
		{
			continue;
		}
		TArray<TPair<Rml::String, Rml::String>> Parameters = GetParameters(*Element);
		const bool bNewParameters = Parameters != Data->Parameters;
		if (bNewParameters)
		{
			// Removed attributes return to the material's defaults.
			Data->Instance->ClearParameterValues();
			for (const TPair<Rml::String, Rml::String>& Parameter : Parameters)
			{
				ApplyParameter(*Data->Instance, FromRml(Parameter.Key), FromRml(Parameter.Value));
			}
			Data->Parameters = MoveTemp(Parameters);
		}
		if (!Data->bDrawn || bNewParameters || Data->bAnimated || !Data->bComplete)
		{
			DrawElement(*Data);
			Document->bMaterialsDrawn |= Data->bDrawn;
		}
	}
	// Forgets documents that no longer have materials, as they may be gone.
	for (auto It = Painted.CreateIterator(); It; ++It)
	{
		if (!Elements.ContainsByPredicate([&](const FNativeWebUIMaterialElement* Data) { return Data->Context == It.Key(); }))
		{
			It.RemoveCurrent();
		}
	}
}

void FNativeWebUIMaterials::DrawElement(FNativeWebUIMaterialElement& Data)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("NativeWebUI.DrawMaterial");
#if WITH_EDITOR
	// In the editor, shaders may still be compiling, and Slate draws nothing until they are ready. This tries again next frame.
	// Slate also compiles some shaders when it first draws a material, so that drawing may be empty: until all are there, the
	// material is drawn every frame. Cooked games have all their shaders.
	const FMaterialResource* Resource = Data.Instance->GetMaterialResource(GMaxRHIShaderPlatform);
	if (!Resource || !Resource->IsCompilationFinished())
	{
		return;
	}
	Data.bComplete = Resource->IsGameThreadShaderMapComplete();
#endif
	if (!WidgetRenderer)
	{
		// Gamma correction makes the texture hold sRGB colours, as the document does.
		WidgetRenderer = MakeUnique<FWidgetRenderer>(true, true);
	}
	if (!Data.bDrawn)
	{
		// A new texture is cleared when the scene next renders, which would erase a material that is drawn once. Clear it now.
		FTextureRenderTargetResource* TargetResource = Data.Target->GameThread_GetRenderTargetResource();
		ENQUEUE_RENDER_COMMAND(NativeWebUIClearMaterial)([TargetResource](FRHICommandListImmediate& RHICmdList) {
			TargetResource->FlushDeferredResourceUpdate(RHICmdList);
		});
	}
	WidgetRenderer->DrawWidget(Data.Target.Get(), Data.Image.ToSharedRef(), FVector2D(Data.Size), static_cast<float>(FApp::GetDeltaTime()));
	Data.bDrawn = true;
	Renderer.MarkRenderTargetDrawn(Data.Texture);
}
