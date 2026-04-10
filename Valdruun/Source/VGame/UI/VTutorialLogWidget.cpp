#include "VTutorialLogWidget.h"

#include "VTutorialManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// POPULATION
// =============================================================================

void UVTutorialLogWidget::PopulateLog(EVTutorialCategory Category)
{
    ActiveCategory = Category;

    // Get the manager. If it's not available (e.g. called from the editor preview),
    // fire with an empty list so Blueprint doesn't crash.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialLogWidget: PopulateLog — no GameInstance. Log will be empty."));
        OnLogPopulated(TArray<FVLogEntryDisplay>(), 0);
        return;
    }

    UVTutorialManager* TutMgr = GI->GetSubsystem<UVTutorialManager>();
    if (!TutMgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialLogWidget: PopulateLog — VTutorialManager not found. Log will be empty."));
        OnLogPopulated(TArray<FVLogEntryDisplay>(), 0);
        return;
    }

    // Get total unlocked count (unfiltered) for the counter badge at the top.
    const int32 TotalUnlocked = TutMgr->GetUnlockedLogEntries(EVTutorialCategory::All).Num();

    // Discover which entries are newly unlocked since the last time the log opened.
    // On first call per session: build the NewEntrySinceLastOpen set from all
    // entries that are unlocked but haven't been read yet.
    // We do this lazily on first PopulateLog() call rather than in NativeConstruct
    // so that TutorialManager has finished loading its save data first.
    if (NewEntrySinceLastOpen.Num() == 0)
    {
        TArray<UVTutorialData*> AllEntries = TutMgr->GetUnlockedLogEntries(EVTutorialCategory::All);
        for (const UVTutorialData* Entry : AllEntries)
        {
            if (IsValid(Entry))
            {
                NewEntrySinceLastOpen.Add(Entry->TutorialID);
            }
        }
    }

    // Build the filtered+searched display list and fire the event.
    TArray<FVLogEntryDisplay> DisplayList = BuildDisplayList(ActiveCategory, ActiveSearchText);
    OnLogPopulated(DisplayList, TotalUnlocked);
}

void UVTutorialLogWidget::SetSearchText(const FText& SearchText)
{
    ActiveSearchText = SearchText;

    // Re-populate with the existing category filter and the new search text.
    PopulateLog(ActiveCategory);
}

void UVTutorialLogWidget::ClearAllFilters()
{
    ActiveCategory   = EVTutorialCategory::All;
    ActiveSearchText = FText::GetEmpty();

    PopulateLog(EVTutorialCategory::All);
}


// =============================================================================
// ENTRY INTERACTION
// =============================================================================

void UVTutorialLogWidget::NotifyEntrySelected(FName TutorialID)
{
    if (TutorialID == NAME_None)
    {
        return;
    }

    SelectedEntryID = TutorialID;

    // Look up the entry data and fire the detail panel event.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVTutorialManager* TutMgr = GI->GetSubsystem<UVTutorialManager>();
    if (!TutMgr)
    {
        return;
    }

    const UVTutorialData* Data = TutMgr->GetTutorialData(TutorialID);
    if (!IsValid(Data))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialLogWidget: NotifyEntrySelected('%s') — entry not found in registry."),
               *TutorialID.ToString());
        return;
    }

    // Build the display struct and fire to Blueprint for the detail panel.
    FVLogEntryDisplay EntryDisplay = MakeDisplayEntry(Data);
    OnEntrySelected(EntryDisplay);

    // Mark this entry as read (clears the "New" badge).
    MarkEntryRead(TutorialID);
}

void UVTutorialLogWidget::NotifyVoiceRequested()
{
    if (SelectedEntryID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialLogWidget: NotifyVoiceRequested — no entry selected."));
        return;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVTutorialManager* TutMgr = GI->GetSubsystem<UVTutorialManager>();
    if (!TutMgr)
    {
        return;
    }

    const UVTutorialData* Data = TutMgr->GetTutorialData(SelectedEntryID);
    if (!IsValid(Data))
    {
        return;
    }

    // Fire the event. Blueprint routes it to VAudioManager or VDialogueManager.
    // If VoiceLineID is NAME_None, the entry has no voice line — Blueprint handles that.
    OnVoicePlaybackRequested(Data->VoiceLineID);
}

void UVTutorialLogWidget::MarkEntryRead(FName TutorialID)
{
    NewEntrySinceLastOpen.Remove(TutorialID);
}

void UVTutorialLogWidget::MarkAllEntriesRead()
{
    NewEntrySinceLastOpen.Reset();
}


// =============================================================================
// QUERIES
// =============================================================================

int32 UVTutorialLogWidget::GetEntryCountForCategory(EVTutorialCategory Category) const
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return 0;
    }

    UVTutorialManager* TutMgr = GI->GetSubsystem<UVTutorialManager>();
    if (!TutMgr)
    {
        return 0;
    }

    return TutMgr->GetUnlockedLogEntries(Category).Num();
}

bool UVTutorialLogWidget::IsEntryNew(FName TutorialID) const
{
    return NewEntrySinceLastOpen.Contains(TutorialID);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

TArray<FVLogEntryDisplay> UVTutorialLogWidget::BuildDisplayList(
    EVTutorialCategory Category,
    const FText& SearchText) const
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return TArray<FVLogEntryDisplay>();
    }

    UVTutorialManager* TutMgr = GI->GetSubsystem<UVTutorialManager>();
    if (!TutMgr)
    {
        return TArray<FVLogEntryDisplay>();
    }

    // Get the category-filtered list from the manager.
    TArray<UVTutorialData*> Entries = TutMgr->GetUnlockedLogEntries(Category);

    TArray<FVLogEntryDisplay> Result;
    Result.Reserve(Entries.Num());

    const FString SearchStr = SearchText.ToString().ToLower();
    const bool    bSearching = !SearchStr.IsEmpty();

    for (const UVTutorialData* Data : Entries)
    {
        if (!IsValid(Data))
        {
            continue;
        }

        // Apply text search filter if active.
        if (bSearching)
        {
            const FString TitleLower = Data->Title.ToString().ToLower();
            const FString BodyLower  = Data->BodyText.ToString().ToLower();

            // Only include the entry if either the title or body matches the search.
            if (!TitleLower.Contains(SearchStr) && !BodyLower.Contains(SearchStr))
            {
                continue;
            }
        }

        Result.Add(MakeDisplayEntry(Data));
    }

    // Sort alphabetically by category, then by title, for a consistent reading order.
    Result.Sort([](const FVLogEntryDisplay& A, const FVLogEntryDisplay& B)
    {
        if (A.Category != B.Category)
        {
            return static_cast<uint8>(A.Category) < static_cast<uint8>(B.Category);
        }
        return A.Title.ToString() < B.Title.ToString();
    });

    return Result;
}

FVLogEntryDisplay UVTutorialLogWidget::MakeDisplayEntry(const UVTutorialData* Data) const
{
    FVLogEntryDisplay Entry;
    Entry.TutorialID       = Data->TutorialID;
    Entry.Title            = Data->Title;
    Entry.BodyText         = Data->BodyText;
    Entry.ElderBramCitation = Data->ElderBramCitation;
    Entry.VoiceLineID      = Data->VoiceLineID;
    Entry.Category         = Data->Category;
    Entry.bIsNew           = NewEntrySinceLastOpen.Contains(Data->TutorialID);

    return Entry;
}
