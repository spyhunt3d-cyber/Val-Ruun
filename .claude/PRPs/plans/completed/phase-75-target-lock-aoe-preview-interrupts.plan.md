# Plan: Phase 75 — Target Lock, AOE Preview & Interrupts

## Summary

Three interlocking combat systems: (1) **VTargetLockSystem** tracks which enemy the player has focused in battle, cycling via input and auto-advancing on death; (2) **AoE Preview** extends the existing FVSkillPreviewData/VInCombatSkillMenuWidget pipeline to list all affected targets and estimated per-target damage when an AoE skill is hovered; (3) **VTurnInterruptSystem** wraps VCombatComponent to provide Delay/Advance/InsertNow turn-order manipulation, surfaced as BlueprintCallable methods for skills and chain reactions.

## User Story
As a player, I want to lock onto a specific enemy, preview which enemies an AoE skill will hit with estimated damage, and have skills that shift turn order actually work as described.

## Problem → Solution
Currently there is no canonical "target lock" — each system tracks targets independently. AoE skills show a generic "All Enemies" in the preview but no per-enemy breakdown. The GDD's delay/advance/interrupt mechanics have no C++ support. → Dedicated VTargetLockSystem UObject, extended FVSkillPreviewData, new VCombatComponent turn-manipulation methods wrapped by VTurnInterruptSystem.

## Metadata
- **Complexity**: Medium-Large
- **Source PRD**: N/A
- **PRD Phase**: Phase 75 of README.md
- **Estimated Files**: 12

---

## UX Design

### Before
- Player skill menu shows "Target: All Enemies" for AoE skills — no indication of which specific enemies are hit or how much damage each receives
- No visual targeting reticle — selected target is implied, not confirmed
- No C++ support for delay/advance/interrupt turn effects

### After
- AoE hover shows per-enemy estimated damage rows in the preview panel; VAOEPreviewWidget highlights affected portraits in the turn queue
- Targeting reticle (driven by VTargetLockSystem) is visible on the locked enemy, cycling with L/R input
- Delay/Advance/InsertNow skills manipulate the live turn queue; DrawTurnQueue() redraws to show the new order

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Skill preview — AoE skill | "Target: All Enemies", one damage range | Per-target rows with element/damage | Existing FVSkillPreviewData extended |
| Turn queue display | Static after battle start | Live reorders on interrupt | OnTurnQueueChanged fires to VHUD |
| Enemy targeting | Implicit / BP-only | VTargetLockSystem cycles, broadcasts | VInCombatSkillMenuWidget::SetCurrentTarget receives |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Combat/VCombatComponent.h` | 1-428 | TurnQueue layout, existing BlueprintCallable methods, delegate pattern to follow |
| P0 | `UI/VInCombatSkillMenuWidget.h` | 1-495 | FVSkillPreviewData struct to extend, FillDamagePreview pattern |
| P1 | `VTypes.h` | 1086-1097 | EVTargetScope — all 8 values, already exists |
| P1 | `Combat/VEscapeSystem.h` | all | UObject-per-battle-manager pattern |
| P1 | `UI/VBanterWidget.h` | all | Abstract UUserWidget + BIE pattern |
| P2 | `AI/VEnemyAIDecisionTree.h` | all | UObject construction pattern (NewObject<>(this) in OnPossess) |
| P2 | `Combat/VDamageCalculator.h` | 1-230 | FVDamageParams / FVDamageResult for AoE estimate |
| P2 | `VGameConstants.h` | 1-50 | Namespace, constexpr pattern |

## External Documentation
None needed — all patterns use established internal conventions.

---

## Patterns to Mirror

### UOBJECT_BATTLE_OWNED
```cpp
// SOURCE: Combat/VEscapeSystem.h
UCLASS()
class VGAME_API UVEscapeSystem : public UObject
{
    GENERATED_BODY()
public:
    void InitializeCombatants(...);
    // Battle manager calls NewObject<UVEscapeSystem>(this) in its BeginPlay
};
```

### TURNQUEUE_MANIPULATION
```cpp
// SOURCE: Combat/VCombatComponent.h:258-264
// RemoveFromTurnQueue() is the existing pattern:
UFUNCTION(BlueprintCallable, Category = "Combat")
void RemoveFromTurnQueue();
// New methods follow identical BlueprintCallable + Category = "Combat" convention
```

### DELEGATE_MULTICAST_NOPARAMS
```cpp
// SOURCE: Combat/VCombatComponent.h:19-22
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTurnEnded, AVBaseCharacter*, Character);
// Pattern: declare at file scope before the class, assign as BlueprintAssignable UPROPERTY
```

### SKILL_PREVIEW_DATA_STRUCT
```cpp
// SOURCE: UI/VInCombatSkillMenuWidget.h:34-206
// All preview data fields are UPROPERTY(BlueprintReadOnly) inside FVSkillPreviewData
// New fields appended at the END of the struct, inside a clearly-labelled comment block
```

### ABSTRACT_USERWIDGET
```cpp
// SOURCE: UI/VBanterWidget.h:37
UCLASS(Abstract)
class VGAME_API UVBanterWidget : public UUserWidget { ... };
// Uses BlueprintImplementableEvent for all visual callbacks
// NativeTick guard: if (!bCondition) return; at top
```

### FILL_DAMAGE_PREVIEW
```cpp
// SOURCE: UI/VInCombatSkillMenuWidget.cpp (FillDamagePreview)
// Uses CachedActiveCharacter and CachedEnemies + VDamageCalculator for estimates
// Pattern: build one result per target, store in AoETargets array when bIsAoESkill
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VTypes.h` | UPDATE | Add EVInterruptType enum (3 values) after Phase 74 EVBanterTrigger block |
| `VGameConstants.h` | UPDATE | Add Phase 75 constants block |
| `Combat/VCombatComponent.h` | UPDATE | Add FOnTurnQueueChanged delegate + 3 new BlueprintCallable methods |
| `Combat/VCombatComponent.cpp` | UPDATE | Implement ShiftTurnQueueEntry, InsertTurnAfterCurrent, bind delegate |
| `Combat/VTargetLockSystem.h` | CREATE | UObject per-battle-manager target focus tracking |
| `Combat/VTargetLockSystem.cpp` | CREATE | ~120 lines |
| `Combat/VTurnInterruptSystem.h` | CREATE | UObject per-battle-manager interrupt logic + preview text |
| `Combat/VTurnInterruptSystem.cpp` | CREATE | ~150 lines |
| `UI/VInCombatSkillMenuWidget.h` | UPDATE | Add FVAOETargetPreview USTRUCT + 3 new fields to FVSkillPreviewData |
| `UI/VInCombatSkillMenuWidget.cpp` | UPDATE | Extend FillDamagePreview() to populate AoETargets when bIsAoESkill |
| `UI/VAOEPreviewWidget.h` | CREATE | Abstract UUserWidget for turn-queue AoE highlight overlay |
| `UI/VAOEPreviewWidget.cpp` | CREATE | ~80 lines |

## NOT Building
- Per-enemy floating damage numbers (that's combat resolution, not preview)
- Actual skill execution for interrupt-type skills (Blueprint battle manager handles execution)
- Drag-and-drop turn reordering UI
- Target lock on party members (enemies only in Phase 75)
- Chain reaction → interrupt wiring (Phase 75 provides the primitives; chain reaction trigger is Phase 82+)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — EVInterruptType
- **ACTION**: Open VTypes.h, append after the Phase 74 EVBanterTrigger block
- **IMPLEMENT**:
```cpp
// =============================================================================
// COMBAT — Interrupt System (Phase 75 — Target Lock, AOE Preview & Interrupts)
// =============================================================================

