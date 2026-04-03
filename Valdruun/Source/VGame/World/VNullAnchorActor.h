#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Interaction/IVInteractable.h"
#include "VNullAnchorData.h"
#include "VNullAnchorActor.generated.h"


// Forward declarations
class UVNullAnchorManager;
class UVInventoryComponent;
class UVSaveManager;
class UStaticMeshComponent;


// =============================================================================
// NULL ANCHOR ACTOR
// =============================================================================

/**
 * AVNullAnchorActor
 *
 * The in-world physical anchor that the player interacts with to progress
 * through EVAnchorState stages. One actor is placed per anchor site (9 total).
 *
 * INTERACTION FLOW
 * ─────────────────
 *   First interact  → state Unknown or Located  → advance to Discovered
 *   Subsequent      → state Discovered or PartiallyWeakened
 *                     → offer "Use Resonance Disc" option if player has one
 *                     → advance to PartiallyWeakened on use
 *   Destruction     → happens during the Cascade assault, NOT via in-world
 *                     interaction. AVNullAnchorActor does not handle Destroyed
 *                     directly — VCascadeManager calls SetAnchorState(Destroyed).
 *
 * VISUAL STATES
 * ──────────────
 *   Unknown / Located       → dormant pulse (dim), no glow
 *   Discovered              → active pulse (medium amber), first-discover VFX
 *   PartiallyWeakened       → cracked glow (half-intensity), corruption cracks Niagara
 *   Destroyed               → rubble state, cleansed beam Niagara, ambient glow gone
 *
 * Blueprint drives all VFX — C++ only fires BlueprintImplementableEvents.
 *
 * BLUEPRINT SETUP
 * ─────────────────
 * Create BP_VNullAnchorActor (child of AVNullAnchorActor).
 * - Assign AnchorID in the actor's Details panel to match a DA_Anchor_* AnchorID.
 * - Implement OnAnchorStateVisualChanged(NewState) to drive Niagara/material states.
 * - Implement OnFirstDiscovery() for the first-encounter cinematic hint VFX.
 * - Implement OnResonanceDiscUsed() for the disc-use animation.
 * Bind VNullAnchorManager::OnAnchorStateChanged to HandleExternalStateChange in
 * BeginPlay so that Cascade-driven destruction updates the actor's visuals even
 * when the player is present in the zone.
 *
 * GDD reference: § 7 — The Nine Null Anchors
 * Phase 39 — Null Anchor Tracker
 */
