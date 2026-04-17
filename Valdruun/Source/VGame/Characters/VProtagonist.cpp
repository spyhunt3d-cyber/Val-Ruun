#include "VProtagonist.h"
#include "VGameConstants.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

// VHalfRaceComponent manages the dual racial passive system (stat modifiers, phase tracking).
// The component is created in the constructor and initialized via CompleteCharacterCreation().
#include "VHalfRaceComponent.h"

// VHalfRacePassiveManager implements the full executable logic for all 8 half-race passives.
// Phase 1 activates in CompleteCharacterCreation(); Phase 2 activates in ApplyLandmarkBonus(15).
#include "VHalfRacePassiveManager.h"

// VOverworldFollowSubsystem  -  receives the protagonist's position each frame
// to build the shared breadcrumb trail used by all party followers (Phase 15B).
#include "World/VOverworldFollowSubsystem.h"

// Phase 79 — Underwater Movement & Tidestone System.
// VUnderwaterMovementComponent handles eligibility, speed scaling, and the
// global VGameEventDispatcher::bIsUnderwater flag for the protagonist.
#include "World/VUnderwaterMovementComponent.h"
#include "VCompanion.h"
#include "Companions/VCompanionManager.h"
#include "EngineUtils.h"  // TActorIterator

// VExperienceManager  -  the protagonist registers here at BeginPlay so GrantXP()
// can call AddXP() on this actor and detect level-ups (Phase 16).
#include "Progression/VExperienceManager.h"

// Niagara TODO: Add "Niagara" to PrivateDependencyModuleNames in Valdruun.Build.cs,
// then uncomment the include below to use UNiagaraComponent at runtime.
// #include "NiagaraComponent.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVProtagonist::AVProtagonist()
{
	// The shadow transition uses per-frame lerping, so Tick must be available.
	// We start with it DISABLED and only turn it on during ResolveFromShadow().
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Create the racial passive component. Initialize() is called later from
	// CompleteCharacterCreation() after the player has chosen their race.
	HalfRaceComponent = CreateDefaultSubobject<UVHalfRaceComponent>(TEXT("HalfRaceComponent"));

	// Create the full passive logic component (Phase 52). InitializePassives() is called
	// from CompleteCharacterCreation(); ActivatePhase2() is called from ApplyLandmarkBonus(15).
	HalfRacePassiveManager = CreateDefaultSubobject<UVHalfRacePassiveManager>(TEXT("HalfRacePassiveManager"));

	// Phase 79 — Underwater Movement. BeginPlay caches VHalfRaceComponent and
	// VEquipmentComponent so eligibility checks do not repeat FindComponentByClass each call.
	UnderwaterMovementComponent = CreateDefaultSubobject<UVUnderwaterMovementComponent>(TEXT("UnderwaterMovementComponent"));

	// The EyeLightComponent for the white eye-lights is created here but
	// requires the Niagara module in Build.cs before it can be used.
	// Niagara TODO: Uncomment once Build.cs includes "Niagara":
	// EyeLightComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("EyeLightComponent"));
	// EyeLightComponent->SetupAttachment(GetMesh()); // Attach to character mesh
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVProtagonist::BeginPlay()
{
	Super::BeginPlay();

	// Validate that the shadow MPC was assigned in the editor.
	// If it's null, the shadow state will have no visual effect  -  catch this early.
	if (!ShadowMPC)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVProtagonist [%s]: BeginPlay  -  ShadowMPC is not assigned. "
			     "Assign the Shadow Material Parameter Collection in the Blueprint editor."),
			*GetName());
	}

	// Register with VExperienceManager so GrantXP() can call AddXP() on this actor
	// and detect level-ups for widget display. Uses "Protagonist" as the stable registry key.
	// Re-registered each BeginPlay so the reference stays valid across level transitions.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UVExperienceManager* ExpMgr = GI->GetSubsystem<UVExperienceManager>())
		{
			ExpMgr->RegisterCharacter(FName(TEXT("Protagonist")), this,
			                          FText::FromString(TEXT("Protagonist")));
		}
	}

	// On game start the protagonist IS a shadow  -  initialize the MPC to full intensity.
	if (bIsShadow && ShadowMPC)
	{
		if (UMaterialParameterCollectionInstance* MPC_Instance =
		        GetWorld()->GetParameterCollectionInstance(ShadowMPC))
		{
			// "ShadowIntensity" = 1.0 means the shadow material is at full strength.
			// See ValdruunConstants::ShadowResolutionDuration for the transition spec.
			const bool bSet = MPC_Instance->SetScalarParameterValue(
				TEXT("ShadowIntensity"), 1.0f);

			if (!bSet)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("AVProtagonist [%s]: BeginPlay  -  Could not set 'ShadowIntensity' on ShadowMPC. "
					     "Verify the parameter name matches the MPC asset."),
					*GetName());
			}
		}
	}
	else if (ShadowMPC)
	{
		// Shadow has already been resolved (loaded from a save where bIsShadow == false,
		// or after character creation). Explicitly zero the MPC parameter so a stale
		// editor default or a previous scene value does not leave the protagonist
		// rendering as a silhouette on level reload.
		if (UMaterialParameterCollectionInstance* MPC_Instance =
		        GetWorld()->GetParameterCollectionInstance(ShadowMPC))
		{
			MPC_Instance->SetScalarParameterValue(TEXT("ShadowIntensity"), 0.0f);
		}
	}
}

