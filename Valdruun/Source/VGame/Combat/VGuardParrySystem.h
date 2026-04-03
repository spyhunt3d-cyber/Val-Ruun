#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VGuardParrySystem.generated.h"

// Forward declarations — full headers in .cpp.
class AVBaseCharacter;
class UVCombatComponent;
class UVBurstSystem;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fires when a standard Guard is activated.
 * VHUD binds this to show the guard pose indicator on the character portrait.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGuardActivated);

/**
 * Fires when a perfect Parry is executed (input within ParryTimingWindowSeconds).
 * Receives the raw damage amount that was reflected back at the attacker.
 *
 * Bindings:
 *   VCombatComponent → add BurstFillOnPerfectParry charge
 *   VHUD             → play "PARRY!" indicator and screen flash
 *   Class handlers   → Mirrorclad copies the attacker's active buff
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPerfectParry, float, ReturnDamage);

/**
 * Fires when a Dodge is executed successfully.
 * VHUD binds this to play the dodge animation trigger and the "Evade!" text.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodgeExecuted);

/**
 * Fires when the parry timing window opens (attack animation begins on enemy).
 * Input system uses this as the start of the ParryTimingWindowSeconds window.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnParryWindowOpened);

/**
 * Fires when the parry timing window closes without a successful parry input.
 * VHUD dims the parry prompt to indicate the window has passed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnParryWindowClosed);


// =============================================================================
// GUARD / PARRY SYSTEM
// =============================================================================

/**
 * UVGuardParrySystem
 *
 * Actor component that manages the three defensive reactions: Guard, Parry, Dodge.
 * Attach to every AVBaseCharacter — enemies use Guard only; Parry and Dodge are
 * exclusively player and companion actions.
 *
 * THREE DEFENSIVE ACTIONS (GDD § 3.1 — Reaction Actions):
 * ─────────────────────────────────────────────────────────
 *
 * GUARD
 *   Cost:   1 Reaction Action
 *   Effect: Reduce incoming damage by 30% (GuardDamageReduction in VGameConstants.h).
 *           Grants a small Burst Bar fill equal to BurstFillOnDamageTaken.
 *           The remaining 70% still lands on the character.
 *   Usage:  Call ActivateGuard() before the hit is applied.
 *           Call ProcessIncomingDamage(RawDamage) to get the reduced value.
 *           Call DeactivateGuard() after the hit resolves.
 *
 * PARRY
 *   Cost:   1 Reaction Action (same slot as Guard)
 *   Window: ParryTimingWindowSeconds (0.3s) after OpenParryWindow() is called.
 *   Effect: Negates ALL incoming damage for this hit.
 *           Returns 50% of the raw damage to the attacker as unblockable damage.
 *           Grants ParryBurstGrantAmount (20) Burst Bar fill.
 *           Triggers class-specific perfect-parry effects via OnPerfectParry.
 *   Usage:  Call OpenParryWindow() when the enemy attack animation commits.
 *           Call AttemptParry() on player reaction input.
 *           Returns true if the parry succeeded (input was within the window).
 *
 * DODGE
 *   Cost:   1 QUICK Action (NOT the Reaction Action slot — GDD § 3.1)
 *   Effect: Avoid 100% of damage for this hit — no damage taken at all.
 *           No burst fill from this hit.
 *   Usage:  Call AttemptDodge() on player reaction input.
 *           Returns true if the Quick Action was available (uses it on success).
 *
 * NOTE ON MIRRORCLAD INTERACTION:
 * The Mirrorclad class-specific effect ("copies attacker buff on perfect parry")
 * is NOT implemented here.  VGuardParrySystem broadcasts OnPerfectParry and the
 * class system (VClassBase / Mirrorclad Blueprint) listens to it.  This keeps
 * class logic out of the generic defensive system.
 *
 * GDD reference:  § 3.1 — Reaction Action Economy
 * Constants:      VGameConstants.h (GuardDamageReduction, ParryTimingWindowSeconds,
 *                 ParryReturnDamagePercent, ParryBurstGrantAmount)
 * Architecture:   ARCHITECTURE.md § 2 — VGuardParrySystem spec
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVGuardParrySystem : public UActorComponent
{
    GENERATED_BODY()

public:

    UVGuardParrySystem();

protected:

    /**
     * Cache references to the owner's VCombatComponent and VBurstSystem.
     * Both must be on the same actor — logs a warning if either is missing.
     */
    virtual void BeginPlay() override;


    // ─────────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────────

    /** Fires when Guard is activated.  VHUD shows the guard stance indicator. */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnGuardActivated OnGuardActivated;

    /**
     * Fires on a successful perfect parry.
     * Payload = ReturnDamage (the unblockable damage sent back to the attacker).
     * Mirrorclad class handler binds here to copy the attacker's active buff.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnPerfectParry OnPerfectParry;

    /** Fires when a Dodge is executed.  VHUD plays dodge animation trigger. */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnDodgeExecuted OnDodgeExecuted;

    /** Fires when the parry timing window opens.  Input system listens. */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnParryWindowOpened OnParryWindowOpened;

    /** Fires when the parry timing window closes without a parry. */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnParryWindowClosed OnParryWindowClosed;


    // ─────────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * True while this character is actively holding a Guard.
     * Set by ActivateGuard(), cleared by DeactivateGuard().
     * ProcessIncomingDamage() checks this to apply the 30% reduction.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    bool bIsGuarding = false;

    /**
     * True while the parry timing window is open.
     * Set by OpenParryWindow(), cleared when the window timer expires
     * or when AttemptParry() is called.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    bool bParryWindowOpen = false;

    /**
     * Timestamp when OpenParryWindow() was called.
     * Used to check whether an AttemptParry() input fell within
     * ParryTimingWindowSeconds (0.3s) of the window opening.
     */
    float ParryWindowOpenTime = 0.0f;


    // ─────────────────────────────────────────────────────────────────────────
    // GUARD FUNCTIONS
    // ─────────────────────────────────────────────────────────────────────────

