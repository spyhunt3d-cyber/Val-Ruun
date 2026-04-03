#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"              // EVClassType
#include "Classes/VClassDisplayData.h"  // UVClassDisplayData, FVStatGrowthProfile
#include "VClassSelectWidget.generated.h"

// Forward declarations
class UVCharacterCreationManager;
class UVClassDisplayData;


// =============================================================================
// UVClassSelectWidget
// =============================================================================

/**
 * UVClassSelectWidget
 *
 * Screen 4 of character creation — class selection with Progression Preview panel.
 *
 * CLASS GRID
 * ──────────
 * Eleven class cards arranged in a grid. Each card shows:
 *   - Class name and short description (from UVClassDisplayData)
 *   - Class theme color accent
 *   - Class portrait texture
 *   - Stat growth grade row (S/A/B/C/D from FVStatGrowthProfile)
 *   - Recommended weapon icons (from RecommendedWeapons array)
 *
 * Clicking a card calls SetClassChoice() on VCharacterCreationManager.
 * Hovering a card fires OnClassHovered so Blueprint can update the preview panel
 * without committing the choice.
 *
 * PROGRESSION PREVIEW PANEL
 * ─────────────────────────
 * A persistent right-side panel that updates on hover and on click.
 * Shows three landmark progression milestones to give players a long-term
 * goal preview without revealing full skill trees:
 *
 *   1. LEVEL 20 MASTERY BONUS
 *      Displays MasteryStatDisplayName from UVClassDisplayData.
 *      Format: "<StatName> Mastery at Level 20"
 *      Example: "DEF Mastery at Level 20" (Gravewarden)
 *
 *   2. SIGNATURE SKILL (Level 16) — "Signature" badge
 *      Displays SignatureSkillName only (no effect description).
 *      Badge text: "Unlocked at Level 16"
 *      Example: "Worldsplitter" (Ruinedge)
 *
 *   3. FORBIDDEN TECHNIQUE (Level 25) — "Forbidden" badge
 *      Displays ForbiddenTechniqueName + ForbiddenTechniqueHint.
 *      Badge text: "Unlocked at Level 25"
 *      Hint is vague — never reveals full effect (e.g. "Allows an act that
 *      should never be done.").
 *      Example: "Null Severance" + hint (Ruinedge)
 *
 * VGameConstants::SignatureSkillMinLevel = 16
 * VGameConstants::ForbiddenTechniqueMinLevel = 25
 *
 * ELEVEN PLAYABLE CLASSES (GDD § 11)
 * ────────────────────────────────────
 *   Ruinedge / Mirrorclad / Gravewarden / Loomcaster / Nullhunter /
 *   Spiritcaller / Veilthread / Voidtracker / Stormcaller /
 *   ResonanceBlade / BloodriteHealer
 *
 * GDD reference: § 11 — All 11 classes; § 7 — Character Creation Screen 4
 * Phase 31 — Character Creation Screen (includes Progression Preview fix)
 */
