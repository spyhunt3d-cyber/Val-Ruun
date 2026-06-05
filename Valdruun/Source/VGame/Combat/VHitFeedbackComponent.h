// VHitFeedbackComponent.h
//
// An actor component that manages all "I just got hit" visual responses for a
// combat character: brief material flash (white-red), screen shake (for the
// protagonist only), and a one-frame sprite offset impulse.
//
// HOW IT WORKS
// ─────────────
// Call TriggerHitFlash(HitType) from VBattleManager::NotifyActionResolved()
// after damage is applied to a target.  The component handles everything else
// internally using two FTimerHandle objects:
//
//   1. FlashTimer    — runs every FlashTickInterval for FlashDuration seconds,
//                      lerping MaterialInstance's "HitFlashIntensity" scalar
//                      from 1.0 → 0.0.
//   2. ShakeTimer    — if the owner is the protagonist, fires a one-shot camera
//                      shake of the correct strength via VCameraManager.
//
// Blueprint is responsible for:
//   • Creating a Dynamic Material Instance from the character's mesh material
//     and assigning it to HitFlashMaterialInstance (called from BeginPlay on
//     the owning Blueprint character).
//   • Optionally binding OnHitFlashStarted / OnHitFlashEnded BIEs to play
//     a hit SFX or blink the portrait card.
//
// This component's Tick is disabled — all timing is driven by FTimerHandles
// so there is zero overhead between hits.
//
// Phase 103 — Hit Feedback & Damage Numbers

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"   // EVHitType (None, Normal, Weakness, Critical, WeaknessCrit, Resisted, Stagger)
#include "VHitFeedbackComponent.generated.h"


// Forward declarations — full headers in the .cpp only.
class UMaterialInstanceDynamic;
class UVCameraManager;


// =============================================================================
// ENUMERATIONS
// =============================================================================

/**
 * EVHitType
 *
 * Categorises the visual intensity of a hit.
 * VBattleManager::NotifyActionResolved() resolves this from the FVDamageResult
 * flags and passes it to TriggerHitFlash().
 *
 * Ordering: more intense types use longer flash durations and stronger camera
 * shake to give the player instant tactile feedback about hit quality.
 */
UENUM(BlueprintType)
enum class EVHitType : uint8
{
    /** Physical hit, no elemental or critical modifier. */
    Normal         UMETA(DisplayName = "Normal"),

    /** Hit struck an elemental weakness — 2.0× damage. */
    Weakness       UMETA(DisplayName = "Weakness"),

    /** Hit landed as a critical strike — 1.5× damage. */
    Critical       UMETA(DisplayName = "Critical"),

    /** Hit struck a weakness AND was a critical — 3.0× effective. */
    WeaknessCrit   UMETA(DisplayName = "Weakness + Critical"),

    /** Hit was resisted — 0.5× damage. */
    Resisted       UMETA(DisplayName = "Resisted"),

    /** The final hit that depleted all shield layers — full Stagger result. */
    Stagger        UMETA(DisplayName = "Stagger"),

    /** No damage (miss, block, or immune). */
    None           UMETA(DisplayName = "None")
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fires when a new hit flash begins.
 * Blueprint portrait overlays and SFX systems bind this to show the hit type
 * icon and play the correct impact sound.
 *
 * @param HitType  The category of hit that just occurred.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnHitFlashStarted, EVHitType, HitType);

