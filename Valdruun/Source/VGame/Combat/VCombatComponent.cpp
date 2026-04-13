#include "VCombatComponent.h"
#include "VStatusEffectManager.h"
#include "VBreakSystem.h"
#include "VBurstSystem.h"
#include "VMomentumGauge.h"
#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "Core/VGameSpeedManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVCombatComponent::UVCombatComponent()
{
	// Combat events are reactive  -  no per-frame update needed.
	// Turn flow is driven by explicit BeginTurn() / EndTurn() calls.
	PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	// Cache the owning character for turn-start validation and logging.
	OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());

	if (!OwnerCharacter.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent [%s]: BeginPlay  -  owner is not an AVBaseCharacter. "
			     "This component must be attached to an AVBaseCharacter subclass."),
			*GetOwner()->GetName());
		return;
	}

	// ── Locate the other combat components on the same actor ────────────────
	// We use GetOwner()->FindComponentByClass<> rather than storing raw pointers
	// in the constructor because UE5 does not guarantee component creation order.
	// All three components should be created in AVBaseCharacter's constructor.

	StatusEffectManager = OwnerCharacter->FindComponentByClass<UVStatusEffectManager>();
	if (!StatusEffectManager.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent [%s]: BeginPlay  -  could not find UVStatusEffectManager on owner. "
			     "Status effects will not function. Ensure VStatusEffectManager is created in "
			     "AVBaseCharacter's constructor."),
			*OwnerCharacter->GetName());
	}

	BreakSystem = OwnerCharacter->FindComponentByClass<UVBreakSystem>();
	if (!BreakSystem.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent [%s]: BeginPlay  -  could not find UVBreakSystem on owner. "
			     "Enemy break/stagger mechanics will not function."),
			*OwnerCharacter->GetName());
	}

	BurstSystem = OwnerCharacter->FindComponentByClass<UVBurstSystem>();
	if (!BurstSystem.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent [%s]: BeginPlay  -  could not find UVBurstSystem on owner. "
			     "Burst Phase will not function."),
			*OwnerCharacter->GetName());
	}

	// MomentumGauge is NOT looked up here  -  it lives on the battle manager actor,
	// not on this character. The battle manager sets it via SetMomentumGauge()
	// when the encounter begins.
}


// =============================================================================
// TURN FLOW  -  BEGIN TURN
// =============================================================================

void UVCombatComponent::BeginTurn()
{
	if (!OwnerCharacter.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent: BeginTurn  -  OwnerCharacter is invalid. Cannot begin turn."));
		return;
	}

	// Dead characters do not take turns  -  skip immediately.
	if (!OwnerCharacter->IsAlive())
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVCombatComponent [%s]: BeginTurn  -  character is dead. Turn skipped."),
			*OwnerCharacter->GetName());
		return;
	}

	bIsMyTurn = true;

	// ── Step 1: Tick status effects ─────────────────────────────────────────
	// This deals DoT damage and decrements turn counters on effects like Bleed,
	// Poison, Burn, Stun, Dizzy, Blind, Slow, Brunt, and Echo.
	if (StatusEffectManager.IsValid())
	{
		StatusEffectManager->TickEffects();
	}

	// Guard: status effects may have killed this character (DoT damage, e.g. Bleed
	// draining the last HP). If so, Die() already fired and removed them from the
	// queue  -  do not continue the turn.
	if (!OwnerCharacter->IsAlive())
	{
		bIsMyTurn = false;
		return;
	}

	// ── Step 2: Tick Stagger countdown ──────────────────────────────────────
	// Only matters for enemy characters that were previously Staggered.
	// Player characters normally don't have shields, so TickStagger is a no-op for them.
	if (BreakSystem.IsValid())
	{
		BreakSystem->TickStagger();
	}

	// ── Step 3: Check if actions are blocked ────────────────────────────────
	// Stun, Frozen, and Paranoia all prevent normal action selection.
	// If blocked, fire the turn events and immediately end  -  the character
	// loses their actions but the turn still advances.
	const bool bActionsBlocked = StatusEffectManager.IsValid()
	                           && StatusEffectManager->AreActionsBlocked();

	if (bActionsBlocked)
	{
		UE_LOG(LogTemp, Log,
			TEXT("UVCombatComponent [%s]: Turn blocked by Stun/Frozen/Paranoia  -  action phase skipped."),
			*OwnerCharacter->GetName());

		// Still broadcast OnTurnBegun so the HUD can show the character's portrait
		// briefly (and show a "Stunned" indicator before the turn passes).
		OnTurnBegun.Broadcast(OwnerCharacter.Get());
		EndTurn();
		return;
	}

	// ── Step 4: Reset action flags for this turn ────────────────────────────
	ResetActionsForNewTurn();

	// ── Step 5: Broadcast turn start ────────────────────────────────────────
	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Turn begun."),
		*OwnerCharacter->GetName());

	OnTurnBegun.Broadcast(OwnerCharacter.Get());
}


