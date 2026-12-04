// SPDX-License-Identifier: MIT

using System.IO;
using UnrealBuildTool;

/// <summary>
/// Compiles the unmodified QuickJS-ng JavaScript engine. See README.md in this folder for the upstream version.
/// </summary>
public class QuickJSLibrary : ModuleRules
{
	public QuickJSLibrary(ReadOnlyTargetRules Target) : base(Target)
	{
		// Third-party code: keep Unreal's headers, macros and stricter warnings away from it.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppCompileWarningSettings.UnreachableCodeWarningLevel = WarningLevel.Off;
		CStandard = CStandardVersion.C11;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;

		PublicSystemIncludePaths.Add(Path.Combine(ModuleDirectory, "Include"));
		PrivateDependencyModuleNames.Add("Core");

		PrivateDefinitions.Add("_GNU_SOURCE");
		if (Target.LinkType != TargetLinkType.Monolithic)
		{
			PrivateDefinitions.Add("BUILDING_QJS_SHARED");
		}
	}
}
