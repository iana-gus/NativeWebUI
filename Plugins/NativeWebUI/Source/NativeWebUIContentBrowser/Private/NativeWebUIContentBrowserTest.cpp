// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "ContentBrowserDataMenuContexts.h"
#include "ContentBrowserDataSubsystem.h"
#include "ContentBrowserModule.h"
#include "Dom/JsonValue.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "IContentBrowserDataModule.h"
#include "IContentBrowserSingleton.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIWidget.h"
#include "ObjectTools.h"
#include "SNativeWebUI.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditor.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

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

	TSharedPtr<SWidget> FindText(const TSharedRef<SWidget>& Widget, const FString& Text)
	{
		if (Widget->GetType() == "STextBlock" && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == Text)
		{
			return Widget;
		}
		FChildren* Children = Widget->GetAllChildren();
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (const TSharedPtr<SWidget> Found = FindText(Children->GetChildAt(Index), Text))
			{
				return Found;
			}
		}
		return nullptr;
	}

	bool HasDemo(FAutomationTestBase& Test)
	{
		const bool bExists = FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("UI/HUD/HUD.rml"));
		if (!bExists)
		{
			Test.AddInfo(TEXT("Skipped, because this project does not have the demo HUD."));
		}
		return bExists;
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
	if (!HasDemo(*this))
	{
		return true;
	}
	FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().SyncBrowserToFolders({ TEXT("/Game/UI/HUD") });

	// Files are discovered in the background.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this] {
		TestTrue(TEXT("Base.rcss is listed"), FindFile("/NativeWebUI/Base.rcss").IsValid());
		TestTrue(TEXT("HUD.js is listed"), FindFile("/Game/UI/HUD/HUD.js").IsValid());
		const TArray<TSharedRef<SWindow>> Windows = FSlateApplication::Get().GetInteractiveTopLevelWindows();
		SaveScreenshot(Windows.Num() > 0 ? Windows[0].ToSharedPtr() : nullptr, TEXT("ContentBrowser.png"));
	}, 5.0f));
	return true;
}

