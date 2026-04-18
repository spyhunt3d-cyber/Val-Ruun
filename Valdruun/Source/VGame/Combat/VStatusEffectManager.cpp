#include "VStatusEffectManager.h"
#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVStatusEffectManager::UVStatusEffectManager()
{
	// Status effects are applied/removed by game events, never per-frame.
	// Disabling tick keeps this component lightweight.
	PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVStatusEffectManager::BeginPlay()
{
	Super::BeginPlay();

	// Cache the owning character so DoT calculations can read MaxHP
	// without needing the owner passed into every function call.
	OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());

	if (!OwnerCharacter.IsValid())
	{
		// This component must only be placed on AVBaseCharacter subclasses.
		// Placing it elsewhere will prevent DoT damage from working correctly.
		UE_LOG(LogTemp, Error,
			TEXT("UVStatusEffectManager [%s]: BeginPlay  -  owner is not an AVBaseCharacter. "
			     "This component must be attached to an AVBaseCharacter subclass."),
			*GetOwner()->GetName());
	}
}


// =============================================================================
// APPLYING EFFECTS
// =============================================================================

void UVStatusEffectManager::ApplyEffect(EVStatusEffect Type, AActor* Instigator)
{
	// None is not a real effect  -  guard against accidental calls with the sentinel value.
	if (Type == EVStatusEffect::None)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVStatusEffectManager [%s]: ApplyEffect called with EVStatusEffect::None. Ignored."),
			*GetOwner()->GetName());
		return;
	}

	// ── Special case: NullriftStack stacks up rather than refreshing ──────────
	if (Type == EVStatusEffect::NullriftStack)
	{
		const int32 ExistingIndex = FindEffectIndex(EVStatusEffect::NullriftStack);

		if (ExistingIndex != INDEX_NONE)
		{
			// Already have at least one stack. Try to add one more.
			if (ActiveEffects[ExistingIndex].Stacks >= ValdruunConstants::NullriftMaxStacks)
			{
				// Already at maximum corruption  -  adding more does nothing.
				UE_LOG(LogTemp, Warning,
					TEXT("UVStatusEffectManager [%s]: NullriftStack is already at max (%d). "
					     "No additional stack applied."),
					*GetOwner()->GetName(), ValdruunConstants::NullriftMaxStacks);
				return;
			}

			// Increment the existing stack count.
			ActiveEffects[ExistingIndex].Stacks++;

			UE_LOG(LogTemp, Log,
				TEXT("UVStatusEffectManager [%s]: NullriftStack increased to %d / %d."),
				*GetOwner()->GetName(),
				ActiveEffects[ExistingIndex].Stacks,
				ValdruunConstants::NullriftMaxStacks);
		}
		else
		{
			// First stack  -  create a new instance.
			FVStatusEffectInstance NewEffect;
			NewEffect.Type           = EVStatusEffect::NullriftStack;
			NewEffect.TurnsRemaining = 0;    // Persistent  -  no turn timer.
			NewEffect.Stacks         = 1;
			NewEffect.Instigator     = Instigator;
			ActiveEffects.Add(NewEffect);

			UE_LOG(LogTemp, Log,
				TEXT("UVStatusEffectManager [%s]: NullriftStack applied (1 / %d)."),
				*GetOwner()->GetName(), ValdruunConstants::NullriftMaxStacks);
		}
		return;
	}

	// ── All other effects: refresh if already active, otherwise add new ───────
	const int32 ExistingIndex = FindEffectIndex(Type);

	if (ExistingIndex != INDEX_NONE)
	{
		// Effect already present  -  reset the duration clock without re-stacking penalties.
		ActiveEffects[ExistingIndex].TurnsRemaining = GetDefaultDuration(Type);
		ActiveEffects[ExistingIndex].Instigator     = Instigator;

		UE_LOG(LogTemp, Verbose,
			TEXT("UVStatusEffectManager [%s]: %s refreshed (%d turns remaining)."),
			*GetOwner()->GetName(),
			*UEnum::GetValueAsString(Type),
			ActiveEffects[ExistingIndex].TurnsRemaining);
	}
	else
	{
		// New effect  -  add it to the active list.
		FVStatusEffectInstance NewEffect;
		NewEffect.Type           = Type;
		NewEffect.TurnsRemaining = GetDefaultDuration(Type);
		NewEffect.Stacks         = 1;
		NewEffect.Instigator     = Instigator;
		ActiveEffects.Add(NewEffect);

		UE_LOG(LogTemp, Log,
			TEXT("UVStatusEffectManager [%s]: %s applied (%d turns)."),
			*GetOwner()->GetName(),
			*UEnum::GetValueAsString(Type),
			NewEffect.TurnsRemaining);
	}
}


