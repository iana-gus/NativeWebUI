// Copyright Epic Games, Inc. All Rights Reserved.

using System.IO;
using UnrealBuildTool;

public class NativeWebUIDemo : ModuleRules
{
	public NativeWebUIDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] { "ImageCore", "Json", "NativeWebUI", "Slate", "SlateCore", "UMG" });

		// Unreal repeats the messages of Build/BuildComponents.bat on later builds until one of these files changes.
		ExternalDependencies.AddRange(Directory.GetFiles(Path.Combine(ModuleDirectory, "../../Content"), "*.tsx", SearchOption.AllDirectories));

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
