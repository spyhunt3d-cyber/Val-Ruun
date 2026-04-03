#include "VMemoryStoneWidget.h"
#include "VMemoryStoneManager.h"
#include "VGameConstants.h"

// UE5 helper to reach the game instance from a widget.
#include "Kismet/GameplayStatics.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVMemoryStoneWidget::NativeConstruct()
{
    // Always call Super first  -  UUserWidget::NativeConstruct() sets up the widget's
    // internal UMG state before we attach our delegates.
    Super::NativeConstruct();

    // Cache VMemoryStoneManager for this widget's lifetime.
    // GetGameInstance() is available from any UUserWidget via GetOwningPlayer()->GetGameInstance().
    UGameInstance* GI = GetGameInstance();
    CachedStoneMgr = GI ? GI->GetSubsystem<UVMemoryStoneManager>() : nullptr;

    if (!CachedStoneMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneWidget::NativeConstruct  -  VMemoryStoneManager not found. "
                 "Gallery will not function. "
                 "Fix: confirm BP_VMemoryStoneManager is configured as a Game Instance subsystem."));
        return;
    }

    // Bind to OnStoneCollected so the gallery grid refreshes automatically
    // if the player collects a stone while the gallery is open.
    // This is rare (stones are world-placed, not given mid-menu) but handled correctly.
    CachedStoneMgr->OnStoneCollected.AddDynamic(this, &UVMemoryStoneWidget::HandleStoneCollected);
}

void UVMemoryStoneWidget::NativeDestruct()
{
    // Unbind delegate before the widget is destroyed.
    // RemoveDynamic is a no-op if the binding was never added (manager was null in NativeConstruct).
    if (CachedStoneMgr)
    {
        CachedStoneMgr->OnStoneCollected.RemoveDynamic(this, &UVMemoryStoneWidget::HandleStoneCollected);
    }

    Super::NativeDestruct();
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVMemoryStoneWidget::OpenGallery()
{
    if (!CachedStoneMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneWidget::OpenGallery  -  CachedStoneMgr is null. Cannot open gallery."));
        return;
    }

    bGalleryOpen = true;
    SelectedStoneID = NAME_None;  // Clear any stale selection from a prior open.

    // Get all stones sorted by SequenceNumber (1→31).
    // Blueprint uses this array to build the full grid of 31 entries.
    TArray<UVMemoryStoneData*> AllStones = CachedStoneMgr->GetAllStonesOrdered();

    // Fire to Blueprint  -  it renders the grid.
    OnGalleryOpened(AllStones);
}

void UVMemoryStoneWidget::CloseGallery()
{
    bGalleryOpen = false;
    SelectedStoneID = NAME_None;

    // Fire to Blueprint  -  it plays the close animation and calls RemoveFromParent().
    OnGalleryClosed();
}

void UVMemoryStoneWidget::HandleStoneClicked(FName StoneID)
{
    if (!CachedStoneMgr)
    {
        return;
    }

    if (CachedStoneMgr->IsStoneCollected(StoneID))
    {
        // Stone is collected  -  update selection and show the detail panel.
        SelectedStoneID = StoneID;

        UVMemoryStoneData* StoneData = CachedStoneMgr->GetStoneData(StoneID);
        if (StoneData)
        {
            const bool bHasBeenPlayed = CachedStoneMgr->IsstonePlayed(StoneID);
            OnStoneEntrySelected(StoneData, true, bHasBeenPlayed);
        }
    }
    else
    {
        // Stone not yet found  -  show the locked hint. No selection change.
        OnLockedStoneClicked(StoneID);
    }
}

void UVMemoryStoneWidget::PlaySelectedStone()
{
    // Guard: nothing selected.
    if (SelectedStoneID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneWidget::PlaySelectedStone  -  no stone selected. "
                 "The Play button should only be visible when a collected stone is selected."));
        return;
    }

    // Guard: manager missing.
    if (!CachedStoneMgr)
    {
        return;
    }

    // Guard: stone not actually collected (shouldn't happen if the widget is used correctly,
    // but defends against Blueprint calling this at the wrong time).
    if (!CachedStoneMgr->IsStoneCollected(SelectedStoneID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneWidget::PlaySelectedStone  -  selected stone '%s' is not collected. "
                 "Fix: only show the Play button for collected stones."),
            *SelectedStoneID.ToString());
        return;
    }

    // Route playback through the manager  -  it handles VCinematicManager, flags, and motif.
    CachedStoneMgr->PlayStone(SelectedStoneID);
}

void UVMemoryStoneWidget::RefreshSelectedEntry()
{
    // Re-fires OnStoneEntrySelected with updated played state for the selected stone.
    // Call this from Blueprint's OnCinematicEnded binding so the detail panel
    // removes the unplayed indicator icon after the stone has been played.
    if (SelectedStoneID.IsNone() || !CachedStoneMgr)
    {
        return;
    }

    UVMemoryStoneData* StoneData = CachedStoneMgr->GetStoneData(SelectedStoneID);
    if (StoneData && CachedStoneMgr->IsStoneCollected(SelectedStoneID))
    {
        const bool bHasBeenPlayed = CachedStoneMgr->IsstonePlayed(SelectedStoneID);
        OnStoneEntrySelected(StoneData, true, bHasBeenPlayed);
    }
}


// =============================================================================
// QUERIES
// =============================================================================

FText UVMemoryStoneWidget::GetProgressText() const
{
    if (!CachedStoneMgr)
    {
        // Return a zeroed string if the manager isn't ready.
        return FText::Format(
            NSLOCTEXT("MemoryStone", "ProgressZero", "{0} of {1} Collected"),
            FText::AsNumber(0),
            FText::AsNumber(ValdruunConstants::MemoryStoneTotal));
    }

    // Format: "X of 31 Collected"
    return FText::Format(
        NSLOCTEXT("MemoryStone", "ProgressFmt", "{0} of {1} Collected"),
        FText::AsNumber(CachedStoneMgr->GetCollectedCount()),
        FText::AsNumber(ValdruunConstants::MemoryStoneTotal));
}

FName UVMemoryStoneWidget::GetSelectedStoneID() const
{
    return SelectedStoneID;
}

bool UVMemoryStoneWidget::IsGalleryOpen() const
{
    return bGalleryOpen;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVMemoryStoneWidget::HandleStoneCollected(FName CollectedStoneID)
{
    // A stone was collected while the gallery is open (rare but handled).
    // Fire two Blueprint events:
    //   1. OnNewStoneCollectedWhileOpen  -  refreshes the specific grid slot.
    //   2. OnProgressUpdated  -  refreshes the header count.
    OnNewStoneCollectedWhileOpen(CollectedStoneID);

    if (CachedStoneMgr)
    {
        OnProgressUpdated(CachedStoneMgr->GetCollectedCount(), ValdruunConstants::MemoryStoneTotal);
    }
}
