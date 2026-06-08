#include "VCompanion.h"

// VApprovalSystem is the subsystem that owns companion approval scores.
// We read from it when gating dialogue and behavior by tier.
#include "Companions/VApprovalSystem.h"

// VCompanionData holds the companion's static data (name, class, default row, etc.).
// Full header needed because we read fields from it in InitializeFromData().
#include "Companions/VCompanionData.h"

// VOverworldFollowSubsystem  -  provides the shared breadcrumb trail position for this frame.
#include "World/VOverworldFollowSubsystem.h"

// VGameConstants  -  CompanionOverworldFollowSpeed, CompanionFollowAcceptanceRadius.
#include "VGameConstants.h"

// VExperienceManager  -  companions register here at BeginPlay so GrantXP() can call
// AddXP() on each companion actor and detect level-ups for widget display (Phase 16).
#include "Progression/VExperienceManager.h"

// GameFramework headers for protagonist lookup and movement.
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

// Animation state machine  -  drives idle/walk/combat animations via Spine2D.
#include "Characters/VAnimationStateComponent.h"

// Equipment component  -  manages equipped weapons and armor; stat pipeline reads from it.
#include "Items/VEquipmentComponent.h"

// Skill state tracker  -  records which skill tree nodes are unlocked for this companion.
#include "Classes/VSkillStateTracker.h"

// Phase 79 — Underwater Movement & Tidestone System.
#include "World/VUnderwaterMovementComponent.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVCompanion::AVCompanion()
{
    // Tick is needed for the Exploration-mode follow behavior.
    // It is enabled during Exploration and disabled during Combat to save CPU.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    // Phase 110: all three companion components are now real headers — create them.
    // The stat pipeline (VBaseCharacter::GetStatWithModifiers) already null-checks
    // EquipmentComponent, so if a Blueprint subclass leaves one unassigned it
    // gracefully returns zero bonuses rather than crashing.
    AnimationState       = CreateDefaultSubobject<UVAnimationStateComponent>(TEXT("AnimationState"));
    EquipmentComponent   = CreateDefaultSubobject<UVEquipmentComponent>(TEXT("EquipmentComponent"));
    SkillStateTracker    = CreateDefaultSubobject<UVSkillStateTracker>(TEXT("SkillStateTracker"));

    // Phase 79 — Underwater Movement. BeginPlay caches VHalfRaceComponent (null on
    // companions, handled gracefully) and VEquipmentComponent for eligibility queries.
    UnderwaterMovementComponent = CreateDefaultSubobject<UVUnderwaterMovementComponent>(TEXT("UnderwaterMovementComponent"));
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVCompanion::BeginPlay()
{
    Super::BeginPlay();

    // Cache the protagonist actor for use in the follow-AI Tick.
    // Retrieved via the first player controller's pawn  -  that is always the protagonist.
    // Stored as a TWeakObjectPtr so we don't prevent GC if the protagonist is destroyed.
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        CachedProtagonist = PC->GetPawn();
    }

    if (!CachedProtagonist.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: BeginPlay  -  Could not cache the protagonist pawn. "
                 "Follow behavior will be inactive until a valid pawn is found. "
                 "Ensure the player controller has a possessed pawn before this companion spawns."),
            *GetName());
    }

    // Initialize from the data asset if it was assigned in the editor.
    // VCompanionManager also calls this after SpawnActor  -  the guard in
    // InitializeFromData prevents double initialization from becoming a problem.
    if (CompanionDataAsset)
    {
        InitializeFromData(CompanionDataAsset);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: BeginPlay  -  CompanionDataAsset is not assigned. "
                 "The companion will not be initialized. Assign a UVCompanionData asset "
                 "in the editor or call InitializeFromData() after spawning."),
            *GetName());
    }

    // Register with VExperienceManager so GrantXP() can call AddXP() on this actor.
    // CompanionID must already be set (done above via InitializeFromData()).
    // If CompanionID is None, the registration is silently skipped  -  the
    // error from InitializeFromData() above is sufficient.
    if (!CompanionID.IsNone())
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UVExperienceManager* ExpMgr = GI->GetSubsystem<UVExperienceManager>())
            {
                // Use the companion's display name for the level-up widget header.
                const FText DisplayName = CompanionDataAsset
                    ? FText::FromString(CompanionDataAsset->CompanionID.ToString())
                    : FText::FromName(CompanionID);

                ExpMgr->RegisterCharacter(CompanionID, this, DisplayName);
            }
        }
    }

    // All companions begin in Exploration mode  -  they are physical world actors
    // until the battle manager switches them to Combat mode.
    CurrentMode = EVCompanionMode::Exploration;
}

