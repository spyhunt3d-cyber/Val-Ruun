#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VNPCData.h"                 // UVNPCData, EVNPCType
#include "VGenericPortraitLibrary.h"  // UVGenericPortraitLibrary
#include "World/VTimeSubsystem.h"     // EVTimeZone
#include "VNPCManager.generated.h"

// Forward declarations — full includes in .cpp.
class AVNPCCharacter;
class UVGameFlowManager;


// =============================================================================
// DELEGATE
// =============================================================================

/**
 * Broadcast when a named NPC's availability changes (chapter unlock, standing shift).
 * VDialogueWidget or future NPC status UI can bind to refresh NPC-dependent UI.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnNPCAvailabilityChanged, FName, NPCID);


// =============================================================================
// NPC MANAGER SUBSYSTEM
// =============================================================================

/**
 * UVNPCManager
 *
 * A GameInstanceSubsystem that maintains the registry of all live AVNPCCharacter
 * actors in the current level and drives global NPC behaviour — schedule updates
 * on time-zone changes and availability updates on chapter transitions.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * • NPC actor registration / unregistration (called from BeginPlay/EndPlay)
 * • Schedule propagation when the time zone changes (binds to VTimeSubsystem)
 * • Chapter transition handling (hides NPCs below RequiredChapter,
 *   refreshes guild contact commissions and shopkeeper stock)
 * • City lookup: GetNPCsInCity() for UI and quest systems
 * • Global portrait library: one reference for all generic NPCs to share
 *
 * WHAT THIS IS NOT
 * ─────────────────
 * VNPCManager does NOT run AI, dialogue, or shop logic — those are handled by
 * AVNPCCharacter, VDialogueManager, and VShopkeeperComponent respectively.
 * VNPCManager is a registry and event router, nothing more.
 *
 * REGISTRATION PATTERN
 * ─────────────────────
 * AVNPCCharacter::BeginPlay() calls RegisterNPC(this).
 * AVNPCCharacter::EndPlay() calls UnregisterNPC(this).
 * VNPCManager stores TWeakObjectPtr references — GC-safe.
 * PruneStaleNPCs() sweeps invalid entries before each iterator pass.
 *
 * CHAPTER TRANSITIONS
 * ────────────────────
 * VNPCManager binds HandleChapterTransition to VGameFlowManager::OnChapterTransition.
 * On transition: 1) prune stale, 2) hide NPCs with RequiredChapter > new chapter,
 * 3) show NPCs that now meet chapter, 4) refresh guild contact commissions.
 *
 * GDD reference: § 7 — City populations, NPC schedules
 * Phase 26 — NPC System
 */
UCLASS()
class VALDRUUN_API UVNPCManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA (set in Blueprint subclass class defaults)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The global generic portrait pool used by ambient NPCs that lack
     * a UVNPCDisplayData asset. Assign DA_GenericPortraitLibrary here.
     * All AVNPCCharacter actors share this reference via GetGenericPortraitLibrary().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Display")
    TObjectPtr<UVGenericPortraitLibrary> GenericPortraitLibrary;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VGameFlowManager::OnChapterTransition and OnFlowStateChanged.
     * Logs a warning if VGameFlowManager is not found (NPC behaviour degrades
     * gracefully — chapter gating won't fire automatically).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds delegates and empties the NPC registry before destruction.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register an NPC actor with the manager.
     * Called from AVNPCCharacter::BeginPlay() after successful InitializeFromData().
     * Duplicate registrations are silently ignored.
     *
     * @param NPC  The NPC actor to register. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC")
    void RegisterNPC(AVNPCCharacter* NPC);

    /**
     * Unregister an NPC actor from the manager.
     * Called from AVNPCCharacter::EndPlay().
     * Safe to call if the NPC was never registered.
     *
     * @param NPC  The NPC actor to unregister. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC")
    void UnregisterNPC(AVNPCCharacter* NPC);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all registered NPCs located in the given city.
     * Uses NPCDataAsset->HomeCity for the comparison.
     * Prunes stale entries before filtering.
     *
     * @param CityID  FName city identifier (VCityIDs namespace).
     */
    UFUNCTION(BlueprintPure, Category = "NPC")
    TArray<AVNPCCharacter*> GetNPCsInCity(FName CityID) const;

    /**
     * Find a registered NPC by its NPCID.
     * Returns nullptr if not found or not currently registered (e.g. wrong level).
     * Also prunes the entry if the NPC was garbage-collected.
     *
     * @param NPCID  The unique NPC identifier to search for.
     */
    UFUNCTION(BlueprintPure, Category = "NPC")
    AVNPCCharacter* GetNPCByID(FName NPCID) const;

    /**
     * Returns true if the given NPC is available in the current chapter.
     * Reads VGameFlowManager::GetCurrentChapter() and compares against
     * NPCDataAsset->RequiredChapter.
     *
     * @param NPC  The NPC actor to evaluate.
     */
    UFUNCTION(BlueprintPure, Category = "NPC")
    bool IsNPCAvailableNow(const AVNPCCharacter* NPC) const;

    /**
     * Returns the global generic portrait library asset.
     * AVNPCCharacter calls this when bUseGenericPortrait is true.
     * Returns nullptr if not assigned in the Blueprint subclass class defaults.
     */
    UFUNCTION(BlueprintPure, Category = "NPC|Display")
    UVGenericPortraitLibrary* GetGenericPortraitLibrary() const
    {
        return GenericPortraitLibrary.Get();
    }

    /** Returns the total number of registered (and valid) NPC actors. */
    UFUNCTION(BlueprintPure, Category = "NPC")
    int32 GetRegisteredNPCCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when an NPC becomes available or unavailable due to chapter change.
     * Future NPC status UI can bind here to update NPC icons on the minimap.
     */
    UPROPERTY(BlueprintAssignable, Category = "NPC")
    FVOnNPCAvailabilityChanged OnNPCAvailabilityChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All registered NPC actors, keyed by NPCID for O(1) lookup by ID.
     * Uses TWeakObjectPtr so GC can collect actors when levels unload.
     */
    UPROPERTY()
    TMap<FName, TWeakObjectPtr<AVNPCCharacter>> RegisteredNPCs;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Remove entries whose AVNPCCharacter has been garbage-collected or destroyed.
     * Called before every registry iteration to keep the map clean.
     * Declared mutable so const query functions can call it.
     */
    void PruneStaleNPCs() const;

    /**
     * Apply chapter availability to every registered NPC.
     * Shows NPCs whose RequiredChapter is now met; hides those whose isn't.
     * Broadcasts OnNPCAvailabilityChanged for each NPC whose state changes.
     *
     * @param NewChapter  The chapter that just became active.
     */
    void UpdateNPCChapterAvailability(int32 NewChapter);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameFlowManager::OnChapterTransition.
     * Calls UpdateNPCChapterAvailability(), refreshes guild contacts.
     */
    UFUNCTION()
    void HandleChapterTransition(int32 NewChapter, FName DestLevelName);
};
