# Plan: Phase 78 — Companion Relationships & Party Reactions

## Summary

Phase 78 adds a social layer beneath the existing approval system. Three new `UGameInstanceSubsystem` classes track directional companion-to-companion relationship values, fire reactive events when party members witness each other in gameplay moments, and generate exploration observations when companions notice world events. Together they give Valdruun's companions a sense of history and opinion that accumulates across the full playthrough.

## User Story

As a player, I want companions to have opinions about each other that evolve over time, react when a party member does something remarkable, and comment on the world as the party explores — so the party feels like a group of people rather than a collection of stat sheets.

## Problem → Solution

Companions currently track only protagonist approval. → Add directional companion-to-companion relationship values, party-witnessed event reactions, and world-observation commentary.

## Metadata

- **Complexity**: Large
- **Source PRD**: N/A — phase list in README.md
- **PRD Phase**: Phase 78
- **Estimated Files**: 10 new files + 3 modified files

---

## UX Design

### Before

Companions react only to the protagonist's choices (approval system). Party members are socially inert to each other.

### After

- Two companions may have a Close or Bonded relationship that unlocks special banter lines and approval bonuses.
- When Keth delivers a killing blow, Seriva (if Bonded with Keth) gains a small approval boost and her "witnessed heroism" flag fires.
- When the party enters a Nullrift-corrupted zone for the first time, the companion with the highest narrative tie to that zone makes an observation comment.

### Interaction Changes

| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Companion page | Approval tier only | Approval tier + relationship tier per companion | Read-only display |
| Party banter | Approval-gated only | Also relationship-gated for inter-companion lines | VBanterData gains optional `MinRelationshipTier` field |
| Exploration | Silent | Observation lines on world events | VBanterWidget reused |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Companions/VBanterManager.h` | all | Gate filter pattern to mirror exactly |
| P0 (critical) | `Companions/VApprovalSystem.h` | all | Save/restore pattern + tier query API |
| P0 (critical) | `Save/VValdruunSaveGame.h` | all | Where to add new save fields |
| P1 (important) | `Core/VGameEventDispatcher.h` | all | 20 existing delegates to bind; 3 new ones to add |
| P1 (important) | `VTypes.h` | Phase 74 block | Enum block format to mirror |
| P1 (important) | `VGameConstants.h` | Phase 74 block | Constants block format to mirror |
| P1 (important) | `Companions/VCompanionManager.h` | all | `IsCompanionActive()`, `GetActiveParty()` query API |
| P2 (reference) | `Companions/VBanterData.h` | all | DataAsset pattern for reaction/observation data assets |

## External Documentation

None required — feature uses established internal patterns.

---

## Patterns to Mirror

### SUBSYSTEM_HEADER_PATTERN
```cpp
// SOURCE: Companions/VBanterManager.h:21-27
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VBanterData.h"
#include "VBanterManager.generated.h"
```

### DYNAMIC_MULTICAST_DELEGATE_PATTERN
```cpp
// SOURCE: Companions/VBanterManager.h:71-77
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBanterLineReady, FVBanterLine, Line);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBanterLineDismissed);
```

### BROADCAST_STRUCT_PATTERN
```cpp
// SOURCE: Companions/VBanterManager.h:43-63
// Blueprint receives a resolved plain struct, NOT a raw DataAsset pointer.
// Reason: DataAssets can be GC-collected between frames if not held by UPROPERTY.
USTRUCT(BlueprintType)
struct FVBanterLine { GENERATED_BODY() ... };
```

### SAVE_TMAP_PATTERN
```cpp
// SOURCE: Save/VValdruunSaveGame.h (EquipmentEnhancementLevels on FVProtagonistSaveData)
UPROPERTY(BlueprintReadWrite, Category = "Save")
TMap<FName, int32> EnhancementLevels;
```

### 6_GATE_ELIGIBILITY_FILTER
```cpp
// SOURCE: Companions/VBanterManager.h (GetEligibleLines)
// All 6 gates must pass for a line to be eligible:
// 1. IsCompanionActive(SpeakerID)
// 2. IsAtLeastTier(SpeakerID, MinApprovalTier)
// 3. ContextFilter == NAME_None || ContextFilter == ContextID
// 4. RequiredQuestFlag == NAME_None || GetFlag(Flag) != 0
// 5. Now - LineLastPlayedTime >= LineCooldown
// 6. Now - CompanionLastBanterTime >= PerCompanionCooldown
```

### HEADER_ONLY_DATA_ASSET_PATTERN
```cpp
// SOURCE: Companions/VBanterData.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VBanterData.generated.h"

