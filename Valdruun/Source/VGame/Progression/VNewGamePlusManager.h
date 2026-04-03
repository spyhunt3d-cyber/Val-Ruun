#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "../Save/VValdruunSaveGame.h"
#include "VNewGamePlusManager.generated.h"


// =============================================================================
// NEW GAME+ EXCLUSIVE CONTENT
// =============================================================================

/**
 * EVNGPlusExclusiveUnlock
 *
 * The four pieces of content that can only be accessed in New Game+.
 * Each piece either always unlocks on every NG+ run or requires a specific
 * condition to have been met in the completed first playthrough.
 *
 * Stored as TArray<uint8> in FVNewGamePlusSaveData to avoid a circular
 * include between VValdruunSaveGame.h and this header.
 *
 * Phase 41 — New Game Plus Manager
 */
UENUM(BlueprintType)
enum class EVNGPlusExclusiveUnlock : uint8
{
    /**
     * Archon bosses gain a second "Rematch Phase" after being defeated.
     * On reaching the Rematch Phase, each Archon uses its true form's second
     * element and a unique desperation skill it never used in the first fight.
     * ALWAYS granted on every NG+ run — no first-playthrough condition required.
     */
    ArchonRematches    UMETA(DisplayName = "Archon Rematches"),

    /**
     * Unlocks the Vothris Herald Gauntlet — a sequence of 7 elite encounters
     * in the Fraterna catacombs culminating in the Vothris Herald boss.
     * The Herald drops a unique weapon not obtainable in a standard run.
     * ALWAYS granted on every NG+ run — no first-playthrough condition required.
     */
    HeraldGauntlet     UMETA(DisplayName = "Vothris Herald Gauntlet"),

    /**
     * Unlocks the Unveiled Archive in the Fraterna library.
     * The Archive contains the complete story of the Seraphveil's origin,
     * including the identity of the Null Architect and what the Ley Lines
     * actually are. The most story-significant NG+ content.
     *
     * CONDITION: All 9 Null Anchors must have been Destroyed in the completed
     * playthrough (ValdruunConstants::NGPlusRequiredDestroyedAnchors = 9).
     * If any anchor was left at PartiallyWeakened or below, this does not unlock.
     */
    UnveiledArchive    UMETA(DisplayName = "Unveiled Archive"),

    /**
     * Preserves and re-opens the True Ending route from the very start of NG+.
     * In a standard run the True Ending route only becomes available after
     * Quest 3 (character creation) and several story prerequisites.
     * With this unlock, the route flags are pre-set so the player can pursue
     * the True Ending from the first chapter without repeating all prerequisites.
     *
     * CONDITION: The player must have obtained Kael's Ember in the completed
     * playthrough (save meta field bKaelsEmberObtained == true).
     */
    TrueEndingRoute    UMETA(DisplayName = "True Ending Route")
};


// =============================================================================
// NEW GAME PLUS MANAGER
// =============================================================================

