#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/VDamageCalculator.h"  // FVDamageParams, FVDamageResult — True Damage entry point
#include "VResonanceMagicSystem.generated.h"


// Forward declarations — full headers in the .cpp
class UVNullAnchorManager;
class UVLeyLineSubsystem;
class UVInventoryComponent;
class AVBaseCharacter;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fired when WeakenAnchor() succeeds.
 * VResonanceDiscComponent binds this to play the Sevenfold motif audio sting.
 * AVNullAnchorActor binds this to play its OnResonanceDiscUsed() visual event.
 *
 * @param AnchorID    The anchor that was weakened.
 * @param DiscCount   How many discs were used (1 base + any extras for bonus cleanse).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnAnchorWeakened,
    FName, AnchorID,
    int32, DiscCount);

/**
 * Fired when ExecuteVethranCascade() successfully fires.
 * Blueprint combat widget binds this to show all discs shattering and the
 * True Damage floating number above the target.
 *
 * @param DiscCount  How many discs discharged (and were removed from inventory).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnVethranCascade, int32, DiscCount);


// =============================================================================
// RESONANCE MAGIC SYSTEM — GAME INSTANCE SUBSYSTEM
// =============================================================================

/**
 * UVResonanceMagicSystem
 *
 * Central authority for all Resonance Magic rules in Valdruun. Resonance Magic
 * is the only force that directly counters Null corruption — it deals True Damage,
 * bypassing all DEF and RES.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * Null Anchor weakening: WeakenAnchor() uses Resonance Discs from inventory to
 *   advance an anchor to PartiallyWeakened and (with extra discs) immediately
 *   cleanse some corruption from the anchor's zone.
 *
 * Riftborn passive: A Resonance Disc in inventory reduces NullriftStack
 *   accumulation rate by ResonanceDiscNullriftStackReduction (20%). Query via
 *   GetNullriftStackAccumulationMultiplier() — VStatusEffectManager should call
 *   this before applying aura stacks from Riftborn enemies.
 *
 * Nullhunter skill support:
 *   VethranBolt      — uses 1 disc (not consumed) to pierce shields (True Damage).
 *                      Gate with HasDiscEquipped().
 *   ResonanceLock    — uses 1 disc (not consumed) to silence elemental abilities
 *                      for ResonanceLockSilenceDuration (2) turns.
 *                      Gate with HasDiscEquipped().
 *   VethranCascade   — requires VethranCascadeMinDiscCount (2) or more discs.
 *                      ALL discs discharge simultaneously — consumed from inventory.
 *                      Deals True Damage scaled by DiscCount × multiplier per disc.
 *                      Execute via ExecuteVethranCascade().
 *
 * True Damage helper: MakeResonanceDamageParams() returns a pre-configured
 *   FVDamageParams with bIsTrueDamage = true. Skill Blueprints call this so they
 *   never accidentally forget the True Damage flag.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * No Blueprint subclass required. UVResonanceMagicSystem auto-registers as a
 * GameInstanceSubsystem. Access via GetSubsystem<UVResonanceMagicSystem>().
 *
 * GDD reference: Phase 53 — Resonance Magic System
 */
