#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VAmbientDialogueBank.generated.h"


// =============================================================================
// FVAmbientLine  -  one entry in an ambient dialogue pool
// =============================================================================

/**
 * FVAmbientLine
 *
 * One spoken one-liner inside a VAmbientDialogueBank pool.
 *
 * GATING
 * ───────
 * RequiredFlag / RequiredFlagMinValue:  line is only eligible if
 *   VQuestManager::GetFlag(RequiredFlag) >= RequiredFlagMinValue.
 *   NAME_None  = always eligible (no flag check).
 *
 * ExcludeAfterFlag: line is suppressed once this flag is set
 *   (value >= 1). Useful for lines that stop making sense after a
 *   story event (e.g. "heard anything about the Veilbound?" after
 *   the Veilbound plot resolves).
 *
 * WEIGHTING
 * ──────────
 * Weight controls relative frequency in the weighted-random pick.
 * Weight 2.0 = twice as likely as a line with Weight 1.0.
 * Minimum effective value: 0.01f. Zero or negative = never picked.
 *
 * GDD reference: § 7 — NPC ambient dialogue
 * Phase 89
 */
USTRUCT(BlueprintType)
struct FVAmbientLine
{
    GENERATED_BODY()

    /**
     * The spoken line shown as a speech bubble.
     * Use FText for full localization support.
     * Example: LOCTEXT("Guard_Selmyra_01", "Move along. Guild disputes are handled at the post.")
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    FText LineText;

    /**
     * Optional audio routing ID for the voice-over line.
     * Passed to Blueprint → VAudioManager when the line fires.
     * NAME_None = no voice-over (text only).
     * Convention: VA_<NPCID>_Ambient_<Index> (e.g. VA_SelmyraGuard_Ambient_01)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    FName VoiceLineID = NAME_None;

    /**
     * Quest flag gate  -  this line is hidden until the flag is set.
     * NAME_None = no flag check (line is always eligible).
     * Example: set RequiredFlag = "Q_Chapter3_Started" so the line only
     * appears once the player has reached Chapter 3.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating")
    FName RequiredFlag = NAME_None;

    /**
     * Minimum value the RequiredFlag must have for this line to be eligible.
     * Default 1 = "flag must be set (non-zero)."
     * Only evaluated when RequiredFlag is not NAME_None.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating",
        meta = (ClampMin = "0", EditCondition = "RequiredFlag != NAME_None"))
    int32 RequiredFlagMinValue = 1;

    /**
     * This line is suppressed once this flag is set (value >= 1).
     * NAME_None = never suppressed.
     * Example: set ExcludeAfterFlag = "Q_VeilboundPlot_Resolved" to stop
     * guards saying "heard anything about the Veilbound?" post-plot.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating")
    FName ExcludeAfterFlag = NAME_None;

    /**
     * Relative pick weight for this line.
     * A line with Weight 2.0 is twice as likely as one with Weight 1.0.
     * Zero or negative = line is never picked (equivalent to removing it).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content",
        meta = (ClampMin = "0.01"))
    float Weight = 1.0f;
};


// =============================================================================
// UVAmbientDialogueBank  -  pool of one-liners for a single NPC archetype
// =============================================================================

/**
 * UVAmbientDialogueBank
 *
 * A DataAsset holding a pool of ambient one-liner lines for generic NPCs
 * (shopkeepers, guards, townsfolk). Replaces full VDialogueData node trees
 * for NPCs that only need a handful of flavor lines rather than real
 * branching conversations.
 *
 * USAGE
 * ──────
 * 1. Create a DA_AmbientBank_<NPCType>_<Kingdom> asset.
 * 2. Populate the Lines array with FVAmbientLine entries.
 * 3. Assign this asset to UVNPCData::AmbientDialogueBank  -OR-
 *    directly to AVNPCInteractable::AmbientDialogueBank.
 * 4. VAmbientDialogueBankComponent (attached to the NPC actor at BeginPlay)
 *    calls SelectLine() at interaction time and fires the result through
 *    VBanterManager::TriggerAmbientLine().
 *
 * COOLDOWN
 * ─────────
 * CooldownSeconds controls how long before the same line can be repeated.
 * The cooldown timer is per-NPC-instance (stored in the component, not here),
 * so two different guards sharing this bank each track their own cooldown.
 *
 * Asset naming: DA_AmbientBank_<NPCArchetype>_<Kingdom>
 *   e.g. DA_AmbientBank_Guard_Selmyra
 *        DA_AmbientBank_Shopkeeper_Embral
 *        DA_AmbientBank_Townsfolk_Rimvael
 *
 * GDD reference: § 7 — City populations, ambient dialogue
 * Phase 89
 */
UCLASS(BlueprintType)
class VGAME_API UVAmbientDialogueBank : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * Designer identifier for this bank.
     * Should match the NPCID or NPC archetype it belongs to.
     * Used in error logs to identify which bank a failed lookup came from.
     * Example: "Guard_Selmyra", "Shopkeeper_Embral"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName BankID;

    /**
     * The pool of possible lines.
     * Add 3–5 lines per archetype per kingdom for a natural variety.
     * Use RequiredFlag / ExcludeAfterFlag to keep lines contextually correct
     * across the full game timeline.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    TArray<FVAmbientLine> Lines;

    /**
     * Minimum time (in seconds) before the same line index can be repeated
     * for a given NPC instance. Cooldown is per-instance, not per-bank.
     * Default: AmbientLineDefaultCooldownSeconds from VGameConstants.h.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing",
        meta = (ClampMin = "0.0"))
    float CooldownSeconds = 60.0f;
};
