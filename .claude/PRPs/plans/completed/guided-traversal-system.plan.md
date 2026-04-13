# Plan: Phase 80 — Guided Traversal System

## Summary
Implement kingdom-specific guided traversal paths for Valdruun: spline-driven movement along
cliffs, rope bridges, mine lifts, wind currents, root climbs, ice ledges, and shadow descents.
A VTraversalManager subsystem drives character movement along VTraversalPath spline actors.
VTraversalTriggerActors at path entrances implement IVInteractable to start traversal sessions.
VLiftActor handles Durmghal/Embral mine lifts with ascending/descending state.

## User Story
As a player, I want to navigate kingdom-unique environmental paths so that Rimvael feels like
ice-ledge climbing, Durmghal feels like mine-lift riding, and Aethori feels like wind-current
floating — each traversal mechanically distinct and visually driven by the animation system.

## Problem → Solution
Generic bIsTraversing/CurrentTraversalType stubs (Phase 59/60) have no C++ driver → VTraversalManager
ticks character position along USplineComponent, fires dispatcher events, and maps 8 specific
path types to pre-existing EVAnimationState traversal values.

## Metadata
- **Complexity**: Medium
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (authoritative)
- **PRD Phase**: Phase 80
- **Estimated Files**: 14 (8 new, 6 modified)

---

## UX Design

### Before
N/A — internal traversal system; no previous traversal C++ existed beyond dispatcher stubs.

### After
N/A — internal change. Blueprint wires traversal trigger volumes to VTraversalTriggerActor,
which calls VTraversalManager. VAnimationStateComponent::DetermineCurrentState() drives
animation automatically from CurrentTraversalType.

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Player approaches traversal point | No interaction prompt | "Climb" / "Cross" / "Ride" prompt via IVInteractable | Gated by RequiredItem + BlockedUntilChapter |
| Traversal tick | bIsTraversing stub, no movement | Character moves along spline | VTraversalManager ticks |
| Animation during traversal | TraversalIdle only | Type-specific (ClimbUp, WindFloat, LiftRide, etc.) | DetermineCurrentState switch expanded |
| Galeborn WindCurrent | No bonus | 1.3× speed multiplier | IsGalebornActive() on VHalfRaceComponent |
| Mine lift | No lift mechanic | EVLiftState AtTop→Descending→AtBottom→Ascending | Ascending 2× time |

---

## Mandatory Reading

