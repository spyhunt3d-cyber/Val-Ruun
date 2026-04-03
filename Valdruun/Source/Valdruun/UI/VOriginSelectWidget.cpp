#include "VOriginSelectWidget.h"

#include "VCharacterCreationManager.h"
#include "VGameConstants.h"      // CharacterCreationOriginCount
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVOriginSelectWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the creation manager  -  origin choice routing goes through it.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VOriginSelectWidget: VCharacterCreationManager not found. "
                    "Origin selection will not function."));
        return;
    }

    // Build the four origin data structs and hand them to Blueprint so it can
    // create the four card widgets. All text lives in GetOriginData().
    TArray<FVOriginChoiceData> AllOrigins;
    AllOrigins.Reserve(ValdruunConstants::CharacterCreationOriginCount);

    for (int32 i = 0; i < ValdruunConstants::CharacterCreationOriginCount; ++i)
    {
        AllOrigins.Add(GetOriginData(i));
    }

    OnOriginListReady(AllOrigins);
}

void UVOriginSelectWidget::NativeDestruct()
{
    // No persistent bindings to remove.
    Super::NativeDestruct();
}


// =============================================================================
// PLAYER INTERACTION
// =============================================================================

void UVOriginSelectWidget::NotifyOriginClicked(int32 Index)
{
    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VOriginSelectWidget::NotifyOriginClicked  -  manager not cached. Ignoring."));
        return;
    }

    // Range validation happens inside SetOriginChoice  -  it logs and ignores bad indices.
    CachedCreationManager->SetOriginChoice(Index);

    // Notify Blueprint to show the selection ring on the clicked card.
    OnOriginSelected(Index, GetOriginData(Index));
}

int32 UVOriginSelectWidget::GetSelectedOriginIndex(bool& bOutChosen) const
{
    if (!CachedCreationManager)
    {
        bOutChosen = false;
        return -1;
    }

    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();
    bOutChosen = D.OriginChoice >= 0
              && D.OriginChoice < ValdruunConstants::CharacterCreationOriginCount;
    return D.OriginChoice;
}


// =============================================================================
// STATIC DATA BUILDER
// =============================================================================

FVOriginChoiceData UVOriginSelectWidget::GetOriginData(int32 Index)
{
    // All origin display text is defined here. Keeping it in one function means
    // future text changes only touch this one place rather than spreading across
    // Blueprint string literals.

    FVOriginChoiceData Data;
    Data.Index = Index;

    switch (Index)
    {
    case 0:
        Data.DisplayName     = NSLOCTEXT("Origins", "Selmyran_Name",
                                         "Selmyran Local");
        Data.Description     = NSLOCTEXT("Origins", "Selmyran_Desc",
                                         "Born in the northern plains. You know the roads, "
                                         "the faces, and the price of every toll gate.");
        Data.BonusDescription = NSLOCTEXT("Origins", "Selmyran_Bonus",
                                          "Selmyra City Standing +5");
        break;

    case 1:
        Data.DisplayName     = NSLOCTEXT("Origins", "Scholar_Name",
                                         "Traveling Scholar");
        Data.Description     = NSLOCTEXT("Origins", "Scholar_Desc",
                                         "Spent years cataloguing ruins and whisper-routes "
                                         "few others dared to walk.");
        Data.BonusDescription = NSLOCTEXT("Origins", "Scholar_Bonus",
                                          "Unveiled Rank +1 Tier");
        break;

    case 2:
        Data.DisplayName     = NSLOCTEXT("Origins", "Ferakhul_Name",
                                         "Ferakhul Trader");
        Data.Description     = NSLOCTEXT("Origins", "Ferakhul_Desc",
                                         "Ran cargo across the southern pass for years. "
                                         "Your connections in Ferakhul still owe you favors.");
        Data.BonusDescription = NSLOCTEXT("Origins", "Ferakhul_Bonus",
                                          "Ferakhul City Standing +5");
        break;

    case 3:
        Data.DisplayName     = NSLOCTEXT("Origins", "Maren_Name",
                                         "Former Maren Agent");
        Data.Description     = NSLOCTEXT("Origins", "Maren_Desc",
                                         "You were briefed. You were trusted. "
                                         "You walked away  -  and the Tidal Court has not forgotten.");
        Data.BonusDescription = NSLOCTEXT("Origins", "Maren_Bonus",
                                          "Maren Tidal Court Access");
        break;

    default:
        UE_LOG(LogTemp, Warning,
               TEXT("VOriginSelectWidget::GetOriginData  -  index %d out of range. "
                    "Returning empty struct."),
               Index);
        break;
    }

    return Data;
}
