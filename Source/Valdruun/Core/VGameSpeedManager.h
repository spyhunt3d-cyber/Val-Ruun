#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"    // EVGameSpeedContext
#include "VGameSpeedManager.generated.h"

// Fires when any speed context's effective multiplier changes (setter or lock start/end).
// Listeners update their cached rates immediately on receipt.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnGameSpeedChanged,
    EVGameSpeedContext, Context,
    float,             NewEffectiveMultiplier);


/**
 * UVGameSpeedManager
 *
 * GameInstance subsystem that manages four independent game-speed multipliers.
 * Other systems call GetEffectiveMultiplier(Context) — never the raw setting —
 * so locked moments (boss phase transitions, Burst Phase, Sevenfold Motif, etc.)
 * automatically force every context back to 1×.
 *
 * SPEED CONTEXTS (from EVGameSpeedContext in VTypes.h)
 * ─────────────────────────────────────────────────────
 *   Combat    — scales TurnTransitionDelay and EnemyActionDelay (VCombatComponent).
 *               Valid values: 1.0 / 1.5 / 2.0 / 3.0.
 *
 *   Dialogue  — scales the auto-advance timer in VDialogueWidget.
 *               Valid values: 1.0 / 1.5 / 2.0 / 0.0 (Instant — suppresses all delays).
 *
 *   Overworld — scales character Spine animation TimeScale (VAnimationStateComponent).
 *               Valid values: 1.0 / 1.5 / 2.0.
 *
 *   Cutscene  — scales per-panel display duration in VCutsceneWidget TypeB cinematics.
 *               Valid values: 1.0 / 1.5 / 2.0.
 *
 * LOCKED MOMENTS (always 1× regardless of setting)
 * ─────────────────────────────────────────────────
 * Narrative beats that must play at real-time for synchronisation or emotional impact:
 *   Boss phase transitions     → "BossPhaseTransition"
 *   Burst Phase window         → "BurstPhase"
 *   Sevenfold Motif playback   → "SevenfoldMotif"
 *   True Ending sequence       → "TrueEnding"
 *   Character death sequences  → "DeathSequence"
 *
 * The lock is re-entrant — each NotifyLockedMomentStarted() increments an
 * internal counter; speed only resumes when the counter reaches zero.
 *
 * SAVE / LOAD
 * ───────────
 * Speed settings are stored in FVSettingsSaveData as SavedCombatSpeed /
 * SavedDialogueSpeed / SavedOverworldSpeed / SavedCutsceneSpeed.
 * Initialize() loads from VValdruunGameInstance::GetCurrentSettings().
 * VValdruunGameInstance::ApplySettings() calls SetSpeedFromSettings() to sync.
 *
 * Phase 33 Patch B — Game Speed Multiplier System
 */
