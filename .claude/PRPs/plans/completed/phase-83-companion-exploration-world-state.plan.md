# Plan: Phase 83 — Companion Exploration Abilities & World State Systems

## Summary
Implements 8 companion exploration abilities (passive detection, proximity scanning, interactable analysis), post-boss zone transformations, zone-wide elemental terrain modifiers, an examine system for lore-tagged world objects, and NPC schedule exceptions for scripted world-state events.

## User Story
As a player exploring Valdruun, I want companions to react meaningfully to the world around me — detecting threats before I see them, revealing hidden paths, and changing the ambient state of zones after major story beats — so that the world feels alive and companions feel indispensable outside of combat.

## Problem → Solution
Static companions with no exploration role → 8 companions with specific detection/insight abilities that gate on approval tier and zone context.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (lines 1714–1863)
- **PRD Phase**: Phase 83
- **Estimated Files**: 11 new files (8 .h/.cpp pairs + 3 header-only DataAssets)

---

## UX Design

### Before
N/A — internal C++ gameplay systems. No direct UI except BIE/delegate callbacks.

### After
N/A — Blueprint wires companion portrait indicators, minimap marks, and examine popups via BIEs.

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Veilbound NPC nearby | Nothing | Portrait indicator fires (Cassin) | Range 20u, Bond: 35u |
| Hidden encounter nearby | Nothing | Minimap marker + ear animation (Keth) | Range 30u, Bond: 50u |
| Durmghal wall interact | Normal examine | Passage/ore reveal (Voss) | OnInteract trigger |
| Post-Archon zone | Same NPCs | Zone NPCs celebrate/grieve, ambience changes | VPostBossWorldState |
| Examine object | Nothing | Popup text with optional companion comment | VExamineSystem |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Companions/VCompanionManager.h` | all | IsCompanionActive(), GetActiveParty() |
| P0 | `Valdruun/Source/VGame/Companions/VApprovalSystem.h` | all | IsAtLeastTier(), EVApprovalTier thresholds |
| P0 | `Valdruun/Source/VGame/Interaction/IVInteractable.h` | all | Examine must implement this interface |
| P0 | `Valdruun/Source/VGame/World/VZoneData.h` | all | Adding TerrainModifiers array, Phase sections |
| P0 | `Valdruun/Source/VGame/NPC/VNPCScheduleExecutor.h` | all | How to layer exceptions on dispatch |
| P1 | `Valdruun/Source/VGame/Companions/VBanterManager.h` | all | FVBanterLine struct reuse pattern |
| P1 | `Valdruun/Source/VGame/Combat/VEnvironmentalHazardSystem.h` | all | Pattern for per-character effect application |
| P1 | `Valdruun/Source/VGame/World/VLeyLineSubsystem.h` | 143–166 | GetZoneNullriftLevel() API |
| P1 | `Valdruun/Source/VGame/NPC/VNPCData.h` | all | FVScheduleSlot, EVNPCType |
| P1 | `Valdruun/Source/VGame/Core/VGameEventDispatcher.h` | all | Delegate binding pattern; OnBossDefeated wiring |
| P2 | `Valdruun/Source/VGame/World/VUnderwaterMovementComponent.h` | all | UActorComponent pattern with TickComponent |
| P2 | `Valdruun/Source/VGame/Combat/VBossArenaSystem.h` | all | UGameInstanceSubsystem pattern for global state |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | last 100 lines | Phase numbering and constant block format |
| P2 | `Valdruun/Source/VGame/VTypes.h` | last 100 lines | Enum addition pattern + Phase block comments |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: VCompanionRelationshipManager.h:53
UCLASS()
class VGAME_API UVCompanionRelationshipManager : public UGameInstanceSubsystem

// SOURCE: VUnderwaterMovementComponent.h
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVUnderwaterMovementComponent : public UActorComponent

// SOURCE: VBanterData.h
UCLASS(BlueprintType)
class VGAME_API UVBanterData : public UPrimaryDataAsset

// DataAsset naming: UVCompanionAbilityData : public UDataAsset (NOT UPrimaryDataAsset,
// per VEnvironmentalHazardSystem pattern — not needing Asset Manager FPrimaryAssetId)
```

### COMPONENT_TICK_PATTERN
```cpp
// SOURCE: VUnderwaterMovementComponent.h/.cpp
// Tick disabled at construction; enabled only when needed
UVUnderwaterMovementComponent::UVUnderwaterMovementComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // enabled on enter
}

// OnConditionMet: SetComponentTickEnabled(true)
// OnConditionCleared: SetComponentTickEnabled(false)
// Zero overhead when idle
```

### ERROR_LOGGING
```cpp
// SOURCE: VNPCScheduleExecutor.cpp (pattern from Phase 61 notes)
// UE_LOG(LogTemp, Warning, TEXT("[VClassName] Method: specific problem. Details: %s"), *Detail);
// UE_LOG(LogTemp, Log, TEXT("[VClassName] Method: normal info."));
// All error states logged — never silently fail (CLAUDE.md rule)
```

### GAMEINSTANCE_SUBSYSTEM
```cpp
// SOURCE: VBossArenaSystem.h
UCLASS()
class VGAME_API UVBossArenaSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    // Bind to VGameEventDispatcher delegates in Initialize()
    // Unbind + cleanup in Deinitialize()
};
```

### DELEGATE_DECLARATION
```cpp
// SOURCE: VEnvironmentalHazardSystem.h:14
// Declare BEFORE the UCLASS() block. UHT requires delegates before their referencing class.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnCompanionAbilityTriggered,
    FName, CompanionID,
    FName, AbilityID);
```

### DATAASSET_STRUCT
```cpp
// SOURCE: VBanterData.h
UCLASS(BlueprintType)
class VGAME_API UVBanterData : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName SpeakerID;
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
        meta = (ClampMin = "0.0"))
    float LineCooldownSeconds = 120.0f;
};
```

### INTERACTABLE_IMPLEMENTATION
```cpp
// SOURCE: IVInteractable.h + VChestInteractable.h
class VGAME_API AVExamineInteractable
    : public AActor
    , public IVInteractable
{
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
    virtual FText GetInteractPromptText_Implementation() const override;
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;
};
```

