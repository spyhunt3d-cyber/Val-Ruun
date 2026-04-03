#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"    // EVRaceType, EVHalfRaceType
#include "VRaceSelectWidget.generated.h"


// =============================================================================
// UVRaceSelectWidget
// =============================================================================

/**
 * UVRaceSelectWidget
 *
 * Handles two consecutive creation screens from a single widget:
 *
 *   SCREEN 1 — RACE SELECTION
 *   ─────────────────────────
 *   Eight race cards displayed in a grid. Each card shows the race name,
 *   a short description, and the racial passive ability.
 *   Clicking a card calls SetRaceChoice() on VCharacterCreationManager.
 *   The Back button on Screen 1 is hidden (it is the first screen).
 *
 *   SCREEN 2 — HALF-RACE CONFIRMATION
 *   ───────────────────────────────────
 *   Each race has exactly one half-race variant (GDD § 7 — no player choice).
 *   Screen 2 shows the auto-determined half-race name and its passive,
 *   letting the player read the details before confirming or pressing Back
 *   to pick a different race.
 *
 * VCharacterCreationManager::OnHalfRaceAutoSelected fires after SetRaceChoice()
 * and tells this widget which half-race was auto-selected so it can populate
 * the Screen 2 confirmation panel before it is shown.
 *
 * EIGHT PLAYABLE RACES (GDD § 4)
 * ───────────────────────────────
 *   Rimvael / Aethori / Maren / Embral / Dwarf / LuminaeFae / Umbrel / Ferali
 *
 * GDD reference: § 4 — Races; § 7 — Character Creation Screens 1 and 2
 * Phase 31 — Character Creation Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVRaceSelectWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager and binds to OnHalfRaceAutoSelected.
     * Fires OnRaceListReady so Blueprint builds the initial 8-card grid.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds OnHalfRaceAutoSelected before destruction.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player clicks a race card on Screen 1.
     * Forwards the choice to VCharacterCreationManager::SetRaceChoice(), which
     * auto-determines the half-race and fires OnHalfRaceAutoSelected.
     *
     * @param Race  The race the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Race Select")
    void NotifyRaceClicked(EVRaceType Race);

    /**
     * Returns the EVHalfRaceType that corresponds to the given race.
     * Delegates to VCharacterCreationManager::GetHalfRaceForRace().
     * Blueprint uses this to show half-race details on race card hover (before commit).
     *
     * @param Race  Primary race to look up.
     * @return      Corresponding half-race variant.
     */
    UFUNCTION(BlueprintPure, Category = "Race Select")
    EVHalfRaceType GetHalfRaceForRace(EVRaceType Race) const;

    /**
     * Returns the EVRaceType currently selected in the draft, and whether
     * a selection has been made. Blueprint uses this to highlight the active card.
     *
     * @param bOutRaceChosen  Set to true if the player has explicitly chosen a race.
     * @return                The currently selected race (only valid when bOutRaceChosen is true).
     */
    UFUNCTION(BlueprintPure, Category = "Race Select")
    EVRaceType GetSelectedRace(bool& bOutRaceChosen) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired from NativeConstruct once the manager is cached.
     * Blueprint uses this to build the 8 race card widgets.
     * The race enum values to display are: Rimvael, Aethori, Maren, Embral,
     * Dwarf, LuminaeFae, Umbrel, Ferali (in GDD display order).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Race Select")
    void OnRaceListReady();

    /**
     * Fired when a race card is clicked — tells Blueprint which race is now active
     * so it can highlight the card and enable the Next button.
     *
     * @param SelectedRace  The race the player just chose.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Race Select")
    void OnRaceSelected(EVRaceType SelectedRace);

    /**
     * Fired when VCharacterCreationManager::OnHalfRaceAutoSelected broadcasts.
     * Blueprint populates the Screen 2 confirmation panel (name + passive text)
     * before the master widget transitions to Screen 2.
     *
     * @param HalfRace  The auto-selected half-race variant for the chosen race.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Race Select")
    void OnHalfRaceReady(EVHalfRaceType HalfRace);


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<class UVCharacterCreationManager> CachedCreationManager;

    /**
     * Delegate handler — receives the auto-selected half-race from the manager
     * and fires OnHalfRaceReady for Blueprint to populate Screen 2.
     */
    UFUNCTION()
    void HandleHalfRaceAutoSelected(EVHalfRaceType HalfRace);
};