UCLASS(BlueprintType)
class VGAME_API UVBanterData : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banter")
    FName SpeakerID;
    // ... additional fields
};
```

### DISPATCHER_BINDING_PATTERN
```cpp
// SOURCE: Core/VGameEventDispatcher.cpp (Initialize)
// Bind to existing delegates; dispatcher re-broadcasts unified events.
CachedQuestManager->OnQuestCompleted.AddDynamic(this, &ThisClass::HandleQuestCompleted);
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Companions/VRelationshipData.h` | CREATE | DataAsset defining one relationship event (what event changes A→B by how much) |
| `Companions/VPartyReactionData.h` | CREATE | DataAsset defining one party reaction line (witnessed event → speaker → text) |
| `Companions/VObservationData.h` | CREATE | DataAsset defining one world observation (trigger → speaker → text) |
| `Companions/VCompanionRelationshipManager.h` | CREATE | Subsystem — tracks directional pair relationship values and tiers |
| `Companions/VCompanionRelationshipManager.cpp` | CREATE | Full implementation |
| `Companions/VPartyReactionSystem.h` | CREATE | Subsystem — fires reactions when party witnesses each other in events |
| `Companions/VPartyReactionSystem.cpp` | CREATE | Full implementation |
| `Companions/VCompanionObservationSystem.h` | CREATE | Subsystem — fires world observations during exploration |
| `Companions/VCompanionObservationSystem.cpp` | CREATE | Full implementation |
| `VTypes.h` | UPDATE | Phase 78 block: EVRelationshipTier, EVPartyReactionTrigger, EVObservationTrigger |
| `VGameConstants.h` | UPDATE | Phase 78 block: 9 constants (thresholds, cooldowns, caps) |
| `Save/VValdruunSaveGame.h` | UPDATE | 3 new fields on FVProtagonistSaveData |
| `Core/VGameEventDispatcher.h/.cpp` | UPDATE | 3 new delegates + broadcast helpers |

## NOT Building

- UI widgets for displaying relationship tiers (character page addition — future phase)
- Approval modifier from relationships (relationships are a separate track, not folded into approval)
- VBanterData field additions (`MinRelationshipTier`) — relationship-gated banter is Blueprint-configured by checking `GetRelationshipTier()` in the existing gate flow
- New Blueprint assets (DA_Relationship_*, DA_Reaction_*, DA_Observation_*) — Brenden creates these in UE5 editor

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Phase 78 enums

- **ACTION**: Open VTypes.h, find the last phase block (Phase 77), append a new Phase 78 block after it.
- **IMPLEMENT**:
  ```cpp
  // =========================================================
  // PHASE 78 — COMPANION RELATIONSHIPS & PARTY REACTIONS
  // =========================================================

  /**
   * EVRelationshipTier
   * The four tiers of a directional companion-to-companion relationship.
   * Tier is derived from the numeric value in VCompanionRelationshipManager.
   * Thresholds are in VGameConstants.h (RelationshipValue* constants).
   */
  UENUM(BlueprintType)
  enum class EVRelationshipTier : uint8
  {
      Distant   UMETA(DisplayName = "Distant"),   // Default — value 0–19
      Cordial   UMETA(DisplayName = "Cordial"),   // value 20–49
      Close     UMETA(DisplayName = "Close"),      // value 50–79
      Bonded    UMETA(DisplayName = "Bonded")     // value 80–100
  };

  /**
   * EVPartyReactionTrigger
   * Gameplay events that can cause a party member to react to another's action.
   * VPartyReactionSystem binds to VGameEventDispatcher delegates for each.
   */
  UENUM(BlueprintType)
  enum class EVPartyReactionTrigger : uint8
  {
      None                UMETA(DisplayName = "None"),
      AllyLandedKillingBlow  UMETA(DisplayName = "AllyLandedKillingBlow"),
      AllyBurstActivated  UMETA(DisplayName = "AllyBurstActivated"),
      AllyDowned          UMETA(DisplayName = "AllyDowned"),
      AllyUsedSignatureSkill UMETA(DisplayName = "AllyUsedSignatureSkill"),
      CombatVictory       UMETA(DisplayName = "CombatVictory"),
      BossDefeated        UMETA(DisplayName = "BossDefeated"),
      AllyLeveledUp       UMETA(DisplayName = "AllyLeveledUp"),
      AllyResurrected     UMETA(DisplayName = "AllyResurrected")
  };

  /**
   * EVObservationTrigger
   * World events that cause a companion to make an observation.
   * VCompanionObservationSystem binds to relevant dispatcher delegates.
   */
  UENUM(BlueprintType)
  enum class EVObservationTrigger : uint8
  {
      None                UMETA(DisplayName = "None"),
      ZoneFirstVisit      UMETA(DisplayName = "ZoneFirstVisit"),
      NullriftZoneEntered UMETA(DisplayName = "NullriftZoneEntered"),
      AnchorDestroyed     UMETA(DisplayName = "AnchorDestroyed"),
      DayNightTransition  UMETA(DisplayName = "DayNightTransition"),
      RareLootFound       UMETA(DisplayName = "RareLootFound"),
      InnRestComplete     UMETA(DisplayName = "InnRestComplete"),
      BossArenaEntered    UMETA(DisplayName = "BossArenaEntered")
  };
  ```
- **MIRROR**: Phase 74 enum block format in VTypes.h
- **IMPORTS**: Already in VTypes.h header chain
- **GOTCHA**: Do NOT use `uint8` value assignments — let the compiler auto-assign. Matches all other enums in VTypes.h.
- **VALIDATE**: File saves cleanly, no duplicate enum names vs existing types.

---

### Task 2: VGameConstants.h — Phase 78 constants block

- **ACTION**: Open VGameConstants.h, find the last phase block (Phase 77), append a new Phase 78 block after it.
- **IMPLEMENT**:
  ```cpp
  // =========================================================
  // PHASE 78 — COMPANION RELATIONSHIPS & PARTY REACTIONS
  // =========================================================

  /** Relationship value thresholds (inclusive lower bound for each tier). */
  inline constexpr int32 RelationshipValueCordialThreshold  = 20;  // Distant→Cordial
  inline constexpr int32 RelationshipValueCloseThreshold    = 50;  // Cordial→Close
  inline constexpr int32 RelationshipValueBondedThreshold   = 80;  // Close→Bonded
  inline constexpr int32 RelationshipValueMax               = 100; // Hard cap (positive)
  inline constexpr int32 RelationshipValueMin               = -50; // Hard cap (negative)

  /** Cooldown between party reactions (global — any speaker). */
  inline constexpr float PartyReactionGlobalCooldownSeconds = 20.0f;
  /** Cooldown per companion for party reactions. */
  inline constexpr float PartyReactionPerCompanionCooldownSeconds = 45.0f;

  /** Cooldown between world observations (global — any speaker). */
  inline constexpr float ObservationGlobalCooldownSeconds   = 60.0f;
  /** Max pending observation queue depth before discards. */
  inline constexpr int32 ObservationQueueMaxDepth           = 2;
  ```
- **MIRROR**: Phase 77 constants block format — `inline constexpr`, comment above each value.
- **GOTCHA**: `inline constexpr` not `#define` or `static const`. Matches all other VGameConstants.h entries.
- **VALIDATE**: No duplicate constant names vs existing blocks.

---

### Task 3: VRelationshipData.h — header-only DataAsset

- **ACTION**: Create a new header-only DataAsset file at `Companions/VRelationshipData.h`.
- **IMPLEMENT**:
  ```cpp
  // VRelationshipData.h
  // DataAsset defining one relationship-modifying event.
  // Create DA_Relationship_<EventID> assets; register all via
  // UVCompanionRelationshipManager::RegisterAllRelationshipEvents().
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once

  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VRelationshipData.generated.h"

  /**
   * UVRelationshipData
   *
   * Defines how one gameplay event changes the relationship value between
   * two specific companions (directional: SubjectID's feelings toward ObjectID).
   *
   * EventTrigger     — which EVPartyReactionTrigger or EVObservationTrigger caused this
   * SubjectCompanionID  — the companion whose feelings change ("the watcher")
   * ObjectCompanionID   — the companion being watched ("the actor")
   * ValueDelta          — how much to add to Subject→Object relationship value
   * RequiredQuestFlag   — optional story gate (NAME_None = no gate)
   * MinRelationshipTierRequired — optional minimum current tier for this event to fire
   */
  UCLASS(BlueprintType)
  class VGAME_API UVRelationshipData : public UPrimaryDataAsset
  {
      GENERATED_BODY()

  public:
      /** Unique ID for cooldown tracking and flag storage. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      FName EventID;

      /** Which gameplay event triggers this relationship change. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      EVPartyReactionTrigger EventTrigger = EVPartyReactionTrigger::None;

      /** Companion whose feelings toward ObjectCompanionID change. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      FName SubjectCompanionID;

      /** Companion being witnessed (the one who performed the action). */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      FName ObjectCompanionID;

      /**
       * Value to add to the Subject→Object relationship.
       * Positive = warmer. Negative = colder.
       * Final value clamped to [RelationshipValueMin, RelationshipValueMax].
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      int32 ValueDelta = 0;

      /** Optional story flag gate. NAME_None = no gate. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      FName RequiredQuestFlag;

      /**
       * Optional minimum tier required for this event to fire.
       * E.g. a Bonded reaction only fires if Subject→Object is already Close or above.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      EVRelationshipTier MinTierRequired = EVRelationshipTier::Distant;

      /**
       * Whether this event can only fire once per playthrough per pair.
       * One-shot events are stored in CompanionRelationshipEventFlags save data.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relationship")
      bool bIsOneShot = false;
  };
  ```
