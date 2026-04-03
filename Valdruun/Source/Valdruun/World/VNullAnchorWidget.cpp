#include "VNullAnchorWidget.h"

#include "VNullAnchorManager.h"
#include "VNullAnchorData.h"

#include "Engine/GameInstance.h"


// ---------------------------------------------------------------------------
// LIFECYCLE
// ---------------------------------------------------------------------------

void UVNullAnchorWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the anchor manager.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedAnchorManager = GI->GetSubsystem<UVNullAnchorManager>();
    }

    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorWidget: VNullAnchorManager not found  -  "
            "anchor list will be empty."));
        return;
    }

    // Bind to state changes so the widget auto-refreshes when anchors are discovered
    // while the widget is open (e.g. player opens codex and a companion finds an anchor).
    CachedAnchorManager->OnAnchorStateChanged.AddDynamic(
        this, &UVNullAnchorWidget::HandleAnchorStateChanged);

    // Populate the initial list.
    RefreshWidget();
}

void UVNullAnchorWidget::NativeDestruct()
{
    // Unbind before destruction to prevent callbacks on a dead widget.
    if (CachedAnchorManager.IsValid())
    {
        CachedAnchorManager->OnAnchorStateChanged.RemoveDynamic(
            this, &UVNullAnchorWidget::HandleAnchorStateChanged);
    }

    Super::NativeDestruct();
}


// ---------------------------------------------------------------------------
// PUBLIC API
// ---------------------------------------------------------------------------

void UVNullAnchorWidget::RefreshWidget()
{
    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorWidget::RefreshWidget: "
            "Manager not available  -  skipping."));
        return;
    }

    // Get all registered anchor DataAssets in order.
    TArray<UVNullAnchorData*> AllAnchors;
    CachedAnchorManager->GetAllAnchorData(AllAnchors);

    // Build the display entry list.
    CachedEntries.Empty(AllAnchors.Num());
    for (UVNullAnchorData* Data : AllAnchors)
    {
        if (!Data) continue;

        EVAnchorState State = CachedAnchorManager->GetAnchorState(Data->AnchorID);
        CachedEntries.Add(BuildEntry(Data, State));
    }

    // Fire the Blueprint event to rebuild all cards.
    OnAnchorListReady(CachedEntries);

    // Update the progress counters.
    OnProgressCountersUpdated(
        CachedAnchorManager->GetDiscoveredAnchorCount(),
        CachedAnchorManager->GetDestroyedAnchorCount());
}

void UVNullAnchorWidget::SelectAnchor(FName AnchorID)
{
    // Find the cached entry for this anchor.
    const FVAnchorDisplayEntry* Found = nullptr;
    for (const FVAnchorDisplayEntry& Entry : CachedEntries)
    {
        if (Entry.AnchorID == AnchorID)
        {
            Found = &Entry;
            break;
        }
    }

    if (!Found)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorWidget::SelectAnchor: "
            "AnchorID '%s' not found in cached entries."), *AnchorID.ToString());
        return;
    }

    SelectedAnchorID = AnchorID;

    // Fire the detail panel event.
    OnAnchorSelected(*Found);
}

FVAnchorDisplayEntry UVNullAnchorWidget::GetEntryForAnchor(FName AnchorID) const
{
    for (const FVAnchorDisplayEntry& Entry : CachedEntries)
    {
        if (Entry.AnchorID == AnchorID)
        {
            return Entry;
        }
    }

    // Return a default-constructed empty entry if not found.
    return FVAnchorDisplayEntry();
}

FText UVNullAnchorWidget::GetDiscoveredCountText() const
{
    if (!CachedAnchorManager.IsValid())
    {
        return FText::FromString(TEXT("0 / 9 Discovered"));
    }

    int32 Count = CachedAnchorManager->GetDiscoveredAnchorCount();
    int32 Total = CachedAnchorManager->GetRegisteredAnchorCount();

    return FText::Format(
        NSLOCTEXT("VNullAnchorWidget", "DiscoveredCount", "{0} / {1} Discovered"),
        FText::AsNumber(Count),
        FText::AsNumber(Total));
}

FText UVNullAnchorWidget::GetDestroyedCountText() const
{
    if (!CachedAnchorManager.IsValid())
    {
        return FText::FromString(TEXT("0 / 9 Destroyed"));
    }

    int32 Count = CachedAnchorManager->GetDestroyedAnchorCount();
    int32 Total = CachedAnchorManager->GetRegisteredAnchorCount();

    return FText::Format(
        NSLOCTEXT("VNullAnchorWidget", "DestroyedCount", "{0} / {1} Destroyed"),
        FText::AsNumber(Count),
        FText::AsNumber(Total));
}

bool UVNullAnchorWidget::AreAllAnchorsDestroyed() const
{
    if (!CachedAnchorManager.IsValid())
    {
        return false;
    }
    return CachedAnchorManager->AreAllAnchorsDestroyed();
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

FVAnchorDisplayEntry UVNullAnchorWidget::BuildEntry(UVNullAnchorData* Data,
    EVAnchorState State) const
{
    FVAnchorDisplayEntry Entry;
    Entry.AnchorID    = Data->AnchorID;
    Entry.State       = State;
    Entry.Kingdom     = Data->Kingdom;
    Entry.ThemeColor  = Data->AnchorThemeColor;
    Entry.ElementIcon = Data->ElementIcon;

    // Apply the "???" visibility rule:
    //   Unknown / Located → identity and location are hidden from the player.
    //   Discovered+       → full data revealed.
    const bool bIsIdentityRevealed = (State >= EVAnchorState::Discovered);

    Entry.DisplayName = bIsIdentityRevealed
        ? Data->AnchorName
        : FText::FromString(TEXT("???"));

    Entry.SubtitleText = bIsIdentityRevealed
        ? Data->AnchorSubtitle
        : FText::GetEmpty();

    Entry.Illustration = bIsIdentityRevealed
        ? Data->AnchorIllustration
        : nullptr;

    // Map visibility: Located+ reveals the pin position so the player knows
    // where to travel. Unknown anchors keep their location secret.
    Entry.bIsVisibleOnMap = (State != EVAnchorState::Unknown);
    Entry.MapPosition     = Entry.bIsVisibleOnMap
        ? Data->MapPosition
        : FVector2D::ZeroVector;

    return Entry;
}

void UVNullAnchorWidget::HandleAnchorStateChanged(FName AnchorID, EVAnchorState NewState)
{
    // Rebuild just the entry for this anchor and notify Blueprint.
    if (!CachedAnchorManager.IsValid()) return;

    UVNullAnchorData* Data = CachedAnchorManager->GetAnchorData(AnchorID);
    if (!Data) return;

    FVAnchorDisplayEntry UpdatedEntry = BuildEntry(Data, NewState);

    // Update the cached entry so GetEntryForAnchor() stays current.
    for (FVAnchorDisplayEntry& Entry : CachedEntries)
    {
        if (Entry.AnchorID == AnchorID)
        {
            Entry = UpdatedEntry;
            break;
        }
    }

    // Tell Blueprint to refresh just this card  -  more efficient than full rebuild.
    OnAnchorStateUpdated(UpdatedEntry);

    // Update progress counters since discovered/destroyed counts may have changed.
    OnProgressCountersUpdated(
        CachedAnchorManager->GetDiscoveredAnchorCount(),
        CachedAnchorManager->GetDestroyedAnchorCount());

    // If this anchor is currently selected in the detail panel, refresh the panel too.
    if (SelectedAnchorID == AnchorID)
    {
        OnAnchorSelected(UpdatedEntry);
    }
}
