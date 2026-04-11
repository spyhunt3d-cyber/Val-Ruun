#include "UI/VHotbarWidget.h"

#include "Characters/VProtagonist.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // If a component was already cached (e.g. OpenForProtagonist called before
    // the widget was fully constructed), bind the delegates now.
    if (CachedComponent.IsValid())
    {
        CachedComponent->OnHotbarSlotChanged.AddDynamic(
            this, &UVHotbarWidget::HandleSlotChanged);
        CachedComponent->OnHotbarSlotUsed.AddDynamic(
            this, &UVHotbarWidget::HandleSlotUsed);
    }
}

void UVHotbarWidget::NativeDestruct()
{
    // Always remove dynamic bindings to prevent dangling delegate callbacks.
    if (CachedComponent.IsValid())
    {
        CachedComponent->OnHotbarSlotChanged.RemoveDynamic(
            this, &UVHotbarWidget::HandleSlotChanged);
        CachedComponent->OnHotbarSlotUsed.RemoveDynamic(
            this, &UVHotbarWidget::HandleSlotUsed);
    }

    Super::NativeDestruct();
}

// ─────────────────────────────────────────────────────────────────────────────
// Init
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::OpenForProtagonist(AVProtagonist* Protagonist)
{
    if (!Protagonist)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarWidget: OpenForProtagonist — Protagonist is null. Widget will not update."));
        return;
    }

    UVHotbarComponent* Comp = Protagonist->FindComponentByClass<UVHotbarComponent>();
    if (!Comp)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarWidget: OpenForProtagonist — No VHotbarComponent found on Protagonist."));
        return;
    }

    // Unbind from any previous component before caching the new one.
    if (CachedComponent.IsValid())
    {
        CachedComponent->OnHotbarSlotChanged.RemoveDynamic(
            this, &UVHotbarWidget::HandleSlotChanged);
        CachedComponent->OnHotbarSlotUsed.RemoveDynamic(
            this, &UVHotbarWidget::HandleSlotUsed);
    }

    CachedComponent = Comp;

    // Bind delegates — NativeConstruct may have already run, so bind here too.
    CachedComponent->OnHotbarSlotChanged.AddDynamic(
        this, &UVHotbarWidget::HandleSlotChanged);
    CachedComponent->OnHotbarSlotUsed.AddDynamic(
        this, &UVHotbarWidget::HandleSlotUsed);

    // Tell Blueprint to populate all 8 slot tiles.
    OnSlotsRefreshed();
}

// ─────────────────────────────────────────────────────────────────────────────
// Visibility Gate
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::NotifyMenuStateChanged(bool bMenuOpenIn)
{
    bMenuOpen = bMenuOpenIn;
    RefreshVisibility();
}

void UVHotbarWidget::NotifyCutsceneStateChanged(bool bCutsceneActiveIn)
{
    bCutsceneActive = bCutsceneActiveIn;
    RefreshVisibility();
}

void UVHotbarWidget::RefreshVisibility()
{
    const bool bNowVisible = ShouldBeVisible();
    if (bNowVisible != bWasVisible)
    {
        bWasVisible = bNowVisible;
        OnVisibilityChanged(bNowVisible);
    }
}

bool UVHotbarWidget::ShouldBeVisible() const
{
    return !bMenuOpen && !bCutsceneActive;
}

// ─────────────────────────────────────────────────────────────────────────────
// Slot Data Query
// ─────────────────────────────────────────────────────────────────────────────

FVHotbarSlot UVHotbarWidget::GetSlotData(int32 SlotIndex) const
{
    if (!CachedComponent.IsValid())
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("VHotbarWidget: GetSlotData — CachedComponent is null. Returning default slot."));
        return FVHotbarSlot{};
    }

    return CachedComponent->GetSlot(SlotIndex);
}

// ─────────────────────────────────────────────────────────────────────────────
// Internal Delegate Handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::HandleSlotChanged(int32 SlotIndex)
{
    // Forward to Blueprint so the corresponding slot tile can refresh.
    OnSlotChanged(SlotIndex);
}

void UVHotbarWidget::HandleSlotUsed(int32 SlotIndex)
{
    // Forward to Blueprint for activation animation.
    OnSlotUsed(SlotIndex);
}
