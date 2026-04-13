#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// Item data for recipe ingredient display.
#include "Items/VItemData.h"

// Weapon and armor DataAssets — craftable equipment types.
#include "Items/VWeaponData.h"
#include "Items/VArmorData.h"

// Enhancement result enum.
#include "VTypes.h"

#include "VCraftingWidget.generated.h"

// Forward declarations.
class UVInventoryComponent;
class UVCurrencyManager;
class UVEquipmentEnhancementSystem;


// =============================================================================
// DISPLAY STRUCTS
// =============================================================================

/**
 * FVIngredientDisplayRow
 *
 * One ingredient row in the recipe detail panel.
 * Shown as: "[Icon] Whetstone Fragment  x3  (Have: 5)"
 */
USTRUCT(BlueprintType)
struct FVIngredientDisplayRow
{
    GENERATED_BODY()

    /** Item ID matching a VItemData DataAsset — used by Blueprint for icon lookup. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    FName ItemID;

    /** Display name of the ingredient (e.g. "Whetstone Fragment"). */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    FText DisplayName;

    /** How many units of this ingredient the recipe requires. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    int32 RequiredCount = 0;

    /** How many units the player currently holds. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    int32 OwnedCount = 0;

    /**
     * True when OwnedCount >= RequiredCount.
     * Blueprint tints the row green (met) or red (unmet).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    bool bRequirementMet = false;
};


/**
 * FVRecipeDisplayData
 *
 * All data needed to display one craftable recipe in the list and detail panels.
 * Supports both weapon and armor recipes; exactly one of WeaponOutput / ArmorOutput
 * will be non-null. If both are null the recipe is invalid — Blueprint shows a
 * "Missing asset" placeholder.
 */
USTRUCT(BlueprintType)
struct FVRecipeDisplayData
{
    GENERATED_BODY()

    /** Unique recipe ID — matches the key in the recipe DataAsset. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    FName RecipeID;

    /** Human-readable name for the list entry (e.g. "Silver Longsword"). */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    FText OutputDisplayName;

    /**
     * The weapon this recipe produces, or null for armor/accessory recipes.
     * Blueprint reads WeaponOutput->HUDIcon for the list icon.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    TObjectPtr<UVWeaponData> WeaponOutput;

    /**
     * The armor/accessory this recipe produces, or null for weapon recipes.
     * Blueprint reads ArmorOutput->HUDIcon for the list icon.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    TObjectPtr<UVArmorData> ArmorOutput;

    /** Ingredient rows — one entry per distinct ingredient. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    TArray<FVIngredientDisplayRow> Ingredients;

    /** Gold cost to craft. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    int32 GoldCost = 0;

    /** Player's current gold. Blueprint compares to GoldCost for affordability tint. */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    int32 PlayerGold = 0;

    /**
     * True when ALL ingredient requirements are met AND the player has sufficient gold.
     * Blueprint enables/disables the Craft button based on this flag.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Crafting")
    bool bCanCraft = false;
};


/**
 * FVEnhancementDisplayData
 *
 * Snapshot of enhancement state for the active item in the enhancement tab.
 * Shared by both weapon and armor enhancement paths.
 */
USTRUCT(BlueprintType)
struct FVEnhancementDisplayData
{
    GENERATED_BODY()

    /** Display name of the item being enhanced. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    FText ItemDisplayName;

    /** True for weapons; false for armor. Blueprint picks correct icon/label. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    bool bIsWeapon = false;

    /** Current enhancement level [0, EnhancementMaxLevel]. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 CurrentLevel = 0;

    /** Maximum level (EnhancementMaxLevel from VGameConstants). */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 MaxLevel = 0;

    /** Number of material items required for the next level. 0 if already maxed. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 MaterialCostNext = 0;

    /** Material item ID (WhetstoneFragment or ReinforcementKit). */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    FName MaterialItemID;

    /** How many of the required material the player owns. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 MaterialOwned = 0;

    /** Gold required for the next level. 0 if maxed. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 GoldCostNext = 0;

    /** Player's current gold total. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    int32 PlayerGold = 0;

    /**
     * Stat bonus currently granted by enhancement.
     * Weapon: cumulative ATK bonus. Armor: cumulative DEF bonus.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    float CurrentStatBonus = 0.0f;

    /**
     * Stat bonus that would be granted at the next level.
     * Shows the delta: Blueprint displays "+3.0 ATK" preview.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    float NextLevelStatBonus = 0.0f;

    /**
     * True when the player has enough materials AND gold to enhance.
     * Blueprint enables/disables the Enhance button based on this.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    bool bCanEnhance = false;

    /** True when CurrentLevel == MaxLevel. Blueprint shows "MAX" badge. */
    UPROPERTY(BlueprintReadOnly, Category = "Enhancement")
    bool bIsMaxLevel = false;
};


// =============================================================================
// CRAFTING TAB ENUM
// =============================================================================

/**
 * EVCraftingTab
 *
 * Controls which panel the crafting screen displays.
 */
UENUM(BlueprintType)
enum class EVCraftingTab : uint8
{
    /**
     * Recipe list — browse craftable weapons and armor.
     * Default tab on open.
     */
    Recipes     UMETA(DisplayName = "Recipes"),

