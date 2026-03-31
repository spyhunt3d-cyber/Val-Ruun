#include "VCompanion.h"

// VApprovalSystem is the subsystem that owns companion approval scores.
// We read from it when gating dialogue and behavior by tier.
#include "Companions/VApprovalSystem.h"

// VCompanionData holds the companion's static data (name, class, default row, etc.).
// Full header needed because we read fields from it in InitializeFromData().
#include "Companions/VCompanionData.h"

// GameFramework headers for protagonist lookup and movement.
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

// Phase 18 TODO: Include "VAnimationStateComponent.h" when that phase is implemented.
// Phase 22 TODO: Include "VEquipmentComponent.h" when that phase is implemented.
// Phase 26 TODO: Include "VSkillStateTracker.h" when that phase is implemented.


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVCompanion::AVCompanion()
{
    // Tick is needed for the Exploration-mode follow behavior.
    // It is enabled during Exploration and disabled during Combat to save CPU.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    // Phase 18: AnimationState = CreateDefaultSubobject<UVAnimationStateComponent>(TEXT("AnimationState"));
    // Phase 22: EquipmentComponent = CreateDefaultSubobject<UVEquipmentComponent>(TEXT("EquipmentComponent"));
    // Phase 26: SkillStateTracker = CreateDefaultSubobject<UVSkillStateTracker>(TEXT("SkillStateTracker"));
    //
    // These components are forward-declared only. They remain null until those
    // phases are implemented. All code that uses them must null-check.
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVCompanion::BeginPlay()
{
    Super::BeginPlay();

    // Cache the protagonist actor for use in the follow-AI Tick.
    // Retrieved via the first player controller's pawn — that is always the protagonist.
    // Stored as a TWeakObjectPtr so we don't prevent GC if the protagonist is destroyed.
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        CachedProtagonist = PC->GetPawn();
    }

    if (!CachedProtagonist.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: BeginPlay — Could not cache the protagonist pawn. "
                 "Follow behavior will be inactive until a valid pawn is found. "
                 "Ensure the player controller has a possessed pawn before this companion spawns."),
            *GetName());
    }

    // Initialize from the data asset if it was assigned in the editor.
    // VCompanionManager also calls this after SpawnActor — the guard in
    // InitializeFromData prevents double initialization from becoming a problem.
    if (CompanionDataAsset)
    {
        InitializeFromData(CompanionDataAsset);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCompanion [%s]: BeginPlay — CompanionDataAsset is not assigned. "
                 "The companion will not be initialized. Assign a UVCompanionData asset "
                 "in the editor or call InitializeFromData() after spawning."),
            *GetName());
    }

    // All companions begin in Exploration mode — they are physical world actors
    // until the battle manager switches them to Combat mode.
    CurrentMode = EVCompanionMode::Exploration;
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

    // Re-attempt protagonist lookup if the cache is invalid.
    // This can happen if the protagonist was not yet possessed when BeginPlay ran.
    if (!CachedProtagonist.IsValid())
    {
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            CachedProtagonist = PC->GetPawn();
        }

        // Still invalid — skip this frame rather than crash.
        if (!CachedProtagonist.IsValid())
        {
            return;
        }
    }

    // ── Compute the target follow position ────────────────────────────────
    // The follow target is the protagonist's current location offset by FollowOffset.
    // FollowOffset is in world space and set per companion (or per party slot by VCompanionManager).
    const FVector ProtagonistLocation = CachedProtagonist->GetActorLocation();
    const FVector TargetLocation      = ProtagonistLocation + FollowOffset;

    // ── Check the dead zone ───────────────────────────────────────────────
    // If we are already within FollowAcceptanceRadius, treat ourselves as "at position".
    // This prevents micro-jitter when standing still next to the protagonist.
    const FVector CurrentLocation   = GetActorLocation();
    const float   DistanceToTarget  = FVector::Dist(CurrentLocation, TargetLocation);

    if (DistanceToTarget <= FollowAcceptanceRadius)
    {
        // We are close enough — play Idle, do not move.
        bIsAtFollowPosition = true;
        return;
    }

    // We have a gap to close — play Walk.
    bIsAtFollowPosition = false;

    // ── Move toward target using the character movement component ─────────
    // Compute the normalized direction to the target and scale it by FollowSpeed.
    // AddMovementInput() respects the character movement component's collision,
    // avoidance, and navmesh — safer than SetActorLocation().
    const FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal();
    AddMovementInput(Direction, 1.0f);

    // Clamp max speed to FollowSpeed so the companion doesn't sprint to catch up.
    // We apply this via the movement component directly rather than SetMaxWalkSpeed
    // permanently, so we do not stomp the Blueprint's configured max speed.
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (MoveComp)
    {
        MoveComp->MaxWalkSpeed = FollowSpeed;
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

    // Notify Blueprint — use this to swap sprite sets, toggle the interaction
    // prompt widget, and play the mode-transition animation.
    OnModeChanged(NewMode);
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVCompanion::InitializeFromData(UVCompanionData* Data)
{
    // Validate — InitializeFromData cannot operate without a data asset.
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
            TEXT("AVCompanion [%s]: InitializeFromData() — Data->CompanionID is NAME_None. "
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
        TEXT("AVCompanion [%s]: Initialized from data — CompanionID='%s', DisplayName='%s', "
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
    // UVApprovalSystem lives for the entire game session — it should always exist.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVApprovalSystem* ApprovalSystem = GI->GetSubsystem<UVApprovalSystem>())
        {
            return ApprovalSystem->GetApprovalTier(CompanionID);
        }
    }

    UE_LOG(LogTemp, Warning,
        TEXT("AVCompanion [%s]: GetApprovalTier() — Could not reach UVApprovalSystem. "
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
        TEXT("AVCompanion [%s]: GetIsAtLeastTier() — Could not reach UVApprovalSystem. "
             "Returning false as a safe fallback."),
        *GetName());

    return false;
}
