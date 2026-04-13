// VCompanionObservationSystem.cpp
// Implementation of the companion world-observation selection and firing system.
//
// Phase 78 - Companion Relationships & Party Reactions

#include "Companions/VCompanionObservationSystem.h"
#include "Companions/VObservationData.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "Quests/VQuestManager.h"
#include "Core/VGameEventDispatcher.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"

// ── Subsystem lifecycle ───────────────────────────────────────────────────────

void UVCompanionObservationSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ObservationRegistry.Empty();
    FirstVisitedZones.Empty();
    FiredObservationAssetNames.Empty();
    CompanionLastObservationTime.Empty();
    LastKnownNullriftLevel.Empty();
    LastGlobalObservationTime = 0.0;

    // Bind to VGameEventDispatcher world events.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCompanionObservationSystem::Initialize — GameInstance null; observations will not fire."));
        return;
    }

    UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCompanionObservationSystem::Initialize — VGameEventDispatcher not found; observations will not fire."));
        return;
    }

    // IMPORTANT: all handler methods must have UFUNCTION() in the header.
    // Without UFUNCTION(), AddDynamic compiles but the callback never fires at runtime.
    Dispatcher->OnZoneTransitioned.AddDynamic(this,       &UVCompanionObservationSystem::HandleZoneTransitioned);
    Dispatcher->OnNullriftLevelChanged.AddDynamic(this,   &UVCompanionObservationSystem::HandleNullriftLevelChanged);
    Dispatcher->OnAnchorDestroyed.AddDynamic(this,        &UVCompanionObservationSystem::HandleAnchorDestroyed);
    Dispatcher->OnDayChanged.AddDynamic(this,             &UVCompanionObservationSystem::HandleDayChanged);

    UE_LOG(LogTemp, Log, TEXT("VCompanionObservationSystem: initialized and bound to 4 dispatcher delegates."));
}

void UVCompanionObservationSystem::Deinitialize()
{
    ObservationRegistry.Empty();
    FirstVisitedZones.Empty();
    FiredObservationAssetNames.Empty();
    CompanionLastObservationTime.Empty();
    LastKnownNullriftLevel.Empty();
    LastGlobalObservationTime = 0.0;

    Super::Deinitialize();
}

// ── Registration ──────────────────────────────────────────────────────────────

void UVCompanionObservationSystem::RegisterAllObservations(const TArray<UVObservationData*>& InObservations)
{
    ObservationRegistry.Empty();

    int32 ValidCount = 0;
    for (UVObservationData* Obs : InObservations)
    {
        if (!Obs)
        {
            UE_LOG(LogTemp, Warning, TEXT("VCompanionObservationSystem::RegisterAllObservations — null asset; skipping."));
            continue;
        }

        if (Obs->TriggerEvent == EVObservationTrigger::None)
        {
            UE_LOG(LogTemp, Warning, TEXT("VCompanionObservationSystem: skipping '%s' — TriggerEvent is None."),
                *Obs->GetFName().ToString());
            continue;
        }

        if (Obs->SpeakerID == NAME_None)
        {
            UE_LOG(LogTemp, Warning, TEXT("VCompanionObservationSystem: skipping '%s' — SpeakerID is NAME_None."),
                *Obs->GetFName().ToString());
            continue;
        }

        ObservationRegistry.FindOrAdd(Obs->TriggerEvent).Add(Obs);
        ++ValidCount;
    }

    UE_LOG(LogTemp, Log, TEXT("VCompanionObservationSystem: registered %d observations."), ValidCount);
}

// ── Manual Trigger ────────────────────────────────────────────────────────────

void UVCompanionObservationSystem::TriggerObservationCheck(EVObservationTrigger Trigger, FName ContextID)
{
    SelectAndFireObservation(Trigger, ContextID);
}

// ── Save / Load ───────────────────────────────────────────────────────────────

void UVCompanionObservationSystem::SaveFirstVisitedZones(TArray<FName>& OutZoneArray) const
{
    OutZoneArray.Empty();
    for (const FName& ZoneID : FirstVisitedZones)
    {
        OutZoneArray.Add(ZoneID);
    }
}

void UVCompanionObservationSystem::RestoreFirstVisitedZones(const TArray<FName>& InZoneArray)
{
    FirstVisitedZones.Empty();
    for (const FName& ZoneID : InZoneArray)
    {
        FirstVisitedZones.Add(ZoneID);
    }
    UE_LOG(LogTemp, Log, TEXT("VCompanionObservationSystem: restored %d first-visited zones."), FirstVisitedZones.Num());
}

