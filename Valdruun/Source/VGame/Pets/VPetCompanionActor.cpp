#include "VPetCompanionActor.h"

// Pet data asset  -  species, visuals, unlock flags.
#include "VPetData.h"

// Protagonist  -  cached to detect movement and teleport to on too-far.
#include "Characters/VProtagonist.h"

// VOverworldFollowSubsystem  -  provides the shared breadcrumb trail positions.
#include "World/VOverworldFollowSubsystem.h"

// VLeyLineSubsystem  -  queried for zone Nullrift corruption level (Kenai flicker).
#include "World/VLeyLineSubsystem.h"

// VDungeonZone  -  scanned to find which zone the pet is currently inside.
#include "World/VDungeonZone.h"

// VGameConstants  -  PetMoveSpeed, PetIdleTimeoutSeconds, PetTeleportDistanceThreshold, etc.
#include "VGameConstants.h"

// PaperFlipbookComponent — used for the 2D sprite flipbook visual.
#include "PaperFlipbookComponent.h"

// UE5 components and helpers.
#include "NiagaraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"    // TActorIterator
#include "Math/UnrealMathUtility.h"

DEFINE_LOG_CATEGORY_STATIC(LogPetCompanion, Log, All);


// =============================================================================
// CONSTRUCTION
// =============================================================================

