#include "VCascadeManager.h"

#include "VCascadeTeamData.h"
#include "../World/VNullAnchorManager.h"
#include "../Companions/VCompanionManager.h"
#include "../Quests/VQuestManager.h"
#include "../Save/VSaveManager.h"
#include "../Audio/VAudioManager.h"
#include "../Audio/VSevenfoldTracker.h"
#include "../Items/VInventoryComponent.h"
#include "../VGameConstants.h"

#include "Engine/GameInstance.h"
#include "Math/UnrealMathUtility.h"


// ---------------------------------------------------------------------------
// STATIC HELPER — class element mapping (GDD § 4)
// ---------------------------------------------------------------------------

/**
 * Maps EVClassType to the primary element associated with that class.
 * Used by GetCompanionClassElement() to determine element-match bonuses.
 * GDD assigns one "combat element" to each class for Cascade compatibility.
 */
static EVElementType ClassTypeToElement(EVClassType ClassType)
{
    switch (ClassType)
    {
    case EVClassType::Gravewarden:    return EVElementType::Shadow;
    case EVClassType::Ruinedge:       return EVElementType::Earth;
    case EVClassType::Mirrorclad:     return EVElementType::Light;
    case EVClassType::Nullhunter:     return EVElementType::Null;
    case EVClassType::Voidtracker:    return EVElementType::Shadow;
    case EVClassType::ResonanceBlade: return EVElementType::None;   // Adaptive — no single match
    case EVClassType::Stormcaller:    return EVElementType::Air;
    case EVClassType::Loomcaster:     return EVElementType::None;   // Weave — multi-element
    case EVClassType::Spiritcaller:   return EVElementType::Light;
    case EVClassType::Veilthread:     return EVElementType::Shadow;
    case EVClassType::BloodriteHealer: return EVElementType::Water;
    default:                          return EVElementType::None;
    }
}


// ---------------------------------------------------------------------------
// SUBSYSTEM LIFECYCLE
// ---------------------------------------------------------------------------

void UVCascadeManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache frequently-used subsystems.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedAnchorManager    = GI->GetSubsystem<UVNullAnchorManager>();
        CachedCompanionManager = GI->GetSubsystem<UVCompanionManager>();
        CachedQuestManager     = GI->GetSubsystem<UVQuestManager>();
        CachedSaveManager      = GI->GetSubsystem<UVSaveManager>();
        CachedAudioManager     = GI->GetSubsystem<UVAudioManager>();
    }

    // Warn if critical subsystems are absent — failure modes are handled
    // per-call, but early warning helps catch misconfigured GameInstances.
    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager: VNullAnchorManager not found — "
            "IsCascadeUnlocked() will always return false."));
    }
    if (!CachedCompanionManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager: VCompanionManager not found — "
            "True Ending bond count check will return 0."));
    }

    // Build the initial assignment list from the data assets assigned in BP.
    BuildTeamAssignments();

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Initialized with %d team assignments."),
        TeamAssignments.Num());
}

void UVCascadeManager::Deinitialize()
{
    TeamAssignments.Empty();
    CachedAnchorManager.Reset();
    CachedCompanionManager.Reset();
    CachedQuestManager.Reset();
    CachedSaveManager.Reset();
    CachedAudioManager.Reset();

    Super::Deinitialize();
}


// ---------------------------------------------------------------------------
// PLANNING API
// ---------------------------------------------------------------------------

void UVCascadeManager::StartCascadePlanning()
{
    // Reset all assignments to unassigned for a fresh planning session.
    // This handles the case where the player enters planning, backs out,
    // and re-enters — they get a clean slate each time.
    BuildTeamAssignments();

    bCascadeStarted = true;
    CurrentPhase = EVCascadePhase::Planning;

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Cascade planning started."));

    // Notify the widget and any other listeners.
    OnCascadePhaseChanged.Broadcast(EVCascadePhase::Planning);
}

