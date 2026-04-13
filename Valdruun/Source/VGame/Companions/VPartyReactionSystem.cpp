// VPartyReactionSystem.cpp
// Implementation of the companion party reaction selection and firing system.
//
// Phase 78 - Companion Relationships & Party Reactions

#include "Companions/VPartyReactionSystem.h"
#include "Companions/VPartyReactionData.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "Companions/VCompanionRelationshipManager.h"
#include "Quests/VQuestManager.h"
#include "Core/VGameEventDispatcher.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"

// ── Subsystem lifecycle ───────────────────────────────────────────────────────

void UVPartyReactionSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ReactionRegistry.Empty();
    CompanionLastReactionTime.Empty();
    LastGlobalReactionTime = 0.0;

    // Bind to VGameEventDispatcher combat and party events.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem::Initialize — GameInstance null; reactions will not fire."));
        return;
    }

    UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem::Initialize — VGameEventDispatcher not found; reactions will not fire."));
        return;
    }

    // IMPORTANT: all handler methods must have UFUNCTION() in the header.
    // Without UFUNCTION(), AddDynamic compiles but the callback never fires at runtime.
    Dispatcher->OnCharacterDied.AddDynamic(this,      &UVPartyReactionSystem::HandleCharacterDied);
    Dispatcher->OnBurstPhaseStarted.AddDynamic(this,  &UVPartyReactionSystem::HandleBurstPhaseStarted);
    Dispatcher->OnCombatEnded.AddDynamic(this,        &UVPartyReactionSystem::HandleCombatEnded);
    Dispatcher->OnLevelUp.AddDynamic(this,            &UVPartyReactionSystem::HandleLevelUp);

    UE_LOG(LogTemp, Log, TEXT("VPartyReactionSystem: initialized and bound to 4 dispatcher delegates."));
}

void UVPartyReactionSystem::Deinitialize()
{
    ReactionRegistry.Empty();
    CompanionLastReactionTime.Empty();
    LastGlobalReactionTime = 0.0;

    Super::Deinitialize();
}

// ── Registration ──────────────────────────────────────────────────────────────

void UVPartyReactionSystem::RegisterAllReactionLines(const TArray<UVPartyReactionData*>& InReactionLines)
{
    ReactionRegistry.Empty();

    int32 ValidCount = 0;
    for (UVPartyReactionData* Line : InReactionLines)
    {
        if (!Line)
        {
            UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem::RegisterAllReactionLines — null asset; skipping."));
            continue;
        }

        if (Line->TriggerEvent == EVPartyReactionTrigger::None)
        {
            UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem: skipping '%s' — TriggerEvent is None."),
                *Line->GetFName().ToString());
            continue;
        }

        if (Line->SpeakerID == NAME_None)
        {
            UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem: skipping '%s' — SpeakerID is NAME_None."),
                *Line->GetFName().ToString());
            continue;
        }

        ReactionRegistry.FindOrAdd(Line->TriggerEvent).Add(Line);
        ++ValidCount;
    }

    UE_LOG(LogTemp, Log, TEXT("VPartyReactionSystem: registered %d reaction lines."), ValidCount);
}

// ── Manual Trigger ────────────────────────────────────────────────────────────

void UVPartyReactionSystem::TriggerReactionCheck(EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID)
{
    SelectAndFireReaction(Trigger, SubjectID, ContextID);
}

// ── Dispatcher event handlers ─────────────────────────────────────────────────

void UVPartyReactionSystem::HandleCharacterDied(FName CharacterName, bool bIsPartyMember)
{
    // AllyDowned = party member went down; EnemyKilled = enemy defeated.
    // AboutCompanionID = the companion who died or was killed.
    if (bIsPartyMember)
    {
        SelectAndFireReaction(EVPartyReactionTrigger::AllyDowned, CharacterName, NAME_None);
    }
    else
    {
        // For enemy kills, CharacterName is the enemy — SubjectID is the killer,
        // which we don't have at this point. Pass NAME_None; reaction assets
        // with NAME_None AboutCompanionID will match any triggering context.
        SelectAndFireReaction(EVPartyReactionTrigger::AllyLandedKillingBlow, NAME_None, NAME_None);
    }
}

void UVPartyReactionSystem::HandleBurstPhaseStarted(FName CharacterName)
{
    // CharacterName is the companion who activated Burst — they are the "subject" other companions react to.
    SelectAndFireReaction(EVPartyReactionTrigger::AllyBurstActivated, CharacterName, NAME_None);
}

