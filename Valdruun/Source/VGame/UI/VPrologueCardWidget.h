#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VPrologueCardWidget.generated.h"


// =============================================================================
// PHASE ENUM
// =============================================================================

/**
 * EVPrologueCardPhase
 *
 * Four sequential phases of the Prologue opening name card.
 * Simpler than EVAnnouncementPhase — no kingdom icon, no subtitle, no skip button.
 *
 * Total duration ≈ 3.5 seconds:
 *   0.5 (fade to black) + 0.5 (text fade in) + 2.0 (hold) + 0.5 (fade out) = 3.5s
 *
 * Phase 57 — Chapter Announcement System
 */
UENUM(BlueprintType)
enum class EVPrologueCardPhase : uint8
{
    /** Widget constructed but BeginCard() not yet called. */
    Idle        UMETA(DisplayName = "Idle"),

    /**
     * Phase 1 — 0.5s: full-screen black overlay fades in.
     * Matches ChapterAnnouncementFadeToBlackSeconds.
     */
    FadeToBlack UMETA(DisplayName = "Fade To Black"),

    /**
     * Phase 2 — 0.5s: "Prologue" and "The Hearthpost" text fade in together.
     * Duration matches ChapterAnnouncementIconFadeInSeconds (0.5s), reused for consistency.
     */
    TextFadeIn  UMETA(DisplayName = "Text Fade In"),

    /**
     * Phase 3 — 2.0s: both text lines held fully visible.
     * Matches ChapterAnnouncementHoldSeconds.
     */
    Hold        UMETA(DisplayName = "Hold"),

    /**
     * Phase 4 — 0.5s: overlay fades from black back to transparent.
     * Matches ChapterAnnouncementFadeFromBlackSeconds.
     */
    FadeOut     UMETA(DisplayName = "Fade Out"),

    /** Sequence done. OnCardComplete fires and Blueprint removes the widget. */
    Complete    UMETA(DisplayName = "Complete")
};


// =============================================================================
// WIDGET CLASS
// =============================================================================

/**
 * UVPrologueCardWidget
 *
 * The opening name card shown AFTER the opening cinematic and BEFORE
 * Elder Bram's first scene in Firstaria.
 *
 * Displays two lines only:
 *   Line 1: "Prologue"       (chapter designation)
 *   Line 2: "The Hearthpost" (location)
 *
 * No subtitle. No kingdom icon. No skip button. The card always plays in full.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * PLACEMENT IN THE GAME FLOW
 * ─────────────────────────────────────────────────────────────────────────────
 * This widget is NOT bound to VChapterStateMachine::OnChapterTransitionBegin.
 * It is triggered explicitly by the opening cinematic Blueprint when the scene
 * resolves to the exterior of the Hearthpost.
 *
 * Contrast with UVChapterAnnouncementWidget, which handles all other chapter
 * transitions triggered by OnChapterTransitionBegin.
 *
 * ─────────────────────────────────────────────────────────────────────────────
 * HOW TO USE (Blueprint)
 * ─────────────────────────────────────────────────────────────────────────────
 *   1. CreateWidget<UVPrologueCardWidget> and AddToViewport(PrologueCardWidgetZOrder = 110).
 *   2. Call BeginCard().
 *   3. Implement OnPhaseChanged() for phase-specific UMG animations.
 *   4. In OnCardComplete(): call RemoveFromParent(), then allow Elder Bram dialogue.
 *
 * GDD reference: § 17 — Main Story Chapters (Prologue)
 * Phase 57 — Chapter Announcement System
 */
UCLASS(Abstract)
class VGAME_API UVPrologueCardWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initialises phase to Idle, OverlayAlpha = 0.0, TextAlpha = 0.0.
     * Called by UE5 when the widget is constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Advances the phase timer each frame and updates OverlayAlpha and TextAlpha.
     *
     * @param MyGeometry  UE5 widget geometry (not used directly).
     * @param InDeltaTime Real time elapsed since last frame (seconds).
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // CARD CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the Prologue name card sequence.
     * No-op if CurrentPhase is not Idle (prevents double-triggering).
     * There is no skip — the card always plays in full.
     *
     * Total duration ≈ 3.5 seconds.
     */
    UFUNCTION(BlueprintCallable, Category = "Prologue Card")
    void BeginCard();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — Blueprint reads these each tick to drive widget visuals
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Black overlay alpha (0.0 = transparent, 1.0 = fully black).
     * Blueprint binds this to the full-screen overlay panel's render opacity.
     * Do NOT cache — read every tick for smooth animation.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    float GetOverlayAlpha() const { return OverlayAlpha; }

    /**
     * Shared alpha for both text lines (0.0 = hidden, 1.0 = fully visible).
     * Both "Prologue" and "The Hearthpost" use the same alpha — they appear together.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    float GetTextAlpha() const { return TextAlpha; }

    /**
     * Returns the current card phase.
     * Blueprint uses this in OnPhaseChanged() to select the correct animation.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    EVPrologueCardPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns line 1 display text — always "Prologue".
     * Hard-coded; not read from a DataAsset.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    FText GetPrologueText() const;

    /**
     * Returns line 2 display text — always "The Hearthpost".
     * Hard-coded; not read from a DataAsset.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    FText GetLocationText() const;

    /**
     * Returns true when the text panel should be visible.
     * Text is shown from TextFadeIn through FadeOut — it lingers as the world
     * reveals itself in the FadeOut phase, consistent with VChapterAnnouncementWidget.
     */
    UFUNCTION(BlueprintPure, Category = "Prologue Card")
    bool ShouldShowText() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called each time the card phase changes.
     * Blueprint plays phase-specific UMG animations (e.g. fade-up text in TextFadeIn,
     * a subtle shimmer during Hold).
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Prologue Card")
    void OnPhaseChanged(EVPrologueCardPhase NewPhase);

    /**
     * Called when the card sequence completes (FadeOut finishes).
     * Blueprint MUST:
     *   - Call RemoveFromParent() to destroy this widget.
     *   - Allow Elder Bram's opening dialogue scene to begin.
     *
     * Do NOT start the dialogue before this event fires — the card must fully
     * fade out before gameplay dialogue can resume.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Prologue Card")
    void OnCardComplete();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current phase. Idle until BeginCard() is called. */
    UPROPERTY()
    EVPrologueCardPhase CurrentPhase = EVPrologueCardPhase::Idle;

    /**
     * Time elapsed within the current phase (seconds).
     * Reset to 0.0 by SetPhase() on every phase transition.
     */
    float PhaseTimer = 0.0f;

    /** Black overlay alpha (0.0 = transparent, 1.0 = fully black). Driven by NativeTick. */
    UPROPERTY()
    float OverlayAlpha = 0.0f;

    /**
     * Shared alpha for both text lines (0.0 = hidden, 1.0 = fully visible).
     * Both lines fade in together — no stagger for the simpler Prologue card.
     */
    UPROPERTY()
    float TextAlpha = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase. Resets PhaseTimer to 0.0 and fires OnPhaseChanged.
     * All phase changes must go through this function — never set CurrentPhase directly.
     *
     * @param NewPhase  The phase to enter.
     */
    void SetPhase(EVPrologueCardPhase NewPhase);
};
