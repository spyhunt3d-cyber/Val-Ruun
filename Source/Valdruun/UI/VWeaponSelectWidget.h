#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"              // EVWeaponType, EVClassType
#include "VWeaponSelectWidget.generated.h"

// Forward declarations
class UVCharacterCreationManager;
class UVClassDisplayData;


// =============================================================================
// UVWeaponSelectWidget
// =============================================================================

/**
 * UVWeaponSelectWidget
 *
 * Screen 5 of character creation — starting weapon selection.
 *
 * WEAPON GRID
 * ───────────
 * 13 weapon cards displayed in a grid. Each card shows:
 *   - Weapon name
 *   - A short description of the weapon's playstyle
 *   - "Recommended" badge: highlighted when the weapon appears in the
 *     chosen class's RecommendedWeapons list (from UVClassDisplayData)
 *
 * The "Recommended" badge is the only class-specific behavior on this screen.
 * The player can still choose any weapon — it is their starting weapon, not
 * their only weapon. Recommendations are just a helpful guide.
 *
 * THIRTEEN WEAPONS (GDD § 5)
 * ──────────────────────────
 *   Longsword / Greatsword / Dagger / Spear / Axe / Hammer /
 *   Bow / Crossbow / Staff / Tome / Catalyst / Shield / Gauntlets
 *
 * GDD reference: § 5 — Weapons; § 7 — Character Creation Screen 5
 * Phase 31 — Character Creation Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVWeaponSelectWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCharacterCreationManager, reads the confirmed class, and fires
     * OnWeaponListReady so Blueprint builds the 13 weapon cards with correct
     * "Recommended" highlights applied.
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
     * Called by Blueprint when the player clicks a weapon card.
     * Forwards the choice to VCharacterCreationManager::SetWeaponChoice().
     * Fires OnWeaponSelected.
     *
     * @param Weapon  The weapon the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Weapon Select")
    void NotifyWeaponClicked(EVWeaponType Weapon);

    /**
     * Returns whether the given weapon is recommended for the confirmed class.
     * Blueprint uses this to show the "Recommended" badge on each card.
     * Returns false if no class data asset is found (safe default — no badge shown).
     *
     * @param Weapon  Weapon type to check.
     * @return        True if this weapon is in the confirmed class's RecommendedWeapons.
     */
    UFUNCTION(BlueprintPure, Category = "Weapon Select")
    bool IsWeaponRecommended(EVWeaponType Weapon) const;

    /**
     * Returns the EVWeaponType currently confirmed in the draft and whether
     * a selection has been made. Blueprint uses this to restore the highlighted
     * card when returning from Screen 6 via the Back button.
     *
     * @param bOutWeaponChosen  Set to true if the player has explicitly chosen a weapon.
     * @return                  The currently confirmed weapon.
     */
    UFUNCTION(BlueprintPure, Category = "Weapon Select")
    EVWeaponType GetSelectedWeapon(bool& bOutWeaponChosen) const;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER-ASSIGNED DATA ASSETS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Class display data assets — used to read RecommendedWeapons for the chosen class.
     * The same map used by VClassSelectWidget; assign in BP_VWeaponSelectWidget.
     * Keyed by EVClassType cast to uint8.
     *
     * Only the entry matching the confirmed class is ever read on this screen.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon Select")
    TMap<uint8, TObjectPtr<UVClassDisplayData>> ClassDisplayDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired from NativeConstruct once the manager is ready.
     * Blueprint builds the 13 weapon card widgets and calls IsWeaponRecommended()
     * on each to decide whether to show the "Recommended" badge.
     *
     * @param RecommendedClass  The class whose recommendations should be highlighted.
     *                          Blueprint may display "Recommended for <ClassName>" label.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Weapon Select")
    void OnWeaponListReady(EVClassType RecommendedClass);

    /**
     * Fired when the player clicks and commits a weapon card.
     * Blueprint shows the selection ring on the clicked card.
     *
     * @param SelectedWeapon  The weapon that was just confirmed.
     * @param bIsRecommended  True if this weapon is recommended for the chosen class.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Weapon Select")
    void OnWeaponSelected(EVWeaponType SelectedWeapon, bool bIsRecommended);


private:

    /** Cached VCharacterCreationManager reference — set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UVCharacterCreationManager> CachedCreationManager;

    /**
     * Returns the class display data for the currently confirmed class, or nullptr.
     * Used internally to call IsWeaponRecommended() on the data asset.
     */
    UVClassDisplayData* GetConfirmedClassDisplayData() const;
};