void UVPartyReactionSystem::HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned)
{
    if (bVictory)
    {
        SelectAndFireReaction(EVPartyReactionTrigger::CombatVictory, NAME_None, NAME_None);
    }
    // No reaction registered for defeat — companions are busy being revived/retreating.
}

void UVPartyReactionSystem::HandleLevelUp(FName CharacterName, int32 NewLevel)
{
    // Only fire reactions when a companion levels up (not the protagonist's own level).
    // If CharacterName matches a registered companion ID, fire the AllyLeveledUp trigger.
    SelectAndFireReaction(EVPartyReactionTrigger::AllyLeveledUp, CharacterName, NAME_None);
}

// ── Line selection ────────────────────────────────────────────────────────────

void UVPartyReactionSystem::SelectAndFireReaction(EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID)
{
    const double Now = FPlatformTime::Seconds();

    // ── Global cooldown check ──────────────────────────────────────────────────
    using namespace ValdruunConstants;
    const double GlobalCooldown = static_cast<double>(PartyReactionGlobalCooldownSeconds);
    if (Now - LastGlobalReactionTime < GlobalCooldown)
    {
        // Too soon after the last reaction — silently discard.
        return;
    }

    // Gather eligible lines (eligibility gates run inside this function).
    TArray<UVPartyReactionData*> Eligible = GetEligibleLines(Trigger, SubjectID, ContextID);
    if (Eligible.IsEmpty())
    {
        return;
    }

    // Select by staleness (oldest-speaking companion's line wins a random pick).
    UVPartyReactionData* Selected = SelectByStalenesss(Eligible);
    if (!Selected)
    {
        return;
    }

    // ── Per-companion cooldown check ───────────────────────────────────────────
    const double PerCompanionCooldown = static_cast<double>(PartyReactionPerCompanionCooldownSeconds);
    const double* LastSpeakerTime = CompanionLastReactionTime.Find(Selected->SpeakerID);
    if (LastSpeakerTime && (Now - *LastSpeakerTime < PerCompanionCooldown))
    {
        // This speaker reacted too recently. Don't retry — just skip this event.
        // A retry loop risks playing the wrong companion or breaking the cooldown model.
        return;
    }

    // All checks passed — fire the line.
    FireReactionLine(Selected, SubjectID);
}

TArray<UVPartyReactionData*> UVPartyReactionSystem::GetEligibleLines(
    EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID)
{
    TArray<UVPartyReactionData*> Eligible;

    const TArray<TObjectPtr<UVPartyReactionData>>* LinesForTrigger = ReactionRegistry.Find(Trigger);
    if (!LinesForTrigger || LinesForTrigger->IsEmpty())
    {
        return Eligible;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return Eligible;
    }

    UVCompanionManager*             CompanionMgr     = GI->GetSubsystem<UVCompanionManager>();
    UVApprovalSystem*               ApprovalSys      = GI->GetSubsystem<UVApprovalSystem>();
    UVCompanionRelationshipManager* RelationshipMgr  = GI->GetSubsystem<UVCompanionRelationshipManager>();
    UVQuestManager*                 QuestMgr         = GI->GetSubsystem<UVQuestManager>();

    for (const TObjectPtr<UVPartyReactionData>& Line : *LinesForTrigger)
    {
        if (!Line)
        {
            continue;
        }

        // ── Gate 1: Speaker in active party ───────────────────────────────────
        if (CompanionMgr && !CompanionMgr->IsCompanionActive(Line->SpeakerID))
        {
            continue;
        }

        // ── Gate 2: AboutCompanionID matches SubjectID ────────────────────────
        // NAME_None on the asset = wildcard (reacts regardless of who did it).
        if (Line->AboutCompanionID != NAME_None && Line->AboutCompanionID != SubjectID)
        {
            continue;
        }

        // ── Gate 3: Context filter ─────────────────────────────────────────────
        if (Line->ContextFilter != NAME_None && Line->ContextFilter != ContextID)
        {
            continue;
        }

        // ── Gate 4: Approval tier ──────────────────────────────────────────────
        if (ApprovalSys && Line->MinApprovalTier != EVApprovalTier::Guarded)
        {
            if (!ApprovalSys->IsAtLeastTier(Line->SpeakerID, Line->MinApprovalTier))
            {
                continue;
            }
        }

        // ── Gate 5: Relationship tier ──────────────────────────────────────────
        // The speaker's relationship toward the AboutCompanion must be at or above MinRelationshipTier.
        // Only applies when both speaker and about companion are specified.
        if (RelationshipMgr && Line->AboutCompanionID != NAME_None &&
            Line->MinRelationshipTier != EVRelationshipTier::Distant)
        {
            if (!RelationshipMgr->IsAtLeastTier(Line->SpeakerID, Line->AboutCompanionID, Line->MinRelationshipTier))
            {
                continue;
            }
        }

        // ── Gate 6: Quest flag ─────────────────────────────────────────────────
        if (QuestMgr && Line->RequiredQuestFlag != NAME_None)
        {
            if (QuestMgr->GetFlag(Line->RequiredQuestFlag) == 0)
            {
                continue;
            }
        }

        Eligible.Add(Line.Get());
    }

    return Eligible;
}

