#include "VTurnOrderWidget.h"

#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "AI/VEnemyCharacter.h"
#include "Combat/VCombatComponent.h"
#include "World/VDifficultySubsystem.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVTurnOrderWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the difficulty subsystem now so RefreshIntentIcons() doesn't need
    // to look it up on every turn.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedDifficultySubsystem =
            GI->GetSubsystem<UVDifficultySubsystem>();
    }

    if (!CachedDifficultySubsystem.IsValid())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTurnOrderWidget  -  VDifficultySubsystem not found. "
                    "Intent icons will default to The Unveiled (Normal) gating."));
    }
}

void UVTurnOrderWidget::NativeDestruct()
{
    // Ensure all delegate bindings are cleaned up before the widget is destroyed.
    // This prevents stale callbacks if the widget is removed while combat is active.
    ClearBattle();

    Super::NativeDestruct();
}


// =============================================================================
// BATTLE SETUP / TEARDOWN
// =============================================================================

void UVTurnOrderWidget::InitializeForBattle(
    const TArray<AVBaseCharacter*>& SortedCombatants)
{
    // Clear any previous battle state first (re-entering combat without
    // ClearBattle being called should be safe).
    ClearBattle();

    if (SortedCombatants.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTurnOrderWidget::InitializeForBattle  -  empty combatant list. "
                    "No portraits will be created."));
        return;
    }

    if (!TurnPortraitWidgetClass)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTurnOrderWidget::InitializeForBattle  -  TurnPortraitWidgetClass "
                    "is not assigned. Assign BP_VTurnPortraitWidget in class defaults."));
        return;
    }

    // Build one portrait per combatant and bind delegates.
    for (AVBaseCharacter* Character : SortedCombatants)
    {
        if (!Character)
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("VTurnOrderWidget::InitializeForBattle  -  null character "
                        "in combatant list. Skipping."));
            continue;
        }

        UVTurnPortraitWidget* Portrait = CreatePortraitFor(Character);
        if (!Portrait)
        {
            continue;
        }

        OrderedPortraits.Add(Portrait);
        PortraitMap.Add(TWeakObjectPtr<AVBaseCharacter>(Character), Portrait);

        // Bind turn delegates on the character's VCombatComponent so we get
        // notified when each turn begins and ends.
        UVCombatComponent* Combat =
            Character->FindComponentByClass<UVCombatComponent>();
        if (Combat)
        {
            Combat->OnTurnBegun.AddDynamic(
                this, &UVTurnOrderWidget::HandleTurnBegun);
            Combat->OnTurnEnded.AddDynamic(
                this, &UVTurnOrderWidget::HandleTurnEnded);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("VTurnOrderWidget  -  character '%s' has no VCombatComponent. "
                        "Turn events will not fire for this portrait."),
                   *Character->GetName());
        }
    }

    bBattleActive = true;

    // Tell Blueprint to add portraits to the scroll panel in order.
    TArray<UVTurnPortraitWidget*> RawPointers;
    RawPointers.Reserve(OrderedPortraits.Num());
    for (const auto& P : OrderedPortraits) { RawPointers.Add(P.Get()); }
    OnQueueBuilt(RawPointers);

    // Apply initial intent icons — reads enemy pending intent from GetPendingIntentType(),
    // gated by difficulty: WovenPath=all shown, Unveiled=earned intel only, Nullborn=none.
    RefreshIntentIcons();
}

void UVTurnOrderWidget::ClearBattle()
{
    // Unbind delegates from all remaining characters before clearing state.
    for (const auto& Pair : PortraitMap)
    {
        AVBaseCharacter* Character = Pair.Key.Get();
        if (!Character)
        {
            continue;
        }

        UVCombatComponent* Combat =
            Character->FindComponentByClass<UVCombatComponent>();
        if (Combat)
        {
            Combat->OnTurnBegun.RemoveDynamic(
                this, &UVTurnOrderWidget::HandleTurnBegun);
            Combat->OnTurnEnded.RemoveDynamic(
                this, &UVTurnOrderWidget::HandleTurnEnded);
        }
    }

    OrderedPortraits.Empty();
    PortraitMap.Empty();
    EnemiesWithEarnedIntelligence.Empty();
    bBattleActive = false;

    OnQueueCleared();
}


// =============================================================================
// REAL-TIME QUEUE UPDATES
// =============================================================================

