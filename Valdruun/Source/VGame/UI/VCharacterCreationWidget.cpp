#include "VCharacterCreationWidget.h"

#include "VCharacterCreationManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCharacterCreationWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the creation manager  -  all navigation calls route through it.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VCharacterCreationWidget: VCharacterCreationManager not found. "
                    "Character creation UI will not function."));
        return;
    }

    // Bind to screen changes so we transition the right-panel sub-widget.
    CachedCreationManager->OnScreenChanged.AddDynamic(
        this, &UVCharacterCreationWidget::HandleScreenChanged);

    // Bind to completion so we close the widget when the flow finishes.
    CachedCreationManager->OnCreationComplete.AddDynamic(
        this, &UVCharacterCreationWidget::HandleCreationComplete);

    // Tell Blueprint to build and position all sub-widgets, then set initial state.
    OnCreationWidgetReady();
}

void UVCharacterCreationWidget::NativeDestruct()
{
    // Always unbind before destruction to prevent stale delegate callbacks.
    if (CachedCreationManager)
    {
        CachedCreationManager->OnScreenChanged.RemoveDynamic(
            this, &UVCharacterCreationWidget::HandleScreenChanged);

        CachedCreationManager->OnCreationComplete.RemoveDynamic(
            this, &UVCharacterCreationWidget::HandleCreationComplete);
    }

    Super::NativeDestruct();
}


// =============================================================================
// NAVIGATION
// =============================================================================

void UVCharacterCreationWidget::OnNextPressed()
{
    if (!CachedCreationManager)
    {
        return;
    }

    // The manager enforces CanProceedFromCurrentScreen() internally  -  no need
    // to duplicate that check here, but we log defensively for clarity.
    if (!CachedCreationManager->CanProceedFromCurrentScreen())
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VCharacterCreationWidget::OnNextPressed  -  cannot proceed from "
                    "current screen yet. Next button should be disabled."));
        return;
    }

    CachedCreationManager->AdvanceScreen();
}

void UVCharacterCreationWidget::OnBackPressed()
{
    if (!CachedCreationManager)
    {
        return;
    }

    // GoBackScreen() is a no-op on Screen 1  -  safe to call unconditionally.
    CachedCreationManager->GoBackScreen();
}

bool UVCharacterCreationWidget::CanProceedNow() const
{
    if (!CachedCreationManager)
    {
        return false;
    }

    return CachedCreationManager->CanProceedFromCurrentScreen();
}

bool UVCharacterCreationWidget::ShouldShowBackButton() const
{
    if (!CachedCreationManager)
    {
        return false;
    }

    // Back button is meaningless on Screen 1  -  there is no previous screen.
    return CachedCreationManager->GetCurrentScreen() != EVCreationScreen::Race;
}

EVCreationScreen UVCharacterCreationWidget::GetCurrentScreen() const
{
    if (!CachedCreationManager)
    {
        return EVCreationScreen::Race;
    }

    return CachedCreationManager->GetCurrentScreen();
}


// =============================================================================
// PRIVATE HANDLERS
// =============================================================================

void UVCharacterCreationWidget::HandleScreenChanged(EVCreationScreen NewScreen)
{
    // Relay the screen change to Blueprint so it animates the panel transition.
    OnScreenTransitioned(NewScreen);
}

void UVCharacterCreationWidget::HandleCreationComplete()
{
    // Relay completion to Blueprint so it plays the close animation and removes
    // the widget from the viewport. Blueprint also calls
    // VCreationPreviewWidget::TriggerShadowResolve() here.
    OnCreationFinished();
}
