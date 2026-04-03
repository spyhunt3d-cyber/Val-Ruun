#include "VCharacterCreationManager.h"

#include "Characters/VProtagonist.h"
#include "Quests/VCityStanding.h"
#include "Quests/VQuestManager.h"
#include "VGameConstants.h"      // CharacterCreationOriginCount, OriginReputationBonus, VKingdomIDs
#include "VTypes.h"              // VKingdomIDs namespace

#include "Engine/GameInstance.h"
#include "Subsystems/GameInstanceSubsystem.h"


// =============================================================================
// INITIALIZE / DEINITIALIZE
// =============================================================================

void UVCharacterCreationManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache subsystems we will need during FinalizeCreation().
    // Both are optional  -  we log warnings if they are absent so Blueprint can diagnose.
    CachedCityStanding = GetGameInstance()->GetSubsystem<UVCityStanding>();
    CachedQuestManager = GetGameInstance()->GetSubsystem<UVQuestManager>();

    if (!CachedCityStanding)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager: VCityStanding subsystem not found. "
                    "Origin reputation bonuses will not apply."));
    }

    if (!CachedQuestManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager: VQuestManager subsystem not found. "
                    "Origin flag bonuses will not apply."));
    }
}

void UVCharacterCreationManager::Deinitialize()
{
    // Clear references so the garbage collector can clean up properly.
    CachedProtagonist  = nullptr;
    CachedCityStanding = nullptr;
    CachedQuestManager = nullptr;

    Super::Deinitialize();
}


// =============================================================================
// FLOW CONTROL
// =============================================================================

void UVCharacterCreationManager::BeginCreation(AVProtagonist* InProtagonist)
{
    // Validate the protagonist reference  -  we need it for FinalizeCreation().
    if (!IsValid(InProtagonist))
    {
        UE_LOG(LogTemp, Error,
               TEXT("VCharacterCreationManager::BeginCreation  -  protagonist is null. "
                    "Character creation cannot start."));
        return;
    }

    // Guard against double-start (e.g. dialogue fires twice due to blueprint issue).
    if (bCreationActive)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::BeginCreation  -  creation already active. "
                    "Ignoring duplicate call."));
        return;
    }

    // Reset draft to clean defaults so any leftover state from a previous session is gone.
    Draft            = FVCreationDraft();
    CurrentScreen    = EVCreationScreen::Race;
    bCreationActive  = true;
    CachedProtagonist = InProtagonist;

    UE_LOG(LogTemp, Log, TEXT("VCharacterCreationManager: creation flow started."));

    // Notify listeners (VCharacterCreationWidget opens its panel here).
    OnCreationStarted.Broadcast();

    // Notify screen listeners so the widget shows Screen 1 immediately.
    OnScreenChanged.Broadcast(CurrentScreen);
}

void UVCharacterCreationManager::AdvanceScreen()
{
    // Cannot advance if a creation session isn't running.
    if (!bCreationActive)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::AdvanceScreen  -  no creation active."));
        return;
    }

    // Guard: the current screen must be complete before moving forward.
    if (!CanProceedFromCurrentScreen())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::AdvanceScreen  -  screen %d not complete. "
                    "Player must make a choice before advancing."),
               static_cast<int32>(CurrentScreen));
        return;
    }

    // Advancing past Origin triggers FinalizeCreation rather than a screen change.
    if (CurrentScreen == EVCreationScreen::Origin)
    {
        FinalizeCreation();
        return;
    }

    // Move to the next sequential screen and notify listeners.
    CurrentScreen = GetNextScreen(CurrentScreen);

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: advanced to screen %d."),
           static_cast<int32>(CurrentScreen));

    OnScreenChanged.Broadcast(CurrentScreen);
}

