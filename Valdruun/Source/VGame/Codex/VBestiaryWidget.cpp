#include "VBestiaryWidget.h"

// Subsystem access  -  needed to fetch BestiaryManager and QuestManager.
#include "Kismet/GameplayStatics.h"
#include "Quests/VQuestManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVBestiaryWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // ── Cache BestiaryManager ─────────────────────────────────────────────
    UGameInstance* GI = GetGameInstance();
    BestiaryManager = GI ? GI->GetSubsystem<UVBestiaryManager>() : nullptr;

    if (!BestiaryManager)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBestiaryWidget::NativeConstruct  -  VBestiaryManager subsystem not found. "
                 "The bestiary widget will not display any data. "
                 "Fix: ensure BP_VBestiaryManager is set as the BestiaryManager subsystem "
                 "and that VValdruunGameInstance is the active Game Instance class."));
    }
    else
    {
        // Bind to OnEntryUnlocked so we can flash newly-discovered entries while open.
        // Uses AddDynamic to auto-unbind safely in NativeDestruct.
        BestiaryManager->OnEntryUnlocked.AddDynamic(
            this, &UVBestiaryWidget::HandleEntryUnlocked);
    }

    // ── Cache QuestManager ────────────────────────────────────────────────
    QuestManager = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    if (!QuestManager)
    {
        // Non-fatal  -  True Ending lore just won't show if QuestManager is missing.
        UE_LOG(LogTemp, Warning,
            TEXT("UVBestiaryWidget::NativeConstruct  -  VQuestManager not found. "
                 "True Ending lore extension will not display."));
    }

    // Reset detail mode state each time the widget is constructed.
    bDetailModeActive = false;
    CurrentDetailEnemyID = NAME_None;
}

void UVBestiaryWidget::NativeDestruct()
{
    // Unbind the entry unlock handler to prevent callbacks on a destroyed widget.
    if (BestiaryManager)
    {
        BestiaryManager->OnEntryUnlocked.RemoveDynamic(
            this, &UVBestiaryWidget::HandleEntryUnlocked);
    }

    Super::NativeDestruct();
}


// =============================================================================
// OPEN / CLOSE
// =============================================================================

void UVBestiaryWidget::OpenBestiary()
{
    if (!BestiaryManager)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBestiaryWidget::OpenBestiary  -  BestiaryManager is null. Cannot open bestiary."));
        return;
    }

    // Start in grid mode, reset detail state.
    bDetailModeActive   = false;
    CurrentDetailEnemyID = NAME_None;

    // Get the initial entry list using the current (persisted) filter state.
    TArray<UVBestiaryData*> InitialEntries = BestiaryManager->GetFilteredEntries(
        CurrentFilter.TierFilter,
        CurrentFilter.KingdomFilter,
        CurrentFilter.ElementFilter,
        CurrentFilter.bUnlockedOnly);

    // Fire the Blueprint event. Blueprint plays the open animation and builds the grid.
    OnBestiaryOpened(InitialEntries,
                     BestiaryManager->GetUnlockedEntryCount(),
                     BestiaryManager->GetTotalEntryCount());
}

void UVBestiaryWidget::CloseBestiary()
{
    // Fire the Blueprint close event. Blueprint animates the close, then calls
    // RemoveFromParent() when the animation finishes.
    OnBestiaryClosed();
}


// =============================================================================
// FILTER
// =============================================================================

void UVBestiaryWidget::SetTierFilter(EVEnemyTier NewTier)
{
    // Update the filter and refresh the displayed grid.
    CurrentFilter.TierFilter = NewTier;
    RefreshGrid();
}

void UVBestiaryWidget::SetKingdomFilter(FName NewKingdom)
{
    CurrentFilter.KingdomFilter = NewKingdom;
    RefreshGrid();
}

void UVBestiaryWidget::SetElementFilter(EVElementType NewElement)
{
    CurrentFilter.ElementFilter = NewElement;
    RefreshGrid();
}

void UVBestiaryWidget::SetUnlockedOnlyFilter(bool bUnlockedOnly)
{
    CurrentFilter.bUnlockedOnly = bUnlockedOnly;
    RefreshGrid();
}

void UVBestiaryWidget::ClearAllFilters()
{
    // Reset to the default "no filter" state.
    CurrentFilter.TierFilter    = EVEnemyTier::EX;         // EX = "All Tiers" sentinel
    CurrentFilter.KingdomFilter = NAME_None;                // No kingdom filter
    CurrentFilter.ElementFilter = EVElementType::None;      // No element filter
    CurrentFilter.bUnlockedOnly = false;                    // Show silhouettes too
    RefreshGrid();
}

