#include "VCutsceneWidget.h"

// UAudioComponent  -  for voiceover playback per panel.
#include "Components/AudioComponent.h"

// Kismet static library  -  for SpawnSound2D (non-positional, UI-style audio).
#include "Kismet/GameplayStatics.h"

// Constants  -  CinematicPanelFadeSeconds.
#include "VGameConstants.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogCutsceneWidget, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// UWUSERWIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Create the audio component for voiceover. We reuse a single component
    // across all panels, calling SetSound() + Play() for each.
    // It is attached to the world root (no spatial location  -  2D audio).
    VoiceAudioComponent = UGameplayStatics::CreateSound2D(
        this,
        nullptr,       // Sound asset is set per-panel, not here
        1.0f,          // Volume multiplier
        1.0f,          // Pitch multiplier
        0.0f,          // Start time
        nullptr,       // Attenuation settings (none  -  2D audio)
        false,         // bPersistAcrossLevelTransitions
        false          // bAutoDestroy  -  keep alive for reuse
    );

    if (VoiceAudioComponent)
    {
        // Bind the finished callback so we know when a voiceover clip ends.
        VoiceAudioComponent->OnAudioFinishedNative.AddUObject(
            this, &UVCutsceneWidget::OnVoiceAudioFinished);
    }
    else
    {
        UE_LOG(LogCutsceneWidget, Warning,
            TEXT("UVCutsceneWidget::NativeConstruct: Could not create Voice AudioComponent. "
                 "Voiceover playback will not work."));
    }

    // Reset panel state to defaults.
    ActiveCinematicData      = nullptr;
    CurrentPanelIndex        = -1;
    PanelDisplayElapsedSeconds = 0.0f;
    bPanelTimerActive        = false;
    bFadingToNextPanel       = false;
    FadeElapsedSeconds       = 0.0f;
    bVoiceAudioPlaying       = false;
}

void UVCutsceneWidget::NativeDestruct()
{
    // Stop any playing audio to prevent it from outliving the widget.
    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
    }

    // Clear state to prevent any tick logic from running during destruction.
    bPanelTimerActive  = false;
    bFadingToNextPanel = false;
    bVoiceAudioPlaying = false;
    ActiveCinematicData = nullptr;

    Super::NativeDestruct();
}

void UVCutsceneWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // ── Advance the cross-fade timer ─────────────────────────────────────────
    if (bFadingToNextPanel)
    {
        FadeElapsedSeconds += InDeltaTime;

        // CinematicPanelFadeSeconds is the cross-fade duration from art direction.
        if (FadeElapsedSeconds >= ValdruunConstants::CinematicPanelFadeSeconds)
        {
            // Fade complete  -  move to the next panel.
            bFadingToNextPanel = false;
            FadeElapsedSeconds = 0.0f;
            OnFadeComplete();
        }

        // While fading, don't also tick the panel display timer.
        return;
    }

    // ── Advance the panel display timer ──────────────────────────────────────
    if (!bPanelTimerActive || !ActiveCinematicData) return;
    if (!ActiveCinematicData->Panels.IsValidIndex(CurrentPanelIndex)) return;

    PanelDisplayElapsedSeconds += InDeltaTime;

    // Check if the panel is ready to advance (timer expired AND voice done).
    if (IsPanelReadyToAdvance())
    {
        bPanelTimerActive = false;
        AdvanceToNextPanel();
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// PUBLIC API
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneWidget::PlayPanels(UVCinematicData* CinematicData)
{
    if (!CinematicData)
    {
        UE_LOG(LogCutsceneWidget, Error,
            TEXT("UVCutsceneWidget::PlayPanels: CinematicData is null. Cannot play panels."));
        return;
    }

    if (CinematicData->Panels.Num() == 0)
    {
        UE_LOG(LogCutsceneWidget, Warning,
            TEXT("UVCutsceneWidget::PlayPanels: CinematicData '%s' has no panels. Nothing to display."),
            *CinematicData->CinematicID.ToString());
        return;
    }

    // Store the cinematic reference and reset to panel 0.
    ActiveCinematicData        = CinematicData;
    CurrentPanelIndex          = 0;
    PanelDisplayElapsedSeconds = 0.0f;
    FadeElapsedSeconds         = 0.0f;
    bFadingToNextPanel         = false;
    bVoiceAudioPlaying         = false;

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget::PlayPanels: Starting '%s'  -  %d panels."),
        *CinematicData->CinematicID.ToString(),
        CinematicData->Panels.Num());

    // Display the first panel immediately.
    DisplayCurrentPanel();
}

void UVCutsceneWidget::SkipToEnd()
{
    // Stop all timers and audio without advancing normally.
    bPanelTimerActive  = false;
    bFadingToNextPanel = false;
    bVoiceAudioPlaying = false;
    FadeElapsedSeconds = 0.0f;

    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        // Stop() does NOT fire OnAudioFinishedNative, so clearing bVoiceAudioPlaying
        // manually above is required (consistent with VDialogueWidget pattern).
        VoiceAudioComponent->Stop();
    }

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget::SkipToEnd: Panel sequence stopped at panel %d."),
        CurrentPanelIndex);
}

