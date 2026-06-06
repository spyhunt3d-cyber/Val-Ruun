// VCombatSpeedWidget.cpp
//
// Combat speed toggle widget — displays current combat speed and lets the
// player cycle through 1×, 2×, and 3× with a single button press.
//
// This file handles all C++ logic:
//   • Caching VGameSpeedManager in NativeConstruct
//   • Cycling the speed through CombatSpeedSteps[]
//   • Detecting lock-state transitions and firing the correct BIE
//   • Broadcasting OnCombatSpeedChanged for any Blueprint bindings
//
// Blueprint owns the visual side entirely (label text, button animation, lock icon).
// Blueprint calls CycleSpeed() and overrides the three BIEs.
//
// Phase 106 — Combat Speed Toggle

#include "UI/VCombatSpeedWidget.h"
#include "Core/VGameSpeedManager.h"   // UVGameSpeedManager, EVGameSpeedContext
#include "VGameConstants.h"            // ValdruunConstants::CombatSpeedSteps, CombatSpeedStepCount
#include "VTypes.h"                    // EVGameSpeedContext
#include "Engine/World.h"
#include "Engine/GameInstance.h"


// ─────────────────────────────────────────────────────────────────────────────
// WIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatSpeedWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VGameSpeedManager from the GameInstance.
    // VGameSpeedManager is a UGameInstanceSubsystem — it is always valid
    // while the game instance is alive, which covers the full combat session.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    if (GI)
    {
        CachedSpeedManager = GI->GetSubsystem<UVGameSpeedManager>();
    }

    if (!CachedSpeedManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCombatSpeedWidget: VGameSpeedManager not found — speed toggle will be inert."));
        return;
    }

    // Bind to OnGameSpeedChanged so this widget reacts automatically to:
    //   • Player cycling speed via another UI (e.g. settings menu during pause)
    //   • Speed lock start (boss phase transition, Burst Phase, etc.)
    //   • Speed lock end (returning to the player's chosen speed)
    CachedSpeedManager->OnGameSpeedChanged.AddDynamic(
        this, &UVCombatSpeedWidget::HandleGameSpeedChanged);

    // Snapshot the current lock state so HandleGameSpeedChanged can detect
    // transitions correctly from the first frame.
    bWasLockedLastFrame = CachedSpeedManager->IsSpeedLocked();

    // Fire the initial OnSpeedChanged so Blueprint's label is correct immediately
    // on construct (before the first player interaction).
    const float CurrentSpeed = CachedSpeedManager->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
    OnSpeedChanged(CurrentSpeed);
    OnCombatSpeedChanged.Broadcast(CurrentSpeed);
}


void UVCombatSpeedWidget::NativeDestruct()
{
    // Unbind the delegate before destruction to prevent a stale-pointer callback
    // if VGameSpeedManager outlives this widget (it always will as a subsystem).
    if (CachedSpeedManager)
    {
        CachedSpeedManager->OnGameSpeedChanged.RemoveDynamic(
            this, &UVCombatSpeedWidget::HandleGameSpeedChanged);
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

float UVCombatSpeedWidget::GetCurrentSpeedMultiplier() const
{
    if (!CachedSpeedManager)
    {
        // No manager — return normal speed as a safe default.
        return 1.0f;
    }

    // GetEffectiveMultiplier already handles locked moments: returns 1.0 when
    // any lock is active, regardless of what the raw setting is.
    return CachedSpeedManager->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
}


FText UVCombatSpeedWidget::GetSpeedDisplayText() const
{
    // Format the multiplier as a readable label ("1×", "2×", "3×").
    // Uses the effective multiplier, so it shows "1×" during locked moments.
    const float Speed = GetCurrentSpeedMultiplier();

    // Compare with a small epsilon to handle floating-point imprecision.
    if (Speed >= 2.9f)
    {
        return FText::FromString(TEXT("3×"));
    }
    else if (Speed >= 1.9f)
    {
        return FText::FromString(TEXT("2×"));
    }
    else
    {
        return FText::FromString(TEXT("1×"));
    }
}


bool UVCombatSpeedWidget::IsSpeedLocked() const
{
    if (!CachedSpeedManager)
    {
        return false;
    }
    return CachedSpeedManager->IsSpeedLocked();
}


// ─────────────────────────────────────────────────────────────────────────────
// ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatSpeedWidget::CycleSpeed()
{
    if (!CachedSpeedManager)
    {
        return;
    }

    // Read the raw (not effective) multiplier so a cycle during a locked moment
    // queues up the next speed correctly — the change will be felt when the lock ends.
    const float CurrentRaw = CachedSpeedManager->GetRawMultiplier(EVGameSpeedContext::Combat);

    // Find the current speed in CombatSpeedSteps[] and advance to the next one.
    // If the current value doesn't exactly match any step (shouldn't happen in
    // normal flow), we snap to the first step (1×) as a safe fallback.
    int32 CurrentIndex = 0;
    for (int32 i = 0; i < ValdruunConstants::CombatSpeedStepCount; ++i)
    {
        // Use a small epsilon comparison for float safety.
        if (FMath::IsNearlyEqual(CurrentRaw, ValdruunConstants::CombatSpeedSteps[i], 0.01f))
        {
            CurrentIndex = i;
            break;
        }
    }

    // Advance to the next step, wrapping back to 0 (1×) after the last step (3×).
    const int32 NextIndex = (CurrentIndex + 1) % ValdruunConstants::CombatSpeedStepCount;
    const float NextSpeed = ValdruunConstants::CombatSpeedSteps[NextIndex];

    // SetSpeedMultiplier validates the value against the allowed set for the context.
    // If the new value differs from the current, it broadcasts OnGameSpeedChanged
    // which will call our HandleGameSpeedChanged — no need to update UI here directly.
    CachedSpeedManager->SetSpeedMultiplier(EVGameSpeedContext::Combat, NextSpeed);

    UE_LOG(LogTemp, Log,
        TEXT("VCombatSpeedWidget: Combat speed cycled %.1f× → %.1f×."),
        CurrentRaw, NextSpeed);
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLER
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatSpeedWidget::HandleGameSpeedChanged(EVGameSpeedContext Context, float NewEffectiveMultiplier)
{
    // We receive speed changes for ALL contexts — only act on Combat changes.
    // However, a lock change also fires for all four contexts simultaneously,
    // so we must also check for lock-state changes on any context (we use Combat).
    if (Context != EVGameSpeedContext::Combat)
    {
        return;
    }

    // Detect lock-state transitions by comparing to the last known lock state.
    // Fire OnSpeedLocked / OnSpeedUnlocked as appropriate before OnSpeedChanged
    // so Blueprint can adjust the button appearance before the label refreshes.
    const bool bIsLockedNow = CachedSpeedManager->IsSpeedLocked();

    if (bIsLockedNow && !bWasLockedLastFrame)
    {
        // A locked moment just started — grey out the button.
        OnSpeedLocked();
    }
    else if (!bIsLockedNow && bWasLockedLastFrame)
    {
        // A locked moment just ended — restore the button.
        OnSpeedUnlocked();
    }

    bWasLockedLastFrame = bIsLockedNow;

    // Always fire OnSpeedChanged and broadcast the delegate so label and any
    // external Blueprint bindings (e.g. speed bar fill) stay current.
    OnSpeedChanged(NewEffectiveMultiplier);
    OnCombatSpeedChanged.Broadcast(NewEffectiveMultiplier);
}
