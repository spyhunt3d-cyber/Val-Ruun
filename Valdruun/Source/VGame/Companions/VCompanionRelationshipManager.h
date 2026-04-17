// VCompanionRelationshipManager.h
// Tracks directional relationship values between companion pairs and fires
// tier-change notifications when a value crosses a threshold.
//
// This system answers: "How does Cassin feel about Vael?" (directional).
// Relationship values are stored as "SubjectID|ObjectID" -> int32 in a TMap.
// The key uses FString (not FName) because FName is case-insensitive, which
// causes hash collisions for pipe-delimited composite keys.
//
// Tier thresholds (from VGameConstants.h):
//   0  - 19  = Distant  (default, no stored entry needed)
//   20 - 49  = Cordial
//   50 - 79  = Close
//   80 - 100 = Bonded
//
// Negative values (-50 to -1) represent tension/animosity.
// All values clamped to [RelationshipValueMin, RelationshipValueMax].
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVRelationshipTier
#include "VCompanionRelationshipManager.generated.h"

// Forward declarations - full includes only in .cpp
class UVRelationshipData;
struct FVProtagonistSaveData;

// ─── Delegate Declarations ─────────────────────────────────────────────────────

/**
 * Fires when two companions' relationship crosses a tier boundary.
 * Blueprint campfire managers and party-reaction widgets bind to this to
 * trigger pair campfire scenes when both companions reach Warm tier.
 * Broadcasts for Subject→Object (and again for Object→Subject if bBidirectional).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRelationshipTierChangedBP,
    FName, SubjectCompanionID,
    FName, ObjectCompanionID,
    EVRelationshipTier, NewTier);

// ──────────────────────────────────────────────────────────────────────────────

/**
 * UVCompanionRelationshipManager
 *
 * UGameInstanceSubsystem that manages all companion-to-companion relationship
 * values. Lives for the lifetime of the game instance (survives level transitions).
 *
 * IMPORTANT - Directional model:
 *   "Cassin|Vael" (Cassin's feelings toward Vael) and
 *   "Vael|Cassin" (Vael's feelings toward Cassin) are separate entries.
 *   An asymmetric relationship is valid and intentional (e.g. Cassin trusts
 *   Vael deeply but Vael is still guarded around Cassin after a past betrayal).
 *
 * Blueprint setup (Phase 78):
 *   1. At startup (GameMode or DataRegistry BeginPlay), call RegisterAllRelationshipEvents()
 *      with all DA_Relationship_* assets.
 *   2. VPartyReactionSystem and VCompanionObservationSystem call ModifyRelationship()
 *      after a line fires (not before - the value change is the consequence, not the gate).
 *   3. Bind VGameEventDispatcher::OnRelationshipTierChanged to show tier-promotion UI.
 *   4. VSaveManager calls SaveToSaveData() on save and RestoreFromSaveData() on load.
 */