Files that MUST be read before implementing:

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Valdruun/Source/VGame/VTypes.h` | 1198–1231 | EVTraversalPathType exact block — must edit, NOT redeclare |
| P0 (critical) | `Valdruun/Source/VGame/Characters/VAnimationStateComponent.h` | full | Traversal stubs already at Phase 60 — see bIsTraversing, CurrentTraversalType, DetermineCurrentState section |
| P0 (critical) | `Valdruun/Source/VGame/Interaction/IVInteractable.h` | all | VTraversalTriggerActor inherits from this; follow exact Interact_Implementation pattern |
| P1 (important) | `Valdruun/Source/VGame/Characters/VHalfRaceComponent.h` | 200–230 | IsTidesoulActive() — mirror exact structure for IsGalebornActive() |
| P1 (important) | `Valdruun/Source/VGame/Core/VBlueprintEventLibrary.h` | 250–272 | TriggerTraversalStarted/Completed — new Lift functions follow same pattern |
| P1 (important) | `Valdruun/Source/VGame/World/VZoneData.h` | all | Add bHasGuidedTraversal after Phase 79 underwater block |
| P2 (reference) | `Valdruun/Source/VGame/World/VUnderwaterMovementComponent.cpp` | all | BeginPlay pattern for caching subsystem pointers; EndPlay restore pattern |
| P2 (reference) | `Valdruun/Source/VGame/Characters/VHalfRaceComponent.cpp` | IsTidesoulActive | Literal 2-line implementation to mirror for IsGalebornActive |

## External Documentation
None needed — feature uses established internal patterns only.

---

## Patterns to Mirror

### UACTORCOMPONENT_BEGINPLAY_CACHE
```cpp
// SOURCE: Valdruun/Source/VGame/World/VUnderwaterMovementComponent.cpp:BeginPlay
void UVUnderwaterMovementComponent::BeginPlay()
{
    Super::BeginPlay();
    OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());
    if (!OwnerCharacter) { UE_LOG(LogTemp, Warning, TEXT("...")); return; }
    CachedEquipmentComp = OwnerCharacter->FindComponentByClass<UVEquipmentComponent>();
    CachedHalfRaceComp  = OwnerCharacter->FindComponentByClass<UVHalfRaceComponent>();
}
```

### IINTERACTABLE_IMPLEMENTATION
```cpp
// SOURCE: Valdruun/Source/VGame/Interaction/IVInteractable.h (interface contract)
// Implementor pattern (see AVChestInteractable / AVLeyBeaconInteractable):
UCLASS()
class VGAME_API AVMyActor : public AActor, public IVInteractable
{
    GENERATED_BODY()
public:
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
    virtual FText GetInteractPromptText_Implementation() const override;
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;
};
```

### ISTIDESOULACTIVE_MIRROR (use for IsGalebornActive)
```cpp
// SOURCE: Valdruun/Source/VGame/Characters/VHalfRaceComponent.h:214
bool IsTidesoulActive() const;
// SOURCE: VHalfRaceComponent.cpp (2-line implementation):
bool UVHalfRaceComponent::IsTidesoulActive() const
{
    return IsSecondaryPassiveActive() && SecondaryRace == EVHalfRaceType::Tidesoul;
}
// MIRROR for IsGalebornActive:
bool UVHalfRaceComponent::IsGalebornActive() const
{
    return IsSecondaryPassiveActive() && SecondaryRace == EVHalfRaceType::Galeborn;
}
```

### USUBSYSTEM_INITIALIZE_BIND
```cpp
// SOURCE: Valdruun/Source/VGame/World/VUnderwaterZoneComponent.cpp / VCompanionRelationshipManager
// UGameInstanceSubsystem::Initialize binds to VGameEventDispatcher:
void UVTraversalManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVTraversalManager::HandleZoneTransitioned);
        Dispatcher->OnCombatStarted.AddDynamic(this, &UVTraversalManager::HandleCombatStarted);
    }
}
```

### SPLINE_ACTOR_CONSTRUCTION
```cpp
// SOURCE: UE5 AActor with USplineComponent (established Unreal pattern)
AVTraversalPath::AVTraversalPath()
{
    PrimaryActorTick.bCanEverTick = false;
    PathSpline = CreateDefaultSubobject<USplineComponent>(TEXT("PathSpline"));
    SetRootComponent(PathSpline);
}
```

### VTYPES_ENUM_EXPANSION
```cpp
// SOURCE: Valdruun/Source/VGame/VTypes.h:1214-1231
// EXISTING EVTraversalPathType block — ADD new values inside the existing UENUM, after Aerial:
//   Standard, Climbing, Underwater, Aerial  ← already exist, DO NOT REMOVE
//   Climb, Descend, RopeBridge, WindCurrent, MineLift, RootClimb, IceLedge, ShadowDescend  ← add
// Also add EVLiftState as a new UENUM in Phase 80 block below EVTraversalPathType
```

### BLUEPRINTEVENTLIBRARY_FUNCTION
```cpp
// SOURCE: Valdruun/Source/VGame/Core/VBlueprintEventLibrary.h:260-272
// TriggerTraversalStarted/Completed pattern — new Lift functions follow identically:
UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
    meta = (WorldContext = "WorldContextObject"))
static void TriggerLiftStart(const UObject* WorldContextObject,
                             FName LiftID, bool bIsAscending);
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VGame/VTypes.h` | UPDATE | Expand EVTraversalPathType (8 new values) + add EVLiftState (4 values) in Phase 80 block |
| `VGame/VGameConstants.h` | UPDATE | Phase 80 constants block: speed multipliers, lift multiplier, trigger radius |
| `VGame/World/VTraversalPath.h` | CREATE | AActor with USplineComponent + traversal config fields |
| `VGame/World/VTraversalPath.cpp` | CREATE | Constructor + GetPromptTextForPathType() + GetSpeedMultiplierForCharacter() |
| `VGame/World/VTraversalManager.h` | CREATE | UGameInstanceSubsystem driving traversal sessions |
| `VGame/World/VTraversalManager.cpp` | CREATE | StartTraversal, TickTraversal, CompleteTraversal, zone/combat cancel binds |
| `VGame/World/VTraversalTriggerActor.h` | CREATE | AActor + IVInteractable; gate check + StartTraversal call |
| `VGame/World/VTraversalTriggerActor.cpp` | CREATE | Interact_Implementation, CanInteract_Implementation, GetInteractPromptText_Implementation |
| `VGame/World/VLiftActor.h` | CREATE | AActor; EVLiftState machine + zone connection fields |
| `VGame/World/VLiftActor.cpp` | CREATE | ActivateLift, TickLiftMovement, OnLiftArrived, unlock logic |
| `VGame/Characters/VHalfRaceComponent.h` | UPDATE | Add IsGalebornActive() BlueprintPure declaration |
| `VGame/Characters/VHalfRaceComponent.cpp` | UPDATE | Add IsGalebornActive() 2-line implementation |
| `VGame/Characters/VAnimationStateComponent.h` | UPDATE | Expand DetermineCurrentState() traversal branch declaration comment |
| `VGame/Characters/VAnimationStateComponent.cpp` | UPDATE | Replace 3-case traversal if-chain with 10-case switch on CurrentTraversalType |
| `VGame/World/VZoneData.h` | UPDATE | Add bHasGuidedTraversal bool after Phase 79 block |
| `VGame/Core/VBlueprintEventLibrary.h` | UPDATE | Add TriggerLiftStart + TriggerLiftComplete declarations |
| `VGame/Core/VBlueprintEventLibrary.cpp` | UPDATE | Add TriggerLiftStart + TriggerLiftComplete implementations |
| `docs/claude-phases.md` | UPDATE | Phase 80 entry |
| `CLAUDE.md` | UPDATE | Build status + DO NOT RECREATE |
| `README.md` | UPDATE | Phase 80 ✅, stats updated |

## NOT Building
- Traversal camera shake (no camera system hook needed; Blueprint handles via OnTraversalStateChanged BIE)
- Traversal audio (VAmbientAudioManager handles zone sound; no new audio C++ needed)
- Traversal save state (traversal is transient — never mid-traversal on load, bIsTraversing resets)
- Puzzle-gated traversal paths (bIsLocked on VLiftActor is a designer flag; C++ checks it but puzzle logic is Blueprint)
- Companion traversal (companions follow protagonist in Blueprint; VTraversalManager only tracks protagonist)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Phase 80 enum additions
- **ACTION**: Edit VTypes.h; find the Phase 59 EVTraversalPathType UENUM block (line ~1214) and add 8 new values after `Aerial`. Then add a new UENUM `EVLiftState` in a new Phase 80 section block below.
- **IMPLEMENT**:
  - EVTraversalPathType additions (after Aerial): `Climb`, `Descend`, `RopeBridge`, `WindCurrent`, `MineLift`, `RootClimb`, `IceLedge`, `ShadowDescend`
  - New EVLiftState enum: `AtTop`, `Descending`, `AtBottom`, `Ascending`
- **MIRROR**: Existing Phase 59 enum block structure exactly — same UMETA DisplayName formatting
- **GOTCHA**: Do NOT create a second `UENUM(BlueprintType) enum class EVTraversalPathType`. Edit the existing block. Adding values to an existing UENUM is done by inserting lines before the closing `}`.
- **VALIDATE**: No duplicate enum name, all new values have `UMETA(DisplayName = "...")`, EVLiftState in a separate `// PHASE 80` section comment block