### VZONE_DATA_EXTENSION_PATTERN
```cpp
// SOURCE: VZoneData.h — PhaseN comment blocks
// Always add a comment block header, then the new UPROPERTY:
// ─── ELEMENTAL TERRAIN (Phase 83) ────────────────────────────────────────────
// (description comment)
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Terrain (Phase 83)")
TArray<EVTerrainModifierType> TerrainModifiers;
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Source/VGame/Companions/VCompanionAbilityData.h` | CREATE | UDataAsset for per-companion exploration ability config |
| `Source/VGame/Companions/VCompanionExplorationAbility.h/.cpp` | CREATE | UActorComponent; proximity/passive/interact ability runtime |
| `Source/VGame/World/VPostBossWorldState.h/.cpp` | CREATE | UGameInstanceSubsystem; zone state after each Archon kill |
| `Source/VGame/World/VElementalTerrainSystem.h/.cpp` | CREATE | UGameInstanceSubsystem; zone-wide elemental modifiers |
| `Source/VGame/World/VExamineData.h` | CREATE | UDataAsset for examine popup content |
| `Source/VGame/World/VExamineSystem.h/.cpp` | CREATE | AActor + IVInteractable; examine interact handler |
| `Source/VGame/NPC/VNPCScheduleExceptionSystem.h/.cpp` | CREATE | UGameInstanceSubsystem; scripted NPC exceptions |
| `Source/VGame/VTypes.h` | UPDATE | Add Phase 83 enum block: EVExplorationTrigger, EVTerrainModifierType, EVScheduleExceptionType |
| `Source/VGame/VGameConstants.h` | UPDATE | Add Phase 83 constant block |
| `Source/VGame/World/VZoneData.h` | UPDATE | Add TerrainModifiers TArray field (Phase 83 section) |

## NOT Building
- Blueprint wiring (per memory: Blueprint hookup is noted in IMPORTANT sections only)
- VWorldStateManager (mentioned in spec but not defined — use VGameEventDispatcher broadcast instead)
- Actual VFX/Spine animation implementation (fires BIEs; Blueprint handles visuals)
- Quest addition logic for Keth's hunt quest (fires OnKethHuntQuestReady BIE; Blueprint calls VQuestManager)
- Saving examine "already read" state (not specified in GDD, scope creep risk)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Add Phase 83 Enums

