# Val'Ruun — Overworld Party Trail System
## Phase 15B Engineering Specification

**Depends on:** Phase 15 (VPetCompanionActor, VPetFollowerSubsystem, VPetData)
**Amends:** VCompanion.h/.cpp (Phase 7 Architecture Fix)
**New files:** VOverworldFollowSubsystem.h/.cpp

---

## What This Phase Adds

A single shared breadcrumb trail drives all overworld followers behind the protagonist.
Both active party companions and both cosmetic pets follow in a fixed slot order,
path-accurate around corners, with no NavMesh dependency.

Full trail order (front to back):

```
[Protagonist]
     ↓  ~55 steps back
[Companion Slot 0]   — left side offset    — whichever companion is in ActiveParty[0]
     ↓  ~55 more steps back
[Companion Slot 1]   — right side offset   — whichever companion is in ActiveParty[1]
     ↓  ~50 more steps back
[Pet Slot 0]         — slight right        — Kenai (if unlocked & active)
     ↓  ~50 more steps back
[Pet Slot 1]         — slight left         — Diesel (if unlocked & active)
```

Slots with no occupant are skipped — the trail compresses.
If only 1 companion is present, Pet Slot 0 starts at index 110 (not 165).
Slot gap constants live in VGameConstants.h. No magic numbers in actor code.

Both pets can be active at the same time. Kenai + Diesel simultaneously is
the intended default after Chapter 6.

---

## Why Breadcrumb Replaces VCompanion's Current Follow

VCompanion.cpp currently uses:
```
AddMovementInput toward ProtagonistLocation + FollowOffset
```

This is a straight-line move toward a fixed offset from the player's current position.
Problems:
- Companion cuts across corners instead of following the walked path
- No coordination with pets — companions and pets would overlap or collide visually
- Each follower calculates its target independently — no trail formation

The breadcrumb system fixes all three: every follower targets a position in the same
history buffer, so they walk the exact path the protagonist walked, spaced in slots.

---

## VGameConstants.h Additions

**Append to existing VGameConstants.h — DO NOT recreate.**

```cpp
// --- OVERWORLD PARTY TRAIL CONSTANTS (Phase 15B) ---

// How many seconds of protagonist position history to store.
// 60fps × 5 seconds = 300 entries — enough for 4 followers with spacing.
static constexpr float PartyTrailHistorySeconds = 5.0f;

// Breadcrumb index spacing between each trail slot.
// At 60fps, index 55 = ~0.9 seconds back = roughly 165 UE units at walking speed.
// This controls how "spread out" the party appears.
static constexpr int32 TrailSlotIndexSpacing = 55;

// The breadcrumb index each slot targets:
//   Companion Slot 0: TrailSlotIndexSpacing × 1 = 55
//   Companion Slot 1: TrailSlotIndexSpacing × 2 = 110
//   Pet Slot 0:       TrailSlotIndexSpacing × 3 = 165
//   Pet Slot 1:       TrailSlotIndexSpacing × 4 = 220
// These are computed at runtime — not hardcoded in actors.

// Lateral (side) offset in UE units applied to each slot so followers
// don't perfectly overlap each other in the trail.
// Negative = player's left side. Positive = player's right side.
static constexpr float CompanionSlot0LateralOffset = -55.0f;  // Left
static constexpr float CompanionSlot1LateralOffset =  55.0f;  // Right
static constexpr float PetSlot0LateralOffset        =  35.0f;  // Slight right
static constexpr float PetSlot1LateralOffset        = -35.0f;  // Slight left

// Companion follow movement speed via CharacterMovementComponent (UE units/sec).
// Replaces VCompanion's hardcoded FollowSpeed (300). Now lives here.
static constexpr float CompanionOverworldFollowSpeed = 310.0f;

// Dead zone radius: companion won't move if already within this distance of target.
// Replaces VCompanion's hardcoded FollowAcceptanceRadius (50).
static constexpr float CompanionFollowAcceptanceRadius = 60.0f;

// Pet overworld movement speed (UE units/sec). From Phase 15, preserved here.
static constexpr float PetMoveSpeed = 220.0f;

// Seconds stationary before pet enters Idle (sit). From Phase 15, preserved here.
static constexpr float PetIdleTimeoutSeconds = 4.0f;

// Distance threshold before a pet teleports to the player.
static constexpr float PetTeleportDistanceThreshold = 1200.0f;

// Same threshold for companions — farther because they have movement components.
static constexpr float CompanionTeleportDistanceThreshold = 1800.0f;
```