UCLASS()
class VALDRUUN_API AVNullAnchorActor : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVNullAnchorActor();

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY — SET IN EDITOR DETAILS PANEL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Must match the AnchorID on the corresponding DA_Anchor_* DataAsset.
     * Set this in the actor's Details panel when placing in a level.
     * Convention: "Anchor_TheHush", "Anchor_GlacierCore", etc.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchor")
    FName AnchorID;


    // ─────────────────────────────────────────────────────────────────────
    // AActor OVERRIDES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem refs; reads current state from VNullAnchorManager and
     * applies the correct visual state immediately (handles level reload).
     * Binds HandleExternalStateChange to VNullAnchorManager::OnAnchorStateChanged
     * so Cascade-driven destruction updates visuals when the player is in the zone.
     */
    virtual void BeginPlay() override;

    /**
     * Unbinds OnAnchorStateChanged delegate to prevent stale callbacks after
     * the actor is removed from the world.
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses the interact button while in range.
     *
     * Behavior depends on current state:
     *   Unknown / Located     → AdvanceToDiscovered()
     *   Discovered            → ShowAnchorMenu() (Blueprint opens examine/use-disc options)
     *   PartiallyWeakened     → ShowAnchorMenu() (disc already used; examine only)
     *   Destroyed             → no-op (CanInteract returns false before this is reached)
     *
     * @param Interactor   The actor performing the interaction (typically the protagonist).
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns context-sensitive prompt text shown in the interaction widget.
     *   Unknown / Located     → "Investigate Anchor"
     *   Discovered / Weakened → "Examine Anchor"
     *   Destroyed             → "" (CanInteract=false prevents reaching this)
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Returns false when:
     *   - AnchorID is not set (misconfiguration guard)
     *   - Anchor is in Destroyed state (nothing left to interact with)
     *   - VNullAnchorManager is not available
     * Returns true for all other states — including Unknown/Located (first-discover).
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // USE RESONANCE DISC — called from Blueprint anchor menu
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Blueprint calls this when the player confirms "Use Resonance Disc" from
     * the anchor interaction menu.
     *
     * Validates:
     *   - Anchor is in Discovered state (PartiallyWeakened blocks double-use)
     *   - Player's VInventoryComponent has a Resonance Disc item
     *
     * On success:
     *   - Removes 1 Resonance Disc from inventory
     *   - Calls VNullAnchorManager::SetAnchorState(PartiallyWeakened)
     *   - Fires OnResonanceDiscUsed() BlueprintImplementableEvent
     *
     * On failure:
     *   - Fires OnResonanceDiscUseFailed(Reason) BlueprintImplementableEvent
     *     Reason = "no_disc" or "wrong_state"
     *
     * @param PlayerInventory   The protagonist's inventory component. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchor|Interaction")
    void UseResonanceDisc(UVInventoryComponent* PlayerInventory);

    /**
     * Returns true if the player can currently use a Resonance Disc on this anchor:
     *   - Anchor must be in Discovered state (not PartiallyWeakened or beyond)
     *   - Player must have at least one Resonance Disc item
     *
     * Blueprint uses this to enable/disable the "Use Resonance Disc" button in
     * the anchor menu.
     *
     * @param PlayerInventory   The player's inventory. If null, returns false.
     */
    UFUNCTION(BlueprintPure, Category = "Anchor|Interaction")
    bool CanUseResonanceDisc(UVInventoryComponent* PlayerInventory) const;

    /**
     * Returns the current EVAnchorState for this actor's AnchorID.
     * BlueprintPure — safe to call from any Blueprint logic.
     */
    UFUNCTION(BlueprintPure, Category = "Anchor|State")
    EVAnchorState GetCurrentState() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS — visual/audio responses
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired during BeginPlay and whenever the anchor state changes (including
     * Cascade-driven destruction while the player is in the zone).
     * Blueprint drives the correct Niagara effect and material parameters for
     * each state (see "VISUAL STATES" in the class description above).
     *
     * @param NewState   The state to display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchor|Visual")
    void OnAnchorStateVisualChanged(EVAnchorState NewState);

    /**
     * Fired the first time the player discovers this anchor (transition from
     * Unknown/Located → Discovered via in-world interaction).
     * Blueprint plays the discovery cinematic hint — brief camera push, amber
     * glow burst, ambient music swell.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchor|Visual")
    void OnFirstDiscovery();

    /**
     * Fired when the Resonance Disc use succeeds.
     * Blueprint plays the disc-insertion animation: anchor cracks, corruption
     * sparks, partial dissolution effect.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchor|Visual")
    void OnResonanceDiscUsed();

    /**
     * Fired when UseResonanceDisc() fails.
     * Blueprint shows a small error UI or NPC hint dialogue.
     * @param Reason   "no_disc" — player doesn't have the item.
     *                 "wrong_state" — anchor is not in the right state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchor|Visual")
    void OnResonanceDiscUseFailed(const FString& Reason);

    /**
     * Fired after Interact() when the anchor is already Discovered or PartiallyWeakened.
     * Blueprint opens the examine/interaction menu widget (shows lore text, disc option).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchor|Interaction")
    void OnShowAnchorMenu(EVAnchorState CurrentState);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advances state to Discovered and fires OnFirstDiscovery() visual event.
     * Called by Interact_Implementation when state is Unknown or Located.
     */
    void AdvanceToDiscovered();

    /**
     * Opens the anchor examine menu for already-discovered anchors.
     * Fires OnShowAnchorMenu(CurrentState) BlueprintImplementableEvent.
     */
    void ShowAnchorMenu();

    /**
     * Delegate handler bound to VNullAnchorManager::OnAnchorStateChanged in BeginPlay.
     * Fires OnAnchorStateVisualChanged(NewState) when THIS actor's AnchorID changes —
     * allows Cascade-driven destruction to update visuals even during active play.
     *
     * @param ChangedAnchorID   AnchorID of the anchor that changed.
     * @param NewState          The new state.
     */
    UFUNCTION()
    void HandleExternalStateChange(FName ChangedAnchorID, EVAnchorState NewState);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFS (set in BeginPlay, weak to avoid GC pin)
    // ─────────────────────────────────────────────────────────────────────

    TWeakObjectPtr<UVNullAnchorManager> CachedAnchorManager;
    TWeakObjectPtr<UVSaveManager>       CachedSaveManager;
};