// =============================================================================
// TURN FLOW  -  END TURN
// =============================================================================

void UVCombatComponent::EndTurn()
{
	if (!OwnerCharacter.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVCombatComponent: EndTurn  -  OwnerCharacter is invalid."));
		return;
	}

	bIsMyTurn = false;

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Turn ended."),
		*OwnerCharacter->GetName());

	// The battle manager listens to this delegate to advance CurrentTurnIndex.
	OnTurnEnded.Broadcast(OwnerCharacter.Get());
}

void UVCombatComponent::ResetActionsForNewTurn()
{
	bPrimaryActionUsed  = false;
	bReactionActionUsed = false;
	bQuickActionUsed    = false;
}

void UVCombatComponent::RemoveFromTurnQueue()
{
	if (!OwnerCharacter.IsValid())
	{
		return;
	}

	// Search the queue for this character and remove them.
	// TWeakObjectPtr comparison requires checking the raw pointer.
	const int32 RemovedCount = TurnQueue.RemoveAll(
		[this](const TWeakObjectPtr<AVBaseCharacter>& Entry)
		{
			return Entry.IsValid() && Entry.Get() == OwnerCharacter.Get();
		});

	if (RemovedCount > 0)
	{
		UE_LOG(LogTemp, Log,
			TEXT("UVCombatComponent [%s]: Removed from TurnQueue (%d entry removed). "
			     "Queue now has %d combatant(s)."),
			*OwnerCharacter->GetName(), RemovedCount, TurnQueue.Num());

		// If the removed character was at or before the current turn index,
		// decrement the index so the next character isn't skipped.
		// The battle manager will clamp/wrap CurrentTurnIndex as needed.
		// (This is a best-effort correction  -  full queue management is the battle manager's job.)
		if (CurrentTurnIndex >= TurnQueue.Num() && TurnQueue.Num() > 0)
		{
			CurrentTurnIndex = TurnQueue.Num() - 1;
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVCombatComponent [%s]: RemoveFromTurnQueue called but character was not in the queue."),
			*OwnerCharacter->GetName());
	}
}


// =============================================================================
// ACTION ECONOMY  -  USE FUNCTIONS
// =============================================================================

void UVCombatComponent::UsePrimaryAction()
{
	if (bPrimaryActionUsed)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVCombatComponent [%s]: UsePrimaryAction  -  Primary Action already used this turn. "
			     "Check CanUsePrimaryAction() before calling."),
			*GetOwner()->GetName());
		return;
	}

	bPrimaryActionUsed = true;

	// If all three action slots are now spent, automatically end the turn.
	// This handles the case where the player used all actions without manually confirming.
	if (AreAllActionsUsed())
	{
		EndTurn();
	}
}

void UVCombatComponent::UseReactionAction()
{
	if (bReactionActionUsed)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVCombatComponent [%s]: UseReactionAction  -  Reaction Action already used this turn."),
			*GetOwner()->GetName());
		return;
	}

	bReactionActionUsed = true;

	// Reactions are NOT checked for AreAllActionsUsed() here because a Reaction
	// can be spent on the ENEMY's turn  -  using it out-of-turn should not end this
	// character's own turn prematurely. Only Primary and Quick trigger auto-end.
}

void UVCombatComponent::UseQuickAction()
{
	if (bQuickActionUsed)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVCombatComponent [%s]: UseQuickAction  -  Quick Action already used this turn."),
			*GetOwner()->GetName());
		return;
	}

	bQuickActionUsed = true;

	// If all three action slots are now spent, automatically end the turn.
	if (AreAllActionsUsed())
	{
		EndTurn();
	}
}


// =============================================================================
// ACTION ECONOMY  -  QUERY FUNCTIONS
// =============================================================================

bool UVCombatComponent::CanUsePrimaryAction() const
{
	return !bPrimaryActionUsed;
}

bool UVCombatComponent::CanUseReactionAction() const
{
	return !bReactionActionUsed;
}

bool UVCombatComponent::CanUseQuickAction() const
{
	return !bQuickActionUsed;
}

bool UVCombatComponent::AreAllActionsUsed() const
{
	// Reaction is included in the "all used" check  -  if a player has no remaining
	// actions including their saved Reaction, their turn is completely spent.
	return bPrimaryActionUsed && bReactionActionUsed && bQuickActionUsed;
}


