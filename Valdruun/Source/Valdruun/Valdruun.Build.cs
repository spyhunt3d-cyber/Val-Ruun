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

			// VFX and 2D sprites (required for UNiagaraComponent and UPaperFlipbookComponent UPROPERTYs)
			"Niagara",
			"Paper2D",

			// Cinematics (required for ULevelSequence UPROPERTYs)
			"LevelSequence",
		});

		// Note: Save system (USaveGame, UGameplayStatics::SaveGameToSlot) is part of Engine module above.

		// Make the module root (Source/Valdruun/) a public include path so that
		// bare includes like #include "VTypes.h" and path-relative includes like
		// #include "AI/VEnemyCharacter.h" resolve correctly from any subdirectory.
		// Without this, UE5's non-legacy include path mode doesn't auto-add the root.
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
