// VCompanionObservationSystem.h
// Manages companion world-observation lines - ambient comments companions make
// about the environment around them (zones, Nullrift, anchors, day/night, etc.).
//
// Observations are distinct from banter (event-driven, short) and party reactions
// (companion-to-companion). Observations are about the world itself and have a
// longer cooldown (60s default) to feel like genuine remarks.
//
// Architecture mirrors VBanterManager with a 4-gate eligibility filter
// and the bFireOncePerPlaythrough mechanic from VCompanionRelationshipManager.
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVObservationTrigger, EVApprovalTier
#include "Companions/VBanterManager.h"   // FVBanterLine (reused for broadcast)
#include "VCompanionObservationSystem.generated.h"

// Forward declarations
class UVObservationData;

/**
 * UVCompanionObservationSystem
 *
 * UGameInstanceSubsystem that fires companion world-observation lines when
 * the party encounters specific world states. Observation lines are broadcast
 * as FVBanterLine via VGameEventDispatcher::OnObservationFired so Blueprint
 * can display them through the existing VBanterWidget pipeline.
 *
 * IMPORTANT - First-visit zone tracking:
 *   ZoneFirstVisit observations fire only once per zone per playthrough.
 *   The system tracks visited zones in FirstVisitedZones TSet<FName>.
 *   VSaveManager must call SaveFirstVisitedZones() and RestoreFirstVisitedZones()
 *   to persist this across sessions (stored as TArray<FName> in save data since
 *   TSet is not serializable in USaveGame).
 *
 * IMPORTANT - bFireOncePerPlaythrough on observations:
 *   Individual assets can also flag themselves as fire-once. The system tracks
 *   these by DataAsset GetFName() in FiredObservationAssetNames TSet<FName>.
 *   This is separate from zone first-visit tracking.
 *
 * Blueprint setup (Phase 78):
 *   1. At startup, call RegisterAllObservations() with all DA_Observation_* assets.
 *   2. Bind VGameEventDispatcher::OnObservationFired to show the line in VBanterWidget.
 *   3. VSaveManager calls SaveFirstVisitedZones() on save and RestoreFirstVisitedZones() on load.
 *   4. VNewGamePlusManager calls ResetObservationHistory() at NG+ start.
 */
