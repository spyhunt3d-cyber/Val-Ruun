#include "VEncounterManager.h"

// Encounter data  -  the struct we read for enemy groups, ambush, and flags.
#include "Spawning/VEncounterData.h"

// Subsystems we communicate with.
#include "World/VTimeSubsystem.h"
#include "Quests/VQuestManager.h"
#include "VGameFlowManager.h"

// Constants  -  NightEncounterAmbushBonus, EncounterTransitionDelay.
#include "VGameConstants.h"

// UE5 subsystem helpers.
#include "Engine/GameInstance.h"

// Math.
#include "Math/UnrealMathUtility.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVEncounterManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache subsystem references so InitiateEncounter() has O(1) access.
    // All of these are GameInstanceSubsystems  -  their lifetimes exceed ours.
    UGameInstance* GI = GetGameInstance();

    CachedTimeSub  = GI ? GI->GetSubsystem<UVTimeSubsystem>()   : nullptr;
    CachedQuestMgr = GI ? GI->GetSubsystem<UVQuestManager>()    : nullptr;
    CachedFlowMgr  = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;

    // Warn about missing subsystems  -  the encounter manager degrades gracefully
    // (no crash), but specific features won't work.
    if (!CachedTimeSub)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVEncounterManager::Initialize  -  VTimeSubsystem not found. "
                 "World time will not pause during encounter transitions, "
                 "and night ambush bonus cannot be applied."));
    }

    if (!CachedQuestMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVEncounterManager::Initialize  -  VQuestManager not found. "
                 "Encounter completion flags will not be set."));
    }
}

void UVEncounterManager::Deinitialize()
{
    // Safety: if the subsystem is torn down while an encounter is pending
    // (e.g. PIE stop mid-combat), make sure time is not left paused.
    if (bTimePaused && CachedTimeSub)
    {
        CachedTimeSub->ResumeTime();
        bTimePaused = false;
    }

    CachedEncounterData = nullptr;
    bEncounterPending   = false;

    // Clear cached refs before subsystem destruction.
    CachedTimeSub  = nullptr;
    CachedQuestMgr = nullptr;
    CachedFlowMgr  = nullptr;

    Super::Deinitialize();
}


// =============================================================================
// ENCOUNTER CONTROL
// =============================================================================

void UVEncounterManager::InitiateEncounter(UVEncounterData* InEncounterData,
                                           FVector BattleCenter)
{
    // ── Guard: prevent double-trigger ──
    // Multiple enemy capsules can fire overlap events in the same frame if
    // the protagonist walks through a group. Only the first call takes effect.
    if (bEncounterPending)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVEncounterManager::InitiateEncounter  -  encounter already pending "
                 "(EncounterID: '%s'). Ignoring duplicate trigger."),
            CachedEncounterData ? *CachedEncounterData->EncounterID.ToString()
                                : TEXT("unknown"));
        return;
    }

    // ── Validate encounter data ──
    if (!InEncounterData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVEncounterManager::InitiateEncounter  -  EncounterData is null. "
                 "Cannot start an encounter without enemy configuration. "
                 "Fix: assign a DA_Encounter_* asset to the VSpawnVolume."));
        return;
    }

    if (InEncounterData->EnemyGroups.IsEmpty())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVEncounterManager::InitiateEncounter  -  EncounterData '%s' has no "
                 "EnemyGroups. Cannot start an empty encounter."),
            *InEncounterData->EncounterID.ToString());
        return;
    }

    // ── Mark encounter as in progress ──
    bEncounterPending   = true;
    CachedEncounterData = InEncounterData;

    // ── Calculate effective ambush chance ──
    // GetEffectiveAmbushChance() adds the night bonus if applicable.
    const float EffectiveAmbush = GetEffectiveAmbushChance(InEncounterData);

    UE_LOG(LogTemp, Log,
        TEXT("UVEncounterManager::InitiateEncounter  -  starting '%s'. "
             "Arena: %d, AmbushChance: %.2f, Boss: %s."),
        *InEncounterData->EncounterID.ToString(),
        static_cast<int32>(InEncounterData->ArenaType),
        EffectiveAmbush,
        InEncounterData->bIsBossEncounter ? TEXT("Yes") : TEXT("No"));

    // ── Pause world time during combat transition ──
    // This prevents the day cycle from advancing while the transition screen plays.
    // VTimeSubsystem uses a reference count: every PauseTime() must be matched
    // with exactly one ResumeTime() call  -  see NotifyEncounterComplete().
    if (CachedTimeSub)
    {
        CachedTimeSub->PauseTime();
        bTimePaused = true;
    }

    // ── Boss-specific setup ──
    // These additional notify calls give the camera and audio managers time to
    // set up before the battle manager starts placing combat actors.
    if (InEncounterData->bIsBossEncounter)
    {
        // VGameFlowManager does NOT handle boss camera directly  -  that's
        // VCameraManager's responsibility. We reach VCameraManager via the
        // Player Controller if available.
        // (VCameraManager wiring is handled at the Blueprint level via
        // OnEncounterInitiated binding. C++ does not hold a ref to the camera
        // manager because it is a APlayerCameraManager subclass, not a subsystem.)
        // See ARCHITECTURE.md §7  -  camera subsystem lives on PlayerController.

        UE_LOG(LogTemp, Log,
            TEXT("UVEncounterManager::InitiateEncounter  -  boss encounter '%s'. "
                 "Notifying via OnEncounterInitiated delegate; battle manager "
                 "Blueprint handles boss camera and music setup."),
            *InEncounterData->EncounterID.ToString());
    }

    // ── Broadcast to battle manager ──
    // The battle manager (Blueprint) binds to OnEncounterInitiated in its
    // BeginPlay(). It receives the encounter configuration and handles all
    // subsequent setup: spawning combat actors, positioning enemies, applying
    // ambush (enemies take turn 1 before party if FRand() < EffectiveAmbush),
    // and starting the ATB loop.
    OnEncounterInitiated.Broadcast(InEncounterData, BattleCenter, EffectiveAmbush);
}

