#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VCityStanding.generated.h"

// Broadcast when a city's standing tier changes (crosses a threshold up or down).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCityStandingChanged,
    FName, CityID, EVStandingLevel, OldLevel, EVStandingLevel, NewLevel);

/**
 * UVCityStanding
 *
 * A UGameInstanceSubsystem that tracks the player's reputation with each of
 * the 9 named cities in Valdruun, independently.
 *
 * STANDING TIERS (GDD § 7.5, ARCHITECTURE.md § 6)
 * ──────────────────────────────────────────────────
 * Each city has one of six reputation tiers:
 *   Exiled (0):     Guards attack on sight. No shop access.
 *   Suspicious (1): Prices +20%, limited quest access, NPCs guarded.
 *   Neutral (2):    Standard access. Default for most races in most cities.
 *   Known (3):      Minor perks; some NPCs offer extended dialogue.
 *   Honored (4):    Shop prices -10%, priority intel, unique quest access.
 *   Revered (5):    Shop prices -20%, secret stock, hidden quests, NPC recruitment.
 *
 * Standing is stored as an integer in range [0, 5] for smooth delta operations.
 * EVStandingLevel enum values map 1:1 to these integers.
 *
 * STARTING STANDING
 * ──────────────────
 * Most races start at Neutral (2) in most cities.
 * Some races have different starting values:
 *   e.g. Ferali may start Suspicious in human cities (Selmyra, Fraterna).
 *   e.g. Rimvael start Known in Rimvael Ascendancy territories.
 * The character creation system calls SetStartingStanding() per city when
 * the player confirms their race choice. See VProtagonist::ApplyRaceStartingStanding().
 *
 * STANDING CHANGES
 * ─────────────────
 * Call ModifyStanding(CityID, Delta) for all in-game standing changes.
 * Delta is an integer (+1 to +5, -1 to -30 for major betrayals, etc.).
 * Standing is clamped to [0, 5] — it never wraps or overflows.
 * OnCityStandingChanged broadcasts only if the standing tier actually changes.
 *
 * PRICE MODIFIERS
 * ────────────────
 * GetShopPriceMultiplier() returns a multiplier for shop prices:
 *   Exiled:     No access (treated as infinity; caller should block purchase)
 *   Suspicious: ×1.20 (SuspiciousShopPremium from VGameConstants.h)
 *   Neutral:    ×1.00
 *   Known:      ×1.00
 *   Honored:    ×0.90 (-10%, HonoredShopDiscount from VGameConstants.h)
 *   Revered:    ×0.80 (-20%, ReveredShopDiscount from VGameConstants.h)
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores the standing map as TMap<FName, int32>.
 * Standing never resets on story events (GDD § 7.5).
 *
 * GDD reference:       § 7.5 — City Standing
 * ARCHITECTURE.md ref: § 6 — VCityStanding
 */
