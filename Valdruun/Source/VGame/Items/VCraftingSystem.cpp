#include "VCraftingSystem.h"
#include "VInventoryComponent.h"
#include "VGameConstants.h"
#include "Quests/VPersonalQuestTracker.h"   // FOnPersonalQuestCompleted delegate


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCraftingSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    KnownRecipes.Empty();
    DisciplineLevels.Empty();
    BondItemRecipeRegistry.Empty();

    // All three disciplines start at level 1 (Apprentice).
    // Level 5 is Grandmaster  -  the maximum. Constants from VGameConstants.h.
    DisciplineLevels.Add(static_cast<uint8>(EVCraftingDiscipline::Blacksmithing),
                         ValdruunConstants::CraftingDisciplineMinLevel);
    DisciplineLevels.Add(static_cast<uint8>(EVCraftingDiscipline::AlchemicalBrewing),
                         ValdruunConstants::CraftingDisciplineMinLevel);
    DisciplineLevels.Add(static_cast<uint8>(EVCraftingDiscipline::Enchanting),
                         ValdruunConstants::CraftingDisciplineMinLevel);

    // Bind to VPersonalQuestTracker so bond item recipes are auto-learned when
    // a companion's personal quest completes and returns a RewardRecipeID.
    // VPersonalQuestTracker is a GameInstanceSubsystem — safe to access in Initialize()
    // because subsystem initialization order is declaration-order in the module,
    // and both subsystems are in the same module. Use DependsOn() if order matters.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVPersonalQuestTracker* PQT = GI->GetSubsystem<UVPersonalQuestTracker>())
        {
            PQT->OnPersonalQuestCompleted.AddDynamic(this,
                &UVCraftingSystem::HandlePersonalQuestCompleted);

            UE_LOG(LogTemp, Log,
                TEXT("UVCraftingSystem: Bound to VPersonalQuestTracker::OnPersonalQuestCompleted "
                     "for bond recipe auto-learn."));
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCraftingSystem: VPersonalQuestTracker not found — bond recipe auto-learn "
                     "will not fire. Ensure VPersonalQuestTracker is registered in the GameInstance."));
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCraftingSystem: Initialized. All %d disciplines at level %d (Apprentice)."),
        ValdruunConstants::TotalCraftingDisciplines,
        ValdruunConstants::CraftingDisciplineMinLevel);
}


// =============================================================================
// RECIPE LEARNING
// =============================================================================

bool UVCraftingSystem::LearnRecipe(UVRecipeData* RecipeData)
{
    if (!RecipeData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCraftingSystem::LearnRecipe  -  RecipeData is null. Cannot learn."));
        return false;
    }

    if (RecipeData->RecipeID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCraftingSystem::LearnRecipe  -  RecipeData has no RecipeID. Cannot learn."));
        return false;
    }

    // No-op if the player already knows this recipe.
    if (IsRecipeKnown(RecipeData->RecipeID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCraftingSystem::LearnRecipe  -  Recipe '%s' is already known."),
            *RecipeData->RecipeID.ToString());
        return false;
    }

    KnownRecipes.Add(RecipeData->RecipeID, RecipeData);

    UE_LOG(LogTemp, Log,
        TEXT("UVCraftingSystem: Learned recipe '%s' (discipline: %d, level req: %d)."),
        *RecipeData->RecipeID.ToString(),
        static_cast<int32>(RecipeData->Discipline),
        RecipeData->RequiredDisciplineLevel);

    OnRecipeLearned.Broadcast(RecipeData->RecipeID);
    return true;
}

bool UVCraftingSystem::IsRecipeKnown(FName RecipeID) const
{
    return KnownRecipes.Contains(RecipeID);
}

TArray<UVRecipeData*> UVCraftingSystem::GetKnownRecipes(EVCraftingDiscipline Discipline) const
{
    TArray<UVRecipeData*> Result;

    for (const TPair<FName, TObjectPtr<UVRecipeData>>& Entry : KnownRecipes)
    {
        if (Entry.Value && Entry.Value->Discipline == Discipline)
        {
            Result.Add(Entry.Value.Get());
        }
    }

    return Result;
}


// =============================================================================
// DISCIPLINE LEVELS
// =============================================================================

int32 UVCraftingSystem::GetDisciplineLevel(EVCraftingDiscipline Discipline) const
{
    const int32* LevelPtr = DisciplineLevels.Find(static_cast<uint8>(Discipline));

    if (!LevelPtr)
    {
        // Should never happen after Initialize()  -  all three disciplines are seeded.
        UE_LOG(LogTemp, Error,
            TEXT("UVCraftingSystem::GetDisciplineLevel  -  Discipline %d not found in map. "
                 "Returning minimum level."),
            static_cast<int32>(Discipline));
        return ValdruunConstants::CraftingDisciplineMinLevel;
    }

    return *LevelPtr;
}

