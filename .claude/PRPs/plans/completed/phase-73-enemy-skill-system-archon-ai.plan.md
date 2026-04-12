# Plan: Phase 73 — Enemy Skill System & Archon AI

## Summary
Add a data-driven enemy skill layer to Valdruun's combat. Currently, `VEnemyAIController` returns a coarse `EVAIActionType` (5 categories) and delegates all skill logic to Blueprint. Phase 73 adds `UVEnemySkillData` / `UVEnemySkillSet` DataAssets, a `UVEnemyAIDecisionTree` UObject that selects a specific skill each turn, `UVBossSkillPhaseData` for boss phase skill management, and `UVArchonSkillComponent` for per-Archon custom abilities. Enemies without a SkillSet fall back to the existing `EVAIActionType` path — zero Blueprint breakage.

## User Story
As a player, I want enemies to have distinct named skills with telegraphed wind-ups, proper cooldowns, and Archons to exhibit multi-phase behaviour with unique named abilities, so that combat feels strategic rather than abstract.

## Problem → Solution
Enemies use anonymous category-tagged actions (`EVAIActionType`) → Enemies use named `UVEnemySkillData` assets selected by a priority-weighted decision tree, with per-Archon custom logic for special mechanics (mirror clones, gravity removal, shadow merge).

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` lines 553–730
- **PRD Phase**: Phase 73
- **Estimated Files**: 7 new + 7 modified = 14

---

## UX Design

### Before
```
┌──────────────────────────────────────────────────┐
│  Turn order portrait: "?" intent icon            │
│  Enemy selects: ElementalSkill (generic)         │
│  No specific skill name, no wind-up announce     │
└──────────────────────────────────────────────────┘
```

### After
```
┌──────────────────────────────────────────────────┐
│  Turn order portrait: ⚡ Magic icon (telegraphed) │
│  "Archon Valdris is charging Crystal Blizzard!"  │
│  Wind-up: 1 turn warning shown in turn queue     │
│  Skill executes with named damage + status       │
└──────────────────────────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Turn order HUD | Generic `EVAIActionType` icon | Named skill + wind-up bar if WindUpTurns > 0 | BIE `OnWindUpStarted` |
| Boss HP threshold | Phase resets shields + status | Phase also updates available skill set + AIBehaviorMode | New ExecutePhaseTransition step |
| Archon special abilities | Blueprint-only placeholder | `VArchonSkillComponent::ExecuteCustomSkill(SkillID, Targets)` | Routes by ArchonIndex |

---

## Mandatory Reading

Files that MUST be read before implementing:

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/AI/VEnemyAIController.h` | all | Pattern to extend — HandleTurnBegun, SelectTarget, ExecuteAITurn |
| P0 | `Valdruun/Source/VGame/AI/VEnemyAIController.cpp` | all | Actual SelectAction implementation to keep as fallback |
| P0 | `Valdruun/Source/VGame/AI/VBossCharacter.h` | all | ExecutePhaseTransition to extend in Task 10 |
| P0 | `Valdruun/Source/VGame/AI/VEnemyCharacter.h` | all | InitializeFromData, EnemyDataAsset field pattern |
| P0 | `Valdruun/Source/VGame/AI/VEnemyData.h` | all | Existing fields — SkillSet field goes at the end |
| P1 | `Valdruun/Source/VGame/VTypes.h` | 900–950 | EVActionIntentType already exists from Phase 33 |
| P1 | `Valdruun/Source/VGame/VGameConstants.h` | 270–280 | Last constants — Phase 73 block appends after |
| P2 | `Valdruun/Source/VGame/Combat/VDamageCalculator.h` | all | How damage is applied — enemies use same path |

## External Documentation

| Topic | Source | Key Takeaway |
|---|---|---|
| UDataAsset pattern | Existing VEnemyData.h, VZoneThreatData.h | `UCLASS()` with `EditAnywhere` UPROPERTY fields, no constructor logic |
| EVActionIntentType | VTypes.h:932 | Already defined (Phase 33), use directly in VEnemySkillData::TelegraphIntentType |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: Valdruun/Source/VGame/AI/VEnemyData.h
// UDataAsset subclass naming: UV prefix, DataAsset suffix
UCLASS()
class VGAME_API UVEnemySkillData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Skill")
    FName SkillID = NAME_None;
};
```

### CONTROLLER_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/AI/VEnemyAIController.cpp:84–150
// HandleTurnBegun: guard (InCharacter != GetPawn()), read live difficulty,
// call SelectTarget, call SelectAction/SelectSkill, call BlueprintImplementableEvent
void AVEnemyAIController::HandleTurnBegun(AVBaseCharacter* InCharacter)
{
    if (InCharacter != GetPawn()) { return; }
    AVEnemyCharacter* EnemyChar = GetEnemyCharacter();
    if (!EnemyChar || !EnemyChar->IsAlive()) { return; }
    // NEVER cache difficulty — read live every turn
    UVDifficultySubsystem* DiffSys = GI->GetSubsystem<UVDifficultySubsystem>();
    EVDifficulty CurrentDifficulty = DiffSys ? DiffSys->GetCurrentDifficulty() : EVDifficulty::Unveiled;
    // ...
    ExecuteAITurn(Target, ChosenAction); // BlueprintImplementableEvent
}
```

### BLUEPRINT_IMPLEMENTABLE_EVENT
```cpp
// SOURCE: Valdruun/Source/VGame/AI/VEnemyAIController.h:147
// BIE naming: verb + noun, no On prefix, BlueprintImplementableEvent
UFUNCTION(BlueprintImplementableEvent, Category = "AI")
void ExecuteAITurn(AVBaseCharacter* Target, EVAIActionType ActionType);
```

### PHASE_TRANSITION_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/AI/VBossCharacter.cpp
// ExecutePhaseTransition steps in order:
// 1. Increment CurrentPhaseIndex
// 2. Reset shields
// 3. Apply status to party
// 4. Broadcast OnPhaseTransition BIE
// Phase 73 adds step 2.5: update skill set on AI controller
void AVBossCharacter::ExecutePhaseTransition(int32 TransitionIndex)
{
    // ... existing steps 1-3 ...
    // NEW: notify AI controller of new phase + behavior mode
    // ... step 4: OnPhaseTransition BIE ...
}
```