UCLASS(Abstract)
class VALDRUUN_API UVClassSelectWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager and fires OnClassListReady so Blueprint
     * builds the 11 class card grid using the provided ClassDisplayDataAssets.
     */
    virtual void NativeConstruct() override;

    /**
     * No persistent delegate bindings to unbind — VClassSelectWidget only responds
     * to direct Blueprint calls, not manager delegates.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player hovers over a class card.
     * Updates the Progression Preview panel WITHOUT committing the class choice.
     * Fires OnClassHovered and OnProgressionPreviewReady (if data is available).
     *
     * @param Class  The class card being hovered.
     */
    UFUNCTION(BlueprintCallable, Category = "Class Select")
    void NotifyClassHovered(EVClassType Class);

    /**
     * Called by Blueprint when the player clicks (commits) a class card.
     * Forwards the choice to VCharacterCreationManager::SetClassChoice().
     * Also updates the Progression Preview panel to the confirmed class.
     * Fires OnClassSelected.
     *
     * @param Class  The class the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Class Select")
    void NotifyClassClicked(EVClassType Class);

    /**
     * Clears the hover state when the cursor leaves all class cards.
     * Blueprint calls this from the card's OnMouseLeave event.
     * If a class is already confirmed (bClassChosen), the preview stays
     * on the confirmed class; otherwise the panel shows the last-hovered class.
     */
    UFUNCTION(BlueprintCallable, Category = "Class Select")
    void NotifyHoverCleared();

    /**
     * Returns the EVClassType currently confirmed in the draft and whether
     * a selection has been made. Blueprint uses this to highlight the active card
     * when re-opening the screen (e.g. after pressing Back from Screen 5).
     *
     * @param bOutClassChosen  Set to true if the player has explicitly clicked a class.
     * @return                 The currently confirmed class (only valid when bOutClassChosen is true).
     */
    UFUNCTION(BlueprintPure, Category = "Class Select")
    EVClassType GetSelectedClass(bool& bOutClassChosen) const;

    /**
     * Returns the display data asset for the given class, or nullptr if not found.
     * Blueprint calls this to populate individual class card widgets from the
     * ClassDisplayDataAssets array.
     *
     * @param Class  The class type to look up.
     * @return       The data asset, or nullptr if no asset was assigned for that class.
     */
    UFUNCTION(BlueprintPure, Category = "Class Select")
    UVClassDisplayData* GetDisplayDataForClass(EVClassType Class) const;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER-ASSIGNED DATA ASSETS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display data assets for all 11 classes — assigned in BP_VClassSelectWidget
     * class defaults. Keyed by EVClassType cast to uint8 for O(1) lookup.
     *
     * Asset naming convention:
     *   DA_ClassDisplay_Ruinedge, DA_ClassDisplay_Mirrorclad, ..., DA_ClassDisplay_BloodriteHealer
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Class Select")
    TMap<uint8, TObjectPtr<UVClassDisplayData>> ClassDisplayDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired from NativeConstruct once the manager and asset map are ready.
     * Blueprint iterates ClassDisplayDataAssets to build the 11 class card widgets.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Class Select")
    void OnClassListReady();

    /**
     * Fired when the player hovers a class card (no commit yet).
     * Blueprint highlights the hovered card with a temporary border.
     *
     * @param HoveredClass  The class being hovered.
     * @param DisplayData   The data asset for that class (may be null — Blueprint should guard).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Class Select")
    void OnClassHovered(EVClassType HoveredClass, UVClassDisplayData* DisplayData);

    /**
     * Fired when the player clicks and commits a class card.
     * Blueprint highlights the confirmed card with a permanent selection ring.
     *
     * @param SelectedClass  The class that was just confirmed.
     * @param DisplayData    The data asset for that class (may be null).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Class Select")
    void OnClassSelected(EVClassType SelectedClass, UVClassDisplayData* DisplayData);

    /**
     * Fired from NotifyClassHovered and NotifyClassClicked to update the
     * Progression Preview right-side panel.
     *
     * Receives all three milestone text fields from UVClassDisplayData so Blueprint
     * can populate the panel in one event rather than querying fields individually.
     *
     * @param DisplayData              The display data asset for the previewed class.
     * @param MasteryDisplayText       e.g. "DEF Mastery at Level 20"
     * @param SignatureSkillName       e.g. "Tombwall"    (name only, Lv16)
     * @param SignatureSkillLevel      Always VGameConstants::SignatureSkillMinLevel (16)
     * @param ForbiddenTechniqueName   e.g. "Null Severance"   (name only, Lv25)
     * @param ForbiddenTechniqueLevel  Always VGameConstants::ForbiddenTechniqueMinLevel (25)
     * @param ForbiddenTechniqueHint   Vague one-liner teaser, never reveals the full effect.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Class Select")
    void OnProgressionPreviewReady(
        UVClassDisplayData* DisplayData,
        const FText& MasteryDisplayText,
        const FText& SignatureSkillName,
        int32        SignatureSkillLevel,
        const FText& ForbiddenTechniqueName,
        int32        ForbiddenTechniqueLevel,
        const FText& ForbiddenTechniqueHint);


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UVCharacterCreationManager> CachedCreationManager;

    /** The class card currently being hovered (not committed). NAME_None when cleared. */
    EVClassType LastHoveredClass = EVClassType::Ruinedge;

    /** True while a card is being hovered (distinct from bClassChosen on the draft). */
    bool bHoveringACard = false;

    /**
     * Fires OnProgressionPreviewReady for the given class using the correct
     * level constants from VGameConstants so no magic numbers appear in the event call.
     * Called by both NotifyClassHovered and NotifyClassClicked.
     *
     * @param Class  The class whose preview data to broadcast.
     */
    void BroadcastProgressionPreview(EVClassType Class);
};
