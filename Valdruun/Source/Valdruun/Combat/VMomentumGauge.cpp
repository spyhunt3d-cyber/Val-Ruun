#include "VMomentumGauge.h"
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVMomentumGauge::UVMomentumGauge()
{
	// Momentum changes are event-driven (kills, breaks, skill use)  -  no per-frame tick needed.
	PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ADDING MOMENTUM
// =============================================================================

void UVMomentumGauge::AddMomentum(float Amount)
{
	if (Amount <= 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVMomentumGauge [%s]: AddMomentum called with Amount <= 0 (%.1f). "
			     "Use SpendMomentum() for negative changes."),
			*GetOwner()->GetName(), Amount);
		return;
	}

	const float PreviousMomentum = CurrentMomentum;

	// Add the amount and clamp at the maximum (100.0).
	CurrentMomentum = FMath::Clamp(
		CurrentMomentum + Amount,
		0.0f,
		ValdruunConstants::MomentumGaugeMax);

	UE_LOG(LogTemp, Verbose,
		TEXT("UVMomentumGauge: Momentum +%.1f → %.1f / %.1f (was %.1f)"),
		Amount, CurrentMomentum, ValdruunConstants::MomentumGaugeMax, PreviousMomentum);

	// Notify the HUD so the gauge bar updates immediately.
	OnMomentumChanged.Broadcast(CurrentMomentum, ValdruunConstants::MomentumGaugeMax);
}


// =============================================================================
// SPENDING MOMENTUM
// =============================================================================

bool UVMomentumGauge::SpendMomentum(float Amount)
{
	if (Amount <= 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVMomentumGauge [%s]: SpendMomentum called with Amount <= 0 (%.1f). "
			     "Use AddMomentum() for positive changes."),
			*GetOwner()->GetName(), Amount);
		return false;
	}

	if (CurrentMomentum < Amount)
	{
		// Not enough momentum  -  return false so the skill system knows not to fire.
		UE_LOG(LogTemp, Verbose,
			TEXT("UVMomentumGauge: Insufficient momentum  -  skill costs %.1f, gauge has %.1f."),
			Amount, CurrentMomentum);
		return false;
	}

	CurrentMomentum -= Amount;

	UE_LOG(LogTemp, Log,
		TEXT("UVMomentumGauge: Momentum spent %.1f → %.1f remaining."),
		Amount, CurrentMomentum);

	// Notify the HUD.
	OnMomentumChanged.Broadcast(CurrentMomentum, ValdruunConstants::MomentumGaugeMax);
	return true;
}

bool UVMomentumGauge::HasEnoughMomentum(float Amount) const
{
	return CurrentMomentum >= Amount;
}


// =============================================================================
// HUD / UI HELPERS
// =============================================================================

float UVMomentumGauge::GetMomentumPercent() const
{
	// Guard against divide-by-zero if MomentumGaugeMax is ever misconfigured.
	if (ValdruunConstants::MomentumGaugeMax <= 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVMomentumGauge: GetMomentumPercent  -  MomentumGaugeMax is 0 or negative. "
			     "Check VGameConstants.h."));
		return 0.0f;
	}

	return CurrentMomentum / ValdruunConstants::MomentumGaugeMax;
}


// =============================================================================
// BATTLE LIFECYCLE
// =============================================================================

void UVMomentumGauge::ResetForNewBattle()
{
	CurrentMomentum = 0.0f;

	UE_LOG(LogTemp, Log,
		TEXT("UVMomentumGauge: Reset for new battle  -  momentum cleared to 0."));

	// Broadcast so the HUD gauge clears immediately when the battle starts.
	OnMomentumChanged.Broadcast(CurrentMomentum, ValdruunConstants::MomentumGaugeMax);
}
