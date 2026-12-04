// SPDX-License-Identifier: MIT

#include "NativeWebUIRenderer.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Layout/Clipping.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "NativeWebUIMesh.h"
#include "NativeWebUIRuntime.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** RmlUi supplies premultiplied sRGB, while Slate blends straight alpha. */
	FColor Unpremultiply(uint8 R, uint8 G, uint8 B, uint8 A)
	{
		if (A == 0 || A == 255)
		{
			return FColor(R, G, B, A);
		}
		const auto Divide = [A](uint8 Value) { return static_cast<uint8>(FMath::Min(255, (Value * 255 + A / 2) / A)); };
		return FColor(Divide(R), Divide(G), Divide(B), A);
	}

	uint8 Multiply(uint8 A, uint8 B)
	{
		return static_cast<uint8>((A * B + 127) / 255);
	}
}

struct FNativeWebUIRenderer::FTexture
{
	explicit FTexture(UTexture2D* InTexture)
		: Texture(InTexture)
	{
		Brush.SetResourceObject(InTexture);
		Brush.ImageSize = FVector2f(InTexture->GetSizeX(), InTexture->GetSizeY());
	}

	static UTexture2D* Create(TConstArrayView64<uint8> Bgra, int32 Width, int32 Height, TextureAddress Address)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bgra);
		if (Texture)
		{
			Texture->SRGB = true;
			Texture->NeverStream = true;
			Texture->AddressX = Address;
			Texture->AddressY = Address;
			Texture->UpdateResource();
		}
		return Texture;
	}

	TStrongObjectPtr<UTexture2D> Texture;
	FSlateBrush Brush;
};

FNativeWebUIRenderer::FNativeWebUIRenderer() = default;
FNativeWebUIRenderer::~FNativeWebUIRenderer() = default;

int32 FNativeWebUIRenderer::Paint(Rml::Context& Context, const FGeometry& Geometry, FSlateWindowElementList& OutElements, int32 LayerId,
	const FLinearColor& InTint, ESlateDrawEffect DrawEffects)
{
	if (!White)
	{
		const uint8 Pixel[] = { 255, 255, 255, 255 };
		White = MakeUnique<FTexture>(FTexture::Create(TConstArrayView64<uint8>(Pixel, 4), 1, 1, TA_Clamp));
	}

	// RmlUi lays out in physical pixels. Snap the origin to a pixel so text stays sharp.
	const FSlateRenderTransform& LocalToWindow = Geometry.GetAccumulatedRenderTransform();
	const FVector2f Origin(LocalToWindow.GetTranslation());
	PixelToWindow = Concatenate(FSlateRenderTransform(1.0f / Geometry.Scale),
		FSlateRenderTransform(LocalToWindow.GetMatrix(), FVector2f(FMath::RoundToFloat(Origin.X), FMath::RoundToFloat(Origin.Y))));

	Elements = &OutElements;
	Layer = LayerId;
	Tint = InTint.ToFColorSRGB();
	Effects = DrawEffects;
	bScissor = false;
	ElementTransform.Reset();

	Context.Render();
	Flush();

	Elements = nullptr;
	return Layer;
}

void FNativeWebUIRenderer::Flush()
{
	if (BatchIndices.IsEmpty() || !Elements)
	{
		return;
	}

	if (bScissor)
	{
		const auto ToWindow = [this](float X, float Y) { return PixelToWindow.TransformPoint(FVector2f(X, Y)); };
		Elements->PushClip(FSlateClippingZone(ToWindow(Scissor.Left, Scissor.Top), ToWindow(Scissor.Right, Scissor.Top),
			ToWindow(Scissor.Left, Scissor.Bottom), ToWindow(Scissor.Right, Scissor.Bottom)));
	}

	FSlateDrawElement::MakeCustomVerts(
		*Elements, ++Layer, BatchTexture->Brush.GetRenderingResource(), BatchVertices, BatchIndices, nullptr, 0, 0, Effects);

	if (bScissor)
	{
		Elements->PopClip();
	}
	BatchVertices.Reset();
	BatchIndices.Reset();
}

Rml::CompiledGeometryHandle FNativeWebUIRenderer::CompileGeometry(Rml::Span<const Rml::Vertex> Vertices, Rml::Span<const int> Indices)
{
	FNativeWebUIMesh* Mesh = new FNativeWebUIMesh();
	Mesh->Vertices.Reserve(Vertices.size());
	for (const Rml::Vertex& Vertex : Vertices)
	{
		Mesh->Vertices.Add({ FVector2f(Vertex.position.x, Vertex.position.y), FVector2f(Vertex.tex_coord.x, Vertex.tex_coord.y),
			Unpremultiply(Vertex.colour.red, Vertex.colour.green, Vertex.colour.blue, Vertex.colour.alpha) });
	}
	Mesh->Indices.Append(Indices.data(), Indices.size());
	Mesh->SmoothOutlines();
	return reinterpret_cast<Rml::CompiledGeometryHandle>(Mesh);
}