### DATA_ASSET_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VZoneThreatData.h
// Pure data — no logic in DataAsset. Only UPROPERTY fields + no constructor.
UCLASS()
class VGAME_API UVZoneThreatData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Threat")
    EVThreatLevel ThreatLevel = EVThreatLevel::Low;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Threat")
    TArray<EVElementType> DominantEnemyElements;
};
```

### ENUM_IN_VTYPES
```cpp
// SOURCE: Valdruun/Source/VGame/VTypes.h:932 (Phase 33 block pattern)
// All new enums for a phase go in a labeled block at the bottom of VTypes.h
// =========================================================
// PHASE 73 — ENEMY SKILL SYSTEM
// =========================================================
UENUM(BlueprintType)
enum class EVEnemySkillType : uint8
{
    PhysicalAttack    UMETA(DisplayName = "Physical Attack"),
    // ...
};
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VTypes.h` | UPDATE | Add EVEnemySkillType, EVEnemyTargetType, EVAIBehaviorMode enums |
| `VGameConstants.h` | UPDATE | Phase 73 constants block |
| `AI/VEnemySkillData.h` | CREATE | UDataAsset — single enemy skill definition |
| `AI/VEnemySkillSet.h` | CREATE | UDataAsset — full skill set + weights + phase overrides |
| `AI/VBossSkillPhaseData.h` | CREATE | UDataAsset — boss phase skill definitions |
| `AI/VEnemyAIDecisionTree.h` | CREATE | UObject — skill selection logic |
| `AI/VEnemyAIDecisionTree.cpp` | CREATE | Decision tree implementation |
| `AI/VArchonSkillComponent.h` | CREATE | UActorComponent — custom Archon special abilities |
| `AI/VArchonSkillComponent.cpp` | CREATE | Custom logic per Archon, routed by ArchonIndex |
| `AI/VEnemyData.h` | UPDATE | Add `TObjectPtr<UVEnemySkillSet> SkillSet` field |
| `AI/VEnemyAIController.h` | UPDATE | Add SelectSkill, ExecuteAISkill BIE, SetBehaviorMode |
| `AI/VEnemyAIController.cpp` | UPDATE | Decision tree integration in HandleTurnBegun |
| `AI/VBossCharacter.h` | UPDATE | Add PhaseSkillData field, UpdatePhaseSkills declaration |
| `AI/VBossCharacter.cpp` | UPDATE | Call UpdatePhaseSkills in ExecutePhaseTransition |

## NOT Building

- Actual damage values, HP thresholds, or stat numbers in C++ — all go in DataAsset editors
- Animation playback for wind-up or skill execution — Blueprint's job
- Any UI widget changes — telegraph is read from `VEnemySkillData::TelegraphIntentType` by existing `VTurnPortraitWidget`
- VBuffStackManager.InvertAllBuffs() for Archon Elareth — that subsystem doesn't exist yet (Phase comment only)
- VeilboundInquisitor `MindRead` / `AdaptiveStrike` actual logic — names defined in DataAsset, custom behavior via `SpecialBehaviorID` that Blueprint reads

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Phase 73 enum block
- **ACTION**: Append a Phase 73 enum block to the bottom of VTypes.h
- **IMPLEMENT**:
  - `EVEnemySkillType` (13 values): PhysicalAttack, ElementalAttack, AoEAttack, StatusApplication, SelfBuff, PartyDebuff, Shield, Summon, PhaseTransition, Signature, NullAbility, MirrorAbility, GravityAbility
  - `EVEnemyTargetType` (9 values): SingleLowestHP, SingleHighestThreat, SingleRandom, AllPartyMembers, VanguardRow, MidRow, RearRow, Self, AllEnemyAllies
  - `EVAIBehaviorMode` (6 values): Balanced, Aggressive, Defensive, Erratic, Desperate, Passive
- **MIRROR**: ENUM_IN_VTYPES pattern — block header, UENUM(BlueprintType), uint8 backing, UMETA DisplayNames
- **IMPORTS**: N/A — VTypes.h has no includes of its own
- **GOTCHA**: `EVAIActionType` already lives in `VEnemyAIController.h` (not VTypes.h) — do NOT move it. Only add these three new enums to VTypes.h.
- **VALIDATE**: Grep for `EVAIBehaviorMode` — should appear exactly once

### Task 2: VGameConstants.h — Phase 73 constants block
- **ACTION**: Append a Phase 73 constants block to VGameConstants.h
- **IMPLEMENT**:
  ```cpp
  // =========================================================
  // PHASE 73 — ENEMY SKILL SYSTEM
  // =========================================================
  constexpr int32  EnemySkillMaxCooldownTurns        = 10;    // Cap on cooldown values to prevent infinite
  constexpr float  EnemySkillDefaultWeight            = 1.0f;  // Default weight when not in PreferredSkillWeights
  constexpr int32  EnemySkillMaxPhaseIndex            = 2;     // Bosses have max 3 phases (0, 1, 2)
  constexpr float  NullBombSelfDestructHPThreshold    = 0.20f; // VeilboundCultist NullBomb trigger
  constexpr int32  AbsorbAndReturnMaxCharges          = 3;     // Syreth: max skills absorbed before return
  constexpr int32  ValdrisFragmentCount               = 5;     // Archon Valdris Phase 3 fragment count
  constexpr float  KaelFinalPhaseHPThreshold          = 0.01f; // HP<1% triggers NullComplete
  constexpr int32  MirrorProtocolMaxCopiedSkills      = 8;     // Voryn: max player skills copied per battle
  constexpr float  PhaseShiftMissChance               = 0.25f; // Syreth Phase 2: standard attack miss chance
  constexpr float  ShadowMergeReflectRatio            = 0.50f; // Voryn Phase 3: damage reflection ratio
  constexpr int32  ShadowMergeExposedTurns            = 2;     // Turns Voryn is exposed after Light break
  constexpr int32  JudgmentSeraphWindUpTurns          = 3;     // DivineJudgment wind-up turn count
  ```
- **MIRROR**: VGameConstants.h pattern — constexpr with single explanatory comment per constant
- **IMPORTS**: N/A
- **GOTCHA**: No magic numbers anywhere else in Phase 73 files — every literal that recurs must be a named constant here
- **VALIDATE**: All 13 constants above are present and compiling

### Task 3: VEnemySkillData.h — new UDataAsset
- **ACTION**: Create `Valdruun/Source/VGame/AI/VEnemySkillData.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VEnemySkillData.generated.h"

  UCLASS()
  class VGAME_API UVEnemySkillData : public UDataAsset
  {
      GENERATED_BODY()
  public:
      // Identity
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FName SkillID = NAME_None;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FText DisplayName;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FText Description;
      // Skill parameters
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") EVEnemySkillType SkillType = EVEnemySkillType::PhysicalAttack;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") EVEnemyTargetType TargetType = EVEnemyTargetType::SingleLowestHP;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") EVElementType ElementType = EVElementType::None;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float BaseDamageMultiplier = 1.0f;
      // Status application
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status") EVStatusEffect StatusEffect = EVStatusEffect::None;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status") float StatusChance = 0.0f;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status") int32 StatusDuration = 2;
      // Timing
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing") int32 CooldownTurns = 0;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing") int32 WindUpTurns = 0;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing") bool bIsInterruptible = false;
      // Phase gating
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase") int32 PhaseMinimum = 0;
      // HUD telegraph
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD") EVActionIntentType TelegraphIntentType = EVActionIntentType::Unknown;
      // Archon special logic
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Special") bool bNullriftAuraEnabled = false;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Special") FName SpecialBehaviorID = NAME_None;
  };
  ```
- **MIRROR**: DATA_ASSET_PATTERN — pure data, no logic, no constructor
- **IMPORTS**: `Engine/DataAsset.h`, `VTypes.h`
- **GOTCHA**: `EVActionIntentType` is in VTypes.h (Phase 33 — already exists). Do NOT redefine it. `EVElementType`, `EVStatusEffect` are also in VTypes.h.
- **VALIDATE**: File compiles standalone (no circular includes)

### Task 4: VEnemySkillSet.h — new UDataAsset
- **ACTION**: Create `Valdruun/Source/VGame/AI/VEnemySkillSet.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VEnemySkillData.h"
  #include "VEnemySkillSet.generated.h"

  UCLASS()
  class VGAME_API UVEnemySkillSet : public UDataAsset
  {
      GENERATED_BODY()
  public:
      // Identity — matches VEnemyData::EnemyID for validation
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Set") FName EnemyID = NAME_None;
      // Full pool of skills available to this enemy across all phases
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Set")
      TArray<TObjectPtr<UVEnemySkillData>> Skills;
      // The default melee hit used when all skills are on cooldown
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Set")
      TObjectPtr<UVEnemySkillData> BasicAttack;
      // Designer-tuned weights for skill selection. SkillID → weight (default 1.0 if absent).
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Set")
      TMap<FName, float> PreferredSkillWeights;
      // Per-phase skill overrides: PhaseIndex → list of SkillIDs ADDED in that phase.
      // Skills not listed here are available from Phase 0 onward.
      // Skills with PhaseMinimum > current phase are filtered by the decision tree anyway.
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Set")
      TMap<int32, TArray<TObjectPtr<UVEnemySkillData>>> PhaseSkillOverrides;
  };
  ```
- **MIRROR**: DATA_ASSET_PATTERN — no constructor, TObjectPtr for UObject refs
- **IMPORTS**: `VEnemySkillData.h` (full include needed — TArray of TObjectPtr<UVEnemySkillData>)
- **GOTCHA**: `TMap` in UPROPERTY requires `EditAnywhere` plus the value type to be a UPROPERTY-compatible type. `TArray<TObjectPtr<UVEnemySkillData>>` inside a TMap is valid in UE5.
- **VALIDATE**: File compiles; `PhaseSkillOverrides` is visible in Blueprint

### Task 5: VBossSkillPhaseData.h — new UDataAsset
- **ACTION**: Create `Valdruun/Source/VGame/AI/VBossSkillPhaseData.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VEnemySkillData.h"
  #include "VBossSkillPhaseData.generated.h"

  UCLASS()
  class VGAME_API UVBossSkillPhaseData : public UDataAsset
  {
      GENERATED_BODY()
  public:
      // Identity
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase") FName BossID = NAME_None;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase") int32 PhaseIndex = 0;
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase") FName PhaseName = NAME_None;
      // Skills available during this phase (in addition to SkillSet defaults)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      TArray<TObjectPtr<UVEnemySkillData>> AvailableSkills;
      // SkillIDs to remove from the pool when this phase begins (from earlier phases)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      TArray<FName> RemovedSkillIDs;
      // SkillIDs added fresh in this phase (must also be in AvailableSkills)
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      TArray<FName> NewSkillIDs;
      // Optional: a special skill fired automatically at the moment of phase transition
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      TObjectPtr<UVEnemySkillData> PhaseTransitionSkill;
      // Text announced in the battle log when this phase begins
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      FText PhaseTransitionAnnouncement;
      // How the AI changes its decision-making once in this phase
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
      EVAIBehaviorMode AIBehaviorShift = EVAIBehaviorMode::Balanced;
  };
  ```
- **MIRROR**: DATA_ASSET_PATTERN
- **IMPORTS**: `VEnemySkillData.h`, `VTypes.h`
- **GOTCHA**: One `UVBossSkillPhaseData` asset per boss phase (not one per boss). Naming: `DA_BossPhaseData_Valdris_1`, `DA_BossPhaseData_Valdris_2`, etc.
- **VALIDATE**: File compiles

### Task 6: VEnemyData.h — add SkillSet field
- **ACTION**: Add `TObjectPtr<UVEnemySkillSet> SkillSet` field to the existing `UVEnemyData` class
- **IMPLEMENT**: Find the end of the data fields section (before display/VFX fields) and add:
  ```cpp
  // ─────────────────────────────────────────────────────────────────────
  // SKILL SYSTEM (Phase 73)
  // ─────────────────────────────────────────────────────────────────────

  /**
   * The skill set defining all named skills this enemy can use.
   * If null, the enemy falls back to the legacy EVAIActionType decision tree
   * (BasicAttack / ElementalSkill / StatusSkill) from Phase 12.
   *
   * Assign DA_EnemySkillSet_<EnemyID> here. Leave null for placeholder
   * enemies that have not yet received a designer-authored skill set.
   *
   * Phase 73 addition.
   */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill System")
  TObjectPtr<UVEnemySkillSet> SkillSet;
  ```
- **MIRROR**: VEnemyData.h existing field comment style — section header, then doc comment, then UPROPERTY
- **IMPORTS**: Add `#include "VEnemySkillSet.h"` or a forward declaration. Use forward declaration in header: `class UVEnemySkillSet;` with the include in VEnemyData.cpp (but VEnemyData is a header-only DataAsset — add the full include directly since TObjectPtr requires the full type for UE reflection)
- **GOTCHA**: VEnemyData.h is a `.h`-only file (no .cpp) — the `#include "VEnemySkillSet.h"` must go directly in the header after the existing includes
- **VALIDATE**: Grep for `SkillSet` in VEnemyData.h — appears exactly once

