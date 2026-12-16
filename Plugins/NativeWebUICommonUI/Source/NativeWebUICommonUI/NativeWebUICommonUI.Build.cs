// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using UnrealBuildTool;

public class NativeWebUICommonUI : ModuleRules
{
	public NativeWebUICommonUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "SlateCore", "Slate", "CommonUI" });
		// For the tests.
		PrivateDependencyModuleNames.AddRange(new string[] { "CommonInput", "GameplayTags", "NativeWebUI" });
	}
}
