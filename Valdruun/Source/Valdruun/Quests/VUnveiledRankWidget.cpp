#include "VUnveiledRankWidget.h"
#include "VUnveiledRankManager.h"
#include "Engine/GameInstance.h"

// =============================================================================
// UUserWidget lifecycle
// =============================================================================

void UVUnveiledRankWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the rank manager for delegate binding and query calls.
    if (UGameInstance* GI = GetGameInstance())
    {
        RankManager = GI->GetSubsystem<UVUnveiledRankManager>();
    }

    if (IsValid(RankManager))
    {
        // Bind to rank advancement so we can fire the rank-up animation.
        RankManager->OnRankAdvanced.AddDynamic(
            this, &UVUnveiledRankWidget::HandleRankAdvanced);

        // Bind to progress updates so the bar stays live between rank-ups.
        RankManager->OnProgressUpdated.AddDynamic(
            this, &UVUnveiledRankWidget::HandleProgressUpdated);
    }

    // Populate all display elements immediately on open.
    Refresh();
}

void UVUnveiledRankWidget::NativeDestruct()
{
    // Always remove dynamic bindings before the widget is destroyed to prevent
    // callbacks firing on a garbage-collected object.
    if (IsValid(RankManager))
    {
        RankManager->OnRankAdvanced.RemoveDynamic(
            this, &UVUnveiledRankWidget::HandleRankAdvanced);

        RankManager->OnProgressUpdated.RemoveDynamic(
            this, &UVUnveiledRankWidget::HandleProgressUpdated);
    }

    Super::NativeDestruct();
}


// =============================================================================
// QUERIES
// =============================================================================

FVRankProgressData UVUnveiledRankWidget::GetCurrentProgressData() const
{
    if (!IsValid(RankManager))
    {
        // Return a default Outsider snapshot if the subsystem is unavailable.
        return FVRankProgressData{};
    }

    return RankManager->GetProgressData();
}

UVUnveiledRankDisplayData* UVUnveiledRankWidget::GetDisplayDataForRank(EVUnveiledRank Rank) const
{
    const int32 Index = static_cast<int32>(Rank);

    if (!DisplayDataAssets.IsValidIndex(Index))
    {
        // Designer hasn't populated all six slots in the Blueprint subclass.
        UE_LOG(LogTemp, Warning,
            TEXT("VUnveiledRankWidget: DisplayDataAssets[%d] is out of range. "
                 "Populate all 6 rank assets in WBP_UnveiledRankWidget."), Index);
        return nullptr;
    }

    return DisplayDataAssets[Index].Get();
}

void UVUnveiledRankWidget::Refresh()
{
    if (!IsValid(RankManager))
    {
        return;
    }

    const FVRankProgressData     ProgressData = RankManager->GetProgressData();
    UVUnveiledRankDisplayData*   DisplayData  = GetDisplayDataForRank(ProgressData.CurrentRank);

    // Fire the Blueprint event so the designer refreshes badge, bar, and labels.
    OnRankDataReady(ProgressData, DisplayData);
}


// =============================================================================
// PRIVATE — DELEGATE HANDLERS
// =============================================================================

void UVUnveiledRankWidget::HandleRankAdvanced(EVUnveiledRank OldRank, EVUnveiledRank NewRank)
{
    if (!IsValid(RankManager))
    {
        return;
    }

    // Build the fresh snapshot (rank is already updated inside the manager).
    const FVRankProgressData   NewProgressData = RankManager->GetProgressData();
    UVUnveiledRankDisplayData* NewDisplayData  = GetDisplayDataForRank(NewRank);

    // Notify Blueprint to play the rank-up animation and swap rank art.
    OnRankUp(NewProgressData, NewDisplayData);
}

void UVUnveiledRankWidget::HandleProgressUpdated(EVUnveiledRank Rank)
{
    if (!IsValid(RankManager))
    {
        return;
    }

    // Pass a fresh snapshot to Blueprint so the bar and marks label stay accurate.
    const FVRankProgressData ProgressData = RankManager->GetProgressData();
    OnProgressUpdated(ProgressData);
}
