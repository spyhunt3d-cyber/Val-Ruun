#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VGameFlowManager.generated.h"

// Forward declarations — full headers included in .cpp to keep compile times down
// and avoid circular include chains between subsystems.
class UVQuestManager;
class UVApprovalSystem;
class UVSaveManager;
class UVDifficultySubsystem;
class UVValdruunGameInstance;
class AVValdruunGameState;


// =============================================================================
// FLOW STATE ENUM
//
// EVGameFlowState tracks the high-level "what is the game doing right now?" state.
// VGameFlowManager owns the state machine. AVValdruunGameState mirrors this value
// inside the current level so in-level actors don't need to reach the game instance.
//
// State transition diagram:
//
//   Booting
//     → MainMenu                          (L_MainMenu loaded)
//
//   MainMenu
//     → OpeningCinematic                  (New Game pressed)
//     → Exploring                         (Load Game or Continue pressed)
//
//   OpeningCinematic
//     → CharacterCreation                 (cinematic ends — Quest 3 beat)
//
//   CharacterCreation
//     → Exploring                         (player finishes creating their character)
//
//   Exploring  ←→  Combat                (battle start / battle end)
//   Exploring  →   Cutscene  → Exploring  (cutscene starts / ends)
//   Exploring  →   ChapterTransition  → Exploring  (chapter boundary crossed)
//
//   Combat
//     → BossReward                        (boss HP reaches 0)
//     → GameOver                          (full party defeated)
//
//   BossReward
//     → TrueEndingCheck                   (if this was the final Archon)
//     → Exploring                         (any other boss)
//
//   GameOver
//     → Exploring                         (retry / return to inn)
//
//   TrueEndingCheck
//     → Credits                           (eligible or not — credits play either way,
//                                          just different versions)
//
//   Credits
//     → MainMenu                          (credits finish rolling)
// =============================================================================

UENUM(BlueprintType)
enum class EVGameFlowState : uint8
{
    /**
     * Initial state while the game is starting up.
     * Subsystems are initializing. This state is never visible to the player —
     * by the time the main menu appears, we are already in MainMenu state.
     */
    Booting           UMETA(DisplayName = "Booting"),

    /**
     * L_MainMenu is loaded and active.
     * No game save is loaded into memory. The player sees New Game / Continue options.
     */
    MainMenu          UMETA(DisplayName = "Main Menu"),

    /**
     * The 3m20s opening cinematic is playing (GDD § 2.1).
     * Cannot be skipped on the first playthrough.
     * On subsequent playthroughs, hold any button for 3 seconds to skip.
     * When the cinematic ends, transitions to CharacterCreation.
     */
    OpeningCinematic  UMETA(DisplayName = "Opening Cinematic"),

    /**
     * The character creation screen is open.
     * Triggered at the end of Quest 3 (Elder Bram's Resonance Disc scene).
     * The Shadow Protagonist is mid-resolution while this screen is showing.
     * Transitions to Exploring when the player confirms their character.
     */
    CharacterCreation UMETA(DisplayName = "Character Creation"),

    /**
     * The player is exploring a zone overworld — walking between cities,
     * interacting with NPCs, entering dungeons, etc.
     * This is the "default" active gameplay state.
     */
    Exploring         UMETA(DisplayName = "Exploring"),

    /**
     * An ATB+ combat encounter is active.
     * Day/night time is paused during combat (GDD § 7.2).
     * The HUD switches to the combat layout.
     */
    Combat            UMETA(DisplayName = "Combat"),

    /**
     * An in-engine (Type A) or illustrated still-panel (Type B) cutscene is playing.
     * Input is restricted to IA_SkipCutscene only (hold 3s to skip).
     * Day/night time is paused.
     */
    Cutscene          UMETA(DisplayName = "Cutscene"),

    /**
     * A chapter transition is in progress.
     * The auto-save fires and the new zone level is loading.
     * A loading screen is shown with the destination kingdom illustration.
     */
    ChapterTransition UMETA(DisplayName = "Chapter Transition"),

    /**
     * The boss reward screen is visible after a boss defeat.
     * Shows loot, XP, and story context text.
     * The auto-save fires after the player dismisses this screen (GDD § 8 auto-save trigger).
     */
    BossReward        UMETA(DisplayName = "Boss Reward"),

