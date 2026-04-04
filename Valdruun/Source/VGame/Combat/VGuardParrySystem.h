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
 * Fires when a perfect Parry is executed (all QTE steps completed successfully).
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
 * Carries only the FIRST button the player must press — one prompt at a time.
 * After each correct press, OnQTEStepCompleted delivers the next button to show.
 * UI fades in this first icon; subsequent icons appear via OnQTEStepCompleted.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnParryWindowOpened, EVQTEPromptButton, FirstButton);

/**
 * Fires when the parry timing window closes without a successful completion.
 * VHUD dims the parry prompt to indicate the window has passed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnParryWindowClosed);

/**
 * Fires each time the player presses the CORRECT next button in the QTE sequence.
 *
 * Payloads:
 *   CompletedStepIndex — 0-based index of the step just completed (0, 1, or 2).
 *                        UI uses this to animate the current icon out (fade out).
 *   NextButton         — The next button the player must press.
 *                        Only meaningful when bIsLastStep is false.
 *                        When bIsLastStep is true this is ButtonA as a placeholder — ignore it.
 *   bIsLastStep        — True when CompletedStepIndex was the final step (index 2).
 *                        When true: do NOT fade in a next button — wait for OnPerfectParry
 *                        to play the success flash instead.
 *
 * Blueprint pattern:
 *   OnQTEStepCompleted → fade out current icon
 *   if !bIsLastStep    → after fade-out, fade in NextButton icon
 *   if bIsLastStep     → after fade-out, OnPerfectParry will fire — play success anim there
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnQTEStepCompleted,
    int32,             CompletedStepIndex,
    EVQTEPromptButton, NextButton,
    bool,              bIsLastStep);

/**
 * Fires when the player presses the WRONG button during the QTE sequence.
 * Fires before the sequence is cleaned up so UI can animate a failure state.
 * VHUD shows a brief "MISS!" flash on the parry prompt.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnQTEStepFailed);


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
 * PARRY — QTE SEQUENCE
 *   Cost:   1 Reaction Action (same slot as Guard)
 *   Input:  3-button Quick Time Event sequence displayed on screen.
 *           Each button must be pressed within QTEParryStepWindowSeconds (0.5s).
 *   Effect: Negates ALL incoming damage for this hit.
 *           Returns 50% of the raw damage to the attacker as unblockable damage.
 *           Grants ParryBurstGrantAmount (20) Burst Bar fill.
 *           Triggers class-specific perfect-parry effects via OnPerfectParry.
 *   Usage:  Enemy calls OpenParryWindow(RawAttackDamage) when its attack commits.
 *           Input system calls SubmitQTEInput(Button) for each player button press.
 *           All 3 correct buttons within time = perfect parry.
 *           Wrong button or step timeout = sequence fails (falls to Guard or full hit).
 *
 * DODGE
 *   Cost:   1 QUICK Action (NOT the Reaction Action slot — GDD § 3.1)
 *   Effect: Avoid 100% of damage for this hit — no damage taken at all.
 *           No burst fill from this hit.
 *   Usage:  Call AttemptDodge() on player reaction input.
 *           Returns true if the Quick Action was available (uses it on success).
 *
 * QTE PARRY FLOW (one prompt at a time):
 * ──────────────────────────────────────────────────────────────────────────
 *  Enemy attack commits  →  OpenParryWindow(damage) called
 *    Sequence generated  →  OnParryWindowOpened(FirstButton) broadcast
 *                            UI fades in button 0 icon only
 *    Per-step timer set (0.5s)
 *
 *  Player presses correct button (step 0)
 *    →  OnQTEStepCompleted(0, NextButton, bIsLastStep=false)
 *       UI fades out current icon, then fades in NextButton
 *    Per-step timer reset (0.5s)
 *
 *  Player presses correct button (step 1)
 *    →  OnQTEStepCompleted(1, NextButton, bIsLastStep=false)
 *       UI fades out current icon, then fades in NextButton
 *    Per-step timer reset
 *
 *  Player presses correct button (step 2 — last)
 *    →  OnQTEStepCompleted(2, placeholder, bIsLastStep=true)
 *       UI fades out last icon — no next icon to show
 *    →  OnPerfectParry(ReturnDamage) — UI plays success flash
 *
 *  If any step: wrong button  →  OnQTEStepFailed → OnParryWindowClosed broadcast
 *  If any step: timer expires →  OnParryWindowClosed broadcast
 *
 * NOTE ON MIRRORCLAD INTERACTION:
 * The Mirrorclad class-specific effect ("copies attacker buff on perfect parry")
 * is NOT implemented here.  VGuardParrySystem broadcasts OnPerfectParry and the
 * class system (VClassBase / Mirrorclad Blueprint) listens to it.  This keeps
 * class logic out of the generic defensive system.
 *
 * GDD reference:  § 3.1 — Reaction Action Economy
 * Constants:      VGameConstants.h (GuardDamageReduction, QTEParrySequenceLength,
 *                 QTEParryStepWindowSeconds, ParryReturnDamagePercent, ParryBurstGrantAmount)
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVGuardParrySystem : public UActorComponent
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
     * Fires on a successful perfect parry (all 3 QTE steps completed).
     * Payload = ReturnDamage (the unblockable damage sent back to the attacker).
     * Mirrorclad class handler binds here to copy the attacker's active buff.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnPerfectParry OnPerfectParry;

    /** Fires when a Dodge is executed.  VHUD plays dodge animation trigger. */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnDodgeExecuted OnDodgeExecuted;

    /**
     * Fires when the QTE parry window opens.
     * Payload = the FIRST button only (one prompt at a time).
     * Subsequent buttons are delivered via OnQTEStepCompleted after each correct press.
     * UI should fade in only this first icon — do NOT show steps 1 and 2 yet.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnParryWindowOpened OnParryWindowOpened;

    /** Fires when the parry window closes without success (timeout or wrong button). */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnParryWindowClosed OnParryWindowClosed;

    /**
     * Fires after each correct button press in the QTE sequence.
     * Payload = 0-based index of the step just completed (0, 1, or 2).
     * UI uses this to animate a step icon as "done" and highlight the next one.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnQTEStepCompleted OnQTEStepCompleted;

    /**
     * Fires when the player presses the wrong button during the QTE sequence.
     * Fires before the sequence state is cleared — lets UI animate a failure flash.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Guard Parry")
    FOnQTEStepFailed OnQTEStepFailed;


    // ─────────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Whether the owning character's class permits the Parry (QTE) reaction.
     *
     * Parry-capable classes: Ruinedge, Mirrorclad, Resonance Blade.
     * Defaults false — must be set to true via SetCanParry() when the character's
     * class is assigned during character creation or companion recruitment.
     *
     * When false, OpenParryWindow() is a no-op and the hit resolves through
     * ProcessIncomingDamage() instead (Guard mitigates if active, full damage
     * otherwise).  Dodge (AttemptDodge) is unaffected — it is always available
     * regardless of class.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    bool bCanParry = false;

    /**
     * True while this character is actively holding a Guard.
     * Set by ActivateGuard(), cleared by DeactivateGuard().
     * ProcessIncomingDamage() checks this to apply the 30% reduction.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    bool bIsGuarding = false;

    /**
     * True while the QTE parry sequence is active (player has not yet completed
     * or failed the 3-step sequence).
     * Set by OpenParryWindow(), cleared by CompleteQTESequence() or FailQTESequence().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    bool bParryWindowOpen = false;

    /**
     * The randomly generated 3-button sequence for the current QTE parry.
     * Populated in OpenParryWindow() via GenerateQTESequence().
     * Cleared when the sequence succeeds or fails.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    TArray<EVQTEPromptButton> QTESequence;

    /**
     * The index of the next button the player must press (0 = first, 2 = last).
     * Incremented by SubmitQTEInput() on each correct press.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Guard Parry")
    int32 QTECurrentStep = 0;

    /**
     * The raw attack damage stored when OpenParryWindow() is called.
     * Needed at sequence-completion time to compute the 50% return damage.
     * The caller's damage value is long out of scope by the time all 3 buttons
     * are pressed, so it must be cached here.
     */
    float PendingRawAttackDamage = 0.0f;


    // ─────────────────────────────────────────────────────────────────────────
    // CLASS CAPABILITY
    // ─────────────────────────────────────────────────────────────────────────