void UVCharacterCreationManager::GoBackScreen()
{
    // Cannot go back if a creation session isn't running.
    if (!bCreationActive)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::GoBackScreen  -  no creation active."));
        return;
    }

    // Already on the first screen  -  going back is not allowed.
    if (CurrentScreen == EVCreationScreen::Race)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VCharacterCreationManager::GoBackScreen  -  already on Race screen. "
                    "Cannot go further back."));
        return;
    }

    // Move to the previous screen and notify listeners.
    CurrentScreen = GetPreviousScreen(CurrentScreen);

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: went back to screen %d."),
           static_cast<int32>(CurrentScreen));

    OnScreenChanged.Broadcast(CurrentScreen);
}

bool UVCharacterCreationManager::CanProceedFromCurrentScreen() const
{
    // Evaluate completeness rules per screen (GDD § 7).
    switch (CurrentScreen)
    {
    case EVCreationScreen::Race:
        // Screen 1: player must have clicked a race card explicitly.
        return Draft.bRaceChosen;

    case EVCreationScreen::HalfRace:
        // Screen 2: half-race is auto-determined from race; confirmation only  -  always proceed.
        return true;

    case EVCreationScreen::Name:
        // Screen 3: any non-empty name is valid.
        return Draft.CharacterName.Len() >= 1;

    case EVCreationScreen::Class:
        // Screen 4: player must have clicked a class card explicitly.
        return Draft.bClassChosen;

    case EVCreationScreen::Weapon:
        // Screen 5: player must have clicked a weapon explicitly.
        return Draft.bWeaponChosen;

    case EVCreationScreen::Origin:
        // Screen 6: player must have selected an origin (0–3).
        return Draft.OriginChoice >= 0
            && Draft.OriginChoice < ValdruunConstants::CharacterCreationOriginCount;

    case EVCreationScreen::Complete:
        // Already finalized  -  nothing to proceed from.
        return false;

    default:
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::CanProceedFromCurrentScreen  -  "
                    "unhandled screen value %d."),
               static_cast<int32>(CurrentScreen));
        return false;
    }
}


// =============================================================================
// CHOICE SETTERS
// =============================================================================

void UVCharacterCreationManager::SetRaceChoice(EVRaceType Race)
{
    // Record the race and look up the auto-determined half-race variant.
    Draft.PrimaryRace    = Race;
    Draft.HalfRaceVariant = GetHalfRaceForRace(Race);
    Draft.bRaceChosen    = true;

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: race set to %d, half-race auto-selected to %d."),
           static_cast<int32>(Race),
           static_cast<int32>(Draft.HalfRaceVariant));

    // Notify VCreationPreviewWidget and any other draft listeners.
    OnDraftUpdated.Broadcast();

    // Notify VRaceSelectWidget so it can prepare the Screen 2 confirmation panel.
    OnHalfRaceAutoSelected.Broadcast(Draft.HalfRaceVariant);
}

void UVCharacterCreationManager::SetName(const FString& Name)
{
    // Trim whitespace before storing  -  prevents names that are only spaces.
    Draft.CharacterName = Name.TrimStartAndEnd();

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: name set to \"%s\"."),
           *Draft.CharacterName);

    // Not fired on every keystroke by design (see header); Blueprint calls this on commit.
    OnDraftUpdated.Broadcast();
}

void UVCharacterCreationManager::SetClassChoice(EVClassType Class)
{
    Draft.ChosenClass  = Class;
    Draft.bClassChosen = true;

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: class set to %d."),
           static_cast<int32>(Class));

    OnDraftUpdated.Broadcast();
}

void UVCharacterCreationManager::SetWeaponChoice(EVWeaponType Weapon)
{
    Draft.ChosenWeapon  = Weapon;
    Draft.bWeaponChosen = true;

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: weapon set to %d."),
           static_cast<int32>(Weapon));

    OnDraftUpdated.Broadcast();
}

void UVCharacterCreationManager::SetOriginChoice(int32 Index)
{
    // Validate range  -  out-of-range indices are a bug in the calling Blueprint.
    if (Index < 0 || Index >= ValdruunConstants::CharacterCreationOriginCount)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::SetOriginChoice  -  index %d is out of range "
                    "[0, %d). Ignoring."),
               Index, ValdruunConstants::CharacterCreationOriginCount);
        return;
    }

    Draft.OriginChoice = Index;

    UE_LOG(LogTemp, Verbose,
           TEXT("VCharacterCreationManager: origin index set to %d."), Index);

    OnDraftUpdated.Broadcast();
}


