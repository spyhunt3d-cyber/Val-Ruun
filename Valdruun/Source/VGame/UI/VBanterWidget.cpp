// VBanterWidget.cpp
// Speech bubble widget for companion banter lines.
//
// Phase 74 — Combat Banter & World Reactivity

#include "UI/VBanterWidget.h"
#include "Companions/VBanterManager.h"   // DismissBanter()
#include "VGameConstants.h"              // BanterDisplaySeconds
#include "Engine/GameInstance.h"

// ── UUserWidget interface ─────────────────────────────────────────────────────

void UVBanterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Guard: zero overhead when no line is being shown.
    // This replaces a SetCanTick(bool) approach — simpler and no UE5 API risk.
    if (!bIsShowing)
    {
        return;
    }

    // Count up elapsed time and auto-dismiss when the display duration is reached.
    ElapsedDisplayTime += InDeltaTime;
    if (ElapsedDisplayTime >= ValdruunConstants::BanterDisplaySeconds)
    {
        ExecuteDismiss();
    }
}

// ── Public entry points ───────────────────────────────────────────────────────

void UVBanterWidget::ShowBanter(const FVBanterLine& Line)
{
    // Store the new line and reset the display timer.
    // If a previous line was showing, it is replaced immediately — VBanterManager's
    // queue ensures the previous line was already dismissed before this fires.
    CurrentLine        = Line;
    bIsShowing         = true;
    ElapsedDisplayTime = 0.0f;

    // Determine if we have a voice line to play.
    const bool bHasVoiceLine = !Line.VoiceLineID.IsNone();

    // Notify Blueprint to animate the portrait and text in.
    OnBanterShown(Line, bHasVoiceLine);

    // If this line has audio, fire the voice line request immediately.
    // Blueprint routes this to VAudioManager.
    if (bHasVoiceLine)
    {
        OnVoiceLineRequested(Line.VoiceLineID, Line.SpeakerID);
    }
}

void UVBanterWidget::ManualDismiss()
{
    if (!bIsShowing)
    {
        return; // Nothing showing — silent no-op
    }

    ExecuteDismiss();
}

// ── Queries ───────────────────────────────────────────────────────────────────

float UVBanterWidget::GetDismissProgress() const
{
    if (!bIsShowing || ValdruunConstants::BanterDisplaySeconds <= 0.0f)
    {
        return 0.0f;
    }

    // Clamp to [0,1] — ElapsedDisplayTime can briefly exceed BanterDisplaySeconds
    // before ExecuteDismiss is called on the next tick.
    return FMath::Clamp(ElapsedDisplayTime / ValdruunConstants::BanterDisplaySeconds, 0.0f, 1.0f);
}

// ── Internal ──────────────────────────────────────────────────────────────────

void UVBanterWidget::ExecuteDismiss()
{
    // Clear state first so any re-entrant calls are no-ops.
    bIsShowing         = false;
    ElapsedDisplayTime = 0.0f;

    // Notify Blueprint to animate the widget out.
    // Blueprint must call RemoveFromParent() after the exit animation completes.
    OnBanterDismissed();

    // Tell VBanterManager the line has been dismissed. This clears the active
    // state and fires TryDequeueNext() to process any buffered lines.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVBanterManager* Mgr = GI->GetSubsystem<UVBanterManager>())
        {
            Mgr->DismissBanter();
        }
    }
}
