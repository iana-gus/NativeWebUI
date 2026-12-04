// SPDX-License-Identifier: MIT

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Blueprint/WidgetTree.h"
#include "ContentBrowserDataMenuContexts.h"
#include "ContentBrowserDataSubsystem.h"
#include "ContentBrowserFileDataCore.h"
#include "ContentBrowserFileDataSource.h"
#include "Editor.h"
#include "IContentBrowserDataModule.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIWidget.h"
#include "Styling/SlateIconFinder.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

#define LOCTEXT_NAMESPACE "NativeWebUIContentBrowser"

/**
 * Lists .rml and .rcss files next to assets. They stay plain files: double-clicking opens the system's editor for that type,
 * and nothing is imported.
 */
class FNativeWebUIContentBrowserModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (GIsEditor && !IsRunningCommandlet())
		{
			FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FNativeWebUIContentBrowserModule::Register);
		}
	}

	virtual void ShutdownModule() override
	{
		FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
		UToolMenus::UnregisterOwner(this);
		DataSource.Reset();
	}

private:
	static ContentBrowserFileData::FFileActions MakeFileType(const TCHAR* Extension, const TCHAR* TypePath, const FText& Name,
		const FText& Description, FColor Color, const TCHAR* Template)
	{
		ContentBrowserFileData::FFileActions Type;
		Type.TypeExtension = Extension;
		Type.TypeName = FTopLevelAssetPath(TypePath); // Not a real class; the Content Browser only needs a unique name.
		Type.TypeDisplayName = Name;
		Type.TypeShortDescription = Name;
		Type.TypeFullDescription = Description;
		Type.DefaultNewFileName = TEXT("NewUI");
		Type.TypeColor = Color;
		Type.PassesFilter.BindStatic(&ContentBrowserFileData::FDefaultFileActions::ItemPassesFilter, true);
		Type.GetAttribute.BindStatic(&ContentBrowserFileData::FDefaultFileActions::GetItemAttribute);
		Type.Create.BindLambda([Template](const FName, const FString& FileName, const FStructOnScope&) {
			return FFileHelper::SaveStringToFile(Template, *FileName);
		});
		return Type;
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

		DataSource.Reset(NewObject<UContentBrowserFileDataSource>(GetTransientPackage(), "NativeWebUIData"));
		DataSource->Initialize(Config);
		DataSource->AddFileMount("/Game", FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()).LeftChop(1));
		for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPluginsWithContent())
		{
			if (Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project || Plugin->GetName() == TEXT("NativeWebUI"))
			{
				FString MountPath = Plugin->GetMountedAssetPath();
				MountPath.RemoveFromEnd(TEXT("/"));
				FString DiskPath = FPaths::ConvertRelativePathToFull(Plugin->GetContentDir());
				DiskPath.RemoveFromEnd(TEXT("/"));
				DataSource->AddFileMount(*MountPath, DiskPath);
			}
		}
		IContentBrowserDataModule::Get().GetSubsystem()->ActivateDataSource("NativeWebUIData");

		FToolMenuOwnerScoped MenuOwner(this);
		UToolMenus::Get()->ExtendMenu("ContentBrowser.ItemContextMenu.NativeWebUIData")
			->AddDynamicSection("NativeWebUIDynamic", FNewToolMenuDelegate::CreateStatic(&FNativeWebUIContentBrowserModule::AddMenuEntries));
	}

	TStrongObjectPtr<UContentBrowserFileDataSource> DataSource;
};

IMPLEMENT_MODULE(FNativeWebUIContentBrowserModule, NativeWebUIContentBrowser)

#undef LOCTEXT_NAMESPACE