public:

    /**
     * Set whether the owning character's class permits the Parry (QTE) reaction.
     *
     * Call this once when a character's class is assigned — from
     * AVProtagonist::CompleteCharacterCreation() or AVCompanion::InitFromData().
     * Pass in UVClassBase::bCanParry from the chosen class DataAsset.
     *
     * TRUE  → Ruinedge, Mirrorclad, Resonance Blade
     * FALSE → all other classes (Guard and Dodge still work normally)
     *
     * @param bInCanParry  True if the class permits Parry.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void SetCanParry(bool bInCanParry);

    /**
     * Returns true if the owning character's class permits Parry.
     * Blueprint reads this to decide whether to wire up QTE input or
     * show only the Guard/Dodge icons in the reaction UI.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    bool CanParry() const;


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
     * Note: Parry and Dodge are resolved by SubmitQTEInput() / AttemptDodge()
     * BEFORE this function is called.  If either succeeded, this function should
     * not be called for that hit (zero damage flows through without processing).
     *
     * @param RawDamage  The unmitigated damage value after the damage calculator.
     * @return           The damage to actually apply to this character's HP.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    float ProcessIncomingDamage(float RawDamage) const;


    // ─────────────────────────────────────────────────────────────────────────
    // PARRY FUNCTIONS — QTE SEQUENCE
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Open the QTE parry window when an enemy attack animation commits.
     *
     * Generates a random 3-button sequence (QTESequence) and stores RawAttackDamage
     * so the return-hit amount can be calculated when the sequence completes.
     * Sets bParryWindowOpen = true and resets QTECurrentStep to 0.
     * Broadcasts OnParryWindowOpened(Sequence) — the UI shows all 3 prompt icons.
     * Starts the per-step timer (QTEParryStepWindowSeconds = 0.5s) for step 0.
     *
     * The sequence fails automatically if:
     *   - The per-step timer expires before a correct button is pressed.
     *   - SubmitQTEInput() receives a wrong button.
     *
     * @param RawAttackDamage  The incoming damage that would have landed (pre-guard).
     *                         Stored for use in CompleteQTESequence() to compute
     *                         the 50% return hit on the attacker.
     *
     * Call this from the enemy's attack animation notify at the "commitment" frame
     * (typically a few frames before impact).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void OpenParryWindow(float RawAttackDamage);

    /**
     * Submit one button press from the player during an active QTE parry sequence.
     *
     * Called by the input system (VPlayerController or Blueprint) whenever the
     * player presses one of the four face buttons while bParryWindowOpen is true.
     *
     * If PressedButton matches QTESequence[QTECurrentStep]:
     *   Increments QTECurrentStep.
     *   Broadcasts OnQTEStepCompleted(CompletedIndex).
     *   If this was the last step (QTECurrentStep == QTEParrySequenceLength):
     *     Calls CompleteQTESequence() → perfect parry fires.
     *   Else:
     *     Resets the per-step timer for the next step.
     *
     * If PressedButton does NOT match (wrong button):
     *   Broadcasts OnQTEStepFailed.
     *   Calls FailQTESequence() — clears state, broadcasts OnParryWindowClosed.
     *
     * Safe no-op if bParryWindowOpen is false (player pressed button too late).
     *
     * @param PressedButton  The EVQTEPromptButton the player just pressed.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Guard Parry")
    void SubmitQTEInput(EVQTEPromptButton PressedButton);

    /**
     * Read-only access to the current QTE sequence for this parry window.
     * Returns an empty array if no parry window is open.
     * Blueprint can call this to manually rebuild the UI if needed (e.g. after
     * a panel is opened mid-sequence), though OnParryWindowOpened is the primary path.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    TArray<EVQTEPromptButton> GetQTESequence() const;

    /**
     * Returns the index of the next button step the player must press (0–2).
     * Returns -1 if no QTE sequence is active.
     * UI uses this to know which step icon to highlight.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    int32 GetQTECurrentStep() const;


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

    /** Returns true if a QTE parry sequence is currently active. */
    UFUNCTION(BlueprintPure, Category = "Combat|Guard Parry")
    bool IsParryWindowOpen() const;


