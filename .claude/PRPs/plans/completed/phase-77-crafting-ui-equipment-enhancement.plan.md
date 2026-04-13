# Plan: Phase 77 — Crafting UI & Equipment Enhancement

## Summary
Phase 77 delivers three tightly-coupled systems: `VArmorData` (the DataAsset that completes the DEF/RES/SPD stat stubs in VEquipmentComponent left from Phase 58), `VCraftingWidget` (the full crafting screen UI that drives the existing `UVCraftingSystem` backend), and `VEquipmentEnhancementSystem` (a subsystem that lets players spend crafting materials to upgrade equipped weapon ATK and armor DEF/RES/SPD past their base DataAsset values).

## User Story
As a player, I want to open a crafting menu at any inn bench, browse and craft recipes across three disciplines, and spend upgrade materials to enhance my equipped weapons and armor — so that gear progression feels active and rewarding beyond just looting better tiers.

## Problem → Solution
The `UVCraftingSystem` backend exists but has no UI. VEquipmentComponent's `GetAggregateStatBonuses()` returns 0 for all non-ATK fields because `VArmorData` never existed. Equipment comparison in `VEquipmentWidget::BuildItemComparisonRows()` is always empty. → Phase 77 creates VArmorData to feed live DEF/RES/SPD into the stat pipeline, wires the crafting menu UI to the existing backend, and adds per-weapon/armor upgrade levels stored alongside save data.

## Metadata
- **Complexity**: Large
- **Source PRD**: N/A
- **PRD Phase**: N/A
- **Estimated Files**: 9 files created, 5 files modified

---

## UX Design

### Before
```
┌──────────────────────────────────────┐
│  Crafting bench at inn               │
│  [No crafting menu exists]           │
│  Equipment widget: all armor DEF = 0 │
│  Enhancement: not possible           │
└──────────────────────────────────────┘
```

### After
```
┌──────────────────────────────────────────────────────┐
│  [Crafting Screen]                                   │
│  ┌─ Tabs ──────────────────────────────────────────┐ │
│  │ [Blacksmithing] [Alchemical Brewing] [Enchanting] │ │
│  └─────────────────────────────────────────────────┘ │
│  ┌─ Recipe List ─────┐  ┌─ Detail Panel ──────────┐  │
│  │ ✓ Antidote Salve  │  │ Antidote Salve           │  │
│  │ ✗ Resonant Blade  │  │ Removes: Poison/Bleed    │  │
│  │ ...               │  │ Needs: Thornweald ×3 ✓   │  │
│  └───────────────────┘  │ Needs: Brackwater ×2 ✗   │  │
│                         │ Fee: 50g                  │  │
│                         │ [Craft] (grayed if ✗)    │  │
│                         └──────────────────────────┘  │
│  ─────────────────────────────────────────────────── │
│  [Enhancement Tab]                                   │
│  Equip Slot: Primary Weapon ▼  Lv 2 → Lv 3          │
│  Cost: Whetstone ×5, 125g    [Enhance]               │
└──────────────────────────────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Inn crafting bench | No interaction | Opens VCraftingWidget | Routed via VInnInteractable Blueprint |
| Equipment screen armor compare | All DEF 0 | Live DEF/RES/SPD delta | VArmorData feeds VStatRecalculationSystem |
| Equipment slot (Armor) | Equip(UVItemData*) only | EquipArmor(UVArmorData*) path | New method alongside existing |
| Weapon tooltip | Base ATK only | ATK + Enhancement bonus | Enhancement System feeds VStatRecalculation |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Items/VCraftingSystem.h` | all | The backend being wired to UI — delegates, CanCraft, TryCraft signatures |
| P0 | `Valdruun/Source/VGame/Items/VEquipmentComponent.h` | all | Where VArmorData stat bonuses plug in; existing Equip() API |
| P0 | `Valdruun/Source/VGame/UI/VEquipmentWidget.h` | all | Pattern to mirror for VCraftingWidget; BuildItemComparisonRows() to fix |
| P0 | `Valdruun/Source/VGame/Items/VInventoryComponent.h` | all | HasItem(), RemoveItem(), SpendGold() — used by enhancement system |
| P1 | `Valdruun/Source/VGame/Items/VWeaponData.h` | all | ATKBonus field; WeaponTier; GoldValue pattern for VArmorData |
| P1 | `Valdruun/Source/VGame/Items/VItemData.h` | all | EVItemType::Equipment; naming pattern for VArmorData |
| P1 | `Valdruun/Source/VGame/UI/VStatSheetWidget.h` | all | FVStatDisplayRow pattern to mirror for VCraftingWidget structs |
| P1 | `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | all | FVProtagonistSaveData where enhancement levels are added |
| P2 | `Valdruun/Source/VGame/Items/VStatRecalculationSystem.h` | all | Stage 2 armor bonus pipeline — where VArmorData hooks in |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | tail 100 lines | Existing constants format; Phase 76 block as format reference |

## External Documentation
| Topic | Source | Key Takeaway |
|---|---|---|
| UDataAsset pattern | Internal — VWeaponData.h | VArmorData follows identical DataAsset structure: no UPrimaryDataAsset needed |
| UGameInstanceSubsystem | Internal — VCraftingSystem.h | Enhancement system uses same Initialize/Deinitialize lifecycle |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: VWeaponData.h:60-65, VItemData.h:similar
UCLASS(BlueprintType)
class VGAME_API UVArmorData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ItemID;   // Matches a VItemData entry with EVItemType::Equipment
```

### UWIDGET_STRUCT_PATTERN
```cpp
// SOURCE: VEquipmentWidget.h:FVStatComparisonRow, VStatSheetWidget.h:FVStatDisplayRow
USTRUCT(BlueprintType)
struct FVRecipeDisplayData
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName RecipeID;
    UPROPERTY(BlueprintReadOnly) FText RecipeName;
    // ... other fields
};
```

