#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataAsset.h"
#include "VItemData.h"
#include "VCraftingSystem.generated.h"

/**
 * The three crafting disciplines in Valdruun (GDD — crafting economy).
 *
 * Each discipline is leveled independently (1–5, from Apprentice to Grandmaster).
 * Higher discipline levels unlock more complex recipes and better output quality.
 *
 * Blacksmithing: weapons, armour, upgrade components
 * AlchemicalBrewing: potions, status cures, elemental bombs
 * Enchanting: ley-infused accessories, weapon augments, rune seals
 */
UENUM(BlueprintType)
enum class EVCraftingDiscipline : uint8
{
    Blacksmithing       UMETA(DisplayName = "Blacksmithing"),
    AlchemicalBrewing   UMETA(DisplayName = "Alchemical Brewing"),
    Enchanting          UMETA(DisplayName = "Enchanting")
};

/**
 * FVCraftingIngredient
 *
 * One ingredient entry in a recipe: which item and how many.
 * VRecipeData contains a TArray<FVCraftingIngredient> for its full ingredient list.
 */
USTRUCT(BlueprintType)
struct FVCraftingIngredient
{
    GENERATED_BODY()

    /** The item required as an ingredient. Matches UVItemData::ItemID. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recipe")
    FName ItemID;

    /** How many of that item are consumed per craft. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recipe",
              meta = (ClampMin = "1"))
    int32 Count = 1;
};

/**
 * UVRecipeData
 *
 * A DataAsset defining one craftable recipe.
 * Create one DataAsset per recipe in the Content Browser
 * (e.g. DA_Recipe_AntidoteSalve, DA_Recipe_IronSword).
 *
 * Recipes are learned by the player (LearnRecipe()) and stored in VCraftingSystem.
 * Crafting attempts consume ingredients from VInventoryComponent.
 *
 * DISCIPLINE LEVEL REQUIREMENT
 * ─────────────────────────────
 * RequiredDisciplineLevel gates which recipes a player can attempt.
 * A Blacksmithing Lv1 (Apprentice) player cannot craft a Lv4 recipe.
 * All constants are in VGameConstants.h (CraftingDisciplineMin/MaxLevel).
 */
UCLASS(BlueprintType)
class VGAME_API UVRecipeData : public UDataAsset
{
    GENERATED_BODY()

public:

    /** Unique recipe identifier. Convention: "RecipeName_PascalCase" */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName RecipeID;

