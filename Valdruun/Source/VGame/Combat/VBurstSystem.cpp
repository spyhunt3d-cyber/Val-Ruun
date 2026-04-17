#include "VBurstSystem.h"
#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "World/VDifficultySubsystem.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVBurstSystem::UVBurstSystem()
{
	// Tick is disabled by default  -  only enabled while a Burst Phase is running.
	// Enabling tick all the time for a per-character bar that fills slowly
	// would waste CPU time on idle characters.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVBurstSystem::BeginPlay()
{
	Super::BeginPlay();

	// Cache the owning character so we can read their Level for the Lv10 bonus.
	OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());

	if (!OwnerCharacter.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVBurstSystem [%s]: BeginPlay  -  owner is not an AVBaseCharacter. "
			     "Level-based burst duration bonuses will not apply."),
			*GetOwner()->GetName());
	}
}

void UVBurstSystem::TickComponent(float DeltaTime, ELevelTick TickType,
                                   FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Only tick when a Burst Phase is active  -  this function should never
	// be reached otherwise because we disable tick outside of burst.
	if (!bIsBurstPhaseActive)
	{
		// Defensive guard: if somehow tick is still enabled without a burst phase,
		// disable it immediately to avoid wasted per-frame computation.
		SetComponentTickEnabled(false);
		return;
	}

	// Count down the burst window timer.
	BurstPhaseTimeRemaining = FMath::Max(0.0f, BurstPhaseTimeRemaining - DeltaTime);

	// End the phase when the timer reaches 0.
	if (BurstPhaseTimeRemaining <= 0.0f)
	{
		EndBurstPhase();
	}
}


// =============================================================================
// BURST BAR  -  FILLING
// =============================================================================

void UVBurstSystem::AddBurstCharge(float Amount)
{
	// Do not allow adding charge during an active Burst Phase.
	// The bar resets to 0 at burst start and charges again after it ends.
	if (bIsBurstPhaseActive)
	{
		return;
	}

	if (Amount <= 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVBurstSystem [%s]: AddBurstCharge called with non-positive Amount (%.1f). Ignored."),
			*GetOwner()->GetName(), Amount);
		return;
	}

	// Phase 94 — Read the live difficulty fill multiplier from VDifficultySubsystem.
	// Easy (WovenPath) = 1.4×, Normal (Unveiled) = 1.0×, Hard (Nullborn) = 0.75×.
	// Falls back to Normal if the subsystem is unavailable (e.g., editor PIE without game instance).
	UGameInstance* GI_Fill = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
	UVDifficultySubsystem* DS_Fill = GI_Fill ? GI_Fill->GetSubsystem<UVDifficultySubsystem>() : nullptr;
	const float FillMultiplier = DS_Fill ? DS_Fill->GetBurstBarFillMultiplier()
	                                      : ValdruunConstants::NormalBurstFillMultiplier;

	const float ScaledAmount = Amount * FillMultiplier;
	BurstBar = FMath::Clamp(BurstBar + ScaledAmount, 0.0f, ValdruunConstants::BurstBarMax);

	UE_LOG(LogTemp, Verbose,
		TEXT("UVBurstSystem [%s]: Burst bar +%.1f (scaled) = %.1f / %.1f"),
		*GetOwner()->GetName(), ScaledAmount, BurstBar, ValdruunConstants::BurstBarMax);

	// Automatically trigger Burst Phase when the bar is completely full.
	if (BurstBar >= ValdruunConstants::BurstBarMax)
	{
		TriggerBurstPhase();
	}
}

float UVBurstSystem::GetBurstBarPercent() const
{
	// Avoid division by zero in case BurstBarMax is ever misconfigured.
	if (ValdruunConstants::BurstBarMax <= 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVBurstSystem: GetBurstBarPercent  -  BurstBarMax is 0 or negative. "
			     "Check VGameConstants.h. Returning 0."));
		return 0.0f;
	}

	return BurstBar / ValdruunConstants::BurstBarMax;
}


// =============================================================================
// BURST PHASE
// =============================================================================

void UVBurstSystem::TriggerBurstPhase()
{
	if (bIsBurstPhaseActive)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVBurstSystem [%s]: TriggerBurstPhase called while already in Burst Phase. "
			     "This is likely a double-trigger. Ignoring."),
			*GetOwner()->GetName());
		return;
	}

	// Reset the bar to 0  -  it refills from scratch during the next turn cycle.
	BurstBar               = 0.0f;
	bIsBurstPhaseActive    = true;

	// Phase 94 — Read live difficulty for burst window duration.
	// Hard (Nullborn) applies a -1.0 s penalty via GetBurstPhaseDuration.
	UGameInstance* GI_Burst = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
	UVDifficultySubsystem* DS_Burst = GI_Burst ? GI_Burst->GetSubsystem<UVDifficultySubsystem>() : nullptr;
	const EVDifficulty LiveDifficulty = DS_Burst ? DS_Burst->GetCurrentDifficulty() : EVDifficulty::Unveiled;
	BurstPhaseTimeRemaining = GetBurstPhaseDuration(LiveDifficulty);

	// Enable Tick so TickComponent counts down the burst window every frame.
	SetComponentTickEnabled(true);

	UE_LOG(LogTemp, Log,
		TEXT("UVBurstSystem [%s]: BURST PHASE started! Window = %.1f seconds."),
		*GetOwner()->GetName(), BurstPhaseTimeRemaining);

	// Broadcast so VCombatComponent can pause enemy AI
	// and VHUD can activate Music Layer 4 and show burst effects.
	OnBurstPhaseStarted.Broadcast();
}

void UVBurstSystem::EndBurstPhase()
{
	if (!bIsBurstPhaseActive)
	{
		// Guard: don't broadcast or log spuriously if nothing was active.
		return;
	}

	bIsBurstPhaseActive     = false;
	BurstPhaseTimeRemaining = 0.0f;

	// Disable Tick  -  no need to run per-frame logic when burst is inactive.
	SetComponentTickEnabled(false);

	UE_LOG(LogTemp, Log,
		TEXT("UVBurstSystem [%s]: Burst Phase ended."),
		*GetOwner()->GetName());

	// Broadcast so VCombatComponent resumes enemy AI and VHUD fades Music Layer 4.
	OnBurstPhaseEnded.Broadcast();
}

bool UVBurstSystem::IsBurstPhaseActive() const
{
	return bIsBurstPhaseActive;
}

float UVBurstSystem::GetBurstPhaseDuration(EVDifficulty CurrentDifficulty) const
{
	// Start from the base duration defined in VGameConstants.h (4.0 seconds).
	float Duration = ValdruunConstants::BurstPhaseDurationBase;

	// Level 10+ bonus: Burst Phase extends by 1 second (GDD § 3.1 / § 5.2).
	// Read the owner's actual level  -  the bonus applies the moment they hit 10.
	if (OwnerCharacter.IsValid()
	    && OwnerCharacter->BaseStats.Level >= 10)
	{
		Duration += ValdruunConstants::BurstPhaseDurationLv10Bonus;   // +1.0 second
	}

	// Hard difficulty penalty: Burst window is 1 second shorter (GDD § 4.1).
	if (CurrentDifficulty == EVDifficulty::Nullborn)
	{
		Duration += ValdruunConstants::HardBurstPhasePenalty;   // -1.0 second (value is negative)
	}

	// Never allow the window to be shorter than 1.0 second.
	// Even stacked penalties (Hard + no level bonus) shouldn't produce a degenerate 0-second window.
	const float MinimumBurstDuration = 1.0f;
	Duration = FMath::Max(Duration, MinimumBurstDuration);

	return Duration;
}
