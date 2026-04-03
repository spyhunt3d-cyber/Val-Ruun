#include "VLootResultWidget.h"

// Loot manager  -  source of battle loot summary and OnLootGranted delegate.
#include "Items/VLootManager.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVLootResultWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VLootManager so we don't call GetSubsystem on every entry append.
    UGameInstance* GI = GetGameInstance();
    CachedLootManager = GI ? GI->GetSubsystem<UVLootManager>() : nullptr;

    if (!CachedLootManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootResultWidget::NativeConstruct  -  VLootManager not found. "
                 "Loot result widget will not function correctly."));
        return;
    }

    // In incremental mode, bind to OnLootGranted so each enemy death appends
    // its row immediately. In full-summary mode, the widget is populated
    // manually by PopulateFromBattleSummary() after combat ends.
    if (bIncrementalMode)
    {
        CachedLootManager->OnLootGranted.AddDynamic(
            this, &UVLootResultWidget::AppendLootEntry);
    }
}

void UVLootResultWidget::NativeDestruct()
{
    // Unbind the incremental delegate before destruction to prevent stale callbacks.
    if (CachedLootManager && bIncrementalMode)
    {
        CachedLootManager->OnLootGranted.RemoveDynamic(
            this, &UVLootResultWidget::AppendLootEntry);
    }

    Super::NativeDestruct();
}


// =============================================================================
// POPULATION
// =============================================================================

void UVLootResultWidget::PopulateFromBattleSummary()
{
    if (!CachedLootManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootResultWidget::PopulateFromBattleSummary  -  CachedLootManager is null. "
                 "Cannot populate reward list."));
        return;
    }

    // Clear any previously displayed entries (widget may be recycled).
    DisplayedResults.Empty();
    DisplayTotalGold = 0;
    DisplayTotalUnveiledMarks = 0;

    // Add each entry from the battle summary.
    const TArray<FVLootResult>& Summary = CachedLootManager->GetBattleLootSummary();
    for (const FVLootResult& Result : Summary)
    {
        AppendLootEntry(Result);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVLootResultWidget::PopulateFromBattleSummary  -  populated %d entries. "
             "Total gold: %d, Total Marks: %d."),
        DisplayedResults.Num(), DisplayTotalGold, DisplayTotalUnveiledMarks);

    // Notify Blueprint  -  it should show the fully-populated widget now.
    OnAllEntriesPopulated();
}

void UVLootResultWidget::AppendLootEntry(const FVLootResult& Result)
{
    // Add to internal list  -  GetDisplayedResults() and rebuild queries use this.
    DisplayedResults.Add(Result);

    // Update running totals for the totals row.
    DisplayTotalGold += Result.GoldDropped;
    DisplayTotalUnveiledMarks += Result.UnveiledMarksDropped;

    // Notify Blueprint  -  it adds the visual row to the scroll box.
    OnEntryAppended(Result, DisplayTotalGold);
}


// =============================================================================
// DISMISSAL
// =============================================================================

void UVLootResultWidget::OnContinuePressed()
{
    // Tell VLootManager the reward screen is done  -  clears accumulated loot.
    // Important: do this BEFORE removing the widget in case blueprint
    // needs to read totals one more time in OnLootResultDismissed.
    if (CachedLootManager)
    {
        CachedLootManager->ClearBattleLoot();
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVLootResultWidget::OnContinuePressed  -  loot reward screen dismissed. "
             "Battle loot cleared."));

    // Fire the Blueprint close event  -  Blueprint plays the dismiss animation
    // and calls RemoveFromParent() when it's done.
    OnLootResultDismissed();
}