### Task 7: VEnemyAIDecisionTree.h + VEnemyAIDecisionTree.cpp
- **ACTION**: Create `Valdruun/Source/VGame/AI/VEnemyAIDecisionTree.h` and `.cpp`
- **IMPLEMENT** (header):
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "UObject/NoExportTypes.h"
  #include "VTypes.h"
  #include "VEnemyAIDecisionTree.generated.h"

  class UVEnemySkillData;
  class UVEnemySkillSet;
  class AVBaseCharacter;
  class AVEnemyCharacter;

  UCLASS()
  class VGAME_API UVEnemyAIDecisionTree : public UObject
  {
      GENERATED_BODY()
  public:
      /**
       * Initialize from a skill set. Call from VEnemyAIController::OnPossess
       * after confirming EnemyDataAsset->SkillSet is not null.
       */
      void Initialize(UVEnemySkillSet* InSkillSet);

      /**
       * Decrement all active cooldown counters by 1. Call at the start of
       * this enemy's turn, before SelectSkill(). Cooldowns of 0 are removed.
       */
      void TickCooldowns();

      /**
       * Select the best skill for this turn.
       *
       * Pipeline:
       * 1. Filter Skills by PhaseMinimum <= CurrentPhase and cooldown == 0.
       * 2. Apply priority conditions (UseWhenHPBelow, status, row targeting).
       * 3. Apply difficulty modifier (Woven Path: random; Nullborn: lowest-HP focus, full kit).
       * 4. Weight-based random from remaining candidates (PreferredSkillWeights).
       * 5. Set TelegraphIntentType on the selected skill (Blueprint reads it).
       * If no skill passes the filter, return BasicAttack from the SkillSet.
       *
       * @param Self           The enemy character taking this turn.
       * @param PartyMembers   Alive, non-enemy party members.
       * @param Phase          Current boss phase index (0 for non-boss enemies).
       * @param BehaviorMode   Current AI behavior mode (affects weighting).
       * @param Difficulty     Live difficulty from VDifficultySubsystem.
       * @return               The selected skill data asset. Never null — falls
       *                       back to BasicAttack if all other options fail.
       */
      UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
      UVEnemySkillData* SelectSkill(
          AVEnemyCharacter*              Self,
          const TArray<AVBaseCharacter*>& PartyMembers,
          int32                          Phase,
          EVAIBehaviorMode               BehaviorMode,
          EVDifficulty                   Difficulty);

      /**
       * Notify the decision tree that a skill was used, starting its cooldown.
       * Call from VEnemyAIController after ExecuteAISkill fires.
       * No-op if the skill has CooldownTurns == 0.
       *
       * @param SkillID  The FName SkillID of the used skill.
       */
      UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
      void NotifySkillUsed(FName SkillID);

      /**
       * Update the active phase. Call from VBossCharacter when a phase
       * transition fires. Filters available skills by PhaseMinimum.
       */
      UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
      void SetCurrentPhase(int32 NewPhase);

      /** Reset all cooldowns and phase to 0. Call at battle start. */
      UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
      void ResetForNewBattle();

      /** Returns true if the given skill is currently on cooldown. */
      UFUNCTION(BlueprintPure, Category = "AI Decision Tree")
      bool IsSkillOnCooldown(FName SkillID) const;

  private:
      /** The skill set this tree was initialized from. */
      UPROPERTY()
      TObjectPtr<UVEnemySkillSet> CachedSkillSet;

      /** Remaining cooldown turns per skill (SkillID → TurnsRemaining). */
      TMap<FName, int32> CooldownCounters;

      /** Current boss phase (0-indexed). Used to filter PhaseMinimum. */
      int32 CurrentPhase = 0;

      /** Apply difficulty-specific adjustments to the candidate list. */
      void ApplyDifficultyFilter(
          TArray<UVEnemySkillData*>& Candidates,
          EVDifficulty               Difficulty,
          EVAIBehaviorMode           BehaviorMode,
          const TArray<AVBaseCharacter*>& PartyMembers);

      /** Pick a skill from weighted candidates (PreferredSkillWeights). */
      UVEnemySkillData* WeightedRandom(
          const TArray<UVEnemySkillData*>& Candidates) const;
  };
  ```
- **IMPLEMENT** (cpp key logic):
  - `Initialize(InSkillSet)`: null-guard, cache SkillSet, `CooldownCounters.Empty()`, `CurrentPhase = 0`
  - `TickCooldowns()`: iterate `CooldownCounters`, decrement, remove entries that reach 0
  - `SelectSkill(...)`:
    1. Guard: if `!CachedSkillSet`, return nullptr (controller handles fallback)
    2. Build `TArray<UVEnemySkillData*> Candidates` — add from `CachedSkillSet->Skills` where `skill->PhaseMinimum <= CurrentPhase` AND `!IsSkillOnCooldown(skill->SkillID)`
    3. If BehaviorMode == Desperate: sort Candidates by BaseDamageMultiplier descending
    4. If BehaviorMode == Defensive: push self-buff/shield skills to front
    5. `ApplyDifficultyFilter(Candidates, Difficulty, BehaviorMode, PartyMembers)`
    6. If Candidates empty: return `CachedSkillSet->BasicAttack` (never null — validated in Initialize)
    7. Return `WeightedRandom(Candidates)`
  - `WeightedRandom(Candidates)`: sum weights from `PreferredSkillWeights`, roll, iterate cumulative
  - `ApplyDifficultyFilter`: WovenPath — shuffle Candidates + take first; Nullborn — sort by damage desc + prefer status if no status on target
  - `NotifySkillUsed(SkillID)`: find skill in SkillSet, if CooldownTurns > 0: `CooldownCounters.Add(SkillID, CooldownTurns)`
  - `SetCurrentPhase(NewPhase)`: `CurrentPhase = FMath::Clamp(NewPhase, 0, EnemySkillMaxPhaseIndex)`
- **MIRROR**: CONTROLLER_PATTERN for null-guards; DATA_ASSET_PATTERN for the cached reference
- **IMPORTS**: `VEnemySkillData.h`, `VEnemySkillSet.h`, `AI/VEnemyCharacter.h`, `Characters/VBaseCharacter.h`, `VGameConstants.h`
- **GOTCHA**: `UObject` subclass that is UPROPERTY-owned by the controller — must be `TObjectPtr<UVEnemyAIDecisionTree>` on the controller to prevent GC. `NewObject<UVEnemyAIDecisionTree>(this)` in OnPossess.
- **GOTCHA**: `WeightedRandom` with empty weight map defaults to `EnemySkillDefaultWeight` (1.0f) per skill — uniform distribution when designer hasn't set weights.
- **VALIDATE**: `SelectSkill` returns non-null for enemies with and without weights set

### Task 8: VArchonSkillComponent.h + VArchonSkillComponent.cpp
- **ACTION**: Create `Valdruun/Source/VGame/AI/VArchonSkillComponent.h` and `.cpp`
- **IMPLEMENT** (header):
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Components/ActorComponent.h"
  #include "VTypes.h"
  #include "VArchonSkillComponent.generated.h"

  class AVBaseCharacter;

  /**
   * UVArchonSkillComponent
   *
   * Attach to AVBossCharacter for any of the 7 Archons.
   * Handles the special ability logic that cannot be expressed as a simple
   * damage multiplier — gravity removal, mirror clones, shadow merge, etc.
   *
   * ArchonIndex (1–7) maps to the 7 Archons in GDD § 15 order:
   *   1 = Valdris (Frozen Null — Ice/Null)
   *   2 = Syreth  (Void Wind — Air/Null)
   *   3 = Thessan (Drowned Mirror — Water/Null)
   *   4 = Kael    (Ash Prophet — Fire/Null)
   *   5 = Morruth (Unmade Foundation — Earth/Null)
   *   6 = Elareth (Hollow Radiance — Light/Null)
   *   7 = Voryn   (Perfect Dark — Shadow/Null)
   *
   * Blueprint implements OnCustomSkillExecuted(SkillID, Targets) to play
   * animations and update the HUD. This component handles only game-state changes.
   */
  UCLASS(ClassGroup = "AI", meta = (BlueprintSpawnableComponent))
  class VGAME_API UVArchonSkillComponent : public UActorComponent
  {
      GENERATED_BODY()
  public:
      UVArchonSkillComponent();

      /** Which Archon owns this component (1–7). Set in Blueprint class defaults. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Archon")
      int32 ArchonIndex = 0;

      /**
       * Execute a named custom skill for this Archon.
       * Routes SkillID to the correct private handler via a switch on ArchonIndex.
       * Fires OnCustomSkillExecuted after the handler completes.
       *
       * @param SkillID   The FName matching VEnemySkillData::SkillID.
       * @param Targets   Party members targeted by this skill.
       */
      UFUNCTION(BlueprintCallable, Category = "Archon")
      void ExecuteCustomSkill(FName SkillID,
                              const TArray<AVBaseCharacter*>& Targets);

      /**
       * Called after ExecuteCustomSkill completes.
       * Blueprint plays the VFX, updates the arena state widget, etc.
       *
       * @param SkillID  The skill just executed.
       * @param Targets  The targets affected.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Archon")
      void OnCustomSkillExecuted(FName SkillID,
                                 const TArray<AVBaseCharacter*>& Targets);

      /**
       * Voryn only: notify the component that a player skill was used in combat.
       * MirrorProtocol copies it into VorynCopiedSkills (up to MirrorProtocolMaxCopiedSkills).
       * No-op if ArchonIndex != 7 or if Phase 1 MirrorProtocol has been broken.
       *
       * @param SkillName  The display name of the skill used.
       */
      UFUNCTION(BlueprintCallable, Category = "Archon")
      void NotifyPlayerSkillUsed(FName SkillName);

      /**
       * Voryn only: returns true if the protagonist's half-race dual passive is active.
       * When true, MirrorProtocol fails (protagonist's mechanical advantage per GDD § 15).
       * Always false for ArchonIndex != 7.
       */
      UFUNCTION(BlueprintPure, Category = "Archon")
      bool IsHalfRaceDualPassiveActive() const;

      /**
       * Syreth only: returns true while RemoveGravity is active (Phase 2).
       * VTurnOrderWidget reads this to show row-positioning suspended UI.
       * Always false for ArchonIndex != 2.
       */
      UFUNCTION(BlueprintPure, Category = "Archon")
      bool IsGravityRemoved() const { return bGravityRemoved; }

      /**
       * Voryn only: returns true while ShadowMerge is active (Phase 3).
       * VEnemyAIController reads this to prevent direct targeting of Voryn.
       * Always false for ArchonIndex != 7.
       */
      UFUNCTION(BlueprintPure, Category = "Archon")
      bool IsShadowMergeActive() const { return bShadowMergeActive; }

      /** Reset all per-battle state. Call at battle start. */
      UFUNCTION(BlueprintCallable, Category = "Archon")
      void ResetForNewBattle();

  private:
      // Per-battle state flags
      bool bGravityRemoved     = false;   // Syreth Phase 2
      bool bShadowMergeActive  = false;   // Voryn Phase 3
      bool bMirrorBroken       = false;   // Voryn: true when protagonist's dual passive broke it
      int32 SyrethAbsorbCharges = 0;      // Syreth Phase 3: absorbed skill count
      TArray<FName> SyrethAbsorbedSkills; // Skill names absorbed for return fire
      TArray<FName> VorynCopiedSkills;    // Voryn: player skills copied by MirrorProtocol
      int32 MorruthOrbCount    = 0;       // Morruth Phase 2: orbiting fragment count

      // Private handlers per Archon — called from ExecuteCustomSkill switch
      void Handle_Valdris(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Syreth (FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Thessan(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Kael   (FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Morruth(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Elareth(FName SkillID, const TArray<AVBaseCharacter*>& Targets);
      void Handle_Voryn  (FName SkillID, const TArray<AVBaseCharacter*>& Targets);
  };
  ```
