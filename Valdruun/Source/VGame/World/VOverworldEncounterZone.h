#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VOverworldPathData.h"
#include "VOverworldEncounterZone.generated.h"

// Forward declarations — full includes in .cpp.
class UVEncounterData;
class UVEncounterManager;
class UVTimeSubsystem;
class UVLeyLineSubsystem;
class UVCompanionManager;
class UVZoneManager;
class UVGameFlowManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a combat encounter on the active path is ready to begin.
 * VGameFlowManager (or a Blueprint coordinator) binds here to trigger the
 * actual battle transition via VEncounterManager::InitiateEncounter().
 *
 * @param EncounterData  The encounter to run. Never null when this fires.
 * @param EncounterIndex One-based index into the current crossing (1 of N, 2 of N, etc.)
 * @param TotalEncounters Total number of encounters on this crossing.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnPathEncounterReady,
    UVEncounterData*, EncounterData,
    int32, EncounterIndex,
    int32, TotalEncounters);

/**
 * Broadcast when an optional path event fires between two encounters.
 * Blueprint handles the actual event presentation (item overlay, dialogue, etc.)
 * based on the EventType field.
 *
 * @param PathEvent  The event that fired. EventID can be used to look up
 *                   dialogue tables or item data in the appropriate manager.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnPathEventFired, FVPathEvent, PathEvent);

/**
 * Broadcast when the player arrives at the destination after completing
 * all encounters on the path. Blueprint calls VZoneManager::TransitionToZone()
 * on receipt to trigger the zone load.
 *
 * @param DestinationZoneID  FName of the zone the player is entering.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnPathWalkComplete, FName, DestinationZoneID);

/**
 * Broadcast when a night ambush warning fires at path start.
 * Blueprint shows a brief "The night feels dangerous" screen overlay.
 * The actual ambush chance increase is already baked into the encounter data
 * passed to OnPathEncounterReady — this delegate is notification-only.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnNightAmbushWarning);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVOverworldEncounterZone
 *
 * A GameInstanceSubsystem that manages the "walking" flow when the player
 * chooses to traverse a path on foot rather than fast-travel.
 *
 * WHAT THIS IS
 * ─────────────
 * VOverworldEncounterZone is the state machine for a path crossing. It:
 *   1. Accepts a PathID from VOverworldPathWidget when the player chooses Walk.
 *   2. Draws a sequence of encounter data assets from the path's encounter table.
 *   3. Fires each encounter in order via OnPathEncounterReady (delegating the
 *      actual combat to VEncounterManager).
 *   4. Between each encounter, rolls the path's optional event table and fires
 *      any events that trigger.
 *   5. After all encounters complete, fires OnPathWalkComplete with the
 *      destination ZoneID so Blueprint can call VZoneManager::TransitionToZone().
 *
 * WHAT THIS IS NOT
 * ─────────────────
 * VOverworldEncounterZone does NOT run combat (that is VEncounterManager) and
 * does NOT load levels (that is VZoneManager). It is purely a sequencing layer
 * between the path widget decision and the actual arrival at the destination.
 *
 * ENCOUNTER SELECTION
 * ────────────────────
 * On BeginPathWalk(), the subsystem draws EncounterCount entries from the
 * path's EncounterTable without replacement, shuffled using a seeded random
 * draw. Night modifier: if VTimeSubsystem reports Night, a NullriftWarning
 * event is injected at the front of the event table and the night ambush
 * warning delegate fires. Actual per-encounter ambush chance adjustment is
 * handled by VEncounterManager — this system only notifies of the condition.
 *
 * NULLRIFT ENCOUNTERS
 * ────────────────────
 * If the current zone's Nullrift level is Stage 2 or higher
 * (VLeyLineSubsystem::GetZoneNullriftStage >= Stage2), the subsystem fires
 * a NullriftWarning event before the first encounter of a crossing.
 * This is the gameplay signal for Blueprint to show the corruption overlay
 * and for future systems to inject Riftborn encounter weighting.
 *
 * COMPANION DIALOGUE EVENTS
 * ──────────────────────────
 * CompanionDialogue events in the path's OptionalEventTable have a
 * RequiredCompanionID. If that companion is in the active party
 * (VCompanionManager::IsCompanionActive), the event fires with that companion's
 * ID in the FVPathEvent payload. Blueprint routes it to the dialogue overlay.
 * Companions with specific path affinities (from GDD):
 *   Keth    — wilderness paths, Riftborn signs, predator territory
 *   Voss    — rocky / geological terrain, mining paths
 *   Cassin  — trade roads, suspicious travellers, political borders
 *
 * PERSISTENCE
 * ────────────
 * Walk state is session-only — if the player quits mid-path, the crossing
 * resets. Only the destination arrival is persisted (VZoneManager handles that).
 *
 * GDD reference: §3.5 — Walking vs Fast Travel, §12 — Companion Reactions
 * Phase 47 — Overworld Encounter Zone
 */
