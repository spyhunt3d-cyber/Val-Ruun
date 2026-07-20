#include "UI/VEnchantmentWidget.h"
#include "Items/VEnchantmentSystem.h"
#include "Items/VCraftingSystem.h"
#include "Economy/VCurrencyManager.h"
#include "Items/VStatRecalculationSystem.h"
#include "Characters/VProtagonist.h"
#include "VGameConstants.h"
#include "EngineUtils.h"

// ─── Lifecycle ───────────────────────────────────────────────────────────────

void UVEnchantmentWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error, TEXT("[VEnchantmentWidget] NativeConstruct — no GameInstance."));
        return;
    }

    // Cache subsystem pointers once at construction time
    EnchantSystem     = GI->GetSubsystem<UVEnchantmentSystem>();
    CraftingSystem    = GI->GetSubsystem<UVCraftingSystem>();
    CurrencyManager   = GI->GetSubsystem<UVCurrencyManager>();
    StatRecalcSystem  = GI->GetSubsystem<UVStatRecalculationSystem>();

    if (!EnchantSystem)
    {
        UE_LOG(LogTemp, Error, TEXT("[VEnchantmentWidget] VEnchantmentSystem subsystem not found."));
    }
}

void UVEnchantmentWidget::NativeDestruct()
{
    // Clear cached state so there are no dangling weak refs if the widget is recycled
    CurrentItemKey        = NAME_None;
    bCurrentItemIsWeapon  = false;
    CurrentItemMaxSlots   = 0;
    SelectedEnchantmentID = NAME_None;
    SelectedAppliedSlotIndex = -1;

    Super::NativeDestruct();
}

// ─── Entry Points ────────────────────────────────────────────────────────────

void UVEnchantmentWidget::ShowEnchantmentsForWeapon(UVWeaponData* WeaponData)
{
    if (!IsValid(WeaponData))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ShowEnchantmentsForWeapon — null WeaponData."));
        return;
    }

    // Weapons are keyed by their DataAsset FName (unique per asset in the Content Browser)
    CurrentItemKey          = WeaponData->GetFName();
    bCurrentItemIsWeapon    = true;
    CurrentItemMaxSlots     = WeaponData->MaxEnchantmentSlots;
    CurrentItemDisplayName  = WeaponData->DisplayName;
    SelectedEnchantmentID   = NAME_None;
    SelectedAppliedSlotIndex = -1;

    RefreshPanel();
}

void UVEnchantmentWidget::ShowEnchantmentsForArmor(UVArmorData* ArmorData)
{
    if (!IsValid(ArmorData))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ShowEnchantmentsForArmor — null ArmorData."));
        return;
    }

    // Armor is keyed by ItemID — must be unique across all VArmorData assets
    CurrentItemKey          = ArmorData->ItemID;
    bCurrentItemIsWeapon    = false;
    CurrentItemMaxSlots     = ArmorData->MaxEnchantmentSlots;
    CurrentItemDisplayName  = ArmorData->DisplayName;
    SelectedEnchantmentID   = NAME_None;
    SelectedAppliedSlotIndex = -1;

    RefreshPanel();
}

