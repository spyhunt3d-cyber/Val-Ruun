#include "UI/VLoreItemReaderWidget.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVLoreItemReaderWidget::NativeDestruct()
{
    // Always cancel the auto-advance timer when the widget is destroyed.
    // Without this, the timer manager may invoke HandleAutoAdvanceTimer()
    // on a garbage-collected UObject, causing a crash.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
    }

    Super::NativeDestruct();
}

// ─────────────────────────────────────────────────────────────────────────────
// Open / Close
// ─────────────────────────────────────────────────────────────────────────────

void UVLoreItemReaderWidget::OpenReader(UVItemData* ItemData)
{
    // Validate the item — only readable lore items may be opened.
    if (!ItemData)
    {
        UE_LOG(LogTemp, Warning, TEXT("VLoreItemReaderWidget::OpenReader — null ItemData."));
        return;
    }

    if (ItemData->ItemType != EVItemType::Lore || !ItemData->bIsReadable)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLoreItemReaderWidget::OpenReader — item '%s' is not a readable lore item."),
            *ItemData->ItemID.ToString());
        return;
    }

    // Cache the item and initialise page state.
    CachedItemData = ItemData;

    // TotalPages is authoritative from the DataAsset's PageCount.
    // Clamp to at least 1 so a misconfigured asset never shows 0 pages.
    TotalPages  = FMath::Max(1, ItemData->PageCount);
    CurrentPage = 1;

    // Reset auto-advance state from any previous open session.
    bAutoAdvanceEnabled  = false;
    AutoAdvanceDelay     = 0.0f;
    AutoAdvanceElapsed   = 0.0f;
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
    }

    UE_LOG(LogTemp, Log, TEXT("VLoreItemReaderWidget: Opened '%s' (%d pages)."),
        *ItemData->ItemID.ToString(), TotalPages);

    // Fire the BIE — Blueprint animates the parchment in.
    OnReaderOpened(ItemData->ReadableTitle, ItemData->ReadableAuthor, TotalPages > 1);
}

void UVLoreItemReaderWidget::CloseReader()
{
    // Cancel any pending auto-advance so it doesn't fire after close.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
    }

    // Clear all cached state.
    CachedItemData       = nullptr;
    CurrentPage          = 0;
    TotalPages           = 0;
    bAutoAdvanceEnabled  = false;
    AutoAdvanceDelay     = 0.0f;
    AutoAdvanceElapsed   = 0.0f;

    // Fire the BIE — Blueprint plays the close animation and calls RemoveFromParent().
    OnReaderClosed();
}

// ─────────────────────────────────────────────────────────────────────────────
// Page Navigation
// ─────────────────────────────────────────────────────────────────────────────

void UVLoreItemReaderWidget::GoToNextPage()
{
    if (!CachedItemData)
    {
        return;
    }

    if (CurrentPage >= TotalPages)
    {
        // Already on the last page — no-op.
        return;
    }

    ApplyPageChange(CurrentPage + 1);
}

void UVLoreItemReaderWidget::GoToPreviousPage()
{
    if (!CachedItemData)
    {
        return;
    }

    if (CurrentPage <= 1)
    {
        // Already on the first page — no-op.
        return;
    }

    ApplyPageChange(CurrentPage - 1);
}

void UVLoreItemReaderWidget::GoToPage(int32 TargetPage)
{
    if (!CachedItemData)
    {
        return;
    }

    // Clamp silently so Blueprint can pass unchecked values without crashing.
    int32 ClampedPage = FMath::Clamp(TargetPage, 1, TotalPages);
    ApplyPageChange(ClampedPage);
}

// ─────────────────────────────────────────────────────────────────────────────
// Page Content Queries
// ─────────────────────────────────────────────────────────────────────────────

