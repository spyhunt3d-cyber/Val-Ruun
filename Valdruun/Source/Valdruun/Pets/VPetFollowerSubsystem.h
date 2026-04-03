#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"         // EVTrailSlot
#include "VPetFollowerSubsystem.generated.h"

// Forward declarations — full headers in .cpp.
class UVPetData;
class AVPetCompanionActor;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired when a pet is unlocked for the first time (on the same frame as UnlockPet).
 * Listeners: UI pet selection screen — shows a "New Pet!" notification.
 *
 * @param PetID  The PetID from the UVPetData asset that was just unlocked.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPetUnlocked, FName, PetID);

/**
 * Fired 0.8 seconds after a pet enters the Following state for the first time.
 * VGameFlowManager (or level Blueprint) listens and launches the companion dialogue
 * reaction scene.
 *
 * @param PetID        The newly-following pet.
 * @param CompanionID  The companion selected (highest-priority active companion)
 *                     to deliver the reaction line. NAME_None if no companion active.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPetUnlockDialogueReady,
    FName, PetID,
    FName, CompanionID);


/**
 * UVPetFollowerSubsystem
 *
 * Manages the lifecycle of the two cosmetic pet companions (Kenai and Diesel):
 * unlock state, which are active, world actor spawning / despawning, and save data.
 *
 * DESIGN SUMMARY
 * ───────────────
 * • This subsystem is the single owner of unlock and active-pet state.
 * • VPetData assets are registered via RegisterPetData() at game start.
 *   The designer fills those assets with PetActorClass → Blueprint subclass to spawn.
 * • At most 2 pets may be active simultaneously (the party has 2 pet trail slots).
 * • Spawning creates AVPetCompanionActor world actors (or Blueprint subclasses)
 *   and calls InitializeFromData() to wire the trail slot and data asset.
 * • Despawning destroys those actors and calls VOverworldFollowSubsystem::RefreshPetSlots().
 * • On pet unlock, a 0.8s delayed delegate fires so a companion can react in dialogue.
 *
 * LIFECYCLE INTEGRATION (VGameFlowManager)
 * ──────────────────────────────────────────
 * • Pre-combat / pre-level-transition:  DespawnAllPets()
 * • Post-combat → Exploring:            SpawnActivePets()
 * • Post-level-load:                    SpawnActivePets()
 * Both calls automatically refresh VOverworldFollowSubsystem::RefreshPetSlots().
 *
 * SAVE / LOAD
 * ────────────
 * VSaveManager calls GetSaveData() in CollectSaveData() and ApplySaveData()
 * in DistributeLoadedData(). UnlockPet() is NOT called during load — ApplySaveData
 * restores state directly (bypasses the OnPetUnlocked delegate and dialogue timer).
 *
 * GDD reference:       valdruun_companion_pets.md
 * ARCHITECTURE.md ref: § Pets module
 */