/**
 * UVNewGamePlusManager
 *
 * A UGameInstanceSubsystem that manages the New Game+ state for the current
 * session. Tracks whether we are in a NG+ run, what run number it is, which
 * exclusive content has been unlocked, and provides the additional enemy
 * scaling multipliers that make NG+ harder than a standard playthrough.
 *
 * HOW NG+ STARTS
 * ───────────────
 * 1. Player completes the game (Cascade Finale fires, sets "CascadeComplete" flag).
 * 2. Main menu's "New Game+" button calls CanStartNewGamePlus(CompletedSave).
 *    If true, the slot-select screen opens.
 * 3. Blueprint calls StartNewGamePlus(CompletedSave) with the loaded save.
 *    This transforms the save object in-place:
 *      • Snapshots carry-over data.
 *      • Resets story-critical fields.
 *      • Re-applies carry-over data.
 *      • Sets NG+ flags in DecisionFlags.
 *      • Unlocks exclusive content based on completed-run conditions.
 * 4. VSaveManager::SaveToSlot() writes the transformed save to the chosen slot.
 * 5. The game loads from that slot. LoadFromSaveGame() restores NG+ state.
 *
 * WHAT CARRIES OVER (full list)
 * ──────────────────────────────
 * Protagonist level, skills, SP available, weapons, race/class/origin choices
 * Companion levels, skills, SP available, weapons (recruitment state resets)
 * Companion approval values (invisible to player — remembered across runs)
 * Played campfire scene IDs (don't replay scenes the player already saw)
 * Unlocked and active pets
 * Inventory items, gold, Unveiled Marks, NPC favor values
 * City standing values, Unveiled Rank with the Guild
 * Crafting discipline levels and known recipes
 * Waystone beacon unlocks, max Waystone charge cap (if upgraded)
 * Memory Stones collected and played
 * Resonance Discs found count (for lore achievement tracking)
 * Map reveal state and Cartographer purchases
 * Bestiary encounter data and defeat counts
 * Codex / Lore Encyclopedia unlocked entries
 * Player settings (difficulty, accessibility, speed preferences)
 * Unlocked achievements (account-wide; cannot be revoked)
 *
 * WHAT RESETS
 * ────────────
 * All story quests and decision flags (story replays from the beginning)
 * Chapter counter (→ Prologue / Chapter 0)
 * Companion recruitment state (companions must be re-found in the world)
 * All dungeon progress (enemies, chests, checkpoints, bosses)
 * Null Anchor states (→ Unknown — the anchors reform for a new cycle)
 * Zone Nullrift levels (world corruption resets)
 * Day number and Waystone charges (start fresh each run)
 * First-city-visit triggers (story auto-saves reset)
 * Active guild commissions and first-city-visit flags
 *
 * ENEMY SCALING IN NG+
 * ─────────────────────
 * NG+ adds a multiplier ON TOP OF the existing difficulty and chapter scaling:
 *   The Woven Path (Easy):   no additional NG+ multiplier (×1.0)
 *   The Unveiled  (Normal):  NGPlusEnemyScalingUnveiled (×1.5)
 *   The Nullborn  (Hard):    NGPlusEnemyScalingNullborn  (×2.0)
 *
 * Enemy initialization code should multiply GetEnemyHPScaling() /
 * GetEnemyATKScaling() on top of VDifficultySubsystem results:
 *   FinalHP = BaseHP * DiffHP * ChapterScale * GetEnemyHPScaling()
 *
 * LEVEL CAP
 * ──────────
 * The protagonist and companions can level from 30 → 50 in NG+.
 * GetCurrentLevelCap() returns LevelCapNewGamePlus (50) in NG+ mode and
 * LevelCapStandard (30) otherwise. VExperienceManager must call this
 * instead of using LevelCapStandard directly. (Phase 59 hookup.)
 *
 * GDD reference:       § 10 — New Game+
 * Phase 41 — New Game Plus Manager
 */