---

## New File: VOverworldFollowSubsystem

**File:** `Source/Val'Ruun/World/VOverworldFollowSubsystem.h/.cpp`
**Inherits:** UGameInstanceSubsystem
**Purpose:** Owns the shared protagonist position history.
Provides `GetTrailPosition(int32 SlotIndex, float LateralOffset)` to all followers.
Also owns the slot assignment table so each follower knows which slot it occupies.

### Header

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VOverworldFollowSubsystem.generated.h"

class AVProtagonist;
class AVPetCompanionActor;
class AVCompanion;

/**
 * Trail slot assignment — identifies which slot in the party trail a follower occupies.
 * Slot order determines breadcrumb index and lateral offset.
 *
 *   Slot 0 = Companion closest to protagonist (ActiveParty[0])
 *   Slot 1 = Companion second (ActiveParty[1])
 *   Slot 2 = Pet closest (Kenai if both active, or whichever pet is Slot 0)
 *   Slot 3 = Pet second (Diesel)
 */
UENUM(BlueprintType)
enum class EVTrailSlot : uint8
{
    CompanionSlot0  UMETA(DisplayName = "Companion Slot 0"),
    CompanionSlot1  UMETA(DisplayName = "Companion Slot 1"),
    PetSlot0        UMETA(DisplayName = "Pet Slot 0"),
    PetSlot1        UMETA(DisplayName = "Pet Slot 1")
};

/**
 * UVOverworldFollowSubsystem
 *
 * Maintains a circular buffer of the protagonist's world positions,
 * updated every tick. All overworld followers query this subsystem
 * to get their target position instead of tracking position independently.
 *
 * Why one shared buffer:
 *   - All followers walk the SAME path the player walked (accurate around corners)
 *   - Slot spacing is enforced here — followers can't accidentally bunch up
 *   - If the protagonist doesn't exist (menu, cutscene), all followers get a safe fallback
 *
 * This subsystem does NOT move followers — it only supplies target positions.
 * VCompanion.cpp and VPetCompanionActor.cpp call GetTrailPosition() in their Ticks.
 */
UCLASS()
class VALDRUUN_API UVOverworldFollowSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    // Called every tick by the level (via VGameFlowManager or a Tick-enabled actor).
    // Pushes the current protagonist position into the history buffer.
    // Must be called BEFORE any follower queries GetTrailPosition this frame.
    UFUNCTION(BlueprintCallable, Category = "OverworldTrail")
    void UpdateTrail();

    // Returns the world position a follower in the given slot should target this frame.
    // LateralOffsetOverride: pass 0.0f to use the default constant for the slot.
    //   Pass a custom value only in special cases (e.g. a cutscene override).
    // Returns protagonist's current position if history is too short (safe startup fallback).
    UFUNCTION(BlueprintPure, Category = "OverworldTrail")
    FVector GetTrailPosition(EVTrailSlot Slot, float LateralOffsetOverride = 0.0f) const;

    // How many positions are currently stored. Ramps up from 0 at game start.
    UFUNCTION(BlueprintPure, Category = "OverworldTrail")
    int32 GetHistoryLength() const { return PositionHistory.Num(); }

    // Returns true if the history buffer has enough entries for the given slot.
    // Followers should skip movement if this returns false (avoids snapping on level load).
    UFUNCTION(BlueprintPure, Category = "OverworldTrail")
    bool IsSlotReady(EVTrailSlot Slot) const;

    // Clears the entire position history.
    // Call this on level transition before SpawnActivePets / SpawnCompanionFollowers.
    // Prevents followers from teleporting to stale positions from the previous level.
    UFUNCTION(BlueprintCallable, Category = "OverworldTrail")
    void ClearHistory();

    // Returns the companion actor currently occupying this slot, or nullptr.
    UFUNCTION(BlueprintPure, Category = "OverworldTrail")
    AVCompanion* GetCompanionInSlot(EVTrailSlot Slot) const;

    // Returns the pet actor currently occupying this slot, or nullptr.
    UFUNCTION(BlueprintPure, Category = "OverworldTrail")
    AVPetCompanionActor* GetPetInSlot(EVTrailSlot Slot) const;

    // Called by VCompanionManager when the active party changes.
    // Reassigns companion slots 0 and 1.
    UFUNCTION(BlueprintCallable, Category = "OverworldTrail")
    void RefreshCompanionSlots();

    // Called by VPetFollowerSubsystem when a pet is spawned or despawned.
    // Reassigns pet slots 0 and 1.
    UFUNCTION(BlueprintCallable, Category = "OverworldTrail")
    void RefreshPetSlots();