### Task 2: VGameConstants.h — Phase 80 constants
- **ACTION**: Add Phase 80 constants block at the end of VGameConstants.h (after Phase 79 block)
- **IMPLEMENT**:
  ```cpp
  // ─────────────────────────────────────────────────────────────────
  // PHASE 80 — GUIDED TRAVERSAL SYSTEM
  // ─────────────────────────────────────────────────────────────────
  
  /** Base tick speed multiplier for traversal path movement. 1.0 = TraversalDuration seconds. */
  static constexpr float TraversalSpeedMultiplierBase     = 1.0f;
  
  /** Galeborn secondary passive bonus on WindCurrent paths. */
  static constexpr float TraversalGalbornWindBonus        = 1.3f;
  
  /** Lift speed multiplier when ascending (0.5 = 2× longer than descent). */
  static constexpr float TraversalLiftAscendMultiplier    = 0.5f;
  
  /** Lift speed multiplier when descending (standard rate). */
  static constexpr float TraversalLiftDescendMultiplier   = 1.0f;
  
  /** Radius (cm) at which VTraversalTriggerActor shows its interaction prompt. */
  static constexpr float TraversalTriggerPromptRadius     = 200.0f;
  ```
- **MIRROR**: Phase 79 constants block style — `static constexpr float/int32`, descriptive comment per line
- **VALIDATE**: No duplicate constant names, all in the `ValdruunConstants` namespace or equivalent top-level block used in the file

### Task 3: VTraversalPath.h
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalPath.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "GameFramework/Actor.h"
  #include "Components/SplineComponent.h"
  #include "VTypes.h"   // EVTraversalPathType
  #include "VTraversalPath.generated.h"
  
  UCLASS(BlueprintType)
  class VGAME_API AVTraversalPath : public AActor
  {
      GENERATED_BODY()
  public:
      AVTraversalPath();
  
      // Path identity
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Identity")
      EVTraversalPathType PathType = EVTraversalPathType::Climb;
  
      // The spline that defines this path — set root component
      UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traversal")
      TObjectPtr<USplineComponent> PathSpline;
  
      // Seconds to travel from start to end at base speed (1.0×)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Config",
          meta = (ClampMin = "0.1"))
      float TraversalDuration = 3.0f;
  
      // Can the player adjust lateral position while traversing?
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Config")
      bool bAllowsDirectionalInput = false;
  
      // Item required to use this path (NAME_None = no gate)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Access")
      FName RequiredItem = NAME_None;
  
      // Zone the path leads to; NAME_None = stays in current zone
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Access")
      FName DestinationZoneID = NAME_None;
  
      // World position the protagonist arrives at on completion
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Access")
      FVector ArrivalPosition = FVector::ZeroVector;
  
      // 0 = always available; > 0 = locked until this chapter
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Access",
          meta = (ClampMin = "0", ClampMax = "10"))
      int32 BlockedUntilChapter = 0;
  
      // Galeborn bonus speed multiplier (WindCurrent paths only)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Config",
          meta = (ClampMin = "1.0", ClampMax = "3.0"))
      float GalbornBonusSpeed = 1.3f;
  
      // Query: returns GalbornBonusSpeed if PathType is WindCurrent and Character has Galeborn active
      UFUNCTION(BlueprintPure, Category = "Traversal")
      float GetSpeedMultiplierForCharacter(AActor* Character) const;
  
      // Returns context-appropriate prompt text for the path type
      UFUNCTION(BlueprintPure, Category = "Traversal")
      FText GetPromptTextForPathType() const;
  };
  ```
- **IMPORTS**: `CoreMinimal.h`, `GameFramework/Actor.h`, `Components/SplineComponent.h`, `VTypes.h`
- **GOTCHA**: `USplineComponent` requires `#include "Components/SplineComponent.h"` — NOT forward declared; `TObjectPtr<>` can't be used with forward decls in UPROPERTY