- **IMPLEMENT** (cpp): `ExecuteCustomSkill` switches on `ArchonIndex` (1–7), calls matching Handler. Each Handler logs at `LogTemp, Log` level for unrecognised SkillIDs. Key logic per handler:
  - `Handle_Valdris`: "NullAbsolute" → fire `OnCustomSkillExecuted` (Blueprint removes player skill); "NullFrost" → apply Frozen status to all Targets
  - `Handle_Syreth`: "RemoveGravity" → `bGravityRemoved = true`; "AbsorbAndReturn" → add skills to SyrethAbsorbedSkills (up to `AbsorbAndReturnMaxCharges`); return fire via `OnCustomSkillExecuted` when full
  - `Handle_Thessan`: "SummonMirrorClones" → `OnCustomSkillExecuted` (Blueprint spawns actors); "MirrorCollapse" → deal pending mirror damage via `OnCustomSkillExecuted`
  - `Handle_Kael`: "NullComplete" → `OnCustomSkillExecuted` with "TrueEndingCheck" hint; logs at HP<1%
  - `Handle_Morruth`: "FragmentationDecay" → `MorruthOrbCount = FMath::Min(MorruthOrbCount + 1, 3)`; "CoreExposure" → `OnCustomSkillExecuted` (Blueprint adds regen shield)
  - `Handle_Elareth`: "VerdanisStolen" → `OnCustomSkillExecuted`; "NullSunArena" → `OnCustomSkillExecuted` with "InvertBuffs" hint (VBuffStackManager pending)
  - `Handle_Voryn`: "MirrorProtocol" check — `IsHalfRaceDualPassiveActive()` → `bMirrorBroken = true`, `OnCustomSkillExecuted("MirrorProtocolFailed")`; otherwise add to VorynCopiedSkills; "ShadowMerge" → `bShadowMergeActive = true`; "ShadowMergeBreak" (called by Blueprint when Light skill hits) → `bShadowMergeActive = false`, `OnCustomSkillExecuted("VorynExposed")`
  - `IsHalfRaceDualPassiveActive`: cast owner to AVBaseCharacter → find UVHalfRaceComponent → return `IsInitialized() && IsSecondaryPassiveActive()`
