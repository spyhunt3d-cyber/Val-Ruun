#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VCompanionAbilityData.h"
#include "VCompanionExplorationAbility.generated.h"

// ------------------------------------------------------------------
// Delegates — declared before UCLASS (UHT ordering requirement)
// ------------------------------------------------------------------

/**
 * Fired when a companion exploration ability activates.
 * AbilityContextID is the detected object/zone tag (e.g. veilbound NPC ID, hidden encounter ID).
 * NAME_None when the ability has no specific target context.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnCompanionAbilityTriggered,
    FName, CompanionID,
    FName, AbilityContextID);

/**
 * Fired when a Bond-tier variant of the ability activates with an enhanced effect.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnCompanionBondAbilityTriggered,
    FName, CompanionID,
    FName, AbilityContextID);

// ------------------------------------------------------------------

/**
 * UVCompanionExplorationAbility
 * ActorComponent attached to both AVProtagonist and AVCompanion.
 * Manages one companion's exploration ability defined by a UVCompanionAbilityData asset.
 *
 * Design notes:
 * - Tick is DISABLED at construction (PrimaryComponentTick.bCanEverTick = false).
 * - Tick is ENABLED in BeginPlay only for Passive and OnProximity trigger types.
 * - OnInteract abilities are purely event-driven (Blueprint calls TriggerManually).
 * - bIsInProximityRange prevents re-firing while the player stays in range.
 * - Global cooldown and per-ability cooldown are both tracked here.
 */
UCLASS(ClassGroup = (Companions), meta = (BlueprintSpawnableComponent))
class VGAME_API UVCompanionExplorationAbility : public UActorComponent
{
    GENERATED_BODY()

public:

    UVCompanionExplorationAbility();

    // ------------------------------------------------------------------
    // Configuration (set in Blueprint class defaults or at InitComponent time)
    // ------------------------------------------------------------------

    /** The data asset describing this companion's exploration ability. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability")
    TObjectPtr<UVCompanionAbilityData> AbilityData;

    // ------------------------------------------------------------------
    // Events
    // ------------------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "Ability|Events")
    FVOnCompanionAbilityTriggered OnAbilityTriggered;

    UPROPERTY(BlueprintAssignable, Category = "Ability|Events")
    FVOnCompanionBondAbilityTriggered OnBondAbilityTriggered;

    // ------------------------------------------------------------------
    // Public API
    // ------------------------------------------------------------------

    /**
     * Called by the protagonist Blueprint to initialise this component with companion data.
     * Must be called after the companion is recruited and AbilityData is assigned.
     */
    UFUNCTION(BlueprintCallable, Category = "Ability")
    void InitComponent(FName InCompanionID);

    /**
     * Manually trigger an OnInteract ability (called from Blueprint input binding).
     * No-op for Passive/OnProximity types or if on cooldown.
     */
    UFUNCTION(BlueprintCallable, Category = "Ability")
    void TriggerManually(FName ContextID = NAME_None);

    /** Returns true if the ability is currently on cooldown. */
    UFUNCTION(BlueprintPure, Category = "Ability")
    bool IsOnCooldown() const;

    /** Returns seconds remaining on the current cooldown (0.0 if not on cooldown). */
    UFUNCTION(BlueprintPure, Category = "Ability")
    float GetCooldownRemaining() const;

    /** True if the ability is within proximity range right now (OnProximity type only). */
    UFUNCTION(BlueprintPure, Category = "Ability")
    bool IsInProximityRange() const { return bIsInProximityRange; }

    // ------------------------------------------------------------------
    // Blueprint-implementable events (visual/audio feedback)
    // ------------------------------------------------------------------

    /** Blueprint should play the companion's ability animation here. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Ability|Visual")
    void OnAbilityAnimationRequested(FName AbilityID, FName ContextID);

    /** Blueprint should trigger voice line playback here via VAudioManager. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Ability|Audio")
    void OnAbilityVoiceRequested(FName VoiceLineID, FName CompanionID);

    // ------------------------------------------------------------------
    // UActorComponent overrides
    // ------------------------------------------------------------------

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:

    /** Companion ID resolved from AbilityData->CompanionID at InitComponent time. */
    FName CachedCompanionID = NAME_None;

    /** World-time when the ability last fired. Compared against cooldown. */
    float LastFireTime = -9999.0f;

    /** World-time of the last global-cooldown fire (shared across all abilities on this actor). */
    float LastGlobalFireTime = -9999.0f;

    /** True while the protagonist is within ActivationRange (prevents re-firing mid-range). */
    bool bIsInProximityRange = false;

    /** True once InitComponent has been called successfully. */
    bool bIsInitialized = false;

    /**
     * Core fire logic called by both TickComponent and TriggerManually.
     * Handles cooldown write, delegate broadcast, and BIE invocation.
     */
    void FireAbility(FName ContextID);

    /**
     * Checks proximity to the nearest matching world actor.
     * Returns the actor's tag (AbilityContextID) if in range, NAME_None otherwise.
     * Only called when TriggerType == OnProximity.
     */
    FName CheckProximity() const;

    /** Returns the effective activation range based on current approval tier. */
    float GetEffectiveRange() const;

    /** Returns the effective cooldown in seconds (AbilityData->CooldownSeconds or default). */
    float GetEffectiveCooldown() const;

    /** Returns true if both per-ability and global cooldowns have elapsed. */
    bool IsCooldownElapsed() const;
};
