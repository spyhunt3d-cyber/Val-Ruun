#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"    // EVRaceType, EVHalfRaceType, EVClassType, EVWeaponType
#include "VCreationPreviewWidget.generated.h"


// =============================================================================
// UVCreationPreviewWidget
// =============================================================================

/**
 * UVCreationPreviewWidget
 *
 * Persistent left-panel widget shown throughout all six character creation screens.
 * Displays a live preview of the shadow protagonist that updates as the player
 * makes each selection.
 *
 * SHADOW PROTAGONIST VISUAL (GDD § 6, art direction § 5)
 * ───────────────────────────────────────────────────────
 * The protagonist starts as a featureless silhouette:
 *   - Fill color: #0A0C14 (near-black with a dark-blue tint)
 *   - Edge transparency: 15% (soft edge dissolve)
 *   - Two white particle eye-lights (Niagara system, subtle pulse)
 * When ResolveFromShadow() is called at creation complete, the Material Parameter
 * Collection (ShadowMPC) drives a 12-frame / 0.4s crossfade from shadow to character.
 * Blueprint drives this via the OnResolveShadow event below.
 *
 * LIVE PREVIEW BEHAVIOR
 * ─────────────────────
 * NativeConstruct binds to VCharacterCreationManager::OnDraftUpdated.
 * Each time the draft changes, RefreshPreview() reads the current draft and
 * fires OnPreviewUpdated with all current choices so Blueprint can update:
 *   - Race badge icon
 *   - Half-race passive label (visible after Screen 1 complete)
 *   - Name label (visible after Screen 3 commit)
 *   - Class badge icon + theme color (visible after Screen 4 complete)
 *   - Weapon icon (visible after Screen 5 complete)
 *   - Origin name label (visible after Screen 6 complete)
 *
 * GDD reference: § 6 — Shadow Protagonist; § 7 — Character Creation
 * Phase 31 — Character Creation Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVCreationPreviewWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager and binds to OnDraftUpdated.
     * Also fires an initial RefreshPreview() so the panel shows correct state
     * if the widget is created mid-session (unlikely, but safe to handle).
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds OnDraftUpdated before destruction to prevent stale delegate callbacks.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PREVIEW CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads the current draft from VCharacterCreationManager and fires
     * OnPreviewUpdated so Blueprint updates every display field.
     * Called automatically via the OnDraftUpdated delegate binding;
     * Blueprint may also call this manually if needed.
     */
    UFUNCTION(BlueprintCallable, Category = "Creation Preview")
    void RefreshPreview();

    /**
     * Shows or hides the half-race passive text row.
     * Called by VCharacterCreationManager::OnScreenChanged (via Blueprint binding)
     * when the flow advances past Screen 1 to reveal the half-race details.
     *
     * @param bVisible  True to show the half-race row, false to hide it.
     */
    UFUNCTION(BlueprintCallable, Category = "Creation Preview")
    void SetHalfRaceVisible(bool bVisible);

    /**
     * Triggers the 12-frame / 0.4s shadow dissolve on the preview portrait.
     * Called by Blueprint when FinalizeCreation completes (OnCreationComplete fires).
     * Blueprint is responsible for driving the ShadowMPC timeline — this function
     * only fires the BlueprintImplementableEvent as a signal to start the animation.
     */
    UFUNCTION(BlueprintCallable, Category = "Creation Preview")
    void TriggerShadowResolve();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired whenever the draft changes. Blueprint updates all visible labels and icons.
     *
     * @param Race          Currently chosen primary race (check bRaceChosen on draft).
     * @param HalfRace      Auto-determined half-race variant.
     * @param CharacterName Current name string (may be empty if not yet entered).
     * @param ChosenClass   Currently chosen class (check bClassChosen on draft).
     * @param ChosenWeapon  Currently chosen weapon (check bWeaponChosen on draft).
     * @param OriginIndex   Currently chosen origin index (-1 if not yet chosen).
     * @param bRaceChosen   True if the player has explicitly clicked a race.
     * @param bClassChosen  True if the player has explicitly clicked a class.
     * @param bWeaponChosen True if the player has explicitly clicked a weapon.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Creation Preview")
    void OnPreviewUpdated(
        EVRaceType  Race,
        EVHalfRaceType HalfRace,
        const FString& CharacterName,
        EVClassType ChosenClass,
        EVWeaponType ChosenWeapon,
        int32       OriginIndex,
        bool        bRaceChosen,
        bool        bClassChosen,
        bool        bWeaponChosen);

    /**
     * Fired when the shadow resolve animation should begin (12 frames / 0.4s).
     * Blueprint drives the ShadowMPC material parameter collection to crossfade
     * the silhouette portrait into the full character sprite.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Creation Preview")
    void OnResolveShadow();


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<class UVCharacterCreationManager> CachedCreationManager;

    /**
     * Handler bound to VCharacterCreationManager::OnDraftUpdated.
     * Calls RefreshPreview() each time any draft field changes.
     */
    UFUNCTION()
    void HandleDraftUpdated();
};
