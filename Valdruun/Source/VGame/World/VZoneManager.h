#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/VZoneData.h"    // UVZoneData (also brings in EVKingdom, EVZoneType)
#include "VZoneManager.generated.h"

// Forward declarations — full includes are in VZoneManager.cpp.
class UVLeyLineSubsystem;
class UVWeatherSystem;
class UVTimeSubsystem;
class UVAudioManager;
class UVNPCManager;
class UVSpawnManager;
class UVWaystoneSubsystem;
class UVQuestManager;
class UVSaveManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a zone transition completes — all subsystems have been notified
 * and the CurrentZoneID has been updated.
 *
 * Blueprint binds this to:
 *   1. Trigger level streaming (load/unload the appropriate level)
 *   2. Show the VZoneTransitionWidget fade animation
 *   3. Call NotifyZoneLevelLoaded() after level streaming finishes
 *
 * @param PreviousZoneID  FName of the zone the player just left. NAME_None on
 *                        the very first transition from no zone.
 * @param NewZoneID       FName of the zone the player is entering.
 * @param NewZoneData     The full UVZoneData asset for the new zone — read
 *                        KingdomDisplayData from here for the transition widget.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVZMOnZoneTransitioned, FName, PreviousZoneID, FName, NewZoneID, UVZoneData*, NewZoneData);

/**
 * Broadcast when NotifyZoneLevelLoaded() is called — signals that the new
 * level's actors have registered and the world is ready for play.
 *
 * Blueprint binds this to start the VZoneTransitionWidget fade-in.
 * VSpawnManager::SpawnAllEligibleVolumes() has already been called by the
 * time this fires.
 *
 * @param ZoneID  The zone that is now fully loaded and ready.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnZoneLevelReady, FName, ZoneID);

/**
 * Broadcast when the player enters a zone for the very first time.
 * VQuestManager has already received the "FirstVisit_<ZoneID>" flag before
 * this delegate fires.
 *
 * @param ZoneID  The zone being visited for the first time.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnZoneFirstVisit, FName, ZoneID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVZoneManager
 *
 * A GameInstanceSubsystem that is the single point of truth for the player's
 * current location in the world and the coordinator for all zone transition
 * side-effects.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * 1. Zone registry: stores all UVZoneData assets (assigned in Blueprint class
 *    defaults) so any system can look up a zone by FName ZoneID at runtime.
 *
 * 2. Zone transitions: TransitionToZone(ZoneID) coordinates all subsystem
 *    notifications in the correct order then fires OnZoneTransitioned.
 *
 * 3. Level loaded notification: NotifyZoneLevelLoaded() is called by Blueprint
 *    after level streaming finishes; it triggers enemy spawning and fires
 *    OnZoneLevelReady so the transition widget can start the fade-in.
 *
 * 4. Zone queries: GetCurrentZoneData(), IsCurrentZoneSafe(), etc.
 *
 * ZONE TRANSITION SEQUENCE
 * ─────────────────────────
 * When TransitionToZone(ZoneID) is called:
 *   Step 1 — Validate the ZoneID is registered and chapter-unlocked.
 *   Step 2 — Record Previous/CurrentZoneID. Add to VisitedZones.
 *   Step 3 — Handle dungeon time pause/resume (VTimeSubsystem).
 *   Step 4 — Set zone weather (VWeatherSystem).
 *   Step 5 — Switch kingdom music (VAudioManager::SetCurrentKingdom).
 *   Step 6 — Despawn current world enemies (VSpawnManager::DespawnAllVolumes).
 *   Step 7 — Set initial Nullrift level if first visit (VLeyLineSubsystem).
 *   Step 8 — Set first-visit quest flag + auto-save mark (VQuestManager, VSaveManager).
 *   Step 9 — Broadcast OnZoneTransitioned. Blueprint starts level streaming + widget.
 *
 * Then when Blueprint calls NotifyZoneLevelLoaded():
 *   Step 10 — Spawn new zone enemies if zone is not safe (VSpawnManager).
 *   Step 11 — Broadcast OnZoneLevelReady. Blueprint starts the fade-in.
 *
 * WHY TWO STEPS?
 * ───────────────
 * VSpawnManager::SpawnAllEligibleVolumes() requires all AVSpawnVolume actors to
 * have registered themselves via BeginPlay(). Level streaming is asynchronous —
 * those actors aren't in the world yet when TransitionToZone() fires. Blueprint
 * calls NotifyZoneLevelLoaded() after the streaming load completes, at which
 * point all volumes are registered and ready to populate.
 *
 * GDD reference: § 7 — Cities, § 9 — Dungeon Design Standards, § 3.5 — Fast Travel
 * Phase 36 — Zone & Level Manager
 */