private:

    // The position history buffer — protagonist's world locations, newest at index 0.
    // Max size: PartyTrailHistorySeconds × 60 (approx)
    TArray<FVector> PositionHistory;

    // Maximum number of entries to store.
    // Set in Initialize() from PartyTrailHistorySeconds constant.
    int32 MaxHistorySize = 300;

    // Cached weak pointer to the protagonist actor.
    TWeakObjectPtr<AVProtagonist> CachedProtagonist;

    // Slot → Companion actor mapping (max 3 companion slots)
    TWeakObjectPtr<AVCompanion> CompanionSlots[3]; // Index 0, 1, and 2

    // Slot → Pet actor mapping (max 2 pet slots)
    TWeakObjectPtr<AVPetCompanionActor> PetSlots[2]; // Index 0 and 1

    // Converts a slot enum to the target breadcrumb index in PositionHistory.
    // CompanionSlot0 → TrailSlotIndexSpacing × 1
    // CompanionSlot1 → TrailSlotIndexSpacing × 2
    // PetSlot0       → TrailSlotIndexSpacing × 3
    // PetSlot1       → TrailSlotIndexSpacing × 4
    int32 GetBreadcrumbIndexForSlot(EVTrailSlot Slot) const;

    // Returns the default lateral offset constant for a given slot.
    float GetDefaultLateralOffsetForSlot(EVTrailSlot Slot) const;

    // Computes the lateral offset direction based on the protagonist's
    // forward vector at the target breadcrumb position.
    // Used to offset followers left/right of the trail line.
    FVector ComputeLateralOffset(int32 HistoryIndex, float LateralAmount) const;
};
```

### Implementation Notes (cpp)

**Initialize:**
- Set `MaxHistorySize = FMath::RoundToInt(PartyTrailHistorySeconds * 60.0f)` — 300 entries.
- `PositionHistory.Reserve(MaxHistorySize)`.
- Log: `UE_LOG(LogTemp, Log, TEXT("VOverworldFollowSubsystem initialized. Max history: %d entries."), MaxHistorySize)`

**UpdateTrail:**
- If `CachedProtagonist` is invalid, attempt to find it via `GetWorld()->GetFirstPlayerController()->GetPawn()`. Cast to AVProtagonist.
- If still not found: log once (not every frame — use a bool guard `bLoggedMissingProtagonist`), return early.
- Push `CachedProtagonist->GetActorLocation()` to front of `PositionHistory` (index 0 = newest).
- If `PositionHistory.Num() > MaxHistorySize`: remove the last entry.

**GetTrailPosition:**
- Compute `TargetIndex = GetBreadcrumbIndexForSlot(Slot)`.
- Clamp: `TargetIndex = FMath::Min(TargetIndex, PositionHistory.Num() - 1)`.
- If `PositionHistory.IsEmpty()`: return protagonist's current location if valid, else FVector::ZeroVector.
- `BasePosition = PositionHistory[TargetIndex]`.
- `UsedOffset = (LateralOffsetOverride != 0.0f) ? LateralOffsetOverride : GetDefaultLateralOffsetForSlot(Slot)`.
- Return `BasePosition + ComputeLateralOffset(TargetIndex, UsedOffset)`.

**ComputeLateralOffset:**
- Get the forward direction at `PositionHistory[HistoryIndex]` by looking at the delta between `PositionHistory[HistoryIndex]` and `PositionHistory[FMath::Max(HistoryIndex - 1, 0)]`.
- Cross with world up vector to get "right" direction.
- Return `RightVector * LateralAmount`.
- If the delta is near zero (protagonist was stationary at that history point): use the protagonist's current right vector as fallback.

**IsSlotReady:**
- Return `PositionHistory.Num() >= GetBreadcrumbIndexForSlot(Slot)`.

**ClearHistory:**
- `PositionHistory.Empty()`.
- Log: `UE_LOG(LogTemp, Log, TEXT("VOverworldFollowSubsystem: position history cleared."))`.

**RefreshCompanionSlots:**
- Get `UVCompanionManager` via GameInstance.
- `CompanionSlots[0]` = the AVCompanion actor for `CompanionManager->ActiveParty[0]` (if valid).
- `CompanionSlots[1]` = the AVCompanion actor for `CompanionManager->ActiveParty[1]` (if valid).
- Set null for empty slots.
- Log: `UE_LOG(LogTemp, Log, TEXT("Trail: Companion slots refreshed. Slot0=%s Slot1=%s"), ...)`.

**RefreshPetSlots:**
- Get `UVPetFollowerSubsystem` via GameInstance.
- Assign active pet actors to `PetSlots[0]` and `PetSlots[1]` in the order they appear in `VPetFollowerSubsystem::ActivePetIDs`.
- Kenai always gets PetSlot0 if active (she was unlocked first). Diesel always gets PetSlot1.
- This is determined by pet unlock order, not arbitrary: Kenai is Act 1, Diesel is Chapter 6.

---

## VCompanion.cpp — Tick Follow Update

**File:** `Source/Val'Ruun/Characters/VCompanion.h/.cpp`
**This is an AMENDMENT — do not recreate the file. Find the Tick function and replace the follow block only.**

