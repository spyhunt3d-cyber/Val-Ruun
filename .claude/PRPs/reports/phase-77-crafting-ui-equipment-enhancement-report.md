# Implementation Report: Phase 77 — Crafting UI & Equipment Enhancement

## Summary

Phase 77 delivers three interconnected systems:

1. **VArmorData** — a new `UDataAsset` subclass that gives armor and accessories real stat bonus fields (DEF, RES, SPD), completing the Phase 58 DEF/RES stub pipeline.
2. **VEquipmentEnhancementSystem** — a `UGameInstanceSubsystem` that tracks per-DataAsset upgrade levels (up to +5), validates resource costs, deducts materials + gold, and triggers stat recalculation.
3. **VCraftingWidget** — an Abstract `UUserWidget` that hosts both the recipe-browse/craft flow and the equipment enhancement flow, delegating data lookups to Blueprint where VDataRegistry access is required.

Additionally, Phase 58 stubs were completed:
- `VEquipmentComponent::GetAggregateStatBonuses()` now reads real DEF/RES/SPD from equipped `VArmorData` and adds enhancement bonuses from `VEquipmentEnhancementSystem`.
- `VEquipmentWidget::BuildArmorComparisonRows()` now produces live DEF/RES/SPD stat delta rows.
- `VStatRecalculationSystem` Stage 2 automatically picks up the filled bonus fields.

---

## Assessment vs Reality

| Metric | Predicted (Plan) | Actual |
|---|---|---|
| Complexity | High | High — dual-path armor storage required careful Unequip/IsSlotOccupied updates |
| Confidence | High | High — all systems implemented as planned |
| Files Changed | 9 | 10 (VValdruunSaveGame.h added for enhancement save data) |

---

## Tasks Completed

| # | Task | Status | Notes |
|---|---|---|---|
| 1 | VGameConstants.h — Phase 77 block | ✅ Complete | 9 constants added |
| 2 | VTypes.h — EVEnhancementResult | ✅ Complete | 4-value enum |
| 3 | VArmorData.h | ✅ Complete | Header-only UDataAsset |
| 4 | VEquipmentComponent — armor methods + GetAggregateStatBonuses | ✅ Complete | Dual-path storage; Phase 58 TODO resolved |
| 5 | VEquipmentEnhancementSystem.h/.cpp | ✅ Complete | Full save/load, stat recalc hookup |
| 6 | VValdruunSaveGame.h — EquipmentEnhancementLevels | ✅ Complete | TMap<FName,int32> on FVProtagonistSaveData |
| 7 | VEquipmentWidget — armor hover + BuildArmorComparisonRows | ✅ Complete | Live DEF/RES/SPD delta rows |
| 8 | VCraftingWidget.h/.cpp | ✅ Complete | Full recipe + enhancement UI widget |

---

## Validation Results

| Level | Status | Notes |
|---|---|---|
| Static Analysis | ✅ Pass | All LSP errors are known UE5 false positives (CoreMinimal.h path not in LSP) |
| Unit Tests | N/A | UE5 game project — no C++ test runner in build pipeline |
| Build | Not verified in-session | UBT build verification requires UE5 editor; all code follows established Phase patterns |
| Integration | N/A | Blueprint hookup is the integration step (documented below) |
| Edge Cases | ✅ Addressed | Dual-path storage, empty slot handling, pending enhancement state isolation |

---

## Files Changed

| File | Action | Notes |
|---|---|---|
| `Items/VArmorData.h` | CREATED | Header-only UDataAsset for armor stat bonuses |
| `Items/VEquipmentEnhancementSystem.h` | CREATED | UGameInstanceSubsystem — enhancement tracking |
| `Items/VEquipmentEnhancementSystem.cpp` | CREATED | Full implementation |
| `UI/VCraftingWidget.h` | CREATED | Abstract UUserWidget — recipes + enhancement |
| `UI/VCraftingWidget.cpp` | CREATED | Full implementation |
| `VGameConstants.h` | UPDATED | Phase 77 block: 9 constants |
| `VTypes.h` | UPDATED | EVEnhancementResult enum |
| `Items/VEquipmentComponent.h` | UPDATED | EquipArmor, GetEquippedArmor, EquippedArmorData TMap |
| `Items/VEquipmentComponent.cpp` | UPDATED | GetAggregateStatBonuses, dual-path Unequip/IsSlotOccupied |
| `Save/VValdruunSaveGame.h` | UPDATED | EquipmentEnhancementLevels field on FVProtagonistSaveData |
| `UI/VEquipmentWidget.h` | UPDATED | NotifyArmorHoveredWithData, GetEquippedArmor, BuildArmorComparisonRows |
| `UI/VEquipmentWidget.cpp` | UPDATED | BuildArmorComparisonRows implementation |

