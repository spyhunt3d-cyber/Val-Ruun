#pragma once

#include "CoreMinimal.h"
#include "AI/VEnemyCharacter.h"
// Full include needed — TObjectPtr<UVBossSkillPhaseData> appears in a UPROPERTY array.
#include "VBossSkillPhaseData.h"
#include "VBossCharacter.generated.h"

// Forward declarations — full headers in VBossCharacter.cpp only.
class AVEnemyAIController;
class UVBossDialogueComponent;


/**
 * AVBossCharacter
 *
 * Extends AVEnemyCharacter with a multi-phase system. Archon-tier (S, SS, EX)
 * bosses transition between phases as their HP drops through defined thresholds.
 *
 * PHASE SYSTEM
 * ─────────────
 * Phase configuration comes entirely from UVEnemyData::PhaseTransitions:
 *   • Index 0 → first phase change (e.g., 66% HP trigger)
 *   • Index 1 → second phase change (e.g., 33% HP trigger)
 *
 * Bosses start in Phase 0 (opening phase). Each phase change:
 *   1. Resets Null Shields to the new element configuration.
 *   2. Applies a status effect to all alive party members (if configured).
 *   3. Fires the BlueprintImplementableEvent OnPhaseTransition(NewPhaseIndex)
 *      so Blueprint can play a phase-change cutscene, change music, or
 *      update the boss sprite.
 *
 * PHASE TRANSITION RULES
 * ───────────────────────
 * • Transitions only advance forward — a Phase 2 boss never reverts to Phase 1.
 * • A transition fires the FIRST time HP drops at or below the threshold.
 *   If the boss is healed back above the threshold, the phase does NOT reset.
 * • Phase transitions cannot fire mid-animation; TakeDamage() queues a check and
 *   processes it synchronously (since Valdruun combat is turn-based, there is no
 *   concurrent action that could cause double-transition).
 *
 * MAX 3 PHASES
 * ─────────────
 * VEnemyData supports up to 2 entries in PhaseTransitions (= 3 total phases).
 * VBossCharacter logs a warning and ignores entries beyond index 1.
 *
 * GDD reference:       § 3.3 — Archon Boss Design
 * ARCHITECTURE.md ref: § 5 — AI Module, AVBossCharacter
 */
UCLASS()
class VGAME_API AVBossCharacter : public AVEnemyCharacter
{
    GENERATED_BODY()

public:

    AVBossCharacter();

protected:

    /**
     * Calls Super::BeginPlay() then validates that EnemyDataAsset is Tier S or higher.
     * Logs a warning if a non-boss tier data asset is used with AVBossCharacter —
     * the phase system will work but the stat budget will be wrong for the tier.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 89 — BOSS DIALOGUE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Optional scripted dialogue component for boss voice-lines.
     * Created in BeginPlay() from the BossDialogueData UPROPERTY.
     * If null (no dialogue asset assigned), all TryPlay*() calls are silent.
     *
     * Blueprint binds to BossDialogueComp->OnBossDialogueLine to show subtitles
     * and route audio. No C++ widget changes needed.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Boss Dialogue",
        meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UVBossDialogueComponent> BossDialogueComp;

    /**
     * The dialogue script DataAsset for this boss encounter.
     * Assign in the editor: DA_BossDialogue_<BossID>
     * Null = no scripted lines (boss is silent).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Dialogue")
    TObjectPtr<class UVBossDialogueData> BossDialogueData;

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 73 — PHASE PRESENTATION DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Optional per-phase transition data assets (one per phase change).
     * Index 0 = the transition INTO phase 1 (same index as PhaseTransitions[0] in EnemyData).
     *
     * When assigned, UpdatePhaseSkills() reads this asset during ExecutePhaseTransition()
     * to apply NullriftStacks on party entry and to set the AI's new behavior mode.
     * Blueprint reads BehaviorModeOnEntry, VoiceLineID, and SummonEnemyIDsOnEntry from
     * the OnPhaseTransition() BIE context for cinematic responses.
     *
     * Leave null for non-boss enemies or bosses without special phase presentation.
     * The phase system works correctly without these assigned — they are additive.
     *
     * Create: DA_BossPhase_<BossID>_Phase<N>  (e.g. DA_BossPhase_Zerathel_Phase2)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Phases")
    TArray<TObjectPtr<UVBossSkillPhaseData>> PhaseDataAssets;

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Override InitializeFromData() to also read PhaseTransitions from the data asset
     * and validate the phase configuration (max 2 transitions = 3 phases total).
     *
     * @param Data  Boss enemy data asset. Must not be null.
     */
    virtual void InitializeFromData(UVEnemyData* Data) override;


