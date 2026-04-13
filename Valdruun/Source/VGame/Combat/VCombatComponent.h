#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VCombatComponent.generated.h"

// Forward-declare other combat components and the character base.
// Full headers are in the .cpp; we only need pointer types here.
class AVBaseCharacter;
class UVStatusEffectManager;
class UVBreakSystem;
class UVBurstSystem;
class UVMomentumGauge;

// Fires at the start of this character's turn.
// VHUD binds this to highlight the active portrait in the turn queue.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTurnBegun, AVBaseCharacter*, Character);

// Fires at the end of this character's turn.
// The battle manager binds this to advance the TurnQueue index.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTurnEnded, AVBaseCharacter*, Character);

/**
 * Fires after any in-battle reordering of the TurnQueue
 * (delay, advance, insert). VHUD binds this to re-draw the turn order display.
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTurnQueueChanged);

/**
 * UVCombatComponent
 *
 * The central combat component attached to every character in Valdruun.
 * Protagonist, companions, and enemies all carry this component.
 *
 * WHAT THIS SYSTEM OWNS
 * ──────────────────────
 * VCombatComponent coordinates all the per-turn combat subsystems:
 *
 *   VStatusEffectManager → ticked at turn start (DoT, countdown, removal)
 *   VBreakSystem         → stagger ticked at turn start (enemy characters)
 *   VBurstSystem         → receives charge notifications from combat events
 *   VMomentumGauge       → receives fill on kills, breaks, chains
 *
 * It also owns the per-turn action economy:
 *   1 Primary Action  — attack, skill, or spell
 *   1 Reaction Action — guard, parry, dodge (can be saved for enemy turns)
 *   1 Quick Action    — item, reposition, off-hand ability
 *
 * THE TURN QUEUE
 * ─────────────
 * TurnQueue is a shared array of all combatants ordered by SPD.
 * It lives on this component but is managed by the battle manager:
 *   1. Battle manager registers all combatants via SetTurnQueue().
 *   2. SortTurnQueueBySPD() orders them by live SPD (via GetStatWithModifiers).
 *   3. Battle manager calls BeginTurn() on whoever is at CurrentTurnIndex.
 *   4. When that character's turn ends (EndTurn), OnTurnEnded fires.
 *   5. Battle manager listens to OnTurnEnded to advance CurrentTurnIndex.
 *
 * GDD reference: § 3.1 — ATB+ System
 * Architecture:  ARCHITECTURE.md § 2 — VCombatComponent spec
 * Constants:     VGameConstants.h
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVCombatComponent();

protected:

	/**
	 * Sets up internal component references (StatusEffectManager, BreakSystem, BurstSystem)
	 * by looking them up on the same owning actor.
	 */
	virtual void BeginPlay() override;

