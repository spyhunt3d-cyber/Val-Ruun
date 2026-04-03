#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCharacterCreationManager.h"   // EVCreationScreen
#include "VCharacterCreationWidget.generated.h"

// Forward declarations
class UVCharacterCreationManager;
class UVCreationPreviewWidget;
class UVRaceSelectWidget;
class UVClassSelectWidget;
class UVWeaponSelectWidget;
class UVOriginSelectWidget;


// =============================================================================
// UVCharacterCreationWidget
// =============================================================================

/**
 * UVCharacterCreationWidget
 *
 * Master container widget for the six-screen character creation flow.
 * Opened by VCharacterCreationManager::OnCreationStarted and closed when
 * OnCreationComplete fires.
 *
 * This widget's sole responsibility is:
 *   1. Show/hide sub-widgets (one per screen) as OnScreenChanged fires.
 *   2. Relay Back / Next button presses to VCharacterCreationManager.
 *   3. Enable the Next button only when CanProceedFromCurrentScreen() is true.
 *   4. Close itself (RemoveFromParent) when OnCreationComplete fires.
 *
 * LAYOUT (art direction § 7)
 * ──────────────────────────
 *   Left panel  — VCreationPreviewWidget (persistent — always visible)
 *   Right panel — One of: VRaceSelectWidget / Screen 2 (handled by VRaceSelectWidget)
 *                          / Name entry panel / VClassSelectWidget /
 *                          VWeaponSelectWidget / VOriginSelectWidget
 *   Bottom bar  — Back button (hidden on Screen 1), Next/Confirm button,
 *                 screen step indicator
 *
 * The Name entry panel (Screen 3) has no dedicated C++ widget — it is a simple
 * UMG TextBox handled entirely in Blueprint. Blueprint calls
 * VCharacterCreationManager::SetName() on text commit.
 *
 * Sub-widget panel visibility is driven by OnScreenChanged. Blueprint implements
 * the show/hide transitions (slide or fade) — C++ only fires the event.
 *
 * GDD reference: § 7 — Character Creation; § 6 — Shadow Protagonist
 * Phase 31 — Character Creation Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVCharacterCreationWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager and binds to OnScreenChanged and
     * OnCreationComplete. Fires OnCreationWidgetReady so Blueprint can
     * initialize sub-widgets and set up the initial panel state.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds all manager delegates before destruction.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // NAVIGATION (called by Blueprint button events)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player presses the Next/Confirm button.
     * Delegates to VCharacterCreationManager::AdvanceScreen().
     * The manager guards with CanProceedFromCurrentScreen() — no duplicate guard needed.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void OnNextPressed();

    /**
     * Called by Blueprint when the player presses the Back button.
     * Delegates to VCharacterCreationManager::GoBackScreen().
     * The manager ignores this on Screen 1 (no going back past the start).
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void OnBackPressed();

    /**
     * Returns true if the Next button should be enabled.
     * Blueprint binds this to the button's IsEnabled property each tick,
     * or calls it explicitly from OnDraftUpdated.
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    bool CanProceedNow() const;

    /**
     * Returns true if the Back button should be visible.
     * The Back button is hidden on Screen 1 (Race) because there is no previous screen.
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    bool ShouldShowBackButton() const;

    /**
     * Returns the current screen for Blueprint display purposes
     * (e.g. step indicator — "Screen 3 of 6").
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    EVCreationScreen GetCurrentScreen() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired from NativeConstruct once the manager is bound.
     * Blueprint creates and initializes all sub-widgets (preview, race, class,
     * weapon, origin panels) and positions them in the layout.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Creation")
    void OnCreationWidgetReady();

    /**
     * Fired when VCharacterCreationManager::OnScreenChanged broadcasts.
     * Blueprint transitions visibility of the correct right-panel sub-widget
     * using a slide or fade animation.
     *
     * @param NewScreen  The screen that should now be shown.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Creation")
    void OnScreenTransitioned(EVCreationScreen NewScreen);

    /**
     * Fired when VCharacterCreationManager::OnCreationComplete broadcasts.
     * Blueprint plays the close animation and calls RemoveFromParent() when done.
     * VCreationPreviewWidget::TriggerShadowResolve() should be called here too
     * to start the protagonist shadow-to-character crossfade.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Creation")
    void OnCreationFinished();


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UVCharacterCreationManager> CachedCreationManager;

    /**
     * Delegate handler for VCharacterCreationManager::OnScreenChanged.
     * Fires OnScreenTransitioned so Blueprint can update the visible right-panel widget.
     */
    UFUNCTION()
    void HandleScreenChanged(EVCreationScreen NewScreen);

    /**
     * Delegate handler for VCharacterCreationManager::OnCreationComplete.
     * Fires OnCreationFinished so Blueprint can close the widget gracefully.
     */
    UFUNCTION()
    void HandleCreationComplete();
};
