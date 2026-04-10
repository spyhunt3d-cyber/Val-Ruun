/**
 * VBlueprintQueryLibrary.cpp
 *
 * Static BlueprintPure query functions — read-only, no side effects.
 * Each function looks up the relevant subsystem and returns the requested value.
 * All functions return a safe default (false / 0 / NAME_None) if the subsystem is missing.
 *
 * Phase 59 — Blueprint Event Hook Library
 */

#include "VBlueprintQueryLibrary.h"
#include "VGameEventDispatcher.h"

// Subsystems
#include "VGameFlowManager.h"
#include "Economy/VCurrencyManager.h"
#include "Quests/VQuestManager.h"
#include "Quests/VCityStanding.h"
#include "Quests/VUnveiledRankManager.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "World/VZoneManager.h"
#include "World/VZoneData.h"
#include "World/VTimeSubsystem.h"
#include "World/VLeyLineSubsystem.h"
#include "World/VNullAnchorManager.h"
#include "World/VNullAnchorData.h"
#include "World/VWaystoneSubsystem.h"
#include "Codex/VMemoryStoneManager.h"
#include "Progression/VNewGamePlusManager.h"
#include "Story/VTrueEndingTracker.h"

// Characters
#include "Characters/VProtagonist.h"

// Skill tree (for IsSkillUnlocked)
#include "Classes/VSkillTree.h"

#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

/** Returns the GameInstance, or nullptr on failure. Logs a warning. */
static UGameInstance* GetGI(const UObject* WorldContextObject)
{
    if (!WorldContextObject) { return nullptr; }
    UWorld* World = WorldContextObject->GetWorld();
    if (!World)  { return nullptr; }
    return World->GetGameInstance();
}

/** Casts the player pawn to AVProtagonist. Returns nullptr if not found or not a protagonist. */
static AVProtagonist* GetProtagonist(const UObject* WorldContextObject)
{
    APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
    return Cast<AVProtagonist>(Pawn);
}


// =============================================================================
// COMBAT STATE
// =============================================================================

bool UVBlueprintQueryLibrary::IsInCombat(const UObject* WorldContextObject)
{
    // VGameFlowManager holds the authoritative game state. Combat is one of its states.
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVGameFlowManager* GFM = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr)
    {
        return GFM->GetCurrentFlowState() == EVGameFlowState::Combat;
    }
    return false;
}

FName UVBlueprintQueryLibrary::GetCurrentTurnCharacterName(const UObject* WorldContextObject)
{
    // VCombatComponent tracks the active turn. We need to find which character
    // currently has the active turn from VCombatComponent — however, VCombatComponent
    // is an actor component on each character (not a subsystem). The turn owner is
    // tracked externally. This function reads the turn-owner via VGameFlowManager's
    // active combat tracking. If none, return NAME_None.
    //
    // NOTE: VCombatComponent::GetActiveTurnOwner() is the correct call but requires
    // a reference to the active battle manager, which is resolved at runtime.
    // This is a Blueprint hookup point — implement in BP_BattleManager for now.
    UE_LOG(LogTemp, VeryVerbose,
        TEXT("VBlueprintQueryLibrary::GetCurrentTurnCharacterName — "
             "Requires BP_BattleManager hookup. Returning NAME_None."));
    return NAME_None;
}

bool UVBlueprintQueryLibrary::IsPlayerTurn(const UObject* WorldContextObject)
{
    // Same constraint as GetCurrentTurnCharacterName — requires battle manager context.
    // Returns false as a safe fallback.
    return false;
}


// =============================================================================
// WORLD STATE
// =============================================================================

FName UVBlueprintQueryLibrary::GetCurrentZoneID(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVZoneManager* ZM = GI ? GI->GetSubsystem<UVZoneManager>() : nullptr)
    {
        return ZM->GetCurrentZoneID();
    }
    return NAME_None;
}

bool UVBlueprintQueryLibrary::IsCurrentZoneSafe(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVZoneManager* ZM = GI ? GI->GetSubsystem<UVZoneManager>() : nullptr)
    {
        return ZM->IsCurrentZoneSafe();
    }
    return false;
}

EVKingdom UVBlueprintQueryLibrary::GetCurrentKingdom(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVZoneManager* ZM = GI ? GI->GetSubsystem<UVZoneManager>() : nullptr)
    {
        const UVZoneData* ZoneData = ZM->GetCurrentZoneData();
        if (ZoneData)
        {
            return ZoneData->Kingdom;
        }
    }
    return EVKingdom::None;
}

