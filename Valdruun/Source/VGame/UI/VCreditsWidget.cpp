#include "VCreditsWidget.h"

#include "VGameConstants.h"
#include "Audio/VSevenfoldTracker.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// KINGDOM ACCENT COLORS — Standard Ending background cycle
// =============================================================================

// One approximate accent color per kingdom (9 total).
// Brenden should update these to match finalized kingdom brand colors once the
// full art direction palette is locked in the editor.
const TArray<FLinearColor>& UVCreditsWidget::GetKingdomColors()
{
    static const TArray<FLinearColor> KingdomColors =
    {
        FLinearColor(0.35f, 0.60f, 0.90f, 1.0f),   // Rimvael   — ice blue
        FLinearColor(0.90f, 0.42f, 0.15f, 1.0f),   // Embralith — ember orange
        FLinearColor(0.15f, 0.55f, 0.75f, 1.0f),   // Marenfall — sea teal
        FLinearColor(0.65f, 0.48f, 0.28f, 1.0f),   // Stonarch  — earth brown
        FLinearColor(0.72f, 0.85f, 0.38f, 1.0f),   // Aetherholm— wind green
        FLinearColor(0.95f, 0.92f, 0.55f, 1.0f),   // Luminae   — golden light
        FLinearColor(0.30f, 0.15f, 0.50f, 1.0f),   // Umbrelith — shadow violet
        FLinearColor(0.55f, 0.20f, 0.20f, 1.0f),   // Feralmark — beast crimson
        FLinearColor(0.10f, 0.10f, 0.14f, 1.0f),   // Seraphveil — near-black void
    };
    return KingdomColors;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCreditsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Advance the phase timer and handle transitions.
    PhaseTimer += InDeltaTime;

    switch (CurrentPhase)
    {
        case EVCreditsPhase::FadeIn:
            TickFadeIn(InDeltaTime);
            break;

        case EVCreditsPhase::Scrolling:
            TickScrolling(InDeltaTime);
            break;

        case EVCreditsPhase::FadeOut:
            TickFadeOut(InDeltaTime);
            break;

        // PostCreditScene is entirely Blueprint-driven — C++ is idle.
        // Complete and Idle have no tick behavior.
        default:
            break;
    }
}


// =============================================================================
// CONTROL
// =============================================================================

void UVCreditsWidget::BeginCredits(bool bInTrueEnding)
{
    if (CurrentPhase != EVCreditsPhase::Idle)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: BeginCredits called while already playing. Ignored."));
        return;
    }

    bTrueEndingVariant = bInTrueEnding;
    bNote7Triggered    = false;
    SkipHoldAccumulator = 0.0f;

    UE_LOG(LogTemp, Log,
           TEXT("VCreditsWidget: Beginning %s credits."),
           bInTrueEnding ? TEXT("True Ending") : TEXT("Standard Ending"));

    // Trigger the Sevenfold Motif before the fade-in so the music starts
    // rising as the screen comes up.
    TriggerSevenfoldMotif();

    // Notify Blueprint so it can initialize scroll content from CreditsDataAsset
    // and choose the correct background/audio variant.
    OnCreditsStarted(bInTrueEnding);

    SetPhase(EVCreditsPhase::FadeIn);
}

void UVCreditsWidget::NotifySkipInputHeld(float DeltaTime)
{
    // Skip is only available during the Scrolling phase.
    if (CurrentPhase != EVCreditsPhase::Scrolling)
    {
        return;
    }

    SkipHoldAccumulator += DeltaTime;

    // Once the threshold is crossed, skip the credits scroll.
    if (SkipHoldAccumulator >= ValdruunConstants::CreditsSkipHoldSeconds)
    {
        UE_LOG(LogTemp, Log,
               TEXT("VCreditsWidget: Skip threshold reached — jumping to FadeOut."));

        SkipHoldAccumulator = 0.0f;
        SetPhase(EVCreditsPhase::FadeOut);
    }
}

void UVCreditsWidget::NotifySkipInputReleased()
{
    // Reset the accumulator — player must hold continuously to skip.
    SkipHoldAccumulator = 0.0f;
}