### What changes in VCompanion.cpp

Find this block in the Tick function (the current direct-follow logic):
```cpp
// OLD follow logic — replace this entire block:
FVector TargetLocation = ProtagonistLocation + FollowOffset;
float DistanceToTarget = FVector::Dist(GetActorLocation(), TargetLocation);
if (DistanceToTarget > FollowAcceptanceRadius)
{
    FVector Direction = (TargetLocation - GetActorLocation()).GetSafeNormal();
    AddMovementInput(Direction, 1.0f);
}
```

Replace with:
```cpp
// NEW — breadcrumb trail follow via VOverworldFollowSubsystem
UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>();
if (!Trail)
{
    UE_LOG(LogTemp, Warning, TEXT("VCompanion %s: VOverworldFollowSubsystem not found. Follow skipped."),
        *CompanionID.ToString());
    return;
}

// Determine which trail slot this companion occupies.
// CompanionSlot0 = ActiveParty[0], CompanionSlot1 = ActiveParty[1].
EVTrailSlot MySlot = (Trail->GetCompanionInSlot(EVTrailSlot::CompanionSlot0) == this)
    ? EVTrailSlot::CompanionSlot0
    : EVTrailSlot::CompanionSlot1;

// Don't move until the history buffer has enough entries for this slot.
if (!Trail->IsSlotReady(MySlot))
{
    return;
}

FVector TargetPosition = Trail->GetTrailPosition(MySlot);
float DistanceToTarget = FVector::Dist(GetActorLocation(), TargetPosition);

// Dead zone: don't micro-correct tiny gaps.
if (DistanceToTarget > CompanionFollowAcceptanceRadius)
{
    // Teleport if massively out of range (e.g. after a cutscene warp).
    if (DistanceToTarget > CompanionTeleportDistanceThreshold)
    {
        SetActorLocation(TargetPosition);
        UE_LOG(LogTemp, Warning, TEXT("VCompanion %s teleported to trail (distance was %.0f)."),
            *CompanionID.ToString(), DistanceToTarget);
    }
    else
    {
        // Normal movement via CharacterMovementComponent.
        FVector Direction = (TargetPosition - GetActorLocation()).GetSafeNormal();
        GetCharacterMovement()->MaxWalkSpeed = CompanionOverworldFollowSpeed;
        AddMovementInput(Direction, 1.0f);
    }
}
```