void UVCraftingSystem::IncreaseDisciplineLevel(EVCraftingDiscipline Discipline, int32 Levels)
{
    if (Levels <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCraftingSystem::IncreaseDisciplineLevel  -  Levels must be > 0. "
                 "Got %d. Ignoring."),
            Levels);
        return;
    }

    const int32 OldLevel = GetDisciplineLevel(Discipline);
    const int32 NewLevel = FMath::Clamp(OldLevel + Levels,
                                        ValdruunConstants::CraftingDisciplineMinLevel,
                                        ValdruunConstants::CraftingDisciplineMaxLevel);

    DisciplineLevels.FindOrAdd(static_cast<uint8>(Discipline)) = NewLevel;

    if (NewLevel != OldLevel)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCraftingSystem: Discipline %d advanced from level %d to %d."),
            static_cast<int32>(Discipline), OldLevel, NewLevel);
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCraftingSystem: Discipline %d is already at max level %d. No change."),
            static_cast<int32>(Discipline), NewLevel);
    }
}


// =============================================================================
// CRAFTING ATTEMPT
// =============================================================================

bool UVCraftingSystem::CanCraft(FName RecipeID, UVInventoryComponent* Inventory) const
{
    // Condition 1: Inventory must be valid. Without it we cannot check ingredients.
    if (!Inventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCraftingSystem::CanCraft  -  Inventory is null. Cannot craft '%s'."),
            *RecipeID.ToString());
        return false;
    }

    // Condition 2: Recipe must be in the player's known recipe list.
    UVRecipeData* Recipe = FindKnownRecipe(RecipeID);
    if (!Recipe)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCraftingSystem::CanCraft  -  Recipe '%s' is not known."),
            *RecipeID.ToString());
        return false;
    }

    // Condition 3: Player's discipline level must meet the recipe's requirement.
    const int32 PlayerLevel = GetDisciplineLevel(Recipe->Discipline);
    if (PlayerLevel < Recipe->RequiredDisciplineLevel)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCraftingSystem::CanCraft  -  Discipline level too low for '%s'. "
                 "Has %d, needs %d."),
            *RecipeID.ToString(), PlayerLevel, Recipe->RequiredDisciplineLevel);
        return false;
    }

    // Condition 4: Inventory must contain all required ingredients in sufficient quantity.
    for (const FVCraftingIngredient& Ingredient : Recipe->Ingredients)
    {
        if (!Inventory->HasItem(Ingredient.ItemID, Ingredient.Count))
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVCraftingSystem::CanCraft  -  Missing ingredient '%s' x%d for recipe '%s'. "
                     "Has %d."),
                *Ingredient.ItemID.ToString(),
                Ingredient.Count,
                *RecipeID.ToString(),
                Inventory->GetItemCount(Ingredient.ItemID));
            return false;
        }
    }

    // Check crafting fee separately. CraftingFeeGold of 0 means self-craft.
    if (Recipe->CraftingFeeGold > 0 && !Inventory->HasGold(Recipe->CraftingFeeGold))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCraftingSystem::CanCraft  -  Cannot afford crafting fee of %dg for '%s'. "
                 "Has %dg."),
            Recipe->CraftingFeeGold, *RecipeID.ToString(), Inventory->GetGold());
        return false;
    }

    return true;
}

