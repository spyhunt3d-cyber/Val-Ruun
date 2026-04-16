#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"          // EVColorblindMode, EVElementType
#include "VGameConstants.h"  // ColorblindTestWidgetZOrder
#include "VColorblindTestWidget.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// Struct
// ─────────────────────────────────────────────────────────────────────────────

/**
 * A single element swatch entry for the colorblind preview grid.
 * One entry per EVElementType per EVColorblindMode combination.
 * Blueprint renders each entry as a colored rectangle with a label.
 */
USTRUCT(BlueprintType)
struct FVColorSwatchEntry
{
    GENERATED_BODY()

    /** The element this swatch represents. */
    UPROPERTY(BlueprintReadOnly, Category = "Colorblind Test")
    EVElementType Element = EVElementType::None;

    /** The colorblind mode whose palette is being previewed. */
    UPROPERTY(BlueprintReadOnly, Category = "Colorblind Test")
    EVColorblindMode Mode = EVColorblindMode::None;

    /** The resolved color from UVColorAccessibilitySystem::GetElementColorForMode. */
    UPROPERTY(BlueprintReadOnly, Category = "Colorblind Test")
    FLinearColor SwatchColor = FLinearColor::White;

    /** Localized element display name — e.g. "Fire". */
    UPROPERTY(BlueprintReadOnly, Category = "Colorblind Test")
    FText ElementName;
};


/**
 * UVColorblindTestWidget
 *
 * UUserWidget (Abstract) for the accessibility screen's colorblind preview panel.
 * Shows a side-by-side swatch grid of all element colors across every
 * EVColorblindMode so the player can compare palettes before committing.
 *
 * PREVIEW VS APPLY
 * ─────────────────
 * This widget calls UVColorAccessibilitySystem::GetElementColorForMode() to
 * preview palettes WITHOUT changing the player's active setting.
 * ApplyMode() is the only function that commits the choice —
 * Blueprint calls it only when the player confirms.
 *
 * LAYOUT
 * ───────
 * The swatch grid is organized: one ROW per EVColorblindMode, one COLUMN per
 * EVElementType (8 elements). Blueprint receives a flat TArray<FVColorSwatchEntry>
 * from OnSwatchGridReady and builds the grid by grouping on Mode.
 *
 * HIGHLIGHT
 * ──────────
 * SetPreviewMode() highlights one row in Blueprint without applying it,
 * allowing the player to hover over mode labels and see the differences live.
 *
 * Phase 85 — Colorblind Test Widget
 * GDD reference: § 9 — Accessibility
 */
UCLASS(Abstract)
class VGAME_API UVColorblindTestWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the full swatch grid (all modes × all elements) and fire
     * OnSwatchGridReady. Called automatically from NativeConstruct.
     */
    UFUNCTION(BlueprintCallable, Category = "Colorblind Test")
    void RefreshSwatchGrid();

    /**
     * Set the mode to preview (highlight in Blueprint) without applying it
     * to the active game setting. Blueprint reacts visually to indicate which
     * row is being considered.
     *
     * @param Mode  The mode to highlight. Does NOT call ApplyColorblindMode.
     */
    UFUNCTION(BlueprintCallable, Category = "Colorblind Test")
    void SetPreviewMode(EVColorblindMode Mode);

    /**
     * Commit the currently previewed mode as the active colorblind setting.
     * Calls UVColorAccessibilitySystem::ApplyColorblindMode() which broadcasts
     * OnColorblindModeChanged so all live widgets refresh.
     * Blueprint should call this only on player confirmation (e.g. "Apply" button).
     */
    UFUNCTION(BlueprintCallable, Category = "Colorblind Test")
    void ApplyPreviewMode();

    /** Returns the mode currently being previewed (not necessarily the active setting). */
    UFUNCTION(BlueprintPure, Category = "Colorblind Test")
    EVColorblindMode GetPreviewMode() const { return PreviewMode; }

    /** Returns the currently active colorblind mode from the accessibility system. */
    UFUNCTION(BlueprintPure, Category = "Colorblind Test")
    EVColorblindMode GetActiveMode() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after RefreshSwatchGrid() generates the full grid.
     * Blueprint groups entries by Mode to lay out one row per mode.
     *
     * @param Swatches  All color swatches — (NumModes × NumElements) entries.
     *                  Sorted: all entries for Mode 0 first, then Mode 1, etc.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Colorblind Test")
    void OnSwatchGridReady(const TArray<FVColorSwatchEntry>& Swatches);

    /**
     * Fires when SetPreviewMode() changes the highlighted row.
     * Blueprint visually highlights the selected mode row.
     *
     * @param Mode  The mode now being previewed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Colorblind Test")
    void OnPreviewModeChanged(EVColorblindMode Mode);

    /**
     * Fires after ApplyPreviewMode() commits the setting.
     * Blueprint can play a brief confirmation animation or close the panel.
     *
     * @param AppliedMode  The mode that was applied.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Colorblind Test")
    void OnModeApplied(EVColorblindMode AppliedMode);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The mode the player is hovering/considering. Initialized to the
     * currently active mode so the widget opens showing their current setting.
     */
    EVColorblindMode PreviewMode = EVColorblindMode::None;
};