    /**
     * The Game Over screen is active — "The Unveiled Fall."
     * Visual: full-screen #0A0C14, Druun Script title, Nullrift particle field.
     * Audio: bass-stripped near-silence with faint resonance hum.
     * Options: "Try Again" and "Return to Last Save" (GDD / Art Direction § 4).
     */
    GameOver          UMETA(DisplayName = "Game Over"),

    /**
     * The True Ending eligibility check is running.
     * Queries VQuestManager flags, VApprovalSystem Bond counts, and decision flags.
     * Transitions to Credits regardless of result — the route changes, not the destination.
     */
    TrueEndingCheck   UMETA(DisplayName = "True Ending Check"),

    /**
     * Credits are rolling.
     * True Ending credits: extended, with the complete Sevenfold Motif.
     * Standard Ending credits: shorter, with the partial motif.
     * Both transitions to MainMenu when complete.
     */
    Credits           UMETA(DisplayName = "Credits"),
};


// =============================================================================
// DELEGATES
//
// VGameFlowManager broadcasts these to notify the rest of the game of flow changes.
// In-level actors and Blueprint UI widgets bind them to react without polling.
// =============================================================================

/** Broadcast on every flow state transition (old state → new state). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGameFlowStateChanged,
    EVGameFlowState, OldState,
    EVGameFlowState, NewState);

/**
 * Broadcast on chapter transition.
 * OldChapter and NewChapter use 0-based indexing (0=Prologue, 8=Finale).
 * The chapter announcement overlay (Phase 57) binds this to show the title card.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGameChapterTransition,
    int32, OldChapter,
    int32, NewChapter);

/**
 * Broadcast when a boss is defeated and the reward screen should open.
 * BossID identifies which boss — the reward screen Blueprint uses this to
 * look up the boss-specific loot and story context text.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossDefeated,
    FName, BossID);

/**
 * Broadcast when the True Ending eligibility check resolves.
 * bEligible == true → play True Ending credits.
 * bEligible == false → play Standard Ending credits.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrueEndingCheckResult,
    bool, bEligible);

/**
 * Broadcast when the full party is defeated in combat.
 * bAutoRevive == true:  Woven Path (Easy) — protagonist auto-revives at 1 HP.
 * bAutoRevive == false: Normal/Hard — Game Over screen is shown.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameOverTriggered,
    bool, bAutoRevive);


// =============================================================================
// MAIN CLASS
// =============================================================================

/**
 * UVGameFlowManager
 *
 * A UGameInstanceSubsystem that orchestrates the complete top-level game flow
 * from launch to credits. Persists across all level loads for the entire session.
 *
 * WHY A GAME INSTANCE SUBSYSTEM?
 * ──────────────────────────────
 * Game flow spans multiple levels (main menu, opening cinematic, 9+ zones).
 * A UGameInstanceSubsystem persists across all level transitions — unlike
 * AVValdruunGameMode and AVValdruunGameState, which are destroyed and re-created
 * on every level load.
 *
 * HOW THIS SYSTEM RELATES TO OTHERS
 * ────────────────────────────────────
 * UVValdruunGameInstance   — handles the actual UE5 OpenLevel() calls.
 *                            VGameFlowManager calls into it for all level loads.
 *                            This separation keeps flow logic out of GameInstance.
 *
 * AVValdruunGameState       — per-level mirror of CurrentFlowState and CurrentChapter.
 *                            VGameFlowManager writes into it via SetFlowState() /
 *                            SetCurrentChapter() so in-level actors can query it
 *                            without reaching the game instance.
 *
 * UVSaveManager             — VGameFlowManager calls Notify* functions on it at
 *                            the four auto-save trigger points (chapter, boss, city,
 *                            15-minute timer). Never calls save directly.
 *
 * UVQuestManager            — read-only for True Ending flag checks.
 * UVApprovalSystem          — read-only for Bond companion count checks.
 * UVDifficultySubsystem     — receives SetCurrentChapter() on chapter transitions.
 *
 * THE 8 FLOW PATHS
 * ─────────────────
 * 1. Launch → Main Menu               OnLevelLoaded() from the main menu
 * 2. New Game → Cinematic → Firstaria StartNewGame() → BeginCharacterCreation()
 *                                       → OnCharacterCreationComplete()
 * 3. Continue → Load → Resume         ContinueFromSlot(SlotIndex)
 * 4. Chapter Transition               BeginChapterTransition(NewChapter, LevelName)
 * 5. Boss Defeat → Reward → Auto-Save NotifyBossDefeated(BossID)
 *                                       → NotifyBossRewardDismissed()
 * 6. Game Over                        NotifyPartyDefeated()
 *                                       → NotifyGameOverRetry() or NotifyGameOverReturnToInn()
 * 7. True Ending Check                CheckTrueEndingEligibility()
 * 8. Credits → Main Menu              StartCredits(bTrueEnding)
 *                                       → OnCreditsComplete()
 *
 * CHAPTER INDEXING
 * ─────────────────
 * Chapters are 0-based inside VGameFlowManager and VValdruunSaveGame:
 *   0=Prologue  1–7=Chapters 1–7  8=Finale
 *
 * VDifficultySubsystem uses 1-based indexing (Chapter 1 = baseline scaling).
 * When passing a chapter to VDifficultySubsystem, we add 1:
 *   DiffSys->SetCurrentChapter(CurrentChapter + 1)
 *
 * GDD reference:       §§ 2.1, 4.1, 8 — Game Flow, Difficulty, Save System
 * ARCHITECTURE.md ref: § 1 — Project Configuration
 */
