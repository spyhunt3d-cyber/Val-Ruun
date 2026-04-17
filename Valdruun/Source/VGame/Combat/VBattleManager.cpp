// VBattleManager.cpp
// Phase 86 — VBattleManager: ATB Combat Orchestrator

#include "VBattleManager.h"
#include "VGameConstants.h"

// Combat subsystems
#include "Combat/VCombatComponent.h"
#include "Combat/VMomentumGauge.h"
#include "Combat/VChainReactionSystem.h"
#include "Combat/VTurnInterruptSystem.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VBreakSystem.h"

// Character types
#include "Characters/VBaseCharacter.h"
#include "Characters/VProtagonist.h"
#include "Characters/VCompanion.h"

// Subsystems this manager coordinates
#include "Spawning/VEncounterManager.h"
#include "Spawning/VEncounterData.h"
#include "Core/VGameEventDispatcher.h"
#include "VGameFlowManager.h"
#include "Items/VLootManager.h"
#include "Progression/VExperienceManager.h"
#include "Companions/VCompanionManager.h"

// Phase 93 integration — boss dialogue, camera, True Ending check
#include "AI/VBossCharacter.h"          // PlayDefeatDialogue, BossDialogueData
#include "Dialogue/VBossDialogueData.h" // UVBossDialogueData::BossID (VBossCharacter.h only forward-declares it)
#include "Camera/VCameraManager.h"     // NotifyCombatStarted, NotifyBossEncounterStarted
#include "Quests/VQuestManager.h"      // GetFlag for NoxvaelDossier_Delivered

// UE5 engine
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"


// ─────────────────────────────────────────────────────────────────────────────
// Subsystem lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Ensure encounter manager, flow manager, and event dispatcher are all
    // initialized before we try to bind to their delegates.
    Collection.InitializeDependency<UVEncounterManager>();
    Collection.InitializeDependency<UVGameEventDispatcher>();
    Collection.InitializeDependency<UVGameFlowManager>();
    Collection.InitializeDependency<UVLootManager>();
    Collection.InitializeDependency<UVExperienceManager>();

    // Cache subsystem references once rather than looking them up per-encounter.
    UGameInstance* GI = GetGameInstance();
    CachedEncounterManager = GI->GetSubsystem<UVEncounterManager>();
    CachedEventDispatcher  = GI->GetSubsystem<UVGameEventDispatcher>();
    CachedFlowManager      = GI->GetSubsystem<UVGameFlowManager>();
    CachedLootManager      = GI->GetSubsystem<UVLootManager>();
    CachedExpManager       = GI->GetSubsystem<UVExperienceManager>();

    if (!CachedEncounterManager)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VBattleManager: VEncounterManager not found — combat cannot start."));
        return;
    }

    // Bind to the encounter gate delegate. The battle starts here.
    CachedEncounterManager->OnEncounterInitiated.AddDynamic(
        this, &UVBattleManager::HandleEncounterInitiated);

    // Create the two permanent combat component instances.
    // These persist across all encounters — they are reset each InitiateCombat().
    MomentumGauge = NewObject<UVMomentumGauge>(this);
    ChainSystem   = NewObject<UVChainReactionSystem>(this);

    // Bind the chain detected delegate so momentum and Blueprint VFX fire
    // automatically whenever VChainReactionSystem::RecordSkillEvent() finds a match.
    ChainSystem->OnChainReactionDetected.AddDynamic(
        this, &UVBattleManager::HandleChainDetected);

    UE_LOG(LogTemp, Log, TEXT("VBattleManager: Initialized — ATB orchestrator ready."));
}

