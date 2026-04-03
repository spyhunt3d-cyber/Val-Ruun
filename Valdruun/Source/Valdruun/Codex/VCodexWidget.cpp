#include "VCodexWidget.h"

// VCodexManager  -  the subsystem we query and bind delegates from.
#include "VCodexManager.h"

// Text formatting.
#include "Internationalization/Text.h"

// UE5 helper for reaching subsystems.
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// UUserWidget LIFECYCLE
// =============================================================================

void UVCodexWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // ── Cache the subsystem ──
    // VCodexManager is a GameInstanceSubsystem  -  it lives for the entire session.
    // We cache it here once to avoid repeated subsystem lookups in every query call.
    UGameInstance* GI = GetGameInstance();
    CachedCodexMgr = GI ? GI->GetSubsystem<UVCodexManager>() : nullptr;

    if (!CachedCodexMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexWidget::NativeConstruct  -  VCodexManager not found. "
                 "The Codex widget will not function correctly."));
        return;
    }

    // ── Bind the unlock delegate ──
    // When VCodexManager unlocks a new entry while this widget is on screen,
    // HandleEntryUnlocked is called so Blueprint can refresh the entry list.
    CachedCodexMgr->OnEntryUnlocked.AddDynamic(this, &UVCodexWidget::HandleEntryUnlocked);
}

void UVCodexWidget::NativeDestruct()
{
    // ── Unbind the delegate ──
    // Always unbind before destruction to prevent stale callbacks.
    // Unbinding from a null manager is a no-op (safe).
    if (CachedCodexMgr)
    {
        CachedCodexMgr->OnEntryUnlocked.RemoveDynamic(this, &UVCodexWidget::HandleEntryUnlocked);
    }

    Super::NativeDestruct();
}


// =============================================================================
// OPEN / CLOSE
// =============================================================================

void UVCodexWidget::OpenCodex()
{
    // Reset to default state  -  Kingdoms tab, no selection, no search.
    ActiveCategory   = EVCodexCategory::Kingdoms;
    SelectedEntryID  = NAME_None;
    bInSearchMode    = false;
    CurrentSearchKeyword.Empty();

    // Fire the Blueprint event so the visual panel becomes visible and
    // the first category tab is highlighted.
    OnCodexOpened();

    // Immediately fire the category-changed event for Kingdoms so Blueprint
    // populates the entry list without requiring a manual tab click.
    if (CachedCodexMgr)
    {
        UVCodexCategoryData* CatData = CachedCodexMgr->GetCategoryData(ActiveCategory);
        const int32 Unlocked = CachedCodexMgr->GetCategoryUnlockedCount(ActiveCategory);
        const int32 Total    = CachedCodexMgr->GetCategoryTotalCount(ActiveCategory);
        OnCategoryChanged(ActiveCategory, CatData, Unlocked, Total);
    }
}

void UVCodexWidget::CloseCodex()
{
    // Fire the Blueprint event first so closing animations can play before
    // the widget is removed from the viewport.
    OnCodexClosed();

    // Remove the widget. Blueprint animations should call RemoveFromParent
    // at the end of their closing animation if a delay is needed  -  in that
    // case, Blueprint overrides this by NOT binding a close button directly
    // to CloseCodex() and instead playing the animation first.
    // For the non-animated path, RemoveFromParent here is correct.
    RemoveFromParent();
}


// =============================================================================
// NAVIGATION
// =============================================================================

void UVCodexWidget::SelectCategory(EVCodexCategory NewCategory)
{
    // Do nothing if the player clicked the already-active tab.
    if (NewCategory == ActiveCategory && !bInSearchMode)
    {
        return;
    }

    // Exit search mode if we were in it  -  clicking a tab clears the search.
    if (bInSearchMode)
    {
        bInSearchMode = false;
        CurrentSearchKeyword.Empty();
        // OnSearchModeExited is NOT fired here  -  OnCategoryChanged replaces it
        // because the category change already tells Blueprint to rebuild the list.
    }

    ActiveCategory  = NewCategory;
    SelectedEntryID = NAME_None;

    // Clear the detail view  -  the old selection no longer applies.
    OnDetailViewCleared();

    if (!CachedCodexMgr)
    {
        return;
    }

    // Build the data Blueprint needs to render the new tab's entry list.
    UVCodexCategoryData* CatData = CachedCodexMgr->GetCategoryData(ActiveCategory);
    const int32 Unlocked = CachedCodexMgr->GetCategoryUnlockedCount(ActiveCategory);
    const int32 Total    = CachedCodexMgr->GetCategoryTotalCount(ActiveCategory);

    OnCategoryChanged(ActiveCategory, CatData, Unlocked, Total);
}

void UVCodexWidget::SelectEntry(FName EntryID)
{
    if (!CachedCodexMgr)
    {
        return;
    }

    if (EntryID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexWidget::SelectEntry  -  called with NAME_None. Ignored."));
        return;
    }

    SelectedEntryID = EntryID;

    // Look up the data asset for this entry.
    UVCodexData* Entry = CachedCodexMgr->GetEntryByID(EntryID);
    if (!Entry)
    {
        // GetEntryByID already logs a warning  -  no need to repeat it here.
        return;
    }

    if (CachedCodexMgr->IsEntryUnlocked(EntryID))
    {
        // Unlocked entry: show full data in the detail view.
        // Resolve the header art  -  per-entry override takes priority.
        UTexture2D* HeaderArt = GetDetailHeaderArt(Entry);
        OnEntrySelected(Entry, HeaderArt);
    }
    else
    {
        // Locked (non-secret) entry: show silhouette and "???" title.
        // Secret locked entries should never reach this point  -  they are
        // excluded from the list by VCodexManager::GetEntriesByCategory().
        OnLockedEntrySelected(Entry);
    }
}