void AVProtagonist::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Unregister from VExperienceManager so the registry does not hold a stale pointer
	// to a destroyed actor. This fires on level unload, actor destroy, or game exit.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UVExperienceManager* ExpMgr = GI->GetSubsystem<UVExperienceManager>())
		{
			ExpMgr->UnregisterCharacter(FName(TEXT("Protagonist")));
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AVProtagonist::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Push our current world position into the shared party trail buffer.
	// This MUST run at the top of every tick  -  before companions or pets read
	// GetTrailPosition()  -  so all followers are reading this frame's updated data.
	// Tick is disabled until ResolveFromShadow() enables it (after character creation),
	// so the trail only starts recording once the protagonist has a visible form.
	if (UVOverworldFollowSubsystem* Trail =
	        GetGameInstance()
	            ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
	            : nullptr)
	{
		Trail->UpdateTrail();
	}

	// Only execute shadow transition logic when ResolveFromShadow() has started.
	if (!bIsResolvingFromShadow)
	{
		return;
	}

	// Advance the progress from 0.0 → 1.0 over ShadowResolutionDuration seconds.
	// Progress represents how "resolved" the character is (0 = shadow, 1 = full).
	const float ProgressDelta = DeltaTime / ValdruunConstants::ShadowResolutionDuration;
	ShadowResolutionProgress  = FMath::Min(1.0f, ShadowResolutionProgress + ProgressDelta);

	// Drive the MPC parameter: ShadowIntensity goes from 1.0 (shadow) to 0.0 (resolved).
	if (ShadowMPC)
	{
		if (UMaterialParameterCollectionInstance* MPC_Instance =
		        GetWorld()->GetParameterCollectionInstance(ShadowMPC))
		{
			const float ShadowIntensity = 1.0f - ShadowResolutionProgress;
			MPC_Instance->SetScalarParameterValue(TEXT("ShadowIntensity"), ShadowIntensity);
		}
	}

	// Check if the transition has finished.
	if (ShadowResolutionProgress >= 1.0f)
	{
		// Transition complete  -  clear shadow state.
		// NOTE: We do NOT disable Tick here. Tick must remain active for
		// VOverworldFollowSubsystem::UpdateTrail() to keep recording position
		// history every frame for the party follower trail (Phase 15B).
		bIsResolvingFromShadow = false;
		bIsShadow              = false;

		// Deactivate the eye-light Niagara system  -  shadow is gone.
		// Niagara TODO: Uncomment once UNiagaraComponent is available:
		// if (EyeLightComponent)
		// {
		//     EyeLightComponent->Deactivate();
		// }

		UE_LOG(LogTemp, Log,
			TEXT("AVProtagonist [%s]: Shadow resolution complete."), *GetName());

		// Notify Blueprint that the transition finished.
		// Use this event to trigger the post-creation cutscene.
		OnShadowResolved();
	}
}


// =============================================================================
// SHADOW STATE
// =============================================================================

