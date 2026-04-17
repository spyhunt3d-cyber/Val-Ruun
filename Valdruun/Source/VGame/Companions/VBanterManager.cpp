// VBanterManager.cpp
// Implementation of the companion banter selection and queueing system.
//
// Phase 74 — Combat Banter & World Reactivity

#include "Companions/VBanterManager.h"
#include "Companions/VCompanionManager.h"   // IsCompanionActive()
#include "Companions/VApprovalSystem.h"     // IsAtLeastTier()
#include "Quests/VQuestManager.h"           // GetFlag()
#include "Core/VGameEventDispatcher.h"      // 20 delegates
#include "VGameFlowManager.h"               // GetCurrentFlowState()
#include "VGameConstants.h"                 // BanterGlobal/Combat/PerCompanion/LineCooldown
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"

// ── USubsystem lifecycle ──────────────────────────────────────────────────────

void UVBanterManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Find VGameEventDispatcher and bind to the 8 delegates that generate banter.
    // The dispatcher is a GameInstanceSubsystem — it should already be initialized
    // before this manager because subsystems initialize in registration order.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::Initialize — GameInstance null; banter will not fire."));
        return;
    }

    UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::Initialize — VGameEventDispatcher not found; banter will not fire."));
        return;
    }

    // Bind all 8 event handlers.
    // IMPORTANT: all handler methods must have UFUNCTION() in the header.
    // Without it, AddDynamic compiles silently but the callback never fires at runtime.
    Dispatcher->OnCharacterDied.AddDynamic(this,     &UVBanterManager::HandleCharacterDied);
    Dispatcher->OnBurstPhaseStarted.AddDynamic(this, &UVBanterManager::HandleBurstPhaseStarted);
    Dispatcher->OnCombatEnded.AddDynamic(this,       &UVBanterManager::HandleCombatEnded);
    Dispatcher->OnZoneTransitioned.AddDynamic(this,  &UVBanterManager::HandleZoneTransitioned);
    Dispatcher->OnAnchorDestroyed.AddDynamic(this,   &UVBanterManager::HandleAnchorDestroyed);
    Dispatcher->OnNullriftLevelChanged.AddDynamic(this, &UVBanterManager::HandleNullriftLevelChanged);
    Dispatcher->OnChapterAnnounced.AddDynamic(this,  &UVBanterManager::HandleChapterAnnounced);
    Dispatcher->OnLevelUp.AddDynamic(this,           &UVBanterManager::HandleLevelUp);

    UE_LOG(LogTemp, Log, TEXT("VBanterManager: initialized and bound to 8 dispatcher delegates."));
}

void UVBanterManager::Deinitialize()
{
    // Clear all runtime state so nothing leaks into the next session.
    BanterRegistry.Empty();
    CompanionLastBanterTime.Empty();
    LineLastPlayedTime.Empty();
    BanterQueue.Empty();
    NullriftWarnedZones.Empty();
    bBanterActive = false;
    ActiveLineTrigger = EVBanterTrigger::None;
    GlobalLastBanterTime = 0.0;

    Super::Deinitialize();
}

// ── Registration ──────────────────────────────────────────────────────────────

void UVBanterManager::RegisterBanterLine(UVBanterData* BanterData)
{
    // Guard: null asset
    if (!BanterData)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::RegisterBanterLine — null DataAsset passed; skipping."));
        return;
    }

    // Guard: must have a speaker
    if (BanterData->SpeakerID.IsNone())
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::RegisterBanterLine — asset '%s' has no SpeakerID; skipping."),
            *BanterData->GetName());
        return;
    }

    // Guard: must have a valid trigger
    if (BanterData->TriggerEvent == EVBanterTrigger::None)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::RegisterBanterLine — asset '%s' has TriggerEvent::None; skipping."),
            *BanterData->GetName());
        return;
    }

    // Guard: prevent duplicate registration of the exact same pointer
    TArray<TObjectPtr<UVBanterData>>& Bucket = BanterRegistry.FindOrAdd(BanterData->TriggerEvent);
    if (Bucket.Contains(BanterData))
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::RegisterBanterLine — '%s' already registered; skipping duplicate."),
            *BanterData->GetName());
        return;
    }

    Bucket.Add(BanterData);
}