- **MIRROR**: VNullShieldVisualComponent.h/.cpp for the ActorComponent + BIE pattern
- **IMPORTS**: `Components/ActorComponent.h`, `Characters/VBaseCharacter.h`, `Characters/VHalfRaceComponent.h`, `VGameConstants.h`
- **GOTCHA**: `bMirrorBroken` check in `NotifyPlayerSkillUsed` — if `bMirrorBroken` skip silently. If `VorynCopiedSkills.Num() >= MirrorProtocolMaxCopiedSkills`, stop adding (cap).
- **VALIDATE**: `ExecuteCustomSkill("RemoveGravity", {})` on Syreth sets `bGravityRemoved=true`

### Task 9: VEnemyAIController.h + .cpp updates
- **ACTION**: Extend the existing controller to use the decision tree when a SkillSet is present
- **IMPLEMENT** (header additions):
  ```cpp
  // New includes at top:
  #include "VEnemyAIDecisionTree.h"

  // New UPROPERTY on class:
  /** Decision tree — created in OnPossess if EnemyDataAsset->SkillSet is not null. */
  UPROPERTY()
  TObjectPtr<UVEnemyAIDecisionTree> DecisionTree;

  /** Current AI behavior mode — updated by VBossCharacter on phase transition. */
  UPROPERTY(BlueprintReadOnly, Category = "AI")
  EVAIBehaviorMode CurrentBehaviorMode = EVAIBehaviorMode::Balanced;

  // New public UFUNCTION:
  /**
   * Called at the start of this enemy's turn with the selected named skill.
   * Used when the enemy has a SkillSet assigned in VEnemyData.
   *
   * IMPLEMENT IN BLUEPRINT to:
   *   1. Play the animation for SkillData->SkillType.
   *   2. If SkillData->WindUpTurns > 0: store it and execute on a future turn.
   *   3. Apply damage using VDamageCalculator with SkillData->BaseDamageMultiplier.
   *   4. Apply SkillData->StatusEffect if StatusChance roll succeeds.
   *   5. Call CombatComponent->UsePrimaryAction() and EndTurn().
   *   6. Call GetEnemyAIController()->NotifySkillExecuted(SkillID) after completing.
   */
  UFUNCTION(BlueprintImplementableEvent, Category = "AI")
  void ExecuteAISkill(AVBaseCharacter* Target, UVEnemySkillData* SkillData);

  // New public UFUNCTION:
  /**
   * Notify the decision tree that a skill was executed (starts its cooldown).
   * Blueprint calls this from ExecuteAISkill's completion node.
   */
  UFUNCTION(BlueprintCallable, Category = "AI")
  void NotifySkillExecuted(FName SkillID);

  // New public UFUNCTION:
  /**
   * Update the AI behavior mode for boss phase transitions.
   * Called by VBossCharacter::UpdatePhaseSkills().
   */
  UFUNCTION(BlueprintCallable, Category = "AI")
  void SetBehaviorMode(EVAIBehaviorMode NewMode);
  ```
