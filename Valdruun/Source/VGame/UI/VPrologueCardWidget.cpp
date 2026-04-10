#include "UI/VPrologueCardWidget.h"

// All timing constants for this widget use the ChapterAnnouncement* prefix in VGameConstants.h
// (ChapterAnnouncementFadeToBlackSeconds, ChapterAnnouncementIconFadeInSeconds, etc.)
// No separate Prologue-only constants are defined — the durations are intentionally shared.
#include "VGameConstants.h"

// UE5 localization (NSLOCTEXT for the two fixed display strings)
#include "Internationalization/Text.h"

// UE5 logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogPrologueCard, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVPrologueCardWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Start fully reset. BeginCard() transitions out of Idle.
    CurrentPhase = EVPrologueCardPhase::Idle;
    PhaseTimer   = 0.0f;
    OverlayAlpha = 0.0f;
    TextAlpha    = 0.0f;
}

void UVPrologueCardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Dispatch to the correct phase logic. Idle and Complete do nothing.
    switch (CurrentPhase)
    {
        case EVPrologueCardPhase::FadeToBlack:
        {
            // Phase 1: drive OverlayAlpha from 0 to 1 over FadeToBlackSeconds.
            PhaseTimer += InDeltaTime;
            const float Duration = ValdruunConstants::ChapterAnnouncementFadeToBlackSeconds;
            OverlayAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

            if (PhaseTimer >= Duration)
            {
                OverlayAlpha = 1.0f;
                SetPhase(EVPrologueCardPhase::TextFadeIn);
            }
            break;
        }

        case EVPrologueCardPhase::TextFadeIn:
        {
            // Phase 2: drive TextAlpha from 0 to 1 over IconFadeInSeconds (0.5s).
            // Both lines share one alpha — they reveal together.
            PhaseTimer += InDeltaTime;
            const float Duration = ValdruunConstants::ChapterAnnouncementIconFadeInSeconds;
            TextAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

            if (PhaseTimer >= Duration)
            {
                TextAlpha = 1.0f;
                SetPhase(EVPrologueCardPhase::Hold);
            }
            break;
        }

        case EVPrologueCardPhase::Hold:
        {
            // Phase 3: wait for the full hold duration with everything visible.
            PhaseTimer += InDeltaTime;

            if (PhaseTimer >= ValdruunConstants::ChapterAnnouncementHoldSeconds)
            {
                SetPhase(EVPrologueCardPhase::FadeOut);
            }
            break;
        }

        case EVPrologueCardPhase::FadeOut:
        {
            // Phase 4: drive OverlayAlpha from 1 back to 0.
            // Text remains at alpha 1.0 so it lingers as the world reveals.
            PhaseTimer += InDeltaTime;
            const float Duration = ValdruunConstants::ChapterAnnouncementFadeFromBlackSeconds;
            OverlayAlpha = FMath::Clamp(1.0f - (PhaseTimer / Duration), 0.0f, 1.0f);

            if (PhaseTimer >= Duration)
            {
                OverlayAlpha = 0.0f;
                SetPhase(EVPrologueCardPhase::Complete);

                // Notify Blueprint — it must call RemoveFromParent() and start Bram's scene.
                OnCardComplete();

                UE_LOG(LogPrologueCard, Log,
                    TEXT("UVPrologueCardWidget: Prologue card complete."));
            }
            break;
        }

        default:
            break; // Idle / Complete: nothing to advance.
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// CARD CONTROL
// ─────────────────────────────────────────────────────────────────────────────

void UVPrologueCardWidget::BeginCard()
{
    // Guard against double-triggering.
    if (CurrentPhase != EVPrologueCardPhase::Idle)
    {
        UE_LOG(LogPrologueCard, Warning,
            TEXT("UVPrologueCardWidget::BeginCard called while not Idle. Ignored."));
        return;
    }

    UE_LOG(LogPrologueCard, Log,
        TEXT("UVPrologueCardWidget: Beginning Prologue opening card (~3.5s total)."));

    // Start the first phase — screen fades to black.
    SetPhase(EVPrologueCardPhase::FadeToBlack);
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

FText UVPrologueCardWidget::GetPrologueText() const
{
    // Fixed GDD string — not sourced from any DataAsset.
    return NSLOCTEXT("ValdruunUI", "PrologueCard_Line1", "Prologue");
}

FText UVPrologueCardWidget::GetLocationText() const
{
    // Fixed GDD string — Firstaria's Hearthpost is the fixed opening location.
    return NSLOCTEXT("ValdruunUI", "PrologueCard_Line2", "The Hearthpost");
}

bool UVPrologueCardWidget::ShouldShowText() const
{
    // Show text from Phase 2 (TextFadeIn) through Phase 4 (FadeOut).
    // Text is hidden in Idle, FadeToBlack, and Complete.
    return CurrentPhase == EVPrologueCardPhase::TextFadeIn
        || CurrentPhase == EVPrologueCardPhase::Hold
        || CurrentPhase == EVPrologueCardPhase::FadeOut;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVPrologueCardWidget::SetPhase(EVPrologueCardPhase NewPhase)
{
    // Reset the per-phase timer and notify Blueprint of the transition.
    PhaseTimer   = 0.0f;
    CurrentPhase = NewPhase;
    OnPhaseChanged(NewPhase);
}
