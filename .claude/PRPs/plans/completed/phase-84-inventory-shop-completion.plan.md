# Plan: Phase 84 — Quest Journal, Narrative Log, Buyback, Stack Limits, Key Item Protection & Loot Comparison

## Summary
Phase 84 completes the inventory and shop systems with key-item protection, per-type stack limits, a shop buyback system, a full quest journal with narrative choices log, a companion quick status widget, a loot comparison panel, and guild quest expiry timers. All systems follow existing subsystem and widget patterns established in earlier phases.

## User Story
As a player, I want a full-featured quest journal, the ability to buy back recently sold items, protected key items that cannot be accidentally sold, and visual loot comparison overlays — so that inventory management feels safe and quest tracking feels comprehensive.

## Problem → Solution
Currently: no quest journal widget, no buyback tab, no key-item guards, no stack size enforcement, no loot comparison. → After: all of the above are fully wired, following the existing widget + subsystem patterns.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (lines 1867–1986)
- **PRD Phase**: Phase 84
- **Estimated Files**: 9 new files (6 UI widgets + 3 backend classes)

---

## UX Design

### Before
N/A — internal change (no widget existed)

### After
- Quest log in pause menu: Active / Completed / Failed tabs
- Pause menu → "Your Story": major decision log in chapter order
- Shop has a "Buyback" tab showing last 10 sold items
- Item hover in loot/shop shows side-by-side stat comparison
- Guild quest rows show in-game countdown timers

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Shop | Buy / Sell tabs | Buy / Sell / Buyback tabs | VShopWidget gets new tab |
| Pause menu | No quest journal | Active/Completed/Failed quest list | VQuestJournalWidget |
| Pause menu | No choices log | "Your Story" decision log | VNarrativeChoicesLogWidget |
| Loot/shop hover | No comparison | Side-by-side stat delta | VLootComparisonWidget |
| VInventoryComponent::AddItem | No stack cap | Enforces per-type limits | VStackLimitData + VInventoryProtectionSystem |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Valdruun/Source/VGame/Items/VInventoryComponent.h` | all | AddItem pipeline to extend |
| P0 (critical) | `Valdruun/Source/VGame/Items/VItemData.h` | all | bIsKeyItem, EVItemType |
| P0 (critical) | `Valdruun/Source/VGame/Economy/VShopWidget.h` | all | Pattern for new Buyback tab |
| P0 (critical) | `Valdruun/Source/VGame/Economy/VShopkeeperComponent.h` | all | BuyFromPlayer / OnItemSold delegates |
| P0 (critical) | `Valdruun/Source/VGame/Quests/VQuestManager.h` | all | Quest data access for journal |
| P0 (critical) | `Valdruun/Source/VGame/Quests/VQuestData.h` | all | FVQuestData, objective structure |
| P1 (important) | `Valdruun/Source/VGame/World/VTimeSubsystem.h` | all | In-game time for countdown |
| P1 (important) | `Valdruun/Source/VGame/UI/VEquipmentWidget.h` | all | Comparison row pattern (FVStatComparisonRow) |
| P1 (important) | `Valdruun/Source/VGame/Companions/VCompanionManager.h` | all | Active party for companion status |
| P1 (important) | `Valdruun/Source/VGame/Combat/VDownedStateSystem.h` | all | Downed state query |
| P2 (reference) | `Valdruun/Source/VGame/Economy/VGoldSinkSystem.h` | all | UGameInstanceSubsystem GOLD_SPEND_PATTERN |
| P2 (reference) | `Valdruun/Source/VGame/World/VPostBossWorldState.h` | all | Subsystem delegate + save pattern |

## External Documentation

| Topic | Source | Key Takeaway |
|---|---|---|
| N/A | N/A | Feature uses established internal patterns only |

---

## Patterns to Mirror

### UCLASS_SUBSYSTEM_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Economy/VGoldSinkSystem.h:1-20
// Delegates declared BEFORE UCLASS — UHT ordering requirement
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnBuybackItemRestored,
    FName, ItemID,
    int32, Quantity);

UCLASS()
class VGAME_API UVShopBuybackSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
```

### WIDGET_ABSTRACT_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VQuestTrackerWidget.h:1-10
// All widgets use UCLASS(Abstract) + NativeConstruct/NativeDestruct
UCLASS(Abstract)
class VGAME_API UVQuestJournalWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
```

### BIE_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Economy/VShopWidget.h:326-330
// BlueprintImplementableEvents fire with all data upfront; Blueprint owns visuals
UFUNCTION(BlueprintImplementableEvent, Category = "Journal")
void OnJournalOpened(const TArray<FVQuestJournalEntry>& ActiveQuests);
```

