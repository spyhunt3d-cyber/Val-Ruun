#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VOriginSelectWidget.generated.h"

// Forward declarations
class UVCharacterCreationManager;


// =============================================================================
// FVOriginChoiceData
// =============================================================================

/**
 * FVOriginChoiceData
 *
 * Display data for one origin card on Screen 6. Four origins are shown.
 * Defined here (not in a DataAsset) because origins are fixed — there are
 * exactly four of them with hardcoded bonus effects per GDD § 7.
 *
 * Blueprint uses this struct to populate each origin card's text fields.
 */
USTRUCT(BlueprintType)
struct FVOriginChoiceData
{
    GENERATED_BODY()

    /** Card index (0–3). Matches FVCreationDraft::OriginChoice. */
    UPROPERTY(BlueprintReadOnly)
    int32 Index = 0;

    /** Short name shown as the card header. */
    UPROPERTY(BlueprintReadOnly)
    FText DisplayName;

    /** 1–2 sentence flavor description of the origin background. */
    UPROPERTY(BlueprintReadOnly)
    FText Description;

    /** Brief summary of the mechanical bonus this origin grants. */
    UPROPERTY(BlueprintReadOnly)
    FText BonusDescription;
};


// =============================================================================
// UVOriginSelectWidget
// =============================================================================

/**
 * UVOriginSelectWidget
 *
 * Screen 6 of character creation — origin background selection.
 *
 * Four origin cards are shown. The player picks one, which determines their
 * opening reputation or access flag bonus when creation completes.
 * This is the final screen before FinalizeCreation() is triggered.
 *
 * FOUR ORIGINS (GDD § 7)
 * ───────────────────────
 *   0 — "Selmyran local"
 *       Born in the northern plains. You know the roads.
 *       Bonus: Selmyra City Standing +5
 *
 *   1 — "Traveling scholar"
 *       Spent years documenting the known world.
 *       Bonus: Unveiled Rank +1 tier (via "Origin_Scholar" quest flag)
 *
 *   2 — "Ferakhul trader"
 *       Ran cargo across the southern pass. Connections run deep.
 *       Bonus: Ferakhul City Standing +5
 *
 *   3 — "Former Maren agent"
 *       You were briefed. You were trusted. You walked away.
 *       Bonus: Maren Tidal Court access (via "MarenTidalCourt_Access" quest flag)
 *
 * The bonus descriptions above are also what VCharacterCreationManager::ApplyOriginBonus()
 * implements — keep these in sync if origins change.
 *
 * GDD reference: § 7 — Character Creation Screen 6; § 8 — City Standing
 * Phase 31 — Character Creation Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVOriginSelectWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager and fires OnOriginListReady with
     * pre-built FVOriginChoiceData structs for all four origins so Blueprint
     * can populate the four cards without any hardcoded text in Blueprint.
     */
    virtual void NativeConstruct() override;

    /**
     * No persistent delegate bindings to remove.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player clicks an origin card.
     * Forwards the index to VCharacterCreationManager::SetOriginChoice().
     * Fires OnOriginSelected.
     *
     * @param Index  0–3, matching FVOriginChoiceData::Index.
     */
    UFUNCTION(BlueprintCallable, Category = "Origin Select")
    void NotifyOriginClicked(int32 Index);

    /**
     * Returns the currently selected origin index from the draft (-1 if unset)
     * and whether an origin has been chosen. Blueprint uses this to restore
     * the highlighted card state (unlikely needed — Origin is the last screen,
     * so Back from it just shows Screen 5).
     *
     * @param bOutChosen  Set to true if the player has made a choice.
     * @return            The selected origin index, or -1 if none yet.
     */
    UFUNCTION(BlueprintPure, Category = "Origin Select")
    int32 GetSelectedOriginIndex(bool& bOutChosen) const;

    /**
     * Builds and returns the FVOriginChoiceData for the given origin index.
     * Static so Blueprint can call it without an instance (e.g. for tooltip previews).
     * All origin text is defined here in C++ — no DataAsset needed for 4 fixed entries.
     *
     * @param Index  Origin index 0–3.
     * @return       The populated display struct. Returns empty struct for out-of-range index.
     */
    UFUNCTION(BlueprintPure, Category = "Origin Select")
    static FVOriginChoiceData GetOriginData(int32 Index);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired from NativeConstruct with all four origin data structs.
     * Blueprint iterates the array and creates four origin card widgets.
     *
     * @param AllOrigins  Array of four FVOriginChoiceData structs (index 0–3).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Origin Select")
    void OnOriginListReady(const TArray<FVOriginChoiceData>& AllOrigins);

    /**
     * Fired when the player clicks an origin card.
     * Blueprint shows the selection ring on the chosen card.
     *
     * @param SelectedIndex  The origin index (0–3) that was just chosen.
     * @param ChoiceData     The display data struct for the selected origin.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Origin Select")
    void OnOriginSelected(int32 SelectedIndex, const FVOriginChoiceData& ChoiceData);


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UVCharacterCreationManager> CachedCreationManager;
};