/**
 * EVInterruptType
 *
 * The kind of turn-order modification a skill can apply.
 * VTurnInterruptSystem::ApplyInterrupt() routes by this value.
 * GDD: § 3.1 — "Turn order can be modified by skills (delay, advance, interrupt)"
 */
UENUM(BlueprintType)
enum class EVInterruptType : uint8
{
    None        UMETA(DisplayName = "None"),
    Delay       UMETA(DisplayName = "Delay"),      // Push target's next turn back N positions
    Advance     UMETA(DisplayName = "Advance"),    // Pull target's next turn forward N positions
    InsertNow   UMETA(DisplayName = "Insert Now")  // Force target to act next (after current turn)
};
```
- **MIRROR**: Phase 74 EVBanterTrigger block style — header comment + UENUM(BlueprintType)
- **GOTCHA**: Add after the Phase 74 block, not in the middle of existing enums
- **VALIDATE**: File compiles; grep confirms EVInterruptType appears once

### Task 2: VGameConstants.h — Phase 75 constants
- **ACTION**: Append Phase 75 block before the closing `}` of the ValdruunConstants namespace
- **IMPLEMENT**:
```cpp
    // =========================================================
    // COMBAT — Target Lock & AOE Preview (Phase 75)
    // =========================================================

    /** Maximum positions a Delay interrupt can push a turn back */
    constexpr int32 TurnDelayMaxPositions = 3;

    /** Maximum positions an Advance interrupt can pull a turn forward */
    constexpr int32 TurnAdvanceMaxPositions = 3;

    /**
     * Z-order for the AoE target highlight overlay widget.
     * Above banter (38), below subtitles (95).
     */
    constexpr int32 AOEPreviewWidgetZOrder = 40;

    /**
     * Z-order for the target-lock reticle overlay widget.
     * Sits just above the AoE preview so the reticle is always visible.
     */
    constexpr int32 TargetLockReticleZOrder = 42;

    /**
     * Opacity of enemy portrait highlight in VAOEPreviewWidget.
     * Blueprint reads this when setting the tint on affected turn-queue portraits.
     */
    constexpr float AOEPreviewHighlightOpacity = 0.75f;
```
- **MIRROR**: Phase 74 constants block style
- **VALIDATE**: Namespace compiles; 5 constants present

### Task 3: VCombatComponent.h — Add delegate + 3 new public methods
- **ACTION**: Read VCombatComponent.h carefully. Add `FOnTurnQueueChanged` delegate at file scope (after existing delegates, line ~23). Add 3 new BlueprintCallable methods in the TURN FLOW section (after RemoveFromTurnQueue at line ~264).
- **IMPLEMENT** (delegate, at file scope):
```cpp
/**
 * Fires after any in-battle reordering of the TurnQueue
 * (delay, advance, insert). VHUD binds this to re-draw the turn order display.
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTurnQueueChanged);
```
- **IMPLEMENT** (public BlueprintAssignable UPROPERTY, in the delegates section ~line 93):
```cpp
    /**
     * Fires whenever the TurnQueue order is modified mid-battle
     * (Delay, Advance, or InsertNow interrupt). VHUD rebinds
     * DrawTurnQueue() here so the new order is displayed immediately.
     *
     * Phase 75 — Target Lock, AOE Preview & Interrupts.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FOnTurnQueueChanged OnTurnQueueChanged;
```
- **IMPLEMENT** (3 new BlueprintCallable methods after RemoveFromTurnQueue):
```cpp
    /**
     * Shift a character's position in the TurnQueue by Delta positions.
     * Positive Delta = delay (later turn). Negative Delta = advance (earlier turn).
     *
     * Rules:
     *   - Character must be in TurnQueue (logs warning if not found).
     *   - Cannot shift before CurrentTurnIndex + 1 (can't swap before current actor).
     *   - Clamped to [CurrentTurnIndex + 1, TurnQueue.Num() - 1] after shift.
     *   - Broadcasts OnTurnQueueChanged on success.
     *
     * Blueprint battle manager calls this after VTurnInterruptSystem validates the move.
     *
     * @param TargetCharacter  The combatant to move.
     * @param Delta            Positions to shift (+delay, -advance).
     * Phase 75 — Interrupts.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ShiftTurnQueueEntry(AVBaseCharacter* TargetCharacter, int32 Delta);

    /**
     * Move a character to act immediately after the current combatant.
     * Inserts at TurnQueue[CurrentTurnIndex + 1], shifting all others down.
     *
     * If the character is already at CurrentTurnIndex + 1, this is a no-op.
     * Broadcasts OnTurnQueueChanged on success.
     *
     * Used by InsertNow interrupt skills and chain-reaction interrupts.
     *
     * @param TargetCharacter  The combatant to insert next in queue.
     * Phase 75 — Interrupts.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void InsertTurnAfterCurrent(AVBaseCharacter* TargetCharacter);

    /**
     * Returns the current TurnQueue as a read-only array for display purposes.
     * VHUD and VAOEPreviewWidget read this after OnTurnQueueChanged fires.
     * Phase 75 — Target Lock, AOE Preview & Interrupts.
     */
    UFUNCTION(BlueprintPure, Category = "Combat")
    TArray<AVBaseCharacter*> GetTurnQueueSnapshot() const;
