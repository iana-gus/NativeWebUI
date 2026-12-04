// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "ContentBrowserDataMenuContexts.h"
#include "ContentBrowserDataSubsystem.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "IContentBrowserDataModule.h"
#include "IContentBrowserSingleton.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIWidget.h"
#include "ObjectTools.h"
#include "SNativeWebUI.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditor.h"
#include "Widgets/SWindow.h"

namespace
{
	/** Saved for visual checks, like the other tests' screenshots. */
	void SaveScreenshot(const TSharedPtr<SWindow>& Window, const TCHAR* Name)
	{
		TArray<FColor> Pixels;
		FIntVector Size = FIntVector::ZeroValue;
		if (Window && FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size))
		{
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			FImageUtils::SaveImageByExtension(
				*(FPaths::ProjectSavedDir() / TEXT("NativeWebUI") / Name), FImageView(Pixels.GetData(), Size.X, Size.Y));
		}
	}

	FContentBrowserItem FindFile(FName InternalPath)
	{
		UContentBrowserDataSubsystem* Data = IContentBrowserDataModule::Get().GetSubsystem();
		return Data->GetItemAtPath(Data->ConvertInternalPathToVirtual(InternalPath), EContentBrowserItemTypeFilter::IncludeFiles);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIContentBrowserTest, "NativeWebUI.ContentBrowser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUIContentBrowserTest::RunTest(const FString&)
{
	FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().SyncBrowserToFolders({ TEXT("/Game/UI") });

	// Files are discovered in the background.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		TestTrue(TEXT("Base.rcss is listed"), FindFile("/NativeWebUI/Base.rcss").IsValid());
		const TArray<TSharedRef<SWindow>> Windows = FSlateApplication::Get().GetInteractiveTopLevelWindows();
		SaveScreenshot(Windows.Num() > 0 ? Windows[0].ToSharedPtr() : nullptr, TEXT("ContentBrowser.png"));
	}, 5.0f));
	return true;
}

/** Creates a Widget Blueprint from the demo's markup through the Content Browser menu, then changes its document in the designer. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUICreateWidgetBlueprintTest, "NativeWebUI.CreateWidgetBlueprint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUICreateWidgetBlueprintTest::RunTest(const FString&)
{
	const FString DocumentPath = TEXT("/Game/UI/Demo.rml");

	TArray<FString> Options;
	UNativeWebUIWidget* Defaults = GetMutableDefault<UNativeWebUIWidget>();
	Defaults->ProcessEvent(Defaults->FindFunctionChecked("GetDocumentOptions"), &Options);
	TestTrue(TEXT("The document can be picked from the list"), Options.Contains(DocumentPath));

	const TSharedRef<TWeakObjectPtr<UWidgetBlueprint>> Created = MakeShared<TWeakObjectPtr<UWidgetBlueprint>>();
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, DocumentPath, Created] {
		UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
		const TArray<UObject*> OpenBefore = Editors->GetAllEditedAssets();

		UContentBrowserDataMenuContext_FileMenu* Context = NewObject<UContentBrowserDataMenuContext_FileMenu>();
		Context->SelectedItems.Add(FindFile(*DocumentPath));
		const FToolMenuContext MenuContext(Context);
		UToolMenu* Menu = UToolMenus::Get()->GenerateMenu("ContentBrowser.ItemContextMenu.NativeWebUIData", MenuContext);
		FToolMenuSection* Section = Menu->FindSection("NativeWebUI");
		FToolMenuEntry* Entry = Section ? Section->FindEntry("CreateWidgetBlueprint") : nullptr;
		if (!TestNotNull(TEXT("Menu entry"), Entry) || !TestTrue(TEXT("Menu entry runs"), Entry->TryExecuteToolUIAction(MenuContext)))
		{
			return;
		}
		for (UObject* Asset : Editors->GetAllEditedAssets())
		{
			if (!OpenBefore.Contains(Asset) && Asset->IsA<UWidgetBlueprint>())
			{
				*Created = Cast<UWidgetBlueprint>(Asset);
			}
		}
		TestTrue(TEXT("The new Widget Blueprint is open"), Created->IsValid());
	}, 5.0f));

	// Give the designer time to build and draw its preview.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, DocumentPath, Created] {
		UWidgetBlueprint* Blueprint = Created->Get();
		if (!Blueprint)
		{
			return;
		}
		UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
		FWidgetBlueprintEditor* Editor = static_cast<FWidgetBlueprintEditor*>(Editors->FindEditorForAsset(Blueprint, false));
		SaveScreenshot(FSlateApplication::Get().FindWidgetWindow(Editor->GetToolkitHost()->GetParentWidget()), TEXT("WidgetBlueprint.png"));

		TestTrue(TEXT("Compiled"), Blueprint->Status == BS_UpToDate);
		UUserWidget* Preview = Editor->GetPreview();
		UNativeWebUIWidget* Widget = Preview ? Cast<UNativeWebUIWidget>(Preview->WidgetTree->RootWidget) : nullptr;
		if (TestNotNull(TEXT("Preview widget"), Widget) && TestTrue(TEXT("Preview is built"), Widget->GetCachedWidget().IsValid()))
		{
			TestEqual(TEXT("Document path"), Widget->DocumentPath, DocumentPath);
			const auto ShowsPanelWith = [Widget](const FString& Path) {
				Widget->DocumentPath = Path;
				FPropertyChangedEvent Event(FindFProperty<FProperty>(UNativeWebUIWidget::StaticClass(), "DocumentPath"));
				Widget->PostEditChangeProperty(Event);
				return StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget())->GetElementBounds(TEXT("panel")).IsSet();
			};
			TestFalse(TEXT("Clearing the path empties the preview"), ShowsPanelWith(FString()));
			TestTrue(TEXT("Setting the path updates the preview"), ShowsPanelWith(DocumentPath));
		}
		Editors->CloseAllEditorsForAsset(Blueprint);
		ObjectTools::ForceDeleteObjects({ Blueprint }, false);
	}, 3.0f));
	return true;
}

#endif
