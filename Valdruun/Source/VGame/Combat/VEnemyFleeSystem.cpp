#include "Combat/VEnemyFleeSystem.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"
#include "Math/UnrealMathUtility.h"

using namespace ValdruunConstants;

// ─── Lifecycle ─────────────────────────────────────────────────────────────────

void UVEnemyFleeSystem::InitializeCombat(
    const TArray<AVEnemyCharacter*>& Enemies,
    const TArray<AVBaseCharacter*>& PartyMembers,
    bool bIsBoss)
{
    FledEnemies.Empty();
    bIsBossEncounter = bIsBoss;

    // Pre-compute average SPD values used in all flee chance calculations.
    // Doing this once avoids repeated stat queries per AttemptFlee call.
    float EnemySPDTotal = 0.0f;
    int32 EnemyCount = 0;
    for (const AVEnemyCharacter* Enemy : Enemies)
    {
        if (!Enemy) { continue; }
        EnemySPDTotal += Enemy->BaseStats.SPD;
        ++EnemyCount;
    }

    float PartySPDTotal = 0.0f;
    int32 PartyCount = 0;
    for (const AVBaseCharacter* Member : PartyMembers)
    {
        if (!Member) { continue; }
        PartySPDTotal += Member->BaseStats.SPD;
        ++PartyCount;
    }

    CachedEnemyAvgSPD = (EnemyCount > 0) ? (EnemySPDTotal / EnemyCount) : 0.0f;
    CachedPartyAvgSPD = (PartyCount > 0) ? (PartySPDTotal / PartyCount) : 0.0f;

    UE_LOG(LogTemp, Log,
           TEXT("[VEnemyFleeSystem] Initialized. Boss=%s EnemyAvgSPD=%.1f PartyAvgSPD=%.1f"),
           bIsBossEncounter ? TEXT("Yes") : TEXT("No"),
           CachedEnemyAvgSPD, CachedPartyAvgSPD);
}

void UVEnemyFleeSystem::Shutdown()
{
    FledEnemies.Empty();
    CachedEnemyAvgSPD = 0.0f;
    CachedPartyAvgSPD = 0.0f;

    UE_LOG(LogTemp, Log, TEXT("[VEnemyFleeSystem] Shutdown complete."));
}

// ─── Core API ──────────────────────────────────────────────────────────────────

FVFleeResult UVEnemyFleeSystem::AttemptFlee(AVEnemyCharacter* Enemy)
{
    FVFleeResult Result;

    if (!Enemy)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnemyFleeSystem] AttemptFlee called with null enemy."));
        Result.bFleeBlocked = true;
        return Result;
    }

    // Already fled this encounter — should not happen, but guard anyway.
    if (FledEnemies.Contains(Enemy))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnemyFleeSystem] %s has already fled."), *Enemy->GetName());
        Result.bFleeBlocked = true;
        return Result;
    }

    // Check hard blocks first (boss, Archon, Veilbound Cultist).
    if (IsHardBlocked(Enemy))
    {
        UE_LOG(LogTemp, Log, TEXT("[VEnemyFleeSystem] %s is hard-blocked from fleeing."),
               *Enemy->GetName());
        Result.bFleeBlocked = true;
        return Result;
    }

    // Check HP threshold eligibility.
    if (!IsEligibleToFlee(Enemy))
    {
        UE_LOG(LogTemp, Log,
               TEXT("[VEnemyFleeSystem] %s HP is above flee threshold; not attempting."),
               *Enemy->GetName());
        Result.bFleeBlocked = true;
        return Result;
    }

    // Roll the flee chance.
    const float Chance = GetFleeChance(Enemy);
    const float Roll   = FMath::FRand();
    Result.FleeChanceRolled = Chance;

    UE_LOG(LogTemp, Log,
           TEXT("[VEnemyFleeSystem] %s flee roll: %.2f vs chance %.2f"),
           *Enemy->GetName(), Roll, Chance);

    if (Roll <= Chance)
    {
        // Flee succeeded.
        Result.bFleeSucceeded = true;
        ComputePartialRewards(Enemy, Result.PartialGoldReward, Result.PartialXPReward);
        FledEnemies.Add(Enemy);

        UE_LOG(LogTemp, Log,
               TEXT("[VEnemyFleeSystem] %s fled successfully. Partial gold=%d XP=%d"),
               *Enemy->GetName(), Result.PartialGoldReward, Result.PartialXPReward);

        OnEnemyFled.Broadcast(Enemy);
    }
    else
    {
        // Flee failed — protagonist may retaliate.
        Result.bFleeSucceeded = false;

        UE_LOG(LogTemp, Log, TEXT("[VEnemyFleeSystem] %s flee attempt failed."), *Enemy->GetName());
        OnEnemyFleeFailed.Broadcast(Enemy);
    }

    return Result;
}