### DELEGATE_HANDLER_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Economy/VShopWidget.h:482-506
// Private UFUNCTION() handlers bound in NativeConstruct, unbound in NativeDestruct
UFUNCTION()
void HandleItemSold(FName ItemID, int32 Quantity);
```

### TOBJECTPTR_CACHED_REF
```cpp
// SOURCE: Valdruun/Source/VGame/Economy/VShopWidget.h:429-443
// TObjectPtr for UPROPERTY owned refs; TWeakObjectPtr for non-owning character refs
UPROPERTY()
TObjectPtr<UVShopkeeperComponent> CachedShopComp;
UPROPERTY()
TObjectPtr<UVInventoryComponent> CachedPlayerInv;
```

### FIFO_CAP_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Combat/VCombatTextLog.h (ring buffer)
// Insert at 0, RemoveAt(Num-1) if over cap — same approach for buyback list
if (BuybackList.Num() >= BuybackListMaxSize) { BuybackList.RemoveAt(BuybackList.Num() - 1); }
BuybackList.Insert(NewEntry, 0);
```

### TIMER_SAFETY_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VLoreItemReaderWidget.h (NativeDestruct clears timer)
// Always clear FTimerHandle in NativeDestruct to prevent GC crash
virtual void NativeDestruct() override
{
    GetWorld()->GetTimerManager().ClearTimer(ExpiryCheckTimerHandle);
    Super::NativeDestruct();
}
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/Items/VInventoryProtectionSystem.h/.cpp` | CREATE | Key-item guards + stack limit enforcement |
| `Valdruun/Source/VGame/Items/VStackLimitData.h` | CREATE | UDataAsset defining per-EVItemType stack limits |
| `Valdruun/Source/VGame/Economy/VShopBuybackSystem.h/.cpp` | CREATE | UGameInstanceSubsystem tracking last-10-sold FIFO |
| `Valdruun/Source/VGame/UI/VQuestJournalWidget.h/.cpp` | CREATE | Full quest log (Active/Completed/Failed tabs) |
| `Valdruun/Source/VGame/UI/VQuestJournalEntryWidget.h/.cpp` | CREATE | Per-quest row with timer support |
| `Valdruun/Source/VGame/UI/VNarrativeChoicesLogWidget.h/.cpp` | CREATE | Pause → "Your Story" decision log |
| `Valdruun/Source/VGame/UI/VCompanionQuickStatusWidget.h/.cpp` | CREATE | Always-visible pause menu party status |
| `Valdruun/Source/VGame/UI/VLootComparisonWidget.h/.cpp` | CREATE | Hover stat delta side-by-side panel |
| `Valdruun/Source/VGame/UI/VGuildQuestTimerWidget.h/.cpp` | CREATE | In-game countdown for timed guild quests |
| `Valdruun/Source/VGame/Items/VInventoryComponent.h/.cpp` | UPDATE | Extend AddItem() to call VInventoryProtectionSystem |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Phase 84 constants block |
| `Valdruun/Source/VGame/VTypes.h` | UPDATE | Phase 84 enums block |
| `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | UPDATE | Buyback list per-shop serialization |

## NOT Building

- Actual VShopWidget Blueprint tab UI (Blueprint hookup only)
- Drag-and-drop functionality in the quest journal
- Quest compass or world-space objective markers
- VNotificationSystem (already exists from prior phases; we bind to it)

---

## Step-by-Step Tasks