```
- **MIRROR**: RemoveFromTurnQueue pattern (lines 258-264)
- **GOTCHA**: The TurnQueue is `TArray<TWeakObjectPtr<AVBaseCharacter>>`. ShiftTurnQueueEntry must do a linear scan with `.Get()` comparison — not index-based lookup. GetTurnQueueSnapshot() converts TWeakObjectPtr to raw pointers (check validity, skip null).
- **VALIDATE**: Header compiles; grep shows 3 new UFUNCTIONs + FOnTurnQueueChanged

### Task 4: VCombatComponent.cpp — Implement new methods
- **ACTION**: Add the 3 new method implementations at the bottom of VCombatComponent.cpp, in a clearly-labelled Phase 75 section.
- **IMPLEMENT**:
```cpp
// ── Phase 75 — Turn Queue Manipulation ────────────────────────────────────────

void UVCombatComponent::ShiftTurnQueueEntry(AVBaseCharacter* TargetCharacter, int32 Delta)
{
    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("ShiftTurnQueueEntry: null TargetCharacter"));
        return;
    }

    // Find the character's current position in the queue.
    int32 CurrentPos = INDEX_NONE;
    for (int32 i = 0; i < TurnQueue.Num(); ++i)
    {
        if (TurnQueue[i].Get() == TargetCharacter)
        {
            CurrentPos = i;
            break;
        }
    }

    if (CurrentPos == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("ShiftTurnQueueEntry: %s not found in TurnQueue"),
               *TargetCharacter->GetName());
        return;
    }

    // Can't shift before CurrentTurnIndex + 1 (can't act before or during current turn).
    const int32 EarliestAllowed = CurrentTurnIndex + 1;
    const int32 LatestAllowed   = TurnQueue.Num() - 1;
    const int32 NewPos          = FMath::Clamp(CurrentPos + Delta, EarliestAllowed, LatestAllowed);

    if (NewPos == CurrentPos)
    {
        return; // Already at target position — no-op.
    }

    // Perform the move: remove and re-insert at the target slot.
    TWeakObjectPtr<AVBaseCharacter> Entry = TurnQueue[CurrentPos];
    TurnQueue.RemoveAt(CurrentPos);
    TurnQueue.Insert(Entry, FMath::Min(NewPos, TurnQueue.Num()));

    OnTurnQueueChanged.Broadcast();
}

void UVCombatComponent::InsertTurnAfterCurrent(AVBaseCharacter* TargetCharacter)
{
    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("InsertTurnAfterCurrent: null TargetCharacter"));
        return;
    }

    // Find current position.
    int32 CurrentPos = INDEX_NONE;
    for (int32 i = 0; i < TurnQueue.Num(); ++i)
    {
        if (TurnQueue[i].Get() == TargetCharacter)
        {
            CurrentPos = i;
            break;
        }
    }

    if (CurrentPos == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("InsertTurnAfterCurrent: %s not found in TurnQueue"),
               *TargetCharacter->GetName());
        return;
    }

    const int32 TargetPos = CurrentTurnIndex + 1;
    if (CurrentPos == TargetPos)
    {
        return; // Already next in queue.
    }

    TWeakObjectPtr<AVBaseCharacter> Entry = TurnQueue[CurrentPos];
    TurnQueue.RemoveAt(CurrentPos);
    // After RemoveAt, if TargetPos was after CurrentPos it needs to be decremented.
    const int32 AdjustedTarget = (TargetPos > CurrentPos) ? TargetPos - 1 : TargetPos;
    TurnQueue.Insert(Entry, FMath::Min(AdjustedTarget, TurnQueue.Num()));

    OnTurnQueueChanged.Broadcast();
}

TArray<AVBaseCharacter*> UVCombatComponent::GetTurnQueueSnapshot() const
{
    TArray<AVBaseCharacter*> Snapshot;
    Snapshot.Reserve(TurnQueue.Num());

    for (const TWeakObjectPtr<AVBaseCharacter>& Entry : TurnQueue)
    {
        if (AVBaseCharacter* Char = Entry.Get())
        {
            Snapshot.Add(Char);
        }
    }

    return Snapshot;
}
```
- **MIRROR**: RemoveFromTurnQueue implementation style (linear scan, UE_LOG warning, TWeakObjectPtr::Get())
- **GOTCHA**: After `RemoveAt(CurrentPos)`, indices above CurrentPos shift down by 1. `InsertTurnAfterCurrent` must adjust `TargetPos` when `TargetPos > CurrentPos`. The `AdjustedTarget` line handles this.
- **VALIDATE**: No compile errors; TurnQueue remains valid after each operation

### Task 5: VTargetLockSystem.h — Create header
- **ACTION**: Create `Valdruun/Source/VGame/Combat/VTargetLockSystem.h`
- **IMPLEMENT**:
```cpp
// VTargetLockSystem.h
// Per-battle target focus tracker.
// One instance owned by the battle manager Blueprint.
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTargetLockSystem.generated.h"

class AVBaseCharacter;

/**
 * Broadcast when the focused target changes.
 * VHUD binds this to redraw the targeting reticle.
 * VInCombatSkillMenuWidget binds this to call SetCurrentTarget().
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTargetLockChanged,
    AVBaseCharacter*, OldTarget,
    AVBaseCharacter*, NewTarget);

/**
 * UVTargetLockSystem
 *
 * Tracks which enemy the player currently has focused in battle.
 * The battle manager creates one instance at combat start, initialises it with
 * all living enemies, and calls Shutdown() at combat end.
 *
 * This system owns target cycling (L/R input → CycleTargetForward/Back) and
 * auto-advances the lock when the current target dies.
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS()
class VGAME_API UVTargetLockSystem : public UObject
{
    GENERATED_BODY()

public:

    // ── Setup ─────────────────────────────────────────────────────────────────

    /**
     * Register all enemies at battle start. Automatically locks the first enemy.
     * Call before any other method.
     *
     * @param Enemies  All living enemy characters in this encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void InitializeTargets(const TArray<AVBaseCharacter*>& Enemies);

    /**
     * Clear all state. Call when combat ends (victory, defeat, escape).
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void Shutdown();

    // ── Target control ────────────────────────────────────────────────────────

    /**
     * Lock onto a specific enemy directly.
     * Silent no-op if TargetCharacter is not in the living enemies list.
     *
     * @param TargetCharacter  Enemy to focus.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void SetLockedTarget(AVBaseCharacter* TargetCharacter);

    /**
     * Cycle the lock to the next living enemy (wraps around).
     * Bound to L/R or L1/R1 in the battle manager input binding.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void CycleTargetForward();

    /** Cycle the lock to the previous living enemy (wraps around). */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void CycleTargetBack();

    /**
     * Notify the system that an enemy has died.
     * If it was the locked target, the lock advances to the next living enemy.
     * If no living enemies remain, the lock clears to null.
     *
     * @param DeadCharacter  The enemy that just died.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void NotifyEnemyDied(AVBaseCharacter* DeadCharacter);

    // ── Queries ───────────────────────────────────────────────────────────────

    /** Returns the currently locked target, or null if none. */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    AVBaseCharacter* GetLockedTarget() const { return LockedTarget.Get(); }

    /** Returns true while a target is locked. */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    bool HasLockedTarget() const { return LockedTarget.IsValid(); }

    /**
     * Returns a [0, N-1] index into the living enemy list for the current locked target.
     * Used by VHUD to know which portrait in the turn queue to draw the reticle on.
     * Returns -1 if no target is locked.
     */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    int32 GetLockedTargetIndex() const;

    // ── Delegate ─────────────────────────────────────────────────────────────

    /** Fires whenever the locked target changes. */
    UPROPERTY(BlueprintAssignable, Category = "Target Lock")
    FOnTargetLockChanged OnTargetLockChanged;