bool UVEnemyFleeSystem::IsEligibleToFlee(AVEnemyCharacter* Enemy) const
{
    if (!Enemy || !Enemy->GetEnemyData()) { return false; }
    if (IsHardBlocked(Enemy)) { return false; }

    // Compute current HP percent.
    const float MaxHP     = Enemy->BaseStats.MaxHP;
    const float CurrentHP = Enemy->BaseStats.CurrentHP;
    if (MaxHP <= 0.0f) { return false; }

    const float HPPercent = CurrentHP / MaxHP;
    const float Threshold = GetFleeThresholdForEnemy(Enemy);

    // Threshold of 0 means this tier never flees.
    return (Threshold > 0.0f) && (HPPercent <= Threshold);
}

float UVEnemyFleeSystem::GetFleeThresholdForEnemy(AVEnemyCharacter* Enemy) const
{
    if (!Enemy || !Enemy->GetEnemyData()) { return 0.0f; }

    switch (Enemy->GetEnemyData()->Tier)
    {
        case EVEnemyTier::F: return FleeThresholdF; // 25%
        case EVEnemyTier::E: return FleeThresholdE; // 15%
        case EVEnemyTier::D: return FleeThresholdD; // 10%
        default:             return 0.0f;            // C and above — no fleeing
    }
}

float UVEnemyFleeSystem::GetFleeChance(AVEnemyCharacter* Enemy) const
{
    if (!Enemy) { return 0.0f; }

    // Base chance modified by SPD differential: higher party SPD = harder to flee.
    // Uses the same normalisation divisor as VEscapeSystem for consistency.
    const float SPDDiff = CachedEnemyAvgSPD - CachedPartyAvgSPD;
    const float Chance  = FleeBaseChance + (SPDDiff / FleeSPDNormalizationDiv);

    // Clamp to [5%, 90%] — always some chance to flee or be caught.
    return FMath::Clamp(Chance, 0.05f, 0.90f);
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

bool UVEnemyFleeSystem::IsHardBlocked(AVEnemyCharacter* Enemy) const
{
    if (bIsBossEncounter) { return true; }
    if (!Enemy || !Enemy->GetEnemyData()) { return true; }

    const FName& ID = Enemy->GetEnemyData()->EnemyID;

    // Veilbound Cultists are fanatically loyal — they never flee.
    if (ID == FName(TEXT("enemy_veilbound_cultist"))) { return true; }

    // Archon enemies use their full boss fight suite — no flee option.
    if (ID.ToString().StartsWith(TEXT("archon_"))) { return true; }

    return false;
}

void UVEnemyFleeSystem::ComputePartialRewards(AVEnemyCharacter* Enemy,
                                               int32& OutGold, int32& OutXP) const
{
    OutGold = 0;
    OutXP   = 0;

    if (!Enemy || !Enemy->GetEnemyData()) { return; }

    OutGold = FMath::FloorToInt(Enemy->GetEnemyData()->GoldReward * FleeSuccessLootMultiplier);
    OutXP   = FMath::FloorToInt(Enemy->GetEnemyData()->XPReward   * FleeSuccessXPMultiplier);
}
