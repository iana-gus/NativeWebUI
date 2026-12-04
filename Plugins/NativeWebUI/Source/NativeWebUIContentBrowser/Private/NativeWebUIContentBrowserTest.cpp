// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ContentBrowserDataSubsystem.h"
#include "ContentBrowserModule.h"
#include "Framework/Application/SlateApplication.h"
#include "IContentBrowserDataModule.h"
#include "IContentBrowserSingleton.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIContentBrowserTest, "NativeWebUI.ContentBrowser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIContentBrowserTest::RunTest(const FString&)
{
	FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().SyncBrowserToFolders({ TEXT("/Game/UI") });

	// Files are discovered in the background.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		UContentBrowserDataSubsystem* Data = IContentBrowserDataModule::Get().GetSubsystem();
		const FName Path = Data->ConvertInternalPathToVirtual(FName("/NativeWebUI/Base.rcss"));
		TestTrue(TEXT("Base.rcss is listed"), Data->GetItemAtPath(Path, EContentBrowserItemTypeFilter::IncludeFiles).IsValid());

		// Saved for visual checks, like the other tests' screenshots.
		TArray<FColor> Pixels;
		FIntVector Size = FIntVector::ZeroValue;
		const TArray<TSharedRef<SWindow>> Windows = FSlateApplication::Get().GetInteractiveTopLevelWindows();
		if (Windows.Num() > 0 && FSlateApplication::Get().TakeScreenshot(Windows[0], Pixels, Size))
		{
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			FImageUtils::SaveImageByExtension(
				*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI/ContentBrowser.png")), FImageView(Pixels.GetData(), Size.X, Size.Y));
		}
	}, 5.0f));
	return true;
}

#endif