void AVCompanion::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unregister from VExperienceManager so the character registry does not hold
    // a stale weak pointer to a destroyed companion actor.
    if (!CompanionID.IsNone())
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UVExperienceManager* ExpMgr = GI->GetSubsystem<UVExperienceManager>())
            {
                ExpMgr->UnregisterCharacter(CompanionID);
            }
        }
    }

    Super::EndPlay(EndPlayReason);
}

void AVCompanion::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Only run follow logic in Exploration mode.
    // In Combat mode the actor is repositioned by the battle manager and should not move.
    if (CurrentMode != EVCompanionMode::Exploration)
    {
        return;
    }

    // Acquire the shared breadcrumb trail subsystem.
    // All party followers share one position history buffer (owned by this subsystem).
    UVOverworldFollowSubsystem* Trail = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
        : nullptr;

    if (!Trail)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: Tick  -  VOverworldFollowSubsystem not found. "
                 "Follow behavior inactive this frame."),
            *GetName());
        return;
    }

    // ── Determine which trail slot this companion occupies ────────────────
    // VOverworldFollowSubsystem::RefreshCompanionSlots() assigns companions to
    // CompanionSlot0 (first in active party) and CompanionSlot1 (second).
    // We query which slot has us as its owner. Default to Slot0 if unregistered
    // (edge case during the first frame after spawn, before RefreshCompanionSlots runs).
    EVTrailSlot MySlot = EVTrailSlot::CompanionSlot0;
    if (Trail->GetCompanionInSlot(EVTrailSlot::CompanionSlot1) == this)
    {
        MySlot = EVTrailSlot::CompanionSlot1;
    }

    // ── Wait until the history buffer is deep enough for this slot ────────
    // During the first ~0.9s after level load (slot0) or ~1.8s (slot1), the
    // history doesn't have enough frames yet  -  skip movement until it's ready.
    if (!Trail->IsSlotReady(MySlot))
    {
        return;
    }

    // ── Compute the target follow position ────────────────────────────────
    // GetTrailPosition returns the protagonist's world position from the history
    // index for this slot, plus the slot's lateral offset (left/right spread).
    // This is the exact position this companion should be standing at right now.
    const FVector TargetLocation  = Trail->GetTrailPosition(MySlot);
    const FVector CurrentLocation = GetActorLocation();
    const float   DistanceToTarget = FVector::Dist(CurrentLocation, TargetLocation);

    // ── Teleport if too far behind ────────────────────────────────────────
    // If the companion has fallen behind by more than CompanionTeleportDistanceThreshold
    // (e.g. level geometry blocked them), snap to the trail position to recover.
    if (DistanceToTarget > ValdruunConstants::CompanionTeleportDistanceThreshold)
    {
        SetActorLocation(TargetLocation);
        bIsAtFollowPosition = true;

        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: Teleported to trail position  -  fell %.0f cm behind. "
                 "Check for geometry traps near %s."),
            *GetName(), DistanceToTarget, *TargetLocation.ToString());
        return;
    }

    // ── Check the dead zone ───────────────────────────────────────────────
    // Within CompanionFollowAcceptanceRadius (60 cm), treat as "at position".
    // Prevents micro-jitter when the protagonist is stationary.
    if (DistanceToTarget <= ValdruunConstants::CompanionFollowAcceptanceRadius)
    {
        bIsAtFollowPosition = true;
        return;
    }

    // ── Move toward the trail target ──────────────────────────────────────
    // AddMovementInput respects CharacterMovementComponent collision, avoidance,
    // and step-up  -  safer than SetActorLocation for an ACharacter.
    bIsAtFollowPosition = false;

    const FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal();
    AddMovementInput(Direction, 1.0f);

    // Set max walk speed from constants  -  applied each tick so it stays consistent
    // even if something else temporarily changed MaxWalkSpeed (e.g. a status effect).
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (MoveComp)
    {
        MoveComp->MaxWalkSpeed = ValdruunConstants::CompanionOverworldFollowSpeed;
    }
}


// =============================================================================
// COMPANION MODE
// =============================================================================