UCLASS()
class VALDRUUN_API UVNewGamePlusManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the manager in a non-NG+ state.
     * The actual NG+ state is restored by VSaveManager via LoadFromSaveGame()
     * after a save is loaded. Until then, IsNewGamePlus() returns false.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // NG+ ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given save has been completed and a NG+ run can begin.
     *
     * A save is considered complete when the "CascadeComplete" decision flag is
     * set to 1. This flag is written by the Cascade Finale cinematic Blueprint
     * after OnCascadeComplete fires (VCascadeManager, Phase 40).
     *
     * @param CompletedSave  The save to check. Must not be null.
     * @return               True if StartNewGamePlus() can be called.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    bool CanStartNewGamePlus(const UVValdruunSaveGame* CompletedSave) const;

    /**
     * Transforms a completed save into a NG+ save, modifying it in-place.
     *
     * This is the main NG+ entry point called from the main menu's
     * slot-select screen. After this returns:
     *   • The save object holds the fully prepared NG+ state.
     *   • This manager's live state (bIsNewGamePlus, run number, etc.) is updated.
     *   • Blueprint should write the save via VSaveManager::SaveToSlot() then load it.
     *
     * No-op with a logged warning if CompletedSave is null or CanStartNewGamePlus()
     * returns false (prevents accidental transformation of mid-playthrough saves).
     *
     * @param Save  The completed save to transform in-place. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "NewGamePlus")
    void StartNewGamePlus(UVValdruunSaveGame* Save);


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the current session is a New Game+ run.
     *
     * False until LoadFromSaveGame() is called with a save that has
     * NGPlusData.bIsNewGamePlus == true.
     *
     * Blueprint binds this to the HUD badge widget and save slot display.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    bool IsNewGamePlus() const;

    /**
     * Returns the current NG+ run number.
     *   0 = standard first playthrough (not a NG+ save)
     *   1 = first NG+ run
     *   2 = second NG+ run (started NG+ on an already-NG+ save)
     *   etc.
     *
     * Used to format the HUD badge text ("NG+" vs "NG+2", etc.).
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    int32 GetNGPlusRunNumber() const;

    /**
     * Returns true if the given NG+-exclusive content piece was unlocked
     * for this run. Always returns false if IsNewGamePlus() is false.
     *
     * @param Content  The content gate to query.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    bool IsExclusiveContentUnlocked(EVNGPlusExclusiveUnlock Content) const;


    // ─────────────────────────────────────────────────────────────────────
    // LEVEL CAP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the level cap for the current run.
     *   Standard run:  LevelCapStandard     (30)
     *   NG+ run:       LevelCapNewGamePlus  (50)
     *
     * VExperienceManager must call this instead of using LevelCapStandard
     * directly so the cap automatically lifts when a NG+ save is loaded.
     * This is a Phase 59 hookup — VExperienceManager currently uses the
     * hard-coded constant. Until that hookup is complete, the cap will not
     * lift at runtime, but the save and NG+ manager state will be correct.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    int32 GetCurrentLevelCap() const;


    // ─────────────────────────────────────────────────────────────────────
    // ENEMY SCALING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the NG+ additional HP scaling multiplier for enemies.
     *
     * Stacks multiplicatively on top of VDifficultySubsystem's multipliers:
     *   FinalHP = BaseHP * DiffHP * ChapterScale * GetEnemyHPScaling()
     *
     * Values:
     *   Not NG+ or Woven Path (Easy):  1.0 (no change — Easy stays easy)
     *   NG+ + The Unveiled  (Normal):  NGPlusEnemyScalingUnveiled (1.5)
     *   NG+ + The Nullborn  (Hard):    NGPlusEnemyScalingNullborn  (2.0)
     *
     * Enemy spawn code (VSpawnManager, battle manager Blueprint) should
     * multiply the result of this into the difficulty-scaled HP value.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    float GetEnemyHPScaling() const;

    /**
     * Returns the NG+ additional ATK scaling multiplier for enemies.
     * Identical values to GetEnemyHPScaling(). Provided as a separate function
     * so HP and ATK can diverge independently in a future balance patch.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    float GetEnemyATKScaling() const;


    // ─────────────────────────────────────────────────────────────────────
    // HUD / UI
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the badge text to show on the HUD and save slot screen.
     *
     *   Standard playthrough:    FText::GetEmpty()  (no badge rendered)
     *   First NG+ run:           "NG+"
     *   Second NG+ run:          "NG+2"
     *   Third NG+ run and above: "NG+N" where N == NGPlusRunNumber
     *
     * Blueprint binds this to:
     *   1. A small text widget in the top-right exploration HUD corner.
     *   2. The metadata line in the save slot select card.
     * Both should call SetVisibility(Collapsed) when IsNewGamePlus() is false.
     */
    UFUNCTION(BlueprintPure, Category = "NewGamePlus")
    FText GetNGPlusBadgeText() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Writes the current NG+ state into the save game object before it is
     * serialized to disk. VSaveManager must call this as part of its
     * CollectSaveData() flow (Phase 59 hookup).
     *
     * Writes: bIsNewGamePlus, NGPlusRunNumber, UnlockedExclusiveContentIDs.
     *
     * @param SaveGame  The save game to write into. Must not be null.
     */
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Restores NG+ state from a loaded save game object. VSaveManager must
     * call this immediately after loading a save from disk (Phase 59 hookup).
     *
     * If the save has bIsNewGamePlus == false, resets this manager to the
     * non-NG+ default state so standard saves always produce correct results.
     *
     * @param SaveGame  The loaded save to read from. Must not be null.
     */
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS — called only by StartNewGamePlus()
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Counts how many Null Anchors had state == Destroyed (uint8 value 4)
     * in the completed save's NullAnchorData. Used to determine whether the
     * Unveiled Archive condition is met.
     *
     * @param Save  The completed save to inspect. Must not be null.
     * @return      Number of anchors with state == 4 (Destroyed).
     */
    int32 CountDestroyedAnchors(const UVValdruunSaveGame* Save) const;

    /**
     * Evaluates the completed save and fills UnlockedExclusiveContent with
     * every piece of exclusive content earned this run.
     *
     * Rules:
     *   ArchonRematches  — always unlocked in NG+
     *   HeraldGauntlet   — always unlocked in NG+
     *   UnveiledArchive  — requires CountDestroyedAnchors() == NGPlusRequiredDestroyedAnchors
     *   TrueEndingRoute  — requires CompletedSave->bKaelsEmberObtained == true
     *
     * @param CompletedSave  The save just before StartNewGamePlus() transforms it.
     */
    void UnlockExclusiveContent(const UVValdruunSaveGame* CompletedSave);

    /**
     * Copies the protagonist's carry-over fields from Source to Target,
     * then resets fields that should not persist (CurrentXP → 0; HP/MP kept
     * as-is so the NG+ prologue's natural rest event handles healing).
     *
     * @param Source  The protagonist data from the completed save.
     * @param Target  The save being rebuilt after reset.
     */
    void ApplyProtagonistCarryOver(const FVProtagonistSaveData& Source,
                                   UVValdruunSaveGame* Target) const;

    /**
     * Copies companion stat data (Level, SkillPoints, UnlockedSkills, Weapons)
     * and approval values from Source to Target. Does NOT restore
     * RecruitedCompanionIDs or ActivePartyIDs — companions must be re-recruited
     * through story events. Their existing stat data will be picked up by
     * VCompanionManager when the companion is recruited again. (Phase 59 hookup.)
     *
     * @param Source  The completed save.
     * @param Target  The save being rebuilt after reset.
     */
    void ApplyCompanionCarryOver(const UVValdruunSaveGame* Source,
                                 UVValdruunSaveGame* Target) const;

    /**
     * Copies world carry-over data from Source to Target:
     *   • UnlockedBeaconIDs (Waystone fast-travel network persists)
     *   • MaxWaystoneCharges (charge upgrade persists; current charges reset to default)
     *   • MemoryStonesCollected and MemoryStonesPlayed
     *   • ResonanceDiscsFound (lore achievement tracking)
     * Zone Nullrift levels, DayNumber, and CurrentWaystoneCharges are NOT copied
     * because the world corruption resets and the journey begins fresh.
     *
     * @param Source  The completed save.
     * @param Target  The save being rebuilt after reset.
     */
    void ApplyWorldCarryOver(const UVValdruunSaveGame* Source,
                             UVValdruunSaveGame* Target) const;

    /**
     * Writes all NG+ activation flags into the transformed save's DecisionFlags.
     * Called after all carry-over has been applied.
     *
     * Flags written:
     *   "NGPlus_Active"                   = 1           (always)
     *   "NGPlus_RunNumber"                = NGPlusRunNumber (always)
     *   "NGPlus_ArchonRematches_Active"    = 1           (always)
     *   "NGPlus_HeraldGauntlet_Unlocked"  = 1           (always)
     *   "NGPlus_UnveiledArchive_Unlocked" = 1           (conditional)
     *   "NGPlus_TrueEndingRoute_Unlocked" = 1           (conditional)
     *
     * Story Blueprints query these via VQuestManager::GetFlag() to gate content.
     *
     * @param Target  The transformed save to write flags into.
     */
    void SetNGPlusFlags(UVValdruunSaveGame* Target) const;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True when the current session is a NG+ run.
     * Set by LoadFromSaveGame() and by StartNewGamePlus().
     * Drives IsNewGamePlus() and all scaling queries.
     */
    bool bIsNewGamePlus = false;

    /**
     * The NG+ run number for the current session.
     * 0 = standard, 1 = first NG+, 2 = second NG+, etc.
     * Incremented by StartNewGamePlus() before writing to the save.
     */
    int32 NGPlusRunNumber = 0;

    /**
     * Which NG+-exclusive content pieces are unlocked for this run.
     * Populated in UnlockExclusiveContent() during StartNewGamePlus()
     * and restored from NGPlusData in LoadFromSaveGame().
     */
    TSet<EVNGPlusExclusiveUnlock> UnlockedExclusiveContent;
};
