// VCampRestSystem.cpp
//
// See VCampRestSystem.h for full design notes.
//
// Phase 108 — Camp Rest System

#include "VCampRestSystem.h"

// Engine — world iteration for finding party members and dungeon zones
#include "EngineUtils.h"

// Game constants — camp rest chance and gold range
#include "VGameConstants.h"

// Difficulty — GetCampRestorePercent, GetCurrentDifficulty
#include "World/VDifficultySubsystem.h"

// Zone — IsCurrentZoneSafe, GetCurrentZoneID
#include "World/VZoneManager.h"

// Dungeon — bForbidCampRest check; we iterate VDungeonZone actors
#include "World/VDungeonZone.h"

// Encounter — InitiateEncounter fires the dawn battle
#include "Spawning/VEncounterManager.h"
#include "Spawning/VEncounterData.h"

// Currency — AddGold for the camp-site gold reward
#include "Economy/VCurrencyManager.h"

// Battle — IsBattleActive() gates CanRest during combat
#include "Combat/VBattleManager.h"

// Party members
#include "Characters/VProtagonist.h"
#include "Characters/VCompanion.h"
#include "Companions/VCompanionManager.h"


// ─────────────────────────────────────────────────────────────────────────────
// SUBSYSTEM LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCampRestSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache subsystem pointers once — they're all UGameInstanceSubsystem and
    // outlive this subsystem; no need to re-fetch them on every CanRest() call.
    // Each cache is null-checked where used; a missing subsystem logs a Warning
    // and causes the call to fall back to a safe default.

    if (UGameInstance* GI = GetGameInstance())
    {
        CachedDifficultySubsystem = GI->GetSubsystem<UVDifficultySubsystem>();
        CachedZoneManager         = GI->GetSubsystem<UVZoneManager>();
        CachedEncounterManager    = GI->GetSubsystem<UVEncounterManager>();
        CachedCurrencyManager     = GI->GetSubsystem<UVCurrencyManager>();
        CachedBattleManager       = GI->GetSubsystem<UVBattleManager>();
    }

    UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Initialized."));
}


// ─────────────────────────────────────────────────────────────────────────────
// CORE API
// ─────────────────────────────────────────────────────────────────────────────

bool UVCampRestSystem::CanRest() const
{
    // Gate 1 — Cannot rest while in an active battle.
    // IsBattleActive() returns true for any EVBattleState other than Idle.
    if (CachedBattleManager && CachedBattleManager->IsBattleActive())
    {
        UE_LOG(LogTemp, Verbose, TEXT("[VCampRestSystem] CanRest = false (battle active)."));
        return false;
    }

    // Gate 2 — Cannot rest inside a city or safe zone.
    // Safe zones have inns; use the inn instead.
    if (CachedZoneManager && CachedZoneManager->IsCurrentZoneSafe())
    {
        UE_LOG(LogTemp, Verbose, TEXT("[VCampRestSystem] CanRest = false (inside safe zone — use inn)."));
        return false;
    }

    // Gate 3 — Cannot rest inside a dungeon zone that forbids camping.
    // We iterate all AVDungeonZone actors in the world; a zone that has
    // bHasBeenEntered=true AND bForbidCampRest=true means the player is
    // currently inside it. Most dungeon zones forbid camping (default true);
    // designers can set bForbidCampRest=false on safe-room floors.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World)
    {
        for (TActorIterator<AVDungeonZone> It(World); It; ++It)
        {
            AVDungeonZone* Zone = *It;
            if (Zone && Zone->bHasBeenEntered && Zone->bForbidCampRest)
            {
                UE_LOG(LogTemp, Verbose, TEXT("[VCampRestSystem] CanRest = false "
                    "(inside dungeon zone '%s' with bForbidCampRest)."),
                    *Zone->ZoneName.ToString());
                return false;
            }
        }
    }

    return true;
}