void AVCompanion::SetCompanionMode(EVCompanionMode NewMode)
{
    // No-op if we are already in the requested mode.
    if (NewMode == CurrentMode)
    {
        return;
    }

    const EVCompanionMode OldMode = CurrentMode;
    CurrentMode = NewMode;

    if (NewMode == EVCompanionMode::Combat)
    {
        // ── Exploration → Combat ──────────────────────────────────────────
        // Disable Tick so the follow-AI does not run while the companion
        // is positioned on the battle grid by the battle manager.
        SetActorTickEnabled(false);

        // Apply the default battle row from the data asset.
        // The battle manager may override this later based on party setup.
        if (CompanionDataAsset)
        {
            BattleRow = CompanionDataAsset->DefaultBattleRow;
        }

        UE_LOG(LogTemp, Verbose,
            TEXT("AVCompanion [%s]: Switched to Combat mode. BattleRow=%d."),
            *GetName(), static_cast<int32>(BattleRow));
    }
    else
    {
        // ── Combat → Exploration ──────────────────────────────────────────
        // Re-enable Tick so the follow-AI can resume.
        SetActorTickEnabled(true);

        UE_LOG(LogTemp, Verbose,
            TEXT("AVCompanion [%s]: Switched to Exploration mode."),
            *GetName());
    }

    // Notify Blueprint  -  use this to swap sprite sets, toggle the interaction
    // prompt widget, and play the mode-transition animation.
    OnModeChanged(NewMode);
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVCompanion::InitializeFromData(UVCompanionData* Data)
{
    // Validate  -  InitializeFromData cannot operate without a data asset.
    if (!Data)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVCompanion [%s]: InitializeFromData() called with a null Data asset. "
                 "The companion will remain uninitialized. Assign a valid UVCompanionData asset."),
            *GetName());
        return;
    }

    // ── Step 1: Cache the CompanionID ─────────────────────────────────────
    // CompanionID is the lookup key used by VApprovalSystem, VCampfireSystem,
    // and VCompanionManager. It must be valid after initialization.
    CompanionID = Data->CompanionID;

    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: InitializeFromData()  -  Data->CompanionID is NAME_None. "
                 "All subsystem lookups (approval, campfire) will fail. "
                 "Set CompanionID in the UVCompanionData asset."),
            *GetName());
    }

    // ── Step 2: Set the display name ──────────────────────────────────────
    // DisplayName is shown in the HUD turn queue, dialogue, and party management.
    DisplayName = Data->DisplayName;

    // ── Step 3: Set the default battle row ────────────────────────────────
    // This is the companion's starting row when combat begins.
    // The player can change it in party management.
    BattleRow = Data->DefaultBattleRow;

    // ── Step 4: Apply the starting level ──────────────────────────────────
    // VCompanionManager may call AddXP() afterward to level-match the protagonist.
    BaseStats.Level = Data->StartingLevel;

    UE_LOG(LogTemp, Log,
        TEXT("AVCompanion [%s]: Initialized from data  -  CompanionID='%s', DisplayName='%s', "
             "BattleRow=%d, StartingLevel=%d."),
        *GetName(),
        *CompanionID.ToString(),
        *DisplayName.ToString(),
        static_cast<int32>(BattleRow),
        BaseStats.Level);

    // ── Step 5: Notify Blueprint ──────────────────────────────────────────
    // Implement OnCompanionInitialized in Blueprint to set the companion's
    // sprite sheet, scale, and entrance visual effects.
    OnCompanionInitialized(Data);
}


// =============================================================================
// APPROVAL QUERIES
// =============================================================================

EVApprovalTier AVCompanion::GetApprovalTier() const
{
    // Guard: CompanionID must be valid to query approval.
    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: GetApprovalTier() called before CompanionID was set. "
                 "Call InitializeFromData() first. Returning Guarded (lowest tier)."),
            *GetName());
        return EVApprovalTier::Guarded;
    }

    // Retrieve the approval subsystem from the game instance.
    // UVApprovalSystem lives for the entire game session  -  it should always exist.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVApprovalSystem* ApprovalSystem = GI->GetSubsystem<UVApprovalSystem>())
        {
            return ApprovalSystem->GetApprovalTier(CompanionID);
        }
    }

    UE_LOG(LogTemp, Warning,
        TEXT("AVCompanion [%s]: GetApprovalTier()  -  Could not reach UVApprovalSystem. "
             "Ensure VApprovalSystem is initialized (it is a UGameInstanceSubsystem). "
             "Returning Guarded (lowest tier) as a safe fallback."),
        *GetName());

    return EVApprovalTier::Guarded;
}

bool AVCompanion::GetIsAtLeastTier(EVApprovalTier RequiredTier) const
{
    // Guard: CompanionID must be valid to query approval.
    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: GetIsAtLeastTier() called before CompanionID was set. "
                 "Call InitializeFromData() first. Returning false."),
            *GetName());
        return false;
    }

    // Delegate directly to VApprovalSystem::IsAtLeastTier() which handles the
    // tier ordering and threshold comparison.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVApprovalSystem* ApprovalSystem = GI->GetSubsystem<UVApprovalSystem>())
        {
            return ApprovalSystem->IsAtLeastTier(CompanionID, RequiredTier);
        }
    }

    UE_LOG(LogTemp, Warning,
        TEXT("AVCompanion [%s]: GetIsAtLeastTier()  -  Could not reach UVApprovalSystem. "
             "Returning false as a safe fallback."),
        *GetName());

    return false;
}