void UVCascadeManager::AssignCompanionToTeam(int32 TeamID, FName CompanionID)
{
    // Validate: TeamID must be a non-player team that exists.
    FVCascadeTeamAssignment* Target = FindAssignment(TeamID);
    if (!Target)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::AssignCompanionToTeam: "
            "TeamID %d not found."), TeamID);
        return;
    }

    // The player's own team is fixed — do not allow manual companion assignment.
    if (Target->TeamData && Target->TeamData->bIsPlayerTeam)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::AssignCompanionToTeam: "
            "Cannot reassign player team (Team %d)."), TeamID);
        return;
    }

    // Unassigning (NAME_None) is always valid.
    if (!CompanionID.IsNone())
    {
        // If the companion is already assigned to a different team, remove them
        // from that team first (swap pattern — one companion per team).
        int32 CurrentTeam = GetTeamForCompanion(CompanionID);
        if (CurrentTeam != -1 && CurrentTeam != TeamID)
        {
            FVCascadeTeamAssignment* OldTeam = FindAssignment(CurrentTeam);
            if (OldTeam)
            {
                OldTeam->AssignedCompanionID = NAME_None;
                OldTeam->CachedSuccessChance = CalculateSuccessChance(*OldTeam);
                OnCascadeTeamAssignmentChanged.Broadcast(CurrentTeam);
            }
        }
    }

    // Apply the new assignment.
    Target->AssignedCompanionID = CompanionID;
    Target->CachedSuccessChance = CalculateSuccessChance(*Target);

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Companion '%s' → Team %d "
        "(SuccessChance: %.0f%%)."),
        *CompanionID.ToString(), TeamID,
        Target->CachedSuccessChance * 100.0f);

    OnCascadeTeamAssignmentChanged.Broadcast(TeamID);
}

void UVCascadeManager::AssignNPCAllyToTeam(int32 TeamID, FName NPCID)
{
    if (NPCID.IsNone())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::AssignNPCAllyToTeam: "
            "NPCID is None — use RemoveNPCAllyFromTeam to unassign."));
        return;
    }

    FVCascadeTeamAssignment* Target = FindAssignment(TeamID);
    if (!Target)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::AssignNPCAllyToTeam: "
            "TeamID %d not found."), TeamID);
        return;
    }

    // Check that the NPC isn't already assigned to a different team.
    for (FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (Assignment.AssignedNPCAllyIDs.Contains(NPCID))
        {
            if (Assignment.TeamData && Assignment.TeamData->TeamID != TeamID)
            {
                // Remove from the other team first.
                Assignment.AssignedNPCAllyIDs.Remove(NPCID);
                Assignment.CachedSuccessChance = CalculateSuccessChance(Assignment);
                OnCascadeTeamAssignmentChanged.Broadcast(Assignment.TeamData->TeamID);
            }
            else
            {
                // Already on this team — no-op.
                return;
            }
        }
    }

    Target->AssignedNPCAllyIDs.AddUnique(NPCID);
    Target->CachedSuccessChance = CalculateSuccessChance(*Target);

    OnCascadeTeamAssignmentChanged.Broadcast(TeamID);
}

void UVCascadeManager::RemoveNPCAllyFromTeam(int32 TeamID, FName NPCID)
{
    FVCascadeTeamAssignment* Target = FindAssignment(TeamID);
    if (!Target) return;

    if (Target->AssignedNPCAllyIDs.Remove(NPCID) > 0)
    {
        Target->CachedSuccessChance = CalculateSuccessChance(*Target);
        OnCascadeTeamAssignmentChanged.Broadcast(TeamID);
    }
}

void UVCascadeManager::ConfirmCascadeAssignments()
{
    if (CurrentPhase != EVCascadePhase::Planning)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::ConfirmCascadeAssignments: "
            "Cannot confirm — current phase is not Planning."));
        return;
    }

    CurrentPhase = EVCascadePhase::Executing;
    OnCascadePhaseChanged.Broadcast(EVCascadePhase::Executing);

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Cascade confirmed — executing."));

    // Resolve all team outcomes.
    ExecuteCascade();
}

