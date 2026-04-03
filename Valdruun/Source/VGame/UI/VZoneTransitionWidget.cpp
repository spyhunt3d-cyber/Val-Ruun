#include "UI/VZoneTransitionWidget.h"
#include "VGameConstants.h"     // ZoneTransitionFadeOutSeconds, TextHoldSeconds, FadeInSeconds


// =============================================================================
// UUserWidget LIFECYCLE
// =============================================================================

void UVZoneTransitionWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Reset all animation state so the widget starts fully transparent and idle.
    // The widget sits in the viewport invisibly until BeginFadeOut() is called.
    CurrentPhase       = EVZoneTransitionPhase::Idle;
    FadeAlpha          = 0.0f;
    PhaseTimer         = 0.0f;
    TextDisplayElapsed = 0.0f;
    bFadeInRequested   = false;
    bShowLoadingIndicator = false;
}

void UVZoneTransitionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Dispatch to the appropriate per-phase tick function.
    // Idle and Complete phases do nothing  -  the widget is either waiting for
    // BeginFadeOut() or waiting for Blueprint to call RemoveFromParent().
    switch (CurrentPhase)
    {
        case EVZoneTransitionPhase::FadeOut:
            TickFadeOut(InDeltaTime);
            break;

        case EVZoneTransitionPhase::TextDisplay:
            TickTextDisplay(InDeltaTime);
            break;

        case EVZoneTransitionPhase::FadeIn:
            TickFadeIn(InDeltaTime);
            break;

        case EVZoneTransitionPhase::Idle:
        case EVZoneTransitionPhase::Complete:
        default:
            // Nothing to do  -  NativeTick is still called because the widget is
            // in the viewport, but we have no animation to advance.
            break;
    }
}


// =============================================================================
// DISPLAY DATA
// =============================================================================

void UVZoneTransitionWidget::PopulateDisplayData(FText InZoneName,
                                                  UVKingdomDisplayData* InKingdomData,
                                                  bool bInShowLoadingIcon)
{
    // Store all display data so Blueprint can read it via the Pure getters
    // (GetZoneName, GetKingdomDisplayData, ShouldShowLoadingIndicator)
    // once the TextDisplay phase begins and the screen is fully black.
    CachedZoneName       = InZoneName;
    CachedKingdomData    = InKingdomData;
    bShowLoadingIndicator = bInShowLoadingIcon;

    if (InKingdomData)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneTransitionWidget: Display data set  -  Zone: '%s', Kingdom: '%s'."),
            *InZoneName.ToString(),
            *InKingdomData->GetName());
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneTransitionWidget: Display data set  -  Zone: '%s', no kingdom data (generic art)."),
            *InZoneName.ToString());
    }
}

void UVZoneTransitionWidget::SetLoadingIndicatorVisible(bool bVisible)
{
    // Allow Blueprint to update the loading indicator state mid-transition,
    // e.g. when streaming finishes faster than expected and we want to hide
    // the spinner before BeginFadeIn() is called.
    bShowLoadingIndicator = bVisible;
}


// =============================================================================
// PHASE CONTROL
// =============================================================================

void UVZoneTransitionWidget::BeginFadeOut()
{
    // Guard: only start if we're currently idle.
    if (CurrentPhase != EVZoneTransitionPhase::Idle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneTransitionWidget: BeginFadeOut() called while not in Idle phase "
                 "(currently in phase %d). Ignored."),
            static_cast<int32>(CurrentPhase));
        return;
    }

    // Start with the screen fully transparent  -  FadeAlpha will increase to 1.0
    // over ZoneTransitionFadeOutSeconds.
    FadeAlpha = 0.0f;
    SetPhase(EVZoneTransitionPhase::FadeOut);

    UE_LOG(LogTemp, Log,
        TEXT("VZoneTransitionWidget: Fade-out started (%.2fs duration)."),
        ValdruunConstants::ZoneTransitionFadeOutSeconds);
}

void UVZoneTransitionWidget::BeginFadeIn()
{
    // This can be called from Blueprint during TextDisplay (common case) or
    // even before TextDisplay has started if the level loaded very fast.
    // The bFadeInRequested flag handles the case where the minimum hold time
    // hasn't elapsed yet  -  TickTextDisplay will pick it up.

    if (CurrentPhase == EVZoneTransitionPhase::TextDisplay)
    {
        // Still in the hold phase. Record the request  -  TickTextDisplay will
        // start the fade-in once the minimum hold time has elapsed.
        bFadeInRequested = true;
        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneTransitionWidget: Fade-in requested during TextDisplay phase. "
                 "Will start after minimum hold (%.2fs elapsed of %.2fs required)."),
            TextDisplayElapsed,
            ValdruunConstants::ZoneTransitionTextHoldSeconds);
    }
    else if (CurrentPhase == EVZoneTransitionPhase::FadeOut)
    {
        // Level loaded extremely fast  -  before FadeOut even finished.
        // Queue the request so TickTextDisplay handles it when we enter TextDisplay.
        bFadeInRequested = true;
        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneTransitionWidget: Fade-in requested during FadeOut phase  -  will apply after TextDisplay hold."));
    }
    else if (CurrentPhase == EVZoneTransitionPhase::Idle)
    {
        // Called before BeginFadeOut()  -  probably a Blueprint sequencing error.
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneTransitionWidget: BeginFadeIn() called before BeginFadeOut(). "
                 "Call BeginFadeOut() first."));
    }
    else if (CurrentPhase == EVZoneTransitionPhase::FadeIn ||
             CurrentPhase == EVZoneTransitionPhase::Complete)
    {
        // Already fading in or done  -  nothing to do.
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneTransitionWidget: BeginFadeIn() called while already fading in or complete. Ignored."));
    }
}


