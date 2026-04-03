#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "World/VTimeSubsystem.h"    // EVTimeZone — Dawn/Day/Dusk/Night
#include "VNPCSchedule.generated.h"


// =============================================================================
// SCHEDULE SLOT STRUCT
// =============================================================================

/**
 * FVScheduleSlot
 *
 * One entry in a VNPCSchedule, binding a time zone to a location in the world.
 * LocationTag is a gameplay tag or actor tag used to find the target patrol point
 * or anchor spot in the level. Blueprint / level designers assign these tags
 * to invisible Target Points placed in the city level.
 *
 * bIndoors is a hint for AVNPCCharacter to play the correct animation set
 * (e.g. sitting at a table vs standing at a market stall).
 *
 * GDD reference: § 7 — Named NPCs, daily routines
 */
USTRUCT(BlueprintType)
struct FVScheduleSlot
{
    GENERATED_BODY()

    /**
     * The time-of-day zone during which this location is active.
     * Dawn=6–8AM, Day=8AM–6PM, Dusk=6–8PM, Night=8PM–6AM.
     * One slot per zone is typical; NPCs can share zones by having
     * the same LocationTag for multiple zones (they don't move between them).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schedule")
    EVTimeZone TimeZone = EVTimeZone::Day;

    /**
     * Actor tag identifying the anchor point the NPC walks to during this zone.
     * Must match a Tag on a Target Point or Actor placed in the city level.
     * AVNPCCharacter::UpdateScheduledLocation() uses GetAllActorsWithTag() to
     * find the destination. Set to NAME_None for "no movement" (stays put).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schedule")
    FName LocationTag = NAME_None;

    /**
     * True if the NPC is inside a building during this slot.
     * Drives the correct idle animation and prevents outdoor ambient sounds
     * from playing while the NPC is seated at an inn, for example.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schedule")
    bool bIndoors = false;
};


// =============================================================================
// NPC SCHEDULE DATA ASSET
// =============================================================================

/**
 * UVNPCSchedule
 *
 * A DataAsset that defines where a named NPC is located during each
 * time-of-day zone. One asset per NPC (or shared across NPCs with
 * identical routines).
 *
 * HOW SCHEDULES WORK
 * ──────────────────
 * 1. At Initialize(), VNPCManager binds HandleTimezoneChanged() to
 *    VTimeSubsystem::OnTimezoneChanged.
 * 2. When the zone changes, VNPCManager calls
 *    AVNPCCharacter::UpdateScheduledLocation() on every registered NPC.
 * 3. AVNPCCharacter looks up the slot for the new zone, finds the
 *    destination actor by LocationTag, and calls AI MoveToActor()
 *    (Blueprint-implemented — C++ does not own the NavMesh move).
 *
 * NIGHT BEHAVIOUR
 * ───────────────
 * Generic and ambient NPCs are hidden (SetActorHiddenInGame) during Night.
 * KeyNPCs and named NPCs are never hidden — they retreat to an indoor slot.
 * Shopkeepers close their shops (VShopkeeperComponent::bShopOpen = false)
 * when transitioning to Night or Dusk.
 *
 * If a zone has no matching slot, the NPC does not move from its current
 * position. This is safe — the NPC simply waits at its last location.
 *
 * GDD reference: § 7 — NPC Schedules, city life
 * Asset naming: DA_NPCSched_<NPCName> (e.g. DA_NPCSched_Pelrath)
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVNPCSchedule : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * The four time zone slots that define this NPC's daily routine.
     * Add one FVScheduleSlot per EVTimeZone you want to customize.
     * Zones with no entry leave the NPC at its last location.
     *
     * Most NPCs have 2–3 slots (Day + Night + maybe Dusk).
     * Do not duplicate the same EVTimeZone — first match wins in
     * AVNPCCharacter::GetSlotForZone().
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schedule")
    TArray<FVScheduleSlot> TimeSlots;


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS (called by AVNPCCharacter)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a pointer to the slot for the given time zone,
     * or nullptr if no slot is defined for that zone.
     *
     * @param Zone  The time zone to look up.
     */
    const FVScheduleSlot* GetSlotForZone(EVTimeZone Zone) const
    {
        for (const FVScheduleSlot& Slot : TimeSlots)
        {
            if (Slot.TimeZone == Zone)
            {
                return &Slot;
            }
        }
        return nullptr;
    }

    /**
     * Returns true if this NPC is inside a building during the given zone.
     * Used by AVNPCCharacter to decide visibility during Night.
     *
     * @param Zone  The time zone to query.
     */
    bool IsIndoorsDuringZone(EVTimeZone Zone) const
    {
        const FVScheduleSlot* Slot = GetSlotForZone(Zone);
        return Slot ? Slot->bIndoors : false;
    }
};