- **ACTION**: Add a Phase 83 enum block after the Phase 82 block at the bottom of VTypes.h
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 83 — Companion Exploration, World State, Elemental Terrain ────────
  
  /**
   * EVExplorationTrigger — how a companion exploration ability activates.
   * Passive: checked every TickComponent call (always active, no player input).
   * OnProximity: checked per tick, fires once on entering range (resets on exit).
   * OnInteract: fires when the player presses Interact near a tagged actor.
   */
  UENUM(BlueprintType)
  enum class EVExplorationTrigger : uint8
  {
      Passive     UMETA(DisplayName = "Passive"),
      OnProximity UMETA(DisplayName = "On Proximity"),
      OnInteract  UMETA(DisplayName = "On Interact")
  };
  
  /**
   * EVTerrainModifierType — the zone-wide elemental terrain flavor.
   * Multiple values can coexist in a single zone's TerrainModifiers array.
   * VElementalTerrainSystem reads this to apply passive combat modifiers.
   */
  UENUM(BlueprintType)
  enum class EVTerrainModifierType : uint8
  {
      None        UMETA(DisplayName = "None"),
      FireZone    UMETA(DisplayName = "Fire Zone"),
      IceZone     UMETA(DisplayName = "Ice Zone"),
      NullZone    UMETA(DisplayName = "Null Zone"),
      WaterZone   UMETA(DisplayName = "Water Zone"),
      EarthZone   UMETA(DisplayName = "Earth Zone"),
      LightZone   UMETA(DisplayName = "Light Zone"),
      ShadowZone  UMETA(DisplayName = "Shadow Zone")
  };
  
  /**
   * EVScheduleExceptionType — how the exception overrides the normal NPC schedule.
   * HideNPC: actor hidden and collision disabled for the exception duration.
   * ForceLocation: NPC navigates to ForcedPosition instead of their schedule slot.
   * ForceDialogue: NPC uses ForcedDialogueID asset instead of their default dialogue.
   * AddNPC: spawns a new NPC actor at ForcedPosition (NPCCharacterClass must be set).
   */
  UENUM(BlueprintType)
  enum class EVScheduleExceptionType : uint8
  {
      HideNPC        UMETA(DisplayName = "Hide NPC"),
      ForceLocation  UMETA(DisplayName = "Force Location"),
      ForceDialogue  UMETA(DisplayName = "Force Dialogue"),
      AddNPC         UMETA(DisplayName = "Add NPC")
  };
  ```
- **GOTCHA**: Enums go BEFORE the UCLASS block using them. UHT requires forward-order declaration. Place all three adjacent in the Phase 83 block.
- **VALIDATE**: File compiles without UHT error. New enum values visible in editor dropdowns.

---

### Task 2: VGameConstants.h — Add Phase 83 Constants

- **ACTION**: Add a `// ─── Phase 83` block after the Phase 82 block
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 83 — Companion Exploration, World State, Elemental Terrain ────────

  /** Distance (cm) at which Cassin detects Veilbound NPCs. */
  constexpr float CassinVeilboundDetectionRange = 2000.0f; // 20 in-game units ≈ 2000 cm

  /** Distance (cm) at which Cassin detects Veilbound NPCs at Bond tier. */
  constexpr float CassinVeilboundDetectionRangeBond = 3500.0f;

  /** Distance (cm) at which Keth detects hidden encounters. */
  constexpr float KethHiddenEncounterRange = 3000.0f;

  /** Distance (cm) at which Keth detects hidden encounters at Bond tier. */
  constexpr float KethHiddenEncounterRangeBond = 5000.0f;

  /** Distance (cm) at which Talvara detects hidden Null Sanctums. */
  constexpr float TalvaraSanctumDetectionRange = 4000.0f;

  /** Probability (0–1) per turn that FireZone terrain applies Burn to vanguard row characters. */
  constexpr float TerrainFireBurnChance = 0.15f;

  /** Number of NullriftStack turns accumulated per 3 combat turns in a NullZone. */
  constexpr int32 TerrainNullZoneStackIntervalTurns = 3;

  /** Extra row movement cost (AP units) added in IceZone terrain. */
  constexpr int32 TerrainIceZoneExtraMovementCost = 1;

  /** Seconds before an examine popup auto-dismisses. */
  constexpr float ExamineAutoDismissSeconds = 5.0f;

  /** Cooldown (seconds) per companion exploration ability after triggering. */
  constexpr float CompanionAbilityDefaultCooldownSeconds = 30.0f;

  /** Global cooldown (seconds) across all companion abilities per zone. */
  constexpr float CompanionAbilityGlobalCooldownSeconds = 10.0f;
  ```
- **GOTCHA**: "20 units" in the spec is in UE5 unreal units where 1 UU = 1 cm. The spec says "20 units" meaning 20 meters = 2000 cm. Annotate the conversion in the comment so designers know.
- **VALIDATE**: All magic numbers from VEnvironmentalHazardSystem and VTypes.h spec text replaced by constants here.

---

### Task 3: VCompanionAbilityData.h — DataAsset

- **ACTION**: Create header-only `UDataAsset` subclass
- **IMPLEMENT**:
  ```cpp
  // VCompanionAbilityData.h
  // Defines the static configuration for one companion exploration ability.
  // One asset per companion: DA_CompanionAbility_Cassin, DA_CompanionAbility_Keth, etc.
  // Phase 83 — Companion Exploration Abilities

  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"      // EVExplorationTrigger, EVApprovalTier
  #include "VCompanionAbilityData.generated.h"

  UCLASS(BlueprintType)
  class VGAME_API UVCompanionAbilityData : public UDataAsset
  {
      GENERATED_BODY()
  public:
      /** FName matching VCompanionIDs namespace — e.g. "cassin". */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
      FName CompanionID;

      /** Short ability name shown in companion page tooltip. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
      FText AbilityName;

      /** One-sentence description for the companion codex entry. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
      FText AbilityDescription;

      /** How this ability fires — Passive (tick), OnProximity (range enter), OnInteract. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
      EVExplorationTrigger TriggerType = EVExplorationTrigger::Passive;

      /**
       * World-space radius (cm) for proximity and passive range checks.
       * Use VGameConstants.h companion-specific range constants — not inline values.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
          meta = (ClampMin = "100.0"))
      float ActivationRange = 2000.0f;

      /**
       * Enhanced range when the companion is at Bond approval tier.
       * Set equal to ActivationRange if there is no Bond bonus.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
          meta = (ClampMin = "100.0"))
      float BondActivationRange = 2000.0f;

      /**
       * Seconds before this ability can trigger again after firing.
       * Uses VGameConstants::CompanionAbilityDefaultCooldownSeconds as default.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
          meta = (ClampMin = "0.0"))
      float CooldownSeconds = 30.0f;

      /**
       * Minimum approval tier required for the ability to activate at all.
       * Bond-tier abilities require EVApprovalTier::Bond.
       * Most abilities require only EVApprovalTier::Guarded (always active once recruited).
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
      EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

      /**
       * Optional quest flag required for this ability to fire.
       * NAME_None = no quest gate (most abilities).
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
      FName RequiredQuestFlag = NAME_None;
  };
  ```
- **VALIDATE**: Asset can be created in editor as `DA_CompanionAbility_*`. All 8 companions can have separate assets with different trigger types and ranges.

---

### Task 4: VCompanionExplorationAbility.h/.cpp — UActorComponent

- **ACTION**: Create a UActorComponent that attaches to AVCompanion actors. Handles tick-based proximity checks and exposes Blueprint entry points for OnInteract triggers.
- **IMPLEMENT** (header):
  ```cpp
  // VCompanionExplorationAbility.h
  // UActorComponent attached to each AVCompanion.
  // Manages one companion's exploration ability: range checking, cooldown,
  // approval gate, and event broadcast.
  // Phase 83 — Companion Exploration Abilities

  #pragma once
  #include "CoreMinimal.h"
  #include "Components/ActorComponent.h"
  #include "VCompanionExplorationAbility.generated.h"

  class UVCompanionAbilityData;

  // Fires when this companion's ability triggers (proximity or interact).
  // CompanionID: the companion FName. AbilityContextID: tagged actor/zone FName.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnCompanionAbilityTriggered,
      FName, CompanionID,
      FName, AbilityContextID);

  // Fires when a Bond-tier enhanced version of the ability triggers.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnCompanionBondAbilityTriggered,
      FName, CompanionID,
      FName, AbilityContextID);

  UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
  class VGAME_API UVCompanionExplorationAbility : public UActorComponent
  {
      GENERATED_BODY()
  public:
      UVCompanionExplorationAbility();

      // ── Configuration ──────────────────────────────────────────────────────

      /** Assign in BP_VCompanion_X class defaults. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exploration Ability")
      TObjectPtr<UVCompanionAbilityData> AbilityData;

      // ── Delegates ──────────────────────────────────────────────────────────

      UPROPERTY(BlueprintAssignable, Category = "Exploration Ability")
      FVOnCompanionAbilityTriggered OnAbilityTriggered;

      UPROPERTY(BlueprintAssignable, Category = "Exploration Ability")
      FVOnCompanionBondAbilityTriggered OnBondAbilityTriggered;

      // ── Lifecycle ──────────────────────────────────────────────────────────
      virtual void BeginPlay() override;
      virtual void TickComponent(float DeltaTime, ELevelTick TickType,
          FActorComponentTickFunction* ThisTickFunction) override;

      // ── Entry Points ───────────────────────────────────────────────────────

      /**
       * Called by Blueprint or VInteractionComponent when the player interacts
       * with a tagged actor. Only fires for OnInteract trigger type.
       * No-op with log if this companion's ability uses a different trigger.
       */
      UFUNCTION(BlueprintCallable, Category = "Exploration Ability")
      void NotifyInteractWithTaggedActor(FName ActorContextID);

      /** Returns true if the ability is currently on cooldown. */
      UFUNCTION(BlueprintPure, Category = "Exploration Ability")
      bool IsOnCooldown() const;

      /** Returns elapsed cooldown progress [0,1] (1 = ready). Blueprint drives UI bar. */
      UFUNCTION(BlueprintPure, Category = "Exploration Ability")
      float GetCooldownProgress() const;

      /** Returns whether the Bond-enhanced version is currently active. */
      UFUNCTION(BlueprintPure, Category = "Exploration Ability")
      bool IsBondTierActive() const;

      // ── Animation / Voice BIE ──────────────────────────────────────────────

      /** Blueprint implements the companion animation (ear perk, glow, etc.). */
      UFUNCTION(BlueprintImplementableEvent, Category = "Exploration Ability")
      void OnAbilityAnimationRequested(FName CompanionID, FName ContextID);

      /** Blueprint fires the ability voice line via VAudioManager. */
      UFUNCTION(BlueprintImplementableEvent, Category = "Exploration Ability")
      void OnAbilityVoiceRequested(FName CompanionID, FName ContextID, bool bIsBondVariant);

  private:
      // Whether the companion is active in the player's party.
      bool CheckCompanionActive() const;
      // Whether approval gate is met.
      bool CheckApprovalGate() const;
      // Whether Bond tier is reached (for enhanced range/info).
      bool CheckBondTier() const;
      // Run proximity check for PassivePOI and OnProximity trigger types.
      void CheckPassiveTriggers();
      // Fire the ability: set cooldown, broadcast, request animation/voice.
      void TriggerAbility(FName ContextID, bool bIsBond);

      float CooldownRemaining = 0.0f;
      bool bIsAbilityActive = false;

      // Tracks whether the protagonist is currently inside the proximity range
      // (for OnProximity — prevents re-firing while staying in range).
      bool bIsInProximityRange = false;
  };
  ```
- **IMPLEMENT** (cpp outline — key methods):
  ```cpp
  // BeginPlay: cache world context, disable tick by default.
  // If TriggerType == Passive or OnProximity: SetComponentTickEnabled(true).
  // OnInteract abilities don't need tick.

  // TickComponent:
  //   CooldownRemaining -= DeltaTime; clamp >= 0.
  //   if (!CheckCompanionActive() || !CheckApprovalGate()) return;
  //   if (IsOnCooldown()) return;
  //   CheckPassiveTriggers();

  // CheckPassiveTriggers:
  //   Get protagonist location via GetWorld()->GetFirstPlayerController()->GetPawn().
  //   Determine effective range: CheckBondTier() ? AbilityData->BondActivationRange : AbilityData->ActivationRange.
  //   Scan UGameplayStatics::GetAllActorsWithTag(World, AbilityData->CompanionID + "_target") for proximity.
  //   OR use VVeilboundDetectionSystem/etc. actor tags where relevant.
  //   On enter range: if (!bIsInProximityRange) { bIsInProximityRange=true; TriggerAbility(ContextID, bBond); }
  //   On exit range: bIsInProximityRange=false.

  // TriggerAbility:
  //   CooldownRemaining = AbilityData->CooldownSeconds.
  //   bIsBond ? OnBondAbilityTriggered.Broadcast(...) : OnAbilityTriggered.Broadcast(...).
  //   OnAbilityAnimationRequested(CompanionID, ContextID). // BIE to Blueprint
  //   OnAbilityVoiceRequested(CompanionID, ContextID, bIsBond). // BIE to Blueprint
  //   UE_LOG(LogTemp, Log, TEXT("[VCompanionExplorationAbility] %s triggered for context %s"), ...)
  ```
- **GOTCHA**: The component must only tick when `TriggerType == Passive || TriggerType == OnProximity`. Enabling tick unconditionally wastes CPU. Check in BeginPlay and conditionally enable. OnInteract components have tick disabled permanently.
- **GOTCHA**: `GetAllActorsWithTag` is O(n) in actor count. Since this runs every frame, use a smaller radius pre-check (DistSquaredXY) before the tag scan. Cap the scan by disabling tick when in a safe zone.
- **VALIDATE**: Component can be attached to BP_VCompanion actors; AbilityData field shows in defaults; cooldown ticks correctly; BIEs fire in Blueprint event graph.

---

### Task 5: VExamineData.h — DataAsset

- **ACTION**: Create header-only `UDataAsset` for examine popup content
- **IMPLEMENT**:
  ```cpp
  // VExamineData.h
  // Configuration DataAsset for a single examinable world object.
  // Attach one of these to any AVExamineSystem actor to make it readable.
  // Phase 83 — Examine System

  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VExamineData.generated.h"

  UCLASS(BlueprintType)
  class VGAME_API UVExamineData : public UDataAsset
  {
      GENERATED_BODY()
  public:
      /** Unique identifier for this examine object (e.g. "examine_hearthpost_noticeboard"). */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
      FName ExamineID;

      /** Primary text shown in the popup. Supports localization via NSLOCTEXT. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
      FText ExamineText;

      /**
       * Chapter gate: popup only available from this chapter onward.
       * 0 = always available. VZoneManager::GetCurrentChapter() is checked at runtime.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content",
          meta = (ClampMin = "0", ClampMax = "9"))
      int32 RequiredChapter = 0;

      /**
       * Optional alternate text shown when AlternateRequiredFlag is set.
       * Use for post-event recontextualization (e.g. after Archon killed, notice changes).
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
      FText AlternateText;

      /**
       * Quest flag that triggers showing AlternateText instead of ExamineText.
       * NAME_None = never show alternate. Checked via VQuestManager::GetFlag().
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
      FName AlternateRequiredFlag = NAME_None;

      /**
       * Optional companion ID (e.g. "cassin") who adds a comment below the text
       * when they are in the active party. NAME_None = no companion comment.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
      FName CompanionCommentCompanionID = NAME_None;

      /**
       * The companion's comment text. Only shown if CompanionCommentCompanionID is
       * in the active party. Blank = no comment even if companion is present.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion")
      FText CompanionCommentText;
  };
  ```
- **VALIDATE**: Asset created in editor as `DA_Examine_*`. All fields editable.

---

### Task 6: VExamineSystem.h/.cpp — AActor + IVInteractable

- **ACTION**: Create an AActor that implements IVInteractable. Blueprint places `BP_VExamineInteractable` actors in levels; assigning a `UVExamineData` makes them readable.
- **IMPLEMENT** (header):
  ```cpp
  // VExamineSystem.h
  // An examinable world actor. Place in level, assign ExamineData, done.
  // Implements IVInteractable so VInteractionComponent detects it automatically.
  // Phase 83 — Examine System

  #pragma once
  #include "CoreMinimal.h"
  #include "GameFramework/Actor.h"
  #include "Interaction/IVInteractable.h"
  #include "VExamineSystem.generated.h"

  class UVExamineData;

  // Fired when the player examines this actor. Blueprint shows the popup widget.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnExamineTriggered,
      FName, ExamineID,
      FText, DisplayText,
      bool, bHasCompanionComment);

  UCLASS(BlueprintType, Blueprintable)
  class VGAME_API AVExamineSystem : public AActor, public IVInteractable
  {
      GENERATED_BODY()
  public:
      AVExamineSystem();

      /** Assign in BP_VExamineInteractable defaults or per-instance in level. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine")
      TObjectPtr<UVExamineData> ExamineData;

      UPROPERTY(BlueprintAssignable, Category = "Examine")
      FVOnExamineTriggered OnExamineTriggered;

      // ── IVInteractable ─────────────────────────────────────────────────────
      virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
      virtual FText GetInteractPromptText_Implementation() const override;
      virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;

      /**
       * Blueprint implements the popup widget display.
       * Called by Interact_Implementation after resolving display text.
       * bHasCompanionComment: true if a companion comment should be shown below.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Examine")
      void OnExaminePopupRequested(const FText& DisplayText, const FText& CompanionComment,
          bool bHasCompanionComment);

  private:
      /**
       * Resolves whether to show ExamineText or AlternateText based on quest flags.
       * Returns ExamineText if no alternate condition met.
       */
      FText ResolveDisplayText(UObject* WorldContext) const;

      /**
       * Returns true if the companion for CompanionCommentCompanionID is in the
       * active party. Returns false if CompanionCommentCompanionID == NAME_None.
       */
      bool ShouldShowCompanionComment(UObject* WorldContext) const;
  };
  ```
- **IMPLEMENT** (cpp key logic):
  ```cpp
  // Interact_Implementation:
  //   Null guard on ExamineData -> log + return.
  //   FText DisplayText = ResolveDisplayText(Interactor).
  //   bool bHasComment = ShouldShowCompanionComment(Interactor).
  //   FText CommentText = bHasComment ? ExamineData->CompanionCommentText : FText::GetEmpty().
  //   OnExamineTriggered.Broadcast(ExamineData->ExamineID, DisplayText, bHasComment).
  //   OnExaminePopupRequested(DisplayText, CommentText, bHasComment). // BIE

  // GetInteractPromptText_Implementation: return NSLOCTEXT("Valdruun", "Examine", "Examine").

  // CanInteract_Implementation:
  //   if (!ExamineData) return false.
  //   if (ExamineData->RequiredChapter > 0):
  //     check VZoneManager::GetCurrentChapter() >= RequiredChapter.
  //   return true.

  // ResolveDisplayText:
  //   if AlternateRequiredFlag != NAME_None && VQuestManager::GetFlag(Flag) != 0:
  //     return AlternateText if !AlternateText.IsEmpty() else ExamineText.
  //   return ExamineText.
  ```
- **GOTCHA**: `AVExamineSystem` is an AActor so it shows up in the level editor with a visible mesh. Blueprint subclass adds a mesh/sprite component. The C++ class intentionally has NO mesh component — designers add their own visual in Blueprint.
- **VALIDATE**: Placing `BP_VExamineInteractable` in level shows interact prompt. Pressing interact fires BIE. Chapter gate works.

---

### Task 7: VPostBossWorldState.h/.cpp — UGameInstanceSubsystem

- **ACTION**: Create a subsystem that listens to `VGameEventDispatcher::OnCombatEnded` (boss victory) and fires zone-state-change events for each Archon kill.
- **IMPLEMENT** (header):
  ```cpp
  // VPostBossWorldState.h
  // Tracks which Archon bosses have been defeated and fires zone-state-change
  // events for Blueprint to apply NPC dialogue flags, ambient audio changes,
  // and visual zone transformations.
  // Phase 83 — Post-Boss World State

  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VPostBossWorldState.generated.h"

  // Fires after a boss defeat and its world-state changes are applied.
  // BossID: matches VEnemyIDs namespace (e.g. "boss_syreth").
  // AffectedZoneIDs: zones whose NPC dialogue and ambience should update.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnBossWorldStateApplied,
      FName, BossID,
      const TArray<FName>&, AffectedZoneIDs);

  // Fires when all 7 Archons are defeated — triggers universal recovery dialogue.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnAllArchonsDefeated);

  UCLASS()
  class VGAME_API UVPostBossWorldState : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      UPROPERTY(BlueprintAssignable, Category = "World State")
      FVOnBossWorldStateApplied OnBossWorldStateApplied;

      UPROPERTY(BlueprintAssignable, Category = "World State")
      FVOnAllArchonsDefeated OnAllArchonsDefeated;

      /** Returns true if the specified boss has been defeated this session. */
      UFUNCTION(BlueprintPure, Category = "World State")
      bool IsBossDefeated(FName BossID) const;

      /** Returns true if all 7 Archon bosses have been defeated. */
      UFUNCTION(BlueprintPure, Category = "World State")
      bool AreAllArchonsDefeated() const;

      /**
       * Restores defeated boss state from save data.
       * Call from VSaveManager after loading. Fires no delegates — purely restores state.
       */
      UFUNCTION(BlueprintCallable, Category = "World State")
      void RestoreDefeatedBosses(const TArray<FName>& SavedDefeatedBossIDs);

      /**
       * Returns the list of defeated boss IDs for save serialization.
       * VSaveManager calls this during save.
       */
      UFUNCTION(BlueprintPure, Category = "World State")
      TArray<FName> GetDefeatedBossIDsForSave() const;

  private:
      void HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);
      void ApplyBossWorldState(FName BossID);
      TArray<FName> GetAffectedZonesForBoss(FName BossID) const;

      TSet<FName> DefeatedBossIDs;

      // Total archon count — matches GDD § 11 (7 Archon bosses, not 9 Null Anchors)
      static constexpr int32 ArchonCount = 7;
  };
  ```
- **IMPLEMENT** (cpp — ApplyBossWorldState):
  ```cpp
  // Boss → affected zones mapping (GDD § 11):
  // "boss_syreth"  → {"driftfall", "cloudfall"}
  // "boss_valdris" → {"frozen_archive", "vethkarr"}
  // "boss_kael"    → {"cinderhollow", "embral_wastes"}
  // "boss_elareth" → {"firstlight", "lumaveth_canopy"}
  // "boss_morruth" → {"ring_seven", "irongate"}
  // "boss_thessan" → {"sunken_wound", "maren_coast"}
  // any archon    → all city zones (universal recovery)

  // HandleCombatEnded: only processes bVictory == true.
  // Find current boss via VBossArenaSystem::GetSealedBossID().
  // If BossID == NAME_None or BossID already defeated: return.
  // DefeatedBossIDs.Add(BossID).
  // ApplyBossWorldState(BossID).
  // if (AreAllArchonsDefeated()): OnAllArchonsDefeated.Broadcast().
  ```
- **GOTCHA**: `HandleCombatEnded` signature must match `FOnCombatEnded` exactly: `(bool bVictory, int32 GoldEarned, int32 XPEarned)`. Check `VGameEventDispatcher.h` for exact delegate signature before writing `AddDynamic`.
- **GOTCHA**: `constexpr int32 ArchonCount = 7` — not in VGameConstants.h because it is a story constant unique to this one system. Per CLAUDE.md: "No magic numbers — all constants go in a central VGameConstants.h file." Move it there as `constexpr int32 ArchonBossCount = 7` if you want it shared. Since it's only used here, a static constexpr in the .cpp is acceptable.
- **VALIDATE**: After defeating a boss, `IsBossDefeated("boss_syreth")` returns true. `OnBossWorldStateApplied` fires with correct zone IDs. Delegate not fired on non-victory combat end.

---

### Task 8: VElementalTerrainSystem.h/.cpp — UGameInstanceSubsystem

- **ACTION**: Create a subsystem that queries the current zone's terrain modifiers and exposes them to VDamageCalculator and Blueprint.
- **IMPLEMENT** (header):
  ```cpp
  // VElementalTerrainSystem.h
  // Manages zone-wide elemental terrain modifiers — passive combat effects
  // distinct from per-actor VEnvironmentalHazardSystem hazard volumes.
  // Terrain modifiers are zone-wide (whole zone affected) vs. hazards (specific arena tiles).
  // Phase 83 — Elemental Terrain System

  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"  // EVTerrainModifierType
  #include "VElementalTerrainSystem.generated.h"

  UCLASS()
  class VGAME_API UVElementalTerrainSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      /**
       * Returns all active terrain modifiers for the current zone.
       * Returns empty array in safe zones or when no zone data is loaded.
       * VDamageCalculator and battle manager Blueprint call this at turn start.
       */
      UFUNCTION(BlueprintPure, Category = "Elemental Terrain")
      TArray<EVTerrainModifierType> GetCurrentTerrainModifiers() const;

      /** Returns true if the current zone has any active terrain modifiers. */
      UFUNCTION(BlueprintPure, Category = "Elemental Terrain")
      bool HasTerrainModifier(EVTerrainModifierType ModifierType) const;

      /**
       * Returns the passive burn chance for FireZone terrain.
       * Returns 0.0 if FireZone is not active in the current zone.
       * Battle manager applies this at turn start for vanguard row characters.
       */
      UFUNCTION(BlueprintPure, Category = "Elemental Terrain")
      float GetFireZoneBurnChance() const;

      /**
       * Returns the extra row movement cost for IceZone terrain.
       * Returns 0 if IceZone is not active.
       */
      UFUNCTION(BlueprintPure, Category = "Elemental Terrain")
      int32 GetIceZoneExtraMovementCost() const;

      /**
       * Returns the NullriftStack interval turns for NullZone terrain.
       * Returns 0 if NullZone is not active.
       * Battle manager applies 1 NullriftStack every N turns to all characters.
       */
      UFUNCTION(BlueprintPure, Category = "Elemental Terrain")
      int32 GetNullZoneStackInterval() const;

  private:
      void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);
      void RefreshCurrentModifiers();

      TArray<EVTerrainModifierType> CachedModifiers;
  };
  ```
- **IMPLEMENT** (cpp key methods):
  ```cpp
  // Initialize: bind to VGameEventDispatcher::OnZoneTransitioned.
  //   Then RefreshCurrentModifiers() immediately for zones loaded mid-session.

  // HandleZoneTransitioned: call RefreshCurrentModifiers().

  // RefreshCurrentModifiers:
  //   CachedModifiers.Reset().
  //   Get VZoneManager::GetCurrentZoneData(). Null guard.
  //   CachedModifiers = ZoneData->TerrainModifiers.
  //   UE_LOG(LogTemp, Log, TEXT("[VElementalTerrainSystem] Zone %s has %d terrain modifiers."), ...)
  ```
- **GOTCHA**: The `TerrainModifiers` field must be added to `VZoneData.h` in Task 9. If that task is done after this one during implementation, the .h will refer to a field that doesn't exist yet — always do Task 9 first.
- **VALIDATE**: In a zone with FireZone set on its ZoneData, `GetCurrentTerrainModifiers()` returns `[EVTerrainModifierType::FireZone]`. `HasTerrainModifier(FireZone)` returns true. Empty array in a city zone.

---

### Task 9: VZoneData.h — Add TerrainModifiers Field

- **ACTION**: Add a Phase 83 section to `VZoneData.h` with the terrain modifiers array
- **IMPLEMENT**:
  ```cpp
  // ─── ELEMENTAL TERRAIN (Phase 83) ────────────────────────────────────────────
  //
  // Zone-wide passive elemental modifiers applied during combat.
  // These are broad zone flavors (e.g. "the whole Korratheum is fiery").
  // Per-tile hazard volumes are handled by VEnvironmentalHazardSystem (Phase 82).
  // Leave empty for safe zones and standard overworld areas.
  //
  // Phase 83 — Elemental Terrain System
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Terrain (Phase 83)")
  TArray<EVTerrainModifierType> TerrainModifiers;
  ```
- **GOTCHA**: Must add `#include "VTypes.h"` if not already at top — but VZoneData.h already includes VTypes.h (verified by checking `Phase 72` entries using EVThreatLevel). No new include needed.
- **VALIDATE**: Opening a Zone DataAsset in the editor shows a `Terrain Modifiers` array field under "Zone|Terrain (Phase 83)" category.

