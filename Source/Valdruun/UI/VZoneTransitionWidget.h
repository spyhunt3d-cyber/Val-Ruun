#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "World/VZoneData.h"           // UVZoneData, UVKingdomDisplayData
#include "VZoneTransitionWidget.generated.h"

/**
 * EVZoneTransitionPhase
 *
 * The three animation phases of the zone transition screen, plus Idle (no
 * transition playing) and Complete (fade-in done, Blueprint removes widget).
 *
 * Phase durations are controlled by VGameConstants.h constants:
 *   FadeOut     → ZoneTransitionFadeOutSeconds    (0.5s)
 *   TextDisplay → ZoneTransitionTextHoldSeconds   (0.5s)
 *   FadeIn      → ZoneTransitionFadeInSeconds     (0.5s)
 *   Total       =  1.5 seconds
 *
 * Phase 36 — Zone & Level Manager
 */
UENUM(BlueprintType)
enum class EVZoneTransitionPhase : uint8
{
    /** No transition playing — widget is idle. */
    Idle        UMETA(DisplayName = "Idle"),

    /** Screen is fading TO black. FadeAlpha goes from 0.0 to 1.0. */
    FadeOut     UMETA(DisplayName = "Fade Out"),

    /**
     * Screen is fully black. Kingdom name and zone name text are displayed.
     * VZoneManager has already completed all subsystem notifications by the
     * time this phase starts — this is cosmetic only.
     * Blueprint should trigger level streaming during or after FadeOut so it
     * finishes while the screen is held black here.
     */
    TextDisplay UMETA(DisplayName = "Text Display"),

    /**
     * Screen is fading FROM black. FadeAlpha goes from 1.0 to 0.0.
     * Level loading must have completed before this phase or the player will
     * see the new zone mid-fade. Blueprint calls NotifyZoneLevelLoaded() first,
     * which fires OnZoneLevelReady — use that to start FadeIn.
     */
    FadeIn      UMETA(DisplayName = "Fade In"),

    /** Transition complete. Widget fires OnTransitionComplete — Blueprint removes it. */
    Complete    UMETA(DisplayName = "Complete")
};


/**
 * UVZoneTransitionWidget
 *
 * The full-screen fade overlay shown during zone transitions.
 * Manages a three-phase animation: fade to black → show text → fade from black.
 *
 * HOW TO USE
 * ───────────
 * Blueprint does the following when OnZoneTransitioned fires from VZoneManager:
 *
 *   1. CreateWidget<UVZoneTransitionWidget> and AddToViewport(ZoneTransitionWidgetZOrder).
 *   2. Call BeginFadeOut() — screen starts fading to black.
 *   3. During FadeOut (or at OnScreenFullyBlack), trigger level streaming.
 *   4. When the level stream finishes, call VZoneManager::NotifyZoneLevelLoaded().
 *      This fires VZoneManager::OnZoneLevelReady.
 *   5. On OnZoneLevelReady, call BeginFadeIn() — screen starts fading from black.
 *   6. On OnTransitionComplete, call RemoveFromParent() to destroy the widget.
 *
 * WHY SPLIT BETWEEN BeginFadeOut AND BeginFadeIn?
 * ─────────────────────────────────────────────────
 * Level streaming is asynchronous — we don't know how long it will take.
 * TextDisplay phase shows the zone name while we wait. Once the level is ready,
 * Blueprint calls BeginFadeIn() manually instead of the widget auto-advancing.
 * This means the TextDisplay phase holds indefinitely until Blueprint releases it.
 * A minimum hold of ZoneTransitionTextHoldSeconds is enforced (player reads the name).
 *
 * BLUEPRINT BINDINGS
 * ───────────────────
 * Blueprint must bind GetFadeAlpha() to the overlay panel's opacity each tick,
 * OR override NativeTick to read GetFadeAlpha() and set it on the overlay Material.
 * All other display data (kingdom name, zone name, crest) is passed via
 * PopulateDisplayData() and exposed as BlueprintPure getters.
 *
 * GDD reference: § 7 — Zone Transitions (1.5-second total, fade in/out + name card)
 * Phase 36 — Zone & Level Manager
 */
