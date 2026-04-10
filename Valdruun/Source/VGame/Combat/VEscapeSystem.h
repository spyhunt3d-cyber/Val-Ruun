#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VEscapeSystem.generated.h"

// Forward declarations
class AVBaseCharacter;
class AVBossCharacter;
class AVEnemyCharacter;
class UVInventoryComponent;
class UVCombatComponent;

/**
 * FVEscapeResult
 *
 * Returned by AttemptEscape() to tell the caller what happened
 * and what the player should see.
 *
 * Phase 64 — Combat Utility Systems
 */
USTRUCT(BlueprintType)
struct VGAME_API FVEscapeResult
{
    GENERATED_BODY()

    /** True = party successfully escaped the encounter. */
    UPROPERTY(BlueprintReadOnly, Category = "Escape")
    bool bEscapeSucceeded = false;

    /**
     * True = a SmokeBomb was consumed to guarantee the escape.
     * Blueprint uses this to play the smoke-cloud VFX.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Escape")
    bool bUsedSmokeBomb = false;

    /**
     * True = escape was blocked because this is a boss encounter.
     * Blueprint shows the "Cannot flee from this battle!" notice.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Escape")
    bool bBlockedByBoss = false;

    /**
     * Normalized probability that was rolled (0.0–1.0).
     * Blueprint shows this in the escape-failed feedback ("Escape chance was 42%").
     * Zero when escape was blocked by boss or guaranteed by SmokeBomb.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Escape")
    float EscapeChanceRolled = 0.0f;

    /**
     * When escape fails, one enemy gets a free attack turn.
     * This is the EnemyIndex (into the enemy party array) of that enemy.
     * -1 if no free attack (succeeded, boss block, or smoke bomb).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Escape")
    int32 FreeAttackEnemyIndex = -1;
};


/**
 * UVEscapeSystem
 *
 * Handles the flee mechanic during combat.
 *
 * RULES (from GDD § 14 — Combat Actions):
 *   - Boss encounters: escape always fails ("Cannot flee from this battle!")
 *   - SmokeBomb item: guarantees escape, consumes one SmokeBomb from inventory
 *   - Normal encounters: 30% base chance, modified by party average SPD vs.
 *     enemy average SPD. The SPD delta is divided by EscapeSPDNormalizationDivisor
 *     (100) and clamped so escape chance stays in [EscapeChanceMin, EscapeChanceMax].
 *   - Escape failure: one random enemy gets a free attack action this turn.
 *
 * This is a UObject (not a subsystem or component) because it is created and
 * owned by the battle manager per combat encounter. One instance per fight.
 *
 * Phase 64 — Combat Utility Systems
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEscapeSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALISATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the battle manager when a combat encounter starts.
     * Caches the active combatants so AttemptEscape() doesn't need them as parameters.
     *
     * @param InPartyMembers  Active party characters (protagonist + companions).
     * @param InEnemies       All living enemy actors in this encounter.
     * @param InWorldContext  Any world-context object (used for UObject::GetWorld()).
     */
    UFUNCTION(BlueprintCallable, Category = "Escape")
    void InitializeCombatants(
        const TArray<AVBaseCharacter*>& InPartyMembers,
        const TArray<AVEnemyCharacter*>& InEnemies,
        UObject* InWorldContext);


    // ─────────────────────────────────────────────────────────────────────
    // MAIN API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to flee the current encounter.
     *
     * Call this when the player selects "Flee" from the combat action menu.
     * The result tells you whether escape succeeded, what caused it, and which
     * enemy (if any) gets a free retaliation attack.
     *
     * @param InInventory  The protagonist's inventory component (checked for SmokeBomb).
     * @return FVEscapeResult — full outcome including SPD-based chance and free-attack index.
     */
    UFUNCTION(BlueprintCallable, Category = "Escape")
    FVEscapeResult AttemptEscape(UVInventoryComponent* InInventory);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the theoretical escape chance for this encounter without rolling.
     * Blueprint uses this to display "Est. escape chance: XX%" in the flee tooltip.
     * Returns 0.0 for boss encounters (always blocked).
     */
    UFUNCTION(BlueprintPure, Category = "Escape")
    float GetEscapeChance() const;

    /**
     * Returns true if this encounter is a boss fight (escape is always blocked).
     * Blueprint uses this to gray out the Flee action button.
     */
    UFUNCTION(BlueprintPure, Category = "Escape")
    bool IsBossEncounter() const { return bIsBossEncounter; }


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached party members (set by InitializeCombatants). */
    UPROPERTY()
    TArray<TObjectPtr<AVBaseCharacter>> PartyMembers;

    /** Cached enemy actors (set by InitializeCombatants). */
    UPROPERTY()
    TArray<TObjectPtr<AVEnemyCharacter>> Enemies;

    /**
     * True if at least one enemy in this encounter is a boss (cast to AVBossCharacter).
     * Cached at InitializeCombatants time so we don't re-cast every frame.
     */
    bool bIsBossEncounter = false;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Computes the average SPD stat of all living party members.
     * Dead members are excluded — they don't contribute to the escape attempt.
     */
    float ComputePartyAverageSPD() const;

    /**
     * Computes the average SPD stat of all living enemies.
     * Defeated enemies are excluded.
     */
    float ComputeEnemyAverageSPD() const;

    /**
     * Picks a random living enemy to perform the free attack when escape fails.
     * Returns the index into the Enemies array. Returns -1 if no living enemies.
     */
    int32 PickFreeAttackEnemy() const;
};