    /**
     * Enhancement tab — upgrade an equipped weapon or armor piece.
     * Shows the protagonist's currently equipped items.
     */
    Enhancement UMETA(DisplayName = "Enhancement"),
};


// =============================================================================
// WIDGET CLASS
// =============================================================================

/**
 * UVCraftingWidget
 *
 * Full-screen crafting and enhancement screen.
 *
 * LAYOUT (Blueprint implements)
 * ──────────────────────────────
 *   Tab bar       — Recipes | Enhancement
 *   Recipes tab:
 *     Left panel  — Scrollable recipe list
 *     Right panel — Selected recipe detail (ingredients, cost, Craft button)
 *   Enhancement tab:
 *     Item picker — Equipped weapon + armor/accessory slots
 *     Detail panel — Current level, cost to next level, Enhance button
 *
 * FLOW — Recipes tab
 * ───────────────────
 *   1. OpenCrafting() caches character references and fires OnRecipeListReady().
 *   2. Blueprint populates the scrollable list from the recipe array.
 *   3. Player selects a recipe → NotifyRecipeSelected() fires OnRecipeDetailReady().
 *   4. Player presses Craft → NotifyCraftPressed() attempts crafting.
 *   5. On success: OnCraftSuccess() fires; on failure: OnCraftFailed() fires.
 *
 * FLOW — Enhancement tab
 * ───────────────────────
 *   1. SwitchDisciplineTab(Enhancement) fires OnEnhancementTabOpened().
 *   2. Player selects an equipped weapon or armor item.
 *   3. NotifyEnhanceWeaponPressed() or NotifyEnhanceArmorPressed() fires.
 *   4. On success: OnEnhanceSuccess() fires; on failure: OnEnhanceFailed() fires.
 *
 * GDD reference: § 5.3 — Crafting & Enhancement
 * Phase 77 — Crafting UI & Equipment Enhancement
 */
UCLASS(Abstract)
class VGAME_API UVCraftingWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the crafting screen for the given character.
     * Caches the character's inventory and currency references, populates
     * the initial recipe list, and fires OnRecipeListReady().
     *
     * Call immediately after AddToViewport().
     *
     * @param Character  The protagonist (crafting is protagonist-only).
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void OpenCrafting(AVBaseCharacter* Character);

    /**
     * Close the crafting screen.
     * Fires OnCraftingClosed() then calls RemoveFromParent().
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void CloseCrafting();

    /**
     * Switch between the Recipes and Enhancement tabs.
     * Fires OnTabChanged() with the new tab.
     * If switching to Enhancement, also fires OnEnhancementTabOpened().
     *
     * @param NewTab  The tab to switch to.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void SwitchDisciplineTab(EVCraftingTab NewTab);


    // ─────────────────────────────────────────────────────────────────────
    // RECIPE TAB INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player selects a recipe from the list.
     * Builds the FVRecipeDisplayData for the selected recipe and fires
     * OnRecipeDetailReady() so Blueprint can populate the detail panel.
     *
     * @param RecipeID  The FName key of the selected recipe.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void NotifyRecipeSelected(FName RecipeID);

    /**
     * Called by Blueprint when the player presses the Craft button.
     * Attempts to craft the currently-selected recipe.
     *
     * On success: deducts ingredients + gold, fires OnCraftSuccess().
     * On failure: fires OnCraftFailed() with a reason.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void NotifyCraftPressed();


    // ─────────────────────────────────────────────────────────────────────
    // ENHANCEMENT TAB INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player selects an equipped weapon for
     * enhancement. Builds an FVEnhancementDisplayData snapshot and fires
     * OnEnhancementDataReady() with the current weapon's enhancement state.
     *
     * @param WeaponData  The equipped weapon to enhance. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void NotifyEnhanceWeaponPressed(UVWeaponData* WeaponData);

    /**
     * Called by Blueprint when the player selects an equipped armor piece
     * for enhancement. Builds an FVEnhancementDisplayData snapshot and fires
     * OnEnhancementDataReady() with the current armor's enhancement state.
     *
     * @param ArmorData  The equipped armor to enhance. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void NotifyEnhanceArmorPressed(UVArmorData* ArmorData);

    /**
     * Called by Blueprint when the player confirms enhancement of the
     * currently-previewed item. Routes to the correct enhancement system
     * path (weapon or armor) based on the last NotifyEnhance* call.
     *
     * On success: fires OnEnhanceSuccess() with the new level.
     * On failure: fires OnEnhanceFailed() with a reason string.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting Widget")
    void NotifyEnhanceConfirmed();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the currently active tab.
     * Blueprint uses this to highlight the correct tab button.
     */
    UFUNCTION(BlueprintPure, Category = "Crafting Widget")
    EVCraftingTab GetActiveTab() const { return ActiveTab; }