    // ─────────────────────────────────────────────────────────────────────
    // DAMAGE — PHASE CHECK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Override TakeDamage() to check for phase transitions after each hit.
     * If HP falls at or below an untriggered phase threshold, ExecutePhaseTransition()
     * is called immediately after the HP update.
     *
     * The base AVBaseCharacter::TakeDamage handles HP reduction and calls Die()
     * when HP reaches 0. We call Super first, then check for a transition.
     *
     * @param Amount      Damage after resistances (pre-applied by caller).
     * @param Element     Elemental type of the hit.
     * @param DamageInstigator  Actor responsible for the damage.
     */
    virtual void TakeDamage(float Amount, EVElementType Element, AActor* DamageInstigator) override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current phase index (0-based).
     * Phase 0 = opening phase. Phase 1 = after first transition. Phase 2 = final phase.
     *
     * The HUD and Blueprint use this to display a phase indicator on the boss HP bar.
     */
    UFUNCTION(BlueprintPure, Category = "Boss")
    int32 GetCurrentPhase() const;

    /**
     * Fire the boss's defeat dialogue line (called by VBattleManager on kill).
     *
     * @param bTrueEndingEligible  Pass true when VQuestManager::GetFlag("TrueEnding_Eligible") >= 1.
     *                              Routes to TrueEndingDefeatLines instead of DefeatLines.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss Dialogue")
    void PlayDefeatDialogue(bool bTrueEndingEligible);


    /**
     * Returns the total number of phases this boss has.
     * Equals PhaseTransitions.Num() + 1 (always at least 1 — the opening phase).
     *
     * Example: 2 entries in PhaseTransitions → 3 total phases → returns 3.
     */
    UFUNCTION(BlueprintPure, Category = "Boss")
    int32 GetTotalPhases() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called immediately after a phase transition completes.
     * Fires AFTER shields are reset and the party status is applied.
     *
     * Implement in Blueprint to:
     *   • Play a phase-change cinematic or camera shake.
     *   • Swap the boss sprite to its phase 2/3 variant.
     *   • Change the background music to the phase theme.
     *   • Display a phase transition UI banner.
     *
     * @param NewPhaseIndex  The phase just entered (1 = second phase, 2 = third phase).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss")
    void OnPhaseTransition(int32 NewPhaseIndex);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The current phase index (0 = opening phase).
     * Incremented by ExecutePhaseTransition().
     * Never decremented — phases only advance forward.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = "true"))
    int32 CurrentPhaseIndex = 0;

    /**
     * The number of phase transitions defined in the data asset (0, 1, or 2).
     * Set in InitializeFromData(). Used to bounds-check CheckPhaseTransition().
     */
    int32 TotalPhaseTransitions = 0;


    // ─────────────────────────────────────────────────────────────────────
    // PHASE LOGIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Check if HP has crossed any untriggered phase threshold.
     * Called from TakeDamage() after HP is updated.
     *
     * Scans PhaseTransitions from the current phase forward.
     * Fires ExecutePhaseTransition() for the first threshold that is crossed.
     * Only one transition can fire per hit (the next check happens on the next hit).
     */
    void CheckPhaseTransition();

    /**
     * Apply the transition at the given phase index.
     *
     * Steps (in order):
     *   1. Increment CurrentPhaseIndex.
     *   2. Reset Null Shields to PhaseData.NewShieldElements (via BreakSystem).
     *   3. Apply PhaseData.TransitionStatusEffect to all alive party members.
     *   4. Broadcast OnPhaseTransition(CurrentPhaseIndex) for Blueprint hooks.
     *
     * @param TransitionIndex  Index into EnemyDataAsset->PhaseTransitions.
     */
    void ExecutePhaseTransition(int32 TransitionIndex);

    /**
     * Apply a status effect to every alive party member in the TurnQueue.
     * Used for boss phase transitions that punish the party (e.g., mass Brunt).
     * Does nothing if Effect is EVStatusEffect::None.
     *
     * @param Effect  The status effect to apply to all alive non-enemy characters.
     */
    void ApplyStatusToParty(EVStatusEffect Effect);

    /**
     * PHASE 73 — Called inside ExecutePhaseTransition() between step 2 (shield reset)
     * and step 3 (party status application).
     *
     * Performs the following:
     *   A. Reads SkillSet->GetBehaviorModeForPhase(NewPhaseIndex) and calls
     *      SetBehaviorMode() on the AI controller, so the decision tree adopts the
     *      designer-specified posture for the new phase immediately.
     *   B. If PhaseDataAssets[TransitionIndex] is assigned:
     *      - Applies NullriftStacksOnEntry to each alive party member.
     *
     * Does NOT apply shield restoration from PhaseDataAssets — that is already
     * handled by ExecutePhaseTransition's shield reset step (step 2) using the
     * data from FVBossPhaseData::NewShieldElements. Designer assigns each independently.
     *
     * @param TransitionIndex  Same index passed to ExecutePhaseTransition().
     */
    void UpdatePhaseSkills(int32 TransitionIndex);
};
