#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTutorialData.h"
#include "VTutorialManager.generated.h"


// Forward declarations — full types only needed in the .cpp
class UVValdruunSaveGame;
class UVGameEventDispatcher;
class UVDifficultySubsystem;


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Broadcast when a tutorial should be displayed to the player.
 * Blueprint creates/shows VTutorialWidget and calls ShowTutorial(Data) on it.
 *
 * @param TutorialData  The entry to display (never null when this fires).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnTutorialTriggered, UVTutorialData*, TutorialData);

/**
 * Broadcast when a Tier 3 Tutorial Log entry is newly unlocked.
 * Blueprint may show a brief "New entry in Tutorial Log" notification.
 *
 * @param TutorialID  The newly-unlocked log entry ID.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnLogEntryUnlocked, FName, TutorialID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVTutorialManager
 *
 * Central subsystem for the three-tier tutorial system.
 *
 * TIER OVERVIEW
 * ─────────────
 * Tier 1 (5 entries): Forced first-contact moments — movement, NPC interaction,
 *   dialogue choice, combat, item pickup. Never auto-dismissed; player must press
 *   the confirm button. Each fires exactly once per playthrough.
 *
 * Tier 2 (15 entries): Contextual one-shot hints. Fire once when a relevant
 *   gameplay moment is detected. Auto-dismiss after AutoDismissSeconds.
 *   Shown hints are saved in FVTutorialSaveData::ShownHintIDs so they never
 *   appear again. On The Woven Path (Easy), all Tier 2 hints are shown
 *   automatically when any new gameplay system becomes relevant.
 *
 * Tier 3 (17 entries): Tutorial Log — always available in the pause menu once
 *   unlocked. Voiced by Elder Bram. Unlocked one by one as the player encounters
 *   each system for the first time. Shown hints are saved in UnlockedLogEntryIDs.
 *
 * HOOKING INTO EVENTS
 * ────────────────────
 * In Initialize(), the manager binds to VGameEventDispatcher delegates:
 *   - OnCombatStarted    → fires Tier1 "Tutorial_CombatStart" + Hint_InCombatSkillMenu
 *   - OnItemPickedUp     → fires Tier1 "Tutorial_ItemPickup"
 *   - OnLevelUp          → Level 5 fires Hint_SecondWeaponSlot
 *   - OnCompanionRecruited → fires Hint_CompanionApproval
 *   - OnZoneTransitioned → city zones fire Hint_WaystoneCharge once
 *   - OnNullriftLevelChanged → 0.5+ fires Hint_NullriftWarning once
 * All other Tier 1/2 triggers are called directly via TryFireTutorial() from
 * Blueprints at the appropriate moment (first movement, dialogue choice, etc.).
 *
 * SAVE PERSISTENCE
 * ─────────────────
 * ShownHintIDs and UnlockedLogEntryIDs are saved via FVTutorialSaveData inside
 * UVValdruunSaveGame. VSaveManager must call SaveToSaveGame/LoadFromSaveGame
 * as part of its standard save/load flow.
 *
 * GDD reference: § 16 — Firstaria Opening & Tutorial
 * Phase 62 — Tutorial System
 */
