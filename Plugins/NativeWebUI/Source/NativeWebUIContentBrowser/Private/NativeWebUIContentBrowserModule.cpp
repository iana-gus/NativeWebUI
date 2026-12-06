// SPDX-License-Identifier: MIT

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Blueprint/WidgetTree.h"
#include "ContentBrowserDataMenuContexts.h"
#include "ContentBrowserDataSubsystem.h"
#include "ContentBrowserFileDataCore.h"
#include "ContentBrowserFileDataSource.h"
#include "Editor.h"
#include "GameDelegates.h"
#include "HAL/IConsoleManager.h"
#include "IContentBrowserDataModule.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIInputConfig.h"
#include "NativeWebUILiveReload.h"
#include "NativeWebUIWidget.h"
#include "Styling/SlateIconFinder.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

#define LOCTEXT_NAMESPACE "NativeWebUIContentBrowser"

namespace
{
	const TCHAR* ComponentTemplate = TEXT(R"(import { render } from "native-web-ui";

// To show this, add <script src="{FileName}.js"/> to a markup file's head and <div id="app"/> to its body.
function App() {
	return <p>Hello from React</p>;
}

render(<App />, "app");
)");

	const TCHAR* ScriptTemplate = TEXT(R"(// To run this, add <script src="{FileName}.js"/> to a markup file's head.
console.log("Hello from {FileName}");
)");
}

/**
 * Lists .rml, .rcss, .tsx and .js files next to assets. They stay plain files: double-clicking opens the system's editor for that type,
 * and nothing is imported.
 */
class FNativeWebUIContentBrowserModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Cooking runs as a commandlet, so this is added for it too.
		CookHandle = FGameDelegates::Get().GetModifyCookDelegate().AddStatic(&FNativeWebUIContentBrowserModule::AddInputConfigToCook);
		if (GIsEditor && !IsRunningCommandlet())
		{
			FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FNativeWebUIContentBrowserModule::Register);
		}
	}

	virtual void ShutdownModule() override
	{
		FGameDelegates::Get().GetModifyCookDelegate().Remove(CookHandle);
		FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
		UToolMenus::UnregisterOwner(this);
		LiveReload.Reset();
		DataSource.Reset();
	}

