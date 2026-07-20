#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VValdruunSaveGame.h"
#include "VSaveManager.generated.h"


/**
 * VSaveSlots
 *
 * String names for each save slot, passed to UGameplayStatics::SaveGameToSlot().
 * All save operations in VSaveManager use these constants — never raw string literals.
 *
 * UserIndex is always 0 (single-player PC/console game).
 */
namespace VSaveSlots
{
    const FString Manual0  = TEXT("SaveSlot_0");     // Manual save slot 1
    const FString Manual1  = TEXT("SaveSlot_1");     // Manual save slot 2
    const FString Manual2  = TEXT("SaveSlot_2");     // Manual save slot 3
    const FString AutoSave = TEXT("SaveSlot_Auto");  // Auto-save (always overwritten)

    /**
     * Persistent settings slot — stores the first-boot completion flag and
     * accessibility preferences (text size, subtitles, colorblind mode).
     *
     * This slot is SEPARATE from the 4 gameplay save slots. It survives
     * even if the player deletes all manual and auto-save files, so the
     * first-boot pre-screen never incorrectly re-appears after a save deletion.
     *
     * Written by VFirstBootManager only. Never shown in the save/load UI.
     * Never deleted by VSaveManager::DeleteSlot().
     *
     * Phase 67 — Game Over Screen & First Boot
     */
    const FString Settings = TEXT("SaveSlot_Settings");

    /** User index for all save operations. Always 0 in Valdruun. */
    constexpr int32 UserIndex = 0;

    /** Total gameplay save slot count (3 manual + 1 auto). Does not include Settings slot. */
    constexpr int32 TotalSlots = 4;
}


// Broadcast when a manual save completes (so UI can show "Saved" toast).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSaveCompleted, int32, SlotIndex);

// Broadcast when an auto-save completes (for auto-save indicator in HUD).
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAutoSaveCompleted);

// Broadcast when a game is loaded (all subsystems have been restored).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameLoaded, int32, SlotIndex);


/**
 * UVSaveManager
 *
 * A UGameInstanceSubsystem that orchestrates all save and load operations.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * Saving: Collects state from every subsystem, packs it into a
 *         UVValdruunSaveGame object, then calls SaveGameToSlot().
 *
 * Loading: Calls LoadGameFromSlot(), then distributes loaded data back
 *          to every subsystem via their RestoreFromSaveData() functions.
 *
 * Auto-save timer: Fires every AutoSaveIntervalSeconds (900 = 15 minutes).
 *                  Other systems call the Notify* functions below to trigger
 *                  additional auto-saves at story beats.
 *
 * Dirty tracking: MarkDirty() is called whenever meaningful game state
 *                 changes. The 15-minute timer only auto-saves if dirty.
 *                 Manual saves always write regardless of dirty state.
 *
 * WHICH SUBSYSTEMS ARE SAVED
 * ───────────────────────────
 * VQuestManager        — DecisionFlags, CompletedQuests, ActiveQuests, CityVisits
 * VCityStanding        — CityStandingValues per city
 * VApprovalSystem      — ApprovalValues per companion
 * VCompanionManager    — RecruitedCompanions, ActiveParty
 * VCampfireSystem      — PlayedScenes
 * VInventoryComponent  — ItemStacks, Gold, UnveiledMarks, Favor
 * VCraftingSystem      — KnownRecipes, DisciplineLevels
 * VLeyLineSubsystem    — ZoneNullriftLevels
 * VWaystoneSubsystem   — UnlockedBeacons, CurrentCharges, MaxCharges
 * VTimeSubsystem       — TimeOfDay, DayNumber
 * VGuildPost           — UnveiledRank, ActiveCommissionIDs
 * VDifficultySubsystem — Difficulty setting
 * VProtagonist         — CharacterName, Race, Class, Skills, Equipment
 * Each companion's     — Level, XP, Skills, Equipment
 *
 * PROTOTYPE NOTE
 * ───────────────
 * This implementation calls RestoreFromSaveData() on each subsystem.
 * The protagonist and companion VBaseCharacter / VSkillTree / VWeaponSkillTree
 * objects are found via the GameInstance or a future VCharacterRegistry.
 * In this phase, the protagonist and companion restore calls are logged as
 * warnings so no runtime crash occurs — full wiring happens in Phase 9 (UI).
 *
 * GDD reference:       § 8 — Save/Load System
 * ARCHITECTURE.md ref: § 8 — Save System
 */
