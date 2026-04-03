#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VOverworldPathData.h"
#include "VOverworldPathWidget.generated.h"

// Forward declarations — full includes in .cpp.
class UVOverworldEncounterZone;
class UVWaystoneSubsystem;


// =============================================================================
// DELEGATE
// =============================================================================

/**
 * Broadcast when the player confirms the Walk choice.
 * VOverworldEncounterZone::BeginPathWalk() is called on this delegate's PathData.
 * A separate coordinator (VGameFlowManager or the world map Blueprint) listens here
 * so the widget does not need a direct reference to the encounter zone subsystem.
 *
 * @param PathData  The path the player chose to walk.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnWalkChoiceConfirmed, UVOverworldPathData*, PathData);

/**
 * Broadcast when the player confirms Fast Travel from this widget.
 * VWaystoneSubsystem::FastTravel() should be called by the listener.
 * The widget has already verified that charges are available before broadcasting.
 *
 * @param DestinationZoneID  The zone the player wants to fast-travel to.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnFastTravelChoiceConfirmed, FName, DestinationZoneID);


// =============================================================================
// WIDGET
// =============================================================================

/**
 * UVOverworldPathWidget
 *
 * The "walk or fast travel?" prompt shown when the player moves between zones.
 *
 * WHEN IT APPEARS
 * ────────────────
 * This widget opens whenever a zone transition is possible and the player
 * has not used fast travel automatically. It can also be opened from an inn
 * (free travel — no Waystone charge consumed).
 *
 * WALK OPTION
 * ────────────
 * Shows the destination name, kingdom, estimated encounter count, optional
 * event hints ("Something may be found here"), and walk time estimate.
 * The walk option is always available regardless of Waystone charges.
 *
 * FAST TRAVEL OPTION
 * ───────────────────
 * Shows the Waystone charge cost (always WaystoneCostPerTravel = 1).
 * The option is disabled (greyed out) if charges == 0 or if fast travel is
 * locked by a quest (VWaystoneSubsystem::IsFastTravelLocked()).
 * Blueprint reads bFastTravelAvailable to control this state.
 *
 * INN FREE TRAVEL
 * ────────────────
 * Call OpenFromInn() to show the same widget with free travel active.
 * The Waystone charge panel is hidden and the fast travel button shows
 * "Free (Inn Rest)" instead of the charge cost.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create a WBP_OverworldPathWidget Blueprint subclass. Override the four
 * Blueprint events (OnPathDataReady, OnWalkHintAvailable, etc.) to bind
 * the C++ data to the visual widget tree (text blocks, icons, buttons).
 *
 * GDD reference: §3.5 — Walking vs Fast Travel
 * Phase 47 — Overworld Encounter Zone
 */
