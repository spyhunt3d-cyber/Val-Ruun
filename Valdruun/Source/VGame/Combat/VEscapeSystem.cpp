#include "VEscapeSystem.h"

#include "VGameConstants.h"
#include "AI/VBossCharacter.h"
#include "AI/VEnemyCharacter.h"
#include "Characters/VBaseCharacter.h"
#include "Data/VAllItemsData.h"
#include "Items/VInventoryComponent.h"


// =============================================================================
// INITIALISATION
// =============================================================================

void UVEscapeSystem::InitializeCombatants(
    const TArray<AVBaseCharacter*>& InPartyMembers,
    const TArray<AVEnemyCharacter*>& InEnemies,
    UObject* InWorldContext)
{
    // Cache party members.
    PartyMembers.Reset();
    for (AVBaseCharacter* Member : InPartyMembers)
    {
        if (IsValid(Member))
        {
            PartyMembers.Add(Member);
        }
    }

    // Cache enemies and detect whether any are boss-tier.
    Enemies.Reset();
    bIsBossEncounter = false;

    for (AVEnemyCharacter* Enemy : InEnemies)
    {
        if (IsValid(Enemy))
        {
            Enemies.Add(Enemy);

            // Boss detection: cast to the boss subclass. No bIsBoss field exists —
            // the class hierarchy is the authoritative way to identify boss-tier enemies.
            if (Cast<AVBossCharacter>(Enemy) != nullptr)
            {
                bIsBossEncounter = true;
            }
        }
    }

    UE_LOG(LogTemp, Log,
           TEXT("VEscapeSystem: Initialized — %d party members, %d enemies, bIsBoss=%s"),
           PartyMembers.Num(), Enemies.Num(),
           bIsBossEncounter ? TEXT("true") : TEXT("false"));
}


// =============================================================================
// MAIN API
// =============================================================================

FVEscapeResult UVEscapeSystem::AttemptEscape(UVInventoryComponent* InInventory)
{
    FVEscapeResult Result;

    // ─── 1. Boss block — escape always fails in a boss encounter. ───
    if (bIsBossEncounter)
    {
        Result.bBlockedByBoss     = true;
        Result.bEscapeSucceeded   = false;
        Result.FreeAttackEnemyIndex = -1;   // No retaliation: boss is already punishing.

        UE_LOG(LogTemp, Log, TEXT("VEscapeSystem: Escape blocked — boss encounter."));
        return Result;
    }

    // ─── 2. SmokeBomb check — guaranteed escape, consumes one item. ───
    if (IsValid(InInventory) && InInventory->HasItem(VItemIDs::SmokeBomb, 1))
    {
        InInventory->RemoveItem(VItemIDs::SmokeBomb, 1);

        Result.bEscapeSucceeded = true;
        Result.bUsedSmokeBomb   = true;

        UE_LOG(LogTemp, Log, TEXT("VEscapeSystem: Escape via SmokeBomb — guaranteed."));
        return Result;
    }

    // ─── 3. SPD-based probability roll. ───
    const float Chance = GetEscapeChance();
    const float Roll   = FMath::FRand();   // Uniform [0.0, 1.0)

    Result.EscapeChanceRolled = Chance;

    if (Roll < Chance)
    {
        // Escape succeeded.
        Result.bEscapeSucceeded = true;

        UE_LOG(LogTemp, Log,
               TEXT("VEscapeSystem: Escape succeeded (chance=%.2f%%, rolled=%.2f%%)."),
               Chance * 100.0f, Roll * 100.0f);
    }
    else
    {
        // Escape failed — one random enemy gets a free attack this turn.
        Result.bEscapeSucceeded     = false;
        Result.FreeAttackEnemyIndex = PickFreeAttackEnemy();

        UE_LOG(LogTemp, Log,
               TEXT("VEscapeSystem: Escape failed (chance=%.2f%%, rolled=%.2f%%). "
                    "Free attack by enemy index %d."),
               Chance * 100.0f, Roll * 100.0f,
               Result.FreeAttackEnemyIndex);
    }

    return Result;
}


// =============================================================================
// QUERIES
// =============================================================================

float UVEscapeSystem::GetEscapeChance() const
{
    // Boss encounters: always 0% — never show a non-zero chance.
    if (bIsBossEncounter)
    {
        return 0.0f;
    }

    // SPD delta: positive means the party is faster (better escape odds).
    const float PartySPD  = ComputePartyAverageSPD();
    const float EnemySPD  = ComputeEnemyAverageSPD();
    const float SPDDelta  = PartySPD - EnemySPD;

    // Normalise: divide by EscapeSPDNormalizationDivisor so the SPD difference
    // doesn't dominate. At a delta of +100 SPD you get +100% bonus → still clamped.
    const float SPDBonus  = SPDDelta / static_cast<float>(ValdruunConstants::EscapeSPDNormalizationDivisor);
    const float RawChance = ValdruunConstants::EscapeBaseChance + SPDBonus;

    return FMath::Clamp(RawChance,
                        ValdruunConstants::EscapeChanceMin,
                        ValdruunConstants::EscapeChanceMax);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

float UVEscapeSystem::ComputePartyAverageSPD() const
{
    if (PartyMembers.IsEmpty())
    {
        return 0.0f;
    }

    float TotalSPD  = 0.0f;
    int32 LiveCount = 0;

    for (const TObjectPtr<AVBaseCharacter>& Member : PartyMembers)
    {
        if (IsValid(Member) && Member->IsAlive())
        {
            TotalSPD += Member->GetStatWithModifiers().SPD;
            ++LiveCount;
        }
    }

    return (LiveCount > 0) ? (TotalSPD / static_cast<float>(LiveCount)) : 0.0f;
}

float UVEscapeSystem::ComputeEnemyAverageSPD() const
{
    if (Enemies.IsEmpty())
    {
        return 0.0f;
    }

    float TotalSPD  = 0.0f;
    int32 LiveCount = 0;

    for (const TObjectPtr<AVEnemyCharacter>& Enemy : Enemies)
    {
        if (IsValid(Enemy) && Enemy->IsAlive())
        {
            TotalSPD += Enemy->GetStatWithModifiers().SPD;
            ++LiveCount;
        }
    }

    return (LiveCount > 0) ? (TotalSPD / static_cast<float>(LiveCount)) : 0.0f;
}

int32 UVEscapeSystem::PickFreeAttackEnemy() const
{
    // Build an array of indices for living enemies only.
    TArray<int32> LivingIndices;
    for (int32 i = 0; i < Enemies.Num(); ++i)
    {
        if (IsValid(Enemies[i]) && Enemies[i]->IsAlive())
        {
            LivingIndices.Add(i);
        }
    }

    if (LivingIndices.IsEmpty())
    {
        return -1;
    }

    // Pick one living enemy at random to perform the retaliation.
    const int32 RandomIndex = FMath::RandRange(0, LivingIndices.Num() - 1);
    return LivingIndices[RandomIndex];
}
