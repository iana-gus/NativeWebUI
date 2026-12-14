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

		// Stylesheets and markup are plain files, so they must be staged explicitly. The benchmark's scenes are left out of Shipping, like
		// the benchmark itself.
		RuntimeDependencies.Add("$(PluginDir)/Content/Base.rcss", StagedFileType.UFS);
		if (Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			RuntimeDependencies.Add("$(PluginDir)/Content/Benchmark/...", StagedFileType.UFS);
		}
	}
}
