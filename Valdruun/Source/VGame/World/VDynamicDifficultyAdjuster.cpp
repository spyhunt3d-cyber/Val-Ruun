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
    // DDA uses a three-tier step-down based on consecutive wipe count.
    // Thresholds and multipliers are defined in VGameConstants.h (Phase 81).
    //
    // Tier 0 (below DDADeathThreshold1): no adjustment.
    // Tier 1 (DDADeathThreshold1+): enemy ATK/HP at DDAModifierTier1 (0.95).
    // Tier 2 (DDADeathThreshold2+): DDAModifierTier2 (0.90).
    // Tier 3 (DDADeathThreshold3+): DDAModifierTier3 (0.85) — floor.
    //
    // PartyHPMultiplier mirrors the inverse: 1.0 / EnemyModifier gives a small
    // HP bonus as the enemy reduction increases. (E.g. 1.0 / 0.95 ≈ 1.053.)

    if (ConsecutiveWipeCount < ValdruunConstants::DDADeathThreshold1)
    {
        // Below the activation threshold — no adjustment yet.
        bDDAActive                = false;
        CurrentEnemyATKMultiplier = 1.0f;
        CurrentPartyHPMultiplier  = 1.0f;
        return;
    }

    bDDAActive = true;

    // Apply the deepest tier that the wipe count has reached.
    float EnemyModifier;
    if (ConsecutiveWipeCount >= ValdruunConstants::DDADeathThreshold3)
    {
        EnemyModifier = ValdruunConstants::DDAModifierTier3;
    }
    else if (ConsecutiveWipeCount >= ValdruunConstants::DDADeathThreshold2)
    {
        EnemyModifier = ValdruunConstants::DDAModifierTier2;
    }
    else
    {
        EnemyModifier = ValdruunConstants::DDAModifierTier1;
    }

    CurrentEnemyATKMultiplier = EnemyModifier;
    // Party HP multiplier is the gentle inverse so both sides move proportionally.
    CurrentPartyHPMultiplier  = (EnemyModifier > 0.0f) ? (1.0f / EnemyModifier) : 1.0f;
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