private:
	FDelegateHandle CookHandle;

	/** Project Settings refers to the input asset only by path, which the cooker does not follow by itself. */
	static void AddInputConfigToCook(TConstArrayView<const ITargetPlatform*>, TArray<FName>& PackagesToCook, TArray<FName>&)
	{
		const FSoftObjectPath& Path = GetDefault<UNativeWebUISettings>()->InputConfig.ToSoftObjectPath();
		if (!Path.IsNull())
		{
			PackagesToCook.AddUnique(Path.GetLongPackageFName());
		}
	}

	static ContentBrowserFileData::FFileActions MakeFileType(const TCHAR* Extension, const TCHAR* TypePath, const FText& Name,
		const FText& Description, FColor Color, const TCHAR* Template)
	{
		ContentBrowserFileData::FFileActions Type;
		Type.TypeExtension = Extension;
		Type.TypeName = FTopLevelAssetPath(TypePath); // Not a real class; the Content Browser only needs a unique name.
		NewFileLabels.Add(*(TEXT("CreateFile_") + Type.TypeName.GetAssetName().ToString()), Name);
		Type.TypeDisplayName = Name;
		Type.TypeShortDescription = Name;
		Type.TypeFullDescription = Description;
		Type.DefaultNewFileName = TEXT("NewUI");
		Type.TypeColor = Color;
		Type.PassesFilter.BindStatic(&ContentBrowserFileData::FDefaultFileActions::ItemPassesFilter, true);
		Type.GetAttribute.BindStatic(&ContentBrowserFileData::FDefaultFileActions::GetItemAttribute);
		Type.Create.BindLambda([Template](const FName, const FString& FileName, const FStructOnScope&) {
			return FFileHelper::SaveStringToFile(FString(Template).Replace(TEXT("{FileName}"), *FPaths::GetBaseFilename(FileName)), *FileName);
		});
		return Type;
	}

	/** Unreal adds the entries that create files under "Create File", at the bottom of the menu. This moves them to a submenu. */
	static void MoveNewFileEntries()
	{
		const FName SourceSection = "DynamicSection_DataSource_NativeWebUIData";
		UToolMenu* AddNewMenu = UToolMenus::Get()->ExtendMenu("ContentBrowser.AddNewContextMenu");
		if (const FToolMenuSection* Section = AddNewMenu->FindSection(SourceSection))
		{
			UToolMenus::Get()->RegisterMenu("NativeWebUI.NewFile")->Sections.Add(*Section);
			UToolMenus::Get()->RegisterMenu("ContentBrowser.AddNewContextMenu.NativeWebUI")
				->AddDynamicSection("Files", FNewToolMenuDelegate::CreateStatic(&FNativeWebUIContentBrowserModule::AddNewFileEntries));
			AddNewMenu->RemoveSection(SourceSection);
			AddNewMenu->AddDynamicSection("NativeWebUINewFile", FNewToolMenuDelegate::CreateStatic(&FNativeWebUIContentBrowserModule::AddNewFileMenu));
		}
	}

	/** Copies Unreal's entries, without the "Create" that it puts before each name. */
	static void AddNewFileEntries(UToolMenu* Menu)
	{
		FToolMenuSection& Section = Menu->AddSection("NativeWebUI", NewFileMenuName);
		const UToolMenu* Source = UToolMenus::Get()->GenerateMenu("NativeWebUI.NewFile", Menu->Context);
		for (const FToolMenuSection& SourceSection : Source->Sections)
		{
			for (FToolMenuEntry Entry : SourceSection.Blocks)
			{
				if (const FText* Label = NewFileLabels.Find(Entry.Name))
				{
					Entry.Label = *Label;
				}
				Section.AddEntry(Entry);
			}
		}
	}

	/** Adds the submenu below the asset categories, by using the name of their section. */
	static void AddNewFileMenu(UToolMenu* Menu)
	{
		const UToolMenu* Files = UToolMenus::Get()->GenerateMenu("ContentBrowser.AddNewContextMenu.NativeWebUI", Menu->Context);
		// Nothing can be created in some folders, such as those of C++ classes.
		if (Files->Sections.ContainsByPredicate([](const FToolMenuSection& Section) { return Section.Blocks.Num() > 0; }))
		{
			FToolMenuEntry& Entry = Menu->AddSection("ContentBrowserNewAdvancedAsset")
				.AddSubMenu("NativeWebUI", NewFileMenuName, FText::GetEmpty(), FNewToolMenuChoice());
			Entry.SubMenuData.Style.StyleName = "ContentBrowser.AddNewMenu";
		}
	}

	/** Creates a Widget Blueprint next to a markup file, showing that file, and opens it. */
	static void CreateWidgetBlueprint(const FString& DocumentPath)
	{
		FString PackageName;
		FString AssetName;
		FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get().CreateUniqueAssetName(
			FPaths::GetPath(DocumentPath) / (TEXT("WBP_") + FPaths::GetBaseFilename(DocumentPath)), FString(), PackageName, AssetName);

		UWidgetBlueprint* Blueprint = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(CreatePackage(*PackageName), *AssetName,
			BPTYPE_Normal, UUserWidget::StaticClass(), nullptr, NAME_None, /*bRegisterAndCompile=*/false);
		if (!Blueprint)
		{
			return;
		}
		UNativeWebUIWidget* Widget = Blueprint->WidgetTree->ConstructWidget<UNativeWebUIWidget>(UNativeWebUIWidget::StaticClass(), "WebUI");
		Widget->DocumentPath = DocumentPath;
		Blueprint->WidgetTree->RootWidget = Widget;
		Blueprint->OnVariableAdded(Widget->GetFName());

		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		Blueprint->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Blueprint);
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Blueprint);
	}

	static void AddMenuEntries(UToolMenu* Menu)
	{
		const UContentBrowserDataMenuContext_FileMenu* Context = Menu->FindContext<UContentBrowserDataMenuContext_FileMenu>();
		if (!Context || Context->SelectedItems.Num() != 1)
		{
			return;
		}
		const FString Path = Context->SelectedItems[0].GetInternalPath().ToString();
		if (FPaths::GetExtension(Path) == TEXT("rml"))
		{
			FToolMenuSection& Section = Menu->AddSection("NativeWebUI", LOCTEXT("MenuSection", "Native Web UI"), FToolMenuInsert(NAME_None, EToolMenuInsertType::First));
			Section.AddMenuEntry("CreateWidgetBlueprint", LOCTEXT("CreateWidgetBlueprint", "Create Widget Blueprint"),
				LOCTEXT("CreateWidgetBlueprintTip", "Creates a Widget Blueprint that shows this markup file."),
				FSlateIconFinder::FindIconForClass(UWidgetBlueprint::StaticClass()),
				FToolMenuExecuteAction::CreateLambda([Path](const FToolMenuContext&) { CreateWidgetBlueprint(Path); }));
		}
	}

	void Register()
	{
		ContentBrowserFileData::FDirectoryActions Directories;
		Directories.PassesFilter.BindStatic(&ContentBrowserFileData::FDefaultFileActions::ItemPassesFilter, false);
		Directories.GetAttribute.BindStatic(&ContentBrowserFileData::FDefaultFileActions::GetItemAttribute);

		ContentBrowserFileData::FFileConfigData Config;
		Config.SetDirectoryActions(Directories);
		Config.RegisterFileActions(MakeFileType(TEXT("rml"), TEXT("/Script/NativeWebUI.Markup"), LOCTEXT("Markup", "UI Markup"),
			LOCTEXT("MarkupDescription", "The structure of a Native Web UI screen"), FColor(227, 98, 52),
			TEXT("<rml>\n<head>\n\t<link type=\"text/rcss\" href=\"/NativeWebUI/Base.rcss\"/>\n</head>\n<body>\n</body>\n</rml>\n")));
		Config.RegisterFileActions(MakeFileType(TEXT("rcss"), TEXT("/Script/NativeWebUI.Stylesheet"), LOCTEXT("Stylesheet", "UI Stylesheet"),
			LOCTEXT("StylesheetDescription", "Styles for Native Web UI screens"), FColor(47, 111, 237), TEXT("")));
		Config.RegisterFileActions(MakeFileType(TEXT("tsx"), TEXT("/Script/NativeWebUI.Component"), LOCTEXT("Component", "React Component"),
			LOCTEXT("ComponentDescription", "Interactive parts of a Native Web UI screen. Saving one builds the script with the same name"), FColor(97, 218, 251),
			ComponentTemplate));
		Config.RegisterFileActions(MakeFileType(TEXT("js"), TEXT("/Script/NativeWebUI.Script"), LOCTEXT("Script", "UI Script"),
			LOCTEXT("ScriptDescription", "JavaScript for Native Web UI screens. A script built from a React component is replaced when that is saved"),
			FColor(247, 223, 30), ScriptTemplate));

		DataSource.Reset(NewObject<UContentBrowserFileDataSource>(GetTransientPackage(), "NativeWebUIData"));
		DataSource->Initialize(Config);
		LiveReload = MakeUnique<FNativeWebUILiveReload>();
		const auto AddDirectory = [this](FName MountPath, const FString& DiskPath) {
			DataSource->AddFileMount(MountPath, DiskPath);
			LiveReload->Watch(DiskPath);
		};
		AddDirectory("/Game", FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()).LeftChop(1));
		for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPluginsWithContent())
		{
			if (Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project || Plugin->GetName() == TEXT("NativeWebUI"))
			{
				FString MountPath = Plugin->GetMountedAssetPath();
				MountPath.RemoveFromEnd(TEXT("/"));
				FString DiskPath = FPaths::ConvertRelativePathToFull(Plugin->GetContentDir());
				DiskPath.RemoveFromEnd(TEXT("/"));
				AddDirectory(*MountPath, DiskPath);
			}
		}
		IContentBrowserDataModule::Get().GetSubsystem()->ActivateDataSource("NativeWebUIData");

		FToolMenuOwnerScoped MenuOwner(this);
		MoveNewFileEntries();
		UToolMenus::Get()->ExtendMenu("ContentBrowser.ItemContextMenu.NativeWebUIData")
			->AddDynamicSection("NativeWebUIDynamic", FNewToolMenuDelegate::CreateStatic(&FNativeWebUIContentBrowserModule::AddMenuEntries));

		// The inspector lives in the runtime module, which opens it with a console command in games too.
		UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools")->FindOrAddSection("Debug", LOCTEXT("DebugSection", "Debug")).AddMenuEntry(
			"NativeWebUIInspector", LOCTEXT("Inspector", "Native Web UI Inspector"),
			LOCTEXT("InspectorTip", "Shows the elements, styles, values and log of each Native Web UI widget. In a game, use the console command NativeWebUI.Inspector."),
			FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([] {
				if (IConsoleObject* Command = IConsoleManager::Get().FindConsoleObject(TEXT("NativeWebUI.Inspector")))
				{
					Command->AsCommand()->Execute({}, nullptr, *GLog);
				}
			})));
	}

	static inline const FText NewFileMenuName = LOCTEXT("NewFileMenu", "Web UI");
	static inline TMap<FName, FText> NewFileLabels;
	TStrongObjectPtr<UContentBrowserFileDataSource> DataSource;
	TUniquePtr<FNativeWebUILiveReload> LiveReload;
};

IMPLEMENT_MODULE(FNativeWebUIContentBrowserModule, NativeWebUIContentBrowser)

#undef LOCTEXT_NAMESPACE