    /** Display name shown in the crafting menu. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText RecipeName;

    /** Flavor description — what the item does and where the recipe came from. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;

    /** Which discipline this recipe belongs to. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
    EVCraftingDiscipline Discipline = EVCraftingDiscipline::Blacksmithing;

    /**
     * Minimum discipline level required to attempt this recipe (1–5).
     * VCraftingSystem::CanCraft() checks this against GetDisciplineLevel().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting",
              meta = (ClampMin = "1", ClampMax = "5"))
    int32 RequiredDisciplineLevel = 1;

    /** Ingredients consumed on each successful craft. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
    TArray<FVCraftingIngredient> Ingredients;

    /** The item produced by this recipe. Matches UVItemData::ItemID. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
    FName OutputItemID;

    /** How many of the output item are produced per craft. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output",
              meta = (ClampMin = "1"))
    int32 OutputCount = 1;

    /**
     * Gold fee charged by a craftsman NPC (if this recipe requires assistance).
     * 0 = player can self-craft with only ingredients. Non-zero = requires a shop.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output",
              meta = (ClampMin = "0"))
    int32 CraftingFeeGold = 0;

    /**
     * True if this recipe requires the player to be at a crafting station
     * (inn crafting bench, blacksmith forge, alchemist lab).
     * False = can be crafted from inventory anywhere.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
    bool bRequiresCraftingStation = true;
};


// Broadcast when a recipe is learned for the first time.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRecipeLearned, FName, RecipeID);

// Broadcast when a craft succeeds (ingredients consumed, item added).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCraftSucceeded, FName, RecipeID, int32, OutputCount);

/**
 * UVCraftingSystem
 *
 * A UGameInstanceSubsystem that tracks the player's crafting progression:
 * known recipes, discipline levels, and the core craft-attempt logic.
 *
 * THREE DISCIPLINES
 * ──────────────────
 * Blacksmithing (weapons, armour, metals)
 * Alchemical Brewing (potions, status cures, bombs)
 * Enchanting (ley-infused accessories, weapon augments)
 *
 * Each discipline has a level from 1 (Apprentice) to 5 (Grandmaster).
 * Disciplines level up when the player crafts enough recipes in that discipline
 * — progression events are fired by GrantDisciplineXP(), which the calling
 * system (crafting station interaction or post-craft callback) invokes.
 *
 * RECIPE FLOW
 * ────────────
 * 1. Player learns a recipe: LearnRecipe(RecipeData)
 * 2. Player opens crafting menu: GetKnownRecipes(Discipline) populates list
 * 3. Player attempts craft: CanCraft(RecipeID, Inventory) → TryCraft(...)
 * 4. TryCraft() consumes ingredients from Inventory, adds output item, fires delegate
 *
 * CRAFT FAILURE IS IMPOSSIBLE once CanCraft() returns true.
 * All validation happens in CanCraft(); TryCraft() is authoritative.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores KnownRecipeIDs and DisciplineLevels in the save file.
 *
 * GDD reference:       — (crafting economy, GDD §8 implies crafting disciplines)
 * ARCHITECTURE.md ref: § 6 — VCraftingSystem
 */
UCLASS()
class VGAME_API UVCraftingSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initialize all three disciplines at level 1 (Apprentice).
     * Clears known recipes. VSaveManager restores saved state on load.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // RECIPE LEARNING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Teach the player a recipe they have not yet learned.
     * No-op if the recipe is already known.
     * Broadcasts OnRecipeLearned on first discovery.
     *
     * @param RecipeData  The recipe DataAsset to learn. Must not be null.
     * @return            True if this was a new recipe.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting")
    bool LearnRecipe(UVRecipeData* RecipeData);

    /**
     * Returns true if the player has learned the given recipe.
     *
     * @param RecipeID  The recipe to check.
     */
    UFUNCTION(BlueprintPure, Category = "Crafting")
    bool IsRecipeKnown(FName RecipeID) const;

    /**
     * Returns all known recipe DataAssets for the given discipline.
     * VCraftingMenuWidget calls this to populate the recipe list.
     *
     * @param Discipline  Filter to this discipline only.
     */
    UFUNCTION(BlueprintPure, Category = "Crafting")
    TArray<UVRecipeData*> GetKnownRecipes(EVCraftingDiscipline Discipline) const;


    // ─────────────────────────────────────────────────────────────────────
    // DISCIPLINE LEVELS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the player's current level in the given discipline (1–5).
     *
     * @param Discipline  The discipline to query.
     */
    UFUNCTION(BlueprintPure, Category = "Crafting")
    int32 GetDisciplineLevel(EVCraftingDiscipline Discipline) const;

    /**
     * Increase a discipline level by the given amount.
     * Clamped to CraftingDisciplineMaxLevel (5).
     * Called by crafting station interactions after enough recipes are crafted.
     *
     * @param Discipline  The discipline to advance.
     * @param Levels      How many levels to gain (usually 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting")
    void IncreaseDisciplineLevel(EVCraftingDiscipline Discipline, int32 Levels = 1);


    // ─────────────────────────────────────────────────────────────────────
    // CRAFTING ATTEMPT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Check whether the player can currently craft the given recipe.
     *
     * Returns false if any of these conditions fail:
     *   1. RecipeID is not in KnownRecipes
     *   2. Player's discipline level < RequiredDisciplineLevel
     *   3. Inventory does not contain all required ingredients in sufficient quantity
     *   4. Inventory is null
     *
     * Pure query — does not modify anything.
     *
     * @param RecipeID   The recipe to check.
     * @param Inventory  The character's inventory component to check ingredients.
     * @return           True if TryCraft() would succeed right now.
     */
    UFUNCTION(BlueprintPure, Category = "Crafting")
    bool CanCraft(FName RecipeID, UVInventoryComponent* Inventory) const;

