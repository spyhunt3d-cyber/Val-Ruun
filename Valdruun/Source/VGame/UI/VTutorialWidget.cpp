#include "VTutorialWidget.h"

#include "VTutorialData.h"
#include "VGameConstants.h"


// =============================================================================
// DISPLAY
// =============================================================================

void UVTutorialWidget::ShowTutorial(UVTutorialData* TutorialData)
{
    if (!IsValid(TutorialData))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialWidget: ShowTutorial — null TutorialData passed. Ignored."));
        return;
    }

    if (bIsShowing)
    {
        // Queue the incoming tutorial for after the current one is dismissed.
        if (PendingQueue.Num() < ValdruunConstants::TutorialQueueMaxSize)
        {
            PendingQueue.Add(TutorialData);

            UE_LOG(LogTemp, Verbose,
                   TEXT("VTutorialWidget: '%s' queued (queue size now %d). "
                        "Waiting for current tutorial to be dismissed."),
                   *TutorialData->TutorialID.ToString(), PendingQueue.Num());
        }
        else
        {
            // Queue full — drop the entry rather than stalling gameplay.
            UE_LOG(LogTemp, Warning,
                   TEXT("VTutorialWidget: '%s' dropped — tutorial queue is full (%d/%d). "
                        "Consider reducing tutorial frequency or increasing TutorialQueueMaxSize."),
                   *TutorialData->TutorialID.ToString(),
                   PendingQueue.Num(), ValdruunConstants::TutorialQueueMaxSize);
        }
        return;
    }

    BeginShow(TutorialData);
}

void UVTutorialWidget::Dismiss()
{
    if (!bIsShowing)
    {
        // Nothing to dismiss — this is a safe no-op (e.g. Blueprint calls Dismiss
        // on a button press after the timer already fired it).
        return;
    }

    BeginDismiss();
}

void UVTutorialWidget::HoldCurrentHint()
{
    // Only meaningful for auto-dismissing Tier 2 entries.
    if (!bIsShowing || !bAutoDissmissActive)
    {
        return;
    }

    // Pause the auto-dismiss countdown indefinitely.
    // The timer variables are cleared but bIsShowing stays true.
    // Player must now press the dismiss button to close the hint.
    bAutoDissmissActive = false;
    AutoDismissElapsed  = 0.0f;

    UE_LOG(LogTemp, Verbose,
           TEXT("VTutorialWidget: Auto-dismiss paused for '%s'. Player held the hint."),
           *GetCurrentTitle().ToString());
}


// =============================================================================
// QUERIES
// =============================================================================

FText UVTutorialWidget::GetCurrentTitle() const
{
    if (!IsValid(CurrentTutorial))
    {
        return FText::GetEmpty();
    }

    return CurrentTutorial->Title;
}

FText UVTutorialWidget::GetCurrentBodyText() const
{
    if (!IsValid(CurrentTutorial))
    {
        return FText::GetEmpty();
    }

    return CurrentTutorial->BodyText;
}

bool UVTutorialWidget::IsAutoDissmiss() const
{
    // Tier 1 entries are never auto-dismissed (must be manually confirmed).
    // Tier 2 entries auto-dismiss unless the player paused the timer.
    if (!IsValid(CurrentTutorial))
    {
        return false;
    }

    if (CurrentTutorial->Tier == EVTutorialTier::Tier1_Forced)
    {
        return false;
    }

    // Auto-dismiss flag is set in BeginShow and cleared by HoldCurrentHint().
    return bAutoDissmissActive;
}

float UVTutorialWidget::GetAutoDismissProgress() const
{
    if (!bIsShowing || !bAutoDissmissActive || !IsValid(CurrentTutorial))
    {
        return 0.0f;
    }

    const float Duration = CurrentTutorial->AutoDismissSeconds;
    if (Duration <= 0.0f)
    {
        return 0.0f;
    }

    // Returns 1.0 at the start of the display and counts down toward 0.0.
    // Blueprint drives a progress bar with this — starts full, drains to empty.
    const float Remaining = Duration - AutoDismissElapsed;
    return FMath::Clamp(Remaining / Duration, 0.0f, 1.0f);
}


// =============================================================================
// TICK
// =============================================================================

void UVTutorialWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bIsShowing || !bAutoDissmissActive)
    {
        return;
    }

    AutoDismissElapsed += InDeltaTime;

    // Auto-dismiss once the countdown expires.
    if (AutoDismissElapsed >= CurrentTutorial->AutoDismissSeconds)
    {
        BeginDismiss();
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVTutorialWidget::BeginShow(UVTutorialData* Data)
{
    // Data must be valid — callers (ShowTutorial, BeginDismiss) already checked.
    CurrentTutorial    = Data;
    bIsShowing         = true;
    AutoDismissElapsed = 0.0f;

    // Auto-dismiss only for Tier 2 entries with a positive duration.
    bAutoDissmissActive = (Data->Tier == EVTutorialTier::Tier2_Contextual)
                          && (Data->AutoDismissSeconds > 0.0f);

    // Fire the Blueprint event so the widget can animate the toast card in.
    OnTutorialShown(Data, bAutoDissmissActive);
}

void UVTutorialWidget::BeginDismiss()
{
    // Clear auto-dismiss state.
    bAutoDissmissActive = false;
    AutoDismissElapsed  = 0.0f;
    bIsShowing          = false;
    CurrentTutorial     = nullptr;

    // Notify Blueprint to animate the card out.
    OnTutorialDismissed();

    // If more tutorials are waiting, show the next one now.
    // A brief gap is natural because Blueprint's out-animation takes a frame or two
    // before another call to ShowTutorial() would be visible.
    if (PendingQueue.Num() > 0)
    {
        UVTutorialData* Next = PendingQueue[0];
        PendingQueue.RemoveAt(0);

        if (IsValid(Next))
        {
            // Show immediately — the animation gap handles the visual pause.
            BeginShow(Next);
        }
    }
}