AVPetCompanionActor::AVPetCompanionActor()
{
    // Pets tick every frame to drive follow movement, state machine, and Nullrift visual.
    PrimaryActorTick.bCanEverTick = true;

    // ─── Root component  -  no collision on root itself ───────────────────────
    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    // ─── Sprite flipbook (Paper2D HD-2D) ────────────────────────────────────
    // Blueprint's OnPetInitialized sets the actual flipbook asset from PetData.
    SpriteComponent = CreateDefaultSubobject<UPaperFlipbookComponent>(TEXT("SpriteComponent"));
    SpriteComponent->SetupAttachment(RootScene);

    // ─── Particle component ──────────────────────────────────────────────────
    // NULL at construction  -  created conditionally in InitializeFromData()
    // only if PetData->TrailParticleSystem is set.
    ParticleComponent = nullptr;

    // ─── Interaction sphere (future "pet" button prompt) ─────────────────────
    // Stub for Phase 59 Blueprint hookup. 80 cm radius is a comfortable
    // press-distance for the player to trigger a "pet" interaction prompt.
    InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
    InteractionSphere->SetupAttachment(RootScene);
    InteractionSphere->InitSphereRadius(80.0f);
    InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void AVPetCompanionActor::BeginPlay()
{
    Super::BeginPlay();

    // Cache the protagonist reference so TickFollowMovement and TickStateMachine
    // can query its location without going through GetFirstPlayerController every frame.
    UWorld* World = GetWorld();
    if (World)
    {
        APlayerController* PC = World->GetFirstPlayerController();
        if (PC)
        {
            CachedProtagonist = Cast<AVProtagonist>(PC->GetPawn());
        }
    }

    if (!CachedProtagonist.IsValid())
    {
        // Normal during early level loading  -  InitializeFromData handles the
        // state transition to Following once it's called post-spawn.
        UE_LOG(LogPetCompanion, Warning,
            TEXT("AVPetCompanionActor '%s': Protagonist pawn not found in BeginPlay. "
                 "State will remain Inactive until InitializeFromData() is called."),
            *GetName());
    }
}

void AVPetCompanionActor::InitializeFromData(UVPetData* InPetData, EVTrailSlot InTrailSlot)
{
    if (!InPetData)
    {
        UE_LOG(LogPetCompanion, Error,
            TEXT("AVPetCompanionActor '%s': InitializeFromData called with null PetData. "
                 "Actor will remain Inactive. Check VPetFollowerSubsystem::SpawnPetActor()."),
            *GetName());
        return;
    }

    // Step 1  -  Cache pet configuration and trail slot assignment.
    PetData     = InPetData;
    MyTrailSlot = InTrailSlot;

    // Re-cache protagonist in case BeginPlay ran before the pawn was ready.
    if (!CachedProtagonist.IsValid())
    {
        UWorld* World = GetWorld();
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        if (PC)
        {
            CachedProtagonist = Cast<AVProtagonist>(PC->GetPawn());
        }
    }

    // Step 2  -  Transition to Following if protagonist is present.
    if (CachedProtagonist.IsValid())
    {
        CurrentState = EVPetState::Following;

        // Seed LastProtagonistLocation so the first IsProtagonistMoving() call
        // compares against a valid position instead of ZeroVector.
        LastProtagonistLocation = CachedProtagonist->GetActorLocation();
    }

    // Conditionally create the Niagara particle component from the pet's data asset.
    // Not all pets have a particle effect (null TrailParticleSystem = no component).
    if (InPetData->TrailParticleSystem && !ParticleComponent)
    {
        ParticleComponent = NewObject<UNiagaraComponent>(this, UNiagaraComponent::StaticClass(),
                                                        TEXT("ParticleComponent"));
        ParticleComponent->SetAsset(InPetData->TrailParticleSystem);
        ParticleComponent->AttachToComponent(RootScene,
                                             FAttachmentTransformRules::KeepRelativeTransform);
        ParticleComponent->RegisterComponent();
    }

    // Step 3  -  Fire the Blueprint hook for visual setup (flipbook, DMI, particle color).
    OnPetInitialized(InPetData);

    UE_LOG(LogPetCompanion, Log,
        TEXT("AVPetCompanionActor: Initialized '%s' in trail slot %d. State: %s."),
        *InPetData->PetID.ToString(),
        static_cast<int32>(InTrailSlot),
        (CurrentState == EVPetState::Following) ? TEXT("Following") : TEXT("Inactive"));
}


// =============================================================================
// TICK
// =============================================================================

void AVPetCompanionActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // No-op until InitializeFromData() assigns a valid PetData asset.
    if (!PetData)
    {
        return;
    }

    // Drive the three core per-frame systems in order:
    //   1. Movement first  -  places the actor at its trail target for this frame.
    //   2. State machine after  -  reads whether the protagonist is moving to decide
    //      whether to sit down or stand up. Reads position after movement is applied.
    //   3. Visual last  -  reads CurrentState and zone data (no ordering dependency).
    TickFollowMovement(DeltaTime);
    TickStateMachine(DeltaTime);
    TickNullriftVisual();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void AVPetCompanionActor::TickFollowMovement(float DeltaTime)
{
    // Pets only move when in the Following state.
    // In Idle, the pet has sat down and stays put until the protagonist moves.
    if (CurrentState != EVPetState::Following)
    {
        return;
    }

    // Acquire the shared breadcrumb trail subsystem.
    UVOverworldFollowSubsystem* Trail = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
        : nullptr;

    if (!Trail)
    {
        UE_LOG(LogPetCompanion, Warning,
            TEXT("AVPetCompanionActor '%s': VOverworldFollowSubsystem not found. "
                 "Cannot follow trail this frame."),
            *GetName());
        return;
    }

    // Don't read the trail until the history is deep enough for this slot.
    // IsSlotReady returns false for the first ~2.75s after level load for PetSlot0
    // and ~3.7s for PetSlot1  -  this is expected and normal.
    if (!Trail->IsSlotReady(MyTrailSlot))
    {
        return;
    }

    // Target position = the breadcrumb trail position + this pet's personal follow offset.
    // The trail provides the per-slot lateral spread automatically; FollowOffset
    // is an additional fine-tune per species (Kenai slightly right, Diesel slightly left).
    const FVector TrailTarget = Trail->GetTrailPosition(MyTrailSlot);
    const FVector TargetPos   = TrailTarget + PetData->FollowOffset;

    const FVector CurrentPos = GetActorLocation();
    const float   Distance   = FVector::Dist(CurrentPos, TargetPos);

    // If the pet is more than PetTeleportDistanceThreshold behind (e.g. fell into
    // geometry or missed several frames), snap it to the protagonist to recover.
    if (Distance > ValdruunConstants::PetTeleportDistanceThreshold)
    {
        TeleportToProtagonist();
        return;
    }

    // Smooth interpolation toward the trail target.
    // PetMoveSpeed (220 cm/s) divided by 100 gives the VInterpTo speed parameter  - 
    // this controls how fast the pet closes the distance each frame.
    // Result: the pet smoothly trails behind without CharacterMovementComponent overhead.
    const FVector NewPos = FMath::VInterpTo(
        CurrentPos,
        TargetPos,
        DeltaTime,
        ValdruunConstants::PetMoveSpeed / 100.0f
    );

    SetActorLocation(NewPos);
}

void AVPetCompanionActor::TickStateMachine(float DeltaTime)
{
    // Re-cache protagonist if the weak pointer was invalidated (level transition).
    if (!CachedProtagonist.IsValid())
    {
        UWorld* World = GetWorld();
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        if (PC)
        {
            CachedProtagonist = Cast<AVProtagonist>(PC->GetPawn());
        }

        if (!CachedProtagonist.IsValid())
        {
            // Still not available  -  skip state evaluation this frame.
            return;
        }
    }

    // Evaluate whether the protagonist has moved a meaningful distance since last frame.
    const bool bMoving = IsProtagonistMoving();

    // Update the cached location AFTER the IsProtagonistMoving check so next
    // frame's delta is computed from this frame's position.
    LastProtagonistLocation = CachedProtagonist->GetActorLocation();

    if (bMoving)
    {
        // Protagonist is moving  -  reset the idle countdown.
        StationaryTimer = 0.0f;

        // If the pet was sitting (Idle), stand it back up.
        if (CurrentState == EVPetState::Idle)
        {
            CurrentState = EVPetState::Following;

            // Notify Blueprint to play the stand-up / walk-start animation.
            OnPetResumedFollowing();

            UE_LOG(LogPetCompanion, Verbose,
                TEXT("AVPetCompanionActor '%s': Resumed Following (protagonist moved)."),
                *GetName());
        }
    }
    else
    {
        // Protagonist is stationary  -  accumulate the idle timer.
        StationaryTimer += DeltaTime;

        // Once the timeout is reached, transition from Following → Idle.
        if (StationaryTimer >= ValdruunConstants::PetIdleTimeoutSeconds
            && CurrentState == EVPetState::Following)
        {
            CurrentState = EVPetState::Idle;

            // Notify Blueprint to play the sit-down animation.
            OnPetEnteredIdle();

            UE_LOG(LogPetCompanion, Verbose,
                TEXT("AVPetCompanionActor '%s': Entered Idle (protagonist stationary for %.1fs)."),
                *GetName(), StationaryTimer);
        }
    }
}

void AVPetCompanionActor::TickNullriftVisual()
{
    // Only Kenai reacts visually to Nullrift  -  bFlickersNearNullrift is false for Diesel,
    // whose black body absorbs the effect. Skip entirely to avoid wasteful queries.
    if (!PetData || !PetData->bFlickersNearNullrift)
    {
        return;
    }

    // Find which dungeon zone this pet is currently inside by iterating placed
    // VDungeonZone actors and checking their bounding box.
    // Dungeon levels contain at most a handful of zones, so this scan is cheap.
    // Outside dungeon zones (overworld), CurrentZoneID remains NAME_None, which
    // GetZoneNullriftLevel returns as 0.0  -  no flicker in unregistered areas.
    FName CurrentZoneID = NAME_None;
    for (TActorIterator<AVDungeonZone> It(GetWorld()); It; ++It)
    {
        AVDungeonZone* Zone = *It;
        if (!Zone || !Zone->ZoneBoundingBox)
        {
            continue;
        }

        // FBoxSphereBounds::GetBox() returns the world-space axis-aligned bounding box.
        // This is accurate for a box component whose extent matches the zone's walkable area.
        const FBox ZoneBox = Zone->ZoneBoundingBox->Bounds.GetBox();
        if (ZoneBox.IsInsideOrOn(GetActorLocation()))
        {
            CurrentZoneID = Zone->ZoneName;
            break;
        }
    }

    // Query the corruption level for the zone we're standing in.
    UVLeyLineSubsystem* LeyLine = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>()
        : nullptr;

    if (!LeyLine)
    {
        return;
    }

    const float NullriftLevel = LeyLine->GetZoneNullriftLevel(CurrentZoneID);

    // Below Stage 3 (< 0.75), Kenai is undisturbed  -  ensure full opacity.
    if (NullriftLevel < 0.75f)
    {
        if (SpriteComponent)
        {
            UMaterialInstanceDynamic* DMI =
                Cast<UMaterialInstanceDynamic>(SpriteComponent->GetMaterial(0));
            if (DMI)
            {
                DMI->SetScalarParameterValue(FName("Opacity"), 1.0f);
            }
        }
        return;
    }

    // Determine flicker amplitude by stage:
    //   Stage 3 (0.75–0.99): PetNullriftFlickerAmplitude = 0.35 (sprite fades to 65% opacity).
    //   Stage 4 (≥ 1.00):    amplitude × 2 = 0.70 (fades to 30% opacity  -  very uncomfortable).
    const float Amplitude = (NullriftLevel >= 1.0f)
        ? ValdruunConstants::PetNullriftFlickerAmplitude * 2.0f
        : ValdruunConstants::PetNullriftFlickerAmplitude;

    // Sine-wave flicker: oscillates Opacity between (1 - Amplitude) and 1.0.
    // FlickerSpeed controls how many radians of sine advance per second.
    // 4.0 rad/s ≈ 0.64 Hz (one full oscillation every ~1.57 seconds)  -  tuned to
    // feel "distorted" without being seizure-inducing.
    const float FlickerSpeed = 4.0f;
    const float Time         = GetWorld()->GetTimeSeconds();
    const float SineValue    = FMath::Sin(Time * FlickerSpeed);  // range: -1 to +1

    // Remap sine from -1..+1 → 0..1, then scale by amplitude.
    // Final opacity: 1.0 at sine peak (no flicker), (1 - Amplitude) at sine trough.
    const float Opacity = 1.0f - (Amplitude * (SineValue * 0.5f + 0.5f));

    if (SpriteComponent)
    {
        UMaterialInstanceDynamic* DMI =
            Cast<UMaterialInstanceDynamic>(SpriteComponent->GetMaterial(0));

        if (DMI)
        {
            DMI->SetScalarParameterValue(FName("Opacity"), Opacity);
        }
        // If DMI is null, Blueprint hasn't set up the dynamic material instance yet.
        // This is expected for a frame or two after BeginPlay  -  silently skip.
    }
}

void AVPetCompanionActor::TeleportToProtagonist()
{
    if (!CachedProtagonist.IsValid())
    {
        UE_LOG(LogPetCompanion, Warning,
            TEXT("AVPetCompanionActor '%s': TeleportToProtagonist called but protagonist "
                 "is not valid. Cannot teleport."),
            *GetName());
        return;
    }

    const FVector ProtagLoc = CachedProtagonist->GetActorLocation();
    SetActorLocation(ProtagLoc);

    // Log a warning so designers can identify geometry that traps the pet.
    // In practice this should never fire during normal play  -  it indicates a
    // level section too narrow for the pet to follow through.
    UE_LOG(LogPetCompanion, Warning,
        TEXT("AVPetCompanionActor '%s': Teleported to protagonist at %s  -  pet fell more "
             "than %.0f cm behind. Check for geometry traps near this location."),
        *GetName(),
        *ProtagLoc.ToString(),
        ValdruunConstants::PetTeleportDistanceThreshold);
}

bool AVPetCompanionActor::IsProtagonistMoving() const
{
    if (!CachedProtagonist.IsValid())
    {
        return false;
    }

    // Compare the protagonist's current position against the position stored from
    // the previous frame. "Meaningful" movement is defined as more than
    // CompanionFollowAcceptanceRadius (60 cm)  -  small jitter from physics settling
    // doesn't count as movement and doesn't reset the idle timer.
    const FVector CurrentLoc = CachedProtagonist->GetActorLocation();
    const float   MoveDelta  = FVector::Dist2D(CurrentLoc, LastProtagonistLocation);

    return MoveDelta > ValdruunConstants::CompanionFollowAcceptanceRadius;
}