void UVCompanionObservationSystem::ResetObservationHistory()
{
    FirstVisitedZones.Empty();
    FiredObservationAssetNames.Empty();
    CompanionLastObservationTime.Empty();
    LastKnownNullriftLevel.Empty();
    LastGlobalObservationTime = 0.0;
    UE_LOG(LogTemp, Log, TEXT("VCompanionObservationSystem: observation history reset (NG+)."));
}

// ── Dispatcher event handlers ─────────────────────────────────────────────────

void UVCompanionObservationSystem::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    // Check if this is the party's first time in this zone.
    const bool bIsFirstVisit = !FirstVisitedZones.Contains(NewZoneID);
    if (bIsFirstVisit)
    {
        // Add to the set BEFORE firing so designers can query "has party been here?" from Blueprint.
        FirstVisitedZones.Add(NewZoneID);
        SelectAndFireObservation(EVObservationTrigger::ZoneFirstVisit, NewZoneID);
    }
}

void UVCompanionObservationSystem::HandleNullriftLevelChanged(FName ZoneID, float NewLevel)
{
    // Fire NullriftZoneEntered when a zone crosses the 0.5 threshold going upward.
    // This prevents rapid-fire observations on minor fluctuations.
    const float* LastLevel = LastKnownNullriftLevel.Find(ZoneID);
    const float PreviousLevel = LastLevel ? *LastLevel : 0.0f;
    LastKnownNullriftLevel.FindOrAdd(ZoneID) = NewLevel;

    if (NewLevel >= 0.5f && PreviousLevel < 0.5f)
    {
        // Zone just crossed into significant corruption - fire the observation.
        SelectAndFireObservation(EVObservationTrigger::NullriftZoneEntered, ZoneID);
    }
}

void UVCompanionObservationSystem::HandleAnchorDestroyed(FName AnchorID)
{
    SelectAndFireObservation(EVObservationTrigger::AnchorDestroyed, AnchorID);
}

void UVCompanionObservationSystem::HandleDayChanged(int32 NewDayNumber)
{
    // Day/night transition observation. ContextID is not meaningful here.
    SelectAndFireObservation(EVObservationTrigger::DayNightTransition, NAME_None);
}

// ── Line selection ────────────────────────────────────────────────────────────

void UVCompanionObservationSystem::SelectAndFireObservation(EVObservationTrigger Trigger, FName ContextID)
{
    const double Now = FPlatformTime::Seconds();

    // ── Global cooldown check ──────────────────────────────────────────────────
    using namespace ValdruunConstants;
    const double GlobalCooldown = static_cast<double>(ObservationGlobalCooldownSeconds);
    if (Now - LastGlobalObservationTime < GlobalCooldown)
    {
        // Too soon after the last observation. Observations are not queued —
        // the moment passes and the companion stays quiet.
        return;
    }

    TArray<UVObservationData*> Eligible = GetEligibleObservations(Trigger, ContextID);
    if (Eligible.IsEmpty())
    {
        return;
    }

    UVObservationData* Selected = SelectByStalenesss(Eligible);
    if (!Selected)
    {
        return;
    }

    // ── Per-companion cooldown check ───────────────────────────────────────────
    const double* LastSpeakerTime = CompanionLastObservationTime.Find(Selected->SpeakerID);
    if (LastSpeakerTime && (Now - *LastSpeakerTime < GlobalCooldown))
    {
        // This companion observed too recently. Skip.
        return;
    }

    FireObservationLine(Selected, ContextID);
}