void UVEncounterManager::NotifyEncounterComplete(bool bPlayerWon)
{
    // Guard: only process if an encounter is actually pending.
    // Defensive  -  battle manager should only call this once per encounter.
    if (!bEncounterPending)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVEncounterManager::NotifyEncounterComplete  -  called with no "
                 "encounter pending. This is a battle manager logic error."));
        return;
    }

    // Cache the EncounterID before we clear state so we can include it in
    // the delegate broadcast after cleanup.
    const FName EncounterID = CachedEncounterData
        ? CachedEncounterData->EncounterID
        : NAME_None;

    UE_LOG(LogTemp, Log,
        TEXT("UVEncounterManager::NotifyEncounterComplete  -  encounter '%s' ended. "
             "Player won: %s."),
        *EncounterID.ToString(),
        bPlayerWon ? TEXT("Yes") : TEXT("No"));

    // ── Resume world time ──
    // Paired with PauseTime() in InitiateEncounter().
    // Only call ResumeTime() if we actually paused it  -  bTimePaused guards
    // against the case where VTimeSubsystem was unavailable at initiate time.
    if (bTimePaused && CachedTimeSub)
    {
        CachedTimeSub->ResumeTime();
        bTimePaused = false;
    }

    // ── Set completion flag ──
    // If the designer specified a quest flag on this encounter, set it now
    // so downstream systems (Codex unlock, quest progression, achievements)
    // can react immediately after the encounter resolves.
    // Only set on player victory  -  a loss does not mark the encounter done.
    if (bPlayerWon && CachedEncounterData
        && !CachedEncounterData->CompletionFlagName.IsNone()
        && CachedQuestMgr)
    {
        CachedQuestMgr->SetFlag(CachedEncounterData->CompletionFlagName,
                                 CachedEncounterData->CompletionFlagValue);

        UE_LOG(LogTemp, Log,
            TEXT("UVEncounterManager::NotifyEncounterComplete  -  set flag '%s' = %d."),
            *CachedEncounterData->CompletionFlagName.ToString(),
            CachedEncounterData->CompletionFlagValue);
    }

    // ── Clear encounter state ──
    // This must happen before the delegate broadcast so any re-entrant call
    // to InitiateEncounter() from an OnEncounterComplete listener is accepted.
    CachedEncounterData = nullptr;
    bEncounterPending   = false;

    // ── Broadcast result ──
    OnEncounterComplete.Broadcast(EncounterID, bPlayerWon);
}


// =============================================================================
// QUERY
// =============================================================================

float UVEncounterManager::GetEffectiveAmbushChance(const UVEncounterData* Data) const
{
    if (!Data)
    {
        return 0.0f;
    }

    float Chance = Data->BaseAmbushChance;

    // Add the night bonus if the current time zone is Night.
    // VTimeSubsystem is cached at Initialize()  -  safe to read here.
    if (CachedTimeSub)
    {
        const EVTimeZone CurrentZone = CachedTimeSub->GetCurrentTimeZone();
        if (CurrentZone == EVTimeZone::Night)
        {
            Chance += ValdruunConstants::NightEncounterAmbushBonus;
        }
    }

    // Clamp to [0, 1]  -  ambush chance cannot exceed 100% or go negative.
    return FMath::Clamp(Chance, 0.0f, 1.0f);
}

void UVEncounterManager::RegisterEncounterAsset(UVEncounterData* EncounterAsset)
{
    // Null guard — never register a null asset.
    if (!EncounterAsset)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEncounterManager] RegisterEncounterAsset: null asset passed. Ignored."));
        return;
    }

    // Idempotent — don't add duplicates if BeginPlay is called more than once.
    if (RegisteredEncounterAssets.Contains(EncounterAsset))
    {
        return;
    }

    RegisteredEncounterAssets.Add(EncounterAsset);

    UE_LOG(LogTemp, Verbose, TEXT("[VEncounterManager] Registered encounter '%s' (zone '%s')."),
        *EncounterAsset->EncounterID.ToString(),
        *EncounterAsset->ZoneGroupID.ToString());
}

UVEncounterData* UVEncounterManager::GetRandomEncounterForZone(FName ZoneID) const
{
    // NAME_None means "no zone" — never select encounters for it.
    if (ZoneID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEncounterManager] GetRandomEncounterForZone: ZoneID is NAME_None. Returning null."));
        return nullptr;
    }

    // Build a candidate list: non-boss encounters matching the zone.
    TArray<UVEncounterData*> Candidates;
    for (const TObjectPtr<UVEncounterData>& Asset : RegisteredEncounterAssets)
    {
        if (Asset
            && Asset->ZoneGroupID == ZoneID
            && !Asset->bIsBossEncounter)
        {
            Candidates.Add(Asset.Get());
        }
    }

    if (Candidates.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEncounterManager] No registered non-boss encounters for zone '%s'. "
            "Dawn encounter cannot fire."), *ZoneID.ToString());
        return nullptr;
    }

    // Pick a random candidate uniformly.
    const int32 PickIndex = FMath::RandRange(0, Candidates.Num() - 1);
    return Candidates[PickIndex];
}