// =============================================================================
// REMOVING EFFECTS
// =============================================================================

void UVStatusEffectManager::RemoveEffect(EVStatusEffect Type)
{
	const int32 Index = FindEffectIndex(Type);

	if (Index == INDEX_NONE)
	{
		// Effect wasn't active  -  this is likely a wasted item use.
		// Log it so designers can catch incorrect cleanse triggers.
		UE_LOG(LogTemp, Warning,
			TEXT("UVStatusEffectManager [%s]: RemoveEffect called for %s, but it is not active."),
			*GetOwner()->GetName(),
			*UEnum::GetValueAsString(Type));
		return;
	}

	ActiveEffects.RemoveAt(Index);

	UE_LOG(LogTemp, Log,
		TEXT("UVStatusEffectManager [%s]: %s removed."),
		*GetOwner()->GetName(),
		*UEnum::GetValueAsString(Type));
}

void UVStatusEffectManager::RemoveNullriftStacks(int32 StacksToRemove)
{
	if (StacksToRemove <= 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVStatusEffectManager [%s]: RemoveNullriftStacks called with %d (must be > 0). Ignored."),
			*GetOwner()->GetName(), StacksToRemove);
		return;
	}

	const int32 Index = FindEffectIndex(EVStatusEffect::NullriftStack);

	if (Index == INDEX_NONE)
	{
		// No stacks to remove  -  character is already clean.
		UE_LOG(LogTemp, Warning,
			TEXT("UVStatusEffectManager [%s]: RemoveNullriftStacks called but no stacks are active."),
			*GetOwner()->GetName());
		return;
	}

	const int32 CurrentStacks = ActiveEffects[Index].Stacks;
	const int32 NewStacks     = FMath::Max(0, CurrentStacks - StacksToRemove);

	if (NewStacks <= 0)
	{
		// All stacks removed  -  delete the effect entry entirely.
		ActiveEffects.RemoveAt(Index);

		UE_LOG(LogTemp, Log,
			TEXT("UVStatusEffectManager [%s]: All %d NullriftStack(s) removed. Character is clean."),
			*GetOwner()->GetName(), CurrentStacks);
	}
	else
	{
		ActiveEffects[Index].Stacks = NewStacks;

		UE_LOG(LogTemp, Log,
			TEXT("UVStatusEffectManager [%s]: Removed %d NullriftStack(s). %d remain."),
			*GetOwner()->GetName(), StacksToRemove, NewStacks);
	}
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVStatusEffectManager::HasEffect(EVStatusEffect Type) const
{
	return FindEffectIndex(Type) != INDEX_NONE;
}

int32 UVStatusEffectManager::GetNullriftStacks() const
{
	const int32 Index = FindEffectIndex(EVStatusEffect::NullriftStack);
	return (Index != INDEX_NONE) ? ActiveEffects[Index].Stacks : 0;
}

bool UVStatusEffectManager::AreActionsBlocked() const
{
	// A character cannot act if Stunned (all actions lost), Frozen (no actions),
	// or Paranoid (acts randomly  -  the action resolver handles the random target,
	// but the character's normal action selection is bypassed entirely).
	return HasEffect(EVStatusEffect::Stun)
	    || HasEffect(EVStatusEffect::Frozen)
	    || HasEffect(EVStatusEffect::Paranoia);
}


// =============================================================================
// TURN PROCESSING
// =============================================================================

void UVStatusEffectManager::TickEffects()
{
	// Step 1: Deal DoT damage from any active Bleed, Poison, or Burn.
	// We read the array with a range-for here  -  safe because we haven't
	// modified the array yet. The RemoveAt pass happens in Step 3.
	for (const FVStatusEffectInstance& Effect : ActiveEffects)
	{
		if (Effect.Type == EVStatusEffect::Bleed
		 || Effect.Type == EVStatusEffect::Poison
		 || Effect.Type == EVStatusEffect::Burn)
		{
			ProcessDoTDamage(Effect);
		}
	}

	// Step 2: Decrement TurnsRemaining on all timed effects.
	// Persistent effects (NullriftStack, Frenzy) have TurnsRemaining == 0
	// and are skipped by the decrement so they are never accidentally expired.
	// Stagger is managed by VBreakSystem and is intentionally left alone here.
	for (FVStatusEffectInstance& Effect : ActiveEffects)
	{
		const bool bIsPersistent = (Effect.TurnsRemaining == 0);
		const bool bIsStagger    = (Effect.Type == EVStatusEffect::Stagger);

		if (!bIsPersistent && !bIsStagger)
		{
			Effect.TurnsRemaining = FMath::Max(0, Effect.TurnsRemaining - 1);
		}
	}

	// Step 3: Remove all effects that have expired (TurnsRemaining == 0 AND timed).
	// We iterate backwards so that RemoveAt doesn't invalidate the loop index.
	for (int32 i = ActiveEffects.Num() - 1; i >= 0; --i)
	{
		const bool bIsPersistent = (ActiveEffects[i].TurnsRemaining == 0)
		                        && (ActiveEffects[i].Type == EVStatusEffect::NullriftStack
		                         || ActiveEffects[i].Type == EVStatusEffect::Frenzy);
		const bool bIsStagger    = (ActiveEffects[i].Type == EVStatusEffect::Stagger);

		// Only remove effects that are timed AND have run out of turns.
		if (!bIsPersistent && !bIsStagger && ActiveEffects[i].TurnsRemaining <= 0)
		{
			UE_LOG(LogTemp, Log,
				TEXT("UVStatusEffectManager [%s]: %s expired and was removed."),
				*GetOwner()->GetName(),
				*UEnum::GetValueAsString(ActiveEffects[i].Type));

			ActiveEffects.RemoveAt(i);
		}
	}
}

