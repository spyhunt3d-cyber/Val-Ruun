#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Dialogue/VBossDialogueData.h"
#include "VBossDialogueComponent.generated.h"


// =============================================================================
// Delegate — boss line broadcast
// =============================================================================

/**
 * Fired whenever a boss dialogue line is played.
 *
 * Blueprint binds this to:
 *   - Display the subtitle in VSubtitleWidget.
 *   - Route VoiceLineID to VAudioManager for voice-over playback.
 *   - Optionally pause the AI for BossDialogueSubtitleHoldSeconds.
 *
 * @param BossID   Matches UVBossDialogueData::BossID (e.g. "VorynArchon").
 * @param LineText The caption text to display.
 * @param VoiceLineID  Audio routing ID; NAME_None = text only.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnBossDialogueLine,
    FName,  BossID,
    FText,  LineText,
    FName,  VoiceLineID
);


// =============================================================================
// UVBossDialogueComponent
// =============================================================================

/**
 * UVBossDialogueComponent
 *
 * An ActorComponent attached to AVBossCharacter actors to handle scripted
 * boss voice-lines. Fires lines at combat start, each phase transition,
 * and on defeat (standard and True Ending paths).
 *
 * DESIGN GOALS
 * ─────────────
 * • All line content lives in UVBossDialogueData (a DataAsset) — no hardcoded strings.
 * • One-shot tracking is session-scoped (TSet<FName> PlayedLineKeys) and not
 *   serialized, so a reloaded encounter always starts fresh.
 * • Flag gating via VQuestManager lets the same asset branch between standard
 *   and True Ending paths at runtime.
 *
 * LIFECYCLE
 * ──────────
 * Created by AVBossCharacter::BeginPlay() when DialogueData is assigned.
 * AVBossCharacter calls TryPlay*() at the right moments:
 *   TryPlayOpeningLine()                 — at combat/encounter start
 *   TryPlayPhaseTransitionLine(NewPhase) — inside ExecutePhaseTransition()
 *   TryPlayDefeatLine(bTrueEndingFlag)   — from VBattleManager victory path
 *
 * GDD reference: § 3.3 — Archon Boss Design, Boss Dialogue
 * Phase 89
 */
UCLASS(ClassGroup = "Boss", meta = (BlueprintSpawnableComponent))
class VGAME_API UVBossDialogueComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVBossDialogueComponent();

    /**
     * The dialogue script asset for this boss encounter.
     * Assign in the editor or set by AVBossCharacter::BeginPlay().
     * If null, all TryPlay*() calls are silent no-ops.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Dialogue")
    TObjectPtr<UVBossDialogueData> DialogueData;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYBACK API (called by AVBossCharacter)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Try to fire the opening boss line at the start of combat.
     * Picks the first eligible line from DialogueData->OpeningLines.
     * No-op if DialogueData is null or no eligible line is found.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss Dialogue")
    void TryPlayOpeningLine();

    /**
     * Try to fire a phase-transition line when the boss enters a new phase.
     *
     * @param NewPhaseIndex  The phase just entered (1 = second phase, 2 = third).
     *                       Maps to PhaseTransitionLines[NewPhaseIndex - 1].
     */
    UFUNCTION(BlueprintCallable, Category = "Boss Dialogue")
    void TryPlayPhaseTransitionLine(int32 NewPhaseIndex);

    /**
     * Try to fire a defeat line after the boss dies.
     *
     * @param bTrueEndingEligible  Pass true when VQuestManager::GetFlag("TrueEnding_Eligible") >= 1.
     *                             Selects from TrueEndingDefeatLines instead of DefeatLines.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss Dialogue")
    void TryPlayDefeatLine(bool bTrueEndingEligible);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when any boss line fires.
     * Blueprint binds this to show subtitles and trigger voice audio.
     */
    UPROPERTY(BlueprintAssignable, Category = "Boss Dialogue|Events")
    FOnBossDialogueLine OnBossDialogueLine;


private:

    /**
     * Set of synthesized keys for one-shot tracking.
     * Key format: "<BossID>_<Context>_<LineIndex>"
     *   e.g. "VorynArchon_Opening_0", "VorynArchon_Phase2_1", "VorynArchon_Defeat_0"
     * Not serialized — resets when the actor is destroyed (end of encounter).
     */
    TSet<FName> PlayedLineKeys;

    /**
     * Evaluates flag gates on a line via VQuestManager (RequiredFlagName,
     * RequiredFlagMinValue, ExcludesIfFlagName).
     * Returns true if the line passes all gates.
     * Conservatively returns false if VQuestManager is not reachable.
     */
    bool IsLineEligible(const FVBossDialogueLine& Line) const;

    /**
     * Synthesize the one-shot key for a line at a given array position.
     * Context examples: "Opening", "Phase2", "Defeat", "DefeatTE"
     */
    FName MakeLineKey(const FString& Context, int32 LineIndex) const;

    /**
     * Fire the given line: mark it played (if bIsOneShot), broadcast OnBossDialogueLine.
     * Context is used for synthesizing the played-key string.
     */
    void FireLine(const FVBossDialogueLine& Line, const FString& Context, int32 LineIndex);

    /**
     * Scan an array of lines, pick the first eligible+unplayed one, and fire it.
     * Returns true if a line was found and fired.
     */
    bool TryFireFromArray(const TArray<FVBossDialogueLine>& Lines, const FString& Context);
};