void UVBattleManager::Deinitialize()
{
    // If a battle is still running (e.g. editor PIE stop mid-combat),
    // end it cleanly so VEncounterManager does not remain in a pending state.
    if (CurrentBattleState != EVBattleState::Idle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBattleManager: Deinitializing while battle in progress — force-ending combat."));
        ClearCombatState();
    }

    if (CachedEncounterManager)
    {
        CachedEncounterManager->OnEncounterInitiated.RemoveDynamic(
            this, &UVBattleManager::HandleEncounterInitiated);
    }

    if (ChainSystem)
    {
        ChainSystem->OnChainReactionDetected.RemoveDynamic(
            this, &UVBattleManager::HandleChainDetected);
    }

    Super::Deinitialize();
}


// ─────────────────────────────────────────────────────────────────────────────
// Encounter entry point
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::HandleEncounterInitiated(UVEncounterData* EncounterData,
                                               FVector          BattleCenter,
                                               float            AmbushChance)
{
    if (!EncounterData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VBattleManager: HandleEncounterInitiated received null EncounterData — aborting."));
        return;
    }

    if (CurrentBattleState != EVBattleState::Idle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBattleManager: Encounter initiated while battle already active (state=%d). Ignoring."),
            static_cast<int32>(CurrentBattleState));
        return;
    }

    // Pack encounter parameters into a struct for InitiateCombat() so the
    // delegate signature stays clean.
    FVCombatInitParams Params;
    Params.EncounterData      = EncounterData;
    Params.BattleCenter       = BattleCenter;
    Params.AmbushChance       = AmbushChance;
    Params.bIsBossEncounter   = EncounterData->bIsBossEncounter;

    InitiateCombat(Params);
}


