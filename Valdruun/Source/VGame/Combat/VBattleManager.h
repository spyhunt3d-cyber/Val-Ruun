// VBattleManager.h
// The ATB combat orchestrator for Valdruun.
//
// This is the "missing conductor" — it coordinates all 49 combat subsystem files
// that were built across Phases 1–85 but had no single class to drive them.
//
// Phase 86 — VBattleManager: ATB Combat Orchestrator

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"                 // EVBattleState, EVElementType, EVStatusEffect
#include "VBattleManagerData.h"     // FVCombatInitParams
#include "Combat/VDamageCalculator.h"       // FVDamageResult — needed by NotifyDamageResolved
#include "Combat/VHitFeedbackComponent.h"   // EVHitType — used in OnDamageDealt delegate
#include "VBattleManager.generated.h"

// Forward declarations — full headers included in the .cpp.
class AVBaseCharacter;
class UVCombatComponent;
class UVEncounterManager;
class UVGameEventDispatcher;
class UVGameFlowManager;
class UVMomentumGauge;
class UVChainReactionSystem;
class UVTurnInterruptSystem;
class UVTurnOrderWidget;
class UVEncounterData;
class UVLootManager;
class UVExperienceManager;
class AVBossCharacter;       // for boss dialogue on victory
class AVCameraManager;       // for combat camera transitions
class UVQuestManager;        // for True Ending eligibility check
class UVDownedStateSystem;   // companion downed-state window management
class UVEscapeSystem;        // flee-from-combat mechanic
struct FVEscapeResult;       // returned by AttemptEscape()
class UVInventoryComponent;        // AttemptEscape() checks for SmokeBomb
class UVGameSpeedManager;          // Phase 106 — speed-scaled timer delays + CycleSpeed()
class UVStaggerCelebrationSystem;  // Phase 109 — stagger celebration (time-dilation + delegate)


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Broadcast when the battle state machine transitions.
 * Blueprint combat HUD widgets bind this to show/hide elements per state.
 *
 * @param OldState  The state being left.
 * @param NewState  The state being entered.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnBattleStateChanged, EVBattleState, OldState, EVBattleState, NewState);