void UVCreditsWidget::TriggerTrueEndingNote7()
{
    // Only valid during the True Ending post-credits scene and only once.
    if (!bTrueEndingVariant || CurrentPhase != EVCreditsPhase::PostCreditScene)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: TriggerTrueEndingNote7 called outside PostCreditScene or in Standard Ending. Ignored."));
        return;
    }

    if (bNote7Triggered)
    {
        UE_LOG(LogTemp, VeryVerbose,
               TEXT("VCreditsWidget: TriggerTrueEndingNote7 already fired — guard triggered."));
        return;
    }

    bNote7Triggered = true;

    // Note 7 is triggered directly in Blueprint via the audio manager rather
    // than through VSevenfoldTracker here, because the tracker's TrueEnding scene
    // plays notes 1–6 at the start (via TriggerSevenfoldMotif). Blueprint must
    // call VAudioManager or the specific note 7 sound cue at the green root beat.
    // Log so the designer can confirm the beat timing in-editor.
    UE_LOG(LogTemp, Log,
           TEXT("VCreditsWidget: True Ending note 7 triggered — Blueprint should play the final resonance cue now."));
}

void UVCreditsWidget::NotifyNewGamePlusConfirmed()
{
    if (CurrentPhase != EVCreditsPhase::PostCreditScene)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: NotifyNewGamePlusConfirmed called outside PostCreditScene. Ignored."));
        return;
    }

    UE_LOG(LogTemp, Log,
           TEXT("VCreditsWidget: Player confirmed New Journey (NG+). Advancing to FadeOut."));

    // Blueprint has already called VGameFlowManager::StartCredits flow path
    // that leads to VNewGamePlusManager::StartNewGamePlus — here we just end the scene.
    SetPhase(EVCreditsPhase::FadeOut);
}

void UVCreditsWidget::NotifyPostCreditSceneComplete()
{
    if (CurrentPhase != EVCreditsPhase::PostCreditScene)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: NotifyPostCreditSceneComplete called outside PostCreditScene. Ignored."));
        return;
    }

    UE_LOG(LogTemp, Log,
           TEXT("VCreditsWidget: Post-credit scene complete. Advancing to FadeOut."));

    SetPhase(EVCreditsPhase::FadeOut);
}


// =============================================================================
// QUERIES
// =============================================================================

FLinearColor UVCreditsWidget::GetCurrentBackgroundColor() const
{
    // During FadeIn: always pure black (screen revealing from black).
    if (CurrentPhase == EVCreditsPhase::FadeIn || CurrentPhase == EVCreditsPhase::Idle)
    {
        return FLinearColor::Black;
    }

    // During FadeOut and PostCreditScene: hold the last scrolling color.
    // For PostCreditScene in True Ending, background is already gold.
    const float Progress = GetScrollProgress();

    if (bTrueEndingVariant)
    {
        return ComputeTrueEndingBackground(Progress);
    }
    else
    {
        return ComputeStandardBackground(Progress);
    }
}

float UVCreditsWidget::GetScrollProgress() const
{
    if (CurrentPhase == EVCreditsPhase::Idle || CurrentPhase == EVCreditsPhase::FadeIn)
    {
        return 0.0f;
    }

    // Once past Scrolling phase the scroll is considered complete.
    if (CurrentPhase == EVCreditsPhase::PostCreditScene
     || CurrentPhase == EVCreditsPhase::FadeOut
     || CurrentPhase == EVCreditsPhase::Complete)
    {
        return 1.0f;
    }

    // During Scrolling: progress is time elapsed vs total scroll duration.
    return FMath::Clamp(PhaseTimer / ValdruunConstants::CreditsScrollDurationSeconds, 0.0f, 1.0f);
}