private:

    // ─────────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Generate a random 3-button QTE sequence from the 4 possible EVQTEPromptButton values.
     * No two consecutive buttons in the sequence are guaranteed to be different — the
     * sequence is purely random, which prevents the player from memorising patterns.
     * Called inside OpenParryWindow().
     *
     * @return  A TArray of QTEParrySequenceLength (3) EVQTEPromptButton values.
     */
    TArray<EVQTEPromptButton> GenerateQTESequence() const;

    /**
     * Called when the player successfully presses all three buttons in order.
     * Consumes the Reaction Action, computes return damage (50% of stored damage),
     * fills the Burst Bar (ParryBurstGrantAmount = 20), and broadcasts OnPerfectParry.
     * Clears all QTE state.
     */
    void CompleteQTESequence();

    /**
     * Called when the player presses a wrong button OR the per-step timer fires.
     * Clears all QTE state (bParryWindowOpen, QTESequence, QTECurrentStep).
     * Broadcasts OnParryWindowClosed.
     * The hit lands normally — ProcessIncomingDamage() will apply guard if active.
     */
    void FailQTESequence();

    /** Cached reference to the owner's VCombatComponent.  Set in BeginPlay(). */
    UPROPERTY()
    TWeakObjectPtr<UVCombatComponent> CombatComponent;

    /** Cached reference to the owner's VBurstSystem.  Set in BeginPlay(). */
    UPROPERTY()
    TWeakObjectPtr<UVBurstSystem> BurstSystem;

    /** Timer handle for the per-step QTE expiry callback. */
    FTimerHandle QTEStepTimerHandle;
};