UCLASS()
class VALDRUUN_API UVCityStanding : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes all 9 cities at Neutral standing (value 2).
     * VSaveManager restores saved standings on load via RestoreFromSaveData().
     * Character creation calls SetStartingStanding() after initialization
     * to apply race-based adjustments.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // SETUP (Character Creation)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Override the starting standing for a specific city.
     * Called by VProtagonist::ApplyRaceStartingStanding() after character creation
     * to apply race-based reputation differences.
     * Does NOT broadcast OnCityStandingChanged — this is initialization, not play.
     *
     * @param CityID   City FName from VCityIDs namespace (VTypes.h).
     * @param Level    The starting standing level for this city.
     */
    UFUNCTION(BlueprintCallable, Category = "City Standing")
    void SetStartingStanding(FName CityID, EVStandingLevel Level);


    // ─────────────────────────────────────────────────────────────────────
    // MODIFYING STANDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply a standing delta to the given city.
     * Delta is clamped so the result stays within [CityStandingMin, CityStandingMax].
     * Broadcasts OnCityStandingChanged only if the standing TIER changes
     * (e.g. Neutral → Known), not on every fractional point change.
     *
     * Typical deltas:
     *   Quest completion (+5), Major favour (+10), Dialogue choice (+1–3)
     *   Minor offence (-2), Quest failure (-5), Major betrayal (-20–30)
     *
     * @param CityID  The city to modify.
     * @param Delta   Signed integer change to standing points.
     */
    UFUNCTION(BlueprintCallable, Category = "City Standing")
    void ModifyStanding(FName CityID, int32 Delta);

    /**
     * Directly set a city's standing to an exact tier.
     * Use only for narrative events that demand a specific standing result
     * regardless of current value. Prefer ModifyStanding() for incremental changes.
     * Broadcasts OnCityStandingChanged if the tier changes.
     *
     * @param CityID  The city to set.
     * @param Level   The exact standing level to assign.
     */
    UFUNCTION(BlueprintCallable, Category = "City Standing")
    void SetStanding(FName CityID, EVStandingLevel Level);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the standing tier for the given city.
     * Returns Neutral for any city not explicitly registered.
     *
     * @param CityID  The city to query.
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    EVStandingLevel GetStanding(FName CityID) const;

    /**
     * Returns the standing as an integer (0–5) for save/load and UI display.
     *
     * @param CityID  The city to query.
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    int32 GetStandingValue(FName CityID) const;

    /**
     * Returns true if the player is Exiled from this city.
     * Used by guard AI and shop keepers to block access.
     *
     * @param CityID  The city to query.
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    bool IsExiled(FName CityID) const;

    /**
     * Returns true if the player's standing is Revered in this city.
     * VShopWidget uses this to conditionally show secret stock.
     *
     * @param CityID  The city to query.
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    bool IsRevered(FName CityID) const;

    /**
     * Returns the shop price multiplier for the given city based on standing.
     * Callers should multiply item base price by this value.
     *
     *   Exiled:     -1.0f (sentinel — caller must handle "no access" case)
     *   Suspicious:  1.20 (SuspiciousShopPremium)
     *   Neutral:     1.00
     *   Known:       1.00
     *   Honored:     0.90 (HonoredShopDiscount)
     *   Revered:     0.80 (ReveredShopDiscount)
     *
     * @param CityID  The city where the shop is located.
     * @return        Price multiplier or -1.0 for Exiled (no access).
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    float GetShopPriceMultiplier(FName CityID) const;

    /**
     * Returns all city standings as a TMap<FName, int32> for serialization.
     * VSaveManager calls this when writing the save file.
     */
    UFUNCTION(BlueprintPure, Category = "City Standing")
    TMap<FName, int32> GetAllStandings() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore all city standings from a save file.
     * Called by VSaveManager when loading a game.
     * Clamps all restored values to valid range.
     *
     * @param SavedStandings  Map of CityID FName -> integer standing value (0–5).
     */
    UFUNCTION(BlueprintCallable, Category = "City Standing")
    void RestoreFromSaveData(const TMap<FName, int32>& SavedStandings);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a standing tier changes (not on every delta).
     * Guard AI, NPC dialogue, and shop systems listen to this.
     */
    UPROPERTY(BlueprintAssignable, Category = "City Standing")
    FOnCityStandingChanged OnCityStandingChanged;


private:

    /**
     * Per-city standing stored as integer 0–5.
     * Integer storage (not EVStandingLevel) enables smooth delta arithmetic.
     * Converted to EVStandingLevel by IntToStanding() on queries.
     */
    UPROPERTY()
    TMap<FName, int32> CityStandingValues;

    /**
     * Convert an integer [0, 5] to its EVStandingLevel enum value.
     * Used when broadcasting delegates and returning query results.
     *
     * @param Value  Integer standing value (will be clamped to valid range).
     * @return       The corresponding EVStandingLevel.
     */
    EVStandingLevel IntToStanding(int32 Value) const;

    /**
     * Apply a standing change, clamp, detect tier crossing, and broadcast delegate.
     * Called internally by both ModifyStanding() and SetStanding().
     *
     * @param CityID    The city being modified.
     * @param NewValue  The new integer standing value (pre-clamping).
     */
    void ApplyStandingChange(FName CityID, int32 NewValue);
};
