---
name: enchantment
description: UVEnchantmentSystem subsystem, UVEnchantmentData DataAsset, UVEnchantmentWidget, and stat pipeline integration for Val'Ruun enchantment slot system
---

## Activation

This skill triggers when editing these files:
- `Valdruun/Source/VGame/Items/VEnchantmentData.*`
- `Valdruun/Source/VGame/Items/VEnchantmentSystem.*`
- `Valdruun/Source/VGame/UI/VEnchantmentWidget.*`
- `Valdruun/Source/VGame/Items/VEquipmentComponent.*`

Keywords: enchantment, EnchantmentSystem, EnchantmentData, Imprint, Weave, Binding, enchantment slot, VEnchantmentWidget

---

You are working on the **Val'Ruun enchantment slot system**.

## Key Files
- `Items/VEnchantmentData.h` — UDataAsset; defines one enchantment: EnchantmentID, EVEnchantmentType, type-specific stat fields, RequiredEnchantingLevel, GoldCost
- `Items/VEnchantmentSystem.h/.cpp` — UGameInstanceSubsystem; owns all enchantment state, registry, and save/load
- `Items/VEquipmentComponent.cpp` — `GetAggregateStatBonuses()` extended to fold enchantment bonuses into Stage 2 stat pipeline
- `UI/VEnchantmentWidget.h/.cpp` — Abstract UUserWidget at ZOrder 35; C++ owns logic, Blueprint implements visuals via BIEs

## Key Concepts
- **EVEnchantmentType:** None / Imprint (ATK+MAG bonus) / Weave (arbitrary stat tag bonus) / Binding (RES bonus)
- **ItemKey:** weapons = `UVWeaponData::GetFName()` (DataAsset object name); armor = `UVArmorData::ItemID`. Keys must be globally unique across all enchantable assets.
- **FVEnchantmentSlotIDs:** USTRUCT wrapper around `TArray<FName>` — required because UHT rejects bare `TMap<FName, TArray<FName>>` as a UPROPERTY value type.
- **Slot cap:** `EnchantmentMaxSlotsHardCap = 3` (VGameConstants.h); `MaxEnchantmentSlots` UPROPERTY on each weapon/armor DataAsset sets the per-item cap (1 default).

## Critical Rules
- `RegisterEnchantmentData()` and `RegisterBondItemRecipe()` (VCraftingSystem) must be called from `BP_DataRegistry::BeginPlay` **before** any save load triggers `LoadFromSaveData` — both are idempotent.
- `GetEnchantmentStatBonuses()` returns a zeroed `FVEquipmentStatBonuses` for unenchanted items — zero overhead, always safe to call.
- Enchantment removal is **permanent with no refund** (GDD §5.3) — never add a refund path.
- Cast order in VBattleManager (unrelated but shares the enchantment stat path): always `Cast<AVBossCharacter>` before `Cast<AVEnemyCharacter>`.
- `VEquipmentComponent::GetAggregateStatBonuses()` folds enchantment bonuses transparently — no changes to VStatRecalculationSystem needed; enchantments enter the existing Stage 2 pipeline.
- After `ApplyEnchantment` or `RemoveEnchantment`, always call `VStatRecalculationSystem::RecalculateAll(Protagonist)` so live stats reflect the change.

## Save/Load
- `FVEnchantmentSaveData` (VValdruunSaveGame.h) — top-level struct on `UVValdruunSaveGame`; holds `TMap<FName, FVEnchantmentSlotIDs> EnchantedItems`
- VSaveManager collect: `EncSys->SaveToSaveData(SaveGame->EnchantmentData.EnchantedItems)`
- VSaveManager distribute: `EncSysLoad->LoadFromSaveData(SaveGame->EnchantmentData.EnchantedItems)`

## References
- **Wiring guide:** `docs/blueprint-wiring-guide.md` (Part 21 — WBP_EnchantmentPanel)
- **Runtime flows:** `docs/blueprint-runtime-guide.md` (Flow 21 — enchantment apply chain; Flow 22 — bond recipe auto-learn)

---
**Last Updated:** 2026-05-01
