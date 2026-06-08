#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VBreakSystem.generated.h"

// Delegate fires when all shield layers are broken and Stagger is applied.
// VHUD listens to play the Break visual effect and update the shield UI.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStaggerApplied);

// Delegate fires when Stagger ends. VHUD removes the stagger indicator.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStaggerCleared);

/**
 * UVBreakSystem
 *
 * Actor component that manages Null Shield layers and the Stagger state.
 * Attach to every AVBaseCharacter — enemies will have initialized shield stacks,
 * player-controlled characters will have none (their shield layers array stays empty).
 *
 * HOW THE BREAK SYSTEM WORKS (GDD § 3.2)
 * ────────────────────────────────────────
 * Non-trivial enemies have 1–5 Null Shield layers, each colored by element.
 * Each layer is broken by hitting its matching element (or by Null, which bypasses all).
 * Depleting all layers triggers STAGGER:
 *   • The enemy loses their next turn.
 *   • The enemy takes ×1.5 damage for 2 turns (StaggerDurationTurns).
 *
 * DIFFICULTY MODIFIER (GDD § 3.2)
 * ────────────────────────────────
 * When InitializeShields() is called, the base layer count is adjusted:
 *   • Woven Path (Easy):  base count - 1 (minimum 1 layer)
 *   • The Unveiled (Normal): base count unchanged
 *   • The Nullborn (Hard):   base count + 1
 *
 * NOTE: Difficulty should be read live from VDifficultySubsystem (Phase 4).
 * For Phase 3, the EVDifficulty enum is passed in directly.
 *
 * Constants: VGameConstants.h
 *   • StaggerDamageMultiplier  = 1.5
 *   • StaggerDurationTurns     = 2
 *   • EasyNullShieldModifier   = -1
 *   • NormalNullShieldModifier = 0
 *   • HardNullShieldModifier   = +1
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVBreakSystem : public UActorComponent
{
	GENERATED_BODY()

public:

	UVBreakSystem();


	// ─────────────────────────────────────────────────────────────────────
	// DELEGATES
	// ─────────────────────────────────────────────────────────────────────

	/** Fires the moment all shield layers break and Stagger is applied. */
	UPROPERTY(BlueprintAssignable, Category = "Break System")
	FOnStaggerApplied OnStaggerApplied;

	/** Fires when Stagger ends at the start of the character's turn. */
	UPROPERTY(BlueprintAssignable, Category = "Break System")
	FOnStaggerCleared OnStaggerCleared;


	// ─────────────────────────────────────────────────────────────────────
	// SHIELD STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The remaining Null Shield layers on this character, from outermost inward.
	 * Index 0 is the OUTERMOST (first to be broken).
	 * Each entry is the element required to break that specific layer.
	 * Empty array means: no active shields (either none were set up, or all are broken).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Break System")
	TArray<EVElementType> ShieldLayers;

	/**
	 * True while this character is in the Stagger state.
	 * A Staggered enemy loses their next turn and takes ×1.5 incoming damage.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Break System")
	bool bIsStaggered = false;

	/**
	 * How many turns of Stagger remain on this character.
	 * Starts at ValdruunConstants::StaggerDurationTurns (2) when Stagger is applied.
	 * Decremented by TickStagger() at the start of each of this character's turns.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Break System")
	int32 StaggerTurnsRemaining = 0;


	// ─────────────────────────────────────────────────────────────────────
	// SETUP
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Initialize the shield stack for this enemy at battle start.
	 * Saves the base configuration so ResetForNewBattle() can restore it.
	 *
	 * The provided element array is the NORMAL difficulty configuration.
	 * This function applies the difficulty layer count modifier on top:
	 *   • Easy:   removes the last layer from the array (count - 1, min 1)
	 *   • Normal: no change
	 *   • Hard:   duplicates the innermost layer (count + 1)
	 *
	 * Call this once per encounter when spawning the enemy.
	 *
	 * @param BaseElements  The element required to break each layer, outermost first.
	 *                      Example: { Fire, Ice, Fire } = 3 layers.
	 * @param Difficulty    Current game difficulty — applies layer count modifier.
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	void InitializeShields(const TArray<EVElementType>& BaseElements, EVDifficulty Difficulty);


	// ─────────────────────────────────────────────────────────────────────
	// BREAKING LAYERS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Attempt to break the outermost shield layer with the given attack element.
	 *
	 * A layer breaks when:
	 *   (a) The attack element matches the layer's required element, OR
	 *   (b) The attack element is EVElementType::Null — Null bypasses all shields
	 *       (per CLAUDE.md: "Null is the anti-element. It bypasses elemental resistances").
	 *
	 * Behavior:
	 *   • Layer broken AND shields still remain → removes layer, returns true.
	 *   • Layer broken AND NO shields remain  → calls ApplyStagger(), returns true.
	 *   • No match → does nothing, returns false.
	 *
	 * Does NOT apply damage — callers handle damage separately.
	 * Returns false (silently) if there are no shields and the character is not Staggered,
	 * meaning this character simply had no shields to break.
	 *
	 * @param AttackElement  The element of the incoming hit.
	 * @return               True if a shield layer was broken.
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	bool TryBreakLayer(EVElementType AttackElement);

	/**
	 * Force-break the outermost shield layer regardless of element.
	 * Used by skills with the "Shield Break" property that bypass element matching.
	 *
	 * If all layers are removed, calls ApplyStagger().
	 * Logs a warning if there are no layers to break.
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	void ForceBreakLayer();


	// ─────────────────────────────────────────────────────────────────────
	// STAGGER STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Apply the Stagger state to this character.
	 * Sets bIsStaggered = true and StaggerTurnsRemaining to StaggerDurationTurns (2).
	 * Broadcasts OnStaggerApplied for the HUD and VFX system.
	 *
	 * Called automatically by TryBreakLayer() and ForceBreakLayer().
	 * Can also be called directly by skills that inflict Stagger without going
	 * through the break system (e.g., the Gravewarden's Groundbreak skill).
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	void ApplyStagger();

	/**
	 * Tick the Stagger countdown at the START of this character's turn.
	 * Decrements StaggerTurnsRemaining by 1 and clears the Stagger state
	 * when it reaches 0.
	 *
	 * VCombatComponent calls this from BeginTurn().
	 * Has no effect if bIsStaggered is false.
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	void TickStagger();

	/**
	 * Restore shields and clear Stagger for a new battle encounter.
	 * Restores ShieldLayers from the saved BaseShieldConfiguration.
	 * Resets bIsStaggered and StaggerTurnsRemaining to defaults.
	 *
	 * Call this at the start of each new battle and when a character is revived.
	 */
	UFUNCTION(BlueprintCallable, Category = "Break System")
	void ResetForNewBattle();


	// ─────────────────────────────────────────────────────────────────────
	// QUERIES
	// ─────────────────────────────────────────────────────────────────────

	/** Returns true if this character is currently in the Stagger state. */
	UFUNCTION(BlueprintPure, Category = "Break System")
	bool IsStaggered() const;

	/** Returns how many shield layers this character has remaining. */
	UFUNCTION(BlueprintPure, Category = "Break System")
	int32 GetLayerCount() const;

	/**
	 * Returns the incoming damage multiplier that applies to hits on this character.
	 *
	 * While Staggered:  returns ValdruunConstants::StaggerDamageMultiplier (1.5)
	 * Otherwise:        returns 1.0 (no modifier)
	 *
	 * The damage calculation system reads this when resolving final hit damage.
	 */
	UFUNCTION(BlueprintPure, Category = "Break System")
	float GetIncomingDamageMultiplier() const;

	/**
	 * Returns true if this character has shield layers configured.
	 * Use this to check whether the Break system is active for an enemy.
	 * Player characters have no shield layers and this returns false.
	 */
	UFUNCTION(BlueprintPure, Category = "Break System")
	bool HasShields() const;

	/**
	 * Returns the total number of shield layers this character had at battle start,
	 * AFTER the difficulty modifier was applied by InitializeShields().
	 *
	 * Used by Phase 109 (VStaggerCelebrationSystem) to scale VFX intensity —
	 * a 5-shield boss shatter deserves a bigger explosion than a 1-shield mob.
	 * Returns 0 if InitializeShields() was never called on this component.
	 */
	UFUNCTION(BlueprintPure, Category = "Break System")
	int32 GetBaseShieldCount() const;


private:

	/**
	 * The original shield layer configuration saved when InitializeShields() was called.
	 * Used by ResetForNewBattle() to restore the encounter-start state.
	 * Stored AFTER the difficulty modifier has been applied.
	 */
	TArray<EVElementType> BaseShieldConfiguration;

	/**
	 * Break the outermost layer from ShieldLayers and handle the stagger check.
	 * Shared logic for TryBreakLayer() and ForceBreakLayer().
	 */
	void BreakOutermostLayer();
};
