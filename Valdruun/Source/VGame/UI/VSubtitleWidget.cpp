#include "VSubtitleWidget.h"

// VPlayerController for OnInputContextChanged delegate
#include "Input/VPlayerController.h"

// GameInstance and settings access
#include "VValdruunGameInstance.h"

// Save types for reading FVSettingsSaveData::bSubtitlesEnabled
#include "Save/VValdruunSaveGame.h"

// Gameplay statics for GetGameInstance / GetPlayerController
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVSubtitleWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Bind to VPlayerController::OnInputContextChanged so we can hide
    // subtitles when the player enters contexts where they aren't needed
    // (e.g. Combat has its own damage/skill text layer).
    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC))
        {
            VPC->OnInputContextChanged.AddDynamic(
                this, &UVSubtitleWidget::HandleInputContextChanged);
        }
    }
}

void UVSubtitleWidget::NativeDestruct()
{
    // Cancel any pending auto-hide timer before the widget is destroyed.
    // Without this, the timer callback fires into a dead UObject.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoHideTimerHandle);
    }

    // Remove delegate binding.
    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC))
        {
            VPC->OnInputContextChanged.RemoveDynamic(
                this, &UVSubtitleWidget::HandleInputContextChanged);
        }
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// PUBLIC API
// ─────────────────────────────────────────────────────────────────────────────

void UVSubtitleWidget::ShowSubtitle(const FText& SubtitleText,
                                    float         Duration,
                                    EVSubtitleSource Source)
{
    // Respect the player's subtitle setting — silent no-op if disabled.
    if (!AreSubtitlesEnabled())
    {
        return;
    }

    // Cancel any in-flight auto-hide timer from the previous subtitle.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoHideTimerHandle);
    }

    bSubtitleVisible = true;
    CurrentSource    = Source;

    // Notify Blueprint to animate the panel in and set the text widget.
    OnSubtitleShown(SubtitleText, Source);

    // If Duration > 0, schedule an auto-hide after that many seconds.
    // Duration == 0 means "wait for an explicit HideSubtitle() call"
    // (used for dialogue lines that wait for player input to advance).
    if (Duration > 0.0f && GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            AutoHideTimerHandle,
            this,
            &UVSubtitleWidget::HandleAutoHideTimer,
            Duration,
            /*bLoop=*/false);
    }
}

void UVSubtitleWidget::HideSubtitle()
{
    if (!bSubtitleVisible)
    {
        // Nothing to hide — guard against redundant calls.
        return;
    }

    ExecuteHide();
}

void UVSubtitleWidget::SyncWithDialogueLine(const FText& LineText, float LineDuration)
{
    // Helper called by VDialogueManager when a new dialogue line begins.
    // Uses Dialogue as the source tag so Blueprint can style accordingly
    // (e.g. show speaker name, apply dialogue-specific font).
    ShowSubtitle(LineText, LineDuration, EVSubtitleSource::Dialogue);
}

bool UVSubtitleWidget::AreSubtitlesEnabled() const
{
    // Read the subtitle enabled flag from the player's settings save.
    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
    {
        if (UVValdruunGameInstance* VGI = Cast<UVValdruunGameInstance>(GI))
        {
            // GetCurrentSettings() returns FVSettingsSaveData by value.
            return VGI->GetCurrentSettings().bSubtitlesEnabled;
        }
    }

    // Default to enabled if settings aren't loaded yet (safe fallback).
    return true;
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVSubtitleWidget::HandleInputContextChanged(EVInputContext OldContext,
                                                 EVInputContext NewContext)
{
    // Hide subtitles when entering Combat — battle has its own text overlay.
    // Keep them alive in Menu (player may have opened a menu mid-cutscene)
    // and in Cutscene/Exploration where dialogue and cinematics play.
    if (NewContext == EVInputContext::Combat)
    {
        HideSubtitle();
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVSubtitleWidget::ExecuteHide()
{
    // Cancel the auto-hide timer (no-op if it already fired or was never set).
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(AutoHideTimerHandle);
    }

    bSubtitleVisible = false;
    CurrentSource    = EVSubtitleSource::None;

    // Notify Blueprint to animate the panel out.
    OnSubtitleHidden();
}

void UVSubtitleWidget::HandleAutoHideTimer()
{
    // The timer fired — time for this subtitle line has elapsed.
    // ExecuteHide() clears the timer handle (safe to call even if already cleared).
    ExecuteHide();
}
