#pragma once

#include "CoreMinimal.h"
#include "VBaseCharacter.h"
#include "Companions/VCompanionData.h"
#include "VCompanion.generated.h"

// Forward declarations — full headers in the .cpp.
// These components are planned for future phases. They are forward-declared
// here so VCompanion can hold TObjectPtr<> to them as UPROPERTY stubs.
// When those phases are implemented, replace the TODO comments and add the
// real #include in the .cpp.
class UVApprovalSystem;
class UVAnimationStateComponent;   // Phase 18 — Spine2D animation driver
class UVEquipmentComponent;        // Phase 22 — companion gear slots
class UVSkillStateTracker;         // Phase 26 — which skill nodes are unlocked


/**
 * EVCompanionMode
 *
 * The two operating modes a VCompanion switches between.
 *
 * Exploration — companion follows the protagonist through the world.
 *   The companion is a physical actor with collision, a follow-AI behavior,
 *   and interactive trigger (press Interact to talk).
 *
 * Combat — companion occupies a battle row and takes turns via VCombatComponent.
 *   Movement and collision are suspended; the actor is hidden or repositioned
 *   to the combat grid by the battle manager.
 */
UENUM(BlueprintType)
enum class EVCompanionMode : uint8
{
    Exploration UMETA(DisplayName = "Exploration"),
    Combat      UMETA(DisplayName = "Combat")
};


/**
 * AVCompanion
 *
 * The world actor for a companion character in Valdruun.
 * Inherits from AVBaseCharacter for all combat stats, components, and XP logic.
 *
 * WHAT THIS CLASS DOES
 * ─────────────────────
 * 1. EXPLORATION MODE — the companion physically follows the protagonist.
 *    It has collision, can be talked to, and plays idle/walk animations
 *    driven by VAnimationStateComponent (Phase 18).
 *
 * 2. COMBAT MODE — the companion participates in turn-based combat.
 *    It occupies a battle row, uses its VCombatComponent for turns, and
 *    has its equipment and skills evaluated live via VEquipmentComponent
 *    and VSkillStateTracker.
 *
 * SPAWNING AND DESPAWNING
 * ──────────────────────────
 * VCompanionManager spawns a VCompanion actor when a companion is added to
 * the active party via AddToParty(). It despawns the actor (via Destroy) when
 * the companion is removed from the party via RemoveFromParty().
 *
 * Actors are spawned at the companion's designated spawn point in the level
 * (a tag-named actor or the protagonist's location). The spawn point is
 * resolved by the VCompanionManager.
 *
 * HOW TO SET UP A COMPANION
 * ──────────────────────────
 * 1. Create a DA_Companion_<Name> UVCompanionData asset.
 * 2. VCompanionManager's SpawnCompanionActor() instantiates this class.
 * 3. Call InitializeFromData(Data) — happens automatically from BeginPlay
 *    if CompanionDataAsset is assigned, or called by VCompanionManager
 *    immediately after spawning.
 *
 * APPROVAL WIRING
 * ────────────────
 * AVCompanion stores the companion's ID from its data asset.
 * VApprovalSystem is the subsystem that owns the approval scores.
 * This actor reads approval via GetGameInstance()->GetSubsystem<UVApprovalSystem>()
 * when it needs to gate behavior (e.g., whether to speak a Trusted-tier line).
 *
 * GDD reference:       § 12 — Companion Roster
 * ARCHITECTURE.md ref: § 3 — Characters / VCompanion
 */
UCLASS()
class VALDRUUN_API AVCompanion : public AVBaseCharacter
{
    GENERATED_BODY()

public:

    AVCompanion();

protected:

    /**
     * Calls InitializeFromData(CompanionDataAsset) if assigned.
     * Sets the initial mode to Exploration.
     */
    virtual void BeginPlay() override;

    /**
     * Drives the follow-protagonist behavior in Exploration mode.
     * Disabled during Combat mode and re-enabled on mode switch back.
     */
    virtual void Tick(float DeltaTime) override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // DATA ASSET
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The static data for this companion (name, class, recruit chapter, etc.).
     * Assign in the editor or set by VCompanionManager after spawning.
     * Required — AVCompanion cannot initialize without it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
    TObjectPtr<UVCompanionData> CompanionDataAsset;

    /**
     * Cached CompanionID from the data asset, set in InitializeFromData().
     * Used as the key for all subsystem lookups (VApprovalSystem, VCampfireSystem).
     * Must not be NAME_None after initialization.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Companion")
    FName CompanionID;


    // ─────────────────────────────────────────────────────────────────────
    // COMPANION MODE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The companion's current operating mode.
     * Set via SetCompanionMode() — never write this directly.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Companion")
    EVCompanionMode CurrentMode = EVCompanionMode::Exploration;

    /**
     * Switch the companion between Exploration and Combat mode.
     *
     * Exploration → Combat:
     *   • Disables the follow-AI tick behavior.
     *   • Sets BattleRow from CompanionDataAsset->DefaultBattleRow.
     *   • Notifies VCombatComponent that this companion is ready for turns.
     *   • Fires OnModeChanged(Combat) for Blueprint animation/visibility swap.
     *
     * Combat → Exploration:
     *   • Re-enables the follow-AI tick behavior.
     *   • Clears battle row.
     *   • Fires OnModeChanged(Exploration) for Blueprint return animation.
     *
     * No-op if NewMode == CurrentMode.
     *
     * @param NewMode  The mode to switch into.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    void SetCompanionMode(EVCompanionMode NewMode);


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load name, class, stats, and starting level from the data asset.
     * Called automatically from BeginPlay() if CompanionDataAsset is assigned.
     * VCompanionManager also calls this immediately after SpawnActor().
     *
     * Steps:
     *   1. Cache CompanionID from Data->CompanionID.
     *   2. Set DisplayName from Data->DisplayName.
     *   3. Set BattleRow from Data->DefaultBattleRow.
     *   4. Set BaseStats.Level to Data->StartingLevel.
     *   5. Call OnCompanionInitialized(Data) for Blueprint entrance hooks.
     *
     * @param Data  Companion data asset. Logs error and returns early if null.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    void InitializeFromData(UVCompanionData* Data);


    // ─────────────────────────────────────────────────────────────────────
    // APPROVAL QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current approval tier for this companion.
     * Reads from VApprovalSystem via the game instance subsystem.
     *
     * Use this to gate dialogue lines, campfire scenes, and voiced reactions.
     * The tier is invisible to the player — only behavior changes.
     */
    UFUNCTION(BlueprintPure, Category = "Companion")
    EVApprovalTier GetApprovalTier() const;

