#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VBestiaryData.h"
#include "VBestiaryManager.generated.h"


// Forward declarations — full includes in .cpp only.
// FVBestiarySaveData is defined in Save/VValdruunSaveGame.h alongside all other save structs.
class UVValdruunSaveGame;


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Fired when a new bestiary entry is unlocked (first encounter with an enemy type).
 * VBestiaryWidget and VHUD can bind to this to show a "New Entry!" flash.
 *
 * @param UnlockedEnemyID  The EnemyID of the newly visible bestiary entry.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnBestiaryEntryUnlocked, FName, UnlockedEnemyID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVBestiaryManager
 *
 * Game instance subsystem that manages the enemy bestiary.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * • Tracks which enemy types have been encountered (entry unlocked = visible in bestiary).
 * • Counts how many times each enemy type has been defeated.
 * • Provides filtered query methods used by VBestiaryWidget to populate the grid.
 * • Saves and loads bestiary progress through FVBestiarySaveData / UVValdruunSaveGame.
 * • Broadcasts OnEntryUnlocked so the HUD and widget know when to show a notification.
 *
 * HOW ENTRY UNLOCK WORKS
 * ───────────────────────
 * AVEnemyCharacter::BeginPlay() calls NotifyEnemyEncountered(EnemyID) after
 * InitializeFromData() succeeds. The manager checks if the enemy is already in
 * UnlockedEntries — if not, it adds it and fires OnEntryUnlocked.
 *
 * BEFORE UNLOCK — SILHOUETTE MODE
 * ─────────────────────────────────
 * VBestiaryWidget calls IsEntryUnlocked() to decide display mode.
 * Locked entries show a silhouette (desaturated/dark BestiaryIllustration) with
 * the entry name replaced by "???" — the player knows the slot exists but
 * not what fills it.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VBestiaryManager (child of UVBestiaryManager).
 * In class defaults, assign all BestiaryDataAssets entries (one per enemy type).
 * BestiaryManager widget class can be left unset — this subsystem has no widget of its own.
 *
 * GDD reference:       § 3 — Enemy Design (bestiary section)
 * Phase 22 — Bestiary
 */
