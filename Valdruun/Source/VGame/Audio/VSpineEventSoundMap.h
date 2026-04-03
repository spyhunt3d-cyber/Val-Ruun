#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "VSpineEventSoundMap.generated.h"


/**
 * FVSpineEventSoundEntry
 *
 * Defines how a single named Spine animation event maps to audio playback.
 * Stored in UVSpineEventSoundMap::EventSoundEntries.
 *
 * RANDOM VARIATION
 * ─────────────────
 * SoundAssets is an array — the audio system picks one at random each time the
 * event fires. This avoids the "machine gun" effect on repeated actions like
 * footsteps or weapon swings.
 *
 * SURFACE VARIANTS
 * ─────────────────
 * SurfaceVariants overrides SoundAssets for surface-specific sounds. On "footstep"
 * events, the character's current surface FName (e.g. "stone", "grass") is checked
 * here first. If found, one of the surface sounds is played instead. If not found,
 * falls back to SoundAssets.
 *
 * PITCH VARIATION
 * ────────────────
 * PitchVariance adds a random offset in [-PitchVariance, +PitchVariance] to the
 * base pitch of 1.0 every time the sound plays. Keeps repeated sounds feeling natural.
 * A variance of 0.0 means no pitch change.
 *
 * INTEGRATION NOTE — VAnimationStateComponent
 * ─────────────────────────────────────────────
 * VAnimationStateComponent (Phase 18) holds a reference to UVSpineEventSoundMap*
 * and calls the sound dispatch logic when a Spine event fires. VAudioManager is NOT
 * called for character SFX — all character sounds route through this system.
 * See Phase 18 for the full Spine event pipeline.
 *
 * GDD reference: § 21 — Character SFX authored in Spine events
 */
USTRUCT(BlueprintType)
struct FVSpineEventSoundEntry
{
    GENERATED_BODY()

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The exact Spine event name as authored in the Spine editor.
     * Must match case exactly — "footstep" ≠ "Footstep".
     * Common names: "footstep", "weapon_swing", "weapon_impact",
     *               "spell_cast", "spell_impact", "death",
     *               "burst_activate", "level_up", "status_applied"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry")
    FString SpineEventName;


    // ─────────────────────────────────────────────────────────────────────
    // SOUND ASSETS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Pool of sound assets to pick from randomly when this Spine event fires.
     * Having multiple assets avoids the "machine gun" effect on rapid events.
     * At least one entry is required. Null entries are skipped.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry")
    TArray<TObjectPtr<USoundBase>> SoundAssets;

