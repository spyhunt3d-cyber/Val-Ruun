#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VNPCData.h"           // UVNPCData, EVNPCType
#include "VNPCDisplayData.h"    // UVNPCDisplayData
#include "World/VTimeSubsystem.h"  // EVTimeZone
#include "VNPCCharacter.generated.h"

// Forward declarations — full includes in .cpp.
class UVNPCManager;
class UVCityStanding;
class UVDialogueManager;
class UVShopkeeperComponent;
class UVGuildContactComponent;


// =============================================================================
// NPC CHARACTER ACTOR
// =============================================================================

/**
 * AVNPCCharacter
 *
 * The in-world actor for a named or generic NPC. A subclass of ACharacter
 * so it has a capsule, mesh, and character movement built in, enabling
 * navigation moves for schedule-driven patrol (Blueprint handles AI moves).
 *
 * LIFECYCLE
 * ─────────
 * 1. BeginPlay calls InitializeFromData(NPCDataAsset).
 * 2. InitializeFromData validates the asset, logs the NPC name, and
 *    registers with VNPCManager.
 * 3. EndPlay unregisters from VNPCManager and unbinds delegates.
 *
 * SCHEDULE BEHAVIOUR
 * ──────────────────
 * AVNPCCharacter binds HandleTimezoneChanged to VTimeSubsystem::OnTimezoneChanged
 * in BeginPlay (if a Schedule is assigned on the data asset).
 * On zone change, UpdateScheduledLocation() reads the new slot, finds the
 * destination by LocationTag, and fires OnScheduledLocationChanged() —
 * a BlueprintImplementableEvent that tells the AI to start a move.
 *
 * Night visibility: Generic NPCs (not KeyNPC) are hidden at Night.
 * Named NPCs retreat to their indoor Night slot instead.
 *
 * INTERACTION
 * ───────────
 * AVNPCCharacter implements IVInteractable directly — Interact() checks city
 * standing, selects the correct dialogue asset, and calls
 * VDialogueManager::StartDialogue(). No separate interactable actor needed.
 *
 * COMPONENTS
 * ──────────
 * VShopkeeperComponent and VGuildContactComponent are created by the
 * Blueprint subclass based on NPCType — C++ does not create them because
 * the component list varies per NPC type. C++ just exposes the optional
 * pointers so other systems (save, shop widget) can access them via Cast<>.
 *
 * GDD reference: § 7 — NPC System
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType, Blueprintable)
class VALDRUUN_API AVNPCCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    AVNPCCharacter();


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The DataAsset that defines this NPC's identity, role, home city,
     * dialogue, schedule, and availability. Assign in the editor for placed
     * NPC actors, or set before BeginPlay for spawned NPCs.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
    TObjectPtr<UVNPCData> NPCDataAsset;

    /**
     * Display data for this NPC — portrait textures, frame style.
     * Named NPCs: assign DA_NPCDisplay_<Name>.
     * Generic NPCs: leave null; AVNPCCharacter will use the GenericPortraitLibrary.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
    TObjectPtr<UVNPCDisplayData> NPCDisplayData;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Calls InitializeFromData(NPCDataAsset) then registers with VNPCManager.
     * Override in Blueprint to add component-specific setup (shopkeeper stock, etc.)
     * ALWAYS call Super::BeginPlay() first.
     */
    virtual void BeginPlay() override;

    /**
     * Unregisters from VNPCManager and unbinds VTimeSubsystem delegate.
     * ALWAYS call Super::EndPlay().
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /**
     * Initialize this NPC from a data asset.
     * Called automatically from BeginPlay() using NPCDataAsset.
     * Can also be called manually after spawning a dynamic NPC actor.
     * Safe to call with null (logs error and returns without crashing).
     *
     * @param InData  The NPC data asset to initialize from.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC")
    void InitializeFromData(UVNPCData* InData);


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION (implements IVInteractable behaviour in C++)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player interacts with this NPC.
     * Checks city standing: if below RequiredStanding, uses LowStandingDialogue.
     * Otherwise starts the main DialogueData via VDialogueManager.
     * KeyNPC types bypass the standing check entirely.
     *
     * @param Interactor  The actor interacting (usually AVProtagonist).
     */
    UFUNCTION(BlueprintCallable, Category = "NPC")
    void Interact(AActor* Interactor);

    /**
     * Returns the interaction prompt text shown by VInteractionComponent.
     * Default: "Talk to [DisplayName]". Shopkeepers add "(Shop)" suffix.
     * Override in Blueprint to customize.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "NPC")
    FText GetInteractPromptText() const;
    virtual FText GetInteractPromptText_Implementation() const;

    /**
     * Returns true if this NPC can be interacted with right now.
     * False if: chapter < RequiredChapter, dialogue is already active,
     * or the NPC is hidden (Night visibility rule).
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "NPC")
    bool CanInteract(AActor* Interactor) const;
    virtual bool CanInteract_Implementation(AActor* Interactor) const;


    // ─────────────────────────────────────────────────────────────────────
    // SCHEDULE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the time zone changes (bound to VTimeSubsystem::OnTimezoneChanged).
     * Looks up the new slot in NPCDataAsset->Schedule.
     * For generic NPCs: hides at Night, shows at Dawn.
     * For all NPCs with a schedule: fires OnScheduledLocationChanged().
     *
     * This is UFUNCTION(BlueprintNativeEvent) so Blueprint can override the
     * movement logic (AI MoveToActor requires Blueprint).
     */
    UFUNCTION(BlueprintNativeEvent, Category = "NPC|Schedule")
    void UpdateScheduledLocation(EVTimeZone NewZone);
    virtual void UpdateScheduledLocation_Implementation(EVTimeZone NewZone);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the NPCID from the data asset. NAME_None if not initialized. */
    UFUNCTION(BlueprintPure, Category = "NPC")
    FName GetNPCID() const;

    /** Returns the NPCType from the data asset. Generic if not initialized. */
    UFUNCTION(BlueprintPure, Category = "NPC")
    EVNPCType GetNPCType() const;

    /** Returns the HomeCity FName from the data asset. NAME_None if not initialized. */
    UFUNCTION(BlueprintPure, Category = "NPC")
    FName GetHomeCity() const;

    /** Returns true if this NPC's data asset is valid and RequiredChapter is met. */
    UFUNCTION(BlueprintPure, Category = "NPC")
    bool IsAvailableInCurrentChapter() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by UpdateScheduledLocation() when the NPC should move to a new anchor.
     * Blueprint implements the actual AI move (MoveToActor or SetActorLocation).
     *
     * @param LocationTag  The tag of the destination anchor point.
     * @param bIndoors     True if the destination is inside a building.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Schedule")
    void OnScheduledLocationChanged(FName LocationTag, bool bIndoors);

    /**
     * Fired when this NPC is initialized from its data asset.
     * Use in Blueprint to spawn the correct mesh, set materials, etc.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "NPC")
    void OnNPCInitialized(UVNPCData* Data);


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VTimeSubsystem::OnTimezoneChanged in BeginPlay (if Schedule exists).
     * Calls UpdateScheduledLocation() with the new zone.
     */
    UFUNCTION()
    void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player's standing in this NPC's HomeCity is at or
     * above RequiredStanding. KeyNPCs always return true.
     * Used by Interact() to select the correct dialogue asset.
     */
    bool HasRequiredStanding() const;

    /**
     * True once InitializeFromData() completes successfully.
     * Guards against double-initialization (BeginPlay vs. manual call).
     */
    bool bInitialized = false;
};