UCLASS()
class VGAME_API UVTutorialManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VGameEventDispatcher delegates and registers all tutorial
     * DataAssets. Called automatically when the GameInstance is created.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds all delegate handles before the GameInstance is destroyed.
     * Prevents dangling handles if VGameEventDispatcher outlives this subsystem.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever a tutorial should be shown (Tier 1 or Tier 2 only).
     * Blueprint binds to this and calls VTutorialWidget::ShowTutorial().
     */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Tutorial")
    FVOnTutorialTriggered OnTutorialTriggered;

    /**
     * Fires when a Tier 3 Tutorial Log entry is newly unlocked.
     * Blueprint may show a one-line "New Tutorial Log entry" notification.
     */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Tutorial")
    FVOnLogEntryUnlocked OnLogEntryUnlocked;


    // ─────────────────────────────────────────────────────────────────────
    // TRIGGERING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to fire a tutorial by ID. The manager:
     *   1. Looks up the UVTutorialData asset by TutorialID.
     *   2. For Tier 1: fires only if not already in ShownHintIDs.
     *   3. For Tier 2: fires only if not in ShownHintIDs; auto-shows if Woven Path.
     *   4. For Tier 3: calls UnlockLogEntry() instead (does not fire OnTutorialTriggered).
     *   5. Marks the ID as shown and broadcasts OnTutorialTriggered for Tier 1/2.
     *
     * Call this from Blueprint at every first-time gameplay moment (first movement,
     * first time the inventory is opened, first time break is possible, etc.).
     * The manager is idempotent — calling TryFireTutorial on an already-shown
     * entry is a safe no-op.
     *
     * @param TutorialID  ID of the tutorial to attempt to show.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial")
    void TryFireTutorial(FName TutorialID);

    /**
     * Unlock a Tier 3 Tutorial Log entry if not already unlocked.
     * Broadcasts OnLogEntryUnlocked once on first call.
     * Subsequent calls for the same ID are no-ops.
     *
     * This is also called internally by TryFireTutorial when the tier is Tier3_Log.
     *
     * @param TutorialID  ID of the log entry to unlock.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial")
    void UnlockLogEntry(FName TutorialID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the Tier 1 or Tier 2 tutorial with this ID has already
     * been shown this playthrough (it is in ShownHintIDs).
     *
     * @param TutorialID  The ID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    bool HasSeenHint(FName TutorialID) const;

    /**
     * Returns true if the Tier 3 Tutorial Log entry with this ID has been unlocked.
     *
     * @param TutorialID  The ID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    bool IsLogEntryUnlocked(FName TutorialID) const;

    /**
     * Returns all Tier 3 Tutorial Log entries that are currently unlocked,
     * optionally filtered by category. Returns all categories if Category == All.
     *
     * @param Category  Category filter. EVTutorialCategory::All returns everything.
     * @return          Array of UVTutorialData pointers for matching unlocked entries.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    TArray<UVTutorialData*> GetUnlockedLogEntries(EVTutorialCategory Category) const;

    /**
     * Returns the UVTutorialData asset for the given ID, or null if not registered.
     * Blueprint can use this to get the data for a hint it wants to display manually.
     *
     * @param TutorialID  The ID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    UVTutorialData* GetTutorialData(FName TutorialID) const;

    /**
     * Returns true if the current difficulty is The Woven Path (Easy).
     * Used internally to decide whether to auto-show all Tier 2 hints.
     * Blueprint can also read this to show a "Tutorial Mode" indicator.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    bool IsWovenPathDifficulty() const;


    // ─────────────────────────────────────────────────────────────────────
    // DATA REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a tutorial DataAsset with the manager.
     * Called from Blueprint (e.g. from the game mode's BeginPlay or a
     * DataRegistry-style Blueprint subclass) once per asset at startup.
     *
     * The manager builds an internal TMap<FName, UVTutorialData*> from
     * registered assets so TryFireTutorial can look them up by ID in O(1).
     *
     * @param TutorialData  The data asset to register. Logs a warning if TutorialID
     *                      is already registered (duplicate entry in the editor).
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Setup")
    void RegisterTutorial(UVTutorialData* TutorialData);

    /**
     * Register multiple tutorial DataAssets at once.
     * Calls RegisterTutorial() on each entry in the array.
     * Blueprint DataRegistry subclass passes all tutorial assets here in BeginPlay.
     *
     * @param Tutorials  Array of all tutorial data assets to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Setup")
    void RegisterAllTutorials(const TArray<UVTutorialData*>& Tutorials);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE PERSISTENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Write ShownHintIDs and UnlockedLogEntryIDs into the save game object.
     * Called by VSaveManager::CollectSaveData() before writing to disk.
     *
     * @param SaveGame  The save object to write into. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Save")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Read ShownHintIDs and UnlockedLogEntryIDs from a loaded save.
     * Called by VSaveManager::ApplySaveData() after loading from disk.
     *
     * @param SaveGame  The loaded save object to read from. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Save")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);

    /**
     * Reset all tutorial progress (ShownHintIDs and UnlockedLogEntryIDs).
     * Called by VNewGamePlusManager when resetting story state for NG+.
     * Hints always restart from scratch on a new playthrough.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Save")
    void ResetAllProgress();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Registry of all known tutorial entries keyed by TutorialID.
     * Populated via RegisterTutorial() at startup.
     * TMap for O(1) lookup — we never iterate the whole map per frame.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVTutorialData>> TutorialRegistry;

    /**
     * IDs of Tier 1 and Tier 2 tutorials that have been shown this playthrough.
     * Maintained as a TSet internally; serialized to/from TArray for save game
     * compatibility (USaveGame cannot serialize TSet<FName>).
     */
    TSet<FName> ShownHintIDs;

    /**
     * IDs of Tier 3 Tutorial Log entries that have been unlocked.
     * Same TSet-to-TArray serialization pattern as ShownHintIDs.
     */
    TSet<FName> UnlockedLogEntryIDs;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS (bound to VGameEventDispatcher in Initialize)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when a new combat encounter starts.
     * Triggers Tier 1 "Tutorial_CombatStart" and unlocks Log_ATBSystem.
     */
    UFUNCTION()
    void HandleCombatStarted(FName FirstEnemyName, bool bIsBossEncounter);

    /**
     * Fired when any item is picked up from the world or granted.
     * Triggers Tier 1 "Tutorial_ItemPickup" on the very first pickup.
     */
    UFUNCTION()
    void HandleItemPickedUp(FName ItemID, int32 Quantity);

    /**
     * Fired when any party member gains a level.
     * At Level 5 fires Hint_SecondWeaponSlot and unlocks Log_ClassSystem.
     */
    UFUNCTION()
    void HandleLevelUp(FName CharacterName, int32 NewLevel);

    /**
     * Fired when a companion is first recruited to the roster.
     * Triggers Hint_CompanionApproval and unlocks Log_Companions.
     */
    UFUNCTION()
    void HandleCompanionRecruited(FName CompanionID);

    /**
     * Fired after each zone transition.
     * On the first city zone arrival, fires Hint_WaystoneCharge.
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);

    /**
     * Fired when Nullrift corruption level changes in any zone.
     * At >= 0.5 fires Hint_NullriftWarning and unlocks Log_Nullrift.
     */
    UFUNCTION()
    void HandleNullriftLevelChanged(FName ZoneID, float NewLevel);

    /**
     * Fired when the Burst Bar activates for any party member.
     * Triggers Hint_BurstBar and unlocks Log_BurstPhase.
     */
    UFUNCTION()
    void HandleBurstPhaseStarted(FName CharacterName);

    /**
     * Fired when a chain reaction fires.
     * Triggers Hint_ChainReaction and unlocks Log_ChainReactions.
     */
    UFUNCTION()
    void HandleQuestCompleted(FName QuestID);


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Internal fire path for Tier 1/2 tutorials.
     * Marks the ID as shown and broadcasts OnTutorialTriggered.
     * Caller must already verify the entry has not been shown.
     *
     * @param Data  The tutorial to show. Must not be null.
     */
    void FireTutorial(UVTutorialData* Data);

    /**
     * Returns true if the given ZoneID is a city zone (not a dungeon or
     * overworld path). Used to determine if Hint_WaystoneCharge should fire.
     * Checks the suffix pattern: city zones contain "City" or appear in VCityIDs.
     *
     * @param ZoneID  Zone identifier to evaluate.
     */
    bool IsCityZone(FName ZoneID) const;
};