UCLASS()
class VGAME_API UVSaveManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start the 15-minute auto-save timer. Mark the system as not dirty
     * (nothing to save until the player does something).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Stop the auto-save timer cleanly before the game instance shuts down.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // MANUAL SAVE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Save the current game state to a manual save slot.
     * SlotIndex must be 0, 1, or 2. Slot 3 is reserved for auto-save.
     * Always writes regardless of dirty state — the player asked for it.
     * Broadcasts OnSaveCompleted on success.
     *
     * @param SlotIndex  0, 1, or 2.
     * @return           True if the save succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    bool SaveToSlot(int32 SlotIndex);

    /**
     * Delete a manual save slot.
     * No-op if the slot does not exist.
     *
     * @param SlotIndex  0, 1, or 2 (manual slots only — cannot delete auto-save here).
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void DeleteSlot(int32 SlotIndex);

    /**
     * Returns true if a save file exists in the given slot.
     *
     * @param SlotIndex  0, 1, 2 (manual) or 3 (auto-save).
     */
    UFUNCTION(BlueprintPure, Category = "Save")
    bool DoesSaveExist(int32 SlotIndex) const;

    /**
     * Load the save metadata (chapter name, playtime, difficulty, True Ending flag)
     * for the slot-select screen WITHOUT fully loading the save into the game.
     * Returns nullptr if the slot is empty.
     *
     * This is a read-only load — it does not call any RestoreFromSaveData() functions.
     * The slot-select UI reads the returned object's Meta fields for display only.
     *
     * @param SlotIndex  0, 1, 2 (manual) or 3 (auto-save).
     * @return           The save game object (meta fields only are guaranteed valid), or nullptr.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    UVValdruunSaveGame* GetSlotSaveData(int32 SlotIndex) const;


    // ─────────────────────────────────────────────────────────────────────
    // LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load a save file and restore all subsystem state.
     * SlotIndex 0–2 = manual slots. SlotIndex 3 = auto-save.
     * Broadcasts OnGameLoaded on success.
     * Returns false if the slot is empty or the save is corrupt.
     *
     * After this call completes, all subsystems (VQuestManager, VCityStanding,
     * VApprovalSystem, etc.) will contain the loaded state and are ready to use.
     *
     * @param SlotIndex  0, 1, 2, or 3.
     * @return           True if the load succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    bool LoadFromSlot(int32 SlotIndex);


    // ─────────────────────────────────────────────────────────────────────
    // AUTO-SAVE TRIGGERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the game when a chapter transition occurs.
     * Always triggers an auto-save regardless of dirty state.
     * Also updates CurrentChapter in the save metadata.
     *
     * @param NewChapter      The chapter index just entered (0 = Prologue, etc.).
     * @param NewChapterName  Human-readable name for the slot-select display.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void NotifyChapterTransition(int32 NewChapter, const FString& NewChapterName);

    /**
     * Called by the combat system after a boss fight reward screen is dismissed.
     * Always triggers an auto-save — boss fights are major checkpoints.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void NotifyBossDefeated();

    /**
     * Called by VQuestManager::RecordCityVisit() when the player enters a
     * city for the first time. Auto-saves so new content is never lost.
     *
     * @param CityID  The city just visited for the first time.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void NotifyFirstCityVisit(FName CityID);

    /**
     * Called by any subsystem when meaningful game state changes.
     * Sets the dirty flag so the 15-minute timer fires when appropriate.
     * Does NOT immediately trigger a save — only the timer and explicit
     * triggers (chapter, boss, city) write automatically.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void MarkDirty();

    /**
     * Returns true if there are unsaved changes since the last save.
     * Used by the quit confirmation dialog to warn the player.
     */
    UFUNCTION(BlueprintPure, Category = "Save")
    bool IsDirty() const;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYTIME TRACKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start accumulating playtime. Called when the game unpauses.
     * During menus, cutscenes, and system overlays, playtime does not tick.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void StartPlaytimeTracking();

    /**
     * Stop accumulating playtime. Called when the game pauses, opens menus,
     * enters a cutscene, or suspends.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void PausePlaytimeTracking();

    /**
     * Returns total playtime in seconds for display in the save slot UI.
     */
    UFUNCTION(BlueprintPure, Category = "Save")
    float GetPlaytimeSeconds() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when a manual save finishes. HUD shows "Game Saved" toast. */
    UPROPERTY(BlueprintAssignable, Category = "Save")
    FOnSaveCompleted OnSaveCompleted;

    /** Broadcast when an auto-save finishes. HUD shows auto-save spinner. */
    UPROPERTY(BlueprintAssignable, Category = "Save")
    FOnAutoSaveCompleted OnAutoSaveCompleted;

    /** Broadcast when a load completes. Level/UI can now safely query subsystems. */
    UPROPERTY(BlueprintAssignable, Category = "Save")
    FOnGameLoaded OnGameLoaded;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Perform the auto-save operation. Called by the timer and by the
     * Notify* functions above.
     */
    void AutoSave();

    /**
     * Convert a SlotIndex integer to the FString slot name used by
     * UGameplayStatics. Slot 3 maps to VSaveSlots::AutoSave.
     *
     * @param SlotIndex  0, 1, 2 = manual; 3 = auto.
     * @return           The slot name string.
     */
    FString GetSlotName(int32 SlotIndex) const;

    /**
     * Collect all game state from every subsystem and pack it into a new
     * UVValdruunSaveGame object ready for serialization.
     *
     * @return  A fully populated save game object, or nullptr on failure.
     */
    UVValdruunSaveGame* CollectSaveData() const;

    /**
     * Distribute the loaded save data to every subsystem by calling each
     * subsystem's RestoreFromSaveData() function.
     *
     * @param SaveGame  The loaded save game object to restore from.
     */
    void DistributeLoadedData(UVValdruunSaveGame* SaveGame);

    /**
     * Called by the 15-minute timer. Only auto-saves if bIsDirty is true.
     */
    void OnAutoSaveTimerFired();

    /**
     * Increments PlaytimeSeconds by 1.0f each second.
     * Bound as a CreateUObject timer delegate (GC-safe) in StartPlaytimeTracking().
     * Using CreateUObject instead of CreateLambda ensures the timer delegate holds
     * a proper UObject reference that the GC can track and null-check.
     */
    void TickPlaytime();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DATA CACHE
    // These fields hold data populated by Blueprint widgets/subsystems so
    // VSaveManager can include it when CollectSaveData() runs.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Push updated sound-test unlock data from VSoundTestWidget (Blueprint-managed).
     * Called by the sound test widget whenever a track is unlocked.
     * Stored here so CollectSaveData() can write it to the save game object.
     */
    UFUNCTION(BlueprintCallable, Category = "Save|SoundTest")
    void UpdateSoundTestData(const FVSoundTestSaveData& Data);

    /**
     * Push updated post-game stats from gameplay systems (Blueprint or C++).
     * Called when incremental stats change (e.g. enemy killed, gold spent).
     * Stored here so CollectSaveData() can write it to the save game object.
     */
    UFUNCTION(BlueprintCallable, Category = "Save|Stats")
    void UpdatePostGameStats(const FVPostGameStatsData& Data);

    /**
     * Read the cached sound-test data for Blueprint display (e.g. VSoundTestWidget).
     */
    UFUNCTION(BlueprintPure, Category = "Save|SoundTest")
    FVSoundTestSaveData GetSoundTestData() const;

    /**
     * Read the cached post-game stats for Blueprint display (e.g. VPostGameStatsWidget).
     */
    UFUNCTION(BlueprintPure, Category = "Save|Stats")
    FVPostGameStatsData GetPostGameStats() const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer handle for the 15-minute auto-save interval.
     * Set in Initialize(), cleared in Deinitialize().
     */
    FTimerHandle AutoSaveTimerHandle;

    /**
     * Timer handle for playtime accumulation tick.
     * Ticks once per second to increment PlaytimeSeconds.
     */
    FTimerHandle PlaytimeTimerHandle;

    /** True if there are unsaved changes since the last write. */
    bool bIsDirty = false;

    /**
     * Whether playtime is currently being tracked.
     * Set by StartPlaytimeTracking() / PausePlaytimeTracking().
     */
    bool bTrackingPlaytime = false;

    /** Accumulated playtime in seconds (updated by the playtime tick). */
    UPROPERTY()
    float PlaytimeSeconds = 0.0f;

    /** The chapter the game was in when the last save was written. */
    int32 CurrentChapter = 0;

    /** Human-readable chapter name for the slot-select display. */
    FString CurrentChapterName;

    /**
     * Cached sound-test unlock state.
     * Written by UpdateSoundTestData() (called from VSoundTestWidget Blueprint).
     * Read by CollectSaveData() and GetSoundTestData().
     */
    UPROPERTY()
    FVSoundTestSaveData CachedSoundTestData;

    /**
     * Cached post-game stats counters.
     * Written by UpdatePostGameStats() (called from gameplay systems).
     * Read by CollectSaveData() and GetPostGameStats().
     */
    UPROPERTY()
    FVPostGameStatsData CachedPostGameStats;
};
