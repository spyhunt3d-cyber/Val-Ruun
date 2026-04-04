#include "Combat/VGuardParrySystem.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VBurstSystem.h"
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTION
// =============================================================================

UVGuardParrySystem::UVGuardParrySystem()
{
    // This component only needs BeginPlay; no per-frame tick required.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// BEGIN PLAY — CACHE SIBLING COMPONENTS
// =============================================================================

void UVGuardParrySystem::BeginPlay()
{
    Super::BeginPlay();

    // Cache the sibling VCombatComponent so Guard and Dodge can consume action slots.
    AActor* Owner = GetOwner();
    if (Owner)
    {
        CombatComponent = Owner->FindComponentByClass<UVCombatComponent>();
        BurstSystem     = Owner->FindComponentByClass<UVBurstSystem>();

        if (!CombatComponent.IsValid())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VGuardParrySystem on [%s]: VCombatComponent not found. "
                     "Guard and Dodge action-slot checks will be skipped."),
                *Owner->GetName());
        }

        if (!BurstSystem.IsValid())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VGuardParrySystem on [%s]: VBurstSystem not found. "
                     "Perfect parry will not grant Burst Bar charge."),
                *Owner->GetName());
        }
    }
}


// =============================================================================
// CLASS CAPABILITY
// =============================================================================

void UVGuardParrySystem::SetCanParry(bool bInCanParry)
{
    // Record the class-granted parry permission.
    // Called once at class assignment time — not per-frame.
    bCanParry = bInCanParry;
}

bool UVGuardParrySystem::CanParry() const
{
    return bCanParry;
}


// =============================================================================
// GUARD
// =============================================================================

void UVGuardParrySystem::ActivateGuard()
{
    // Guard requires the Reaction Action to be available.
    if (CombatComponent.IsValid() && !CombatComponent->CanUseReactionAction())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGuardParrySystem::ActivateGuard — Reaction Action already spent on [%s]."),
            *GetOwner()->GetName());
        return;
    }

    // Consume the Reaction Action and raise the guard flag.
    if (CombatComponent.IsValid())
    {
        CombatComponent->UseReactionAction();
    }

    bIsGuarding = true;
    OnGuardActivated.Broadcast();
}

void UVGuardParrySystem::DeactivateGuard()
{
    // Silently clears guard regardless of whether it was active.
    bIsGuarding = false;
}

float UVGuardParrySystem::ProcessIncomingDamage(float RawDamage) const
{
    if (bIsGuarding)
    {
        // Guard reduces incoming damage by GuardDamageReduction (30%).
        // The remaining 70% is what the character's HP takes.
        // Source: GDD § 3.1 — "Guard: -30% incoming damage"
        return RawDamage * (1.0f - ValdruunConstants::GuardDamageReduction);
    }

    // No active defense — damage passes through unchanged.
    return RawDamage;
}


// =============================================================================
// PARRY — QTE SEQUENCE
// =============================================================================

void UVGuardParrySystem::OpenParryWindow(float RawAttackDamage)
{
    if (!GetWorld())
    {
        return;
    }

    // Only parry-capable classes (Ruinedge, Mirrorclad, Resonance Blade) can
    // execute this reaction.  All other classes fall through to Guard or full
    // damage — the caller must not assume OpenParryWindow() always activates.
    // SetCanParry() is called once at class assignment; this check is free.
    if (!bCanParry)
    {
        UE_LOG(LogTemp, Log,
            TEXT("VGuardParrySystem::OpenParryWindow — [%s] class cannot parry. "
                 "Hit will resolve through ProcessIncomingDamage instead."),
            *GetOwner()->GetName());
        return;
    }

    // Don't open a second window if one is already active.
    // (Shouldn't happen in well-authored combat, but guard against it.)
    if (bParryWindowOpen)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGuardParrySystem::OpenParryWindow — window already open on [%s]. Ignoring."),
            *GetOwner()->GetName());
        return;
    }

    // Store the attacker's damage so we can compute the 50% return hit later.
    // By the time the player completes all 3 steps, this value is the only
    // reference we have to the original attack.
    PendingRawAttackDamage = RawAttackDamage;

    // Build a fresh random sequence and reset the step counter.
    QTESequence    = GenerateQTESequence();
    QTECurrentStep = 0;
    bParryWindowOpen = true;

    // Tell the UI which button to show FIRST.  Subsequent buttons are revealed
    // one at a time via OnQTEStepCompleted after each correct press.
    OnParryWindowOpened.Broadcast(QTESequence[0]);

    // Start the per-step timer.  If the player doesn't press step 0 in time,
    // FailQTESequence() fires automatically.
    GetWorld()->GetTimerManager().SetTimer(
        QTEStepTimerHandle,
        this,
        &UVGuardParrySystem::FailQTESequence,
        ValdruunConstants::QTEParryStepWindowSeconds,
        false /* no loop — each correct press resets this timer */);
}

