#include "UI/VChapterAnnouncementWidget.h"

// Subsystems accessed at runtime
#include "Audio/VAudioManager.h"       // DuckAllMusic: FadeOutLayer per layer
#include "Audio/VMusicLayer.h"          // EVMusicLayerIndex: Layer1–Layer4 enum values
#include "Audio/VSevenfoldTracker.h"    // FinaleAnnouncement motif trigger in Hold phase

// VGameConstants — all timing and Z-order values
#include "VGameConstants.h"

// UE5 logging
#include "Logging/LogMacros.h"

// UE5 localization (NSLOCTEXT for display strings)
#include "Internationalization/Text.h"

DEFINE_LOG_CATEGORY_STATIC(LogChapterAnnouncement, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Reset all state so the widget is clean when it enters the viewport.
    // BeginAnnouncement() will set the actual values before the sequence starts.
    CurrentPhase       = EVAnnouncementPhase::Idle;
    PhaseTimer         = 0.0f;
    OverlayAlpha       = 0.0f;
    IconAlpha          = 0.0f;
    NumberAlpha        = 0.0f;
    TitleAlpha         = 0.0f;
    SubtitleAlpha      = 0.0f;
    SkipInputHeld      = 0.0f;
    bIsFirstVisit      = true;
    bHoldEventsHaveFired = false;
    CachedChapterData  = nullptr;
}

void UVChapterAnnouncementWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Dispatch to the appropriate per-phase tick function.
    // Idle and Complete are terminal states — no ticking needed.
    switch (CurrentPhase)
    {
        case EVAnnouncementPhase::FadeToBlack:    TickFadeToBlack(InDeltaTime);    break;
        case EVAnnouncementPhase::IconFadeIn:     TickIconFadeIn(InDeltaTime);     break;
        case EVAnnouncementPhase::NumberFadeIn:   TickNumberFadeIn(InDeltaTime);   break;
        case EVAnnouncementPhase::TitleFadeIn:    TickTitleFadeIn(InDeltaTime);    break;
        case EVAnnouncementPhase::SubtitleFadeIn: TickSubtitleFadeIn(InDeltaTime); break;
        case EVAnnouncementPhase::Hold:           TickHold(InDeltaTime);           break;
        case EVAnnouncementPhase::FadeFromBlack:  TickFadeFromBlack(InDeltaTime);  break;
        default: break; // Idle / Complete: nothing to advance
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// ANNOUNCEMENT CONTROL
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::BeginAnnouncement(UVChapterData* InChapterData, bool bInIsFirstVisit)
{
    // Guard against double-triggering — only accept calls when in Idle state.
    if (CurrentPhase != EVAnnouncementPhase::Idle)
    {
        UE_LOG(LogChapterAnnouncement, Warning,
            TEXT("VChapterAnnouncementWidget::BeginAnnouncement called while not Idle. Ignored."));
        return;
    }

    // Validate the incoming chapter data before caching it.
    if (!InChapterData)
    {
        UE_LOG(LogChapterAnnouncement, Error,
            TEXT("VChapterAnnouncementWidget::BeginAnnouncement: InChapterData is null. Cannot show announcement."));
        return;
    }

    // Warn if the icon sets array is not populated — the card will still play without icons.
    if (ChapterIconSets.Num() < 10)
    {
        UE_LOG(LogChapterAnnouncement, Warning,
            TEXT("VChapterAnnouncementWidget::BeginAnnouncement: ChapterIconSets has %d entries, expected 10. "
                 "Assign all 10 in the Blueprint class defaults."),
            ChapterIconSets.Num());
    }

    // Cache inputs for the duration of the sequence.
    CachedChapterData    = InChapterData;
    bIsFirstVisit        = bInIsFirstVisit;
    bHoldEventsHaveFired = false;

    // Reset all alpha values — they were set to 0 in NativeConstruct but this
    // also handles the case where BeginAnnouncement is called on a recycled widget.
    OverlayAlpha    = 0.0f;
    IconAlpha       = 0.0f;
    NumberAlpha     = 0.0f;
    TitleAlpha      = 0.0f;
    SubtitleAlpha   = 0.0f;
    SkipInputHeld   = 0.0f;

    UE_LOG(LogChapterAnnouncement, Log,
        TEXT("VChapterAnnouncementWidget: Beginning announcement for Chapter %d ('%s'). FirstVisit: %s."),
        InChapterData->ChapterIndex,
        *InChapterData->ChapterTitle.ToString(),
        bInIsFirstVisit ? TEXT("yes") : TEXT("no (skip enabled)"));

    // Start the first phase — screen fades to black.
    SetPhase(EVAnnouncementPhase::FadeToBlack);
}


// ─────────────────────────────────────────────────────────────────────────────
// SKIP INPUT
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::NotifySkipInputHeld(float DeltaTime)
{
    // Skip is only enabled on repeat visits and during active phases.
    if (bIsFirstVisit || CurrentPhase == EVAnnouncementPhase::Idle
        || CurrentPhase == EVAnnouncementPhase::FadeFromBlack
        || CurrentPhase == EVAnnouncementPhase::Complete)
    {
        return;
    }

    // Accumulate the hold time this frame.
    SkipInputHeld += DeltaTime;

    // Check if the player has held long enough to trigger a skip.
    if (SkipInputHeld >= ValdruunConstants::ChapterAnnouncementSkipHoldSeconds)
    {
        UE_LOG(LogChapterAnnouncement, Log,
            TEXT("VChapterAnnouncementWidget: Skip triggered by player input hold."));
        SkipToFadeOut();
    }
}

void UVChapterAnnouncementWidget::NotifySkipInputReleased()
{
    // The hold must be continuous — reset on release so the player has to
    // hold the full 2 seconds again from scratch.
    SkipInputHeld = 0.0f;
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

float UVChapterAnnouncementWidget::GetSkipProgress() const
{
    // Skip is disabled on first visits — always return 0.
    if (bIsFirstVisit)
    {
        return 0.0f;
    }

    // Normalise held time against the required threshold. Clamp to [0, 1].
    return FMath::Clamp(
        SkipInputHeld / ValdruunConstants::ChapterAnnouncementSkipHoldSeconds,
        0.0f, 1.0f);
}

FText UVChapterAnnouncementWidget::GetChapterNumberText() const
{
    if (!CachedChapterData)
    {
        return FText::GetEmpty();
    }
    return GetNumberTextForChapterIndex(CachedChapterData->ChapterIndex);
}

FText UVChapterAnnouncementWidget::GetChapterTitleText() const
{
    if (!CachedChapterData)
    {
        return FText::GetEmpty();
    }
    // ChapterTitle comes from the DataAsset assigned in the editor.
    return CachedChapterData->ChapterTitle;
}

FText UVChapterAnnouncementWidget::GetChapterSubtitleText() const
{
    if (!CachedChapterData)
    {
        return FText::GetEmpty();
    }
    return GetSubtitleForChapterIndex(CachedChapterData->ChapterIndex);
}

FVChapterKingdomIconSet UVChapterAnnouncementWidget::GetCurrentKingdomIconSet() const
{
    // Return an empty set if there is no cached chapter data.
    if (!CachedChapterData)
    {
        return FVChapterKingdomIconSet();
    }

    const int32 Index = CachedChapterData->ChapterIndex;

    // Validate that the designer has assigned a set for this chapter.
    if (!ChapterIconSets.IsValidIndex(Index))
    {
        UE_LOG(LogChapterAnnouncement, Warning,
            TEXT("VChapterAnnouncementWidget::GetCurrentKingdomIconSet: ChapterIconSets has no entry for ChapterIndex %d."),
            Index);
        return FVChapterKingdomIconSet();
    }

    return ChapterIconSets[Index];
}

FLinearColor UVChapterAnnouncementWidget::GetChapterTextColor() const
{
    // Get the icon set for the current chapter.
    const FVChapterKingdomIconSet IconSet = GetCurrentKingdomIconSet();

    // Use the primary colour of the first kingdom in the set.
    // Falls back to white for Chapter 7 (no kingdoms assigned) or unassigned sets.
    if (IconSet.Kingdoms.Num() > 0 && IconSet.Kingdoms[0])
    {
        return IconSet.Kingdoms[0]->PrimaryColor;
    }

    return FLinearColor::White;
}

bool UVChapterAnnouncementWidget::ShouldShowContent() const
{
    // Content (icon + text) should be visible from IconFadeIn onward,
    // but hidden in Idle, FadeToBlack, and Complete.
    return CurrentPhase != EVAnnouncementPhase::Idle
        && CurrentPhase != EVAnnouncementPhase::FadeToBlack
        && CurrentPhase != EVAnnouncementPhase::Complete;
}

bool UVChapterAnnouncementWidget::ShouldShowSkipIndicator() const
{
    // Never show on first visits.
    if (bIsFirstVisit)
    {
        return false;
    }

    // Hide the indicator during the final fade-out and when done.
    return CurrentPhase != EVAnnouncementPhase::Idle
        && CurrentPhase != EVAnnouncementPhase::FadeFromBlack
        && CurrentPhase != EVAnnouncementPhase::Complete;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — PHASE TRANSITIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::SetPhase(EVAnnouncementPhase NewPhase)
{
    // Always reset the phase timer when entering a new phase.
    PhaseTimer   = 0.0f;
    CurrentPhase = NewPhase;

    // Notify Blueprint so it can play phase-specific UMG animations.
    OnPhaseChanged(NewPhase);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — PER-PHASE TICKS
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::TickFadeToBlack(float DeltaTime)
{
    // Advance the timer and drive OverlayAlpha linearly from 0 to 1.
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementFadeToBlackSeconds;
    OverlayAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

    // Phase complete when the overlay is fully black.
    if (PhaseTimer >= Duration)
    {
        OverlayAlpha = 1.0f;

        // Notify C++ audio system — fade all 4 music layers near-silence.
        // Blueprint handles music restoration in OnAnnouncementComplete.
        DuckAllMusic();

        // Fire the Blueprint event so it knows the screen is now fully black.
        OnScreenFullyBlack();

        SetPhase(EVAnnouncementPhase::IconFadeIn);
    }
}

void UVChapterAnnouncementWidget::TickIconFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementIconFadeInSeconds;
    IconAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

    if (PhaseTimer >= Duration)
    {
        IconAlpha = 1.0f;
        SetPhase(EVAnnouncementPhase::NumberFadeIn);
    }
}

void UVChapterAnnouncementWidget::TickNumberFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementNumberFadeInSeconds;
    NumberAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

    if (PhaseTimer >= Duration)
    {
        NumberAlpha = 1.0f;
        SetPhase(EVAnnouncementPhase::TitleFadeIn);
    }
}

void UVChapterAnnouncementWidget::TickTitleFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementTitleFadeInSeconds;
    TitleAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

    if (PhaseTimer >= Duration)
    {
        TitleAlpha = 1.0f;
        SetPhase(EVAnnouncementPhase::SubtitleFadeIn);
    }
}

void UVChapterAnnouncementWidget::TickSubtitleFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementSubtitleFadeInSeconds;
    SubtitleAlpha = FMath::Clamp(PhaseTimer / Duration, 0.0f, 1.0f);

    if (PhaseTimer >= Duration)
    {
        SubtitleAlpha = 1.0f;
        SetPhase(EVAnnouncementPhase::Hold);
    }
}

