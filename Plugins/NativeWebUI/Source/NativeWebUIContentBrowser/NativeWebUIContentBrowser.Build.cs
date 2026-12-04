// SPDX-License-Identifier: MIT

using UnrealBuildTool;

/// <summary>
/// Editor only: shows markup, stylesheet and React component files in the Content Browser, creates Widget Blueprints from them,
/// and reloads them when they change.
/// </summary>
public class NativeWebUIContentBrowser : ModuleRules
{
	public NativeWebUIContentBrowser(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AssetRegistry", "AssetTools", "BlueprintGraph", "ContentBrowser", "ContentBrowserData", "ContentBrowserFileDataSource", "Core", "CoreUObject",
			"DirectoryWatcher", "Engine", "ImageCore", "Json", "NativeWebUI", "Projects", "Slate", "SlateCore", "ToolMenus", "UMG", "UMGEditor", "UnrealEd"
		});
	}
}
