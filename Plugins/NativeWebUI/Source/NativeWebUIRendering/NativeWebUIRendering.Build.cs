// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using UnrealBuildTool;

/// <summary>
/// Draws documents on the GPU. Separate from the NativeWebUI module because shaders must be registered before the engine starts.
/// </summary>
public class NativeWebUIRendering : ModuleRules
{
	public NativeWebUIRendering(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "Projects", "RenderCore", "RHI" });
	}
}
