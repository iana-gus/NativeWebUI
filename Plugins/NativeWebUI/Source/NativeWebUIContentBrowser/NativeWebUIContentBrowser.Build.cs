// SPDX-License-Identifier: MIT

using UnrealBuildTool;

/// <summary>
/// Editor only: shows markup and stylesheet files in the Content Browser.
/// </summary>
public class NativeWebUIContentBrowser : ModuleRules
{
	public NativeWebUIContentBrowser(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ContentBrowser", "ContentBrowserData", "ContentBrowserFileDataSource", "Core", "CoreUObject", "Engine", "ImageCore",
			"Projects", "Slate", "SlateCore", "UnrealEd"
		});
	}
}