### What changes in VCompanion.h

Remove these properties — they're now replaced by VGameConstants values:
```cpp
// DELETE these from VCompanion.h:
float FollowSpeed = 300.0f;               // Replaced by CompanionOverworldFollowSpeed
float FollowAcceptanceRadius = 50.0f;     // Replaced by CompanionFollowAcceptanceRadius
FVector FollowOffset;                     // Replaced by trail lateral offset in subsystem
```

Add this include at the top of VCompanion.cpp:
```cpp
#include "World/VOverworldFollowSubsystem.h"
#include "VGameConstants.h"
```

---

## VPetCompanionActor.cpp — Follow Update

**This is an AMENDMENT to Phase 15's VPetCompanionActor. Apply after Phase 15 is written.**

Replace the `PositionHistory` (private TArray) and `UpdatePositionHistory()` with calls to VOverworldFollowSubsystem.

### Remove from VPetCompanionActor:
```cpp
// DELETE these — the shared subsystem owns the history now:
TArray<FVector> PositionHistory;           // Remove private member
void UpdatePositionHistory(float DeltaTime); // Remove function declaration + definition
```

### Update TickFollowMovement in VPetCompanionActor.cpp:
```cpp
void AVPetCompanionActor::TickFollowMovement(float DeltaTime)
{
    // Pets use VOverworldFollowSubsystem for their target position,
    // same as companions. This ensures the full trail is path-accurate.
    UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>();
    if (!Trail)
    {
        UE_LOG(LogTemp, Warning, TEXT("Pet %s: VOverworldFollowSubsystem not found."),
            *PetData->PetID.ToString());
        return;
    }

    // Determine slot. Kenai = PetSlot0, Diesel = PetSlot1.
    EVTrailSlot MySlot = (Trail->GetPetInSlot(EVTrailSlot::PetSlot0) == this)
        ? EVTrailSlot::PetSlot0
        : EVTrailSlot::PetSlot1;

    if (!Trail->IsSlotReady(MySlot))
    {
        return; // History not long enough yet — wait silently.
    }

    FVector TargetPosition = Trail->GetTrailPosition(MySlot);

    // Teleport guard.
    float DistanceToProtagonist = FVector::Dist(GetActorLocation(),
        Trail->GetTrailPosition(EVTrailSlot::CompanionSlot0)); // rough proximity check
    if (FVector::Dist(GetActorLocation(), TargetPosition) > PetTeleportDistanceThreshold)
    {
        TeleportToProtagonist();
        return;
    }

    // Smooth movement (pets use SetActorLocation, not CharacterMovementComponent).
    FVector NewLocation = FMath::VInterpTo(
        GetActorLocation(),
        TargetPosition,
        DeltaTime,
        PetMoveSpeed / 100.0f
    );
    SetActorLocation(NewLocation);
}
```

### Remove from VPetCompanionActor.h the `PositionHistory` and `StationaryTimer` note update:
`StationaryTimer` stays — it tracks idle state based on whether the **protagonist** is moving,
which the pet still checks by comparing the current protagonist position to the last frame.
The pet can check IsProtagonistMoving() by comparing `Trail->GetTrailPosition(EVTrailSlot::CompanionSlot0)`
over two frames — if the Slot 0 position is not changing, the protagonist is stationary.

---

## VPetFollowerSubsystem.cpp — Slot Refresh Integration

**Amendment to Phase 15 VPetFollowerSubsystem.**

In `UnlockPet` and `SetPetActive`, after modifying `ActivePetIDs`, call:
```cpp
// Notify the trail system to reassign pet slots.
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->RefreshPetSlots();
}
```

In `SpawnActivePets`, after all actors are spawned, call:
```cpp
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->RefreshPetSlots();
}
```

---

## VCompanionManager.cpp — Slot Refresh Integration

**Amendment to Phase 7 VCompanionManager.**

Wherever `ActiveParty` is modified (SwapCompanion / SetActiveParty / party wipe on game over),
add at the end:
```cpp
// Notify the trail system to update companion slot assignments.
if (UGameInstance* GI = GetGameInstance())
{
    if (UVOverworldFollowSubsystem* Trail = GI->GetSubsystem<UVOverworldFollowSubsystem>())
    {
        Trail->RefreshCompanionSlots();
    }
}
```