### Task 1: VGameConstants.h — Phase 84 constants block
- **ACTION**: Open VGameConstants.h, find the Phase 83 block, append Phase 84 block after it
- **IMPLEMENT**:
  ```cpp
  // ── Phase 84 ──────────────────────────────────────────────────────────
  // Stack limits
  static constexpr int32 StackLimitConsumable          = 99;
  static constexpr int32 StackLimitCraftingMaterial     = 99;
  static constexpr int32 StackLimitKeyItem              = 1;
  static constexpr int32 StackLimitEquipment            = 1;
  static constexpr int32 StackLimitNullAnchorFragment   = 9;
  static constexpr int32 StackLimitResonanceDisc        = 12;
  static constexpr int32 StackLimitMemoryStone          = 31;
  // Buyback
  static constexpr int32 BuybackListMaxSize             = 10;
  // Widget Z-orders
  static constexpr int32 QuestJournalWidgetZOrder       = 60;
  static constexpr int32 NarrativeChoicesWidgetZOrder   = 60;
  static constexpr int32 CompanionQuickStatusWidgetZOrder = 30;
  static constexpr int32 LootComparisonWidgetZOrder     = 55;
  static constexpr int32 GuildQuestTimerWidgetZOrder    = 35;
  // Quest timers
  static constexpr float QuestExpiryCheckIntervalSeconds = 360.0f; // every in-game hour
  static constexpr float QuestExpiryWarning50Pct        = 0.50f;
  static constexpr float QuestExpiryWarning25Pct        = 0.25f;
  static constexpr float QuestExpiryWarning10Pct        = 0.10f;
  // Loot comparison
  static constexpr float LootComparisonHoverDelaySeconds = 0.3f;
  ```
- **MIRROR**: Existing constants block structure (no magic numbers comment rule)
- **GOTCHA**: Use `static constexpr` not `#define` — matches existing VGameConstants.h pattern
- **VALIDATE**: No compile error; grep confirms no magic number 99 appears in new files

### Task 2: VTypes.h — Phase 84 enums
- **ACTION**: Append Phase 84 block to VTypes.h
- **IMPLEMENT**:
  ```cpp
  // ── Phase 84 ──────────────────────────────────────────────────────────
  UENUM(BlueprintType)
  enum class EVQuestJournalTab : uint8
  {
      Active    UMETA(DisplayName = "Active"),
      Completed UMETA(DisplayName = "Completed"),
      Failed    UMETA(DisplayName = "Failed"),
  };

  UENUM(BlueprintType)
  enum class EVQuestSortFilter : uint8
  {
      None      UMETA(DisplayName = "No Filter"),
      ByCity    UMETA(DisplayName = "By City"),
      ByTier    UMETA(DisplayName = "By Tier"),
      ByType    UMETA(DisplayName = "By Type"),
  };
  ```
- **MIRROR**: Phase 83 enum block placement and UENUM/UMETA format
- **VALIDATE**: Compiles cleanly; Blueprint type picker shows new enums

### Task 3: VStackLimitData.h
- **ACTION**: CREATE header-only UDataAsset subclass
- **IMPLEMENT**:
  ```cpp
  // VStackLimitData.h — header-only UDataAsset for per-type stack limits.
  // Designed as a single shared asset DA_StackLimits; the subsystem
  // loads it at Initialize() time via EditDefaultsOnly assignment in Blueprint.
  UCLASS(BlueprintType)
  class VGAME_API UVStackLimitData : public UDataAsset
  {
      GENERATED_BODY()
  public:
      /** Max stack for EVItemType::Consumable items. Default StackLimitConsumable. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stack Limits")
      int32 ConsumableLimit = 99;

      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stack Limits")
      int32 CraftingMaterialLimit = 99;

      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stack Limits")
      int32 KeyItemLimit = 1;

      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stack Limits")
      int32 EquipmentLimit = 1;

      /** Per-ItemID overrides. Takes priority over type-level limits. */
      UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stack Limits")
      TMap<FName, int32> PerItemOverrides;

      /**
       * Returns the effective stack cap for the given item.
       * Checks PerItemOverrides first, then falls back to the ItemType limit.
       * Returns StackLimitConsumable (99) on unknown type.
       *
       * @param ItemID    The item to look up.
       * @param ItemType  EVItemType from the item's DataAsset.
       */
      UFUNCTION(BlueprintPure, Category = "Stack Limits")
      int32 GetLimitForItem(FName ItemID, EVItemType ItemType) const;
  };
  ```
- **MIRROR**: VTidestoneData.h / VZoneAmbientData.h header-only DataAsset pattern
- **GOTCHA**: PerItemOverrides requires exact ItemID string match — document in header
- **VALIDATE**: Can create `DA_StackLimits` asset in Unreal Editor

