// VRelationshipData.h
// Data asset defining an event that modifies the relationship value between
// two specific companions (or between a companion and any ally in the party).
//
// One DataAsset = one relationship event type.
// Designers create assets like DA_Relationship_Cassin_Vael_SharedVictory.
// VCompanionRelationshipManager reads all registered assets and applies
// the value delta when the named trigger fires with the matching context.
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // EVRelationshipTier
#include "Companions/VCompanionData.h"  // EVApprovalTier
#include "VRelationshipData.generated.h"

/**
 * UVRelationshipData - one relationship-modifying event entry.
 *
 * Naming convention: DA_Relationship_<SubjectID>_<ObjectID>_<EventName>
 * Example: DA_Relationship_Cassin_Vael_SharedVictory
 *          DA_Relationship_Any_Any_AllySavedFromDeath
 *
 * SubjectID / ObjectID of NAME_None means "any companion" (wildcard).
 * For a directional event (SubjectID acts on ObjectID), only the Subject's
 * relationship value toward Object changes. Use bBidirectional = true when
 * both companions should grow closer (e.g. surviving a boss fight together).
 *
 * Relationship value range: [RelationshipValueMin, RelationshipValueMax]
 * (-50 to 100). Tier thresholds: Cordial=20, Close=50, Bonded=80.
 */
UCLASS(BlueprintType)
class VGAME_API UVRelationshipData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -- Identity ------------------------------------------------------------

    /**
     * The companion whose relationship value toward Object changes.
     * NAME_None = any active companion (wildcard - applied to all pairs).
     * Must match a key in VCompanionIDs namespace (e.g. "Cassin", "Vael").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Identity")
    FName SubjectCompanionID = NAME_None;

    /**
     * The companion who is the target of the relationship change.
     * NAME_None = any active companion other than the Subject (wildcard).
     * If both SubjectCompanionID and ObjectCompanionID are NAME_None,
     * the delta applies to ALL active companion pairs simultaneously.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Identity")
    FName ObjectCompanionID = NAME_None;

    /**
     * If true, the delta is applied in both directions (Subject->Object AND
     * Object->Subject). Use for shared experiences like surviving a boss fight.
     * If false, only Subject->Object changes (e.g. Subject helps Object).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Identity")
    bool bBidirectional = false;

    // -- Trigger -------------------------------------------------------------

    /**
     * The trigger event that causes this relationship event to fire.
     * Must match an EVPartyReactionTrigger value - relationship events use the
     * same trigger taxonomy as party reactions for consistency.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Trigger")
    EVPartyReactionTrigger TriggerEvent = EVPartyReactionTrigger::None;

    /**
     * Optional context narrowing. NAME_None = fires on any context for this trigger.
     * Example: "Boss_Archon1" to only apply the delta when Archon 1 is defeated.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Trigger")
    FName ContextFilter = NAME_None;

    // -- Value Change --------------------------------------------------------

    /**
     * How much to add to (or subtract from) the relationship value.
     * Positive = growing closer. Negative = growing apart.
     * Clamped to [RelationshipValueMin, RelationshipValueMax] after application.
     *
     * Suggested deltas:
     *   +5  minor positive moment (ally lands a nice hit)
     *  +10  meaningful positive event (ally saves Subject from death)
     *  +15  significant bond moment (first boss cleared together)
     *   -5  minor friction (conflicting action choices)
     *  -10  notable conflict
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Value",
              meta = (ClampMin = "-50", ClampMax = "100"))
    int32 RelationshipValueDelta = 5;

    // -- Eligibility ---------------------------------------------------------

    /**
     * Minimum approval tier both companions must have with the protagonist
     * for this event to be processed. Keeps deep companion bond events
     * gated behind meaningful relationship investment with the protagonist.
     * EVApprovalTier::Guarded (0) means no gate - always eligible.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Eligibility")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional quest flag gate. NAME_None = no gate.
     * Allows relationship events to be tied to story progress (e.g. a companion
     * bond event that only fires after a key story revelation).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Eligibility")
    FName RequiredQuestFlag = NAME_None;

    /**
     * If true, this event can only fire once per playthrough (not per session).
     * The manager checks VCompanionRelationshipManager::HasEventFired(EventID).
     * Use for major story-milestone relationship events.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Eligibility")
    bool bFireOncePerPlaythrough = false;

    // -- Notification --------------------------------------------------------

    /**
     * Optional FName identifier for this event used in HasEventFired() tracking.
     * NAME_None = event is not tracked individually (fires every time eligible).
     * Required when bFireOncePerPlaythrough = true.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Notification")
    FName EventID = NAME_None;

    /**
     * Optional tier-unlock notification text shown in the widget when this event
     * causes a tier promotion (Distant->Cordial, Cordial->Close, etc.).
     * Leave empty to use the default promotion notification.
     * Used by VCompanionRelationshipManager when broadcasting OnRelationshipTierChanged.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relationship|Notification")
    FText TierPromotionOverrideText;
};