UCLASS()
class VALDRUUN_API UVGameFlowManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem Lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called once when the game instance is created (before any level loads).
     * Sets the initial flow state to Booting. The transition to MainMenu happens
     * in OnLevelLoaded() when L_MainMenu finishes loading.
     *
     * @param Collection  UE5 subsystem collection — not used directly.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // LEVEL LOAD HOOK — called by AVValdruunGameMode::BeginPlay
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by AVValdruunGameMode::BeginPlay() when any level fully loads.
     *
     * This function determines which level just loaded by inspecting the
     * current level name and updates the flow state accordingly:
     *   L_MainMenu           → MainMenu
     *   L_OpeningCinematic   → OpeningCinematic
     *   L_Firstaria + others → Exploring (or the state set by BeginChapterTransition)
     *
     * Also syncs CurrentFlowState and CurrentChapter into AVValdruunGameState
     * so in-level actors can immediately query the correct values.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void OnLevelLoaded();


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 2: NEW GAME
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a brand-new game.
     * Transition: MainMenu → OpeningCinematic
     *
     * Called by VMainMenuWidget when the player presses "New Game."
     * Delegates the level load to UVValdruunGameInstance::StartNewGame().
     * The opening cinematic's Blueprint calls BeginCharacterCreation() when
     * the 3m20s cinematic ends.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void StartNewGame();

    /**
     * Open the character creation screen at the Quest 3 story moment.
     * Transition: OpeningCinematic → CharacterCreation
     *
     * Called by the opening cinematic Blueprint after the final cinematic frame
     * (Elder Bram's Resonance Disc scene). The Shadow Protagonist begins
     * resolving from edges inward as this screen opens (Art Direction § 2).
     * The player completes creation and calls OnCharacterCreationComplete().
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void BeginCharacterCreation();

    /**
     * Called when the player finishes creating their protagonist.
     * Transition: CharacterCreation → Exploring
     *
     * The protagonist sprite cross-fades from shadow to full-color in
     * 12 frames (0.4 seconds at 30fps) as defined in VGameConstants.h.
     * After this call, exploration resumes in Firstaria as the full character.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void OnCharacterCreationComplete();


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 3: CONTINUE / LOAD SAVE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load a save file and resume gameplay.
     * Transition: MainMenu → Exploring (at the saved chapter's zone)
     *
     * Called by VSaveLoadWidget when the player selects a slot to load.
     * Calls UVValdruunGameInstance::LoadGameFromSlot() which runs
     * VSaveManager::LoadFromSlot() to restore all subsystem state.
     * VGameFlowManager then syncs CurrentChapter from the loaded save data.
     *
     * @param SlotIndex  0–2 = manual save slots; 3 = auto-save slot.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void ContinueFromSlot(int32 SlotIndex);


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 4: CHAPTER TRANSITION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Trigger a chapter transition to a new zone.
     * Transition: Exploring → ChapterTransition → Exploring (in the new zone)
     *
     * Call this when the story crosses a chapter boundary — typically after
     * the final story beat of the current chapter (e.g., after defeating a
     * chapter's climactic boss or completing a story quest).
     *
     * This function performs these steps in order:
     *   1. Sets flow state to ChapterTransition (loading screen appears).
     *   2. Updates CurrentChapter to NewChapter.
     *   3. Updates VDifficultySubsystem with the new chapter for scaling.
     *   4. Calls VSaveManager::NotifyChapterTransition() to trigger auto-save.
     *   5. Calls UVValdruunGameInstance to open the destination level.
     *
     * If NewChapter == 8 (Finale), no level is loaded — instead, the True Ending
     * check is queued and StartCredits() is called after evaluation.
     *
     * @param NewChapter      Chapter index to enter (0=Prologue, 8=Finale).
     *                        Should always be CurrentChapter + 1 in normal flow.
     * @param DestLevelName   UE5 level asset name (e.g. FName("L_Rimvael")).
     *                        Ignored when NewChapter == 8.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void BeginChapterTransition(int32 NewChapter, FName DestLevelName);


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 5: BOSS DEFEAT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the combat system when a boss character's HP reaches zero.
     * Transition: Combat → BossReward
     *
     * Sets flow state to BossReward and broadcasts OnBossDefeated so the
     * reward screen Blueprint can open and display the loot / story text.
     * Also records which boss was defeated so reward screen queries can use
     * GetLastDefeatedBossID().
     *
     * Does NOT auto-save here — save fires when the reward screen is dismissed
     * (after the player has seen their rewards), via NotifyBossRewardDismissed().
     *
     * @param BossID  Unique FName identifying this boss (used to look up reward data).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void NotifyBossDefeated(FName BossID);

    /**
     * Called by the boss reward screen Blueprint when the player dismisses it.
     * Transition: BossReward → Exploring (or TrueEndingCheck if CurrentChapter == 8)
     *
     * This is one of the four auto-save trigger points (ARCHITECTURE.md § 8).
     * Calls VSaveManager::NotifyBossDefeated() to write the auto-save.
     *
     * If we are in Chapter 8 (Finale) and this was the last Archon defeat,
     * CheckTrueEndingEligibility() is called and the result routes to
     * StartCredits(bTrueEnding).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void NotifyBossRewardDismissed();


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 6: GAME OVER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the combat system when the entire party is wiped out.
     * Transition: Combat → GameOver (or stays in Combat on Woven Path)
     *
     * Difficulty behavior (GDD § 4.1):
     *   The Woven Path (Easy):
     *     The protagonist auto-revives at 1 HP. The party keeps their current HP.
     *     Battle continues. Broadcasts OnGameOverTriggered(bAutoRevive=true).
     *     No flow state change — combat never fully ends.
     *
     *   The Unveiled (Normal) and The Nullborn (Hard):
     *     Flow state transitions to GameOver. The Game Over screen appears
     *     ("The Unveiled Fall" — Art Direction § 4). The player chooses
     *     "Try Again" or "Return to Last Save."
     *     Broadcasts OnGameOverTriggered(bAutoRevive=false).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void NotifyPartyDefeated();

    /**
     * Called when the player presses "Try Again" on the Game Over screen.
     * Transition: GameOver → Exploring
     *
     * Loads the most recent auto-save (slot 3). This respawns the player at
     * the last auto-save checkpoint — most recently: last boss, last chapter
     * transition, or last city visit, whichever was most recent.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void NotifyGameOverRetry();

    /**
     * Called when the player presses "Return to Last Save" on the Game Over screen.
     * Transition: GameOver → Exploring (at the last inn or auto-save location)
     *
     * On The Nullborn (Hard): loads the auto-save AND attempts to warp the player
     * to the last inn they rested at (via AVValdruunGameState::GetLastInnName()).
     * If no inn name is recorded (new game, player never rested), falls back
     * to the auto-save spawn point — same behavior as NotifyGameOverRetry().
     *
     * On The Unveiled (Normal): identical to NotifyGameOverRetry().
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void NotifyGameOverReturnToInn();


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 7: TRUE ENDING CHECK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Evaluate whether the player meets all True Ending requirements.
     * Called from NotifyBossRewardDismissed() when in Chapter 8 (Finale).
     * Transition: TrueEndingCheck → (see StartCredits)
     *
     * The True Ending requires ALL of the following (GDD § 22 / VDecisionFlag.h):
     *
     *   DECISION FLAGS (checked via UVQuestManager::GetFlag):
     *   1. KaelBossFight_Path    == 2  (chose Path C — "I refuse to destroy you")
     *   2. KaelsEmber_Obtained   == 1  (Kael's Ember key item obtained)
     *   3. TrueEnding_Eligible   == 1  (set by narrative event at the correct moment)
     *   4. NoxvaelDossier_Delivery == 1 (dossier delivered to full 9-kingdom coalition)
     *   5. CascadeMechanism_Choice == 2 (chose to activate the Cascade at all 9 Anchors)
     *
     *   COMPANION BONDS (checked via UVApprovalSystem::IsAtLeastTier):
     *   6. At least 2 companions have reached Bond tier (approval >= 86)
     *
     * All 6 conditions must be true simultaneously. Missing any single condition
     * produces the Standard Ending, with no content locked or penalized.
     * (GDD § 4.2: "No content is locked behind difficulty choice" — same applies to endings.)
     *
     * Broadcasts OnTrueEndingCheckResult(bEligible) then calls
     * StartCredits(bEligible) to begin the appropriate credits sequence.
     *
     * @return  True if all 6 conditions are satisfied.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    bool CheckTrueEndingEligibility();


    // ─────────────────────────────────────────────────────────────────────
    // FLOW PATH 8: CREDITS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the credits sequence.
     * Transition: TrueEndingCheck → Credits
     *
     * @param bTrueEnding
     *   true  → True Ending credits — extended, full Sevenfold Motif resolved,
     *           shows the 7-note musical phrase completion animation.
     *   false → Standard Ending credits — shorter, motif left unresolved.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void StartCredits(bool bTrueEnding);

    /**
     * Called by the credits Blueprint when the credits animation completes.
     * Transition: Credits → MainMenu
     *
     * Calls UVValdruunGameInstance::ReturnToMainMenu() to load L_MainMenu.
     * The player can start a new game or load a previous save after this.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void OnCreditsComplete();


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current flow state.
     * Use this in Blueprints to guard state-sensitive logic.
     * Example: spawn enemies only when GetCurrentFlowState() == Exploring or Combat.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    EVGameFlowState GetCurrentFlowState() const;

    /**
     * Returns the current chapter index (0-based).
     * 0=Prologue | 1–7=Chapters 1–7 | 8=Finale
     *
     * Note: VDifficultySubsystem::GetCurrentChapter() returns a 1-based value.
     * The two are always (CurrentChapter + 1) apart.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    int32 GetCurrentChapter() const;

    /**
     * Returns the human-readable display name for a chapter index.
     * Used by VSaveManager to populate ChapterDisplayName in the save slot metadata.
     *
     * Names are defined in VGameFlowManager.cpp — placeholder names are provided
     * that Brenden can update when the final chapter names are confirmed in the GDD.
     *
     * @param ChapterIndex  0–8. Clamped to valid range if out of bounds.
     * @return  e.g. "Prologue — The Hearthpost" or "Chapter 3 — Sky and Shadow".
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    FString GetChapterDisplayName(int32 ChapterIndex) const;

    /**
     * Returns the FName of the most recently defeated boss.
     * The boss reward screen Blueprint calls this to look up loot and story text.
     * Returns NAME_None if no boss has been defeated this session.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    FName GetLastDefeatedBossID() const;

    /**
     * Returns true if the True Ending credit sequence should play.
     * Set by the most recent CheckTrueEndingEligibility() result.
     * The credits Blueprint uses this to choose which credit track to play.
     */
    UFUNCTION(BlueprintPure, Category = "Game Flow")
    bool WasTrueEndingAchieved() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES (broadcast to the rest of the game)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast on every flow state transition.
     * AVValdruunGameState, VHUD Blueprint, and overlay widgets bind this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnGameFlowStateChanged OnFlowStateChanged;

    /**
     * Broadcast when a chapter transition begins.
     * The chapter announcement overlay (Phase 57) binds this to show the title card.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnGameChapterTransition OnChapterTransition;

    /**
     * Broadcast when a boss is defeated (before the reward screen opens).
     * The boss reward screen Blueprint binds this to initialize its content.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnBossDefeated OnBossDefeated;

    /**
     * Broadcast when CheckTrueEndingEligibility() resolves.
     * The ending sequence Blueprint binds this to choose True or Standard ending.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnTrueEndingCheckResult OnTrueEndingCheckResult;

    /**
     * Broadcast when the full party is defeated in combat.
     * bAutoRevive == true  → Woven Path: protagonist revives at 1 HP, battle continues.
     * bAutoRevive == false → Normal/Hard: Game Over screen should be shown.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Flow")
    FOnGameOverTriggered OnGameOverTriggered;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The current flow state. Modified only via TransitionToState() to keep
     * the delegate broadcast and GameState sync always in sync.
     */
    UPROPERTY()
    EVGameFlowState CurrentFlowState = EVGameFlowState::Booting;

    /**
     * Current story chapter (0-based: 0=Prologue, 8=Finale).
     * Modified only via SetChapter() to ensure VDifficultySubsystem and
     * AVValdruunGameState are always notified.
     */
    UPROPERTY()
    int32 CurrentChapter = 0;

    /**
     * The FName of the most recently defeated boss.
     * Set in NotifyBossDefeated(), read by GetLastDefeatedBossID().
     * The reward screen uses it to identify which boss-specific content to show.
     */
    UPROPERTY()
    FName LastDefeatedBossID = NAME_None;

    /**
     * Whether the True Ending was achieved in the most recent eligibility check.
     * Set by CheckTrueEndingEligibility(), read by WasTrueEndingAchieved().
     * The credits Blueprint uses this to choose which credit sequence to play.
     */
    bool bTrueEndingAchieved = false;

    /**
     * True when the last boss defeated was in the Finale chapter and the reward
     * screen dismissal should trigger a True Ending check instead of returning
     * to exploration. Set in NotifyBossDefeated(), cleared in NotifyBossRewardDismissed().
     */
    bool bPendingTrueEndingCheck = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Central state transition function — the only place CurrentFlowState is written.
     * Updates CurrentFlowState, broadcasts OnFlowStateChanged, and syncs the new
     * state into AVValdruunGameState (if a game state is available).
     *
     * All flow path functions call this instead of writing CurrentFlowState directly.
     *
     * @param NewState  The state to enter.
     */
    void TransitionToState(EVGameFlowState NewState);

    /**
     * Set the current chapter and propagate the new value to:
     *   1. VDifficultySubsystem::SetCurrentChapter(NewChapter + 1) — 1-based
     *   2. AVValdruunGameState::SetCurrentChapter(NewChapter) — 0-based mirror
     *
     * Called only by BeginChapterTransition() and ContinueFromSlot() (load path).
     *
     * @param NewChapter  0-based chapter index (0=Prologue, 8=Finale).
     */
    void SetChapter(int32 NewChapter);

    /**
     * Get the current AVValdruunGameState from the world.
     * Returns nullptr if no world or game state is available (startup, shutdown).
     * Used by TransitionToState() and SetChapter() to push values into the level.
     */
    AVValdruunGameState* GetGameState() const;

    /**
     * Get UVValdruunGameInstance (our custom GameInstance subclass).
     * Returns nullptr on failure and logs an error.
     * Used for level load calls (StartNewGame, LoadGameFromSlot, ReturnToMainMenu).
     */
    UVValdruunGameInstance* GetValdruunGameInstance() const;

    /**
     * Human-readable display names for chapters 0–8.
     * Indexed by chapter number. Defined as a static array in VGameFlowManager.cpp.
     *
     * NOTE TO BRENDEN: These are placeholder names based on the companion
     * recruitment chapters and story beats in the game bible. Update them
     * when the final chapter names are confirmed in the GDD.
     */
    static const FString ChapterDisplayNames[9];

    /**
     * Pushes CurrentChapter into AVValdruunGameState and VDifficultySubsystem
     * immediately after the level finishes loading (called from OnLevelLoaded).
     * Ensures in-level actors querying the chapter see the correct value on
     * their first BeginPlay rather than waiting for a chapter transition event.
     */
    void SyncChapterToLevelSystems();
};