UCLASS()
class VALDRUUN_API UVGameSpeedManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Loads speed settings from VValdruunGameInstance::GetCurrentSettings().
     * Called before any actor BeginPlay — speeds are correct from the first frame.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // SPEED QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the effective speed multiplier for a given context.
     *
     * THIS is the ONLY function other systems should read.
     * Returns ValdruunConstants::GameSpeedLocked (1.0) while any locked moment is active,
     * overriding whatever the player set. This ensures narrative beats always play
     * at real-time regardless of the speed setting.
     *
     * @param Context  The speed context to query.
     * @return         1.0 when locked; the player's chosen multiplier otherwise.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    float GetEffectiveMultiplier(EVGameSpeedContext Context) const;

    /**
     * Returns the raw player-chosen multiplier for a given context,
     * bypassing any active speed lock.
     * Use this ONLY to populate Settings UI controls — not for gameplay calculations.
     *
     * @param Context  The speed context to query.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    float GetRawMultiplier(EVGameSpeedContext Context) const;

    /**
     * Returns true while any locked moment is active.
     * During this time, GetEffectiveMultiplier() returns 1.0 for all contexts.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    bool IsSpeedLocked() const { return LockCount > 0; }


    // ─────────────────────────────────────────────────────────────────────
    // SPEED SETTERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the speed multiplier for a single context.
     *
     * Values that are not in the valid set for the context are snapped to the
     * nearest valid value with a Warning log. No-op if the value does not change.
     *
     * Valid values:
     *   Combat    — 1.0 / 1.5 / 2.0 / 3.0
     *   Dialogue  — 0.0 (Instant) / 1.0 / 1.5 / 2.0
     *   Overworld — 1.0 / 1.5 / 2.0
     *   Cutscene  — 1.0 / 1.5 / 2.0
     *
     * @param Context  Which context to update.
     * @param Value    The requested multiplier.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Speed")
    void SetSpeedMultiplier(EVGameSpeedContext Context, float Value);

    /**
     * Apply all four speed settings from a FVSettingsSaveData snapshot at once.
     * Called by VValdruunGameInstance::ApplySettings() — do NOT call directly.
     * Does NOT persist — persistence is handled by VValdruunGameInstance.
     *
     * @param InCombat     SavedCombatSpeed from FVSettingsSaveData.
     * @param InDialogue   SavedDialogueSpeed.
     * @param InOverworld  SavedOverworldSpeed.
     * @param InCutscene   SavedCutsceneSpeed.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Speed")
    void SetSpeedFromSettings(float InCombat, float InDialogue,
                              float InOverworld, float InCutscene);


    // ─────────────────────────────────────────────────────────────────────
    // LOCKED MOMENT API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a locked moment — all speed contexts return 1.0 until the matching
     * NotifyLockedMomentEnded() call is received.
     *
     * Re-entrant: each call increments an internal counter. Speed only resumes
     * when the counter reaches zero, so nested locks (e.g. Burst Phase during
     * a boss phase transition) are handled safely.
     *
     * OnGameSpeedChanged fires for all four contexts on the first lock (0 → 1).
     *
     * Call sites:
     *   VBossCharacter::ExecutePhaseTransition  → "BossPhaseTransition"
     *   VBurstSystem burst phase begins         → "BurstPhase"
     *   VSevenfoldTracker::NotifyMotifAppearance → "SevenfoldMotif"
     *   VGameFlowManager TrueEnding             → "TrueEnding"
     *   AVBaseCharacter::Die()                  → "DeathSequence"
     *
     * @param Reason  Debug identifier shown in logs — not visible to the player.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Speed")
    void NotifyLockedMomentStarted(FName Reason);

    /**
     * End a locked moment previously started with NotifyLockedMomentStarted().
     * When the counter reaches zero, all four contexts fire OnGameSpeedChanged
     * so listeners can immediately resume at the player's chosen speed.
     *
     * Logs a Warning if called without a matching Start (counter already at zero).
     *
     * @param Reason  Must match the Reason passed to NotifyLockedMomentStarted() (logs only).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Speed")
    void NotifyLockedMomentEnded(FName Reason);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever a context's effective multiplier changes — on SetSpeedMultiplier(),
     * SetSpeedFromSettings(), or when a lock starts / ends.
     *
     * Listeners (VAnimationStateComponent, VDialogueWidget, VHUD speed button):
     * query GetEffectiveMultiplier() in their handler to get the new rate.
     */
    UPROPERTY(BlueprintAssignable, Category = "Game Speed")
    FVOnGameSpeedChanged OnGameSpeedChanged;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT DELAY HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the speed-scaled turn-transition delay in seconds.
     *
     * Battle manager Blueprint reads this when setting up the timer BETWEEN turns.
     * Formula: CombatTurnTransitionDelay / CombatSpeed, clamped ≥ CombatSpeedMinDelay.
     * Always returns at least CombatSpeedMinDelay (0.05s) — never zero.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    float GetTurnTransitionDelay() const;

    /**
     * Returns the speed-scaled delay before enemy AI executes its action.
     *
     * Battle manager Blueprint reads this before calling ExecuteAITurn() on an enemy.
     * Formula: CombatEnemyActionDelay / CombatSpeed, clamped ≥ CombatSpeedMinDelay.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    float GetEnemyActionDelay() const;

    /**
     * Returns true when dialogue speed is set to Instant (SavedDialogueSpeed == 0.0).
     *
     * VDialogueWidget checks this to bypass the auto-advance countdown entirely
     * and advance the line as soon as any typewriter animation finishes.
     */
    UFUNCTION(BlueprintPure, Category = "Game Speed")
    bool IsDialogueInstant() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player-chosen multiplier for each context, indexed by EVGameSpeedContext cast to int32.
     * Order: [0]=Combat, [1]=Dialogue, [2]=Overworld, [3]=Cutscene.
     * Default: all 1.0 (normal speed).
     */
    float SpeedSettings[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

    /**
     * Re-entrant lock counter.
     * > 0 means all GetEffectiveMultiplier() calls return 1.0.
     * Incremented by NotifyLockedMomentStarted; decremented by NotifyLockedMomentEnded.
     */
    int32 LockCount = 0;

    /**
     * Clamps an incoming speed value to the nearest valid value for a given context.
     * Logs a Warning if the value was adjusted.
     *
     * @param Context  Which context the value is for (determines the valid set).
     * @param Value    The requested value.
     * @return         The nearest valid speed value.
     */
    float ValidateSpeedValue(EVGameSpeedContext Context, float Value) const;

    /**
     * Broadcasts OnGameSpeedChanged for one context with its current effective multiplier.
     * Called by setters and lock transitions — never by external code.
     *
     * @param Context  The context to broadcast for.
     */
    void BroadcastSpeedChanged(EVGameSpeedContext Context);
};
