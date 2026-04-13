#include "Combat/VBossArenaSystem.h"
#include "AI/VBossCharacter.h"
#include "Core/VGameEventDispatcher.h"
#include "World/VWaystoneSubsystem.h"
#include "Engine/GameInstance.h"

// ─── UGameInstanceSubsystem ────────────────────────────────────────────────────

void UVBossArenaSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to VGameEventDispatcher::OnCombatEnded so the arena auto-unseals
    // when any combat ends (victory or defeat).
    UGameInstance* GI = GetGameInstance();
    if (!GI) { return; }

    UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VBossArenaSystem] VGameEventDispatcher not found during Initialize."));
        return;
    }

    Dispatcher->OnCombatEnded.AddDynamic(this, &UVBossArenaSystem::HandleCombatEnded);

    UE_LOG(LogTemp, Log, TEXT("[VBossArenaSystem] Initialized and bound to OnCombatEnded."));
}

void UVBossArenaSystem::Deinitialize()
{
    // Ensure arena is not left sealed if the subsystem shuts down mid-combat.
    if (bArenaSealed)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VBossArenaSystem] Deinitializing while arena still sealed for boss '%s'. Force-unsealing."),
               *SealedBossID.ToString());
        UnsealArena();
    }

    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
        if (Dispatcher)
        {
            Dispatcher->OnCombatEnded.RemoveDynamic(this, &UVBossArenaSystem::HandleCombatEnded);
        }
    }

    Super::Deinitialize();
}

// ─── Arena Management ──────────────────────────────────────────────────────────

void UVBossArenaSystem::SealArena(FName BossID, AVBossCharacter* Boss)
{
    if (bArenaSealed)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VBossArenaSystem] SealArena called while already sealed (boss '%s'). Ignoring."),
               *SealedBossID.ToString());
        return;
    }

    bArenaSealed = true;
    SealedBossID = BossID;

    // Lock fast travel — player cannot Waystone out of a boss fight.
    SetFastTravelLocked(true);

    UE_LOG(LogTemp, Log, TEXT("[VBossArenaSystem] Arena sealed for boss '%s'."),
           *BossID.ToString());

    OnArenaSealed.Broadcast(BossID);
}

void UVBossArenaSystem::UnsealArena()
{
    if (!bArenaSealed)
    {
        // Already unsealed — safe to call multiple times, no-op.
        return;
    }

    const FName PreviousBossID = SealedBossID;

    bArenaSealed = false;
    SealedBossID = NAME_None;

    // Restore fast travel.
    SetFastTravelLocked(false);

    UE_LOG(LogTemp, Log, TEXT("[VBossArenaSystem] Arena unsealed (was boss '%s')."),
           *PreviousBossID.ToString());

    OnArenaUnsealed.Broadcast(PreviousBossID);
}

// ─── Queries ───────────────────────────────────────────────────────────────────

bool UVBossArenaSystem::CanExitZone(bool bForced) const
{
    // Cinematic systems may force a zone transition even during a boss fight.
    if (bForced) { return true; }

    // Arena seal prevents all voluntary zone exits (walk-out, Waystone, traversal).
    return !bArenaSealed;
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

void UVBossArenaSystem::SetFastTravelLocked(bool bLocked)
{
    UGameInstance* GI = GetGameInstance();
    if (!GI) { return; }

    UVWaystoneSubsystem* Waystones = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (!Waystones)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VBossArenaSystem] VWaystoneSubsystem not found; fast travel lock not applied."));
        return;
    }

    Waystones->SetFastTravelLocked(bLocked);

    UE_LOG(LogTemp, Log, TEXT("[VBossArenaSystem] Fast travel locked: %s"),
           bLocked ? TEXT("Yes") : TEXT("No"));
}

void UVBossArenaSystem::HandleCombatEnded(bool bVictory, int32 GoldReward, int32 XPReward)
{
    // Auto-unseal on any combat end. Only matters if a boss encounter ended.
    if (bArenaSealed)
    {
        UE_LOG(LogTemp, Log,
               TEXT("[VBossArenaSystem] Combat ended (Victory=%s). Auto-unsealing arena for '%s'."),
               bVictory ? TEXT("Yes") : TEXT("No"),
               *SealedBossID.ToString());

        UnsealArena();
    }
}