### BIE_PATTERN
```cpp
// SOURCE: VEquipmentWidget.h, VCraftingWidget.h (new)
// All visual logic is in BlueprintImplementableEvents — C++ fires them with data
UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
void OnCraftSucceeded(const FVRecipeDisplayData& Recipe, int32 OutputCount);
```

### SUBSYSTEM_DELEGATE
```cpp
// SOURCE: VCraftingSystem.h:128-132
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnhancementApplied,
    FName, AssetFName, int32, NewLevel);
// UPROPERTY(BlueprintAssignable, Category = "Enhancement")
// FOnEnhancementApplied OnEnhancementApplied;
```

### SAVE_GUARD_PATTERN
```cpp
// SOURCE: VEquipmentComponent.h — SetEquippedWeaponDirect bypass pattern
// Enhancement save restore bypasses CanEnhance() validation — direct write only
void UVEquipmentEnhancementSystem::RestoreFromSaveData(const TMap<FName, int32>& Saved)
{
    EnhancementLevels = Saved;  // No delegate broadcast on restore
}
```

### CONSTANTS_BLOCK
```cpp
// SOURCE: VGameConstants.h — Phase 76 block (most recent)
namespace ValdruunConstants
{
    // ─── Phase 77 — Crafting UI & Equipment Enhancement ───────────────
    constexpr int32 CraftingWidgetZOrder           = 55;
    constexpr int32 EnhancementMaxLevel             = 5;
    constexpr int32 EnhancementMaterialCostBase     = 3;
    constexpr int32 EnhancementMaterialCostPerLevel = 2;
    constexpr int32 EnhancementGoldFeeBase          = 50;
    constexpr int32 EnhancementGoldFeePerLevel      = 75;
    constexpr float EnhancementWeaponATKPerLevel    = 3.0f;
    constexpr float EnhancementArmorDEFPerLevel     = 2.0f;
    constexpr float EnhancementArmorRESPerLevel     = 1.5f;
}
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Items/VArmorData.h` | CREATE | DataAsset filling DEF/RES/SPD stubs in VEquipmentComponent |
| `Items/VEquipmentEnhancementSystem.h` | CREATE | Subsystem tracking per-asset enhancement levels |
| `Items/VEquipmentEnhancementSystem.cpp` | CREATE | TryEnhance pipeline, save/load |
| `UI/VCraftingWidget.h` | CREATE | Abstract UUserWidget — crafting + enhancement tabs |
| `UI/VCraftingWidget.cpp` | CREATE | NotifyRecipeSelected, NotifyCraftPressed, enhancement tab logic |
| `VGameConstants.h` | UPDATE | Phase 77 constants block (9 constants) |
| `VTypes.h` | UPDATE | `EVEnhancementResult` (4 values) |
| `Items/VEquipmentComponent.h` | UPDATE | Add `EquipArmor(UVArmorData*, EVEquipmentSlot)`; add `EquippedArmorData` map; update `GetAggregateStatBonuses()` |
| `Items/VEquipmentComponent.cpp` | UPDATE | Implement EquipArmor(); populate DEF/RES/SPD + enhancement bonus in GetAggregateStatBonuses() |
| `UI/VEquipmentWidget.h` | UPDATE | Add `#include "VArmorData.h"`; update `BuildItemComparisonRows()` signature comment |
| `UI/VEquipmentWidget.cpp` | UPDATE | Implement `BuildItemComparisonRows()` with VArmorData stat comparison |
| `Save/VValdruunSaveGame.h` | UPDATE | Add `TMap<FName, int32> WeaponEnhancementLevels` to FVProtagonistSaveData |

## NOT Building
- VAccessoryData (accessories are a future phase — Accessory slot enhancement is stubbed as no-op)
- Enchanting accessory enhancement (Enchanting discipline recipes exist but enhancement UI targets weapons + armor only)
- Crafting station actor (VInnInteractable Blueprint handles the trigger; no new C++ actor needed)
- Discipline XP tracking (IncreaseDisciplineLevel is BlueprintCallable — Blueprint decides when levels advance)

---

## Step-by-Step Tasks

### Task 1: VGameConstants.h — Phase 77 constants block
- **ACTION**: Add Phase 77 section to VGameConstants.h
- **IMPLEMENT**: 9 constants inside the `ValdruunConstants` namespace:
  ```cpp
  // ─── Phase 77 — Crafting UI & Equipment Enhancement ─────────────────────
  constexpr int32 CraftingWidgetZOrder            = 55;   // Above shop (50), below char page (60)
  constexpr int32 EnhancementMaxLevel             = 5;
  constexpr int32 EnhancementMaterialCostBase     = 3;    // Materials for Lv0→1
  constexpr int32 EnhancementMaterialCostPerLevel = 2;    // Extra materials per tier
  constexpr int32 EnhancementGoldFeeBase          = 50;   // Gold for Lv0→1
  constexpr int32 EnhancementGoldFeePerLevel      = 75;   // Extra gold per tier
  constexpr float EnhancementWeaponATKPerLevel    = 3.0f; // Flat ATK per upgrade
  constexpr float EnhancementArmorDEFPerLevel     = 2.0f; // Flat DEF per upgrade
  constexpr float EnhancementArmorRESPerLevel     = 1.5f; // Flat RES per upgrade
  ```
- **MIRROR**: Phase 76 constants block format (most recent)
- **IMPORTS**: None (header-only constants)
- **GOTCHA**: Must append INSIDE the existing `ValdruunConstants` namespace, not outside
- **VALIDATE**: File compiles without errors after addition; constants accessible via `ValdruunConstants::CraftingWidgetZOrder`

