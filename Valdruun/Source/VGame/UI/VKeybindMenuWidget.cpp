#include "UI/VKeybindMenuWidget.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVKeybindMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Deep-copy DefaultBindings into the live working set.
    // Any pending rebind state is cleared because we're freshly constructed.
    CurrentBindings      = DefaultBindings;
    PendingActionName    = NAME_None;
    bWaitingForKey       = false;
    bPendingIsPrimary    = false;
    ConflictingActionName = NAME_None;
}

// ─────────────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVKeybindRow> UVKeybindMenuWidget::GetBindingsForCategory(EVKeybindCategory Category) const
{
    TArray<FVKeybindRow> Filtered;
    Filtered.Reserve(CurrentBindings.Num());

    for (const FVKeybindRow& Row : CurrentBindings)
    {
        if (Row.Category == Category)
        {
            Filtered.Add(Row);
        }
    }

    return Filtered;
}

// ─────────────────────────────────────────────────────────────────────────────
// Rebind Flow
// ─────────────────────────────────────────────────────────────────────────────

void UVKeybindMenuWidget::NotifyRebindRequested(FName ActionName, bool bIsPrimary)
{
    // If another rebind was already in progress, cancel it silently first.
    if (bWaitingForKey)
    {
        CancelPendingRebind();
    }

    PendingActionName = ActionName;
    bPendingIsPrimary = bIsPrimary;
    bWaitingForKey    = true;

    OnWaitingForKey(ActionName, bIsPrimary);
}

void UVKeybindMenuWidget::NotifyNewKeyPressed(FKey NewKey)
{
    if (!bWaitingForKey)
    {
        // Not in rebind mode — ignore stray key events.
        return;
    }

    // Search all current bindings for a conflict with NewKey.
    // We exclude the row being rebound itself from the conflict check.
    FVKeybindRow ConflictRow;
    bool bConflictFound        = false;
    bool bConflictOnPrimary    = false;

    for (const FVKeybindRow& Row : CurrentBindings)
    {
        if (Row.ActionName == PendingActionName)
        {
            // This is the row we're actively rebinding — skip it.
            continue;
        }

        if (Row.PrimaryKey == NewKey)
        {
            ConflictRow         = Row;
            bConflictFound      = true;
            bConflictOnPrimary  = true;
            break;
        }

        if (Row.SecondaryKey == NewKey)
        {
            ConflictRow         = Row;
            bConflictFound      = true;
            bConflictOnPrimary  = false;
            break;
        }
    }

    if (bConflictFound)
    {
        // Cache the conflict details so NotifyConflictResolved() can apply them.
        PendingConflictKey       = NewKey;
        ConflictingActionName    = ConflictRow.ActionName;
        bConflictingIsPrimary    = bConflictOnPrimary;

        OnConflictDetected(ConflictRow, NewKey);
    }
    else
    {
        // No conflict — apply the binding directly.
        for (FVKeybindRow& Row : CurrentBindings)
        {
            if (Row.ActionName == PendingActionName)
            {
                if (bPendingIsPrimary)
                {
                    Row.PrimaryKey        = NewKey;
                    Row.bIsPrimaryDefault = false;
                }
                else
                {
                    Row.SecondaryKey       = NewKey;
                    Row.bIsSecondaryDefault = false;
                }

                // Reset the waiting state before broadcasting.
                bWaitingForKey    = false;
                PendingActionName = NAME_None;

                OnBindingApplied(Row);
                break;
            }
        }
    }
}

void UVKeybindMenuWidget::NotifyConflictResolved(bool bReplace)
{
    if (!bReplace)
    {
        // Player chose not to replace — cancel the pending rebind.
        CancelPendingRebind();
        return;
    }

    // Clear the conflicting row's binding first.
    for (FVKeybindRow& Row : CurrentBindings)
    {
        if (Row.ActionName == ConflictingActionName)
        {
            if (bConflictingIsPrimary)
            {
                Row.PrimaryKey        = EKeys::Invalid;
                Row.bIsPrimaryDefault = false;
            }
            else
            {
                Row.SecondaryKey       = EKeys::Invalid;
                Row.bIsSecondaryDefault = false;
            }

            // Broadcast the cleared row so Blueprint refreshes it.
            OnBindingApplied(Row);
            break;
        }
    }

    // Now apply the new key to the pending row.
    for (FVKeybindRow& Row : CurrentBindings)
    {
        if (Row.ActionName == PendingActionName)
        {
            if (bPendingIsPrimary)
            {
                Row.PrimaryKey        = PendingConflictKey;
                Row.bIsPrimaryDefault = false;
            }
            else
            {
                Row.SecondaryKey       = PendingConflictKey;
                Row.bIsSecondaryDefault = false;
            }

            // Clear all pending state.
            bWaitingForKey        = false;
            PendingActionName     = NAME_None;
            ConflictingActionName = NAME_None;
            PendingConflictKey    = EKeys::Invalid;

            OnBindingApplied(Row);
            break;
        }
    }
}

void UVKeybindMenuWidget::NotifyResetAllToDefault()
{
    // Cancel any pending rebind before resetting so we don't leave stale state.
    if (bWaitingForKey)
    {
        CancelPendingRebind();
    }

    // Restore CurrentBindings to the original defaults.
    CurrentBindings = DefaultBindings;

    OnAllBindingsReset(DefaultBindings);
}

void UVKeybindMenuWidget::CancelPendingRebind()
{
    bWaitingForKey        = false;
    PendingActionName     = NAME_None;
    ConflictingActionName = NAME_None;
    PendingConflictKey    = EKeys::Invalid;

    OnRebindCancelled();
}