void AVProtagonist::ResolveFromShadow()
{
	// Guard: cannot resolve twice.
	if (!bIsShadow)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVProtagonist [%s]: ResolveFromShadow() called but bIsShadow is already false."),
			*GetName());
		return;
	}

	// Guard: creation must be complete before resolving.
	// The shadow should only resolve after the character creation screen closes.
	if (!bCreationComplete)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVProtagonist [%s]: ResolveFromShadow() called before character creation was completed. "
			     "Call CompleteCharacterCreation() first."),
			*GetName());
		return;
	}

	UE_LOG(LogTemp, Log,
		TEXT("AVProtagonist [%s]: Shadow resolution starting  -  will complete in %.2f seconds."),
		*GetName(), ValdruunConstants::ShadowResolutionDuration);

	// Reset progress and start the per-frame transition in Tick().
	ShadowResolutionProgress = 0.0f;
	bIsResolvingFromShadow   = true;

	// Enable Tick so the per-frame lerp runs.
	SetActorTickEnabled(true);
}


// =============================================================================
// CHARACTER CREATION
// =============================================================================

void AVProtagonist::CompleteCharacterCreation(
	const FString& Name,
	EVRaceType     Race,
	EVHalfRaceType HalfRace,
	EVClassType    Class,
	EVWeaponType   Weapon,
	int32          Origin)
{
	// Validate that creation hasn't already happened.
	if (bCreationComplete)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVProtagonist [%s]: CompleteCharacterCreation() called but creation is already complete. Ignored."),
			*GetName());
		return;
	}

	// Validate OriginChoice  -  must be 0, 1, 2, or 3.
	if (Origin < 0 || Origin > 3)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVProtagonist [%s]: CompleteCharacterCreation()  -  OriginChoice %d is out of range [0–3]. Defaulting to 0."),
			*GetName(), Origin);
		Origin = 0;
	}

	// Store all creation choices.
	CharacterName  = Name;
	PrimaryRace    = Race;
	SecondaryRace  = HalfRace;
	ChosenClass    = Class;
	ChosenWeapon   = Weapon;
	OriginChoice   = Origin;
	bCreationComplete = true;

	UE_LOG(LogTemp, Log,
		TEXT("AVProtagonist: Character creation complete  -  Name: '%s', Race: %s, HalfRace: %s, "
		     "Class: %s, Weapon: %s, Origin: %d"),
		*CharacterName,
		*UEnum::GetValueAsString(PrimaryRace),
		*UEnum::GetValueAsString(SecondaryRace),
		*UEnum::GetValueAsString(ChosenClass),
		*UEnum::GetValueAsString(ChosenWeapon),
		OriginChoice);

	// Initialize the racial passive component with the chosen races.
	// Primary passive activates immediately; secondary dormant until Level 15.
	if (HalfRaceComponent)
	{
		HalfRaceComponent->Initialize(PrimaryRace, SecondaryRace);
	}

	// Initialize the full half-race passive logic (Phase 52).
	// This activates Phase 1 of the chosen half-race passive immediately.
	// Phase 2 will be activated at Level 15 via ApplyLandmarkBonus(15).
	if (HalfRacePassiveManager)
	{
		HalfRacePassiveManager->InitializePassives(SecondaryRace);
	}

	// Phase 6 TODO: Apply OriginChoice reputation bonuses via VCityStanding or VQuestManager.
	// The four bonuses are:
	//   0 = +5 Selmyra Standing    (VCityIDs::Fraterna)
	//   1 = +5 Unveiled Rank       (VQuestManager flag)
	//   2 = +5 Ferakhul Standing   (VCityIDs::Maulvast)
	//   3 = +5 Maren Contact Access (VCityIDs::Tidegate)

	// Shadow resolution begins immediately after creation is committed.
	ResolveFromShadow();
}


// =============================================================================
// OVERRIDES  -  STAT GROWTH
// =============================================================================