### Task 2: VTypes.h — EVEnhancementResult enum
- **ACTION**: Add `EVEnhancementResult` to the Phase 77 section of VTypes.h
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 77 — Equipment Enhancement ────────────────────────────────────
  UENUM(BlueprintType)
  enum class EVEnhancementResult : uint8
  {
      Success             UMETA(DisplayName = "Success"),
      AlreadyMaxLevel     UMETA(DisplayName = "Already Max Level"),
      InsufficientMaterials UMETA(DisplayName = "Insufficient Materials"),
      InsufficientGold    UMETA(DisplayName = "Insufficient Gold")
  };
  ```
- **MIRROR**: EVItemUseResult pattern (Phase 64, VEquipmentSlot.h has EVEquipmentSlot)
- **IMPORTS**: None (VTypes.h is self-contained)
- **GOTCHA**: Append to end of VTypes.h in a clearly labeled Phase 77 section; do NOT disturb existing Phase 68/69/70/72/73/74 blocks
- **VALIDATE**: No duplicate enum names

### Task 3: VArmorData.h — DataAsset for armor/accessory stats
- **ACTION**: Create header-only `UVArmorData` DataAsset
- **IMPLEMENT**: Fields matching UVWeaponData pattern:
  - `FName ItemID` — must match a `UVItemData` entry with `EVItemType::Equipment`
  - `FText DisplayName`, `FText Description`
  - `float DEFBonus = 0.0f`, `float RESBonus = 0.0f`, `float SPDBonus = 0.0f` (clamp ≥ 0)
  - `int32 RequiredLevel = 1` (clamp 1–50)
  - `int32 GoldValue = 0`
  - `TObjectPtr<UTexture2D> HUDIcon` (null → Blueprint fallback)
  - `FLinearColor RarityColor = FLinearColor::White`
  - `TObjectPtr<UParticleSystem> EquipParticleSystem` (null = no effect)
  - `EVEquipmentSlot ValidSlot = EVEquipmentSlot::Armor` — tells the equip widget which slot this targets; Accessory items set this to Accessory
- **MIRROR**: UVWeaponData.h structure — identical UCLASS/UPROPERTY/Category patterns; `#include "Items/VEquipmentSlot.h"` for EVEquipmentSlot
- **IMPORTS**: `CoreMinimal.h`, `Engine/DataAsset.h`, `Items/VEquipmentSlot.h`, `VArmorData.generated.h`
- **GOTCHA**: Do NOT extend UVItemData — VArmorData is a separate asset class. The `ItemID` field is a cross-reference link, not inheritance. This mirrors how VWeaponData and VItemData are separate.
- **VALIDATE**: File compiles; `VGAME_API` macro present; `GENERATED_BODY()` present

### Task 4: VEquipmentComponent — add VArmorData support
- **ACTION**: Extend `UVEquipmentComponent` with armor-slot storage and live stat bonuses
- **IMPLEMENT** in `.h`:
  ```cpp
  // Phase 77 — VArmorData support
  #include "Items/VArmorData.h"  // Add to includes

  // New equip method
  UFUNCTION(BlueprintCallable, Category = "Equipment")
  bool EquipArmor(UVArmorData* ArmorData, EVEquipmentSlot Slot);

  // New query
  UFUNCTION(BlueprintPure, Category = "Equipment")
  UVArmorData* GetEquippedArmor(EVEquipmentSlot Slot) const;

  // Private storage — parallel to the weapon storage pattern
  UPROPERTY()
  TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData;
  // Key = static_cast<uint8>(EVEquipmentSlot); only Armor/Accessory keys
  ```
- **IMPLEMENT** in `.cpp`:
  - `EquipArmor()`: validate slot is Armor or Accessory (not weapon slots — log error + return false); run same pipeline as `Equip()`: old armor back to inventory via `AddItem(OldArmor->ItemID, 1)`, store new, call TriggerStatRecalculation, broadcast OnEquipmentChanged
  - `GetEquippedArmor()`: find by `static_cast<uint8>(Slot)`, return TObjectPtr or nullptr
  - `GetAggregateStatBonuses()` — **complete the stubs**:
    ```cpp
    // Aggregate armor bonuses
    if (UVArmorData* Armor = GetEquippedArmor(EVEquipmentSlot::Armor))
    {
        Bonuses.DEFBonus += Armor->DEFBonus;
        Bonuses.RESBonus += Armor->RESBonus;
        Bonuses.SPDBonus += Armor->SPDBonus;
    }
    // Accessory: no stat bonuses in Phase 77 (VAccessoryData is future)
    ```
  - Enhancement bonus addition (called from here after Task 5 is written):
    ```cpp
    // Add enhancement system bonuses
    if (UVEquipmentEnhancementSystem* ES = GetGameInstance()->GetSubsystem<UVEquipmentEnhancementSystem>())
    {
        Bonuses.ATKBonus += ES->GetWeaponEnhancementBonus(GetEquippedWeapon(EVEquipmentSlot::PrimaryWeapon));
        Bonuses.ATKBonus += ES->GetWeaponEnhancementBonus(GetEquippedWeapon(EVEquipmentSlot::SecondaryWeapon));
        Bonuses.DEFBonus += ES->GetArmorEnhancementBonus(GetEquippedArmor(EVEquipmentSlot::Armor));
        Bonuses.RESBonus += ES->GetArmorRESEnhancementBonus(GetEquippedArmor(EVEquipmentSlot::Armor));
    }
    ```
- **MIRROR**: Existing `EquipWeapon()` pipeline exactly; EquipArmor steps in same order: guard → return old → store new → stat recalc → broadcast
- **IMPORTS**: `#include "Items/VArmorData.h"` in .cpp; `#include "Items/VEquipmentEnhancementSystem.h"` in .cpp (not .h to avoid circular dependency)
- **GOTCHA**: `GetEquippedWeapon()` in VEquipmentComponent takes `EVEquipmentSlot` — check the existing implementation for the exact slot-to-index mapping. The new `GetEquippedArmor()` uses the same TMap<uint8, TObjectPtr<>> pattern used for EquippedArmorData.
- **VALIDATE**: `GetAggregateStatBonuses()` now returns non-zero DEFBonus when a VArmorData asset is equipped