void UVTurnOrderWidget::NotifyCharacterDied(AVBaseCharacter* DeadCharacter)
{
    if (!DeadCharacter)
    {
        return;
    }

    TWeakObjectPtr<AVBaseCharacter> Key(DeadCharacter);
    TObjectPtr<UVTurnPortraitWidget>* Found = PortraitMap.Find(Key);
    if (!Found || !(*Found))
    {
        // Already removed or was never in the queue.
        return;
    }

    UVTurnPortraitWidget* Portrait = Found->Get();

    // Remove from the ordered array and the lookup map.
    OrderedPortraits.RemoveSingle(Portrait);
    PortraitMap.Remove(Key);
    EnemiesWithEarnedIntelligence.Remove(Key);

    // Unbind delegates  -  the character is no longer an active combatant.
    UVCombatComponent* Combat =
        DeadCharacter->FindComponentByClass<UVCombatComponent>();
    if (Combat)
    {
        Combat->OnTurnBegun.RemoveDynamic(this, &UVTurnOrderWidget::HandleTurnBegun);
        Combat->OnTurnEnded.RemoveDynamic(this, &UVTurnOrderWidget::HandleTurnEnded);
    }

    // Blueprint fades and collapses the card.
    OnPortraitRemoved(Portrait);
}

void UVTurnOrderWidget::NotifyEnemySpawned(
    AVBaseCharacter* NewEnemy, int32 InsertIndex)
{
    if (!NewEnemy || !TurnPortraitWidgetClass)
    {
        return;
    }

    UVTurnPortraitWidget* Portrait = CreatePortraitFor(NewEnemy);
    if (!Portrait)
    {
        return;
    }

    // Insert at the SPD-sorted position (clamped to valid range).
    const int32 ClampedIndex = FMath::Clamp(InsertIndex, 0, OrderedPortraits.Num());
    OrderedPortraits.Insert(Portrait, ClampedIndex);
    PortraitMap.Add(TWeakObjectPtr<AVBaseCharacter>(NewEnemy), Portrait);

    // Bind delegates for this new combatant.
    UVCombatComponent* Combat =
        NewEnemy->FindComponentByClass<UVCombatComponent>();
    if (Combat)
    {
        Combat->OnTurnBegun.AddDynamic(this, &UVTurnOrderWidget::HandleTurnBegun);
        Combat->OnTurnEnded.AddDynamic(this, &UVTurnOrderWidget::HandleTurnEnded);
    }

    OnPortraitInserted(Portrait, ClampedIndex);
    RefreshIntentIcons();
}

void UVTurnOrderWidget::RefreshQueueOrder()
{
    // VCombatComponent::TurnQueue is authoritative  -  rebuild OrderedPortraits
    // to match it. We do not create or destroy widgets here; only reorder them.
    //
    // Because the VCombatComponent whose queue we trust is on any combatant
    // (they all share the same TurnQueue pointer), we grab it from the first
    // living combatant.

    if (PortraitMap.IsEmpty())
    {
        return;
    }

    // Find a valid character to read the shared TurnQueue from.
    AVBaseCharacter* AnyCharacter = nullptr;
    for (const auto& Pair : PortraitMap)
    {
        if (Pair.Key.IsValid())
        {
            AnyCharacter = Pair.Key.Get();
            break;
        }
    }

    if (!AnyCharacter)
    {
        return;
    }

    UVCombatComponent* Combat =
        AnyCharacter->FindComponentByClass<UVCombatComponent>();
    if (!Combat)
    {
        return;
    }

    // Rebuild OrderedPortraits in the order VCombatComponent says.
    TArray<TObjectPtr<UVTurnPortraitWidget>> Reordered;
    Reordered.Reserve(Combat->TurnQueue.Num());

    for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : Combat->TurnQueue)
    {
        if (!WeakChar.IsValid())
        {
            continue;
        }

        TObjectPtr<UVTurnPortraitWidget>* Found =
            PortraitMap.Find(TWeakObjectPtr<AVBaseCharacter>(WeakChar.Get()));
        if (Found && *Found)
        {
            Reordered.Add(*Found);
        }
    }

    OrderedPortraits = Reordered;

    // Build raw array for Blueprint.
    TArray<UVTurnPortraitWidget*> RawPointers;
    RawPointers.Reserve(OrderedPortraits.Num());
    for (const auto& P : OrderedPortraits) { RawPointers.Add(P.Get()); }
    OnQueueReordered(RawPointers);
}

void UVTurnOrderWidget::RefreshAllPortraits()
{
    // Refresh live data (HP, status effects, burst) on every card.
    for (const auto& Portrait : OrderedPortraits)
    {
        if (Portrait)
        {
            Portrait->RefreshLiveData();
        }
    }
}


// =============================================================================
// INTENT ICONS (Phase 33 Patch)
// =============================================================================