private:

    /** All living enemies for this encounter. */
    TArray<TWeakObjectPtr<AVBaseCharacter>> LivingEnemies;

    /** The currently focused enemy. */
    TWeakObjectPtr<AVBaseCharacter> LockedTarget;

    /** Index into LivingEnemies for the current lock. Used by cycle methods. */
    int32 CurrentEnemyIndex = 0;

    /**
     * Internal method that sets LockedTarget and broadcasts OnTargetLockChanged.
     * Always goes through this rather than writing LockedTarget directly.
     */
    void ApplyLock(AVBaseCharacter* NewTarget, AVBaseCharacter* OldTarget);
};
```
- **MIRROR**: UVEscapeSystem header pattern (UObject, not UGameInstanceSubsystem; InitializeCombatants + Shutdown lifecycle)
- **GOTCHA**: Use `TWeakObjectPtr<AVBaseCharacter>` for all stored character refs — GC safety
- **VALIDATE**: Header compiles; grep confirms no duplicate declarations

### Task 6: VTargetLockSystem.cpp — Implement
- **ACTION**: Create `Valdruun/Source/VGame/Combat/VTargetLockSystem.cpp`
- **IMPLEMENT** (~120 lines):
```cpp
// VTargetLockSystem.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "Combat/VTargetLockSystem.h"
#include "Characters/VBaseCharacter.h"

// ── Setup ─────────────────────────────────────────────────────────────────────

void UVTargetLockSystem::InitializeTargets(const TArray<AVBaseCharacter*>& Enemies)
{
    LivingEnemies.Reset();
    for (AVBaseCharacter* Enemy : Enemies)
    {
        if (Enemy)
        {
            LivingEnemies.Add(Enemy);
        }
    }

    if (LivingEnemies.Num() > 0)
    {
        CurrentEnemyIndex = 0;
        // Lock onto the first enemy immediately. OldTarget = null (no previous lock).
        ApplyLock(LivingEnemies[0].Get(), nullptr);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VTargetLockSystem::InitializeTargets called with empty enemy list."));
    }
}

void UVTargetLockSystem::Shutdown()
{
    LivingEnemies.Reset();
    LockedTarget.Reset();
    CurrentEnemyIndex = 0;
}

// ── Target control ────────────────────────────────────────────────────────────

void UVTargetLockSystem::SetLockedTarget(AVBaseCharacter* TargetCharacter)
{
    for (int32 i = 0; i < LivingEnemies.Num(); ++i)
    {
        if (LivingEnemies[i].Get() == TargetCharacter)
        {
            AVBaseCharacter* OldTarget = LockedTarget.Get();
            CurrentEnemyIndex = i;
            ApplyLock(TargetCharacter, OldTarget);
            return;
        }
    }

    UE_LOG(LogTemp, Warning, TEXT("VTargetLockSystem::SetLockedTarget: %s not in living enemy list."),
           TargetCharacter ? *TargetCharacter->GetName() : TEXT("null"));
}

void UVTargetLockSystem::CycleTargetForward()
{
    if (LivingEnemies.Num() == 0)
    {
        return;
    }

    AVBaseCharacter* OldTarget = LockedTarget.Get();
    CurrentEnemyIndex = (CurrentEnemyIndex + 1) % LivingEnemies.Num();
    ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
}

void UVTargetLockSystem::CycleTargetBack()
{
    if (LivingEnemies.Num() == 0)
    {
        return;
    }

    AVBaseCharacter* OldTarget = LockedTarget.Get();
    CurrentEnemyIndex = (CurrentEnemyIndex - 1 + LivingEnemies.Num()) % LivingEnemies.Num();
    ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
}

void UVTargetLockSystem::NotifyEnemyDied(AVBaseCharacter* DeadCharacter)
{
    // Remove the dead enemy from the living list.
    for (int32 i = LivingEnemies.Num() - 1; i >= 0; --i)
    {
        if (LivingEnemies[i].Get() == DeadCharacter)
        {
            LivingEnemies.RemoveAt(i);

            // If this was the current index, keep index in bounds.
            if (CurrentEnemyIndex >= LivingEnemies.Num())
            {
                CurrentEnemyIndex = FMath::Max(0, LivingEnemies.Num() - 1);
            }
            break;
        }
    }

    // If the dead character was the locked target, advance to the next living enemy.
    if (LockedTarget.Get() == DeadCharacter)
    {
        AVBaseCharacter* OldTarget = DeadCharacter;
        if (LivingEnemies.Num() > 0)
        {
            ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
        }
        else
        {
            // No living enemies remain — clear the lock.
            LockedTarget.Reset();
            OnTargetLockChanged.Broadcast(OldTarget, nullptr);
        }
    }
}

// ── Queries ───────────────────────────────────────────────────────────────────

int32 UVTargetLockSystem::GetLockedTargetIndex() const
{
    for (int32 i = 0; i < LivingEnemies.Num(); ++i)
    {
        if (LivingEnemies[i].Get() == LockedTarget.Get())
        {
            return i;
        }
    }
    return -1;
}

// ── Internal ──────────────────────────────────────────────────────────────────

void UVTargetLockSystem::ApplyLock(AVBaseCharacter* NewTarget, AVBaseCharacter* OldTarget)
{
    LockedTarget = NewTarget;
    OnTargetLockChanged.Broadcast(OldTarget, NewTarget);
}
```
- **GOTCHA**: `CycleTargetBack` uses `(index - 1 + Count) % Count` to avoid negative modulo which is implementation-defined in C++
- **VALIDATE**: All methods compile; no raw pointer stored without TWeakObjectPtr wrapper

### Task 7: VTurnInterruptSystem.h — Create header
- **ACTION**: Create `Valdruun/Source/VGame/Combat/VTurnInterruptSystem.h`
- **IMPLEMENT**:
```cpp
// VTurnInterruptSystem.h
// Wraps VCombatComponent's turn-queue manipulation with validation and preview text.
// One instance owned by the battle manager Blueprint.
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"  // EVInterruptType
#include "VTurnInterruptSystem.generated.h"

