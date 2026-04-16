#include "UI/VLootComparisonWidget.h"
#include "Items/VWeaponData.h"
#include "Items/VEquipmentComponent.h"
#include "Items/VEquipmentSlot.h"    // EVEquipmentSlot
#include "VGameConstants.h"          // LootComparisonHoverDelaySeconds

using namespace ValdruunConstants;

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVLootComparisonWidget::NativeConstruct()
{
    Super::NativeConstruct();
    // No subsystem bindings needed — this widget is purely event-driven.
}

void UVLootComparisonWidget::NativeDestruct()
{
    // TIMER_SAFETY_PATTERN: always clear the hover timer in NativeDestruct.
    // If the widget is removed while a hover comparison is pending, the timer
    // callback would fire on a dead object — clearing it prevents a GC crash.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(HoverDelayTimerHandle);
    }

    // Clear pending weak refs so no dangling references remain.
    PendingWeapon    = nullptr;
    PendingItem      = nullptr;
    PendingEquipComp = nullptr;

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVLootComparisonWidget::BeginHoverComparison(
    UVWeaponData* HoveredWeapon, UVItemData* HoveredItem, UVEquipmentComponent* EquipComp)
{
    // Cancel any previously pending hover before starting a new one.
    CancelHover();

    // Stash the hover parameters as weak pointers.
    // The DataAssets and EquipmentComponent are not owned by this widget.
    PendingWeapon    = HoveredWeapon;
    PendingItem      = HoveredItem;
    PendingEquipComp = EquipComp;

    // Start the delay timer. HandleHoverDelayExpired() fires after 0.3 s.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            HoverDelayTimerHandle,
            this,
            &UVLootComparisonWidget::HandleHoverDelayExpired,
            LootComparisonHoverDelaySeconds,
            /*bLoop=*/false);
    }
}

void UVLootComparisonWidget::CancelHover()
{
    // Clear the timer without firing the callback.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(HoverDelayTimerHandle);
    }

    // Clear stashed hover data.
    PendingWeapon    = nullptr;
    PendingItem      = nullptr;
    PendingEquipComp = nullptr;
}

void UVLootComparisonWidget::HideComparison()
{
    // Cancel any pending hover and signal Blueprint to hide the panel.
    CancelHover();
    OnComparisonHidden();
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL
// ─────────────────────────────────────────────────────────────────────────────

void UVLootComparisonWidget::HandleHoverDelayExpired()
{
    // Validate weak pointers — the hovered object may have been GC'd.
    UVEquipmentComponent* EquipComp = PendingEquipComp.Get();
    UVWeaponData*         Weapon    = PendingWeapon.Get();

    if (!EquipComp)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("VLootComparisonWidget::HandleHoverDelayExpired — equipment component is null."));
        return;
    }

    TArray<FVStatComparisonRow> Rows;
    FText CurrentItemName = NSLOCTEXT("VLootComparison", "NothingEquipped", "(Nothing equipped)");
    FText HoveredItemName = FText::GetEmpty();

    if (Weapon)
    {
        // Weapon-vs-weapon comparison: compare ATK bonus of hovered vs. equipped.
        HoveredItemName = Weapon->DisplayName;
        Rows = BuildWeaponComparisonRows(Weapon, EquipComp);

        // Determine the current weapon's name for the column header.
        if (UVWeaponData* CurrentWeapon = EquipComp->GetEquippedWeapon(EVEquipmentSlot::PrimaryWeapon))
        {
            CurrentItemName = CurrentWeapon->DisplayName;
        }
    }
    // else: armor/item comparison is reserved for Phase 85 — Blueprint can handle it.

    // Clear the stash — comparison is now in progress.
    PendingWeapon    = nullptr;
    PendingItem      = nullptr;
    PendingEquipComp = nullptr;

    OnComparisonReady(Rows, CurrentItemName, HoveredItemName);
}

TArray<FVStatComparisonRow> UVLootComparisonWidget::BuildWeaponComparisonRows(
    UVWeaponData* Hovered, UVEquipmentComponent* EquipComp) const
{
    TArray<FVStatComparisonRow> Rows;
    if (!Hovered || !EquipComp)
    {
        return Rows;
    }

    // Get the currently equipped primary weapon for comparison baseline.
    // If nothing is equipped, current bonuses are 0.
    UVWeaponData* Current = EquipComp->GetEquippedWeapon(EVEquipmentSlot::PrimaryWeapon);
    const float CurrentATK = Current ? Current->ATKBonus : 0.f;

    // ATK bonus delta (most important stat for weapon comparison).
    Rows.Add(MakeComparisonRow(
        NSLOCTEXT("VLootComparison", "ATKLabel", "ATK"),
        CurrentATK,
        Hovered->ATKBonus));

    return Rows;
}

FVStatComparisonRow UVLootComparisonWidget::MakeComparisonRow(
    const FText& Label, float CurrentValue, float NewValue) const
{
    FVStatComparisonRow Row;
    Row.StatLabel    = Label;
    Row.CurrentValue = CurrentValue;
    Row.NewValue     = NewValue;
    Row.Delta        = NewValue - CurrentValue;

    // Color convention: positive delta = green (improvement), negative = red (worse),
    // zero = white (no change). Matches VEquipmentWidget color convention.
    if (Row.Delta > 0.f)
    {
        Row.DeltaColor = FLinearColor(0.2f, 0.9f, 0.2f, 1.f); // green
    }
    else if (Row.Delta < 0.f)
    {
        Row.DeltaColor = FLinearColor(0.9f, 0.2f, 0.2f, 1.f); // red
    }
    else
    {
        Row.DeltaColor = FLinearColor::White;
    }

    return Row;
}
