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
// PARRY
// =============================================================================

void UVGuardParrySystem::OpenParryWindow()
{
    if (!GetWorld())
    {
        return;
    }

    // Record the moment the window opened for timing validation in AttemptParry.
    bParryWindowOpen    = true;
    ParryWindowOpenTime = GetWorld()->GetTimeSeconds();

    OnParryWindowOpened.Broadcast();

    // Schedule the automatic window close.  If AttemptParry() succeeds first
    // it will cancel this timer via CloseParryWindow().
    GetWorld()->GetTimerManager().SetTimer(
        ParryWindowTimerHandle,
        this,
        &UVGuardParrySystem::CloseParryWindow,
        ValdruunConstants::ParryTimingWindowSeconds,
        false /* no loop */);
}

bool UVGuardParrySystem::AttemptParry(float RawAttackDamage)
{
    // Parry uses the same Reaction Action slot as Guard.
    if (CombatComponent.IsValid() && !CombatComponent->CanUseReactionAction())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGuardParrySystem::AttemptParry — Reaction Action already spent on [%s]."),
            *GetOwner()->GetName());
        return false;
    }

    // Verify the timing window is still open.
    if (!bParryWindowOpen)
    {
        return false;
    }

    // Verify the input arrived within ParryTimingWindowSeconds (0.3s) of the window open.
    if (GetWorld())
    {
        const float TimeSinceOpen = GetWorld()->GetTimeSeconds() - ParryWindowOpenTime;
        if (TimeSinceOpen > ValdruunConstants::ParryTimingWindowSeconds)
        {
            // Input came too late — the window visually appeared to be open but timing
            // already exceeded the acceptable window.  Close and reject.
            CloseParryWindow();
            return false;
        }
    }

    // ── Successful parry ─────────────────────────────────────────────────────

    // Cancel the automatic close timer — we're closing it manually right now.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(ParryWindowTimerHandle);
    }

    bParryWindowOpen = false;

    // Consume the Reaction Action.
    if (CombatComponent.IsValid())
    {
        CombatComponent->UseReactionAction();
    }

    // Compute the reflected damage (50% of raw incoming damage).
    // This hits the attacker as unblockable damage — the caller is responsible
    // for applying it to the attacker character.
    // Source: GDD § 3.1 — "Perfect parry: return 50% damage to attacker"
    const float ReturnDamage = RawAttackDamage * ValdruunConstants::ParryReturnDamagePercent;

    // Grant the Burst Bar fill for a perfect parry.
    // Source: VGameConstants::ParryBurstGrantAmount (= 20.0)
    if (BurstSystem.IsValid())
    {
        BurstSystem->AddBurstCharge(ValdruunConstants::ParryBurstGrantAmount);
    }

    // Broadcast to all listeners — Mirrorclad class handler copies the attacker's buff here.
    OnPerfectParry.Broadcast(ReturnDamage);

    return true;
}

void UVGuardParrySystem::CloseParryWindow()
{
    if (bParryWindowOpen)
    {
        bParryWindowOpen = false;
        OnParryWindowClosed.Broadcast();
    }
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
