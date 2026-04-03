#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCodexData.h"
#include "VCodexCategoryData.h"
#include "VCodexManager.generated.h"


// Forward declarations — full includes in .cpp only.
// All save structs live in VValdruunSaveGame.h per project convention.
class UVValdruunSaveGame;


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Fired when a new Codex entry is unlocked for the first time.
 * VCodexWidget binds this to refresh the entry list.
 * VHUD can bind this to flash a "New Codex Entry" notification.
 *
 * @param UnlockedEntryID  The EntryID of the newly visible entry.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnCodexEntryUnlocked, FName, UnlockedEntryID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVCodexManager
 *
 * Game instance subsystem that manages all Codex / Lore entries in Valdruun.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * • Tracks which entries have been unlocked (TSet<FName>).
 * • Auto-unlocks entries by listening to VQuestManager::OnDecisionFlagChanged
 *   and VCompanionManager::OnCompanionRecruited — no manual calls needed
 *   from the quest or companion systems.
 * • Provides filtered query methods used by VCodexWidget.
 * • Saves and loads unlock progress via FVCodexSaveData / UVValdruunSaveGame.
 * • Broadcasts OnEntryUnlocked so VCodexWidget can refresh without reopening.
 *
 * HOW UNLOCKING WORKS
 * ─────────────────────
 * Each UVCodexData has an UnlockCondition FName. This is either:
 *   (A) A VQuestManager decision flag name (most entries).
 *       When VQuestManager fires OnDecisionFlagChanged(FlagName, NewValue)
 *       with NewValue != 0, VCodexManager checks all entries whose
 *       UnlockCondition == FlagName and unlocks them.
 *   (B) A CompanionID (companion lore entries).
 *       When VCompanionManager fires OnCompanionRecruited(CompanionID),
 *       VCodexManager checks all entries whose UnlockCondition == CompanionID.
 *
 * This design means zero coupling to external systems at unlock time — they fire
 * their existing delegates and VCodexManager responds automatically.
 *
 * LOCKED vs SECRET ENTRIES
 * ─────────────────────────
 * bIsSecret = false (default): entry appears in the list as a "???" silhouette
 *   until unlocked. The player can see there is something to discover.
 * bIsSecret = true: entry is completely hidden until unlocked — not shown
 *   in the list, not counted in progress. Used for True Ending Seraphveil reveals.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VCodexManager (child of UVCodexManager).
 * In class defaults, assign all CodexDataAssets (one per lore entry) and all
 * CategoryDataAssets (one per EVCodexCategory, 9 total).
 * The manager builds EntryMap and CategoryMap from these arrays at Initialize().
 *
 * GDD reference: § 1 (Vethran), § 3 (Seraphveil), § 4 (Religions), § 5 (Magic)
 * Phase 24 — Codex / Lore System
 */
