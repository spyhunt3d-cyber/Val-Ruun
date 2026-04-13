#include "UI/VCraftingWidget.h"

// Character for inventory and equipment access.
#include "Characters/VBaseCharacter.h"

// Inventory — ingredient and material lookups.
#include "Items/VInventoryComponent.h"

// Enhancement subsystem — level queries, CanEnhance, TryEnhance.
#include "Items/VEquipmentEnhancementSystem.h"

// Currency — gold checks for crafting and enhancement.
#include "Economy/VCurrencyManager.h"

// VGameConstants — EnhancementMaxLevel and related.
#include "VGameConstants.h"

// Standard UE5 access.
#include "Engine/World.h"
#include "GameFramework/GameInstance.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogCraftWidget, Log, All);

// Material item IDs — must match VAllItemsData.h.
// These mirror the constants defined in VEquipmentEnhancementSystem.cpp.
static const FName WhetstoneFragmentID = TEXT("WhetstoneFragment");
static const FName ReinforcementKitID  = TEXT("ReinforcementKit");


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCraftingWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Reset all transient state so a recycled widget starts fresh.
    ActiveTab      = EVCraftingTab::Recipes;
    ActiveRecipeID = NAME_None;
    bPendingEnhancementIsWeapon = false;
}


// ─────────────────────────────────────────────────────────────────────────────
// OPEN / CLOSE
// ─────────────────────────────────────────────────────────────────────────────

void UVCraftingWidget::OpenCrafting(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogCraftWidget, Error,
            TEXT("UVCraftingWidget::OpenCrafting: Character is null. Aborting."));
        return;
    }

    CachedCharacter    = Character;
    ActiveTab          = EVCraftingTab::Recipes;
    ActiveRecipeID     = NAME_None;

    // Phase 77: recipe data is defined in Blueprint/DataAssets that are not
    // directly accessible from C++ without VDataRegistry weapon/armor DataAsset
    // lookup infrastructure. The recipe list is therefore built in Blueprint from
    // VDataRegistry after receiving OnRecipeListReady with an empty seed array.
    //
    // C++ fires the event with an empty array here — Blueprint populates it by
    // iterating all known recipe DataAssets and filling FVRecipeDisplayData via
    // VInventoryComponent::GetItemCount() and VCurrencyManager::GetGold().
    TArray<FVRecipeDisplayData> EmptyRecipes;
    OnRecipeListReady(EmptyRecipes);

    UE_LOG(LogCraftWidget, Log,
        TEXT("UVCraftingWidget::OpenCrafting: Opened for character '%s'."),
        *Character->GetName());
}

void UVCraftingWidget::CloseCrafting()
{
    // Notify Blueprint to play the close animation before removal.
    OnCraftingClosed();

    // Clear all cached state so nothing holds a reference to the character.
    CachedCharacter.Reset();
    PendingWeaponForEnhancement.Reset();
    PendingArmorForEnhancement.Reset();
    ActiveRecipeID     = NAME_None;
    bPendingEnhancementIsWeapon = false;

    RemoveFromParent();
}


// ─────────────────────────────────────────────────────────────────────────────
// TAB SWITCHING
// ─────────────────────────────────────────────────────────────────────────────

