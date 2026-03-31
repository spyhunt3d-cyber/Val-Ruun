// Valdruun.Build.cs
//
// Unreal Engine 5 module build configuration for Valdruun.
// This file tells UE5 how to compile the game module.
// You generally don't need to edit this unless adding new engine plugins.

using UnrealBuildTool;

public class Valdruun : ModuleRules
{
    public Valdruun(ReadOnlyTargetRules Target) : base(Target)
    {
        // Tells UE5 to use the "unity build" optimization
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Core engine modules every UE5 game needs
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",             // Basic UE5 types and utilities
            "CoreUObject",      // UObject system (all UE5 objects inherit from this)
            "Engine",           // Main engine module (AActor, UWorld, etc.)
            "InputCore",        // Input handling
        });

        // Additional modules Valdruun specifically needs
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "EnhancedInput",    // Modern UE5 input system
            "UMG",              // UI/HUD (Unreal Motion Graphics)
            "SlateCore",        // Low-level UI framework (required by UMG)
            "Slate",            // Slate UI widgets
            "GameplayTasks",    // Async task system (useful for ability effects)
            "AIModule",         // For companion AI behaviors
            "MovieScene",       // UMovieScene — required by LevelSequence
            "LevelSequence",    // ULevelSequence — Phase 15 Type A cinematics
            "Paper2D",          // Paper2D flipbooks — Phase 15 pet sprites
            "Niagara",          // Niagara particle systems — Phase 15 pet VFX
        });
    }
}