float UVBlueprintQueryLibrary::GetTimeOfDay(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVTimeSubsystem* TS = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr)
    {
        return TS->GetTimeOfDay();
    }
    return 0.0f;
}

EVTimeZone UVBlueprintQueryLibrary::GetCurrentTimeZone(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVTimeSubsystem* TS = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr)
    {
        return TS->GetCurrentTimeZone();
    }
    return EVTimeZone::Dawn;
}

int32 UVBlueprintQueryLibrary::GetCurrentDayNumber(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVTimeSubsystem* TS = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr)
    {
        return TS->GetDayNumber();
    }
    return 1;
}

bool UVBlueprintQueryLibrary::IsTraversing(const UObject* WorldContextObject)
{
    // Traversal state lives on the dispatcher, not any subsystem.
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVGameEventDispatcher* Disp = GI ? GI->GetSubsystem<UVGameEventDispatcher>() : nullptr)
    {
        return Disp->bIsTraversing;
    }
    return false;
}

bool UVBlueprintQueryLibrary::IsUnderwater(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVGameEventDispatcher* Disp = GI ? GI->GetSubsystem<UVGameEventDispatcher>() : nullptr)
    {
        return Disp->bIsUnderwater;
    }
    return false;
}

float UVBlueprintQueryLibrary::GetNullriftLevel(const UObject* WorldContextObject, FName ZoneID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVLeyLineSubsystem* LS = GI ? GI->GetSubsystem<UVLeyLineSubsystem>() : nullptr)
    {
        return LS->GetZoneNullriftLevel(ZoneID);
    }
    return 0.0f;
}

EVAnchorState UVBlueprintQueryLibrary::GetAnchorState(const UObject* WorldContextObject,
                                                       FName AnchorID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVNullAnchorManager* NAM = GI ? GI->GetSubsystem<UVNullAnchorManager>() : nullptr)
    {
        return NAM->GetAnchorState(AnchorID);
    }
    return EVAnchorState::Unknown;
}


// =============================================================================
// PROTAGONIST
// =============================================================================

int32 UVBlueprintQueryLibrary::GetProtagonistLevel(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        return P->BaseStats.Level;
    }
    return 1;
}

FName UVBlueprintQueryLibrary::GetProtagonistName(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        // CharacterName is stored as FString on AVProtagonist — convert to FName for Blueprint.
        return FName(*P->CharacterName);
    }
    return NAME_None;
}

EVClassType UVBlueprintQueryLibrary::GetProtagonistClass(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        return P->ChosenClass;
    }
    return EVClassType::Ruinedge;
}

EVRaceType UVBlueprintQueryLibrary::GetProtagonistRace(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        return P->PrimaryRace;
    }
    return EVRaceType::Rimvael;
}

int32 UVBlueprintQueryLibrary::GetAvailableSkillPoints(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        return P->BaseStats.SkillPointsAvailable;
    }
    return 0;
}

bool UVBlueprintQueryLibrary::IsSkillUnlocked(const UObject* WorldContextObject,
                                               UVSkillTree* SkillTree,
                                               FName NodeID)
{
    // SkillTree is a UObject held per-character (not a subsystem).
    // Blueprint passes the tree from the Character Page or skill tree screen context.
    // See VBlueprintQueryLibrary.h comment for why we don't look this up automatically.
    if (!SkillTree)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBlueprintQueryLibrary::IsSkillUnlocked — SkillTree is null. "
                 "Pass the character's UVSkillTree object from Blueprint."));
        return false;
    }
    return SkillTree->IsNodeUnlocked(NodeID);
}

bool UVBlueprintQueryLibrary::IsProtagonistRevealed(const UObject* WorldContextObject)
{
    if (const AVProtagonist* P = GetProtagonist(WorldContextObject))
    {
        // bIsShadow = true means unrevealed; !bIsShadow = true means revealed.
        return !P->bIsShadow;
    }
    return false;
}


// =============================================================================
// CURRENCY
// =============================================================================

int32 UVBlueprintQueryLibrary::GetPlayerGold(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr)
    {
        return CM->GetGold();
    }
    return 0;
}

bool UVBlueprintQueryLibrary::CanAfford(const UObject* WorldContextObject, int32 GoldCost)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr)
    {
        return CM->CanAfford(GoldCost);
    }
    return false;
}