### Task 4: VTraversalPath.cpp
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalPath.cpp`
- **IMPLEMENT**:
  - Constructor: `PrimaryActorTick.bCanEverTick = false;` + `CreateDefaultSubobject<USplineComponent>(TEXT("PathSpline"))` + `SetRootComponent(PathSpline)`
  - `GetSpeedMultiplierForCharacter`: cast to AVBaseCharacter → FindComponentByClass<UVHalfRaceComponent>() → if PathType == WindCurrent and HRC->IsGalebornActive(): return GalbornBonusSpeed; return 1.0f
  - `GetPromptTextForPathType`: switch on PathType → "Climb", "Descend", "Cross", "Ride Wind", "Ride Lift", "Climb Roots", "Cross Ledge", "Descend Shadow", "Traverse" (fallback)
- **IMPORTS**: `World/VTraversalPath.h`, `Characters/VBaseCharacter.h`, `Characters/VHalfRaceComponent.h`
- **MIRROR**: SPLINE_ACTOR_CONSTRUCTION pattern above

### Task 5: VTraversalManager.h
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalManager.h`
- **IMPLEMENT**:
  ```cpp
  UCLASS()
  class VGAME_API UVTraversalManager : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;
  
      // Start traversal — validates item gate + chapter gate, sets dispatcher state
      UFUNCTION(BlueprintCallable, Category = "Traversal")
      bool StartTraversal(AVTraversalPath* Path, AActor* Character);
  
      // Cancel active traversal (Nimble Leap interrupt or zone change)
      UFUNCTION(BlueprintCallable, Category = "Traversal")
      void CancelTraversal();
  
      // Tick — called by the protagonist's Tick (disabled at rest)
      void TickTraversal(float DeltaTime);
  
      // Query
      UFUNCTION(BlueprintPure, Category = "Traversal")
      bool IsTraversalActive() const { return bTraversalActive; }
  
      UFUNCTION(BlueprintPure, Category = "Traversal")
      float GetTraversalProgress() const;  // [0, 1]
  
      // BIE — Blueprint animates the character along the spline
      UFUNCTION(BlueprintImplementableEvent, Category = "Traversal")
      void OnTraversalStateChanged(bool bEntering, EVTraversalPathType PathType);
  
      UFUNCTION(BlueprintImplementableEvent, Category = "Traversal")
      void OnTraversalCompleted(FName DestinationZoneID, FVector ArrivalPosition);
  
  private:
      void CompleteTraversal();
  
      UFUNCTION()
      void HandleZoneTransitioned(FName NewZone, FName PrevZone);
      UFUNCTION()
      void HandleCombatStarted(FName FirstEnemy, bool bIsBoss);
  
      UPROPERTY() TObjectPtr<AVTraversalPath> ActivePath = nullptr;
      UPROPERTY() TObjectPtr<AActor> TraversingCharacter = nullptr;
      bool bTraversalActive = false;
      float TraversalElapsed = 0.0f;
      float EffectiveTraversalDuration = 0.0f;
  };
  ```
- **MIRROR**: USUBSYSTEM_INITIALIZE_BIND pattern; VUnderwaterMovementComponent tick-disabled-at-rest
- **IMPORTS**: `Subsystems/GameInstanceSubsystem.h`, `VTypes.h`, `World/VTraversalPath.h`