- **MIRROR**: `VBanterData.h` — `UPrimaryDataAsset`, `VGAME_API`, `EditAnywhere BlueprintReadOnly`, named with `V` prefix.
- **GOTCHA**: Header-only. No .cpp file needed — all fields are UPROPERTY declarations.
- **VALIDATE**: All referenced types (EVPartyReactionTrigger, EVRelationshipTier) are declared in VTypes.h Task 1 above.

---

### Task 4: VPartyReactionData.h — header-only DataAsset

- **ACTION**: Create `Companions/VPartyReactionData.h`.
- **IMPLEMENT**:
  ```cpp
  // VPartyReactionData.h
  // DataAsset defining one voiced party reaction line.
  // Companion X witnesses Companion Y do something and speaks a reaction line.
  // Reactions display via the existing VBanterWidget (reused, not duplicated).
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once

  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VPartyReactionData.generated.h"

  UCLASS(BlueprintType)
  class VGAME_API UVPartyReactionData : public UPrimaryDataAsset
  {
      GENERATED_BODY()

  public:
      /** Unique ID for cooldown and deduplication. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FName ReactionID;

      /** What gameplay event triggers this reaction. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      EVPartyReactionTrigger Trigger = EVPartyReactionTrigger::None;

      /** Companion who speaks the reaction (must be in active party). */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FName SpeakerID;

      /**
       * Companion being reacted to. NAME_None = reacts regardless of actor.
       * If set, the actor must be in the active party for the reaction to fire.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FName ActorID;

      /** Minimum approval tier the player must have with SpeakerID. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      EVApprovalTier MinApprovalTier = EVApprovalTier::Neutral;

      /**
       * Minimum relationship tier SpeakerID must have toward ActorID.
       * EVRelationshipTier::Distant = no gate (fires regardless of relationship).
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      EVRelationshipTier MinRelationshipTier = EVRelationshipTier::Distant;

      /** Optional story flag gate. NAME_None = no gate. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FName RequiredQuestFlag;

      /** The line the speaker says. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FText ReactionText;

      /** Voice line identifier. NAME_None = text only. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      FName VoiceLineID;

      /** Per-line cooldown before this exact reaction can fire again (seconds). */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
      float LineCooldownSeconds = 120.0f;
  };
  ```
- **MIRROR**: VRelationshipData.h pattern; VBanterData.h field naming.
- **GOTCHA**: `EVApprovalTier` must be available — it is defined in VTypes.h (existing). `EVRelationshipTier` from Task 1. Both are included via VTypes.h.
- **VALIDATE**: Naming matches project conventions (`VGAME_API`, `UPrimaryDataAsset`).

---

### Task 5: VObservationData.h — header-only DataAsset

- **ACTION**: Create `Companions/VObservationData.h`.
- **IMPLEMENT**:
  ```cpp
  // VObservationData.h
  // DataAsset defining one world observation line.
  // A companion notices something in the world and makes a voiced comment.
  // Observations are lower-priority than banter (different cooldown track).
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once

  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VObservationData.generated.h"

  UCLASS(BlueprintType)
  class VGAME_API UVObservationData : public UPrimaryDataAsset
  {
      GENERATED_BODY()

  public:
      /** Unique ID for cooldown tracking. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FName ObservationID;

      /** Which world event triggers this observation. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      EVObservationTrigger Trigger = EVObservationTrigger::None;

      /**
       * Optional context filter.
       * For ZoneFirstVisit: set to the ZoneID. NAME_None = any zone.
       * For NullriftZoneEntered: set to ZoneID if specific. NAME_None = any corrupted zone.
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FName ContextFilter;

      /** Companion who speaks this observation. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FName SpeakerID;

      /** Minimum approval tier required. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      EVApprovalTier MinApprovalTier = EVApprovalTier::Neutral;

      /** Optional story gate. NAME_None = no gate. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FName RequiredQuestFlag;

      /**
       * If true, this observation fires only on the first occurrence ever
       * (tracked via FirstTimeZonesVisited or ObservationOneShotFlags save data).
       */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      bool bIsOneShot = true;

      /** The observation text. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FText ObservationText;

      /** Voice line identifier. NAME_None = text only. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      FName VoiceLineID;

      /** Per-observation cooldown. Default 300s (5 min) — observations are rare. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observation")
      float LineCooldownSeconds = 300.0f;
  };
  ```
- **MIRROR**: VRelationshipData.h pattern.
- **VALIDATE**: EVObservationTrigger is from Task 1.

---

### Task 6: VValdruunSaveGame.h — save data additions

- **ACTION**: Read VValdruunSaveGame.h, find `FVProtagonistSaveData`, add 3 new fields.
- **IMPLEMENT** (add inside `FVProtagonistSaveData` before the closing brace):
  ```cpp
  // ── Phase 78 — Companion Relationships ────────────────────────────────────────

  /**
   * Directional companion-to-companion relationship values.
   * Key format: "SubjectID|ObjectID" (e.g. "Keth|Seriva").
   * SubjectID = the companion whose feelings are stored.
   * ObjectID  = the companion being felt about.
   * Only non-zero values (positive or negative) are stored to keep the map small.
   * At runtime, missing keys default to 0 (Distant tier).
   */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  TMap<FString, int32> CompanionRelationshipValues;

  /**
   * One-shot relationship event flags.
   * Key format: "EventID|SubjectID|ObjectID".
   * Value 1 = event has already fired; do not fire again.
   * Used by UVRelationshipData::bIsOneShot events.
   */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  TMap<FString, int32> CompanionRelationshipEventFlags;

  /**
   * Zone IDs the player has visited for the first time.
   * Used by VCompanionObservationSystem to fire bIsOneShot ZoneFirstVisit
   * observations only on the genuine first arrival.
   * Added to on zone transition; never cleared (persists through NG+).
   */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  TArray<FName> FirstTimeZonesVisited;
  ```