---

## VGameFlowManager.cpp — Trail Integration

**Amendment to Phase 11 VGameFlowManager.**

### Pre-combat hook (when TransitionToState(Combat) is called):
```cpp
// Suspend trail updates and despawn followers during combat.
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->ClearHistory();
}
if (UVPetFollowerSubsystem* Pets = GetGameInstance()->GetSubsystem<UVPetFollowerSubsystem>())
{
    Pets->DespawnAllPets();
}
// Companion actors are hidden by setting their mode to Combat via VCompanion::SetCompanionMode()
// (already handled in Phase 7 — no new code needed here for companions)
```

### Post-combat hook (when TransitionToState(Exploring) after Combat):
```cpp
// Resume trail after combat.
if (UVPetFollowerSubsystem* Pets = GetGameInstance()->GetSubsystem<UVPetFollowerSubsystem>())
{
    Pets->SpawnActivePets();
}
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->RefreshPetSlots();
    Trail->RefreshCompanionSlots();
}
// Trail history will refill naturally — IsSlotReady() prevents snapping
// while the buffer ramps up over the first ~3 seconds.
```

### Level transition hook (before loading new level):
```cpp
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->ClearHistory(); // Wipe stale positions from previous level.
}
if (UVPetFollowerSubsystem* Pets = GetGameInstance()->GetSubsystem<UVPetFollowerSubsystem>())
{
    Pets->DespawnAllPets();
}
```

### Level ready hook (after new level is loaded and protagonist is valid):
```cpp
if (UVPetFollowerSubsystem* Pets = GetGameInstance()->GetSubsystem<UVPetFollowerSubsystem>())
{
    Pets->SpawnActivePets();
}
if (UVOverworldFollowSubsystem* Trail = GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>())
{
    Trail->RefreshPetSlots();
    Trail->RefreshCompanionSlots();
}
```

---

## Who Calls UpdateTrail() Each Tick

`VOverworldFollowSubsystem::UpdateTrail()` must be called once per frame BEFORE
any follower reads `GetTrailPosition()`. The cleanest place is in the protagonist's
Tick function (`AVProtagonist::Tick`):

**Amendment to VProtagonist.cpp:**
```cpp
void AVProtagonist::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Update the shared overworld trail every frame.
    // This must run before VCompanion and VPetCompanionActor read from it.
    if (UVOverworldFollowSubsystem* Trail = GetGameInstance()
        ->GetSubsystem<UVOverworldFollowSubsystem>())
    {
        Trail->UpdateTrail();
    }

    // ... rest of existing VProtagonist Tick code ...
}
```