---

### Task 10: VNPCScheduleExceptionSystem.h/.cpp — UGameInstanceSubsystem

- **ACTION**: Create a subsystem that layers temporary schedule exceptions on top of normal VNPCScheduleExecutor dispatches
- **IMPLEMENT** (header):
  ```cpp
  // VNPCScheduleExceptionSystem.h
  // Manages temporary schedule overrides for scripted world events:
  // court tribunals, crisis scenarios, post-boss celebrations, summit gatherings.
  // Layered on top of VNPCScheduleExecutor — exceptions take precedence over
  // the normal day/night schedule slot for affected NPCs.
  // Phase 83 — NPC Schedule Exceptions

  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"  // EVScheduleExceptionType
  #include "VNPCScheduleExceptionSystem.generated.h"

  /**
   * FVScheduleException
   * Describes a single NPC schedule override for a scripted world event.
   */
  USTRUCT(BlueprintType)
  struct FVScheduleException
  {
      GENERATED_BODY()

      /** NPCID matching VNPCData::NPCID (e.g. "npc_lord_caerus"). */
      UPROPERTY(BlueprintReadWrite, Category = "Exception")
      FName NPCID;

      /** What kind of schedule override to apply. */
      UPROPERTY(BlueprintReadWrite, Category = "Exception")
      EVScheduleExceptionType ExceptionType = EVScheduleExceptionType::HideNPC;

      /**
       * World-space location for ForceLocation and AddNPC types.
       * Ignored for HideNPC and ForceDialogue types.
       */
      UPROPERTY(BlueprintReadWrite, Category = "Exception")
      FVector ForcedPosition = FVector::ZeroVector;

      /**
       * Dialogue asset FName for ForceDialogue type.
       * NPC loads this dialogue asset instead of their default.
       */
      UPROPERTY(BlueprintReadWrite, Category = "Exception")
      FName ForcedDialogueID = NAME_None;

      /**
       * How long the exception remains active (seconds, 0 = manual removal only).
       * Set to 0 for story-driven exceptions that last until a quest flag changes.
       */
      UPROPERTY(BlueprintReadWrite, Category = "Exception")
      float DurationSeconds = 0.0f;
  };

  // Fires when a named exception set is applied to a zone.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnScheduleExceptionApplied,
      FName, ExceptionSetID,
      FName, ZoneID);

  // Fires when an exception set expires or is manually cleared.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnScheduleExceptionCleared, FName, ExceptionSetID);

  UCLASS()
  class VGAME_API UVNPCScheduleExceptionSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      UPROPERTY(BlueprintAssignable, Category = "Schedule Exception")
      FVOnScheduleExceptionApplied OnExceptionApplied;

      UPROPERTY(BlueprintAssignable, Category = "Schedule Exception")
      FVOnScheduleExceptionCleared OnExceptionCleared;

      /**
       * Applies a named exception set to the given zone.
       * ExceptionSetID is a designer-assigned name (e.g. "FraternaTribunal").
       * Broadcasts OnExceptionApplied so VNPCScheduleExecutor can dispatch immediately.
       */
      UFUNCTION(BlueprintCallable, Category = "Schedule Exception")
      void ApplyExceptionSet(FName ExceptionSetID, FName ZoneID,
          const TArray<FVScheduleException>& Exceptions);

      /**
       * Manually removes a named exception set.
       * NPCs return to their normal schedule on the next timezone event.
       */
      UFUNCTION(BlueprintCallable, Category = "Schedule Exception")
      void ClearExceptionSet(FName ExceptionSetID);

      /**
       * Returns true if a named exception set is currently active.
       * VNPCScheduleExecutor calls this before dispatching normal schedule.
       */
      UFUNCTION(BlueprintPure, Category = "Schedule Exception")
      bool IsExceptionSetActive(FName ExceptionSetID) const;

      /**
       * Returns all exceptions for a given NPC ID across all active sets.
       * VNPCScheduleExecutor calls this to check if an NPC should be overridden.
       * Returns empty array if no active exception applies.
       */
      UFUNCTION(BlueprintPure, Category = "Schedule Exception")
      TArray<FVScheduleException> GetExceptionsForNPC(FName NPCID) const;

      /**
       * Returns whether a specific NPC is hidden by any active exception.
       * Convenience wrapper — VNPCScheduleExecutor calls before navigation dispatch.
       */
      UFUNCTION(BlueprintPure, Category = "Schedule Exception")
      bool IsNPCHidden(FName NPCID) const;

  private:
      // Active exception sets: ExceptionSetID -> array of exceptions
      TMap<FName, TArray<FVScheduleException>> ActiveExceptions;
  };
  ```
