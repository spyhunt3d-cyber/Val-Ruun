#include "UI/VQuestJournalWidget.h"
#include "Quests/VQuestManager.h"
#include "Quests/VQuestData.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestJournalWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the quest manager subsystem for the lifetime of this widget.
    // VQuestManager lives for the entire game session, so the pointer is stable.
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedQuestMgr = GI->GetSubsystem<UVQuestManager>();
        if (!CachedQuestMgr)
        {
            UE_LOG(LogTemp, Error,
                TEXT("VQuestJournalWidget::NativeConstruct — VQuestManager subsystem not found."));
        }
    }
}

void UVQuestJournalWidget::NativeDestruct()
{
    CachedQuestMgr = nullptr;
    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestJournalWidget::OpenJournal()
{
    // Always rebuild from live data — quest states change during play.
    ActiveEntries.Reset();
    CompletedEntries.Reset();

    if (!CachedQuestMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VQuestJournalWidget::OpenJournal — no quest manager cached."));
        OnJournalOpened(ActiveEntries, CompletedEntries);
        return;
    }

    // Build active quest entries from the runtime quest instances.
    for (const FVQuestInstance& Instance : CachedQuestMgr->GetAllActiveQuests())
    {
        if (Instance.IsValid())
        {
            ActiveEntries.Add(BuildEntryFromInstance(Instance));
        }
    }

    // Build completed entries. For completed quests we only have the IDs —
    // the full data must be looked up from the DataAsset via the ID.
    // Blueprint resolves the display name; we populate what C++ can easily supply.
    for (const FName& CompletedID : CachedQuestMgr->GetAllCompletedQuestIDs())
    {
        FVQuestJournalEntry Entry;
        Entry.QuestID     = CompletedID;
        Entry.OutcomeText = NSLOCTEXT("VQuestJournal", "CompletedOutcome", "Quest completed.");
        CompletedEntries.Add(Entry);
    }

    // Apply the current sort filter before firing so Blueprint gets sorted data.
    ActiveEntries = SortEntries(ActiveEntries);

    OnJournalOpened(ActiveEntries, CompletedEntries);
}

void UVQuestJournalWidget::CloseJournal()
{
    OnJournalClosed();
    // Blueprint calls RemoveFromParent after the close animation finishes.
}


// ─────────────────────────────────────────────────────────────────────────────
// NAVIGATION
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestJournalWidget::SetActiveTab(EVQuestJournalTab NewTab)
{
    if (CurrentTab == NewTab)
    {
        return; // no-op — already on this tab
    }

    CurrentTab = NewTab;
    OnTabChanged(NewTab);
}

void UVQuestJournalWidget::SelectEntry(FName QuestID)
{
    if (!CachedQuestMgr || QuestID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VQuestJournalWidget::SelectEntry — invalid QuestID or missing quest manager."));
        return;
    }

    // Search the active quest list for the matching instance.
    for (const FVQuestInstance& Instance : CachedQuestMgr->GetAllActiveQuests())
    {
        if (Instance.IsValid() && Instance.QuestData->QuestID == QuestID)
        {
            const FVQuestJournalEntry       Entry      = BuildEntryFromInstance(Instance);
            const TArray<FVQuestObjectiveEntry> Objectives = BuildObjectiveList(Instance);
            OnQuestEntrySelected(Entry, Objectives);
            return;
        }
    }

    // Quest not in the active list — it is completed. Send a minimal entry.
    FVQuestJournalEntry CompletedEntry;
    CompletedEntry.QuestID = QuestID;
    OnQuestEntrySelected(CompletedEntry, TArray<FVQuestObjectiveEntry>());
}

void UVQuestJournalWidget::SetTrackedQuest(FName QuestID)
{
    // Track the quest locally — used by Blueprint to highlight the tracked row.
    // VQuestManager does not yet have a SetTrackedQuest() method; when it is added
    // in a future phase, call it here. For now the tracked state lives in this widget.
    TrackedQuestID = QuestID;
}

void UVQuestJournalWidget::SetSortFilter(EVQuestSortFilter Filter)
{
    CurrentSortFilter = Filter;
    TArray<FVQuestJournalEntry> Sorted = SortEntries(ActiveEntries);
    OnFilteredListReady(Sorted);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVQuestJournalEntry UVQuestJournalWidget::BuildEntryFromInstance(
    const FVQuestInstance& Instance) const
{
    FVQuestJournalEntry Entry;
    if (!Instance.IsValid())
    {
        return Entry;
    }

    const UVQuestData* Data = Instance.QuestData;
    Entry.QuestID            = Data->QuestID;
    Entry.DisplayName        = Data->DisplayName;
    Entry.bIsGuildCommission = Data->bIsGuildCommission;
    Entry.QuestTier          = static_cast<int32>(Data->Tier);

    // Build current objective text: first incomplete objective in order.
    // ObjectiveDescriptions is a parallel TArray<FText> to ObjectiveIDs.
    Entry.CurrentObjectiveText =
        NSLOCTEXT("VQuestJournal", "AllObjectivesComplete", "All objectives complete.");

    for (int32 i = 0; i < Data->ObjectiveIDs.Num(); ++i)
    {
        if (!Instance.CompletedObjectiveIDs.Contains(Data->ObjectiveIDs[i]))
        {
            // Use the parallel description array; fall back to ID if index is out of range.
            Entry.CurrentObjectiveText = Data->ObjectiveDescriptions.IsValidIndex(i)
                ? Data->ObjectiveDescriptions[i]
                : FText::FromName(Data->ObjectiveIDs[i]);
            break;
        }
    }

    // Short reward preview string (e.g. "450 XP | 120 g").
    Entry.RewardPreviewText = FText::Format(
        NSLOCTEXT("VQuestJournal", "RewardFmt", "{0} XP | {1} g"),
        FText::AsNumber(Data->XPReward),
        FText::AsNumber(Data->GoldReward));

    return Entry;
}

TArray<FVQuestObjectiveEntry> UVQuestJournalWidget::BuildObjectiveList(
    const FVQuestInstance& Instance) const
{
    TArray<FVQuestObjectiveEntry> Result;
    if (!Instance.IsValid())
    {
        return Result;
    }

    const UVQuestData* Data = Instance.QuestData;
    for (int32 i = 0; i < Data->ObjectiveIDs.Num(); ++i)
    {
        FVQuestObjectiveEntry ObjEntry;
        ObjEntry.ObjectiveID  = Data->ObjectiveIDs[i];
        ObjEntry.bIsCompleted = Instance.CompletedObjectiveIDs.Contains(Data->ObjectiveIDs[i]);
        ObjEntry.ObjectiveText = Data->ObjectiveDescriptions.IsValidIndex(i)
            ? Data->ObjectiveDescriptions[i]
            : FText::FromName(Data->ObjectiveIDs[i]);
        Result.Add(ObjEntry);
    }

    return Result;
}

TArray<FVQuestJournalEntry> UVQuestJournalWidget::SortEntries(
    const TArray<FVQuestJournalEntry>& Entries) const
{
    TArray<FVQuestJournalEntry> Sorted = Entries;

    switch (CurrentSortFilter)
    {
        case EVQuestSortFilter::ByTier:
            // Higher tier quests appear first (GDD emphasis: higher tier = more important).
            Sorted.Sort([](const FVQuestJournalEntry& A, const FVQuestJournalEntry& B)
            {
                return A.QuestTier > B.QuestTier;
            });
            break;

        case EVQuestSortFilter::GuildOnly:
            // Keep only guild commissions.
            Sorted = Sorted.FilterByPredicate([](const FVQuestJournalEntry& E)
            {
                return E.bIsGuildCommission;
            });
            break;

        case EVQuestSortFilter::MainQuestOnly:
            // Main quests are Tier >= 4 and are not guild commissions.
            Sorted = Sorted.FilterByPredicate([](const FVQuestJournalEntry& E)
            {
                return E.QuestTier >= 4 && !E.bIsGuildCommission;
            });
            break;

        case EVQuestSortFilter::Default:
        default:
            // Default: preserve insertion order from VQuestManager.
            break;
    }

    return Sorted;
}
