// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using System.IO;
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

		// Unreal repeats the messages of React/Build.mjs on later builds until one of these files changes.
		string Content = Target.ProjectFile == null ? null : Path.Combine(Target.ProjectFile.Directory.FullName, "Content");
		if (Directory.Exists(Content))
		{
			ExternalDependencies.AddRange(Directory.GetFiles(Content, "*.tsx", SearchOption.AllDirectories));
		}
	}
}
