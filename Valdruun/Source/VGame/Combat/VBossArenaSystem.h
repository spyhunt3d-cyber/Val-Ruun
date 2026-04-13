#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VBossArenaSystem.generated.h"

class AVBossCharacter;
class UVWaystoneSubsystem;

// ─── Delegate Declarations ────────────────────────────────────────────────────

/** Fires when a boss arena is sealed (combat locked in). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnArenaSealed, FName, BossID);

/** Fires when a sealed arena is unlocked (boss defeated or encounter escaped). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnArenaUnsealed, FName, BossID);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVBossArenaSystem
 *
 * Manages the sealed-arena state for boss encounters. When a boss combat
 * begins, the arena is "sealed" — zone transitions and Waystone fast travel
 * are locked until the encounter ends.
 *
 * Why a UGameInstanceSubsystem rather than a UObject-per-encounter?
 * Because VZoneManager, VTraversalManager, and VEnemyDeathSystem all need
 * to query arena lock state independently, without holding a reference to
 * the battle manager. A subsystem is globally accessible and outlives any
 * individual encounter.
 *
 * Sealing behaviour:
 *   - Calls VWaystoneSubsystem::SetFastTravelLocked(true) — blocks fast travel.
 *   - Sets an internal flag queried by VZoneManager before allowing zone exits.
 *   - Fires OnArenaSealed so Blueprint can animate arena barriers / door effects.
 *
 * Unsealing behaviour:
 *   - Calls VWaystoneSubsystem::SetFastTravelLocked(false) — restores fast travel.
 *   - Fires OnArenaUnsealed for barrier removal effects.
 *   - Safe to call more than once (idempotent guard).
 */
UCLASS()
class VGAME_API UVBossArenaSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─── UGameInstanceSubsystem ───────────────────────────────────────────────

    /** Binds to VGameEventDispatcher::OnCombatEnded to auto-unseal on combat end. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Releases all bindings. */
    virtual void Deinitialize() override;

    // ─── Arena Management ─────────────────────────────────────────────────────

    /**
     * Seals the arena for a boss encounter, locking zone transitions and fast travel.
     * Call from the battle manager at boss combat start (after OnCombatStarted fires).
     *
     * @param BossID   The EnemyID of the boss (e.g. "archon_rimvael").
     * @param Boss     Optional reference for future per-boss arena customization.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|BossArena")
    void SealArena(FName BossID, AVBossCharacter* Boss = nullptr);

    /**
     * Unseals the arena, restoring zone transitions and fast travel.
     * Called automatically on OnCombatEnded. Blueprint may also call it directly
     * on a non-standard encounter end (e.g. debug skip, cutscene bypass).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|BossArena")
    void UnsealArena();

    // ─── Queries ──────────────────────────────────────────────────────────────

    /** Returns true if a boss arena is currently sealed. */
    UFUNCTION(BlueprintPure, Category = "Combat|BossArena")
    bool IsArenaSealed() const { return bArenaSealed; }

    /** Returns the EnemyID of the boss whose arena is sealed. NAME_None if not sealed. */
    UFUNCTION(BlueprintPure, Category = "Combat|BossArena")
    FName GetSealedBossID() const { return SealedBossID; }

    /**
     * Returns true if the player is allowed to exit the current zone.
     * VZoneManager calls this before processing a zone transition request.
     * Arena seal blocks all exits except forced transitions (cutscene override).
     *
     * @param bForced  If true, bypass the arena lock (used by cinematic systems only).
     */
    UFUNCTION(BlueprintPure, Category = "Combat|BossArena")
    bool CanExitZone(bool bForced = false) const;

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires when SealArena() is called.
     * Blueprint: animate arena barrier appearance, play seal SFX.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|BossArena")
    FVOnArenaSealed OnArenaSealed;

    /**
     * Fires when UnsealArena() is called.
     * Blueprint: animate barrier removal, play unseal SFX or transition effect.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|BossArena")
    FVOnArenaUnsealed OnArenaUnsealed;

private:

    /** Whether a boss arena is currently sealed. */
    bool bArenaSealed = false;

    /** EnemyID of the boss whose arena is currently sealed. */
    FName SealedBossID;

    /** Handle for the OnCombatEnded auto-unseal binding. */
    FDelegateHandle CombatEndedHandle;

    /** Calls VWaystoneSubsystem::SetFastTravelLocked with the given state. */
    void SetFastTravelLocked(bool bLocked);

    /** Auto-unseal handler bound to VGameEventDispatcher::OnCombatEnded. */
    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 GoldReward, int32 XPReward);
};