void UVCascadeManager::RecalculateTeamSuccessChance(int32 TeamID)
{
    FVCascadeTeamAssignment* Assignment = FindAssignment(TeamID);
    if (!Assignment) return;

    float OldChance = Assignment->CachedSuccessChance;
    Assignment->CachedSuccessChance = CalculateSuccessChance(*Assignment);

    if (!FMath::IsNearlyEqual(OldChance, Assignment->CachedSuccessChance, 0.001f))
    {
        OnCascadeTeamAssignmentChanged.Broadcast(TeamID);
    }
}


// ---------------------------------------------------------------------------
// QUERY API
// ---------------------------------------------------------------------------

FVCascadeTeamAssignment UVCascadeManager::GetTeamAssignment(int32 TeamID) const
{
    const FVCascadeTeamAssignment* Found = FindAssignment(TeamID);
    if (!Found)
    {
        return FVCascadeTeamAssignment();
    }
    return *Found;
}

bool UVCascadeManager::IsCascadeUnlocked() const
{
    // The Cascade becomes available once all 9 anchors are destroyed.
    if (!CachedAnchorManager.IsValid())
    {
        return false;
    }
    return CachedAnchorManager->AreAllAnchorsDestroyed();
}

bool UVCascadeManager::AreAllNPCTeamsSuccessful() const
{
    // Check teams 2–9 (index 1–8 in the array, skipping Team 1 at index 0).
    for (const FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (!Assignment.TeamData) continue;
        if (Assignment.TeamData->bIsPlayerTeam) continue; // Skip Team 1

        if (!Assignment.bSucceeded)
        {
            return false;
        }
    }
    return true;
}

bool UVCascadeManager::IsTrueEndingEligible() const
{
    // Condition 1: all 8 NPC teams must have succeeded.
    if (!AreAllNPCTeamsSuccessful())
    {
        return false;
    }

    // Condition 2: player must have Kael's Ember item.
    // We access VInventoryComponent through the protagonist — Phase 59 will
    // wire this more cleanly; for now we get it from the player controller.
    // Using QuestManager flag as a proxy since direct inventory access requires
    // the world (unavailable from GameInstanceSubsystem without GetWorld()).
    // The item pickup sets flag "HasKaelsEmber" — this is set by the item's
    // OnPickup Blueprint event when the player acquires DA_Item_KaelsEmber.
    if (CachedQuestManager.IsValid())
    {
        if (CachedQuestManager->GetFlag(FName(TEXT("HasKaelsEmber"))) == 0)
        {
            return false;
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::IsTrueEndingEligible: "
            "VQuestManager unavailable — KaelsEmber check skipped (fail-open)."));
    }

    // Condition 3: at least 2 companions at Bond approval level.
    if (GetBondCompanionCount() < ValdruunConstants::TrueEndingBondCompanionCount)
    {
        return false;
    }

    // Condition 4: Dossier delivered to the Coalition (not a single government).
    // The quest flag is set by the dialogue choice in the Dossier quest.
    if (CachedQuestManager.IsValid())
    {
        if (CachedQuestManager->GetFlag(FName(TEXT("DossierDeliveredToCoalition"))) == 0)
        {
            return false;
        }
    }

    return true;
}

int32 UVCascadeManager::GetSuccessfulNPCTeamCount() const
{
    int32 Count = 0;
    for (const FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (!Assignment.TeamData) continue;
        if (Assignment.TeamData->bIsPlayerTeam) continue;
        if (Assignment.bSucceeded) ++Count;
    }
    return Count;
}

int32 UVCascadeManager::GetBondCompanionCount() const
{
    if (!CachedCompanionManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::GetBondCompanionCount: "
            "VCompanionManager not available — returning 0."));
        return 0;
    }

    // VCompanionManager::GetBondedCompanionCount() returns the count of companions
    // at or above the Bond approval threshold.
    return CachedCompanionManager->GetBondedCompanionCount();
}