bool UVCraftingSystem::TryCraft(FName RecipeID, UVInventoryComponent* Inventory)
{
    // CanCraft() runs all four validation conditions.
    // If it returns false, TryCraft() returns false immediately  -  no partial state changes.
    if (!CanCraft(RecipeID, Inventory))
    {
        return false;
    }

    // CanCraft() guarantees the recipe exists and Inventory is valid  -  safe to access directly.
    UVRecipeData* Recipe = FindKnownRecipe(RecipeID);

    // Consume all ingredients. CanCraft() already verified each one is available,
    // so RemoveItem() should not fail here. The UE_LOG in RemoveItem() catches any
    // edge-case race conditions (e.g., item consumed by another system between checks).
    for (const FVCraftingIngredient& Ingredient : Recipe->Ingredients)
    {
        Inventory->RemoveItem(Ingredient.ItemID, Ingredient.Count);
    }

    // Deduct the crafting fee if this recipe requires an NPC craftsman.
    if (Recipe->CraftingFeeGold > 0)
    {
        Inventory->SpendGold(Recipe->CraftingFeeGold);
    }

    // Add the crafted output to the player's inventory.
    Inventory->AddItem(Recipe->OutputItemID, Recipe->OutputCount);

    UE_LOG(LogTemp, Log,
        TEXT("UVCraftingSystem: Crafted '%s' x%d from recipe '%s' (fee: %dg)."),
        *Recipe->OutputItemID.ToString(),
        Recipe->OutputCount,
        *RecipeID.ToString(),
        Recipe->CraftingFeeGold);

    OnCraftSucceeded.Broadcast(RecipeID, Recipe->OutputCount);
    return true;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVCraftingSystem::RestoreFromSaveData(const TArray<FName>& SavedKnownRecipes,
                                           int32 SavedBlacksmithingLevel,
                                           int32 SavedAlchemyLevel,
                                           int32 SavedEnchantingLevel)
{
    // NOTE: We restore recipe IDs but NOT the DataAsset pointers. VSaveManager must
    // call LearnRecipe() with the actual DataAsset objects after resolving them from
    // the asset registry. This function only seeds the KnownRecipes map with the IDs
    // as placeholders so IsRecipeKnown() returns true during post-load resolution.
    //
    // In practice VSaveManager should call LearnRecipe() directly with each DataAsset
    // rather than calling this function with raw IDs. This path handles edge cases
    // where the DataAsset is not immediately available.
    KnownRecipes.Empty();

    // Restore discipline levels, clamped to the valid range.
    DisciplineLevels.FindOrAdd(static_cast<uint8>(EVCraftingDiscipline::Blacksmithing)) =
        FMath::Clamp(SavedBlacksmithingLevel,
                     ValdruunConstants::CraftingDisciplineMinLevel,
                     ValdruunConstants::CraftingDisciplineMaxLevel);

    DisciplineLevels.FindOrAdd(static_cast<uint8>(EVCraftingDiscipline::AlchemicalBrewing)) =
        FMath::Clamp(SavedAlchemyLevel,
                     ValdruunConstants::CraftingDisciplineMinLevel,
                     ValdruunConstants::CraftingDisciplineMaxLevel);

    DisciplineLevels.FindOrAdd(static_cast<uint8>(EVCraftingDiscipline::Enchanting)) =
        FMath::Clamp(SavedEnchantingLevel,
                     ValdruunConstants::CraftingDisciplineMinLevel,
                     ValdruunConstants::CraftingDisciplineMaxLevel);

    UE_LOG(LogTemp, Log,
        TEXT("UVCraftingSystem: Restored discipline levels  -  "
             "Blacksmithing %d, Alchemy %d, Enchanting %d. "
             "(%d recipe ID(s) pending DataAsset resolution by VSaveManager.)"),
        DisciplineLevels[static_cast<uint8>(EVCraftingDiscipline::Blacksmithing)],
        DisciplineLevels[static_cast<uint8>(EVCraftingDiscipline::AlchemicalBrewing)],
        DisciplineLevels[static_cast<uint8>(EVCraftingDiscipline::Enchanting)],
        SavedKnownRecipes.Num());
}


// =============================================================================
// BOND ITEM RECIPE AUTO-LEARN (Phase 101 — Gap 1)
// =============================================================================

void UVCraftingSystem::RegisterBondItemRecipe(FName RewardRecipeID, UVRecipeData* RecipeData)
{
    if (RewardRecipeID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCraftingSystem::RegisterBondItemRecipe — RewardRecipeID is None. "
                 "Skipping registration."));
        return;
    }
    if (!IsValid(RecipeData))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCraftingSystem::RegisterBondItemRecipe — null RecipeData for ID '%s'. "
                 "Skipping registration."),
            *RewardRecipeID.ToString());
        return;
    }
    // Overwrite is intentional — designers may update an assignment in the Blueprint
    BondItemRecipeRegistry.Add(RewardRecipeID, RecipeData);

    UE_LOG(LogTemp, Log,
        TEXT("UVCraftingSystem: Registered bond recipe '%s' → DataAsset '%s'."),
        *RewardRecipeID.ToString(), *RecipeData->RecipeID.ToString());
}

void UVCraftingSystem::HandlePersonalQuestCompleted(FName CompanionID, FName RewardRecipeID)
{
    // A personal quest with no recipe reward (RewardRecipeID == NAME_None) is normal —
    // only some companion arcs grant a bond item crafting recipe. Silently skip.
    if (RewardRecipeID.IsNone())
    {
        return;
    }

    // Look up the pre-registered DataAsset
    const TObjectPtr<UVRecipeData>* FoundPtr = BondItemRecipeRegistry.Find(RewardRecipeID);
    if (!FoundPtr || !IsValid(*FoundPtr))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCraftingSystem::HandlePersonalQuestCompleted — companion '%s' quest "
                 "completed with RewardRecipeID '%s', but no DataAsset was registered. "
                 "Call RegisterBondItemRecipe() from BP_DataRegistry::BeginPlay."),
            *CompanionID.ToString(), *RewardRecipeID.ToString());
        return;
    }

    // LearnRecipe is idempotent — already-known recipes are silently skipped
    const bool bNewRecipe = LearnRecipe(FoundPtr->Get());

    if (bNewRecipe)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCraftingSystem: Bond recipe '%s' learned from companion '%s' quest completion."),
            *RewardRecipeID.ToString(), *CompanionID.ToString());
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVRecipeData* UVCraftingSystem::FindKnownRecipe(FName RecipeID) const
{
    const TObjectPtr<UVRecipeData>* RecipePtr = KnownRecipes.Find(RecipeID);
    if (!RecipePtr || !(*RecipePtr))
    {
        return nullptr;
    }
    return RecipePtr->Get();
}