void UVStatusEffectManager::ApplyStatModifiers(FVCharacterStats& InOutStats) const
{
	// ── NullriftStack: each stack applies a flat -20% to ALL stats ────────────
	// Applied multiplicatively per stack (GDD § 3.6):
	//   1 stack: × 0.80    (80% of base)
	//   2 stacks: × 0.80²  (64% of base)
	//   5 stacks: × 0.80⁵  (32.8% of base  -  full Nullrift corruption)
	const int32 NullriftStacks = GetNullriftStacks();
	if (NullriftStacks > 0)
	{
		// Compute the compound multiplier for all stacks at once.
		// Using FMath::Pow to avoid accumulating floating-point error in a loop.
		const float NullriftMultiplier =
			FMath::Pow(1.0f - ValdruunConstants::NullriftStatPenaltyPerStack, static_cast<float>(NullriftStacks));

		InOutStats.MaxHP  *= NullriftMultiplier;
		InOutStats.MaxMP  *= NullriftMultiplier;
		InOutStats.ATK    *= NullriftMultiplier;
		InOutStats.DEF    *= NullriftMultiplier;
		InOutStats.SPD    *= NullriftMultiplier;
		InOutStats.MAG    *= NullriftMultiplier;
		InOutStats.RES    *= NullriftMultiplier;
	}

	// ── Slow: halves SPD, character acts last ─────────────────────────────────
	if (HasEffect(EVStatusEffect::Slow))
	{
		InOutStats.SPD *= ValdruunConstants::SlowSPDMultiplier;
	}

	// ── Brunt: reduces DEF by 15% ─────────────────────────────────────────────
	if (HasEffect(EVStatusEffect::Brunt))
	{
		InOutStats.DEF *= (1.0f - ValdruunConstants::BruntDefPenalty);
	}

	// ── Frenzy: +50% ATK, -30% DEF ───────────────────────────────────────────
	// Note: Frenzy DEF stacks multiplicatively on top of Brunt if both are active.
	if (HasEffect(EVStatusEffect::Frenzy))
	{
		InOutStats.ATK *= (1.0f + ValdruunConstants::FrenzyATKBonus);
		InOutStats.DEF *= (1.0f - ValdruunConstants::FrenzyDEFPenalty);
	}

	// ── Dizzy: reduces hit-chance by 30% ─────────────────────────────────────
	// Multiplicative so it stacks cleanly with Blind and weather penalties.
	if (HasEffect(EVStatusEffect::Dizzy))
	{
		InOutStats.Accuracy *= (1.0f - ValdruunConstants::DizzyAccuracyPenalty);
	}

	// ── Blind: reduces hit-chance by 40% ─────────────────────────────────────
	// Stacks multiplicatively with Dizzy: both active → 0.70 × 0.60 = 0.42.
	if (HasEffect(EVStatusEffect::Blind))
	{
		InOutStats.Accuracy *= (1.0f - ValdruunConstants::BlindAccuracyPenalty);
	}
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

int32 UVStatusEffectManager::FindEffectIndex(EVStatusEffect Type) const
{
	// Linear search through the active effects array.
	// The array is small (max ~14 concurrent effects), so linear scan is fine.
	for (int32 i = 0; i < ActiveEffects.Num(); ++i)
	{
		if (ActiveEffects[i].Type == Type)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UVStatusEffectManager::ProcessDoTDamage(const FVStatusEffectInstance& Effect)
{
	// We need the owner to deal damage. If the reference was lost, bail out.
	if (!OwnerCharacter.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVStatusEffectManager: ProcessDoTDamage  -  OwnerCharacter is invalid. "
			     "Cannot deal DoT damage. Check that the owner is a living VBaseCharacter."));
		return;
	}

	// Compute the damage as a percentage of max HP.
	// All percentage constants are defined in VGameConstants.h.
	float DamagePercent = 0.0f;
	EVElementType DamageElement = EVElementType::None;

	switch (Effect.Type)
	{
	case EVStatusEffect::Bleed:
		DamagePercent  = ValdruunConstants::BleedDamagePerTurn;    // 5% max HP
		DamageElement  = EVElementType::None;                      // Physical
		break;

	case EVStatusEffect::Poison:
		DamagePercent  = ValdruunConstants::PoisonDamagePerTurn;   // 3% max HP
		DamageElement  = EVElementType::None;                      // Physical
		break;

	case EVStatusEffect::Burn:
		DamagePercent  = ValdruunConstants::BurnDamagePerTurn;     // 4% max HP
		DamageElement  = EVElementType::Fire;                      // Fire element
		break;

	default:
		// Only Bleed, Poison, and Burn deal DoT damage  -  nothing else should be here.
		UE_LOG(LogTemp, Error,
			TEXT("UVStatusEffectManager [%s]: ProcessDoTDamage called with non-DoT effect %s."),
			*GetOwner()->GetName(),
			*UEnum::GetValueAsString(Effect.Type));
		return;
	}

	// MaxHP is read via GetStatWithModifiers() so NullriftStack stat reduction
	// also affects how much DoT damage is dealt (reduced stats = reduced max HP = less DoT).
	const FVCharacterStats ModifiedStats = OwnerCharacter->GetStatWithModifiers();
	const float FinalDamage = ModifiedStats.MaxHP * DamagePercent;

	// Route through the character's TakeDamage so all hit reactions fire correctly.
	OwnerCharacter->TakeDamage(FinalDamage, DamageElement, Effect.Instigator.Get());

	UE_LOG(LogTemp, Verbose,
		TEXT("UVStatusEffectManager [%s]: %s dealt %.1f DoT damage (%.0f%% of %.1f MaxHP)."),
		*GetOwner()->GetName(),
		*UEnum::GetValueAsString(Effect.Type),
		FinalDamage,
		DamagePercent * 100.0f,
		ModifiedStats.MaxHP);
}

int32 UVStatusEffectManager::GetDefaultDuration(EVStatusEffect Type)
{
	// All duration constants are in VGameConstants.h.
	// 0 means "persistent" (no turn timer  -  cleared only by items/skills).
	switch (Type)
	{
	case EVStatusEffect::Bleed:        return ValdruunConstants::BleedDuration;     // 3 turns
	case EVStatusEffect::Poison:       return ValdruunConstants::PoisonDuration;    // 3 turns
	case EVStatusEffect::Burn:         return ValdruunConstants::BurnDuration;      // 3 turns
	case EVStatusEffect::Stun:         return ValdruunConstants::StunDuration;      // 1 turn
	case EVStatusEffect::Dizzy:        return ValdruunConstants::DizzyDuration;     // 2 turns
	case EVStatusEffect::Frozen:       return 1;                                    // 1 turn (not in constants  -  single turn)
	case EVStatusEffect::Blind:        return ValdruunConstants::BlindDuration;     // 2 turns
	case EVStatusEffect::Slow:         return ValdruunConstants::SlowDuration;      // 2 turns
	case EVStatusEffect::Paranoia:     return 1;                                    // 1 turn
	case EVStatusEffect::NullriftStack:return 0;                                    // Persistent
	case EVStatusEffect::Stagger:      return ValdruunConstants::StaggerDurationTurns; // 2 turns (managed by VBreakSystem)
	case EVStatusEffect::Frenzy:       return 0;                                    // Persistent until stacks clear
	case EVStatusEffect::Brunt:        return ValdruunConstants::BruntDuration;     // 3 turns
	case EVStatusEffect::Echo:         return ValdruunConstants::EchoDuration;      // 2 turns
	case EVStatusEffect::None:
	default:
		UE_LOG(LogTemp, Warning,
			TEXT("UVStatusEffectManager::GetDefaultDuration  -  unrecognized effect type. Returning 0."));
		return 0;
	}
}

FVCharacterStats UVStatusEffectManager::GetStatsWithModifiers(FVCharacterStats BaseStats) const
{
    // Value-copy wrapper for Blueprint. Blueprint cannot pass structs by mutable
    // reference, so we take BaseStats by value, run the in-place modifier on the
    // copy, then return it. C++ callers should use ApplyStatModifiers() directly
    // to avoid the copy overhead.
    ApplyStatModifiers(BaseStats);
    return BaseStats;
}
