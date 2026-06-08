#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VBurstSystem.generated.h"

class AVBaseCharacter;

// Fires when a character's Burst Phase begins.
// VCombatComponent uses this to pause enemy AI.
// VHUD uses this to activate Music Layer 4 and show the burst UI.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBurstPhaseStarted);

// Fires when Burst Phase ends (timer expired or manually cut short).
// VCombatComponent uses this to resume enemy AI.
// VHUD uses this to fade out Music Layer 4 (1.2 second fade per GDD § 10.1).
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBurstPhaseEnded);

/**
 * UVBurstSystem
 *
 * Actor component that manages the Burst Bar and Burst Phase window for one character.
 * Attach to every AVBaseCharacter (protagonist, companions, and enemies that have burst).
 *
 * THE BURST BAR
 * ─────────────
 * A 0–100 meter that fills from combat actions:
 *   • Dealing damage:   +8 (BurstFillOnDamageDealt)
 *   • Taking damage:    +4 (BurstFillOnDamageTaken)
 *   • Perfect parry:   +20 (BurstFillOnPerfectParry)
 *   • Passive skills:  variable (call AddBurstCharge directly)
 *
 * When the bar reaches 100, TriggerBurstPhase() fires automatically.
 * The bar resets to 0 when Burst Phase ends.
 *
 * DIFFICULTY SCALING ON FILL RATE (GDD § 3.1 / § 4.1)
 * ──────────────────────────────────────────────────────
 * The fill amount is multiplied by a difficulty scalar before being applied:
 *   • Woven Path (Easy):  × 1.4 (fills faster)
 *   • The Unveiled (Normal): × 1.0 (baseline)
 *   • The Nullborn (Hard):   × 0.75 (fills slower)
 *
 * Phase 94 wired this to VDifficultySubsystem::GetBurstBarFillMultiplier() —
 * AddBurstCharge() reads the live multiplier via the Game Instance subsystem.
 *
 * THE BURST PHASE
 * ───────────────
 * A real-time free-attack window (GDD § 3.1):
 *   • Duration: 4.0 seconds base (BurstPhaseDurationBase)
 *   • Level 10+: +1.0 second bonus (BurstPhaseDurationLv10Bonus)
 *   • Hard mode: -1.0 second penalty (HardBurstPhasePenalty)
 *   • Minimum duration clamped to 1.0 second regardless of penalties
 *   • During burst: player chains attacks freely; enemy AI is paused
 *   • Music Layer 4 activates on entry, fades 1.2s on exit
 *   • Burst Bar resets to 0 when phase ends
 *
 * Constants: VGameConstants.h
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVBurstSystem : public UActorComponent
{
	GENERATED_BODY()

public:

	UVBurstSystem();

protected:

	/** Caches the owner pointer for level-based burst duration calculation. */
	virtual void BeginPlay() override;

	/**
	 * Ticks down BurstPhaseTimeRemaining during an active Burst Phase.
	 * Tick is DISABLED when no Burst Phase is active — only enabled by TriggerBurstPhase.
	 */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                            FActorComponentTickFunction* ThisTickFunction) override;

