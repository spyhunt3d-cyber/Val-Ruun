#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"   // IVInteractable — player interact callback
#include "VDungeonCheckpointActor.generated.h"

// Forward declarations — full includes in VDungeonCheckpointActor.cpp.
class AVValdruunPlayerController;
class UVDungeonManager;
class UVWaystoneSubsystem;
class UVSaveManager;


/**
 * AVDungeonCheckpointActor
 *
 * A Vethran-style pillar placed inside dungeons that serves as a checkpoint beacon.
 * The player interacts with it to activate the checkpoint, rest (full HP/MP restore
 * at no cost), or manually save their game.
 *
 * DESIGN (GDD § 9.1, § 3.5)
 * ───────────────────────────
 * Every dungeon contains exactly one internal Ley Beacon checkpoint per GDD § 9.1.
 * Some dungeons may have more checkpoints — one at the entrance and one at the
 * mid-point before the boss zone. Each beacon is independently tracked.
 *
 * REST VS INN
 * ────────────
 * Checkpoints differ from inns in three important ways:
 *   1. NO GOLD COST — dungeon checkpoints restore HP/MP for free.
 *   2. NO TIME ADVANCE — dungeons are timeless; time is paused while inside
 *      (VTimeSubsystem::PauseTime is held by VZoneManager). VTimeSubsystem::SetTimeOfDay
 *      is deliberately NOT called here.
 *   3. NO WAYSTONE CHARGE RESTORE — that is an inn-exclusive benefit per GDD § 3.5.
 *      Dungeon checkpoints only unlock the beacon as a fast travel point.
 *
 * INTERACTION FLOW
 * ─────────────────
 *   1. Player presses Interact near the beacon.
 *   2. Interact_Implementation() fires.
 *      - If this is the first activation: unlocks the beacon in VWaystoneSubsystem,
 *        notifies VDungeonManager, fires OnFirstActivation Blueprint event.
 *      - Always: fires OnBeaconInteracted(bIsFirstActivation) for Blueprint to
 *        show the checkpoint menu (Rest / Save / Cancel).
 *   3. Player picks Rest → Blueprint calls ConfirmRest(Interactor).
 *      ConfirmRest fires OnRestConfirmed so Blueprint can top up HP/MP,
 *      then fires OnRestComplete for the post-rest UI.
 *   4. Player picks Save → Blueprint calls RequestManualSave(SlotIndex).
 *   5. Player picks Cancel → Blueprint dismisses the menu; no C++ call required.
 *
 * WHY HP/MP IS HANDLED IN BLUEPRINT
 * ────────────────────────────────────
 * Full HP/MP restoration requires iterating the active party and calling
 * each character's stat restoration method. That logic lives in the battle
 * manager and party system which are Blueprint-driven at this stage.
 * C++ fires OnRestConfirmed as the cue; Blueprint performs the actual restore.
 *
 * VISUAL (Blueprint)
 * ───────────────────
 * Create BP_VDungeonCheckpointActor (child of this class). Implement:
 *   OnFirstActivation() — play pillar glow-up animation + activate particle light
 *   OnBeaconInteracted(bIsFirstActivation) — show checkpoint menu UMG widget
 *   OnRestConfirmed() — animate rest sequence, restore party HP/MP, then call OnRestComplete
 *   OnRestComplete() — dismiss rest overlay, optionally open manual save dialog
 *
 * The pillar should be a glowing Vethran-style crystal column — dormant (dim,
 * cracked glow) before activation, bright with an upward particle beam after.
 * Reference: VKingdomDisplayData::PrimaryColor for the tint (Rimvael = ice-blue,
 * Embral = amber, etc.), or use a neutral Resonance white for Selmyra dungeons.
 *
 * GDD reference: § 9.1 — Dungeon Structure (checkpoint), § 3.5 — Waystone Network
 * Phase 37 — Dungeon Manager
 */
