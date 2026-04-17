// VObservationData.h
// Data asset defining a single companion world-observation line.
//
// Observations are ambient comments companions make about the world around them
// (a zone they're visiting for the first time, a Nullrift-corrupted area, the
// moment a Null Anchor is destroyed, etc.). Unlike banter (combat/event-driven)
// or party reactions (companion-to-companion), observations are about the world.
//
// One DataAsset = one observation line.
// Naming: DA_Observation_<SpeakerID>_<Trigger>_<N>
// Example: DA_Observation_Vael_ZoneFirstVisit_Ashenveil_01
//          DA_Observation_Keth_NullriftZoneEntered_01
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // EVObservationTrigger
#include "Companions/VCompanionData.h"  // EVApprovalTier
#include "VObservationData.generated.h"

/**
 * UVObservationData - one world observation line entry.
 *
 * VCompanionObservationSystem fires these when the party enters specific
 * world states (new zones, high Nullrift, anchor destroyed, etc.).
 * Broadcast as FVBanterLine so they reuse the VBanterWidget pipeline.
 *
 * Observations have a longer global cooldown than banter to preserve their
 * sense of being a genuine remark rather than constant commentary.
 */
UCLASS(BlueprintType)
class VGAME_API UVObservationData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -- Identity ------------------------------------------------------------

    /**
     * The companion who speaks the observation.
     * Must match a VCompanionIDs key (e.g. "Vael", "Keth", "Seriva").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Identity")
    FName SpeakerID = NAME_None;

    // -- Trigger -------------------------------------------------------------

    /**
     * The world event that causes this observation to fire.
     * VCompanionObservationSystem binds to VGameEventDispatcher for these events.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Trigger")
    EVObservationTrigger TriggerEvent = EVObservationTrigger::None;

    /**
     * Optional context narrowing. NAME_None = fires on any context for this trigger.
     *
     * Usage by trigger:
     *   ZoneFirstVisit      -> a specific ZoneID (e.g. "Zone_Ashenveil")
     *   NullriftZoneEntered -> a specific ZoneID or NAME_None for any Nullrift zone
     *   AnchorDestroyed     -> a specific AnchorID (e.g. "Anchor_Grimvast")
     *   DayNightTransition  -> NAME_None (no meaningful context narrowing)
     *   RareLootFound       -> a specific ItemID or NAME_None for any rare item
     *   InnRestComplete     -> a specific CityID or NAME_None for any inn
     *   BossArenaEntered    -> a specific DungeonID or BossID
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Trigger")
    FName ContextFilter = NAME_None;

    // -- Eligibility ---------------------------------------------------------

    /**
     * Speaker must be at this approval tier or higher with the protagonist.
     * Deeper observations (lore, personal history) can be gated behind higher tiers.
     * EVApprovalTier::Guarded (0) = always eligible.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Eligibility")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional quest flag gate. NAME_None = no gate.
     * Allows story-aware observations (e.g. Vael commenting on the Cascade aftermath
     * only after Chapter 8 story events have resolved).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Eligibility")
    FName RequiredQuestFlag = NAME_None;

    /**
     * If true, this observation fires at most once per playthrough.
     * The system tracks fired observations by GetFName() of this asset.
     * Use for unique first-impressions of major world locations.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Eligibility")
    bool bFireOncePerPlaythrough = false;

    // -- Content -------------------------------------------------------------

    /**
     * The observation text shown in the speech bubble / subtitle widget.
     * Keep under 100 characters - observations can be slightly longer than banter
     * since they describe world context rather than quick combat reactions.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Content")
    FText ObservationText;

    /**
     * Voice line asset identifier passed to Blueprint's OnVoiceLineRequested BIE.
     * NAME_None = text-only observation (still shows speech bubble).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Content")
    FName VoiceLineID = NAME_None;

    // -- Cooldown ------------------------------------------------------------

    /**
     * Per-line cooldown override in seconds. 0.0 = use global default
     * (ObservationGlobalCooldownSeconds = 60.0f).
     * Set lower for common ambient observations (day/night transitions).
     * Set higher for rare once-in-a-playthrough location remarks.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Observation|Cooldown",
              meta = (ClampMin = "0.0"))
    float LineCooldownSeconds = 0.0f;
};