### Task 6: VTraversalManager.cpp
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalManager.cpp`
- **IMPLEMENT**:
  - `Initialize`: bind `OnZoneTransitioned` and `OnCombatStarted` on VGameEventDispatcher
  - `Deinitialize`: remove bindings, call CancelTraversal()
  - `StartTraversal(Path, Character)`:
    1. Null guard on Path
    2. Chapter gate: read VGameFlowManager chapter index; if < Path->BlockedUntilChapter: log + return false
    3. Item gate: if Path->RequiredItem != NAME_None, check VInventoryComponent::HasItem(RequiredItem, 1); if fail: return false
    4. Set bTraversalActive, ActivePath, TraversingCharacter, TraversalElapsed = 0
    5. Compute EffectiveTraversalDuration = Path->TraversalDuration / Path->GetSpeedMultiplierForCharacter(Character)
    6. Set VGameEventDispatcher::bIsTraversing = true, CurrentTraversalType = Path->PathType
    7. Call TriggerTraversalStarted on BEL (or broadcast directly via dispatcher)
    8. Fire OnTraversalStateChanged(true, Path->PathType) BIE
    9. return true
  - `TickTraversal(DeltaTime)`:
    - if !bTraversalActive: return
    - TraversalElapsed += DeltaTime
    - float Alpha = FMath::Clamp(TraversalElapsed / EffectiveTraversalDuration, 0.f, 1.f)
    - Move TraversingCharacter to PathSpline->GetLocationAtTime(Alpha * PathSpline->Duration, ESplineCoordinateSpace::World) [Note: use GetWorldLocationAtDistanceAlongSpline with GetSplineLength() for proper alpha]
    - if TraversalElapsed >= EffectiveTraversalDuration: CompleteTraversal()
  - `CompleteTraversal()`:
    1. bTraversalActive = false
    2. Teleport character to ActivePath->ArrivalPosition (if non-zero)
    3. Clear dispatcher: bIsTraversing = false, CurrentTraversalType = Standard
    4. if ActivePath->DestinationZoneID != NAME_None: call VZoneManager::TransitionToZone
    5. Fire OnTraversalCompleted(DestinationZoneID, ArrivalPosition) BIE
    6. Clear ActivePath / TraversingCharacter refs
  - `CancelTraversal()`: if bTraversalActive: bTraversalActive = false; clear dispatcher state; clear refs; OnTraversalStateChanged(false, ...) BIE
  - `HandleZoneTransitioned` / `HandleCombatStarted`: call CancelTraversal()
- **IMPORTS**: VTraversalManager.h, VGameEventDispatcher.h, Core/VBlueprintEventLibrary.h, Characters/VBaseCharacter.h, Items/VInventoryComponent.h, World/VZoneManager.h, VGameFlowManager.h

### Task 7: VTraversalTriggerActor.h
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalTriggerActor.h`
- **IMPLEMENT**:
  ```cpp
  UCLASS(BlueprintType)
  class VGAME_API AVTraversalTriggerActor : public AActor, public IVInteractable
  {
      GENERATED_BODY()
  public:
      AVTraversalTriggerActor();
  
      // The traversal path this trigger starts
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal")
      TObjectPtr<AVTraversalPath> PathRef;
  
      // IVInteractable
      virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
      virtual FText GetInteractPromptText_Implementation() const override;
      virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;
  
      // BIE fired when player is denied (item not in inventory)
      UFUNCTION(BlueprintImplementableEvent, Category = "Traversal")
      void OnAccessDenied(FName RequiredItemID);
  };
  ```
- **MIRROR**: IINTERACTABLE_IMPLEMENTATION pattern; AVLeyBeaconInteractable structure
- **IMPORTS**: `GameFramework/Actor.h`, `Interaction/IVInteractable.h`, `World/VTraversalPath.h`

### Task 8: VTraversalTriggerActor.cpp
- **ACTION**: Create `Valdruun/Source/VGame/World/VTraversalTriggerActor.cpp`
- **IMPLEMENT**:
  - Constructor: `PrimaryActorTick.bCanEverTick = false`
  - `CanInteract_Implementation`: null guard PathRef; chapter check (BlockedUntilChapter); item check (HasItem if RequiredItem != None); return true if all pass
  - `GetInteractPromptText_Implementation`: return PathRef ? PathRef->GetPromptTextForPathType() : FText::GetEmpty()
  - `Interact_Implementation`: CanInteract check first; if item denied: fire OnAccessDenied(PathRef->RequiredItem) + return; get protagonist pawn; call VTraversalManager::StartTraversal(PathRef, Pawn)
- **GOTCHA**: `CanInteract_Implementation` is `const` — do not call non-const methods; use `const_cast` if absolutely needed or restructure to pure query

### Task 9: VLiftActor.h
- **ACTION**: Create `Valdruun/Source/VGame/World/VLiftActor.h`
- **IMPLEMENT**:
  ```cpp
  UCLASS(BlueprintType)
  class VGAME_API AVLiftActor : public AActor
  {
      GENERATED_BODY()
  public:
      AVLiftActor();
      virtual void Tick(float DeltaTime) override;
  
      // Zone IDs for the two floors
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
      FName TopFloorZoneID = NAME_None;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
      FName BottomFloorZoneID = NAME_None;
  
      // Base seconds for descent (ascent is 2× via TraversalLiftAscendMultiplier)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift",
          meta = (ClampMin = "1.0"))
      float LiftDuration = 5.0f;
  
      // Locked until this item is in inventory (NAME_None = always unlocked)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
      FName LiftKeyItemID = NAME_None;
  
      UPROPERTY(BlueprintReadOnly, Category = "Lift")
      EVLiftState LiftState = EVLiftState::AtTop;
  
      // Called by Blueprint trigger (player enters lift platform)
      UFUNCTION(BlueprintCallable, Category = "Lift")
      bool ActivateLift(AActor* Passenger);
  
      UFUNCTION(BlueprintPure, Category = "Lift")
      bool IsLocked() const;
  
      UFUNCTION(BlueprintPure, Category = "Lift")
      float GetLiftProgress() const;  // [0, 1]
  
      // BIEs — Blueprint moves mesh, plays SFX
      UFUNCTION(BlueprintImplementableEvent, Category = "Lift")
      void OnLiftDeparted(bool bAscending);
      UFUNCTION(BlueprintImplementableEvent, Category = "Lift")
      void OnLiftArrived(FName DestinationZoneID, bool bAscending);
  
  private:
      void CompleteLift();
      UPROPERTY() TObjectPtr<AActor> LiftPassenger = nullptr;
      float LiftElapsed = 0.0f;
      float EffectiveLiftDuration = 0.0f;
      bool bLiftMoving = false;
  };
  ```