UCLASS()
class VALDRUUN_API UVCodexManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UPROPERTY: DESIGNER-ASSIGNED DATA ASSETS
    // Set in the Blueprint subclass's class defaults — same pattern as
    // VBestiaryManager::BestiaryDataAssets, VMemoryStoneManager::StoneDataAssets.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All Codex lore entry data assets.
     * Assign every DA_Codex_* asset here in BP_VCodexManager class defaults.
     * ORDER DOES NOT MATTER — the manager builds an internal map from EntryID.
     * The widget sorts and groups entries by category for display.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Codex")
    TArray<TObjectPtr<UVCodexData>> CodexDataAssets;

    /**
     * All 9 category display data assets (one per EVCodexCategory).
     * Assign DA_CodexCat_Kingdoms through DA_CodexCat_TheArchons here.
     * VCodexWidget uses these for tab icons, colors, and category descriptions.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Codex")
    TArray<TObjectPtr<UVCodexCategoryData>> CategoryDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a Codex entry is unlocked for the first time.
     * VCodexWidget binds this to refresh the entry list while the Codex is open.
     * VHUD can bind this to display a brief "New Lore Entry" notification.
     */
    UPROPERTY(BlueprintAssignable, Category = "Codex")
    FVOnCodexEntryUnlocked OnEntryUnlocked;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds lookup maps from the designer-assigned asset arrays.
     * Binds to VQuestManager::OnDecisionFlagChanged and
     * VCompanionManager::OnCompanionRecruited for auto-unlock.
     * Logs warnings for null, duplicate, or condition-less entries.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds delegate subscriptions. Maps cleared automatically.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // MANUAL UNLOCK API
    // Prefer using UnlockCondition flags over calling this directly.
    // Call directly only from special cases (debug commands, cheat menu, testing).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Directly unlock a Codex entry by ID, bypassing the flag condition.
     * Safe to call repeatedly — duplicate unlocks are silently ignored.
     * Fires OnEntryUnlocked on first unlock. Does nothing if EntryID is not registered.
     *
     * @param EntryID  The EntryID of the entry to unlock.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void UnlockEntry(FName EntryID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API
    // Used by VCodexWidget to populate tabs, entry lists, and detail views.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player has unlocked this entry.
     * VCodexWidget uses this to decide full display vs silhouette vs hidden.
     *
     * @param EntryID  The EntryID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    bool IsEntryUnlocked(FName EntryID) const;

    /**
     * Returns the data asset for a specific EntryID.
     * Returns nullptr if not registered (logs a warning).
     * Widget uses this to populate the detail view.
     *
     * @param EntryID  The EntryID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    UVCodexData* GetEntryByID(FName EntryID) const;

    /**
     * Returns all entries for the given category, sorted alphabetically by Title.
     * Includes BOTH unlocked and non-secret locked entries.
     * Secret locked entries (bIsSecret=true) are excluded until unlocked.
     * Widget renders unlocked entries normally and locked (non-secret) as silhouettes.
     *
     * @param Category  The category to filter by.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    TArray<UVCodexData*> GetEntriesByCategory(EVCodexCategory Category) const;

    /**
     * Returns only the unlocked entries for the given category, sorted by Title.
     * Convenience method for progress counters and export.
     *
     * @param Category  The category to query.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    TArray<UVCodexData*> GetUnlockedEntriesByCategory(EVCodexCategory Category) const;

    /**
     * Searches all UNLOCKED entries for those whose Title or Content contains
     * the given keyword (case-insensitive). Returns matches sorted by category then title.
     * Secret locked entries are excluded from search results even if Keyword is exact.
     *
     * @param Keyword  The search string (minimum 2 characters recommended — widget enforces this).
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    TArray<UVCodexData*> SearchEntries(const FString& Keyword) const;

    /**
     * Returns the category display data asset for the given category.
     * Returns nullptr if no asset was assigned for this category (logs a warning).
     * Widget uses this for tab icons, header art, and category descriptions.
     *
     * @param Category  The EVCodexCategory to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    UVCodexCategoryData* GetCategoryData(EVCodexCategory Category) const;

    /**
     * Returns the total number of entries registered in the given category.
     * Includes both locked (non-secret) and unlocked entries.
     * Counts UVCodexCategoryData::TotalEntriesInCategory — the designer-declared total.
     * Widget shows this as the denominator: "X / GetCategoryTotalCount(Cat) Discovered".
     *
     * @param Category  The category to count.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    int32 GetCategoryTotalCount(EVCodexCategory Category) const;

    /**
     * Returns the number of entries the player has unlocked in the given category.
     * Paired with GetCategoryTotalCount() for the tab progress indicator.
     *
     * @param Category  The category to count.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    int32 GetCategoryUnlockedCount(EVCodexCategory Category) const;

    /**
     * Returns the total number of ALL registered entries across all categories.
     * Used for an optional full-Codex progress display.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    int32 GetTotalEntryCount() const;

    /**
     * Returns the total number of unlocked entries across all categories.
     * Paired with GetTotalEntryCount() for a master progress display.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    int32 GetTotalUnlockedCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // Called by VSaveManager during CollectSaveData() and DistributeLoadedData().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Copies UnlockedEntries TSet into SaveGame->CodexData.UnlockedEntryIDs TArray.
     * Called by VSaveManager before writing the save file.
     *
     * @param SaveGame  Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Restores UnlockedEntries from a loaded save game.
     * Does NOT re-fire OnEntryUnlocked for previously unlocked entries.
     * Called by VSaveManager after loading a save file.
     *
     * @param SaveGame  Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * EntryID → UVCodexData* map built from CodexDataAssets at Initialize().
     * O(1) lookup — avoids linear scans on every flag change event.
     * Not serialized — rebuilt from assets on every boot.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVCodexData>> EntryMap;

    /**
     * EVCodexCategory → UVCodexCategoryData* map built from CategoryDataAssets at Initialize().
     * One entry per category (9 total). Used by GetCategoryData().
     * Not serialized — rebuilt every boot.
     */
    UPROPERTY()
    TMap<uint8, TObjectPtr<UVCodexCategoryData>> CategoryMap;

    /**
     * Reverse index: UnlockCondition FName → list of EntryIDs that use that condition.
     * Allows O(1) lookup when a flag changes — find all entries to unlock without
     * scanning the full EntryMap. Built at Initialize().
     * Not serialized.
     */
    TMap<FName, TArray<FName>> ConditionToEntriesMap;

    /**
     * Set of EntryIDs the player has unlocked.
     * Serialized via FVCodexSaveData::UnlockedEntryIDs.
     */
    TSet<FName> UnlockedEntries;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VQuestManager::OnDecisionFlagChanged in Initialize().
     * When a flag changes to a non-zero value, looks up all entries with
     * matching UnlockCondition and calls UnlockEntry() for each.
     *
     * @param FlagName  The flag that changed.
     * @param NewValue  The new value. Entries unlock only when NewValue != 0.
     */
    UFUNCTION()
    void HandleFlagChanged(FName FlagName, int32 NewValue);

    /**
     * Bound to VCompanionManager::OnCompanionRecruited in Initialize().
     * Looks up all Codex entries whose UnlockCondition == CompanionID
     * and calls UnlockEntry() for each. Companion lore entries use the
     * CompanionID (e.g. "Keth") as their UnlockCondition.
     *
     * @param CompanionID  The ID of the companion just recruited.
     */
    UFUNCTION()
    void HandleCompanionRecruited(FName CompanionID);
};