    /**
     * Returns true if a recipe is currently selected (detail panel is populated).
     */
    UFUNCTION(BlueprintPure, Category = "Crafting Widget")
    bool HasSelectedRecipe() const { return !ActiveRecipeID.IsNone(); }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the screen opens and the recipe list is ready.
     * Blueprint populates the scrollable recipe list from the Recipes array.
     *
     * @param Recipes  All craftable recipes with affordability data filled in.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnRecipeListReady(const TArray<FVRecipeDisplayData>& Recipes);

    /**
     * Fired when the player selects a recipe from the list.
     * Blueprint populates the right-hand detail panel.
     *
     * @param RecipeDetail  Complete data for the selected recipe.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnRecipeDetailReady(const FVRecipeDisplayData& RecipeDetail);

    /**
     * Fired when crafting succeeds.
     * Blueprint plays a craft animation and refreshes the recipe list.
     *
     * @param CraftedRecipeID  The recipe that was just crafted.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnCraftSuccess(FName CraftedRecipeID);

    /**
     * Fired when crafting fails.
     * Blueprint displays the reason string as a brief HUD flash.
     *
     * @param Reason  Localized explanation of why crafting failed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnCraftFailed(const FText& Reason);

    /**
     * Fired when switching to the Enhancement tab.
     * Blueprint populates the equipped item slots so the player can pick
     * which item to enhance.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnEnhancementTabOpened();

    /**
     * Fired after NotifyEnhanceWeaponPressed() or NotifyEnhanceArmorPressed()
     * so Blueprint can populate the enhancement detail panel.
     *
     * @param EnhancementData  Snapshot of the selected item's enhancement state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnEnhancementDataReady(const FVEnhancementDisplayData& EnhancementData);

    /**
     * Fired when enhancement succeeds.
     * Blueprint refreshes the enhancement detail panel to reflect the new level.
     *
     * @param AssetName  FName of the enhanced DataAsset.
     * @param NewLevel   The new enhancement level [1, EnhancementMaxLevel].
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnEnhanceSuccess(FName AssetName, int32 NewLevel);

    /**
     * Fired when enhancement fails.
     * Blueprint displays the reason as a brief HUD flash.
     *
     * @param Reason  Localized explanation of why enhancement failed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnEnhanceFailed(const FText& Reason);

    /**
     * Fired when the active tab changes.
     * Blueprint shows/hides the correct panel.
     *
     * @param NewTab  The tab now displayed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnTabChanged(EVCraftingTab NewTab);

    /**
     * Fired just before RemoveFromParent() in CloseCrafting().
     * Blueprint plays the close animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Widget")
    void OnCraftingClosed();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCES (set by OpenCrafting, cleared by CloseCrafting)
    // ─────────────────────────────────────────────────────────────────────

    /** The character for whom the screen is open (protagonist only). */
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /** Active tab — default to Recipes. */
    EVCraftingTab ActiveTab = EVCraftingTab::Recipes;

    /**
     * The FName of the currently selected recipe.
     * NAME_None when no recipe is selected.
     */
    FName ActiveRecipeID;

    /**
     * True when the pending enhancement target is a weapon.
     * False for armor/accessory. Used by NotifyEnhanceConfirmed() to
     * route to the correct TryEnhance* method.
     */
    bool bPendingEnhancementIsWeapon = false;

    /** The weapon staged for enhancement (valid when bPendingEnhancementIsWeapon). */
    TWeakObjectPtr<UVWeaponData> PendingWeaponForEnhancement;

    /** The armor staged for enhancement (valid when !bPendingEnhancementIsWeapon). */
    TWeakObjectPtr<UVArmorData> PendingArmorForEnhancement;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build an FVEnhancementDisplayData snapshot for the given weapon.
     * Reads current enhancement level, costs, and stat bonus preview from
     * UVEquipmentEnhancementSystem.
     */
    FVEnhancementDisplayData BuildWeaponEnhancementData(UVWeaponData* WeaponData) const;

    /**
     * Build an FVEnhancementDisplayData snapshot for the given armor.
     * Reads current enhancement level, costs, and DEF bonus preview from
     * UVEquipmentEnhancementSystem.
     */
    FVEnhancementDisplayData BuildArmorEnhancementData(UVArmorData* ArmorData) const;
};
