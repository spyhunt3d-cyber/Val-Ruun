#include "UI/VAccessibilityPreScreenWidget.h"
#include "Core/VFirstBootManager.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// CONTROL
// =============================================================================

void UVAccessibilityPreScreenWidget::NotifyConfirmPressed()
{
    // Retrieve VFirstBootManager to commit the settings.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAccessibilityPreScreenWidget::NotifyConfirmPressed — no GameInstance available."));
        return;
    }

    UVFirstBootManager* FirstBoot = GI->GetSubsystem<UVFirstBootManager>();
    if (!FirstBoot)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAccessibilityPreScreenWidget::NotifyConfirmPressed — VFirstBootManager subsystem not found."));
        return;
    }

    // Write the player's accessibility choices to SaveSlot_Settings.
    // This also sets bIsFirstBoot=false so the pre-screen never re-appears.
    FirstBoot->NotifyAccessibilitySettingsConfirmed(
        SelectedTextSize,
        bSelectedSubtitlesEnabled,
        SelectedColorblindMode);

    // Signal Blueprint to close this widget and load the main menu.
    OnConfirmed();
}

void UVAccessibilityPreScreenWidget::NotifyTextSizeChanged(EVTextSize NewTextSize)
{
    SelectedTextSize = NewTextSize;

    // Fire the live-preview event so Blueprint can immediately apply the new text scale.
    OnSettingChanged();
}

void UVAccessibilityPreScreenWidget::NotifySubtitleToggled(bool bEnabled)
{
    bSelectedSubtitlesEnabled = bEnabled;
    OnSettingChanged();
}

void UVAccessibilityPreScreenWidget::NotifyColorblindModeChanged(EVColorblindMode NewMode)
{
    SelectedColorblindMode = NewMode;
    OnSettingChanged();
}
