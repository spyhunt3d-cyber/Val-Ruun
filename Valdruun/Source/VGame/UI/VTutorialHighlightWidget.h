#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTutorialHighlightWidget.generated.h"


/**
 * UVTutorialHighlightWidget
 *
 * A full-screen overlay that draws an animated highlight ring and hint label
 * over a specific UI element or world-screen position.
 *
 * Used by Tier 1 and Tier 2 tutorials to direct the player's attention to
 * the relevant button, panel, or actor before or after the toast text.
 *
 * USAGE
 * ──────
 * 1. Add the widget to the viewport (ZOrder: TutorialHighlightWidgetZOrder = 195).
 * 2. Call ShowHighlight(ScreenPosition, HintText) with the screen-space coordinates
 *    of the element to highlight (Blueprint converts widget position to screen space
 *    via GetAbsolutePositionInViewport() or similar).
 * 3. C++ fires OnHighlightShown(ScreenPosition, HintText) → Blueprint draws the ring.
 * 4. When the player acknowledges (button press or auto-dismiss timer), Blueprint
 *    calls NotifyHighlightAcknowledged() → C++ fires OnHighlightCleared → Blueprint
 *    animates the ring out.
 *
 * IMPORTANT — This widget is optional for each tutorial entry. Not every Tier 1/2
 * tutorial needs a highlight. Blueprint decides whether to call ShowHighlight()
 * based on whether the tutorial is about a specific visible UI element.
 *
 * GDD reference: § 16 — Firstaria Opening & Tutorial
 * Phase 62 — Tutorial System
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVTutorialHighlightWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show the highlight ring at the given screen-space position with a label.
     *
     * @param ScreenPosition  The screen-space centre of the element to highlight.
     *                        Blueprint computes this from GetAbsolutePositionInViewport().
     * @param HintText        Short label shown near the ring (e.g. "Press this button").
     *                        May be empty for a silent visual highlight.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Highlight")
    void ShowHighlight(FVector2D ScreenPosition, FText HintText);

    /**
     * Clear the highlight ring immediately (no animation).
     * Use this to cancel a highlight if the player navigates away before acknowledging.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Highlight")
    void ClearHighlight();

    /**
     * Called by Blueprint when the player presses confirm / interacts with the
     * highlighted element. Fires OnHighlightAcknowledged and then clears the highlight.
     * This is distinct from ClearHighlight() so Blueprint can differentiate between
     * a graceful acknowledgement and a forced cancel.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Highlight")
    void NotifyHighlightAcknowledged();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** True while the highlight ring is visible. */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Highlight")
    bool IsHighlightShowing() const { return bIsHighlightShowing; }

    /** Returns the current screen-space position of the highlight ring. */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Highlight")
    FVector2D GetHighlightPosition() const { return HighlightPosition; }

    /** Returns the hint label text currently shown near the ring. */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Highlight")
    FText GetHintText() const { return CurrentHintText; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when ShowHighlight() is called.
     * Blueprint positions the ring widget and animates it in.
     *
     * @param ScreenPosition  Where to centre the ring.
     * @param HintText        Label to display near the ring.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Highlight")
    void OnHighlightShown(FVector2D ScreenPosition, const FText& HintText);

    /**
     * Fired when the highlight is cleared (either by ClearHighlight or
     * by NotifyHighlightAcknowledged). Blueprint animates the ring out.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Highlight")
    void OnHighlightCleared();

    /**
     * Fired specifically when NotifyHighlightAcknowledged() is called.
     * Blueprint may play a success animation (e.g. pulse + fade) before clearing.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Highlight")
    void OnHighlightAcknowledged();


private:

    /** Current screen-space position of the highlight ring. */
    FVector2D HighlightPosition = FVector2D::ZeroVector;

    /** Current hint label text. */
    FText CurrentHintText;

    /** True while the ring is visible on screen. */
    bool bIsHighlightShowing = false;
};
