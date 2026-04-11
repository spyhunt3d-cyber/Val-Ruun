// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class VGame : ModuleRules
{
	public VGame(ReadOnlyTargetRules Target) : base(Target)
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

			// Platform services — rich presence, cloud saves, achievement routing (Phase 69)
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
		});

		// Note: Save system (USaveGame, UGameplayStatics::SaveGameToSlot) is part of Engine module above.

		// Make the module root (Source/VGame/) a public include path so that
		// bare includes like #include "VTypes.h" and path-relative includes like
		// #include "AI/VEnemyCharacter.h" resolve correctly from any subdirectory.
		// Without this, UE5's non-legacy include path mode doesn't auto-add the root.
		PublicIncludePaths.Add(ModuleDirectory);

		// Add all source subdirectories as private include paths so bare includes
		// (e.g. #include "VApprovalSystem.h") resolve correctly even when a file is
		// compiled in adaptive (non-unity) mode.  In a unity build these worked via
		// transitive inclusion; in adaptive mode each file must find its headers
		// independently.  Adding the subdirs here is the idiomatic UE5 fix.
		string[] SubDirs = {
			"Combat", "Characters", "Classes", "World", "Quests", "Items",
			"Companions", "Pets", "Cinematics", "Save", "UI", "Audio",
			"Achievements", "Codex", "Spawning", "NPC", "Economy",
			"Progression", "Camera", "Interaction", "Dialogue", "Data",
			"Story", "Core", "AI"
		};
		foreach (string Sub in SubDirs)
		{
			PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, Sub));
		}
	}
}
