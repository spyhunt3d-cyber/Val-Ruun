#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Story/VChapterData.h"          // UVChapterData (ChapterTitle, ChapterIndex)
#include "World/VKingdomDisplayData.h"   // UVKingdomDisplayData (PrimaryColor, CrestTexture)
#include "VChapterAnnouncementWidget.generated.h"

// Forward declarations — full headers included in .cpp only.
class UVChapterStateMachine;
class UVAudioManager;
class UVSevenfoldTracker;


// =============================================================================
// PHASE ENUM
// =============================================================================

/**
 * EVAnnouncementPhase
 *
 * The seven sequential phases of the chapter announcement card.
 * NativeTick advances through them in order. Phase durations are all
 * controlled by VGameConstants.h constants (ChapterAnnouncement* prefix).
 *
 * Total sequence time (first-visit, no skip):
 *   0.5 + 0.5 + 0.3 + 0.4 + 0.3 + 2.0 + 0.5 = 4.5 seconds
 *
 * Phase 57 — Chapter Announcement System
 */
UENUM(BlueprintType)
enum class EVAnnouncementPhase : uint8
{
    /** Widget constructed but BeginAnnouncement() not yet called. */
    Idle           UMETA(DisplayName = "Idle"),

    /** Phase 1 — 0.5s: black overlay fades in from transparent. Gameplay hidden. */
    FadeToBlack    UMETA(DisplayName = "Fade To Black"),

    /** Phase 2 — 0.5s: kingdom element icon (or Finale composite) fades in centred. */
    IconFadeIn     UMETA(DisplayName = "Icon Fade In"),

    /** Phase 3 — 0.3s: chapter number text fades in. "Prologue" / "Chapter One" etc. */
    NumberFadeIn   UMETA(DisplayName = "Number Fade In"),

    /** Phase 4 — 0.4s: chapter title fades in beneath the number. */
    TitleFadeIn    UMETA(DisplayName = "Title Fade In"),

    /** Phase 5 — 0.3s: chapter subtitle flavour line fades in beneath the title. */
    SubtitleFadeIn UMETA(DisplayName = "Subtitle Fade In"),

    /**
     * Phase 6 — 2.0s: all elements held fully visible.
     * On the FIRST tick of this phase: fires OnHoldPhaseBegin.
     * For Finale (ChapterIndex == 9): also calls
     * VSevenfoldTracker::NotifyMotifAppearance(FinaleAnnouncement).
     */
    Hold           UMETA(DisplayName = "Hold"),

    /**
     * Phase 7 — 0.5s: overlay fades from black back to transparent.
     * Text and icon remain at alpha 1.0 so they linger as the world reveals.
     */
    FadeFromBlack  UMETA(DisplayName = "Fade From Black"),

    /** Sequence done. OnAnnouncementComplete() fires and Blueprint removes the widget. */
    Complete       UMETA(DisplayName = "Complete")
};


// =============================================================================
// KINGDOM ICON SET STRUCT
// =============================================================================

/**
 * FVChapterKingdomIconSet
 *
 * One entry in ChapterIconSets, mapping a chapter index to one or more kingdoms
 * whose crests and accent colours are used for that chapter's announcement card.
 *
 * UE5 does not support TArray<TArray<>> as a UPROPERTY, so this wrapper struct
 * is the idiomatic way to store per-chapter kingdom arrays in an EditDefaultsOnly list.
 *
 * Designer assignment table (10 entries, index 0–9):
 *   [0] Prologue    — Selmyra (seven interlocked rings)
 *   [1] Chapter 1   — Selmyra (Veiled crown symbol)
 *   [2] Chapter 2   — Durmghal + MarenCourt (hammer / wave split)
 *   [3] Chapter 3   — Aethori + Noxvael (wind / shadow split)
 *   [4] Chapter 4   — Lumaveth + Ferakhul (Fae bloom / Ferali paw split)
 *   [5] Chapter 5   — Embral (ember and ash)
 *   [6] Chapter 6   — Rimvael (ice crystal)
 *   [7] Chapter 7   — leave empty; Blueprint renders the seven Archon seal composite
 *   [8] Chapter 8   — Noxvael (inverted architecture silhouette)
 *   [9] Finale      — all 9 kingdoms (converging inward animation)
 *
 * Phase 57 — Chapter Announcement System
 */
