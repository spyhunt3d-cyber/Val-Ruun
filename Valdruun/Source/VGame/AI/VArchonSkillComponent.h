// VArchonSkillComponent.h
// Archon-specific ability handler attached to AVBossCharacter.
//
// Each of the 7 Archons (one per kingdom) has a unique signature ability that
// goes beyond what UVEnemySkillData's data fields can express. This component
// implements those per-Archon handlers and fires BlueprintImplementableEvents
// so Blueprint can play the correct animations, particles, and camera shakes.
//
// HOW IT WORKS:
//   1. AVBossCharacter::BeginPlay creates this component via AddComponentByClass.
//   2. When VEnemyAIController selects a skill with SkillType == Signature,
//      it calls ExecuteCustomSkill(SkillID, Targets) on this component.
//   3. ExecuteCustomSkill dispatches to the correct Archon handler by ArchonIndex.
//   4. Each handler applies C++ mechanical effects, then fires a
//      BlueprintImplementableEvent for Blueprint to handle presentation.
//
// ARCHON INDEX MAP (matches VAllEnemiesData.h ArchonIndex fields):
//   1 = Vethkar  (Ice)     — Glacial Entombment
//   2 = Embral   (Fire)    — Ashen Eruption
//   3 = Maren    (Water)   — Tidelock Spiral
//   4 = Verdant  (Earth)   — Rootbind Surge
//   5 = Aethori  (Air)     — Gale Fracture
//   6 = Luminae  (Light)   — Radiant Crucible
//   7 = Seraphveil (Null)  — Null Consuming (true final boss; all 3 phases)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VArchonSkillComponent.generated.h"

// Forward declarations.
class AVBaseCharacter;
class AVBossCharacter;
class UVStatusEffectManager;

/**
 * UVArchonSkillComponent
 *
 * Handles signature abilities for each Archon boss.
 * Attach to AVBossCharacter in BeginPlay.
 */