FText UVLoreItemReaderWidget::GetCurrentPageText() const
{
    if (!CachedItemData || CurrentPage < 1)
    {
        return FText::GetEmpty();
    }

    if (CurrentPage == 1)
    {
        // Page 1 is always ReadableContent on the DataAsset.
        return CachedItemData->ReadableContent;
    }

    // Pages 2–N map to AdditionalPages index 0..N-2.
    int32 AdditionalIndex = CurrentPage - 2;
    if (!CachedItemData->AdditionalPages.IsValidIndex(AdditionalIndex))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLoreItemReaderWidget: Page %d requested but AdditionalPages has only %d entries."),
            CurrentPage, CachedItemData->AdditionalPages.Num());
        return FText::GetEmpty();
    }

    return CachedItemData->AdditionalPages[AdditionalIndex];
}

float UVLoreItemReaderWidget::GetPageProgress() const
{
    if (TotalPages <= 1)
    {
        // Single-page document — always "done".
        return 1.0f;
    }

    // Denominator is (TotalPages - 1) so the last page returns exactly 1.0.
    return static_cast<float>(CurrentPage - 1) / static_cast<float>(TotalPages - 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// Auto-Advance
// ─────────────────────────────────────────────────────────────────────────────

bool UVLoreItemReaderWidget::CanAutoAdvance() const
{
    return CachedItemData != nullptr
        && TotalPages == 1
        && bAutoAdvanceEnabled;
}

void UVLoreItemReaderWidget::EnableAutoAdvance(float DelaySeconds)
{
    if (!CachedItemData)
    {
        UE_LOG(LogTemp, Warning, TEXT("VLoreItemReaderWidget::EnableAutoAdvance — no item loaded."));
        return;
    }

    if (TotalPages > 1)
    {
        // Safety: do not auto-dismiss multi-page documents.
        UE_LOG(LogTemp, Warning,
            TEXT("VLoreItemReaderWidget::EnableAutoAdvance — item '%s' has %d pages; auto-advance ignored."),
            *CachedItemData->ItemID.ToString(), TotalPages);
        return;
    }

    // Clamp to a sane range so a caller can't set 0 seconds or a day-long delay.
    AutoAdvanceDelay    = FMath::Clamp(DelaySeconds,
                                       ValdruunConstants::LoreReaderAutoAdvanceMinSeconds,
                                       ValdruunConstants::LoreReaderAutoAdvanceMaxSeconds);
    AutoAdvanceElapsed  = 0.0f;
    bAutoAdvanceEnabled = true;

    // Use a one-shot timer — HandleAutoAdvanceTimer will fire CloseReader().
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            AutoAdvanceTimerHandle,
            this,
            &UVLoreItemReaderWidget::HandleAutoAdvanceTimer,
            AutoAdvanceDelay,
            /*bLoop=*/ false);
    }
}

void UVLoreItemReaderWidget::CancelAutoAdvance()
{
    bAutoAdvanceEnabled = false;
    AutoAdvanceElapsed  = 0.0f;
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
    }
}

float UVLoreItemReaderWidget::GetAutoAdvanceProgress() const
{
    if (!bAutoAdvanceEnabled || AutoAdvanceDelay <= 0.0f)
    {
        return 0.0f;
    }

    // Returns [0, 1] where 1.0 means the timer is about to fire.
    // Blueprint can invert this for a "time remaining" bar.
    return FMath::Clamp(AutoAdvanceElapsed / AutoAdvanceDelay, 0.0f, 1.0f);
}

// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

void UVLoreItemReaderWidget::ApplyPageChange(int32 NewPage)
{
    if (NewPage == CurrentPage)
    {
        // No change — don't fire the BIE unnecessarily.
        return;
    }

    CurrentPage = NewPage;
    OnPageTurned(CurrentPage, TotalPages);
}

void UVLoreItemReaderWidget::HandleAutoAdvanceTimer()
{
    // The timer has elapsed — treat it as if the player dismissed the note.
    UE_LOG(LogTemp, Log, TEXT("VLoreItemReaderWidget: Auto-advance timer fired — closing reader."));
    CloseReader();
}
