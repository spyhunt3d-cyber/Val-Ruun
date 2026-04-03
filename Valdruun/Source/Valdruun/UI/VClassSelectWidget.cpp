#include "VClassSelectWidget.h"

#include "VCharacterCreationManager.h"
#include "Classes/VClassDisplayData.h"
#include "VGameConstants.h"      // SignatureSkillMinLevel, ForbiddenTechniqueMinLevel
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVClassSelectWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the creation manager  -  choice routing and draft reads go through it.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VClassSelectWidget: VCharacterCreationManager not found. "
                    "Class selection will not function."));
        return;
    }

    // Tell Blueprint to build the 11 class card grid using ClassDisplayDataAssets.
    // Blueprint iterates the TMap and creates one card widget per entry.
    OnClassListReady();

    // If we're returning from Screen 5 (Back button), restore the highlighted card.
    bool bAlreadyChosen = false;
    EVClassType CurrentChoice = GetSelectedClass(bAlreadyChosen);
    if (bAlreadyChosen)
    {
        // Re-fire preview for the already-confirmed class so the panel isn't blank.
        BroadcastProgressionPreview(CurrentChoice);
        OnClassSelected(CurrentChoice, GetDisplayDataForClass(CurrentChoice));
    }
}

void UVClassSelectWidget::NativeDestruct()
{
    // No delegate bindings to remove; VClassSelectWidget only responds to
    // direct Blueprint calls (hover/click events from card widgets).
    Super::NativeDestruct();
}


// =============================================================================
// PLAYER INTERACTION
// =============================================================================

void UVClassSelectWidget::NotifyClassHovered(EVClassType Class)
{
    // Track hover state so NotifyHoverCleared knows what to restore.
    LastHoveredClass = Class;
    bHoveringACard = true;

    // Retrieve the data asset for visual update  -  may be null if not yet assigned.
    UVClassDisplayData* Data = GetDisplayDataForClass(Class);

    if (!Data)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VClassSelectWidget::NotifyClassHovered  -  no display data for class %d. "
                    "Progression Preview panel will be empty."),
               static_cast<int32>(Class));
    }

    // Notify Blueprint to show a hover highlight on this card.
    OnClassHovered(Class, Data);

    // Update the Progression Preview panel with this class's milestone data.
    BroadcastProgressionPreview(Class);
}

void UVClassSelectWidget::NotifyClassClicked(EVClassType Class)
{
    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VClassSelectWidget::NotifyClassClicked  -  manager not cached. Ignoring."));
        return;
    }

    // Commit the choice to the draft.
    CachedCreationManager->SetClassChoice(Class);

    // Clear hover tracking now that the click has committed.
    bHoveringACard = false;

    // Retrieve data asset for the selection highlight.
    UVClassDisplayData* Data = GetDisplayDataForClass(Class);

    // Notify Blueprint to show the permanent selection ring on this card.
    OnClassSelected(Class, Data);

    // Ensure the Progression Preview panel shows the confirmed class.
    BroadcastProgressionPreview(Class);
}

void UVClassSelectWidget::NotifyHoverCleared()
{
    bHoveringACard = false;

    // If a class is already confirmed, keep the preview on the confirmed class.
    bool bClassChosen = false;
    EVClassType ConfirmedClass = GetSelectedClass(bClassChosen);

    if (bClassChosen)
    {
        // Restore preview to the confirmed choice  -  player should always see
        // their selected class's details, not a blank panel.
        BroadcastProgressionPreview(ConfirmedClass);
        OnClassHovered(ConfirmedClass, GetDisplayDataForClass(ConfirmedClass));
    }
    // If no confirmed class yet, Blueprint may choose to clear the panel or
    // show a default "hover a class to preview" state  -  no event fired here.
}

EVClassType UVClassSelectWidget::GetSelectedClass(bool& bOutClassChosen) const
{
    if (!CachedCreationManager)
    {
        bOutClassChosen = false;
        return EVClassType::Ruinedge;
    }

    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();
    bOutClassChosen = D.bClassChosen;
    return D.ChosenClass;
}

UVClassDisplayData* UVClassSelectWidget::GetDisplayDataForClass(EVClassType Class) const
{
    // Cast the enum to uint8 to match the TMap key type.
    const uint8 Key = static_cast<uint8>(Class);

    const TObjectPtr<UVClassDisplayData>* Found = ClassDisplayDataAssets.Find(Key);

    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VClassSelectWidget::GetDisplayDataForClass  -  no asset assigned for "
                    "class %d. Assign it in BP_VClassSelectWidget's ClassDisplayDataAssets map."),
               static_cast<int32>(Class));
        return nullptr;
    }

    return Found->Get();
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVClassSelectWidget::BroadcastProgressionPreview(EVClassType Class)
{
    UVClassDisplayData* Data = GetDisplayDataForClass(Class);

    if (!Data)
    {
        // Cannot populate the panel without data  -  Blueprint should show a loading
        // or empty state when this event is not fired.
        return;
    }

    // Fire the preview event with all milestone text fields and the exact level
    // constants from VGameConstants (no magic numbers).
    OnProgressionPreviewReady(
        Data,
        Data->MasteryStatDisplayName,
        Data->SignatureSkillName,
        ValdruunConstants::SignatureSkillMinLevel,      // 16
        Data->ForbiddenTechniqueName,
        ValdruunConstants::ForbiddenTechniqueMinLevel,  // 25
        Data->ForbiddenTechniqueHint);
}