UCLASS()
class VALDRUUN_API UVPetFollowerSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // DATA REGISTRY — called once at game start (before any UnlockPet calls)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Registers a UVPetData asset so this subsystem knows about the pet.
     * Call this for each pet (DA_Pet_Kenai, DA_Pet_Diesel) before UnlockPet or
     * SpawnActivePets can function correctly.
     *
     * Typically called by VValdruunGameInstance::Init() or VGameFlowManager.
     *
     * @param PetData  The data asset to register. Logs an error and returns if null
     *                 or if PetData->PetID is NAME_None.
     */
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void RegisterPetData(UVPetData* PetData);


    // ─────────────────────────────────────────────────────────────────────
    // UNLOCK STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Marks a pet as unlocked and fires OnPetUnlocked.
     * After 0.8s, fires OnPetUnlockDialogueReady with the highest-priority active
     * companion for a reaction dialogue line.
     *
     * Call this immediately after VQuestManager::SetFlag(PetData->UnlockFlagName, 1).
     * Has no effect if the pet is already unlocked (idempotent).
     *
     * @param PetID  Must match UVPetData::PetID for a registered pet.
     */
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void UnlockPet(FName PetID);

    /**
     * Returns true if the pet with the given ID has been unlocked.
     * Used by the pet selection UI to show/hide entries and by
     * ApplySaveData to gate re-spawning on load.
     *
     * @param PetID  The pet to query.
     */
    UFUNCTION(BlueprintPure, Category = "Pets")
    bool IsUnlocked(FName PetID) const;


    // ─────────────────────────────────────────────────────────────────────
    // ACTIVE STATE (which unlocked pets are set to follow)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Adds or removes a pet from the active follow list (max 2 active).
     *
     * Activating:
     *   • Adds PetID to ActivePetIDs if not already present and fewer than 2 are active.
     *   • Logs an error and returns if the pet is not unlocked.
     *   • Logs a warning and returns if 2 pets are already active.
     *
     * Deactivating:
     *   • Removes PetID from ActivePetIDs.
     *   • If a world actor is currently spawned for this pet, destroys it and
     *     calls VOverworldFollowSubsystem::RefreshPetSlots().
     *
     * @param PetID    The pet to activate or deactivate.
     * @param bActive  True to activate, false to deactivate.
     */
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void SetActivePet(FName PetID, bool bActive);

    /**
     * Returns true if the pet is currently in the active follow list.
     * An active pet is spawned in the world whenever SpawnActivePets() is called.
     *
     * @param PetID  The pet to query.
     */
    UFUNCTION(BlueprintPure, Category = "Pets")
    bool IsActivePet(FName PetID) const;

    /**
     * Returns all currently active pet IDs (at most 2) in activation order.
     * Index 0 → PetSlot0 (Kenai by default), Index 1 → PetSlot1 (Diesel).
     * Used by VOverworldFollowSubsystem when assigning trail slots.
     */
    UFUNCTION(BlueprintPure, Category = "Pets")
    TArray<FName> GetActivePetIDs() const;

    /**
     * Returns all pet data assets that have been registered and unlocked.
     * Used by the pet selection UI to populate the available-pet list.
     */
    UFUNCTION(BlueprintPure, Category = "Pets")
    TArray<UVPetData*> GetUnlockedPetData() const;


    // ─────────────────────────────────────────────────────────────────────
    // WORLD ACTOR MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Spawns world actors (AVPetCompanionActor subclasses) for all active pets
     * and calls InitializeFromData() + RefreshPetSlots() on them.
     *
     * Called by VGameFlowManager:
     *   • After post-level-load (entering overworld / dungeon).
     *   • After transitioning from Combat back to Exploring.
     *
     * Pets are spawned near the protagonist's current location.
     * Has no effect if the protagonist is not found or if no pets are active.
     */
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void SpawnActivePets();

    /**
     * Destroys all currently spawned pet world actors and calls RefreshPetSlots().
     *
     * Called by VGameFlowManager:
     *   • Before entering Combat (pets don't exist in the battle scene).
     *   • Before a level transition (prevents cross-level actor leaks).
     *
     * Safe to call if no pets are currently spawned (no-op).
     */
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void DespawnAllPets();


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Writes current unlock and active-pet state into the two output arrays.
     * Called by VSaveManager::CollectSaveData() before writing to disk.
     *
     * @param OutUnlockedIDs  Filled with all unlocked pet IDs.
     * @param OutActiveIDs    Filled with all active pet IDs (in activation order).
     */
    void GetSaveData(TArray<FName>& OutUnlockedIDs, TArray<FName>& OutActiveIDs) const;

    /**
     * Restores unlock and active-pet state from saved arrays.
     * Called by VSaveManager::DistributeLoadedData() after loading from disk.
     *
     * Bypasses UnlockPet() (no OnPetUnlocked event, no dialogue timer) —
     * this is a silent state restore, not a fresh unlock.
     *
     * @param InUnlockedIDs  Pet IDs that were unlocked in the saved game.
     * @param InActiveIDs    Pet IDs that were active in the saved game.
     */
    void ApplySaveData(const TArray<FName>& InUnlockedIDs,
                       const TArray<FName>& InActiveIDs);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired immediately when a pet is unlocked for the first time.
     * UI listens to show a "New Pet!" notification badge.
     */
    UPROPERTY(BlueprintAssignable, Category = "Pets")
    FOnPetUnlocked OnPetUnlocked;

    /**
     * Fired 0.8 seconds after pet is unlocked (when the pet first enters Following state).
     * VGameFlowManager or level Blueprint listens and launches the companion reaction
     * dialogue via VDialogueManager::StartDialogue().
     *
     * CompanionID is NAME_None if no companion is currently active.
     */
    UPROPERTY(BlueprintAssignable, Category = "Pets")
    FOnPetUnlockDialogueReady OnPetUnlockDialogueReady;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Map of PetID → UVPetData asset, populated by RegisterPetData().
     * Only pets in this map can be unlocked, activated, or spawned.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVPetData>> PetDataRegistry;

    /**
     * Set of PetIDs that have been unlocked by the player.
     * Serialized via GetSaveData() / ApplySaveData().
     */
    TSet<FName> UnlockedPetIDs;

    /**
     * Ordered list of active pet IDs (at most 2).
     * Index 0 → PetSlot0 (closest to trail, Kenai default).
     * Index 1 → PetSlot1 (furthest from trail, Diesel default).
     * Serialized via GetSaveData() / ApplySaveData().
     */
    TArray<FName> ActivePetIDs;

    /**
     * Map of PetID → spawned world actor for each currently active pet.
     * Populated by SpawnActivePets(), cleared by DespawnAllPets().
     * Weak pointers — actor is destroyed by DespawnAllPets or level cleanup.
     */
    TMap<FName, TWeakObjectPtr<AVPetCompanionActor>> SpawnedPetActors;

    /**
     * Set of pets whose unlock dialogue has already been triggered.
     * Prevents re-firing the dialogue on subsequent UnlockPet calls if
     * the function is accidentally called twice (e.g. on a flag that was
     * already set before the session started).
     */
    TSet<FName> UnlockDialogueFiredPets;

    /**
     * The PetID waiting for its 0.8s unlock dialogue timer to fire.
     * Set in UnlockPet(), read by FireUnlockDialogue().
     */
    FName PendingDialoguePetID = NAME_None;

    /**
     * Timer handle for the 0.8s unlock dialogue delay.
     * Set in UnlockPet(), fires FireUnlockDialogue().
     */
    FTimerHandle UnlockDialogueTimerHandle;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires OnPetUnlockDialogueReady for PendingDialoguePetID.
     * Selects the highest-priority active companion in this order:
     *   Keth → Davan → Voss → Seriva → Essa → Cassin → Sylara → Talvara
     * Companion must be in VCompanionManager's active party to be selected.
     * Called 0.8s after UnlockPet() via FTimerManager.
     */
    UFUNCTION()
    void FireUnlockDialogue();

    /**
     * Returns the UVPetData asset for the given PetID.
     * Returns nullptr and logs an error if the pet was never registered.
     *
     * @param PetID  The pet to look up.
     */
    UVPetData* FindPetData(FName PetID) const;

    /**
     * Spawns a single pet actor for the given PetID and trail slot.
     * Spawns near the protagonist's current location (falls back to origin if
     * the protagonist is not available). Calls InitializeFromData() on the actor.
     *
     * @param PetData   The data asset defining what to spawn.
     * @param Slot      Which trail slot to assign this pet actor.
     * @returns  The spawned actor, or nullptr on failure.
     */
    AVPetCompanionActor* SpawnOnePetActor(UVPetData* PetData, EVTrailSlot Slot);
};
