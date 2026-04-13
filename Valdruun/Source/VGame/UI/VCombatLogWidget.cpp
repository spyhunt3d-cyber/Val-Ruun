#include "UI/VCombatLogWidget.h"

// ─── Log Assignment ─────────────────────────────────────────────────────────────

void UVCombatLogWidget::SetCombatLog(UVCombatTextLog* InLog)
{
    if (!InLog)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VCombatLogWidget] SetCombatLog called with null log."));
        return;
    }

    // Remove any existing binding before attaching to the new log.
    if (CachedLog && bLogBound)
    {
        CachedLog->OnCombatLogUpdated.RemoveDynamic(this, &UVCombatLogWidget::HandleCombatLogUpdated);
    }

    CachedLog = InLog;
    bLogBound = true;

    CachedLog->OnCombatLogUpdated.AddDynamic(this, &UVCombatLogWidget::HandleCombatLogUpdated);

    // Immediately show whatever is already in the log.
    RefreshDisplay(false);

    UE_LOG(LogTemp, Log, TEXT("[VCombatLogWidget] Bound to combat log (%d entries)."),
           CachedLog->GetEntryCount());
}

void UVCombatLogWidget::ClearCombatLog()
{
    if (CachedLog && bLogBound)
    {
        CachedLog->OnCombatLogUpdated.RemoveDynamic(this, &UVCombatLogWidget::HandleCombatLogUpdated);
    }

    CachedLog = nullptr;
    bLogBound = false;

    UE_LOG(LogTemp, Log, TEXT("[VCombatLogWidget] Combat log cleared."));
}

// ─── Scroll Controls ────────────────────────────────────────────────────────────

void UVCombatLogWidget::NotifyScrollUp()
{
    if (!CachedLog) { return; }

    CachedLog->ScrollUp();
    RefreshDisplay(true);
}

void UVCombatLogWidget::NotifyScrollDown()
{
    if (!CachedLog) { return; }

    CachedLog->ScrollDown();
    RefreshDisplay(true);
}

void UVCombatLogWidget::NotifyScrollToNewest()
{
    if (!CachedLog) { return; }

    CachedLog->ScrollToNewest();
    RefreshDisplay(true);
}

// ─── Queries ────────────────────────────────────────────────────────────────────

bool UVCombatLogWidget::CanScrollUp() const
{
    return CachedLog ? CachedLog->CanScrollUp() : false;
}

bool UVCombatLogWidget::CanScrollDown() const
{
    return CachedLog ? CachedLog->CanScrollDown() : false;
}

int32 UVCombatLogWidget::GetScrollOffset() const
{
    return CachedLog ? CachedLog->GetScrollOffset() : 0;
}

int32 UVCombatLogWidget::GetEntryCount() const
{
    return CachedLog ? CachedLog->GetEntryCount() : 0;
}

// ─── UUserWidget ────────────────────────────────────────────────────────────────

void UVCombatLogWidget::NativeDestruct()
{
    // Clear the binding so the log doesn't broadcast to a destroyed widget.
    if (CachedLog && bLogBound)
    {
        CachedLog->OnCombatLogUpdated.RemoveDynamic(this, &UVCombatLogWidget::HandleCombatLogUpdated);
        bLogBound = false;
    }

    Super::NativeDestruct();
}

// ─── Private Helpers ────────────────────────────────────────────────────────────

void UVCombatLogWidget::HandleCombatLogUpdated()
{
    // A new entry was pushed. Show the newest entries (scroll already reset to 0
    // by UVCombatTextLog::AddEntry, so no scroll movement needed here).
    RefreshDisplay(false);
}

void UVCombatLogWidget::RefreshDisplay(bool bScrollOnly)
{
    if (!CachedLog) { return; }

    const TArray<FVCombatLogEntry> Visible = CachedLog->GetVisibleEntries();
    const bool bUp   = CachedLog->CanScrollUp();
    const bool bDown = CachedLog->CanScrollDown();

    // Always fire OnLogRefreshed — it contains the current visible state.
    OnLogRefreshed(Visible, bUp, bDown);

    // When called from a scroll action (not a push), also fire the lighter
    // indicator-only event so Blueprint can update arrow states separately.
    if (bScrollOnly)
    {
        OnScrollIndicatorChanged(bUp, bDown);
    }
}
