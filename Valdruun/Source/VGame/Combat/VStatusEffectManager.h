#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VStatusEffectManager.generated.h"

// Forward-declare VBaseCharacter to avoid a circular include.
// VStatusEffectManager lives ON VBaseCharacter, so we only need
// the pointer type in the header. The full definition is in the .cpp.
class AVBaseCharacter;

/**
 * UVStatusEffectManager
 *
 * Actor component that tracks, ticks, and removes all 14 status effects
 * for one character. Attach this to every AVBaseCharacter subclass
 * (protagonist, companions, and enemies).
 *
 * WHAT THIS SYSTEM DOES
 * ─────────────────────
 * • Stores a TArray of FVStatusEffectInstance — all currently active effects.
 * • ApplyEffect(): adds a new effect or refreshes an existing one.
 *   NullriftStack is the exception — it stacks up to 5 rather than refreshing.
 * • TickEffects(): called once at the START of the owner's turn.
 *   Deals DoT damage (Bleed/Poison/Burn), decrements turn counters,
 *   and removes expired effects.
 * • RemoveEffect(): used by items and skills to cleanse specific effects.
 * • ApplyStatModifiers(): called inside GetStatWithModifiers() to fold
 *   all active debuff penalties into the live stat calculation.
 *
 * GDD reference: § 3.6 — Status Effect Registry
 * Constants:     VGameConstants.h (all durations and percentages)
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVStatusEffectManager : public UActorComponent
{
	GENERATED_BODY()

public:

	UVStatusEffectManager();

protected:

	/** Caches the owner pointer and validates it is a VBaseCharacter. */
	virtual void BeginPlay() override;

