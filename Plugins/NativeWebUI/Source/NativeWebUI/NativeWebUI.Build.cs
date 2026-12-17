// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using UnrealBuildTool;

public class NativeWebUI : ModuleRules
{
	public NativeWebUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SlateCore", "Slate", "UMG", "InputCore", "Json", "DeveloperSettings", "EnhancedInput" });
		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "ImageCore", "JsonUtilities", "NativeWebUIRendering", "QuickJSLibrary", "RenderCore", "RHI", "RmlUiLibrary" });
		if (Target.LinkType != TargetLinkType.Monolithic)
		{
			PrivateDefinitions.Add("USING_QJS_SHARED");
		}
		if (Target.bBuildEditor)
		{
			// "Projects" finds the plugin's files; "WorkspaceMenuStructure" puts the inspector in Tools > Instrumentation > Debug.
			PrivateDependencyModuleNames.AddRange(new string[] { "Projects", "WorkspaceMenuStructure" });
		}

		// Stylesheets and markup are plain files, so they must be staged explicitly. The benchmark's scenes, the showcase screens that
		// the tests draw and the tests' font are left out of Shipping, like the benchmark and the tests themselves.
		RuntimeDependencies.Add("$(PluginDir)/Content/Base.rcss", StagedFileType.UFS);
		if (Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			RuntimeDependencies.Add("$(PluginDir)/Content/Benchmark/...", StagedFileType.UFS);
			RuntimeDependencies.Add("$(PluginDir)/Content/Showcase/...", StagedFileType.UFS);
			RuntimeDependencies.Add("$(PluginDir)/Content/Tests/NativeWebUITestVariable.ttf", StagedFileType.UFS);
		}
	}
}