TArray<FName> UVCascadeManager::GetAllAssignedCompanionIDs() const
{
    TArray<FName> Result;
    for (const FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (!Assignment.AssignedCompanionID.IsNone())
        {
            Result.AddUnique(Assignment.AssignedCompanionID);
        }
    }
    return Result;
}

bool UVCascadeManager::IsCompanionAssigned(FName CompanionID) const
{
    return GetTeamForCompanion(CompanionID) != -1;
}

int32 UVCascadeManager::GetTeamForCompanion(FName CompanionID) const
{
    if (CompanionID.IsNone()) return -1;

    for (const FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (Assignment.AssignedCompanionID == CompanionID && Assignment.TeamData)
        {
            return Assignment.TeamData->TeamID;
        }
    }
    return -1;
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

void UVCascadeManager::BuildTeamAssignments()
{
    TeamAssignments.Empty(AllTeamDataAssets.Num());

    // Sort by TeamID to ensure consistent ordering (index 0 = Team 1, etc.).
    TArray<UVCascadeTeamData*> Sorted;
    for (UVCascadeTeamData* Data : AllTeamDataAssets)
    {
        if (Data) Sorted.Add(Data);
    }
    Sorted.Sort([](const UVCascadeTeamData& A, const UVCascadeTeamData& B)
    {
        return A.TeamID < B.TeamID;
    });

    for (UVCascadeTeamData* Data : Sorted)
    {
        FVCascadeTeamAssignment Assignment(Data);

        // Player team always succeeds — initialize chance to 1.0.
        // NPC teams start at their base difficulty-derived chance.
        Assignment.CachedSuccessChance = CalculateSuccessChance(Assignment);

        TeamAssignments.Add(Assignment);
    }

    if (TeamAssignments.Num() != ValdruunConstants::CascadeTeamCount)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager: Expected %d teams, found %d. "
            "Assign all 9 DA_CascadeTeam_* assets in BP_VCascadeManager class defaults."),
            ValdruunConstants::CascadeTeamCount, TeamAssignments.Num());
    }
}

void UVCascadeManager::ExecuteCascade()
{
    // Resolve each team's outcome via RNG, weighted by CachedSuccessChance.
    // Team 1 always succeeds; NPC teams roll.
    for (FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (!Assignment.TeamData) continue;

        if (Assignment.TeamData->bIsPlayerTeam)
        {
            // Player team always succeeds.
            Assignment.bSucceeded = true;
        }
        else
        {
            // Roll [0,1]; success if roll < CachedSuccessChance.
            float Roll = FMath::FRand();
            Assignment.bSucceeded = (Roll < Assignment.CachedSuccessChance);

            UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Team %d (%s) — "
                "Roll %.2f vs Chance %.2f → %s"),
                Assignment.TeamData->TeamID,
                *Assignment.TeamData->TeamName.ToString(),
                Roll,
                Assignment.CachedSuccessChance,
                Assignment.bSucceeded ? TEXT("SUCCESS") : TEXT("FAILURE"));
        }

        // Fire the per-team result delegate so the widget can reveal results one-by-one.
        OnCascadeTeamResultResolved.Broadcast(
            Assignment.TeamData->TeamID, Assignment.bSucceeded);
    }

    // Determine ending type.
    const bool bTrueEnding = IsTrueEndingEligible();

    // Advance the phase.
    CurrentPhase = bTrueEnding ? EVCascadePhase::TrueEnding : EVCascadePhase::Complete;
    OnCascadePhaseChanged.Broadcast(CurrentPhase);

    // Fire the Sevenfold Motif — the auditory signature of the ending.
    FireSevenfoldMotif(bTrueEnding);

    // Notify the save system.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Cascade complete. "
        "Ending: %s. Successful NPC teams: %d / 8."),
        bTrueEnding ? TEXT("TRUE ENDING") : TEXT("STANDARD ENDING"),
        GetSuccessfulNPCTeamCount());

    // Fire the completion delegate — Blueprint drives the ending cinematic.
    OnCascadeComplete.Broadcast(bTrueEnding);
}