// ─────────────────────────────────────────────────────────────────────────────
// Combat initialization
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::InitiateCombat(const FVCombatInitParams& Params)
{
    SetBattleState(EVBattleState::Initializing);

    bCurrentEncounterIsBoss = Params.bIsBossEncounter;
    CurrentRound = 0;

    // ── Step 1: Collect party members ────────────────────────────────────────
    // Walk actors in the world to find the protagonist and active companions.
    // VCompanionManager tracks the active party — use it rather than iterating
    // all actors directly, so inactive companions are excluded.
    AllCombatants.Reset(ValdruunConstants::BattleManagerMaxCombatants);

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("VBattleManager: GetWorld() returned null in InitiateCombat."));
        return;
    }

    // Find protagonist — there is only one AVProtagonist in a level.
    for (TActorIterator<AVProtagonist> It(World); It; ++It)
    {
        AllCombatants.Add(*It);
        break; // Only one protagonist
    }

    // Find active companion actors — VCompanionManager knows which are in the party.
    UVCompanionManager* CompMgr = GetGameInstance()->GetSubsystem<UVCompanionManager>();
    if (CompMgr)
    {
        TArray<FName> ActiveParty = CompMgr->GetActiveParty();
        for (TActorIterator<AVCompanion> It(World); It; ++It)
        {
            AVCompanion* C = *It;
            if (ActiveParty.Contains(C->CompanionID))
            {
                AllCombatants.Add(C);
            }
        }
    }

    // ── Step 2: Collect spawned enemy actors ──────────────────────────────────
    // VEncounterManager's blueprint side is expected to have spawned enemy actors
    // into the level before OnEncounterInitiated fired. We find them by tag.
    // Enemies spawned for this encounter must have the "CombatEnemy" actor tag.
    for (TActorIterator<AVBaseCharacter> It(World); It; ++It)
    {
        AVBaseCharacter* Char = *It;
        if (Char && Char->ActorHasTag(FName("CombatEnemy")) && !AllCombatants.Contains(Char))
        {
            AllCombatants.Add(Char);
        }
    }

    if (AllCombatants.IsEmpty())
    {
        UE_LOG(LogTemp, Error,
            TEXT("VBattleManager: No combatants found — cannot start battle."));
        ClearCombatState();
        return;
    }

    // ── Step 3: Build TurnQueue as weak pointer array ─────────────────────────
    TArray<TWeakObjectPtr<AVBaseCharacter>> WeakCombatants;
    WeakCombatants.Reserve(AllCombatants.Num());
    for (AVBaseCharacter* C : AllCombatants)
    {
        WeakCombatants.Add(C);
    }

    // ── Step 4: Set the shared TurnQueue on all VCombatComponents ─────────────
    // VCombatComponent::SetTurnQueue() assigns the shared array and the canonical
    // component performs the SPD sort. All others mirror the same array reference.
    UVCombatComponent* FirstComp = nullptr;
    for (AVBaseCharacter* C : AllCombatants)
    {
        UVCombatComponent* Comp = C->FindComponentByClass<UVCombatComponent>();
        if (Comp)
        {
            Comp->SetTurnQueue(WeakCombatants);
            if (!FirstComp)
            {
                FirstComp = Comp; // Protagonist's component is canonical
            }
        }
    }

    if (!FirstComp)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VBattleManager: No VCombatComponent found on any combatant — aborting."));
        ClearCombatState();
        return;
    }

    CanonicalCombatComponent = FirstComp;

    // ── Step 5: Sort by SPD ───────────────────────────────────────────────────
    FirstComp->SortTurnQueueBySPD();

    // ── Step 6: Distribute MomentumGauge to party VCombatComponents ──────────
    MomentumGauge->ResetForNewBattle();
    for (AVBaseCharacter* C : AllCombatants)
    {
        // Only party members share the gauge — enemies do not use momentum.
        if (!C->ActorHasTag(FName("CombatEnemy")))
        {
            if (UVCombatComponent* Comp = C->FindComponentByClass<UVCombatComponent>())
            {
                Comp->SetMomentumGauge(MomentumGauge);
            }
        }
    }

    // ── Step 7: Reset VChainReactionSystem ────────────────────────────────────
    ChainSystem->ClearAllPatterns();
    // Chain patterns are data-driven — Blueprint or the DataTable registry populates
    // them after this point by calling ChainSystem->RegisterPattern().
    // (Phase 48 DataTable integration handles this in a post-init Blueprint event.)

    // ── Step 8: Initialize VTurnInterruptSystem ───────────────────────────────
    InterruptSystem = NewObject<UVTurnInterruptSystem>(this);
    InterruptSystem->Initialize(FirstComp);

    // ── Step 9: Bind OnTurnEnded on all combatants ───────────────────────────
    for (AVBaseCharacter* C : AllCombatants)
    {
        if (UVCombatComponent* Comp = C->FindComponentByClass<UVCombatComponent>())
        {
            Comp->OnTurnEnded.AddDynamic(this, &UVBattleManager::HandleTurnEnded);
        }
    }

    // ── Step 10: Broadcast TurnQueue for VTurnOrderWidget ────────────────────
    TArray<AVBaseCharacter*> SortedForWidget;
    SortedForWidget.Reserve(AllCombatants.Num());
    for (const TWeakObjectPtr<AVBaseCharacter>& W : FirstComp->TurnQueue)
    {
        if (W.IsValid())
        {
            SortedForWidget.Add(W.Get());
        }
    }
    OnTurnQueueUpdated.Broadcast(SortedForWidget);

    // Flow state is managed by Blueprint via OnCombatStarted — no C++ call needed here.

    // ── Step 12: Broadcast global combat started event ───────────────────────
    if (CachedEventDispatcher && !AllCombatants.IsEmpty())
    {
        const FName FirstEnemyName = AllCombatants.Last() ?
            FName(*AllCombatants.Last()->GetName()) : NAME_None;
        CachedEventDispatcher->BroadcastCombatStarted(FirstEnemyName, bCurrentEncounterIsBoss);
    }

    UE_LOG(LogTemp, Log,
        TEXT("VBattleManager: Combat started — %d combatants, boss=%s."),
        AllCombatants.Num(),
        bCurrentEncounterIsBoss ? TEXT("true") : TEXT("false"));

    // ── Step 12b: Identify boss actor and trigger camera transition ───────────
    // Scan AllCombatants for any AVBossCharacter so EndCombat can fire boss VO.
    // VBossCharacter is a subclass of AVBaseCharacter — Cast<> is safe here.
    BattleBossActor.Reset();
    for (AVBaseCharacter* C : AllCombatants)
    {
        if (AVBossCharacter* Boss = Cast<AVBossCharacter>(C))
        {
            BattleBossActor = Boss;
            break;
        }
    }

    // Notify VCameraManager to transition from exploration to combat framing.
    // VCameraManager is a level actor (not a subsystem) — find it via TActorIterator.
    for (TActorIterator<AVCameraManager> It(World); It; ++It)
    {
        (*It)->NotifyCombatStarted(Params.BattleCenter);
        if (BattleBossActor.IsValid())
        {
            // Boss encounter triggers a tighter, more dramatic camera preset.
            (*It)->NotifyBossEncounterStarted();
        }
        break; // Only one AVCameraManager per level
    }

    // ── Step 13: Start the ATB loop ───────────────────────────────────────────
    SetBattleState(EVBattleState::AwaitingInput);
    BeginNextTurn();
}


