#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnemyFleeSystem.generated.h"

class AVBaseCharacter;
class AVEnemyCharacter;
struct FVCharacterStats;

// ─── Delegate Declarations ────────────────────────────────────────────────────

/** Fires when an enemy successfully flees the encounter. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnEnemyFled, AVEnemyCharacter*, Enemy);

/** Fires when an enemy attempts to flee but fails (protagonist retaliation follows). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnEnemyFleeFailed, AVEnemyCharacter*, Enemy);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVFleeResult
 *
 * Returned by AttemptFlee to inform the battle manager of the outcome
 * and any loot/XP adjustments needed.
 */
USTRUCT(BlueprintType)
struct FVFleeResult
{
    GENERATED_BODY()

    /** True if the enemy escaped. False means flee failed and retaliation occurs. */
    UPROPERTY(BlueprintReadOnly, Category = "Flee")
    bool bFleeSucceeded = false;

    /** True if flee was blocked by an unconditional rule (boss, Veilbound Cultist, etc.). */
    UPROPERTY(BlueprintReadOnly, Category = "Flee")
    bool bFleeBlocked = false;

    /** Actual flee probability rolled this attempt. For log display only. */
    UPROPERTY(BlueprintReadOnly, Category = "Flee")
    float FleeChanceRolled = 0.0f;

    /** Gold reward to grant on flee success (partial — FleeSuccessLootMultiplier applied). */
    UPROPERTY(BlueprintReadOnly, Category = "Flee")
    int32 PartialGoldReward = 0;

    /** XP reward to grant on flee success (partial — FleeSuccessXPMultiplier applied). */
    UPROPERTY(BlueprintReadOnly, Category = "Flee")
    int32 PartialXPReward = 0;
};


/**
 * UVEnemyFleeSystem
 *
 * Handles enemy-initiated flee attempts during combat. Enemies of tiers
 * F, E, and D can flee when their HP drops below a tier-specific threshold.
 * Higher-tier enemies (C+) and bosses are blocked from fleeing.
 *
 * On flee success: the enemy is removed from combat and the party receives
 * a partial gold and XP reward (50% and 25% of normal respectively).
 * On flee failure: the flee animation plays but the enemy stays in combat,
 * and the protagonist may make a free attack (battle manager decides).
 *
 * Hard blocks (never flee regardless of HP):
 *   - Archon enemies (EnemyID starts with "archon_")
 *   - Veilbound Cultists (EnemyID == "enemy_veilbound_cultist")
 *   - Boss encounters (tracked via bIsBossEncounter flag)
 *
 * Pattern: UObject-per-encounter, owned by the battle manager.
 * Create: NewObject<UVEnemyFleeSystem>(BattleManager)
 * Lifecycle: InitializeCombat() → AttemptFlee() per trigger → Shutdown()
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnemyFleeSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * Call at the start of each combat encounter.
     *
     * @param Enemies        All enemy actors in this encounter.
     * @param PartyMembers   All active party members.
     * @param bIsBoss        True if this is a boss encounter (blocks all flee attempts).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Flee")
    void InitializeCombat(const TArray<AVEnemyCharacter*>& Enemies,
                          const TArray<AVBaseCharacter*>& PartyMembers,
                          bool bIsBoss);

    /** Release all cached references. Call at combat end or zone transition. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Flee")
    void Shutdown();

    // ─── Core API ─────────────────────────────────────────────────────────────

    /**
     * Main entry point called by the battle manager AI when an enemy wants to flee.
     * Runs eligibility checks, rolls flee chance, and returns the result struct.
     *
     * Battle manager should call this on the enemy's turn when HP is below the
     * tier threshold. If bFleeSucceeded, remove the enemy from combat. If not,
     * let the protagonist make a free attack.
     *
     * @param Enemy   The enemy attempting to flee.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Flee")
    FVFleeResult AttemptFlee(AVEnemyCharacter* Enemy);

    /**
     * Returns true if an enemy is currently eligible to attempt a flee.
     * Call before AttemptFlee to decide whether to show the "Flee?" AI decision.
     *
     * Eligibility: HP below tier threshold AND not hard-blocked.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Flee")
    bool IsEligibleToFlee(AVEnemyCharacter* Enemy) const;

    /**
     * Returns the HP threshold at which this enemy tier considers fleeing.
     * Returns 0.0 for tiers C and above (they do not flee).
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Flee")
    float GetFleeThresholdForEnemy(AVEnemyCharacter* Enemy) const;

    /**
     * Returns the computed flee chance (0–1) for an enemy before the dice roll.
     * Useful for displaying estimated flee probability in the combat log.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Flee")
    float GetFleeChance(AVEnemyCharacter* Enemy) const;

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires when an enemy successfully escapes.
     * Blueprint: play flee animation, remove from turn queue, grant partial loot.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Flee")
    FVOnEnemyFled OnEnemyFled;

    /**
     * Fires when an enemy's flee attempt fails.
     * Blueprint: play stumble animation, trigger protagonist free attack opportunity.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Flee")
    FVOnEnemyFleeFailed OnEnemyFleeFailed;

private:

    /** Whether this is a boss encounter (hard-blocks all flee attempts). */
    bool bIsBossEncounter = false;

    /** Cached enemy average SPD for flee chance calculation. */
    float CachedEnemyAvgSPD = 0.0f;

    /** Cached party average SPD for flee chance calculation. */
    float CachedPartyAvgSPD = 0.0f;

    /** Enemies that have already fled this encounter (so we don't process twice). */
    TSet<TWeakObjectPtr<AVEnemyCharacter>> FledEnemies;

    /**
     * Returns true if this enemy is hard-blocked from fleeing regardless of HP.
     * Hard blocks: boss encounters, Archon enemies, Veilbound Cultists.
     */
    bool IsHardBlocked(AVEnemyCharacter* Enemy) const;

    /**
     * Computes the partial gold and XP rewards granted on a successful flee.
     * Reads from EnemyData->GoldReward and EnemyData->XPReward.
     */
    void ComputePartialRewards(AVEnemyCharacter* Enemy, int32& OutGold, int32& OutXP) const;
};