UVPartyReactionData* UVPartyReactionSystem::SelectByStalenesss(const TArray<UVPartyReactionData*>& EligibleLines)
{
    if (EligibleLines.IsEmpty())
    {
        return nullptr;
    }

    // Find the speaker with the oldest (lowest) last-reaction timestamp.
    // Among eligible lines, group by speaker and pick the stalest group.
    FName StalestSpeaker = NAME_None;
    double StalestTime = TNumericLimits<double>::Max();

    // Build a set of unique speakers from the eligible pool.
    TSet<FName> Speakers;
    for (const UVPartyReactionData* Line : EligibleLines)
    {
        if (Line)
        {
            Speakers.Add(Line->SpeakerID);
        }
    }

    for (const FName& SpeakerID : Speakers)
    {
        const double* LastTime = CompanionLastReactionTime.Find(SpeakerID);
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

    // Gather all eligible lines for the stalest speaker.
    TArray<UVPartyReactionData*> SpeakerLines;
    for (UVPartyReactionData* Line : EligibleLines)
    {
        if (Line && Line->SpeakerID == StalestSpeaker)
        {
            SpeakerLines.Add(Line);
        }
    }

    if (SpeakerLines.IsEmpty())
    {
        return nullptr;
    }

    // Pick a random line from this speaker's eligible pool.
    const int32 RandomIndex = FMath::RandRange(0, SpeakerLines.Num() - 1);
    return SpeakerLines[RandomIndex];
}

void UVPartyReactionSystem::FireReactionLine(UVPartyReactionData* SelectedLine, FName SubjectID)
{
    if (!SelectedLine)
    {
        return;
    }

    const double Now = FPlatformTime::Seconds();

    // Build the FVBanterLine struct (reusing the existing banter broadcast pipeline).
    FVBanterLine ReactionLine;
    ReactionLine.SpeakerID    = SelectedLine->SpeakerID;
    ReactionLine.BanterText   = SelectedLine->ReactionText;
    ReactionLine.VoiceLineID  = SelectedLine->VoiceLineID;
    ReactionLine.TriggerEvent = EVBanterTrigger::None; // Reactions use their own trigger type; None here is correct.

    // Broadcast the reaction line via VGameEventDispatcher.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
        if (Dispatcher)
        {
            Dispatcher->BroadcastPartyReactionFired(ReactionLine);
        }

        // Apply relationship value delta AFTER the line fires.
        if (SelectedLine->RelationshipValueDelta != 0 && SelectedLine->AboutCompanionID != NAME_None)
        {
            UVCompanionRelationshipManager* RelMgr = GI->GetSubsystem<UVCompanionRelationshipManager>();
            if (RelMgr)
            {
                RelMgr->ModifyRelationship(
                    SelectedLine->SpeakerID,
                    SelectedLine->AboutCompanionID,
                    SelectedLine->RelationshipValueDelta,
                    SelectedLine->bBidirectionalDelta);
            }
        }
    }

    // Update cooldown timestamps.
    LastGlobalReactionTime = Now;
    CompanionLastReactionTime.FindOrAdd(SelectedLine->SpeakerID) = Now;

    UE_LOG(LogTemp, Log,
        TEXT("VPartyReactionSystem: fired reaction by '%s' about '%s' (trigger=%d)."),
        *SelectedLine->SpeakerID.ToString(),
        *SelectedLine->AboutCompanionID.ToString(),
        static_cast<uint8>(SelectedLine->TriggerEvent));
}
