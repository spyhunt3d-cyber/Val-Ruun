#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Companions/VTacticalAdvisorSystem.h"   // FVZoneTooltipData
#include "VZoneTooltipWidget.generated.h"

/**
 * UVZoneTooltipWidget
 *
 * Compact hover popup shown when the player holds the cursor over a zone
 * on the world map for ZoneTooltipHoverDelaySeconds (0.4s).
 *
 * C++ is responsible ONLY for data routing — it receives a FVZoneTooltipData
 * struct from VTacticalAdvisorSystem and fires BlueprintImplementableEvents
 * so Blueprint can position the widget near the cursor and animate it.
 *
 * Widget is created once by VHUD/VWorldMapWidget and reused — ShowTooltip()
 * replaces the previous data, HideTooltip() clears it. Do NOT remove and
 * re-add to viewport on every hover.
 *
 * ZOrder: ZoneTooltipWidgetZOrder (80) — above map, below biome panel.
 *
 * Blueprint setup:
 *   Implement OnTooltipShown(Data) to populate all visible text/icon elements
 *   and play a fade-in animation. Implement OnTooltipHidden() to play fade-out
 *   and optionally hide the widget root. Position near the cursor each frame
 *   in Blueprint's Tick using GetMousePosition().
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS(Abstract)
class VGAME_API UVZoneTooltipWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the tooltip with new zone data and show it.
     * If the tooltip is already visible for a different zone, replaces
     * the data immediately (no hide/show cycle needed).
     *
     * Fires OnTooltipShown(Data) so Blueprint can update all visible elements.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Tooltip")
    void ShowTooltip(const FVZoneTooltipData& Data);

    /**
     * Clear the tooltip and signal Blueprint to hide it.
     * Fires OnTooltipHidden() — Blueprint plays the fade-out animation
     * and may optionally call SetVisibility(Hidden) after it completes.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Tooltip")
    void HideTooltip();

    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true while the tooltip is showing (between ShowTooltip
     * and HideTooltip calls). Blueprint uses this to guard cursor position
     * tracking — no need to move an invisible widget every frame.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Tooltip")
    bool IsTooltipVisible() const { return bIsTooltipVisible; }

    /**
     * Returns the data that was last passed to ShowTooltip().
     * Blueprint can re-read this to refresh display without being told to.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Tooltip")
    const FVZoneTooltipData& GetCurrentData() const { return CurrentData; }

protected:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after CurrentData is set. Blueprint populates all visual
     * elements (zone name, threat dot color, element icons, party match
     * indicator) and plays a fade-in animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone Tooltip")
    void OnTooltipShown(const FVZoneTooltipData& Data);

    /**
     * Called when HideTooltip() is called. Blueprint plays a fade-out
     * animation. After the animation completes, Blueprint may call
     * SetVisibility(ESlateVisibility::Hidden) if desired.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone Tooltip")
    void OnTooltipHidden();

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Most recent data passed to ShowTooltip(). */
    UPROPERTY(BlueprintReadOnly, Category = "Zone Tooltip", meta = (AllowPrivateAccess = "true"))
    FVZoneTooltipData CurrentData;

    /** True from ShowTooltip() to HideTooltip(). */
    UPROPERTY(BlueprintReadOnly, Category = "Zone Tooltip", meta = (AllowPrivateAccess = "true"))
    bool bIsTooltipVisible = false;
};