public:

	// ─────────────────────────────────────────────────────────────────────
	// DELEGATES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Fires at the start of this character's turn.
	 * VHUD binds this to highlight the active turn portrait.
	 * Enemy AI binds this to trigger AI decision-making.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnTurnBegun OnTurnBegun;

	/**
	 * Fires at the end of this character's turn.
	 * The battle manager binds this to advance the TurnQueue to the next combatant.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnTurnEnded OnTurnEnded;

	/**
	 * Fires whenever the TurnQueue order is modified mid-battle
	 * (Delay, Advance, or InsertNow interrupt). VHUD rebinds
	 * DrawTurnQueue() here so the new order is displayed immediately.
	 *
	 * Phase 75 — Target Lock, AOE Preview & Interrupts.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnTurnQueueChanged OnTurnQueueChanged;


	// ─────────────────────────────────────────────────────────────────────
	// TURN QUEUE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * All combatants in the current battle, ordered by SPD (highest first).
	 * Populated by the battle manager via SetTurnQueue().
	 * Dead characters are removed by RemoveFromTurnQueue() when they die.
	 */
	UPROPERTY()
	TArray<TWeakObjectPtr<AVBaseCharacter>> TurnQueue;

	/**
	 * Index into TurnQueue pointing to the character whose turn it currently is.
	 * Advanced by the battle manager after OnTurnEnded fires.
	 * Wraps back to 0 at the end of each round.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	int32 CurrentTurnIndex = 0;


	// ─────────────────────────────────────────────────────────────────────
	// ACTION ECONOMY (per-turn flags)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * True once the Primary Action has been used this turn.
	 * Reset to false by ResetActionsForNewTurn() at the start of each turn.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bPrimaryActionUsed = false;

	/**
	 * True once the Reaction Action has been used this turn.
	 * Reaction Actions can be saved for use during an ENEMY's turn (guard, parry, dodge).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bReactionActionUsed = false;

	/**
	 * True once the Quick Action has been used this turn.
	 * Quick Actions cover items, repositioning, and off-hand abilities.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bQuickActionUsed = false;


	// ─────────────────────────────────────────────────────────────────────
	// COMBAT COMPONENT REFERENCES
	// Set in BeginPlay() by looking up components on the same owning actor.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Reference to the owner's VStatusEffectManager.
	 * VCombatComponent calls TickEffects() at BeginTurn() and reads
	 * AreActionsBlocked() to check for Stun / Frozen / Paranoia.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<UVStatusEffectManager> StatusEffectManager;

	/**
	 * Reference to the owner's VBreakSystem.
	 * VCombatComponent calls TickStagger() at BeginTurn() for enemy characters
	 * and reads GetIncomingDamageMultiplier() for damage calculations.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<UVBreakSystem> BreakSystem;

	/**
	 * Reference to the owner's VBurstSystem.
	 * VCombatComponent calls AddBurstCharge() via NotifyDamageDealt(),
	 * NotifyDamageTaken(), and NotifyPerfectParry().
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<UVBurstSystem> BurstSystem;

	/**
	 * Weak reference to the team-wide VMomentumGauge, set by the battle manager.
	 * All party characters' VCombatComponents point to the same VMomentumGauge instance.
	 * This component calls AddMomentum() on enemy kills, breaks, and chain reactions.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<UVMomentumGauge> MomentumGauge;


	// ─────────────────────────────────────────────────────────────────────
	// GAME SPEED HELPERS (Phase 33 Patch B)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Returns the speed-scaled turn-transition delay in seconds.
	 *
	 * The battle manager Blueprint reads this when setting its inter-turn timer.
	 * Routes through VGameSpeedManager so locked moments automatically restore 1×.
	 *
	 * Formula: CombatTurnTransitionDelay / CombatSpeedMultiplier,
	 *          clamped ≥ CombatSpeedMinDelay.
	 *
	 * Returns ValdruunConstants::CombatTurnTransitionDelay (0.6s) if VGameSpeedManager
	 * is unavailable.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Speed")
	float GetTurnTransitionDelay() const;

	/**
	 * Returns the speed-scaled enemy-action delay in seconds.
	 *
	 * The battle manager Blueprint reads this before calling ExecuteAITurn().
	 * Routes through VGameSpeedManager so locked moments automatically restore 1×.
	 *
	 * Formula: CombatEnemyActionDelay / CombatSpeedMultiplier,
	 *          clamped ≥ CombatSpeedMinDelay.
	 *
	 * Returns ValdruunConstants::CombatEnemyActionDelay (0.4s) if VGameSpeedManager
	 * is unavailable.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat|Speed")
	float GetEnemyActionDelay() const;


	// ─────────────────────────────────────────────────────────────────────
	// TURN FLOW
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Start this character's turn.
	 *
	 * Called by the battle manager when CurrentTurnIndex points to this character.
	 *
	 * Steps (in order):
	 *   1. Early-out if the character is dead — dead characters skip their turn.
	 *   2. StatusEffectManager->TickEffects() — deal DoT, decrement counters.
	 *   3. BreakSystem->TickStagger() — only meaningful on enemy characters.
	 *   4. Check AreActionsBlocked() (Stun / Frozen / Paranoia).
	 *      If blocked: broadcast OnTurnBegun then OnTurnEnded immediately (pass-through turn).
	 *   5. ResetActionsForNewTurn() — clear all three action flags.
	 *   6. Broadcast OnTurnBegun to notify HUD and AI systems.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void BeginTurn();

	/**
	 * End this character's turn.
	 * Broadcasts OnTurnEnded. The battle manager advances CurrentTurnIndex in response.
	 *
	 * Call this when:
	 *   (a) The player has confirmed they are done with their actions, OR
	 *   (b) AreAllActionsUsed() returns true (all three slots are spent), OR
	 *   (c) The AI has resolved all its decisions for this turn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void EndTurn();

	/**
	 * Reset all three action flags (Primary, Reaction, Quick) to unused.
	 * Called automatically at the start of each turn by BeginTurn().
	 * Can also be called by skills that grant an extra action mid-turn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ResetActionsForNewTurn();

	/**
	 * Remove this character from the TurnQueue.
	 * Called by AVBaseCharacter::Die() to pull the dead character out of turn rotation.
	 * Safe to call if the character is not in the queue (no-op with a log).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void RemoveFromTurnQueue();

	/**
	 * Shift a character's position in the TurnQueue by Delta positions.
	 * Positive Delta = delay (later turn). Negative Delta = advance (earlier turn).
	 *
	 * Rules:
	 *   - Character must be in TurnQueue (logs warning if not found).
	 *   - Cannot shift before CurrentTurnIndex + 1 (can't swap before current actor).
	 *   - Clamped to [CurrentTurnIndex + 1, TurnQueue.Num() - 1] after shift.
	 *   - Broadcasts OnTurnQueueChanged on success.
	 *
	 * Blueprint battle manager calls this after VTurnInterruptSystem validates the move.
	 *
	 * @param TargetCharacter  The combatant to move.
	 * @param Delta            Positions to shift (+delay, -advance).
	 * Phase 75 — Interrupts.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ShiftTurnQueueEntry(AVBaseCharacter* TargetCharacter, int32 Delta);

	/**
	 * Move a character to act immediately after the current combatant.
	 * Inserts at TurnQueue[CurrentTurnIndex + 1], shifting all others down.
	 *
	 * If the character is already at CurrentTurnIndex + 1, this is a no-op.
	 * Broadcasts OnTurnQueueChanged on success.
	 *
	 * Used by InsertNow interrupt skills and chain-reaction interrupts.
	 *
	 * @param TargetCharacter  The combatant to insert next in queue.
	 * Phase 75 — Interrupts.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void InsertTurnAfterCurrent(AVBaseCharacter* TargetCharacter);

	/**
	 * Returns the current TurnQueue as a read-only array for display purposes.
	 * VHUD and VAOEPreviewWidget read this after OnTurnQueueChanged fires.
	 * Phase 75 — Target Lock, AOE Preview & Interrupts.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat")
	TArray<AVBaseCharacter*> GetTurnQueueSnapshot() const;


	// ─────────────────────────────────────────────────────────────────────
	// ACTION ECONOMY — USE FUNCTIONS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Mark the Primary Action as spent for this turn.
	 * Logs a warning if it was already used — callers should check CanUsePrimaryAction() first.
	 * After marking, calls EndTurn() automatically if AreAllActionsUsed() returns true.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void UsePrimaryAction();

	/**
	 * Mark the Reaction Action as spent for this turn.
	 * Logs a warning if it was already used.
	 * Reactions can be spent on the enemy's turn — no EndTurn auto-call here.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void UseReactionAction();

	/**
	 * Mark the Quick Action as spent for this turn.
	 * Logs a warning if it was already used.
	 * After marking, calls EndTurn() automatically if AreAllActionsUsed() returns true.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void UseQuickAction();


	// ─────────────────────────────────────────────────────────────────────
	// ACTION ECONOMY — QUERY FUNCTIONS
	// ─────────────────────────────────────────────────────────────────────

	/** Returns true if the Primary Action is still available this turn. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool CanUsePrimaryAction() const;

	/** Returns true if the Reaction Action is still available this turn. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool CanUseReactionAction() const;

	/** Returns true if the Quick Action is still available this turn. */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool CanUseQuickAction() const;

	/**
	 * Returns true if all three action slots are spent this turn.
	 * When this returns true, UsePrimaryAction() and UseQuickAction() call EndTurn().
	 * AI turn resolution also checks this to know when it is done.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool AreAllActionsUsed() const;


	// ─────────────────────────────────────────────────────────────────────
	// BURST CHARGE NOTIFICATIONS
	// Called by the damage resolution and input systems to feed burst charge.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Notify the BurstSystem that this character dealt damage.
	 * Adds ValdruunConstants::BurstFillOnDamageDealt (8.0) charge.
	 * Call this AFTER confirming that the hit landed and damage was applied.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyDamageDealt();

	/**
	 * Notify the BurstSystem that this character received damage.
	 * Adds ValdruunConstants::BurstFillOnDamageTaken (4.0) charge.
	 * Called automatically by AVBaseCharacter::TakeDamage() (Phase 3 wiring).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyDamageTaken();

	/**
	 * Notify the BurstSystem that this character executed a perfect parry.
	 * Adds ValdruunConstants::BurstFillOnPerfectParry (20.0) charge.
	 * Called by the input timing system when a parry is registered as frame-perfect.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyPerfectParry();


	// ─────────────────────────────────────────────────────────────────────
	// MOMENTUM NOTIFICATIONS
	// Called by the battle manager after significant events.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Notify the MomentumGauge that this character just killed an enemy.
	 * Adds ValdruunConstants::MomentumOnKill (15.0) to the team gauge.
	 * Call after confirming the kill (enemy HP hits 0 and Die() fires).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyEnemyKilled();

	/**
	 * Notify the MomentumGauge that this character's attack completed a Break.
	 * Adds ValdruunConstants::MomentumOnBreak (20.0) to the team gauge.
	 * Call when VBreakSystem fires OnStaggerApplied (all shields depleted).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyBreakCompleted();

	/**
	 * Notify the MomentumGauge that a chain reaction was triggered.
	 * Adds ValdruunConstants::MomentumOnChain (10.0) to the team gauge.
	 * Call when VChainReactionSystem (Phase 5) confirms a combo chain.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyChainReaction();


	// ─────────────────────────────────────────────────────────────────────
	// BATTLE SETUP
	// Called by the battle manager before the first turn.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Set the shared TurnQueue from the battle manager.
	 * Must be called BEFORE BeginTurn() fires on any character.
	 * Pass all combatants in the encounter; SortTurnQueueBySPD() will order them.
	 *
	 * @param NewQueue  All combatants in the battle (order does not matter — will be sorted).
	 */
	void SetTurnQueue(const TArray<TWeakObjectPtr<AVBaseCharacter>>& NewQueue);

	/**
	 * Sort TurnQueue by SPD stat, highest first.
	 * Uses GetStatWithModifiers() so Slow/buff effects are factored in live.
	 *
	 * Call at battle start (after SetTurnQueue) and whenever a speed modifier
	 * changes the turn order mid-battle (Slow status, speed buff skill, etc.).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SortTurnQueueBySPD();

	/**
	 * Assign the team-wide momentum gauge to this character's component.
	 * Called by the battle manager for every character in the party.
	 * All three active party members will point to the same VMomentumGauge.
	 *
	 * @param Gauge  The shared momentum gauge component on the battle manager actor.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetMomentumGauge(UVMomentumGauge* Gauge);


private:

	/** Cached pointer to the owning character for turn-start checks and logging. */
	UPROPERTY()
	TWeakObjectPtr<AVBaseCharacter> OwnerCharacter;

	/**
	 * True while it is currently this character's turn.
	 * Set by BeginTurn(), cleared by EndTurn().
	 * Guards against actions being used outside of this character's turn.
	 */
	bool bIsMyTurn = false;
};