FVBestiaryFilterState UVBestiaryWidget::GetCurrentFilterState() const
{
    return CurrentFilter;
}


// =============================================================================
// DETAIL VIEW
// =============================================================================

void UVBestiaryWidget::ShowEntryDetail(FName EnemyID)
{
    if (!BestiaryManager)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBestiaryWidget::ShowEntryDetail  -  BestiaryManager is null. Cannot show detail."));
        return;
    }

    if (EnemyID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBestiaryWidget::ShowEntryDetail  -  Called with NAME_None. Ignoring."));
        return;
    }

    // Look up the entry.
    UVBestiaryData* Entry = BestiaryManager->GetEntryByID(EnemyID);
    if (!Entry)
    {
        // GetEntryByID already logged a warning.
        return;
    }

    // Update detail mode state.
    bDetailModeActive    = true;
    CurrentDetailEnemyID = EnemyID;

    // Determine what to display.
    bool bIsUnlocked      = BestiaryManager->IsEntryUnlocked(EnemyID);
    int32 DefeatCount     = BestiaryManager->GetDefeatCount(EnemyID);
    bool bShowTrueEnding  = ShouldShowTrueEndingLore(Entry);

    // Fire the Blueprint event. Blueprint populates the detail panel.
    OnEntrySelected(Entry, bIsUnlocked, DefeatCount, bShowTrueEnding);
}

void UVBestiaryWidget::ReturnToGrid()
{
    // Clear detail mode state.
    bDetailModeActive    = false;
    CurrentDetailEnemyID = NAME_None;

    // Tell Blueprint to animate back to the grid.
    OnGridModeResumed();

    // Refresh the grid in case something changed while the detail was open
    // (e.g., an entry unlocked in the background).
    RefreshGrid();
}

bool UVBestiaryWidget::IsInDetailMode() const
{
    return bDetailModeActive;
}


// =============================================================================
// PROGRESS QUERIES
// =============================================================================

FText UVBestiaryWidget::GetDiscoveryProgressText() const
{
    if (!BestiaryManager)
    {
        // Return an empty string rather than crashing.
        return FText::GetEmpty();
    }

    int32 Unlocked = BestiaryManager->GetUnlockedEntryCount();
    int32 Total    = BestiaryManager->GetTotalEntryCount();

    // Format as "12 / 45"  -  Blueprint wraps this in its own label text.
    return FText::Format(
        FText::FromString(TEXT("{0} / {1}")),
        FText::AsNumber(Unlocked),
        FText::AsNumber(Total));
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVBestiaryWidget::RefreshGrid()
{
    if (!BestiaryManager)
    {
        return;
    }

    // Fetch filtered entries using the current filter state.
    TArray<UVBestiaryData*> FilteredEntries = BestiaryManager->GetFilteredEntries(
        CurrentFilter.TierFilter,
        CurrentFilter.KingdomFilter,
        CurrentFilter.ElementFilter,
        CurrentFilter.bUnlockedOnly);

    // Notify Blueprint so it can rebuild the grid cards.
    OnFilterChanged(FilteredEntries, CurrentFilter);
}

bool UVBestiaryWidget::ShouldShowTrueEndingLore(const UVBestiaryData* Entry) const
{
    if (!Entry)
    {
        return false;
    }

    // The lore extension must actually have content.
    if (Entry->TrueEndingLoreExtension.IsEmpty())
    {
        return false;
    }

    // A flag must be set to gate it.
    if (Entry->TrueEndingFlagName.IsNone())
    {
        return false;
    }

    // Check the quest flag value.
    if (!QuestManager)
    {
        return false;
    }

    int32 FlagValue = QuestManager->GetFlag(Entry->TrueEndingFlagName);
    return FlagValue >= Entry->TrueEndingFlagMinValue;
}

void UVBestiaryWidget::HandleEntryUnlocked(FName UnlockedEnemyID)
{
    // A new entry was unlocked while this widget is open.
    // Tell Blueprint to flash or highlight the newly visible card in the grid.
    OnNewEntryUnlockedWhileOpen(UnlockedEnemyID);

    // Also refresh the grid so the silhouette card becomes a full card.
    RefreshGrid();
}