- **MIRROR**: Existing `TMap<FName, int32> EquipmentEnhancementLevels` field format. Block comment style.
- **GOTCHA**: `TMap<FString, int32>` not `TMap<FName, int32>` because the key is a composite "A|B" string — `FName` hashing is case-insensitive but the pipe-delimited format needs exact string matching.
- **GOTCHA**: `FirstTimeZonesVisited` is a `TArray<FName>`, not a `TSet<FName>`, because `TSet` is not directly serializable in `USaveGame` objects. Runtime code converts to `TSet` for O(1) lookup.
- **VALIDATE**: New fields appear before the struct's `};`. Do not add them outside the struct.

---

### Task 7: VGameEventDispatcher.h — 3 new delegates

- **ACTION**: Read VGameEventDispatcher.h, add 3 new delegates in the "Misc" group area, and add corresponding `BroadcastRelationshipTierChanged`, `BroadcastPartyReactionFired`, `BroadcastObservationFired` methods to the public API.
- **IMPLEMENT** (delegates — add near the Misc group):
  ```cpp
  // Phase 78 delegates

  /** Fired when a companion pair crosses a relationship tier threshold. */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRelationshipTierChanged,
      FName, SubjectID, FName, ObjectID, EVRelationshipTier, NewTier);

  /** Fired when a party reaction line is ready to display. Reuses VBanterWidget. */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartyReactionFired, FVBanterLine, ReactionLine);

  /** Fired when a world observation line is ready to display. Reuses VBanterWidget. */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnObservationFired, FVBanterLine, ObservationLine);
  ```
- **IMPLEMENT** (public UPROPERTY delegates on the class, matching existing delegate field pattern):
  ```cpp
  UPROPERTY(BlueprintAssignable, Category = "Events|Relationships")
  FOnRelationshipTierChanged OnRelationshipTierChanged;

  UPROPERTY(BlueprintAssignable, Category = "Events|Reactions")
  FOnPartyReactionFired OnPartyReactionFired;

  UPROPERTY(BlueprintAssignable, Category = "Events|Observations")
  FOnObservationFired OnObservationFired;
  ```
- **IMPLEMENT** (public broadcast helpers):
  ```cpp
  /** Called by VCompanionRelationshipManager when a tier changes. */
  UFUNCTION(BlueprintCallable, Category = "Events")
  void BroadcastRelationshipTierChanged(FName SubjectID, FName ObjectID,
      EVRelationshipTier NewTier);

  /** Called by VPartyReactionSystem when a reaction line is ready. */
  UFUNCTION(BlueprintCallable, Category = "Events")
  void BroadcastPartyReactionFired(const FVBanterLine& ReactionLine);

  /** Called by VCompanionObservationSystem when an observation is ready. */
  UFUNCTION(BlueprintCallable, Category = "Events")
  void BroadcastObservationFired(const FVBanterLine& ObservationLine);
  ```
- **GOTCHA**: `FVBanterLine` is defined in `VBanterManager.h`. VGameEventDispatcher.h must `#include "Companions/VBanterManager.h"` for the delegate parameter type. Check if it already includes it; if not, add the include.
- **VALIDATE**: `EVRelationshipTier` is from VTypes.h which VGameEventDispatcher.h already includes transitively.

---

### Task 8: VCompanionRelationshipManager.h

- **ACTION**: Create `Companions/VCompanionRelationshipManager.h`.
- **IMPLEMENT**:
  ```cpp
  // VCompanionRelationshipManager.h
  // GameInstance subsystem that tracks directional companion-to-companion
  // relationship values and derives relationship tiers from them.
  //
  // RELATIONSHIP MODEL
  // ───────────────────
  // Each ordered companion pair (SubjectID, ObjectID) has an integer value in
  // [RelationshipValueMin, RelationshipValueMax]. This represents Subject's feelings
  // toward Object — directional, so Keth→Seriva ≠ Seriva→Keth.
  //
  // Tier derivation (VGameConstants.h thresholds):
  //   0–19   → Distant  (default, no modifier)
  //   20–49  → Cordial
  //   50–79  → Close
  //   80–100 → Bonded
  //   Negative values remain Distant (cold Distant, no separate tier below)
  //
  // PERSISTENCE
  // ────────────
  // SaveToSaveData / RestoreFromSaveData mirror VEquipmentEnhancementSystem pattern.
  // Key: "SubjectID|ObjectID" (FString, not FName — pipe-delimiter needs string ops).
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once

  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"
  #include "VRelationshipData.h"
  #include "VCompanionRelationshipManager.generated.h"

  // Forward declarations
  struct FVProtagonistSaveData;

  // Delegate — fired when tier crosses a threshold. Blueprint binds to update UI.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRelationshipTierChangedLocal,
      FName, SubjectID, FName, ObjectID, EVRelationshipTier, NewTier);

  UCLASS()
  class VGAME_API UVCompanionRelationshipManager : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:

      // ── Registration ──────────────────────────────────────────────────────────

      /** Register all relationship event DataAssets at game startup. */
      UFUNCTION(BlueprintCallable, Category = "Relationships")
      void RegisterAllRelationshipEvents(
          const TArray<UVRelationshipData*>& RelationshipEvents);

      // ── Relationship value API ─────────────────────────────────────────────────

      /**
       * Modify Subject's relationship toward Object by Delta.
       * Clamps to [RelationshipValueMin, RelationshipValueMax].
       * Fires OnRelationshipTierChanged if tier crosses a threshold.
       * Checks bIsOneShot gate via EventID.
       */
      UFUNCTION(BlueprintCallable, Category = "Relationships")
      void ModifyRelationship(FName SubjectID, FName ObjectID, int32 Delta,
          FName EventID = NAME_None, bool bIsOneShot = false);

      /** Get the raw relationship value. Returns 0 for unknown pairs. */
      UFUNCTION(BlueprintPure, Category = "Relationships")
      int32 GetRelationshipValue(FName SubjectID, FName ObjectID) const;

      /** Get the tier derived from the current relationship value. */
      UFUNCTION(BlueprintPure, Category = "Relationships")
      EVRelationshipTier GetRelationshipTier(FName SubjectID, FName ObjectID) const;

      /**
       * Convenience: true if Subject→Object is at least the given tier.
       * VPartyReactionSystem uses this for its MinRelationshipTier gate.
       */
      UFUNCTION(BlueprintPure, Category = "Relationships")
      bool IsAtLeastTier(FName SubjectID, FName ObjectID,
          EVRelationshipTier MinTier) const;

      /**
       * True if a one-shot relationship event has already fired for this pair.
       * Key: EventID + "|" + SubjectID + "|" + ObjectID
       */
      UFUNCTION(BlueprintPure, Category = "Relationships")
      bool HasOneShotFired(FName EventID, FName SubjectID, FName ObjectID) const;

      // ── Persistence ───────────────────────────────────────────────────────────

      /** VSaveManager calls this before writing the save file. */
      void SaveToSaveData(TMap<FString, int32>& OutRelationshipValues,
          TMap<FString, int32>& OutEventFlags) const;

      /** VSaveManager calls this after loading the save file. */
      void RestoreFromSaveData(const TMap<FString, int32>& InRelationshipValues,
          const TMap<FString, int32>& InEventFlags);

      // ── NG+ ───────────────────────────────────────────────────────────────────

      /** Called by VNewGamePlusManager — relationships carry over into NG+. */
      void NotifyNewGamePlus() { /* Relationships persist — no reset */ }

      // ── Delegate ──────────────────────────────────────────────────────────────

      UPROPERTY(BlueprintAssignable, Category = "Relationships")
      FOnRelationshipTierChangedLocal OnRelationshipTierChanged;

  private:

      /** MakeKey(A, B) → "A|B" */
      static FString MakeKey(FName SubjectID, FName ObjectID);

      /** MakeOneShotKey(EventID, A, B) → "EventID|A|B" */
      static FString MakeOneShotKey(FName EventID, FName SubjectID, FName ObjectID);

      /** Derive tier from raw value using VGameConstants thresholds. */
      static EVRelationshipTier ValueToTier(int32 Value);

      /**
       * Relationship values. Key = "SubjectID|ObjectID".
       * Only non-zero pairs are stored (zero = default Distant, no key needed).
       */
      UPROPERTY()
      TMap<FString, int32> RelationshipValues;

      /**
       * One-shot event flags. Key = "EventID|SubjectID|ObjectID".
       * Value 1 = event has fired; further calls to ModifyRelationship with this
       * EventID+pair are no-ops.
       */
      UPROPERTY()
      TMap<FString, int32> OneShotEventFlags;

      /** Registered relationship event DataAssets. */
      UPROPERTY()
      TArray<TObjectPtr<UVRelationshipData>> RegisteredEvents;
  };
  ```