void UVBanterManager::RegisterAllBanterLines(const TArray<UVBanterData*>& AllLines)
{
    for (UVBanterData* Line : AllLines)
    {
        RegisterBanterLine(Line);
    }
}

// ── Ambient NPC one-liners ─────────────────────────────────────────────────────

void UVBanterManager::TriggerAmbientLine(FVBanterLine Line)
{
    // The ambient bank component has already done flag/cooldown gating.
    // Ambient lines are lowest priority — fire only if nothing is active.
    // We don't queue them because the BanterQueue holds UVBanterData* pointers
    // (registered assets), not FVBanterLine structs. Rather than re-architecting
    // the queue, ambient lines simply fire when the channel is clear.
    // A player who talks to an NPC mid-banter will see the line on the next interaction.

    if (bBanterActive)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("VBanterManager: ambient line from '%s' discarded — banter already active."),
            *Line.SpeakerID.ToString());
        return;
    }

    bBanterActive = true;
    ActiveLineTrigger = EVBanterTrigger::None;

    UE_LOG(LogTemp, Log, TEXT("VBanterManager: firing ambient line — Speaker='%s' Voice='%s'"),
        *Line.SpeakerID.ToString(),
        *Line.VoiceLineID.ToString());

    OnBanterLineReady.Broadcast(Line);
}

// ── Dismiss ───────────────────────────────────────────────────────────────────

void UVBanterManager::DismissBanter()
{
    if (!bBanterActive)
    {
        return; // Nothing to dismiss — silent no-op
    }

    bBanterActive = false;
    ActiveLineTrigger = EVBanterTrigger::None;
    OnBanterLineDismissed.Broadcast();

    // Process the next queued line, if any.
    TryDequeueNext();
}

// ── NG+ reset ─────────────────────────────────────────────────────────────────

void UVBanterManager::NotifyNewGamePlus()
{
    // Reset all cooldown tracking so NG+ starts fresh with no line suppression.
    CompanionLastBanterTime.Empty();
    LineLastPlayedTime.Empty();
    GlobalLastBanterTime = 0.0;
    NullriftWarnedZones.Empty();
    BanterQueue.Empty();
    bBanterActive = false;
    ActiveLineTrigger = EVBanterTrigger::None;

    UE_LOG(LogTemp, Log, TEXT("VBanterManager: all banter cooldowns reset for New Game Plus."));
}

// ── VGameEventDispatcher handlers ────────────────────────────────────────────

void UVBanterManager::HandleCharacterDied(FName CharacterID, bool bIsPartyMember)
{
    // Map to either EnemyKilled (enemy died) or AllyDowned (party member died).
    if (bIsPartyMember)
    {
        TriggerBanter(EVBanterTrigger::AllyDowned, CharacterID);
    }
    else
    {
        // No useful context ID for a generic enemy kill — NAME_None matches any line.
        TriggerBanter(EVBanterTrigger::EnemyKilled);
    }
}

void UVBanterManager::HandleBurstPhaseStarted(FName CharacterID)
{
    // The dispatcher fires this when any character enters Burst Phase.
    // Banter should react regardless of which character burst; no context ID needed.
    TriggerBanter(EVBanterTrigger::BurstActivated, CharacterID);
}

void UVBanterManager::HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned)
{
    // Only fire CombatVictory banter — no banter for defeat (game over screen handles that mood).
    if (bVictory)
    {
        TriggerBanter(EVBanterTrigger::CombatVictory);
    }
}

void UVBanterManager::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    // Use the new zone ID as context so designers can write zone-specific arrival lines.
    TriggerBanter(EVBanterTrigger::ZoneEntered, NewZoneID);
}

void UVBanterManager::HandleAnchorDestroyed(FName AnchorID)
{
    // Pass anchor ID as context for anchor-specific banter lines.
    TriggerBanter(EVBanterTrigger::AnchorDestroyed, AnchorID);
}

void UVBanterManager::HandleNullriftLevelChanged(FName ZoneID, float NewLevel)
{
    // Debounce: only warn once per zone per escalation event.
    // A zone is removed from the warned set when it drops below 0.5,
    // allowing the warning to fire again if Nullrift re-escalates later.
    //
    // IMPORTANT — NullriftWarnedZones is a member UPROPERTY, not a local static.
    // A local static would persist across sessions and could not be cleared on
    // NG+ reset or Deinitialize(). Member variable is the correct pattern.
    if (NewLevel >= 0.5f && !NullriftWarnedZones.Contains(ZoneID))
    {
        NullriftWarnedZones.Add(ZoneID);
        TriggerBanter(EVBanterTrigger::NullriftWarning, ZoneID);
    }
    else if (NewLevel < 0.5f)
    {
        // Level dropped back below threshold — allow warning to fire again if it rises.
        NullriftWarnedZones.Remove(ZoneID);
    }
}