void UVCodexWidget::ClearDetailSelection()
{
    SelectedEntryID = NAME_None;
    OnDetailViewCleared();
}


// =============================================================================
// SEARCH
// =============================================================================

void UVCodexWidget::HandleSearchTextChanged(const FString& Keyword)
{
    if (!CachedCodexMgr)
    {
        return;
    }

    // Enforce a 2-character minimum before querying.
    // Shorter keywords produce too many false-positive matches and are slow.
    if (Keyword.Len() < 2)
    {
        if (bInSearchMode)
        {
            // The player was in search mode but just cleared the bar below threshold.
            bInSearchMode = false;
            CurrentSearchKeyword.Empty();
            OnSearchModeExited();
        }
        return;
    }

    // Enter search mode (or stay in it with a new keyword).
    bInSearchMode        = true;
    CurrentSearchKeyword = Keyword;

    // Clear any selected entry  -  search results don't preserve selection.
    SelectedEntryID = NAME_None;
    OnDetailViewCleared();

    // Get results so Blueprint knows the count for a "X results" label.
    const TArray<UVCodexData*> Results = CachedCodexMgr->SearchEntries(Keyword);
    OnSearchModeEntered(Keyword, Results.Num());
}

void UVCodexWidget::ClearSearch()
{
    if (!bInSearchMode)
    {
        return;
    }

    bInSearchMode = false;
    CurrentSearchKeyword.Empty();

    // Clear detail selection since search results are going away.
    SelectedEntryID = NAME_None;
    OnDetailViewCleared();

    OnSearchModeExited();
}


// =============================================================================
// QUERY HELPERS
// =============================================================================

TArray<UVCodexData*> UVCodexWidget::GetCurrentEntryList() const
{
    if (!CachedCodexMgr)
    {
        return TArray<UVCodexData*>();
    }

    if (bInSearchMode && CurrentSearchKeyword.Len() >= 2)
    {
        // Search mode: cross-category results sorted by category then title.
        return CachedCodexMgr->SearchEntries(CurrentSearchKeyword);
    }

    // Normal mode: entries for the active category, including non-secret locked.
    return CachedCodexMgr->GetEntriesByCategory(ActiveCategory);
}

UVCodexCategoryData* UVCodexWidget::GetCategoryData(EVCodexCategory Category) const
{
    if (!CachedCodexMgr)
    {
        return nullptr;
    }
    return CachedCodexMgr->GetCategoryData(Category);
}

FText UVCodexWidget::GetCategoryProgressText(EVCodexCategory Category) const
{
    if (!CachedCodexMgr)
    {
        return FText::FromString(TEXT("0 / 0"));
    }

    const int32 Unlocked = CachedCodexMgr->GetCategoryUnlockedCount(Category);
    const int32 Total    = CachedCodexMgr->GetCategoryTotalCount(Category);

    // Format as "X / Y"  -  matches the bestiary and achievement tab pattern.
    return FText::Format(
        NSLOCTEXT("Codex", "CategoryProgress", "{0} / {1}"),
        FText::AsNumber(Unlocked),
        FText::AsNumber(Total));
}

FText UVCodexWidget::GetTotalProgressText() const
{
    if (!CachedCodexMgr)
    {
        return FText::FromString(TEXT("0 / 0"));
    }

    const int32 TotalUnlocked = CachedCodexMgr->GetTotalUnlockedCount();
    const int32 TotalEntries  = CachedCodexMgr->GetTotalEntryCount();

    return FText::Format(
        NSLOCTEXT("Codex", "TotalProgress", "{0} / {1}"),
        FText::AsNumber(TotalUnlocked),
        FText::AsNumber(TotalEntries));
}

bool UVCodexWidget::IsEntryUnlocked(FName EntryID) const
{
    if (!CachedCodexMgr)
    {
        return false;
    }
    return CachedCodexMgr->IsEntryUnlocked(EntryID);
}

UTexture2D* UVCodexWidget::GetDetailHeaderArt(const UVCodexData* Entry) const
{
    if (!Entry)
    {
        return nullptr;
    }

    // Per-entry override takes priority over the category default.
    if (Entry->CategoryHeaderArt)
    {
        return Entry->CategoryHeaderArt;
    }

    // Fall back to the category-level header art.
    if (CachedCodexMgr)
    {
        UVCodexCategoryData* CatData = CachedCodexMgr->GetCategoryData(Entry->Category);
        if (CatData)
        {
            return CatData->CategoryHeaderArt;
        }
    }

    // Neither override nor category default is set  -  Blueprint shows solid color.
    return nullptr;
}


// =============================================================================
// DELEGATE HANDLER
// =============================================================================

void UVCodexWidget::HandleEntryUnlocked(FName UnlockedEntryID)
{
    if (!CachedCodexMgr)
    {
        return;
    }

    // Get the data asset for the newly unlocked entry so Blueprint has
    // everything it needs to update the list (thumbnail, category, title).
    UVCodexData* Entry = CachedCodexMgr->GetEntryByID(UnlockedEntryID);
    if (!Entry)
    {
        return;
    }

    // Fire the Blueprint event  -  Blueprint decides how to visually refresh
    // based on whether the unlocked entry is in the currently visible category.
    OnNewEntryUnlockedWhileOpen(Entry);
}