UCLASS()
class VALDRUUN_API UVOverworldEncounterZone : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem references used during path walks so they don't need
     * lookup mid-encounter. Binds to VEncounterManager::OnEncounterComplete so
     * walk state automatically advances when each battle ends.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds from VEncounterManager::OnEncounterComplete and clears walk state.
     * Ensures no dangling delegates if the subsystem is torn down mid-walk.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // WALK CONTROL — PRIMARY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a path walk for the given path. Called by VOverworldPathWidget when
     * the player confirms the Walk choice.
     *
     * What this does:
     *   1. Validates PathData is non-null and has at least one encounter in its table.
     *   2. Validates the path's RequiredChapter <= current chapter.
     *   3. Clamps EncounterCount to [OverworldMinEncounters, OverworldMaxEncounters].
     *   4. Draws encounter sequence from EncounterTable (no replacement).
     *   5. If night: fires OnNightAmbushWarning before the first encounter.
     *   6. If Nullrift Stage 2+: injects a NullriftWarning event at sequence start.
     *   7. Fires the first encounter via AdvanceToNextEncounter().
     *
     * Fails silently with a log error if:
     *   - PathData is null
     *   - EncounterTable has fewer entries than EncounterCount (logs warning; uses all)
     *   - A walk is already in progress (bWalkInProgress == true)
     *   - Chapter gate not met
     *
     * @param InPathData  The path asset defining this crossing. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Walk")
    void BeginPathWalk(UVOverworldPathData* InPathData);

    /**
     * Called when the player wins a combat encounter on the current path.
     * Bound to VEncounterManager::OnEncounterComplete in Initialize().
     * Rolls optional events for between this encounter and the next,
     * then either fires the next encounter or completes the walk.
     *
     * If the player LOST (bPlayerWon == false), the walk is abandoned.
     * Blueprint should handle the game-over flow — this system resets walk state.
     *
     * @param EncounterID  ID of the encounter that just ended (from VEncounterData).
     * @param bPlayerWon   True if the party survived.
     */
    UFUNCTION()
    void HandleEncounterComplete(FName EncounterID, bool bPlayerWon);

    /**
     * Immediately abort the current walk without completing it.
     * Used if a quest event overrides travel mid-walk, or for testing.
     * Resets walk state. Does NOT fire OnPathWalkComplete.
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Walk")
    void AbortPathWalk();


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if a path walk is currently in progress (started but not yet
     * complete). Use to guard UI and fast travel access during an active crossing.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    bool IsWalkInProgress() const { return bWalkInProgress; }

    /**
     * Returns the data asset for the path currently being walked.
     * Returns nullptr if no walk is in progress.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    UVOverworldPathData* GetCurrentPathData() const { return CachedPathData; }

    /**
     * Returns the one-based index of the encounter currently in progress.
     * Example: if this is the second of four encounters, returns 2.
     * Returns 0 if no walk is in progress.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    int32 GetCurrentEncounterIndex() const { return CurrentEncounterIndex; }

    /**
     * Returns the total number of encounters selected for the current crossing.
     * Returns 0 if no walk is in progress.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    int32 GetTotalEncounterCount() const { return SelectedEncounters.Num(); }

    /**
     * Returns the destination ZoneID for the active walk.
     * Returns NAME_None if no walk is in progress.
     * Blueprint path widget uses this for the confirmation display before travel.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    FName GetDestinationZoneID() const;

    /**
     * Returns true if the current time is Night AND a walk is in progress.
     * VOverworldPathWidget calls this to show the "night path" warning icon.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Walk")
    bool IsNightWalk() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a combat encounter on the path is ready to begin.
     * Blueprint coordinator binds here to call VEncounterManager::InitiateEncounter()
     * with the provided EncounterData.
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Walk")
    FVOnPathEncounterReady OnPathEncounterReady;

    /**
     * Fires when an optional event triggers between encounters.
     * Blueprint handles presentation — item pickup overlay, dialogue line, etc.
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Walk")
    FVOnPathEventFired OnPathEventFired;

    /**
     * Fires after all encounters are complete and the player arrives at the destination.
     * Blueprint calls VZoneManager::TransitionToZone() on this delegate's ZoneID.
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Walk")
    FVOnPathWalkComplete OnPathWalkComplete;

    /**
     * Fires at the start of a night crossing, before the first encounter.
     * Blueprint shows a brief "the night feels dangerous" warning overlay.
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Walk")
    FVOnNightAmbushWarning OnNightAmbushWarning;


private:

    // ─────────────────────────────────────────────────────────────────────
    // WALK STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True while a path crossing is in progress.
     * Set true in BeginPathWalk(), cleared in CompleteWalk() and AbortPathWalk().
     */
    bool bWalkInProgress = false;

    /**
     * The path data asset for the current crossing.
     * Cleared to nullptr when the walk ends.
     */
    UPROPERTY()
    TObjectPtr<UVOverworldPathData> CachedPathData = nullptr;

    /**
     * The sequence of encounter assets drawn at walk start.
     * Size == EncounterCount from CachedPathData (clamped).
     * Consumed in order: CurrentEncounterIndex is the next array slot to fire.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVEncounterData>> SelectedEncounters;

    /**
     * Index of the NEXT encounter to fire (zero-based into SelectedEncounters).
     * 0 at walk start. Incremented by AdvanceToNextEncounter().
     * When this equals SelectedEncounters.Num(), the walk is complete.
     */
    int32 CurrentEncounterIndex = 0;

    /**
     * Event types that have already fired on this crossing.
     * Used to prevent duplicate events of the same category
     * (at most one of each EVPathEventType per walk).
     */
    TSet<EVPathEventType> FiredEventTypes;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // Cached in Initialize() — subsystem lifetimes guaranteed to exceed ours.
    // ─────────────────────────────────────────────────────────────────────

    /** For detecting Night time zone (ambush bonus + night warnings). */
    UPROPERTY()
    TObjectPtr<UVTimeSubsystem> CachedTimeSub = nullptr;

    /** For reading zone Nullrift level (Stage 2+ injects warning event). */
    UPROPERTY()
    TObjectPtr<UVLeyLineSubsystem> CachedLeyLineSub = nullptr;

    /** For checking active companions (companion dialogue event filtering). */
    UPROPERTY()
    TObjectPtr<UVCompanionManager> CachedCompanionMgr = nullptr;

    /** For current zone ID (used to read Nullrift level on the departure zone). */
    UPROPERTY()
    TObjectPtr<UVZoneManager> CachedZoneMgr = nullptr;

    /** For chapter validation (RequiredChapter check at walk start). */
    UPROPERTY()
    TObjectPtr<UVGameFlowManager> CachedFlowMgr = nullptr;

    /** For binding to OnEncounterComplete to advance walk state after each battle. */
    UPROPERTY()
    TObjectPtr<UVEncounterManager> CachedEncounterMgr = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fire the encounter at CurrentEncounterIndex via OnPathEncounterReady.
     * Increments CurrentEncounterIndex after broadcasting.
     * If CurrentEncounterIndex was already at the end, calls CompleteWalk() instead.
     */
    void AdvanceToNextEncounter();

    /**
     * Roll all optional events in CachedPathData->OptionalEventTable.
     * For each entry: check companion requirement, roll TriggerChance, check
     * FiredEventTypes dedup. Events that pass all checks are broadcast via
     * OnPathEventFired and their type added to FiredEventTypes.
     *
     * Called between encounters (after HandleEncounterComplete, before the next
     * AdvanceToNextEncounter call).
     */
    void RollOptionalEvents();

    /**
     * Complete the walk: clear state, broadcast OnPathWalkComplete with the
     * destination ZoneID from CachedPathData->ToZone.
     */
    void CompleteWalk();

    /**
     * Build the SelectedEncounters array from the path's EncounterTable.
     * Draws EncounterCount entries without replacement using a random shuffle.
     * Skips null entries and logs a warning for each one found.
     * Falls back to fewer encounters if the table is smaller than EncounterCount.
     */
    void BuildEncounterSequence();

    /**
     * Returns the current chapter from VGameFlowManager.
     * Returns 0 if VGameFlowManager is unavailable (fail-open for chapter gate).
     */
    int32 GetCurrentChapter() const;
};
