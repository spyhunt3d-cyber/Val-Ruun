#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "World/VTimeSubsystem.h"     // EVTimeZone, FOnTimezoneChanged
#include "VNPCScheduleExecutor.generated.h"

// Forward declarations
class AVNPCCharacter;
class UVNPCManager;
class UVNPCSchedule;
class UVNPCNavigationComponent;


/**
 * UVNPCScheduleExecutor
 *
 * Manages schedule-driven NPC movement across an entire city or zone.
 * Binds to VTimeSubsystem::OnTimezoneChanged and dispatches movement
 * commands to every registered NPC in the zone whenever the time zone flips.
 *
 * OWNERSHIP
 * ──────────
 * One VNPCScheduleExecutor instance is created per populated zone (city,
 * dungeon entrance, overworld camp, etc.) by the zone's Level Blueprint or
 * by VNPCManager at zone load. It lives as a UObject attached to the
 * world's GameInstance so it survives level streaming.
 *
 * SCHEDULE TICK FREQUENCY
 * ────────────────────────
 * Zone changes fire 4 times per 24-minute in-game day (Dawn/Day/Dusk/Night).
 * There is NO per-frame tick — the executor is purely event-driven.
 * This keeps NPC AI overhead near zero outside of zone transitions.
 *
 * NIGHT RULES
 * ────────────
 * On Night transition: generic NPCs are hidden (SetActorHiddenInGame).
 * Named and KeyNPCs are never hidden — they navigate to their Night slot.
 * Shopkeeper shops close (bShopOpen = false) at Night and Dusk.
 *
 * DIALOGUE INTERRUPTION
 * ──────────────────────
 * If an NPC is in dialogue when a zone flip fires, MoveToSchedulePosition()
 * is still called — VNPCNavigationComponent::PauseNavigation() means it only
 * stores the new destination. ResumeNavigation() applies it once dialogue ends.
 *
 * GDD reference: § 7 — NPC System, city life, day/night cycle
 * Phase 61 — NPC Navigation System
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVNPCScheduleExecutor : public UObject
{
    GENERATED_BODY()

public:

    UVNPCScheduleExecutor();


    // =========================================================================
    // INITIALIZATION
    // =========================================================================

    /**
     * Initialize the executor for a specific zone.
     * Binds to VTimeSubsystem::OnTimezoneChanged and applies the schedule
     * for the current time zone immediately (so NPCs start at the right spot
     * when a zone loads mid-day rather than always resetting to Dawn).
     *
     * Call this from the zone's Level Blueprint after all NPC actors have
     * been placed and registered with VNPCManager.
     *
     * @param InWorldContext   Any UObject in the world (used to find subsystems).
     * @param InZoneID         The zone/city ID this executor manages.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Schedule")
    void Initialize(UObject* InWorldContext, FName InZoneID);

    /**
     * Unbind from VTimeSubsystem and clear the zone reference.
     * Call this when the zone unloads (Level Blueprint EndPlay or VZoneManager
     * zone-unload callback). After this call the executor is inert.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Schedule")
    void Shutdown();


    // =========================================================================
    // MANUAL DISPATCH
    // =========================================================================

    /**
     * Force all NPCs in the zone to update their scheduled position immediately.
     * Useful after dynamically spawning NPCs into a zone that already has an
     * active executor (the newly-spawned NPC missed the last zone-change event).
     *
     * @param Zone  The time zone to apply. Typically the current zone.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Schedule")
    void RefreshAllNPCs(EVTimeZone Zone);

    /**
     * Force a single NPC to update its scheduled position for the given zone.
     * Call this immediately after spawning a new NPC into an active zone.
     *
     * @param NPC   The NPC to update.
     * @param Zone  The time zone to apply.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Schedule")
    void RefreshSingleNPC(AVNPCCharacter* NPC, EVTimeZone Zone);


    // =========================================================================
    // QUERIES
    // =========================================================================

    /** True if Initialize() has been called and Shutdown() has not yet been called. */
    UFUNCTION(BlueprintPure, Category = "NPC Schedule")
    bool IsActive() const { return bIsActive; }

    /** Returns the zone ID this executor is managing. NAME_None if not initialized. */
    UFUNCTION(BlueprintPure, Category = "NPC Schedule")
    FName GetManagedZoneID() const { return ManagedZoneID; }


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The zone/city ID this executor manages. Used to filter NPC queries. */
    FName ManagedZoneID = NAME_None;

    /** True after Initialize(), false after Shutdown(). Guards double-init. */
    bool bIsActive = false;

    /**
     * Weak pointer to the world context used to look up subsystems.
     * Stored so HandleTimezoneChanged can get VNPCManager and VTimeSubsystem
     * without a static-context lookup.
     */
    TWeakObjectPtr<UObject> WorldContext;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VTimeSubsystem::OnTimezoneChanged in Initialize().
     * Dispatches schedule updates to all NPCs in ManagedZoneID.
     *
     * @param OldZone  The zone that just ended.
     * @param NewZone  The zone that is now active.
     */
    UFUNCTION()
    void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply schedule slot for one NPC at the given zone.
     * Reads the NPC's schedule, finds the correct slot, decides night visibility,
     * and calls VNPCNavigationComponent::MoveToSchedulePosition().
     *
     * @param NPC   The NPC to update.
     * @param Zone  The time zone to apply.
     */
    void DispatchScheduleToNPC(AVNPCCharacter* NPC, EVTimeZone Zone);

    /**
     * Apply night visibility rules for a single NPC.
     * Generic NPCs (not KeyNPC or named quest NPC) are hidden at night.
     * Named NPCs are always visible — they retreat indoors instead.
     *
     * @param NPC      The NPC to update.
     * @param bNight   True if the current zone is Night.
     */
    void ApplyNightVisibility(AVNPCCharacter* NPC, bool bNight);
};
