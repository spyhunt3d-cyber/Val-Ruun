#include "VOverworldFollowSubsystem.h"

// Protagonist  -  we cast the player pawn to this to cache it.
#include "Characters/VProtagonist.h"

// VCompanion  -  for scanning active companion actors in the world.
#include "Characters/VCompanion.h"

// VPetCompanionActor  -  for scanning active pet actors in the world.
#include "Pets/VPetCompanionActor.h"

// VCompanionManager  -  to query the active party when refreshing companion slots.
#include "Companions/VCompanionManager.h"

// VPetFollowerSubsystem  -  to query spawned pet actors when refreshing pet slots.
#include "Pets/VPetFollowerSubsystem.h"

// VGameConstants  -  for MaxHistorySize calculation and slot spacing constants.
#include "VGameConstants.h"

// UE5 helpers for world access and player controller.
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"    // TActorIterator

DEFINE_LOG_CATEGORY_STATIC(LogOverworldTrail, Log, All);


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVOverworldFollowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Pre-size the history array to avoid repeated reallocation at runtime.
    // MaxHistorySize is set based on PartyTrailHistorySeconds × 60fps.
    MaxHistorySize = FMath::RoundToInt(ValdruunConstants::PartyTrailHistorySeconds * 60.0f);
    PositionHistory.Reserve(MaxHistorySize + 1);

    // Clear slot assignments  -  no followers are wired up at init time.
    CompanionSlots[0].Reset();
    CompanionSlots[1].Reset();
    CompanionSlots[2].Reset();
    PetSlots[0].Reset();
    PetSlots[1].Reset();

    UE_LOG(LogOverworldTrail, Log,
        TEXT("UVOverworldFollowSubsystem: Initialized. Trail buffer capacity: %d positions (%.1fs at 60fps)."),
        MaxHistorySize, ValdruunConstants::PartyTrailHistorySeconds);
}

void UVOverworldFollowSubsystem::Deinitialize()
{
    PositionHistory.Empty();
    CompanionSlots[0].Reset();
    CompanionSlots[1].Reset();
    CompanionSlots[2].Reset();
    PetSlots[0].Reset();
    PetSlots[1].Reset();

    Super::Deinitialize();
}


// =============================================================================
// TRAIL MANAGEMENT
// =============================================================================

void UVOverworldFollowSubsystem::UpdateTrail()
{
    // Re-cache protagonist if needed (level transitions invalidate the weak ptr).
    if (!CachedProtagonist.IsValid())
    {
        UWorld* World = GetWorld();
        if (!World) return;

        APlayerController* PC = World->GetFirstPlayerController();
        if (!PC) return;

        CachedProtagonist = Cast<AVProtagonist>(PC->GetPawn());

        if (!CachedProtagonist.IsValid())
        {
            // Protagonist pawn not yet available  -  normal during loading.
            return;
        }
    }

    // Push the protagonist's current location to the front of the history buffer.
    // This makes index 0 always "the protagonist's position THIS frame."
    const FVector CurrentLocation = CachedProtagonist->GetActorLocation();
    PositionHistory.Insert(CurrentLocation, 0);

    // Keep the buffer from growing beyond its cap.
    if (PositionHistory.Num() > MaxHistorySize)
    {
        PositionHistory.RemoveAt(PositionHistory.Num() - 1);
    }
}

FVector UVOverworldFollowSubsystem::GetTrailPosition(EVTrailSlot Slot,
                                                      float LateralOffsetOverride) const
{
    // Guard  -  empty history means we cannot serve a valid position.
    if (PositionHistory.Num() == 0)
    {
        return FVector::ZeroVector;
    }

    // Determine the target history index for this slot.
    const int32 TargetIndex = GetBreadcrumbIndexForSlot(Slot);

    // Clamp to the valid range  -  during the first few seconds after level load
    // the history may not yet be deep enough to reach all slots.
    const int32 ClampedIndex = FMath::Min(TargetIndex, PositionHistory.Num() - 1);

    // Start with the sampled position.
    FVector Result = PositionHistory[ClampedIndex];

    // Apply lateral offset  -  perpendicular to the direction of movement at this
    // history point, so followers spread out naturally on straight paths and curves.
    const float LateralAmount = (LateralOffsetOverride != 0.0f)
        ? LateralOffsetOverride
        : GetDefaultLateralOffsetForSlot(Slot);

    if (!FMath::IsNearlyZero(LateralAmount))
    {
        Result += ComputeLateralOffset(ClampedIndex, LateralAmount);
    }

    return Result;
}