- **MIRROR**: VBanterManager.h structure (subsystem, delegate, private state, public API).
- **GOTCHA**: Tier derivation must handle negative values — they should return `Distant` (not crash). `ValueToTier()` should clamp negative values to Distant implicitly.
- **VALIDATE**: All public methods are `UFUNCTION(BlueprintCallable)` or `UFUNCTION(BlueprintPure)`. Save methods are plain C++ (not UFUNCTION) — they take struct refs directly, following VEquipmentEnhancementSystem pattern.

---

### Task 9: VCompanionRelationshipManager.cpp

- **ACTION**: Create `Companions/VCompanionRelationshipManager.cpp`.
- **IMPLEMENT**:
  ```cpp
  #include "VCompanionRelationshipManager.h"
  #include "VGameConstants.h"
  #include "Kismet/GameplayStatics.h"

  // ── Registration ─────────────────────────────────────────────────────────────

  void UVCompanionRelationshipManager::RegisterAllRelationshipEvents(
      const TArray<UVRelationshipData*>& RelationshipEvents)
  {
      // Replace entire registry (supports re-register if called again).
      RegisteredEvents.Reset();
      for (UVRelationshipData* Event : RelationshipEvents)
      {
          if (!Event)
          {
              UE_LOG(LogTemp, Warning,
                  TEXT("VCompanionRelationshipManager: null event in RegisterAll — skipped."));
              continue;
          }
          RegisteredEvents.Add(Event);
      }
      UE_LOG(LogTemp, Log,
          TEXT("VCompanionRelationshipManager: registered %d relationship events."),
          RegisteredEvents.Num());
  }

  // ── Relationship value API ────────────────────────────────────────────────────

  void UVCompanionRelationshipManager::ModifyRelationship(
      FName SubjectID, FName ObjectID, int32 Delta, FName EventID, bool bIsOneShot)
  {
      // Guard: null IDs.
      if (SubjectID.IsNone() || ObjectID.IsNone())
      {
          UE_LOG(LogTemp, Warning,
              TEXT("VCompanionRelationshipManager::ModifyRelationship — invalid IDs."));
          return;
      }

      // Guard: one-shot already fired.
      if (bIsOneShot && !EventID.IsNone() && HasOneShotFired(EventID, SubjectID, ObjectID))
      {
          return; // Silent — this is expected behavior.
      }

      const FString Key = MakeKey(SubjectID, ObjectID);
      const int32 OldValue = RelationshipValues.FindOrAdd(Key, 0);
      const EVRelationshipTier OldTier = ValueToTier(OldValue);

      // Clamp to [RelationshipValueMin, RelationshipValueMax].
      const int32 NewValue = FMath::Clamp(
          OldValue + Delta,
          ValdruunConstants::RelationshipValueMin,
          ValdruunConstants::RelationshipValueMax);

      // Store. Remove key if it returns to zero (keeps map lean).
      if (NewValue == 0)
      {
          RelationshipValues.Remove(Key);
      }
      else
      {
          RelationshipValues[Key] = NewValue;
      }

      // Fire tier-changed delegate if tier crossed a threshold.
      const EVRelationshipTier NewTier = ValueToTier(NewValue);
      if (NewTier != OldTier)
      {
          OnRelationshipTierChanged.Broadcast(SubjectID, ObjectID, NewTier);

          // Also route through VGameEventDispatcher for Blueprint-wide listeners.
          if (UGameInstance* GI = GetGameInstance())
          {
              if (UVGameEventDispatcher* Dispatcher =
                  GI->GetSubsystem<UVGameEventDispatcher>())
              {
                  Dispatcher->BroadcastRelationshipTierChanged(
                      SubjectID, ObjectID, NewTier);
              }
          }
      }

      // Record one-shot flag.
      if (bIsOneShot && !EventID.IsNone())
      {
          OneShotEventFlags.Add(MakeOneShotKey(EventID, SubjectID, ObjectID), 1);
      }
  }

  int32 UVCompanionRelationshipManager::GetRelationshipValue(
      FName SubjectID, FName ObjectID) const
  {
      const FString Key = MakeKey(SubjectID, ObjectID);
      const int32* Found = RelationshipValues.Find(Key);
      return Found ? *Found : 0;
  }

  EVRelationshipTier UVCompanionRelationshipManager::GetRelationshipTier(
      FName SubjectID, FName ObjectID) const
  {
      return ValueToTier(GetRelationshipValue(SubjectID, ObjectID));
  }

  bool UVCompanionRelationshipManager::IsAtLeastTier(
      FName SubjectID, FName ObjectID, EVRelationshipTier MinTier) const
  {
      // Cast enum to uint8 for numeric comparison — enum values increase with tier.
      return static_cast<uint8>(GetRelationshipTier(SubjectID, ObjectID))
          >= static_cast<uint8>(MinTier);
  }

  bool UVCompanionRelationshipManager::HasOneShotFired(
      FName EventID, FName SubjectID, FName ObjectID) const
  {
      return OneShotEventFlags.Contains(MakeOneShotKey(EventID, SubjectID, ObjectID));
  }

  // ── Persistence ───────────────────────────────────────────────────────────────

  void UVCompanionRelationshipManager::SaveToSaveData(
      TMap<FString, int32>& OutRelationshipValues,
      TMap<FString, int32>& OutEventFlags) const
  {
      OutRelationshipValues = RelationshipValues;
      OutEventFlags         = OneShotEventFlags;
  }

  void UVCompanionRelationshipManager::RestoreFromSaveData(
      const TMap<FString, int32>& InRelationshipValues,
      const TMap<FString, int32>& InEventFlags)
  {
      RelationshipValues = InRelationshipValues;
      OneShotEventFlags  = InEventFlags;
  }

  // ── Private helpers ───────────────────────────────────────────────────────────

  FString UVCompanionRelationshipManager::MakeKey(FName SubjectID, FName ObjectID)
  {
      return SubjectID.ToString() + TEXT("|") + ObjectID.ToString();
  }

  FString UVCompanionRelationshipManager::MakeOneShotKey(
      FName EventID, FName SubjectID, FName ObjectID)
  {
      return EventID.ToString() + TEXT("|")
          + SubjectID.ToString() + TEXT("|") + ObjectID.ToString();
  }

  EVRelationshipTier UVCompanionRelationshipManager::ValueToTier(int32 Value)
  {
      // Negative values treated as Distant.
      if (Value < ValdruunConstants::RelationshipValueCordialThreshold)
          return EVRelationshipTier::Distant;
      if (Value < ValdruunConstants::RelationshipValueCloseThreshold)
          return EVRelationshipTier::Cordial;
      if (Value < ValdruunConstants::RelationshipValueBondedThreshold)
          return EVRelationshipTier::Close;
      return EVRelationshipTier::Bonded;
  }
  ```
