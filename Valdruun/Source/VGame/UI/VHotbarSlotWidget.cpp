#include "UI/VHotbarSlotWidget.h"

#include "UI/VHotbarComponent.h"

// ─────────────────────────────────────────────────────────────────────────────
// Init
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarSlotWidget::InitSlot(UVHotbarComponent* HotbarComponent, int32 SlotIndex)
{
    if (!HotbarComponent)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarSlotWidget: InitSlot — HotbarComponent is null for slot %d."), SlotIndex);
        return;
    }

    CachedComponent  = HotbarComponent;
    CachedSlotIndex  = SlotIndex;

    // Immediately populate the tile with current slot state.
    RefreshDisplay();
}

// ─────────────────────────────────────────────────────────────────────────────
// Refresh
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarSlotWidget::RefreshDisplay()
{
    if (!CachedComponent.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarSlotWidget: RefreshDisplay — CachedComponent is null on slot %d."),
            CachedSlotIndex);
        return;
    }

    const FVHotbarSlot& SlotData = CachedComponent->GetSlot(CachedSlotIndex);
    const bool          bIsLocked = CachedComponent->IsSlotLocked(CachedSlotIndex);

    // MP cost and item quantity are delegated to Blueprint (VDataRegistry lookups).
    // These stubs keep C++ independent from DataAsset load paths at this layer.
    const float MPCost    = GetMPCostForSlot();
    const int32 Quantity  = GetItemQuantityForSlot();
    const bool  bCooldown = IsCooldownActive();

    OnSlotDisplayReady(SlotData, bIsLocked, bCooldown, Quantity, MPCost);
}

// ─────────────────────────────────────────────────────────────────────────────
// Stub Queries
// ─────────────────────────────────────────────────────────────────────────────

float UVHotbarSlotWidget::GetMPCostForSlot() const
{
    // TODO: Blueprint resolves via UVDataRegistry::Get(this)->GetSkill(SlotID)->MPCost.
    // C++ intentionally skips the DataAsset dependency here — VDataRegistry lookups
    // require async object loading that is safely done from Blueprint EventGraph.
    return 0.0f;
}

int32 UVHotbarSlotWidget::GetItemQuantityForSlot() const
{
    // TODO: Blueprint calls VInventoryComponent::GetItemCount(SlotID) directly.
    return 0;
}

bool UVHotbarSlotWidget::IsCooldownActive() const
{
    // Cooldown system is a pending future phase. Always false for now.
    return false;
}

float UVHotbarSlotWidget::GetCooldownProgress() const
{
    // Cooldown system is a pending future phase. Always 0.0f for now.
    return 0.0f;
}