void FNativeWebUIRenderer::RenderGeometry(Rml::CompiledGeometryHandle Handle, Rml::Vector2f Translation, Rml::TextureHandle TextureHandle)
{
	const FNativeWebUIMesh& Mesh = *reinterpret_cast<const FNativeWebUIMesh*>(Handle);
	const FTexture* Texture = TextureHandle ? reinterpret_cast<const FTexture*>(TextureHandle) : White.Get();
	if (Texture != BatchTexture)
	{
		Flush();
		BatchTexture = Texture;
	}

	const SlateIndex FirstVertex = static_cast<SlateIndex>(BatchVertices.Num());
	for (const FNativeWebUIMesh::FVertex& Vertex : Mesh.Vertices)
	{
		FVector2f Position = Vertex.Position + FVector2f(Translation.x, Translation.y);
		if (ElementTransform)
		{
			const Rml::Vector4f Transformed = *ElementTransform * Rml::Vector4f(Position.X, Position.Y, 0.0f, 1.0f);
			Position = FVector2f(Transformed.x, Transformed.y) / Transformed.w;
		}

		const FColor Color(Multiply(Vertex.Color.R, Tint.R), Multiply(Vertex.Color.G, Tint.G), Multiply(Vertex.Color.B, Tint.B),
			Multiply(Vertex.Color.A, Tint.A));
		BatchVertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
			PixelToWindow, Position, Vertex.TexCoord, Color));
	}
	for (const int32 Index : Mesh.Indices)
	{
		BatchIndices.Add(FirstVertex + static_cast<SlateIndex>(Index));
	}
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
	if (FPaths::GetExtension(Path).IsEmpty())
	{
		// "/Game/UI/T_Icon" refers to an imported texture asset.
		Texture = LoadObject<UTexture2D>(nullptr, *Path);
	}
	else if (FImageUtils::LoadImage(*FNativeWebUIRuntime::ResolvePath(Path), Image))
	{
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		Texture = FTexture::Create(Image.RawData, Image.SizeX, Image.SizeY, TA_Wrap);
	}

	if (!Texture)
	{
		return 0;
	}
	OutSize = Rml::Vector2i(Texture->GetSizeX(), Texture->GetSizeY());
	return reinterpret_cast<Rml::TextureHandle>(new FTexture(Texture));
}

Rml::TextureHandle FNativeWebUIRenderer::GenerateTexture(Rml::Span<const Rml::byte> Source, Rml::Vector2i Size)
{
	TArray64<uint8> Bgra;
	Bgra.SetNumUninitialized(Source.size());
	for (size_t Offset = 0; Offset < Source.size(); Offset += 4)
	{
		const FColor Color = Unpremultiply(Source[Offset], Source[Offset + 1], Source[Offset + 2], Source[Offset + 3]);
		Bgra[Offset] = Color.B;
		Bgra[Offset + 1] = Color.G;
		Bgra[Offset + 2] = Color.R;
		Bgra[Offset + 3] = Color.A;
	}
	UTexture2D* Texture = FTexture::Create(Bgra, Size.x, Size.y, TA_Clamp);
	return Texture ? reinterpret_cast<Rml::TextureHandle>(new FTexture(Texture)) : 0;
}

void FNativeWebUIRenderer::ReleaseTexture(Rml::TextureHandle Handle)
{
	const FTexture* Texture = reinterpret_cast<const FTexture*>(Handle);
	if (Texture == BatchTexture)
	{
		Flush();
		BatchTexture = nullptr;
	}
	delete Texture;
}

void FNativeWebUIRenderer::EnableScissorRegion(bool bEnable)
{
	if (bEnable != bScissor)
	{
		Flush();
		bScissor = bEnable;
	}
}

void FNativeWebUIRenderer::SetScissorRegion(Rml::Rectanglei Region)
{
	const FSlateRect NewScissor(Region.Left(), Region.Top(), Region.Right(), Region.Bottom());
	if (NewScissor != Scissor)
	{
		Flush();
		Scissor = NewScissor;
	}
}

void FNativeWebUIRenderer::SetTransform(const Rml::Matrix4f* Transform)
{
	ElementTransform = Transform ? TOptional<Rml::Matrix4f>(*Transform) : TOptional<Rml::Matrix4f>();
}