UCLASS(Abstract)
class VALDRUUN_API UVZoneTransitionWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by UE5 when the widget is constructed.
     * Sets initial state (Idle phase, FadeAlpha = 0.0).
     */
    virtual void NativeConstruct() override;

    /**
     * Called every frame while the widget is in the viewport.
     * Advances the current transition phase timer and updates FadeAlpha.
     *
     * @param MyGeometry  Widget geometry (passed by UE5, not used here).
     * @param InDeltaTime Real time elapsed since last frame (seconds).
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY DATA — populate before starting the animation
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the display data that will be shown during the TextDisplay phase.
     * Call this BEFORE BeginFadeOut() so the text is ready when the screen
     * reaches full black.
     *
     * @param InZoneName         The zone's display name (e.g. "Glacier Pass").
     * @param InKingdomData      The kingdom display data — provides loading screen
     *                           art, kingdom name, subtitle, and accent colors.
     *                           Pass null for EVKingdom::None zones (generic art shown).
     * @param bInShowLoadingIcon True to show a loading spinner during TextDisplay.
     *                           Pass true when level streaming takes >0.5s.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Transition")
    void PopulateDisplayData(FText InZoneName,
                             UVKingdomDisplayData* InKingdomData,
                             bool bInShowLoadingIcon = false);

    /**
     * Show or hide the loading indicator during an active transition.
     * Blueprint can call this after PopulateDisplayData if the loading state
     * changes (e.g. streaming finishes faster than expected).
     *
     * @param bVisible  True = show spinner, False = hide spinner.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Transition")
    void SetLoadingIndicatorVisible(bool bVisible);


    // ─────────────────────────────────────────────────────────────────────
    // PHASE CONTROL — called by Blueprint during the transition sequence
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the FadeOut phase — screen fades from transparent to fully black.
     * Duration: ZoneTransitionFadeOutSeconds (0.5s from VGameConstants.h).
     *
     * On completion, automatically advances to TextDisplay phase and fires
     * OnScreenFullyBlack so Blueprint knows to trigger level streaming.
     *
     * Call PopulateDisplayData() before calling this.
     * No-op if a transition is already in progress.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Transition")
    void BeginFadeOut();

    /**
     * Begin the FadeIn phase — screen fades from fully black to transparent.
     * Duration: ZoneTransitionFadeInSeconds (0.5s from VGameConstants.h).
     *
     * Blueprint calls this after VZoneManager::OnZoneLevelReady fires, confirming
     * the new level has loaded and enemies have spawned.
     *
     * Enforces a minimum hold time: if the TextDisplay phase has not yet elapsed
     * ZoneTransitionTextHoldSeconds (0.5s), FadeIn is deferred until it has.
     * This ensures the player always has time to read the zone name.
     *
     * On completion, fires OnTransitionComplete so Blueprint removes the widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone Transition")
    void BeginFadeIn();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — Blueprint binds these every tick to drive widget visuals
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current alpha of the black overlay (0.0 = transparent, 1.0 = fully black).
     * Blueprint should bind this to the overlay panel's opacity or a material parameter
     * each tick so the fade animation is smooth.
     *
     * Do NOT cache this return value — read it fresh every tick.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    float GetFadeAlpha() const { return FadeAlpha; }

    /**
     * Returns the current animation phase. Blueprint can use this to show/hide
     * the text panel (only show during TextDisplay and FadeIn phases, not FadeOut).
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    EVZoneTransitionPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns true if the text panel (zone name, kingdom name) should be visible.
     * Text is shown from the start of TextDisplay through the end of FadeIn.
     * Blueprint should drive text panel visibility from this.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    bool ShouldShowText() const
    {
        // Show text once we're fully black and keep it visible through the fade-in
        // so the zone name lingers as the world reveals itself.
        return CurrentPhase == EVZoneTransitionPhase::TextDisplay
            || CurrentPhase == EVZoneTransitionPhase::FadeIn;
    }

    /**
     * Returns true if the loading spinner should be visible.
     * Blueprint binds this to the spinner widget's visibility.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    bool ShouldShowLoadingIndicator() const { return bShowLoadingIndicator; }

    /** The zone name to display during the TextDisplay phase. */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    FText GetZoneName() const { return CachedZoneName; }

    /**
     * The kingdom display data asset for the current transition.
     * Blueprint reads: KingdomData->KingdomName, KingdomData->KingdomSubtitle,
     * KingdomData->LoadingScreenArt, KingdomData->PrimaryColor, etc.
     * Returns null for EVKingdom::None zones — Blueprint should show generic art.
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    UVKingdomDisplayData* GetKingdomDisplayData() const { return CachedKingdomData; }

    /**
     * Returns the 0.0–1.0 progress through the TextDisplay hold phase.
     * 0.0 = just entered TextDisplay, 1.0 = minimum hold time elapsed.
     * Blueprint can use this to animate a zone name reveal (e.g. fade-in text
     * over the first half of the TextDisplay phase).
     */
    UFUNCTION(BlueprintPure, Category = "Zone Transition")
    float GetTextDisplayProgress() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS — implement visual logic in Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when FadeOut completes and the screen is fully black.
     * Blueprint uses this as the cue to trigger level streaming (if not already
     * started) and to confirm the text panel is visible.
     *
     * Also a safe point to call VZoneManager::NotifyZoneLevelLoaded() if the
     * level was already loaded synchronously (e.g. very fast zone with same level).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone Transition")
    void OnScreenFullyBlack();

    /**
     * Called when FadeIn completes and the screen is fully transparent again.
     * Blueprint must call RemoveFromParent() here to destroy the widget.
     * Also a good time to ensure the loading indicator is hidden.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone Transition")
    void OnTransitionComplete();

    /**
     * Called each time the phase changes.
     * Blueprint can play phase-specific animations (e.g. kingdom crest entrance
     * animation at the start of TextDisplay).
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone Transition")
    void OnPhaseChanged(EVZoneTransitionPhase NewPhase);


private:

    // ─────────────────────────────────────────────────────────────────────
    // ANIMATION STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current animation phase. Idle until BeginFadeOut() is called. */
    UPROPERTY()
    EVZoneTransitionPhase CurrentPhase = EVZoneTransitionPhase::Idle;

    /**
     * Current alpha of the black overlay (0.0 = transparent, 1.0 = fully black).
     * Updated every tick by NativeTick based on the current phase and PhaseTimer.
     * Blueprint reads this via GetFadeAlpha().
     */
    UPROPERTY()
    float FadeAlpha = 0.0f;

    /**
     * Time elapsed within the current phase (seconds).
     * Incremented every tick. Reset to 0.0 when the phase changes.
     */
    float PhaseTimer = 0.0f;

    /**
     * True when BeginFadeIn() has been called but the minimum TextDisplay hold
     * time (ZoneTransitionTextHoldSeconds) has not yet elapsed.
     * When true, FadeIn begins as soon as the minimum hold completes.
     */
    bool bFadeInRequested = false;

    /**
     * Total time elapsed in the TextDisplay phase.
     * Tracked separately from PhaseTimer so we can enforce the minimum hold
     * even if NativeTick is called before PhaseTimer has reset.
     */
    float TextDisplayElapsed = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED DISPLAY DATA
    // ─────────────────────────────────────────────────────────────────────

    /** The zone name set via PopulateDisplayData(). */
    UPROPERTY()
    FText CachedZoneName;

    /**
     * The kingdom display data set via PopulateDisplayData().
     * Weak reference because the data asset is owned by UVZoneData, not the widget.
     * TObjectPtr is safe here — if the asset gets GC'd mid-transition
     * (which shouldn't happen in gameplay), Blueprint receives null.
     */
    UPROPERTY()
    TObjectPtr<UVKingdomDisplayData> CachedKingdomData = nullptr;

    /** Whether to show the loading indicator during the TextDisplay phase. */
    bool bShowLoadingIndicator = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase. Resets PhaseTimer and fires OnPhaseChanged.
     * All phase changes must go through this function — never set CurrentPhase
     * directly.
     *
     * @param NewPhase  The phase to enter.
     */
    void SetPhase(EVZoneTransitionPhase NewPhase);

    /**
     * Tick the FadeOut phase. Advances FadeAlpha from 0.0 to 1.0 over
     * ZoneTransitionFadeOutSeconds. On completion, enters TextDisplay.
     *
     * @param DeltaTime  Time since last frame (seconds).
     */
    void TickFadeOut(float DeltaTime);

    /**
     * Tick the TextDisplay phase. Waits for the minimum hold time AND for
     * bFadeInRequested to be true before advancing to FadeIn.
     *
     * @param DeltaTime  Time since last frame (seconds).
     */
    void TickTextDisplay(float DeltaTime);

    /**
     * Tick the FadeIn phase. Advances FadeAlpha from 1.0 to 0.0 over
     * ZoneTransitionFadeInSeconds. On completion, enters Complete.
     *
     * @param DeltaTime  Time since last frame (seconds).
     */
    void TickFadeIn(float DeltaTime);
};