### Task 5: VEquipmentEnhancementSystem — enhancement subsystem
- **ACTION**: Create UVEquipmentEnhancementSystem (UGameInstanceSubsystem)
- **IMPLEMENT** `.h`:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "Items/VWeaponData.h"
  #include "Items/VArmorData.h"
  #include "VTypes.h"  // EVEnhancementResult
  #include "VEquipmentEnhancementSystem.generated.h"

  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnhancementApplied,
      FName, AssetFName, int32, NewLevel);

  UCLASS()
  class VGAME_API UVEquipmentEnhancementSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;

      // Queries
      UFUNCTION(BlueprintPure, Category = "Enhancement")
      int32 GetEnhancementLevel(FName AssetFName) const;

      UFUNCTION(BlueprintPure, Category = "Enhancement")
      int32 GetEnhancementMaterialCost(int32 CurrentLevel) const;

      UFUNCTION(BlueprintPure, Category = "Enhancement")
      int32 GetEnhancementGoldCost(int32 CurrentLevel) const;

      // Returns ATK bonus for a weapon from its enhancement level
      UFUNCTION(BlueprintPure, Category = "Enhancement")
      float GetWeaponEnhancementBonus(UVWeaponData* Weapon) const;

      // Returns DEF bonus for armor from its enhancement level
      UFUNCTION(BlueprintPure, Category = "Enhancement")
      float GetArmorEnhancementBonus(UVArmorData* Armor) const;

      // Returns RES bonus for armor from its enhancement level
      UFUNCTION(BlueprintPure, Category = "Enhancement")
      float GetArmorRESEnhancementBonus(UVArmorData* Armor) const;

      UFUNCTION(BlueprintPure, Category = "Enhancement")
      bool CanEnhanceWeapon(UVWeaponData* Weapon, UVInventoryComponent* Inventory) const;

      UFUNCTION(BlueprintPure, Category = "Enhancement")
      bool CanEnhanceArmor(UVArmorData* Armor, UVInventoryComponent* Inventory) const;

      // Enhancement attempts
      UFUNCTION(BlueprintCallable, Category = "Enhancement")
      EVEnhancementResult TryEnhanceWeapon(UVWeaponData* Weapon, UVInventoryComponent* Inventory);

      UFUNCTION(BlueprintCallable, Category = "Enhancement")
      EVEnhancementResult TryEnhanceArmor(UVArmorData* Armor, UVInventoryComponent* Inventory);

      // Save/load
      UFUNCTION(BlueprintCallable, Category = "Enhancement")
      void SaveToSaveData(TMap<FName, int32>& OutEnhancementLevels) const;

      UFUNCTION(BlueprintCallable, Category = "Enhancement")
      void RestoreFromSaveData(const TMap<FName, int32>& SavedLevels);

      UPROPERTY(BlueprintAssignable, Category = "Enhancement")
      FOnEnhancementApplied OnEnhancementApplied;

  private:
      // Key = GetFName() on the DataAsset (e.g. "DA_Weapon_SilverLongsword")
      UPROPERTY()
      TMap<FName, int32> EnhancementLevels;

      // Enhancement material ItemID — must exist in VAllItemsData.h
      // Weapon sharpening: "WhetstoneFragment"
      // Armor reinforcement: "ReinforcementKit"
      // These are consumed from player inventory by TryEnhance*()
      static constexpr const TCHAR* WeaponMaterialID = TEXT("WhetstoneFragment");
      static constexpr const TCHAR* ArmorMaterialID  = TEXT("ReinforcementKit");

      EVEnhancementResult TryEnhance(FName AssetFName, bool bIsWeapon, UVInventoryComponent* Inventory);
      bool CanEnhance(FName AssetFName, UVInventoryComponent* Inventory) const;
  };
  ```
- **IMPLEMENT** `.cpp`:
  - `Initialize()`: clears EnhancementLevels (VSaveManager restores on load)
  - `GetEnhancementLevel(FName)`: `EnhancementLevels.FindRef(AssetFName)` — returns 0 if not found
  - `GetEnhancementMaterialCost(CurrentLevel)`: `EnhancementMaterialCostBase + (CurrentLevel * EnhancementMaterialCostPerLevel)`
  - `GetEnhancementGoldCost(CurrentLevel)`: `EnhancementGoldFeeBase + (CurrentLevel * EnhancementGoldFeePerLevel)`
  - `GetWeaponEnhancementBonus(Weapon)`: null guard → `GetEnhancementLevel(Weapon->GetFName()) * EnhancementWeaponATKPerLevel`
  - `GetArmorEnhancementBonus(Armor)`: null guard → `GetEnhancementLevel(Armor->GetFName()) * EnhancementArmorDEFPerLevel`
  - `GetArmorRESEnhancementBonus(Armor)`: null guard → `GetEnhancementLevel(Armor->GetFName()) * EnhancementArmorRESPerLevel`
  - `CanEnhance(FName, Inventory)`:
    1. `GetEnhancementLevel(AssetFName) >= EnhancementMaxLevel` → false
    2. `!Inventory->HasItem(MaterialID, MaterialCost)` → false
    3. `!Inventory->HasGold(GoldCost)` → false
    4. return true
  - `TryEnhance(FName, bIsWeapon, Inventory)`:
    1. Run CanEnhance checks → return appropriate EVEnhancementResult
    2. `Inventory->RemoveItem(MaterialID, MaterialCost)` + `Inventory->SpendGold(GoldCost)`
    3. `EnhancementLevels.FindOrAdd(AssetFName)++`
    4. Broadcast OnEnhancementApplied
    5. return EVEnhancementResult::Success
  - `SaveToSaveData(OutMap)`: `OutMap = EnhancementLevels`
  - `RestoreFromSaveData(Saved)`: `EnhancementLevels = Saved` — no delegate broadcast
- **MIRROR**: UVCraftingSystem::TryCraft() validate-then-consume pattern; UVCraftingSystem::RestoreFromSaveData() direct-assign pattern
- **IMPORTS**: `#include "Items/VInventoryComponent.h"`, `#include "Items/VWeaponData.h"`, `#include "Items/VArmorData.h"`, `#include "VGameConstants.h"`, `#include "VTypes.h"`
- **GOTCHA**: `DataAsset->GetFName()` returns the asset object name (e.g. `DA_Weapon_SilverLongsword`) — this is stable as long as the asset isn't renamed in the Content Browser. Warn designers in a comment that renaming DataAssets will lose enhancement progress for that specific asset.
- **VALIDATE**: Enhancement levels persist across equip/unequip (they're keyed by asset name, not slot)

### Task 6: VValdruunSaveGame.h — save enhancement levels
- **ACTION**: Add `TMap<FName, int32> WeaponEnhancementLevels` to `FVProtagonistSaveData`
- **IMPLEMENT**:
  ```cpp
  // Phase 77 — Equipment Enhancement save data
  // Keyed by DataAsset FName (e.g. "DA_Weapon_SilverLongsword")
  // Managed by UVEquipmentEnhancementSystem
  UPROPERTY()
  TMap<FName, int32> EquipmentEnhancementLevels;
  ```
- **MIRROR**: Existing Phase 71 HotbarData addition — append as a new UPROPERTY inside the existing struct
- **IMPORTS**: None (TMap<FName, int32> uses only built-in types)
- **GOTCHA**: This is on FVProtagonistSaveData, NOT on FVInventorySaveData or UVValdruunSaveGame directly. Enhancement is protagonist-scoped (Phase 77 does not enhance companion equipment).
- **VALIDATE**: struct compiles; VSaveManager callers must add `SaveToSaveData(ProtagonistSave.EquipmentEnhancementLevels)` and `RestoreFromSaveData(ProtagonistSave.EquipmentEnhancementLevels)` in Blueprint

### Task 7: VEquipmentWidget — fix BuildItemComparisonRows()
- **ACTION**: Update `VEquipmentWidget.cpp` to populate armor stat comparison using VArmorData
- **IMPLEMENT** in `BuildItemComparisonRows()`:
  ```cpp
  // Previously: always returns empty array (Phase 58 stub comment)
  // Phase 77: resolve hovered UVItemData to a UVArmorData via ItemID match
  // NOTE: DataAsset lookup requires Blueprint delegation per the Phase 58 pattern.
  // C++ cannot safely look up DataAssets from a static context at runtime.
  // This method fires OnItemComparisonRowsReady with empty Rows and
  // OnArmorHovered(ItemID) so Blueprint can resolve VArmorData and
  // call back via NotifyArmorHoveredWithData(UVArmorData*).
  ```
  Add a new method to `VEquipmentWidget.h`:
  ```cpp
  // Phase 77 — Blueprint calls this after resolving the hovered VArmorData
  UFUNCTION(BlueprintCallable, Category = "Equipment")
  void NotifyArmorHoveredWithData(UVArmorData* ArmorData);
  ```
  And a new BIE:
  ```cpp
  // Phase 77 — fires when the hovered item may be armor; Blueprint resolves
  UFUNCTION(BlueprintImplementableEvent, Category = "Equipment")
  void OnArmorHovered(FName ItemID);
  ```
  In `NotifyArmorHoveredWithData()`:
  ```cpp
  void UVEquipmentWidget::NotifyArmorHoveredWithData(UVArmorData* ArmorData)
  {
      if (!ArmorData || !CachedEquipmentComponent) return;
      TArray<FVStatComparisonRow> Rows;
      UVArmorData* Current = CachedEquipmentComponent->GetEquippedArmor(EVEquipmentSlot::Armor);

      // DEF comparison
      float CurrentDEF = Current ? Current->DEFBonus : 0.0f;
      float NewDEF = ArmorData->DEFBonus;
      if (FMath::Abs(NewDEF - CurrentDEF) > ValdruunConstants::EquipmentStatDeltaThreshold)
      {
          FVStatComparisonRow Row;
          Row.StatLabel = NSLOCTEXT("VEquipment", "DEF", "DEF");
          Row.CurrentValue = CurrentDEF;
          Row.NewValue = NewDEF;
          Row.Delta = NewDEF - CurrentDEF;
          Row.DeltaColor = Row.Delta >= 0.0f
              ? FLinearColor(0.2f, 0.9f, 0.2f, 1.0f)
              : FLinearColor(0.9f, 0.2f, 0.2f, 1.0f);
          Rows.Add(Row);
      }
      // RES comparison — same pattern as DEF
      // SPD comparison — same pattern
      OnStatComparisonReady(Rows);
  }
  ```
- **MIRROR**: `BuildWeaponComparisonRows()` delta-check pattern; `FVStatComparisonRow` color constants from Phase 58
- **IMPORTS**: `#include "Items/VArmorData.h"` in VEquipmentWidget.cpp
- **GOTCHA**: Do NOT change `BuildItemComparisonRows()` to take a VArmorData param — that would break existing Blueprint callers. The `OnArmorHovered(ItemID)` → Blueprint resolve → `NotifyArmorHoveredWithData()` roundtrip is the same delegation pattern used by `BuildFilteredInventory()` in Phase 58.
- **VALIDATE**: Armor hover in equipment widget shows DEF/RES/SPD delta rows

### Task 8: VCraftingWidget — full crafting screen widget
- **ACTION**: Create `UVCraftingWidget` (Abstract UUserWidget)
- **IMPLEMENT** `.h`:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "Items/VCraftingSystem.h"   // EVCraftingDiscipline, UVRecipeData
  #include "Items/VArmorData.h"
  #include "Items/VWeaponData.h"
  #include "VTypes.h"                  // EVEnhancementResult
  #include "VCraftingWidget.generated.h"

  /** Display data for one recipe row in the recipe list panel. */
  USTRUCT(BlueprintType)
  struct FVRecipeDisplayData
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName RecipeID;
      UPROPERTY(BlueprintReadOnly) FText RecipeName;
      UPROPERTY(BlueprintReadOnly) FText Description;
      UPROPERTY(BlueprintReadOnly) EVCraftingDiscipline Discipline;
      UPROPERTY(BlueprintReadOnly) int32 RequiredDisciplineLevel = 1;
      UPROPERTY(BlueprintReadOnly) TArray<FVIngredientDisplayRow> Ingredients;
      UPROPERTY(BlueprintReadOnly) FText OutputItemDisplayName;
      UPROPERTY(BlueprintReadOnly) int32 OutputCount = 1;
      UPROPERTY(BlueprintReadOnly) int32 CraftingFeeGold = 0;
      UPROPERTY(BlueprintReadOnly) bool bRequiresCraftingStation = false;
      UPROPERTY(BlueprintReadOnly) bool bCanCraftNow = false;  // Pre-computed for row tint
  };

  /** One ingredient row in the recipe detail panel. */
  USTRUCT(BlueprintType)
  struct FVIngredientDisplayRow
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName ItemID;
      UPROPERTY(BlueprintReadOnly) FText DisplayName;  // Blueprint resolves via VDataRegistry
      UPROPERTY(BlueprintReadOnly) int32 RequiredCount = 1;
      UPROPERTY(BlueprintReadOnly) int32 HeldCount = 0;     // From VInventoryComponent
      UPROPERTY(BlueprintReadOnly) bool bHasEnough = false;
      // Row color: green if bHasEnough, red if not — Blueprint decides exact colors
  };

  /** Enhancement panel data for one upgrade step. */
  USTRUCT(BlueprintType)
  struct FVEnhancementDisplayData
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName AssetFName;
      UPROPERTY(BlueprintReadOnly) FText ItemDisplayName;
      UPROPERTY(BlueprintReadOnly) int32 CurrentLevel = 0;
      UPROPERTY(BlueprintReadOnly) int32 MaxLevel = 5;
      UPROPERTY(BlueprintReadOnly) int32 MaterialCost = 0;
      UPROPERTY(BlueprintReadOnly) FName MaterialItemID;   // "WhetstoneFragment" or "ReinforcementKit"
      UPROPERTY(BlueprintReadOnly) int32 HeldMaterialCount = 0;
      UPROPERTY(BlueprintReadOnly) int32 GoldCost = 0;
      UPROPERTY(BlueprintReadOnly) int32 HeldGold = 0;
      UPROPERTY(BlueprintReadOnly) bool bCanEnhance = false;
      UPROPERTY(BlueprintReadOnly) bool bIsAlreadyMaxLevel = false;
  };

  UCLASS(Abstract)
  class VGAME_API UVCraftingWidget : public UUserWidget
  {
      GENERATED_BODY()
  public:
      // ── Open / Close ──────────────────────────────────────────────────────
      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void OpenCrafting(ACharacter* Character, bool bAtCraftingStation = true);

      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void CloseCrafting();

      // ── Crafting Tab ──────────────────────────────────────────────────────
      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void SwitchDisciplineTab(EVCraftingDiscipline Discipline);

      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void NotifyRecipeSelected(FName RecipeID);

      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void NotifyCraftPressed();

      // ── Enhancement Tab ───────────────────────────────────────────────────
      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void OpenEnhancementTab();

      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void NotifyEnhanceWeaponPressed(EVEquipmentSlot WeaponSlot);

      UFUNCTION(BlueprintCallable, Category = "Crafting")
      void NotifyEnhanceArmorPressed();

      // ── BlueprintImplementableEvents ──────────────────────────────────────
      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnCraftingOpened(EVCraftingDiscipline DefaultDiscipline, bool bAtStation);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnRecipeListReady(const TArray<FVRecipeDisplayData>& Recipes, int32 DisciplineLevel);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnRecipeSelected(const FVRecipeDisplayData& RecipeData);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnCraftSucceeded(FName RecipeID, int32 OutputCount);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnCraftFailed(FName RecipeID);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnEnhancementPanelReady(const FVEnhancementDisplayData& WeaponSlot1,
                                    const FVEnhancementDisplayData& WeaponSlot2,
                                    const FVEnhancementDisplayData& ArmorSlot);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnEnhancementApplied(const FVEnhancementDisplayData& UpdatedSlot, EVEnhancementResult Result);

      UFUNCTION(BlueprintImplementableEvent, Category = "Crafting")
      void OnCraftingClosed();

  private:
      // ── Cached refs ───────────────────────────────────────────────────────
      UPROPERTY()
      TObjectPtr<UVInventoryComponent> CachedInventory;
      UPROPERTY()
      TObjectPtr<UVEquipmentComponent> CachedEquipment;
      UPROPERTY()
      TObjectPtr<UVCraftingSystem> CachedCraftingSystem;
      UPROPERTY()
      TObjectPtr<UVEquipmentEnhancementSystem> CachedEnhancementSystem;

      EVCraftingDiscipline ActiveDiscipline = EVCraftingDiscipline::Blacksmithing;
      FName ActiveRecipeID = NAME_None;
      bool bAtCraftingStation = false;
      bool bIsOpen = false;

      // ── Helpers ───────────────────────────────────────────────────────────
      FVRecipeDisplayData BuildRecipeDisplayData(UVRecipeData* Recipe) const;
      FVIngredientDisplayRow BuildIngredientRow(const FVCraftingIngredient& Ingredient) const;
      FVEnhancementDisplayData BuildWeaponEnhancementData(EVEquipmentSlot Slot) const;
      FVEnhancementDisplayData BuildArmorEnhancementData() const;
      void RefreshEnhancementPanel();
  };
  ```
- **IMPLEMENT** `.cpp`:
  - `OpenCrafting(Character, bAtStation)`: guard bIsOpen; find `UVInventoryComponent` via `FindComponentByClass<>()` on Character; cache all four subsystems; set `bAtCraftingStation`; fire `OnCraftingOpened(Blacksmithing, bAtStation)`; call `SwitchDisciplineTab(Blacksmithing)`
  - `SwitchDisciplineTab(Discipline)`: set `ActiveDiscipline`; call `GetKnownRecipes(Discipline)` on CachedCraftingSystem; map to `TArray<FVRecipeDisplayData>` via `BuildRecipeDisplayData()`; call `CanCraft(Recipe->RecipeID, CachedInventory)` for each to set `bCanCraftNow`; fire `OnRecipeListReady(Recipes, DisciplineLevel)`
  - `NotifyRecipeSelected(RecipeID)`: find recipe in cached list; build `FVRecipeDisplayData`; fire `OnRecipeSelected(Data)`
  - `NotifyCraftPressed()`: guard `ActiveRecipeID == NAME_None`; guard `!bAtCraftingStation` for station-required recipes (fire `OnCraftFailed`); call `TryCraft(ActiveRecipeID, CachedInventory)`; on true: fire `OnCraftSucceeded`; refresh recipe list (ingredient counts changed); on false: fire `OnCraftFailed`
  - `BuildIngredientRow(Ingredient)`: reads `CachedInventory->GetItemCount(Ingredient.ItemID)` for HeldCount; sets bHasEnough; NOTE: DisplayName is left as `FText::FromName(Ingredient.ItemID)` — Blueprint must resolve the display name via VDataRegistry
  - `NotifyEnhanceWeaponPressed(Slot)`: call `TryEnhanceWeapon(WeaponData, CachedInventory)`; fire `OnEnhancementApplied(BuildWeaponEnhancementData(Slot), Result)`; call `RefreshEnhancementPanel()`
  - `NotifyEnhanceArmorPressed()`: call `TryEnhanceArmor(ArmorData, CachedInventory)`; fire `OnEnhancementApplied(BuildArmorEnhancementData(), Result)`; call `RefreshEnhancementPanel()`
  - `RefreshEnhancementPanel()`: build all three FVEnhancementDisplayData structs; fire `OnEnhancementPanelReady(...)`. Weapon slot 2 data uses `IsSlotLocked(SecondaryWeapon)` — if locked, sets bIsAlreadyMaxLevel=false and bCanEnhance=false with a DisplayName note "Slot locked (Level 5)"
  - `CloseCrafting()`: guard bIsOpen; clear cached refs; fire OnCraftingClosed; bIsOpen=false
- **MIRROR**: VEquipmentWidget::OpenForCharacter() cache pattern; VEquipmentWidget::Close() clear pattern; BIE-only visual logic (no Blueprint UMG calls from C++)
- **IMPORTS**: `"Items/VCraftingSystem.h"`, `"Items/VInventoryComponent.h"`, `"Items/VEquipmentComponent.h"`, `"Items/VEquipmentEnhancementSystem.h"`, `"Items/VArmorData.h"`, `"Items/VWeaponData.h"`, `"VGameConstants.h"`
- **GOTCHA**: `EVCraftingDiscipline` is defined in `VCraftingSystem.h`, not `VTypes.h` — this header is required even though it's not a VTypes enum. This is the one exception to the usual "include VTypes.h for enums" pattern.
- **GOTCHA**: `BuildIngredientRow()` intentionally leaves `DisplayName = FText::FromName(ItemID)` as a fallback. Blueprint `OnRecipeSelected` resolves human-readable names via `VDataRegistry::GetItem(ItemID)->DisplayName`. Document this delegation clearly in the comment.
- **VALIDATE**: Widget opens with recipe list populated; CraftPressed triggers TryCraft; enhancement panel shows correct costs

---

## Testing Strategy

### Unit Tests
| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| VArmorData DEF bonus | Armor with DEFBonus=10 equipped | GetAggregateStatBonuses().DEFBonus == 10 | No |
| VArmorData unequipped | No armor in slot | GetAggregateStatBonuses().DEFBonus == 0 | No |
| Enhancement level 0 → 1 | HasItem(WhetstoneFragment, 3) + HasGold(50) | Level becomes 1, ATK bonus += 3.0 | No |
| Enhancement insufficient materials | HasItem(WhetstoneFragment, 1) only | Returns InsufficientMaterials | Yes |
| Enhancement at max level | Asset already at level 5 | Returns AlreadyMaxLevel | Yes |
| Enhancement restore from save | EnhancementLevels restored | GetWeaponEnhancementBonus() returns correct value | No |
| VCraftingWidget open with empty recipes | Player knows 0 recipes | OnRecipeListReady fires with empty array | Yes |
| Craft at station required | bAtCraftingStation=false, recipe bRequiresCraftingStation=true | OnCraftFailed fires | Yes |

### Edge Cases Checklist
- [ ] Weapon DataAsset renamed in Content Browser (enhancement level lost — warn in doc)
- [ ] Armor slot empty when enhancement panel opened (weapon-only mode, armor slot marked IsAlreadyMaxLevel=false, bCanEnhance=false)
- [ ] EquipArmor called with weapon slot (EVEquipmentSlot::PrimaryWeapon) — log error, return false
- [ ] TryCraft called for recipe requiring station when bAtCraftingStation=false
- [ ] Enhancement system called before VInventoryComponent is initialized
- [ ] Enhancement save data loaded before VEquipmentEnhancementSystem Initialize()

---

## Validation Commands

### Static Analysis
```bash
# No standalone build — this is a UE5 module. Validate via UnrealBuildTool:
cd /home/brenden/Documents/ValdruunTheWakingContinent/valdruun/Valdruun
# Check for include errors by running UBT header-only check:
# (run from within UE5 editor Build menu or via terminal if UBT is on PATH)
```
EXPECT: Zero compile errors in VArmorData.h, VEquipmentEnhancementSystem.h/.cpp, VCraftingWidget.h/.cpp

### Manual Validation
- [ ] VArmorData DataAsset can be created in UE5 Content Browser
- [ ] VEquipmentComponent::GetAggregateStatBonuses() returns non-zero DEFBonus with a VArmorData assigned and equipped
- [ ] VEquipmentEnhancementSystem subsystem initializes automatically (GameInstanceSubsystem auto-registers)
- [ ] VCraftingWidget can be added to a viewport in a test level without crashing
- [ ] Enhancement levels survive save/load cycle (verify via VSaveManager hookup in Blueprint)

---

## Acceptance Criteria
- [ ] All tasks completed
- [ ] VArmorData.h compiles with VGAME_API, UCLASS, GENERATED_BODY
- [ ] VEquipmentComponent::GetAggregateStatBonuses() populates DEFBonus, RESBonus, SPDBonus
- [ ] VStatRecalculationSystem Stage 2 includes armor bonuses (via GetAggregateStatBonuses — already reads this)
- [ ] VEquipmentWidget::BuildItemComparisonRows() now populates via NotifyArmorHoveredWithData()
- [ ] VEquipmentEnhancementSystem tracks levels by DataAsset FName, persists in save data
- [ ] VCraftingWidget fires all 8 BIEs; no Blueprint UMG calls from C++
- [ ] VValdruunSaveGame.FVProtagonistSaveData has EquipmentEnhancementLevels field

## Completion Checklist
- [ ] No magic numbers — all values reference ValdruunConstants namespace
- [ ] Every function has a comment explaining what it does and why
- [ ] No silent failures — all error paths log via UE_LOG(LogTemp, Warning, ...)
- [ ] VCraftingWidget cached refs are TObjectPtr (not raw pointers)
- [ ] Enhancement system uses DataAsset FName as key (documented limitation about rename sensitivity)
- [ ] EquipArmor() follows same 6-step pipeline order as EquipWeapon()
- [ ] BuildItemComparisonRows() delegation boundary documented in header comment

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VInventoryComponent not on Character passed to OpenCrafting | Medium | Null ref crash | `FindComponentByClass<>()` returns null → log warning + return early |
| VArmorData ItemID doesn't match VItemData entry | Low | Silent mismatch | Document in asset creation guide; VArmorData displays in equipment widget regardless |
| DataAsset FName changes break enhancement levels | Low | Save data loss | Cannot fix in C++; warn designers in header comment; treat as a content pipeline rule |
| Phase 58's EquipArmor via Equip(UVItemData*) co-exists with new EquipArmor(UVArmorData*) | Medium | Two equip paths confuse Blueprint | Mark old `Equip(UVItemData*, EVEquipmentSlot)` as deprecated for Armor slot in Phase 77 comment; Blueprint should migrate to EquipArmor() |

## Notes
- **VAllItemsData.h hookup**: Add `"WhetstoneFragment"` and `"ReinforcementKit"` to the VItemIDs/VItemDefs namespace in VAllItemsData.h. These are crafting material items with `EVItemType::Material`, `bIsCraftingIngredient=true`. Brenden fills in display names and values in the editor.
- **VSaveManager hookup**: Blueprint VSaveManager must call `EnhancementSystem->SaveToSaveData(ProtagonistSave.EquipmentEnhancementLevels)` on save and `RestoreFromSaveData(...)` on load. Document in the Blueprint setup section of the phase notes.
- **VStatRecalculationSystem**: No changes needed in Phase 77 — Stage 2 already calls `GetAggregateStatBonuses()`, which now populates DEF/RES/SPD. The pipeline is already wired; we're feeding it live data.
- **VInnInteractable**: Blueprint opens VCraftingWidget from the inn bench interact event. Pass `bAtCraftingStation=true`. No C++ changes to VInnInteractable needed.
- **FVIngredientDisplayRow placement**: Defined in VCraftingWidget.h (not a separate header) because it's exclusively used by VCraftingWidget and its Blueprint child. Full include of VCraftingSystem.h is required in VCraftingWidget.h for the EVCraftingDiscipline type.
```