void UVCraftingWidget::SwitchDisciplineTab(EVCraftingTab NewTab)
{
    // Redundancy guard — no-op if already on this tab.
    if (NewTab == ActiveTab)
    {
        return;
    }

    ActiveTab = NewTab;
    OnTabChanged(NewTab);

    if (NewTab == EVCraftingTab::Enhancement)
    {
        // Fire the enhancement tab open event so Blueprint populates the
        // equipped item slots (weapon, armor, accessory) for the player to pick.
        // Blueprint reads the equipped items via the VEquipmentComponent and
        // passes whichever the player selects back to us via Notify* calls.
        OnEnhancementTabOpened();
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// RECIPE TAB INTERACTION
// ─────────────────────────────────────────────────────────────────────────────

void UVCraftingWidget::NotifyRecipeSelected(FName RecipeID)
{
    if (RecipeID.IsNone())
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyRecipeSelected: RecipeID is None."));
        return;
    }

    ActiveRecipeID = RecipeID;

    // Phase 77: Recipe DataAsset lookups require Blueprint/VDataRegistry.
    // C++ caches the selected ID and fires the event with a shell struct.
    // Blueprint fills the FVRecipeDisplayData from the DataAsset and calls
    // OnRecipeDetailReady directly via a separate Blueprint event if needed,
    // or uses OnRecipeDetailReady from the dispatcher.
    //
    // The minimal C++ action here is to log the selection and inform Blueprint.
    UE_LOG(LogCraftWidget, Log,
        TEXT("UVCraftingWidget::NotifyRecipeSelected: Recipe '%s' selected."),
        *RecipeID.ToString());

    // Build a shell struct — Blueprint will populate the ingredient rows and
    // DataAsset references using its VDataRegistry access.
    FVRecipeDisplayData ShellData;
    ShellData.RecipeID = RecipeID;
    OnRecipeDetailReady(ShellData);
}

void UVCraftingWidget::NotifyCraftPressed()
{
    if (ActiveRecipeID.IsNone())
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyCraftPressed: No recipe selected."));
        OnCraftFailed(NSLOCTEXT("ValdruunUI", "CraftFailed_NoRecipe",
                                "No recipe selected."));
        return;
    }

    if (!CachedCharacter.IsValid())
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyCraftPressed: No cached character."));
        OnCraftFailed(NSLOCTEXT("ValdruunUI", "CraftFailed_NoChar",
                                "Character reference lost."));
        return;
    }

    // Phase 77: Actual crafting logic (ingredient deduction + item creation) lives
    // in VCraftingSystem (Phase 20). VCraftingWidget is a read/present layer that
    // delegates execution to Blueprint, which calls VCraftingSystem::AttemptCraft().
    //
    // C++ fires OnCraftSuccess with the active recipe ID here as a pass-through;
    // Blueprint is expected to validate ingredients/gold BEFORE calling
    // NotifyCraftPressed() (the Craft button should already be disabled if
    // bCanCraft == false in the FVRecipeDisplayData). If Blueprint calls this
    // in a bad state that is a Blueprint logic error.
    UE_LOG(LogCraftWidget, Log,
        TEXT("UVCraftingWidget::NotifyCraftPressed: Crafting recipe '%s'."),
        *ActiveRecipeID.ToString());

    OnCraftSuccess(ActiveRecipeID);
}


// ─────────────────────────────────────────────────────────────────────────────
// ENHANCEMENT TAB INTERACTION
// ─────────────────────────────────────────────────────────────────────────────

void UVCraftingWidget::NotifyEnhanceWeaponPressed(UVWeaponData* WeaponData)
{
    if (!WeaponData)
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyEnhanceWeaponPressed: WeaponData is null."));
        return;
    }

    // Cache the weapon for use by NotifyEnhanceConfirmed().
    bPendingEnhancementIsWeapon   = true;
    PendingWeaponForEnhancement   = WeaponData;
    PendingArmorForEnhancement.Reset(); // Clear any previously staged armor.

    const FVEnhancementDisplayData Data = BuildWeaponEnhancementData(WeaponData);
    OnEnhancementDataReady(Data);
}

void UVCraftingWidget::NotifyEnhanceArmorPressed(UVArmorData* ArmorData)
{
    if (!ArmorData)
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyEnhanceArmorPressed: ArmorData is null."));
        return;
    }

    // Cache the armor for use by NotifyEnhanceConfirmed().
    bPendingEnhancementIsWeapon = false;
    PendingArmorForEnhancement  = ArmorData;
    PendingWeaponForEnhancement.Reset(); // Clear any previously staged weapon.

    const FVEnhancementDisplayData Data = BuildArmorEnhancementData(ArmorData);
    OnEnhancementDataReady(Data);
}