class AVBaseCharacter;
class UVCombatComponent;

/**
 * UVTurnInterruptSystem
 *
 * High-level interrupt API used by skill effects and chain-reaction triggers.
 * Routes Delay/Advance/InsertNow actions through VCombatComponent's queue
 * manipulation methods, adding validation (clamps to constants, checks
 * character is alive) and providing localized preview text for the skill
 * menu pre-confirm panel.
 *
 * Battle manager creates one instance with NewObject<>(this) and calls
 * Initialize(). Skills and chain-reaction handlers call ApplyInterrupt().
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS()
class VGAME_API UVTurnInterruptSystem : public UObject
{
    GENERATED_BODY()

public:

    // ── Setup ─────────────────────────────────────────────────────────────────

    /**
     * Cache the canonical combat component (the one whose TurnQueue is authoritative
     * for this encounter). This is typically the protagonist's VCombatComponent
     * since the battle manager holds a reference to it.
     *
     * Must be called before ApplyInterrupt().
     *
     * @param CanonicalComponent  The VCombatComponent whose TurnQueue is shared.
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void Initialize(UVCombatComponent* CanonicalComponent);

    /**
     * Release the cached component reference. Call when combat ends.
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void Shutdown();

    // ── Interrupt application ─────────────────────────────────────────────────

    /**
     * Apply a turn-order interrupt to TargetCharacter.
     * Routes to the correct VCombatComponent method based on InterruptType.
     *
     * Delay:      ShiftTurnQueueEntry(Target, +Positions), clamped to TurnDelayMaxPositions (3).
     * Advance:    ShiftTurnQueueEntry(Target, -Positions), clamped to TurnAdvanceMaxPositions (3).
     * InsertNow:  InsertTurnAfterCurrent(Target). Positions param ignored.
     *
     * All types: no-op with Warning if TargetCharacter is null or dead.
     *
     * @param InterruptType    What kind of modification to make.
     * @param TargetCharacter  The combatant whose turn to modify.
     * @param Positions        Number of queue positions to shift (Delay/Advance only).
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void ApplyInterrupt(EVInterruptType InterruptType,
                        AVBaseCharacter* TargetCharacter,
                        int32 Positions = 1);

    // ── Preview text ──────────────────────────────────────────────────────────

    /**
     * Returns a short description of what an interrupt would do.
     * Used by VInCombatSkillMenuWidget to populate the pre-confirm skill preview panel.
     *
     * Examples:
     *   "Delays [EnemyName] by 2 turns"
     *   "Advances [AllyName] by 1 turn"
     *   "[EnemyName] acts next"
     *
     * @param InterruptType    The interrupt to describe.
     * @param TargetCharacter  The character who would be affected.
     * @param Positions        Positions to shift (Delay/Advance only).
     * @return                 Localized description FText.
     */
    UFUNCTION(BlueprintPure, Category = "Interrupt")
    static FText GetInterruptPreviewText(EVInterruptType InterruptType,
                                         AVBaseCharacter* TargetCharacter,
                                         int32 Positions);

private:

    /** The authoritative VCombatComponent for TurnQueue manipulation. */
    UPROPERTY()
    TObjectPtr<UVCombatComponent> CachedComponent;
};
```
- **MIRROR**: UVEscapeSystem pattern (Initialize/Shutdown lifecycle, `TObjectPtr` UPROPERTY for GC safety on owned state)
- **GOTCHA**: `CachedComponent` is `TObjectPtr` (not TWeakObjectPtr) because the battle manager keeps it alive for the battle duration. `TWeakObjectPtr` would be correct for character refs but components owned by an always-alive actor can use TObjectPtr.
- **VALIDATE**: Header compiles; includes are forward-declare only (full headers in .cpp)

### Task 8: VTurnInterruptSystem.cpp — Implement
- **ACTION**: Create `Valdruun/Source/VGame/Combat/VTurnInterruptSystem.cpp`
- **IMPLEMENT** (~100 lines):
```cpp
// VTurnInterruptSystem.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "Combat/VTurnInterruptSystem.h"
#include "Combat/VCombatComponent.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"

// ── Setup ─────────────────────────────────────────────────────────────────────

void UVTurnInterruptSystem::Initialize(UVCombatComponent* CanonicalComponent)
{
    if (!CanonicalComponent)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::Initialize called with null component."));
        return;
    }
    CachedComponent = CanonicalComponent;
}

void UVTurnInterruptSystem::Shutdown()
{
    CachedComponent = nullptr;
}

// ── Interrupt application ─────────────────────────────────────────────────────

void UVTurnInterruptSystem::ApplyInterrupt(EVInterruptType InterruptType,
                                            AVBaseCharacter* TargetCharacter,
                                            int32 Positions)
{
    if (!CachedComponent)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: not initialized."));
        return;
    }

    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: null TargetCharacter."));
        return;
    }

    if (!TargetCharacter->IsAlive())
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: %s is dead, skipping."),
               *TargetCharacter->GetName());
        return;
    }

    switch (InterruptType)
    {
    case EVInterruptType::Delay:
    {
        const int32 ClampedPositions = FMath::Clamp(Positions, 1, ValdruunConstants::TurnDelayMaxPositions);
        CachedComponent->ShiftTurnQueueEntry(TargetCharacter, ClampedPositions);
        break;
    }
    case EVInterruptType::Advance:
    {
        const int32 ClampedPositions = FMath::Clamp(Positions, 1, ValdruunConstants::TurnAdvanceMaxPositions);
        CachedComponent->ShiftTurnQueueEntry(TargetCharacter, -ClampedPositions);
        break;
    }
    case EVInterruptType::InsertNow:
    {
        CachedComponent->InsertTurnAfterCurrent(TargetCharacter);
        break;
    }
    case EVInterruptType::None:
    default:
        UE_LOG(LogTemp, Log, TEXT("VTurnInterruptSystem::ApplyInterrupt: EVInterruptType::None — no-op."));
        break;
    }
}

// ── Preview text ──────────────────────────────────────────────────────────────

