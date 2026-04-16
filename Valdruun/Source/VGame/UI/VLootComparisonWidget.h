#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameConstants.h"         // LootComparisonHoverDelaySeconds, LootComparisonWidgetZOrder
#include "UI/VEquipmentWidget.h"    // FVStatComparisonRow
#include "VLootComparisonWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVWeaponData;
class UVItemData;
class UVEquipmentComponent;

/**
 * UVLootComparisonWidget
 *
 * A floating side-by-side stat delta panel shown when the player hovers a weapon
 * or armor item in the loot screen or shop inventory for more than 0.3 seconds
 * (LootComparisonHoverDelaySeconds). Dismissed immediately on hover end or widget close.
 *
 * INTERACTION FLOW
 * ─────────────────
 * 1. Blueprint calls BeginHoverComparison() on hover start.
 *    → A 0.3 s FTimerHandle is started. Nothing is shown yet.
 * 2. If the player moves the cursor away before 0.3 s:
 *    Blueprint calls CancelHover() → timer is cleared, nothing fires.
 * 3. After 0.3 s: HandleHoverDelayExpired() builds comparison rows and fires
 *    OnComparisonReady(Rows, CurrentItemName, HoveredItemName).
 * 4. Blueprint calls HideComparison() on hover end or when done with the panel.
 *    → OnComparisonHidden fires; Blueprint slides the panel out.
 *
 * WEAPON vs ARMOR
 * ────────────────
 * Pass the hovered weapon in HoveredWeapon and null for HoveredItem, or vice versa.
 * Only weapon-vs-weapon comparison is built in C++ (ATK/DEF/SPD delta rows).
 * Armor comparison rows are built via the same FVStatComparisonRow format; Blueprint
 * can trigger the armor path by calling BuildArmorComparison() (reserved for Phase 85).
 *
 * Widget Z-order: LootComparisonWidgetZOrder (52).
 * Phase 84 — Inventory & Shop Completion
 * GDD reference: § 8.1 — Economy (item economy and shop)
 */
UCLASS(Abstract)
class VGAME_API UVLootComparisonWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a delayed hover comparison. Nothing shows immediately — the panel
     * appears after LootComparisonHoverDelaySeconds (0.3 s) via a timer.
     * Call CancelHover() if the player moves away before the timer fires.
     *
     * @param HoveredWeapon  The weapon being hovered (pass null for non-weapon items).
     * @param HoveredItem    The armor/item being hovered (pass null for weapons).
     * @param EquipComp      The player's equipment component for current-equipped lookup.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
    void BeginHoverComparison(UVWeaponData* HoveredWeapon, UVItemData* HoveredItem,
                              UVEquipmentComponent* EquipComp);

    /**
     * Cancel a pending comparison before the hover delay expires.
     * Safe to call even if no hover is pending (no-op in that case).
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
    void CancelHover();

    /**
     * Explicitly hide the comparison panel.
     * Cancels any pending timer and fires OnComparisonHidden.
     * Blueprint plays the slide-out animation in response.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
    void HideComparison();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after the hover delay expires and comparison rows are ready.
     * Blueprint slides the panel in and populates each stat row.
     *
     * @param Rows             One entry per stat that has a comparison value.
     * @param CurrentItemName  Name of the currently equipped item (empty if slot is empty).
     * @param HoveredItemName  Name of the item being compared.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Comparison")
    void OnComparisonReady(const TArray<FVStatComparisonRow>& Rows,
                           const FText& CurrentItemName,
                           const FText& HoveredItemName);

    /**
     * Fired by HideComparison() or CancelHover() after the panel should close.
     * Blueprint plays the slide-out animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Comparison")
    void OnComparisonHidden();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer callback: fires after LootComparisonHoverDelaySeconds.
     * Builds comparison rows from the pending hover data and fires OnComparisonReady.
     * Checks TWeakObjectPtr validity before use (pointer may have been GC'd).
     */
    UFUNCTION()
    void HandleHoverDelayExpired();

    /**
     * Build FVStatComparisonRow entries for a weapon-vs-weapon comparison.
     * Compares ATK, DEF, and SPD deltas between the hovered weapon and the
     * currently equipped weapon in slot 0.
     *
     * @param Hovered   The weapon being evaluated.
     * @param EquipComp The player's equipment component.
     * @return          Array of comparison rows for ATK, DEF, SPD.
     */
    TArray<FVStatComparisonRow> BuildWeaponComparisonRows(
        UVWeaponData* Hovered, UVEquipmentComponent* EquipComp) const;

    /**
     * Helper to build one FVStatComparisonRow from label, current value, new value.
     * Computes Delta and DeltaColor (green/red/white).
     */
    FVStatComparisonRow MakeComparisonRow(const FText& Label,
                                          float CurrentValue,
                                          float NewValue) const;

    // ─────────────────────────────────────────────────────────────────────
    // HOVER STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer handle for the 0.3 s hover delay.
     * Cleared in NativeDestruct to prevent GC crash if the widget is removed
     * while a hover comparison is pending (TIMER_SAFETY_PATTERN).
     */
    FTimerHandle HoverDelayTimerHandle;

    /**
     * Stash of pending hover parameters for the delayed callback.
     * TWeakObjectPtr because neither the weapon DataAsset nor the equipment
     * component is owned by this widget — they may be GC'd before the timer fires.
     */
    TWeakObjectPtr<UVWeaponData>        PendingWeapon;
    TWeakObjectPtr<UVItemData>          PendingItem;
    TWeakObjectPtr<UVEquipmentComponent> PendingEquipComp;
};