void UVTurnOrderWidget::RefreshIntentIcons()
{
    // Read each enemy's pending intent from AVEnemyCharacter::GetPendingIntentType().
    // VEnemyAIController sets this immediately after SelectSkill() resolves, so by
    // the time RefreshIntentIcons() fires the value reflects the enemy's chosen action.
    // Enemies not yet on their turn retain the intent from their previous turn, which
    // gives the player advance warning about upcoming actions in the queue.

    for (const auto& Portrait : OrderedPortraits)
    {
        if (!Portrait || !Portrait->IsEnemyPortrait())
        {
            // Party members never show intent icons.
            continue;
        }

        AVBaseCharacter* Character = Portrait->GetOwningCharacter();

        // Cast to AVEnemyCharacter to read the pending intent field.
        // IsEnemyPortrait() already confirmed this is an enemy, but null-guard defensively.
        const AVEnemyCharacter* EnemyChar = Cast<AVEnemyCharacter>(Character);
        const EVActionIntentType RawIntent = EnemyChar
            ? EnemyChar->GetPendingIntentType()
            : EVActionIntentType::Unknown;

        // Apply difficulty gating  -  VTurnPortraitWidget receives only the final
        // (possibly downgraded to Unknown) intent type.
        const EVActionIntentType GatedIntent =
            ShouldShowIntentForEnemy(Character, RawIntent)
            ? RawIntent
            : EVActionIntentType::Unknown;

        Portrait->SetIntentIcon(GatedIntent);
    }
}

void UVTurnOrderWidget::NotifyIntelligenceEarned(AVBaseCharacter* EnemyCharacter)
{
    if (!EnemyCharacter)
    {
        return;
    }

    EnemiesWithEarnedIntelligence.Add(
        TWeakObjectPtr<AVBaseCharacter>(EnemyCharacter));

    // Re-evaluate intent icons immediately so the player sees the new information
    // right away without waiting for the next turn.
    RefreshIntentIcons();
}


// =============================================================================
// QUERIES
// =============================================================================

UVTurnPortraitWidget* UVTurnOrderWidget::GetPortraitForCharacter(
    AVBaseCharacter* Character) const
{
    if (!Character)
    {
        return nullptr;
    }

    const TObjectPtr<UVTurnPortraitWidget>* Found =
        PortraitMap.Find(TWeakObjectPtr<AVBaseCharacter>(Character));

    return (Found && *Found) ? Found->Get() : nullptr;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVTurnOrderWidget::HandleTurnBegun(AVBaseCharacter* Character)
{
    if (!Character || !bBattleActive)
    {
        return;
    }

    UVTurnPortraitWidget* Portrait = GetPortraitForCharacter(Character);

    // Mark this portrait as the active turn slot.
    if (Portrait)
    {
        Portrait->SetCurrentTurn(true);
        OnTurnAdvanced(Portrait);
    }

    // Refresh all live data and intent icons  -  status effects may have
    // resolved, HP changed from DoT, or new scout information arrived.
    RefreshAllPortraits();
    RefreshIntentIcons();
}

void UVTurnOrderWidget::HandleTurnEnded(AVBaseCharacter* Character)
{
    if (!Character || !bBattleActive)
    {
        return;
    }

    UVTurnPortraitWidget* Portrait = GetPortraitForCharacter(Character);
    if (Portrait)
    {
        Portrait->SetCurrentTurn(false);
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVTurnPortraitWidget* UVTurnOrderWidget::CreatePortraitFor(AVBaseCharacter* Character)
{
    if (!TurnPortraitWidgetClass)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTurnOrderWidget::CreatePortraitFor  -  TurnPortraitWidgetClass "
                    "is null. Cannot create portrait."));
        return nullptr;
    }

    UVTurnPortraitWidget* Portrait =
        CreateWidget<UVTurnPortraitWidget>(this, TurnPortraitWidgetClass);

    if (!Portrait)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTurnOrderWidget::CreatePortraitFor  -  CreateWidget returned null "
                    "for character '%s'."), *Character->GetName());
        return nullptr;
    }

    Portrait->InitializeForCharacter(Character);
    return Portrait;
}

EVDifficulty UVTurnOrderWidget::GetCurrentDifficulty() const
{
    if (CachedDifficultySubsystem.IsValid())
    {
        return CachedDifficultySubsystem->GetCurrentDifficulty();
    }

    // Fail open  -  treat as Normal so the player is not penalized by a missing subsystem.
    return EVDifficulty::Unveiled;
}

bool UVTurnOrderWidget::ShouldShowIntentForEnemy(
    AVBaseCharacter* Enemy, EVActionIntentType IntentType) const
{
    if (!Enemy || IntentType == EVActionIntentType::Unknown)
    {
        return false;
    }

    // PhaseTransition is always shown on all difficulties  -  fairness carve-out.
    // Players need 2 turns of warning before an Archon phase transition.
    if (IntentType == EVActionIntentType::PhaseTransition)
    {
        return true;
    }

    const EVDifficulty Difficulty = GetCurrentDifficulty();

    switch (Difficulty)
    {
        case EVDifficulty::WovenPath:
            // Easy mode  -  always show all intents.
            return true;

        case EVDifficulty::Unveiled:
            // Normal  -  only show if the player has earned the intelligence
            // for this specific enemy (Hunter's Mark, Foresight, Scan, Bestiary).
            return EnemiesWithEarnedIntelligence.Contains(
                TWeakObjectPtr<AVBaseCharacter>(Enemy));

        case EVDifficulty::Nullborn:
            // Hard  -  no intent icons under any condition (except PhaseTransition above).
            return false;

        default:
            return false;
    }
}