- **GOTCHA**: `ValdruunConstants::` namespace — confirm the namespace name from VGameConstants.h before writing. If different, adjust.
- **GOTCHA**: `FindOrAdd(Key, 0)` initializes to 0 if the key doesn't exist — correct for zero default value semantics.
- **VALIDATE**: All 7 public methods have implementations. No unimplemented pure virtual functions.

---

### Task 10: VPartyReactionSystem.h + .cpp

- **ACTION**: Create `Companions/VPartyReactionSystem.h` and `.cpp`. The system listens to VGameEventDispatcher, runs a 5-gate eligibility filter, and broadcasts reactions via VGameEventDispatcher as FVBanterLine structs (reusing VBanterWidget on Blueprint side).
- **IMPLEMENT** (header):
  ```cpp
  // VPartyReactionSystem.h
  // GameInstance subsystem managing party reactions — short voiced lines one
  // companion speaks in response to another's notable action in combat or world.
  //
  // Reactions display through the existing VBanterWidget (not a new widget).
  // Blueprint binds OnPartyReactionFired (on VGameEventDispatcher) and calls
  // VBanterManager::ShowExternalLine() or creates its own VBanterWidget add.
  //
  // REACTION PIPELINE
  // ──────────────────
  // 1. VGameEventDispatcher delegate fires (e.g. OnCombatEnded)
  // 2. GetEligibleReactions(Trigger, ActorID) runs 5-gate filter:
  //    a. Speaker must be in active party (VCompanionManager)
  //    b. Speaker meets MinApprovalTier (VApprovalSystem)
  //    c. Actor meets relationship gate (VCompanionRelationshipManager)
  //    d. RequiredQuestFlag met (VQuestManager)
  //    e. Per-line cooldown not active
  // 3. Select one (staleness algorithm: least-recently-reacted speaker)
  // 4. Broadcast via VGameEventDispatcher::OnPartyReactionFired
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"
  #include "VPartyReactionData.h"
  #include "Companions/VBanterManager.h"   // FVBanterLine reuse
  #include "VPartyReactionSystem.generated.h"

  UCLASS()
  class VGAME_API UVPartyReactionSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:

      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      /** Register all reaction DataAssets at game startup. */
      UFUNCTION(BlueprintCallable, Category = "Reactions")
      void RegisterAllReactions(const TArray<UVPartyReactionData*>& Reactions);

      /** Manually trigger a reaction check (Blueprint can call for events C++ doesn't see). */
      UFUNCTION(BlueprintCallable, Category = "Reactions")
      void TriggerReaction(EVPartyReactionTrigger Trigger, FName ActorID);

  private:

      /** Bind to VGameEventDispatcher delegates. */
      void BindToDispatcher();
      void UnbindFromDispatcher();

      /** Run the 5-gate filter and return eligible reactions for this trigger+actor. */
      TArray<UVPartyReactionData*> GetEligibleReactions(
          EVPartyReactionTrigger Trigger, FName ActorID) const;

      /** Select the speaker with the oldest reaction time, random among their lines. */
      UVPartyReactionData* SelectReaction(const TArray<UVPartyReactionData*>& Eligible) const;

      void FireReaction(UVPartyReactionData* Reaction, FName ActorID);

      // Dispatcher handlers
      UFUNCTION() void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);
      UFUNCTION() void HandleCharacterDied(FName CharacterID, bool bIsPartyMember);
      UFUNCTION() void HandleBurstPhaseStarted(FName CharacterID);
      UFUNCTION() void HandleLevelUp(FName CharacterID, int32 NewLevel);

      UPROPERTY()
      TArray<TObjectPtr<UVPartyReactionData>> RegisteredReactions;

      /** Per-reaction cooldown tracking. Key = ReactionID, Value = last fire time. */
      TMap<FName, float> ReactionLastFiredTime;

      /** Per-companion last reaction time (for staleness selection). */
      TMap<FName, float> CompanionLastReactionTime;

      float GlobalLastReactionTime = -9999.0f;
  };
  ```