void UVCampRestSystem::BeginCampRest(FName ZoneEncounterGroupID)
{
    // Development guard — BeginCampRest should never be called when CanRest
    // returns false. The caller is responsible for checking CanRest() first.
    if (!ensureMsgf(CanRest(), TEXT("[VCampRestSystem] BeginCampRest called when CanRest() == false!")))
    {
        return;
    }

    // Block re-entry — only one rest sequence can run at a time.
    if (bIsResting)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VCampRestSystem] BeginCampRest called while already resting. Ignored."));
        return;
    }

    bIsResting = true;

    // Step 1 — Notify Blueprint that the rest has begun.
    // Blueprint plays the fade-to-night cinematic, campfire ambience, etc.
    OnCampRestBegun.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Camp rest begun."));

    // Step 2 — Restore HP/MP to all party members by the difficulty-scaled amount.
    RestorePartyHPMP(GetCurrentRestorePercent());

    // Step 3 — Determine the zone for dawn encounter selection.
    // If the caller passed NAME_None (preferred path), auto-resolve from VZoneManager.
    FName EffectiveZoneID = ZoneEncounterGroupID;
    if (EffectiveZoneID == NAME_None && CachedZoneManager)
    {
        EffectiveZoneID = CachedZoneManager->GetCurrentZoneID();
    }

    // Step 4 — Roll the dawn encounter. RollAndTriggerDawnEncounter handles the
    // dice roll, selects an appropriate encounter data asset, calls
    // VEncounterManager::InitiateEncounter, and returns the gold found.
    int32 GoldFound = 0;
    bool bHadDawnEncounter = RollAndTriggerDawnEncounter(EffectiveZoneID, GoldFound);

    // Step 5 — Award any gold found at the camp site (only on encounter).
    if (GoldFound > 0 && CachedCurrencyManager)
    {
        CachedCurrencyManager->AddGold(GoldFound);
        UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Dawn encounter gold: %d Vethri."), GoldFound);
    }

    // Step 6 — Rest is complete. Broadcast so Blueprint can play the dawn
    // transition and, if needed, start the encounter UI.
    bIsResting = false;

    OnCampRestComplete.Broadcast(bHadDawnEncounter, GoldFound);

    UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Camp rest complete. "
        "bHadDawnEncounter=%s, GoldFound=%d"),
        bHadDawnEncounter ? TEXT("true") : TEXT("false"), GoldFound);
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERY
// ─────────────────────────────────────────────────────────────────────────────

float UVCampRestSystem::GetCurrentRestorePercent() const
{
    // Delegate to VDifficultySubsystem — it owns the camp restore tuning values.
    // Normal/Easy returns 0.60 (60%), Nullborn returns 0.40 (40%).
    if (CachedDifficultySubsystem)
    {
        return CachedDifficultySubsystem->GetCampRestorePercent();
    }

    // Fallback to Normal value if subsystem is unavailable (editor PIE).
    UE_LOG(LogTemp, Warning, TEXT("[VCampRestSystem] DifficultySubsystem unavailable — "
        "defaulting to Normal restore percent."));
    return ValdruunConstants::CampRestRestorePercent;
}