// ─────────────────────────────────────────────────────────────────────────────
// ATB turn loop
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::BeginNextTurn()
{
    if (!CanonicalCombatComponent.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("VBattleManager: BeginNextTurn — canonical component is null."));
        return;
    }

    UVCombatComponent* Canon = CanonicalCombatComponent.Get();

    // Advance the index and wrap.
    const int32 QueueSize = Canon->TurnQueue.Num();
    if (QueueSize == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBattleManager: TurnQueue is empty — ending combat."));
        CheckCombatEnd();
        return;
    }

    Canon->CurrentTurnIndex = (Canon->CurrentTurnIndex + 1) % QueueSize;

    // New round when index wraps to 0.
    if (Canon->CurrentTurnIndex == 0)
    {
        ++CurrentRound;
        ChainSystem->ClearEventHistory();
        UE_LOG(LogTemp, Verbose, TEXT("VBattleManager: Round %d begins."), CurrentRound);
    }

    // Get the next combatant.
    TWeakObjectPtr<AVBaseCharacter> Next = Canon->TurnQueue[Canon->CurrentTurnIndex];
    if (!Next.IsValid())
    {
        // Slot is stale (character died and was removed from queue by RemoveFromTurnQueue).
        // Skip forward to the next valid slot.
        BeginNextTurn();
        return;
    }

    AVBaseCharacter* ActiveChar = Next.Get();

    // Broadcast for camera, banter, enemy telegraph systems.
    const bool bIsParty = !ActiveChar->ActorHasTag(FName("CombatEnemy"));
    OnTurnStarted.Broadcast(ActiveChar, bIsParty);

    // Broadcast the global per-turn event for Blueprint HUD overlays.
    if (CachedEventDispatcher)
    {
        CachedEventDispatcher->BroadcastTurnBegan(
            FName(*ActiveChar->GetName()), bIsParty);
    }

    // Call BeginTurn on the character's own VCombatComponent.
    // For enemies, their VEnemyAIController is bound to OnTurnBegun and will
    // immediately run SelectSkill(), execute the action, and call EndTurn().
    // For party members, OnTurnBegun fires so the HUD opens the skill menu.
    if (UVCombatComponent* Comp = ActiveChar->FindComponentByClass<UVCombatComponent>())
    {
        Comp->BeginTurn();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBattleManager: %s has no VCombatComponent — skipping turn."),
            *ActiveChar->GetName());
        BeginNextTurn();
    }
}