// =============================================================================
// QUERIES
// =============================================================================

float UVZoneTransitionWidget::GetTextDisplayProgress() const
{
    if (CurrentPhase != EVZoneTransitionPhase::TextDisplay)
    {
        // Only meaningful during the TextDisplay phase.
        // Return 0.0 if not there yet, 1.0 if we've passed it.
        return (CurrentPhase == EVZoneTransitionPhase::FadeIn ||
                CurrentPhase == EVZoneTransitionPhase::Complete) ? 1.0f : 0.0f;
    }

    const float HoldTime = ValdruunConstants::ZoneTransitionTextHoldSeconds;
    if (HoldTime <= 0.0f)
    {
        return 1.0f;  // Zero hold time  -  immediately complete.
    }

    // Normalize elapsed time within the hold phase: 0.0 = just started, 1.0 = done.
    return FMath::Clamp(TextDisplayElapsed / HoldTime, 0.0f, 1.0f);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVZoneTransitionWidget::SetPhase(EVZoneTransitionPhase NewPhase)
{
    if (NewPhase == CurrentPhase)
    {
        return; // No-op if already in this phase.
    }

    CurrentPhase = NewPhase;
    PhaseTimer   = 0.0f;

    // TextDisplayElapsed is reset when entering TextDisplay so GetTextDisplayProgress()
    // starts from 0.0 again.
    if (NewPhase == EVZoneTransitionPhase::TextDisplay)
    {
        TextDisplayElapsed = 0.0f;
    }

    // Notify Blueprint  -  it can play per-phase animations (e.g. kingdom crest
    // entrance animation at TextDisplay start, fade text out at FadeIn start).
    OnPhaseChanged(NewPhase);
}

void UVZoneTransitionWidget::TickFadeOut(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float FadeOutDuration = ValdruunConstants::ZoneTransitionFadeOutSeconds;

    // Alpha goes linearly from 0.0 to 1.0 over the full FadeOut duration.
    // Clamp so we don't overshoot due to uneven frame timing.
    FadeAlpha = FMath::Clamp(PhaseTimer / FadeOutDuration, 0.0f, 1.0f);

    // When the fade-out is complete, enter the TextDisplay hold phase.
    if (PhaseTimer >= FadeOutDuration)
    {
        FadeAlpha = 1.0f;   // Ensure we end at exactly full black.
        SetPhase(EVZoneTransitionPhase::TextDisplay);

        // Notify Blueprint that the screen is now fully black.
        // Blueprint should trigger level streaming here if it hasn't already.
        OnScreenFullyBlack();
    }
}

void UVZoneTransitionWidget::TickTextDisplay(float DeltaTime)
{
    PhaseTimer         += DeltaTime;
    TextDisplayElapsed += DeltaTime;

    // Hold the screen fully black (FadeAlpha stays at 1.0 throughout this phase).
    FadeAlpha = 1.0f;

    // The minimum hold time ensures the player always has time to read the zone name,
    // even if BeginFadeIn() was called immediately by Blueprint (e.g. very fast loads).
    const float MinHoldTime = ValdruunConstants::ZoneTransitionTextHoldSeconds;
    const bool bMinHoldElapsed = (TextDisplayElapsed >= MinHoldTime);

    // Start the fade-in once: (a) the level has signaled it is ready (bFadeInRequested),
    // AND (b) the minimum text display hold time has passed.
    if (bFadeInRequested && bMinHoldElapsed)
    {
        bFadeInRequested = false;
        SetPhase(EVZoneTransitionPhase::FadeIn);
    }
}

void UVZoneTransitionWidget::TickFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float FadeInDuration = ValdruunConstants::ZoneTransitionFadeInSeconds;

    // Alpha goes linearly from 1.0 (fully black) to 0.0 (transparent) over the FadeIn duration.
    // PhaseTimer starts at 0 when this phase begins, so (1.0 - ratio) gives the correct direction.
    FadeAlpha = FMath::Clamp(1.0f - (PhaseTimer / FadeInDuration), 0.0f, 1.0f);

    // When the fade-in is complete, the transition is done.
    if (PhaseTimer >= FadeInDuration)
    {
        FadeAlpha = 0.0f;   // Ensure we end fully transparent.
        SetPhase(EVZoneTransitionPhase::Complete);

        // Notify Blueprint  -  it must call RemoveFromParent() to destroy this widget.
        OnTransitionComplete();
    }
}
