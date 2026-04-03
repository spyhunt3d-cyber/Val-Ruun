#include "VCascadeWidget.h"

#include "VCascadeManager.h"
#include "../Companions/VCompanionManager.h"
#include "../Companions/VCompanionDisplayData.h"
#include "../Companions/VApprovalSystem.h"
#include "../World/VNullAnchorManager.h"

#include "Engine/GameInstance.h"


// ---------------------------------------------------------------------------
// LIFECYCLE
// ---------------------------------------------------------------------------

void UVCascadeWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedCascadeManager   = GI->GetSubsystem<UVCascadeManager>();
        CachedCompanionManager = GI->GetSubsystem<UVCompanionManager>();
    }

    if (!CachedCascadeManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeWidget: VCascadeManager not found  -  "
            "planning screen will be non-functional."));
        return;
    }

    // Bind all VCascadeManager delegates.
    CachedCascadeManager->OnCascadeTeamAssignmentChanged.AddDynamic(
        this, &UVCascadeWidget::HandleTeamAssignmentChanged);

    CachedCascadeManager->OnCascadePhaseChanged.AddDynamic(
        this, &UVCascadeWidget::HandleCascadePhaseChanged);

    CachedCascadeManager->OnCascadeTeamResultResolved.AddDynamic(
        this, &UVCascadeWidget::HandleTeamResultResolved);

    CachedCascadeManager->OnCascadeComplete.AddDynamic(
        this, &UVCascadeWidget::HandleCascadeComplete);

    // Cache initial True Ending eligibility state.
    bCachedTrueEndingEligible = CachedCascadeManager->IsTrueEndingEligible();
}

void UVCascadeWidget::NativeDestruct()
{
    if (CachedCascadeManager.IsValid())
    {
        CachedCascadeManager->OnCascadeTeamAssignmentChanged.RemoveDynamic(
            this, &UVCascadeWidget::HandleTeamAssignmentChanged);
        CachedCascadeManager->OnCascadePhaseChanged.RemoveDynamic(
            this, &UVCascadeWidget::HandleCascadePhaseChanged);
        CachedCascadeManager->OnCascadeTeamResultResolved.RemoveDynamic(
            this, &UVCascadeWidget::HandleTeamResultResolved);
        CachedCascadeManager->OnCascadeComplete.RemoveDynamic(
            this, &UVCascadeWidget::HandleCascadeComplete);
    }

    Super::NativeDestruct();
}


// ---------------------------------------------------------------------------
// PUBLIC API
// ---------------------------------------------------------------------------

void UVCascadeWidget::ShowPlanningScreen()
{
    if (!CachedCascadeManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VCascadeWidget::ShowPlanningScreen: "
            "VCascadeManager not available."));
        return;
    }

    // Build team card data from current assignments.
    const TArray<FVCascadeTeamAssignment>& Assignments =
        CachedCascadeManager->GetAllTeamAssignments();

    TArray<FVCascadeTeamCardData> TeamCards;
    TeamCards.Reserve(Assignments.Num());
    for (const FVCascadeTeamAssignment& Assignment : Assignments)
    {
        TeamCards.Add(BuildTeamCardData(Assignment));
    }

    // Build companion bench entries.
    TArray<FVCascadeCompanionBenchEntry> BenchEntries = BuildBenchEntries();

    // Fire the Blueprint event to populate the UI.
    OnPlanningScreenReady(TeamCards, BenchEntries);
}

void UVCascadeWidget::OnCompanionDropped(FName CompanionID, int32 TeamID)
{
    if (!CachedCascadeManager.IsValid()) return;

    // Route to VCascadeManager  -  it handles swap logic and delegate broadcasting.
    CachedCascadeManager->AssignCompanionToTeam(TeamID, CompanionID);

    // HandleTeamAssignmentChanged fires via delegate and refreshes UI.
    // No direct UI update needed here.
}

void UVCascadeWidget::OnCompanionRemovedFromTeam(int32 TeamID)
{
    if (!CachedCascadeManager.IsValid()) return;

    // Unassign by passing NAME_None.
    CachedCascadeManager->AssignCompanionToTeam(TeamID, NAME_None);
}

bool UVCascadeWidget::GetIsTrueEndingEligible() const
{
    if (!CachedCascadeManager.IsValid()) return false;
    return CachedCascadeManager->IsTrueEndingEligible();
}

int32 UVCascadeWidget::GetCompanionAssignedTeamCount() const
{
    if (!CachedCascadeManager.IsValid()) return 0;

    // Count the number of NPC teams that have a companion assigned.
    int32 Count = 0;
    for (const FVCascadeTeamAssignment& Assignment
         : CachedCascadeManager->GetAllTeamAssignments())
    {
        if (!Assignment.TeamData || Assignment.TeamData->bIsPlayerTeam) continue;
        if (!Assignment.AssignedCompanionID.IsNone()) ++Count;
    }
    return Count;
}

int32 UVCascadeWidget::GetBondCompanionCount() const
{
    if (!CachedCascadeManager.IsValid()) return 0;
    return CachedCascadeManager->GetBondCompanionCount();
}