Why VProtagonist::Tick rather than a subsystem tick:
- Subsystems don't natively tick — they'd need a registered Tickable or a proxy actor.
- VProtagonist already ticks and is guaranteed to tick before other actors in the same frame
  (player pawn ticks first by default in UE5's tick group ordering).
- This is the same pattern used in many UE5 follower implementations.

---

## Trail Slot Visual Summary

```
Protagonist (leads, camera tracks this)
│
│ ~55 history steps back (~0.9s at walk speed)
│ -55 UE units left (CompanionSlot0LateralOffset)
▼
Active Companion 1  ← closest behind, slightly left
│
│ ~55 more steps back
│ +55 UE units right (CompanionSlot1LateralOffset)
▼
Active Companion 2  ← slightly right
│
│ ~50 more steps back
│ +35 UE units right (PetSlot0LateralOffset)
▼
Kenai  ← three-tailed Nekomata, tail wisps trailing
│
│ ~50 more steps back
│ -35 UE units left (PetSlot1LateralOffset)
▼
Diesel  ← Barghest hound, spectral white markings
```

When the party has fewer occupants, slots compress automatically because
`IsSlotReady()` still uses the full slot index — so pets are always at
the end of whoever IS present, not at a fixed absolute position.

Wait — that's incorrect. Let me clarify: slots are FIXED index positions
in the trail buffer (55, 110, 165, 220). Empty slots are simply not occupied
by any actor. The pet actors still sit at their assigned indices (165/220)
regardless of whether both companion slots are filled.

This means if the player has 0 companions, Kenai is still 165 steps back
(about 2.75 seconds). That may look too far with no companions in between.

**Optional compression:** If `CompanionManager->ActiveParty.Num() < 2`, reduce
pet slot indices by 55 per missing companion. This is a `GetBreadcrumbIndexForSlot()`
calculation that checks ActiveParty size at runtime. Recommended but not mandatory
for first implementation — implement as v2 after seeing it in motion.

---

## Confirming: Both Pets Active Simultaneously

Phase 15 defines `EVPetType { Cat, Dog }`. The subsystem allows up to 2 active pets
with no EVPetType conflict restriction — there is no "one per type" gate.
Both Kenai (PetSlot0) and Diesel (PetSlot1) can be active at the same time.

After Chapter 6 Vethkarr, the intended default state is:
- Kenai active (unlocked since Maren)
- Diesel active (just unlocked)
- Up to 2 companions active

This gives the full 4-follower trail. Both pets active = fully intended and supported.

---

## New File Summary for CLAUDE.md

```
Source/Val'Ruun/World/VOverworldFollowSubsystem.h/.cpp
```

Amended files:
```
Source/Val'Ruun/Characters/VCompanion.h/.cpp      — replace Tick follow block
Source/Val'Ruun/Characters/VProtagonist.cpp       — add UpdateTrail() call in Tick
Source/Val'Ruun/Companions/VCompanionManager.cpp  — add RefreshCompanionSlots() calls
Source/Val'Ruun/Pets/VPetCompanionActor.cpp       — remove own PositionHistory, use subsystem
Source/Val'Ruun/Pets/VPetFollowerSubsystem.cpp    — add RefreshPetSlots() calls
Source/Val'Ruun/VGameFlowManager.cpp              — add trail clear/refresh in flow transitions
Source/Val'Ruun/VGameConstants.h                  — add Phase 15B trail constants
```

---

## Phase 15B Entry for CLAUDE.md

```
### Phase 15B — Overworld Party Trail System

Adds VOverworldFollowSubsystem: one shared position history buffer drives
all 4 overworld followers (2 companions + 2 pets) in a coordinated trail.

Why: VCompanion's existing Tick used direct AddMovementInput toward protagonist,
which caused straight-line corner-cutting and no coordination with pets.
Breadcrumb trail makes all followers walk the exact path the player walked.

New file:
- VOverworldFollowSubsystem (UGameInstanceSubsystem, World/ folder)
  Owns PositionHistory TArray<FVector> (max 300 entries at 60fps)
  Provides GetTrailPosition(EVTrailSlot, LateralOffset) to all followers
  UpdateTrail() called each frame from AVProtagonist::Tick

EVTrailSlot enum added to VTypes.h:
  CompanionSlot0, CompanionSlot1, PetSlot0, PetSlot1

Trail order (front to back):
  Companion Slot 0 → breadcrumb index 55,  -55 UE left
  Companion Slot 1 → breadcrumb index 110, +55 UE right
  Pet Slot 0 (Kenai) → breadcrumb index 165, +35 UE right
  Pet Slot 1 (Diesel) → breadcrumb index 220, -35 UE left

VCompanion Tick amended:
  OLD: AddMovementInput toward ProtagonistLocation + FollowOffset (straight line)
  NEW: GetTrailPosition(MySlot) from VOverworldFollowSubsystem + AddMovementInput
  Removed: FollowSpeed, FollowAcceptanceRadius, FollowOffset instance vars
  Using: CompanionOverworldFollowSpeed, CompanionFollowAcceptanceRadius from VGameConstants

VPetCompanionActor amended:
  Removed: private PositionHistory buffer, UpdatePositionHistory()
  Now uses: VOverworldFollowSubsystem::GetTrailPosition(PetSlot0 or PetSlot1)

Both pets active simultaneously: fully supported. No type-conflict gate.
Kenai = PetSlot0 always. Diesel = PetSlot1 always.
After Chapter 6: all 4 slots can be occupied — full trail.
```