## IMPORTANT — Blueprint Setup for Phase 77

1. **VArmorData**: Create `DA_Armor_<Name>` DataAssets in `Content/Data/Items/Armor/`. Set ItemID matching an existing VItemData entry (EVItemType::Equipment). Assign DEFBonus, RESBonus, SPDBonus per armor tier.
2. **VEquipmentEnhancementSystem**: Auto-registers as GameInstanceSubsystem. Create `BP_VEquipmentEnhancementSystem` only if you need to override behavior. VSaveManager must call `SaveToSaveData` / `RestoreFromSaveData` with `ProtagonistSave.EquipmentEnhancementLevels`.
3. **VCraftingWidget**: Create `BP_VCraftingWidget` (child of Abstract UVCraftingWidget, ZOrder CraftingWidgetZOrder=55). Wire three discipline tab buttons to `SwitchDisciplineTab()`. Implement `OnRecipeListReady` to populate the recipe scroll box (resolve display names from VDataRegistry). Implement `OnRecipeSelected` to show the detail panel. Implement `OnCraftSucceeded/OnCraftFailed` for visual feedback. Wire craft button to `NotifyCraftPressed()`. Implement `OnEnhancementPanelReady` to populate the three enhancement slot widgets. Wire enhance buttons to `NotifyEnhanceWeaponPressed(Slot)` and `NotifyEnhanceArmorPressed()`. Implement `OnEnhancementApplied` to flash the result and refresh displayed costs.
4. **VEquipmentWidget armor hover**: Blueprint `NotifyItemHovered()` handler — when hovering an item in the Armor slot, call `OnArmorHovered(ItemID)` → resolve via VDataRegistry to `UVArmorData*` → call `NotifyArmorHoveredWithData(ArmorData)`.
5. **VAllItemsData.h**: Add WhetstoneFragment and ReinforcementKit item definitions to the VItemIDs/VItemDefs namespace. Mark `bIsCraftingIngredient=true` on both.
```