- **IMPORTS**: `GameFramework/Actor.h`, `VTypes.h`
- **GOTCHA**: `EVLiftState` must be in VTypes.h (Task 1) before this file can compile

### Task 10: VLiftActor.cpp
- **ACTION**: Create `Valdruun/Source/VGame/World/VLiftActor.cpp`
- **IMPLEMENT**:
  - Constructor: `PrimaryActorTick.bCanEverTick = false`
  - `IsLocked()`: if LiftKeyItemID == NAME_None: return false; get passenger/protagonist VInventoryComponent; return !HasItem(LiftKeyItemID)
  - `ActivateLift(Passenger)`: if IsLocked() or bLiftMoving: return false; store LiftPassenger; determine direction (AtTop → Descending, AtBottom → Ascending); set LiftState; compute EffectiveLiftDuration = LiftDuration / (bAscending ? TraversalLiftAscendMultiplier : TraversalLiftDescendMultiplier); LiftElapsed = 0; bLiftMoving = true; SetActorTickEnabled(true); fire TriggerLiftStart via BEL; fire OnLiftDeparted(bAscending) BIE; return true
  - `Tick(float DeltaTime)`: if !bLiftMoving: return; LiftElapsed += DeltaTime; if LiftElapsed >= EffectiveLiftDuration: CompleteLift()
  - `GetLiftProgress()`: FMath::Clamp(LiftElapsed / EffectiveLiftDuration, 0.f, 1.f) (guard div-by-zero)
  - `CompleteLift()`: toggle state (Descending→AtBottom, Ascending→AtTop); bLiftMoving = false; SetActorTickEnabled(false); determine DestinationZoneID; trigger ZoneTransition if DestinationZoneID valid; fire TriggerLiftComplete via BEL; fire OnLiftArrived(DestinationZoneID, bAscending) BIE; clear LiftPassenger
- **GOTCHA**: `TraversalLiftAscendMultiplier` is 0.5f — ascending takes `Duration / 0.5 = 2× Duration` seconds, which is correct for "ascending is 2× time"

### Task 11: VHalfRaceComponent — IsGalebornActive()
- **ACTION**: Edit VHalfRaceComponent.h and .cpp — add IsGalebornActive() BlueprintPure
- **IMPLEMENT** (header, after IsFullMarenRace block):
  ```cpp
  /**
   * Returns true if the Galeborn secondary racial passive is currently active.
   * True only when IsSecondaryPassiveActive() == true AND the secondary race
   * is EVHalfRaceType::Galeborn.
   *
   * VTraversalPath::GetSpeedMultiplierForCharacter() reads this to grant
   * a 1.3× speed bonus on WindCurrent paths.
   *
   * Phase 80 — Guided Traversal System
   */
  UFUNCTION(BlueprintPure, Category = "Racial Passives")
  bool IsGalebornActive() const;
  ```
  (cpp) 2-line implementation:
  ```cpp
  bool UVHalfRaceComponent::IsGalebornActive() const
  {
      return IsSecondaryPassiveActive() && SecondaryRace == EVHalfRaceType::Galeborn;
  }
  ```
- **MIRROR**: IsTidesoulActive() — literally identical structure, different enum value
- **VALIDATE**: No separate `#include` needed (VTypes.h already included at top of VHalfRaceComponent.h)

### Task 12: VAnimationStateComponent — traversal DetermineCurrentState expansion
- **ACTION**: Edit VAnimationStateComponent.cpp — find the traversal section in DetermineCurrentState() and replace the existing 3-case chain with a full switch on CurrentTraversalType
- **IMPLEMENT** (find the existing traversal block, which currently has ~3 if/else cases, and replace with):
  ```cpp
  // TRAVERSAL BRANCH — map EVTraversalPathType → EVAnimationState
  // (EVAnimationState traversal values already exist from Phase 60; do not re-add)
  switch (CurrentTraversalType)
  {
      case EVTraversalPathType::Climb:
      case EVTraversalPathType::Climbing:    // backward compat Phase 59 value
          return EVAnimationState::ClimbUp;
      case EVTraversalPathType::Descend:
          return EVAnimationState::ClimbDown;
      case EVTraversalPathType::RopeBridge:
          return EVAnimationState::RopeCross;
      case EVTraversalPathType::WindCurrent:
      case EVTraversalPathType::Aerial:      // backward compat Phase 59 value
          return EVAnimationState::WindFloat;
      case EVTraversalPathType::MineLift:
          return EVAnimationState::LiftRide;
      case EVTraversalPathType::RootClimb:
          return EVAnimationState::RootClimb;
      case EVTraversalPathType::IceLedge:
          return EVAnimationState::IceLedge;
      case EVTraversalPathType::ShadowDescend:
          return EVAnimationState::ShadowDescend;
      default:
          return EVAnimationState::TraversalIdle;
  }
  ```
