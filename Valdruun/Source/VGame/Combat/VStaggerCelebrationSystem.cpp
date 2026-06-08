// VStaggerCelebrationSystem.cpp
//
// Phase 109 — Stagger Celebration System
//
// See VStaggerCelebrationSystem.h for full design notes.

#include "Combat/VStaggerCelebrationSystem.h"
#include "Core/VGameSpeedManager.h"         // NotifyLockedMomentStarted / Ended
#include "VGameConstants.h"                 // StaggerCelebrationDurationSeconds

// ─────────────────────────────────────────────────────────────────────────────
// SUBSYSTEM LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVStaggerCelebrationSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache VGameSpeedManager so TriggerCelebration() doesn't look it up per call.
    // VGameSpeedManager is a UGameInstanceSubsystem — it always outlives us.
    CachedSpeedManager = GetGameInstance()->GetSubsystem<UVGameSpeedManager>();

    if (!CachedSpeedManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VStaggerCelebrationSystem] VGameSpeedManager not found — "
                 "stagger time-dilation will be skipped."));
    }

    UE_LOG(LogTemp, Log, TEXT("[VStaggerCelebrationSystem] Initialized."));
}


void UVStaggerCelebrationSystem::Deinitialize()
{
    // Always release the locked moment if the game shuts down mid-celebration
    // so VGameSpeedManager doesn't stay permanently locked.
    ForceEndCelebration();

    Super::Deinitialize();
}


// ─────────────────────────────────────────────────────────────────────────────
// TRIGGER
// ─────────────────────────────────────────────────────────────────────────────

void UVStaggerCelebrationSystem::TriggerCelebration(const FVStaggerCelebrationParams& Params)
{
    // Validate that we actually have a target to celebrate over.
    if (!Params.Target)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VStaggerCelebrationSystem] TriggerCelebration called with null Target — skipped."));
        return;
    }

    if (!GetWorld())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VStaggerCelebrationSystem] TriggerCelebration called with no World — skipped."));
        return;
    }

    // ── Reentrancy guard ─────────────────────────────────────────────────────
    // A second stagger (e.g. two enemies broken in a chain reaction) while a
    // celebration is active simply extends the existing timer window.
    // We do NOT call NotifyLockedMomentStarted again — that would cause a double
    // lock that requires an extra NotifyLockedMomentEnded to release.
    if (bCelebrationActive)
    {
        // Clear the existing timer and re-arm it for a fresh duration.
        GetWorld()->GetTimerManager().ClearTimer(CelebrationTimerHandle);

        // Update the stored target to the most recent staggered enemy.
        ActiveCelebrationTarget = Params.Target;

        // Re-arm for another full window.
        GetWorld()->GetTimerManager().SetTimer(
            CelebrationTimerHandle,
            this,
            &UVStaggerCelebrationSystem::OnCelebrationTimerFired,
            ValdruunConstants::StaggerCelebrationDurationSeconds,
            false   // one-shot (not looping)
        );

        // Broadcast the new event so Blueprint can layer another VFX burst.
        OnStaggerCelebrationStarted.Broadcast(
            Params.Target,
            Params.TotalShieldCount,
            Params.LastBreakElement
        );

        UE_LOG(LogTemp, Log,
            TEXT("[VStaggerCelebrationSystem] Extended celebration for second stagger on '%s'."),
            *GetNameSafe(Params.Target));

        return;
    }

    // ── First trigger — start the locked moment ───────────────────────────────
    bCelebrationActive = true;
    ActiveCelebrationTarget = Params.Target;

    // Locking to 1× speed ensures the celebration plays at full speed even when
    // the player has set 2× or 3× combat speed. The VGameSpeedManager's locked-
    // moment system is re-entrant, so this nests safely with any existing locks
    // (e.g. a Burst Phase that happens to coincide with a stagger).
    if (CachedSpeedManager)
    {
        CachedSpeedManager->NotifyLockedMomentStarted(TEXT("StaggerCelebration"));
    }

    // Notify Blueprint VHUD to spawn particles, apply radial blur, play screen shake.
    OnStaggerCelebrationStarted.Broadcast(
        Params.Target,
        Params.TotalShieldCount,
        Params.LastBreakElement
    );

    // Set the one-shot timer that ends the celebration window.
    // Blueprint VFX timelines should complete within this window.
    GetWorld()->GetTimerManager().SetTimer(
        CelebrationTimerHandle,
        this,
        &UVStaggerCelebrationSystem::OnCelebrationTimerFired,
        ValdruunConstants::StaggerCelebrationDurationSeconds,
        false   // one-shot (not looping)
    );

    UE_LOG(LogTemp, Log,
        TEXT("[VStaggerCelebrationSystem] Stagger celebration started for '%s' "
             "(%.1fs window, %d shields, element %s)."),
        *GetNameSafe(Params.Target),
        ValdruunConstants::StaggerCelebrationDurationSeconds,
        Params.TotalShieldCount,
        *UEnum::GetValueAsString(Params.LastBreakElement));
}


void UVStaggerCelebrationSystem::ForceEndCelebration()
{
    // No-op if nothing is active — safe to call unconditionally from ClearCombatState.
    if (!bCelebrationActive)
    {
        return;
    }

    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(CelebrationTimerHandle);
    }

    // Release the locked moment so combat speed resumes.
    if (CachedSpeedManager)
    {
        CachedSpeedManager->NotifyLockedMomentEnded(TEXT("StaggerCelebration"));
    }

    // Broadcast so Blueprint can immediately clean up any lingering celebration UI.
    AVBaseCharacter* Target = ActiveCelebrationTarget.Get();
    if (Target)
    {
        OnStaggerCelebrationEnded.Broadcast(Target);
    }

    // Reset state.
    bCelebrationActive = false;
    ActiveCelebrationTarget.Reset();

    UE_LOG(LogTemp, Log,
        TEXT("[VStaggerCelebrationSystem] Celebration force-ended."));
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVStaggerCelebrationSystem::OnCelebrationTimerFired()
{
    // This should always be active when the timer fires, but guard anyway.
    if (!bCelebrationActive)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VStaggerCelebrationSystem] CelebrationTimer fired but bCelebrationActive was false — state mismatch."));
        return;
    }

    // Release the locked moment — combat speed resumes.
    if (CachedSpeedManager)
    {
        CachedSpeedManager->NotifyLockedMomentEnded(TEXT("StaggerCelebration"));
    }

    // Notify Blueprint VHUD that the celebration window is over.
    AVBaseCharacter* Target = ActiveCelebrationTarget.Get();
    if (Target)
    {
        OnStaggerCelebrationEnded.Broadcast(Target);
    }

    // Reset state — ready for the next stagger.
    bCelebrationActive = false;
    ActiveCelebrationTarget.Reset();

    UE_LOG(LogTemp, Log,
        TEXT("[VStaggerCelebrationSystem] Celebration window ended normally."));
}