FText UVCascadeWidget::GetTeamSuccessChanceText(int32 TeamID) const
{
    if (!CachedCascadeManager.IsValid())
    {
        return FText::FromString(TEXT(" - "));
    }

    FVCascadeTeamAssignment Assignment = CachedCascadeManager->GetTeamAssignment(TeamID);
    if (!Assignment.TeamData)
    {
        return FText::FromString(TEXT(" - "));
    }

    // Player team always shows "100%" rather than a success bar.
    if (Assignment.TeamData->bIsPlayerTeam)
    {
        return NSLOCTEXT("VCascadeWidget", "PlayerTeamChance", "100%");
    }

    int32 Percent = FMath::RoundToInt(Assignment.CachedSuccessChance * 100.0f);
    return FText::Format(
        NSLOCTEXT("VCascadeWidget", "TeamChanceFormat", "{0}%"),
        FText::AsNumber(Percent));
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

FVCascadeTeamCardData UVCascadeWidget::BuildTeamCardData(
    const FVCascadeTeamAssignment& Assignment) const
{
    FVCascadeTeamCardData Card;

    if (!Assignment.TeamData)
    {
        return Card;
    }

    Card.TeamID            = Assignment.TeamData->TeamID;
    Card.TeamName          = Assignment.TeamData->TeamName;
    Card.RecommendedElement= Assignment.TeamData->RecommendedElement;
    Card.SuccessChancePercent = Assignment.CachedSuccessChance * 100.0f;
    Card.bIsPlayerTeam     = Assignment.TeamData->bIsPlayerTeam;
    Card.AssignedCompanionID = Assignment.AssignedCompanionID;
    Card.AssignedNPCAllyIDs  = Assignment.AssignedNPCAllyIDs;
    Card.TeamColor         = Assignment.TeamData->TeamColor;
    Card.MapMarkerPosition = Assignment.TeamData->MapMarkerPosition;
    Card.bSucceeded        = Assignment.bSucceeded;

    // Resolve the anchor's display name via VNullAnchorManager ("???" rule).
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        UVNullAnchorManager* AnchorMgr = GI->GetSubsystem<UVNullAnchorManager>();
        if (AnchorMgr)
        {
            Card.TargetAnchorName = AnchorMgr->GetAnchorDisplayName(
                Assignment.TeamData->TargetAnchorID);
        }
    }

    if (Card.TargetAnchorName.IsEmpty())
    {
        Card.TargetAnchorName = FText::FromString(TEXT("???"));
    }

    return Card;
}

TArray<FVCascadeCompanionBenchEntry> UVCascadeWidget::BuildBenchEntries() const
{
    TArray<FVCascadeCompanionBenchEntry> Entries;

    if (!CachedCompanionManager.IsValid() || !CachedCascadeManager.IsValid())
    {
        return Entries;
    }

    // Get all recruited companions from the roster.
    const TArray<FName> CompanionIDs = CachedCompanionManager->GetAllRecruitedCompanions();

    // Look up the approval system once for portrait tier selection.
    UVApprovalSystem* ApprovalSys = nullptr;
    if (UGameInstance* GI = GetGameInstance())
    {
        ApprovalSys = GI->GetSubsystem<UVApprovalSystem>();
    }

    for (FName CompID : CompanionIDs)
    {
        FVCascadeCompanionBenchEntry Entry;
        Entry.CompanionID = CompID;

        // Get display data from VCompanionManager.
        UVCompanionDisplayData* DisplayData =
            CachedCompanionManager->GetCompanionDisplayData(CompID);
        if (DisplayData)
        {
            Entry.CompanionName = DisplayData->DisplayName;

            // GetPortraitTexture needs the current approval tier for the portrait pack.
            // Default to Guarded if VApprovalSystem is unavailable.
            const EVApprovalTier Tier = ApprovalSys
                ? ApprovalSys->GetApprovalTier(CompID)
                : EVApprovalTier::Guarded;
            Entry.PortraitTexture = DisplayData->GetPortraitTexture(FName("neutral"), Tier);
        }

        // Get the companion's class element for element-match hint.
        // We don't access VCascadeManager's private helper directly  -  we read
        // the class from VCompanionManager and map it using the same static helper.
        // (The widget doesn't own the mapping  -  it just shows what the manager provides.)
        // Phase 59 TODO: VCascadeManager could expose GetCompanionClassElement as BlueprintPure.

        Entry.bIsAssigned      = CachedCascadeManager->IsCompanionAssigned(CompID);
        Entry.AssignedToTeamID = CachedCascadeManager->GetTeamForCompanion(CompID);

        Entries.Add(Entry);
    }

    return Entries;
}

void UVCascadeWidget::HandleTeamAssignmentChanged(int32 TeamID)
{
    if (!CachedCascadeManager.IsValid()) return;

    // Rebuild just the changed team's card.
    FVCascadeTeamAssignment Assignment = CachedCascadeManager->GetTeamAssignment(TeamID);
    FVCascadeTeamCardData Card = BuildTeamCardData(Assignment);
    OnTeamCardUpdated(Card);

    // Rebuild bench entries since assignment state may have changed for a companion.
    TArray<FVCascadeCompanionBenchEntry> BenchEntries = BuildBenchEntries();
    OnBenchUpdated(BenchEntries);

    // Check if True Ending eligibility changed  -  fire event only on state change.
    bool bNowEligible = CachedCascadeManager->IsTrueEndingEligible();
    if (bNowEligible != bCachedTrueEndingEligible)
    {
        bCachedTrueEndingEligible = bNowEligible;
        OnTrueEndingEligibilityChanged(bNowEligible);
    }
}

void UVCascadeWidget::HandleCascadePhaseChanged(EVCascadePhase NewPhase)
{
    OnCascadePhaseChanged(NewPhase);
}

void UVCascadeWidget::HandleTeamResultResolved(int32 TeamID, bool bSucceeded)
{
    OnTeamResultRevealed(TeamID, bSucceeded);
}

void UVCascadeWidget::HandleCascadeComplete(bool bIsTrueEnding)
{
    OnCascadeResolved(bIsTrueEnding);
}