- **GOTCHA**: The existing Phase 60 code uses `if (CurrentTraversalType == EVTraversalPathType::Climbing)` style checks. Read the actual .cpp before editing to find the exact lines to replace. Do NOT rewrite the whole function — only the traversal branch.
- **GOTCHA**: `GetAnimationNameForState()` already handles all these EVAnimationState values with correct string names — do NOT touch that function.
- **VALIDATE**: All 8 new EVTraversalPathType values + 2 legacy backward-compat values covered in the switch

### Task 13: VZoneData.h — bHasGuidedTraversal
- **ACTION**: Edit VZoneData.h — add one bool UPROPERTY after the Phase 79 underwater block
- **IMPLEMENT**:
  ```cpp
  // ─────────────────────────────────────────────────────────────────────
  // GUIDED TRAVERSAL (Phase 80)
  // ─────────────────────────────────────────────────────────────────────

  /**
   * True if this zone contains guided traversal paths (VTraversalPath actors).
   * Used by VWorldMapWidget to display the traversal icon on the map.
   * Brenden places VTraversalPath actors in the level; this flag is for
   * the UI layer only — it does not gate traversal at runtime.
   */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Traversal (Phase 80)")
  bool bHasGuidedTraversal = false;
  ```
- **MIRROR**: Phase 79 underwater section style (same formatting/comment block)

### Task 14: VBlueprintEventLibrary — TriggerLiftStart + TriggerLiftComplete
- **ACTION**: Edit VBlueprintEventLibrary.h and .cpp — add 2 new functions at the end of Group 3 (World) section
- **IMPLEMENT** (header, after TriggerTraversalCompleted):
  ```cpp
  /**
   * Notify all listeners that a lift has begun moving.
   * Called by AVLiftActor::ActivateLift after state changes.
   *
   * @param LiftID     Actor name or FName identifier of the lift.
   * @param bAscending True if the lift is going up; false if descending.
   */
  UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
      meta = (WorldContext = "WorldContextObject"))
  static void TriggerLiftStart(const UObject* WorldContextObject,
                               FName LiftID, bool bAscending);

  /**
   * Notify all listeners that a lift has arrived at its destination floor.
   *
   * @param LiftID           Actor name or FName identifier of the lift.
   * @param DestinationZoneID  The zone the lift arrived at (or NAME_None if same zone).
   * @param bAscending       True if the lift was ascending.
   */
  UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
      meta = (WorldContext = "WorldContextObject"))
  static void TriggerLiftComplete(const UObject* WorldContextObject,
                                  FName LiftID, FName DestinationZoneID, bool bAscending);
  ```
  (cpp) Both implementations follow `TriggerTraversalStarted` pattern: find dispatcher via `GetGameInstance`, broadcast on `OnZoneTransitioned` equivalent or just log + call dispatcher `BroadcastTraversalStarted`. Since no separate OnLiftStart delegate is needed for Phase 80, these are log-only + can be wired to `OnZoneTransitioned` when DestinationZoneID is valid.
  
  Actually: implement as dispatcher passthrough — call `Dispatcher->BroadcastZoneTransitioned(DestinationZoneID, NAME_None)` only when a zone change is involved; otherwise just `UE_LOG(LogTemp, Log, TEXT("Lift %s completed"), *LiftID.ToString())` so Blueprint has a callable function for future listener hookups.
- **MIRROR**: TriggerTraversalStarted/Completed signature style exactly

### Task 15: docs/claude-phases.md, CLAUDE.md, README.md
- **ACTION**: Update documentation
- **docs/claude-phases.md**: Append Phase 80 entry using the template (new files, modified files, key design decisions, IMPORTANT blueprint notes)
- **CLAUDE.md**: 
  - "Current Build Status" → add Phase 80 to the complete phases list
  - "DO NOT RECREATE" → add all new file paths under World/ section
- **README.md**: 
  - Phase 80 row: `⏳ Planned` → `✅ Complete`
  - Architecture Stats: `~531` files → `~545`, `~160,800` lines → `~162,600` (estimate)

---

## Testing Strategy

### Unit Tests (N/A — no UE5 test framework in project)
All validation is static analysis (LSP) + manual editor testing.

