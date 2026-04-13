#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnvironmentalHazardSystem.generated.h"

class AVBaseCharacter;
class UVStatusEffectManager;

// ─── Delegate Declarations ────────────────────────────────────────────────────

/** Fires when a character enters or starts their turn on a hazard tile. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnHazardTriggered,
    AVBaseCharacter*, AffectedCharacter,
    EVHazardType, HazardType,
    bool, bEffectApplied);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVHazardZone
 *
 * Describes a single hazard zone in the combat arena.
 * Hazard zones are registered at combat start by the battle manager,
 * which reads them from Blueprint-placed hazard actors in the level.
 */
USTRUCT(BlueprintType)
struct FVHazardZone
{
    GENERATED_BODY()

    /** Unique identifier for this hazard zone (e.g. "hazard_leyweb_a"). */
    UPROPERTY(BlueprintReadOnly, Category = "Hazard")
    FName ZoneID;

    /** The type of environmental hazard this zone represents. */
    UPROPERTY(BlueprintReadOnly, Category = "Hazard")
    EVHazardType HazardType = EVHazardType::LeyWeb;

    /**
     * World-space radius of this hazard zone (sphere test).
     * Blueprint sets this from the collision volume of the hazard actor.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Hazard")
    float Radius = 200.0f;

    /**
     * World-space center of the hazard zone.
     * Updated each tick by Blueprint if the hazard can move (e.g. NullriftPatch).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Hazard")
    FVector Center = FVector::ZeroVector;

    /** True if this hazard is currently active. Blueprint can deactivate zones mid-combat. */
    UPROPERTY(BlueprintReadOnly, Category = "Hazard")
    bool bIsActive = true;

    FVHazardZone() {}
};


/**
 * UVEnvironmentalHazardSystem
 *
 * Manages environmental hazard zones in combat arenas.
 * Hazard zones are defined by Blueprint-placed actors; the battle manager
 * registers them here before combat begins.
 *
 * On each character's turn start (NotifyTurnStarted), the system checks
 * whether the character is inside any active hazard zone and applies
 * the corresponding effect via VStatusEffectManager.
 *
 * Hazard types and effects (see VGameConstants.h for exact values):
 *   LeyWeb           — 30% chance to apply Stun for HazardStunDurationTurns (1)
 *   NullLabyrinth    — applies 1 NullriftStack unconditionally
 *   ResonanceChamber — sets a per-turn flag (HazardResonanceDamageBonus) read
 *                      by VDamageCalculator; no status effect applied
 *   FireTerrain      — applies Burn for HazardBurnDurationTurns (3)
 *   IceTerrain       — applies Slow for HazardSlowDurationTurns (2)
 *   NullriftPatch    — 50% chance to apply 1 NullriftStack
 *   VoidCrack        — deals Null damage equal to 5% of character's MaxHP
 *
 * Pattern: UObject-per-encounter, owned by the battle manager.
 * Create: NewObject<UVEnvironmentalHazardSystem>(BattleManager)
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnvironmentalHazardSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * Call at combat start to register all hazard zones present in this arena.
     * Blueprint reads hazard actors from the level and passes their data here.
     *
     * @param Zones         All hazard zones active in this combat arena.
     * @param WorldContext  Any UObject with a valid World (for subsystem access).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void InitializeHazards(const TArray<FVHazardZone>& Zones, UObject* WorldContext);

    /** Clears all registered hazard zones. Call at combat end. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void Shutdown();

    // ─── Turn Integration ─────────────────────────────────────────────────────

    /**
     * Call at the start of each character's turn to process hazard effects.
     * Iterates all active hazard zones, checks proximity, applies effects.
     *
     * @param Character     The character whose turn is starting.
     * @param StatusManager The StatusEffectManager for this character.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void NotifyTurnStarted(AVBaseCharacter* Character,
                           UVStatusEffectManager* StatusManager);

    // ─── Zone Management ──────────────────────────────────────────────────────

    /** Registers a new hazard zone at runtime (e.g. a boss summons a NullriftPatch). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void RegisterHazardZone(const FVHazardZone& Zone);

    /** Deactivates a hazard zone by ID (e.g. the protagonist destroys the LeyWeb source). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void DeactivateHazardZone(FName ZoneID);

    /**
     * Updates the center position of a movable hazard zone.
     * Blueprint calls this each tick for dynamic hazards.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    void UpdateHazardZonePosition(FName ZoneID, const FVector& NewCenter);

    // ─── Queries ──────────────────────────────────────────────────────────────

    /** Returns true if a character is currently inside at least one active hazard zone. */
    UFUNCTION(BlueprintPure, Category = "Combat|Hazards")
    bool IsCharacterInHazard(AVBaseCharacter* Character) const;

    /**
     * Returns all active hazard zones that the character is currently inside.
     * Blueprint uses this to display hazard indicators on the character portrait.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Hazards")
    TArray<FVHazardZone> GetHazardsContaining(AVBaseCharacter* Character) const;

    /**
     * Returns true if the ResonanceChamber bonus should apply to the current attack.
     * VDamageCalculator calls this to add HazardResonanceDamageBonus to the damage multiplier.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Hazards")
    bool IsCharacterInResonanceChamber(AVBaseCharacter* Character) const;

    /** Returns all registered hazard zones (active and inactive). */
    UFUNCTION(BlueprintPure, Category = "Combat|Hazards")
    const TArray<FVHazardZone>& GetAllHazardZones() const { return HazardZones; }

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires each time a hazard is processed for a character at turn start.
     * Blueprint: play hazard VFX on the affected tile, update combat log.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Hazards")
    FVOnHazardTriggered OnHazardTriggered;

private:

    /** All hazard zones registered for this encounter. */
    TArray<FVHazardZone> HazardZones;

    /** World context for subsystem access. */
    TWeakObjectPtr<UObject> CachedWorldContext;

    /** True if the zone center is within zone's Radius of the character's location. */
    bool IsCharacterInZone(AVBaseCharacter* Character, const FVHazardZone& Zone) const;

    /**
     * Applies the hazard effect to a character based on zone type.
     * Returns true if the effect was successfully applied.
     */
    bool ApplyHazardEffect(AVBaseCharacter* Character,
                           const FVHazardZone& Zone,
                           UVStatusEffectManager* StatusManager);

    /** Applies Null damage equal to VoidCrackDamagePct of MaxHP. */
    void ApplyVoidCrackDamage(AVBaseCharacter* Character);
};