/**
 * Broadcast each time VBattleManager sorts and sets the TurnQueue.
 * VTurnOrderWidget binds this to rebuild the portrait list.
 *
 * @param SortedCombatants  All combatants in turn order, index 0 = next to act.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnTurnQueueUpdated, const TArray<AVBaseCharacter*>&, SortedCombatants);

/**
 * Broadcast each time a new combatant's turn begins.
 * Separate from VCombatComponent::OnTurnBegun — this fires at the manager
 * level so Blueprint overlays can apply per-turn camera, banter, etc.
 *
 * @param ActiveCombatant  The character whose turn is starting.
 * @param bIsPlayerParty   True if the character is in the player's party.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnTurnStarted, AVBaseCharacter*, ActiveCombatant, bool, bIsPlayerParty);

/**
 * Broadcast when a chain reaction is confirmed during CheckingChains state.
 * Blueprint visual effects (chain banner, VFX) bind this.
 *
 * @param ChainID   ID of the matched chain pattern (look up in chain DataTable).
 * @param Attacker  The character whose action completed the chain.
 * @param Target    The target the chain fired on.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnChainFiredInBattle, FName, ChainID, AVBaseCharacter*, Attacker, AVBaseCharacter*, Target);

/**
 * Broadcast whenever the boss's HP changes (damage or heal during combat).
 * VHUD Blueprint binds this and calls UVBossHPBarWidget::UpdateBossHP(CurrentHP, MaxHP).
 *
 * @param CurrentHP  Boss HP after the change.
 * @param MaxHP      Boss maximum HP.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnBossHPChanged, float, CurrentHP, float, MaxHP);

/**
 * Broadcast from NotifyDamageResolved() after damage is resolved and the hit
 * type is determined. Blueprint VHUD binds this to spawn a pooled
 * UVDamageNumberWidget and call ShowDamageNumber() on it.
 *
 * @param Attacker      The character who dealt damage.
 * @param Target        The character who received damage.
 * @param DamageAmount  Resolved FinalDamage rounded to int32.
 * @param HitType       Hit category — determines colour and animation in Blueprint.
 * @param ElementUsed   Element of the attack — used to tint the damage number.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FVOnDamageDealt,
    AVBaseCharacter*, Attacker,
    AVBaseCharacter*, Target,
    int32,            DamageAmount,
    EVHitType,        HitType,
    EVElementType,    ElementUsed);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVBattleManager
 *
 * A GameInstanceSubsystem that runs the full ATB+ combat turn loop for Valdruun.
 *
 * WHAT THIS SYSTEM DOES
 * ──────────────────────
 * This class is the "conductor" for all the combat subsystems built across
 * Phases 1–85 (VCombatComponent, VBreakSystem, VBurstSystem, VMomentumGauge,
 * VChainReactionSystem, VStatusEffectManager, VTurnInterruptSystem, etc.).
 * Before Phase 86, those systems existed but nothing called them in sequence.
 *
 * ENCOUNTER FLOW
 * ───────────────
 * 1. VEncounterManager fires OnEncounterInitiated.
 * 2. VBattleManager::HandleEncounterInitiated() receives encounter params.
 * 3. Sets state to Initializing: collects party + enemy combatants, calls
 *    VCombatComponent::SetTurnQueue() on all of them, sets up VMomentumGauge,
 *    broadcasts FVOnTurnQueueUpdated for VTurnOrderWidget to build portraits,
 *    then transitions VGameFlowManager to EVGameFlowState::Combat.
 * 4. Transitions to AwaitingInput, calls BeginNextTurn().
 * 5. BeginNextTurn() advances CurrentTurnIndex, calls VCombatComponent::BeginTurn()
 *    on that character. Enemy AI fires immediately; player waits for input.
 * 6. The character (player or AI) calls VCombatComponent::EndTurn() when done.
 * 7. EndTurn() → OnTurnEnded fires → HandleTurnEnded() receives it →
 *    transitions to CheckingChains (0.15s timer) → ApplyingEffects (status tick) →
 *    CheckingEndCondition → either BeginNextTurn() or Victory/Defeat.
 * 8. On Victory: rewards via VLootManager + VExperienceManager, then
 *    VEncounterManager::NotifyEncounterComplete(true) and VGameFlowManager reset.
 * 9. On Defeat: NotifyEncounterComplete(false), VGameFlowManager GameOver.
 *
 * TURN QUEUE OWNERSHIP
 * ─────────────────────
 * The TurnQueue array physically lives on VCombatComponent (on the protagonist).
 * VBattleManager holds a pointer to the protagonist's VCombatComponent as the
 * canonical queue owner. All party and enemy VCombatComponents share the same
 * TurnQueue reference via SetTurnQueue().
 *
 * COMPONENT OWNERSHIP
 * ─────────────────────
 * VMomentumGauge and VChainReactionSystem are UActorComponent subclasses.
 * They are created via NewObject<>(this) and owned as UPROPERTYs on this
 * subsystem — no hidden actor is needed.
 *
 * INTERRUPT HANDLING
 * ───────────────────
 * Between OnTurnEnded and BeginNextTurn, VTurnInterruptSystem is initialized
 * with the canonical VCombatComponent. Skills and chains may call
 * ApplyInterrupt() during ResolvingAction and CheckingChains states.
 *
 * GDD reference: § 3.1 — ATB+ System
 * Phase 86 — VBattleManager
 */
