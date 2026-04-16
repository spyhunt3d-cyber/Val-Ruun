#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "VGameFlowManager.h"   // For EVGameFlowState enum
#include "VValdruunGameState.generated.h"

// Forward declaration — full header in the .cpp.
class UVBattleManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when the game flow state changes within this level.
 * VHUD Blueprint and overlay widget stack bind this to show/hide screens
 * (reward screen, game over screen, character creation, etc.).
 *
 * OldState: the state we are leaving.
 * NewState: the state we are entering.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFlowStateChanged,
    EVGameFlowState, OldState,
    EVGameFlowState, NewState);

/**
 * Broadcast when the chapter number changes (chapter transition).
 * The chapter announcement overlay (Phase 57) binds this to display
 * the full-screen chapter title card with the new chapter's display name.
 *
 * OldChapter / NewChapter use 0-based indexing (0=Prologue, 8=Finale).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChapterChangedInLevel,
    int32, OldChapter,
    int32, NewChapter);


// =============================================================================
// MAIN CLASS
// =============================================================================

/**
 * AVValdruunGameState
 *
 * Inherits from AGameStateBase. Lives for the duration of a single level and
 * is re-created on every level load (unlike UVValdruunGameInstance or
 * UVGameFlowManager which persist across all loads).
 *
 * ROLE IN THE ARCHITECTURE
 * ─────────────────────────
 * UVGameFlowManager (a UGameInstanceSubsystem) is the authoritative source of
 * game flow state and current chapter. It persists across level loads.
 *
 * AVValdruunGameState is the per-level MIRROR of that state. It makes the
 * values accessible to in-level actors — cutscene trigger volumes, campfire
 * actors, door locks, enemy spawners — without requiring them to reach up to
 * the game instance. The access pattern from any level actor is:
 *
 *   GetWorld()->GetGameState<AVValdruunGameState>()->GetFlowState()
 *
 * UVGameFlowManager calls SetFlowState() and SetCurrentChapter() on this object
 * via GetGameState() whenever its own state changes.
 *
 * WHAT THIS CLASS HOLDS
 * ──────────────────────
 * CurrentFlowState  — mirrors UVGameFlowManager::CurrentFlowState
 * CurrentChapter    — mirrors UVGameFlowManager::CurrentChapter (0-based)
 * LastInnName       — the FName of the last inn the player rested at
 *                     (for game-over recovery on The Nullborn difficulty)
 *
 * The authority for all three values lives in UVGameFlowManager.
 * This class only stores and broadcasts them.
 *
 * GDD reference:       § 2.1 — Game Flow Overview
 * ARCHITECTURE.md ref: § 1 — AVValdruunGameState
 */
UCLASS()
class VGAME_API AVValdruunGameState : public AGameStateBase
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // FLOW STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Update the current flow state.
     * Called by UVGameFlowManager::TransitionToState() whenever the flow
     * manager's state machine advances.
     *
     * Broadcasts OnFlowStateChanged so in-level actors and Blueprint overlays
     * can react immediately without polling.
     *
     * @param NewState  The flow state being entered.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void SetFlowState(EVGameFlowState NewState);

    /**
     * Returns the current game flow state.
     * In-level actors call this to gate behavior:
     * Example: don't allow fast travel if GetFlowState() is Combat or Cutscene.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    EVGameFlowState GetFlowState() const;

    /**
     * Returns true if the player is in an explorable game state.
     * Convenience check for: Exploring or Combat (both allow world interaction).
     * Returns false for MainMenu, Cutscene, CharacterCreation, GameOver, etc.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    bool IsInGameplay() const;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Update the current chapter number.
     * Called by UVGameFlowManager::SetChapter() and SyncChapterToLevelSystems()
     * whenever the chapter changes or a new level finishes loading.
     *
     * Broadcasts OnChapterChangedInLevel so the chapter announcement overlay
     * can fire at the correct moment.
     *
     * @param NewChapter  Chapter index (0=Prologue, 8=Finale).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void SetCurrentChapter(int32 NewChapter);

    /**
     * Returns the current story chapter (0-based).
     * 0=Prologue | 1–7=Chapters 1–7 | 8=Finale
     *
     * Note: VDifficultySubsystem::GetCurrentChapter() returns a 1-based value.
     * These two are always CurrentChapter+1 apart.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    int32 GetCurrentChapter() const;


    // ─────────────────────────────────────────────────────────────────────
    // LAST INN (Game-Over Recovery on The Nullborn)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record the last inn the player paid to rest at.
     *
     * Called by inn-rest trigger volumes in gameplay levels when the player
     * confirms an inn rest. This is how UVGameFlowManager knows where to
     * send the player when "Return to Last Inn" is pressed on the Game Over
     * screen on The Nullborn (Hard) difficulty (GDD § 4.1).
     *
     * The FName should come from VCityIDs namespace in VTypes.h, or from a
     * zone-specific inn ID defined in the level's Blueprint.
     *
     * @param InnName  The FName identifier of the inn just rested at.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void SetLastInnName(FName InnName);

    /**
     * Returns the FName of the last inn the player rested at.
     * Returns NAME_None if the player hasn't rested at any inn yet this session
     * (new game before first inn rest, or the save was loaded before any inn).
     *
     * UVGameFlowManager::NotifyGameOverReturnToInn() reads this on Hard difficulty
     * to determine the respawn destination.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    FName GetLastInnName() const;


    // ─────────────────────────────────────────────────────────────────────
    // BATTLE MANAGER (Phase 86)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the active UVBattleManager from the GameInstance subsystem.
     *
     * Convenience accessor for in-level actors and Blueprint widgets that already
     * hold a GameState reference and want to reach the battle manager without
     * having to navigate up to the GameInstance separately.
     *
     * Equivalent to: GetGameInstance()->GetSubsystem<UVBattleManager>()
     *
     * Returns nullptr if called before the GameInstance is fully initialized
     * (not expected in normal gameplay — log a warning in that case).
     *
     * Phase 86 — VBattleManager.
     */
    UFUNCTION(BlueprintPure, Category = "Battle")
    UVBattleManager* GetBattleManager() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the flow state changes.
     * VHUD Blueprint, cutscene trigger volumes, and overlay widgets bind this.
     * Use this rather than polling GetFlowState() in Tick.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnFlowStateChanged OnFlowStateChanged;

    /**
     * Broadcast when the chapter number changes.
     * The chapter announcement overlay (Phase 57) binds this to display the
     * full-screen chapter title card animation.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnChapterChangedInLevel OnChapterChanged;


private:

    /**
     * Current game flow state.
     * Written only by SetFlowState() — never directly.
     * Default is Exploring because a gameplay level is the most common load target.
     * The real initial value is set by UVGameFlowManager::SyncChapterToLevelSystems()
     * called from AVValdruunGameMode::BeginPlay.
     */
    UPROPERTY()
    EVGameFlowState CurrentFlowState = EVGameFlowState::Exploring;

    /**
     * Current story chapter (0-based).
     * Written only by SetCurrentChapter() — never directly.
     * Synced from UVGameFlowManager::CurrentChapter on level load.
     */
    UPROPERTY()
    int32 CurrentChapter = 0;

    /**
     * The FName of the last inn the player rested at.
     * NAME_None = no inn rested at yet (new game or just loaded without inn visit).
     * Set by SetLastInnName() from inn trigger volumes.
     * Read by UVGameFlowManager on game-over (Nullborn difficulty).
     */
    UPROPERTY()
    FName LastInnName = NAME_None;
};