void UVBanterManager::HandleChapterAnnounced(int32 ChapterIndex)
{
    // Build a context ID like "Chapter_0" through "Chapter_9" so designers can
    // write chapter-specific commentary (e.g. banter for the Finale announcement).
    FName ContextID = *FString::Printf(TEXT("Chapter_%d"), ChapterIndex);
    TriggerBanter(EVBanterTrigger::ChapterAnnounced, ContextID);
}

void UVBanterManager::HandleLevelUp(FName CharacterID, int32 NewLevel)
{
    // Only fire LevelUp banter for the protagonist.
    // Companion XP grants also fire OnLevelUp but companions don't comment on
    // their own leveling — that would feel self-congratulatory and out of tone.
    //
    // Detection: compare CharacterID against the player pawn's actor name.
    UGameInstance* GI = GetGameInstance();
    if (!GI) return;

    UWorld* World = GI->GetWorld();
    if (!World) return;

    APlayerController* PC = World->GetFirstPlayerController();
    if (!PC || !PC->GetPawn()) return;

    // Use the pawn's actor name as a rough match. In Valdruun the protagonist pawn
    // is always AVProtagonist — if CharacterID doesn't match, it's a companion.
    // This comparison is name-based and may miss edge cases (renamed pawns).
    // A more robust option would be to cast PC->GetPawn() to AVProtagonist and check
    // that CharacterID matches AVBaseCharacter::CharacterName, but that requires
    // including VProtagonist.h — avoided here to keep the dependency tree shallow.
    if (CharacterID == FName(*PC->GetPawn()->GetActorLabel()))
    {
        TriggerBanter(EVBanterTrigger::LevelUp);
    }
}

// ── Core selection pipeline ───────────────────────────────────────────────────

void UVBanterManager::TriggerBanter(EVBanterTrigger Trigger, FName ContextID)
{
    // ── Global cooldown gate ──────────────────────────────────────────────────
    // Use combat or exploration cooldown depending on current game state.
    const double Now = GetCurrentTime();
    const float GlobalCooldown = IsInCombat()
        ? ValdruunConstants::BanterCombatCooldownSeconds
        : ValdruunConstants::BanterGlobalCooldownSeconds;

    if ((Now - GlobalLastBanterTime) < static_cast<double>(GlobalCooldown))
    {
        UE_LOG(LogTemp, VeryVerbose, TEXT("VBanterManager: TriggerBanter(%s) suppressed by global cooldown (%.1fs remaining)."),
            *UEnum::GetValueAsString(Trigger),
            static_cast<float>(GlobalCooldown - (Now - GlobalLastBanterTime)));
        return;
    }

    // ── Line selection ────────────────────────────────────────────────────────
    TArray<UVBanterData*> Eligible = GetEligibleLines(Trigger, ContextID);
    if (Eligible.IsEmpty())
    {
        UE_LOG(LogTemp, VeryVerbose, TEXT("VBanterManager: no eligible lines for trigger '%s' (context '%s')."),
            *UEnum::GetValueAsString(Trigger), *ContextID.ToString());
        return;
    }

    UVBanterData* Selected = SelectLine(Eligible);
    if (!Selected)
    {
        return; // Should not happen if Eligible is non-empty, but guard anyway
    }

    FireOrEnqueue(Selected, Trigger);
}