float UVCreditsWidget::GetSkipHoldProgress() const
{
    if (CurrentPhase != EVCreditsPhase::Scrolling)
    {
        return 0.0f;
    }

    return FMath::Clamp(SkipHoldAccumulator / ValdruunConstants::CreditsSkipHoldSeconds, 0.0f, 1.0f);
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVCreditsWidget::SetPhase(EVCreditsPhase NewPhase)
{
    if (CurrentPhase == NewPhase)
    {
        return;
    }

    CurrentPhase = NewPhase;
    PhaseTimer   = 0.0f;

    OnPhaseChanged(NewPhase);
}

void UVCreditsWidget::TickFadeIn(float /*DeltaTime*/)
{
    // FadeIn lasts CreditsFadeInSeconds. Blueprint drives the alpha via GetScrollProgress
    // returning 0 during this phase — Blueprint should use a separate fade-in animation.
    // C++ just waits for the duration then kicks off Scrolling.
    if (PhaseTimer >= ValdruunConstants::CreditsFadeInSeconds)
    {
        SetPhase(EVCreditsPhase::Scrolling);
    }
}

void UVCreditsWidget::TickScrolling(float /*DeltaTime*/)
{
    // Advance until the full scroll duration has elapsed.
    if (PhaseTimer >= ValdruunConstants::CreditsScrollDurationSeconds)
    {
        // True Ending: go to post-credits scene.
        // Standard Ending: go directly to FadeOut.
        if (bTrueEndingVariant)
        {
            SetPhase(EVCreditsPhase::PostCreditScene);
            OnPostCreditSceneBegin();
        }
        else
        {
            SetPhase(EVCreditsPhase::FadeOut);
        }
    }
}

void UVCreditsWidget::TickFadeOut(float /*DeltaTime*/)
{
    if (PhaseTimer >= ValdruunConstants::CreditsFadeOutSeconds)
    {
        SetPhase(EVCreditsPhase::Complete);

        // Notify Blueprint — Blueprint must call VGameFlowManager::OnCreditsComplete().
        OnCreditsComplete();
    }
}

void UVCreditsWidget::TriggerSevenfoldMotif()
{
    // Look up VSevenfoldTracker and fire the appropriate motif scene.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: TriggerSevenfoldMotif — no GameInstance. Motif not triggered."));
        return;
    }

    UVSevenfoldTracker* Tracker = GI->GetSubsystem<UVSevenfoldTracker>();
    if (!Tracker)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VCreditsWidget: TriggerSevenfoldMotif — VSevenfoldTracker not found. Motif not triggered."));
        return;
    }

    // Standard Ending: notes 1–6 only (FinaleAnnouncement withholds note 7).
    // True Ending:     full sequence notes 1–7 (TrueEnding — note 7 still
    //                  withheld here; Blueprint calls TriggerTrueEndingNote7 for it).
    const EVMotifScene MotifScene = bTrueEndingVariant
        ? EVMotifScene::TrueEnding
        : EVMotifScene::FinaleAnnouncement;

    Tracker->NotifyMotifAppearance(MotifScene);
}

FLinearColor UVCreditsWidget::ComputeStandardBackground(float ScrollProgress) const
{
    const TArray<FLinearColor>& Colors = GetKingdomColors();
    if (Colors.IsEmpty())
    {
        return FLinearColor::Black;
    }

    // Map scroll progress [0,1] to a position across all 9 kingdom colors.
    // Each kingdom occupies an equal fraction of the total scroll time.
    const float TotalColors  = static_cast<float>(Colors.Num());
    const float ColorPos     = ScrollProgress * TotalColors;
    const int32 ColorIndexA  = FMath::FloorToInt(ColorPos) % Colors.Num();
    const int32 ColorIndexB  = (ColorIndexA + 1) % Colors.Num();
    const float BlendAlpha   = FMath::Frac(ColorPos);

    // Linear interpolation between adjacent kingdom colors.
    return FLinearColor::LerpUsingHSV(Colors[ColorIndexA], Colors[ColorIndexB], BlendAlpha);
}

FLinearColor UVCreditsWidget::ComputeTrueEndingBackground(float ScrollProgress) const
{
    // Warm gold target: #C8A84B ≈ (0.784, 0.659, 0.294)
    static const FLinearColor WarmGold(0.784f, 0.659f, 0.294f, 1.0f);

    // Lerp from pure black to warm gold over the full scroll.
    return FLinearColor::LerpUsingHSV(FLinearColor::Black, WarmGold, ScrollProgress);
}