    /**
     * Surface-specific sound overrides for footstep-type events.
     * Key = surface FName (e.g. "ice", "stone", "grass", "wood", "metal").
     * Value = sound asset to play on that surface instead of SoundAssets.
     * If the character's current surface is not in this map, SoundAssets is used.
     * Ignored for events that are not footsteps.
     *
     * Surface FNames are set by world geometry — trigger volumes or terrain
     * material tag systems in the level. VAnimationStateComponent reads
     * the current surface from the character's physics material on foot contact.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry")
    TMap<FName, TObjectPtr<USoundBase>> SurfaceVariants;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYBACK PARAMETERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Volume scale applied to this sound on every play.
     * 1.0 = authored volume. Use < 1.0 to globally quiet a sound type
     * (e.g. status_applied at 0.6 so it doesn't overpower combat).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry",
              meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float VolumeMultiplier = 1.0f;

    /**
     * Maximum random pitch offset added each time the sound plays.
     * The actual offset is a random value in [-PitchVariance, +PitchVariance].
     * Final pitch = 1.0 + random_in_range(-PitchVariance, +PitchVariance).
     * 0.0 = no pitch variation (use for sounds that must be tonally consistent).
     * 0.05 is a natural-feeling default for footsteps and light impacts.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry",
              meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float PitchVariance = 0.05f;

    /**
     * Optional attenuation settings for 3D positional audio.
     * If null, the sound plays as 2D (no distance attenuation).
     * Set for character SFX that should fall off with distance (footsteps, impacts).
     * Leave null for UI sounds or 2D-safe effects (level_up, status_applied).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Entry")
    TObjectPtr<USoundAttenuation> AttenuationAsset = nullptr;
};


/**
 * UVSpineEventSoundMap
 *
 * A DataAsset that maps Spine animation event names to audio playback definitions.
 * Create one asset per character archetype (e.g. protagonist, companion, enemy class).
 * VAnimationStateComponent (Phase 18) holds a reference to the appropriate map for
 * each character and dispatches audio on every Spine event.
 *
 * DESIGN PRINCIPLE
 * ─────────────────
 * All character SFX is authored in Spine events, NOT in code.
 * The audio artist adds an event named "footstep" to every footstep frame in Spine,
 * and this map defines which sounds play. Changing a sound requires only editing
 * the DataAsset — no recompile.
 *
 * VAudioManager is never called for character SFX. This system is entirely separate
 * from the adaptive music system. Character SFX and music operate in parallel.
 *
 * COMMON SPINE EVENT NAMES
 * ─────────────────────────
 * These are the standard event names used across all character Spine rigs.
 * Consistent naming across rigs means one sound map can serve multiple characters.
 *
 *   "footstep"        → surface-variant footstep sounds
 *   "weapon_swing"    → whoosh sounds (by weapon type, set in VAnimationStateComponent)
 *   "weapon_impact"   → hit confirmation sounds (by weapon type)
 *   "spell_cast"      → spell initiation sound (by element)
 *   "spell_impact"    → spell hit sound (by element)
 *   "death"           → death sound (by race — set via separate race map)
 *   "burst_activate"  → burst phase activation sound
 *   "level_up"        → level up chime (protagonist only)
 *   "status_applied"  → generic status effect application sound
 *
 * Phase 18 (VAnimationStateComponent) is where the event dispatch logic lives.
 * Phase 59 is where the actual DataAsset contents are filled in the UE5 editor.
 *
 * GDD reference: § 21 — Character SFX pipeline
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSpineEventSoundMap : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * All Spine event → sound mappings for this character or archetype.
     * The event dispatch system in VAnimationStateComponent searches this array
     * by SpineEventName on every Spine event. Order does not matter.
     *
     * For performance: the array is searched linearly. Keep it under ~20 entries
     * per character — typical characters need 8–12. If larger maps are needed,
     * Phase 18 can convert this to a TMap<FString, FVSpineEventSoundEntry>.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Sound Map")
    TArray<FVSpineEventSoundEntry> EventSoundEntries;


    // ─────────────────────────────────────────────────────────────────────
    // LOOKUP HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Find a sound entry by Spine event name.
     * Returns a pointer to the matching entry, or nullptr if not found.
     * VAnimationStateComponent calls this when a Spine event fires.
     * Case-sensitive — must match the Spine event name exactly.
     *
     * @param SpineEventName  The event name string from the Spine runtime.
     * @return                Pointer to the entry, or nullptr if not in the map.
     */
    // Find sound entry by Spine event name (C++ only — struct pointer cannot be BlueprintPure).
    const FVSpineEventSoundEntry* FindEntry(const FString& SpineEventName) const;

    /**
     * Pick a random sound from the given entry's SoundAssets array.
     * Returns nullptr if SoundAssets is empty or all entries are null.
     * Call this when you need a random pick without further surface logic.
     *
     * @param Entry  The sound entry whose SoundAssets to sample.
     */
    UFUNCTION(BlueprintPure, Category = "Spine Sound Map")
    static USoundBase* PickRandomSound(const FVSpineEventSoundEntry& Entry);

    /**
     * Pick the appropriate sound for the given surface variant.
     * Returns the surface-specific sound if SurfaceVariants contains SurfaceName,
     * otherwise falls back to PickRandomSound(Entry).
     *
     * @param Entry        The sound entry to pick from.
     * @param SurfaceName  The current surface FName (e.g. "stone", "grass").
     */
    UFUNCTION(BlueprintPure, Category = "Spine Sound Map")
    static USoundBase* PickSoundForSurface(const FVSpineEventSoundEntry& Entry,
                                           FName SurfaceName);

    /**
     * Calculate a randomized pitch multiplier for this entry.
     * Returns 1.0 + random_in_range(-PitchVariance, +PitchVariance).
     * Caller passes this to UAudioComponent::SetPitchMultiplier before Play().
     *
     * @param Entry  The sound entry whose PitchVariance to use.
     */
    UFUNCTION(BlueprintPure, Category = "Spine Sound Map")
    static float GetRandomizedPitch(const FVSpineEventSoundEntry& Entry);
};
