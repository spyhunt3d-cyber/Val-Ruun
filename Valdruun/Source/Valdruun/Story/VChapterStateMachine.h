#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VChapterStateMachine.generated.h"

// Forward declarations — full headers included in VChapterStateMachine.cpp only.
// This keeps the header lightweight and avoids circular include chains.
class UVChapterData;
class UVSaveManager;
class UVDifficultySubsystem;
class UVQuestManager;
class UVSpawnManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast in step 2 of the chapter transition sequence — BEFORE the save,
 * difficulty update, and zone unlock. The kingdom name card cinematic widget
 * binds to this to display the new chapter's title and subtitle while the
 * rest of the transition completes in the background.
 *
 * @param OldChapterIndex  The chapter the player is leaving (0-based).
 * @param NewChapterData   The UVChapterData asset for the incoming chapter.
 *                         Read ChapterTitle and ChapterSubtitle from here for the card.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChapterTransitionBegin,
    int32, OldChapterIndex,
    UVChapterData*, NewChapterData);

/**
 * Broadcast in step 8 of the chapter transition sequence — after the save,
 * difficulty update, spawn table refresh, and NPC availability update have all
 * completed. Systems that need to react to the final, settled chapter state
 * (UI journal, minimap, quest log) bind to this.
 *
 * @param OldChapterIndex  The chapter that just ended (0-based).
 * @param NewChapterIndex  The chapter that is now active (0-based).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChapterChanged,
    int32, OldChapterIndex,
    int32, NewChapterIndex);


// =============================================================================
// CHAPTER STATE MACHINE
// =============================================================================

/**
 * UVChapterStateMachine
 *
 * A UGameInstanceSubsystem that owns the 10-state story chapter progression
 * (0=Prologue through 9=Finale) and orchestrates every side-effect that occurs
 * when a chapter transition is triggered.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * • CurrentChapterIndex — the authoritative source of the current story chapter
 *   (0-based). Every other system that needs the chapter reads it here or from
 *   VDifficultySubsystem::GetCurrentChapter() (1-based mirror).
 *
 * • ChapterDataAssets — the 10 UVChapterData assets assigned in Blueprint class
 *   defaults. One asset per chapter, ordered by chapter index 0–9.
 *
 * • ArchonsDefeated — special counter for Chapter 7 (The Archon Hunt). Chapter 7
 *   cannot advance until all 6 non-Voryn Archons are defeated. Each combat system
 *   archon kill calls NotifyArchonDefeated().
 *
 * THE 9-STEP CHAPTER TRANSITION SEQUENCE
 * ────────────────────────────────────────
 * RequestChapterAdvance() triggers AdvanceToChapter() which performs:
 *
 *   Step 1. Validate completion flags — all RequiredQuestFlags in the current
 *           chapter's data must be set (non-zero) in VQuestManager. If any fail,
 *           RequestChapterAdvance() returns false and nothing changes.
 *           Chapter 7 additionally requires all 6 Archons defeated.
 *
 *   Step 2. Broadcast OnChapterTransitionBegin — the kingdom name card UI widget
 *           binds here to display the transition cinematic.
 *
 *   Step 3. Auto-save — calls VSaveManager::NotifyChapterTransition() with the
 *           new chapter index and title. Always fires regardless of dirty state.
 *
 *   Step 4. Update difficulty chapter — calls VDifficultySubsystem::SetCurrentChapter()
 *           with the new 1-based chapter (NewChapterIndex + 1) so enemy scaling
 *           reflects the incoming chapter immediately.
 *
 *   Step 5. Record unlocked zones — logs the UnlockedZones array from the new
 *           chapter's data. Actual zone gating is automatic: VZoneManager checks
 *           VZoneData::RequiredChapter at access time. No explicit unlock call needed.
 *
 *   Step 6. Record unlocked NPCs — same as step 5. VNPCManager's HandleChapterTransition
 *           (bound to VGameFlowManager::OnChapterTransition) auto-shows NPCs whose
 *           RequiredChapter is now met.
 *
 *   Step 7. Refresh spawn tables — calls VSpawnManager::TriggerChapterTransitionRespawn()
 *           to repopulate all OnChapterTransition volumes with the new chapter's
 *           enemy pools.
 *
 *   Step 8. Broadcast OnChapterChanged — all gameplay UI (quest log, journal,
 *           minimap icons) can now read the settled new chapter state.
 *
 *   Step 9. Set completion flag — calls VQuestManager::SetFlag(CompletionFlag, 1)
 *           on the previous chapter's data to permanently record that it ended.
 *
 * RELATIONSHIP TO VGameFlowManager
 * ──────────────────────────────────
 * VGameFlowManager owns the top-level flow state (Exploring, Combat, ChapterTransition,
 * etc.) and is responsible for level loading via BeginChapterTransition().
 *
 * VChapterStateMachine owns the chapter content logic (which zones unlock, which
 * flags must be set, Archon tracking). The two systems are complementary:
 *
 *   Recommended call order for a chapter change:
 *     1. Call UVChapterStateMachine::RequestChapterAdvance() — runs steps 1–9.
 *     2. If it returns true, call UVGameFlowManager::BeginChapterTransition() —
 *        sets flow state to ChapterTransition and loads the destination level.
 *        VGameFlowManager's OnChapterTransition broadcast then reaches VNPCManager
 *        and VSpawnManager for their existing automatic updates.
 *
 * NOTE: Do NOT call VGameFlowManager::BeginChapterTransition() independently of
 * RequestChapterAdvance() — that would skip the completion flag validation and the
 * CompletionFlag write to VQuestManager.
 *
 * GDD reference: § 17 — Main Story Chapters
 * Phase 42 — Chapter State Machine
 */