void UVCutsceneWidget::NotifyAllPanelsDisplayed()
{
    // Blueprint calls this after its closing animation finishes.
    // Broadcast the completion delegate so VCinematicManager can end the cinematic.
    OnPanelSequenceComplete.Broadcast();

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget::NotifyAllPanelsDisplayed: Sequence complete. Broadcasting OnPanelSequenceComplete."));
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneWidget::DisplayCurrentPanel()
{
    if (!ActiveCinematicData) return;
    if (!ActiveCinematicData->Panels.IsValidIndex(CurrentPanelIndex)) return;

    const FCinematicPanel& Panel = ActiveCinematicData->Panels[CurrentPanelIndex];

    // Reset the display timer for this panel.
    PanelDisplayElapsedSeconds = 0.0f;
    bPanelTimerActive          = true;

    // ── Voice audio ────────────────────────────────────────────────────────
    // Stop any previous voice first (handles edge cases from rapid transitions).
    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
    }

    if (Panel.VoiceAsset && VoiceAudioComponent)
    {
        VoiceAudioComponent->SetSound(Panel.VoiceAsset);
        VoiceAudioComponent->Play();
        bVoiceAudioPlaying = true;
    }
    else
    {
        // No voiceover for this panel  -  advance on DisplayDuration alone.
        bVoiceAudioPlaying = false;
    }

    // ── Determine Shadow Protagonist flag ──────────────────────────────────
    // The Shadow Protagonist appears in panels that show them in the world.
    // GDD § 6  -  Beat 5 (index 4) and Beat 6 (index 5) of the opening cinematic
    // depict the shadow figure. We identify the opening cinematic by ID.
    // Art direction § 5: "void-shape in the composition where they stand."
    const bool bShowShadowVoid =
        (ActiveCinematicData->CinematicID == FName("Opening"))
        && (CurrentPanelIndex >= 4);   // Beats 5 and 6 (0-based indices 4 and 5)

    // Fire the Blueprint event so it can display the image and subtitle.
    OnPanelDisplayed(Panel.PanelTexture, Panel.SubtitleText, bShowShadowVoid);

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget: Displaying panel %d (duration %.1fs, voice: %s, shadow: %s)."),
        CurrentPanelIndex,
        Panel.DisplayDuration,
        Panel.VoiceAsset ? TEXT("yes") : TEXT("no"),
        bShowShadowVoid   ? TEXT("yes") : TEXT("no"));
}

void UVCutsceneWidget::AdvanceToNextPanel()
{
    if (!ActiveCinematicData) return;

    // Notify the manager that this panel (beat) has finished.
    // VCinematicManager::HandlePanelAdvanced → NotifyBeatCompleted → flag + motif.
    OnPanelAdvanced.Broadcast(CurrentPanelIndex);

    // Trigger the cross-fade animation in Blueprint.
    // Blueprint runs the fade visually; we track the timer ourselves in NativeTick.
    OnFadeToNextPanel();
    bFadingToNextPanel = true;
    FadeElapsedSeconds = 0.0f;

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget: Panel %d complete. Starting %0.2fs cross-fade to panel %d."),
        CurrentPanelIndex,
        ValdruunConstants::CinematicPanelFadeSeconds,
        CurrentPanelIndex + 1);
}

void UVCutsceneWidget::OnFadeComplete()
{
    if (!ActiveCinematicData) return;

    // Move to the next panel index.
    CurrentPanelIndex++;

    if (ActiveCinematicData->Panels.IsValidIndex(CurrentPanelIndex))
    {
        // More panels to show  -  display the next one.
        DisplayCurrentPanel();
    }
    else
    {
        // All panels have been displayed. Fire the Blueprint closing event.
        // Blueprint does any final fade-to-black, then calls NotifyAllPanelsDisplayed().
        OnAllPanelsComplete();

        UE_LOG(LogCutsceneWidget, Log,
            TEXT("UVCutsceneWidget: All panels displayed. Waiting for Blueprint to call NotifyAllPanelsDisplayed."));
    }
}

void UVCutsceneWidget::OnVoiceAudioFinished(UAudioComponent* AudioComp)
{
    // Called naturally when the audio clip ends (not when Stop() is called).
    // Clearing this flag allows IsPanelReadyToAdvance() to return true
    // if the display timer has also expired.
    bVoiceAudioPlaying = false;

    UE_LOG(LogCutsceneWidget, Log,
        TEXT("UVCutsceneWidget: Voice audio for panel %d finished."),
        CurrentPanelIndex);
}

bool UVCutsceneWidget::IsPanelReadyToAdvance() const
{
    if (!ActiveCinematicData) return false;
    if (!ActiveCinematicData->Panels.IsValidIndex(CurrentPanelIndex)) return false;

    const FCinematicPanel& Panel = ActiveCinematicData->Panels[CurrentPanelIndex];

    // Condition 1: The panel's display timer must have expired.
    const bool bTimerDone = (PanelDisplayElapsedSeconds >= Panel.DisplayDuration);

    // Condition 2: Voice audio must be finished (or not present at all).
    // This prevents advancing mid-sentence if the narrator speaks for longer
    // than the DisplayDuration floor (e.g. a longer voiceover on a short beat).
    const bool bVoiceDone = !bVoiceAudioPlaying;

    return bTimerDone && bVoiceDone;
}