public:

	// ─────────────────────────────────────────────────────────────────────
	// ACTIVE EFFECTS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * All currently active status effects on this character.
	 * Read-only from outside — modify only through ApplyEffect / RemoveEffect.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Status Effects")
	TArray<FVStatusEffectInstance> ActiveEffects;


	// ─────────────────────────────────────────────────────────────────────
	// APPLYING EFFECTS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Apply a status effect to this character.
	 *
	 * Behavior by effect:
	 *   • Most effects: if already active, TurnsRemaining is refreshed to the full
	 *     default duration (no double-stacking of penalties — the clock just resets).
	 *   • NullriftStack: adds exactly one stack. Caps at NullriftMaxStacks (5).
	 *     Trying to add beyond cap logs a warning and does nothing.
	 *   • Stagger: intended to be applied by VBreakSystem, but supported here
	 *     for skills that inflict Stagger directly.
	 *
	 * @param Type       Which status effect to apply.
	 * @param Instigator The actor that applied the effect (used in log output).
	 */
	UFUNCTION(BlueprintCallable, Category = "Status Effects")
	void ApplyEffect(EVStatusEffect Type, AActor* Instigator);

	/**
	 * Forcibly remove a status effect by type.
	 *
	 * Used by items and elemental skills:
	 *   • Antidote Salve  → removes Bleed, Poison, Burn
	 *   • Clearstone      → removes Stun, Dizzy, Blind
	 *   • Fire skill      → removes Frozen
	 *   • Speed buff      → removes Slow
	 *
	 * For NullriftStack: removes ALL stacks at once.
	 * Use RemoveNullriftStacks() if you need partial removal (e.g., Nulldrain).
	 *
	 * Logs a warning if the effect is not currently active — this helps catch
	 * item use errors early during development.
	 *
	 * @param Type  Which effect to remove.
	 */
	UFUNCTION(BlueprintCallable, Category = "Status Effects")
	void RemoveEffect(EVStatusEffect Type);

	/**
	 * Remove a specific number of NullriftStack stacks.
	 *
	 *   • Nullward Tonic         → removes all 5 stacks (pass NullriftMaxStacks)
	 *   • Bloodrite Nulldrain    → removes 1 stack per use
	 *
	 * Passing more than the current stack count safely removes all stacks.
	 *
	 * @param StacksToRemove  How many stacks to reduce by.
	 */
	UFUNCTION(BlueprintCallable, Category = "Status Effects")
	void RemoveNullriftStacks(int32 StacksToRemove);


	// ─────────────────────────────────────────────────────────────────────
	// QUERIES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Returns true if this character currently has the given status effect active.
	 * Use this as a quick gate before combat logic (e.g. "is this target Frozen?").
	 *
	 * @param Type  The effect type to check.
	 */
	UFUNCTION(BlueprintPure, Category = "Status Effects")
	bool HasEffect(EVStatusEffect Type) const;

	/**
	 * Returns the current NullriftStack count (0–5).
	 * GetStatWithModifiers() uses this to apply the -20% per stack penalty.
	 * Returns 0 if NullriftStack is not active at all.
	 */
	UFUNCTION(BlueprintPure, Category = "Status Effects")
	int32 GetNullriftStacks() const;

	/**
	 * Returns true if all of this character's actions are blocked this turn.
	 * True when any of the following are active: Stun, Frozen, Paranoia.
	 * VCombatComponent checks this at BeginTurn() to skip the action phase.
	 */
	UFUNCTION(BlueprintPure, Category = "Status Effects")
	bool AreActionsBlocked() const;


	// ─────────────────────────────────────────────────────────────────────
	// TURN PROCESSING
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Process per-turn effects. MUST be called at the START of the owner's turn.
	 * VCombatComponent calls this from BeginTurn().
	 *
	 * Order of operations:
	 *   1. Deal DoT damage for Bleed, Poison, and Burn (% of MaxHP from VGameConstants).
	 *   2. Decrement TurnsRemaining on all timed effects.
	 *   3. Remove any effects where TurnsRemaining has reached 0.
	 *
	 * NOT ticked here:
	 *   • NullriftStack — persistent, no turn count; cleared only by items/skills.
	 *   • Stagger       — ticked by VBreakSystem::TickStagger() instead.
	 *   • Paranoia      — 1 turn, consumed by the action resolver when the
	 *                     random attack fires (it is decremented here but
	 *                     the action system removes it when the attack resolves).
	 *   • Frenzy        — persists until NullriftStacks are cleared; no tick.
	 */
	UFUNCTION(BlueprintCallable, Category = "Status Effects")
	void TickEffects();

	/**
	 * Fold all active status effect stat penalties into the provided stats struct.
	 * Called by AVBaseCharacter::GetStatWithModifiers() — never call directly.
	 *
	 * Modifications applied (in this order):
	 *   1. NullriftStack: each stack multiplies ALL stats by (1 - 0.20). Stacks
	 *      are applied multiplicatively: 3 stacks = ×0.80 × ×0.80 × ×0.80 = ×0.512.
	 *   2. Slow:   SPD *= SlowSPDMultiplier (0.5)
	 *   3. Brunt:  DEF *= (1 - BruntDefPenalty) = × 0.85
	 *   4. Frenzy: ATK *= (1 + FrenzyATKBonus), DEF *= (1 - FrenzyDEFPenalty)
	 *      Note: Frenzy DEF penalty stacks on top of Brunt if both are active.
	 *   5. Dizzy:  Accuracy *= (1 - DizzyAccuracyPenalty) = × 0.70
	 *   6. Blind:  Accuracy *= (1 - BlindAccuracyPenalty) = × 0.60
	 *      Note: both active → 0.70 × 0.60 = 0.42 net hit-chance.
	 *
	 * @param InOutStats  The stats struct to modify in place.
	 */
	UFUNCTION(BlueprintCallable, Category = "Status Effects")
	void ApplyStatModifiers(FVCharacterStats& InOutStats) const;

	/**
	 * Blueprint-accessible version of ApplyStatModifiers().
	 * Takes BaseStats by value and returns a modified copy — Blueprint cannot
	 * pass structs by mutable reference, so this overload is needed for BP graphs.
	 *
	 * Example Blueprint usage:
	 *   Local Var "DisplayStats" = GetStatsWithModifiers(Character->GetBaseStats())
	 *   → Use DisplayStats.ATK / DEF / SPD for UI display, damage preview, etc.
	 *
	 * The return value is always a fresh copy. This function has no side effects.
	 *
	 * @param BaseStats  The unmodified stats struct (e.g. from VCharacterStats->GetBaseStats()).
	 * @return           A copy of BaseStats with all active status effect penalties applied.
	 */
	UFUNCTION(BlueprintPure, Category = "Status Effects")
	FVCharacterStats GetStatsWithModifiers(FVCharacterStats BaseStats) const;


private:

	/**
	 * Cached pointer to the owning character.
	 * Set in BeginPlay(). Used by ProcessDoTDamage() to read MaxHP without
	 * requiring the owner to be passed into every function call.
	 */
	UPROPERTY()
	TWeakObjectPtr<AVBaseCharacter> OwnerCharacter;

	/**
	 * Find the index of a status effect in the ActiveEffects array.
	 * Returns INDEX_NONE if the effect is not currently active.
	 *
	 * @param Type  Effect type to find.
	 */
	int32 FindEffectIndex(EVStatusEffect Type) const;

	/**
	 * Apply per-turn DoT damage from one Bleed, Poison, or Burn instance.
	 * Called by TickEffects() for each DoT-type effect in the ActiveEffects array.
	 * Damage = (MaxHP * percentageConstant). Reads MaxHP from OwnerCharacter.
	 *
	 * @param Effect  The DoT effect instance to process.
	 */
	void ProcessDoTDamage(const FVStatusEffectInstance& Effect);

	/**
	 * Return the default TurnsRemaining for a newly applied status effect.
	 * All values come from VGameConstants.h — no magic numbers in the logic.
	 * Returns 0 for persistent effects (NullriftStack, Frenzy) that have no timer.
	 *
	 * @param Type  The effect type.
	 * @return      Initial TurnsRemaining value to assign when applying.
	 */
	static int32 GetDefaultDuration(EVStatusEffect Type);
};
