#include "VTutorialHighlightWidget.h"


// =============================================================================
// DISPLAY
// =============================================================================

void UVTutorialHighlightWidget::ShowHighlight(FVector2D ScreenPosition, FText HintText)
{
    HighlightPosition    = ScreenPosition;
    CurrentHintText      = HintText;
    bIsHighlightShowing  = true;

    // Notify Blueprint to position and animate the ring.
    OnHighlightShown(ScreenPosition, HintText);
}

void UVTutorialHighlightWidget::ClearHighlight()
{
    if (!bIsHighlightShowing)
    {
        return;
    }

    bIsHighlightShowing = false;
    HighlightPosition   = FVector2D::ZeroVector;
    CurrentHintText     = FText::GetEmpty();

    // Notify Blueprint to animate the ring out.
    OnHighlightCleared();
}

void UVTutorialHighlightWidget::NotifyHighlightAcknowledged()
{
    if (!bIsHighlightShowing)
    {
        return;
    }

    // Let Blueprint play its acknowledgement animation first, then clear.
    // C++ fires both events immediately — Blueprint decides the visual sequence.
    OnHighlightAcknowledged();

    // Clear state so IsHighlightShowing() returns false immediately.
    // The visual animation may still be playing in Blueprint.
    bIsHighlightShowing = false;
    HighlightPosition   = FVector2D::ZeroVector;
    CurrentHintText     = FText::GetEmpty();

    // Also fire OnHighlightCleared so any listener that only watches for
    // "highlight gone" gets notified regardless of how it was closed.
    OnHighlightCleared();
}