UCLASS(Abstract)
class VALDRUUN_API UVOverworldPathWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the widget for a normal zone transition (Waystone charges apply).
     * Caches the path data and refreshes all display fields.
     * Does NOT add the widget to the viewport — caller is responsible for that.
     *
     * @param InPathData  The path connecting the player's current zone to the
     *                    destination. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Widget")
    void Open(UVOverworldPathData* InPathData);

    /**
     * Open the widget for free travel from an inn.
     * Identical to Open() except:
     *   - No Waystone charge is deducted when the player chooses Fast Travel.
     *   - The charge cost panel is hidden (Blueprint reads bInnFreeTravel).
     *   - Fast Travel is always available regardless of current charge count.
     *
     * @param InPathData  The path to offer for this inn fast travel.
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Widget")
    void OpenFromInn(UVOverworldPathData* InPathData);


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER CHOICES — called by Blueprint buttons
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player presses the Walk button.
     * Broadcasts OnWalkChoiceConfirmed so the walk sequencer can start.
     * No-op if no path data is cached (widget was not opened correctly).
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Widget")
    void OnChooseWalk();

    /**
     * Called by Blueprint when the player presses the Fast Travel button.
     * Guards against calling when bFastTravelAvailable is false.
     * Broadcasts OnFastTravelChoiceConfirmed with the destination ZoneID.
     * If not inn-free, deducts the charge via VWaystoneSubsystem::FastTravel().
     * Closes the widget after broadcasting.
     */
    UFUNCTION(BlueprintCallable, Category = "Overworld|Widget")
    void OnChooseFastTravel();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — read by Blueprint to populate the visual widget tree
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the cached path data for the current choice.
     * Blueprint calls this inside OnPathDataReady to populate destination name,
     * kingdom, walk time, and encounter hint labels.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    UVOverworldPathData* GetCachedPathData() const { return CachedPathData; }

    /**
     * Returns true if the Fast Travel option is currently selectable.
     * False when charges == 0, quest lock is active, or it is inn-free but
     * charges == 0 (inn-free overrides charge cost but not a hard lock).
     * Blueprint uses this to show the greyed-out state of the fast travel button.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    bool IsFastTravelAvailable() const { return bFastTravelAvailable; }

    /**
     * Returns true if this widget was opened from an inn (free travel).
     * Blueprint uses this to hide the Waystone charge cost panel and show
     * the "Free (Inn Rest)" label instead.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    bool IsInnFreeTravel() const { return bInnFreeTravel; }

    /**
     * Returns the estimated encounter count for the walk option display.
     * Clamped to the GDD range so the hint reads "3–5 encounters expected".
     * Returns 0 if no path is cached.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    int32 GetEncounterCountHint() const;

    /**
     * Returns true if the path's OptionalEventTable has at least one entry whose
     * TriggerChance > 0. Blueprint uses this to show the "Something may be found
     * here" hint on the walk option panel.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    bool HasOptionalEventHint() const;

    /**
     * Returns the current Waystone charge count from VWaystoneSubsystem.
     * Blueprint binds this to the charge display (filled/empty icons).
     * Returns 0 if the subsystem is unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    int32 GetCurrentCharges() const;

    /**
     * Returns the maximum Waystone charge count from VWaystoneSubsystem.
     * Blueprint uses this to know how many charge icons to draw.
     * Returns 0 if the subsystem is unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "Overworld|Widget")
    int32 GetMaxCharges() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — outbound from widget to game systems
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player confirms the Walk choice.
     * Listener calls VOverworldEncounterZone::BeginPathWalk(PathData).
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Widget")
    FVOnWalkChoiceConfirmed OnWalkChoiceConfirmed;

    /**
     * Fires when the player confirms Fast Travel.
     * Listener calls VZoneManager::TransitionToZone(DestinationZoneID).
     * The Waystone charge has already been deducted (or skipped for inn-free).
     */
    UPROPERTY(BlueprintAssignable, Category = "Overworld|Widget")
    FVOnFastTravelChoiceConfirmed OnFastTravelChoiceConfirmed;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS — called from C++ to drive the visual widget
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after Open() or OpenFromInn() finishes caching data.
     * Blueprint overrides this to populate all display fields:
     *   - Destination name (ZoneData->ZoneName)
     *   - Kingdom name (ZoneData->KingdomDisplayData->KingdomName)
     *   - Walk time estimate (GetCachedPathData()->WalkTimeMinutes)
     *   - Encounter count hint (GetEncounterCountHint())
     *   - Optional event hint (HasOptionalEventHint())
     *   - Inn free travel mode (IsInnFreeTravel())
     *   - Fast travel availability (IsFastTravelAvailable())
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Overworld|Widget")
    void OnPathDataReady();

    /**
     * Called by Open() to push the current Waystone charge state to Blueprint.
     * Blueprint refreshes the charge icon row (filled vs empty icons).
     *
     * @param CurrentCharges  Charges available right now.
     * @param MaxCharges      Maximum charges the player can hold.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Overworld|Widget")
    void OnChargeDisplayReady(int32 CurrentCharges, int32 MaxCharges);


protected:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VWaystoneSubsystem on construct so charge queries are O(1).
     */
    virtual void NativeConstruct() override;

    /**
     * Clears cached references on destruct.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Path data for the current choice prompt.
     * Set by Open() and OpenFromInn(). Cleared on close.
     */
    UPROPERTY()
    TObjectPtr<UVOverworldPathData> CachedPathData = nullptr;

    /**
     * True if this widget was opened from an inn (no charge cost on fast travel).
     */
    bool bInnFreeTravel = false;

    /**
     * True if fast travel is currently an available option for the player.
     * Computed in RefreshFastTravelAvailability() and cached here.
     */
    bool bFastTravelAvailable = false;

    /**
     * Cached reference to VWaystoneSubsystem for charge queries.
     * Set in NativeConstruct().
     */
    UPROPERTY()
    TObjectPtr<UVWaystoneSubsystem> CachedWaystoneSub = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Shared initialization called by both Open() and OpenFromInn().
     * Caches the path data, evaluates fast travel availability, and fires
     * the Blueprint events (OnPathDataReady, OnChargeDisplayReady).
     *
     * @param InPathData     The path to display.
     * @param bFromInn       True if this is an inn free-travel opening.
     */
    void InitializeWithPath(UVOverworldPathData* InPathData, bool bFromInn);

    /**
     * Evaluate and cache bFastTravelAvailable based on:
     *   - If bFromInn: always true (inn bypasses charge cost; no quest lock check).
     *   - Otherwise: charges > 0 AND VWaystoneSubsystem::IsFastTravelLocked() == false.
     *
     * @param bFromInn  True if this is an inn free-travel session.
     */
    void RefreshFastTravelAvailability(bool bFromInn);
};