    /**
     * Attempt to craft the given recipe.
     * Calls CanCraft() first — returns false immediately if any condition fails.
     * On success:
     *   • Consumes all ingredients from Inventory
     *   • Adds the output item to Inventory
     *   • Deducts CraftingFeeGold from Inventory (if > 0)
     *   • Broadcasts OnCraftSucceeded
     *
     * @param RecipeID   The recipe to craft.
     * @param Inventory  The inventory component to consume from and output into.
     * @return           True if the craft was completed successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting")
    bool TryCraft(FName RecipeID, UVInventoryComponent* Inventory);


    // ─────────────────────────────────────────────────────────────────────
    // BOND ITEM RECIPE AUTO-LEARN (Phase 101 — Gap 1)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register the DataAsset for a bond item crafting recipe so that
     * HandlePersonalQuestCompleted can look it up by RewardRecipeID when
     * the companion's personal quest fires the OnPersonalQuestCompleted delegate.
     *
     * Call this from BP_DataRegistry::BeginPlay() for each companion bond recipe
     * (e.g. DA_Recipe_KethBondItem, DA_Recipe_SerivaBondItem, etc.).
     *
     * @param RewardRecipeID  The FName ID that VPersonalQuestTracker broadcasts in
     *                        FOnPersonalQuestCompleted::RewardRecipeID.
     * @param RecipeData      The DataAsset to learn when that ID is broadcast.
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting|Bond Recipes")
    void RegisterBondItemRecipe(FName RewardRecipeID, UVRecipeData* RecipeData);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore crafting progression from a save file.
     * Called by VSaveManager when loading a game.
     *
     * @param SavedKnownRecipes      Recipe IDs the player had learned.
     * @param SavedBlacksmithingLevel  Saved discipline level (1–5).
     * @param SavedAlchemyLevel        Saved discipline level (1–5).
     * @param SavedEnchantingLevel     Saved discipline level (1–5).
     */
    UFUNCTION(BlueprintCallable, Category = "Crafting")
    void RestoreFromSaveData(const TArray<FName>& SavedKnownRecipes,
                             int32 SavedBlacksmithingLevel,
                             int32 SavedAlchemyLevel,
                             int32 SavedEnchantingLevel);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when a recipe is learned. Crafting menu refreshes. */
    UPROPERTY(BlueprintAssignable, Category = "Crafting")
    FOnRecipeLearned OnRecipeLearned;

    /** Broadcast when a craft completes successfully. */
    UPROPERTY(BlueprintAssignable, Category = "Crafting")
    FOnCraftSucceeded OnCraftSucceeded;


private:

    /**
     * All recipe DataAssets the player has learned.
     * Keyed by RecipeID for O(1) IsRecipeKnown() check.
     * TMap because we need to look up the DataAsset by ID in TryCraft().
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVRecipeData>> KnownRecipes;

    /**
     * Discipline levels indexed by EVCraftingDiscipline.
     * Each discipline starts at CraftingDisciplineMinLevel (1) and caps at
     * CraftingDisciplineMaxLevel (5).
     */
    UPROPERTY()
    TMap<uint8, int32> DisciplineLevels;

    /**
     * Look up a known recipe DataAsset by RecipeID.
     * Returns nullptr if the recipe is not known.
     *
     * @param RecipeID  The recipe to find.
     */
    UVRecipeData* FindKnownRecipe(FName RecipeID) const;

    /**
     * Registry of bond item recipes, keyed by RewardRecipeID.
     * Populated by RegisterBondItemRecipe() at startup.
     * Used by HandlePersonalQuestCompleted() to resolve the DataAsset on demand.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVRecipeData>> BondItemRecipeRegistry;

    /**
     * Bound to VPersonalQuestTracker::OnPersonalQuestCompleted in Initialize().
     * When a companion's personal quest completes and returns a RewardRecipeID,
     * this handler calls LearnRecipe() with the registered DataAsset.
     * No-op if the RewardRecipeID is NAME_None or not in BondItemRecipeRegistry.
     *
     * @param CompanionID     The companion whose personal quest completed.
     * @param RewardRecipeID  The recipe to learn (empty = no recipe reward).
     */
    UFUNCTION()
    void HandlePersonalQuestCompleted(FName CompanionID, FName RewardRecipeID);
};
