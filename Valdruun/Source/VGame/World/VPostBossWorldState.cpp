#include "VPostBossWorldState.h"

#include "Core/VGameEventDispatcher.h"
#include "Combat/VBossArenaSystem.h"
#include "Engine/GameInstance.h"

void UVPostBossWorldState::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to the central event dispatcher.
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnCombatEnded.AddDynamic(this, &UVPostBossWorldState::HandleCombatEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VPostBossWorldState: Could not find VGameEventDispatcher — post-boss states will not auto-apply."));
    }
}

void UVPostBossWorldState::Deinitialize()
{
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnCombatEnded.RemoveDynamic(this, &UVPostBossWorldState::HandleCombatEnded);
    }

    Super::Deinitialize();
}

// ------------------------------------------------------------------
// Public API
// ------------------------------------------------------------------

void UVPostBossWorldState::NotifyBossDefeated(FName BossID)
{
    if (BossID == NAME_None)
    {
        return;
    }

    if (DefeatedBossIDs.Contains(BossID))
    {
        // Already processed — idempotent guard.
        return;
    }

    DefeatedBossIDs.Add(BossID);

    const TArray<FName> AffectedZones = GetZonesForBoss(BossID);
    for (const FName& ZoneID : AffectedZones)
    {
        PostBossZoneMap.Add(ZoneID, BossID);
    }

    OnBossWorldStateApplied.Broadcast(BossID, AffectedZones);

    UE_LOG(LogTemp, Log,
        TEXT("VPostBossWorldState: Boss '%s' defeated. %d zones now in post-boss state."),
        *BossID.ToString(), AffectedZones.Num());

    // Check Archon victory condition.
    if (IsArchonBoss(BossID) && AreAllArchonsDefeated())
    {
        OnAllArchonsDefeated.Broadcast();
        UE_LOG(LogTemp, Log, TEXT("VPostBossWorldState: All Archons defeated! OnAllArchonsDefeated broadcast."));
    }
}

bool UVPostBossWorldState::IsBossDefeated(FName BossID) const
{
    return DefeatedBossIDs.Contains(BossID);
}

TArray<FName> UVPostBossWorldState::GetPostBossZones() const
{
    TArray<FName> ZoneIDs;
    PostBossZoneMap.GetKeys(ZoneIDs);
    return ZoneIDs;
}

bool UVPostBossWorldState::IsZonePostBoss(FName ZoneID) const
{
    return PostBossZoneMap.Contains(ZoneID);
}

FName UVPostBossWorldState::GetZoneBossSource(FName ZoneID) const
{
    const FName* Source = PostBossZoneMap.Find(ZoneID);
    return Source ? *Source : NAME_None;
}

int32 UVPostBossWorldState::GetDefeatedArchonCount() const
{
    // The 7 named Archon IDs from the GDD.
    static const TArray<FName> ArchonIDs = {
        FName("syreth_archon"),
        FName("valdris_archon"),
        FName("kael_archon"),
        FName("elareth_archon"),
        FName("morruth_archon"),
        FName("thessan_archon"),
        FName("seraphveil_archon") // 7th — the Seraphveil Archon
    };

    int32 Count = 0;
    for (const FName& ArchonID : ArchonIDs)
    {
        if (DefeatedBossIDs.Contains(ArchonID))
        {
            ++Count;
        }
    }
    return Count;
}

bool UVPostBossWorldState::AreAllArchonsDefeated() const
{
    return GetDefeatedArchonCount() >= ArchonCount;
}

// ------------------------------------------------------------------
// Save / load
// ------------------------------------------------------------------

void UVPostBossWorldState::SaveToSaveData(TArray<FName>& OutDefeatedBosses,
    TMap<FName, FName>& OutZoneBossMap) const
{
    OutDefeatedBosses = DefeatedBossIDs.Array();
    OutZoneBossMap    = PostBossZoneMap;
}

void UVPostBossWorldState::RestoreFromSaveData(const TArray<FName>& DefeatedBosses,
    const TMap<FName, FName>& ZoneBossMap)
{
    // Restore without firing delegates — the player is loading, not defeating bosses live.
    DefeatedBossIDs.Empty();
    for (const FName& ID : DefeatedBosses)
    {
        DefeatedBossIDs.Add(ID);
    }

    PostBossZoneMap = ZoneBossMap;

    UE_LOG(LogTemp, Log,
        TEXT("VPostBossWorldState: Restored %d defeated bosses, %d post-boss zones from save."),
        DefeatedBossIDs.Num(), PostBossZoneMap.Num());
}

// ------------------------------------------------------------------
// Private
// ------------------------------------------------------------------

void UVPostBossWorldState::HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned)
{
    if (!bVictory)
    {
        return;
    }

    // Read the boss ID from VBossArenaSystem while the arena is still sealed.
    // NOTE: VBossArenaSystem::UnsealArena also binds to OnCombatEnded.
    // If the seal is already cleared (race condition), BossID will be NAME_None here.
    // In that case, Blueprint must call NotifyBossDefeated(BossID) directly.
    if (UVBossArenaSystem* ArenaSystem = GetGameInstance()->GetSubsystem<UVBossArenaSystem>())
    {
        const FName BossID = ArenaSystem->GetSealedBossID();
        if (BossID != NAME_None)
        {
            NotifyBossDefeated(BossID);
        }
        // NAME_None means this was a non-boss encounter — silently skip.
    }
}

TArray<FName> UVPostBossWorldState::GetZonesForBoss(FName BossID) const
{
    // Boss → affected zone mapping from the GDD.
    // Each Archon's defeat changes the environment of their home zones.
    static const TMap<FName, TArray<FName>> BossZoneMap = {
        { FName("syreth_archon"),   { FName("driftfall"),    FName("cloudfall")        } },
        { FName("valdris_archon"),  { FName("frozen_archive"),FName("vethkarr")         } },
        { FName("kael_archon"),     { FName("cinderhollow"),  FName("embral_wastes")    } },
        { FName("elareth_archon"),  { FName("firstlight"),   FName("lumaveth_canopy")  } },
        { FName("morruth_archon"),  { FName("ring_seven"),   FName("irongate")         } },
        { FName("thessan_archon"),  { FName("sunken_wound"), FName("maren_coast")      } },
        { FName("seraphveil_archon"), { FName("seraphveil_citadel"), FName("nullveil_rift") } },
        { FName("final_boss"),      { FName("valdruun_capital") }                       },
    };

    const TArray<FName>* Zones = BossZoneMap.Find(BossID);
    return Zones ? *Zones : TArray<FName>();
}

bool UVPostBossWorldState::IsArchonBoss(FName BossID) const
{
    // Any boss ID ending in "_archon" is counted toward the Archon defeat count.
    return BossID.ToString().EndsWith(TEXT("_archon"));
}
