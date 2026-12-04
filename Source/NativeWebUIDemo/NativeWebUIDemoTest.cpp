// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "NativeWebUIWidget.h"
#include "SNativeWebUI.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWindow.h"

namespace
{
	TSharedPtr<SNativeWebUI> FindDocument()
	{
		for (const UNativeWebUIWidget* Widget : TObjectRange<UNativeWebUIWidget>())
		{
			if (const TSharedPtr<SWidget> Slate = Widget->GetCachedWidget())
			{
				return StaticCastSharedPtr<SNativeWebUI>(Slate);
			}
		}
		return nullptr;
	}

	void SaveScreenshot(const TCHAR* Name)
	{
		TArray<FColor> Pixels;
		FIntVector Size;
		if (FSlateApplication::Get().TakeScreenshot(GEngine->GameViewport->GetWindow().ToSharedRef(), Pixels, Size))
		{
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			FImageUtils::SaveImageByExtension(
				*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI") / Name), FImageView(Pixels.GetData(), Size.X, Size.Y));
		}
	}
}

/** Clicks the demo's button through Slate. Run with -game, since it needs the demo screen in a game viewport. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIDemoTest, "NativeWebUIDemo.CountClicks",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIDemoTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		const TSharedPtr<SNativeWebUI> Document = FindDocument();
		if (!TestTrue(TEXT("Demo document is on screen"), Document.IsValid() && Document->GetElementBounds(TEXT("increment")).IsSet()))
		{
			return;
		}
		SaveScreenshot(TEXT("DemoBefore.png"));

		const FGeometry& Geometry = Document->GetTickSpaceGeometry();
		const FVector2f Center = Document->GetElementBounds(TEXT("increment"))->GetCenter() / Geometry.Scale;
		const FVector2D Position(Geometry.LocalToAbsolute(Center));
		FSlateApplication& Slate = FSlateApplication::Get();
		for (int32 Click = 0; Click < 3; ++Click)
		{
			const TSet<FKey> Pressed = { EKeys::LeftMouseButton };
			Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, Position, Position, Pressed, EKeys::LeftMouseButton, 0, FModifierKeysState()));
			Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, Position, Position, TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState()));
		}
	}, 3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		const TSharedPtr<SNativeWebUI> Document = FindDocument();
		TestEqual(TEXT("Counter text"), Document ? Document->GetElementMarkup(TEXT("count")) : FString(), FString(TEXT("3")));
		SaveScreenshot(TEXT("DemoAfter.png"));
	}, 1.0f));
	return true;
}

#endif