UCLASS(ClassGroup = "AI", meta = (BlueprintSpawnableComponent))
class VGAME_API UVArchonSkillComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVArchonSkillComponent();

    // -------------------------------------------------------------------------
    // Setup
    // -------------------------------------------------------------------------

    /**
     * Which Archon this component belongs to (1–7).
     * Set this in the Blueprint subclass defaults or call SetArchonIndex() in BeginPlay.
     * Index 0 = invalid / not an Archon. Component will log an error and no-op.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Archon", meta = (ClampMin = "0", ClampMax = "7"))
    int32 ArchonIndex = 0;

    // -------------------------------------------------------------------------
    // Primary dispatch (called from VEnemyAIController)
    // -------------------------------------------------------------------------

    /**
     * Routes a Signature skill execution to the correct Archon handler.
     * Called by VEnemyAIController after selecting a skill with
     * SkillType == EVEnemySkillType::Signature or NullAbility / MirrorAbility / GravityAbility.
     *
     * Returns true if the skill was handled; false if ArchonIndex is invalid
     * or the SkillID is not recognised for this Archon.
     *
     * @param SkillID   The FName ID from UVEnemySkillData — identifies which ability.
     * @param Targets   Resolved list of target characters (built by battle manager).
     */
    UFUNCTION(BlueprintCallable, Category = "Archon Skills")
    bool ExecuteCustomSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);

    // -------------------------------------------------------------------------
    // Per-Archon BlueprintImplementableEvents
    // Blueprint subclass implements these to play VFX, camera shake, voice lines.
    // C++ applies mechanical effects (damage, status, state changes) before firing.
    // -------------------------------------------------------------------------

    /** Archon 1 (Vethkar — Ice): Glacial Entombment — freezes all party members,
     *  applies Frozen and stacks NullShield. Blueprint plays the ice cage VFX. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnGlacialEntombment(const TArray<AVBaseCharacter*>& FrozenTargets);

    /** Archon 2 (Embral — Fire): Ashen Eruption — AoE Burn + Bleed to full party.
     *  Blueprint plays volcanic debris animation and screen shake. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnAshenEruption(const TArray<AVBaseCharacter*>& BurnedTargets);

    /** Archon 3 (Maren — Water): Tidelock Spiral — applies Slow + Dizzy to party,
     *  drains 30% of each member's current MP. Blueprint plays whirlpool VFX. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnTidelockSpiral(const TArray<AVBaseCharacter*>& SlowedTargets);

    /** Archon 4 (Verdant — Earth): Rootbind Surge — binds the highest-ATK party
     *  member with Stun, applies Brunt to the rest. Blueprint plays root VFX. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnRootbindSurge(AVBaseCharacter* BoundTarget, const TArray<AVBaseCharacter*>& BruntTargets);

    /** Archon 5 (Aethori — Air): Gale Fracture — deals Gravity damage to the full
     *  party (50% of current HP each, cannot KO), pushes all to Rearguard formation.
     *  Blueprint plays wind shatter VFX and row-swap animation. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnGaleFracture(const TArray<AVBaseCharacter*>& PushedTargets);

    /** Archon 6 (Luminae — Light): Radiant Crucible — blinds the full party (Blind),
     *  heals the Archon for 15% of MaxHP. Blueprint plays blinding flash VFX. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnRadiantCrucible(const TArray<AVBaseCharacter*>& BlindedTargets, float ArchonHealAmount);

    /** Archon 7 (Seraphveil — Null): Null Consuming — applies NullriftStack x2 to
     *  all party members, activates Mirror state (reflects next player skill used).
     *  Blueprint plays Nullrift corruption spread VFX and mirror shield effect. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Archon Skills")
    void OnNullConsuming(const TArray<AVBaseCharacter*>& AffectedTargets, bool bMirrorStateActive);

protected:

    virtual void BeginPlay() override;

private:

    // -------------------------------------------------------------------------
    // Per-Archon handlers (dispatched from ExecuteCustomSkill)
    // -------------------------------------------------------------------------

    void ExecuteVethkarSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteEmbralSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteMarenSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteVerdantSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteAethoriSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteLuminaeSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
    void ExecuteSeraphveilSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets);

    /** Applies a status effect to every target in the array.
     *  Convenience helper used by multiple Archon handlers. */
    void ApplyStatusToAll(const TArray<AVBaseCharacter*>& Targets, EVStatusEffect Effect);

    /** Finds the party member with the highest ATK stat from the target list.
     *  Returns nullptr if Targets is empty. */
    AVBaseCharacter* FindHighestATKTarget(const TArray<AVBaseCharacter*>& Targets) const;

    // -------------------------------------------------------------------------
    // State
    // -------------------------------------------------------------------------

    /**
     * True while the Seraphveil Mirror ability is active.
     * The battle manager must check this before resolving player skills — if true,
     * the next player skill is reflected back at the user instead.
     * Blueprint fires OnNullConsuming with bMirrorStateActive=true when set.
     * Cleared automatically after MirrorAbilityActiveTurns turns via TickMirrorState().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Archon State", meta = (AllowPrivateAccess = "true"))
    bool bMirrorStateActive = false;

    /** Turn counter for Mirror state expiry. Decremented in TickMirrorState(). */
    int32 MirrorTurnsRemaining = 0;

    /** Cached owner cast. Set in BeginPlay. */
    UPROPERTY()
    TObjectPtr<AVBossCharacter> CachedBossOwner;

public:

    // -------------------------------------------------------------------------
    // Mirror state queries (read by battle manager)
    // -------------------------------------------------------------------------

    /** Returns true if the Mirror state is currently active (reflects next skill). */
    UFUNCTION(BlueprintPure, Category = "Archon State")
    bool IsMirrorStateActive() const { return bMirrorStateActive; }

    /**
     * Call at the END of each enemy turn (after skill execution) to tick
     * the Mirror state counter. Clears bMirrorStateActive when it expires.
     */
    UFUNCTION(BlueprintCallable, Category = "Archon State")
    void TickMirrorState();
};
