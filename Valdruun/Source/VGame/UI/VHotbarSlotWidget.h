#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VHotbarComponent.h"  // FVHotbarSlot
#include "VHotbarSlotWidget.generated.h"

// ─── Forward Declarations ────────────────────────────────────────────────────

class UVHotbarComponent;

/**
 * UVHotbarSlotWidget
 *
 * Inline widget representing a single slot in the hotbar strip.
 * BP_VHotbarWidget creates 8 instances and calls InitSlot() on each.
 *
 * The slot widget reads slot data from VHotbarComponent on demand via
 * RefreshDisplay(). It does NOT hold a persistent reference to any skill or
 * item DataAsset — MP cost and item quantity are stubbed here and delegated
 * to Blueprint via VDataRegistry lookups.
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVHotbarSlotWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Init ──────────────────────────────────────────────────────────────────

    /**
     * Bind this slot widget to a specific index in the hotbar component.
     * Called by the parent VHotbarWidget once for each slot position.
     * Immediately calls RefreshDisplay() after caching the refs.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar Slot")
    void InitSlot(UVHotbarComponent* HotbarComponent, int32 SlotIndex);

    /**
     * Re-read slot data from the component and fire OnSlotDisplayReady.
     * Called by InitSlot and by the parent widget on any slot change event.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar Slot")
    void RefreshDisplay();

    // ── Queries ───────────────────────────────────────────────────────────────

    /** Returns the 0-based slot index this widget represents. */
    UFUNCTION(BlueprintPure, Category = "Hotbar Slot")
    int32 GetSlotIndex() const { return CachedSlotIndex; }

    /**
     * Returns the MP cost for the skill assigned to this slot.
     * Stubbed to 0.0f — Blueprint resolves the actual cost via VDataRegistry
     * skill DataAsset lookup using the SlotID from the slot data.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar Slot")
    float GetMPCostForSlot() const;

    /**
     * Returns the player's current inventory quantity for the item in this slot.
     * Stubbed to 0 — Blueprint resolves via VInventoryComponent::GetItemCount().
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar Slot")
    int32 GetItemQuantityForSlot() const;

    /**
     * Returns true when this slot's action is on cooldown.
     * Stubbed to false — cooldown system is a pending future phase.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar Slot")
    bool IsCooldownActive() const;

    /**
     * Returns normalised [0.0, 1.0] cooldown progress.
     * 0.0 = no cooldown active; 1.0 = cooldown just started.
     * Stubbed to 0.0f — cooldown system is a pending future phase.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar Slot")
    float GetCooldownProgress() const;

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * Called by RefreshDisplay() with all data needed to populate the slot tile.
     * @param SlotData     — type, ID, and index of the slot
     * @param bIsLocked    — true for slot 7 below Level 5
     * @param bIsCooldown  — always false for now (stub)
     * @param Quantity     — item stack count (0 for skills/weapons)
     * @param MPCost       — skill MP cost (0 for items/weapons)
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Slot")
    void OnSlotDisplayReady(FVHotbarSlot SlotData, bool bIsLocked,
                            bool bIsCooldown, int32 Quantity, float MPCost);

    /**
     * Called when the player activates this specific slot.
     * Blueprint plays the press/flash animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar Slot")
    void OnSlotActivated();

private:

    /** Weak ref to the owning hotbar component. */
    UPROPERTY()
    TWeakObjectPtr<UVHotbarComponent> CachedComponent;

    /** Index of the slot this widget represents within the 8-slot row. */
    int32 CachedSlotIndex = 0;
};
