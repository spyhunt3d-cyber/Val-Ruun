#include "Combat/VEnemyDeathSystem.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VBossCharacter.h"
#include "AI/VEnemyData.h"
#include "Combat/VCombatTextLog.h"

// ─── Lifecycle ─────────────────────────────────────────────────────────────────

void UVEnemyDeathSystem::InitializeCombatants(
    const TArray<AVBaseCharacter*>& Enemies,
    const TArray<AVBaseCharacter*>& Party,
    UVCombatTextLog* CombatLog)
{
    CachedEnemies.Empty();
    CachedParty.Empty();
    KilledEnemies.Empty();

    for (AVBaseCharacter* Enemy : Enemies)
    {
        if (Enemy)
        {
            CachedEnemies.Add(Enemy);
        }
    }

    for (AVBaseCharacter* Member : Party)
    {
        if (Member)
        {
            CachedParty.Add(Member);
        }
    }

    CachedCombatLog = CombatLog;

    UE_LOG(LogTemp, Log, TEXT("[VEnemyDeathSystem] Initialized with %d enemies, %d party members."),
           CachedEnemies.Num(), CachedParty.Num());
}

void UVEnemyDeathSystem::Shutdown()
{
    CachedEnemies.Empty();
    CachedParty.Empty();
    KilledEnemies.Empty();
    CachedCombatLog.Reset();

    UE_LOG(LogTemp, Log, TEXT("[VEnemyDeathSystem] Shutdown."));
}

// ─── Death Processing ──────────────────────────────────────────────────────────

void UVEnemyDeathSystem::NotifyEnemyKilled(AVBaseCharacter* DeadEnemy, FName KillerID)
{
    if (!DeadEnemy)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnemyDeathSystem] NotifyEnemyKilled called with null enemy."));
        return;
    }

    // Prevent double-processing the same death.
    TWeakObjectPtr<AVBaseCharacter> WeakEnemy = DeadEnemy;
    if (KilledEnemies.Contains(WeakEnemy))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnemyDeathSystem] %s is already registered as dead. Ignoring."),
               *DeadEnemy->GetName());
        return;
    }

    KilledEnemies.Add(WeakEnemy);

    const EVEnemyDeathType DeathType = ResolveDeathType(DeadEnemy);

    // Push a log entry if a combat log is available.
    if (UVCombatTextLog* Log = CachedCombatLog.Get())
    {
        // bIsPartyMember = false (this is an enemy); bIsDowned = false (enemies die, not down).
        Log->PushDeathEntry(FName(*DeadEnemy->GetName()), false, false);
    }

    UE_LOG(LogTemp, Log, TEXT("[VEnemyDeathSystem] %s killed by %s. DeathType: %s"),
           *DeadEnemy->GetName(),
           *KillerID.ToString(),
           *UEnum::GetValueAsString(DeathType));

    OnEnemyDied.Broadcast(DeadEnemy, DeathType);
}

// ─── Queries ───────────────────────────────────────────────────────────────────

bool UVEnemyDeathSystem::IsEnemyDead(AVBaseCharacter* Enemy) const
{
    if (!Enemy) { return false; }
    return KilledEnemies.Contains(TWeakObjectPtr<AVBaseCharacter>(Enemy));
}

EVEnemyDeathType UVEnemyDeathSystem::GetDeathTypeForEnemy(AVBaseCharacter* Enemy) const
{
    return ResolveDeathType(Enemy);
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

EVEnemyDeathType UVEnemyDeathSystem::ResolveDeathType(AVBaseCharacter* Enemy) const
{
    if (!Enemy)
    {
        return EVEnemyDeathType::StandardPhysical;
    }

    // Boss characters use AVBossCharacter — check first.
    if (AVBossCharacter* Boss = Cast<AVBossCharacter>(Enemy))
    {
        // All Archon bosses get the destruction sequence.
        // The Archon check uses the EnemyID stored on their data asset.
        if (Boss->GetEnemyData() && Boss->GetEnemyData()->EnemyID.ToString().StartsWith("archon_"))
        {
            return EVEnemyDeathType::ArchonDestruction;
        }

        // Non-Archon bosses use whatever DeathType is set on their data asset.
        if (Boss->GetEnemyData())
        {
            return Boss->GetEnemyData()->DeathType;
        }

        return EVEnemyDeathType::StandardPhysical;
    }

    // Riftborn characters use AVRiftbornCharacter — the absorb variant is set via data.
    if (AVEnemyCharacter* EnemyChar = Cast<AVEnemyCharacter>(Enemy))
    {
        if (EnemyChar->GetEnemyData())
        {
            return EnemyChar->GetEnemyData()->DeathType;
        }
    }

    return EVEnemyDeathType::StandardPhysical;
}
