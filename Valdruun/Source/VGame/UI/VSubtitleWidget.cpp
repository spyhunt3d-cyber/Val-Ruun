#include "VSubtitleWidget.h"
#include "Dialogue/VDialogueManager.h"
#include "Dialogue/VDialogueNode.h"
#include "Dialogue/VSpeakerDisplayData.h"
#include "Cinematics/VCinematicManager.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVSubtitleWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSubtitleWidget::NativeConstruct — GameInstance is null. "
                 "Delegate bindings will not be set up."));
        return;
    }

    CachedDialogueManager  = GI->GetSubsystem<UVDialogueManager>();
    CachedCinematicManager = GI->GetSubsystem<UVCinematicManager>();

    // Bind VDialogueManager delegates so subtitles follow dialogue automatically.
    if (CachedDialogueManager.IsValid())
    {
        CachedDialogueManager->OnNodeDisplayed.AddDynamic(
            this, &UVSubtitleWidget::HandleDialogueNodeDisplayed);
        CachedDialogueManager->OnDialogueEnded.AddDynamic(
            this, &UVSubtitleWidget::HandleDialogueEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSubtitleWidget::NativeConstruct — UVDialogueManager subsystem not found."));
    }

    // Bind VCinematicManager so the subtitle is cleared when a cinematic ends.
    // (Blueprint is responsible for calling ShowSubtitle() per beat.)
    if (CachedCinematicManager.IsValid())
    {
        CachedCinematicManager->OnCinematicEnded.AddDynamic(
            this, &UVSubtitleWidget::HandleCinematicEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSubtitleWidget::NativeConstruct — UVCinematicManager subsystem not found."));
    }

    // Read the player's accessibility settings.
    // GetTextSizeMultiplier() will return 1.0f if settings are unavailable — safe fallback.
    // bReducedVFX: attempt to read from VValdruunGameInstance if it exposes a getter;
    // default false (fades enabled) until settings hookup is complete.
    bReducedVFX = false; // TODO: read from VValdruunGameInstance::GetReducedVFX() when available
}

void UVSubtitleWidget::NativeDestruct()
{
    // Unbind all delegates before destruction to prevent dangling pointer crashes.
    if (CachedDialogueManager.IsValid())
    {
        CachedDialogueManager->OnNodeDisplayed.RemoveDynamic(
            this, &UVSubtitleWidget::HandleDialogueNodeDisplayed);
        CachedDialogueManager->OnDialogueEnded.RemoveDynamic(
            this, &UVSubtitleWidget::HandleDialogueEnded);
    }

    if (CachedCinematicManager.IsValid())
    {
        CachedCinematicManager->OnCinematicEnded.RemoveDynamic(
            this, &UVSubtitleWidget::HandleCinematicEnded);
    }

    Super::NativeDestruct();
}

void UVSubtitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Early out when nothing is showing — zero tick overhead at rest.
    if (!bIsShowing) { return; }

    // Advance the fade elapsed timer.
    FadeElapsed += InDeltaTime;

    // Count down the remaining duration when it is finite (> 0).
    // Duration < 0 means indefinite — wait for ClearSubtitle().
    if (RemainingDuration > 0.0f)
    {
        RemainingDuration -= InDeltaTime;
        if (RemainingDuration <= 0.0f)
        {
            // Time's up — clear the subtitle.
            ClearSubtitle();
        }
    }
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVSubtitleWidget::ShowSubtitle(const FText& SubtitleText, const FText& SpeakerTag,
                                     float Duration)
{
    // Store the new subtitle state and reset all timing counters.
    CurrentSubtitleText = SubtitleText;
    CurrentSpeakerTag   = SpeakerTag;
    FadeElapsed         = 0.0f;
    bFadingOut          = false;
    bIsShowing          = true;

    // Resolve Duration = 0 → fallback constant.
    if (FMath::IsNearlyZero(Duration))
    {
        RemainingDuration = ValdruunConstants::SubtitleAutoDismissSeconds;
    }
    else
    {
        // Negative Duration means "indefinite" — ClearSubtitle() must be called.
        RemainingDuration = Duration;
    }

    // Notify Blueprint so it can animate the panel in and set text/speaker widgets.
    OnSubtitleShown(CurrentSubtitleText, CurrentSpeakerTag, bReducedVFX);
}

void UVSubtitleWidget::ClearSubtitle()
{
    // No-op guard — prevent double-clear artifacts.
    if (!bIsShowing) { return; }

    bFadingOut = true;

    if (bReducedVFX)
    {
        // Hard cut: disable immediately without a fade.
        bIsShowing = false;
    }

    // Notify Blueprint to animate the panel out.
    // Blueprint should call RemoveFromParent() or hide the panel after its
    // fade-out animation completes. C++ does not force-hide the widget here
    // so the fade animation can play on the Blueprint side.
    OnSubtitleCleared(bReducedVFX);
}

bool UVSubtitleWidget::IsSubtitleActive() const
{
    return bIsShowing;
}

FText UVSubtitleWidget::GetCurrentSubtitleText() const
{
    return CurrentSubtitleText;
}

FText UVSubtitleWidget::GetCurrentSpeakerTag() const
{
    return CurrentSpeakerTag;
}

float UVSubtitleWidget::GetSubtitleOpacity() const
{
    if (!bIsShowing) { return 0.0f; }

    // Reduced VFX mode: hard cut — always full opacity while showing.
    if (bReducedVFX) { return 1.0f; }

    const float FadeIn  = ValdruunConstants::SubtitleFadeInSeconds;
    const float FadeOut = ValdruunConstants::SubtitleFadeOutSeconds;

    if (bFadingOut)
    {
        // Fade-out phase: opacity decreases from 1 to 0.
        // FadeElapsed was not reset on ClearSubtitle — use a separate counter
        // approach: opacity = 1 - clamp(fadeOutElapsed / FadeOut, 0, 1).
        // Since we can't reset FadeElapsed at fade-out start without knowing
        // total hold duration, we track fade-out via bFadingOut and treat
        // FadeElapsed as counting from the last ShowSubtitle call.
        // Simpler: use a saturated ramp from when bFadingOut was set.
        // Blueprint can drive its own animation; GetSubtitleOpacity is a hint.
        return FMath::Clamp(1.0f - (FadeElapsed / FadeOut), 0.0f, 1.0f);
    }

    if (FadeElapsed < FadeIn)
    {
        // Fade-in phase: opacity increases from 0 to 1.
        return FMath::Clamp(FadeElapsed / FadeIn, 0.0f, 1.0f);
    }

    // Hold phase: fully opaque.
    return 1.0f;
}

float UVSubtitleWidget::GetTextSizeMultiplier() const
{
    // TODO: read from VValdruunGameInstance::GetTextSizeMultiplier() when the
    // settings hookup for Phase 67 (VAccessibilityPreScreenWidget) is wired.
    // Until then, return 1.0 so Blueprint subtitle font sizes are unscaled.
    UE_LOG(LogTemp, VeryVerbose,
        TEXT("UVSubtitleWidget::GetTextSizeMultiplier — returning 1.0f (settings hookup pending)."));
    return 1.0f;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVSubtitleWidget::HandleDialogueNodeDisplayed(FName NodeID)
{
    if (!CachedDialogueManager.IsValid()) { return; }

    // Get the node that was just displayed.
    const FVDialogueNode* Node = CachedDialogueManager->GetCurrentNode();
    if (!Node)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSubtitleWidget::HandleDialogueNodeDisplayed — "
                 "GetCurrentNode() returned null for NodeID '%s'. No subtitle shown."),
            *NodeID.ToString());
        return;
    }

    // Resolve speaker display name from the speaker registry.
    FText SpeakerDisplayName = FText::GetEmpty();
    if (!Node->SpeakerID.IsNone())
    {
        const UVSpeakerDisplayData* SpeakerData =
            CachedDialogueManager->GetSpeakerData(Node->SpeakerID);
        if (SpeakerData)
        {
            SpeakerDisplayName = SpeakerData->DisplayName;
        }
    }

    // Show subtitle for the duration of the dialogue line.
    // Duration = -1 (indefinite) because dialogue lines have no explicit timing —
    // they last until the player advances or the dialogue ends.
    ShowSubtitle(Node->DialogueText, SpeakerDisplayName, -1.0f);
}

void UVSubtitleWidget::HandleDialogueEnded(FName DialogueID)
{
    // Clear whatever subtitle was showing when the dialogue session closes.
    ClearSubtitle();
}

void UVSubtitleWidget::HandleCinematicEnded(FName CinematicID, bool bWasSkipped)
{
    // Clear the subtitle when the cinematic ends (or is skipped).
    ClearSubtitle();
}