void UVBattleManager::HandleTurnEnded(AVBaseCharacter* Character)
{
    if (!Character)
    {
        return;
    }

    // Cache for the timer callbacks that follow.
    PendingTurnCharacter = Character;

    // Short window for the player to see the action result before chains fire.
    SetBattleState(EVBattleState::ResolvingAction);

    UWorld* World = GetWorld();
    if (!World)
    {
        // No world — drive pipeline synchronously as a fallback.
        OnChainCheckDelayElapsed();
        return;
    }

    World->GetTimerManager().SetTimer(
        ChainCheckTimerHandle,
        this,
        &UVBattleManager::OnChainCheckDelayElapsed,
        ValdruunConstants::BattleManagerChainCheckDelay,
        false);
}

void UVBattleManager::OnChainCheckDelayElapsed()
{
    // Chain detection already ran inside NotifyActionResolved() when the skill
    // was resolved — this state transition just gives Blueprint VFX time to play.
    SetBattleState(EVBattleState::CheckingChains);

    UWorld* World = GetWorld();
    if (!World)
    {
        OnStatusTickDelayElapsed();
        return;
    }

    World->GetTimerManager().SetTimer(
        StatusTickTimerHandle,
        this,
        &UVBattleManager::OnStatusTickDelayElapsed,
        ValdruunConstants::BattleManagerStatusTickDelay,
        false);
}

void UVBattleManager::OnStatusTickDelayElapsed()
{
    SetBattleState(EVBattleState::ApplyingEffects);

    // Tick status effects and stagger on the character whose turn just ended.
    if (PendingTurnCharacter.IsValid())
    {
        TickEndOfTurnEffects(PendingTurnCharacter.Get());
    }

    SetBattleState(EVBattleState::CheckingEndCondition);
    CheckCombatEnd();
}

void UVBattleManager::TickEndOfTurnEffects(AVBaseCharacter* Character)
{
    // VCombatComponent::BeginTurn() already calls StatusEffectManager->TickEffects()
    // and BreakSystem->TickStagger() at TURN START. The end-of-turn tick here is
    // for effects that use end-of-turn semantics (e.g. Bleed deals damage at end of
    // the affected character's own turn rather than the start of the next).
    // We re-tick status only for characters that used an action this turn.
    if (!Character)
    {
        return;
    }

    if (UVStatusEffectManager* StatusMgr = Character->FindComponentByClass<UVStatusEffectManager>())
    {
        StatusMgr->TickEffects();
    }
}

void UVBattleManager::CheckCombatEnd()
{
    // Count surviving enemies and party members.
    int32 AliveEnemies = 0;
    int32 AliveParty   = 0;

    for (AVBaseCharacter* C : AllCombatants)
    {
        if (!C || !C->IsAlive())
        {
            continue;
        }
        if (C->ActorHasTag(FName("CombatEnemy")))
        {
            ++AliveEnemies;
        }
        else
        {
            ++AliveParty;
        }
    }

    if (AliveEnemies == 0)
    {
        UE_LOG(LogTemp, Log, TEXT("VBattleManager: All enemies defeated — Victory."));
        EndCombat(true);
    }
    else if (AliveParty == 0)
    {
        UE_LOG(LogTemp, Log, TEXT("VBattleManager: All party members downed — Defeat."));
        EndCombat(false);
    }
    else
    {
        // Combat continues — begin the next turn.
        SetBattleState(EVBattleState::AwaitingInput);
        BeginNextTurn();
    }
}

