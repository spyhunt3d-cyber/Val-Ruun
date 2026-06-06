// VCampRestWidget.h
//
// Confirmation and feedback screen for the field camp rest mechanic.
// Shown when the player selects "Make Camp" from the pause menu or
// interacts with a campfire trigger in the overworld.
//
// RESPONSIBILITIES
// ─────────────────────────────────────────────────────────────────────────────
// C++ (this class):
//   • Queries UVCampRestSystem for CanRest(), GetCurrentRestorePercent(),
//     GetCurrentDawnEncounterChance() to populate the info panel.
//   • Provides ConfirmRest() (called by Blueprint button) and CancelRest().
//   • Binds to UVCampRestSystem::OnCampRestComplete and fires the
//     OnRestComplete BIE so Blueprint can play the dawn transition.
//   • Computes the HP/MP "before → after" values for the party stats display.
//   • Exposes GetPartyRestPreview() to let Blueprint populate each member row.
//
// Blueprint (WBP_CampRestWidget):
//   • UMG layout: header, party stat rows (HP before/after), dawn risk text,
//     "Make Camp" confirm button, "Cancel" button.
//   • All animations (fade, text transitions) are Blueprint-only.
//   • Implements all BIEs listed below.
//
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────
//   1. VHUD Blueprint adds this widget at ZOrder 45 when the player opens
//      the camp menu (from pause screen or campfire interactable).
//   2. NativeConstruct() caches the subsystem and queries current state.
//   3. Player clicks "Make Camp" → ConfirmRest() → BeginCampRest() fires.
//   4. VCampRestSystem broadcasts OnCampRestBegun (Blueprint handles night fade).
//   5. VCampRestSystem broadcasts OnCampRestComplete → OnRestComplete BIE fires.
//   6. Blueprint removes this widget and shows the dawn encounter or resumes.
//
// Phase 108 — Camp Rest System

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCampRestWidget.generated.h"

// Forward declarations
class UVCampRestSystem;


/**
 * FVCampRestMemberPreview
 *
 * Data bundle for one party member's HP/MP preview row.
 * C++ fills this; Blueprint reads it to populate each row widget.
 */
USTRUCT(BlueprintType)
struct FVCampRestMemberPreview
{
    GENERATED_BODY()

    /** Display name of the character (e.g. "Keth", "Protagonist"). */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    FText DisplayName;

    /** HP before resting (current HP). */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 CurrentHP = 0;

    /** HP after resting (current + restore, clamped to max). */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 PreviewHP = 0;

    /** Maximum HP (for percentage bar display). */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 MaxHP = 0;

    /** MP before resting. */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 CurrentMP = 0;

    /** MP after resting (current + restore, clamped to max). */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 PreviewMP = 0;

    /** Maximum MP. */
    UPROPERTY(BlueprintReadOnly, Category = "Camp Rest")
    int32 MaxMP = 0;
};


/**
 * UVCampRestWidget
 *
 * Camp rest confirmation screen. C++ owns the state queries and button logic;
 * Blueprint implements all UMG layout and animations.
 *
 * Add WBP_CampRestWidget to the HUD viewport at ZOrder 45 when the player
 * triggers the camp rest option.
 *
 * Phase 108 — Camp Rest System
 */
UCLASS(Abstract)
class VGAME_API UVCampRestWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // BUTTON ACTIONS — called from Blueprint button OnClicked
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player clicks "Make Camp".
     * Calls UVCampRestSystem::BeginCampRest(). The rest sequence runs
     * synchronously; OnRestComplete fires when it is done.
     * Does nothing if a rest is already in progress (bIsResting guard).
     */
    UFUNCTION(BlueprintCallable, Category = "Camp Rest")
    void ConfirmRest();

    /**
     * Called when the player clicks "Cancel" or dismisses the screen.
     * Removes this widget from the viewport.
     */
    UFUNCTION(BlueprintCallable, Category = "Camp Rest")
    void CancelRest();


    // ─────────────────────────────────────────────────────────────────────
    // DATA QUERIES — called from Blueprint to populate UI text
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the HP/MP before/after preview for all active party members.
     * Call this in NativeConstruct or OnInitialized on the Blueprint side to
     * populate the party stat rows. Array order: protagonist first, then companions.
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    TArray<FVCampRestMemberPreview> GetPartyRestPreview() const;

    /**
     * Returns the restore percentage for display in the info panel.
     * Example: returns 0.60 — Blueprint shows "Restores 60% HP/MP".
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    float GetRestorePercent() const;

    /**
     * Returns the dawn encounter chance for the current difficulty.
     * Example: returns 0.20 — Blueprint shows "20% dawn encounter risk".
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    float GetDawnEncounterChance() const;

    /**
     * Returns true if the camp rest option is currently available.
     * Blueprint can call this on NativeConstruct to auto-disable the Confirm
     * button if conditions changed between the menu opening and this widget being created.
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    bool IsRestAvailable() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when ConfirmRest() is called and the rest sequence begins.
     * Blueprint should disable the Confirm/Cancel buttons and start any
     * "fade to night" transition here.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Camp Rest")
    void OnRestConfirmed();

    /**
     * Fires when the camp rest sequence is fully complete (dawn transition done).
     * Blueprint plays the dawn fade-in, then removes this widget.
     *
     * @param bHadDawnEncounter  If true the encounter is already in progress.
     * @param GoldFound          Gold looted from ambushers (0 if peaceful).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Camp Rest")
    void OnRestComplete(bool bHadDawnEncounter, int32 GoldFound);

    /**
     * Fires when the data is ready for Blueprint to populate the UI rows.
     * Called at the end of NativeConstruct so Blueprint can bind text fields.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Camp Rest")
    void OnWidgetDataReady();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /** Cached camp rest subsystem — queried for CanRest, chances, and BeginCampRest. */
    UPROPERTY()
    TObjectPtr<UVCampRestSystem> CachedCampRestSystem;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to UVCampRestSystem::OnCampRestComplete.
     * Unbinds itself after firing (rest can only complete once per widget lifetime).
     * Calls OnRestComplete BIE to let Blueprint play the dawn transition.
     */
    UFUNCTION()
    void HandleCampRestComplete(bool bHadDawnEncounter, int32 GoldFound);
};
