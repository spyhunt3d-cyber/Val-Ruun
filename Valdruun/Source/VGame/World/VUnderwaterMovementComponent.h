#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VUnderwaterMovementComponent.generated.h"

// Forward declarations — full headers included in .cpp only.
class UVHalfRaceComponent;
class UVEquipmentComponent;
class UVGameEventDispatcher;
class AVProtagonist;

/**
 * Fires when this character enters or exits underwater movement state.
 * Blueprint binds to toggle post-process effects and camera transitions.
 *
 * @param bIsNowUnderwater  True when entering water, false when exiting.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUnderwaterStateChanged,
    bool, bIsNowUnderwater);

/**
 * UVUnderwaterMovementComponent
 *
 * Manages the underwater movement state for a single character
 * (AVProtagonist or AVCompanion). Handles eligibility checking,
 * movement speed modification, and VGameEventDispatcher notification.
 *
 * ELIGIBILITY (GDD Phase 79)
 * ───────────────────────────
 * A character can enter underwater zones if ANY of:
 *   1. VEquipmentComponent has Tidestone Amulet in the Accessory slot
 *   2. VHalfRaceComponent::IsTidesoulActive() (Tidesoul secondary passive, Lv15+)
 *   3. VHalfRaceComponent::IsFullMarenRace() (full Maren primary race, no level gate)
 *   4. bForcedEligible = true (set by protagonist's Tidesoul protection bubble)
 *
 * MOVEMENT SPEED (GDD Phase 79)
 * ──────────────────────────────
 * When underwater, MaxWalkSpeed is scaled:
 *   Tidestone / forced eligible:  80% (UnderwaterMovementSpeedMultiplier)
 *   Tidesoul secondary passive:  100% (UnderwaterMovementSpeedTidesoul)
 *   Full Maren primary race:     110% (UnderwaterMovementSpeedMaren)
 *   Seriva Thal companion:    no penalty (identified by SerivaThalCompanionID)
 *
 * ANIMATION
 * ──────────
 * VAnimationStateComponent::UpdateFromCharacter() already reads
 * VGameEventDispatcher::bIsUnderwater (Phase 60) — this component only needs
 * to set that flag; animation state switches automatically.
 *
 * Attach this component to both AVProtagonist and every AVCompanion.
 * GDD reference: Phase 79 — Underwater Movement & Tidestone System
 */
UCLASS(ClassGroup = "World", meta = (BlueprintSpawnableComponent))
class VGAME_API UVUnderwaterMovementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVUnderwaterMovementComponent();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The companion ID used to identify Seriva Thal for the no-movement-penalty rule.
     * Seriva Thal's Fluid Body passive means she always follows underwater and has
     * no movement speed penalty. Must match the CompanionID in VAllNPCsData.h.
     *
     * TODO: A more robust implementation would cast GetOwner() to AVCompanion
     * and check CompanionDataAsset->CompanionID directly. The current name-based
     * check is a fallback that can be overridden in BP_VCompanion_SerivaThal.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Underwater")
    FName SerivaThalCompanionID = FName("seriva_thal");

    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME STATE (BlueprintReadOnly)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True when this character is currently in underwater movement state.
     * Blueprint reads this to drive post-process, UI, and ability availability.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Underwater")
    bool bIsUnderwater = false;

    /**
     * Set by AVProtagonist::UpdateCompanionUnderwaterEligibility() when the
     * protagonist has the Tidesoul secondary racial passive active.
     * Tidesoul protagonists extend underwater protection to all active companions,
     * so bForcedEligible = true on all companions when the protagonist is Tidesoul.
     * Cleared when the protagonist is NOT Tidesoul.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Underwater")
    bool bForcedEligible = false;

    // ─────────────────────────────────────────────────────────────────────
    // ELIGIBILITY QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this character is eligible to enter an underwater zone.
     * Checks (in order): Seriva Thal ID → bForcedEligible → IsFullMarenRace →
     * IsTidesoulActive → HasTidestoneEquipped.
     *
     * VUnderwaterZoneComponent calls this before calling OnEnterUnderwater().
     *
     * @return True if the character may enter underwater areas.
     */
    UFUNCTION(BlueprintPure, Category = "Underwater")
    bool CheckUnderwaterEligibility() const;

    /**
     * Returns the movement speed multiplier to apply to MaxWalkSpeed when underwater.
     * Reads racial passives and companion ID for the correct tier.
     *
     * @return 0.80 (Tidestone), 1.00 (Tidesoul), or 1.10 (Maren).
     */
    UFUNCTION(BlueprintPure, Category = "Underwater")
    float GetUnderwaterSpeedMultiplier() const;

    // ─────────────────────────────────────────────────────────────────────
    // STATE TRANSITIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this when the character is entering an underwater zone.
     * The caller (VUnderwaterZoneComponent) must confirm eligibility first.
     *
     * Sets bIsUnderwater = true, caches and scales MaxWalkSpeed, notifies
     * VGameEventDispatcher, and broadcasts OnUnderwaterStateChanged.
     * Does nothing if bIsUnderwater is already true (redundancy guard).
     */
    UFUNCTION(BlueprintCallable, Category = "Underwater")
    void OnEnterUnderwater();

    /**
     * Call this when the character exits the water (surface overlap trigger).
     * Restores MaxWalkSpeed to the cached pre-water value.
     * Only the protagonist clears VGameEventDispatcher::bIsUnderwater — companions
     * do not own the global flag.
     * Does nothing if bIsUnderwater is already false (redundancy guard).
     */
    UFUNCTION(BlueprintCallable, Category = "Underwater")
    void OnExitUnderwater();

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever bIsUnderwater changes.
     * Blueprint binds to:
     *   • Toggle underwater post-process volume on/off
     *   • Trigger WaterEntry / WaterExit one-shot Spine animations
     *   • Mute above-water ambient audio via VAmbientAudioManager
     */
    UPROPERTY(BlueprintAssignable, Category = "Underwater")
    FOnUnderwaterStateChanged OnUnderwaterStateChanged;

    // ─────────────────────────────────────────────────────────────────────
    // UNDERWATER COMBAT QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the additive elemental damage modifier for the given element
     * when this character is currently underwater.
     *
     * Modifiers (additive to BaseDamage × ElementMultiplier):
     *   Fire  -40%  (UnderwaterFireDamageModifier)
     *   Water +30%  (UnderwaterWaterDamageModifier)
     *   Ice   -20%  (UnderwaterIceDamageModifier)
     *   Air   +20%  (UnderwaterAirDamageModifier)
     *   All other elements: 0.0
     *
     * Returns 0.0 if bIsUnderwater is false — no modifiers apply at the surface.
     *
     * Blueprint battle manager calls this and adds the result to
     * the weather element modifier before passing to VDamageCalculator.
     *
     * @param Element  The element of the incoming or outgoing attack.
     * @return         Additive modifier in the range [-0.40, +0.30].
     */
    UFUNCTION(BlueprintPure, Category = "Underwater")
    float GetUnderwaterElementModifier(EVElementType Element) const;

private:

    /** MaxWalkSpeed value stored before entering water — restored on exit. */
    float CachedPreWaterWalkSpeed = 0.0f;

    /**
     * Cached component references — populated in BeginPlay via FindComponentByClass.
     * Both may be null: companions do not have VHalfRaceComponent.
     */
    UPROPERTY()
    TObjectPtr<UVHalfRaceComponent> CachedHalfRaceComp;

    UPROPERTY()
    TObjectPtr<UVEquipmentComponent> CachedEquipmentComp;
};