- **IMPLEMENT** (cpp changes):
  - `OnPossess`: after existing CombatComponent bind, add:
    ```cpp
    // Create decision tree if this enemy has a skill set assigned.
    UVEnemyData* Data = EnemyChar->GetEnemyData();
    if (Data && Data->SkillSet)
    {
        DecisionTree = NewObject<UVEnemyAIDecisionTree>(this);
        DecisionTree->Initialize(Data->SkillSet);
    }
    ```
  - `HandleTurnBegun`: before `SelectTarget`, add cooldown tick: `if (DecisionTree) { DecisionTree->TickCooldowns(); }`
  - After `SelectTarget`, branch on `DecisionTree`:
    ```cpp
    if (DecisionTree)
    {
        // Phase 73 path: use named skill from decision tree
        int32 Phase = 0;
        if (AVBossCharacter* Boss = Cast<AVBossCharacter>(EnemyChar))
        {
            Phase = Boss->GetCurrentPhase();
        }
        UVEnemySkillData* Skill = DecisionTree->SelectSkill(
            EnemyChar, AlivePartyMembers, Phase, CurrentBehaviorMode, CurrentDifficulty);
        if (Skill)
        {
            ExecuteAISkill(Target, Skill);
            return;
        }
    }
    // Phase 12 fallback path: legacy EVAIActionType
    EVAIActionType ChosenAction = SelectAction(EnemyChar, Target, CurrentDifficulty);
    ExecuteAITurn(Target, ChosenAction);
    ```
    Note: `AlivePartyMembers` is built in `SelectTarget` — refactor `SelectTarget` to also return them (or build the list inline before both calls).
  - `NotifySkillExecuted`: `if (DecisionTree) { DecisionTree->NotifySkillUsed(SkillID); }`
  - `SetBehaviorMode`: `CurrentBehaviorMode = NewMode;`