// =============================================================================
// HELPERS
// =============================================================================

EVHalfRaceType UVCharacterCreationManager::GetHalfRaceForRace(EVRaceType Race)
{
    // Fixed one-to-one mapping per GDD § 7.
    // The player cannot choose their half-race; it is determined by their primary race.
    switch (Race)
    {
    case EVRaceType::Rimvael:    return EVHalfRaceType::Frostkin;
    case EVRaceType::Aethori:    return EVHalfRaceType::Galeborn;
    case EVRaceType::Maren:      return EVHalfRaceType::Tidesoul;
    case EVRaceType::Embral:     return EVHalfRaceType::Ashblood;
    case EVRaceType::Dwarf:      return EVHalfRaceType::Stonemarked;
    case EVRaceType::LuminaeFae: return EVHalfRaceType::Glimmerborn;
    case EVRaceType::Umbrel:     return EVHalfRaceType::Veilborn;
    case EVRaceType::Ferali:     return EVHalfRaceType::Wildheart;
    default:
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::GetHalfRaceForRace  -  unknown race %d. "
                    "Defaulting to Frostkin."),
               static_cast<int32>(Race));
        return EVHalfRaceType::Frostkin;
    }
}

EVCreationScreen UVCharacterCreationManager::GetPreviousScreen(EVCreationScreen Screen)
{
    // Each screen steps back exactly one position in the fixed six-screen sequence.
    switch (Screen)
    {
    case EVCreationScreen::HalfRace: return EVCreationScreen::Race;
    case EVCreationScreen::Name:     return EVCreationScreen::HalfRace;
    case EVCreationScreen::Class:    return EVCreationScreen::Name;
    case EVCreationScreen::Weapon:   return EVCreationScreen::Class;
    case EVCreationScreen::Origin:   return EVCreationScreen::Weapon;
    default:
        // Race and Complete have no predecessor; return Race as the safe floor.
        return EVCreationScreen::Race;
    }
}

EVCreationScreen UVCharacterCreationManager::GetNextScreen(EVCreationScreen Screen)
{
    // Each screen steps forward exactly one position in the fixed six-screen sequence.
    switch (Screen)
    {
    case EVCreationScreen::Race:     return EVCreationScreen::HalfRace;
    case EVCreationScreen::HalfRace: return EVCreationScreen::Name;
    case EVCreationScreen::Name:     return EVCreationScreen::Class;
    case EVCreationScreen::Class:    return EVCreationScreen::Weapon;
    case EVCreationScreen::Weapon:   return EVCreationScreen::Origin;
    case EVCreationScreen::Origin:   return EVCreationScreen::Complete;
    default:
        return EVCreationScreen::Complete;
    }
}


// =============================================================================
// FINALIZATION
// =============================================================================

