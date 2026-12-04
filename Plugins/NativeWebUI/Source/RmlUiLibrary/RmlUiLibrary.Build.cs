// SPDX-License-Identifier: MIT

using System.IO;
using UnrealBuildTool;

/// <summary>
/// Compiles the unmodified RmlUi core library. See README.md in this folder for the upstream version.
/// </summary>
public class RmlUiLibrary : ModuleRules
{
	public RmlUiLibrary(ReadOnlyTargetRules Target) : base(Target)
	{
		// Third-party code: keep Unreal's headers, macros and stricter warnings away from it.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;

		PublicSystemIncludePaths.Add(Path.Combine(ModuleDirectory, "Include"));
		PrivateDependencyModuleNames.Add("Core");
		AddEngineThirdPartyPrivateStaticDependencies(Target, "FreeType2", "UElibPNG", "zlib");

		PrivateDefinitions.Add("RMLUI_CORE_EXPORTS=1");
		PrivateDefinitions.Add("RMLUI_FONT_ENGINE_FREETYPE=1");
		PrivateDefinitions.Add("RMLUI_VERSION=\"6.3\"");
		if (Target.LinkType == TargetLinkType.Monolithic)
		{
			PublicDefinitions.Add("RMLUI_STATIC_LIB=1");
		}
	}
}