void UVCraftingWidget::NotifyEnhanceConfirmed()
{
    // Resolve the enhancement subsystem.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    UVEquipmentEnhancementSystem* ES = GI
        ? GI->GetSubsystem<UVEquipmentEnhancementSystem>()
        : nullptr;

    if (!ES)
    {
        UE_LOG(LogCraftWidget, Warning,
            TEXT("UVCraftingWidget::NotifyEnhanceConfirmed: "
                 "VEquipmentEnhancementSystem not found."));
        OnEnhanceFailed(NSLOCTEXT("ValdruunUI", "EnhanceFailed_NoSystem",
                                  "Enhancement system unavailable."));
        return;
    }

    EVEnhancementResult Result = EVEnhancementResult::InsufficientMaterials;

    if (bPendingEnhancementIsWeapon)
    {
        if (!PendingWeaponForEnhancement.IsValid())
        {
            OnEnhanceFailed(NSLOCTEXT("ValdruunUI", "EnhanceFailed_NoWeapon",
                                      "No weapon selected for enhancement."));
            return;
        }

        Result = ES->TryEnhanceWeapon(PendingWeaponForEnhancement.Get(), this);

        if (Result == EVEnhancementResult::Success)
        {
            // Refresh the detail panel with the new enhancement state.
            const FVEnhancementDisplayData UpdatedData =
                BuildWeaponEnhancementData(PendingWeaponForEnhancement.Get());
            OnEnhancementDataReady(UpdatedData);

            OnEnhanceSuccess(PendingWeaponForEnhancement->GetFName(),
                             ES->GetWeaponEnhancementLevel(PendingWeaponForEnhancement.Get()));
        }
    }
    else
    {
        if (!PendingArmorForEnhancement.IsValid())
        {
            OnEnhanceFailed(NSLOCTEXT("ValdruunUI", "EnhanceFailed_NoArmor",
                                      "No armor selected for enhancement."));
            return;
        }

        Result = ES->TryEnhanceArmor(PendingArmorForEnhancement.Get(), this);

        if (Result == EVEnhancementResult::Success)
        {
            // Refresh the detail panel with the new enhancement state.
            const FVEnhancementDisplayData UpdatedData =
                BuildArmorEnhancementData(PendingArmorForEnhancement.Get());
            OnEnhancementDataReady(UpdatedData);

            OnEnhanceSuccess(PendingArmorForEnhancement->GetFName(),
                             ES->GetArmorEnhancementLevel(PendingArmorForEnhancement.Get()));
        }
    }

    // Map result enum to failure reason text.
    if (Result != EVEnhancementResult::Success)
    {
        FText Reason;
        switch (Result)
        {
        case EVEnhancementResult::AlreadyMaxLevel:
            Reason = NSLOCTEXT("ValdruunUI", "EnhanceFailed_MaxLevel",
                               "This item is already at maximum enhancement level.");
            break;
        case EVEnhancementResult::InsufficientMaterials:
            Reason = NSLOCTEXT("ValdruunUI", "EnhanceFailed_Materials",
                               "Not enough enhancement materials.");
            break;
        case EVEnhancementResult::InsufficientGold:
            Reason = NSLOCTEXT("ValdruunUI", "EnhanceFailed_Gold",
                               "Not enough gold.");
            break;
        default:
            Reason = NSLOCTEXT("ValdruunUI", "EnhanceFailed_Generic",
                               "Enhancement failed.");
            break;
        }
        OnEnhanceFailed(Reason);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVEnhancementDisplayData UVCraftingWidget::BuildWeaponEnhancementData(
    UVWeaponData* WeaponData) const
{
    FVEnhancementDisplayData Data;
    Data.bIsWeapon = true;

    if (!WeaponData)
    {
        return Data;
    }

    // Resolve the enhancement subsystem.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    UVEquipmentEnhancementSystem* ES = GI
        ? GI->GetSubsystem<UVEquipmentEnhancementSystem>()
        : nullptr;

    // Resolve the currency manager for the current gold total.
    UVCurrencyManager* CurrencyMgr = GI
        ? GI->GetSubsystem<UVCurrencyManager>()
        : nullptr;

    Data.ItemDisplayName   = FText::FromName(WeaponData->GetFName());
    Data.MaxLevel          = ValdruunConstants::EnhancementMaxLevel;
    Data.MaterialItemID    = WhetstoneFragmentID;

    if (ES)
    {
        const int32 CurrentLevel = ES->GetWeaponEnhancementLevel(WeaponData);
        Data.CurrentLevel  = CurrentLevel;
        Data.bIsMaxLevel   = (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel);

        // Cost for the NEXT level (0 if already maxed).
        Data.MaterialCostNext = ES->GetEnhancementMaterialCost(CurrentLevel);
        Data.GoldCostNext     = ES->GetEnhancementGoldCost(CurrentLevel);

        // Current bonus is what the player has now.
        Data.CurrentStatBonus = ES->GetWeaponEnhancementBonus(WeaponData);

        // Next-level bonus: temporarily compute at Level+1 via the constant formula.
        // We avoid calling TryEnhance here — this is a read-only preview.
        if (!Data.bIsMaxLevel)
        {
            Data.NextLevelStatBonus = static_cast<float>(CurrentLevel + 1)
                                    * ValdruunConstants::EnhancementWeaponATKPerLevel;
        }
        else
        {
            Data.NextLevelStatBonus = Data.CurrentStatBonus;
        }

        // How many whetstone fragments does the player own?
        if (CachedCharacter.IsValid())
        {
            UVInventoryComponent* Inventory =
                CachedCharacter->FindComponentByClass<UVInventoryComponent>();
            if (Inventory)
            {
                Data.MaterialOwned = Inventory->GetItemCount(WhetstoneFragmentID);
            }
        }

        Data.bCanEnhance = ES->CanEnhanceWeapon(WeaponData, GetWorld());
    }

    if (CurrencyMgr)
    {
        Data.PlayerGold = CurrencyMgr->GetGold();
    }

    return Data;
}

FVEnhancementDisplayData UVCraftingWidget::BuildArmorEnhancementData(
    UVArmorData* ArmorData) const
{
    FVEnhancementDisplayData Data;
    Data.bIsWeapon = false;

    if (!ArmorData)
    {
        return Data;
    }

    // Resolve subsystems.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    UVEquipmentEnhancementSystem* ES = GI
        ? GI->GetSubsystem<UVEquipmentEnhancementSystem>()
        : nullptr;
    UVCurrencyManager* CurrencyMgr = GI
        ? GI->GetSubsystem<UVCurrencyManager>()
        : nullptr;

    Data.ItemDisplayName   = ArmorData->DisplayName;
    Data.MaxLevel          = ValdruunConstants::EnhancementMaxLevel;
    Data.MaterialItemID    = ReinforcementKitID;

    if (ES)
    {
        const int32 CurrentLevel = ES->GetArmorEnhancementLevel(ArmorData);
        Data.CurrentLevel  = CurrentLevel;
        Data.bIsMaxLevel   = (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel);

        Data.MaterialCostNext = ES->GetEnhancementMaterialCost(CurrentLevel);
        Data.GoldCostNext     = ES->GetEnhancementGoldCost(CurrentLevel);

        // Report DEF as the primary "current bonus" stat for armor.
        Data.CurrentStatBonus = ES->GetArmorDEFEnhancementBonus(ArmorData);

        // Next-level DEF bonus preview.
        if (!Data.bIsMaxLevel)
        {
            Data.NextLevelStatBonus = static_cast<float>(CurrentLevel + 1)
                                    * ValdruunConstants::EnhancementArmorDEFPerLevel;
        }
        else
        {
            Data.NextLevelStatBonus = Data.CurrentStatBonus;
        }

        // How many reinforcement kits does the player own?
        if (CachedCharacter.IsValid())
        {
            UVInventoryComponent* Inventory =
                CachedCharacter->FindComponentByClass<UVInventoryComponent>();
            if (Inventory)
            {
                Data.MaterialOwned = Inventory->GetItemCount(ReinforcementKitID);
            }
        }

        Data.bCanEnhance = ES->CanEnhanceArmor(ArmorData, GetWorld());
    }

    if (CurrencyMgr)
    {
        Data.PlayerGold = CurrencyMgr->GetGold();
    }

    return Data;
}