UCLASS()
class VGAME_API UVZoneManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA — set in Blueprint subclass class defaults
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All zone data assets in the game. Assign every DA_Zone_* asset here in
     * the Blueprint subclass (BP_VZoneManager) class defaults.
     * VZoneManager builds an internal FName→UVZoneData map from this array
     * during Initialize() so TransitionToZone() can look up any zone by ID
     * in O(1) time.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Registry")
    TArray<TObjectPtr<UVZoneData>> AllZoneDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds the internal ZoneRegistry map from AllZoneDataAssets.
     * Logs a warning for any asset with ZoneID = NAME_None (misconfigured).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears the registry and resets zone state on shutdown.
     * Called when returning to the main menu or closing the game.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE TRANSITIONS — PRIMARY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a transition to the given zone. Notifies all subsystems, updates
     * CurrentZoneID and PreviousZoneID, then fires OnZoneTransitioned.
     *
     * After this call, Blueprint should:
     *   1. Show the VZoneTransitionWidget (reads NewZoneData for display art).
     *   2. Trigger level streaming to load the new zone's level.
     *   3. Call NotifyZoneLevelLoaded() when the level has finished loading.
     *
     * This call FAILS (logs error, no-op) if:
     *   • ZoneID is not registered (not in AllZoneDataAssets).
     *   • ZoneID == CurrentZoneID (already here — prevents redundant transitions).
     *   • The zone's RequiredChapter > current chapter (zone is story-locked).
     *
     * @param ZoneID  The ZoneID FName of the destination zone.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone")
    void TransitionToZone(FName ZoneID);

    /**
     * Called by Blueprint after level streaming for the new zone has finished.
     * Spawns enemies (if the zone is not a safe zone) and fires OnZoneLevelReady.
     *
     * IMPORTANT: Call this AFTER all level actors have completed BeginPlay so
     * AVSpawnVolume actors are registered with VSpawnManager before
     * SpawnAllEligibleVolumes() is called. Calling it too early results in an
     * empty spawn because no volumes have registered yet.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone")
    void NotifyZoneLevelLoaded();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the ZoneID FName of the zone the player is currently in.
     * NAME_None if no zone has been entered yet (e.g. during the opening cinematic).
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    FName GetCurrentZoneID() const { return CurrentZoneID; }

    /**
     * Returns the ZoneID FName of the zone the player was in before the last
     * transition. NAME_None if this is the first zone entered.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    FName GetPreviousZoneID() const { return PreviousZoneID; }

    /**
     * Returns the UVZoneData asset for the player's current zone.
     * Returns nullptr if no zone has been entered yet.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    UVZoneData* GetCurrentZoneData() const;

    /**
     * Returns the UVZoneData asset for any registered zone by ZoneID.
     * Returns nullptr if the ZoneID is not registered in AllZoneDataAssets.
     *
     * @param ZoneID  The zone to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    UVZoneData* GetZoneDataByID(FName ZoneID) const;

    /**
     * Returns true if the current zone is safe (City or SafeZone type).
     * Safe zones have no enemy spawns and no Nullrift passive damage.
     * Returns false if no zone is active yet.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    bool IsCurrentZoneSafe() const;

    /**
     * Returns true if the current zone is timeless (Dungeon or BossArena type,
     * or bIsDungeon = true in the zone data). VTimeSubsystem is paused in these zones.
     * Returns false if no zone is active yet.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    bool IsCurrentZoneTimeless() const;

    /**
     * Returns true if the player has previously visited the given zone.
     * VisitedZones is populated in TransitionToZone() on first entry.
     *
     * @param ZoneID  The zone to check.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    bool HasVisitedZone(FName ZoneID) const;

    /**
     * Returns all ZoneIDs the player has visited in this session + previous saves.
     * VisitedZones is restored from save data by VZoneManager::RestoreFromSaveData().
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    TArray<FName> GetAllVisitedZones() const;

    /**
     * Returns the number of zones registered in AllZoneDataAssets.
     * Used for debug displays and editor validation.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    int32 GetRegisteredZoneCount() const { return ZoneRegistry.Num(); }

    /**
     * Returns the current Nullrift level for the player's current zone.
     * Convenience shortcut for VLeyLineSubsystem::GetZoneNullriftLevel(CurrentZoneID).
     * Returns 0.0 if no zone is active or LeyLineSubsystem is unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    float GetCurrentZoneNullriftLevel() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore the visited zone set and current zone ID from a saved game.
     * Called by VSaveManager during game load before the first level opens.
     *
     * After RestoreFromSaveData(), call TransitionToZone(SavedCurrentZoneID)
     * to actually load the saved zone's level.
     *
     * @param SavedVisitedZones  The set of ZoneIDs previously visited.
     * @param SavedCurrentZoneID The zone the player was in when they saved.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone|Save")
    void RestoreFromSaveData(const TArray<FName>& SavedVisitedZones,
                             FName SavedCurrentZoneID);

    /**
     * Returns all visited zone IDs as an array for serialization.
     * VSaveManager calls this when writing the world save data.
     */
    UFUNCTION(BlueprintPure, Category = "Zone|Save")
    TArray<FName> GetVisitedZonesForSave() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when TransitionToZone() completes all subsystem notifications.
     * Blueprint binds here to show the transition widget and trigger level streaming.
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FVZMOnZoneTransitioned OnZoneTransitioned;

    /**
     * Broadcast when NotifyZoneLevelLoaded() is called by Blueprint.
     * The zone is now fully ready — spawn volumes have been populated.
     * Blueprint binds here to start the transition widget fade-in.
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FVOnZoneLevelReady OnZoneLevelReady;

    /**
     * Broadcast on the player's first visit to a zone, BEFORE OnZoneTransitioned.
     * VQuestManager flag has already been set when this fires.
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FVOnZoneFirstVisit OnZoneFirstVisit;

    /**
     * Returns the current chapter number from VGameFlowManager.
     * Returns 0 if VGameFlowManager is unavailable (fail-open so early-game
     * zones with RequiredChapter = 0 always pass validation).
     * Used by VTraversalTriggerActor and VBlueprintQueryLibrary.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    int32 GetCurrentChapter() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * ZoneID of the zone the player is currently in.
     * Updated at the start of TransitionToZone() before any delegate fires.
     */
    UPROPERTY()
    FName CurrentZoneID = NAME_None;

    /**
     * ZoneID of the zone the player was in immediately before the current one.
     * NAME_None if no previous zone (first transition in the session).
     */
    UPROPERTY()
    FName PreviousZoneID = NAME_None;

    /**
     * All ZoneIDs the player has visited (this session and previous saves).
     * Used to determine first-visit logic and to serialize visited-zone data.
     */
    UPROPERTY()
    TSet<FName> VisitedZones;

    /**
     * Fast-lookup map built from AllZoneDataAssets during Initialize().
     * Key = ZoneID FName, Value = the UVZoneData asset.
     * O(1) lookup in TransitionToZone() and GetZoneDataByID().
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVZoneData>> ZoneRegistry;

    /**
     * True while the zone manager is mid-transition (between TransitionToZone()
     * and NotifyZoneLevelLoaded()). Guards against re-entrant transitions.
     */
    bool bTransitionInProgress = false;

    /**
     * True if VZoneManager called VTimeSubsystem::PauseTime() because the
     * current zone is a dungeon (bIsDungeon = true).
     * Tracked separately so we only call ResumeTime() if WE were the ones
     * who paused — VTimeSubsystem uses a reference count, and calling ResumeTime()
     * without a matching PauseTime() would incorrectly resume time paused by
     * another system (e.g. combat or a cutscene).
     */
    bool bTimePausedForDungeon = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Convert an EVKingdom enum value to the matching FName used by VAudioManager
     * (SetCurrentKingdom) and VKingdomIDs namespace constants.
     *
     * Returns NAME_None for EVKingdom::None — callers should skip the music call
     * in that case (no kingdom identity, no kingdom music to set).
     *
     * This helper centralizes the enum→FName mapping so it only lives in one place.
     *
     * @param Kingdom  The kingdom enum value to convert.
     * @return         The FName matching VKingdomIDs:: constants, or NAME_None.
     */
    static FName KingdomEnumToFName(EVKingdom Kingdom);

    /**
     * Validate that a requested zone transition is legal.
     * Logs the specific failure reason and returns false if invalid.
     *
     * Checks:
     *   1. ZoneID is not NAME_None.
     *   2. ZoneID exists in ZoneRegistry.
     *   3. ZoneID != CurrentZoneID (not already there).
     *   4. Zone's RequiredChapter <= current chapter.
     *   5. No transition is already in progress (bTransitionInProgress).
     *
     * @param ZoneID    The requested destination zone.
     * @param OutData   Set to the zone's UVZoneData if validation passes.
     * @return          True if the transition is allowed.
     */
    bool ValidateTransition(FName ZoneID, UVZoneData*& OutData) const;

    /**
     * Handle the VTimeSubsystem pause/resume logic for dungeon transitions.
     * Called inside TransitionToZone() after the new ZoneData is confirmed.
     *
     * Rules:
     *   • Leaving a dungeon (bTimePausedForDungeon == true)  → ResumeTime()
     *   • Entering a dungeon (NewZoneData->bIsDungeon == true) → PauseTime()
     *
     * @param NewZoneData  The zone being entered.
     */
    void HandleDungeonTimePause(const UVZoneData* NewZoneData);

};
