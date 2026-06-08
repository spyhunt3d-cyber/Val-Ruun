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

// Phase 97: OriginChoice reputation wiring (CompleteCharacterCreation).
#include "Quests/VCityStanding.h"
#include "Quests/VUnveiledRankManager.h"
// Phase 112: Maren origin deep-diver access flag (CompleteCharacterCreation case 3).
#include "Quests/VQuestManager.h"

// Phase 97: ApplyStatGrowth uses the class data asset's grade table.
#include "Classes/VClassBase.h"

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

	// ── Phase 97: Apply OriginChoice reputation bonus ────────────────────────────
	// Called once from CompleteCharacterCreation() after race/class are committed.
	// Each origin represents the protagonist's life before the shadow transformation.
	// VCityStanding and VUnveiledRankManager are GameInstance subsystems — always safe
	// to get here (we are in-game at this point, not in a menu or loading screen).
	{
		UVCityStanding*       CityStanding = GetWorld()->GetGameInstance()->GetSubsystem<UVCityStanding>();
		UVUnveiledRankManager* RankMgr     = GetWorld()->GetGameInstance()->GetSubsystem<UVUnveiledRankManager>();

		switch (OriginChoice)
		{
		case 0:
			// Fraterna Guild Contact — arrived with letters of introduction.
			// +5 standing in Fraterna (Selmyra capital, diplomatic hub).
			if (CityStanding) { CityStanding->ModifyStanding(VCityIDs::Fraterna, 5); }
			break;

		case 1:
			// Unveiled Operative — prior covert field work on record.
			// +5 Unveiled Marks (advances guild rank without quest completion).
			if (RankMgr) { RankMgr->NotifyMarksAwarded(5); }
			break;

		case 2:
			// Ferakhul Merchant — commercial ties to the Beastkin trade capital.
			// +5 standing in Maulvast (Ferakhul capital, ancient tree city).
			if (CityStanding) { CityStanding->ModifyStanding(VCityIDs::Maulvast, 5); }
			break;

		case 3:
			// Maren Coastal Contact — grew up near Tidegate's docks, familiar with
			// the deep-water trade lanes and Maren surface-dweller culture.
			// +5 Tidegate standing (matches other origins for balance).
			// Sets the deep-diver access flag so VDungeonZone's lock gate allows
			// entry to the Tidegate underwater city (Deepmarket Thalweg) without
			// completing the introductory dive quest (VA_Quest_TheFirstDive).
			if (CityStanding) { CityStanding->ModifyStanding(VCityIDs::Tidegate, 5); }
			{
				UVQuestManager* QuestMgr =
					GetWorld()->GetGameInstance()->GetSubsystem<UVQuestManager>();
				if (QuestMgr) { QuestMgr->SetFlag(FName("Protagonist_MarenDeepDiverAccess"), 1); }
			}
			break;

		default:
			UE_LOG(LogTemp, Warning,
			    TEXT("AVProtagonist::CompleteCharacterCreation: Unknown OriginChoice %d — "
			         "no reputation bonus applied."), OriginChoice);
			break;
		}
	}

	// Shadow resolution begins immediately after creation is committed.
	ResolveFromShadow();
}


// =============================================================================
// OVERRIDES  -  STAT GROWTH
// =============================================================================

void AVProtagonist::ApplyStatGrowth()
{
	// ── Phase 97: Class-grade stat growth using UVClassBase data asset ───────────
	// ClassDataAsset is now a UPROPERTY on VBaseCharacter. It must be assigned in the
	// editor (or from CompleteCharacterCreation via the class selection screen) before
	// this function does anything meaningful.
	//
	// UVClassBase::ApplyStatGrowth() increments MaxHP, MaxMP, ATK, DEF, SPD, MAG, and RES
	// by grade-appropriate flat amounts (GDD § 5.4). It also bumps CurrentHP/MP by the
	// same delta so the level-up feels rewarding (character is not stuck at 30% HP
	// after gaining 30 MaxHP).
	if (!ClassDataAsset)
	{
		UE_LOG(LogTemp, Warning,
		    TEXT("AVProtagonist [%s]: ApplyStatGrowth() — ClassDataAsset is null. "
		         "Assign the class DataAsset in the editor or from CompleteCharacterCreation."),
		    *GetName());
		return;
	}

	ClassDataAsset->ApplyStatGrowth(BaseStats);

	UE_LOG(LogTemp, Verbose,
	    TEXT("AVProtagonist [%s]: ApplyStatGrowth() — Level %d, Class %s."),
	    *GetName(), BaseStats.Level,
	    *UEnum::GetValueAsString(ClassDataAsset->ClassType));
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
