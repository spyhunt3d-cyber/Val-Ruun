#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnemyDeathSystem.generated.h"

class AVBaseCharacter;
class AVEnemyCharacter;
class UVCombatTextLog;

// ─── Delegate Declarations ────────────────────────────────────────────────────

/**
 * Fires when an enemy is killed, carrying the enemy and its typed death effect.
 * Battle manager Blueprint binds this to spawn the correct death VFX/SFX
 * (dissolve, collapse, shatter, etc.) and to remove the enemy from the turn queue.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnEnemyDied,
    AVBaseCharacter*, DeadEnemy,
    EVEnemyDeathType, DeathType);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVEnemyDeathSystem
 *
 * Processes enemy death events for a single combat encounter.
 * Determines the correct EVEnemyDeathType from the enemy's data asset,
 * applies partial rewards (flee survivors), notifies the combat log,
 * and broadcasts OnEnemyDied so Blueprint spawns the right death effect.
 *
 * Typed death effects:
 *   StandardPhysical   — generic collapse / hit-flash (non-Null enemies)
 *   RiftbornDissolve   — rift-energy unravel (Riftborn enemies)
 *   VeilboundCollapse  — void-static crumble (Veilbound cultists)
 *   SeraphveilShatter  — crystal shattering with light burst (Seraphveil enemies)
 *   ArchonDestruction  — full-screen boss-death sequence (Archon bosses)
 *   RiftbornAbsorb     — enemy absorbed back into a rift (rare Riftborn variant)
 *
 * Pattern: UObject-per-encounter, owned by the battle manager.
 * Create: NewObject<UVEnemyDeathSystem>(BattleManager)
 * Lifecycle: InitializeCombatants() → NotifyEnemyKilled() per death → Shutdown()
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnemyDeathSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * Registers all combatants for this encounter.
     * Called once at combat start by the battle manager.
     *
     * @param Enemies     All enemy actors in this encounter.
     * @param Party       All party members (protagonist + companions).
     * @param CombatLog   Optional log to push death entries into.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Death")
    void InitializeCombatants(
        const TArray<AVBaseCharacter*>& Enemies,
        const TArray<AVBaseCharacter*>& Party,
        UVCombatTextLog* CombatLog);

    /** Releases all cached references. Call at combat end. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Death")
    void Shutdown();

    // ─── Death Processing ─────────────────────────────────────────────────────

    /**
     * Main entry point. Called by the battle manager when an enemy's HP reaches 0.
     * Determines EVEnemyDeathType, pushes a log entry, and broadcasts OnEnemyDied.
     *
     * @param DeadEnemy   The enemy actor whose HP has dropped to zero.
     * @param KillerID    FName of the character that landed the killing blow.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Death")
    void NotifyEnemyKilled(AVBaseCharacter* DeadEnemy, FName KillerID);

    // ─── Queries ──────────────────────────────────────────────────────────────

    /** Returns true if the given enemy has already been processed as dead this encounter. */
    UFUNCTION(BlueprintPure, Category = "Combat|Death")
    bool IsEnemyDead(AVBaseCharacter* Enemy) const;

    /** Returns how many enemies have been killed this encounter. */
    UFUNCTION(BlueprintPure, Category = "Combat|Death")
    int32 GetKillCount() const { return KilledEnemies.Num(); }

    /**
     * Returns the typed death effect for the given enemy.
     * Returns EVEnemyDeathType::StandardPhysical if the enemy is not registered
     * or if its data asset has no override.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Death")
    EVEnemyDeathType GetDeathTypeForEnemy(AVBaseCharacter* Enemy) const;

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires after every successful NotifyEnemyKilled() call.
     * Blueprint: spawn death VFX, remove from turn order queue,
     * check for combat-end condition, fire kill banter triggers.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Death")
    FVOnEnemyDied OnEnemyDied;

private:

    /** All enemy characters registered at combat start (weak refs — can be GC'd). */
    TArray<TWeakObjectPtr<AVBaseCharacter>> CachedEnemies;

    /** All party members registered at combat start (weak refs). */
    TArray<TWeakObjectPtr<AVBaseCharacter>> CachedParty;

    /** Enemies that have already been killed this encounter (prevents double-processing). */
    TSet<TWeakObjectPtr<AVBaseCharacter>> KilledEnemies;

    /** Optional combat log — null if no log is provided. */
    TWeakObjectPtr<UVCombatTextLog> CachedCombatLog;

    /**
     * Reads the enemy's UVEnemyData::DeathType UPROPERTY.
     * Falls back to StandardPhysical if the data asset is missing or the
     * cast to AVEnemyCharacter fails (e.g. boss characters use AVBossCharacter).
     */
    EVEnemyDeathType ResolveDeathType(AVBaseCharacter* Enemy) const;
};
