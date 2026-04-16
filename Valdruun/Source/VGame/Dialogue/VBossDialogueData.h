#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VBossDialogueData.generated.h"


// =============================================================================
// FVBossDialogueLine  -  a single voiced/captioned boss line
// =============================================================================

/**
 * FVBossDialogueLine
 *
 * One line of boss dialogue. Lines can be gated by quest flags so that
 * the same boss asset can serve both standard and True Ending encounters.
 *
 * FLAG GATING
 * ────────────
 * RequiredFlagName / RequiredFlagMinValue: line fires only when
 *   VQuestManager::GetFlag(RequiredFlagName) >= RequiredFlagMinValue.
 *   NAME_None = no flag check.
 *
 * ExcludesIfFlagName: line is suppressed when this flag is set (value >= 1).
 *   Enables "play this standard line UNLESS True Ending eligible" patterns.
 *
 * ONE-SHOT
 * ─────────
 * bIsOneShot (default true): line fires at most once per combat session.
 * Set to false only for looping taunts where repeat fires are acceptable.
 *
 * GDD reference: § 3.3 — Archon Boss Design, Boss Dialogue
 * Phase 89
 */
USTRUCT(BlueprintType)
struct FVBossDialogueLine
{
    GENERATED_BODY()

    /**
     * The subtitle caption shown during the line.
     * Routed through VSubtitleWidget for display.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    FText LineText;

    /**
     * Audio asset ID for the voiced line.
     * Passed to Blueprint → VAudioManager.
     * Routing: most Voryn lines use VoiceBus_Voryn_Echo.
     * Exception: the final True Ending defeat line uses VoiceBus_Clean.
     * Convention: VA_<BossID>_<Context>_<Index>  (e.g. VA_Voryn_Phase2_01)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    FName VoiceLineID = NAME_None;

    /**
     * Flag that must be set for this line to fire.
     * NAME_None = always eligible (no gate).
     * Example: RequiredFlagName="TrueEnding_Eligible" fires only on True Ending paths.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating")
    FName RequiredFlagName = NAME_None;

    /**
     * Minimum value the RequiredFlagName must have.
     * Default 1 = "flag must be set (non-zero)."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating",
        meta = (ClampMin = "0", EditCondition = "RequiredFlagName != NAME_None"))
    int32 RequiredFlagMinValue = 1;

    /**
     * Line is suppressed when this flag is set (value >= 1).
     * Enables mutually exclusive standard vs. True Ending lines in the same array:
     *   Standard line:    ExcludesIfFlagName = "TrueEnding_Eligible"
     *   True Ending line: RequiredFlagName   = "TrueEnding_Eligible"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating")
    FName ExcludesIfFlagName = NAME_None;

    /**
     * If true (default), this line fires at most once per encounter.
     * The fired-key is tracked in VBossDialogueComponent::PlayedLineKeys
     * and is NOT persisted — it resets when a new encounter begins.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playback")
    bool bIsOneShot = true;
};


// =============================================================================
// FVBossPhaseLineSet  -  wrapper around one phase-transition line array
// =============================================================================

/**
 * FVBossPhaseLineSet
 *
 * Wraps a TArray<FVBossDialogueLine> so that UVBossDialogueData can hold a
 * TArray<FVBossPhaseLineSet> — UE5 does not allow TArray<TArray<T>> in a UPROPERTY.
 *
 * Index mapping (from UVBossDialogueData::PhaseTransitionLines):
 *   [0] = lines for entering Phase 2 (after first HP threshold is crossed)
 *   [1] = lines for entering Phase 3 (after second HP threshold is crossed)
 */
USTRUCT(BlueprintType)
struct FVBossPhaseLineSet
{
    GENERATED_BODY()

    /** Lines that may fire when this phase transition occurs. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
    TArray<FVBossDialogueLine> Lines;
};


// =============================================================================
// UVBossDialogueData  -  dialogue script asset for one boss encounter
// =============================================================================

/**
 * UVBossDialogueData
 *
 * DataAsset holding all scripted lines for a single boss encounter.
 * Replaces hardcoding voice directions into Blueprint or C++ — everything
 * a boss says lives here and is fully editable per playtest pass.
 *
 * USAGE
 * ──────
 * 1. Create DA_BossDialogue_<BossID>  (e.g. DA_BossDialogue_Voryn).
 * 2. Populate OpeningLines, PhaseTransitionLines, DefeatLines, TrueEndingDefeatLines.
 * 3. Assign this asset to UVBossDialogueComponent::DialogueData in the editor
 *    or in AVBossCharacter::BeginPlay().
 * 4. VBossDialogueComponent calls TryPlay*() at the appropriate moments.
 *
 * FLAG PATTERNS FOR MUTUALLY EXCLUSIVE LINES
 * ────────────────────────────────────────────
 *   Standard line:       ExcludesIfFlagName = "TrueEnding_Eligible"
 *   True Ending line:    RequiredFlagName   = "TrueEnding_Eligible"
 * Both lines can live in the same array — exactly one fires per run.
 *
 * AUDIO BUS NOTE (Voryn-specific, see scripts doc)
 * ──────────────────────────────────────────────────
 *   All Voryn lines:               VoiceLineID → VoiceBus_Voryn_Echo
 *   Final "Good." defeat line:     VoiceLineID → VoiceBus_Clean
 * Blueprint routes VoiceLineID to the correct bus. Not enforced in C++.
 *
 * GDD reference: § 3.3 — Archon Boss Design
 * Phase 89
 */
UCLASS(BlueprintType)
class VGAME_API UVBossDialogueData : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * Designer identifier for this boss.
     * Must match UVBossDisplayData::BossID and UVEnemyData identifiers.
     * Used in error logs and as the prefix for synthesized one-shot keys.
     * Example: "VorynArchon", "Zerathel", "Keth_Corrupted"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName BossID;

    /**
     * Lines spoken at Phase 1 entry (combat start).
     * Usually 1–2 lines. Eligible lines are filtered by flag gates and one-shot state.
     * First eligible line fires; subsequent eligible lines are silently skipped.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lines")
    TArray<FVBossDialogueLine> OpeningLines;

    /**
     * Per-phase-transition line sets.
     *   Index 0 = lines for entering Phase 2 (after first HP threshold).
     *   Index 1 = lines for entering Phase 3 (after second HP threshold).
     *
     * One line from the set fires at the matching transition. If the set is
     * empty, no dialogue plays for that transition.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lines")
    TArray<FVBossPhaseLineSet> PhaseTransitionLines;

    /**
     * Lines spoken on defeat — standard ending path.
     * Gated: typically have ExcludesIfFlagName = "TrueEnding_Eligible" so they
     * only fire when TrueEnding is NOT in progress.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lines")
    TArray<FVBossDialogueLine> DefeatLines;

    /**
     * Lines spoken on defeat — True Ending path.
     * Gated: typically have RequiredFlagName = "TrueEnding_Eligible".
     * Checked by VBossDialogueComponent::TryPlayDefeatLine(bTrueEndingEligible).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lines")
    TArray<FVBossDialogueLine> TrueEndingDefeatLines;
};
