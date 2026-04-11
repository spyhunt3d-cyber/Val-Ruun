#include "UI/VGameOverWidget.h"
#include "VGameFlowManager.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGameOverWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Only three phases are timer-driven. OptionsVisible waits for input; others are passive.
    switch (CurrentPhase)
    {
        case EVGameOverPhase::FadeIn:    TickFadeIn(InDeltaTime);    break;
        case EVGameOverPhase::Hold:      TickHold(InDeltaTime);      break;
        case EVGameOverPhase::FadingOut: TickFadingOut(InDeltaTime); break;
        default: break;
    }
}


// =============================================================================
// ENTRY POINT
// =============================================================================

void UVGameOverWidget::HandleGameOverTriggered(bool bAutoRevive)
{
    // Easy difficulty: the protagonist auto-revives in combat — this screen is never shown.
    if (bAutoRevive)
    {
        UE_LOG(LogTemp, Log, TEXT("VGameOverWidget: bAutoRevive=true (Woven Path). Widget suppressed."));
        return;
    }

    // Guard against triggering while already running — this should not happen in
    // normal gameplay (the HUD should only create this widget once per wipe), but
    // a double-fire from the delegate would create a confusing state otherwise.
    if (CurrentPhase != EVGameOverPhase::Idle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGameOverWidget: HandleGameOverTriggered called while already in phase %d. Ignored."),
            static_cast<int32>(CurrentPhase));
        return;
    }

    SetPhase(EVGameOverPhase::FadeIn);
}


// =============================================================================
// PLAYER ACTIONS
// =============================================================================

void UVGameOverWidget::NotifyTryAgainPressed()
{
    // Button inputs are only valid during OptionsVisible.
    if (CurrentPhase != EVGameOverPhase::OptionsVisible)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGameOverWidget: NotifyTryAgainPressed called outside OptionsVisible phase. Ignored."));
        return;
    }

    // bChoiceMade prevents a second press (or simultaneous presses on both buttons)
    // from overwriting the first choice or firing two VGameFlowManager calls.
    if (bChoiceMade)
    {
        return;
    }

    bChoiceMade     = true;
    bChoiceTryAgain = true;
    SetPhase(EVGameOverPhase::FadingOut);
}

void UVGameOverWidget::NotifyReturnToLastSavePressed()
{
    if (CurrentPhase != EVGameOverPhase::OptionsVisible)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGameOverWidget: NotifyReturnToLastSavePressed called outside OptionsVisible phase. Ignored."));
        return;
    }

    if (bChoiceMade)
    {
        return;
    }

    bChoiceMade     = true;
    bChoiceTryAgain = false;  // false = call NotifyGameOverReturnToInn()
    SetPhase(EVGameOverPhase::FadingOut);
}


// =============================================================================
// QUERIES
// =============================================================================

float UVGameOverWidget::GetOverlayAlpha() const
{
    using namespace ValdruunConstants;

    switch (CurrentPhase)
    {
        case EVGameOverPhase::Idle:
            return 0.0f;

        case EVGameOverPhase::FadeIn:
            // Ramp 0→1 over GameOverFadeInSeconds (0.6s).
            return FMath::Clamp(PhaseTimer / GameOverFadeInSeconds, 0.0f, 1.0f);

        case EVGameOverPhase::Hold:
        case EVGameOverPhase::OptionsVisible:
            // Screen is fully opaque during the hold and options phases.
            return 1.0f;

        case EVGameOverPhase::FadingOut:
            // Ramp 1→0 over GameOverFadeInSeconds (reused for visual symmetry).
            return FMath::Clamp(1.0f - (PhaseTimer / GameOverFadeInSeconds), 0.0f, 1.0f);

        case EVGameOverPhase::Complete:
            return 0.0f;

        default:
            return 0.0f;
    }
}

float UVGameOverWidget::GetHoldProgress() const
{
    using namespace ValdruunConstants;

    if (CurrentPhase == EVGameOverPhase::Hold)
    {
        return FMath::Clamp(PhaseTimer / GameOverOptionsDelaySeconds, 0.0f, 1.0f);
    }

    // All phases after Hold are treated as complete (progress = 1.0).
    if (CurrentPhase == EVGameOverPhase::OptionsVisible
        || CurrentPhase == EVGameOverPhase::FadingOut
        || CurrentPhase == EVGameOverPhase::Complete)
    {
        return 1.0f;
    }

    return 0.0f;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVGameOverWidget::SetPhase(EVGameOverPhase NewPhase)
{
    // Reset the per-phase timer every time we transition.
    // Never assign CurrentPhase directly elsewhere — always call SetPhase().
    CurrentPhase = NewPhase;
    PhaseTimer   = 0.0f;

    // Notify Blueprint so it can respond visually (animations, audio, visibility).
    OnPhaseChanged(NewPhase);
}

void UVGameOverWidget::TickFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverFadeInSeconds)
    {
        SetPhase(EVGameOverPhase::Hold);
    }
}

void UVGameOverWidget::TickHold(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverOptionsDelaySeconds)
    {
        // The 2-second delay has elapsed — make the option buttons interactive.
        SetPhase(EVGameOverPhase::OptionsVisible);
    }
}

void UVGameOverWidget::TickFadingOut(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverFadeInSeconds)
    {
        // Fire the load call BEFORE setting Complete, so Blueprint's OnPhaseChanged(Complete)
        // handler (which calls RemoveFromParent) doesn't destroy us before the call goes through.
        ExecutePlayerChoice();
        SetPhase(EVGameOverPhase::Complete);
    }
}

void UVGameOverWidget::ExecutePlayerChoice()
{
    // GetGameInstance() is always available on a live UserWidget — defensive check anyway.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGameOverWidget::ExecutePlayerChoice — no GameInstance. Cannot fire VGameFlowManager call."));
        return;
    }

    UVGameFlowManager* Flow = GI->GetSubsystem<UVGameFlowManager>();
    if (!Flow)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VGameOverWidget::ExecutePlayerChoice — VGameFlowManager subsystem not found."));
        return;
    }

    if (bChoiceTryAgain)
    {
        // "Try Again" — reload the most recent auto-save slot.
        Flow->NotifyGameOverRetry();
    }
    else
    {
        // "Return to Last Save" — reload auto-save, and on Hard also warp to last inn.
        Flow->NotifyGameOverReturnToInn();
    }
}