float UVCampRestSystem::GetCurrentDawnEncounterChance() const
{
    using namespace ValdruunConstants;

    if (!CachedDifficultySubsystem)
    {
        return CampRestDawnEncounterChanceNormal;
    }

    // Nullborn (Hard) = 35%; all other difficulties = 20%.
    return (CachedDifficultySubsystem->GetCurrentDifficulty() == EVDifficulty::Nullborn)
        ? CampRestDawnEncounterChanceNullborn
        : CampRestDawnEncounterChanceNormal;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCampRestSystem::RestorePartyHPMP(float RestorePercent)
{
    // Restore HP and MP for the protagonist and all active companions.
    // We use FMath::CeilToInt so fractional values can never result in 0.
    // For example: CeilToInt(0.6 × 5) = 3 (not 0 from a floor operation).

    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("[VCampRestSystem] RestorePartyHPMP: no world available."));
        return;
    }

    // Restore the protagonist.
    for (TActorIterator<AVProtagonist> It(World); It; ++It)
    {
        AVProtagonist* Proto = *It;
        if (!Proto) { continue; }

        // HP restore: ceil(MaxHP × RestorePercent), clamped to MaxHP.
        const int32 MaxHP   = Proto->BaseStats.MaxHP;
        const int32 HPGain  = FMath::CeilToInt(MaxHP * RestorePercent);
        Proto->BaseStats.CurrentHP = FMath::Clamp(
            Proto->BaseStats.CurrentHP + HPGain, 0, MaxHP);

        // MP restore: same pattern.
        const int32 MaxMP   = Proto->BaseStats.MaxMP;
        const int32 MPGain  = FMath::CeilToInt(MaxMP * RestorePercent);
        Proto->BaseStats.CurrentMP = FMath::Clamp(
            Proto->BaseStats.CurrentMP + MPGain, 0, MaxMP);

        UE_LOG(LogTemp, Verbose, TEXT("[VCampRestSystem] Protagonist restored: +%d HP, +%d MP."),
            HPGain, MPGain);
        break; // Only one protagonist
    }

    // Restore all active companions.
    for (TActorIterator<AVCompanion> It(World); It; ++It)
    {
        AVCompanion* Companion = *It;
        if (!Companion) { continue; }

        const int32 MaxHP   = Companion->BaseStats.MaxHP;
        const int32 HPGain  = FMath::CeilToInt(MaxHP * RestorePercent);
        Companion->BaseStats.CurrentHP = FMath::Clamp(
            Companion->BaseStats.CurrentHP + HPGain, 0, MaxHP);

        const int32 MaxMP   = Companion->BaseStats.MaxMP;
        const int32 MPGain  = FMath::CeilToInt(MaxMP * RestorePercent);
        Companion->BaseStats.CurrentMP = FMath::Clamp(
            Companion->BaseStats.CurrentMP + MPGain, 0, MaxMP);

        UE_LOG(LogTemp, Verbose, TEXT("[VCampRestSystem] Companion '%s' restored: +%d HP, +%d MP."),
            *Companion->GetName(), HPGain, MPGain);
    }
}

bool UVCampRestSystem::RollAndTriggerDawnEncounter(FName ZoneID, int32& GoldOut)
{
    using namespace ValdruunConstants;

    GoldOut = 0;

    // Roll the dice against the difficulty-specific dawn encounter chance.
    // FRandRange(0, 1) produces a uniform float; if it falls below the
    // threshold, an encounter triggers.
    const float Threshold = GetCurrentDawnEncounterChance();
    const float Roll      = FMath::FRandRange(0.0f, 1.0f);

    if (Roll >= Threshold)
    {
        // Peaceful wakeup — no encounter this morning.
        UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Dawn roll %.2f >= threshold %.2f — peaceful wakeup."),
            Roll, Threshold);
        return false;
    }

    UE_LOG(LogTemp, Log, TEXT("[VCampRestSystem] Dawn encounter triggered! Roll %.2f < threshold %.2f."),
        Roll, Threshold);

    // Find an appropriate encounter data asset for the current zone.
    // VEncounterManager stores a catalog of encounters keyed by ZoneID.
    if (!CachedEncounterManager)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VCampRestSystem] EncounterManager unavailable — "
            "dawn encounter cancelled."));
        return false;
    }

    // Select a random encounter appropriate for this zone.
    // GetRandomEncounterForZone() returns nullptr if the zone has no registered
    // encounters (e.g. scripted-only areas) — in that case we skip the encounter.
    UVEncounterData* EncounterData = CachedEncounterManager->GetRandomEncounterForZone(ZoneID);
    if (!EncounterData)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VCampRestSystem] No encounter data found for zone '%s'. "
            "Dawn encounter skipped."), *ZoneID.ToString());
        return false;
    }

    // Mark the encounter as an ambush — enemies act before the party
    // (simulating a surprise dawn attack). BaseAmbushChance = 1.0 = guaranteed.
    // VEncounterManager applies this to VBattleManager during InitiateEncounter.
    EncounterData->BaseAmbushChance = 1.0f;

    // Spawn the encounter at the party's current world location.
    // Use FVector::ZeroVector if no protagonist is found (should not happen).
    FVector BattleCenter = FVector::ZeroVector;
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World)
    {
        for (TActorIterator<AVProtagonist> It(World); It; ++It)
        {
            if (*It) { BattleCenter = (*It)->GetActorLocation(); break; }
        }
    }

    CachedEncounterManager->InitiateEncounter(EncounterData, BattleCenter);

    // Grant a modest gold reward — looted supplies from the ambushers.
    GoldOut = FMath::RandRange(CampRestDawnGoldMin, CampRestDawnGoldMax);

    return true;
}