### Task 4: VInventoryProtectionSystem.h/.cpp
- **ACTION**: CREATE UGameInstanceSubsystem
- **IMPLEMENT** (header):
  ```cpp
  // Delegates before UCLASS — UHT ordering
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
      FVOnStackLimitReached, FName, ItemID, int32, AttemptedAdd);

  UCLASS()
  class VGAME_API UVInventoryProtectionSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      /**
       * Returns the stack cap for the given item.
       * Reads from CachedStackLimitData. Falls back to 99 if data not set.
       */
      UFUNCTION(BlueprintPure, Category = "Inventory Protection")
      int32 GetStackLimitForItem(FName ItemID, EVItemType ItemType) const;

      /**
       * Returns true if adding Count to the current stack would exceed the limit.
       * Blueprint calls this before showing the "Add to inventory" confirmation.
       */
      UFUNCTION(BlueprintPure, Category = "Inventory Protection")
      bool WouldExceedStackLimit(FName ItemID, EVItemType ItemType,
                                  int32 CurrentCount, int32 CountToAdd) const;

      /**
       * Returns true if the given ItemID is a key item that must never be sold
       * or discarded. Uses the hardcoded key item set plus bIsKeyItem flag.
       */
      UFUNCTION(BlueprintPure, Category = "Inventory Protection")
      bool IsProtectedKeyItem(FName ItemID) const;

      /**
       * Returns how many of the given item can be added without exceeding the cap.
       * Returns 0 if already at or over limit.
       */
      UFUNCTION(BlueprintPure, Category = "Inventory Protection")
      int32 GetAddableCount(FName ItemID, EVItemType ItemType, int32 CurrentCount,
                             int32 Requested) const;

      /** Assign the stack limit DataAsset from Blueprint subclass defaults. */
      UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Inventory Protection")
      TObjectPtr<UVStackLimitData> StackLimitData;

      /** Broadcast when an add attempt is capped. Blueprint shows notification. */
      UPROPERTY(BlueprintAssignable, Category = "Inventory Protection")
      FVOnStackLimitReached OnStackLimitReached;

  private:
      /** Hardcoded key item IDs (from GDD key item list). */
      static const TSet<FName> ProtectedItemIDs;
  };
  ```
- **IMPLEMENT** (.cpp key points):
  - `ProtectedItemIDs` static const initialised with all 12 IDs from phase spec:
    `"item_unveiled_sigil"`, `"item_resonance_disc"`, all 31 memory stone IDs via prefix check,
    `"item_vethran_key"`, `"item_soul_shell_fragment"`, `"item_null_anchor_fragment"`,
    `"item_fettlewick_card"`, `"item_kaels_ember"`, `"item_elder_brams_note"`,
    `"item_noxvael_dossier"`, `"item_veilbound_id_kit"`.
    Memory stones: prefix check `ItemID.ToString().StartsWith("item_memory_stone_")`.
  - `GetAddableCount`: `FMath::Max(0, GetStackLimitForItem(...) - CurrentCount)` then min with Requested
- **MIRROR**: VGoldSinkSystem GOLD_SPEND_PATTERN structure; VBossArenaSystem static const pattern
- **GOTCHA**: Memory Stone prefix check needs `ItemID.ToString()` — FName comparison is case-insensitive but `StartsWith` works correctly on FString
- **VALIDATE**: `IsProtectedKeyItem("item_kaels_ember")` returns true; `GetAddableCount(...)` returns 0 when CurrentCount >= limit

### Task 5: Update VInventoryComponent::AddItem
- **ACTION**: UPDATE AddItem() in VInventoryComponent.cpp to check protection system
- **IMPLEMENT**: At the top of AddItem(), before writing to ItemStacks:
  ```cpp
  // Phase 84: check stack limits via protection system
  UVInventoryProtectionSystem* ProtectionSys =
      GetWorld() ? GetWorld()->GetGameInstance()->GetSubsystem<UVInventoryProtectionSystem>() : nullptr;
  if (ProtectionSys && DataAsset)  // DataAsset resolved via VDataRegistry
  {
      const int32 Current = GetItemCount(ItemID);
      const int32 Addable = ProtectionSys->GetAddableCount(ItemID, DataAsset->ItemType,
                                                            Current, Count);
      if (Addable <= 0)
      {
          ProtectionSys->OnStackLimitReached.Broadcast(ItemID, Count);
          UE_LOG(LogTemp, Warning, TEXT("VInventoryComponent::AddItem — stack limit reached for %s"), *ItemID.ToString());
          return;
      }
      Count = Addable; // reduce to what fits
  }
  ```
- **GOTCHA**: DataAsset resolution via VDataRegistry requires WorldContext. If DataRegistry is null (early startup), skip the check gracefully and log a VeryVerbose message
- **VALIDATE**: Adding 100 Hearthvials when holding 90 caps at 99