UCLASS()
class VGAME_API UVCompanionRelationshipManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ── Delegates ─────────────────────────────────────────────────────────────

    /**
     * Fires when a relationship tier changes (e.g., Cordial → Close).
     * Blueprint campfire managers bind here to check pair scene eligibility
     * without needing to go through VGameEventDispatcher.
     * Always fires; use IsAtLeastTier() inside the handler to gate scene triggers.
     */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Relationships")
    FOnRelationshipTierChangedBP OnRelationshipTierChanged;


    // ── Subsystem lifecycle ───────────────────────────────────────────────────

    /**
     * Initializes the empty relationship map.
     * Called automatically by the GameInstance after all subsystems are created.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clears all registered events and relationship values. */
    virtual void Deinitialize() override;


    // ── Registration ─────────────────────────────────────────────────────────

    /**
     * Registers all relationship event DataAssets used by the system.
     * Must be called at startup (GameMode BeginPlay) before any gameplay events fire.
     * Assets with invalid fields (TriggerEvent == None, SubjectCompanionID == NAME_None
     * AND ObjectCompanionID == NAME_None) are skipped with a Warning log.
     *
     * @param InRelationshipEvents  All DA_Relationship_* assets to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Relationships")
    void RegisterAllRelationshipEvents(const TArray<UVRelationshipData*>& InRelationshipEvents);


    // ── Value Access ─────────────────────────────────────────────────────────

    /**
     * Returns the current relationship value that SubjectID has toward ObjectID.
     * Returns 0 (Distant) if no entry exists (pairs start at 0 by default).
     *
     * @param SubjectCompanionID  The companion whose feelings we are reading.
     * @param ObjectCompanionID   The companion they have feelings toward.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Relationships")
    int32 GetRelationshipValue(FName SubjectCompanionID, FName ObjectCompanionID) const;

    /**
     * Returns the relationship tier (Distant/Cordial/Close/Bonded) for a pair.
     * Derived from the current value using the tier thresholds in VGameConstants.h.
     * Negative values always return Distant regardless of magnitude.
     *
     * @param SubjectCompanionID  The companion whose feelings we are reading.
     * @param ObjectCompanionID   The companion they have feelings toward.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Relationships")
    EVRelationshipTier GetRelationshipTier(FName SubjectCompanionID, FName ObjectCompanionID) const;

    /**
     * Returns true if SubjectID's relationship toward ObjectID is at or above MinTier.
     * Convenience wrapper used by VPartyReactionSystem's eligibility gate.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Relationships")
    bool IsAtLeastTier(FName SubjectCompanionID, FName ObjectCompanionID, EVRelationshipTier MinTier) const;


    // ── Value Modification ───────────────────────────────────────────────────

    /**
     * Applies a direct value delta to SubjectID's relationship toward ObjectID.
     * Clamps to [RelationshipValueMin, RelationshipValueMax].
     * If the change crosses a tier threshold, fires VGameEventDispatcher::OnRelationshipTierChanged.
     *
     * Used by VPartyReactionSystem and VCompanionObservationSystem after a line fires,
     * and can be called directly from Blueprint for scripted story moments.
     *
     * @param SubjectCompanionID  Whose feelings are changing.
     * @param ObjectCompanionID   Toward whom the feelings are changing.
     * @param Delta               Positive = growing closer, negative = growing apart.
     * @param bBidirectional      If true, also applies Delta to ObjectID->SubjectID.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Relationships")
    void ModifyRelationship(FName SubjectCompanionID, FName ObjectCompanionID, int32 Delta, bool bBidirectional);

    /**
     * Processes all registered relationship events for the given trigger.
     * Called by VPartyReactionSystem and VCompanionObservationSystem when an event fires.
     * Applies deltas for all matching, eligible events (subject in party, approval gate,
     * quest flag gate, bFireOncePerPlaythrough gate).
     *
     * @param Trigger       The event type that fired.
     * @param ContextID     Optional context narrowing (ZoneID, AnchorID, etc.).
     * @param SubjectID     The companion who performed the action (for directional events).
     *                      NAME_None = check all companion pairs.
     * @param ObjectID      The target of the action. NAME_None = any companion.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Relationships")
    void ProcessRelationshipEvent(EVPartyReactionTrigger Trigger, FName ContextID, FName SubjectID, FName ObjectID);

    /**
     * Returns true if the given relationship event has already fired this playthrough.
     * Used internally by ProcessRelationshipEvent to gate bFireOncePerPlaythrough events.
     * Also callable from Blueprint for conditional scripted story setup.
     *
     * @param EventID  The EventID field from the UVRelationshipData asset.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Relationships")
    bool HasEventFired(FName EventID) const;


    // ── Save / Load ───────────────────────────────────────────────────────────

    /**
     * Writes relationship values and fired event flags into the save data struct.
     * VSaveManager must call this before serializing FVProtagonistSaveData.
     * Only non-zero values are written (zero = Distant = default, no storage needed).
     */
    void SaveToSaveData(TMap<FString, int32>& OutRelationshipValues,
                        TMap<FString, int32>& OutEventFlags) const;

    /**
     * Restores relationship values and fired event flags from the save data struct.
     * VSaveManager must call this after deserializing FVProtagonistSaveData.
     */
    void RestoreFromSaveData(const TMap<FString, int32>& InRelationshipValues,
                             const TMap<FString, int32>& InEventFlags);

    /**
     * Clears all relationship values and event flags.
     * Called by VNewGamePlusManager at NG+ start so companions begin fresh.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Relationships")
    void ResetAllRelationships();


private:

    // ── Helpers ───────────────────────────────────────────────────────────────

    /**
     * Builds the composite key string "SubjectID|ObjectID".
     * Uses FString (not FName) to avoid case-insensitive hash collisions.
     */
    static FString MakeKey(FName SubjectID, FName ObjectID);

    /**
     * Converts a raw relationship value to its EVRelationshipTier.
     * Negative values always map to Distant.
     */
    static EVRelationshipTier ValueToTier(int32 Value);

    /**
     * Clamps a relationship value to the allowed range.
     * Range: [RelationshipValueMin (-50), RelationshipValueMax (100)].
     */
    static int32 ClampValue(int32 Value);

    /**
     * Applies the delta to the stored value, clamps, and fires OnRelationshipTierChanged
     * if the tier changed. Core logic shared by ModifyRelationship() and ProcessRelationshipEvent().
     */
    void ApplyDelta(FName SubjectID, FName ObjectID, int32 Delta);


    // ── State ─────────────────────────────────────────────────────────────────

    /**
     * All registered relationship event DataAssets, indexed by TriggerEvent.
     * Populated by RegisterAllRelationshipEvents() at startup.
     */
    TMap<EVPartyReactionTrigger, TArray<TObjectPtr<UVRelationshipData>>> RegisteredEvents;

    /**
     * Directional relationship values between companion pairs.
     * Key: "SubjectID|ObjectID" composite FString.
     * Only non-zero entries are stored (zero = Distant = default).
     */
    TMap<FString, int32> RelationshipValues;

    /**
     * Tracks which bFireOncePerPlaythrough events have already fired.
     * Key: EventID FName from the DataAsset.
     * Value: always 1 (acts as a set).
     * Stored as TMap so it can be serialized into TMap<FString,int32> in save data.
     */
    TMap<FName, int32> FiredEventIDs;
};
