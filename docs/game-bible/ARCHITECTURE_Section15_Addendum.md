# ARCHITECTURE.md — Section 15 Addendum
## Cosmetic Pet Companion System

**Append this as Section 15 in ARCHITECTURE.md**

---

## 15. Cosmetic Pet Companion System

### UVPetData
**File:** `Source/Valdruun/Pets/VPetData.h`
**Inherits from:** UDataAsset
**Purpose:** Data definition for one cosmetic pet. Assigned in editor.
Two assets: DA_Pet_Kenai, DA_Pet_Diesel.

```
Key fields:
- PetID: FName                        "Kenai" | "Diesel"
- DisplayName: FText
- MythologyDescription: FText         Flavor text for menu
- PetType: EVPetType                  Cat | Dog
- OverworldFlipbook: UPaperFlipbook*  Walk/idle/sit sprite sheet
- EyeLightColor: FLinearColor         Additive light color for eyes
- TrailParticleSystem: UNiagaraSystem* Tail wisps (Kenai) | spectral shimmer (Diesel)
- MarkingGlowIntensity: float          0.0 (Kenai) | 2.4 (Diesel)
- bFlickersNearNullrift: bool          true (Kenai) | false (Diesel)
- FollowOffset: FVector               Per-pet position offset behind player
- UnlockFlagName: FName               "Pet_Kenai_Unlocked" | "Pet_Diesel_Unlocked"
- UnlockFlagValue: int32              Always 1
- UnlockChapter: int32                Display only — not logic gating
```

---

### AVPetCompanionActor
**File:** `Source/Valdruun/Pets/VPetCompanionActor.h/.cpp`
**Inherits from:** AActor
**Purpose:** The in-world cosmetic pet sprite and behavior.

```
Components:
- USceneComponent*          RootScene (no collision on root)
- UPaperFlipbookComponent*  SpriteComponent (billboard, always faces camera)
- UNiagaraComponent*        ParticleComponent (created if TrailParticleSystem set)
- USphereComponent*         InteractionSphere (future "pet" interaction hook)

Follow system — Breadcrumb Trail:
  Every tick: protagonist's world position pushed into PositionHistory (TArray<FVector>)
  Max history size: PetBreadcrumbHistorySeconds × 60 entries
  Pet moves toward: PositionHistory[PetBreadcrumbTargetIndex] + PetData->FollowOffset
  Movement: FMath::VInterpTo — smooth, speed-controlled
  Teleport: fires if distance to protagonist > PetTeleportDistanceThreshold (1200 UE units)
  No NavMesh dependency. No AI module usage.

State machine (EVPetState):
  Inactive    → Following   : on spawn, protagonist found
  Following   → Idle        : protagonist stationary >= PetIdleTimeoutSeconds (4.0s)
  Idle        → Following   : protagonist moves again
  Any state   → teleport    : overshoot guard on distance threshold

Nullrift visual (Kenai only):
  Reads corruption level from UVLeyLineSubsystem
  Stage 3+ (>= 0.6): sine-wave alpha flicker on sprite material, amplitude 0.35
  Stage 4  (>= 0.9): amplitude × 2
  Diesel: this function is fully skipped (bFlickersNearNullrift = false)

BlueprintImplementableEvents (animation hooks for BP_Pet_Kenai, BP_Pet_Diesel):
  OnPetInitialized(UVPetData* Data)   Set sprite, attach particles, configure material
  OnPetEnteredIdle()                   Play sit animation
  OnPetResumedFollowing()              Play stand animation
```

---

### UVPetFollowerSubsystem
**File:** `Source/Valdruun/Pets/VPetFollowerSubsystem.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Single authority for unlock, active, and spawn state. Persists all session.

```
State:
- UnlockedPetIDs: TSet<FName>
- ActivePetIDs: TSet<FName>
- SpawnedPetActors: TMap<FName, TWeakObjectPtr<AVPetCompanionActor>>