UCLASS()
class VALDRUUN_API AVDungeonCheckpointActor : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVDungeonCheckpointActor();


    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY — set these in the editor for every placed checkpoint actor
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The dungeon this checkpoint belongs to.
     * Must match UVDungeonData::DungeonID and AVDungeonZone::DungeonID for this level.
     * VDungeonManager uses this to store checkpoint activation state under the correct
     * dungeon's run record.
     *
     * Example: "VethkarrUnderice", "RingSeven", "UndercryptFraterna"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint")
    FName DungeonID;

    /**
     * Unique identifier for this specific beacon within the dungeon.
     * Used as the key in both VDungeonManager (checkpoint tracking) and
     * VWaystoneSubsystem (fast travel unlock).
     *
     * Must be unique across all checkpoints in the dungeon AND globally unique
     * within VWaystoneSubsystem (since beacon IDs are in a single flat TSet).
     * Convention: "Beacon_<DungeonID>_<Location>" — e.g. "Beacon_RingSeven_Entrance",
     * "Beacon_VethkarrUnderice_MidChamber".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint")
    FName BeaconID;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * On BeginPlay, checks whether this beacon was already activated in a
     * previous session (via VWaystoneSubsystem::IsBeaconUnlocked). Sets
     * bActivatedThisSession so the correct interaction prompt is shown and
     * the Blueprint can display the beacon in its activated visual state.
     */
    virtual void BeginPlay() override;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses Interact near this beacon.
     *
     * If this is the first activation:
     *   1. Calls VDungeonManager::NotifyCheckpointActivated(DungeonID, BeaconID)
     *      which handles VWaystoneSubsystem::UnlockBeacon, quest flag, and MarkDirty.
     *   2. Sets bActivatedThisSession = true.
     *   3. Fires OnFirstActivation() so Blueprint plays the pillar glow animation.
     *
     * Always: fires OnBeaconInteracted(bIsFirstActivation) so Blueprint shows
     * the checkpoint menu (Rest / Save / Cancel).
     *
     * @param Interactor  The player controller. Used to reach party health data.
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns the interaction prompt text.
     * "Activate Beacon" if not yet activated this session.
     * "Rest at Beacon"  if already activated (player knows they can rest here).
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Returns true if the player can interact with this beacon.
     * The beacon is always interactable — even before activation (the player
     * needs to be able to activate it) and after activation (to rest/save).
     * Only false if DungeonID or BeaconID are not set in the editor
     * (misconfigured actor — log a warning and return false to prevent
     * silent data corruption).
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // REST & SAVE API — called by Blueprint from the checkpoint menu
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player confirms the Rest option.
     * This function:
     *   1. Fires OnRestConfirmed() so Blueprint can iterate the active party
     *      and restore each character's HP/MP to maximum.
     *   2. Calls VSaveManager::MarkDirty() so the HP/MP state is saved at
     *      the next auto-save opportunity.
     * It does NOT advance time (dungeons are timeless — no day/night while inside).
     * It does NOT restore Waystone charges (inn-exclusive benefit per GDD § 3.5).
     *
     * @param Interactor  The player controller that initiated the rest.
     */
    UFUNCTION(BlueprintCallable, Category = "Checkpoint")
    void ConfirmRest(AVValdruunPlayerController* Interactor);

    /**
     * Called by Blueprint when the player confirms a manual save from the menu.
     * Delegates directly to VSaveManager::SaveToSlot(SlotIndex).
     * SlotIndex must be 0, 1, or 2 (manual slots only — auto-save is slot 3
     * and cannot be written directly; the 15-minute timer handles it).
     *
     * @param SlotIndex  0, 1, or 2 — the manual save slot to write.
     */
    UFUNCTION(BlueprintCallable, Category = "Checkpoint")
    void RequestManualSave(int32 SlotIndex);

    /**
     * Returns true if this beacon has been activated (either this session or
     * in a previous session that was loaded from save).
     * Blueprint reads this in BeginPlay to set the correct visual state on
     * the pillar (dim = not activated, bright glow = activated).
     */
    UFUNCTION(BlueprintPure, Category = "Checkpoint")
    bool IsActivated() const { return bActivatedThisSession; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires on the very first interaction with this beacon.
     * Blueprint plays the pillar glow-up animation (dormant → active) and
     * activates the upward particle light beam.
     * Only fires once per beacon per session; subsequent interactions fire
     * OnBeaconInteracted directly without this event.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Checkpoint")
    void OnFirstActivation();

    /**
     * Fires every time the player interacts with this beacon — on first
     * activation AND on all subsequent visits.
     * Blueprint shows the checkpoint menu: Rest / Save Game / Cancel.
     *
     * @param bIsFirstActivation  True if this is the very first interaction.
     *                            Blueprint can play a slightly different menu
     *                            intro for first activation ("Checkpoint Secured!")
     *                            vs returning visits ("Rest here?").
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Checkpoint")
    void OnBeaconInteracted(bool bIsFirstActivation);

    /**
     * Fires when ConfirmRest() is called by Blueprint.
     * Blueprint must:
     *   1. Play the rest animation (fade to black, brief rest scene, fade back).
     *   2. Iterate the active party and call HP/MP restore on each character.
     *   3. After the animation completes, call OnRestComplete (can be done in Blueprint).
     *
     * All HP/MP restoration logic lives in Blueprint because the party composition
     * and character stat API are driven from the battle manager at this stage.
     * C++ calls MarkDirty() immediately before firing this event.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Checkpoint")
    void OnRestConfirmed();

    /**
     * Fires after the rest animation completes (called from Blueprint).
     * Blueprint can use this to show a "Rested — HP and MP restored" toast
     * and optionally offer to open the save menu.
     * This event is fired by Blueprint, not by C++ — Blueprint controls the
     * animation timing and calls this when it wants to signal "rest is done."
     */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Checkpoint")
    void OnRestComplete();
    virtual void OnRestComplete_Implementation();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this beacon has been activated — either in this session or
     * restored from a save. Set by BeginPlay (via VWaystoneSubsystem::IsBeaconUnlocked)
     * and by Interact_Implementation (first activation path).
     *
     * This is a session-local mirror of VWaystoneSubsystem's persistent state.
     * The Waystone subsystem is authoritative; this flag is for local query speed.
     */
    bool bActivatedThisSession = false;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached VDungeonManager — used by Interact_Implementation for the first
     * activation call. Cached in BeginPlay to avoid repeated GetSubsystem<> calls.
     */
    TWeakObjectPtr<UVDungeonManager> CachedDungeonManager;

    /**
     * Cached VSaveManager — used by RequestManualSave and ConfirmRest (MarkDirty).
     */
    TWeakObjectPtr<UVSaveManager> CachedSaveManager;

    /**
     * Cached VWaystoneSubsystem — used in BeginPlay to check if this beacon
     * was already unlocked in a previous session.
     */
    TWeakObjectPtr<UVWaystoneSubsystem> CachedWaystoneSubsystem;
};
