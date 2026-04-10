#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"                            // EVGameSpeedContext, EVWeaponType, EVStatusEffect, EVHalfRaceType, EVTraversalPathType
#include "VAnimationStateData.h"               // EVAnimationState
#include "Audio/VSpineEventSoundMap.h"         // UVSpineEventSoundMap, FVSpineEventSoundEntry
#include "VAnimationStateComponent.generated.h"

// Forward declarations — full headers are included in the .cpp only.
// Keeping these as forward declarations prevents circular include chains
// (VBaseCharacter.h already includes this component).
class AVBaseCharacter;
class AVProtagonist;
class UVEquipmentComponent;
class UVHalfRaceComponent;
class UVBurstSystem;


/**
 * UVAnimationStateComponent
 *
 * Actor component that manages animation state and audio event dispatch
 * for all characters in Valdruun. Attach to every AVBaseCharacter subclass.
 *
 * ─── Phase 33 Patch B (existing) ───────────────────────────────────────
 * Game Speed Multiplier:
 *   Binds to VGameSpeedManager::OnGameSpeedChanged and updates the Spine
 *   skeleton's TimeScale when the Overworld speed context changes.
 *   Combat animations always play at 1× (turn timing managed by
 *   VGameSpeedManager::GetTurnTransitionDelay()).
 *
 * ─── Phase 60 (new) ────────────────────────────────────────────────────
 * Animation State System:
 *   Exposes EVAnimationState CurrentState and a set of BlueprintReadOnly
 *   boolean fields that Animation Blueprints and Spine controllers read
 *   to decide which animation to play.
 *
 *   UpdateFromCharacter() polls the owner's combat components and updates
 *   all state fields in one call. Blueprint calls this at key moments:
 *   turn start, burst trigger, status applied, damage taken.
 *   There is NO per-frame Tick — state updates are event-driven.
 *
 * THREE SPINE TRACKS
 * ──────────────────
 *   Track 0 — Body animations (idle, walk, attack, death) — looping
 *   Track 1 — Hit reactions (blend overlay on top of body) — one-shot
 *   Track 2 — Status effect overlays (poison shimmer, frozen, etc.) — looping
 *
 * AUDIO EVENTS
 * ─────────────
 *   Blueprint wires USpineSkeletonComponent::OnAnimationEvent to
 *   NotifySpineEvent(). This component looks up the event in
 *   SpineEventSoundMap and spawns the sound at the character's location.
 *   VAudioManager is NOT used for character SFX — all character sounds
 *   route through SpineEventSoundMap.
 *
 * SPINE PLUGIN DEPENDENCY
 * ────────────────────────
 *   C++ never hard-includes Spine headers. All Spine calls (SetAnimation,
 *   SetTimeScale) fire BlueprintImplementableEvents that Blueprint
 *   delegates to USpineSkeletonComponent. This keeps the component
 *   compilable without the plugin.
 *
 * GDD reference: § 3.1 — ATB+ System (animation pace during combat)
 * Phase 33 Patch B — Game Speed Multiplier System
 * Phase 60 — Animation State Driver
 */
UCLASS(ClassGroup = "Characters", meta = (BlueprintSpawnableComponent))
class VGAME_API UVAnimationStateComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVAnimationStateComponent();

