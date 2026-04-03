#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VMomentumGauge.generated.h"

// Fires after any change to the momentum value (fill or spend).
// Passes the new value and the max so the HUD can compute fill percentage.
// VHUD binds this delegate to update the gauge bar in real time.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMomentumChanged, float, NewValue, float, MaxValue);

/**
 * UVMomentumGauge
 *
 * Actor component representing the team-wide shared Momentum resource.
 *
 * WHAT IS MOMENTUM? (GDD § 3.4)
 * ───────────────────────────────
 * The Momentum Gauge is a shared resource for the entire party — all three
 * active party members draw from and contribute to the same pool.
 * It is displayed as a bar beneath all three party HP bars in the combat HUD.
 *
 * GAINING MOMENTUM
 * ─────────────────
 *   • Enemy kill:         +15 (MomentumOnKill)
 *   • Break all shields:  +20 (MomentumOnBreak)
 *   • Chain reaction:     +10 (MomentumOnChain)
 *
 * SPENDING MOMENTUM
 * ─────────────────
 * Ultimate skills and Forbidden Techniques each have a momentum cost.
 * The caller is responsible for specifying the cost — SpendMomentum()
 * returns false if insufficient, and the skill should not fire.
 *
 * WHERE THIS COMPONENT LIVES
 * ──────────────────────────
 * Attach this component to the battle manager actor, NOT to individual characters.
 * VCombatComponent on each character holds a weak reference to this component,
 * set by the battle manager at battle start via VCombatComponent::SetMomentumGauge().
 *
 * Constants: VGameConstants.h
 *   • MomentumGaugeMax   = 100.0
 *   • MomentumOnKill     = 15.0
 *   • MomentumOnBreak    = 20.0
 *   • MomentumOnChain    = 10.0
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVMomentumGauge : public UActorComponent
{
	GENERATED_BODY()

public:

	UVMomentumGauge();


	// ─────────────────────────────────────────────────────────────────────
	// DELEGATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Fires after every change to CurrentMomentum, passing the new value and max.
	 * VHUD binds this to update the momentum bar immediately on any add or spend.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Momentum")
	FOnMomentumChanged OnMomentumChanged;


	// ─────────────────────────────────────────────────────────────────────
	// STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Current team Momentum value (0.0 to MomentumGaugeMax = 100.0).
	 * Read-only from outside — use AddMomentum() and SpendMomentum() to modify.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Momentum")
	float CurrentMomentum = 0.0f;


	// ─────────────────────────────────────────────────────────────────────
	// ADDING MOMENTUM
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Add momentum to the team gauge. Clamps the result at MomentumGaugeMax (100.0).
	 * Broadcasts OnMomentumChanged after any successful addition.
	 *
	 * Callers should use the named constants from VGameConstants.h:
	 *   ValdruunConstants::MomentumOnKill   (+15) — after an enemy is killed
	 *   ValdruunConstants::MomentumOnBreak  (+20) — after all shields break
	 *   ValdruunConstants::MomentumOnChain  (+10) — after a chain reaction fires
	 *
	 * Logs a warning if Amount <= 0 (use SpendMomentum for negative changes).
	 *
	 * @param Amount  How much momentum to add. Must be positive.
	 */
	UFUNCTION(BlueprintCallable, Category = "Momentum")
	void AddMomentum(float Amount);


	// ─────────────────────────────────────────────────────────────────────
	// SPENDING MOMENTUM
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Spend momentum from the team gauge.
	 *
	 * Returns false (without deducting) if there is not enough momentum.
	 * Callers MUST check the return value and prevent the skill from firing
	 * if this returns false — do not assume the deduction succeeded.
	 *
	 * Broadcasts OnMomentumChanged on success.
	 *
	 * @param Amount  How much momentum to spend. Must be positive.
	 * @return        True if the deduction succeeded. False if insufficient.
	 */
	UFUNCTION(BlueprintCallable, Category = "Momentum")
	bool SpendMomentum(float Amount);

	/**
	 * Returns true if the gauge currently holds at least the given amount.
	 * Use this as a pre-check before showing a skill as available in the UI,
	 * without committing to the spend yet.
	 *
	 * @param Amount  The required momentum.
	 * @return        True if CurrentMomentum >= Amount.
	 */
	UFUNCTION(BlueprintPure, Category = "Momentum")
	bool HasEnoughMomentum(float Amount) const;


	// ─────────────────────────────────────────────────────────────────────
	// HUD / UI HELPERS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Returns the current momentum as a normalized 0.0–1.0 value.
	 * VHUD uses this to set the fill percentage of the gauge progress bar.
	 */
	UFUNCTION(BlueprintPure, Category = "Momentum")
	float GetMomentumPercent() const;


	// ─────────────────────────────────────────────────────────────────────
	// BATTLE LIFECYCLE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Reset momentum to 0 at the start of a new battle.
	 * Call this when a new encounter begins, before BeginTurn() fires.
	 * Broadcasts OnMomentumChanged so the HUD clears the gauge immediately.
	 */
	UFUNCTION(BlueprintCallable, Category = "Momentum")
	void ResetForNewBattle();
};