UCLASS()
class VALDRUUN_API UVChapterStateMachine : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA (assign in Blueprint subclass class defaults)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The 10 chapter data assets, ordered by chapter index (index 0 = Prologue,
     * index 9 = Finale). Assign DA_Chapter_00_Prologue through DA_Chapter_09_Finale
     * here in the Blueprint class defaults.
     *
     * VChapterStateMachine::Initialize() validates that this array has exactly 10
     * entries and that each asset's ChapterIndex field matches its position.
     * A missing or mis-ordered asset logs an error and prevents transitions.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapters")
    TArray<TObjectPtr<UVChapterData>> ChapterDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the game instance is created.
     * Validates ChapterDataAssets has 10 entries in index order.
     * Logs errors for any missing or mis-ordered assets so the designer
     * knows immediately which DataAsset to assign.
     *
     * @param Collection  UE5 subsystem collection (unused directly).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER TRANSITION — primary entry point
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to advance to the next chapter (CurrentChapterIndex + 1).
     *
     * This is the primary entry point for chapter transitions. Call this from
     * story event Blueprints or VGameFlowManager when a chapter boundary is crossed.
     *
     * WHAT THIS DOES:
     *   • Validates that all RequiredQuestFlags in the current chapter are set.
     *   • For Chapter 7 (The Archon Hunt), also validates that all 6 non-Voryn
     *     Archons have been defeated (ArchonsDefeated >= ArchonsRequiredForChapter8).
     *   • Runs the full 9-step transition sequence if validation passes.
     *
     * WHAT TO DO AFTER THIS RETURNS TRUE:
     *   Call VGameFlowManager::BeginChapterTransition(NewChapterIndex, DestLevelName)
     *   to set the flow state to ChapterTransition and load the destination level.
     *
     * @return  True if the transition was started. False if completion flags are
     *          not met — in which case no state has changed and nothing was saved.
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter")
    bool RequestChapterAdvance();

    /**
     * Directly set the chapter index without running the transition sequence.
     * Used ONLY by the save/load system when restoring a saved game.
     * Does NOT save, does NOT broadcast OnChapterTransitionBegin, does NOT check flags.
     * DOES update VDifficultySubsystem to keep it in sync.
     *
     * @param InChapterIndex  The chapter to restore (0–9). Clamped to valid range.
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter")
    void SetChapterDirect(int32 InChapterIndex);


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current chapter index (0-based).
     * 0=Prologue | 1=The Road Between | ... | 9=Finale
     *
     * Use this to gate content by chapter. For 1-based chapter numbers
     * (e.g. for VDifficultySubsystem), add 1: GetCurrentChapterIndex() + 1.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter")
    int32 GetCurrentChapterIndex() const;

    /**
     * Returns the UVChapterData asset for the current chapter.
     * Returns nullptr if ChapterDataAssets is not assigned (logs an error).
     * Use this to read ChapterTitle, UnlockedZones, RequiredQuestFlags, etc.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter")
    UVChapterData* GetCurrentChapterData() const;

    /**
     * Returns the UVChapterData asset for any chapter by index.
     * Returns nullptr if the index is out of range or the asset is not assigned.
     * Safe to call with any integer — clamping is not applied, nullptr is returned
     * for invalid indices so callers can check validity.
     *
     * @param InChapterIndex  0-based chapter index (0–9).
     */
    UFUNCTION(BlueprintPure, Category = "Chapter")
    UVChapterData* GetChapterData(int32 InChapterIndex) const;

    /**
     * Returns true if the given chapter index has been completed.
     * Checks VQuestManager for the chapter's CompletionFlag (non-zero = complete).
     * Safe to call before VQuestManager is fully initialized — returns false on failure.
     *
     * @param InChapterIndex  The chapter to check (0-based).
     */
    UFUNCTION(BlueprintPure, Category = "Chapter")
    bool IsChapterComplete(int32 InChapterIndex) const;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER 7 — THE ARCHON HUNT (special case)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this whenever a non-Voryn Archon is defeated in combat.
     * Increments ArchonsDefeated. When ArchonsDefeated reaches
     * VGameConstants::ArchonsRequiredForChapter8 (6), the chapter gate opens
     * and RequestChapterAdvance() will succeed for Chapter 7.
     *
     * Only has an effect when CurrentChapterIndex == 7 (The Archon Hunt).
     * Calls outside Chapter 7 are silently ignored.
     *
     * The combat system or boss reward handler should call this after each
     * Archon defeat boss reward screen is dismissed.
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter|Archon Hunt")
    void NotifyArchonDefeated();

    /**
     * Returns how many non-Voryn Archons have been defeated so far.
     * Maximum is VGameConstants::ArchonsRequiredForChapter8 (6).
     * Used by UI widgets to show "X / 6 Archons Defeated" progress.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter|Archon Hunt")
    int32 GetArchonsDefeated() const;

    /**
     * Returns true when all 6 non-Voryn Archons have been defeated and
     * the Chapter 7 → 8 gate is open.
     * Equivalent to: GetArchonsDefeated() >= VGameConstants::ArchonsRequiredForChapter8
     */
    UFUNCTION(BlueprintPure, Category = "Chapter|Archon Hunt")
    bool AreAllArchonsDefeated() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast at the START of a chapter transition (step 2 of 9).
     * Bind here to show the kingdom name card cinematic overlay.
     * The save and zone updates have NOT happened yet when this fires.
     */
    UPROPERTY(BlueprintAssignable, Category = "Chapter")
    FOnChapterTransitionBegin OnChapterTransitionBegin;

    /**
     * Broadcast at the END of the transition sequence (step 8 of 9),
     * after save, difficulty update, spawn respawn, and NPC updates are done.
     * Bind here for UI that needs the settled new chapter state (quest log, minimap).
     */
    UPROPERTY(BlueprintAssignable, Category = "Chapter")
    FOnChapterChanged OnChapterChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The current story chapter, 0-based (0=Prologue, 9=Finale).
     * Written only by AdvanceToChapter() and SetChapterDirect().
     * VDifficultySubsystem is always kept in sync (1-based mirror).
     */
    UPROPERTY()
    int32 CurrentChapterIndex = 0;

    /**
     * Number of non-Voryn Archons defeated in Chapter 7 (The Archon Hunt).
     * Reset to 0 by SetChapterDirect() when loading a save from Chapter 7.
     * NOTE: When loading a save in Chapter 7, restore this value from the save
     * data via a future VSaveManager integration (Phase 9 save wiring).
     */
    UPROPERTY()
    int32 ArchonsDefeated = 0;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Validate that all RequiredQuestFlags for the given chapter data are set
     * (non-zero) in VQuestManager.
     *
     * Called by RequestChapterAdvance() before starting the transition.
     * If any flag returns 0, this function logs which flag is missing and returns false.
     *
     * @param InChapterData  The chapter whose flags to check. Must not be null.
     * @return               True if all flags are satisfied.
     */
    bool CheckCompletionFlags(const UVChapterData* InChapterData) const;

    /**
     * Perform the full 9-step chapter transition sequence.
     * Should only be called from RequestChapterAdvance() after validation passes.
     * Updates CurrentChapterIndex to NewChapterIndex before broadcasting.
     *
     * @param NewChapterIndex  The chapter to transition into (0-based, 0–9).
     */
    void AdvanceToChapter(int32 NewChapterIndex);


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM ACCESSORS
    // These helpers fetch subsystems safely and log errors on failure.
    // All private functions call through these rather than GetGameInstance() directly.
    // ─────────────────────────────────────────────────────────────────────

    /** Returns VSaveManager or nullptr (with error log) if unavailable. */
    UVSaveManager* GetSaveManager() const;

    /** Returns VDifficultySubsystem or nullptr (with error log) if unavailable. */
    UVDifficultySubsystem* GetDifficultySubsystem() const;

    /** Returns VQuestManager or nullptr (with error log) if unavailable. */
    UVQuestManager* GetQuestManager() const;

    /** Returns VSpawnManager or nullptr (with error log) if unavailable. */
    UVSpawnManager* GetSpawnManager() const;
};