TArray<UVObservationData*> UVCompanionObservationSystem::GetEligibleObservations(
    EVObservationTrigger Trigger, FName ContextID)
{
    TArray<UVObservationData*> Eligible;

    const TArray<TObjectPtr<UVObservationData>>* ObsForTrigger = ObservationRegistry.Find(Trigger);
    if (!ObsForTrigger || ObsForTrigger->IsEmpty())
    {
        return Eligible;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return Eligible;
    }

    UVCompanionManager* CompanionMgr = GI->GetSubsystem<UVCompanionManager>();
    UVApprovalSystem*   ApprovalSys  = GI->GetSubsystem<UVApprovalSystem>();
    UVQuestManager*     QuestMgr     = GI->GetSubsystem<UVQuestManager>();

    for (const TObjectPtr<UVObservationData>& Obs : *ObsForTrigger)
    {
        if (!Obs)
        {
            continue;
        }

        // ── Gate 1: bFireOncePerPlaythrough ────────────────────────────────────
        if (Obs->bFireOncePerPlaythrough && HasObservationFired(Obs.Get()))
        {
            continue;
        }

        // ── Gate 2: Speaker in active party ───────────────────────────────────
        if (CompanionMgr && !CompanionMgr->IsCompanionActive(Obs->SpeakerID))
        {
            continue;
        }

        // ── Gate 3: Context filter ─────────────────────────────────────────────
        if (Obs->ContextFilter != NAME_None && Obs->ContextFilter != ContextID)
        {
            continue;
        }

        // ── Gate 4: Approval tier ──────────────────────────────────────────────
        if (ApprovalSys && Obs->MinApprovalTier != EVApprovalTier::Guarded)
        {
            if (!ApprovalSys->IsAtLeastTier(Obs->SpeakerID, Obs->MinApprovalTier))
            {
                continue;
            }
        }

        // ── Gate 5: Quest flag ─────────────────────────────────────────────────
        if (QuestMgr && Obs->RequiredQuestFlag != NAME_None)
        {
            if (QuestMgr->GetFlag(Obs->RequiredQuestFlag) == 0)
            {
                continue;
            }
        }

        Eligible.Add(Obs.Get());
    }

    return Eligible;
}

UVObservationData* UVCompanionObservationSystem::SelectByStalenesss(
    const TArray<UVObservationData*>& EligibleObservations)
{
    if (EligibleObservations.IsEmpty())
    {
        return nullptr;
    }

    // Find the speaker with the oldest (lowest) last-observation timestamp.
    TSet<FName> Speakers;
    for (const UVObservationData* Obs : EligibleObservations)
    {
        if (Obs)
        {
            Speakers.Add(Obs->SpeakerID);
        }
    }

    FName StalestSpeaker = NAME_None;
    double StalestTime = TNumericLimits<double>::Max();

    for (const FName& SpeakerID : Speakers)
    {
        const double* LastTime = CompanionLastObservationTime.Find(SpeakerID);
        const double SpeakerTime = LastTime ? *LastTime : 0.0;

        if (SpeakerTime < StalestTime)
        {
            StalestTime = SpeakerTime;
            StalestSpeaker = SpeakerID;
        }
    }

    if (StalestSpeaker == NAME_None)
    {
        return nullptr;
    }

    // Collect eligible observations by the stalest speaker.
    TArray<UVObservationData*> SpeakerObs;
    for (UVObservationData* Obs : EligibleObservations)
    {
        if (Obs && Obs->SpeakerID == StalestSpeaker)
        {
            SpeakerObs.Add(Obs);
        }
    }

    if (SpeakerObs.IsEmpty())
    {
        return nullptr;
    }

    const int32 RandomIndex = FMath::RandRange(0, SpeakerObs.Num() - 1);
    return SpeakerObs[RandomIndex];
}

void UVCompanionObservationSystem::FireObservationLine(UVObservationData* Selected, FName ContextID)
{
    if (!Selected)
    {
        return;
    }

    const double Now = FPlatformTime::Seconds();

    // Build the FVBanterLine struct (reusing the banter broadcast pipeline).
    FVBanterLine ObservationLine;
    ObservationLine.SpeakerID   = Selected->SpeakerID;
    ObservationLine.BanterText  = Selected->ObservationText;
    ObservationLine.VoiceLineID = Selected->VoiceLineID;
    ObservationLine.TriggerEvent = EVBanterTrigger::None; // Observations use their own trigger type.

    // Broadcast via VGameEventDispatcher.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
        if (Dispatcher)
        {
            Dispatcher->BroadcastObservationFired(ObservationLine);
        }
    }

    // Mark once-per-playthrough observations as fired.
    if (Selected->bFireOncePerPlaythrough)
    {
        FiredObservationAssetNames.Add(Selected->GetFName());
    }

    // Update cooldown timestamps.
    LastGlobalObservationTime = Now;
    CompanionLastObservationTime.FindOrAdd(Selected->SpeakerID) = Now;

    UE_LOG(LogTemp, Log,
        TEXT("VCompanionObservationSystem: fired observation by '%s' (trigger=%d, context='%s')."),
        *Selected->SpeakerID.ToString(),
        static_cast<uint8>(Selected->TriggerEvent),
        *ContextID.ToString());
}

bool UVCompanionObservationSystem::HasObservationFired(UVObservationData* Asset) const
{
    if (!Asset)
    {
        return false;
    }
    return FiredObservationAssetNames.Contains(Asset->GetFName());
}
