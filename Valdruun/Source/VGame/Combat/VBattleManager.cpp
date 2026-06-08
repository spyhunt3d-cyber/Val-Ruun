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

// Phase 95 — downed state window + flee mechanic
#include "Combat/VDownedStateSystem.h"  // companion downed-state management
#include "Combat/VEscapeSystem.h"       // flee-from-combat mechanic
#include "Items/VInventoryComponent.h"  // AttemptEscape() checks for SmokeBomb
#include "AI/VEnemyCharacter.h"         // Cast<AVEnemyCharacter> for EscapeSystem init

// Phase 103 — Hit Feedback & Damage Numbers
#include "Combat/VHitFeedbackComponent.h"  // TriggerHitFlash() on the target
#include "UI/VDamageNumberWidget.h"        // ShowDamageNumber() pool-based widget

// Phase 104 — Weather Combat Modifiers
// Included here so VBattleManager can call:
//   1. ResetBattleStartGuard() at the start of each new battle (friend-class access)
//   2. ApplyWeatherTurnEffects() at the start of each new turn
#include "Combat/VWeatherCombatModifier.h"
#include "World/VZoneManager.h"            // GetCurrentZoneID() for ApplyWeatherTurnEffects

// Phase 106 — Combat Speed Toggle
// Speed-scaled timer delays: timer durations are divided by the active combat
// speed multiplier so they play back faster at 2× and 3× speed.
#include "Core/VGameSpeedManager.h"              // GetEffectiveMultiplier(Combat), SetSpeedMultiplier
#include "Combat/VStaggerCelebrationSystem.h"   // Phase 109 — trigger on full shield break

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
    CachedEncounterManager      = GI->GetSubsystem<UVEncounterManager>();
    CachedEventDispatcher       = GI->GetSubsystem<UVGameEventDispatcher>();
    CachedFlowManager           = GI->GetSubsystem<UVGameFlowManager>();
    CachedLootManager           = GI->GetSubsystem<UVLootManager>();
    CachedExpManager            = GI->GetSubsystem<UVExperienceManager>();
    // Phase 109: cache so NotifyBreakCompleted can trigger the celebration.
    CachedStaggerCelebration    = GI->GetSubsystem<UVStaggerCelebrationSystem>();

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

    // ── Phase 104: Reset the Snow/Blizzard battle-start guard ─────────────────
    // VWeatherCombatModifier uses a static bool to ensure Snow/Blizzard Slow
    // fires only once per battle (at turn 1), not every turn.
    // Resetting it here — before any turns are processed — ensures the first
    // turn of THIS new battle can apply the Slow correctly.
    UVWeatherCombatModifier::ResetBattleStartGuard();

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
        if (Char && Char->ActorHasTag(ValdruunConstants::CombatEnemyTag) && !AllCombatants.Contains(Char))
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
        if (!C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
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

    // ── Step 8b: Initialize VDownedStateSystem ────────────────────────────────
    // Separate party members from enemies for the downed system — only party
    // members can enter the Downed state (enemies simply die on HP == 0).
    DownedStateSystem = NewObject<UVDownedStateSystem>(this);
    {
        TArray<AVBaseCharacter*> PartyMembers;
        for (AVBaseCharacter* C : AllCombatants)
        {
            if (!C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
            {
                PartyMembers.Add(C);
            }
        }
        DownedStateSystem->InitializeCombatants(PartyMembers, this);
    }

    // ── Step 8c: Initialize VEscapeSystem ────────────────────────────────────
    EscapeSystem = NewObject<UVEscapeSystem>(this);
    {
        TArray<AVBaseCharacter*> PartyMembers;
        TArray<AVEnemyCharacter*> EnemyMembers;
        for (AVBaseCharacter* C : AllCombatants)
        {
            if (C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
            {
                if (AVEnemyCharacter* E = Cast<AVEnemyCharacter>(C))
                {
                    EnemyMembers.Add(E);
                }
            }
            else
            {
                PartyMembers.Add(C);
            }
        }
        EscapeSystem->InitializeCombatants(PartyMembers, EnemyMembers, this);
    }

    // ── Step 8d: Populate Blueprint-readable cached arrays ───────────────────
    // Split AllCombatants into party and enemy arrays so Blueprint can read them
    // directly without iterating AllCombatants or calling functions.
    CachedParty.Reset();
    CachedEnemies.Reset();
    for (AVBaseCharacter* C : AllCombatants)
    {
        if (C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
        {
            CachedEnemies.Add(C);
        }
        else
        {
            CachedParty.Add(C);
        }
    }
    // Expose the momentum gauge and its 0–1 value as readable properties.
    CachedMomentumGauge  = MomentumGauge;
    CachedMomentumPercent = 0.0f; // Reset at battle start; updated by each action
    ActiveTurnIndex       = 0;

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
    // Cache the sorted queue as a BlueprintReadOnly array so widgets can read
    // it directly without going through the delegate or calling a function.
    CachedTurnQueue.Reset(SortedForWidget.Num());
    for (AVBaseCharacter* C : SortedForWidget)
    {
        CachedTurnQueue.Add(C);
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

    // Iterative turn advance — skips stale/invalid slots without recursion.
    // Recursion would risk a stack overflow if every slot in a 16-combatant queue
    // were simultaneously stale (all dead mid-queue). We iterate with a bounded
    // skip counter and call CheckCombatEnd() if the entire queue is exhausted.
    int32 SkipsRemaining = QueueSize;

    while (SkipsRemaining > 0)
    {
        --SkipsRemaining;

        Canon->CurrentTurnIndex = (Canon->CurrentTurnIndex + 1) % QueueSize;
        ActiveTurnIndex = Canon->CurrentTurnIndex; // Keep BlueprintReadOnly cache in sync

        // New round when index wraps to 0.
        if (Canon->CurrentTurnIndex == 0)
        {
            ++CurrentRound;
            ChainSystem->ClearEventHistory();
            UE_LOG(LogTemp, Verbose, TEXT("VBattleManager: Round %d begins."), CurrentRound);

            // ── Phase 104: Apply turn-start weather side-effects ──────────────
            // Fired once per full ATB round (when the queue wraps).
            //   • Rain/Storm: clears Burn from all combatants.
            //   • Snow:       applies Slow to grounded combatants (once per battle).
            //   • Blizzard:   same as Snow but also hits companions.
            // The ZoneID is read from VZoneManager at the moment of the call so it
            // reflects any zone transitions that occurred mid-combat.
            UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
            if (GI)
            {
                if (UVZoneManager* ZoneMgr = GI->GetSubsystem<UVZoneManager>())
                {
                    const FName CurrentZone = ZoneMgr->GetCurrentZoneID();
                    UVWeatherCombatModifier::ApplyWeatherTurnEffects(this, CurrentZone, AllCombatants);
                }
            }
        }

        TWeakObjectPtr<AVBaseCharacter> Next = Canon->TurnQueue[Canon->CurrentTurnIndex];
        if (!Next.IsValid())
        {
            // Slot is stale — character was removed from queue. Advance again.
            continue;
        }

        AVBaseCharacter* ActiveChar = Next.Get();

        // Broadcast for camera, banter, enemy telegraph systems.
        const bool bIsParty = !ActiveChar->ActorHasTag(ValdruunConstants::CombatEnemyTag);
        OnTurnStarted.Broadcast(ActiveChar, bIsParty);

        if (CachedEventDispatcher)
        {
            CachedEventDispatcher->BroadcastTurnBegan(
                FName(*ActiveChar->GetName()), bIsParty);
        }

        // Call BeginTurn on the character's own VCombatComponent.
        // For enemies, VEnemyAIController is bound to OnTurnBegun and will
        // immediately run SelectSkill(), execute the action, and call EndTurn().
        // For party members, OnTurnBegun fires so the HUD opens the skill menu.
        if (UVCombatComponent* Comp = ActiveChar->FindComponentByClass<UVCombatComponent>())
        {
            Comp->BeginTurn();
            return;  // Turn has been handed off — exit cleanly.
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VBattleManager: %s has no VCombatComponent — skipping turn."),
                *ActiveChar->GetName());
            // Continue the loop to try the next slot.
        }
    }

    // Entire queue was exhausted (all slots stale or missing components).
    // This means combat should resolve — check for a win/loss condition.
    UE_LOG(LogTemp, Warning,
        TEXT("VBattleManager: BeginNextTurn exhausted all %d queue slots — calling CheckCombatEnd."),
        QueueSize);
    CheckCombatEnd();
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

    // ── Phase 106: Speed-scaled timer ────────────────────────────────────
    // Divide the base delay by the active combat speed multiplier so the
    // turn pipeline runs faster at 2× and 3× speed.
    // GetEffectiveMultiplier() returns 1.0 during locked moments (boss phase
    // transitions, Burst Phase, etc.) so those always play at real-time.
    float CombatSpeed = 1.0f;
    if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>())
        {
            CombatSpeed = SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
        }
    }
    // Guard against divide-by-zero (shouldn't happen — 1.0 is the minimum valid speed).
    const float ScaledChainDelay = FMath::Max(
        ValdruunConstants::CombatSpeedMinDelay,
        ValdruunConstants::BattleManagerChainCheckDelay / FMath::Max(CombatSpeed, 0.1f));

    World->GetTimerManager().SetTimer(
        ChainCheckTimerHandle,
        this,
        &UVBattleManager::OnChainCheckDelayElapsed,
        ScaledChainDelay,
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

    // ── Phase 106: Speed-scaled status tick delay ─────────────────────────
    // CombatSpeed was already read in the chain-check block above (same frame).
    // Re-read here in case BeginNextTurn calls this function independently;
    // in practice both timers always fire in the same HandleTurnEnded() call.
    float CombatSpeedForStatus = 1.0f;
    if (UGameInstance* GI2 = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UVGameSpeedManager* SpeedMgr2 = GI2->GetSubsystem<UVGameSpeedManager>())
        {
            CombatSpeedForStatus = SpeedMgr2->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
        }
    }
    const float ScaledStatusDelay = FMath::Max(
        ValdruunConstants::CombatSpeedMinDelay,
        ValdruunConstants::BattleManagerStatusTickDelay / FMath::Max(CombatSpeedForStatus, 0.1f));

    World->GetTimerManager().SetTimer(
        StatusTickTimerHandle,
        this,
        &UVBattleManager::OnStatusTickDelayElapsed,
        ScaledStatusDelay,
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

    // Tick the downed timers for all downed companions.
    // This must run each turn so the 3-turn window expires correctly.
    // MaxDownedTurns = 3 (VGameConstants, added in Phase 95).
    if (DownedStateSystem)
    {
        DownedStateSystem->TickDownedTimers(CurrentRound, ValdruunConstants::MaxDownedTurns);
    }
}

void UVBattleManager::CheckCombatEnd()
{
    // ── Route newly-dead party members through DownedStateSystem first ────────
    // When a companion reaches 0 HP, VBaseCharacter::Die() sets bIsDead = true.
    // Before counting alive/dead, intercept any companion that died THIS turn and
    // enter them into the downed window instead of letting them immediately count
    // as permanently dead. The protagonist bypasses this — protagonist death = game over.
    if (DownedStateSystem)
    {
        for (AVBaseCharacter* C : AllCombatants)
        {
            // Only companions (non-enemies, non-protagonist) can be downed.
            // Protagonist is AVProtagonist — we distinguish via bIsDead + party tag.
            if (!C || C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
            {
                continue; // Enemies die permanently; skip them
            }
            if (!C->IsAlive() &&
                DownedStateSystem->GetCombatState(C) == EVCharacterCombatState::Active)
            {
                // Character just died this turn and has not yet been registered as downed.
                // Route them into the downed window — bIsDead may be reset if Easy auto-revive fires.
                DownedStateSystem->NotifyCharacterKnockedOut(C, CurrentRound);
            }
        }
    }

    // ── Count surviving enemies and party members ─────────────────────────────
    // A downed companion counts as "alive enough" to continue combat — they are
    // still revivable. Only permanently Dead characters (downed timer expired) count as gone.
    int32 AliveEnemies = 0;
    int32 AliveParty   = 0;

    for (AVBaseCharacter* C : AllCombatants)
    {
        if (!C)
        {
            continue;
        }
        if (C->ActorHasTag(ValdruunConstants::CombatEnemyTag))
        {
            // Enemies: alive = IsAlive() (no downed state for enemies)
            if (C->IsAlive())
            {
                ++AliveEnemies;
            }
        }
        else
        {
            // Party members: count as alive if Active or Downed (revivable window).
            // Only permanently Dead state (downed window expired) removes them from the count.
            if (DownedStateSystem)
            {
                const EVCharacterCombatState State = DownedStateSystem->GetCombatState(C);
                if (State == EVCharacterCombatState::Active ||
                    State == EVCharacterCombatState::Downed ||
                    State == EVCharacterCombatState::Revived)
                {
                    ++AliveParty;
                }
            }
            else if (C->IsAlive())
            {
                // Fallback if DownedStateSystem is somehow null — use raw IsAlive().
                ++AliveParty;
            }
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

    // Shut down the downed state system — clears all downed entries and
    // prevents stale delegate callbacks from firing after the encounter ends.
    if (DownedStateSystem)
    {
        DownedStateSystem->Shutdown();
        DownedStateSystem = nullptr;
    }

    // Null the escape system — it is per-encounter and has no explicit Shutdown.
    EscapeSystem = nullptr;

    // Clear chain patterns so the next battle starts fresh.
    if (ChainSystem)
    {
        ChainSystem->ClearAllPatterns();
    }

    // Phase 109: end any active stagger celebration so VGameSpeedManager's
    // locked-moment counter is always decremented, even if battle ends mid-window.
    if (CachedStaggerCelebration)
    {
        CachedStaggerCelebration->ForceEndCelebration();
    }

    AllCombatants.Reset();
    CanonicalCombatComponent.Reset();
    PendingTurnCharacter.Reset();
    BattleBossActor.Reset();     // Release boss actor ref so GC can collect it.
    bCurrentEncounterIsBoss = false;
    CurrentRound = 0;

    // Clear Blueprint-readable cached arrays so stale data is never visible.
    CachedParty.Reset();
    CachedEnemies.Reset();
    CachedTurnQueue.Reset();
    ActiveTurnIndex       = 0;
    CachedMomentumGauge.Reset();
    CachedMomentumPercent = 0.0f;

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

    // ── Phase 100: Refresh HP bar widget on the target after damage resolves ──
    // Boss HP changes broadcast via OnBossHPChanged delegate so VHUD Blueprint
    // can update VBossHPBarWidget. Regular enemy HP pushes directly to the
    // actor-attached widget via RefreshHPBar(). Must check AVBossCharacter FIRST
    // because AVBossCharacter extends AVEnemyCharacter — order matters.
    if (Target)
    {
        if (AVBossCharacter* BossTarget = Cast<AVBossCharacter>(Target))
        {
            // VHUD Blueprint listens to OnBossHPChanged → VBossHPBarWidget::UpdateBossHP()
            OnBossHPChanged.Broadcast(BossTarget->GetCurrentHP(), BossTarget->GetMaxHP());
        }
        else if (AVEnemyCharacter* EnemyTarget = Cast<AVEnemyCharacter>(Target))
        {
            // Push current HP directly to the floating widget on the actor.
            EnemyTarget->RefreshHPBar();
        }
    }

}


// Phase 103: Called by VSkillEffectDamage and VSkillEffectHeal AFTER the damage
// result has been resolved. Separate from NotifyActionResolved so the chain
// detection + HP bar logic stays independent from the visual feedback path.
void UVBattleManager::NotifyDamageResolved(const FVDamageResult&  DamageResult,
                                           EVElementType           ElementUsed,
                                           AVBaseCharacter*        Attacker,
                                           AVBaseCharacter*        Target)
{
    if (!Attacker || !Target)
    {
        return;
    }

    // ── Determine hit type from damage result flags ────────────────────────
    // Check stagger first: if the target just had all their shields broken
    // this turn, the Stagger status will already be present.
    bool bWasStagger = false;
    if (UVStatusEffectManager* SEM = Target->FindComponentByClass<UVStatusEffectManager>())
    {
        bWasStagger = SEM->HasStatusEffect(EVStatusEffect::Stagger);
    }

    EVHitType HitType = EVHitType::Normal;
    if (bWasStagger)
    {
        // Stagger takes priority — it visually dominates the hit feedback.
        HitType = EVHitType::Stagger;
    }
    else if (DamageResult.bWasWeakness && DamageResult.bWasCritical)
    {
        HitType = EVHitType::WeaknessCrit;
    }
    else if (DamageResult.bWasWeakness)
    {
        HitType = EVHitType::Weakness;
    }
    else if (DamageResult.bWasCritical)
    {
        HitType = EVHitType::Critical;
    }
    else if (DamageResult.bWasResisted)
    {
        HitType = EVHitType::Resisted;
    }

    // ── Trigger material flash on the target ──────────────────────────────
    // UVHitFeedbackComponent handles the timer-driven intensity lerp and
    // optional camera shake (bTriggerCameraShake set only on the protagonist).
    if (UVHitFeedbackComponent* HitComp = Target->FindComponentByClass<UVHitFeedbackComponent>())
    {
        HitComp->TriggerHitFlash(HitType);
    }

    // ── Broadcast for floating damage numbers ─────────────────────────────
    // Blueprint VHUD binds OnDamageDealt → AcquireFromPool() → ShowDamageNumber().
    // The pool is managed entirely in Blueprint so C++ stays free of widget
    // allocation. If no Blueprint is bound, this broadcast is a no-op.
    int32 FinalDamageInt = FMath::RoundToInt(DamageResult.FinalDamage);
    OnDamageDealt.Broadcast(Attacker, Target, FinalDamageInt, HitType, ElementUsed);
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
        CachedMomentumPercent = MomentumGauge->GetMomentumPercent();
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

void UVBattleManager::NotifyBreakCompleted(AVBaseCharacter* Attacker, AVBaseCharacter* Target,
                                           EVElementType BreakElement)
{
    if (!Attacker || !Target)
    {
        return;
    }

    if (MomentumGauge)
    {
        MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnBreak);
        CachedMomentumPercent = MomentumGauge->GetMomentumPercent();
    }

    if (UVCombatComponent* Comp = Attacker->FindComponentByClass<UVCombatComponent>())
    {
        Comp->NotifyBreakCompleted();
    }

    // ── Phase 100: Update HP bar shield icons and stagger state ────────────
    // NotifyBreakCompleted is called when ALL shield layers are depleted —
    // i.e. RemainingLayers == 0 and the stagger window just opened.
    // Check AVBossCharacter first (extends AVEnemyCharacter — order matters).
    if (Target)
    {
        if (AVBossCharacter* BossTarget = Cast<AVBossCharacter>(Target))
        {
            // VHUD Blueprint handles VBossHPBarWidget.NotifyShieldLayerBroken(0)
            // and SetBossStaggered(true) when it receives OnBossHPChanged.
            // Re-broadcast HP to ensure the bar is current.
            OnBossHPChanged.Broadcast(BossTarget->GetCurrentHP(), BossTarget->GetMaxHP());
        }
        else if (AVEnemyCharacter* EnemyTarget = Cast<AVEnemyCharacter>(Target))
        {
            // All layers broken (RemainingLayers = 0) — grey out all shield icons.
            EnemyTarget->NotifyHPBarShieldBroken(0);
            // All shields gone = stagger window open.
            EnemyTarget->NotifyHPBarStaggered(true);
        }
    }

    // ── Phase 109: Fire the stagger celebration window ───────────────────────
    // This triggers time-dilation (locked to 1× via VGameSpeedManager) and
    // broadcasts OnStaggerCelebrationStarted so Blueprint VHUD can spawn
    // NS_ShieldShatter particles, apply radial blur, and play a screen shake.
    //
    // TotalShieldCount comes from VBreakSystem::GetBaseShieldCount() which
    // returns how many layers this enemy had at battle start (after difficulty
    // modifier). It's used to scale VFX intensity.
    if (CachedStaggerCelebration && Target)
    {
        FVStaggerCelebrationParams CelebParams;
        CelebParams.Target          = Target;
        CelebParams.LastBreakElement = BreakElement;

        // Read the original shield count from the target's BreakSystem.
        // GetBaseShieldCount() returns the size of BaseShieldConfiguration (the
        // difficulty-adjusted count set by InitializeShields at battle start).
        if (UVBreakSystem* BreakSys = Target->FindComponentByClass<UVBreakSystem>())
        {
            CelebParams.TotalShieldCount = BreakSys->GetBaseShieldCount();
        }
        else
        {
            // Fallback: 1 shield — still fires the celebration, just no VFX scaling.
            CelebParams.TotalShieldCount = 1;
        }

        CachedStaggerCelebration->TriggerCelebration(CelebParams);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// Escape (flee from combat)
// ─────────────────────────────────────────────────────────────────────────────

FVEscapeResult UVBattleManager::AttemptEscape()
{
    // Guard: no active battle or no escape system means no result.
    if (!EscapeSystem || CurrentBattleState == EVBattleState::Idle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBattleManager::AttemptEscape — called with no active battle or missing EscapeSystem."));
        return FVEscapeResult{};
    }

    // Find the protagonist's inventory — VEscapeSystem needs it to check for SmokeBomb.
    UVInventoryComponent* ProtagInventory = nullptr;
    UWorld* World = GetWorld();
    if (World)
    {
        for (TActorIterator<AVProtagonist> It(World); It; ++It)
        {
            ProtagInventory = (*It)->FindComponentByClass<UVInventoryComponent>();
            break; // Only one protagonist
        }
    }

    FVEscapeResult Result = EscapeSystem->AttemptEscape(ProtagInventory);

    if (Result.bEscapeSucceeded)
    {
        // Escape succeeded — end combat without rewards (bVictory = false uses defeat path).
        // This intentionally fires the defeat flow since the player is fleeing, not winning.
        UE_LOG(LogTemp, Log, TEXT("VBattleManager: Escape succeeded. Ending combat."));
        EndCombat(false);
    }
    else
    {
        // Escape failed — the free attack enemy index is in Result.FreeAttackEnemyIndex.
        // Blueprint reads this and triggers the enemy's free action. No C++ wiring needed
        // here — the enemy AI fires through the normal turn-resolution pipeline.
        UE_LOG(LogTemp, Log,
            TEXT("VBattleManager: Escape failed. FreeAttackEnemyIndex=%d."),
            Result.FreeAttackEnemyIndex);
    }

    return Result;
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

    // Keep the BlueprintReadOnly cache in sync with the new sort order.
    CachedTurnQueue.Reset(SortedForWidget.Num());
    for (AVBaseCharacter* C : SortedForWidget)
    {
        CachedTurnQueue.Add(C);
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
        CachedMomentumPercent = MomentumGauge->GetMomentumPercent();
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

// ─────────────────────────────────────────────────────────────────────────────
// Phase 106 — Combat Speed Toggle
// ─────────────────────────────────────────────────────────────────────────────

void UVBattleManager::CycleSpeed()
{
    // Get VGameSpeedManager from the game instance.
    UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBattleManager::CycleSpeed — no world/GI."));
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBattleManager::CycleSpeed — VGameSpeedManager unavailable."));
        return;
    }

    // Read the raw player-chosen speed (not the effective one, so a cycle during a
    // locked moment queues up the next speed correctly for when the lock ends).
    const float CurrentRaw = SpeedMgr->GetRawMultiplier(EVGameSpeedContext::Combat);

    // Find the current index in CombatSpeedSteps[] and advance to the next.
    int32 CurrentIndex = 0;
    for (int32 i = 0; i < ValdruunConstants::CombatSpeedStepCount; ++i)
    {
        if (FMath::IsNearlyEqual(CurrentRaw, ValdruunConstants::CombatSpeedSteps[i], 0.01f))
        {
            CurrentIndex = i;
            break;
        }
    }

    const int32 NextIndex = (CurrentIndex + 1) % ValdruunConstants::CombatSpeedStepCount;
    const float NextSpeed = ValdruunConstants::CombatSpeedSteps[NextIndex];

    // SetSpeedMultiplier validates the value, no-ops if unchanged, and fires
    // OnGameSpeedChanged — VCombatSpeedWidget is bound and will update its label.
    SpeedMgr->SetSpeedMultiplier(EVGameSpeedContext::Combat, NextSpeed);

    UE_LOG(LogTemp, Log,
        TEXT("VBattleManager: Combat speed cycled %.1f× → %.1f×."),
        CurrentRaw, NextSpeed);
}


float UVBattleManager::GetCombatSpeedMultiplier() const
{
    // Helper so Blueprint widgets can read the current speed from VBattleManager
    // without needing a separate VGameSpeedManager reference.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    if (!GI)
    {
        return 1.0f;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        return 1.0f;
    }

    // Return effective (not raw) multiplier — during locked moments this correctly
    // returns 1.0 so any Blueprint that reads this for display shows the right value.
    return SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
}