TArray<UVBanterData*> UVBanterManager::GetEligibleLines(EVBanterTrigger Trigger, FName ContextID) const
{
    TArray<UVBanterData*> Result;

    // No lines registered for this trigger at all
    const TArray<TObjectPtr<UVBanterData>>* Bucket = BanterRegistry.Find(Trigger);
    if (!Bucket || Bucket->IsEmpty())
    {
        return Result;
    }

    // Grab subsystem refs for eligibility checks
    UGameInstance* GI = GetGameInstance();
    if (!GI) return Result;

    UVCompanionManager* CompMgr = GI->GetSubsystem<UVCompanionManager>();
    UVApprovalSystem*   ApprSys = GI->GetSubsystem<UVApprovalSystem>();
    UVQuestManager*     QuestMgr = GI->GetSubsystem<UVQuestManager>();

    const double Now = GetCurrentTime();

    for (const TObjectPtr<UVBanterData>& LinePtr : *Bucket)
    {
        UVBanterData* Line = LinePtr.Get();
        if (!Line) continue; // Pointer was GC-collected — skip

        // ── Gate 1: active party membership ──────────────────────────────────
        // The companion must currently be in the active party (not benched).
        if (CompMgr && !CompMgr->IsCompanionActive(Line->SpeakerID))
        {
            continue;
        }

        // ── Gate 2: approval tier ─────────────────────────────────────────────
        // The companion must meet or exceed the line's minimum tier.
        if (ApprSys && !ApprSys->IsAtLeastTier(Line->SpeakerID, Line->MinApprovalTier))
        {
            continue;
        }

        // ── Gate 3: context filter ────────────────────────────────────────────
        // NAME_None on the line means it fires regardless of context.
        // A non-None filter must match the incoming ContextID exactly.
        if (!Line->ContextFilter.IsNone() && Line->ContextFilter != ContextID)
        {
            continue;
        }

        // ── Gate 4: quest flag ────────────────────────────────────────────────
        // RequiredQuestFlag == NAME_None means no flag is required.
        if (!Line->RequiredQuestFlag.IsNone())
        {
            if (!QuestMgr || QuestMgr->GetFlag(Line->RequiredQuestFlag) == 0)
            {
                continue;
            }
        }

        // ── Gate 5: per-line cooldown ─────────────────────────────────────────
        const double LineLastPlayed = LineLastPlayedTime.FindRef(Line->GetFName());
        const float  LineCooldown = (Line->LineCooldownSeconds > 0.0f)
            ? Line->LineCooldownSeconds
            : ValdruunConstants::BanterLineCooldownSeconds;

        if ((Now - LineLastPlayed) < static_cast<double>(LineCooldown))
        {
            continue;
        }

        // ── Gate 6: per-companion cooldown ────────────────────────────────────
        const double CompLastSpoken = CompanionLastBanterTime.FindRef(Line->SpeakerID);
        if ((Now - CompLastSpoken) < static_cast<double>(ValdruunConstants::BanterPerCompanionCooldownSeconds))
        {
            continue;
        }

        // All 6 gates passed — this line is eligible
        Result.Add(Line);
    }

    return Result;
}

UVBanterData* UVBanterManager::SelectLine(const TArray<UVBanterData*>& EligibleLines) const
{
    if (EligibleLines.IsEmpty())
    {
        return nullptr;
    }

    // ── Staleness grouping ────────────────────────────────────────────────────
    // Group eligible lines by SpeakerID, then pick the speaker whose last banter
    // time is furthest in the past (most "stale"). Among that speaker's lines,
    // pick at random.
    //
    // This ensures conversation feels balanced — no one companion monopolises all
    // banter just because they have the most lines registered.

    // Build speaker → lines map from the eligible list
    TMap<FName, TArray<UVBanterData*>> Byspeaker;
    for (UVBanterData* Line : EligibleLines)
    {
        Byspeaker.FindOrAdd(Line->SpeakerID).Add(Line);
    }

    // Find the speaker with the oldest CompanionLastBanterTime (most stale)
    FName StalestSpeaker;
    double OldestTime = TNumericLimits<double>::Max();

    for (const auto& Pair : Byspeaker)
    {
        const double LastTime = CompanionLastBanterTime.FindRef(Pair.Key);
        if (LastTime < OldestTime)
        {
            OldestTime     = LastTime;
            StalestSpeaker = Pair.Key;
        }
    }

    if (StalestSpeaker.IsNone())
    {
        // Fallback: no speaker found — pick the first eligible line
        return EligibleLines[0];
    }

    // Pick a random line from the stalest speaker's eligible pool
    const TArray<UVBanterData*>& SpeakerLines = Byspeaker[StalestSpeaker];
    const int32 PickIndex = FMath::RandRange(0, SpeakerLines.Num() - 1);
    return SpeakerLines[PickIndex];
}