FText UVTurnInterruptSystem::GetInterruptPreviewText(EVInterruptType InterruptType,
                                                      AVBaseCharacter* TargetCharacter,
                                                      int32 Positions)
{
    const FString TargetName = TargetCharacter ? TargetCharacter->GetName() : TEXT("Target");

    switch (InterruptType)
    {
    case EVInterruptType::Delay:
    {
        const int32 Clamped = FMath::Clamp(Positions, 1, ValdruunConstants::TurnDelayMaxPositions);
        return FText::FromString(FString::Printf(
            TEXT("Delays %s by %d turn%s"), *TargetName, Clamped, Clamped == 1 ? TEXT("") : TEXT("s")));
    }
    case EVInterruptType::Advance:
    {
        const int32 Clamped = FMath::Clamp(Positions, 1, ValdruunConstants::TurnAdvanceMaxPositions);
        return FText::FromString(FString::Printf(
            TEXT("Advances %s by %d turn%s"), *TargetName, Clamped, Clamped == 1 ? TEXT("") : TEXT("s")));
    }
    case EVInterruptType::InsertNow:
        return FText::FromString(FString::Printf(TEXT("%s acts next"), *TargetName));
    default:
        return FText::GetEmpty();
    }
}
```
- **GOTCHA**: `IsAlive()` must exist on AVBaseCharacter — it was established in Phase 3. If the method name differs, use `BaseStats.CurrentHP > 0.0f` instead.
- **GOTCHA**: `FText::FromString` is used here for dynamic strings (enemy names). These are gameplay strings, not UI-facing localized text, so NSLOCTEXT is not required.
- **VALIDATE**: Compiles; switch covers all 4 EVInterruptType values

### Task 9: VInCombatSkillMenuWidget.h — Add AoE types + extend FVSkillPreviewData
- **ACTION**: Read VInCombatSkillMenuWidget.h. Add `FVAOETargetPreview` USTRUCT before `FVSkillPreviewData`. Append AoE fields at the END of `FVSkillPreviewData`. Add `GetAoETargetList()` query + `NotifyAoEPreviewCleared()` method to the widget class.
- **IMPLEMENT** (new USTRUCT, insert before FVSkillPreviewData at line 34):
```cpp
/**
 * FVAOETargetPreview
 *
 * Per-enemy damage estimate for an AoE skill hover.
 * Populated by FillDamagePreview() when TargetScope != SingleEnemy.
 * Stored in FVSkillPreviewData::AoETargets.
 *
 * VAOEPreviewWidget reads these to overlay estimated damage on each portrait
 * in the turn queue row.
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
USTRUCT(BlueprintType)
struct FVAOETargetPreview
{
    GENERATED_BODY()

    /** The enemy this estimate is for. Blueprint resolves portrait from this. */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<AVBaseCharacter> TargetCharacter = nullptr;

    /** Estimated minimum damage (after ±10% variance floor). Blueprint prefixes with "~". */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMin = 0;

    /** Estimated maximum damage (after ±10% variance ceiling). */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMax = 0;

    /** True if this hit would break at least one of the target's Null Shield layers. */
    UPROPERTY(BlueprintReadOnly)
    bool bWouldBreakShield = false;

    /** Element color for the damage number row. From VHUD::GetElementColor(HitElement). */
    UPROPERTY(BlueprintReadOnly)
    FLinearColor ElementColor = FLinearColor::White;
};
```
- **IMPLEMENT** (new fields at end of FVSkillPreviewData, inside a Phase 75 comment block):
```cpp
    // ── AOE PREVIEW FIELDS (Phase 75) ─────────────────────────────────────────

    /**
     * True when TargetScope != SingleEnemy AND bIsDamageSkill.
     * When true, AoETargets contains one entry per affected enemy.
     * When false, AoETargets is empty and VAOEPreviewWidget shows nothing.
     */
    UPROPERTY(BlueprintReadOnly)
    bool bIsAoESkill = false;

    /**
     * One FVAOETargetPreview per enemy that would be hit by this skill.
     * Populated by FillDamagePreview() when bIsAoESkill is true.
     * Empty for single-target skills.
     */
    UPROPERTY(BlueprintReadOnly)
    TArray<FVAOETargetPreview> AoETargets;

    /**
     * Localized interrupt description for skills that modify turn order.
     * Populated by BuildInterruptPreviewText() when the skill has an interrupt effect.
     * Empty FText = this skill does not interrupt turns.
     * Examples: "Delays Ravenblight by 2 turns" / "Acts next: Sable"
     */
    UPROPERTY(BlueprintReadOnly)
    FText InterruptPreviewText;
```
- **MIRROR**: All existing FVSkillPreviewData fields use `UPROPERTY(BlueprintReadOnly)` with no Category specifier — match this pattern exactly
- **GOTCHA**: `TObjectPtr<AVBaseCharacter>` in a USTRUCT requires a full `#include "Characters/VBaseCharacter.h"` in VInCombatSkillMenuWidget.h. A forward declaration is not sufficient for TObjectPtr in a USTRUCT.
- **VALIDATE**: Header compiles; FVSkillPreviewData still has all its original fields

### Task 10: VInCombatSkillMenuWidget.cpp — Extend FillDamagePreview for AoE
- **ACTION**: In `FillDamagePreview()`, after populating the existing single-target fields, add AoE logic: check `SkillNode->TargetScope != EVTargetScope::SingleEnemy`, iterate `CachedEnemies` (already stored as TWeakObjectPtr on the widget), build one `FVAOETargetPreview` per living enemy.
- **IMPLEMENT** (append to end of FillDamagePreview, after existing single-target logic):
```cpp
    // ── AoE target list (Phase 75) ─────────────────────────────────────────────

    const bool bIsAoE = (SkillNode->TargetScope != EVTargetScope::SingleEnemy &&
                         SkillNode->TargetScope != EVTargetScope::Self        &&
                         SkillNode->TargetScope != EVTargetScope::SingleAlly  &&
                         SkillNode->TargetScope != EVTargetScope::AllAllies);

    OutPreview.bIsAoESkill = bIsAoE;

    if (bIsAoE)
    {
        OutPreview.AoETargets.Reset();

        // For row-specific scopes, only iterate enemies in that row.
        // For AllEnemies, iterate all living enemies.
        // Row filtering is a Blueprint responsibility (we don't have battle-row data here).
        // We populate one entry per cached enemy and Blueprint hides rows outside scope.
        for (const TWeakObjectPtr<AVBaseCharacter>& EnemyPtr : CachedEnemies)
        {
            AVBaseCharacter* Enemy = EnemyPtr.Get();
            if (!Enemy || !Enemy->IsAlive())
            {
                continue;
            }

            FVAOETargetPreview TargetPreview;
            TargetPreview.TargetCharacter = Enemy;

            // Reuse the existing single-target damage estimate logic.
            // Build a temporary FVSkillPreviewData for this individual enemy.
            AVBaseCharacter* SavedTarget = CachedTarget.Get();
            // Temporarily point at this enemy for estimate calculation.
            CachedTarget = Enemy;

            FVSkillPreviewData TempPreview;
            FillDamagePreview(SkillNode, TempPreview);

            TargetPreview.EstimatedDamageMin = TempPreview.EstimatedDamageMin;
            TargetPreview.EstimatedDamageMax = TempPreview.EstimatedDamageMax;
            TargetPreview.bWouldBreakShield  = TempPreview.ShieldInteractionText.IsEmpty() == false &&
                                               !TempPreview.ShieldInteractionText.ToString().Contains(TEXT("No shield"));
            TargetPreview.ElementColor       = TempPreview.ShieldElementColor;

            // Restore the original target.
            CachedTarget = SavedTarget;

            OutPreview.AoETargets.Add(TargetPreview);
        }
    }
```
- **GOTCHA**: This implementation temporarily swaps `CachedTarget` to call `FillDamagePreview` recursively per enemy. Recursion depth is one level and the swap is guarded by save/restore — this is safe but must be carefully documented.
- **GOTCHA**: The `bWouldBreakShield` heuristic (string-contains "No shield") is a placeholder. A more robust approach is to check `VBreakSystem::HasElementShield(SkillNode->SkillElement)` on the enemy — but that requires including VBreakSystem.h. Use the string heuristic for now and add a TODO comment.
- **VALIDATE**: No recursive overflow; CachedTarget is always restored