void UVChapterAnnouncementWidget::TickHold(float DeltaTime)
{
    // Fire one-time events on the very first tick of the Hold phase.
    if (!bHoldEventsHaveFired)
    {
        bHoldEventsHaveFired = true;

        // Notify Blueprint that the hold phase has begun.
        // Blueprint plays the icon's idle pulse and any hold-phase animations.
        OnHoldPhaseBegin();

        // Sevenfold Motif — Finale chapter ONLY (index 9).
        // Trigger notes 1–6 as the nine kingdom symbols converge inward.
        // Note 7 is deliberately absent — it plays only in the True Ending.
        if (CachedChapterData && CachedChapterData->ChapterIndex == 9)
        {
            UGameInstance* GI = GetGameInstance();
            if (GI)
            {
                UVSevenfoldTracker* Tracker = GI->GetSubsystem<UVSevenfoldTracker>();
                if (Tracker)
                {
                    Tracker->NotifyMotifAppearance(EVMotifScene::FinaleAnnouncement);

                    UE_LOG(LogChapterAnnouncement, Log,
                        TEXT("VChapterAnnouncementWidget: Finale — Sevenfold Motif notes 1–6 triggered via FinaleAnnouncement."));
                }
                else
                {
                    UE_LOG(LogChapterAnnouncement, Warning,
                        TEXT("VChapterAnnouncementWidget: Finale motif skipped — VSevenfoldTracker subsystem not found."));
                }
            }
        }
    }

    // Count down the hold timer.
    PhaseTimer += DeltaTime;

    if (PhaseTimer >= ValdruunConstants::ChapterAnnouncementHoldSeconds)
    {
        SetPhase(EVAnnouncementPhase::FadeFromBlack);
    }
}

