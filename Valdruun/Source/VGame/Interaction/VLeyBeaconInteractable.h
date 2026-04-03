#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "VLeyBeaconInteractable.generated.h"

// Forward declarations — full headers in .cpp.
class AVValdruunPlayerController;


/**
 * AVLeyBeaconInteractable
 *
 * A Ley Beacon (Waystone checkpoint) placed in the world — typically at dungeon
 * entrances, zone transitions, and major landmarks.
 *
 * Activating a Ley Beacon does four things:
 *   1. Registers the beacon in VWaystoneSubsystem so the player can fast-travel here.
 *   2. Sets a discovery flag in VQuestManager for quest tracking and save persistence.
 *   3. Fires OnBeaconActivated so Blueprint plays the activation VFX and sfx.
 *   4. Reveals the surrounding map region (via Blueprint — no C++ map system yet).
 *
 * Once activated, the beacon stays active forever (persisted via QuestManager flag).
 * Interacting with an already-active beacon shows "Fast Travel" and calls
 * VWaystoneSubsystem to open the fast-travel UI — not yet implemented; prompt
 * is shown and a log message fires as a placeholder for Phase 38 (World Map).
 *
 * SETUP
 * ──────
 *   Place an AVLeyBeaconInteractable actor in the level.
 *   Set BeaconID to the same FName used in VWaystoneSubsystem and on VDungeonZone
 *   checkpoint beacon tags (e.g. "Beacon_Firstaria_CaveEntrance").
 *   Implement OnBeaconActivated in Blueprint to play the lighting-up animation.
 *   Optionally set BeaconDisplayName for a richer prompt ("Activate [Name]").
 */
UCLASS()
class VALDRUUN_API AVLeyBeaconInteractable : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVLeyBeaconInteractable();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this beacon.
     * Must match the BeaconID used in VWaystoneSubsystem::UnlockBeacon()
     * and the CheckpointBeaconTags array on VDungeonZone actors.
     *
     * Naming convention: "Beacon_[Zone]_[Description]"
     * e.g. "Beacon_Firstaria_TownSquare", "Beacon_Durmghal_VaultEntrance"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
    FName BeaconID = NAME_None;

    /**
     * Optional display name shown in the interaction prompt.
     * If set: "Activate [BeaconDisplayName]" or "[BeaconDisplayName] (Active)"
     * If empty: "Activate Beacon" or "Beacon (Active)"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon")
    FText BeaconDisplayName;

    /**
     * Quest flag key used to persist the activation state across saves.
     * Normally the same as BeaconID — set this separately only if you need a
     * custom flag key for quest tracking purposes.
     * If left as NAME_None, BeaconID is used as the flag key automatically.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beacon",
              meta = (DisplayName = "Discovery Flag Override (leave None to use BeaconID)"))
    FName DiscoveryFlagOverride = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * First activation: registers beacon in VWaystoneSubsystem, sets discovery flag,
     * fires OnBeaconActivated.
     * Subsequent interactions: logs a placeholder for Phase 38 fast-travel UI.
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns "Activate [Name]" for an inactive beacon,
     * or "[Name] (Active)" for an already-active beacon.
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Always true — the player should always be able to interact with a beacon,
     * whether to activate it or (eventually) open fast-travel.
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this beacon has already been activated (reads the discovery
     * flag from VQuestManager).
     */
    UFUNCTION(BlueprintPure, Category = "Beacon")
    bool IsActivated() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired the first time this beacon is activated.
     * Blueprint plays the "beacon powers up" light animation and particle effects.
     *
     * @param InBeaconID  The BeaconID that was registered — useful if one Blueprint
     *                    class handles all beacon types and needs to branch by ID.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Beacon")
    void OnBeaconActivated(FName InBeaconID);


private:

    /**
     * Returns the flag key used to persist this beacon's activation state.
     * Returns DiscoveryFlagOverride if set, otherwise falls back to BeaconID.
     */
    FName GetDiscoveryFlagKey() const;
};