void UVBattleManager::EndCombat(bool bVictory)
{
    int32 GoldEarned = 0;
    int32 XPEarned   = 0;

    if (bVictory)
    {
        SetBattleState(EVBattleState::Victory);

        // Request loot generation from VLootManager. The returned gold total is
        // passed to the event dispatcher so the reward screen has a value to show.
        // Gold and XP totals come from the per-enemy systems (VLootManager and VEnemyDeathSystem
        // accumulate these as each enemy dies). Query the summary totals here for the event broadcast.
        if (CachedLootManager)
        {
            GoldEarned = CachedLootManager->GetBattleTotalGold();
        }
        if (CachedExpManager)
        {
            // XP is granted per-enemy-death by VEnemyDeathSystem; record the estimated total here.
            // VExperienceManager::GrantXP is not called here to avoid double-granting.
            XPEarned = 0;
        }
    }
    else
    {
        SetBattleState(EVBattleState::Defeat);
    }

    // Broadcast the unified combat-ended event for all Blueprint listeners.
    if (CachedEventDispatcher)
    {
        CachedEventDispatcher->BroadcastCombatEnded(bVictory, GoldEarned, XPEarned);
    }

    // Tell VEncounterManager combat is over — it resumes world time and sets
    // any completion quest flags.
    if (CachedEncounterManager)
    {
        CachedEncounterManager->NotifyEncounterComplete(bVictory);
    }

    // Route VGameFlowManager to the correct next state.
    if (CachedFlowManager)
    {
        if (bVictory)
        {
            // Boss victories notify the flow manager so BossReward/TrueEndingCheck logic runs.
            // Standard victories return to Exploring automatically — Blueprint handles the transition.
            if (bCurrentEncounterIsBoss && BattleBossActor.IsValid())
            {
                // Fire boss defeat VO before clearing combat state.
                // True Ending eligibility requires the NoxvaelDossier_Delivered quest flag.
                UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>();
                const bool bTrueEndingEligible = QuestMgr &&
                    QuestMgr->GetFlag(FName("NoxvaelDossier_Delivered")) > 0;
                BattleBossActor->PlayDefeatDialogue(bTrueEndingEligible);

                // Resolve BossID from the boss's dialogue DataAsset for the flow manager.
                FName BossID = NAME_None;
                if (BattleBossActor->BossDialogueData)
                {
                    BossID = BattleBossActor->BossDialogueData->BossID;
                }
                CachedFlowManager->NotifyBossDefeated(BossID);
            }
            // No action needed for standard victories — Blueprint reacts to OnCombatEnded.
        }
        else
        {
            CachedFlowManager->NotifyPartyDefeated();
        }
    }

    ClearCombatState();
}

void UVBattleManager::ClearCombatState()
{
    // Clear all active timers so no delayed callbacks fire after combat ends.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(ChainCheckTimerHandle);
        World->GetTimerManager().ClearTimer(StatusTickTimerHandle);
    }

    // Unbind OnTurnEnded from all combatants.
    for (AVBaseCharacter* C : AllCombatants)
    {
        if (C)
        {
            if (UVCombatComponent* Comp = C->FindComponentByClass<UVCombatComponent>())
            {
                Comp->OnTurnEnded.RemoveDynamic(this, &UVBattleManager::HandleTurnEnded);
            }
        }
    }

    // Shut down the interrupt system.
    if (InterruptSystem)
    {
        InterruptSystem->Shutdown();
        InterruptSystem = nullptr;
    }

    // Clear chain patterns so the next battle starts fresh.
    if (ChainSystem)
    {
        ChainSystem->ClearAllPatterns();
    }

    AllCombatants.Reset();
    CanonicalCombatComponent.Reset();
    PendingTurnCharacter.Reset();
    BattleBossActor.Reset();     // Release boss actor ref so GC can collect it.
    bCurrentEncounterIsBoss = false;
    CurrentRound = 0;

    SetBattleState(EVBattleState::Idle);
}


// ─────────────────────────────────────────────────────────────────────────────
// Action notification (called by skill effects and damage resolution)
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::NotifyActionResolved(EVElementType    ElementUsed,
                                           EVStatusEffect   StatusApplied,
                                           AVBaseCharacter* Attacker,
                                           AVBaseCharacter* Target)
{
    // Record the event for chain detection. If a pattern matches,
    // VChainReactionSystem::OnChainReactionDetected fires immediately,
    // which calls HandleChainDetected() and awards momentum.
    if (ChainSystem && Attacker && Target)
    {
        ChainSystem->RecordSkillEvent(ElementUsed, StatusApplied, Attacker, Target);
    }
}