### Edge Cases Checklist
- [x] Null ActivePath in TickTraversal — early return guard
- [x] ActivateLift called mid-movement — bLiftMoving guard returns false
- [x] Zone transition during traversal — HandleZoneTransitioned calls CancelTraversal()
- [x] Combat starts during traversal — HandleCombatStarted calls CancelTraversal()
- [x] RequiredItem == NAME_None — CanInteract skips inventory check
- [x] BlockedUntilChapter == 0 — always available
- [x] ArrivalPosition == FVector::ZeroVector — skip teleport, leave character at spline end
- [x] DestinationZoneID == NAME_None — skip zone transition
- [x] Non-Galeborn character on WindCurrent — GetSpeedMultiplierForCharacter returns 1.0f
- [x] GetLiftProgress with EffectiveLiftDuration == 0 — div-by-zero guard returns 0.0f

---

## Validation Commands

### Static Analysis
```
Open files in UE5 LSP — all CoreMinimal.h / UCLASS / int32 errors are expected LSP false positives.
Real errors: unresolved includes, missing _Implementation suffixes, missing UFUNCTION() on dynamic delegates.
```
EXPECT: No new errors beyond pre-existing LSP false positives

### Build
```
Compile via UE5 editor (UnrealBuildTool). Check Output Log for VGame module errors.
```
EXPECT: Zero new compile errors

### Manual Validation
- [ ] VTraversalTriggerActor shows interaction prompt at TraversalTriggerPromptRadius (200 cm)
- [ ] Traversal progresses character along spline over TraversalDuration seconds
- [ ] WindCurrent traversal with Galeborn active completes in Duration/1.3 seconds
- [ ] Lift ascending takes 2× the descending duration
- [ ] Zone transition fires if DestinationZoneID is set
- [ ] VAnimationStateComponent maps WindCurrent → WindFloat animation state
- [ ] VAnimationStateComponent maps MineLift → LiftRide animation state
- [ ] Combat cancels active traversal
- [ ] Zone transition cancels active traversal

---

## Acceptance Criteria
- [ ] All 4 new actor/subsystem class pairs created
- [ ] EVTraversalPathType expanded to 12 values (4 old + 8 new); EVLiftState added
- [ ] IsGalebornActive() on VHalfRaceComponent mirrors IsTidesoulActive() exactly
- [ ] VAnimationStateComponent traversal branch covers all 12 EVTraversalPathType values
- [ ] VLiftActor ascending takes 2× descending duration (TraversalLiftAscendMultiplier = 0.5)
- [ ] TriggerLiftStart / TriggerLiftComplete in VBlueprintEventLibrary
- [ ] docs/claude-phases.md Phase 80 entry present
- [ ] CLAUDE.md DO NOT RECREATE list updated
- [ ] README.md Phase 80 ✅

## Completion Checklist
- [ ] Code follows V-prefix naming (VTraversalPath, VTraversalManager, etc.)
- [ ] Every function has a descriptive comment explaining what it does and why
- [ ] All null checks present — no silent dereferences
- [ ] UE_LOG used for all error/warning states
- [ ] No magic numbers — all values from VGameConstants.h Phase 80 block
- [ ] EVTraversalPathType backward-compat values (Climbing/Aerial) still in switch
- [ ] Phase 60 traversal animation stubs NOT re-added anywhere

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VAnimationStateComponent.cpp traversal block hard to find | Low | Medium | Read file before editing; search for "bIsTraversing" |
| SplineComponent position along-spline math | Low | Medium | Use `GetWorldLocationAtDistanceAlongSpline(Alpha * GetSplineLength())` not time-based API |
| EVTraversalPathType redeclaration accident | Medium | High | Edit existing UENUM block; do NOT write a new `enum class EVTraversalPathType` |
| Missing `UFUNCTION()` on HandleZoneTransitioned | Low | High | Dynamic delegates silently fail without UFUNCTION() — double-check |

## Notes
- VTraversalManager::TickTraversal is NOT a standard UObject Tick. The protagonist's TickComponent should call `VTraversalManager->TickTraversal(DeltaTime)` when IsTraversalActive() is true. This is simpler than setting up a UWorld timer for this.
- Alternatively, VTraversalManager can use `FTicker::GetCoreTicker().AddTicker()` which is the UE5 subsystem-safe tick method. Prefer the protagonist-driven tick for clarity at this stage.
- VLiftActor uses `SetActorTickEnabled(true/false)` to enable tick only while moving — zero overhead at rest. This mirrors VNullShieldVisualComponent's tick pattern.
- Seriva Thal special case: her WindCurrent speed bonus comes from the BANTER system (she's a water companion, not Galeborn) — no special case needed in VTraversalPath; Galeborn is strictly the half-race passive check.
- Kingdom coverage per spec: Durmghal=MineLift, Aethori=WindCurrent+RopeBridge, Lumaveth=RootClimb, Noxvael=ShadowDescend, Rimvael=IceLedge, Ferakhul=RootClimb. Selmyra has no guided traversal. Embral has MineLift variants (same system, different assets).
