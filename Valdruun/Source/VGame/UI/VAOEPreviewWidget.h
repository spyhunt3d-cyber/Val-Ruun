// VAOEPreviewWidget.h
// Overlaid combat widget that shows per-target AoE damage estimates and element
// highlights when the player hovers over an AoE skill in the skill menu.
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VInCombatSkillMenuWidget.h"   // FVAOETargetPreview
#include "VGameConstants.h"
#include "VAOEPreviewWidget.generated.h"

/**
 * UVAOEPreviewWidget
 *
 * Abstract overlay widget displayed during AoE skill hover in combat.
 * Receives a TArray<FVAOETargetPreview> from the skill menu system and
 * fires BlueprintImplementableEvents so the designer can render per-target
 * damage cards, element highlights, and shield break indicators.
 *
 * ZOrder: AOEPreviewWidgetZOrder (40) — above the turn-order queue (30) and
 * banter widget (38), below the target-lock reticle (42) and HUD (45).
 *
 * Lifecycle:
 *   1. VHUD creates and adds this widget when combat starts.
 *   2. VInCombatSkillMenuWidget fires OnSkillPreviewReady with FVSkillPreviewData.
 *      If bIsAoESkill is true, VHUD (or the skill menu BP) calls
 *      ShowAoEPreview(PreviewData.AoETargets) on this widget.
 *   3. When hover ends or a non-AoE skill is hovered, call HideAoEPreview().
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS(Abstract)
class VGAME_API UVAOEPreviewWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populates and shows the AoE preview overlay.
     * Stores the target list and fires OnAoEPreviewShown.
     *
     * Called by the BP skill menu or VHUD when OnSkillPreviewReady reports
     * bIsAoESkill == true.
     *
     * @param Targets  Per-target preview data built by VInCombatSkillMenuWidget.
     *                 May be empty for skills with no valid targets this turn.
     */
    UFUNCTION(BlueprintCallable, Category = "AOE Preview")
    void ShowAoEPreview(const TArray<FVAOETargetPreview>& Targets);

    /**
     * Hides the overlay and clears cached target data.
     * Fires OnAoEPreviewHidden.
     *
     * Call when:
     *   - The player stops hovering an AoE skill
     *   - A non-AoE skill is hovered
     *   - The skill menu closes
     *   - Combat ends
     */
    UFUNCTION(BlueprintCallable, Category = "AOE Preview")
    void HideAoEPreview();

    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true while the overlay is visible (between ShowAoEPreview
     * and HideAoEPreview calls).
     */
    UFUNCTION(BlueprintPure, Category = "AOE Preview")
    bool IsPreviewVisible() const { return bPreviewVisible; }

    /**
     * Returns the most recently displayed target list.
     * Empty if HideAoEPreview() was called or Show has never been called.
     */
    UFUNCTION(BlueprintPure, Category = "AOE Preview")
    const TArray<FVAOETargetPreview>& GetCurrentTargets() const { return CurrentTargets; }

    /**
     * Returns the number of targets in the current preview.
     * Convenience for Blueprint layout decisions (column count, etc.).
     */
    UFUNCTION(BlueprintPure, Category = "AOE Preview")
    int32 GetTargetCount() const { return CurrentTargets.Num(); }

    /**
     * Returns the total estimated damage across all AoE targets (max values).
     * Useful for showing a "Total: X–Y" summary row in the overlay.
     */
    UFUNCTION(BlueprintPure, Category = "AOE Preview")
    int32 GetTotalEstimatedDamageMax() const;

    /**
     * Returns the number of targets whose bWouldBreakShield is true.
     * Blueprint uses this to show a "Breaks N shields" summary label.
     */
    UFUNCTION(BlueprintPure, Category = "AOE Preview")
    int32 GetShieldBreakCount() const;

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when ShowAoEPreview() succeeds.
     * Blueprint should populate per-target card widgets from Targets and
     * animate the overlay into view.
     *
     * @param Targets  The per-target preview data to display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AOE Preview")
    void OnAoEPreviewShown(const TArray<FVAOETargetPreview>& Targets);

    /**
     * Called when HideAoEPreview() is invoked.
     * Blueprint should animate the overlay out and clear all target cards.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AOE Preview")
    void OnAoEPreviewHidden();

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** True while the overlay is displayed. Guards against redundant Show/Hide calls. */
    bool bPreviewVisible = false;

    /** The per-target previews from the last ShowAoEPreview() call. */
    TArray<FVAOETargetPreview> CurrentTargets;
};
