// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

using UnrealBuildTool;
using System.Collections.Generic;

public class NativeWebUIEditorTarget : TargetRules
{
	public NativeWebUIEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("NativeWebUIDemo");
	}
}