### Task 11: VAOEPreviewWidget.h — Create header
- **ACTION**: Create `Valdruun/Source/VGame/UI/VAOEPreviewWidget.h`
- **IMPLEMENT**:
```cpp
// VAOEPreviewWidget.h
// Overlay widget that highlights affected enemies in the turn queue during AoE hover.
// One instance sits in the HUD at ZOrder AOEPreviewWidgetZOrder (40).
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VInCombatSkillMenuWidget.h"   // FVAOETargetPreview
#include "VGameConstants.h"                // AOEPreviewHighlightOpacity
#include "VAOEPreviewWidget.generated.h"

/**
 * UVAOEPreviewWidget
 *
 * Placed in the HUD at ZOrder AOEPreviewWidgetZOrder (40), above the turn queue
 * portraits (typically ZOrder 20–30) but below banter (38) and subtitles (95).
 *
 * VHUD binds to VInCombatSkillMenuWidget::OnSkillPreviewReady. When bVisible and
 * PreviewData.bIsAoESkill are both true, VHUD calls ShowAoEPreview(AoETargets).
 * When the player confirms or cancels, VHUD calls ClearAoEPreview().
 *
 * Blueprint implements OnAoETargetsReady to tint each affected portrait in the
 * turn queue with AOEPreviewHighlightOpacity (0.75). Blueprint implements
 * OnAoEPreviewCleared to restore normal portrait opacity.
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS(Abstract)
class VGAME_API UVAOEPreviewWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Entry points ──────────────────────────────────────────────────────────

    /**
     * Display AoE highlights for the given target list.
     * Fires OnAoETargetsReady(Targets) so Blueprint can highlight each portrait.
     *
     * If Targets is empty, this behaves identically to ClearAoEPreview().
     *
     * @param Targets  One entry per enemy that will be hit.
     */
    UFUNCTION(BlueprintCallable, Category = "AoE Preview")
    void ShowAoEPreview(const TArray<FVAOETargetPreview>& Targets);

    /**
     * Remove all AoE highlights.
     * Fires OnAoEPreviewCleared so Blueprint restores normal portrait opacity.
     * No-op if nothing is currently shown.
     */
    UFUNCTION(BlueprintCallable, Category = "AoE Preview")
    void ClearAoEPreview();

    // ── Queries ───────────────────────────────────────────────────────────────

    /** True while AoE highlights are being shown. */
    UFUNCTION(BlueprintPure, Category = "AoE Preview")
    bool IsShowingPreview() const { return bIsShowing; }

    /** Returns the highlight opacity constant for Blueprint to apply. */
    UFUNCTION(BlueprintPure, Category = "AoE Preview")
    float GetHighlightOpacity() const { return ValdruunConstants::AOEPreviewHighlightOpacity; }

    // ── BlueprintImplementableEvents ──────────────────────────────────────────

    /**
     * Called when a new AoE target list is ready.
     * Blueprint should tint each portrait in CachedTurnQueue that matches a
     * TargetCharacter in Targets with AOEPreviewHighlightOpacity.
     *
     * @param Targets  The list of enemies that will be affected.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AoE Preview")
    void OnAoETargetsReady(const TArray<FVAOETargetPreview>& Targets);

    /**
     * Called when the preview is cleared.
     * Blueprint should restore all turn-queue portrait opacities to 1.0.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AoE Preview")
    void OnAoEPreviewCleared();

private:

    /** True while AoE highlights are active. Guards ClearAoEPreview() from no-op calls. */
    bool bIsShowing = false;
};
```
- **MIRROR**: VBanterWidget pattern (Abstract, BIEs, guard bool, no NativeTick needed since there's no timer)
- **VALIDATE**: Header compiles; includes resolve

### Task 12: VAOEPreviewWidget.cpp — Implement
- **ACTION**: Create `Valdruun/Source/VGame/UI/VAOEPreviewWidget.cpp`
- **IMPLEMENT**:
```cpp
// VAOEPreviewWidget.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "UI/VAOEPreviewWidget.h"

void UVAOEPreviewWidget::ShowAoEPreview(const TArray<FVAOETargetPreview>& Targets)
{
    bIsShowing = Targets.Num() > 0;

    if (!bIsShowing)
    {
        ClearAoEPreview();
        return;
    }

    OnAoETargetsReady(Targets);
}

void UVAOEPreviewWidget::ClearAoEPreview()
{
    if (!bIsShowing)
    {
        return;
    }

    bIsShowing = false;
    OnAoEPreviewCleared();
}
```
- **MIRROR**: VBanterWidget::ExecuteDismiss() guard pattern
- **VALIDATE**: Compiles; bIsShowing is consistent with ShowAoEPreview/ClearAoEPreview

---

## Testing Strategy

### Edge Cases Checklist
- [ ] VTargetLockSystem: All enemies die mid-battle — GetLockedTarget() returns null, no crash
- [ ] VTargetLockSystem: CycleTargetForward on a single-enemy list — wraps to same target, no duplicate broadcast
- [ ] ShiftTurnQueueEntry: Target is the next in queue (CurrentTurnIndex+1) + Delay=-1 → clamps, no-op
- [ ] InsertTurnAfterCurrent: Target is already at CurrentTurnIndex+1 → no-op, no broadcast
- [ ] InsertTurnAfterCurrent: RemoveAt index-adjustment when TargetPos > CurrentPos — must decrement
- [ ] FillDamagePreview AoE: All enemies dead → AoETargets empty array, bIsAoESkill still true
- [ ] FillDamagePreview AoE: Self or AllAllies TargetScope → bIsAoESkill = false, AoETargets empty
- [ ] FVAOETargetPreview: CachedTarget restore — always reset even if FillDamagePreview throws

---

## Validation Commands

### Static Analysis
```bash
# LSP diagnostics (UE5 include-path false-positives are expected — not errors)
# Verify no duplicate UENUM values, no missing GENERATED_BODY() macros
grep -n "GENERATED_BODY" Valdruun/Source/VGame/Combat/VTargetLockSystem.h
grep -n "GENERATED_BODY" Valdruun/Source/VGame/Combat/VTurnInterruptSystem.h
grep -n "GENERATED_BODY" Valdruun/Source/VGame/UI/VAOEPreviewWidget.h
```
EXPECT: Each new file contains exactly one GENERATED_BODY()

### Unit Tests
N/A — UE5 C++; Blueprint integration tests run in-engine.

### Build
N/A — Requires Unreal Build Tool via the UE5 editor. Brenden runs this.

### Manual Validation
- [ ] VTargetLockSystem: Create instance, InitializeTargets([EnemyA, EnemyB, EnemyC]), CycleForward 3× = wraps to EnemyA, NotifyEnemyDied(EnemyA) = lock moves to EnemyB
- [ ] VTurnInterruptSystem: ApplyInterrupt(Delay, EnemyA, 5) = clamped to 3 positions by TurnDelayMaxPositions constant
- [ ] FVSkillPreviewData.bIsAoESkill: Hover AllEnemies-scope skill → bIsAoESkill=true; hover SingleEnemy skill → false
- [ ] VAOEPreviewWidget: ShowAoEPreview([]) → ClearAoEPreview fires, bIsShowing=false

---

## Acceptance Criteria
- [ ] All 12 tasks completed
- [ ] EVInterruptType in VTypes.h with 3 valid values
- [ ] 5 new VGameConstants defined in Phase 75 block
- [ ] VCombatComponent: OnTurnQueueChanged delegate + 3 new BlueprintCallable methods
- [ ] VTargetLockSystem: full Init/Shutdown/Cycle/Lock/NotifyDied/Query API
- [ ] VTurnInterruptSystem: ApplyInterrupt routes all 3 EVInterruptType values correctly
- [ ] FVSkillPreviewData extended with bIsAoESkill + AoETargets + InterruptPreviewText
- [ ] VAOEPreviewWidget: Show/Clear entry points + 2 BIEs

## Completion Checklist
- [ ] All UPROPERTY() macros present on BlueprintReadOnly fields
- [ ] All UFUNCTION() macros present on BlueprintCallable/BlueprintPure/BlueprintImplementableEvent
- [ ] TWeakObjectPtr used for all cross-system character references
- [ ] TObjectPtr used for owned component reference in VTurnInterruptSystem
- [ ] All new VGameConstants follow `constexpr` pattern in ValdruunConstants namespace
- [ ] UE_LOG warnings on all null/invalid inputs
- [ ] InsertTurnAfterCurrent index-adjustment comment explains the off-by-one

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| FillDamagePreview recursive CachedTarget swap corrupts preview | Low | Medium | Save/restore is explicit; add TODO comment for VBreakSystem path |
| TurnQueue shared-copy semantics — modifications on one component don't propagate | Medium | High | Documented in Blueprint setup; battle manager must call methods on the component holding the canonical queue |
| VBaseCharacter::IsAlive() method name differs | Low | Low | Alternative: check `BaseStats.CurrentHP > 0.0f` directly |

## Notes

**TurnQueue canonical authority:** VCombatComponent's TurnQueue is set via `SetTurnQueue()` on each component. All components receive the same initial array but each holds a copy. For turn manipulation to be visible to all systems (VHUD, AI), the battle manager must call ShiftTurnQueueEntry/InsertTurnAfterCurrent on **the same component instance** it passes to `VHUD::SetCombatContext()` as `SortedTurnQueue`. Blueprint battle manager should pick one component as canonical (e.g., the protagonist's) and call all manipulation methods on it.