void UVEnchantmentWidget::ConfirmApply()
{
    if (!EnchantSystem || CurrentItemKey == NAME_None || SelectedEnchantmentID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ConfirmApply called with no item or enchantment selected."));
        return;
    }

    UVEnchantmentData* Enchantment = EnchantSystem->GetEnchantmentData(SelectedEnchantmentID);
    if (!IsValid(Enchantment))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ConfirmApply — enchantment '%s' not in registry."),
               *SelectedEnchantmentID.ToString());
        OnEnchantmentFailed(EVEnchantFailReason::NullData);
        return;
    }

    // Check gold before any state mutation
    if (CurrencyManager && CurrencyManager->GetGold() < Enchantment->GoldCost)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ConfirmApply — not enough gold (need %d, have %d)."),
               Enchantment->GoldCost, CurrencyManager->GetGold());
        OnEnchantmentFailed(EVEnchantFailReason::InsufficientGold);
        return;
    }

    // Resolve player enchanting level from VCraftingSystem
    int32 PlayerEnchantLevel = 1;
    if (CraftingSystem)
    {
        PlayerEnchantLevel = CraftingSystem->GetDisciplineLevel(EVCraftingDiscipline::Enchanting);
    }

    // Validate again (defense in depth — UI may have stale state)
    EVEnchantFailReason FailReason = EVEnchantFailReason::None;
    if (!EnchantSystem->CanApplyEnchantment(CurrentItemKey, CurrentItemMaxSlots,
                                             bCurrentItemIsWeapon, PlayerEnchantLevel,
                                             Enchantment, FailReason))
    {
        OnEnchantmentFailed(FailReason);
        return;
    }

    // Apply the enchantment BEFORE deducting gold — if apply fails unexpectedly,
    // gold must not be lost. ApplyEnchantment re-validates internally, so a false
    // return here after CanApplyEnchantment passed indicates a programming error.
    if (!EnchantSystem->ApplyEnchantment(CurrentItemKey, CurrentItemMaxSlots,
                                          bCurrentItemIsWeapon, PlayerEnchantLevel, Enchantment))
    {
        UE_LOG(LogTemp, Error, TEXT("[VEnchantmentWidget] ApplyEnchantment returned false after validation passed — item '%s'."),
               *CurrentItemKey.ToString());
        OnEnchantmentFailed(EVEnchantFailReason::NullData);
        return;
    }

    // Gold deducted only after successful apply — no partial state left on failure
    if (CurrencyManager && Enchantment->GoldCost > 0)
    {
        CurrencyManager->SpendGold(Enchantment->GoldCost);
    }

    // Trigger stat recalculation so equipment bonuses are immediately reflected
    if (StatRecalcSystem)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<AVProtagonist> It(World); It; ++It)
            {
                StatRecalcSystem->RecalculateAll(*It);
                break;  // Only one protagonist
            }
        }
    }

    SelectedEnchantmentID = NAME_None;
    RefreshPanel();
    OnEnchantmentConfirmed(Enchantment);
}

void UVEnchantmentWidget::ConfirmRemove()
{
    if (!EnchantSystem || CurrentItemKey == NAME_None || SelectedAppliedSlotIndex < 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ConfirmRemove — nothing selected for removal."));
        return;
    }

    TArray<UVEnchantmentData*> Applied = EnchantSystem->GetAppliedEnchantments(CurrentItemKey);
    if (!Applied.IsValidIndex(SelectedAppliedSlotIndex))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentWidget] ConfirmRemove — slot index %d out of range (has %d)."),
               SelectedAppliedSlotIndex, Applied.Num());
        return;
    }

    const FName RemovedID = Applied[SelectedAppliedSlotIndex]->EnchantmentID;
    EnchantSystem->RemoveEnchantment(CurrentItemKey, RemovedID);

    // Trigger stat recalculation
    if (StatRecalcSystem)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<AVProtagonist> It(World); It; ++It)
            {
                StatRecalcSystem->RecalculateAll(*It);
                break;
            }
        }
    }

    SelectedAppliedSlotIndex = -1;
    RefreshPanel();
    OnEnchantmentRemoveConfirmed(RemovedID);
}

void UVEnchantmentWidget::SetSelectedEnchantment(FName EnchantmentID)
{
    SelectedEnchantmentID = EnchantmentID;
    SelectedAppliedSlotIndex = -1;  // Selecting an available enchant clears any removal selection
}

void UVEnchantmentWidget::SetSelectedAppliedSlot(int32 SlotIndex)
{
    SelectedAppliedSlotIndex = SlotIndex;
    SelectedEnchantmentID = NAME_None;  // Selecting a slot for removal clears enchant selection
}

// ─── Query Helpers ───────────────────────────────────────────────────────────