// =============================================================================
// BURST CHARGE NOTIFICATIONS
// =============================================================================

void UVCombatComponent::NotifyDamageDealt()
{
	if (!BurstSystem.IsValid())
	{
		return;   // Silently skip  -  BurstSystem missing is already logged at BeginPlay.
	}

	BurstSystem->AddBurstCharge(ValdruunConstants::BurstFillOnDamageDealt);
}

void UVCombatComponent::NotifyDamageTaken()
{
	if (!BurstSystem.IsValid())
	{
		return;
	}

	BurstSystem->AddBurstCharge(ValdruunConstants::BurstFillOnDamageTaken);
}

void UVCombatComponent::NotifyPerfectParry()
{
	if (!BurstSystem.IsValid())
	{
		return;
	}

	BurstSystem->AddBurstCharge(ValdruunConstants::BurstFillOnPerfectParry);

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Perfect parry! Burst +%.1f."),
		*GetOwner()->GetName(), ValdruunConstants::BurstFillOnPerfectParry);
}


// =============================================================================
// MOMENTUM NOTIFICATIONS
// =============================================================================

void UVCombatComponent::NotifyEnemyKilled()
{
	if (!MomentumGauge.IsValid())
	{
		// The momentum gauge may not be set on enemy characters (only party members
		// drive momentum). This is not an error  -  enemies call this too for kills,
		// but their MomentumGauge pointer may intentionally be null.
		UE_LOG(LogTemp, Verbose,
			TEXT("UVCombatComponent [%s]: NotifyEnemyKilled  -  no MomentumGauge assigned. "
			     "Momentum not added. (This is normal for enemy-controlled characters.)"),
			*GetOwner()->GetName());
		return;
	}

	MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnKill);

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Enemy killed  -  Momentum +%.1f."),
		*GetOwner()->GetName(), ValdruunConstants::MomentumOnKill);
}

void UVCombatComponent::NotifyBreakCompleted()
{
	if (!MomentumGauge.IsValid())
	{
		return;
	}

	MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnBreak);

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Break completed  -  Momentum +%.1f."),
		*GetOwner()->GetName(), ValdruunConstants::MomentumOnBreak);
}

void UVCombatComponent::NotifyChainReaction()
{
	if (!MomentumGauge.IsValid())
	{
		return;
	}

	MomentumGauge->AddMomentum(ValdruunConstants::MomentumOnChain);

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: Chain reaction  -  Momentum +%.1f."),
		*GetOwner()->GetName(), ValdruunConstants::MomentumOnChain);
}


// =============================================================================
// BATTLE SETUP
// =============================================================================

void UVCombatComponent::SetTurnQueue(const TArray<TWeakObjectPtr<AVBaseCharacter>>& NewQueue)
{
	TurnQueue        = NewQueue;
	CurrentTurnIndex = 0;

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: TurnQueue set with %d combatant(s)."),
		*GetOwner()->GetName(), TurnQueue.Num());

	// Sort immediately so the queue is ready to use.
	SortTurnQueueBySPD();
}

void UVCombatComponent::SortTurnQueueBySPD()
{
	// Sort descending by SPD  -  higher speed acts first (GDD § 3.1).
	// GetStatWithModifiers() is used so Slow / speed buff effects are factored in live.
	// Entries with invalid (dead/destroyed) pointers are sorted to the end.
	TurnQueue.Sort([](const TWeakObjectPtr<AVBaseCharacter>& A,
	                  const TWeakObjectPtr<AVBaseCharacter>& B)
	{
		const bool bAValid = A.IsValid();
		const bool bBValid = B.IsValid();

		// Invalid entries always sort below valid ones.
		if (!bAValid && !bBValid) return false;
		if (!bAValid)             return false;
		if (!bBValid)             return true;

		// Compare by live SPD stat (with all modifiers applied).
		const float SPD_A = A->GetStatWithModifiers().SPD;
		const float SPD_B = B->GetStatWithModifiers().SPD;
		return SPD_A > SPD_B;   // Higher SPD goes first.
	});

	UE_LOG(LogTemp, Log,
		TEXT("UVCombatComponent [%s]: TurnQueue sorted by SPD. %d combatant(s) in order."),
		*GetOwner()->GetName(), TurnQueue.Num());
}

void UVCombatComponent::SetMomentumGauge(UVMomentumGauge* Gauge)
{
	if (!Gauge)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVCombatComponent [%s]: SetMomentumGauge called with a null pointer. "
			     "Momentum will not be tracked for this character."),
			*GetOwner()->GetName());
	}

	MomentumGauge = Gauge;
}


// =============================================================================
// GAME SPEED HELPERS (Phase 33 Patch B)
// =============================================================================