### Task 6: VShopBuybackSystem.h/.cpp
- **ACTION**: CREATE UGameInstanceSubsystem
- **IMPLEMENT** (header key sections):
  ```cpp
  /** One entry in the buyback list for a shop session. */
  USTRUCT(BlueprintType)
  struct FVBuybackEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName ItemID;
      UPROPERTY(BlueprintReadOnly) int32 Quantity = 0;
      UPROPERTY(BlueprintReadOnly) int32 BuybackPrice = 0;    // 50% of base value
      UPROPERTY(BlueprintReadOnly) float SoldAtGameTime = 0.f; // VTimeSubsystem::GetTotalGameTimeSeconds
  };

  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
      FVOnBuybackItemRestored, FName, ItemID, int32, Quantity);

  UCLASS()
  class VGAME_API UVShopBuybackSystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      /** Called by VShopWidget::ConfirmSell; pushes to per-shop FIFO list. */
      UFUNCTION(BlueprintCallable, Category = "Buyback")
      void NotifyItemSold(FName ShopID, FName ItemID, int32 Quantity, int32 SellPrice);

      /** Returns the buyback list for the given shop (up to BuybackListMaxSize=10). */
      UFUNCTION(BlueprintPure, Category = "Buyback")
      TArray<FVBuybackEntry> GetBuybackList(FName ShopID) const;

      /** Attempt to buy back the entry at Index in the shop's list. */
      UFUNCTION(BlueprintCallable, Category = "Buyback")
      bool BuybackItem(FName ShopID, int32 EntryIndex,
                       UVInventoryComponent* PlayerInv, UVCurrencyManager* Currency);

      /** Clears all buyback lists (called on chapter transition). */
      UFUNCTION(BlueprintCallable, Category = "Buyback")
      void ClearAllLists();

      UPROPERTY(BlueprintAssignable, Category = "Buyback")
      FVOnBuybackItemRestored OnBuybackItemRestored;

  private:
      /** ShopID → buyback FIFO list. */
      UPROPERTY()
      TMap<FName, TArray<FVBuybackEntry>> BuybackLists;

      /** Binds to VGameEventDispatcher::OnChapterAnnounced → ClearAllLists(). */
      UFUNCTION()
      void HandleChapterAnnounced(int32 NewChapterIndex);
  };
  ```