/** Creates a React component and a script through the Content Browser's menu for new items. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUINewFileTest, "NativeWebUI.NewFile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUINewFileTest::RunTest(const FString&)
{
	UContentBrowserDataMenuContext_AddNewMenu* Context = NewObject<UContentBrowserDataMenuContext_AddNewMenu>();
	Context->SelectedPaths.Add(IContentBrowserDataModule::Get().GetSubsystem()->ConvertInternalPathToVirtual("/Game/UI"));
	Context->bContainsValidPackagePath = true;
	Context->OnBeginItemCreation.BindLambda([](const FContentBrowserItemDataTemporaryContext& Item) { Item.FinalizeItem(TEXT("NewFileTest")); });

	const FToolMenuContext MenuContext(Context);
	UToolMenu* Menu = UToolMenus::Get()->GenerateMenu("ContentBrowser.AddNewContextMenu", MenuContext);
	TestNull(TEXT("Section at the bottom"), Menu->FindSection("ContentBrowserCreateFile"));
	const FToolMenuSection* Categories = Menu->FindSection("ContentBrowserNewAdvancedAsset");
	if (!TestTrue(TEXT("Listed with the asset categories"), Categories && Categories->Blocks.Num() > 1 && Categories->FindEntry("NativeWebUI")))
	{
		return false;
	}
	// Menu entries can only be run from their widgets.
	TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(FVector2D(800, 900)).CreateTitleBar(false).FocusWhenFirstShown(false)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()[UToolMenus::Get()->GenerateWidget("ContentBrowser.AddNewContextMenu", MenuContext)]
		+ SHorizontalBox::Slot()[UToolMenus::Get()->GenerateWidget(UToolMenus::Get()->GenerateSubMenu(Menu, "NativeWebUI"))]
	];
	FSlateApplication::Get().AddWindow(Window);
	SaveScreenshot(Window, TEXT("NewFileMenu.png"));
	const auto Create = [&](const TCHAR* Entry, const TCHAR* Extension) {
		TSharedPtr<SWidget> Button = FindText(Window, Entry);
		while (Button && Button->GetType() != "SMenuEntryButton")
		{
			Button = Button->GetParentWidget();
		}
		if (TestTrue(Entry, Button.IsValid()))
		{
			StaticCastSharedPtr<SButton>(Button)->SimulateClick();
		}
		const FString File = FPaths::ProjectContentDir() / TEXT("UI/NewFileTest") + Extension;
		FString Source;
		TestTrue(TEXT("File created"), FFileHelper::LoadFileToString(Source, *File));
		TestTrue(TEXT("File explains how to use it"), Source.Contains(TEXT("src=\"NewFileTest.js\"")));
		IFileManager::Get().Delete(*File);
	};
	Create(TEXT("React Component"), TEXT(".tsx"));
	Create(TEXT("UI Script"), TEXT(".js"));
	FSlateApplication::Get().DestroyWindowImmediately(Window);
	return true;
}

/** Edits the files of a document that is on screen. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUILiveReloadTest, "NativeWebUI.LiveReload",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUILiveReloadTest::RunTest(const FString&)
{
	if (!FPaths::DirectoryExists(FPaths::ProjectDir() / TEXT("node_modules")))
	{
		AddInfo(TEXT("Skipped, because components can only be built once React is set up."));
		return true;
	}
	const auto Save = [](const TCHAR* Extension, const FString& Text) {
		FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectContentDir() / TEXT("UI/LiveReloadTest.") + Extension));
	};
	const auto SaveComponent = [Save](const TCHAR* Text) {
		Save(TEXT("tsx"), FString::Printf(TEXT("import { render, useValue } from \"native-web-ui\";\n")
			TEXT("function App() { return <p id=\"text\">%s {useValue(\"name\", \"\")}</p>; }\nrender(<App />, \"app\");\n"), Text));
	};
	const TSharedRef<TSharedPtr<SNativeWebUI>> Widget = MakeShared<TSharedPtr<SNativeWebUI>>();
	const auto Check = [this, Widget](const TCHAR* What, const TCHAR* Expected, float Width) {
		(*Widget)->Tick(FGeometry::MakeRoot(FVector2f(400, 200), FSlateLayoutTransform()), 0, 0);
		TestEqual(What, (*Widget)->GetElementMarkup(TEXT("text")), FString(Expected));
		const TOptional<FBox2f> Bounds = (*Widget)->GetElementBounds(TEXT("app"));
		TestEqual(FString(What) + TEXT(": width"), Bounds ? Bounds->GetSize().X : 0.0f, Width);
	};

	Save(TEXT("rcss"), TEXT("body, div, p { display: block; font-family: Roboto; } #app { width: 100px; }"));
	Save(TEXT("rml"), TEXT("<rml><head><link type=\"text/rcss\" href=\"LiveReloadTest.rcss\"/><script src=\"LiveReloadTest.js\"/></head><body><div id=\"app\"/></body></rml>"));
	SaveComponent(TEXT("Hello"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Widget, Check, SaveComponent] {
		*Widget = SNew(SNativeWebUI).DocumentPath(TEXT("/Game/UI/LiveReloadTest.rml"));
		(*Widget)->SetValue(TEXT("name"), MakeShared<FJsonValueString>(TEXT("Ann")));
		Check(TEXT("Built when created"), TEXT("Hello Ann"), 100);
		SaveComponent(TEXT("Goodbye"));
	}, 4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Check, Save] {
		Check(TEXT("Component changed, value kept"), TEXT("Goodbye Ann"), 100);
		Save(TEXT("rcss"), TEXT("body, div, p { display: block; font-family: Roboto; } #app { width: 200px; }"));
	}, 4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Check, SaveComponent] {
		Check(TEXT("Style changed"), TEXT("Goodbye Ann"), 200);
		AddExpectedMessagePlain(TEXT("LiveReloadTest.tsx(2,"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		SaveComponent(TEXT("{missing}"));
	}, 2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Widget, Check] {
		Check(TEXT("A mistake keeps the last working version"), TEXT("Goodbye Ann"), 200);
		Widget->Reset();
		for (const TCHAR* Extension : { TEXT("tsx"), TEXT("js"), TEXT("rml"), TEXT("rcss") })
		{
			IFileManager::Get().Delete(*(FPaths::ProjectContentDir() / TEXT("UI/LiveReloadTest.") + Extension));
		}
	}, 4.0f));
	return true;
}

/** Creates a Widget Blueprint from the HUD's markup through the Content Browser menu, then changes its document in the designer. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUICreateWidgetBlueprintTest, "NativeWebUI.CreateWidgetBlueprint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FNativeWebUICreateWidgetBlueprintTest::RunTest(const FString&)
{
	const FString DocumentPath = TEXT("/Game/UI/HUD/HUD.rml");
	if (!HasDemo(*this))
	{
		return true;
	}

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
			const auto ShowsHUDWith = [Widget](const FString& Path) {
				Widget->DocumentPath = Path;
				FPropertyChangedEvent Event(FindFProperty<FProperty>(UNativeWebUIWidget::StaticClass(), "DocumentPath"));
				Widget->PostEditChangeProperty(Event);
				return StaticCastSharedPtr<SNativeWebUI>(Widget->GetCachedWidget())->GetElementBounds(TEXT("app")).IsSet();
			};
			TestFalse(TEXT("Clearing the path empties the preview"), ShowsHUDWith(FString()));
			TestTrue(TEXT("Setting the path updates the preview"), ShowsHUDWith(DocumentPath));
		}
		Editors->CloseAllEditorsForAsset(Blueprint);
		ObjectTools::ForceDeleteObjects({ Blueprint }, false);
	}, 3.0f));
	return true;
}

#endif