**AoE row filtering:** `FVAOETargetPreview` is populated for ALL living enemies when `bIsAoESkill=true`. For row-specific scopes (VanguardRow, MidRow, RearguardRow), the Blueprint AOEPreviewWidget filters by reading each enemy's `EVBattleRow` from `VBaseCharacter::BattleRow` and only highlighting those in scope. This keeps the .cpp AoE path simple and row-agnostic.

**IMPORTANT — Blueprint setup for Phase 75:**
1. Battle Manager BeginPlay: `NewObject<UVTargetLockSystem>(this)`, call `InitializeTargets(Enemies)`. Bind `OnTargetLockChanged` → call `VInCombatSkillMenuWidget::SetCurrentTarget(NewTarget)` and `VHUD::DrawTurnQueue()`.
2. Battle Manager BeginPlay: `NewObject<UVTurnInterruptSystem>(this)`, call `Initialize(ProtagonistCombatComponent)`.
3. Input binding: D-pad Left/Right → call `CycleTargetBack()`/`CycleTargetForward()` on VTargetLockSystem.
4. On enemy death: call `VTargetLockSystem::NotifyEnemyDied(DeadEnemy)`.
5. In `VInCombatSkillMenuWidget::OnSkillPreviewReady(bVisible, PreviewData)`: if `bVisible && PreviewData.bIsAoESkill` → call `VAOEPreviewWidget::ShowAoEPreview(PreviewData.AoETargets)`. Else → call `ClearAoEPreview()`.
6. VCombatComponent `OnTurnQueueChanged` → call `VHUD::DrawTurnQueue()` to refresh the portrait order display.
7. Skills that interrupt: blueprint skill handler calls `VTurnInterruptSystem::ApplyInterrupt(InterruptType, Target, Positions)`.
8. Interrupt preview text in skill menu: blueprint passes `VTurnInterruptSystem::GetInterruptPreviewText(Type, Target, N)` result into the preview panel as a new row.
9. Create `BP_VAOEPreviewWidget` (child of Abstract UVAOEPreviewWidget, ZOrder 40). Implement `OnAoETargetsReady` to iterate Targets and apply `GetHighlightOpacity()` tint to matching portraits in VHUD's turn queue row.