- **IMPLEMENT** (cpp key methods):
  ```cpp
  // ApplyExceptionSet:
  //   ActiveExceptions.Add(ExceptionSetID, Exceptions).
  //   OnExceptionApplied.Broadcast(ExceptionSetID, ZoneID).
  //   UE_LOG(LogTemp, Log, TEXT("[VNPCScheduleExceptionSystem] Applied exception set '%s' to zone '%s'"), ...)

  // ClearExceptionSet:
  //   if (!ActiveExceptions.Contains(ExceptionSetID)) { UE_LOG Warning; return; }
  //   ActiveExceptions.Remove(ExceptionSetID).
  //   OnExceptionCleared.Broadcast(ExceptionSetID).

  // GetExceptionsForNPC: iterate all ActiveExceptions values; collect FVScheduleException where NPCID matches.

  // IsNPCHidden: iterate GetExceptionsForNPC result; check ExceptionType == HideNPC.
  ```
- **GOTCHA**: `VNPCScheduleExecutor::DispatchScheduleToNPC` must check `UVNPCScheduleExceptionSystem::GetExceptionsForNPC(NPCID)` BEFORE applying normal schedule. This requires modifying `VNPCScheduleExecutor.cpp` to add the check — add a call to `GetExceptionsForNPC` and short-circuit to `ApplyNightVisibility` + `HideActor` if `IsNPCHidden`. This is the only modification to an existing file needed for NPC exceptions.
- **VALIDATE**: Calling `ApplyExceptionSet("FraternaTribunal", "selmyra", exceptions)` and then calling `GetExceptionsForNPC("npc_lord_caerus")` returns the hide exception. `IsNPCHidden("npc_lord_caerus")` returns true.

