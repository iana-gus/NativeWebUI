// SPDX-License-Identifier: MIT

using System.IO;
using UnrealBuildTool;

/// <summary>
/// Compiles the unmodified RmlUi core library and its SVG plugin, with LunaSVG and PlutoVG. See README.md in this folder for the
/// upstream versions.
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

		// SVG: <svg> elements and decorator: svg(...). LunaSVG parses and draws, with PlutoVG, into textures.
		PrivateDefinitions.Add("RMLUI_SVG_PLUGIN=1");
		// The plugin gives LunaSVG its fonts, so LunaSVG's functions are exported like RmlUi's.
		PublicSystemIncludePaths.Add(Path.Combine(ModuleDirectory, "LunaSVG", "include"));
		PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "LunaSVG", "plutovg", "include"));
		PrivateDefinitions.Add("LUNASVG_BUILD=1");
		if (Target.LinkType == TargetLinkType.Monolithic)
		{
			PublicDefinitions.Add("LUNASVG_BUILD_STATIC=1");
		}
		PrivateDefinitions.Add("PLUTOVG_BUILD=1");
		PrivateDefinitions.Add("PLUTOVG_BUILD_STATIC=1");
		// Text in SVG files uses no operating system fonts, so it looks the same on every platform and never reads font folders.
		PrivateDefinitions.Add("LUNASVG_DISABLE_LOAD_SYSTEM_FONTS=1");
		PrivateDefinitions.Add("PLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD=1");
		if (Target.LinkType == TargetLinkType.Monolithic)
		{
			PublicDefinitions.Add("RMLUI_STATIC_LIB=1");
		}
	}
}