void UVGuardParrySystem::SubmitQTEInput(EVQTEPromptButton PressedButton)
{
    // Ignore presses when no sequence is active (window already closed or never opened).
    if (!bParryWindowOpen)
    {
        return;
    }

    // Sanity-check the step index — should never be out of range while active.
    if (QTECurrentStep >= QTESequence.Num())
    {
        UE_LOG(LogTemp, Error,
            TEXT("VGuardParrySystem::SubmitQTEInput — QTECurrentStep (%d) out of range on [%s]."),
            QTECurrentStep, *GetOwner()->GetName());
        FailQTESequence();
        return;
    }

    // Check if the player pressed the correct button for this step.
    const EVQTEPromptButton ExpectedButton = QTESequence[QTECurrentStep];

    if (PressedButton != ExpectedButton)
    {
        // Wrong button — broadcast the failure event so UI can show a flash,
        // then clean up the sequence.
        OnQTEStepFailed.Broadcast();
        FailQTESequence();
        return;
    }

    // ── Correct button pressed ────────────────────────────────────────────────

    // Cancel the current step timer — the player beat it.
    GetWorld()->GetTimerManager().ClearTimer(QTEStepTimerHandle);

    // Capture the completed step index before incrementing.
    const int32 JustCompletedStep = QTECurrentStep;
    QTECurrentStep++;

    const bool bIsLastStep = (QTECurrentStep >= ValdruunConstants::QTEParrySequenceLength);

    // Determine the next button to show.  On the last step this is a placeholder
    // (ButtonA) — Blueprint must check bIsLastStep and ignore it when true.
    const EVQTEPromptButton NextButton = bIsLastStep
        ? EVQTEPromptButton::ButtonA
        : QTESequence[QTECurrentStep];

    // Tell the UI: fade out the current icon.
    //   If !bIsLastStep: after fade-out, fade in NextButton.
    //   If bIsLastStep:  after fade-out, wait for OnPerfectParry to play the success flash.
    OnQTEStepCompleted.Broadcast(JustCompletedStep, NextButton, bIsLastStep);

    if (bIsLastStep)
    {
        // All 3 buttons were pressed in order — perfect parry!
        CompleteQTESequence();
    }
    else
    {
        // More steps remain — restart the per-step timer for the next button.
        GetWorld()->GetTimerManager().SetTimer(
            QTEStepTimerHandle,
            this,
            &UVGuardParrySystem::FailQTESequence,
            ValdruunConstants::QTEParryStepWindowSeconds,
            false);
    }
}

TArray<EVQTEPromptButton> UVGuardParrySystem::GetQTESequence() const
{
    // Returns the active sequence, or an empty array if no window is open.
    return bParryWindowOpen ? QTESequence : TArray<EVQTEPromptButton>();
}

int32 UVGuardParrySystem::GetQTECurrentStep() const
{
    // Returns -1 when no sequence is running so Blueprint can distinguish
    // "step 0 pending" from "no sequence active".
    return bParryWindowOpen ? QTECurrentStep : -1;
}


// =============================================================================
// DODGE
// =============================================================================

bool UVGuardParrySystem::AttemptDodge()
{
    // Dodge costs the QUICK Action (not Reaction) — GDD § 3.1.
    if (CombatComponent.IsValid() && !CombatComponent->CanUseQuickAction())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGuardParrySystem::AttemptDodge — Quick Action already spent on [%s]. "
                 "Cannot dodge."),
            *GetOwner()->GetName());
        return false;
    }

    // Consume the Quick Action.
    if (CombatComponent.IsValid())
    {
        CombatComponent->UseQuickAction();
    }

    // A successful dodge avoids 100% of damage for this hit.
    // The caller must set incoming damage = 0 when this returns true.
    OnDodgeExecuted.Broadcast();

    return true;
}


