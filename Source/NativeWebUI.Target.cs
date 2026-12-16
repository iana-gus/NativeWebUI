// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using UnrealBuildTool;
using System.Collections.Generic;

public class NativeWebUITarget : TargetRules
{
	public NativeWebUITarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("NativeWebUIDemo");
	}
}