- **MIRROR**: CONTROLLER_PATTERN — always null-guard, never cache difficulty
- **IMPORTS**: `VEnemyAIDecisionTree.h`, `VEnemySkillData.h`, `AI/VBossCharacter.h`
- **GOTCHA**: `AlivePartyMembers` is currently built inside `SelectTarget` as a local variable. To pass it to `DecisionTree->SelectSkill`, refactor so it's built first as a local in `HandleTurnBegun`, then passed to both `SelectTarget` and `SelectSkill`. Alternatively call `SelectTarget` with a by-ref output param — simplest: build the party list in HandleTurnBegun.
- **GOTCHA**: Include guard for `VBossCharacter.h` in the .cpp — it creates an include cycle risk if VBossCharacter includes VEnemyAIController. Check: VBossCharacter.h includes VEnemyCharacter.h, not the controller. Safe to include VBossCharacter.h in the .cpp.
- **VALIDATE**: Enemy with SkillSet calls `ExecuteAISkill`; enemy without SkillSet still calls `ExecuteAITurn`

### Task 10: VBossCharacter.h + .cpp updates
- **ACTION**: Add `PhaseSkillData` field and `UpdatePhaseSkills()` to the existing AVBossCharacter
- **IMPLEMENT** (header additions):
  ```cpp
  // New UPROPERTY field (after existing PhaseTransitions area):
  /**
   * Phase-specific skill definitions for this boss.
   * Array index matches PhaseIndex (Phase 1 = index 0, Phase 2 = index 1, etc.).
   * Leave empty for non-skill-set bosses that use the legacy EVAIActionType path.
   * Assign DA_BossPhaseData_<BossID>_<PhaseIndex> in Blueprint class defaults.
   *
   * Phase 73 addition.
   */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Skills")
  TArray<TObjectPtr<UVBossSkillPhaseData>> PhaseSkillData;

  // New private function declaration:
  /**
   * Update the AI controller's available skill pool when a phase transition fires.
   * Reads PhaseSkillData[TransitionIndex] and passes it to the controller.
   * No-op if PhaseSkillData is empty or TransitionIndex is out of range.
   *
   * Called from ExecutePhaseTransition() between the shield reset and the
   * OnPhaseTransition BIE broadcast.
   *
   * @param TransitionIndex  Index into PhaseSkillData (matches phase transition index).
   */
  void UpdatePhaseSkills(int32 TransitionIndex);
  ```
- **IMPLEMENT** (cpp):
  - `ExecutePhaseTransition`: after shield reset (step 2), before BIE (step 4), add:
    ```cpp
    // Step 2.5: update skill set on AI controller for new phase
    UpdatePhaseSkills(TransitionIndex);
    ```
  - `UpdatePhaseSkills`:
    ```cpp
    void AVBossCharacter::UpdatePhaseSkills(int32 TransitionIndex)
    {
        // Bounds check on PhaseSkillData
        if (!PhaseSkillData.IsValidIndex(TransitionIndex)) { return; }
        UVBossSkillPhaseData* PhaseData = PhaseSkillData[TransitionIndex].Get();
        if (!PhaseData) { return; }

        // Notify AI controller of the new phase index and behavior mode
        AVEnemyAIController* AIC = Cast<AVEnemyAIController>(GetController());
        if (!AIC) { return; }

        AIC->SetBehaviorMode(PhaseData->AIBehaviorShift);
        if (AIC->DecisionTree)
        {
            AIC->DecisionTree->SetCurrentPhase(CurrentPhaseIndex);
        }

        // Execute the optional phase-transition skill if configured
        if (PhaseData->PhaseTransitionSkill)
        {
            AIC->ExecuteAISkill(nullptr, PhaseData->PhaseTransitionSkill);
        }
    }
    ```
- **MIRROR**: PHASE_TRANSITION_PATTERN — follow the exact step order in ExecutePhaseTransition
- **IMPORTS**: `AI/VEnemyAIController.h` (in .cpp only), `AI/VBossSkillPhaseData.h`
- **GOTCHA**: `AIC->DecisionTree` is `TObjectPtr<UVEnemyAIDecisionTree>` with `UPROPERTY()` — it's accessible directly since both classes are in the AI module. Include `VEnemyAIController.h` in VBossCharacter.cpp (not the .h — avoid a header cycle).
- **GOTCHA**: `PhaseTransitionSkill` with `nullptr` as Target — `ExecuteAISkill` in Blueprint handles null target for self-targeting or arena-effect skills.
- **VALIDATE**: `GetCurrentPhase()` increments correctly, `UpdatePhaseSkills` called on the correct transition index