int32 UVBlueprintQueryLibrary::GetUnveiledMarks(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr)
    {
        return CM->GetUnveiledMarks();
    }
    return 0;
}

EVUnveiledRank UVBlueprintQueryLibrary::GetUnveiledRank(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVUnveiledRankManager* URM = GI ? GI->GetSubsystem<UVUnveiledRankManager>() : nullptr)
    {
        return URM->GetCurrentRank();
    }
    return EVUnveiledRank::Outsider;
}


// =============================================================================
// COMPANIONS
// =============================================================================

bool UVBlueprintQueryLibrary::IsCompanionRecruited(const UObject* WorldContextObject,
                                                    FName CompanionID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCompanionManager* CM = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr)
    {
        return CM->IsRecruited(CompanionID);
    }
    return false;
}

bool UVBlueprintQueryLibrary::IsCompanionInParty(const UObject* WorldContextObject,
                                                  FName CompanionID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCompanionManager* CM = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr)
    {
        return CM->IsInParty(CompanionID);
    }
    return false;
}

int32 UVBlueprintQueryLibrary::GetCompanionApproval(const UObject* WorldContextObject,
                                                     FName CompanionID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVApprovalSystem* AS = GI ? GI->GetSubsystem<UVApprovalSystem>() : nullptr)
    {
        return AS->GetApproval(CompanionID);
    }
    return 0;
}

EVApprovalTier UVBlueprintQueryLibrary::GetCompanionApprovalTier(const UObject* WorldContextObject,
                                                                  FName CompanionID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVApprovalSystem* AS = GI ? GI->GetSubsystem<UVApprovalSystem>() : nullptr)
    {
        return AS->GetApprovalTier(CompanionID);
    }
    // EVApprovalTier::Stranger is the first tier (index 0) — return as safe default.
    return static_cast<EVApprovalTier>(0);
}


// =============================================================================
// QUESTS & STORY
// =============================================================================

bool UVBlueprintQueryLibrary::IsQuestComplete(const UObject* WorldContextObject, FName QuestID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr)
    {
        return QM->IsQuestComplete(QuestID);
    }
    return false;
}

int32 UVBlueprintQueryLibrary::GetQuestFlag(const UObject* WorldContextObject, FName FlagName)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr)
    {
        return QM->GetFlag(FlagName);
    }
    return 0;
}

int32 UVBlueprintQueryLibrary::GetCurrentChapterIndex(const UObject* WorldContextObject)
{
    // VZoneManager::GetCurrentChapter() is the authoritative source for chapter index.
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVZoneManager* ZM = GI ? GI->GetSubsystem<UVZoneManager>() : nullptr)
    {
        return ZM->GetCurrentChapter();
    }
    return 0;
}

EVStandingLevel UVBlueprintQueryLibrary::GetCityStanding(const UObject* WorldContextObject,
                                                          FName CityID)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVCityStanding* CS = GI ? GI->GetSubsystem<UVCityStanding>() : nullptr)
    {
        return CS->GetStanding(CityID);
    }
    return EVStandingLevel::Neutral;
}


// =============================================================================
// WORLD RESOURCES
// =============================================================================

int32 UVBlueprintQueryLibrary::GetWaystoneCharges(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVWaystoneSubsystem* WS = GI ? GI->GetSubsystem<UVWaystoneSubsystem>() : nullptr)
    {
        return WS->GetCurrentCharges();
    }
    return 0;
}

int32 UVBlueprintQueryLibrary::GetMemoryStoneCount(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVMemoryStoneManager* MSM = GI ? GI->GetSubsystem<UVMemoryStoneManager>() : nullptr)
    {
        return MSM->GetCollectedCount();
    }
    return 0;
}

bool UVBlueprintQueryLibrary::IsNewGamePlus(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVNewGamePlusManager* NGP = GI ? GI->GetSubsystem<UVNewGamePlusManager>() : nullptr)
    {
        return NGP->IsNewGamePlus();
    }
    return false;
}

bool UVBlueprintQueryLibrary::IsTrueEndingUnlocked(const UObject* WorldContextObject)
{
    UGameInstance* GI = GetGI(WorldContextObject);
    if (UVTrueEndingTracker* TET = GI ? GI->GetSubsystem<UVTrueEndingTracker>() : nullptr)
    {
        return TET->IsTrueEndingUnlocked();
    }
    return false;
}