void AVProtagonist::ApplyStatGrowth()
{
	// Phase 4 TODO: Implement protagonist stat growth using the chosen class's
	// grade table from GDD Technical § 5.4.
	//
	// Grade → per-level HP/MP gain (example values  -  confirm with GDD):
	//   S = +12 HP or +8 non-HP stat
	//   A = +9 HP or +6 non-HP stat
	//   B = +7 HP or +4 non-HP stat
	//   C = +5 HP or +3 non-HP stat
	//   D = +3 HP or +1 non-HP stat
	//
	// Example for Ruinedge (HP: A, MP: C, ATK: S, DEF: C, SPD: B, MAG: D, RES: C):
	//   BaseStats.MaxHP  += 9;
	//   BaseStats.MaxMP  += 5;
	//   BaseStats.ATK    += 8;
	//   BaseStats.DEF    += 3;
	//   BaseStats.SPD    += 4;
	//   BaseStats.MAG    += 1;
	//   BaseStats.RES    += 3;
	//   BaseStats.CurrentHP = BaseStats.MaxHP; // Fully heal on level-up (standard RPG convention)
	//   BaseStats.CurrentMP = BaseStats.MaxMP;

	UE_LOG(LogTemp, Verbose,
		TEXT("AVProtagonist [%s]: ApplyStatGrowth()  -  Phase 4 TODO: apply class growth grades."),
		*GetName());
}


// =============================================================================
// OVERRIDES  -  LANDMARK BONUSES
// =============================================================================

void AVProtagonist::ApplyLandmarkBonus(int32 NewLevel)
{
	// Fire the shared landmark bonuses defined in AVBaseCharacter first.
	Super::ApplyLandmarkBonus(NewLevel);

	// Handle protagonist-specific milestone events.
	switch (NewLevel)
	{
	case 15:
		// Lv15: Activate the half-race secondary passive permanently.
		// VHalfRaceComponent handles stat modifier side; VHalfRacePassiveManager
		// handles complex conditional logic side. Both must activate here.
		if (HalfRaceComponent)
		{
			HalfRaceComponent->ActivateSecondaryPassive();
		}
		// Activate Phase 2 of the full passive logic.
		// This also sets bHalfRaceDualActive = true (the Voryn interaction flag).
		if (HalfRacePassiveManager)
		{
			HalfRacePassiveManager->ActivatePhase2();
		}
		UE_LOG(LogTemp, Log,
			TEXT("AVProtagonist [%s]: Lv15  -  Half-race secondary passive activated "
			     "(both HalfRaceComponent and HalfRacePassiveManager)."),
			*GetName());
		break;

	case 30:
		// Lv30: Full Mastery  -  protagonist chooses one stat for a permanent S-tier boost.
		// GDD § 5 — Progression: one-time choice from ATK/DEF/MAG/RES/SPD/MaxHP/MaxMP.
		// Only broadcast if a choice hasn't been made yet — this guard prevents the screen
		// from reopening on NG+ restores where SelectedMasteryBonus is already set.
		if (SelectedMasteryBonus == EVMasteryStatChoice::None)
		{
			UE_LOG(LogTemp, Log,
				TEXT("AVProtagonist [%s]: Lv30  -  Broadcasting OnMasteryChoiceRequired. "
				     "Blueprint UI should open the Full Mastery selection screen."),
				*GetName());
			OnMasteryChoiceRequired.Broadcast();
		}
		else
		{
			// Already chose — this fires on load when Level == 30 is restored from save.
			UE_LOG(LogTemp, Verbose,
				TEXT("AVProtagonist [%s]: Lv30 milestone hit but mastery choice already set (%d). "
				     "Skipping delegate broadcast."),
				*GetName(), static_cast<uint8>(SelectedMasteryBonus));
		}
		break;

	default:
		// All other milestone bonuses are handled by the base class.
		break;
	}
}


// =============================================================================
// PHASE 95 — LV30 MASTERY STAT CHOICE
// =============================================================================