float UVCombatComponent::GetTurnTransitionDelay() const
{
	// Route through VGameSpeedManager so locked moments (boss phase transition,
	// Burst Phase, etc.) automatically restore the real-time 1× delay.
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return ValdruunConstants::CombatTurnTransitionDelay;
	}

	UGameInstance* GI = Owner->GetGameInstance();
	if (!GI)
	{
		return ValdruunConstants::CombatTurnTransitionDelay;
	}

	UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
	if (!SpeedMgr)
	{
		return ValdruunConstants::CombatTurnTransitionDelay;
	}

	return SpeedMgr->GetTurnTransitionDelay();
}

float UVCombatComponent::GetEnemyActionDelay() const
{
	// Same routing pattern as GetTurnTransitionDelay().
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return ValdruunConstants::CombatEnemyActionDelay;
	}

	UGameInstance* GI = Owner->GetGameInstance();
	if (!GI)
	{
		return ValdruunConstants::CombatEnemyActionDelay;
	}

	UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
	if (!SpeedMgr)
	{
		return ValdruunConstants::CombatEnemyActionDelay;
	}

	return SpeedMgr->GetEnemyActionDelay();
}

// ── Phase 75 — Turn Queue Manipulation ────────────────────────────────────────

void UVCombatComponent::ShiftTurnQueueEntry(AVBaseCharacter* TargetCharacter, int32 Delta)
{
    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("ShiftTurnQueueEntry: null TargetCharacter"));
        return;
    }

    // Find the character's current position in the queue.
    int32 CurrentPos = INDEX_NONE;
    for (int32 i = 0; i < TurnQueue.Num(); ++i)
    {
        if (TurnQueue[i].Get() == TargetCharacter)
        {
            CurrentPos = i;
            break;
        }
    }

    if (CurrentPos == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("ShiftTurnQueueEntry: %s not found in TurnQueue"),
               *TargetCharacter->GetName());
        return;
    }

    // Can't shift before CurrentTurnIndex + 1 (can't act before or during current turn).
    const int32 EarliestAllowed = CurrentTurnIndex + 1;
    const int32 LatestAllowed   = TurnQueue.Num() - 1;
    const int32 NewPos          = FMath::Clamp(CurrentPos + Delta, EarliestAllowed, LatestAllowed);

    if (NewPos == CurrentPos)
    {
        return; // Already at target position — no-op.
    }

    // Perform the move: remove and re-insert at the target slot.
    TWeakObjectPtr<AVBaseCharacter> Entry = TurnQueue[CurrentPos];
    TurnQueue.RemoveAt(CurrentPos);
    TurnQueue.Insert(Entry, FMath::Min(NewPos, TurnQueue.Num()));

    OnTurnQueueChanged.Broadcast();
}

void UVCombatComponent::InsertTurnAfterCurrent(AVBaseCharacter* TargetCharacter)
{
    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("InsertTurnAfterCurrent: null TargetCharacter"));
        return;
    }

    // Find current position.
    int32 CurrentPos = INDEX_NONE;
    for (int32 i = 0; i < TurnQueue.Num(); ++i)
    {
        if (TurnQueue[i].Get() == TargetCharacter)
        {
            CurrentPos = i;
            break;
        }
    }

    if (CurrentPos == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("InsertTurnAfterCurrent: %s not found in TurnQueue"),
               *TargetCharacter->GetName());
        return;
    }

    const int32 TargetPos = CurrentTurnIndex + 1;
    if (CurrentPos == TargetPos)
    {
        return; // Already next in queue.
    }

    TWeakObjectPtr<AVBaseCharacter> Entry = TurnQueue[CurrentPos];
    TurnQueue.RemoveAt(CurrentPos);
    // After RemoveAt, if TargetPos was after CurrentPos it needs to be decremented by 1
    // because the array shifted down. Without this adjustment, Insert would land one slot too late.
    const int32 AdjustedTarget = (TargetPos > CurrentPos) ? TargetPos - 1 : TargetPos;
    TurnQueue.Insert(Entry, FMath::Min(AdjustedTarget, TurnQueue.Num()));

    OnTurnQueueChanged.Broadcast();
}

TArray<AVBaseCharacter*> UVCombatComponent::GetTurnQueueSnapshot() const
{
    TArray<AVBaseCharacter*> Snapshot;
    Snapshot.Reserve(TurnQueue.Num());

    for (const TWeakObjectPtr<AVBaseCharacter>& Entry : TurnQueue)
    {
        if (AVBaseCharacter* Char = Entry.Get())
        {
            Snapshot.Add(Char);
        }
    }

    return Snapshot;
}