protected:

    /**
     * Caches the owner as AVBaseCharacter, binds VGameSpeedManager for
     * time-scale updates, and applies the current Overworld speed immediately.
     */
    virtual void BeginPlay() override;

    /**
     * Unbinds all delegates to prevent stale callbacks after the actor ends.
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


public:

    // =========================================================================
    // SPINE COMPONENT REFERENCE  (Phase 33)
    // =========================================================================

    /**
     * Registers the Spine skeleton component that this component drives.
     *
     * Blueprint calls this in its BeginPlay after the Spine component is
     * available (Spine components are created in the Blueprint constructor,
     * not C++ — we cannot cache them at C++ BeginPlay time).
     *
     * @param InSpineComponent  The USpineSkeletonComponent (passed as base
     *                          UActorComponent to avoid a hard Spine include).
     *                          Pass nullptr to disconnect.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State|Spine")
    void SetSpineComponent(UActorComponent* InSpineComponent);

    /**
     * Returns the currently registered Spine component, or null if none.
     * Blueprint uses this to query the component for additional Spine calls.
     */
    UFUNCTION(BlueprintPure, Category = "Animation State|Spine")
    UActorComponent* GetSpineComponent() const { return CachedSpineComponent.Get(); }


    // =========================================================================
    // TIME SCALE  (Phase 33)
    // =========================================================================

    /**
     * Returns the current animation time scale applied to the Spine component.
     * 1.0 = normal. Values above 1.0 = faster (Overworld speed-up setting).
     * Always 1.0 during combat — turn timing is VGameSpeedManager's domain.
     */
    UFUNCTION(BlueprintPure, Category = "Animation State|Speed")
    float GetCurrentTimeScale() const { return CurrentTimeScale; }

    /**
     * Manually override the animation time scale.
     * The speed manager's value is restored on the next OnGameSpeedChanged
     * event or by calling ApplySpeedManagerTimeScale() explicitly.
     *
     * Use for skill effects that need a brief slow-motion or snap.
     *
     * @param NewTimeScale  Target time scale (0.0–10.0). Clamped internally.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State|Speed")
    void SetTimeScaleOverride(float NewTimeScale);

    /**
     * Restores the Spine time scale to whatever VGameSpeedManager currently
     * dictates for the Overworld context.
     * Call this after SetTimeScaleOverride to clean up.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State|Speed")
    void ApplySpeedManagerTimeScale();


    // =========================================================================
    // ANIMATION STATE FIELDS  (Phase 60)
    // =========================================================================

    /**
     * The character's current resolved animation state.
     * Updated every time UpdateFromCharacter() is called.
     * Blueprint reads this to decide which body animation to play on Track 0.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    EVAnimationState CurrentState = EVAnimationState::Idle;

    /**
     * Weapon type equipped in the primary slot.
     * Used by GetAnimationNameForState() to build "attack_longsword" etc.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    EVWeaponType EquippedWeaponType = EVWeaponType::None;

    /** True when the owner is in the Stagger state (lost a turn; enemy-only). */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsStaggered = false;

    /** True during an active Burst Phase window. */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsBursting = false;

    /**
     * True while the character has Guard active.
     * Set by Blueprint (VGuardParrySystem has no C++ tick; Blueprint
     * sets bIsGuarding from the Guard button hold binding).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Animation State")
    bool bIsGuarding = false;

    /** True when the owner's CurrentHP == 0. Stays true — death is permanent. */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsDead = false;

    /**
     * True while the protagonist is in the shadow (pre-creation) state.
     * Drives "shadow_idle" and "shadow_walk" animation name variants.
     * Always false for companions and enemies.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsShadow = false;

    /**
     * True when the party is submerged underwater.
     * Mirrors VGameEventDispatcher::bIsUnderwater.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsUnderwater = false;

    /**
     * True while the party is on an active overworld traversal path.
     * Mirrors VGameEventDispatcher::bIsTraversing.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    bool bIsTraversing = false;

    /**
     * Type of traversal currently active (Standard / Climbing / Underwater / Aerial).
     * Used by DetermineCurrentState() to choose ClimbUp, WindFloat, etc.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    EVTraversalPathType CurrentTraversalType = EVTraversalPathType::Standard;

    /**
     * Character's current movement speed in cm/s.
     * Blueprint sets this from the character's Velocity magnitude each frame.
     * Used by DetermineCurrentState() to distinguish Idle, Walk, and Run.
     * The threshold for Walk vs. Idle is ValdruunConstants::WalkSpeedThreshold.
     * The threshold for Run is ValdruunConstants::RunSpeedThreshold.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Animation State")
    float MovementSpeed = 0.0f;

    /**
     * Owner's CurrentHP as a 0.0–1.0 fraction of MaxHP.
     * Blueprint reads this to drive hurt overlays and low-HP visual effects.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    float HPPercent = 1.0f;

    /**
     * The most recently applied status effect on this character.
     * EVStatusEffect::None when no status is active.
     * Blueprint uses this to choose the Track 2 status overlay animation.
     * Updated by UpdateFromCharacter().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Animation State")
    EVStatusEffect MostRecentStatus = EVStatusEffect::None;


    // =========================================================================
    // SOUND MAP  (Phase 60)
    // =========================================================================

    /**
     * DataAsset that maps Spine event names to sound playback definitions.
     * Assign the correct archetype map per character in the Blueprint defaults
     * (e.g. DA_SoundMap_Protagonist, DA_SoundMap_Keth, DA_SoundMap_Riftborn).
     *
     * If null, NotifySpineEvent() logs a warning and skips audio dispatch.
     * The gameplay animation still plays correctly — audio is non-blocking.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation State|Audio")
    TObjectPtr<UVSpineEventSoundMap> SpineEventSoundMap;

    /**
     * The surface material the owner is currently standing on.
     * Drives surface-variant footstep sounds (stone, grass, wood, etc.).
     * Blueprint updates this from a LineTrace hit result's physical material tag
     * whenever the character moves onto a new surface type.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Animation State|Audio")
    FName CurrentSurface = NAME_None;


    // =========================================================================
    // STATE UPDATE  (Phase 60)
    // =========================================================================

    /**
     * Read all combat and world state from the owner's components and update
     * all state fields (CurrentState, bIsStaggered, bIsBursting, HPPercent, etc.).
     *
     * Fires OnAnimationStateChanged() and SetAnimation() automatically if the
     * resolved state differs from the previous CurrentState.
     *
     * WHEN TO CALL
     * ─────────────
     * Blueprint should call this at:
     *   • Turn start (VCombatComponent turn begin)
     *   • Status effect applied or cleared
     *   • Burst Phase start / end (UVBurstSystem delegates)
     *   • Damage taken (TakeDamage result)
     *   • Zone transition / traversal start-end
     *
     * It is NOT called on Tick — polling is event-driven to avoid overhead.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State")
    void UpdateFromCharacter();


    // =========================================================================
    // ANIMATION DISPATCH  (Phase 60)
    // =========================================================================

    /**
     * Request a Spine animation on the given track.
     * Fires the OnSetAnimation BlueprintImplementableEvent, which Blueprint
     * implements by calling USpineSkeletonComponent::SetAnimation(Track, AnimName, bLoop).
     *
     * C++ cannot call Spine methods directly — Blueprint bridges the gap.
     *
     * TRACKS
     * ──────
     *   Track 0 = body animation (replaces current body animation)
     *   Track 1 = hit reaction overlay (blends on top, plays once)
     *   Track 2 = status effect overlay (looping shimmer/glow)
     *
     * @param Track     Spine track index (0, 1, or 2).
     * @param AnimName  Exact Spine animation name string (case-sensitive).
     * @param bLoop     True to loop; false for a one-shot.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State")
    void SetAnimation(int32 Track, const FString& AnimName, bool bLoop);

    /**
     * Returns the Spine animation name string for the given state.
     *
     * SPECIAL CASES
     * ─────────────
     * • Attack → "attack_" + weapon type suffix (e.g. "attack_longsword")
     * • Idle / Walk when bIsShadow is true → "shadow_idle" / "shadow_walk"
     * • WindFloat when owner is Galeborn half-race → "wind_float_fast"
     * • All other states → fixed lowercase string from the mapping table
     *
     * Returns "idle" if the state has no defined mapping.
     *
     * @param State  The animation state to resolve.
     * @return       Spine animation name string.
     */
    UFUNCTION(BlueprintPure, Category = "Animation State")
    FString GetAnimationNameForState(EVAnimationState State) const;

    /**
     * Returns a lowercase FString suffix for the given weapon type.
     * Used when building attack animation names: "attack_" + GetWeaponSuffix().
     * Example: EVWeaponType::Longsword → "longsword"
     *
     * @param WeaponType  The weapon type to convert.
     * @return            Lowercase suffix string.
     */
    UFUNCTION(BlueprintPure, Category = "Animation State")
    static FString GetWeaponTypeSuffix(EVWeaponType WeaponType);


    // =========================================================================
    // SPINE AUDIO EVENT DISPATCH  (Phase 60)
    // =========================================================================

    /**
     * Called by Blueprint when a Spine animation event fires on Track 0.
     * Looks up EventName in SpineEventSoundMap and spawns the resolved sound
     * at the character's location.
     *
     * HOW TO WIRE IN BLUEPRINT
     * ─────────────────────────
     * In the Blueprint subclass, bind USpineSkeletonComponent::OnAnimationEvent
     * (a dynamic delegate fired by the Spine runtime) to a custom function, then
     * call NotifySpineEvent(EventName, CurrentSurface) from that function.
     *
     * SURFACE VARIANTS
     * ─────────────────
     * For "footstep" events, CurrentSurface is checked against SurfaceVariants
     * in the sound map entry. Set CurrentSurface from the character's physics
     * material on foot contact.
     *
     * @param EventName    Spine event name exactly as authored in the Spine editor.
     * @param SurfaceName  Current surface tag (pass CurrentSurface for footsteps;
     *                     pass NAME_None for non-surface events).
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State|Audio")
    void NotifySpineEvent(FName EventName, FName SurfaceName);


    // =========================================================================
    // BLUEPRINT IMPLEMENTABLE EVENTS  (Phase 33 + Phase 60)
    // =========================================================================

    /**
     * [Phase 33] Fired when the animation time scale changes.
     * Blueprint calls USpineSkeletonComponent::SetTimeScale(NewTimeScale).
     *
     * @param NewTimeScale  New playback rate (1.0 = normal).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation State|Speed")
    void OnTimeScaleChanged(float NewTimeScale);

    /**
     * [Phase 60] Fired when CurrentState changes to a new value.
     * Blueprint may update visual effects, portrait indicators, or HUD elements
     * in response to state transitions.
     *
     * @param NewState  The state just entered.
     * @param OldState  The state just left.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation State")
    void OnAnimationStateChanged(EVAnimationState NewState, EVAnimationState OldState);

    /**
     * [Phase 60] Fired by SetAnimation() — Blueprint implements this to call
     * USpineSkeletonComponent::SetAnimation(Track, AnimName, bLoop).
     *
     * C++ cannot call Spine methods directly (plugin dependency). This event
     * is the bridge that hands control to Blueprint for the actual Spine call.
     *
     * @param Track     Spine track index (0, 1, or 2).
     * @param AnimName  Spine animation name to play.
     * @param bLoop     True to loop continuously; false for one-shot.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation State")
    void OnSetAnimation(int32 Track, const FString& AnimName, bool bLoop);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 33 — PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Weak pointer to the Spine component registered by Blueprint. */
    TWeakObjectPtr<UActorComponent> CachedSpineComponent;

    /** Current time scale applied to the Spine component. */
    float CurrentTimeScale = 1.0f;


    // ─────────────────────────────────────────────────────────────────────
    // PHASE 60 — PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached owner as AVBaseCharacter.
     * Set in BeginPlay — null if the owner is not a VBaseCharacter subclass.
     * All UpdateFromCharacter() reads go through this pointer.
     */
    UPROPERTY()
    TObjectPtr<AVBaseCharacter> CachedOwner;

    /** The state that was active before the most recent UpdateFromCharacter() call. */
    EVAnimationState PreviousState = EVAnimationState::Idle;


    // ─────────────────────────────────────────────────────────────────────
    // PHASE 33 — PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameSpeedManager::OnGameSpeedChanged.
     * Only reacts to the Overworld context — other contexts do not affect
     * character animation rate.
     */
    UFUNCTION()
    void HandleGameSpeedChanged(EVGameSpeedContext Context, float NewMultiplier);

    /**
     * Internal helper: sets CurrentTimeScale and fires OnTimeScaleChanged.
     * All time scale changes route through this function.
     *
     * @param NewTimeScale  The time scale to apply.
     */
    void ApplyTimeScale(float NewTimeScale);


    // ─────────────────────────────────────────────────────────────────────
    // PHASE 60 — PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Read the owner's combat and world state and return the correct
     * EVAnimationState, applying priority rules from EVAnimationState's
     * header comment.
     *
     * Called internally by UpdateFromCharacter() — not Blueprint-callable.
     *
     * @return  The resolved animation state for the current frame.
     */
    EVAnimationState DetermineCurrentState() const;

    /**
     * True if the owner is a Galeborn half-race protagonist.
     * Used by GetAnimationNameForState() to return "wind_float_fast"
     * instead of "wind_float" for WindFloat state.
     *
     * Reads AVProtagonist::VHalfRaceComponent::GetSecondaryRace().
     * Returns false for companions, enemies, and uninitialized protagonists.
     */
    bool IsOwnerGaleborn() const;
};