void AVProtagonist::SetMasteryStatChoice(EVMasteryStatChoice Choice)
{
	// Guard: ignore if already set — can only be chosen once per playthrough.
	if (SelectedMasteryBonus != EVMasteryStatChoice::None)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVProtagonist [%s]: SetMasteryStatChoice called but choice already set (%d). Ignoring."),
			*GetName(), static_cast<uint8>(SelectedMasteryBonus));
		return;
	}

	if (Choice == EVMasteryStatChoice::None)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVProtagonist [%s]: SetMasteryStatChoice called with None — ignored."),
			*GetName());
		return;
	}

	SelectedMasteryBonus = Choice;

	// Apply the permanent stat bonus immediately to BaseStats.
	// Percentage values from GDD § 5 — Progression (Full Mastery table).
	// ATK/DEF/MAG/RES/SPD: +10%. MaxHP/MaxMP: +15%.
	switch (Choice)
	{
	case EVMasteryStatChoice::ATK:
		BaseStats.ATK = FMath::RoundToInt(BaseStats.ATK * 1.10f);
		break;
	case EVMasteryStatChoice::DEF:
		BaseStats.DEF = FMath::RoundToInt(BaseStats.DEF * 1.10f);
		break;
	case EVMasteryStatChoice::MAG:
		BaseStats.MAG = FMath::RoundToInt(BaseStats.MAG * 1.10f);
		break;
	case EVMasteryStatChoice::RES:
		BaseStats.RES = FMath::RoundToInt(BaseStats.RES * 1.10f);
		break;
	case EVMasteryStatChoice::SPD:
		BaseStats.SPD = FMath::RoundToInt(BaseStats.SPD * 1.10f);
		break;
	case EVMasteryStatChoice::MaxHP:
		BaseStats.MaxHP = FMath::RoundToInt(BaseStats.MaxHP * 1.15f);
		// Also raise CurrentHP proportionally so the protagonist isn't suddenly below max.
		BaseStats.CurrentHP = FMath::Min(BaseStats.CurrentHP + (BaseStats.MaxHP * 0.15f), BaseStats.MaxHP);
		break;
	case EVMasteryStatChoice::MaxMP:
		BaseStats.MaxMP = FMath::RoundToInt(BaseStats.MaxMP * 1.15f);
		BaseStats.CurrentMP = FMath::Min(BaseStats.CurrentMP + (BaseStats.MaxMP * 0.15f), BaseStats.MaxMP);
		break;
	default:
		break;
	}

	UE_LOG(LogTemp, Log,
		TEXT("AVProtagonist [%s]: Lv30 Mastery choice confirmed — stat boost %d applied."),
		*GetName(), static_cast<uint8>(Choice));
}


// =============================================================================
// PHASE 79 — UNDERWATER MOVEMENT
// =============================================================================

void AVProtagonist::UpdateCompanionUnderwaterEligibility()
{
    // Determine whether the Tidesoul secondary passive is currently active.
    // When it is, all active-party companions receive a "forced eligible" flag —
    // the protagonist's aquatic aura extends underwater protection to the party.
    const bool bTidesoulActive = IsValid(HalfRaceComponent)
        && HalfRaceComponent->IsTidesoulActive();

    // Also check whether the Blessed Tidestone (post-game version) was equipped —
    // its bExtendsToCompanions flag also extends eligibility.
    // We read this via the UnderwaterMovementComponent's cached equipment comp so we
    // don't need a direct VTidestoneData dependency here.
    // (Standard Tidestone does NOT extend to companions; Blessed Tidestone does.)
    // For now, bTidesoulActive is the primary flag. The Blessed Tidestone path is
    // a Phase 79 extension that can be wired once VTidestoneData is loaded at runtime.

    UVCompanionManager* CompanionMgr =
        GetGameInstance()->GetSubsystem<UVCompanionManager>();

    // Iterate all AVCompanion actors present in the world.
    // Same pattern as VOverworldFollowSubsystem and VInnInteractable.
    for (TActorIterator<AVCompanion> It(GetWorld()); It; ++It)
    {
        AVCompanion* Companion = *It;
        if (!IsValid(Companion))
        {
            continue;
        }

        // Only apply forced eligibility to active-party companions (not benched).
        if (IsValid(CompanionMgr)
            && !CompanionMgr->GetActiveParty().Contains(Companion->CompanionID))
        {
            continue;
        }

        UVUnderwaterMovementComponent* CompComp =
            Companion->FindComponentByClass<UVUnderwaterMovementComponent>();
        if (!IsValid(CompComp))
        {
            continue;
        }

        // Set or clear bForcedEligible based on current Tidesoul state.
        // When false, the companion falls back to its own race/item eligibility check.
        CompComp->bForcedEligible = bTidesoulActive;
    }
}
