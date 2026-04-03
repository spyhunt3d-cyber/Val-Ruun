// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Valdruun : ModuleRules
{
	public Valdruun(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",

			// AI
			"AIModule",
			"NavigationSystem",

			// UI
			"UMG",
			"Slate",
			"SlateCore",

			// Gameplay
			"GameplayTags",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Save system
			"SaveGameSystem",
		});
	}
}