int32 UVOverworldFollowSubsystem::GetHistoryLength() const
{
    return PositionHistory.Num();
}

bool UVOverworldFollowSubsystem::IsSlotReady(EVTrailSlot Slot) const
{
    // The slot is ready once the history buffer is deep enough to serve its index.
    const int32 RequiredDepth = GetBreadcrumbIndexForSlot(Slot) + 1;
    return PositionHistory.Num() >= RequiredDepth;
}

void UVOverworldFollowSubsystem::ClearHistory()
{
    PositionHistory.Empty();

    UE_LOG(LogOverworldTrail, Log,
        TEXT("UVOverworldFollowSubsystem: Trail history cleared (combat/level transition)."));
}


// =============================================================================
// SLOT ASSIGNMENT
// =============================================================================

void UVOverworldFollowSubsystem::RefreshCompanionSlots()
{
    // Clear existing slot assignments first.
    CompanionSlots[0].Reset();
    CompanionSlots[1].Reset();
    CompanionSlots[2].Reset();

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogOverworldTrail, Warning,
            TEXT("UVOverworldFollowSubsystem::RefreshCompanionSlots  -  World is null."));
        return;
    }

    // Get the current active party order from VCompanionManager.
    // The party order (slot 0 / 1 / 2) is determined by the order companions are in
    // the ActiveParty array.
    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (!CompMgr)
    {
        UE_LOG(LogOverworldTrail, Warning,
            TEXT("UVOverworldFollowSubsystem::RefreshCompanionSlots  -  VCompanionManager not found."));
        return;
    }

    TArray<FName> ActiveParty = CompMgr->GetActiveParty();

    // For each companion in the active party (max 3), find the corresponding world actor.
    int32 SlotsFilled = 0;
    for (const FName& CompanionID : ActiveParty)
    {
        if (SlotsFilled >= 3)
        {
            break;
        }

        // Scan companion actors in the world to find the one with this CompanionID.
        for (TActorIterator<AVCompanion> It(World); It; ++It)
        {
            AVCompanion* Companion = *It;
            if (Companion && Companion->CompanionID == CompanionID)
            {
                CompanionSlots[SlotsFilled] = Companion;
                SlotsFilled++;
                break;
            }
        }
    }

    UE_LOG(LogOverworldTrail, Log,
        TEXT("UVOverworldFollowSubsystem::RefreshCompanionSlots  -  %d companion(s) assigned to trail."),
        SlotsFilled);
}

void UVOverworldFollowSubsystem::RefreshPetSlots()
{
    // Clear existing pet slot assignments first.
    PetSlots[0].Reset();
    PetSlots[1].Reset();

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogOverworldTrail, Warning,
            TEXT("UVOverworldFollowSubsystem::RefreshPetSlots  -  World is null."));
        return;
    }

    // Assign spawned pet actors to slots by iterating the world's pet actors.
    // PetSlot0 = the first spawned active pet, PetSlot1 = the second.
    // VPetFollowerSubsystem ensures at most 2 are active at once.
    int32 SlotsFilled = 0;
    for (TActorIterator<AVPetCompanionActor> It(World); It; ++It)
    {
        AVPetCompanionActor* Pet = *It;
        if (Pet && SlotsFilled < 2)
        {
            PetSlots[SlotsFilled] = Pet;
            SlotsFilled++;
        }
    }

    UE_LOG(LogOverworldTrail, Log,
        TEXT("UVOverworldFollowSubsystem::RefreshPetSlots  -  %d pet(s) assigned to trail."),
        SlotsFilled);
}

