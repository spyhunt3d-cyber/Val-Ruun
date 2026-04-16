#include "UI/VQuestJournalEntryWidget.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestJournalEntryWidget::NativeConstruct()
{
    Super::NativeConstruct();
    // No subsystem bindings needed — this widget is purely data-driven.
    // InitEntry() is called externally by VQuestJournalWidget after creation.
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestJournalEntryWidget::InitEntry(const FVQuestJournalEntry& InEntry, bool bTracked)
{
    // Snapshot the entry so GetQuestID() works without the caller retaining the data.
    CachedEntry = InEntry;

    // Fire the Blueprint event so the subclass can populate all text blocks,
    // tier icon, and timer widget (if bHasTimeLimit is true).
    OnEntryInitialized(InEntry, bTracked);
}

void UVQuestJournalEntryWidget::SetTrackedState(bool bTracked)
{
    // Notify Blueprint to show or hide the tracker pin icon on this row.
    OnTrackedStateChanged(bTracked);
}