void UVChapterAnnouncementWidget::TickFadeFromBlack(float DeltaTime)
{
    PhaseTimer += DeltaTime;

    const float Duration = ValdruunConstants::ChapterAnnouncementFadeFromBlackSeconds;

    // Drive the overlay from fully black (1.0) back to transparent (0.0).
    // All content alphas stay at 1.0 so elements linger as the world reveals.
    OverlayAlpha = FMath::Clamp(1.0f - (PhaseTimer / Duration), 0.0f, 1.0f);

    if (PhaseTimer >= Duration)
    {
        // Ensure overlay is fully gone when the phase ends.
        OverlayAlpha = 0.0f;

        SetPhase(EVAnnouncementPhase::Complete);

        // Notify Blueprint — it must call SetCurrentKingdom() and RemoveFromParent().
        OnAnnouncementComplete();

        UE_LOG(LogChapterAnnouncement, Log,
            TEXT("VChapterAnnouncementWidget: Announcement complete for Chapter %d."),
            CachedChapterData ? CachedChapterData->ChapterIndex : -1);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — SKIP
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::SkipToFadeOut()
{
    // Only callable when skip is permitted (not first visit).
    if (bIsFirstVisit)
    {
        return;
    }

    // Force all content alphas to 1.0 so elements are not stuck at a
    // mid-fade value when the FadeFromBlack phase begins.
    OverlayAlpha  = 1.0f;
    IconAlpha     = 1.0f;
    NumberAlpha   = 1.0f;
    TitleAlpha    = 1.0f;
    SubtitleAlpha = 1.0f;

    // If Hold phase events have not fired yet, fire them now so the motif
    // and Blueprint animation events still get a chance to run.
    if (!bHoldEventsHaveFired)
    {
        bHoldEventsHaveFired = true;
        OnHoldPhaseBegin();

        // Still fire Finale motif even on skipped Hold phase.
        if (CachedChapterData && CachedChapterData->ChapterIndex == 9)
        {
            UGameInstance* GI = GetGameInstance();
            if (GI)
            {
                UVSevenfoldTracker* Tracker = GI->GetSubsystem<UVSevenfoldTracker>();
                if (Tracker)
                {
                    Tracker->NotifyMotifAppearance(EVMotifScene::FinaleAnnouncement);
                }
            }
        }
    }

    // Jump directly to the fade-out phase.
    SetPhase(EVAnnouncementPhase::FadeFromBlack);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — AUDIO
// ─────────────────────────────────────────────────────────────────────────────

void UVChapterAnnouncementWidget::DuckAllMusic()
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogChapterAnnouncement, Warning,
            TEXT("VChapterAnnouncementWidget::DuckAllMusic: No GameInstance — music not ducked."));
        return;
    }

    UVAudioManager* AudioMgr = GI->GetSubsystem<UVAudioManager>();
    if (!AudioMgr)
    {
        UE_LOG(LogChapterAnnouncement, Warning,
            TEXT("VChapterAnnouncementWidget::DuckAllMusic: VAudioManager not found — music not ducked."));
        return;
    }

    // Fade out all four adaptive music layers over the duck fade duration.
    // Blueprint restores music via SetCurrentKingdom() in OnAnnouncementComplete.
    const float FadeTime = ValdruunConstants::ChapterAnnouncementMusicDuckFadeSeconds;
    AudioMgr->FadeOutLayer(EVMusicLayerIndex::Layer1_Ambient,    FadeTime);
    AudioMgr->FadeOutLayer(EVMusicLayerIndex::Layer2_Melody,     FadeTime);
    AudioMgr->FadeOutLayer(EVMusicLayerIndex::Layer3_Percussion, FadeTime);
    AudioMgr->FadeOutLayer(EVMusicLayerIndex::Layer4_Orchestral, FadeTime);

    UE_LOG(LogChapterAnnouncement, Log,
        TEXT("VChapterAnnouncementWidget::DuckAllMusic: All 4 music layers fading over %.2fs."), FadeTime);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — STATIC TEXT HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FText UVChapterAnnouncementWidget::GetNumberTextForChapterIndex(int32 ChapterIndex)
{
    // GDD § 17 — chapter names written out in words for the announcement card.
    // These strings are intentionally defined here (not in DataAssets) because
    // they are presentation formatting, not editable game design values.
    switch (ChapterIndex)
    {
        case 0: return NSLOCTEXT("ValdruunUI", "ChapterNum_0", "Prologue");
        case 1: return NSLOCTEXT("ValdruunUI", "ChapterNum_1", "Chapter One");
        case 2: return NSLOCTEXT("ValdruunUI", "ChapterNum_2", "Chapter Two");
        case 3: return NSLOCTEXT("ValdruunUI", "ChapterNum_3", "Chapter Three");
        case 4: return NSLOCTEXT("ValdruunUI", "ChapterNum_4", "Chapter Four");
        case 5: return NSLOCTEXT("ValdruunUI", "ChapterNum_5", "Chapter Five");
        case 6: return NSLOCTEXT("ValdruunUI", "ChapterNum_6", "Chapter Six");
        case 7: return NSLOCTEXT("ValdruunUI", "ChapterNum_7", "Chapter Seven");
        case 8: return NSLOCTEXT("ValdruunUI", "ChapterNum_8", "Chapter Eight");
        case 9: return NSLOCTEXT("ValdruunUI", "ChapterNum_9", "Finale");
        default:
            UE_LOG(LogChapterAnnouncement, Warning,
                TEXT("VChapterAnnouncementWidget::GetNumberTextForChapterIndex: Unknown index %d."),
                ChapterIndex);
            return FText::GetEmpty();
    }
}

FText UVChapterAnnouncementWidget::GetSubtitleForChapterIndex(int32 ChapterIndex)
{
    // GDD § 17 — the ten chapter subtitle lines.
    // These are fixed narrative strings and are not read from DataAssets.
    switch (ChapterIndex)
    {
        case 0: return NSLOCTEXT("ValdruunUI", "ChapterSub_0", "A town. A rope. Fourteen years of counting.");
        case 1: return NSLOCTEXT("ValdruunUI", "ChapterSub_1", "The road east is longer than it looks.");
        case 2: return NSLOCTEXT("ValdruunUI", "ChapterSub_2", "What lies beneath is always older.");
        case 3: return NSLOCTEXT("ValdruunUI", "ChapterSub_3", "Some things drift. Some things are pushed.");
        case 4: return NSLOCTEXT("ValdruunUI", "ChapterSub_4", "Gods do not always survive their believers.");
        case 5: return NSLOCTEXT("ValdruunUI", "ChapterSub_5", "Every bargain has a second clause.");
        case 6: return NSLOCTEXT("ValdruunUI", "ChapterSub_6", "The ice remembers everything.");
        case 7: return NSLOCTEXT("ValdruunUI", "ChapterSub_7", "Seven names. Seven reckonings.");
        case 8: return NSLOCTEXT("ValdruunUI", "ChapterSub_8", "The darkest throne is the one you choose.");
        case 9: return NSLOCTEXT("ValdruunUI", "ChapterSub_9", "Nine points. One answer. No guarantees.");
        default:
            UE_LOG(LogChapterAnnouncement, Warning,
                TEXT("VChapterAnnouncementWidget::GetSubtitleForChapterIndex: Unknown index %d."),
                ChapterIndex);
            return FText::GetEmpty();
    }
}