void UVBanterManager::FireOrEnqueue(UVBanterData* Selected, EVBanterTrigger Trigger)
{
    if (!bBanterActive)
    {
        // No line currently showing — fire immediately
        FireLine(Selected, Trigger);
    }
    else if (BanterQueue.Num() < ValdruunConstants::BanterQueueMaxDepth)
    {
        // A line is showing but there is queue room — buffer this one
        BanterQueue.Add(Selected);
        UE_LOG(LogTemp, VeryVerbose, TEXT("VBanterManager: enqueued '%s' (queue depth: %d)."),
            *Selected->GetName(), BanterQueue.Num());
    }
    else
    {
        // Queue full — silently discard the line
        UE_LOG(LogTemp, VeryVerbose, TEXT("VBanterManager: discarded '%s' — queue full (depth %d)."),
            *Selected->GetName(), BanterQueue.Num());
    }
}

void UVBanterManager::FireLine(UVBanterData* Line, EVBanterTrigger Trigger)
{
    if (!Line)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::FireLine — null line pointer; skipping."));
        return;
    }

    // Update all cooldown timestamps
    const double Now = GetCurrentTime();
    GlobalLastBanterTime = Now;
    CompanionLastBanterTime.Add(Line->SpeakerID, Now);
    LineLastPlayedTime.Add(Line->GetFName(), Now);

    // Set active state
    bBanterActive = true;
    ActiveLineTrigger = Trigger;

    // Build the broadcast struct — decouples Blueprint from DataAsset lifecycle
    FVBanterLine BroadcastLine;
    BroadcastLine.SpeakerID    = Line->SpeakerID;
    BroadcastLine.BanterText   = Line->BanterText;
    BroadcastLine.VoiceLineID  = Line->VoiceLineID;
    BroadcastLine.TriggerEvent = Trigger;

    UE_LOG(LogTemp, Log, TEXT("VBanterManager: firing banter — Speaker='%s' Trigger='%s' Voice='%s'"),
        *Line->SpeakerID.ToString(),
        *UEnum::GetValueAsString(Trigger),
        *Line->VoiceLineID.ToString());

    OnBanterLineReady.Broadcast(BroadcastLine);
}

void UVBanterManager::TryDequeueNext()
{
    if (BanterQueue.IsEmpty())
    {
        return; // Nothing queued — done
    }

    // Pop the front of the queue (FIFO order)
    TObjectPtr<UVBanterData> NextLine = BanterQueue[0];
    BanterQueue.RemoveAt(0);

    if (!NextLine.Get())
    {
        UE_LOG(LogTemp, Warning, TEXT("VBanterManager::TryDequeueNext — queued line was GC-collected; skipping."));
        TryDequeueNext(); // Try the next one recursively (max 2 depth, no stack risk)
        return;
    }

    // Fire the dequeued line. Use the stored trigger from when it was enqueued.
    // Since we didn't store per-queued-entry triggers (keeps struct simple), use None.
    // Blueprint can use SpeakerID/BanterText to style regardless of trigger.
    FireLine(NextLine.Get(), EVBanterTrigger::None);
}

// ── Helpers ───────────────────────────────────────────────────────────────────

double UVBanterManager::GetCurrentTime() const
{
    // Prefer World->GetTimeSeconds() for gameplay-relative time.
    // Fall back to wall-clock if World is unavailable (between level loads).
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UWorld* World = GI->GetWorld())
        {
            return static_cast<double>(World->GetTimeSeconds());
        }
    }
    return FPlatformTime::Seconds();
}

bool UVBanterManager::IsInCombat() const
{
    // VGameFlowManager is the authority on the current flow state.
    // It lives on the GameMode, which requires a World to access.
    UGameInstance* GI = GetGameInstance();
    if (!GI) return false;

    UWorld* World = GI->GetWorld();
    if (!World) return false;

    AGameModeBase* GM = World->GetAuthGameMode();
    if (!GM) return false;

    // VValdruunGameMode has a VGameFlowManager member that tracks flow state.
    // We cast to access it. If the game mode isn't the expected type, return false
    // (treat as exploration — longer cooldown is the safer fallback).
    UVGameFlowManager* FlowMgr = Cast<UVGameFlowManager>(GM);
    if (!FlowMgr) return false;

    return FlowMgr->GetCurrentFlowState() == EVGameFlowState::Combat;
}