UCLASS()
class VGAME_API UVCompanionObservationSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ── Subsystem lifecycle ───────────────────────────────────────────────────

    /**
     * Binds to VGameEventDispatcher world events.
     * Called automatically after all GameInstanceSubsystems are initialized.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Removes delegate bindings and clears runtime state. */
    virtual void Deinitialize() override;


    // ── Registration ─────────────────────────────────────────────────────────

    /**
     * Registers all observation DataAssets for use by the system.
     * Must be called at startup (GameMode BeginPlay) before any world events fire.
     * Assets with TriggerEvent == None or SpeakerID == NAME_None are skipped.
     *
     * @param InObservations  All DA_Observation_* assets to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Observations")
    void RegisterAllObservations(const TArray<UVObservationData*>& InObservations);


    // ── Manual Trigger ────────────────────────────────────────────────────────

    /**
     * Manually triggers an observation check for the given event.
     * Use for scripted world moments not covered by auto-detected dispatcher events.
     *
     * @param Trigger    The observation trigger type.
     * @param ContextID  Optional context narrowing (ZoneID, ItemID, etc.).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Observations")
    void TriggerObservationCheck(EVObservationTrigger Trigger, FName ContextID);


    // ── Save / Load ───────────────────────────────────────────────────────────

    /**
     * Serializes the first-visited zones and fired asset names for persistence.
     * VSaveManager calls this before writing FVProtagonistSaveData.
     * Converts TSet<FName> to TArray<FName> for USaveGame compatibility.
     *
     * @param OutZoneArray  Receives the list of visited zone IDs.
     */
    void SaveFirstVisitedZones(TArray<FName>& OutZoneArray) const;

    /**
     * Restores first-visited zone data from a loaded save.
     * Converts TArray<FName> back to TSet<FName> for O(1) lookup.
     *
     * @param InZoneArray  The persisted zone IDs from save data.
     */
    void RestoreFirstVisitedZones(const TArray<FName>& InZoneArray);

    /**
     * Clears all observation history (visited zones, fired once-only observations).
     * Called by VNewGamePlusManager at NG+ start so companions see the world fresh.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Observations")
    void ResetObservationHistory();


private:

    // ── Dispatcher event handlers ─────────────────────────────────────────────

    /** Bound to VGameEventDispatcher::OnZoneTransitioned. */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);

    /** Bound to VGameEventDispatcher::OnNullriftLevelChanged. */
    UFUNCTION()
    void HandleNullriftLevelChanged(FName ZoneID, float NewLevel);

    /** Bound to VGameEventDispatcher::OnAnchorDestroyed. */
    UFUNCTION()
    void HandleAnchorDestroyed(FName AnchorID);

    /** Bound to VGameEventDispatcher::OnDayChanged. */
    UFUNCTION()
    void HandleDayChanged(int32 NewDayNumber);


    // ── Line selection ────────────────────────────────────────────────────────

    /**
     * Core selection pipeline. Runs the 4-gate eligibility filter and staleness
     * selection algorithm, then fires the chosen observation.
     *
     * @param Trigger    The observation trigger type.
     * @param ContextID  Optional context (ZoneID, AnchorID, etc.).
     */
    void SelectAndFireObservation(EVObservationTrigger Trigger, FName ContextID);

    /**
     * Builds the pool of eligible observations for the given parameters.
     * Applies 4 eligibility gates:
     *   1. Speaker is in active party (VCompanionManager::IsCompanionActive)
     *   2. Context filter matches (or is NAME_None)
     *   3. Approval tier gate (VApprovalSystem::IsAtLeastTier)
     *   4. Quest flag gate (VQuestManager::GetFlag)
     * bFireOncePerPlaythrough is checked separately before calling this function.
     */
    TArray<UVObservationData*> GetEligibleObservations(EVObservationTrigger Trigger, FName ContextID);

    /**
     * Picks the speaker with the oldest last-observation timestamp, then selects
     * a random observation from that speaker's eligible pool.
     * Returns nullptr if the pool is empty.
     */
    UVObservationData* SelectByStalenesss(const TArray<UVObservationData*>& EligibleObservations);

    /**
     * Builds and broadcasts the FVBanterLine via VGameEventDispatcher::BroadcastObservationFired().
     * Also marks bFireOncePerPlaythrough assets as fired and updates cooldown timestamps.
     */
    void FireObservationLine(UVObservationData* Selected, FName ContextID);

    /**
     * Returns true if the asset has already fired this playthrough (bFireOncePerPlaythrough).
     * Keyed by DataAsset GetFName() so renaming the asset resets the tracking - acceptable.
     */
    bool HasObservationFired(UVObservationData* Asset) const;


    // ── State ─────────────────────────────────────────────────────────────────

    /**
     * All registered observations, indexed by TriggerEvent.
     * Populated by RegisterAllObservations() at startup.
     */
    TMap<EVObservationTrigger, TArray<TObjectPtr<UVObservationData>>> ObservationRegistry;

    /**
     * Zone IDs visited for the first time this playthrough.
     * ZoneFirstVisit observations only fire when a zone is NOT in this set.
     * The zone is added immediately on first arrival, before the observation fires.
     * Persisted across sessions via SaveFirstVisitedZones / RestoreFirstVisitedZones.
     */
    TSet<FName> FirstVisitedZones;

    /**
     * DataAsset FNames of bFireOncePerPlaythrough observations that have already fired.
     * Keyed by UVObservationData::GetFName() (e.g. "DA_Observation_Vael_ZoneFirstVisit_Ashenveil_01").
     * Session-only — not saved separately from the FirstVisitedZones (zone visits cover the
     * most common use case; asset-level tracking handles edge cases).
     */
    TSet<FName> FiredObservationAssetNames;

    /**
     * Timestamp (FPlatformTime::Seconds) of the last observation line that fired globally.
     * Enforces ObservationGlobalCooldownSeconds between any two observation lines.
     */
    double LastGlobalObservationTime = 0.0;

    /**
     * Per-companion timestamp of their last observation.
     * Uses the same cooldown constant as the global cooldown (60s) to prevent
     * a single companion monopolising all observations.
     */
    TMap<FName, double> CompanionLastObservationTime;

    /**
     * Tracks zone Nullrift levels for threshold-based observation gating.
     * A NullriftZoneEntered observation fires when the zone crosses above 0.5
     * (moderate corruption). Tracks per-zone to avoid re-firing on minor fluctuations.
     */
    TMap<FName, float> LastKnownNullriftLevel;
};
