#include "VBreakSystem.h"
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVBreakSystem::UVBreakSystem()
{
	// The break system reacts to combat events (attacks hitting)  -  no per-frame update needed.
	PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// SETUP
// =============================================================================

void UVBreakSystem::InitializeShields(const TArray<EVElementType>& BaseElements, EVDifficulty Difficulty)
{
	// Start from the base configuration the designer provided.
	TArray<EVElementType> AdjustedElements = BaseElements;

	// Apply the difficulty layer count modifier (GDD § 3.2 and VGameConstants.h).
	int32 LayerModifier = 0;

	switch (Difficulty)
	{
	case EVDifficulty::WovenPath:
		LayerModifier = ValdruunConstants::EasyNullShieldModifier;   // -1
		break;
	case EVDifficulty::Unveiled:
		LayerModifier = ValdruunConstants::NormalNullShieldModifier;  // 0
		break;
	case EVDifficulty::Nullborn:
		LayerModifier = ValdruunConstants::HardNullShieldModifier;    // +1
		break;
	default:
		UE_LOG(LogTemp, Error,
			TEXT("UVBreakSystem [%s]: InitializeShields  -  unrecognized EVDifficulty value. "
			     "Using Normal difficulty modifier (0)."),
			*GetOwner()->GetName());
		LayerModifier = 0;
		break;
	}

	if (LayerModifier < 0)
	{
		// Easy mode: remove one layer from the outermost end.
		// Clamped so the enemy always has at least 1 layer even on Easy.
		const int32 LayersToRemove = FMath::Min(FMath::Abs(LayerModifier), AdjustedElements.Num() - 1);
		for (int32 i = 0; i < LayersToRemove; ++i)
		{
			AdjustedElements.RemoveAt(0);   // Remove outermost (index 0)
		}
	}
	else if (LayerModifier > 0)
	{
		// Hard mode: add one layer by duplicating the current outermost element.
		// This means the player must break through one extra outer layer of the same type.
		for (int32 i = 0; i < LayerModifier; ++i)
		{
			if (AdjustedElements.Num() > 0)
			{
				AdjustedElements.Insert(AdjustedElements[0], 0);
			}
		}
	}

	// Ensure the final list always has at least one layer.
	// A zero-layer enemy would be immediately Staggerable, which is never the intent.
	if (AdjustedElements.Num() == 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVBreakSystem [%s]: InitializeShields  -  shield list is empty after difficulty adjustment. "
			     "Adding one None-element fallback layer to prevent immediate Stagger."),
			*GetOwner()->GetName());
		AdjustedElements.Add(EVElementType::None);
	}

	// Apply to the live shield stack and save a copy for ResetForNewBattle().
	ShieldLayers           = AdjustedElements;
	BaseShieldConfiguration = AdjustedElements;

	// Clear any leftover stagger state from a previous encounter.
	bIsStaggered           = false;
	StaggerTurnsRemaining  = 0;

	UE_LOG(LogTemp, Log,
		TEXT("UVBreakSystem [%s]: Shields initialized  -  %d layer(s), difficulty modifier %+d."),
		*GetOwner()->GetName(), ShieldLayers.Num(), LayerModifier);
}


// =============================================================================
// BREAKING LAYERS
// =============================================================================

bool UVBreakSystem::TryBreakLayer(EVElementType AttackElement)
{
	// No shields to break  -  not an error, just return false so the caller
	// knows to treat this as a normal hit with no break interaction.
	if (ShieldLayers.Num() == 0)
	{
		return false;
	}

	// Check break condition:
	//   (a) Attack element matches the outermost shield layer's element, OR
	//   (b) Attack element is Null  -  the Seraphveil anti-element bypasses all shields.
	const EVElementType OutermostLayer = ShieldLayers[0];
	const bool bElementMatch     = (AttackElement == OutermostLayer);
	const bool bNullBypass       = (AttackElement == EVElementType::Null);

	if (!bElementMatch && !bNullBypass)
	{
		// Hit did not match  -  no shield broken.
		return false;
	}

	// A match (or Null bypass)  -  break the outermost layer.
	BreakOutermostLayer();
	return true;
}

void UVBreakSystem::ForceBreakLayer()
{
	if (ShieldLayers.Num() == 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVBreakSystem [%s]: ForceBreakLayer called but no shield layers remain. "
			     "Check the caller  -  ForceBreakLayer should only fire when shields exist."),
			*GetOwner()->GetName());
		return;
	}

	// Shield-break skills bypass element requirements  -  just remove the layer.
	BreakOutermostLayer();
}