public:

	// ─────────────────────────────────────────────────────────────────────
	// DELEGATES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Fires the moment Burst Phase begins.
	 * VCombatComponent binds this to pause all enemy AI.
	 * VHUD binds this to activate Music Layer 4 and show burst effects.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Burst System")
	FOnBurstPhaseStarted OnBurstPhaseStarted;

	/**
	 * Fires when Burst Phase ends (timer expired or forced end).
	 * VCombatComponent binds this to resume enemy AI.
	 * VHUD binds this to trigger the 1.2-second Music Layer 4 fade-out.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Burst System")
	FOnBurstPhaseEnded OnBurstPhaseEnded;


	// ─────────────────────────────────────────────────────────────────────
	// BURST BAR STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Current Burst Bar value (0.0 to BurstBarMax = 100.0).
	 * Read-only from outside — modified only by AddBurstCharge() and TriggerBurstPhase().
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Burst System")
	float BurstBar = 0.0f;

	/**
	 * True while this character is actively in a Burst Phase window.
	 * VCombatComponent checks this to grant free chained actions to the player.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Burst System")
	bool bIsBurstPhaseActive = false;

	/**
	 * Seconds remaining in the current Burst Phase.
	 * Counts down each frame in TickComponent() while bIsBurstPhaseActive is true.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Burst System")
	float BurstPhaseTimeRemaining = 0.0f;


	// ─────────────────────────────────────────────────────────────────────
	// BURST BAR — FILLING
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Add charge to the Burst Bar, applying the current difficulty fill multiplier.
	 *
	 * The raw amount is multiplied by the difficulty scalar before being added:
	 *   Easy: Amount * 1.4 | Normal: Amount * 1.0 | Hard: Amount * 0.75
	 *
	 * If the bar reaches or exceeds BurstBarMax (100), TriggerBurstPhase() is
	 * called automatically and the bar resets to 0.
	 *
	 * Use these constants from VGameConstants.h for the Amount parameter:
	 *   • BurstFillOnDamageDealt  (8.0)  — called by VCombatComponent::NotifyDamageDealt
	 *   • BurstFillOnDamageTaken  (4.0)  — called by VCombatComponent::NotifyDamageTaken
	 *   • BurstFillOnPerfectParry (20.0) — called by VCombatComponent::NotifyPerfectParry
	 *
	 * @param Amount  The raw charge amount before difficulty scaling.
	 */
	UFUNCTION(BlueprintCallable, Category = "Burst System")
	void AddBurstCharge(float Amount);

	/**
	 * Returns the Burst Bar as a normalized value (0.0 = empty, 1.0 = full).
	 * VHUD uses this to drive the progress bar fill percentage.
	 */
	UFUNCTION(BlueprintPure, Category = "Burst System")
	float GetBurstBarPercent() const;


	// ─────────────────────────────────────────────────────────────────────
	// BURST PHASE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Start the Burst Phase.
	 *
	 * This function:
	 *   1. Resets BurstBar to 0.
	 *   2. Sets bIsBurstPhaseActive = true.
	 *   3. Loads BurstPhaseTimeRemaining from GetBurstPhaseDuration().
	 *   4. Enables component Tick so the timer counts down.
	 *   5. Broadcasts OnBurstPhaseStarted.
	 *
	 * Called automatically by AddBurstCharge() when BurstBar hits 100.
	 * Can also be triggered directly by specific skills or debug tools.
	 *
	 * Logs a warning if Burst Phase is already active (double-trigger guard).
	 */
	UFUNCTION(BlueprintCallable, Category = "Burst System")
	void TriggerBurstPhase();

	/**
	 * End the Burst Phase.
	 *
	 * This function:
	 *   1. Sets bIsBurstPhaseActive = false.
	 *   2. Disables component Tick (no need to count down when not active).
	 *   3. Broadcasts OnBurstPhaseEnded.
	 *
	 * Called automatically by TickComponent() when the timer hits 0.
	 * Can also be called manually to cut the phase short.
	 */
	UFUNCTION(BlueprintCallable, Category = "Burst System")
	void EndBurstPhase();

	/**
	 * Returns true if this character is currently in an active Burst Phase.
	 * VCombatComponent uses this to gate the free-attack chain logic.
	 */
	UFUNCTION(BlueprintPure, Category = "Burst System")
	bool IsBurstPhaseActive() const;

	/**
	 * Calculate and return the total Burst Phase duration for this character.
	 *
	 * Formula:
	 *   Duration = BurstPhaseDurationBase (4.0s)
	 *            + (Level >= 10 ? BurstPhaseDurationLv10Bonus : 0.0)  (+1.0s)
	 *            + (Hard difficulty ? HardBurstPhasePenalty : 0.0)     (-1.0s)
	 *
	 * Result is clamped to a minimum of 1.0 second.
	 *
	 * Level is read live from the owner character's BaseStats.Level so the
	 * bonus kicks in automatically upon reaching Level 10 without any extra state.
	 *
	 * Phase 94 wired TriggerBurstPhase() to pass the live difficulty via
	 * VDifficultySubsystem::GetCurrentDifficulty() instead of a hardcoded value.
	 *
	 * @param CurrentDifficulty  The active difficulty setting (read live by VBurstSystem.cpp).
	 */
	UFUNCTION(BlueprintPure, Category = "Burst System")
	float GetBurstPhaseDuration(EVDifficulty CurrentDifficulty) const;


private:

	/**
	 * Cached pointer to the owning character.
	 * Used by GetBurstPhaseDuration() to read BaseStats.Level for the Lv10 bonus,
	 * and by AddBurstCharge() in future when reading live difficulty.
	 */
	UPROPERTY()
	TWeakObjectPtr<AVBaseCharacter> OwnerCharacter;
};
