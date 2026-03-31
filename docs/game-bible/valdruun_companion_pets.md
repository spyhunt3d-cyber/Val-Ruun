# Valdruun — Cosmetic Pet Companion System
## Design & Engineering Specification — Phase 15

**Document version:** 1.0  
**Feeds into:** CLAUDE.md Phase 15 entry, ARCHITECTURE.md Section 15  
**Author:** Brenden (design) / Claude (spec)  
**Next phase after this:** Phase 16 (TBD)

---

## Overview

Two cosmetic pet companions follow the protagonist through the overworld.
They have no combat function, no approval rating, no stat effect.
They are purely visual and narrative — but their unlock moments are story beats,
and their HD-2D visual design must integrate with Vethkarr's ice lighting,
Maren's bioluminescence, and the Nullrift shader system.

---

## The Two Pets

### Kenai — Nekomata (Three-Tailed Cat)
| Field | Value |
|-------|-------|
| PetID | `"Kenai"` |
| Display name | Kenai |
| Type | Cat |
| Mythology | Nekomata — Japanese yōkai (aged, powerful, malevolent feline) |
| Appearance | Black pixel sprite, three tails rendered as Niagara particle wisps |
| Eye color | Amber / gold (#E8A020) — two points of additive light |
| Tail effect | Bioluminescent blue-green wisps (matching Maren's deep ocean palette) |
| Nullrift immunity | false — she flickers visually at Stage 3+ corruption |
| Unlock chapter | Act 1 / early exploration (Maren Tidal Court) |
| Unlock flag | `"Pet_Kenai_Unlocked"` set to `1` |
| Unlock trigger | Player enters the Maren ruins exploration zone (specific zone boundary) |

**Unlock scene design:**  
The player enters a flooded kelp-forest ruin on Maren's outskirts — quiet,
no NPCs, no combat. The bioluminescence flickers. Three amber points of light
appear in the dark ahead: her two eyes and the glow at the tip of her central tail.  
She looks at the Shadow Protagonist — recognizes the unresolved nature of the
silhouette — and blinks once. No dialogue. No prompt. She simply begins following.  

The Maren deep-ocean lighting palette (bioluminescent blue-green, custom, no temperature
reference — see Art Direction doc Section 3) means her tail wisps read as *native*
to this environment rather than supernatural in this moment. She belongs here.  
The effect of her leaving with the player is treated as an omen by Maren locals.

**Narrative note for dialogue scripts:**  
A short optional NPC line from a Maren city elder references this — player does
not need to trigger it. Flag: `"Kenai_MarenElder_Seen"` (set by VDialogueManager
on node display, value 1). No gameplay consequence.

---

### Diesel — Barghest (Phantom Hound)
| Field | Value |
|-------|-------|
| PetID | `"Diesel"` |
| Display name | Diesel |
| Type | Dog |
| Mythology | Barghest — English folklore phantom hound; omen of great destiny, protector of the worthy |
| Appearance | Black and white pixel sprite |
| Markings | White markings carry faint spectral glow (emissive material, moonlight-to-static quality) |
| Body | Black fur absorbs Nullrift visual language without appearing *afflicted* |
| Nullrift immunity | **true** — she is visually unaffected by all Nullrift shader stages |
| Unlock chapter | Chapter 6 — The Frozen Record |
| Unlock location | Vethkarr, Rimvael Ascendancy |
| Unlock flag | `"Pet_Diesel_Unlocked"` set to `1` |
| Unlock trigger | After `"Ch6_ArchonValdris_Defeated"` flag fires (post-boss, reward screen dismissed) |

**Unlock scene design:**  
Chapter 6 beat: Frozen Sovereign has revealed Vethran history. Archon Valdris
is defeated. The Cascade mechanism has been found. The player stands in the
aftermath inside or near Vethkarr.  

Vethkarr's cold repels Nullrift (per game bible Section 2 — Rimvael secret:
*"extreme cold repels it"*). Diesel has *been here*. She was already in Vethkarr.  
She did not need to be freed or given. She emerges from the far edge of the screen —
out of the blizzard and the ice-blue darkness — and falls into step beside the player
with zero ceremony. No cutscene. No dialogue box. She just stays.

The contrast with Kenai is deliberate:
- Kenai: stillness, ocean dark, ancient choice, she chose you
- Diesel: noise, cold, aftermath of violence, earned through survival

**Visual note for Vethkarr context:**  
Rimvael lighting: 8000K ice blue, aurora borealis particles overhead at night
(see Art Direction doc Section 3). Diesel's white emissive markings should use
a value close to the aurora palette (#A8D4F0 — same as Ice shield layer color)
so she reads as *native to this cold* the same way Kenai reads as native to the ocean.

---

## C++ Architecture

### New Folder

```
Source/Valdruun/Pets/
├── VPetData.h                (UDataAsset — one per pet, editor-assigned)
├── VPetFollowerSubsystem.h   (UGameInstanceSubsystem — unlock/spawn/persist)
├── VPetFollowerSubsystem.cpp
├── VPetCompanionActor.h      (AActor — the in-world pet sprite + behavior)
└── VPetCompanionActor.cpp
```

---

### 1. VTypes.h additions

**Add to existing VTypes.h — DO NOT recreate the file. Append these enums.**

```cpp
// --- PET SYSTEM (Phase 15) ---

// Which pet species this data asset represents.
UENUM(BlueprintType)
enum class EVPetType : uint8
{
    Cat  UMETA(DisplayName = "Cat"),
    Dog  UMETA(DisplayName = "Dog")
};

// Overworld behavior states for the pet actor.
// The pet state machine ticks every frame in AVPetCompanionActor.
UENUM(BlueprintType)
enum class EVPetState : uint8
{
    Inactive    UMETA(DisplayName = "Inactive"),    // Not spawned / hidden
    Following   UMETA(DisplayName = "Following"),  // Walking behind player
    Idle        UMETA(DisplayName = "Idle"),        // Sitting, player is still
    PickedUp    UMETA(DisplayName = "PickedUp")     // Carried on player (future anim)
};
```

---

### 2. VGameConstants.h additions

**Add to existing VGameConstants.h — DO NOT recreate. Append inside the namespace.**

```cpp
// --- PET FOLLOWER CONSTANTS (Phase 15) ---

// How far behind the player (in UE units) the pet targets when following.
// Kenai follows slightly closer; Diesel hangs back slightly more.
// Both use this as a base — individual offset is in VPetData.
static constexpr float PetFollowDistanceDefault = 180.0f;

// How many seconds of position history the breadcrumb trail stores.
// At 60fps × 3s = 180 cached positions. Pet targets position 60 steps back.
static constexpr float PetBreadcrumbHistorySeconds = 3.0f;

// How many positions back in the breadcrumb trail the pet targets.
// Lower number = pet stays closer. Higher = longer visual gap.
static constexpr int32 PetBreadcrumbTargetIndex = 55;

// Speed at which the pet sprite moves toward its breadcrumb target (UE units/sec).
static constexpr float PetMoveSpeed = 220.0f;

// How many seconds the player must be stationary before the pet enters Idle (sits).
static constexpr float PetIdleTimeoutSeconds = 4.0f;

// How many seconds before the pet teleports to the player if they get too far.
// Prevents pet getting stuck behind level geometry.
static constexpr float PetTeleportDistanceThreshold = 1200.0f;

// Niagara particle system — Kenai tail wisp emission rate (particles per second).
static constexpr float KenaiTailWispEmissionRate = 8.0f;

// Emissive intensity for Diesel's white spectral markings.
// 1.0 = no glow, 2.0+ = visible bloom in Vethkarr ice lighting.
static constexpr float DieselSpectralGlowIntensity = 2.4f;

// Nullrift flicker effect — how strongly Kenai's sprite alpha pulses at Stage 3+.
// 0.0 = no flicker, 1.0 = full flicker. Diesel is always 0.0 (immune).
static constexpr float PetNullriftFlickerAmplitude = 0.35f;
```

---

### 3. VPetData.h (New File — UDataAsset)

**File:** `Source/Valdruun/Pets/VPetData.h`  
**Inherits:** UDataAsset  
**Purpose:** Defines one pet. Two assets created in editor: DA_Pet_Kenai, DA_Pet_Diesel.

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"       // for EVPetType
#include "VPetData.generated.h"

/**
 * UVPetData — Data asset defining a single cosmetic pet companion.
 * Create one of these in the editor per pet (DA_Pet_Kenai, DA_Pet_Diesel).
 * The VPetFollowerSubsystem reads these assets to spawn and configure pets.
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVPetData : public UDataAsset
{
    GENERATED_BODY()

public:

    // Unique ID used in save data and quest flags (e.g. "Kenai", "Diesel")
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName PetID;

    // Name shown in UI (e.g. "Kenai", "Diesel")
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    // Flavor text shown in the pet selection menu (mythology note)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText MythologyDescription;

    // Cat or Dog — used for animation set selection in Blueprint
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EVPetType PetType = EVPetType::Cat;

    // -----------------------------------------------------------------------
    // Sprite & Visual

    // The overworld sprite flipbook for this pet (walk, idle, sit animations)
    // Paper2D Flipbook — assign in editor
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    class UPaperFlipbook* OverworldFlipbook = nullptr;

    // Emissive color for the eye-light particle (additive blend)
    // Kenai: amber (#E8A020), Diesel: ice-white (#A8D4F0)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FLinearColor EyeLightColor = FLinearColor(1.0f, 0.63f, 0.13f, 1.0f);

    // Niagara system for tail/marking effects
    // Kenai: bioluminescent wisp system | Diesel: spectral shimmer on markings
    // Can be null if no particle effect is needed
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    class UNiagaraSystem* TrailParticleSystem = nullptr;

    // Emissive intensity for marking glow (used by dynamic material instance)
    // Kenai default: 0.0 (no body glow, tail wisps are separate Niagara)
    // Diesel default: 2.4 (spectral white markings)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    float MarkingGlowIntensity = 0.0f;

    // Whether this pet visually flickers at Nullrift Stage 3+ corruption
    // Kenai: true (she flickers — she's not immune)
    // Diesel: false (she absorbs it, zero reaction)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    bool bFlickersNearNullrift = false;

    // -----------------------------------------------------------------------
    // Follow Behavior

    // 3D offset from the player's position where this pet tries to stand.
    // X = forward/back (negative = behind player), Y = left/right, Z = height
    // Kenai: FVector(-160, 40, 0) — slightly to the right, close
    // Diesel: FVector(-200, -50, 0) — slightly to the left, further back
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Follow")
    FVector FollowOffset = FVector(-180.0f, 0.0f, 0.0f);

    // -----------------------------------------------------------------------
    // Unlock

    // Quest flag name that unlocks this pet (set to 1 by quest system)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    FName UnlockFlagName;

    // The value the flag must equal for the unlock to trigger
    // (Always 1, but stored explicitly for clarity)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    int32 UnlockFlagValue = 1;

    // Chapter in which this pet becomes available (for display only — not gating logic)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    int32 UnlockChapter = 1;
};
```

---

### 4. VPetCompanionActor.h/.cpp (New File — AActor)

**File:** `Source/Valdruun/Pets/VPetCompanionActor.h/.cpp`  
**Inherits:** AActor  
**Purpose:** The actual in-world pet. Reads its configuration from UVPetData.
Spawned by VPetFollowerSubsystem on level load if pet is unlocked and active.

#### Header

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VTypes.h"
#include "VPetCompanionActor.generated.h"

class UVPetData;
class UPaperFlipbookComponent;
class UNiagaraComponent;
class USphereComponent;
class AVProtagonist;

/**
 * AVPetCompanionActor — The in-world cosmetic pet.
 *
 * BEHAVIOR MODEL (Breadcrumb Trail):
 *   Every tick, the protagonist's world position is pushed into a circular buffer
 *   (PositionHistory). The pet moves toward the position at index PetBreadcrumbTargetIndex.
 *   This means the pet naturally follows the exact path the player walked — it curves
 *   around corners automatically, with no NavMesh dependency.
 *
 * STATE MACHINE:
 *   Inactive  → Following  (on spawn, if protagonist exists)
 *   Following → Idle       (protagonist stationary for PetIdleTimeoutSeconds)
 *   Idle      → Following  (protagonist moves)
 *   Any state → teleport   (distance > PetTeleportDistanceThreshold)
 */
UCLASS()
class VALDRUUN_API AVPetCompanionActor : public AActor
{
    GENERATED_BODY()

public:

    AVPetCompanionActor();

    // Called every frame — drives the breadcrumb follow logic and state machine
    virtual void Tick(float DeltaTime) override;

    // Called by VPetFollowerSubsystem after spawning to inject pet configuration.
    // Must be called before BeginPlay effects are visible.
    UFUNCTION(BlueprintCallable, Category = "Pet")
    void InitializeFromData(UVPetData* InPetData);

    // The current behavior state of this pet (readable from Blueprint for animation)
    UPROPERTY(BlueprintReadOnly, Category = "Pet")
    EVPetState CurrentState = EVPetState::Inactive;

    // The data asset this pet was initialized from
    UPROPERTY(BlueprintReadOnly, Category = "Pet")
    UVPetData* PetData = nullptr;

protected:

    virtual void BeginPlay() override;

    // -----------------------------------------------------------------------
    // Components

    // Root component — simple scene component (no collision on root)
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USceneComponent* RootScene = nullptr;

    // Paper2D sprite component for the pixel art sprite
    // Billboard mode: always faces the camera (HD-2D standard)
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UPaperFlipbookComponent* SpriteComponent = nullptr;

    // Niagara particle component for tail wisps (Kenai) or spectral markings (Diesel)
    // Created at runtime if PetData->TrailParticleSystem is not null
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UNiagaraComponent* ParticleComponent = nullptr;

    // Sphere trigger for player "pet" interaction (future feature hook)
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USphereComponent* InteractionSphere = nullptr;

    // -----------------------------------------------------------------------
    // Follow system

    // Cached reference to the protagonist — set in BeginPlay
    UPROPERTY()
    AVProtagonist* FollowTarget = nullptr;

    // Circular buffer of protagonist world positions (sampled each tick at 60fps)
    // Stores up to (PetBreadcrumbHistorySeconds × 60) entries
    TArray<FVector> PositionHistory;

    // How long the protagonist has been stationary (seconds). Resets on movement.
    float StationaryTimer = 0.0f;

    // -----------------------------------------------------------------------
    // Internal helpers

    // Push the protagonist's current position into the history buffer.
    // Called every tick before moving the pet.
    void UpdatePositionHistory(float DeltaTime);

    // Move the pet toward its breadcrumb target this tick.
    void TickFollowMovement(float DeltaTime);

    // Evaluate whether to transition between Following / Idle states.
    void TickStateMachine(float DeltaTime);

    // Immediately move pet to protagonist position (used on teleport).
    void TeleportToProtagonist();

    // Apply Nullrift visual flicker if PetData->bFlickersNearNullrift is true.
    // Reads corruption level from VLeyLineSubsystem.
    void TickNullriftVisual();

    // Returns true if the protagonist has moved meaningfully this frame.
    bool IsProtagonistMoving() const;
};
```

#### Implementation Notes (cpp)

These are the behavioral rules Claude Code must follow when writing the .cpp:

**BeginPlay:**
- Find the protagonist via `GetWorld()->GetFirstPlayerController()->GetPawn()`
- Cast to `AVProtagonist`. Log an error and set state to Inactive if cast fails.
- Pre-allocate `PositionHistory` to `(PetBreadcrumbHistorySeconds * 60)` entries filled with the protagonist's starting location.
- Set `CurrentState = EVPetState::Following`.

**UpdatePositionHistory:**
- Every tick, push protagonist's `GetActorLocation()` to the front of `PositionHistory`.
- Pop the last entry if array length exceeds the max.
- If the protagonist doesn't exist (e.g. level transition), skip silently.

**TickFollowMovement:**
- Only runs when `CurrentState == EVPetState::Following`.
- Target position = `PositionHistory[FMath::Min(PetBreadcrumbTargetIndex, PositionHistory.Num() - 1)]` + `PetData->FollowOffset`.
- Move via `FMath::VInterpTo(GetActorLocation(), TargetPos, DeltaTime, PetMoveSpeed / 100.0f)`.
- Set actor location to result.
- Check distance to protagonist — if > `PetTeleportDistanceThreshold`, call `TeleportToProtagonist()` and log: `UE_LOG(LogTemp, Warning, TEXT("Pet %s teleported to player (too far)"), *PetData->PetID.ToString())`.

**TickStateMachine:**
- If protagonist is moving: reset `StationaryTimer`, ensure state is Following.
- If protagonist is stationary: increment `StationaryTimer` by DeltaTime.
- When `StationaryTimer >= PetIdleTimeoutSeconds` and state is Following: transition to Idle. Call BlueprintImplementableEvent `OnPetEnteredIdle()`.
- When stationary timer resets from Idle: transition back to Following. Call `OnPetResumedFollowing()`.

**TickNullriftVisual:**
- Only runs if `PetData->bFlickersNearNullrift == true`.
- Get `UVLeyLineSubsystem` via GameInstance.
- Query the corruption level of the player's current zone.
- At Stage 3+ (corruption value >= 0.6f): apply a sine-wave alpha flicker to the sprite's dynamic material instance using `PetNullriftFlickerAmplitude`.
- At Stage 4 (corruption >= 0.9f): double the flicker amplitude. This conveys that Kenai is uncomfortable in deep Nullrift — she doesn't leave, but she's affected.
- Diesel: skip this entire function (`bFlickersNearNullrift == false`).

**BlueprintImplementableEvents (animation hooks):**
These are declared in the header and implemented in Blueprint (BP_Pet_Kenai, BP_Pet_Diesel):
- `OnPetEnteredIdle()` — play sit-down animation
- `OnPetResumedFollowing()` — play stand-up animation
- `OnPetInitialized(UVPetData* Data)` — set sprite, attach particles, configure material

---

### 5. VPetFollowerSubsystem.h/.cpp (New File — UGameInstanceSubsystem)

**File:** `Source/Valdruun/Pets/VPetFollowerSubsystem.h/.cpp`  
**Inherits:** UGameInstanceSubsystem  
**Purpose:** Single authority for pet unlock state, active state, and spawning.
Lives for the entire game session. Persists through level transitions.

#### Header

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VPetFollowerSubsystem.generated.h"

class UVPetData;
class AVPetCompanionActor;

/**
 * UVPetFollowerSubsystem — Game-wide manager for cosmetic pet companions.
 *
 * Responsibilities:
 *   1. Track which pets are unlocked (persisted in save data)
 *   2. Track which pets are currently active/following (also persisted)
 *   3. Spawn pet actors on level load
 *   4. Despawn pets on level unload / transition
 *   5. Respond to quest flag changes to trigger unlocks
 *
 * Max 2 pets active simultaneously (one per type: cat + dog).
 */
UCLASS()
class VALDRUUN_API UVPetFollowerSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // -----------------------------------------------------------------------
    // Unlock

    // Called by quest system / level blueprints when an unlock flag fires.
    // PetID must match a registered UVPetData asset's PetID.
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void UnlockPet(FName PetID);

    // Returns true if this pet has been unlocked in the current save.
    UFUNCTION(BlueprintPure, Category = "Pets")
    bool IsPetUnlocked(FName PetID) const;

    // -----------------------------------------------------------------------
    // Active state (which pets are currently following)

    // Toggle a pet between active (following) and inactive (dismissed).
    // Only callable if pet is unlocked. Max 2 active at once.
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void SetPetActive(FName PetID, bool bActive);

    // Returns true if the pet is both unlocked AND currently following.
    UFUNCTION(BlueprintPure, Category = "Pets")
    bool IsPetActive(FName PetID) const;

    // -----------------------------------------------------------------------
    // Spawn / despawn (called by level management)

    // Spawns all currently active pets into the current world.
    // Called from VGameFlowManager or level Blueprint on level ready.
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void SpawnActivePets();

    // Despawns all currently spawned pet actors (called before level transitions).
    UFUNCTION(BlueprintCallable, Category = "Pets")
    void DespawnAllPets();

    // -----------------------------------------------------------------------
    // Data registry (Brenden assigns these in the editor on the subsystem's
    // CDO or via a config data asset)

    // All pet data assets registered in the game. Assign DA_Pet_Kenai and
    // DA_Pet_Diesel here in the editor via the Game Instance default object.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pets|Registry")
    TArray<UVPetData*> RegisteredPets;

    // -----------------------------------------------------------------------
    // Save integration (called by VSaveManager)

    // Packs current unlock and active state into arrays for save serialization.
    void GetSaveData(TArray<FName>& OutUnlockedIDs, TArray<FName>& OutActiveIDs) const;

    // Restores unlock and active state from loaded save data.
    void ApplySaveData(const TArray<FName>& LoadedUnlockedIDs, const TArray<FName>& LoadedActiveIDs);

private:

    // Set of pet IDs that have been unlocked
    TSet<FName> UnlockedPetIDs;

    // Set of pet IDs currently set to active (following)
    TSet<FName> ActivePetIDs;

    // Currently spawned pet actors (keyed by PetID)
    TMap<FName, TWeakObjectPtr<AVPetCompanionActor>> SpawnedPetActors;

    // Find a registered UVPetData by PetID. Returns nullptr if not found.
    // Logs an error if PetID is not registered.
    UVPetData* FindPetData(FName PetID) const;

    // Spawn a single pet actor for the given data asset.
    // Returns the spawned actor or nullptr on failure.
    AVPetCompanionActor* SpawnPetActor(UVPetData* Data);
};
```

#### Implementation Notes (cpp)

**Initialize:**
- No spawn on Initialize — world may not be ready. Spawn happens via `SpawnActivePets()`.
- Log: `UE_LOG(LogTemp, Log, TEXT("VPetFollowerSubsystem initialized. %d pets registered."), RegisteredPets.Num())`

**UnlockPet:**
- Validate PetID exists in `RegisteredPets` via `FindPetData()`. Log error and return if not found.
- Add PetID to `UnlockedPetIDs`.
- Do NOT auto-activate — just unlock. The unlock scene handles visual presentation separately.
- Notify `VSaveManager` that save state has changed (call `VSaveManager->MarkDirty()`).
- Broadcast a delegate `OnPetUnlocked(FName PetID)` that Blueprint and UI can bind to (for unlock notification widget).

**SetPetActive:**
- Check `IsPetUnlocked(PetID)` first. Log warning and return false if not unlocked.
- If `bActive == true` and already active: do nothing.
- If `bActive == true`: add to `ActivePetIDs`. If `SpawnedPetActors` contains a valid actor for this ID, set its state to Following. Otherwise call `SpawnPetActor`.
- If `bActive == false`: remove from `ActivePetIDs`. If a spawned actor exists, destroy it. Remove from `SpawnedPetActors`.
- Notify `VSaveManager->MarkDirty()`.

**SpawnActivePets:**
- Iterate `ActivePetIDs`. For each, call `SpawnPetActor(FindPetData(ID))`.
- If an actor for that ID already exists in `SpawnedPetActors` and is valid: skip (already spawned).
- Log count: `UE_LOG(LogTemp, Log, TEXT("VPetFollowerSubsystem: Spawned %d pets."), SpawnCount)`

**DespawnAllPets:**
- Iterate `SpawnedPetActors`. Destroy each valid actor. Clear the map.
- Do NOT clear `UnlockedPetIDs` or `ActivePetIDs` — this is just a world-cleanup operation.

**SpawnPetActor:**
- Spawn location: protagonist's current location. If protagonist not found, spawn at `FVector::ZeroVector` and log a warning.
- `GetWorld()->SpawnActor<AVPetCompanionActor>(AVPetCompanionActor::StaticClass(), SpawnTransform)`
- Call `SpawnedActor->InitializeFromData(Data)` after spawning.
- Add to `SpawnedPetActors` map.
- Return the actor.

---

### 6. VValdruunSaveGame.h additions

**Add to existing VValdruunSaveGame.h — DO NOT recreate. Append within the save data block.**

```cpp
// --- PET COMPANION SAVE DATA (Phase 15) ---

// Pet IDs that have been unlocked by the player (e.g. "Kenai", "Diesel")
// Saved as FName array — compact and safe for DataTable refactors
UPROPERTY(SaveGame)
TArray<FName> UnlockedPetIDs;

// Pet IDs currently set to active (following the player)
// Subset of UnlockedPetIDs
UPROPERTY(SaveGame)
TArray<FName> ActivePetIDs;
```

---

### 7. VSaveManager.cpp additions

**In the Save function (wherever protagonist/companion data is written):**
```cpp
// Save pet state via subsystem
if (UVPetFollowerSubsystem* PetSub = GameInstance->GetSubsystem<UVPetFollowerSubsystem>())
{
    PetSub->GetSaveData(SaveGame->UnlockedPetIDs, SaveGame->ActivePetIDs);
}
```

**In the Load function (wherever companion data is restored):**
```cpp
// Restore pet state
if (UVPetFollowerSubsystem* PetSub = GameInstance->GetSubsystem<UVPetFollowerSubsystem>())
{
    PetSub->ApplySaveData(SaveGame->UnlockedPetIDs, SaveGame->ActivePetIDs);
}
```

---

### 8. Quest Flag Integration

These flag names must be set by the quest system / level Blueprints at the appropriate moments.  
Claude Code does not write the quest trigger logic itself (that lives in level Blueprint or dialogue nodes)
but these are the canonical flag names the system listens for.

| Flag Name | Set By | When | Value |
|-----------|--------|------|-------|
| `"Pet_Kenai_Unlocked"` | Level Blueprint (Maren ruins zone) | Player enters `ZoneName = "MarenRuins_Kelp"` boundary | `1` |
| `"Pet_Diesel_Unlocked"` | VQuestManager post-boss hook | After `"Ch6_ArchonValdris_Defeated"` fires and reward screen dismisses | `1` |
| `"Kenai_MarenElder_Seen"` | VDialogueManager (DisplaySetsFlagName on node) | Optional NPC dialogue node plays | `1` |

**Connecting unlock to VPetFollowerSubsystem:**  
In the level Blueprint (or wherever `VQuestManager::SetFlag` is called for these flags),
immediately after setting the flag also call:
```cpp
UVPetFollowerSubsystem* PetSub = GetGameInstance()->GetSubsystem<UVPetFollowerSubsystem>();
PetSub->UnlockPet(FName("Kenai"));  // or "Diesel"
PetSub->SetPetActive(FName("Kenai"), true); // auto-activate on first unlock
```
Auto-activating on first unlock means the pet immediately starts following.
The player can toggle this off later in the menu.

---

### 9. Build.cs additions

The Pets module needs Paper2D and Niagara. Add to `Valdruun.Build.cs`:
```csharp
PublicDependencyModuleNames.AddRange(new string[] {
    // ... existing entries ...
    "Paper2D",
    "Niagara"
});
```

---

### 10. Module folder registration

Add `Pets/` to the module structure in CLAUDE.md under `Source/Valdruun/`:
```
├── Pets/
│   ├── VPetData              Pet definition data asset
│   ├── VPetFollowerSubsystem Unlock state, spawn management (GameInstanceSubsystem)
│   └── VPetCompanionActor    In-world pet actor (breadcrumb follow, state machine)
```

---

## NPC Friends — Architecture

### Using the existing DT_NPCs DataTable

No new DataTable is needed. Friend NPCs use `DT_NPCs`, which already exists per Phase 48.

When adding a friend as an NPC, Brenden fills out one row in `DT_NPCs` with these fields.
The row struct (`FVNPCRowData`) needs the following fields — add them if not already present:

```cpp
// In VQuestData.h or wherever the NPC row struct lives — add these fields:

// Whether this NPC was designed around a real person (Brenden's friends)
// This is a flag for Brenden's reference only — no gameplay effect
UPROPERTY(EditDefaultsOnly, Category = "Identity")
bool bIsPlayerFriend = false;

// Real-world reference name (Brenden only — not shown in-game)
UPROPERTY(EditDefaultsOnly, Category = "Identity")
FString RealPersonReference;

// Which kingdom this NPC lives in (matches VKingdomIDs namespace)
UPROPERTY(EditDefaultsOnly, Category = "Location")
FName HomeKingdomID;

// Which city this NPC is found in (matches city FNames in VCityStanding)
UPROPERTY(EditDefaultsOnly, Category = "Location")
FName HomeCityID;

// Which chapter this NPC first becomes available for interaction
UPROPERTY(EditDefaultsOnly, Category = "Unlock")
int32 FirstAvailableChapter = 1;

// Reference to this NPC's speaker portrait data (for dialogue system)
UPROPERTY(EditDefaultsOnly, Category = "Dialogue")
UVSpeakerDisplayData* SpeakerData = nullptr;

// Root dialogue node to start when player interacts with this NPC
UPROPERTY(EditDefaultsOnly, Category = "Dialogue")
UVDialogueData* RootDialogue = nullptr;
```

### Adding a Friend NPC — the workflow

1. Open `DT_NPCs` in the UE5 editor
2. Add a new row, fill in: NPCID (unique FName), DisplayName, HomeKingdomID, HomeCityID, FirstAvailableChapter
3. Set `bIsPlayerFriend = true` and fill `RealPersonReference` (Brenden's note only)
4. Create a `UVSpeakerDisplayData` asset for their portrait (Phase 13 system)
5. Create a `UVDialogueData` asset for their dialogue tree (Phase 13 system)
6. Place a `BP_NPC_Base` actor in the appropriate level, point its NPC Row ID to this row
7. Done — no code changes needed. The NPC row drives everything.

This means adding any friend as an NPC is a pure editor task after Phase 15 is complete.

---

## Editor Assets to Create

Brenden creates these in the UE5 editor after Claude Code finishes the C++:

| Asset | Type | Location | Notes |
|-------|------|----------|-------|
| `DA_Pet_Kenai` | UVPetData | Content/Pets/ | Fill all fields per spec above |
| `DA_Pet_Diesel` | UVPetData | Content/Pets/ | Fill all fields per spec above |
| `BP_Pet_Kenai` | Blueprint (child of AVPetCompanionActor) | Content/Pets/ | Implement animation BlueprintImplementableEvents |
| `BP_Pet_Diesel` | Blueprint (child of AVPetCompanionActor) | Content/Pets/ | Implement animation BlueprintImplementableEvents |
| `NS_KenaiTailWisps` | Niagara System | Content/Pets/VFX/ | Three tail wisp emitters, bioluminescent blue-green |
| `NS_DieselSpectralMarkings` | Niagara System | Content/Pets/VFX/ | Emissive shimmer on white marking areas |
| `MI_Pet_Kenai` | Material Instance | Content/Pets/Materials/ | Dynamic instance with EyeGlow + NullriftFlicker params |
| `MI_Pet_Diesel` | Material Instance | Content/Pets/Materials/ | Dynamic instance with SpectralGlow emissive param |

---

## Phase 15 Summary for CLAUDE.md

Add this entry to the phase log in CLAUDE.md:

```
### Phase 15 — Cosmetic Pet Companion System

New folder: Source/Valdruun/Pets/

New files:
- VPetData.h               (UDataAsset — one per pet)
- VPetFollowerSubsystem.h/.cpp  (UGameInstanceSubsystem — unlock/spawn/save)
- VPetCompanionActor.h/.cpp     (AActor — breadcrumb follower, state machine, Niagara)

Existing file amendments:
- VTypes.h         → Add EVPetType, EVPetState enums
- VGameConstants.h → Add pet follow / particle constants
- VValdruunSaveGame.h → Add UnlockedPetIDs, ActivePetIDs arrays
- VSaveManager.cpp → Wire GetSaveData / ApplySaveData calls
- Valdruun.Build.cs → Add "Paper2D", "Niagara" dependencies

Pets defined:
- Kenai (Nekomata three-tailed cat): unlocks in Maren early game
  Flag: "Pet_Kenai_Unlocked" — set when player enters MarenRuins_Kelp zone
- Diesel (Barghest phantom hound): unlocks in Chapter 6 Vethkarr
  Flag: "Pet_Diesel_Unlocked" — set after "Ch6_ArchonValdris_Defeated" fires

Key design rules:
- No NavMesh dependency — breadcrumb position history trail follow
- Max 2 pets active simultaneously
- Pets persist through save/load via VValdruunSaveGame arrays
- Diesel is Nullrift-immune (bFlickersNearNullrift = false)
- Kenai flickers at Nullrift Stage 3+ (bFlickersNearNullrift = true)
- All follow constants in VGameConstants.h — no magic numbers in actor code
- Blueprint subclasses handle all animation logic (C++ = behavior; Blueprint = visual)
```

---

## Visual Integration Summary

| Condition | Kenai | Diesel |
|-----------|-------|--------|
| Maren deep ocean lighting | Tail wisps match bioluminescent palette natively | Not present yet |
| Rimvael Vethkarr lighting | Normal follow | White markings match aurora ice-blue (#A8D4F0) |
| Nullrift Stage 1–2 | Normal | Normal (immune) |
| Nullrift Stage 3 | Sprite alpha flickers (0.35 amplitude) | No reaction — absorbs it |
| Nullrift Stage 4 (The Hush) | Double flicker amplitude | No reaction |
| Burst Phase (combat area) | Pets are hidden during combat — purely overworld | Same |

**Pets are hidden during combat.**  
No code is needed for this — they simply don't spawn in combat zones.
Add `DespawnAllPets()` to the pre-combat transition in `VGameFlowManager`
and `SpawnActivePets()` to the post-combat return hook.