// =============================================================================
// QUERY
// =============================================================================

bool UVGuardParrySystem::IsGuarding() const
{
    return bIsGuarding;
}

bool UVGuardParrySystem::IsParryWindowOpen() const
{
    return bParryWindowOpen;
}


// =============================================================================
// INTERNAL
// =============================================================================

TArray<EVQTEPromptButton> UVGuardParrySystem::GenerateQTESequence() const
{
    // Build a QTEParrySequenceLength (3) sequence of random face buttons.
    // Each slot picks independently from the 4 button values (0–3).
    // Fully random — no deduplication — so the same button can appear twice.
    // This intentionally prevents the player from memorising predictable patterns.
    TArray<EVQTEPromptButton> NewSequence;
    NewSequence.Reserve(ValdruunConstants::QTEParrySequenceLength);

    const int32 ButtonCount = 4; // matches the 4 values in EVQTEPromptButton
    for (int32 i = 0; i < ValdruunConstants::QTEParrySequenceLength; ++i)
    {
        const int32 RandomIndex = FMath::RandRange(0, ButtonCount - 1);
        NewSequence.Add(static_cast<EVQTEPromptButton>(RandomIndex));
    }

    return NewSequence;
}

void UVGuardParrySystem::CompleteQTESequence()
{
    // Clear all QTE state first so no stale data persists if broadcasts trigger
    // other code that inspects this component.
    bParryWindowOpen       = false;
    QTECurrentStep         = 0;
    QTESequence.Empty();

    // Perfect parry consumes the Reaction Action.
    if (CombatComponent.IsValid() && !CombatComponent->CanUseReactionAction())
    {
        // Edge case: the Reaction Action was somehow already spent (e.g. the player
        // also activated a Guard mid-sequence).  Log and skip — the parry visual
        // already fired so we still reward the player with return damage and burst.
        UE_LOG(LogTemp, Warning,
            TEXT("VGuardParrySystem::CompleteQTESequence — Reaction Action already spent on [%s]. "
                 "Granting parry rewards anyway (player completed the QTE)."),
            *GetOwner()->GetName());
    }
    else if (CombatComponent.IsValid())
    {
        CombatComponent->UseReactionAction();
    }

    // Compute the reflected damage (50% of the attacker's raw damage).
    // This unblockable hit is applied to the attacker — the caller who receives
    // OnPerfectParry is responsible for routing it to the right character.
    // Source: GDD § 3.1 — "Perfect parry: return 50% damage to attacker"
    const float ReturnDamage = PendingRawAttackDamage * ValdruunConstants::ParryReturnDamagePercent;
    PendingRawAttackDamage   = 0.0f;

    // Grant the Burst Bar fill for a perfect parry.
    // Source: VGameConstants::ParryBurstGrantAmount (= 20.0)
    if (BurstSystem.IsValid())
    {
        BurstSystem->AddBurstCharge(ValdruunConstants::ParryBurstGrantAmount);
    }

    // Broadcast to all listeners.
    // Mirrorclad class handler copies the attacker's buff here.
    // VHUD plays the "PARRY!" flash here.
    OnPerfectParry.Broadcast(ReturnDamage);
}

void UVGuardParrySystem::FailQTESequence()
{
    // This is called by both:
    //   - the step timer expiring (player too slow)
    //   - SubmitQTEInput() receiving a wrong button
    // Both cases share the same cleanup logic.

    if (!bParryWindowOpen)
    {
        // Already cleaned up (can happen if timer fires right as a button press
        // is being processed — safe to ignore).
        return;
    }

    // Clear the timer so it doesn't double-fire after a wrong-button failure.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(QTEStepTimerHandle);
    }

    // Clear all QTE state.
    bParryWindowOpen       = false;
    QTECurrentStep         = 0;
    QTESequence.Empty();
    PendingRawAttackDamage = 0.0f;

    // Notify the UI that the parry window is closed.
    // The hit will now resolve through ProcessIncomingDamage() —
    // Guard will mitigate it if bIsGuarding is true, otherwise full damage lands.
    OnParryWindowClosed.Broadcast();
}