---

## Deviations from Plan

**Dual-path armor storage complexity:** The plan noted VEquipmentComponent's existing `TObjectPtr<UVItemData> Armor` and `Accessory` fields needed to coexist with the new `TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData`. `IsSlotOccupied()` and `Unequip()` both required updates to check both storage paths. `EquipArmor()` clears any legacy VItemData occupying the same slot when called — ensuring no slot can hold both simultaneously.

**Recipe list delegation to Blueprint:** `OpenCrafting()` fires `OnRecipeListReady` with an empty array and Blueprint populates it via VDataRegistry. This mirrors the Phase 58 `BuildFilteredInventory` pattern — recipe DataAsset resolution requires the async asset loading infrastructure available only in Blueprint EventGraph. The plan anticipated this; the C++ shell data pattern was adopted consistently.

---

## Issues Encountered

**Enhancement subsystem timing in GetAggregateStatBonuses:** Task 4 needed to call `VEquipmentEnhancementSystem` inside `GetAggregateStatBonuses()`, but Task 5 hadn't created the system yet. Resolved by writing a TODO comment in Task 4's implementation, then replacing it with the full implementation after Task 5 completed the system file.

---

## Blueprint Setup Required

### VArmorData
1. Create `DA_Armor_<ItemID>` DataAssets in `Content/Data/Items/Armor/`. Set `ItemID` to match the VAllItemsData.h entry for the corresponding armor item. Set DEFBonus, RESBonus, SPDBonus values.
2. Assign to `UVZoneData::AmbientData` equivalents — i.e., in any location where armor equipment is sold or looted, reference the correct `DA_Armor_*` asset.

### VEquipmentEnhancementSystem
1. Create `BP_VEquipmentEnhancementSystem` (child of `UVEquipmentEnhancementSystem`) — no designer properties required; subsystem auto-registers.
2. In VSaveManager `SaveToSlot`: call `GetGameInstance()->GetSubsystem<UVEquipmentEnhancementSystem>()->SaveToSaveData(ProtagonistSave.EquipmentEnhancementLevels)`.
3. In VSaveManager `ApplySaveData`: call `RestoreFromSaveData(ProtagonistSave.EquipmentEnhancementLevels)` after loading.
4. `OnEquipmentEnhanced` delegate — Blueprint `BP_VCraftingWidget` binds this to refresh enhancement badge overlays on the slot icons in `VEquipmentWidget`.

### VEquipmentWidget — armor path
1. When the player hovers a VArmorData item in the filtered inventory list, call `NotifyArmorHoveredWithData(ArmorData)` instead of `NotifyItemHovered(null, ItemData)`. The widget fires `OnStatComparisonReady` with real DEF/RES/SPD rows.
2. Implement `OnArmorHovered(ArmorItemID)` to look up display name and icon from VDataRegistry using the ItemID cross-reference.
3. `GetEquippedArmor(Slot)` — use this for slot icon display when the slot was filled via the VArmorData path.

### VCraftingWidget
1. Create `BP_VCraftingWidget` (child of Abstract UVCraftingWidget, ZOrder `CraftingWidgetZOrder` = 55).
2. Implement `OnRecipeListReady(Recipes)`: iterate all recipe DataAssets from VDataRegistry; build one `FVRecipeDisplayData` per recipe using `VInventoryComponent::GetItemCount()` and `VCurrencyManager::GetGold()`; populate the list.
3. Implement `OnRecipeDetailReady(RecipeDetail)`: show ingredient rows with green/red tint per `bRequirementMet`; enable Craft button only when `bCanCraft`.
4. Implement `OnEnhancementTabOpened()`: show equipped weapon and armor/accessory slot icons. Wire icon clicks to `NotifyEnhanceWeaponPressed(WeaponData)` or `NotifyEnhanceArmorPressed(ArmorData)`.
5. Implement `OnEnhancementDataReady(Data)`: fill level indicator (e.g. "+2 / MAX+5"), material cost row, gold cost row, stat delta preview (`+3.0 ATK`). Enable Enhance button only when `Data.bCanEnhance`.
6. Wire Enhance button to `NotifyEnhanceConfirmed()`.

---

## Next Steps
- [ ] Code review via `/code-review`
- [ ] Commit via `/prp-commit`
- [ ] Create PR via `/prp-pr`
- [ ] Blueprint hookup: create DA_Armor_* DataAssets for all armor items in VAllItemsData.h
- [ ] Blueprint hookup: wire VSaveManager to call SaveToSaveData/RestoreFromSaveData on VEquipmentEnhancementSystem