---

## Testing Strategy

### Unit Tests
N/A — this project validates via UE5 Editor compile + Blueprint hookup.

### Edge Cases Checklist
- [ ] Enemy with null SkillSet falls back to `ExecuteAITurn` (EVAIActionType path)
- [ ] Enemy with SkillSet but all skills on cooldown returns BasicAttack
- [ ] Enemy with SkillSet but BasicAttack is null — log Error, return nullptr (controller's fallback)
- [ ] Boss phase transition fires `UpdatePhaseSkills` with correct index (0 for first transition)
- [ ] WovenPath difficulty skips aggressive status application in decision tree
- [ ] Voryn `IsHalfRaceDualPassiveActive()` — protagonist without HalfRaceComponent returns false
- [ ] `PhaseSkillData` empty on a boss — `UpdatePhaseSkills` is a no-op, no crash

---

## Validation Commands

### Static Analysis
```bash
# UE5 project — validation is editor compile via Unreal Build Tool
# Standalone clang false positives expected (CoreMinimal.h not in PATH) — ignore them
```
EXPECT: No real compile errors (cascade errors from CoreMinimal.h are false positives)

### Manual Validation
- [ ] VEnemySkillData.h: DataAsset subclass — opens in UE5 editor with all fields visible
- [ ] VEnemySkillSet.h: assigns to VEnemyData->SkillSet field in editor Details panel
- [ ] VEnemyAIController: enemy without SkillSet still uses `ExecuteAITurn` (backward compat)
- [ ] VEnemyAIController: enemy with SkillSet calls `ExecuteAISkill(Target, SkillData)`
- [ ] VBossCharacter: phase transition calls `SetBehaviorMode` on AI controller
- [ ] VArchonSkillComponent: `ExecuteCustomSkill("RemoveGravity", [])` on Syreth sets `bGravityRemoved`
- [ ] `DecisionTree->SelectSkill`: with Desperate mode, returns highest-damage skill from pool

---

## Acceptance Criteria
- [ ] All 10 tasks completed
- [ ] New enums in VTypes.h: EVEnemySkillType (13), EVEnemyTargetType (9), EVAIBehaviorMode (6)
- [ ] New constants in VGameConstants.h: 13 named constants, no magic numbers in Phase 73 files
- [ ] VEnemySkillData.h: 18 UPROPERTY fields, pure data asset, no logic
- [ ] VEnemySkillSet.h: Skills array + BasicAttack + PreferredSkillWeights + PhaseSkillOverrides
- [ ] VBossSkillPhaseData.h: per-phase skill definition with AIBehaviorShift
- [ ] VEnemyData.h: `TObjectPtr<UVEnemySkillSet> SkillSet` field added
- [ ] VEnemyAIDecisionTree: SelectSkill returns non-null, TickCooldowns decrements correctly
- [ ] VArchonSkillComponent: all 7 Archon handlers implemented (state changes + BIE), no crashes
- [ ] VEnemyAIController: dual-path (SkillSet → ExecuteAISkill; no SkillSet → ExecuteAITurn)
- [ ] VBossCharacter: UpdatePhaseSkills called from ExecutePhaseTransition, passes behavior mode
- [ ] Zero Blueprint breakage — enemies without SkillSet work identically to before

## Completion Checklist
- [ ] Every function has a doc comment explaining what it does and why
- [ ] No magic numbers — all numeric literals are named constants from VGameConstants.h
- [ ] All UPROPERTY fields have correct Category strings matching their section
- [ ] TObjectPtr used for all UObject member references
- [ ] Null guards on every subsystem/component lookup
- [ ] UE_LOG at Warning level for configuration errors; Log level for normal state changes
- [ ] VEnemyAIDecisionTree::SelectSkill never returns null (always falls back to BasicAttack)
- [ ] VArchonSkillComponent resets per-battle state in ResetForNewBattle()

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VBossCharacter.h ↔ VEnemyAIController.h circular include | Medium | Compile error | Include VEnemyAIController.h only in VBossCharacter.cpp, not .h. Use forward declaration in .h. |
| Decision tree created before EnemyDataAsset is set | Low | Null crash | Guard: `if (Data && Data->SkillSet)` in OnPossess before NewObject |
| AlivePartyMembers refactor breaks SelectTarget signature | Medium | Regression in existing enemies | Build party list inline in HandleTurnBegun before both calls; don't change SelectTarget signature |
| VBuffStackManager.InvertAllBuffs (Elareth Phase 3) not yet available | High | Incomplete behaviour | Handle in OnCustomSkillExecuted BIE — Blueprint shows a placeholder; InvertAllBuffs ships with VBuffStackManager phase |

## Notes
- PRD says `Source/Valdruun/AI/` — the correct UBT path is `Valdruun/Source/VGame/AI/`. This is a known PRD naming artifact (old module name). All files go in `VGame/AI/`.
- 14 standard enemy skill sets + 7 Archon sets: names defined in this plan, asset values filled in UE5 editor by Brenden. C++ defines structure only.
- `EVActionIntentType` already exists in VTypes.h from Phase 33 — do NOT redefine it.
- Archon Kael Phase 3 (`NullComplete` at HP<1%): `KaelFinalPhaseHPThreshold = 0.01f`. The combat log line "Please." at 40% HP is a Blueprint-only text event triggered by a phase data `PhaseTransitionAnnouncement` field — no C++ needed.
- Archon Elareth Phase 3 (`InvertAllBuffs`): `VBuffStackManager` doesn't exist yet. `Handle_Elareth` fires `OnCustomSkillExecuted("InvertBuffs")` — Blueprint shows a UI placeholder. Wired fully when VBuffStackManager ships.
- `VArchonSkillComponent::IsHalfRaceDualPassiveActive()` — Voryn's mechanical advantage: if the protagonist has both primary and secondary half-race passives active, `MirrorProtocol` fails. This is the protagonist's unique mechanical identity per GDD § 15.
```