UCLASS()
class VALDRUUN_API UVBestiaryManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UPROPERTY: DESIGNER-ASSIGNED DATA ASSETS
    // These are set in the Blueprint subclass's class defaults, not in C++.
    // The pattern mirrors VExperienceManager::LevelUpDataAssets.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All bestiary entry assets — one per enemy type in the game.
     * Assign every DA_Bestiary_* asset here in BP_VBestiaryManager class defaults.
     * The manager validates this array in Initialize() and logs missing entries.
     *
     * ORDER DOES NOT MATTER — the manager builds an internal map from EnemyID.
     * The widget sorts and filters entries itself for display.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bestiary")
    TArray<TObjectPtr<UVBestiaryData>> BestiaryDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a bestiary entry is unlocked for the first time.
     * VHUD can bind this to display a brief "New Bestiary Entry: [name]" flash.
     * VBestiaryWidget can bind this to refresh its grid without reopening.
     */
    UPROPERTY(BlueprintAssignable, Category = "Bestiary")
    FVOnBestiaryEntryUnlocked OnEntryUnlocked;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds the EnemyID → UVBestiaryData lookup map from BestiaryDataAssets.
     * Logs a warning for any asset with a null EnemyDataRef.
     * Called automatically by the subsystem system when the game instance starts.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Called when the game instance shuts down.
     * No cleanup needed at present — the lookup map is cleared automatically.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // NOTIFICATION API
    // Called by AVEnemyCharacter when it spawns (encounter) or dies (defeat).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by AVEnemyCharacter::BeginPlay() after successful InitializeFromData().
     * If this is the FIRST encounter with EnemyID, adds it to UnlockedEntries and
     * fires OnEntryUnlocked. Subsequent calls for already-unlocked entries are silent.
     *
     * @param EnemyID  The UVEnemyData::EnemyID of the spawned enemy. Must not be None.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void NotifyEnemyEncountered(FName EnemyID);

    /**
     * Called by AVEnemyCharacter::Die() after the enemy is confirmed dead.
     * Increments the defeat count for EnemyID by 1.
     * Safe to call even if the enemy type has no bestiary entry (silently skipped).
     *
     * @param EnemyID  The UVEnemyData::EnemyID of the defeated enemy. Must not be None.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void NotifyEnemyDefeated(FName EnemyID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API
    // Used by VBestiaryWidget to populate the grid and detail views.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player has encountered this enemy at least once
     * (meaning the bestiary entry is unlocked and shows full information).
     * Returns false if the entry should display as a silhouette "???".
     *
     * @param EnemyID  The EnemyID to check. Returns false if None or unregistered.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    bool IsEntryUnlocked(FName EnemyID) const;

    /**
     * Returns the number of times the player has defeated this enemy type.
     * Returns 0 if the enemy has never been defeated or is not registered.
     *
     * @param EnemyID  The EnemyID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    int32 GetDefeatCount(FName EnemyID) const;

    /**
     * Returns ALL registered bestiary entry assets (unlocked + locked).
     * VBestiaryWidget uses this to populate the full grid, showing locked
     * entries as silhouettes alongside unlocked ones.
     *
     * Entries are returned in the order they appear in BestiaryDataAssets.
     * Widget is responsible for sorting and filtering.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    TArray<UVBestiaryData*> GetAllEntries() const;

    /**
     * Returns only the bestiary entries the player has unlocked.
     * Convenience method for contexts that only show discovered enemies
     * (e.g., a simple count display or export to quest log).
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    TArray<UVBestiaryData*> GetUnlockedEntries() const;

    /**
     * Returns bestiary entries filtered by optional criteria.
     * Any filter left at its zero/default value is treated as "no filter":
     *   TierFilter == none (EVEnemyTier max value)  → all tiers
     *   KingdomFilter == NAME_None                   → all kingdoms
     *   ElementFilter == EVElementType::None          → all elements (primary element check)
     *   bUnlockedOnly == false                        → include silhouette locked entries
     *
     * Widget calls this whenever the player changes a filter tab.
     *
     * @param TierFilter      Show only this tier; pass a sentinel value to skip filter.
     * @param KingdomFilter   Show only enemies in this kingdom (NAME_None = no filter).
     * @param ElementFilter   Show only enemies with this primary element (None = no filter).
     * @param bUnlockedOnly   If true, suppresses locked silhouette entries from results.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    TArray<UVBestiaryData*> GetFilteredEntries(
        EVEnemyTier TierFilter,
        FName KingdomFilter,
        EVElementType ElementFilter,
        bool bUnlockedOnly) const;

    /**
     * Returns the bestiary data asset for a specific enemy ID.
     * Returns nullptr if no entry is registered for that ID (logs a warning).
     * Used by the detail view when the player selects a grid entry.
     *
     * @param EnemyID  The EnemyID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    UVBestiaryData* GetEntryByID(FName EnemyID) const;

    /**
     * Returns the total number of registered bestiary entries (all tiers).
     * Used by the progress counter in the bestiary widget header:
     * "Enemies Discovered: X / GetTotalEntryCount()"
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    int32 GetTotalEntryCount() const;

    /**
     * Returns the number of entries the player has unlocked.
     * Paired with GetTotalEntryCount() for progress display.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    int32 GetUnlockedEntryCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // Called by VSaveManager during CollectSaveData() and DistributeLoadedData().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Copies UnlockedEntries and DefeatCounts into SaveGame->BestiaryData
     * for serialization. Called by VSaveManager before writing the save file.
     *
     * @param SaveGame  The save game object to write into. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Restores UnlockedEntries and DefeatCounts from a loaded save game.
     * Does NOT re-fire OnEntryUnlocked for previously unlocked entries —
     * those were already seen by the player before saving.
     *
     * Called by VSaveManager after loading a save file.
     *
     * @param SaveGame  The loaded save game object. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * EnemyID → UVBestiaryData* map built from BestiaryDataAssets in Initialize().
     * Used for O(1) lookups instead of linear array scans.
     * Not saved — rebuilt from BestiaryDataAssets on every boot.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVBestiaryData>> EntryMap;

    /**
     * Set of EnemyIDs the player has encountered at least once.
     * Serialized via FVBestiarySaveData::UnlockedEnemyIDs.
     */
    TSet<FName> UnlockedEntries;

    /**
     * Map of EnemyID → total defeat count this playthrough.
     * Serialized via FVBestiarySaveData::DefeatCounts.
     */
    TMap<FName, int32> DefeatCountMap;
};
