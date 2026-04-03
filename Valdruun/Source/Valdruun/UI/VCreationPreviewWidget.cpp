#include "VCreationPreviewWidget.h"

#include "VCharacterCreationManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCreationPreviewWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the manager  -  it drives all draft changes during creation.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreationPreviewWidget: VCharacterCreationManager not found. "
                    "Preview will not update."));
        return;
    }

    // Bind to draft changes so we refresh every time the player makes a selection.
    CachedCreationManager->OnDraftUpdated.AddDynamic(
        this, &UVCreationPreviewWidget::HandleDraftUpdated);

    // Fire an initial refresh in case the widget opens during an active session.
    RefreshPreview();
}

void UVCreationPreviewWidget::NativeDestruct()
{
    // Always unbind before destruction  -  prevents stale callback crashes.
    if (CachedCreationManager)
    {
        CachedCreationManager->OnDraftUpdated.RemoveDynamic(
            this, &UVCreationPreviewWidget::HandleDraftUpdated);
    }

    Super::NativeDestruct();
}


// =============================================================================
// PREVIEW CONTROL
// =============================================================================

void UVCreationPreviewWidget::RefreshPreview()
{
    // Nothing to display if there is no active manager.
    if (!CachedCreationManager)
    {
        return;
    }

    // Pull the current draft and pass every field to Blueprint in one event.
    // Blueprint decides which fields are visible depending on which screens are complete.
    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();

    OnPreviewUpdated(
        D.PrimaryRace,
        D.HalfRaceVariant,
        D.CharacterName,
        D.ChosenClass,
        D.ChosenWeapon,
        D.OriginChoice,
        D.bRaceChosen,
        D.bClassChosen,
        D.bWeaponChosen);
}

void UVCreationPreviewWidget::SetHalfRaceVisible(bool bVisible)
{
    // This is a pure visibility toggle driven by screen progression.
    // The actual UMG visibility logic lives in Blueprint; this function is a
    // convenient BlueprintCallable entry point so C++ can call it if needed.
    // Blueprint binds OnScreenChanged and calls this when advancing past Screen 1.
    UE_LOG(LogTemp, Verbose,
           TEXT("VCreationPreviewWidget: SetHalfRaceVisible(%s)."),
           bVisible ? TEXT("true") : TEXT("false"));
}

void UVCreationPreviewWidget::TriggerShadowResolve()
{
    // Fire the shadow-resolve BlueprintImplementableEvent.
    // Blueprint drives the ShadowMPC material parameter from 1.0 (full shadow)
    // to 0.0 (full character) over ShadowResolutionDuration (0.4s / 12 frames).
    OnResolveShadow();
}


// =============================================================================
// PRIVATE HANDLERS
// =============================================================================

void UVCreationPreviewWidget::HandleDraftUpdated()
{
    // Delegate handler  -  relay to the public refresh function.
    RefreshPreview();
}