---

### Task 11: VNPCScheduleExecutor.cpp — Modify DispatchScheduleToNPC

- **ACTION**: Add a pre-dispatch exception check in the existing `DispatchScheduleToNPC` method
- **IMPLEMENT** (add near top of DispatchScheduleToNPC, after null guards):
  ```cpp
  // Check for schedule exceptions BEFORE applying normal schedule.
  // If an active exception applies to this NPC, honor it and return early.
  UVNPCScheduleExceptionSystem* ExceptionSys =
      GetWorld()->GetGameInstance()->GetSubsystem<UVNPCScheduleExceptionSystem>();
  if (ExceptionSys && ExceptionSys->IsNPCHidden(NPC->GetNPCID()))
  {
      // HideNPC exception: visually hide and disable collision.
      ApplyNightVisibility(NPC, /*bNight=*/true);
      UE_LOG(LogTemp, Log, TEXT("[VNPCScheduleExecutor] NPC '%s' hidden by schedule exception."),
          *NPC->GetNPCID().ToString());
      return;
  }
  // ForceLocation and ForceDialogue exceptions are dispatched by Blueprint
  // via OnExceptionApplied delegate — C++ only handles HideNPC here.
  ```
- **GOTCHA**: Only `HideNPC` is handled in C++ here. `ForceLocation` and `ForceDialogue` require Blueprint to wire `OnExceptionApplied` to the NPC actors directly — VNPCNavigationComponent and VDialogueManager calls must come from Blueprint, not from a static C++ callback with no actor references.
- **VALIDATE**: When FraternaTribunal exception is active, `npc_lord_caerus` does not receive navigation commands from DispatchScheduleToNPC.