UCLASS()
class VGAME_API UVBattleManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VEncounterManager::OnEncounterInitiated and caches frequently
     * used subsystem references (VGameFlowManager, VGameEventDispatcher, etc.).
     * Also creates the owned VMomentumGauge and VChainReactionSystem instances.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Removes all delegate bindings and clears combat state.
     * If combat is in progress when the subsystem is torn down (e.g. during editor
     * PIE stop), safely ends the encounter so subsystems are not left in a
     * paused-time state.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever the battle state machine changes.
     * Blueprint HUD widgets bind this to show/hide elements per state.
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnBattleStateChanged OnBattleStateChanged;

    /**
     * Broadcast after every TurnQueue sort at battle start or on speed change.
     * VTurnOrderWidget binds this to build or rebuild portrait cards.
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnTurnQueueUpdated OnTurnQueueUpdated;

    /**
     * Broadcast at the moment BeginTurn() is called on a combatant.
     * Blueprint camera, banter, and enemy telegraph systems bind this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnTurnStarted OnTurnStarted;

    /**
     * Broadcast whenever the boss's HP changes during combat.
     * VHUD Blueprint binds this and calls VBossHPBarWidget::UpdateBossHP(CurrentHP, MaxHP).
     * Only fires for boss encounters — never broadcasts in standard enemy fights.
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnBossHPChanged OnBossHPChanged;

    /**
     * Broadcast when a chain reaction fires during CheckingChains state.
     * Blueprint chain banner and VFX systems bind this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnChainFiredInBattle OnChainFiredInBattle;

    /**
     * Broadcast from NotifyDamageResolved() after damage and hit type are
     * resolved. Blueprint VHUD binds this to acquire a pooled
     * UVDamageNumberWidget and call ShowDamageNumber() with the resolved values.
     *
     * Phase 103 — Hit Feedback & Damage Numbers
     */
    UPROPERTY(BlueprintAssignable, Category = "Battle Manager")
    FVOnDamageDealt OnDamageDealt;


    // ─────────────────────────────────────────────────────────────────────
    // ACTION NOTIFICATION (called by skill effects and damage resolution)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Notify the battle manager that a skill or action just resolved.
     *
     * This is the central post-action hook. Call this AFTER damage is applied,
     * status is written to the target's StatusEffectManager, and all VFX
     * have been triggered. The battle manager transitions to CheckingChains
     * and records the event for chain detection.
     *
     * @param ElementUsed    Element the action used (None for physical).
     * @param StatusApplied  Status the action applied (None if no status).
     * @param Attacker       The character who acted.
     * @param Target         The primary target (use nullptr for self-buffs).
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void NotifyActionResolved(
        EVElementType    ElementUsed,
        EVStatusEffect   StatusApplied,
        AVBaseCharacter* Attacker,
        AVBaseCharacter* Target);

    /**
     * Notify the battle manager that an enemy was killed this turn.
     * Adds MomentumOnKill to VMomentumGauge and awards kill XP via
     * VExperienceManager. Call AFTER the character's Die() has fired.
     *
     * @param Killer  The character who landed the killing blow.
     * @param Dead    The character that just died.
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void NotifyEnemyKilled(AVBaseCharacter* Killer, AVBaseCharacter* Dead);

    /**
     * Notify the battle manager that a Break was completed this turn.
     * Adds MomentumOnBreak to VMomentumGauge and fires the Phase 109
     * stagger celebration (time-dilation + VFX delegate).
     * Call when VBreakSystem::OnStaggerApplied fires (all shields depleted).
     *
     * @param Attacker      The character whose hit triggered the stagger.
     * @param Target        The enemy that was staggered.
     * @param BreakElement  The element of the skill that broke the final layer.
     *                      Passed to the celebration for particle color tinting.
     *                      Defaults to Null (safe fallback if element is unknown).
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void NotifyBreakCompleted(AVBaseCharacter* Attacker, AVBaseCharacter* Target,
                              EVElementType BreakElement = EVElementType::Null);

    /**
     * Notify the battle manager that a damage calculation has resolved.
     * Call this from VSkillEffectDamage or VSkillEffectHeal AFTER damage is
     * applied to the target and BEFORE calling NotifyActionResolved().
     *
     * This triggers:
     *   1. VHitFeedbackComponent::TriggerHitFlash() on the target.
     *   2. OnDamageDealt broadcast so Blueprint VHUD can spawn a pooled
     *      UVDamageNumberWidget and call ShowDamageNumber() on it.
     *
     * NOT the same as NotifyActionResolved() — that handles chain detection
     * and HP bar refresh. Call BOTH: NotifyDamageResolved first, then
     * NotifyActionResolved.
     *
     * Phase 103 — Hit Feedback & Damage Numbers
     *
     * @param DamageResult  Fully resolved FVDamageResult from VDamageCalculator.
     * @param ElementUsed   Element used by the skill (determines number tint).
     * @param Attacker      The character who dealt the damage.
     * @param Target        The character who received the damage.
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void NotifyDamageResolved(
        const FVDamageResult& DamageResult,
        EVElementType         ElementUsed,
        AVBaseCharacter*      Attacker,
        AVBaseCharacter*      Target);


    // ─────────────────────────────────────────────────────────────────────
    // TURN ORDER QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current battle state. Blueprint reads this to gate actions
     * (e.g. skill menu only opens in AwaitingInput).
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    EVBattleState GetBattleState() const { return CurrentBattleState; }

    /**
     * Returns true if a combat encounter is currently in progress.
     * Convenience check: CurrentBattleState != Idle.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    bool IsBattleActive() const { return CurrentBattleState != EVBattleState::Idle; }

    /**
     * Returns the character whose turn it currently is, or nullptr if no
     * battle is in progress. Blueprint skill systems use this to validate
     * that an action is being taken on the correct turn.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    AVBaseCharacter* GetActiveCombatant() const;

    /**
     * Returns the shared VMomentumGauge for Blueprint to read current value.
     * All party members' VCombatComponents also hold a weak ref to this.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    UVMomentumGauge* GetMomentumGauge() const { return MomentumGauge; }

    /**
     * Returns the VTurnInterruptSystem for skill effects to call ApplyInterrupt().
     * Only valid while a battle is in progress (returns nullptr when Idle).
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    UVTurnInterruptSystem* GetInterruptSystem() const { return InterruptSystem; }

    /**
     * Returns the VChainReactionSystem for Blueprint to register chain patterns
     * at battle start or to call RecordSkillEvent() manually if needed.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    UVChainReactionSystem* GetChainReactionSystem() const { return ChainSystem; }

    /**
     * Returns the VDownedStateSystem for this encounter.
     * Blueprint skill menus query this to show the Revive action when a companion
     * is downed and to read GetDownedTurnsRemaining().
     * Returns null when no battle is active.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    UVDownedStateSystem* GetDownedStateSystem() const { return DownedStateSystem; }

    /**
     * Returns the VEscapeSystem for this encounter.
     * Blueprint can call GetEscapeChance() or IsBossEncounter() to set up the
     * Flee button tooltip before the player commits.
     * Returns null when no battle is active.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    UVEscapeSystem* GetEscapeSystem() const { return EscapeSystem; }

    /**
     * Returns the boss actor for the current encounter, or null for standard fights.
     * VHUD Blueprint calls this in its OnBattleStateChanged handler to decide whether
     * to create VBossHPBarWidget:
     *
     *   if (NewState == Initializing && GetBattleBossCharacter() != null)
     *     → create WBP_BossHPBar, add to viewport, call InitFromBoss(GetBattleBossCharacter())
     *
     * Only valid while a battle is in progress — returns null when state is Idle.
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    AVBossCharacter* GetBattleBossCharacter() const { return BattleBossActor.Get(); }

    /**
     * Attempt to flee the current combat encounter.
     *
     * Call this when the player selects "Flee" from the combat action menu.
     * Delegates to VEscapeSystem::AttemptEscape(). On success, EndCombat(false)
     * is called so the defeat path fires (no rewards, world stays hostile).
     * On failure, one random enemy gets a free action — VBattleManager handles
     * the free turn routing.
     *
     * Returns an empty default-constructed FVEscapeResult if no battle is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    FVEscapeResult AttemptEscape();


    // ─────────────────────────────────────────────────────────────────────
    // TURN QUEUE REFRESH (called by VDifficultySubsystem on speed changes)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Re-sort the TurnQueue by live SPD and broadcast OnTurnQueueUpdated.
     * Call whenever a Slow status is applied or removed, or a speed buff fires.
     * Safe to call mid-turn — sorting respects the CurrentTurnIndex guard in
     * VCombatComponent::SortTurnQueueBySPD().
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void RefreshTurnOrder();

    /**
     * Cycle the combat speed multiplier: 1× → 2× → 3× → 1× → …
     *
     * Convenience wrapper around VGameSpeedManager::SetSpeedMultiplier(Combat, ...).
     * Blueprint can call this directly (e.g. from a shortcut button binding) without
     * needing a separate reference to VGameSpeedManager. The VCombatSpeedWidget
     * also calls the manager directly — both routes are safe.
     *
     * VBattleManager's own timer delays are re-read from the manager on each timer
     * set, so the new speed takes effect from the very next turn transition.
     *
     * No-op if VGameSpeedManager is unavailable.
     *
     * Phase 106 — Combat Speed Toggle
     */
    UFUNCTION(BlueprintCallable, Category = "Battle Manager")
    void CycleSpeed();

    /**
     * Returns the current effective combat speed multiplier.
     * Reads from VGameSpeedManager::GetEffectiveMultiplier(Combat).
     * Returns 1.0 when no battle is active or the manager is unavailable.
     * Blueprint speed indicator widgets can use this for display without
     * needing a separate manager reference.
     *
     * Phase 106 — Combat Speed Toggle
     */
    UFUNCTION(BlueprintPure, Category = "Battle Manager")
    float GetCombatSpeedMultiplier() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // ENCOUNTER ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to UVEncounterManager::OnEncounterInitiated in Initialize().
     * Packs encounter data into FVCombatInitParams and calls InitiateCombat().
     */
    UFUNCTION()
    void HandleEncounterInitiated(UVEncounterData* EncounterData,
                                  FVector          BattleCenter,
                                  float            AmbushChance);


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets up all combat state for a new encounter:
     *   1. Collects party members from VCompanionManager.
     *   2. Collects spawned enemy actors from EncounterData.
     *   3. Builds AllCombatants array.
     *   4. Calls SetTurnQueue() on all VCombatComponents.
     *   5. Calls SortTurnQueueBySPD() on the canonical component.
     *   6. Distributes MomentumGauge weak ref to all party VCombatComponents.
     *   7. Resets MomentumGauge for a fresh battle.
     *   8. Clears VChainReactionSystem event history.
     *   9. Initializes VTurnInterruptSystem with the canonical VCombatComponent.
     *  10. Broadcasts OnTurnQueueUpdated for VTurnOrderWidget.
     *  11. Calls TransitionToState(Exploring→Combat) on VGameFlowManager.
     *  12. Broadcasts VGameEventDispatcher::BroadcastCombatStarted.
     *  13. Transitions to AwaitingInput and calls BeginNextTurn().
     *
     * @param Params  Full encounter parameters from VEncounterManager.
     */
    void InitiateCombat(const FVCombatInitParams& Params);


    // ─────────────────────────────────────────────────────────────────────
    // ATB TURN LOOP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advance CurrentTurnIndex and call VCombatComponent::BeginTurn() on the
     * next character in the queue.
     *
     * For party members: transitions to AwaitingInput and broadcasts OnTurnStarted
     * so the skill menu can open.
     * For enemy characters: starts the enemy AI decision pipeline immediately
     * (VEnemyAIController::HandleTurnBegun fires via VCombatComponent::OnTurnBegun).
     *
     * Dead characters in the queue are skipped (BeginTurn early-outs on dead).
     * Wraps CurrentTurnIndex to 0 at end of round; calls
     * VChainReactionSystem::ClearEventHistory() on each new round.
     */
    void BeginNextTurn();

    /**
     * Bound to each VCombatComponent::OnTurnEnded in InitiateCombat().
     * Kicks off the end-of-turn resolution pipeline:
     *   SetState(ResolvingAction) — VFX window
     *   → timer BattleManagerChainCheckDelay → SetState(CheckingChains)
     *   → timer BattleManagerStatusTickDelay → SetState(ApplyingEffects)
     *   → TickEndOfTurnEffects()
     *   → SetState(CheckingEndCondition)
     *   → CheckCombatEnd()
     */
    UFUNCTION()
    void HandleTurnEnded(AVBaseCharacter* Character);

    /**
     * Ticks per-character status effects and stagger countdown for the character
     * whose turn just ended. Called during ApplyingEffects state.
     */
    void TickEndOfTurnEffects(AVBaseCharacter* Character);

    /**
     * Checks win/loss conditions after effects have been applied.
     * - All enemies in AllCombatants downed → EndCombat(true)
     * - All party members downed → EndCombat(false)
     * - Neither → BeginNextTurn()
     */
    void CheckCombatEnd();

    /**
     * Resolves the end of combat.
     *
     * On Victory:
     *   - Calls VLootManager to generate encounter reward data.
     *   - Calls VExperienceManager::GrantCombatXP() for the party.
     *   - Broadcasts VGameEventDispatcher::BroadcastCombatEnded(true, Gold, XP).
     *   - Calls VEncounterManager::NotifyEncounterComplete(true).
     *   - Returns VGameFlowManager to Exploring (or BossReward for bosses).
     *
     * On Defeat:
     *   - Broadcasts VGameEventDispatcher::BroadcastCombatEnded(false, 0, 0).
     *   - Calls VEncounterManager::NotifyEncounterComplete(false).
     *   - Transitions VGameFlowManager to GameOver.
     *
     * @param bVictory  True if the player's party survived.
     */
    void EndCombat(bool bVictory);

    /**
     * Resets all internal combat state back to defaults so the subsystem is
     * ready for the next encounter. Called at the end of EndCombat().
     * Shuts down VTurnInterruptSystem, clears AllCombatants, clears
     * VChainReactionSystem patterns, and sets CurrentBattleState to Idle.
     */
    void ClearCombatState();


    // ─────────────────────────────────────────────────────────────────────
    // STATE MACHINE HELPER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets CurrentBattleState and broadcasts OnBattleStateChanged.
     * All state transitions in the turn loop go through this function so
     * Blueprint always receives a clean old→new pair.
     *
     * @param NewState  The state to transition to.
     */
    void SetBattleState(EVBattleState NewState);


    // ─────────────────────────────────────────────────────────────────────
    // CHAIN REACTION HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VChainReactionSystem::OnChainReactionDetected in InitiateCombat().
     * Awards momentum via VMomentumGauge, notifies the attacker's VCombatComponent,
     * and broadcasts OnChainFiredInBattle for Blueprint VFX.
     */
    UFUNCTION()
    void HandleChainDetected(FName ChainID,
                             AVBaseCharacter* Attacker,
                             AVBaseCharacter* Target);


    // ─────────────────────────────────────────────────────────────────────
    // TIMER HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the BattleManagerChainCheckDelay timer.
     * Transitions from ResolvingAction → CheckingChains.
     * Chain detection was already triggered by NotifyActionResolved() —
     * this just advances the state machine after the visual delay.
     */
    void OnChainCheckDelayElapsed();

    /**
     * Called by the BattleManagerStatusTickDelay timer.
     * Transitions from CheckingChains → ApplyingEffects, then immediately
     * ticks TickEndOfTurnEffects() on the character who just finished their turn.
     */
    void OnStatusTickDelayElapsed();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT-READABLE CACHED STATE
    // These are updated in InitiateCombat(), ClearCombatState(), and
    // whenever the underlying data changes. Blueprint widgets read them
    // directly off the subsystem — no function call or exec pin needed.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Active party members for this encounter.
     * Populated in InitiateCombat(), cleared in ClearCombatState().
     * Blueprint: drag off BattleManager reference → CachedParty pin.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    TArray<TObjectPtr<AVBaseCharacter>> CachedParty;

    /**
     * Active enemy combatants for this encounter.
     * Populated in InitiateCombat(), cleared in ClearCombatState().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    TArray<TObjectPtr<AVBaseCharacter>> CachedEnemies;

    /**
     * Full turn queue sorted by SPD, index 0 = next to act.
     * Updated by InitiateCombat() and RefreshTurnOrder().
     * Blueprint TurnOrderWidget reads this to build portrait cards.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    TArray<TObjectPtr<AVBaseCharacter>> CachedTurnQueue;

    /**
     * Index into CachedTurnQueue for whose turn it currently is.
     * Advanced by BeginNextTurn(). Blueprint skill menus read this
     * to highlight the active character portrait.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    int32 ActiveTurnIndex = 0;

    /**
     * Weak ref to the shared VMomentumGauge.
     * Same object as GetMomentumGauge() — exposed here so Blueprint can
     * read it as a property pin without calling a function.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    TWeakObjectPtr<UVMomentumGauge> CachedMomentumGauge;

    /**
     * Momentum 0.0–1.0, pre-computed each turn for Blueprint HUD bars.
     * Updated at the end of NotifyActionResolved() and in ClearCombatState().
     * Reading this directly is cheaper than calling into VMomentumGauge every tick.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Battle Manager|Cache", meta=(AllowPrivateAccess="true"))
    float CachedMomentumPercent = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current state of the ATB turn loop. Idle when no battle is active. */
    EVBattleState CurrentBattleState = EVBattleState::Idle;

    /**
     * All combatants in the current encounter — party members and enemies combined.
     * Populated in InitiateCombat(), cleared in ClearCombatState().
     * Order matches the TurnQueue on the canonical VCombatComponent.
     */
    UPROPERTY()
    TArray<TObjectPtr<AVBaseCharacter>> AllCombatants;

    /**
     * The character whose turn just ended and is being resolved.
     * Set in HandleTurnEnded(), cleared in ClearCombatState().
     * Passed through the timer callbacks to TickEndOfTurnEffects().
     */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> PendingTurnCharacter;

    /**
     * The protagonist's VCombatComponent — the canonical TurnQueue owner.
     * All other combatants' components receive the same TurnQueue array reference.
     * Set in InitiateCombat(), cleared in ClearCombatState().
     */
    UPROPERTY()
    TWeakObjectPtr<UVCombatComponent> CanonicalCombatComponent;

    /**
     * True if the current encounter is a boss fight.
     * EndCombat() uses this to route to BossReward instead of standard Exploring.
     */
    bool bCurrentEncounterIsBoss = false;

    /**
     * Weak ref to the boss actor for the current encounter, or null for standard fights.
     * Set in InitiateCombat() by scanning AllCombatants for AVBossCharacter.
     * Used in EndCombat() to call PlayDefeatDialogue() and resolve BossID.
     * Cleared in ClearCombatState().
     */
    UPROPERTY()
    TWeakObjectPtr<AVBossCharacter> BattleBossActor;

    /**
     * Round counter — incremented each time CurrentTurnIndex wraps to 0.
     * VChainReactionSystem::ClearEventHistory() is called on each new round.
     */
    int32 CurrentRound = 0;

    /** Handle for the BattleManagerChainCheckDelay timer. */
    FTimerHandle ChainCheckTimerHandle;

    /** Handle for the BattleManagerStatusTickDelay timer. */
    FTimerHandle StatusTickTimerHandle;


    // ─────────────────────────────────────────────────────────────────────
    // OWNED COMBAT COMPONENTS
    // UActorComponent subclasses owned via NewObject<>(this) —
    // no actor needed; they are driven manually by this subsystem.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Team-wide momentum resource shared across all party members.
     * Created in Initialize(). Distributed to party VCombatComponents in
     * InitiateCombat() via VCombatComponent::SetMomentumGauge().
     */
    UPROPERTY()
    TObjectPtr<UVMomentumGauge> MomentumGauge;

    /**
     * Cross-skill combo chain detector.
     * Created in Initialize(). Patterns registered in InitiateCombat() from
     * the chain DataTable. RecordSkillEvent() called via NotifyActionResolved().
     */
    UPROPERTY()
    TObjectPtr<UVChainReactionSystem> ChainSystem;

    /**
     * Turn order interrupt wrapper — Delay / Advance / InsertNow operations.
     * Created via NewObject<>(this) in InitiateCombat() and initialized with
     * the canonical VCombatComponent. Shut down in ClearCombatState().
     */
    UPROPERTY()
    TObjectPtr<UVTurnInterruptSystem> InterruptSystem;

    /**
     * Tracks downed companions (HP == 0 but still revivable).
     * Created via NewObject<>(this) in InitiateCombat().
     * Ticked each turn via TickDownedTimers() in TickEndOfTurnEffects().
     * Shut down in ClearCombatState().
     */
    UPROPERTY()
    TObjectPtr<UVDownedStateSystem> DownedStateSystem;

    /**
     * Handles the flee-from-combat mechanic.
     * Created via NewObject<>(this) in InitiateCombat().
     * Called via AttemptEscape() (exposed to Blueprint).
     * Nulled in ClearCombatState().
     */
    UPROPERTY()
    TObjectPtr<UVEscapeSystem> EscapeSystem;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // Set in Initialize() — lifetimes guaranteed to exceed this subsystem.
    // ─────────────────────────────────────────────────────────────────────

    UPROPERTY()
    TObjectPtr<UVEncounterManager> CachedEncounterManager;

    UPROPERTY()
    TObjectPtr<UVGameEventDispatcher> CachedEventDispatcher;

    UPROPERTY()
    TObjectPtr<UVGameFlowManager> CachedFlowManager;

    UPROPERTY()
    TObjectPtr<UVLootManager> CachedLootManager;

    UPROPERTY()
    TObjectPtr<UVExperienceManager> CachedExpManager;

    /**
     * Phase 109 — cached reference to the stagger celebration subsystem.
     * NotifyBreakCompleted() calls TriggerCelebration() on this when all
     * shields are depleted. ClearCombatState() calls ForceEndCelebration()
     * so the locked moment is always released when a battle ends.
     */
    UPROPERTY()
    TObjectPtr<UVStaggerCelebrationSystem> CachedStaggerCelebration;
};