public:

    /**
     * Activate the Guard stance for the current Reaction Action.
     *
     * Sets bIsGuarding = true and broadcasts OnGuardActivated.
     * Consumes the Reaction Action slot via VCombatComponent::UseReactionAction().
     * Logs a warning (no-op) if the Reaction Action is already spent.
     *
     * Call this when the player confirms a Guard input and the Reaction slot is open.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void ActivateGuard();

    /**
     * Deactivate the Guard stance.
     *
     * Clears bIsGuarding.  Call this after the guarded hit has been resolved
     * so subsequent hits don't benefit from the same Guard.
     * Safe to call if not guarding (no-op).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void DeactivateGuard();

    /**
     * Apply defensive modifiers to an incoming damage value and return the result.
     *
     * Checks defensive state in priority order:
     *   1. bIsGuarding  → return RawDamage × (1 − GuardDamageReduction)   [−30%]
     *   2. No defense   → return RawDamage unchanged
     *
     * Note: Parry and Dodge are resolved by AttemptParry() / AttemptDodge()
     * BEFORE this function is called.  If either succeeded, this function should
     * not be called for that hit (zero damage flows through without processing).
     *
     * @param RawDamage  The unmitigated damage value after the damage calculator.
     * @return           The damage to actually apply to this character's HP.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    float ProcessIncomingDamage(float RawDamage) const;


    // ─────────────────────────────────────────────────────────────────────────
    // PARRY FUNCTIONS
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Open the parry timing window when an enemy attack animation commits.
     *
     * Sets bParryWindowOpen = true and records the current time.
     * Broadcasts OnParryWindowOpened so the input system can display the prompt.
     * Schedules CloseParryWindow() for ParryTimingWindowSeconds (0.3s) later
     * via a timer — if AttemptParry() is not called before then, the window closes.
     *
     * Call this from the enemy's attack animation notify at the "commitment" frame
     * (typically a few frames before impact).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void OpenParryWindow();

    /**
     * Attempt a parry on player reaction input.
     *
     * Consumes the Reaction Action via VCombatComponent::UseReactionAction().
     * Checks that bParryWindowOpen is true (the window is still active).
     * Verifies that GetWorld()->GetTimeSeconds() is within ParryTimingWindowSeconds
     * of ParryWindowOpenTime.
     *
     * On SUCCESS (window open, timing valid):
     *   Clears bParryWindowOpen.
     *   Computes ReturnDamage = RawAttackDamage × ParryReturnDamagePercent (50%).
     *   Grants ParryBurstGrantAmount (20) to the Burst Bar via VBurstSystem.
     *   Broadcasts OnPerfectParry(ReturnDamage) — listeners apply the return hit
     *   to the ATTACKER and handle class effects (e.g. Mirrorclad buff copy).
     *   Returns true.
     *
     * On FAILURE (window closed, bad timing, or Reaction Action already spent):
     *   Falls back to Guard if bIsGuarding.  Otherwise the hit lands unmitigated.
     *   Returns false.
     *
     * @param RawAttackDamage  The incoming damage that would have landed (pre-guard).
     *                         Used to calculate the 50% return damage on success.
     * @return                 True if the parry succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    bool AttemptParry(float RawAttackDamage);


    // ─────────────────────────────────────────────────────────────────────────
    // DODGE FUNCTIONS
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Attempt a Dodge on player reaction input.
     *
     * Dodge costs the QUICK Action (not the Reaction slot — GDD § 3.1).
     * Checks VCombatComponent::CanUseQuickAction() before consuming.
     *
     * On SUCCESS (Quick Action available):
     *   Calls VCombatComponent::UseQuickAction().
     *   Broadcasts OnDodgeExecuted.
     *   Returns true — the caller must apply 0 damage for this hit.
     *
     * On FAILURE (Quick Action spent):
     *   Logs a warning.
     *   Returns false — hit resolves normally (no damage reduction from dodge).
     *
     * @return  True if the dodge succeeded (Quick Action was available and used).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    bool AttemptDodge();


    // ─────────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────────

    /** Returns true if this character is currently in the Guard stance. */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    bool IsGuarding() const;

    /** Returns true if the parry timing window is currently open. */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    bool IsParryWindowOpen() const;


private:

    // ─────────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Called by a timer set in OpenParryWindow() when the window expires.
     * Clears bParryWindowOpen and broadcasts OnParryWindowClosed if the window
     * had not already been closed by a successful AttemptParry().
     */
    void CloseParryWindow();

    /** Cached reference to the owner's VCombatComponent.  Set in BeginPlay(). */
    UPROPERTY()
    TWeakObjectPtr<UVCombatComponent> CombatComponent;

    /** Cached reference to the owner's VBurstSystem.  Set in BeginPlay(). */
    UPROPERTY()
    TWeakObjectPtr<UVBurstSystem> BurstSystem;

    /** Timer handle for the parry window expiry callback. */
    FTimerHandle ParryWindowTimerHandle;
};
