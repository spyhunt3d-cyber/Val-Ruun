#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VHotbarComponent.h"  // FVHotbarSlot
#include "VHotbarWidget.generated.h"

// ─── Forward Declarations ────────────────────────────────────────────────────

class AVProtagonist;
class UVHotbarComponent;

/**
 * UVHotbarWidget
 *
 * Persistent bottom-HUD strip showing all 8 hotbar slots.
 * Visible during exploration and combat; hidden during cutscenes and menus.
 *
 * Bind this widget to a protagonist's UVHotbarComponent in Blueprint using
 * OpenForProtagonist(). The widget forwards slot-change and slot-used events
 * from the component to Blueprint via BlueprintImplementableEvents.
 *
 * Visibility gate:
 *   VHUD Blueprint calls NotifyMenuStateChanged / NotifyCutsceneStateChanged.
 *   Widget is hidden whenever either flag is true.
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVHotbarWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

public:

    // ── Init ──────────────────────────────────────────────────────────────────

    /**
     * Bind this widget to the protagonist's hotbar component.
     * Call once after the widget is added to the viewport.
     * Binds OnHotbarSlotChanged and OnHotbarSlotUsed delegates and
     * fires OnSlotsRefreshed() so Blueprint can populate all slot tiles.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar Widget")
    void OpenForProtagonist(AVProtagonist* Protagonist);

    // ── Visibility Gate ───────────────────────────────────────────────────────

    /**
     * VHUD Blueprint calls this when any menu opens or closes.
     * The hotbar hides itself when a menu is open.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar Widget")
    void NotifyMenuStateChanged(bool bMenuOpen);

    /**
     * VHUD Blueprint calls this when a cutscene starts or ends.
     * The hotbar hides itself during cutscenes.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar Widget")
    void NotifyCutsceneStateChanged(bool bCutsceneActive);

    // ── Slot Data Query ───────────────────────────────────────────────────────

    /**
     * Returns the runtime slot data at SlotIndex.
     * Blueprint calls this during OnSlotChanged to refresh the per-slot tile.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar Widget")
    FVHotbarSlot GetSlotData(int32 SlotIndex) const;

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * Called when all 8 slots should be refreshed (initial load, full reload).
     * Blueprint populates each slot tile using GetSlotData(0..7).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Widget")
    void OnSlotsRefreshed();

    /**
     * Called when a single slot's content has changed.
     * Blueprint refreshes only that slot tile using GetSlotData(SlotIndex).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Widget")
    void OnSlotChanged(int32 SlotIndex);

    /**
     * Called when the player activates a hotbar slot.
     * Blueprint plays the activation animation on the corresponding tile.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Widget")
    void OnSlotUsed(int32 SlotIndex);

    /**
     * Called when overall hotbar visibility should change.
     * Blueprint plays slide-in / slide-out animations.
     * @param bNowVisible — true to show, false to hide.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Widget")
    void OnVisibilityChanged(bool bNowVisible);

private:

    // ── Internal Delegate Handlers ────────────────────────────────────────────

    /** Bound to UVHotbarComponent::OnHotbarSlotChanged. */
    UFUNCTION()
    void HandleSlotChanged(int32 SlotIndex);

    /** Bound to UVHotbarComponent::OnHotbarSlotUsed. */
    UFUNCTION()
    void HandleSlotUsed(int32 SlotIndex);

    /** Computes the correct visibility state and fires OnVisibilityChanged if it changed. */
    void RefreshVisibility();

    /** Returns true when neither a menu nor a cutscene is blocking display. */
    bool ShouldBeVisible() const;

    // ── State ─────────────────────────────────────────────────────────────────

    /** Weak pointer — component lives on the protagonist actor which can be GC'd. */
    UPROPERTY()
    TWeakObjectPtr<UVHotbarComponent> CachedComponent;

    /** Set by NotifyMenuStateChanged. */
    bool bMenuOpen = false;

    /** Set by NotifyCutsceneStateChanged. */
    bool bCutsceneActive = false;

    /** Last visibility state so we only fire OnVisibilityChanged on transitions. */
    bool bWasVisible = true;
};