---

## Testing Strategy

### Unit Tests
*(Valdruun uses UE5 automation tests — Blueprint-level validation primarily; C++ compile validation)*

| Test | Input | Expected | Edge Case? |
|---|---|---|---|
| `GetCurrentTerrainModifiers` on city zone | ZoneData with empty TerrainModifiers | Returns `[]` | No |
| `GetCurrentTerrainModifiers` on FireZone | ZoneData with `[FireZone]` | Returns `[FireZone]` | No |
| `IsBossDefeated` before defeat | Any boss ID | false | No |
| `IsBossDefeated` after `ApplyBossWorldState` | "boss_syreth" | true | No |
| `AreAllArchonsDefeated` with 6/7 | 6 bosses defeated | false | Yes — off-by-one |
| `IsNPCHidden` with no exceptions | Any NPCID | false | No |
| `IsNPCHidden` after HideNPC exception | "npc_lord_caerus" | true | No |
| `ExamineSystem::CanInteract` chapter gate | Chapter 0, Required 3 | false | No |
| `ExamineSystem::CanInteract` chapter met | Chapter 3, Required 3 | true | No |
| `CompanionAbility::IsOnCooldown` fresh | Just constructed | false | No |
| `CompanionAbility::IsOnCooldown` after trigger | CooldownRemaining > 0 | true | No |