Key functions:
- UnlockPet(FName)          Add to UnlockedPetIDs, mark save dirty
- IsPetUnlocked(FName)      → bool
- SetPetActive(FName, bool) Toggle follow, spawn/destroy actor, mark save dirty
- IsPetActive(FName)        → bool
- SpawnActivePets()         Called on level-ready by VGameFlowManager
- DespawnAllPets()          Called pre-combat + pre-level-transition by VGameFlowManager
- GetSaveData(...)          Called by VSaveManager on save
- ApplySaveData(...)        Called by VSaveManager on load

Broadcast delegate:
- OnPetUnlocked(FName PetID)   UI and level Blueprint can bind for unlock animation

Rules:
- Max 2 pets active (enforced by: 1 cat slot + 1 dog slot — different EVPetType)
- Auto-activates on first unlock (player immediately gets the pet)
- Player can toggle off via menu (SetPetActive false)
```

---

### Integration Points

```
VValdruunSaveGame.h
  + UnlockedPetIDs: TArray<FName>
  + ActivePetIDs: TArray<FName>

VSaveManager.cpp
  Save: PetFollowerSubsystem->GetSaveData(SaveGame->UnlockedPetIDs, SaveGame->ActivePetIDs)
  Load: PetFollowerSubsystem->ApplySaveData(LoadedUnlockedIDs, LoadedActiveIDs)

VGameFlowManager
  Pre-combat hook:        VPetFollowerSubsystem->DespawnAllPets()
  Post-combat hook:       VPetFollowerSubsystem->SpawnActivePets()
  Level-ready hook:       VPetFollowerSubsystem->SpawnActivePets()
  Level-transition hook:  VPetFollowerSubsystem->DespawnAllPets()

VQuestManager / Level Blueprint
  After zone boundary overlap (MarenRuins_Kelp):
    QuestManager->SetFlag("Pet_Kenai_Unlocked", 1)
    PetFollowerSubsystem->UnlockPet("Kenai")
    PetFollowerSubsystem->SetPetActive("Kenai", true)

  After "Ch6_ArchonValdris_Defeated" fires + reward dismissed:
    QuestManager->SetFlag("Pet_Diesel_Unlocked", 1)
    PetFollowerSubsystem->UnlockPet("Diesel")
    PetFollowerSubsystem->SetPetActive("Diesel", true)

VTypes.h additions:
  EVPetType  { Cat, Dog }
  EVPetState { Inactive, Following, Idle, PickedUp }

VGameConstants.h additions:
  PetFollowDistanceDefault, PetBreadcrumbHistorySeconds, PetBreadcrumbTargetIndex,
  PetMoveSpeed, PetIdleTimeoutSeconds, PetTeleportDistanceThreshold,
  KenaiTailWispEmissionRate, DieselSpectralGlowIntensity, PetNullriftFlickerAmplitude

Valdruun.Build.cs additions:
  "Paper2D", "Niagara"
```

---

### Quest Flags Reference

| Flag Name | Value | Set When |
|-----------|-------|----------|
| `"Pet_Kenai_Unlocked"` | 1 | Player enters MarenRuins_Kelp zone boundary (Act 1) |
| `"Pet_Diesel_Unlocked"` | 1 | After Ch6_ArchonValdris_Defeated + reward dismissed |
| `"Kenai_MarenElder_Seen"` | 1 | Optional elder NPC dialogue in Maren city (display flag) |

---

### NPC Friends — DT_NPCs Row Template

Friends-as-NPCs use the existing DT_NPCs DataTable.
Add these fields to FVNPCRowData if not present:

```
bIsPlayerFriend: bool         Brenden's reference flag only (no gameplay effect)
RealPersonReference: FString  Real name note for Brenden (not shown in game)
HomeKingdomID: FName          Kingdom FName (matches VKingdomIDs namespace)
HomeCityID: FName             City FName (matches VCityStanding city names)
FirstAvailableChapter: int32  Chapter gating for NPC availability
SpeakerData: UVSpeakerDisplayData*  Portrait + voice (Phase 13 system)
RootDialogue: UVDialogueData*       Dialogue tree (Phase 13 system)
```

Adding a friend NPC = one DataTable row + one SpeakerDisplayData asset +
one DialogueData asset + one BP_NPC_Base placement in the level map.
Zero C++ changes required per friend added.