// =============================================================================
// STAGGER STATE
// =============================================================================

void UVBreakSystem::ApplyStagger()
{
	// Guard against double-applying Stagger (can happen if multiple hits land
	// on the same frame as the last shield breaks).
	if (bIsStaggered)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVBreakSystem [%s]: ApplyStagger called but character is already Staggered. "
			     "Resetting stagger duration to full."),
			*GetOwner()->GetName());
	}

	bIsStaggered          = true;
	StaggerTurnsRemaining = ValdruunConstants::StaggerDurationTurns;   // 2 turns

	UE_LOG(LogTemp, Log,
		TEXT("UVBreakSystem [%s]: STAGGER applied! Enemy loses next turn and takes ×%.1f damage for %d turns."),
		*GetOwner()->GetName(),
		ValdruunConstants::StaggerDamageMultiplier,
		ValdruunConstants::StaggerDurationTurns);

	// Notify HUD and VFX  -  the stagger visual (flash + UI indicator) fires from here.
	OnStaggerApplied.Broadcast();
}

void UVBreakSystem::TickStagger()
{
	// Nothing to tick if not currently Staggered.
	if (!bIsStaggered)
	{
		return;
	}

	// Decrement the remaining stagger turns. Clamp to 0 to avoid going negative.
	StaggerTurnsRemaining = FMath::Max(0, StaggerTurnsRemaining - 1);

	UE_LOG(LogTemp, Verbose,
		TEXT("UVBreakSystem [%s]: Stagger ticked  -  %d turn(s) remaining."),
		*GetOwner()->GetName(), StaggerTurnsRemaining);

	if (StaggerTurnsRemaining <= 0)
	{
		// Stagger has expired  -  clear the flag and restore the shield stack.
		// After Stagger ends, the enemy's shields do NOT come back (they must be
		// re-initialized at the next encounter start via InitializeShields).
		bIsStaggered = false;

		UE_LOG(LogTemp, Log,
			TEXT("UVBreakSystem [%s]: Stagger has ended."),
			*GetOwner()->GetName());

		OnStaggerCleared.Broadcast();
	}
}

void UVBreakSystem::ResetForNewBattle()
{
	// Restore the shield stack from the saved post-difficulty configuration.
	// If InitializeShields() was never called, BaseShieldConfiguration is empty,
	// and the enemy simply starts with no shields (which is valid for trivial enemies).
	ShieldLayers          = BaseShieldConfiguration;
	bIsStaggered          = false;
	StaggerTurnsRemaining = 0;

	UE_LOG(LogTemp, Log,
		TEXT("UVBreakSystem [%s]: Reset for new battle  -  %d shield layer(s) restored."),
		*GetOwner()->GetName(), ShieldLayers.Num());
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVBreakSystem::IsStaggered() const
{
	return bIsStaggered;
}

int32 UVBreakSystem::GetLayerCount() const
{
	return ShieldLayers.Num();
}

float UVBreakSystem::GetIncomingDamageMultiplier() const
{
	// While Staggered: incoming damage is multiplied by 1.5x.
	// Otherwise: damage is not modified by this system (other modifiers apply elsewhere).
	return bIsStaggered ? ValdruunConstants::StaggerDamageMultiplier : 1.0f;
}

bool UVBreakSystem::HasShields() const
{
	return ShieldLayers.Num() > 0;
}

int32 UVBreakSystem::GetBaseShieldCount() const
{
	// BaseShieldConfiguration is saved by InitializeShields() after applying the
	// difficulty modifier. Its size is the total shields this enemy started with.
	// Returns 0 if InitializeShields() was never called (no-shield characters).
	return BaseShieldConfiguration.Num();
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVBreakSystem::BreakOutermostLayer()
{
	// Remove the outermost (index 0) shield layer.
	const EVElementType BrokenLayer = ShieldLayers[0];
	ShieldLayers.RemoveAt(0);

	UE_LOG(LogTemp, Log,
		TEXT("UVBreakSystem [%s]: Shield layer broken! (%s element)  -  %d layer(s) remaining."),
		*GetOwner()->GetName(),
		*UEnum::GetValueAsString(BrokenLayer),
		ShieldLayers.Num());

	// If all layers are gone, the enemy is now Staggered.
	if (ShieldLayers.Num() == 0)
	{
		ApplyStagger();
	}
}