float UVCascadeManager::CalculateSuccessChance(
    const FVCascadeTeamAssignment& Assignment) const
{
    if (!Assignment.TeamData)
    {
        return ValdruunConstants::CascadeMinSuccessChance;
    }

    // Player team always has 100% success.
    if (Assignment.TeamData->bIsPlayerTeam)
    {
        return 1.0f;
    }

    // Base chance from difficulty.
    float Chance = 1.0f - Assignment.TeamData->BaseDifficulty;

    // Companion bonus: +0.25 if a companion is assigned.
    if (!Assignment.AssignedCompanionID.IsNone())
    {
        Chance += ValdruunConstants::CascadeCompanionBonus;

        // Element match bonus: +0.20 if the companion's class element
        // matches the anchor's recommended element.
        EVElementType CompElement = GetCompanionClassElement(Assignment.AssignedCompanionID);
        if (CompElement != EVElementType::None &&
            CompElement == Assignment.TeamData->RecommendedElement)
        {
            Chance += ValdruunConstants::CascadeAnchorElementMatchBonus;
        }
    }

    // Clamp to [MinSuccessChance, 1.0] — every team always has a fighting chance
    // and cannot exceed certain success.
    return FMath::Clamp(Chance,
        ValdruunConstants::CascadeMinSuccessChance, 1.0f);
}

EVElementType UVCascadeManager::GetCompanionClassElement(FName CompanionID) const
{
    if (!CachedCompanionManager.IsValid())
    {
        return EVElementType::None;
    }

    // VCompanionManager::GetCompanionClass(FName) is expected to return the
    // companion's current class type. This API is assumed from Phase 7/Phase 19.
    EVClassType CompClass = CachedCompanionManager->GetCompanionClass(CompanionID);
    return ClassTypeToElement(CompClass);
}

void UVCascadeManager::FireSevenfoldMotif(bool bTrueEnding) const
{
    // VSevenfoldTracker fires the musical motif notes that have been accumulating
    // throughout the game. The full 7-note phrase is the True Ending's sonic signature.
    if (!CachedAudioManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::FireSevenfoldMotif: "
            "VAudioManager not available — Sevenfold Motif skipped."));
        return;
    }

    // VSevenfoldTracker is accessed through VAudioManager.
    // NotifyMotifComplete(bAllSeven) handles both standard (6-note) and
    // True Ending (7-note) playback sequences.
    UVSevenfoldTracker* SevenfoldTracker = CachedAudioManager->GetSevenfoldTracker();
    if (!SevenfoldTracker)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::FireSevenfoldMotif: "
            "VSevenfoldTracker not available from VAudioManager."));
        return;
    }

    SevenfoldTracker->NotifyMotifComplete(bTrueEnding);

    UE_LOG(LogTemp, Log, TEXT("VCascadeManager: Sevenfold Motif fired — %s."),
        bTrueEnding ? TEXT("all 7 notes (True Ending)") : TEXT("notes 1-6 (Standard)"));
}

FVCascadeTeamAssignment* UVCascadeManager::FindAssignment(int32 TeamID)
{
    for (FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (Assignment.TeamData && Assignment.TeamData->TeamID == TeamID)
        {
            return &Assignment;
        }
    }

    UE_LOG(LogTemp, Warning, TEXT("VCascadeManager::FindAssignment: "
        "TeamID %d not found in %d assignments."), TeamID, TeamAssignments.Num());
    return nullptr;
}

const FVCascadeTeamAssignment* UVCascadeManager::FindAssignment(int32 TeamID) const
{
    for (const FVCascadeTeamAssignment& Assignment : TeamAssignments)
    {
        if (Assignment.TeamData && Assignment.TeamData->TeamID == TeamID)
        {
            return &Assignment;
        }
    }
    return nullptr;
}

bool UVCascadeManager::IsCompanionAvailable(FName CompanionID) const
{
    if (CompanionID.IsNone()) return false;
    if (!CachedCompanionManager.IsValid()) return false;

    // Check if the companion is unlocked and in the player's roster.
    return CachedCompanionManager->IsCompanionUnlocked(CompanionID);
}