USTRUCT(BlueprintType)
struct FVChapterKingdomIconSet
{
    GENERATED_BODY()

    /**
     * Kingdom display data assets for this chapter's icon display.
     * Read CrestTexture, PrimaryColor, and SecondaryColor from each entry.
     * Empty for Chapter 7 — Blueprint handles the Archon seal composite independently.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter Icon")
    TArray<TObjectPtr<UVKingdomDisplayData>> Kingdoms;
};


// =============================================================================
// WIDGET CLASS
// =============================================================================

/**
 * UVChapterAnnouncementWidget
 *
 * Full-screen chapter announcement card displayed at every chapter transition.
 * Binds to UVChapterStateMachine::OnChapterTransitionBegin (step 2 of the
 * 9-step transition) and plays a ~4.5-second visual sequence:
 *
 *   1. Fade to black        (0.5s)
 *   2. Kingdom icon fade-in (0.5s)
 *   3. Chapter number       (0.3s)
 *   4. Chapter title        (0.4s)
 *   5. Chapter subtitle     (0.3s)
 *   6. Hold                 (2.0s)
 *   7. Fade from black      (0.5s)
 *
 * The chapter state machine's save, zone unlock, and spawn refresh (steps 3–9)
 * all run in the background while this card plays. The card is purely cosmetic.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * SKIP BEHAVIOUR
 * ─────────────────────────────────────────────────────────────────────────────
 * First visit (bIsFirstVisit == true): skip is disabled. The sequence plays in full.
 * Repeat visits: holding any input for ChapterAnnouncementSkipHoldSeconds (2s)
 * jumps directly to FadeFromBlack. Blueprint calls NotifySkipInputHeld() each tick
 * the button is held, and NotifySkipInputReleased() on release.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * AUDIO BEHAVIOUR
 * ─────────────────────────────────────────────────────────────────────────────
 * When Phase 1 (FadeToBlack) completes, C++ calls VAudioManager::FadeOutLayer
 * for all 4 music layers over ChapterAnnouncementMusicDuckFadeSeconds (0.3s).
 * When OnAnnouncementComplete fires, Blueprint calls VAudioManager::SetCurrentKingdom
 * with the new chapter's primary kingdom to restore regional music.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * SEVENFOLD MOTIF — FINALE ONLY
 * ─────────────────────────────────────────────────────────────────────────────
 * When ChapterIndex == 9 (Finale), on the first tick of Phase 6 (Hold), C++ calls:
 *   VSevenfoldTracker::NotifyMotifAppearance(EVMotifScene::FinaleAnnouncement)
 * This fires notes 1–6 as the nine kingdom symbols converge. Note 7 is withheld —
 * it plays only in the True Ending.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * HOW TO USE (Blueprint)
 * ─────────────────────────────────────────────────────────────────────────────
 *   1. Bind to VChapterStateMachine::OnChapterTransitionBegin.
 *   2. CreateWidget<UVChapterAnnouncementWidget> and AddToViewport(ChapterAnnouncementWidgetZOrder).
 *   3. Call BeginAnnouncement(NewChapterData, !VChapterStateMachine::IsChapterComplete(OldIndex)).
 *   4. Wire face button inputs to call NotifySkipInputHeld(DeltaTime) each tick.
 *   5. Implement OnScreenFullyBlack, OnHoldPhaseBegin, OnAnnouncementComplete.
 *   6. In OnAnnouncementComplete: call SetCurrentKingdom(NewKingdomID) and RemoveFromParent().
 *
 * GDD reference: § 17 — Main Story Chapters
 * Phase 57 — Chapter Announcement System
 */
UCLASS(Abstract)
class VGAME_API UVChapterAnnouncementWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Kingdom icon sets for each chapter, indexed by chapter number (0–9).
     * Assign exactly 10 entries in the Blueprint class defaults.
     * See FVChapterKingdomIconSet comment for the per-chapter assignment table.
     *
     * Validates at BeginAnnouncement() — a missing or under-populated array logs
     * an error but continues (icon phase will show nothing if the set is empty).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter Announcement|Icons")
    TArray<FVChapterKingdomIconSet> ChapterIconSets;


    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets the initial state: phase = Idle, all alphas = 0.0, skip timer = 0.
     * Called by UE5 when the widget is first constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Advances the current phase timer each frame and updates all alpha values.
     * Also accumulates the skip hold timer — if SkipInputHeld reaches
     * ChapterAnnouncementSkipHoldSeconds and bIsFirstVisit is false, skips to FadeFromBlack.
     *
     * @param MyGeometry  UE5 widget geometry (not used directly).
     * @param InDeltaTime Real time elapsed since last frame (seconds).
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // ANNOUNCEMENT CONTROL — entry point
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the chapter announcement sequence for the given chapter.
     * Call this immediately after AddToViewport(). No-op if CurrentPhase != Idle.
     *
     * @param InChapterData   The incoming chapter's data asset.
     *                        Reads ChapterIndex (for subtitle, icon, motif logic)
     *                        and ChapterTitle (displayed in Phase 4).
     * @param bInIsFirstVisit If true, the skip button is disabled for this card.
     *                        Pass !VChapterStateMachine::IsChapterComplete(NewIndex - 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter Announcement")
    void BeginAnnouncement(UVChapterData* InChapterData, bool bInIsFirstVisit);


    // ─────────────────────────────────────────────────────────────────────
    // SKIP INPUT — Blueprint wires these to face button inputs
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Accumulate skip hold time. Blueprint calls this every tick while any face
     * button is held during the announcement card.
     * If bIsFirstVisit is true, this is a no-op — skip is disabled.
     * When SkipInputHeld reaches ChapterAnnouncementSkipHoldSeconds the card
     * immediately jumps to the FadeFromBlack phase.
     *
     * @param DeltaTime  Frame delta time (seconds).
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter Announcement")
    void NotifySkipInputHeld(float DeltaTime);

    /**
     * Reset the skip hold accumulator.
     * Blueprint calls this when the player releases input.
     * The 2-second hold must be continuous — partial holds reset on release.
     */
    UFUNCTION(BlueprintCallable, Category = "Chapter Announcement")
    void NotifySkipInputReleased();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — Blueprint reads these to drive widget visuals each tick
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current announcement phase.
     * Blueprint uses this in OnPhaseChanged() to select the correct UMG animation.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    EVAnnouncementPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Black overlay alpha (0.0 = transparent, 1.0 = fully black).
     * Bind this to the full-screen overlay Image widget's render opacity each tick.
     * Do NOT cache the value — read it fresh every tick for smooth animation.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetOverlayAlpha() const { return OverlayAlpha; }

    /**
     * Kingdom icon or composite symbol alpha (0.0 = hidden, 1.0 = fully visible).
     * Drives the Image widget containing the chapter's kingdom crest.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetIconAlpha() const { return IconAlpha; }

    /**
     * Chapter number text alpha ("Prologue" / "Chapter One" etc.).
     * Drives the Text widget render opacity.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetNumberAlpha() const { return NumberAlpha; }

    /**
     * Chapter title text alpha (e.g. "The Road Between").
     * Drives the title Text widget render opacity.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetTitleAlpha() const { return TitleAlpha; }

    /**
     * Chapter subtitle text alpha (the short flavour line beneath the title).
     * Drives the subtitle Text widget render opacity.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetSubtitleAlpha() const { return SubtitleAlpha; }

    /**
     * Skip hold progress (0.0 = no hold, 1.0 = skip threshold reached).
     * Blueprint can drive a circular progress indicator from this for player feedback.
     * Always returns 0.0 when bIsFirstVisit is true (skip disabled on first visit).
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    float GetSkipProgress() const;

    /**
     * Returns the chapter number written out in full words.
     *   0 → "Prologue"  |  1 → "Chapter One"  |  2 → "Chapter Two"
     *   3 → "Chapter Three" ... 8 → "Chapter Eight" | 9 → "Finale"
     * Returns FText::GetEmpty() if no chapter data is cached.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    FText GetChapterNumberText() const;

    /**
     * Returns the chapter title from CachedChapterData->ChapterTitle.
     * Returns FText::GetEmpty() if no chapter data is cached.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    FText GetChapterTitleText() const;

    /**
     * Returns the fixed GDD subtitle line for the current chapter index.
     * These strings are hardcoded in the GDD and are NOT stored in DataAssets.
     *   0 "A town. A rope. Fourteen years of counting."
     *   1 "The road east is longer than it looks."
     *   2 "What lies beneath is always older."
     *   3 "Some things drift. Some things are pushed."
     *   4 "Gods do not always survive their believers."
     *   5 "Every bargain has a second clause."
     *   6 "The ice remembers everything."
     *   7 "Seven names. Seven reckonings."
     *   8 "The darkest throne is the one you choose."
     *   9 "Nine points. One answer. No guarantees."
     * Returns FText::GetEmpty() for an invalid chapter index.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    FText GetChapterSubtitleText() const;

    /**
     * Returns the kingdom icon set for the current chapter.
     * Blueprint iterates this array to place kingdom crest Image widgets.
     * Returns an empty FVChapterKingdomIconSet if ChapterIconSets is not
     * assigned or the chapter index is out of range.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    FVChapterKingdomIconSet GetCurrentKingdomIconSet() const;

    /**
     * Returns the primary accent colour from the first kingdom in this chapter's icon set.
     * Blueprint drives all text colour from this so it matches the chapter's element.
     * Falls back to FLinearColor::White if no kingdom data is available (e.g. Chapter 7).
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    FLinearColor GetChapterTextColor() const;

    /**
     * Returns true from Phase 2 (IconFadeIn) onward until Complete.
     * Blueprint drives the visibility of the content panel (icon + all text) from this.
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    bool ShouldShowContent() const;

    /**
     * Returns true when the skip indicator should be visible.
     * True only when bIsFirstVisit is false AND the current phase is not
     * Idle, FadeFromBlack, or Complete (no point showing it during the final fade).
     */
    UFUNCTION(BlueprintPure, Category = "Chapter Announcement")
    bool ShouldShowSkipIndicator() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called every time the announcement phase changes.
     * Blueprint uses this to trigger phase-specific UMG animations
     * (e.g. icon pulse at IconFadeIn, title slide at TitleFadeIn).
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chapter Announcement")
    void OnPhaseChanged(EVAnnouncementPhase NewPhase);

    /**
     * Called when Phase 1 (FadeToBlack) completes — screen is fully black.
     * C++ has already called VAudioManager::FadeOutLayer for all 4 music layers.
     * Blueprint can perform any additional setup here (e.g. initialise icon positions).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chapter Announcement")
    void OnScreenFullyBlack();

    /**
     * Called on the first tick of Phase 6 (Hold) — all elements are fully visible.
     * For Finale chapter ONLY: Blueprint should begin the 9-symbol converge animation.
     * C++ has already called VSevenfoldTracker::NotifyMotifAppearance(FinaleAnnouncement)
     * so the OnMotifNotesPlayed delegate fires here — Blueprint audio rig plays notes 1–6.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chapter Announcement")
    void OnHoldPhaseBegin();

    /**
     * Called when the complete announcement sequence finishes (after FadeFromBlack).
     * Blueprint MUST:
     *   - Call VAudioManager::SetCurrentKingdom(NewChapterKingdomID) to restore music.
     *   - Call RemoveFromParent() to destroy the widget and unblock gameplay.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chapter Announcement")
    void OnAnnouncementComplete();


private:

    // ─────────────────────────────────────────────────────────────────────
    // ANIMATION STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current phase. Idle until BeginAnnouncement() is called. */
    UPROPERTY()
    EVAnnouncementPhase CurrentPhase = EVAnnouncementPhase::Idle;

    /**
     * Time elapsed within the current phase (seconds).
     * Reset to 0.0 every time SetPhase() transitions to a new phase.
     */
    float PhaseTimer = 0.0f;

    /** Black overlay alpha (0.0 = transparent, 1.0 = fully black). Driven by NativeTick. */
    UPROPERTY()
    float OverlayAlpha = 0.0f;

    /** Kingdom icon alpha (0.0 = hidden, 1.0 = visible). Driven by NativeTick. */
    UPROPERTY()
    float IconAlpha = 0.0f;

    /** Chapter number text alpha. Driven by NativeTick. */
    UPROPERTY()
    float NumberAlpha = 0.0f;

    /** Chapter title text alpha. Driven by NativeTick. */
    UPROPERTY()
    float TitleAlpha = 0.0f;

    /** Chapter subtitle text alpha. Driven by NativeTick. */
    UPROPERTY()
    float SubtitleAlpha = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // SKIP STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Accumulated hold duration while any button is pressed (seconds).
     * Resets to 0.0 on release. When >= ChapterAnnouncementSkipHoldSeconds, triggers skip.
     */
    float SkipInputHeld = 0.0f;

    /**
     * Whether this is the player's first time seeing this chapter card.
     * Set by BeginAnnouncement(). True = skip is completely disabled.
     */
    bool bIsFirstVisit = true;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The incoming chapter's data asset. Set by BeginAnnouncement().
     * Reads ChapterIndex and ChapterTitle for the card display.
     */
    UPROPERTY()
    TObjectPtr<UVChapterData> CachedChapterData = nullptr;

    /**
     * Guards the one-time Hold phase events (OnHoldPhaseBegin and Finale motif).
     * Set to true on the first tick of Phase 6 (Hold). Reset to false by BeginAnnouncement().
     */
    bool bHoldEventsHaveFired = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase. Resets PhaseTimer to 0.0 and fires OnPhaseChanged.
     * All phase changes must go through this function — never set CurrentPhase directly.
     *
     * @param NewPhase  The phase to enter.
     */
    void SetPhase(EVAnnouncementPhase NewPhase);

    /**
     * Tick Phase 1: drives OverlayAlpha from 0.0 to 1.0 over ChapterAnnouncementFadeToBlackSeconds.
     * On completion: calls DuckAllMusic(), fires OnScreenFullyBlack(), advances to IconFadeIn.
     */
    void TickFadeToBlack(float DeltaTime);

    /**
     * Tick Phase 2: drives IconAlpha from 0.0 to 1.0 over ChapterAnnouncementIconFadeInSeconds.
     * On completion: advances to NumberFadeIn.
     */
    void TickIconFadeIn(float DeltaTime);

    /**
     * Tick Phase 3: drives NumberAlpha from 0.0 to 1.0 over ChapterAnnouncementNumberFadeInSeconds.
     * On completion: advances to TitleFadeIn.
     */
    void TickNumberFadeIn(float DeltaTime);

    /**
     * Tick Phase 4: drives TitleAlpha from 0.0 to 1.0 over ChapterAnnouncementTitleFadeInSeconds.
     * On completion: advances to SubtitleFadeIn.
     */
    void TickTitleFadeIn(float DeltaTime);

    /**
     * Tick Phase 5: drives SubtitleAlpha from 0.0 to 1.0 over ChapterAnnouncementSubtitleFadeInSeconds.
     * On completion: advances to Hold.
     */
    void TickSubtitleFadeIn(float DeltaTime);

    /**
     * Tick Phase 6: holds for ChapterAnnouncementHoldSeconds.
     * On the first tick: fires bHoldEventsHaveFired, calls OnHoldPhaseBegin(),
     * and for Finale (ChapterIndex == 9) calls NotifyMotifAppearance(FinaleAnnouncement).
     * On completion: advances to FadeFromBlack.
     */
    void TickHold(float DeltaTime);

    /**
     * Tick Phase 7: drives OverlayAlpha from 1.0 to 0.0 over ChapterAnnouncementFadeFromBlackSeconds.
     * All text/icon alphas remain at 1.0 during this phase.
     * On completion: advances to Complete and fires OnAnnouncementComplete.
     */
    void TickFadeFromBlack(float DeltaTime);

    /**
     * Skip immediately to Phase 7 (FadeFromBlack), bypassing all remaining phases.
     * Forces all content alphas to 1.0 so nothing is left at zero when the fade begins.
     * Called internally when SkipInputHeld reaches ChapterAnnouncementSkipHoldSeconds.
     * Only called when bIsFirstVisit is false.
     */
    void SkipToFadeOut();

    /**
     * Fade all 4 VAudioManager music layers near-silence over
     * ChapterAnnouncementMusicDuckFadeSeconds. Called when Phase 1 completes.
     * Logs a warning (does not crash) if VAudioManager is unavailable.
     */
    void DuckAllMusic();

    /**
     * Returns the chapter number as a full-word display string.
     * Maps chapter index (0–9) to "Prologue", "Chapter One", ..., "Finale".
     * Returns FText::GetEmpty() for out-of-range indices.
     *
     * @param ChapterIndex  0-based chapter index.
     */
    static FText GetNumberTextForChapterIndex(int32 ChapterIndex);

    /**
     * Returns the fixed GDD subtitle string for the given chapter index (0–9).
     * Returns FText::GetEmpty() for out-of-range indices.
     *
     * @param ChapterIndex  0-based chapter index.
     */
    static FText GetSubtitleForChapterIndex(int32 ChapterIndex);
};
