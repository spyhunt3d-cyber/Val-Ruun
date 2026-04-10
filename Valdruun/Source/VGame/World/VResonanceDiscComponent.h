#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VResonanceDiscComponent.generated.h"


// Forward declarations — full headers in the .cpp
class AVNullAnchorActor;
class UVNullAnchorManager;
class UVLeyLineSubsystem;
class UVInventoryComponent;


// =============================================================================
// RESONANCE DISC COMPONENT
// =============================================================================

/**
 * UVResonanceDiscComponent
 *
 * Attaches to AVProtagonist. Tracks how many Resonance Discs the player carries,
 * pulses audio and visual feedback when near Null Anchors, and fires Blueprint
 * events that drive exploration cues and Nullhunter skill gating.
 *
 * EXPLORATION EFFECTS
 * ────────────────────
 * Near Null Anchor (within ResonanceDiscAnchorPulseRadius = 1500 cm):
 *   - OnDiscPulse(Intensity) fires at a variable interval. Intensity 0–1 scales
 *     with proximity. Blueprint drives disc sprite opacity and audio volume.
 *   - Inside ResonanceDiscMinimapRevealRadius (600 cm): OnAnchorMinimapReveal(AnchorID)
 *     fires so Blueprint can add/refresh the anchor's map pin.
 *   - Proximity check runs every ResonanceDiscProximityCheckInterval (0.25s).
 *
 * Near corrupted ley line (current zone Nullrift > ResonanceDiscLeyLineGlowThreshold):
 *   - OnLeyLineGlowChanged(true, NullriftIntensity) fires on zone entry.
 *   - Blueprint drives a subtle ley-line-path glow on the disc sprite.
 *   - OnLeyLineGlowChanged(false, 0.0) fires when returning to a clean zone.
 *   - Zone-based, not spatial — checked on OnZoneChanged().
 *
 * Near Veil Gate (set by Blueprint zone trigger via SetNearVeilGate(true)):
 *   - OnVeilGatePulse() fires at the fastest pulse interval (ResonanceDiscPulseIntervalClose).
 *   - Blueprint drives an intense pulse + screen-edge vignette effect.
 *   - More urgent than anchor proximity — Veil Gates are existential threats.
 *
 * COMBAT SKILL GATING
 * ────────────────────
 * GetDiscCount() and HasDisc() are queried by Nullhunter skill Blueprints:
 *   - VethranBolt:    requires HasDisc() (1 disc, not consumed)
 *   - ResonanceLock:  requires HasDisc() (1 disc, not consumed)
 *   - VethranCascade: requires GetDiscCount() >= VethranCascadeMinDiscCount (2)
 *
 * SETUP
 * ──────
 * Add UVResonanceDiscComponent to AVProtagonist in Blueprint.
 * Call RefreshDiscCount(InventoryComponent) from BeginPlay and after any
 * save load to synchronise the cached disc count.
 * Bind OnItemStackChanged on the inventory to RefreshDiscCount so the count
 * auto-updates when items are added or removed.
 *
 * Blueprint zone triggers call OnZoneChanged(ZoneID) on every zone transition
 * and SetNearVeilGate(true/false) on Veil Gate zone entry/exit.
 *
 * GDD reference: Phase 53 — Resonance Magic System
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVResonanceDiscComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVResonanceDiscComponent();

    /** Starts the proximity check timer if the player has a disc. */
    virtual void BeginPlay() override;

    /** Clears all timers to prevent callbacks after actor destruction. */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


    // ─────────────────────────────────────────────────────────────────────
    // DISC INVENTORY TRACKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns how many Resonance Discs the protagonist currently carries.
     * Cached from the last RefreshDiscCount() call — reads from memory, not
     * the inventory map, so it's safe to call every frame.
     *
     * Nullhunter skill Blueprints query this to gate disc-dependent abilities.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Disc")
    int32 GetDiscCount() const { return CachedDiscCount; }

    /**
     * Returns true if the protagonist has at least one Resonance Disc.
     * Shorthand for GetDiscCount() >= 1. Used by VethranBolt and ResonanceLock
     * skill Blueprints to enable the disc-amplified variants.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Disc")
    bool HasDisc() const { return CachedDiscCount > 0; }

    /**
     * Re-reads the Resonance Disc count from the given inventory and updates
     * the cached value. Call this from:
     *   - BeginPlay (initial sync with loaded save state)
     *   - OnItemStackChanged delegate for "ResonanceDisc" ItemID
     *
     * If the count changes, fires OnDiscCountChanged(NewCount) BIE so Blueprint
     * can update the HUD disc indicator.
     *
     * @param OwnerInventory  The protagonist's VInventoryComponent. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Resonance Disc")
    void RefreshDiscCount(UVInventoryComponent* OwnerInventory);


    // ─────────────────────────────────────────────────────────────────────
    // ZONE STATE — SET BY BLUEPRINT ZONE TRIGGERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Notify the disc that the player has entered or left a Veil Gate zone.
     * Blueprint level triggers call this on zone boundary events.
     *
     * When bNear becomes true:
     *   - OnVeilGatePulse() fires immediately.
     *   - PulseBeepTimer is set to ResonanceDiscPulseIntervalClose for maximum urgency.
     * When bNear becomes false:
     *   - Veil Gate pulse stops; normal anchor-based pulse resumes if in range.
     *
     * No-op if DiscCount == 0 (component is silent without a disc).
     *
     * @param bNear  True on Veil Gate zone entry, false on exit.
     */
    UFUNCTION(BlueprintCallable, Category = "Resonance Disc|Zones")
    void SetNearVeilGate(bool bNear);

    /**
     * Called by Blueprint zone trigger systems when the player enters a new zone.
     * Looks up the zone's Nullrift level via VLeyLineSubsystem and fires
     * OnLeyLineGlowChanged() accordingly.
     *
     * The disc glows when zone Nullrift > ResonanceDiscLeyLineGlowThreshold (0.25,
     * matching Stage 1 onset). The glow intensity tracks the raw Nullrift level
     * so it naturally intensifies as corruption worsens.
     *
     * @param NewZoneID  The zone the player just entered. Must match a VLeyLine zone ID.
     */
    UFUNCTION(BlueprintCallable, Category = "Resonance Disc|Zones")
    void OnZoneChanged(FName NewZoneID);


    // ─────────────────────────────────────────────────────────────────────
    // PROXIMITY STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the pulse intensity of the nearest Null Anchor (0.0–1.0).
     * 0.0 = no anchor within ResonanceDiscAnchorPulseRadius.
     * 1.0 = standing directly at the anchor.
     *
     * Blueprint reads this to drive disc sprite opacity and audio volume
     * outside of the pulse-beat timing (e.g. for a continuous ambient glow).
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Disc|Pulse")
    float GetPulseIntensity() const { return CurrentPulseIntensity; }

    /**
     * Returns the AnchorID of the nearest Null Anchor within pulse range,
     * or NAME_None if no anchor is in range or the player has no disc.
     * Blueprint uses this to highlight the correct minimap pin.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Disc|Pulse")
    FName GetNearestAnchorID() const { return NearestAnchorID; }

    /**
     * Returns true if the player is currently within the minimap-reveal radius
     * (ResonanceDiscMinimapRevealRadius) of a Null Anchor with a disc equipped.
     * Blueprint uses this to decide whether to keep the anchor pin highlighted.
     */
    UFUNCTION(BlueprintPure, Category = "Resonance Disc|Pulse")
    bool IsRevealingAnchor() const { return !NearestAnchorID.IsNone() && bCurrentlyRevealing; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS — visual and audio hooks
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called on each disc pulse beat while within Null Anchor range.
     * Blueprint drives:
     *   - Disc sprite / material "pulse" animation (scale bounce or opacity flash)
     *   - Resonance audio cue — metallic ring, volume scaled by Intensity
     *   - HUD disc icon brightness
     * The beat interval shortens as the player approaches (see ComputePulseInterval).
     *
     * @param Intensity  0.0–1.0. Higher = closer to the anchor = stronger pulse.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Resonance Disc|Events")
    void OnDiscPulse(float Intensity);

    /**
     * Called each proximity check cycle when the disc is within
     * ResonanceDiscMinimapRevealRadius of a Null Anchor.
     * Blueprint adds or refreshes the anchor's map pin (use VNullAnchorManager
     * to check if already revealed before adding a duplicate pin).
     *
     * @param AnchorID  The anchor now within reveal range.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Resonance Disc|Events")
    void OnAnchorMinimapReveal(FName AnchorID);

    /**
     * Called when the disc enters or leaves a zone with active Nullrift corruption
     * (Nullrift level above ResonanceDiscLeyLineGlowThreshold = 0.25).
     * Blueprint drives a subtle ley-line glow on the disc sprite, showing the
     * path of the corrupted ley line running through the zone.
     *
     * @param bActive          True when glow activates; false when deactivating.
     * @param NullriftIntensity  Current zone Nullrift level (0.0–1.0). 0.0 when bActive=false.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Resonance Disc|Events")
    void OnLeyLineGlowChanged(bool bActive, float NullriftIntensity);

    /**
     * Called at the close-pulse interval when the player is inside a Veil Gate zone.
     * Blueprint drives an intense disc pulse + a screen-edge vignette or border
     * effect to communicate the proximity of a Null-aligned interdimensional rift.
     * Fires repeatedly while SetNearVeilGate(true) is active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Resonance Disc|Events")
    void OnVeilGatePulse();

    /**
     * Called when the cached Resonance Disc count changes (item gained or lost).
     * Blueprint updates the HUD disc count display and enables/disables
     * Nullhunter skill icons that require disc ammunition.
     *
     * @param NewCount  The new number of Resonance Discs in inventory.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Resonance Disc|Events")
    void OnDiscCountChanged(int32 NewCount);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached disc count — mirrors inventory, updated by RefreshDiscCount(). */
    UPROPERTY()
    int32 CachedDiscCount = 0;

    /** AnchorID of the nearest Null Anchor within pulse range. NAME_None if none. */
    UPROPERTY()
    FName NearestAnchorID = NAME_None;

    /** Current pulse intensity (0.0–1.0). 0.0 = no anchor within pulse radius. */
    UPROPERTY()
    float CurrentPulseIntensity = 0.0f;

    /** True while the player is inside a Veil Gate dungeon zone. */
    UPROPERTY()
    bool bNearVeilGate = false;

    /** True while the disc is within the minimap reveal radius of an anchor. */
    UPROPERTY()
    bool bCurrentlyRevealing = false;

    /** Current zone's Nullrift level (0.0–1.0). Updated on OnZoneChanged(). */
    UPROPERTY()
    float CurrentZoneNullriftLevel = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // TIMER HANDLES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Repeating timer that calls CheckProximity() every
     * ResonanceDiscProximityCheckInterval seconds (0.25s).
     * Cleared in EndPlay and when disc count drops to zero.
     */
    FTimerHandle ProximityCheckTimer;

    /**
     * Variable-interval timer that calls FirePulseBeat() at the current
     * pulse interval. Interval shortens as the player approaches an anchor.
     * Cleared when no anchor is in range or disc count is zero.
     */
    FTimerHandle PulseBeepTimer;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Scans all AVNullAnchorActors in the world and returns the nearest one plus
     * its distance. Uses UGameplayStatics::GetAllActorsOfClass — called only
     * every ProximityCheckInterval (0.25s) so the cost is acceptable.
     *
     * @param OutNearestActor  Set to the nearest anchor actor; nullptr if none found.
     * @param OutDistance      Set to distance in cm; MAX_flt if none found.
     */
    void FindNearestAnchor(AVNullAnchorActor*& OutNearestActor, float& OutDistance) const;

    /**
     * Proximity check tick — fires every ResonanceDiscProximityCheckInterval seconds.
     * Calls FindNearestAnchor(), updates CurrentPulseIntensity and NearestAnchorID,
     * adjusts PulseBeepTimer interval, and fires OnAnchorMinimapReveal() when in range.
     * No-ops immediately if CachedDiscCount == 0.
     */
    UFUNCTION()
    void CheckProximity();

    /**
     * Pulse beat handler — fires at the current variable interval.
     * Calls OnDiscPulse(CurrentPulseIntensity) for Blueprint to respond.
     * Also calls OnVeilGatePulse() if bNearVeilGate is true.
     * Stops itself via ClearTimer if intensity drops to zero (anchor out of range).
     */
    UFUNCTION()
    void FirePulseBeat();

    /**
     * Starts or restarts PulseBeepTimer at the given interval.
     * Stops the timer if Interval <= 0.0 or CachedDiscCount == 0.
     * Called by CheckProximity() whenever the pulse interval needs to change.
     *
     * @param Interval  Seconds between beats. Values <= 0 stop the timer.
     */
    void SetPulseInterval(float Interval);

    /**
     * Computes the desired pulse interval from the current pulse intensity.
     * Lerps between ResonanceDiscPulseIntervalFar (2.5s, intensity 0.0) and
     * ResonanceDiscPulseIntervalClose (0.25s, intensity 1.0).
     * Returns 0.0 when intensity is exactly 0 (timer should stop).
     *
     * @param Intensity  0.0–1.0. 0.0 returns 0.0 (stop). 1.0 returns the close interval.
     */
    float ComputePulseInterval(float Intensity) const;

    /**
     * Starts the proximity check repeating timer.
     * Called from BeginPlay and from RefreshDiscCount() when disc count
     * goes from 0 to > 0.
     */
    void StartProximityTimer();

    /**
     * Stops both the proximity check timer and the pulse beat timer.
     * Called when disc count drops to 0 or in EndPlay.
     */
    void StopAllTimers();

    /**
     * Returns UVNullAnchorManager from the owning actor's GameInstance.
     * Fetched fresh per call — not cached (follows existing subsystem pattern).
     */
    UVNullAnchorManager* GetNullAnchorManager() const;

    /**
     * Returns UVLeyLineSubsystem from the owning actor's GameInstance.
     */
    UVLeyLineSubsystem* GetLeyLineSubsystem() const;
};
