// VPartyReactionData.h
// Data asset defining a single companion party reaction line.
//
// Party reactions differ from banter in that they are triggered by one
// companion observing another companion's actions (e.g. Cassin commenting
// when Vael lands a killing blow). They are more personal and relational
// than general banter, and they feed into the relationship value system.
//
// One DataAsset = one reaction line.
// Naming: DA_PartyReaction_<SpeakerID>_<AboutID>_<Trigger>_<N>
// Example: DA_PartyReaction_Cassin_Vael_AllyLandedKillingBlow_01
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // EVPartyReactionTrigger, EVRelationshipTier
#include "Companions/VCompanionData.h"  // EVApprovalTier
#include "VPartyReactionData.generated.h"

/**
 * UVPartyReactionData - one party reaction line entry.
 *
 * VPartyReactionSystem fires these lines when a companion (SpeakerID)
 * observes a specific action by another companion (AboutCompanionID).
 * The line is broadcast as an FVBanterLine so it reuses the same
 * VBanterWidget display pipeline.
 *
 * The reaction can also trigger a relationship value change via
 * RelationshipValueDelta (applied Subject->Object, or bidirectionally
 * if bAlsoBoostedObjectRelationship = true).
 */
UCLASS(BlueprintType)
class VGAME_API UVPartyReactionData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -- Identity ------------------------------------------------------------

    /**
     * The companion who speaks the reaction line.
     * Must match a VCompanionIDs key (e.g. "Cassin", "Keth").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Identity")
    FName SpeakerID = NAME_None;

    /**
     * The companion the reaction is about (the one who performed the action).
     * NAME_None = reaction fires regardless of which ally triggered the event.
     * Use NAME_None for generic reactions ("Nice hit, everyone!").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Identity")
    FName AboutCompanionID = NAME_None;

    // -- Trigger -------------------------------------------------------------

    /**
     * The in-combat or party event that causes this reaction to fire.
     * VPartyReactionSystem binds to VGameEventDispatcher for these events.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Trigger")
    EVPartyReactionTrigger TriggerEvent = EVPartyReactionTrigger::None;

    /**
     * Optional context narrowing. NAME_None = fires on any context.
     * Example: "Boss_Archon3" to only react when a specific boss is defeated.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Trigger")
    FName ContextFilter = NAME_None;

    // -- Eligibility ---------------------------------------------------------

    /**
     * Speaker must be at this approval tier or higher with the protagonist.
     * Ensures reactions feel appropriate to how well the companion knows the party.
     * EVApprovalTier::Guarded (0) = always eligible.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Eligibility")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Speaker's relationship with AboutCompanionID must be at this tier or higher.
     * Allows intimate reactions (Bonded companions) to be gated behind real history.
     * EVRelationshipTier::Distant = always eligible (no relationship gate).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Eligibility")
    EVRelationshipTier MinRelationshipTier = EVRelationshipTier::Distant;

    /**
     * Optional quest flag gate. NAME_None = no gate.
     * Useful for story-aware reactions that reference past events.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Eligibility")
    FName RequiredQuestFlag = NAME_None;

    // -- Content -------------------------------------------------------------

    /**
     * The reaction line text shown in the speech bubble / subtitle.
     * Keep under 80 characters for widget readability.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Content")
    FText ReactionText;

    /**
     * Voice line asset identifier passed to Blueprint's OnVoiceLineRequested BIE.
     * NAME_None = text-only reaction (still shows speech bubble).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Content")
    FName VoiceLineID = NAME_None;

    // -- Relationship Effect -------------------------------------------------

    /**
     * How much to add to the Speaker->About relationship value when this reaction fires.
     * 0 = no relationship effect (reaction is purely cosmetic/narrative).
     * Applied AFTER the line fires, not before the eligibility check.
     * Clamped to [RelationshipValueMin, RelationshipValueMax].
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Relationship",
              meta = (ClampMin = "-50", ClampMax = "100"))
    int32 RelationshipValueDelta = 0;

    /**
     * If true, the delta also applies in reverse (About->Speaker).
     * Useful for reactions that strengthen the bond in both directions
     * (e.g. Speaker thanks About for saving them - both grow closer).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Relationship")
    bool bBidirectionalDelta = false;

    // -- Cooldown ------------------------------------------------------------

    /**
     * Per-line cooldown override in seconds. 0.0 = use global defaults
     * (PartyReactionGlobalCooldownSeconds / PartyReactionPerCompanionCooldownSeconds).
     * Set higher for rare/emotionally significant reactions.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reaction|Cooldown",
              meta = (ClampMin = "0.0"))
    float LineCooldownSeconds = 0.0f;
};