UCLASS()
class VGAME_API UVResonanceMagicSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches nothing — all subsystem lookups are performed lazily.
     * Called automatically when the GameInstance starts.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears any retained state on game end.
     * Currently a no-op; included for future serialization hooks.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // NULL ANCHOR WEAKENING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Use Resonance Discs from the player's inventory to weaken a Null Anchor.
     *
     * Base effect (any disc count):
     *   Calls VNullAnchorManager::SetAnchorState(AnchorID, PartiallyWeakened),
     *   which halves the anchor's NullriftOutputRate (AnchorWeakenedOutputMultiplier = 0.50).
     *
     * Extra-disc bonus (DiscCountToUse > 1):
     *   For each disc beyond the first, calls VLeyLineSubsystem::CleanseZone(ZoneID,
     *   ResonanceDiscExtraCleansePerDisc) to immediately reduce the zone's Nullrift level.
     *   Example: 3 discs → base weakening + 2 × 0.10 = 0.20 cleanse applied immediately.
     *
     * On success:
     *   - Removes DiscCountToUse discs from PlayerInventory.
     *   - Broadcasts OnAnchorWeakened(AnchorID, DiscCountToUse).
     *
     * Fails silently (returns false) if CanWeakenAnchor() returns false.
     *
     * @param AnchorID         Must match a registered anchor in VNullAnchorManager.
     * @param PlayerInventory  The protagonist's inventory. Must not be null.
     * @param DiscCountToUse   Discs to spend (1 = base only; more = bonus cleanse).
     * @return                 True if the anchor was weakened and discs were consumed.
     */
    UFUNCTION(BlueprintCallable, Category = "Resonance Magic|Anchors")
    bool WeakenAnchor(FName AnchorID,
                      UVInventoryComponent* PlayerInventory,
                      int32 DiscCountToUse = 1);

    /**
     * Returns true if the player can weaken the given anchor with DiscCountToUse discs:
     *   - AnchorID must be registered and in Discovered state (not PartiallyWeakened+).
     *   - PlayerInventory must contain at least DiscCountToUse Resonance Discs.
     *
     * Blueprint uses this to enable/disable the "Use Resonance Disc" button in the
     * anchor interaction menu, and to show additional options when multiple discs
     * are available.
     *
     * @param AnchorID         Anchor to check.
     * @param PlayerInventory  Player's inventory. If null, returns false.
     * @param DiscCountToUse   Minimum disc count needed (default 1).
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Anchors")
    bool CanWeakenAnchor(FName AnchorID,
                         const UVInventoryComponent* PlayerInventory,
                         int32 DiscCountToUse = 1) const;


    // ─────────────────────────────────────────────────────────────────────
    // RIFTBORN PASSIVE — NULLRIFT STACK SUPPRESSION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the NullriftStack accumulation multiplier for the current session.
     *
     * With a disc in inventory:    returns 1.0 - ResonanceDiscNullriftStackReduction = 0.80
     * Without a disc in inventory: returns 1.0 (no reduction)
     *
     * VStatusEffectManager (or the Riftborn aura handler) should multiply the
     * per-turn accumulation probability by this value before applying stacks.
     * In Riftborn-heavy zones (Stage 2+) the 20% reduction prevents rapid
     * stat drain and gives the party more turns before reaching 5 stacks.
     *
     * @param Inventory  The player's inventory. If null, returns 1.0 (no reduction).
     * @return           0.80 if a disc is present; 1.0 otherwise.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Passive")
    float GetNullriftStackAccumulationMultiplier(const UVInventoryComponent* Inventory) const;


    // ─────────────────────────────────────────────────────────────────────
    // NULLHUNTER SKILL GATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns how many Resonance Discs the player currently carries.
     * Nullhunter skill Blueprints call this to decide which tier of disc ability
     * to enable — all discs count, equipped or not (they're inventory items only).
     *
     * @param Inventory  The player's inventory. If null, returns 0.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Skills")
    int32 GetDiscCount(const UVInventoryComponent* Inventory) const;

    /**
     * Returns true if the player has at least one Resonance Disc in inventory.
     * Gates VethranBolt and ResonanceLock — both require 1 disc but do not
     * consume it on use (the disc is the catalyst, not the ammunition).
     *
     * @param Inventory  The player's inventory. If null, returns false.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Skills")
    bool HasDiscEquipped(const UVInventoryComponent* Inventory) const;

    /**
     * Returns true if the player has at least VethranCascadeMinDiscCount (2) discs.
     * VethranCascade consumes ALL discs — the tradeoff is combat burst power
     * versus losing the ability to weaken anchors until more discs are found.
     *
     * Blueprint uses this to enable VethranCascade in the skill selection UI.
     *
     * @param Inventory  The player's inventory. If null, returns false.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Skills")
    bool CanUseVethranCascade(const UVInventoryComponent* Inventory) const;

    /**
     * Execute VethranCascade: all Resonance Discs discharge simultaneously,
     * dealing True Damage scaled by disc count.
     *
     * Steps:
     *   1. Validate DiscCount >= VethranCascadeMinDiscCount (2). Returns zero result
     *      if the precondition fails (Blueprint should already gate on CanUseVethranCascade).
     *   2. Build FVDamageParams via MakeResonanceDamageParams() (bIsTrueDamage = true).
     *      SkillMultiplier = DiscCount × VethranCascadeMultiplierPerDisc (2.0 per disc).
     *      Two discs → 4.0×, three discs → 6.0×. True Damage bypasses all DEF/RES.
     *   3. Resolve via UVDamageCalculator::CalculateDamage() and return the full result.
     *      The caller (Blueprint or combat executor) subtracts FinalDamage from the target's HP.
     *   4. Remove all discs from PlayerInventory — they discharge and are consumed.
     *   5. Broadcast OnVethranCascade(DiscCount) for VFX and audio hooks.
     *
     * @param PlayerInventory  Must contain >= VethranCascadeMinDiscCount discs. Not null.
     * @param Attacker         The Nullhunter firing the cascade (provides AttackerStats).
     * @param Target           The target receiving True Damage (provides DefenderStats).
     * @return                 Resolved FVDamageResult. Check FinalDamage to apply HP reduction.
     *                         Returns a zero-damage result if preconditions fail.
     */
    UFUNCTION(BlueprintCallable, Category = "Resonance Magic|Skills")
    FVDamageResult ExecuteVethranCascade(UVInventoryComponent* PlayerInventory,
                                         AVBaseCharacter* Attacker,
                                         AVBaseCharacter* Target);


    // ─────────────────────────────────────────────────────────────────────
    // TRUE DAMAGE HELPER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a FVDamageParams with bIsTrueDamage = true pre-set.
     *
     * Every Resonance-based skill Blueprint calls this instead of default-constructing
     * FVDamageParams to ensure True Damage is never accidentally omitted.
     * The caller still fills AttackerStats, DefenderStats, SkillMultiplier, etc.
     * AttackElement is pre-set to EVElementType::None (non-elemental — Resonance
     * magic does not align to any of the nine kingdoms' elements).
     *
     * Usage: Params = UVResonanceMagicSystem::MakeResonanceDamageParams();
     *        Params.AttackerStats = ...;  // fill in remaining fields
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Magic|Damage",
              meta = (DisplayName = "Make Resonance Damage Params"))
    static FVDamageParams MakeResonanceDamageParams();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when WeakenAnchor() succeeds.
     * VResonanceDiscComponent listens to trigger the Sevenfold motif audio fragment.
     * AVNullAnchorActor listens to play the OnResonanceDiscUsed() visual event.
     */
    UPROPERTY(BlueprintAssignable, Category = "Resonance Magic|Delegates")
    FVOnAnchorWeakened OnAnchorWeakened;

    /**
     * Fired when ExecuteVethranCascade() fires.
     * Blueprint combat widget shows all discs shattering in VFX and the
     * True Damage "RESONANCE" floating number above the target.
     */
    UPROPERTY(BlueprintAssignable, Category = "Resonance Magic|Delegates")
    FVOnVethranCascade OnVethranCascade;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the ZoneID of the given anchor from VNullAnchorManager.
     * Used by WeakenAnchor() to pass the correct zone to VLeyLineSubsystem
     * when applying the extra-disc bonus cleanse.
     *
     * @param AnchorID  The anchor whose zone to look up.
     * @return          ZoneID FName, or NAME_None if the anchor is not found.
     */
    FName GetAnchorZoneID(FName AnchorID) const;

    /**
     * Returns UVNullAnchorManager from the GameInstance, or nullptr with a warning.
     * Fetched fresh each call — not cached — following the same pattern used by
     * VNullAnchorManager::GetLeyLineSubsystem(). GameInstanceSubsystems are stable
     * for the session so this is safe, not expensive.
     */
    UVNullAnchorManager* GetNullAnchorManager() const;

    /**
     * Returns UVLeyLineSubsystem from the GameInstance, or nullptr with a warning.
     */
    UVLeyLineSubsystem* GetLeyLineSubsystem() const;
};
