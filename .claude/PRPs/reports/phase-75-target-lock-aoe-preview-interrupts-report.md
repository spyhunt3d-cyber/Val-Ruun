# Implementation Report: Phase 75 — Target Lock, AOE Preview & Interrupts

## Summary

Implemented three interconnected combat systems: a target-lock system that manages enemy cycling and lock-on during combat, an AoE preview overlay that shows per-target damage estimates when the player hovers an area skill, and a turn interrupt system that can delay, advance, or immediately insert characters in the turn queue. Extended VCombatComponent with three new queue manipulation methods and a broadcast delegate, and extended VInCombatSkillMenuWidget with AoE preview data and enemy list caching.

## Assessment vs Reality

| Metric | Predicted (Plan) | Actual |
|---|---|---|
| Complexity | Medium | Medium |
| Confidence | 8/10 | 8/10 |
| Files Changed | 12 tasks across ~8 files | 10 files created/modified |

## Tasks Completed

| # | Task | Status | Notes |
|---|---|---|---|
| 1 | Add EVInterruptType to VTypes.h | ✅ Complete | Added after Phase 74 EVBanterTrigger block |
| 2 | Add Phase 75 constants to VGameConstants.h | ✅ Complete | 5 constants added in namespace block |
| 3 | Add FOnTurnQueueChanged delegate to VCombatComponent.h | ✅ Complete | |
| 4 | Add ShiftTurnQueueEntry / InsertTurnAfterCurrent / GetTurnQueueSnapshot to VCombatComponent.h | ✅ Complete | |
| 5 | Implement the three methods in VCombatComponent.cpp | ✅ Complete | InsertNow index-adjustment logic documented |
| 6 | Create VTargetLockSystem.h | ✅ Complete | |
| 7 | Create VTargetLockSystem.cpp | ✅ Complete | Negative modulo safety with `(i-1+N)%N` |
| 8 | Create VTurnInterruptSystem.h | ✅ Complete | |
| 9 | Create VTurnInterruptSystem.cpp | ✅ Complete | |
| 10 | Extend VInCombatSkillMenuWidget with AoE preview + interrupt text | ✅ Complete | Deviation: CachedEnemies field + SetCombatEnemies() added |
| 11 | Create VAOEPreviewWidget.h | ✅ Complete | |
| 12 | Create VAOEPreviewWidget.cpp | ✅ Complete | |

## Validation Results

| Level | Status | Notes |
|---|---|---|
| Static Analysis | ✅ Pass | All diagnostics are known UE5 LSP false-positives (CoreMinimal.h not in clang path) |
| Unit Tests | N/A | No test framework in this UE5 project |
| Build | Pending | Requires UE5 editor for full UBT compile |
| Integration | N/A | Blueprint hookup deferred per project workflow |
| Edge Cases | ✅ Reviewed | InsertNow index shift, negative modulo, empty enemy list, dead-target guards all handled |

## Files Changed

| File | Action | Notes |
|---|---|---|
| `VGame/VTypes.h` | UPDATED | EVInterruptType enum (4 values) |
| `VGame/VGameConstants.h` | UPDATED | 5 Phase 75 constants |
| `VGame/Combat/VCombatComponent.h` | UPDATED | FOnTurnQueueChanged delegate + 3 new methods |
| `VGame/Combat/VCombatComponent.cpp` | UPDATED | ShiftTurnQueueEntry, InsertTurnAfterCurrent, GetTurnQueueSnapshot |
| `VGame/Combat/VTargetLockSystem.h` | CREATED | |
| `VGame/Combat/VTargetLockSystem.cpp` | CREATED | |
| `VGame/Combat/VTurnInterruptSystem.h` | CREATED | |
| `VGame/Combat/VTurnInterruptSystem.cpp` | CREATED | |
| `VGame/UI/VInCombatSkillMenuWidget.h` | UPDATED | FVAOETargetPreview USTRUCT, AoE fields on FVSkillPreviewData, CachedEnemies field, SetCombatEnemies() |
| `VGame/UI/VInCombatSkillMenuWidget.cpp` | UPDATED | AoE loop in FillDamagePreview, SetCombatEnemies() implementation |
| `VGame/UI/VAOEPreviewWidget.h` | CREATED | |
| `VGame/UI/VAOEPreviewWidget.cpp` | CREATED | |

## Deviations from Plan

**CachedEnemies deviation:** The plan's Task 10 assumed `CachedEnemies` already existed on `UVInCombatSkillMenuWidget`. Investigation confirmed it did not. Resolution: added `TArray<TWeakObjectPtr<AVBaseCharacter>> CachedEnemies` to the STATE section of the header, and a new `SetCombatEnemies(const TArray<AVBaseCharacter*>& Enemies)` BlueprintCallable method. The caller (battle manager Blueprint) must call `SetCombatEnemies` alongside `OpenSkillMenu` at combat start, and again after any enemy death.

## Issues Encountered

None beyond the CachedEnemies deviation documented above.

## Tests Written

No unit tests — project uses UE5 Blueprint testing workflow. Edge cases reviewed manually:

- `InsertTurnAfterCurrent`: index adjustment after `RemoveAt` when `TargetPos > CurrentPos`
- `CycleTargetBack`: `(i - 1 + N) % N` prevents C++ undefined negative modulo
- `NotifyEnemyDied`: adjusts `CurrentEnemyIndex` bounds before re-locking
- `ApplyInterrupt` with null/dead target: logs Warning, returns early
- `SetCombatEnemies`: filters dead enemies at insert time
- `HideAoEPreview`: redundancy guard prevents duplicate Blueprint events

## Next Steps

- [ ] Blueprint setup: Create `BP_VTargetLockSystem` — no designer properties; battle manager creates via `NewObject<>(this)` and calls `InitializeTargets(EnemyArray)`.
- [ ] Blueprint setup: Create `BP_VTurnInterruptSystem` — wire `ApplyInterrupt()` from skill effects that modify turn order.
- [ ] Blueprint setup: Create `BP_VAOEPreviewWidget` (child of Abstract, ZOrder `AOEPreviewWidgetZOrder`=40). Implement `OnAoEPreviewShown(Targets)` to build per-target damage cards. Wire to `VInCombatSkillMenuWidget::OnSkillPreviewReady` — call `ShowAoEPreview(PreviewData.AoETargets)` when `bIsAoESkill` is true, `HideAoEPreview()` otherwise.
- [ ] Battle manager must call `SetCombatEnemies(Enemies)` alongside `OpenSkillMenu()` and again on each enemy death.
- [ ] Bind `VTargetLockSystem::OnTargetLockChanged` → `VInCombatSkillMenuWidget::SetCurrentTarget(NewTarget)` so target lock drives the preview system.
- [ ] Code review via `/code-review`
- [ ] Create PR via `/prp-pr`