    /**
     * Returns true if this companion's approval meets or exceeds the given tier.
     * Convenience wrapper around VApprovalSystem::IsAtLeastTier().
     *
     * Example use:
     *   if (GetIsAtLeastTier(EVApprovalTier::Trusted)) → show personal quest dialogue
     *
     * @param RequiredTier  The minimum tier to check.
     */
    UFUNCTION(BlueprintPure, Category = "Companion")
    bool GetIsAtLeastTier(EVApprovalTier RequiredTier) const;


    // ─────────────────────────────────────────────────────────────────────
    // EXPLORATION BEHAVIOR
    // ─────────────────────────────────────────────────────────────────────

    /**
     * World-space offset from the protagonist where this companion tries to stand.
     * Set per-companion in Blueprint or by VCompanionManager based on party slot.
     * Companion 0 (first slot) typically stands to the left; Companion 1 to the right.
     * Applied in Tick() when in Exploration mode.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exploration")
    FVector FollowOffset = FVector(-80.0f, 60.0f, 0.0f);

    /**
     * How fast the companion moves to close the gap to their target follow position.
     * Used in the simple interpolation follow implemented in Tick().
     * Larger values = snappier follow; smaller values = floaty/lazy follow.
     * Units: cm/s (Unreal's default distance unit is centimeters).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exploration",
        meta = (ClampMin = "50.0", ClampMax = "1000.0"))
    float FollowSpeed = 300.0f;

    /**
     * Distance at which the companion stops closing the gap (dead zone).
     * Prevents micro-jitter when the companion is close enough to the target position.
     * Units: cm.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exploration",
        meta = (ClampMin = "10.0"))
    float FollowAcceptanceRadius = 50.0f;


    // ─────────────────────────────────────────────────────────────────────
    // FUTURE PHASE COMPONENTS (stubs — wired when those phases are implemented)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Drives Spine2D skeletal animation for this companion.
     * Phase 18 TODO: Implement UVAnimationStateComponent and replace forward decl.
     *
     * The animation state machine switches between:
     *   Idle, Walk, Combat_Idle, Attack_*, Hurt, Death
     * based on CurrentMode and actions triggered by VCombatComponent.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UVAnimationStateComponent> AnimationState;

    /**
     * Manages this companion's equipped weapons and armor.
     * Phase 22 TODO: Implement UVEquipmentComponent.
     *
     * GetStatWithModifiers() will call EquipmentComponent->ApplyEquipmentBonuses()
     * once this component exists.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UVEquipmentComponent> EquipmentComponent;

    /**
     * Tracks which skill tree nodes this companion has unlocked.
     * Phase 26 TODO: Implement UVSkillStateTracker.
     *
     * VEnemyAIController and player action menus read this to determine
     * which skills are available on a given companion's turn.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UVSkillStateTracker> SkillStateTracker;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called at the end of InitializeFromData().
     * Implement in Blueprint to set up the companion's sprite, scale, and entrance FX.
     *
     * @param Data  The data asset just applied.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion")
    void OnCompanionInitialized(UVCompanionData* Data);

    /**
     * Called when CurrentMode changes via SetCompanionMode().
     * Implement in Blueprint to:
     *   • Swap sprite sets (exploration vs combat sprites).
     *   • Enable/disable the interaction prompt widget.
     *   • Play mode-transition animations (run-in to combat position, etc.).
     *
     * @param NewMode  The mode just entered.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion")
    void OnModeChanged(EVCompanionMode NewMode);

    /**
     * Called when the player presses Interact while looking at this companion.
     * Implement in Blueprint to:
     *   • Check approval tier and select appropriate dialogue bank.
     *   • Open the companion dialogue widget.
     *   • Apply any approval changes from dialogue choices.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion")
    void OnInteract();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The protagonist actor, cached in BeginPlay() for the follow-AI in Tick().
     * Retrieved via GetWorld()->GetFirstPlayerController()->GetPawn().
     * Weak pointer — the protagonist may be destroyed during shutdown.
     */
    UPROPERTY()
    TWeakObjectPtr<AActor> CachedProtagonist;

    /**
     * True when the companion is close enough to their follow target.
     * Used to decide whether to play Walk or Idle animation in Exploration mode.
     */
    bool bIsAtFollowPosition = false;
};