### Edge Cases Checklist
- [ ] CompanionExplorationAbility tick with null AbilityData — must log + return, not crash
- [ ] ExamineSystem::Interact with null ExamineData — must log + return, not crash
- [ ] PostBossWorldState receiving same boss ID twice — DefeatedBossIDs.Add is idempotent
- [ ] ElementalTerrainSystem when VZoneManager returns null zone — empty array, no crash
- [ ] NPC exception system ClearExceptionSet on non-existent ID — logs warning, no crash
- [ ] CompanionExplorationAbility for companion not in active party — CheckCompanionActive returns false, tick skips
- [ ] ApplyBossWorldState with unknown boss ID — logs warning, no AffectedZones broadcast

---

## Validation Commands

### Static Analysis
```bash
# UE5 header validation (run from Valdruun project root)
# Check for missing GENERATED_BODY(), UPROPERTY macro errors, include cycles
# Primary: just ensure the files compile with UBT
cd /home/brenden/Documents/ValdruunTheWakingContinent/valdruun
# Build validation deferred to UE5 editor — no standalone build script exists
```

### Manual Validation
- [ ] Open UE5 editor — no compilation errors in VGame module
- [ ] Create `DA_CompanionAbility_Cassin` DataAsset — all fields present
- [ ] Create `DA_Examine_TestObject` DataAsset — all fields present
- [ ] Attach `BP_VCompanionExplorationAbility` to a companion Blueprint — AbilityData field shows
- [ ] Place `BP_VExamineInteractable` in a test level — interact prompt shows; BIE fires in event graph
- [ ] In PIE: enter a zone with FireZone terrain set — `GetCurrentTerrainModifiers()` returns [FireZone]

---

## Acceptance Criteria
- [ ] All 8 new files created and compiling
- [ ] VTypes.h has 3 new enums in Phase 83 block
- [ ] VGameConstants.h has Phase 83 constant block
- [ ] VZoneData.h has TerrainModifiers field in Phase 83 section
- [ ] VNPCScheduleExecutor.cpp has exception pre-check
- [ ] All functions commented with UE_LOG on error states
- [ ] No magic numbers (all values from VGameConstants.h)
- [ ] No new Build.cs changes needed

## Completion Checklist
- [ ] All class names use `V` prefix
- [ ] All enums use `EV` prefix
- [ ] All delegate declarations appear BEFORE their UCLASS block
- [ ] `UCLASS()` macros present on all classes
- [ ] `UPROPERTY()`/`UFUNCTION()` macros on all exposed members
- [ ] Forward declarations used in .h where possible; full includes in .cpp
- [ ] `BeginPlay`/`Initialize` pairs properly with `EndPlay`/`Deinitialize`
- [ ] Tick disabled at construction on UActorComponents; enabled conditionally
- [ ] No hardcoded companion IDs (use FName literals matching VCompanionIDs namespace)
- [ ] Post-boss zone IDs match VAllZonesData.h / VZoneIDs namespace

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| `GetAllActorsWithTag` scan is expensive per tick | Medium | Low FPS | Disable tick in safe zones; use disabled tick + OnProximity volume instead if perf becomes issue |
| Post-boss zone IDs not matching VZoneIDs | Medium | No broadcast | Read VAllZonesData.h zone ID constants before writing the ApplyBossWorldState map |
| VNPCScheduleExecutor modification breaks existing schedule | Low | NPCs freeze | Only adds pre-check; does NOT change existing dispatch path for non-exception NPCs |
| VGameEventDispatcher OnCombatEnded signature mismatch | Low | Compile error | Verify signature in VGameEventDispatcher.h before writing AddDynamic |
| ExamineSystem RequiredChapter check uses wrong VZoneManager API | Low | Always shows wrong chapter | Use `VZoneManager::GetCurrentChapter()` — verified in VBlueprintQueryLibrary.h:GetCurrentChapterIndex |

## Notes
- The spec says "VExamineInteractable (inherits IVInteractable)". In this codebase the class is an AActor + IVInteractable, not a standalone class. Named `AVExamineSystem` to match the file/spec.
- CompanionAbility proximity ranges: the spec uses "units" which in UE5 = cm. 20 units → 2000 cm (20m). Annotated in constants.
- The spec mentions "VWorldStateManager (NPC dialogue)" — no such class exists. Post-boss NPC dialogue is handled by Blueprint reading `IsBossDefeated()` and choosing appropriate dialogue DataAssets. The delegate broadcast is the C++ side.
- `VPostBossWorldState::HandleCombatEnded` needs to identify which boss was defeated. The cleanest approach: read `VBossArenaSystem::GetSealedBossID()` at the time of combat end (it should still be set when OnCombatEnded fires, before UnsealArena clears it). If timing is uncertain, consider having Blueprint call an explicit `NotifyBossDefeated(BossID)` instead.