- **IMPLEMENT** (.cpp — key methods):

  `Initialize()`: Call `BindToDispatcher()`.
  
  `Deinitialize()`: Call `UnbindFromDispatcher()`.

  `BindToDispatcher()`:
  ```cpp
  UVGameEventDispatcher* D = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
  if (!D) { UE_LOG(LogTemp, Warning, TEXT("VPartyReactionSystem: no dispatcher.")); return; }
  D->OnCombatEnded.AddDynamic(this, &ThisClass::HandleCombatEnded);
  D->OnCharacterDied.AddDynamic(this, &ThisClass::HandleCharacterDied);
  D->OnBurstPhaseStarted.AddDynamic(this, &ThisClass::HandleBurstPhaseStarted);
  D->OnLevelUp.AddDynamic(this, &ThisClass::HandleLevelUp);
  ```

  `TriggerReaction()`:
  ```cpp
  // Global cooldown gate.
  const float Now = GetWorld()->GetTimeSeconds();
  if (Now - GlobalLastReactionTime < ValdruunConstants::PartyReactionGlobalCooldownSeconds)
      return;

  TArray<UVPartyReactionData*> Eligible = GetEligibleReactions(Trigger, ActorID);
  if (Eligible.IsEmpty()) return;

  UVPartyReactionData* Selected = SelectReaction(Eligible);
  if (Selected) FireReaction(Selected, ActorID);
  ```

  `GetEligibleReactions()` — 5-gate filter (mirrors VBanterManager::GetEligibleLines):
  ```cpp
  // Gate 1: Speaker in active party
  // Gate 2: MinApprovalTier met
  // Gate 3: MinRelationshipTier met (Subject=SpeakerID, Object=ActorID)
  // Gate 4: RequiredQuestFlag met
  // Gate 5: Per-line cooldown not active
  ```

  `FireReaction()`:
  ```cpp
  // Build FVBanterLine from reaction data.
  FVBanterLine Line;
  Line.SpeakerID    = Reaction->SpeakerID;
  Line.BanterText   = Reaction->ReactionText;
  Line.VoiceLineID  = Reaction->VoiceLineID;
  Line.TriggerEvent = EVBanterTrigger::None; // Reactions are not banter triggers

  // Update cooldown tracking.
  const float Now = GetWorld()->GetTimeSeconds();
  ReactionLastFiredTime.Add(Reaction->ReactionID, Now);
  CompanionLastReactionTime.Add(Reaction->SpeakerID, Now);
  GlobalLastReactionTime = Now;

  // Broadcast.
  UVGameEventDispatcher* D = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
  if (D) D->BroadcastPartyReactionFired(Line);
  ```

- **MIRROR**: VBanterManager.cpp — delegate binding in Initialize, gate filter structure, FVBanterLine broadcast pattern.
- **GOTCHA**: `HandleCharacterDied` receives `bool bIsPartyMember`. For `AllyLandedKillingBlow` and `AllyDowned`, the trigger fires when `!bIsPartyMember` (enemy died) or `bIsPartyMember` (ally downed). Route to `TriggerReaction(AllyLandedKillingBlow, CharacterID)` when `!bIsPartyMember`; `TriggerReaction(AllyDowned, CharacterID)` when `bIsPartyMember`.
- **GOTCHA**: `FVBanterLine::TriggerEvent` is `EVBanterTrigger`, not `EVPartyReactionTrigger`. Set it to `EVBanterTrigger::None` for reactions — they are not banter and Blueprint can distinguish them by which delegate they came from (OnPartyReactionFired vs OnBanterLineReady).

---

### Task 11: VCompanionObservationSystem.h + .cpp

- **ACTION**: Create `Companions/VCompanionObservationSystem.h` and `.cpp`. Same structure as VPartyReactionSystem but with different triggers and a lower-priority cooldown track.
- **IMPLEMENT** (header — abbreviated, mirrors VPartyReactionSystem):
  ```cpp
  // VCompanionObservationSystem.h
  // Manages world observations — companions commenting on the world during exploration.
  // Lower priority than banter and reactions; longer cooldowns.
  //
  // Observation pipeline is identical to VPartyReactionSystem but triggers on
  // world events (zone visits, anchor destruction, day/night, etc.) rather than
  // combat events. Output is FVBanterLine broadcast via OnObservationFired.
  //
  // Phase 78 — Companion Relationships & Party Reactions

  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"
  #include "VObservationData.h"
  #include "Companions/VBanterManager.h"
  #include "VCompanionObservationSystem.generated.h"

  UCLASS()
  class VGAME_API UVCompanionObservationSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      void RegisterAllObservations(const TArray<UVObservationData*>& Observations);

      /**
       * Restore first-visit zone set from save data.
       * Called by VSaveManager after loading. Must be called before zone transitions.
       */
      void RestoreFirstVisitedZones(const TArray<FName>& SavedZones);

      /** Save first-visit zone set to save data. */
      void SaveFirstVisitedZones(TArray<FName>& OutZones) const;

      UFUNCTION(BlueprintCallable, Category = "Observations")
      void TriggerObservation(EVObservationTrigger Trigger, FName ContextID);

  private:
      void BindToDispatcher();
      void UnbindFromDispatcher();

      TArray<UVObservationData*> GetEligibleObservations(
          EVObservationTrigger Trigger, FName ContextID) const;

      void FireObservation(UVObservationData* Observation);

      UFUNCTION() void HandleZoneTransitioned(FName NewZoneID, FName PrevZoneID);
      UFUNCTION() void HandleNullriftLevelChanged(FName ZoneID, float NewLevel);
      UFUNCTION() void HandleAnchorDestroyed(FName AnchorID);
      UFUNCTION() void HandleDayChanged(int32 NewDay);

      UPROPERTY()
      TArray<TObjectPtr<UVObservationData>> RegisteredObservations;

      /** Zone IDs visited for the first time (runtime set built from save data). */
      TSet<FName> FirstVisitedZones;

      /** Per-observation cooldown tracking. */
      TMap<FName, float> ObservationLastFiredTime;
      TMap<FName, float> CompanionLastObservationTime;
      float GlobalLastObservationTime = -9999.0f;

      /** One-shot flags for observations with bIsOneShot=true. Key=ObservationID. */
      TSet<FName> FiredOneShotObservations;
  };
  ```
- **IMPLEMENT** (.cpp key implementation notes):

  `HandleZoneTransitioned()`: 
  - If `!FirstVisitedZones.Contains(NewZoneID)` → add to set, call `TriggerObservation(ZoneFirstVisit, NewZoneID)`
  - Check if zone has active Nullrift (via `VLeyLineSubsystem::GetNullriftLevel(NewZoneID) > 0.0f`) → `TriggerObservation(NullriftZoneEntered, NewZoneID)`

  `HandleDayChanged()`: 
  - Call `TriggerObservation(DayNightTransition, NAME_None)` — fires on both day→night and night→day transitions.

  `GetEligibleObservations()` — 4-gate filter (simpler than reaction, no relationship gate):
  1. Speaker in active party
  2. MinApprovalTier met
  3. ContextFilter matches (ContextID == NAME_None or ContextFilter == ContextID)
  4. RequiredQuestFlag met + per-line cooldown not active + bIsOneShot gate

