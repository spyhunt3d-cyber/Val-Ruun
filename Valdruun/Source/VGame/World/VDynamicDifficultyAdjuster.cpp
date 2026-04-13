#include "World/VDynamicDifficultyAdjuster.h"
#include "World/VDifficultySubsystem.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVDynamicDifficultyAdjuster::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // No delegate bindings needed — Blueprint notifies us via direct calls.
    // All state starts at neutral (no wipes, no multiplier adjustments).
}

// ─────────────────────────────────────────────────────────────────────────────
// Combat event notifications
// ─────────────────────────────────────────────────────────────────────────────

void UVDynamicDifficultyAdjuster::NotifyPartyWipe()
{
    // DDA only activates on WovenPath. Any other difficulty is a silent no-op.
    if (!IsWovenPathDifficulty())
    {
        return;
    }

    ConsecutiveWipeCount++;

    // Recalculate the multipliers based on the new wipe count.
    RecalculateMultipliers();

    // Internal developer log only — never shown to the player.
    UE_LOG(LogTemp, Verbose, TEXT("VDynamicDifficultyAdjuster: Wipe count %d — ATK x%.2f, HP x%.2f."),
        ConsecutiveWipeCount, CurrentEnemyATKMultiplier, CurrentPartyHPMultiplier);
}

void UVDynamicDifficultyAdjuster::NotifyCombatVictory()
{
    if (!bDDAActive && ConsecutiveWipeCount == 0)
    {
        // Nothing to reset — common fast path when DDA was never triggered.
        return;
    }

    // Reset all state so the next encounter starts fresh.
    ConsecutiveWipeCount        = 0;
    CurrentEnemyATKMultiplier   = 1.0f;
    CurrentPartyHPMultiplier    = 1.0f;
    bDDAActive                  = false;

    UE_LOG(LogTemp, Verbose, TEXT("VDynamicDifficultyAdjuster: Victory — DDA state cleared."));
}

void UVDynamicDifficultyAdjuster::NotifyCombatStarted()
{
    // Explicitly resets the wipe counter when a new encounter begins.
    // If Blueprint does not call this, the counter persists — valid for
    // "return to checkpoint and retry immediately" flows.
    ConsecutiveWipeCount        = 0;
    CurrentEnemyATKMultiplier   = 1.0f;
    CurrentPartyHPMultiplier    = 1.0f;
    bDDAActive                  = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// Multiplier queries
// ─────────────────────────────────────────────────────────────────────────────

float UVDynamicDifficultyAdjuster::GetCurrentEnemyATKMultiplier() const
{
    // If DDA is inactive or difficulty is not WovenPath, damage is unmodified.
    if (!bDDAActive || !IsWovenPathDifficulty())
    {
        return 1.0f;
    }

    return CurrentEnemyATKMultiplier;
}

float UVDynamicDifficultyAdjuster::GetCurrentPartyHPMultiplier() const
{
    if (!bDDAActive || !IsWovenPathDifficulty())
    {
        return 1.0f;
    }

    return CurrentPartyHPMultiplier;
}

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

void UVDynamicDifficultyAdjuster::RecalculateMultipliers()
{
    // DDA activates on the first wipe that meets the threshold.
    // Each tier reduces enemy ATK by one step and increases party HP by one step.
    // Both are clamped to their configured bounds so the encounter stays non-trivial.

    if (ConsecutiveWipeCount < ValdruunConstants::DDAWipeThreshold)
    {
        // Below the activation threshold — no adjustment yet.
        bDDAActive                = false;
        CurrentEnemyATKMultiplier = 1.0f;
        CurrentPartyHPMultiplier  = 1.0f;
        return;
    }

    bDDAActive = true;

    // Tiers above the threshold (0-indexed after the first activating wipe).
    int32 Tier = ConsecutiveWipeCount - ValdruunConstants::DDAWipeThreshold;

    // Enemy ATK decreases by DDAEnemyATKReductionStep per tier, floored at the cap.
    float RawATKMultiplier = 1.0f - (static_cast<float>(Tier + 1) * ValdruunConstants::DDAEnemyATKReductionStep);
    CurrentEnemyATKMultiplier = FMath::Max(RawATKMultiplier, ValdruunConstants::DDAEnemyATKReductionMax);

    // Party HP increases by DDAPartyHPBonusStep per tier, capped at the maximum.
    float RawHPMultiplier = 1.0f + (static_cast<float>(Tier + 1) * ValdruunConstants::DDAPartyHPBonusStep);
    CurrentPartyHPMultiplier = FMath::Min(RawHPMultiplier, ValdruunConstants::DDAPartyHPBonusMax);
}

bool UVDynamicDifficultyAdjuster::IsWovenPathDifficulty() const
{
    UVDifficultySubsystem* DS = GetGameInstance()->GetSubsystem<UVDifficultySubsystem>();
    if (!DS)
    {
        return false;
    }

    return DS->GetCurrentDifficulty() == EVDifficulty::WovenPath;
}
