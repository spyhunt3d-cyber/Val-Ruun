#include "VWeaponSelectWidget.h"

#include "VCharacterCreationManager.h"
#include "Classes/VClassDisplayData.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVWeaponSelectWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the creation manager  -  weapon choice and draft reads go through it.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VWeaponSelectWidget: VCharacterCreationManager not found. "
                    "Weapon selection will not function."));
        return;
    }

    // Read the confirmed class so Blueprint can show "Recommended for <ClassName>"
    // and call IsWeaponRecommended() for badge highlights.
    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();

    if (!D.bClassChosen)
    {
        // This should never happen  -  the player cannot reach Screen 5 without Screen 4.
        UE_LOG(LogTemp, Warning,
               TEXT("VWeaponSelectWidget: reached weapon screen without a confirmed class. "
                    "Recommendation badges will not appear."));
    }

    // Tell Blueprint to build the 13 weapon card grid.
    OnWeaponListReady(D.ChosenClass);

    // If we're returning from Screen 6 (Back button), re-highlight the confirmed weapon.
    bool bAlreadyChosen = false;
    EVWeaponType CurrentChoice = GetSelectedWeapon(bAlreadyChosen);
    if (bAlreadyChosen)
    {
        OnWeaponSelected(CurrentChoice, IsWeaponRecommended(CurrentChoice));
    }
}

void UVWeaponSelectWidget::NativeDestruct()
{
    // No persistent bindings to remove.
    Super::NativeDestruct();
}


// =============================================================================
// PLAYER INTERACTION
// =============================================================================

void UVWeaponSelectWidget::NotifyWeaponClicked(EVWeaponType Weapon)
{
    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VWeaponSelectWidget::NotifyWeaponClicked  -  manager not cached. Ignoring."));
        return;
    }

    // Commit the choice to the draft.
    CachedCreationManager->SetWeaponChoice(Weapon);

    // Tell Blueprint to show the permanent selection ring and note if recommended.
    OnWeaponSelected(Weapon, IsWeaponRecommended(Weapon));
}

bool UVWeaponSelectWidget::IsWeaponRecommended(EVWeaponType Weapon) const
{
    // Look up the class display data for the confirmed class and check the
    // RecommendedWeapons list. Returns false safely if no data is available.
    UVClassDisplayData* Data = GetConfirmedClassDisplayData();
    if (!Data)
    {
        return false;
    }

    return Data->IsWeaponRecommended(Weapon);
}

EVWeaponType UVWeaponSelectWidget::GetSelectedWeapon(bool& bOutWeaponChosen) const
{
    if (!CachedCreationManager)
    {
        bOutWeaponChosen = false;
        return EVWeaponType::Longsword;
    }

    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();
    bOutWeaponChosen = D.bWeaponChosen;
    return D.ChosenWeapon;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVClassDisplayData* UVWeaponSelectWidget::GetConfirmedClassDisplayData() const
{
    if (!CachedCreationManager)
    {
        return nullptr;
    }

    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();

    if (!D.bClassChosen)
    {
        // No class confirmed yet  -  recommendation badges cannot be shown.
        return nullptr;
    }

    const uint8 Key = static_cast<uint8>(D.ChosenClass);
    const TObjectPtr<UVClassDisplayData>* Found = ClassDisplayDataAssets.Find(Key);

    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VWeaponSelectWidget::GetConfirmedClassDisplayData  -  "
                    "no display data asset for class %d. Recommendation badges will be hidden. "
                    "Assign it in BP_VWeaponSelectWidget's ClassDisplayDataAssets map."),
               static_cast<int32>(D.ChosenClass));
        return nullptr;
    }

    return Found->Get();
}