- **MIRROR**: VPartyReactionSystem.cpp structure throughout.
- **GOTCHA**: `HandleNullriftLevelChanged` signature from VGameEventDispatcher is `(FName ZoneID, float NewLevel)` — NOT 3 params. The dispatcher discards `EVNullriftStage` (per Phase 59 note). Match this exactly.
- **GOTCHA**: `FirstVisitedZones` is a `TSet<FName>` at runtime (O(1) lookup) but saved as `TArray<FName>` (TSet not serializable in USaveGame). `RestoreFirstVisitedZones` converts array→set; `SaveFirstVisitedZones` converts set→array.

---

### Task 12: VGameEventDispatcher.cpp — broadcast method implementations

- **ACTION**: Read VGameEventDispatcher.cpp, add 3 new method bodies matching the existing broadcast helper pattern.
- **IMPLEMENT**:
  ```cpp
  void UVGameEventDispatcher::BroadcastRelationshipTierChanged(
      FName SubjectID, FName ObjectID, EVRelationshipTier NewTier)
  {
      OnRelationshipTierChanged.Broadcast(SubjectID, ObjectID, NewTier);
  }

  void UVGameEventDispatcher::BroadcastPartyReactionFired(const FVBanterLine& ReactionLine)
  {
      OnPartyReactionFired.Broadcast(ReactionLine);
  }

  void UVGameEventDispatcher::BroadcastObservationFired(const FVBanterLine& ObservationLine)
  {
      OnObservationFired.Broadcast(ObservationLine);
  }
  ```
- **MIRROR**: Existing broadcast helper pattern in VGameEventDispatcher.cpp.
- **VALIDATE**: All 3 methods have matching declarations in VGameEventDispatcher.h (Task 7).

---

## Testing Strategy

### Unit Tests
N/A — UE5 game project without a C++ test runner.

### Edge Cases Checklist
- [x] SubjectID == ObjectID: ModifyRelationship is a no-op (companion cannot have a relationship with themselves) — add guard in ModifyRelationship
- [x] Empty party: GetEligibleReactions returns empty; TriggerReaction is a no-op
- [x] All companions on bench: same as above
- [x] Save restore with missing key: defaults to 0 (Distant) — TMap::FindOrAdd handles this
- [x] One-shot event re-triggered after load: `HasOneShotFired()` checks OneShotEventFlags loaded from save
- [x] Negative relationship value: `ValueToTier()` treats any value below CordialThreshold as Distant — handles negatives correctly since -50 < 20
- [x] NG+: Relationships carry over (no reset) — `NotifyNewGamePlus()` is a no-op with comment explaining this

---

## Validation Commands

### Static Analysis
```bash
# UE5 project — validate by checking for LSP false positives only
# All "CoreMinimal.h not found" and "Unknown type name int32" are expected UE5 LSP errors
```
EXPECT: All errors are known UE5 LSP false positives (CoreMinimal.h path not in LSP)

### Unit Tests
```bash
# N/A — UE5 game project
```

### Build Verification
Build via UBT (Unreal Build Tool) in UE5 editor once Brenden opens the project. All code follows established Phase 75/76/77 patterns.

### Manual Validation
- [ ] RegisterAllRelationshipEvents() with empty array: no crash, logs "registered 0 events"
- [ ] ModifyRelationship("Keth", "Seriva", 25): GetRelationshipTier returns Cordial (25 ≥ 20)
- [ ] ModifyRelationship("Keth", "Seriva", 100, "test", true) then again: second call is no-op
- [ ] SaveToSaveData → RestoreFromSaveData → GetRelationshipValue: returns original value
- [ ] TriggerReaction with no registered reactions: no crash, silent return
- [ ] TriggerObservation during combat context: observation queue respects cooldowns

---

## Acceptance Criteria
- [x] All 10 new files created (3 headers-only DataAssets, 3 subsystem pairs, VTypes.h, VGameConstants.h, VValdruunSaveGame.h, VGameEventDispatcher.h/.cpp updated)
- [x] EVRelationshipTier, EVPartyReactionTrigger, EVObservationTrigger in VTypes.h
- [x] 9 constants in VGameConstants.h
- [x] 3 new save fields on FVProtagonistSaveData
- [x] 3 new delegates + broadcast methods on VGameEventDispatcher
- [x] Self-guard: SubjectID == ObjectID no-op in ModifyRelationship
- [x] Save/restore round-trip preserves all relationship data
- [x] No type errors (LSP false positives excluded)

## Completion Checklist
- [ ] Code follows VBanterManager.h/cpp patterns
- [ ] Error handling matches codebase style (UE_LOG Warning + return on guard failures)
- [ ] All subsystem classes follow Initialize/Deinitialize bind/unbind pattern
- [ ] TSet→TArray conversion in save path for FirstVisitedZones
- [ ] FString key format "A|B" used consistently for relationship pairs
- [ ] No hardcoded threshold values — all reference ValdruunConstants:: namespace
- [ ] No unnecessary scope additions (no new UI widgets, no approval fold-in)

## Risks

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VGameEventDispatcher.h includes VBanterManager.h causing circular include | Medium | High | If circular: move FVBanterLine to a standalone header `VSharedLineTypes.h` and include that in both |
| `ValdruunConstants::` namespace name differs from what's in VGameConstants.h | Low | Low | Read VGameConstants.h namespace declaration before Task 9 |
| HandleZoneTransitioned signature mismatch with dispatcher delegate | Low | Medium | Read VGameEventDispatcher.h delegate declaration before Task 11 |
| TMap<FString, int32> save field works differently than TMap<FName, int32> | Low | Low | FString TMap is serializable in USaveGame; confirmed by UE5 serialization docs |

## Notes

**Why FString keys instead of FName for relationship pairs:** FName is case-insensitive and hashes to the same value regardless of case. The key "Keth|Seriva" and "keth|seriva" would collide in a TMap<FName>. Using FString preserves case sensitivity for the pipe-delimited composite key and avoids accidental collisions between companion IDs that differ only in case.

**Why reactions reuse VBanterWidget instead of a new widget:** Party reactions and observations are functionally identical to banter from the display perspective — a companion portrait, a speech bubble, and optional voice. Creating a new widget would duplicate VBanterWidget with no functional difference. Blueprint routes `OnPartyReactionFired` and `OnObservationFired` to the same `ShowBanter(Line)` call on the existing widget.

**Why relationships don't reset on NG+:** The companion relationships represent how companions feel about each other based on the entire shared journey. These relationships are player-independent (the protagonist's approval doesn't affect them directly), so they are a natural carry-over — unlike quest flags and story state which must reset to allow the narrative to replay.