/**
 * Fires when the flash finishes fading (the material is back to normal).
 * Blueprint can use this to end any lingering highlight on portraits.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnHitFlashEnded);


// =============================================================================
// COMPONENT
// =============================================================================

/**
 * UVHitFeedbackComponent
 *
 * Attach one of these to every combat character (protagonst, companion, enemy).
 * The component drives a "HitFlashIntensity" scalar on the character's material
 * to produce a white-to-colour flash, and optionally triggers a camera shake
 * via VCameraManager when the component owner is the protagonist.
 *
 * MATERIAL REQUIREMENT
 * ─────────────────────
 * The character's sprite/mesh material must expose a scalar parameter named
 * "HitFlashIntensity" (0 = no flash, 1 = full flash colour).  The Blueprint
 * character class creates a UMaterialInstanceDynamic from BeginPlay and assigns
 * it to the HitFlashMaterialInstance UPROPERTY on this component.
 *
 * GDD reference: § 3.1 — Hit response visual feedback
 * Phase 103 — Hit Feedback & Damage Numbers
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVHitFeedbackComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CONSTRUCTION
    // ─────────────────────────────────────────────────────────────────────

    /** Disables Tick — all timing is FTimerHandle driven. */
    UVHitFeedbackComponent();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION (set in Blueprint's Details panel)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The dynamic material instance whose "HitFlashIntensity" scalar we drive.
     * Assign this in the owning Blueprint's BeginPlay:
     *   HitFeedbackComp->HitFlashMaterialInstance =
     *       GetMesh()->CreateAndSetMaterialInstanceDynamic(0);
     * If null, colour flash is skipped but shake and delegates still fire.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Hit Feedback")
    TObjectPtr<UMaterialInstanceDynamic> HitFlashMaterialInstance;

    /**
     * If true, this component will trigger a camera shake on every hit.
     * Set to true on the protagonist Blueprint; leave false on enemies and
     * companions (too much shake would be nauseating in group fights).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Feedback")
    bool bTriggerCameraShake = false;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Blueprint SFX, portrait highlight, and hit-type icon systems bind this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Hit Feedback")
    FVOnHitFlashStarted OnHitFlashStarted;

    /**
     * Blueprint portrait overlays bind this to end any hit-type highlight.
     */
    UPROPERTY(BlueprintAssignable, Category = "Hit Feedback")
    FVOnHitFlashEnded OnHitFlashEnded;


    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINT (called from VBattleManager::NotifyActionResolved)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a hit-flash sequence for the given hit category.
     *
     * Safe to call while a flash is already in progress — the previous timer
     * is cleared and a fresh flash starts immediately (important for fast chain
     * attacks hitting the same target multiple times in one turn).
     *
     * @param HitType  The hit category, resolved by VBattleManager from
     *                 FVDamageResult.bWasWeakness / bWasCritical / bStagger.
     */
    UFUNCTION(BlueprintCallable, Category = "Hit Feedback")
    void TriggerHitFlash(EVHitType HitType);

    /**
     * Immediately reset the flash material back to 0.0 without waiting for the
     * timer to complete.  Call this when the character dies so their material
     * stays clean while the death animation plays.
     */
    UFUNCTION(BlueprintCallable, Category = "Hit Feedback")
    void CancelHitFlash();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS (Blueprint provides visual hooks)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when TriggerHitFlash starts.
     * Blueprint plays hit SFX, jiggles the portrait, or starts a VFX emitter.
     * C++ fires OnHitFlashStarted delegate instead if no Blueprint override needed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hit Feedback")
    void OnHitFeedbackStarted(EVHitType HitType);

    /**
     * Called when the flash finishes fading to zero.
     * Blueprint ends portrait highlight or dismisses hit-type icon.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hit Feedback")
    void OnHitFeedbackEnded();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Running flash duration for the current sequence.
     * Set by TriggerHitFlash() from the VGameConstants flash duration for HitType.
     */
    float ActiveFlashDuration = 0.0f;

    /**
     * Total elapsed time since the current flash began.
     * Incremented each timer tick; used to lerp IntensityParam toward 0.
     */
    float FlashElapsed = 0.0f;

    /** Timer that drives the per-tick intensity lerp. */
    FTimerHandle FlashTimerHandle;

    /** Cached hit type for the current sequence — forwarded to delegate/BIE. */
    EVHitType ActiveHitType = EVHitType::None;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the total flash duration in seconds for a given hit type.
     * Values defined in VGameConstants::HitFlash* constants.
     */
    static float GetFlashDurationForType(EVHitType HitType);

    /**
     * Triggers the correct VCameraManager shake method for the hit type.
     * Stagger → NotifyStaggerOccurred() (medium shake).
     * All other hit types → NotifyHeavyAttackLanded() (light shake).
     * Only called when bTriggerCameraShake == true.
     */
    void TriggerCameraShake(EVHitType HitType);

    /**
     * Called by FlashTimerHandle on every FlashTickInterval.
     * Advances FlashElapsed, updates HitFlashIntensity material param,
     * and clears the timer once the full duration has elapsed.
     */
    UFUNCTION()
    void OnFlashTick();

    /**
     * Resets the "HitFlashIntensity" scalar to 0.0 on HitFlashMaterialInstance.
     * Called at the end of a flash sequence and by CancelHitFlash().
     */
    void ResetFlashMaterial();
};
