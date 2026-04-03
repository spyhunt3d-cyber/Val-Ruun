#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "VValdruunGameMode.generated.h"

// Forward declaration — the full header is included in the .cpp.
// We only need the pointer type in the header, not the full class definition.
class UVGameFlowManager;


/**
 * AVValdruunGameMode
 *
 * The game mode for Valdruun. Inherits from AGameModeBase (not AGameMode).
 * AGameModeBase is the lighter-weight base — we don't need AGameMode's
 * match-state machine (InitMatch/EndMatch) for a single-player RPG.
 *
 * WHAT A GAME MODE IS IN UE5
 * ───────────────────────────
 * The GameMode exists per-level. Every time a new level loads, a fresh
 * AVValdruunGameMode instance is created, and the old one is destroyed.
 * This means AVValdruunGameMode is NOT the right place for persistent data
 * like quest state, inventory, or chapter tracking. Those live in the
 * subsystems under UVValdruunGameInstance, which persists across all loads.
 *
 * WHAT THIS CLASS DOES
 * ─────────────────────
 * 1. Sets the default spawned UE5 classes for this game mode
 *    (PlayerController, Pawn, GameState, HUD) so the project compiles
 *    and runs correctly without needing Blueprint subclasses.
 *
 * 2. Calls UVGameFlowManager::OnLevelLoaded() in BeginPlay so the flow
 *    manager can react to each level arrival — update flow state, start
 *    music layers, resume the day timer, sync chapter into GameState, etc.
 *
 * That is the full scope of this class. All higher-level game logic
 * belongs in UVGameFlowManager, which persists across all level loads.
 *
 * HOW TO ASSIGN IN THE EDITOR
 * ────────────────────────────
 * Project Settings → Maps & Modes → Default Game Mode → BP_VValdruunGameMode
 * (or set it directly to AVValdruunGameMode if no Blueprint subclass is needed).
 *
 * ARCHITECTURE.md reference: § 1 — UE5 Project Configuration
 */
UCLASS()
class VALDRUUN_API AVValdruunGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:

    /**
     * Constructor: registers the default UE5 classes for this game mode.
     *
     * These defaults ensure the game works even if the Blueprint subclasses
     * have not been created yet. Blueprint subclasses (e.g. BP_VValdruunGameMode)
     * can extend or override these, but the C++ defaults are always the fallback.
     *
     * Classes set here:
     *   PlayerControllerClass → AVValdruunPlayerController  (Phase 10)
     *   DefaultPawnClass      → AVProtagonist              (Phase 2)
     *   GameStateClass        → AVValdruunGameState         (Phase 11 — this phase)
     *   HUDClass              → AVHUD                      (Phase 9)
     */
    AVValdruunGameMode();

    /**
     * Called after all actors in the level have completed their own BeginPlay().
     *
     * We hook in here (rather than in InitGame or StartPlay) because:
     *   • All UGameInstanceSubsystems are guaranteed to be initialized.
     *   • AVValdruunGameState is guaranteed to exist and be ready.
     *   • All level actors have registered themselves with the world.
     *
     * This is the earliest safe moment to call UVGameFlowManager::OnLevelLoaded(),
     * which needs AVValdruunGameState to be available for SetFlowState() and
     * SetCurrentChapter() calls inside the flow manager.
     */
    virtual void BeginPlay() override;

private:

    /**
     * Retrieve UVGameFlowManager from the game instance's subsystem list.
     * Returns nullptr if the game instance hasn't been set correctly in Project
     * Settings, or if called before the game instance is initialized.
     *
     * Logs a descriptive error if not found — helps Brenden diagnose setup issues.
     */
    UVGameFlowManager* GetFlowManager() const;
};