TArray<UVEnchantmentData*> UVEnchantmentWidget::GetAppliedEnchantments() const
{
    if (!EnchantSystem || CurrentItemKey == NAME_None)
    {
        return {};
    }
    return EnchantSystem->GetAppliedEnchantments(CurrentItemKey);
}

TArray<UVEnchantmentData*> UVEnchantmentWidget::GetAvailableEnchantments() const
{
    if (!EnchantSystem || CurrentItemKey == NAME_None)
    {
        return {};
    }

    // Get all registered enchantments from the system's registry
    // We filter by type match and not-already-applied; we do NOT filter by level
    // (Blueprint shows level-locked options grayed rather than hiding them)
    TArray<UVEnchantmentData*> Available;
    TArray<UVEnchantmentData*> Applied = EnchantSystem->GetAppliedEnchantments(CurrentItemKey);

    // Build a quick lookup set of already-applied IDs
    TSet<FName> AppliedIDs;
    for (UVEnchantmentData* E : Applied)
    {
        if (IsValid(E)) { AppliedIDs.Add(E->EnchantmentID); }
    }

    // Iterate all registered enchantments from the system registry.
    // Filter by item-type match (Imprint = weapons only, Weave/Binding = armor only)
    // and exclude any already applied to this item. Level-gated enchantments are
    // included but Blueprint shows them grayed rather than hiding them entirely.
    const bool bIsImprintItem = bCurrentItemIsWeapon;
    for (UVEnchantmentData* E : EnchantSystem->GetAllRegisteredEnchantments())
    {
        if (!IsValid(E))
        {
            continue;
        }

        // Imprint enchantments only fit weapons; Weave/Binding only fit armor
        const bool bIsImprint = (E->EnchantmentType == EVEnchantmentType::Imprint);
        if (bIsImprint != bIsImprintItem)
        {
            continue;
        }

        // Skip already-applied enchantments on this item
        if (AppliedIDs.Contains(E->EnchantmentID))
        {
            continue;
        }

        Available.Add(E);
    }

    return Available;
}

bool UVEnchantmentWidget::CanAffordSelected() const
{
    if (!CurrencyManager || SelectedEnchantmentID == NAME_None || !EnchantSystem)
    {
        return false;
    }
    UVEnchantmentData* Enchantment = EnchantSystem->GetEnchantmentData(SelectedEnchantmentID);
    if (!IsValid(Enchantment))
    {
        return false;
    }
    return CurrencyManager->GetGold() >= Enchantment->GoldCost;
}

int32 UVEnchantmentWidget::GetSelectedGoldCost() const
{
    if (SelectedEnchantmentID == NAME_None || !EnchantSystem)
    {
        return 0;
    }
    UVEnchantmentData* Enchantment = EnchantSystem->GetEnchantmentData(SelectedEnchantmentID);
    return IsValid(Enchantment) ? Enchantment->GoldCost : 0;
}

int32 UVEnchantmentWidget::GetRemainingSlots() const
{
    if (!EnchantSystem || CurrentItemKey == NAME_None)
    {
        return 0;
    }
    const int32 EffectiveCap = FMath::Min(CurrentItemMaxSlots, ValdruunConstants::EnchantmentMaxSlotsHardCap);
    const int32 Used = EnchantSystem->GetUsedSlotCount(CurrentItemKey);
    return FMath::Max(0, EffectiveCap - Used);
}

// ─── Private ─────────────────────────────────────────────────────────────────

void UVEnchantmentWidget::RefreshPanel()
{
    if (!EnchantSystem || CurrentItemKey == NAME_None)
    {
        return;
    }

    const int32 EffectiveCap = FMath::Min(CurrentItemMaxSlots, ValdruunConstants::EnchantmentMaxSlotsHardCap);
    const int32 UsedSlots    = EnchantSystem->GetUsedSlotCount(CurrentItemKey);

    // Fire BIE — Blueprint rebuilds the panel display
    OnEnchantmentPanelRefreshed(CurrentItemDisplayName, UsedSlots, EffectiveCap);
}