void UVBattleManager::NotifyEnemyKilled(AVBaseCharacter* Killer, AVBaseCharacter* Dead)
{
    if (!Killer || !Dead)
    {
        return;
    }

    // Award team momentum for the kill.
    if (MomentumGauge)
    {
        MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnKill);
    }

    // Notify the killer's own VCombatComponent so it can report to BurstSystem etc.
    if (UVCombatComponent* Comp = Killer->FindComponentByClass<UVCombatComponent>())
    {
        Comp->NotifyEnemyKilled();
    }

    // Broadcast global character died event.
    if (CachedEventDispatcher)
    {
        CachedEventDispatcher->BroadcastCharacterDied(
            FName(*Dead->GetName()), false /* bIsPartyMember */);
    }
}

void UVBattleManager::NotifyBreakCompleted(AVBaseCharacter* Attacker, AVBaseCharacter* Target)
{
    if (!Attacker || !Target)
    {
        return;
    }

    if (MomentumGauge)
    {
        MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnBreak);
    }

    if (UVCombatComponent* Comp = Attacker->FindComponentByClass<UVCombatComponent>())
    {
        Comp->NotifyBreakCompleted();
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// Turn order query and refresh
// ─────────────────────────────────────────────────────────────────────────────

AVBaseCharacter* UVBattleManager::GetActiveCombatant() const
{
    if (!CanonicalCombatComponent.IsValid())
    {
        return nullptr;
    }

    const UVCombatComponent* Canon = CanonicalCombatComponent.Get();
    const int32 Idx = Canon->CurrentTurnIndex;
    if (!Canon->TurnQueue.IsValidIndex(Idx))
    {
        return nullptr;
    }

    const TWeakObjectPtr<AVBaseCharacter>& W = Canon->TurnQueue[Idx];
    return W.IsValid() ? W.Get() : nullptr;
}

void UVBattleManager::RefreshTurnOrder()
{
    if (!CanonicalCombatComponent.IsValid())
    {
        return;
    }

    UVCombatComponent* Canon = CanonicalCombatComponent.Get();
    Canon->SortTurnQueueBySPD();

    TArray<AVBaseCharacter*> SortedForWidget;
    SortedForWidget.Reserve(Canon->TurnQueue.Num());
    for (const TWeakObjectPtr<AVBaseCharacter>& W : Canon->TurnQueue)
    {
        if (W.IsValid())
        {
            SortedForWidget.Add(W.Get());
        }
    }

    OnTurnQueueUpdated.Broadcast(SortedForWidget);
}


// ─────────────────────────────────────────────────────────────────────────────
// Chain reaction handler
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::HandleChainDetected(FName ChainID,
                                          AVBaseCharacter* Attacker,
                                          AVBaseCharacter* Target)
{
    if (!Attacker)
    {
        return;
    }

    // Award team momentum for the chain.
    if (MomentumGauge)
    {
        MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnChain);
    }

    // Notify the attacker's VCombatComponent for burst charge.
    if (UVCombatComponent* Comp = Attacker->FindComponentByClass<UVCombatComponent>())
    {
        Comp->NotifyChainReaction();
    }

    // Broadcast for Blueprint VFX (chain banner, screen shake, etc.).
    OnChainFiredInBattle.Broadcast(ChainID, Attacker, Target);

    UE_LOG(LogTemp, Log,
        TEXT("VBattleManager: Chain '%s' fired — Attacker=%s, Target=%s."),
        *ChainID.ToString(),
        *Attacker->GetName(),
        Target ? *Target->GetName() : TEXT("None"));
}


// ─────────────────────────────────────────────────────────────────────────────
// State machine helper
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::SetBattleState(EVBattleState NewState)
{
    if (CurrentBattleState == NewState)
    {
        return; // No change — avoid spurious broadcasts.
    }

    const EVBattleState OldState = CurrentBattleState;
    CurrentBattleState = NewState;
    OnBattleStateChanged.Broadcast(OldState, NewState);
}