- **MIRROR**: VGoldSinkSystem subsystem structure; FIFO_CAP_PATTERN for insert/cap
- **GOTCHA**: `BuybackItem` must check `bIsKeyItem` via `UVInventoryProtectionSystem::IsProtectedKeyItem` — key items should never appear in buyback (they can't be sold, so this is a safety net)
- **VALIDATE**: Selling 10 items across two shops; list caps at 10; chapter transition clears both

### Task 7: VQuestJournalWidget.h/.cpp + VQuestJournalEntryWidget.h/.cpp
- **ACTION**: CREATE two Abstract UUserWidget classes
- **IMPLEMENT** (VQuestJournalWidget key struct):
  ```cpp
  USTRUCT(BlueprintType)
  struct FVQuestJournalEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName QuestID;
      UPROPERTY(BlueprintReadOnly) FText DisplayName;
      UPROPERTY(BlueprintReadOnly) FText CurrentObjectiveText;
      UPROPERTY(BlueprintReadOnly) FText GuildCityOrigin;
      UPROPERTY(BlueprintReadOnly) FName QuestGiverNPCID;
      UPROPERTY(BlueprintReadOnly) int32 QuestTier = 0;      // 1–5
      UPROPERTY(BlueprintReadOnly) EVQuestType QuestType = EVQuestType::Sidequest;
      UPROPERTY(BlueprintReadOnly) bool bHasTimeLimit = false;
      UPROPERTY(BlueprintReadOnly) float TimeRemainingSeconds = 0.f; // in-game seconds
      UPROPERTY(BlueprintReadOnly) float TotalTimeLimitSeconds = 0.f;
      UPROPERTY(BlueprintReadOnly) FText OutcomeText;         // Completed/Failed only
      UPROPERTY(BlueprintReadOnly) FText RewardPreviewText;
  };
  ```
- **IMPLEMENT** (key methods):
  - `OpenJournal()` → reads all quest states from VQuestManager; fires `OnJournalOpened(ActiveEntries, CompletedEntries, FailedEntries)`
  - `SetActiveTab(EVQuestJournalTab)` → fires `OnTabChanged(NewTab)`
  - `SelectEntry(FName QuestID)` → fires `OnQuestEntrySelected(FullEntryData, AllObjectives)` — Blueprint shows detail panel
  - `SetTrackedQuest(FName QuestID)` → calls `VQuestManager::SetTrackedQuest()`
  - `SetSortFilter(EVQuestSortFilter)` → rebuilds filtered list; fires `OnFilteredListReady`
  - `CloseJournal()` → fires `OnJournalClosed`
- **GOTCHA**: VQuestManager::GetAllActiveQuestIDs() must be called, not a cached copy. Quest states change during play.
- **VALIDATE**: 5 active quests show in Active tab; completing a quest moves it to Completed

### Task 8: VNarrativeChoicesLogWidget.h/.cpp
- **ACTION**: CREATE Abstract UUserWidget (ZOrder NarrativeChoicesWidgetZOrder=60)
- **IMPLEMENT** key struct:
  ```cpp
  USTRUCT(BlueprintType)
  struct FVNarrativeChoiceEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FText DecisionTitle;       // e.g. "Missing Miller"
      UPROPERTY(BlueprintReadOnly) FText ChoiceText;          // player's chosen text
      UPROPERTY(BlueprintReadOnly) int32 ChapterIndex = 0;    // for ordering
      UPROPERTY(BlueprintReadOnly) FName DecisionFlagID;      // for lookup
  };
  ```
- **IMPLEMENT** key methods:
  - `OpenChoicesLog()` → reads 8 hardcoded decision flag IDs from VQuestManager; fires `OnChoicesReady(Entries, TrueEndingEligible)`
  - `bTrueEndingEligible` = `VInventoryComponent::HasItem("item_kaels_ember", 1)` read at open time — no spoiler details, just a seal icon state
- **IMPLEMENT** hardcoded decision map (in .cpp, static array):
  | FlagID | Title |
  |---|---|
  | `"choice_miller_resolution"` | "Missing Miller" |
  | `"choice_elder_bram_response"` | "Response to Elder Bram" |
  | `"choice_kaeleth_meeting"` | "Kaeleth vor Cindar" |
  | `"choice_noxvael_dossier"` | "Noxvael Dossier" |
  | `"choice_archon_hunt_order"` | "Archon Hunt Order" |
  | `"choice_cascade_approach"` | "The Cascade" |
- **MIRROR**: VGameOverWidget phase flow pattern; read-only pattern (no interactive elements)
- **VALIDATE**: Opens with correct choices; True Ending icon shows sealed when item not held

### Task 9: VCompanionQuickStatusWidget.h/.cpp
- **ACTION**: CREATE Abstract UUserWidget (ZOrder CompanionQuickStatusWidgetZOrder=30)
- **IMPLEMENT** struct:
  ```cpp
  USTRUCT(BlueprintType)
  struct FVCompanionStatusEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName CompanionID;
      UPROPERTY(BlueprintReadOnly) FText DisplayName;
      UPROPERTY(BlueprintReadOnly) int32 Level = 0;
      UPROPERTY(BlueprintReadOnly) float HPPercent = 1.f;    // [0,1]
      UPROPERTY(BlueprintReadOnly) float MPPercent = 1.f;    // [0,1]
      UPROPERTY(BlueprintReadOnly) bool bIsDowned = false;
      UPROPERTY(BlueprintReadOnly) TArray<EVStatusEffect> ActiveStatusEffects; // max 2
  };
  ```
- **IMPLEMENT** methods:
  - `RefreshStatus()` → reads VCompanionManager::GetActiveParty() (3 slots); for each active companion: reads BaseStats from AVCompanion; fires `OnStatusReady(Entries)`
  - `NotifyPortraitTapped(FName CompanionID)` → fires `OnPortraitTapped(CompanionID)` — Blueprint opens VCharacterPageWidget for that companion
  - Binds `VGameEventDispatcher::OnCombatEnded` and `OnLevelUp` → calls `RefreshStatus()` on both
- **GOTCHA**: `GetActiveParty()` returns FName IDs. Need to resolve to AVCompanion actor via `TActorIterator<AVCompanion>` — same pattern as VUnderwaterMovementComponent
- **VALIDATE**: Shows 3 companion slots; downed companion shows grey X overlay

### Task 10: VLootComparisonWidget.h/.cpp
- **ACTION**: CREATE Abstract UUserWidget (ZOrder LootComparisonWidgetZOrder=55)
- **IMPLEMENT**: Reuse `FVStatComparisonRow` from VEquipmentWidget.h (or re-declare if not accessible in this compilation unit — use `#include "UI/VEquipmentWidget.h"`)
  ```cpp
  UCLASS(Abstract)
  class VGAME_API UVLootComparisonWidget : public UUserWidget
  {
      GENERATED_BODY()
  public:
      /**
       * Show comparison between an examined item and the currently equipped slot.
       * HoverDelaySeconds is read from LootComparisonHoverDelaySeconds constant.
       * Blueprint should call this on hover start; a 0.3s FTimerHandle delays showing.
       */
      UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
      void BeginHoverComparison(UVWeaponData* HoveredWeapon, UVItemData* HoveredItem,
                                 UVEquipmentComponent* EquipComp);

      /** Cancel a pending comparison (hover left before delay expired). */
      UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
      void CancelHover();

      /** Explicitly hide the comparison panel. */
      UFUNCTION(BlueprintCallable, Category = "Loot Comparison")
      void HideComparison();

      UFUNCTION(BlueprintImplementableEvent, Category = "Loot Comparison")
      void OnComparisonReady(const TArray<FVStatComparisonRow>& Rows,
                              const FText& CurrentItemName,
                              const FText& HoveredItemName);

      UFUNCTION(BlueprintImplementableEvent, Category = "Loot Comparison")
      void OnComparisonHidden();

  private:
      FTimerHandle HoverDelayTimerHandle;
      // Stash hover params for the delayed callback
      TWeakObjectPtr<UVWeaponData> PendingWeapon;
      TWeakObjectPtr<UVItemData> PendingItem;
      TWeakObjectPtr<UVEquipmentComponent> PendingEquipComp;

      /** Fires after LootComparisonHoverDelaySeconds — builds and shows panel. */
      UFUNCTION()
      void HandleHoverDelayExpired();

      /** Builds FVStatComparisonRow array for weapon vs weapon comparison. */
      TArray<FVStatComparisonRow> BuildWeaponComparisonRows(
          UVWeaponData* Hovered, UVEquipmentComponent* EquipComp) const;
  };
  ```
- **MIRROR**: VEquipmentWidget::BuildWeaponComparisonRows exact logic pattern; TIMER_SAFETY_PATTERN for NativeDestruct
- **GOTCHA**: `PendingWeapon` is TWeakObjectPtr — check `IsValid()` in `HandleHoverDelayExpired` before use
- **VALIDATE**: 0.3s after hover, panel shows; moving mouse away before 0.3s cancels

### Task 11: VGuildQuestTimerWidget.h/.cpp
- **ACTION**: CREATE Abstract UUserWidget (ZOrder GuildQuestTimerWidgetZOrder=35)
- **IMPLEMENT**:
  - `Initialize(FName QuestID, float TotalLimitSeconds)` → caches values; starts `QuestExpiryCheckIntervalSeconds`-interval timer calling `TickExpiry()`
  - `TickExpiry()` → reads `VTimeSubsystem::GetTotalGameTimeSeconds()`, computes `TimeRemainingPct`; fires `OnTimerTick(DaysRemaining, HoursRemaining, TimeRemainingPct)` BIE
  - At `QuestExpiryWarning50Pct/25Pct/10Pct` boundaries: fires `OnWarningThresholdCrossed(Pct)` BIE; also triggers `VGameEventDispatcher`-based notification broadcast via `BroadcastItemPickedUp` pattern (custom event not needed — phase spec says VNotificationSystem integration; bind to existing dispatcher)
  - On expiry (pct ≤ 0): calls `VQuestManager::FailQuest(QuestID)` → fires `OnQuestExpired(QuestID)` BIE
- **MIRROR**: VSubtitleWidget FTimerHandle pattern; TIMER_SAFETY_PATTERN
- **VALIDATE**: Quest with 1-hour limit shows correct countdown; at 10% threshold, amber pulse event fires

### Task 12: VValdruunSaveGame.h — Phase 84 save additions
- **ACTION**: UPDATE `FVProtagonistSaveData` to include buyback persistence
- **IMPLEMENT**: Add to `FVProtagonistSaveData`:
  ```cpp
  // Phase 84 — Buyback (per-shop FIFO, cleared on chapter change)
  // ShopID → list of up to BuybackListMaxSize (10) entries
  UPROPERTY()
  TMap<FName, TArray<FVBuybackEntry>> BuybackData;
  ```
- **GOTCHA**: `FVBuybackEntry` must be declared before `FVProtagonistSaveData`. Add `#include "Economy/VShopBuybackSystem.h"` or move `FVBuybackEntry` to VTypes.h. Prefer VTypes.h to avoid header order issues.
- **VALIDATE**: Save / load round-trip preserves buyback entries

---

## Testing Strategy

### Unit Tests
| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| Stack limit cap | AddItem("item_hearthvial", 10) when count=95 | Count becomes 99, not 105 | Yes — partial add |
| Key item reject sell | ConfirmSell("item_kaels_ember", 1) | OnTransactionFailed fires | Yes — critical |
| Buyback FIFO cap | Sell 11 items to same shop | List has 10 (oldest removed) | Yes — boundary |
| Quest expiry | Set quest with 1s limit, advance time | OnQuestExpired fires | Yes |
| Comparison hover cancel | BeginHoverComparison then CancelHover in <0.3s | OnComparisonReady never fires | Yes |

### Edge Cases Checklist
- [ ] AddItem with Count=0 (should be no-op / assert)
- [ ] BuybackItem with invalid EntryIndex (-1 or >= list size)
- [ ] VQuestJournalWidget opened with 0 active quests
- [ ] Companion quick status with < 3 active party members
- [ ] VLootComparisonWidget hover on empty equipment slot ("Nothing equipped")

---

## Validation Commands

### Build
```bash
# From repo root
UnrealBuildTool ValdruunEditor Linux Development \
  -Project="Valdruun/Valdruun.uproject" -Progress 2>&1 | tail -20
```
EXPECT: 0 errors

### Manual Validation
- [ ] Sell 5 items at a shop → open Buyback tab → items appear → buy one back → gold deducted, item restored
- [ ] Add 99 Hearthvials → try to add 1 more → stack-limit notification fires, count stays 99
- [ ] Open pause menu → Quest Journal → Active tab shows quests → select one → detail panel appears
- [ ] Pause menu → "Your Story" → 5–6 decision entries visible → True Ending icon correct state
- [ ] Hover a weapon in loot screen for 0.35s → comparison panel shows stat delta
- [ ] Sell Kael's Ember attempt → blocked (if item exists in inventory)

---

## Acceptance Criteria
- [ ] All 9 new files created and compile cleanly
- [ ] VInventoryComponent::AddItem enforces stack limits
- [ ] VShopBuybackSystem tracks sold items and allows buyback
- [ ] VQuestJournalWidget shows Active/Completed/Failed with quest detail
- [ ] VNarrativeChoicesLogWidget shows 6 major decisions read-only
- [ ] VCompanionQuickStatusWidget shows 3 party members with HP/MP/status
- [ ] VLootComparisonWidget shows stat delta after 0.3s hover
- [ ] VGuildQuestTimerWidget fires expiry warnings at correct thresholds
- [ ] VGameConstants.h Phase 84 block exists (no magic numbers in new code)
- [ ] VTypes.h Phase 84 block exists

## Completion Checklist
- [ ] Every function commented explaining what it does and why (CLAUDE.md rule)
- [ ] No magic numbers — all constants reference VGameConstants.h
- [ ] All UE_LOG calls use `LogTemp` with appropriate verbosity
- [ ] Delegates declared before UCLASS (UHT ordering)
- [ ] TObjectPtr for owned UPROPERTY refs; TWeakObjectPtr for non-owning character refs
- [ ] FTimerHandle cleared in NativeDestruct (or EndPlay for actors)
- [ ] docs/claude-phases.md updated with Phase 84 entry
- [ ] CLAUDE.md "Current Build Status" and "DO NOT RECREATE" updated
- [ ] README.md phase table updated

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VQuestManager missing GetAllObjectivesForQuest() | Medium | High | Add the method in this phase if absent |
| FVBuybackEntry placement causing circular include | Low | Medium | Move struct to VTypes.h if needed |
| VInventoryComponent::AddItem DataAsset lookup fails early in session | Low | Low | Graceful skip with VeryVerbose log |

## Notes
- `FVBuybackEntry.SoldAtGameTime` uses `VTimeSubsystem::GetTotalGameTimeSeconds()` — this is a float accumulator, not in-game days, providing a stable relative timestamp for FIFO ordering
- The narrative choices log is read-only by design — the GDD explicitly states choices are permanent
- Phase 84 is the penultimate phase; phase 85 follows immediately after
```