AVCompanion* UVOverworldFollowSubsystem::GetCompanionInSlot(EVTrailSlot Slot) const
{
    if (Slot == EVTrailSlot::CompanionSlot0)
    {
        return CompanionSlots[0].Get();
    }
    if (Slot == EVTrailSlot::CompanionSlot1)
    {
        return CompanionSlots[1].Get();
    }
    if (Slot == EVTrailSlot::CompanionSlot2)
    {
        return CompanionSlots[2].Get();
    }

    UE_LOG(LogOverworldTrail, Warning,
        TEXT("UVOverworldFollowSubsystem::GetCompanionInSlot  -  Slot %d is not a companion slot."),
        static_cast<int32>(Slot));
    return nullptr;
}

AVPetCompanionActor* UVOverworldFollowSubsystem::GetPetInSlot(EVTrailSlot Slot) const
{
    if (Slot == EVTrailSlot::PetSlot0)
    {
        return PetSlots[0].Get();
    }
    if (Slot == EVTrailSlot::PetSlot1)
    {
        return PetSlots[1].Get();
    }

    UE_LOG(LogOverworldTrail, Warning,
        TEXT("UVOverworldFollowSubsystem::GetPetInSlot  -  Slot %d is not a pet slot."),
        static_cast<int32>(Slot));
    return nullptr;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

int32 UVOverworldFollowSubsystem::GetBreadcrumbIndexForSlot(EVTrailSlot Slot) const
{
    // Each slot reads progressively deeper into the history buffer.
    // Index = (ordinal + 1) × spacing.
    // This ensures each follower lags by exactly one extra spacing unit behind the previous.
    const int32 Ordinal = static_cast<int32>(Slot);
    return (Ordinal + 1) * ValdruunConstants::TrailSlotIndexSpacing;
}

float UVOverworldFollowSubsystem::GetDefaultLateralOffsetForSlot(EVTrailSlot Slot) const
{
    // These values spread followers out so they form a natural loose grouping
    // rather than a single-file line. Values are in cm (UE default distance unit).
    switch (Slot)
    {
    case EVTrailSlot::CompanionSlot0: return ValdruunConstants::CompanionSlot0LateralOffset;
    case EVTrailSlot::CompanionSlot1: return ValdruunConstants::CompanionSlot1LateralOffset;
    case EVTrailSlot::CompanionSlot2: return ValdruunConstants::CompanionSlot2LateralOffset;
    case EVTrailSlot::PetSlot0:       return ValdruunConstants::PetSlot0LateralOffset;
    case EVTrailSlot::PetSlot1:       return ValdruunConstants::PetSlot1LateralOffset;
    default:
        return 0.0f;
    }
}

FVector UVOverworldFollowSubsystem::ComputeLateralOffset(int32 HistoryIndex, float LateralAmount) const
{
    // We need at least two positions to determine a movement direction.
    if (HistoryIndex + 1 >= PositionHistory.Num() || PositionHistory.Num() < 2)
    {
        return FVector::ZeroVector;
    }

    // Movement direction at this history index is from the older position to the newer one.
    // PositionHistory[0] = newest, PositionHistory[N] = oldest.
    // So at index I, the direction is from PositionHistory[I+1] → PositionHistory[I].
    const FVector Older = PositionHistory[HistoryIndex + 1];
    const FVector Newer = PositionHistory[HistoryIndex];
    const FVector Direction = (Newer - Older).GetSafeNormal2D();

    // Guard: if the player hasn't moved (identical positions), skip lateral offset.
    if (Direction.IsNearlyZero())
    {
        return FVector::ZeroVector;
    }

    // Cross the movement direction with the world up vector to get the right-perpendicular.
    // FVector(0,0,1) cross Direction gives the vector pointing to the right of motion.
    const FVector WorldUp = FVector::UpVector;
    const FVector RightOfMovement = FVector::CrossProduct(WorldUp, Direction).GetSafeNormal();

    // Scale the perpendicular vector by the requested lateral amount.
    // Positive LateralAmount → right of direction.
    // Negative LateralAmount → left of direction.
    return RightOfMovement * LateralAmount;
}