void UVCharacterCreationManager::FinalizeCreation()
{
    // Double-check we still have a valid protagonist to write to.
    if (!IsValid(CachedProtagonist))
    {
        UE_LOG(LogTemp, Error,
               TEXT("VCharacterCreationManager::FinalizeCreation  -  protagonist is invalid. "
                    "Cannot apply creation choices."));
        bCreationActive = false;
        return;
    }

    UE_LOG(LogTemp, Log,
           TEXT("VCharacterCreationManager: finalizing creation for \"%s\"."),
           *Draft.CharacterName);

    // Step 1  -  Apply the draft choices to the protagonist.
    // These setters are assumed to exist on AVProtagonist from Phase 2.
    CachedProtagonist->SetCharacterName(FText::FromString(Draft.CharacterName));
    CachedProtagonist->SetRace(Draft.PrimaryRace);
    CachedProtagonist->SetHalfRace(Draft.HalfRaceVariant);
    CachedProtagonist->SetClass(Draft.ChosenClass);
    CachedProtagonist->SetStartingWeapon(Draft.ChosenWeapon);

    // Step 2  -  Trigger the 12-frame / 0.4s visual shadow-to-character transition.
    // ResolveFromShadow() sets bIsShadow = false and begins the Material Parameter
    // Collection crossfade. VCreationPreviewWidget handles the visual side.
    CachedProtagonist->ResolveFromShadow();

    // Step 3  -  Apply the origin bonus (standing or access flag).
    ApplyOriginBonus();

    // Step 4  -  Mark creation complete; clear active flag so BeginCreation can run again
    // on New Game Plus if needed.
    CurrentScreen   = EVCreationScreen::Complete;
    bCreationActive = false;

    UE_LOG(LogTemp, Log,
           TEXT("VCharacterCreationManager: creation finalized. "
                "Race=%d HalfRace=%d Class=%d Weapon=%d Origin=%d"),
           static_cast<int32>(Draft.PrimaryRace),
           static_cast<int32>(Draft.HalfRaceVariant),
           static_cast<int32>(Draft.ChosenClass),
           static_cast<int32>(Draft.ChosenWeapon),
           Draft.OriginChoice);

    // Step 5  -  Broadcast completion so VGameFlowManager can resume story and
    // trigger Elder Bram's post-creation dialogue.
    OnCreationComplete.Broadcast();
}

void UVCharacterCreationManager::ApplyOriginBonus()
{
    // Origin 0 and 2 give city standing bonuses; 1 and 3 set quest flags.
    // These map directly to GDD § 7 origin background effects.
    switch (Draft.OriginChoice)
    {
    case 0:
        // "Selmyran local"  -  boost Selmyra city standing by OriginReputationBonus points.
        if (CachedCityStanding)
        {
            CachedCityStanding->ModifyStanding(
                VKingdomIDs::Selmyra,
                ValdruunConstants::OriginReputationBonus);

            UE_LOG(LogTemp, Log,
                   TEXT("VCharacterCreationManager: origin 0  -  Selmyra standing +%d."),
                   ValdruunConstants::OriginReputationBonus);
        }
        break;

    case 1:
        // "Traveling scholar"  -  flag read by VGuildPost at Initialize() to pre-grant
        // one Unveiled Rank tier. Using QuestManager flag avoids needing a direct
        // VGuildPost reference (and its API is in the Phase 1-10 archive).
        if (CachedQuestManager)
        {
            CachedQuestManager->SetFlag(TEXT("Origin_Scholar"), 1);

            UE_LOG(LogTemp, Log,
                   TEXT("VCharacterCreationManager: origin 1  -  Origin_Scholar flag set."));
        }
        break;

    case 2:
        // "Ferakhul trader"  -  boost Ferakhul city standing by OriginReputationBonus points.
        if (CachedCityStanding)
        {
            CachedCityStanding->ModifyStanding(
                VKingdomIDs::Ferakhul,
                ValdruunConstants::OriginReputationBonus);

            UE_LOG(LogTemp, Log,
                   TEXT("VCharacterCreationManager: origin 2  -  Ferakhul standing +%d."),
                   ValdruunConstants::OriginReputationBonus);
        }
        break;

    case 3:
        // "Former Maren agent"  -  grants Maren Tidal Court access.
        // Used as a gate in Maren Court quest chains (Phase 54, Rumor Board).
        if (CachedQuestManager)
        {
            CachedQuestManager->SetFlag(TEXT("MarenTidalCourt_Access"), 1);

            UE_LOG(LogTemp, Log,
                   TEXT("VCharacterCreationManager: origin 3  -  MarenTidalCourt_Access flag set."));
        }
        break;

    default:
        UE_LOG(LogTemp, Warning,
               TEXT("VCharacterCreationManager::ApplyOriginBonus  -  unknown origin index %d. "
                    "No bonus applied."),
               Draft.OriginChoice);
        break;
    }
}
