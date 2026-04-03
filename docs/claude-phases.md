# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**Phase archives (read only when modifying a finalized system):**
- Phases 1–10: `docs/claude-phases-archive-1-10.md` — foundation, combat math, world subsystems, save, UI base, input
- Phases 11–25: `docs/claude-phases-archive-11-25.md` — game flow, enemy AI, dialogue, audio, pets, XP, camera, interaction, party swap, minimap, achievements, bestiary, memory stones, codex, spawn

**How to add a new phase:** Copy the template below and append it before the
closing comment at the bottom. Then update CLAUDE.md in two places:
  1. "Current Build Status" — update the phases complete line + file count
  2. "DO NOT RECREATE" — add new file paths

**Archive rule:** Every 15 completed phases, move the oldest 15 phase entries from this
file into a new `docs/claude-phases-archive-<X>-<Y>.md`, update both archive lists above,
and update the CLAUDE.md archive reference block.

---

## Template — Copy This For Each New Phase

```
### Phase N — Short Title
- `ClassName` — what it is and its role in the system
- Key design decisions made (data asset vs subsystem, actor vs component, etc.)
- Any enums/structs added to VTypes.h or VGameConstants.h
- Any save data additions (fields on FVWorldSaveData, FVProtagonistSaveData, etc.)
- Any Build.cs module additions
- IMPORTANT — anything non-obvious that must not be changed later
```

---

## Completed Phases

### Phase 26 — NPC System + Patch I (NPC Portrait Display Data)

**New files:** `Source/Valdruun/NPC/VNPCData.h`, `VNPCSchedule.h`, `VNPCCharacter.h/.cpp`, `VNPCManager.h/.cpp`, `VShopkeeperComponent.h/.cpp`, `VGuildContactComponent.h/.cpp`, `VTravelingMerchant.h/.cpp`, `VNPCDisplayData.h` (Patch I), `VGenericPortraitLibrary.h` (Patch I)

**VTypes.h additions (Phase 26):**
- `EVNPCType` (10 values): Generic/Shopkeeper/GuildContact/QuestGiver/Innkeeper/Blacksmith/Alchemist/Runesoul/TravelingMerchant/KeyNPC
- `EVShopTier` (5 values): Iron/Bronze/Silver/Gold/Resonant

**VGameConstants.h additions (Phase 26):** `ShopBuyBackRate` (0.50f), `GenericPortraitPoolMaxPerRace` (8), `GuildContactCityCount` (9), `TotalCityCount` (9)
NOTE: `FettlewickPricePremium` (1.20f) already existed in the Economy section — not re-added.

#### UVNPCSchedule (UDataAsset — VNPCSchedule.h)
- `FVScheduleSlot` USTRUCT: TimeZone (EVTimeZone), LocationTag (FName — actor tag of the target location actor), bIndoors (bool)
- `UVNPCSchedule`: TimeSlots TArray<FVScheduleSlot>; inline `GetSlotForZone(EVTimeZone)` returns first matching slot or nullptr; inline `IsIndoorsDuringZone(EVTimeZone)` checks matched slot's bIndoors

#### UVNPCData (UDataAsset — VNPCData.h)
- Asset naming: `DA_NPC_<NPCID>` (e.g. DA_NPC_Fettlewick, DA_NPC_GuildContact_Mirova)
- Identity: NPCID (FName), DisplayName (FText), DesignerNote (FString — editor only), NPCType (EVNPCType), Race (EVRaceType)
- Availability: HomeCity (FName — use VKingdomIDs city name constants), RequiredChapter (int32, 0–10), RequiredStanding (int32 0–5 mapping to VCityStanding tiers)
- Dialogue: DialogueData (UVDialogueData*), LowStandingDialogue (UVDialogueData* — used when RequiredStanding not met but NPC not hidden)
- Schedule: Schedule (UVNPCSchedule* — null = NPC stays fixed at placed position)

#### UVNPCDisplayData (UDataAsset — VNPCDisplayData.h — Patch I)
- Asset naming: `DA_NPCDisplay_<NPCID>` (named NPCs only; generic NPCs use VGenericPortraitLibrary)
- Fields: NPCID (FName), DisplayName (FText), bUseGenericPortrait (bool — true routes to generic library instead)
- PortraitTextures TMap<FName, UTexture2D*> (expression keys matching VSpeakerDisplayData: "neutral"/"happy"/"sad"/etc.)
- PortraitFrameStyle (EVPortraitStyle — matches NPC's race for tinted frame), VoiceID (FName)
- `GetPortraitTexture(ExpressionKey)` — falls back to "neutral" key; logs warning if "neutral" also missing

#### UVGenericPortraitLibrary (UDataAsset — VGenericPortraitLibrary.h — Patch I)
- Asset naming: `DA_GenericPortraitLibrary` (single shared asset, assigned in BP_VNPCManager)
- `PortraitsByRace TMap<uint8, TArray<UTexture2D*>>` — keyed by EVRaceType cast to uint8; up to 8 portraits per race (GenericPortraitPoolMaxPerRace)
- FallbackPortrait (UTexture2D*) — used in development before all portraits are assigned
- `PickPortraitForNPC(FName NPCID, EVRaceType Race)` — deterministic: `GetTypeHash(NPCID) % Pool.Num()`; same NPC always gets same face across sessions; returns FallbackPortrait if pool empty

#### AVNPCCharacter (ACharacter subclass — VNPCCharacter.h/.cpp)
- ACharacter (not AActor) — gets capsule, mesh, CharacterMovementComponent for future NavMesh pathing
- UPROPERTY: NPCDataAsset (UVNPCData*), NPCDisplayData (UVNPCDisplayData*)
- `BeginPlay`: calls InitializeFromData(NPCDataAsset); binds HandleTimezoneChanged to VTimeSubsystem::OnTimezoneChanged if Schedule assigned
- `EndPlay`: unregisters from VNPCManager, unbinds time delegate
- `InitializeFromData(UVNPCData*)` — 6 steps: validate → cache DisplayName/NPCID/NPCType → register with VNPCManager → set initial visibility based on IsAvailableInCurrentChapter() → call UpdateScheduledLocation(CurrentTimezone) → fire OnNPCInitialized BlueprintImplementableEvent
- `Interact(AActor*)` — selects DialogueData vs LowStandingDialogue based on `NPCType==KeyNPC || HasRequiredStanding()`; calls VDialogueManager::StartDialogue()
- `GetInteractPromptText_Implementation` — returns `FText::Format("Talk to {0}", DisplayName)`
- `CanInteract_Implementation` — requires: bInitialized, !VDialogueManager::IsDialogueActive(), IsAvailableInCurrentChapter(), !IsHidden()
- `UpdateScheduledLocation_Implementation` — Night + Generic type → SetActorHiddenInGame(true); else unhide and fire OnScheduledLocationChanged(LocationTag, bIndoors) BlueprintImplementableEvent; Blueprint handles AI MoveToActor and animation
- `IsAvailableInCurrentChapter()` — reads VGameFlowManager::GetCurrentChapter(); checks RequiredChapter threshold (current >= required)
- `HasRequiredStanding()` — KeyNPC always returns true; 0 required or Exiled (0) also true (Exiled NPCs become unavailable via IsAvailableInCurrentChapter before reaching this); else reads VCityStanding::GetStanding(HomeCity)
- BlueprintNativeEvent: UpdateScheduledLocation(EVTimeZone); C++ impl handles visibility, Blueprint impl handles movement
- BlueprintImplementableEvents: OnScheduledLocationChanged(LocationTag, bIndoors), OnNPCInitialized(UVNPCData*)

#### UVShopkeeperComponent (UActorComponent — VShopkeeperComponent.h/.cpp)
- Delegates: `FVOnItemSold(FName ItemID, int32 Quantity)` → OnItemSold; `FVOnItemBoughtBack(FName ItemID, int32 Quantity, int32 GoldReceived)` → OnItemBoughtBack
- Key UPROPERTYs: StandardInventoryIDs (TArray<FName>), SecretStockIDs (TArray<FName>), ShopTier (EVShopTier), ShopCity (FName), bShopOpen (bool default true)
- `BeginPlay`: caches VCityStanding; copies ShopCity from owner NPC's NPCDataAsset->HomeCity if ShopCity not explicitly set in editor
- `SellToPlayer(ItemID, Qty, PlayerInv)` — validates → bShopOpen check → GetFilteredInventory check → BaseValue=0(Phase48TODO) → CalculateSellPrice (-1=Exiled blocked) → HasGold → SpendGold+AddItem → OnItemSold
- `BuyFromPlayer(ItemID, Qty, PlayerInv)` — HasItem → BaseValue=0(Phase48TODO) → CalculateBuyBackPrice → RemoveItem → AddGold → OnItemBoughtBack
- `CalculateSellPrice(ItemID, BaseValue)` — reads VCityStanding::GetShopPriceMultiplier(); -1.0 multiplier → return -1 sentinel; else FMath::RoundToInt(BaseValue × Multiplier)
- `CalculateBuyBackPrice(BaseValue)` — always 50% regardless of standing (GDD § 8.2); `FMath::RoundToInt(BaseValue × ShopBuyBackRate)`
- `GetFilteredInventory(ShopCity)` — Exiled → empty TArray; Revered → Standard + Secret appended; else Standard only
- `RefreshStock()` — no-op until Phase 27 loot rotation; logs Verbose
- Phase 48 TODO comments on both BaseValue=0 placeholders — real lookup will be `ItemRegistry->GetItemData(ItemID)->BaseGoldValue`

#### UVGuildContactComponent (UActorComponent — VGuildContactComponent.h/.cpp)
- Key UPROPERTYs: ContactCity (FName), AvailableCommissions (TArray<TObjectPtr<UVQuestData>>)
- `BeginPlay`: caches VGuildPost; copies ContactCity from owner NPC's NPCDataAsset->HomeCity if not set
- `OpenGuildBoard(Interactor)` — checks VCityStanding::IsExiled(ContactCity) → fires OnGuildBoardRefused; else converts TObjectPtr array to raw TArray<UVQuestData*>, calls VGuildPost::SetAvailableCommissions(RawCommissions), fires OnGuildBoardOpened BlueprintImplementableEvent
- `RefreshCommissions(NewCommissions)` — replaces AvailableCommissions; level design calls this to change commissions per chapter
- `GetPlayerRankDisplayName()` — switch on VGuildPost::GetUnveiledRank(): 0=Outsider, 1=Iron, 2=Bronze, 3=Silver, 4=Gold, 5=Black Mark (GDD § 8.1)
- BlueprintImplementableEvents: OnGuildBoardOpened (Blueprint opens VGuildPostWidget), OnGuildBoardRefused (Blueprint shows dialogue)

#### UVNPCManager (UGameInstanceSubsystem — VNPCManager.h/.cpp)
- UPROPERTY(EditDefaultsOnly): GenericPortraitLibrary (TObjectPtr<UVGenericPortraitLibrary>) — assigned in BP_VNPCManager class defaults
- `Initialize()`: binds HandleChapterTransition to VGameFlowManager::OnChapterTransition
- `Deinitialize()`: unbinds, clears RegisteredNPCs
- `RegisterNPC(AVNPCCharacter*)` — validates NPCID; duplicate guard: same actor → Verbose log skip; different actor same ID (level re-streamed) → replace entry
- `UnregisterNPC(AVNPCCharacter*)` — removes by NPCID
- `GetNPCsInCity(FName)` — calls PruneStaleNPCs(), iterates registry checking GetHomeCity()
- `GetNPCByID(FName)` — returns nullptr + removes stale entry if actor was GC'd
- `IsNPCAvailableNow(NPC)` — delegates to NPC->IsAvailableInCurrentChapter()
- `GetRegisteredNPCCount()` — prunes then returns Num()
- `GetGenericPortraitLibrary()` — inline getter for GenericPortraitLibrary
- Delegate: `FVOnNPCAvailabilityChanged(FName NPCID)` → OnNPCAvailabilityChanged
- `PruneStaleNPCs()` — const with const_cast pattern: collects stale keys, then `const_cast<UVNPCManager*>(this)->RegisteredNPCs.Remove(Key)`
- `UpdateNPCChapterAvailability(int32)` — shows available NPCs, hides unavailable; only touches visibility if needed; broadcasts OnNPCAvailabilityChanged
- `HandleChapterTransition(int32, FName)` — calls UpdateNPCChapterAvailability(NewChapter)
- Registry: `TMap<FName, TWeakObjectPtr<AVNPCCharacter>> RegisteredNPCs` — TWeakObjectPtr prevents GC issues when actors are destroyed

#### AVTravelingMerchant (AVNPCCharacter subclass — VTravelingMerchant.h/.cpp)
- Represents Fettlewick the traveling merchant — one actor placed per city level (9 actors total)
- Key UPROPERTYs: ChapterCitySchedule (TMap<int32, FName> — chapter index → city name), FettlewickInventoryIDs (TArray<FName>), ShopkeeperComp (TObjectPtr<UVShopkeeperComponent>)
- Chapter→City schedule (GDD): Ch0=none, Ch1=Firstaria, Ch2=Traderna, Ch3=Irongate, Ch4=Dawnmere, Ch5=Cloudfall, Ch6=Scorchwall, Ch7=Duskfall, Finale(8)=Fraterna
- `BeginPlay`: Super::BeginPlay() → binds HandleChapterTransition to VGameFlowManager → GetCityForChapter(current) → copies FettlewickInventoryIDs to ShopkeeperComp->StandardInventoryIDs
- `CanInteract_Implementation` — calls Super (base NPC checks: chapter, hidden, dialogue active) → checks !CurrentCityThisChapter.IsNone() → checks `GetHomeCity() == CurrentCityThisChapter`; each city actor has its own HomeCity matching the level; only the correct city's actor passes
- `GetInteractPromptText_Implementation` — returns `"Browse Fettlewick's Wares"` (not the generic Talk prompt)
- `GetCityForChapter(int32)` — TMap lookup; returns NAME_None if Fettlewick isn't present that chapter
- `IsInCity(FName)`, `IsActiveThisChapter()` — public query helpers
- `HandleChapterTransition(int32, FName)` — saves PreviousCity; updates CurrentCityThisChapter; fires OnFettlewickDeparted(PreviousCity) if left; fires OnFettlewickArrived(CurrentCityThisChapter) if present; calls ShopkeeperComp->RefreshStock()
- BlueprintImplementableEvents: OnFettlewickArrived(CityID), OnFettlewickDeparted(CityID)

IMPORTANT — Night visibility: Generic-type NPCs are hidden at Night via UpdateScheduledLocation_Implementation. Named NPCs (Shopkeeper, GuildContact, KeyNPC, etc.) have an indoor Night schedule slot — they move indoors but remain visible and interactable.

IMPORTANT — KeyNPC standing bypass: HasRequiredStanding() returns true immediately for EVNPCType::KeyNPC. Story-critical NPCs must always be accessible regardless of city reputation. Set NPCType=KeyNPC in the data asset for quest-gating characters.

IMPORTANT — Fettlewick multi-actor pattern: 9 AVTravelingMerchant actors placed (one per city level). All share the same ChapterCitySchedule. Only the actor whose HomeCity matches CurrentCityThisChapter passes CanInteract_Implementation. Others are present in their level but are hidden by the base NPC availability system.

IMPORTANT — No save data: NPC system has no save data. Schedule state (current city, visibility) is fully reconstructed from VGameFlowManager chapter and VTimeSubsystem zone on BeginPlay. VNPCManager registry is session-only (TWeakObjectPtr, not persisted).

IMPORTANT — Phase 48 DataTable TODO: Both VShopkeeperComponent::SellToPlayer and BuyFromPlayer use `const int32 BaseValue = 0` as a placeholder. Phase 48 will replace this with DataTable lookup via DT_Items. All price logic is correct — only the base value source needs updating.

IMPORTANT — Blueprint setup: Create BP_VNPCManager (child of UVNPCManager), assign DA_GenericPortraitLibrary. Create BP_VNPCCharacter (child of AVNPCCharacter) — implement OnScheduledLocationChanged to call AI MoveToActor, implement OnNPCInitialized to set mesh/animation. ShopkeeperComp and GuildContactComponent are added in the Blueprint subclass and must be assigned to ShopkeeperComp UPROPERTY reference in BeginPlay. Fettlewick: Create BP_Fettlewick (child of AVTravelingMerchant), fill ChapterCitySchedule TMap, assign ShopkeeperComp reference, implement OnFettlewickArrived/Departed for arrival VFX.

### Phase 27 — Loot System

**New files:** `Source/Valdruun/Items/VLootTable.h`, `VLootManager.h/.cpp`, `VLootPickupActor.h/.cpp`, `Source/Valdruun/UI/VLootResultWidget.h/.cpp`

**Modified files:** `Source/Valdruun/AI/VEnemyData.h` (LootTable field added), `VGameConstants.h` (Phase 27 constants block)

**VTypes.h additions:** None — FVLootEntry and FVLootResult are defined inside VLootTable.h and VLootManager.h respectively.

**VGameConstants.h additions (Phase 27):** `LootPickupAutoCollectSeconds` (1.5f), `LootResultWidgetZOrder` (18), `LootEasyDropBonus` (0.10f)

#### VEnemyData.h modification (Phase 27)
- `TObjectPtr<UVLootTable> LootTable` UPROPERTY added to UVEnemyData (Rewards category)
- Forward declaration `class UVLootTable` added at top of file
- Null LootTable = enemy drops base GoldReward only, no item drops, no Unveiled Marks

#### UVLootTable (UDataAsset — VLootTable.h)
- Asset naming: `DA_Loot_<EnemyID>` (e.g. DA_Loot_Nullspawn, DA_Loot_Archon_Valdris)
- `FVLootEntry` USTRUCT: ItemID (FName), DropChance (0.0–1.0), MinQuantity, MaxQuantity, RequiredChapter (0–10)
- Two arrays on UVLootTable: GuaranteedDrops (always drop if chapter met), ChanceDrops (each rolled independently)
- GuaranteedDrops: boss-unique items, key items, narrative drops (Kael's Ember, Resonance Discs)
- ChanceDrops: standard consumables, materials, occasional equipment
- Gold not in entries: BonusGoldMin/BonusGoldMax add on top of UVEnemyData::GoldReward for elite encounters
- UnveiledMarksChance/Min/Max: independent roll for guild currency; 0.0 = never (normal enemies)

#### UVLootManager (UGameInstanceSubsystem — VLootManager.h/.cpp)
- Central entry point: `NotifyEnemyDefeated(UVEnemyData*, FVector DeathLocation, UVInventoryComponent*)` — battle manager Blueprint calls this per enemy defeat
- `RollLootTable(LootTable, OutResult)` — rolls guaranteed drops (chapter-gated), then each chance drop independently; merges duplicate ItemIDs via FindOrAdd; applies GetDifficultyDropBonus()
- `RollGold(EnemyData, LootTable)` — base GoldReward + RandRange(BonusGoldMin, BonusGoldMax); clamped ≥ 0
- `RollUnveiledMarks(LootTable)` — independent chance roll; returns 0 if no table or chance = 0
- `GetDifficultyDropBonus()` — returns 0.10f for WovenPath, 0.0f for all other difficulties
- `GetCurrentChapter()` — reads VGameFlowManager; fails open (returns 10) if missing
- `SpawnPickupActor(Location, Result)` — spawns LootPickupActorClass at DeathLocation; no-op if class null
- Delegate: `FVOnLootGranted(const FVLootResult&)` → OnLootGranted; fires after every enemy's loot is granted
- Battle accumulator: `TArray<FVLootResult> PendingBattleLoot` — appended per enemy; GetBattleLootSummary(), GetBattleTotalGold(), GetBattleTotalUnveiledMarks(); cleared by ClearBattleLoot()
- `LootPickupActorClass TSubclassOf<AVLootPickupActor>` — assigned in BP_VLootManager class defaults
- `FVLootResult` USTRUCT: EnemyID, DroppedItems TMap<FName,int32>, GoldDropped, UnveiledMarksDropped

#### AVLootPickupActor (AActor — VLootPickupActor.h/.cpp)
- Spawned at enemy death position; PURE visual — loot is already in inventory before it spawns
- `InitializeFromLootResult(FVLootResult)` — stores result, fires OnPickupInitialized Blueprint event, starts FTimerHandle countdown (LootPickupAutoCollectSeconds = 1.5s)
- `HandleAutoCollectTimer()` — fires OnPickupVisualComplete BlueprintImplementableEvent; Blueprint plays fly-to-HUD animation then calls Destroy()
- No tick — entirely timer-driven; timer cleared in EndPlay to prevent stale callbacks
- Blueprint queries: HasItemDrops() (true if DroppedItems.Num() > 0), HasUnveiledMarks() (true if UnveiledMarksDropped > 0)
- Orb color guidance (Blueprint implements): gold-only = dim gold (#B8860B); items present = bright gold (#FFD700); Unveiled Marks = add teal accent (#2FBFAF)
- BlueprintImplementableEvents: OnPickupInitialized(FVLootResult), OnPickupVisualComplete

#### UVLootResultWidget (Abstract UUserWidget — UI/VLootResultWidget.h/.cpp)
- Reward screen shown post-combat; Z-order 18 (above HUD, below achievements)
- Two population modes controlled by bIncrementalMode (EditAnywhere, default false):
  - Incremental (true): binds OnLootGranted in NativeConstruct; AppendLootEntry() fires per enemy during combat
  - Full-summary (false): call PopulateFromBattleSummary() after all enemies defeated
- `AppendLootEntry(FVLootResult)` — adds to DisplayedResults TArray; updates DisplayTotalGold/DisplayTotalUnveiledMarks running totals; fires OnEntryAppended(Result, TotalGoldSoFar) Blueprint event
- `PopulateFromBattleSummary()` — clears then re-populates from CachedLootManager->GetBattleLootSummary(); fires OnAllEntriesPopulated() at end
- `OnContinuePressed()` — calls CachedLootManager->ClearBattleLoot(); fires OnLootResultDismissed() Blueprint event (Blueprint plays close anim then RemoveFromParent)
- NativeDestruct unbinds OnLootGranted before destruction (prevents stale callbacks)
- Queries: GetDisplayTotalGold(), GetDisplayTotalUnveiledMarks(), GetDisplayedResults(), HasAnyLoot(), HasAnyUnveiledMarks()
- BlueprintImplementableEvents: OnEntryAppended(Result, TotalGoldSoFar), OnAllEntriesPopulated, OnLootResultDismissed

IMPORTANT — Loot already granted: AVLootPickupActor grants nothing. VLootManager grants items+gold+marks to VInventoryComponent BEFORE spawning the actor. Destroying the pickup early (level transition, etc.) has no gameplay consequence.

IMPORTANT — Chapter gating: RequiredChapter on FVLootEntry is checked by RollLootTable(). Entries with RequiredChapter > GetCurrentChapter() are silently skipped. This allows adding Chapter 5 upgrade materials to a table used by enemies that appear in all chapters.

IMPORTANT — Unveiled Marks only from tables: VInventoryComponent::AddUnveiledMarks() is ONLY called by VLootManager for loot drops. Guild commissions call it via VGuildPost::NotifyCommissionCompleted(). Normal enemy gold rewards use VInventoryComponent::AddGold().

IMPORTANT — Phase 48 TODO: UVLootTable uses FName ItemIDs that match DT_Items rows. The actual items are not validated in C++ — this validation will happen in Phase 48's DataTable integration. For now, invalid or missing ItemIDs result in AddItem() warnings from VInventoryComponent.

IMPORTANT — Blueprint setup: Create BP_VLootManager (child of UVLootManager), assign BP_LootPickupActor as LootPickupActorClass. Create BP_LootPickupActor (child of AVLootPickupActor) — implement OnPickupInitialized to configure Niagara orb material, implement OnPickupVisualComplete to play fly-to-HUD animation and call Destroy(). Create BP_VLootResultWidget (child of Abstract UVLootResultWidget). Battle manager Blueprint calls NotifyEnemyDefeated() per enemy, then calls GetBattleLootSummary() + PopulateFromBattleSummary() after combat, then creates and AddToViewport(18) the loot widget.

### Phase 28 — Gold and Currency Manager

**New files:** `Source/Valdruun/Economy/VCurrencyManager.h/.cpp`, `Source/Valdruun/Economy/VCurrencyWidget.h/.cpp`

**VGameConstants.h additions (Phase 28):** `CurrencyWidgetZOrder` (12), `GoldMaxBalance` (999999), `UnveiledMarksMaxBalance` (9999)

**VTypes.h additions:** None.

#### UVCurrencyManager (UGameInstanceSubsystem — VCurrencyManager.h/.cpp)
- Façade over VInventoryComponent; delegates all reads and writes to it; does NOT hold a separate copy of gold/marks
- `RegisterInventoryComponent(UVInventoryComponent*)` — called from VProtagonist::BeginPlay(); stores as TWeakObjectPtr; logs current balances on register
- `UnregisterInventoryComponent()` — called from VProtagonist::EndPlay(); clears weak pointer to prevent stale refs
- `AddGold(int32)` / `SpendGold(int32) → bool` / `CanAfford(int32) → bool` / `GetGold() → int32` — full gold API
- `AddUnveiledMarks(int32)` / `SpendUnveiledMarks(int32) → bool` / `GetUnveiledMarks() → int32` — Unveiled Marks API
- SpendGold / SpendUnveiledMarks: check balance first, log warning and return false if insufficient; never allow negative balance
- All Add/Spend operations: snapshot OldAmount before, read NewAmount after, compute Delta = New - Old; broadcast delegates with (NewAmount, Delta)
- `HasInventory(const TCHAR* CallerName)` — internal guard; logs Warning with caller name if no inventory registered
- `NotifySaveManager()` — calls CachedSaveManager->MarkDirty() after every successful transaction (NOT a full save — marks 15-min auto-save as needed)
- Delegates: `FVOnGoldChanged(int32 NewAmount, int32 Delta)` → OnGoldChanged; `FVOnUnveiledMarksChanged(int32 NewAmount, int32 Delta)` → OnUnveiledMarksChanged
- CachedSaveManager (TObjectPtr<UVSaveManager>) cached at Initialize(); fails open with warning if absent
- CachedInventory (TWeakObjectPtr<UVInventoryComponent>) — TWeakObjectPtr prevents dangling ptr if protagonist is destroyed

#### UVCurrencyWidget (Abstract UUserWidget — VCurrencyWidget.h/.cpp)
- Small persistent HUD overlay — top-right corner during exploration, hidden during combat
- `SetCurrencyVisible(bool)` — no-op if state unchanged; sets Visibility = Collapsed (not Hidden, to free layout space); fires OnCurrencyVisibilityChanged(bool) Blueprint event
- NativeConstruct: caches VCurrencyManager, binds HandleGoldChanged + HandleUnveiledMarksChanged via AddDynamic, fires initial OnGoldDisplayUpdated(current, 0) + OnUnveiledMarksDisplayUpdated(current, 0) with Delta=0 (Blueprint skips pulse on Delta 0)
- NativeDestruct: unbinds both delegates via RemoveDynamic
- `GetGoldDisplayText()` → FText via FText::AsNumber (locale-aware thousands separators)
- `GetUnveiledMarksDisplayText()` → FText raw integer
- `ShouldShowUnveiledMarks()` — true if UnveiledMarks > 0 OR GuildPost::GetUnveiledRank() >= 1; hides marks section from Outsider players who haven't encountered the guild
- BlueprintImplementableEvents: OnGoldDisplayUpdated(NewAmount, Delta), OnUnveiledMarksDisplayUpdated(NewAmount, Delta), OnCurrencyVisibilityChanged(bNowVisible)
- HandleGoldChanged / HandleUnveiledMarksChanged are private UFUNCTION() handlers — relay to Blueprint events

IMPORTANT — Source of truth: VInventoryComponent is authoritative for gold and marks. VCurrencyManager is a subsystem façade. VSaveManager's CollectSaveData() still reads from VInventoryComponent directly. VCurrencyManager::NotifySaveManager() only marks dirty to schedule the next auto-save — it does not write save data itself.

IMPORTANT — Existing code compatibility: VLootManager and VShopkeeperComponent call VInventoryComponent->AddGold() / SpendGold() directly. Those calls do NOT fire VCurrencyManager's delegates. Blueprint or C++ that needs the centralized delegate should route gold through VCurrencyManager instead. Phase 59 (Blueprint hookups) will migrate those calls.

IMPORTANT — VProtagonist wiring: VProtagonist::BeginPlay() must call VCurrencyManager::RegisterInventoryComponent(InventoryComponent). VProtagonist::EndPlay() must call UnregisterInventoryComponent(). Without this, all VCurrencyManager calls are no-ops with logged warnings.

IMPORTANT — Combat visibility: VGameFlowManager (or the HUD Blueprint) calls SetCurrencyVisible(false) on combat entry and SetCurrencyVisible(true) on return to exploration. VCurrencyWidget does not automatically detect combat state — it is driven externally.

IMPORTANT — Blueprint setup: Create BP_VCurrencyWidget (child of Abstract UVCurrencyWidget). Implement OnGoldDisplayUpdated: update gold text block, play positive pulse (Delta > 0) or red flash (Delta < 0), skip animation when Delta == 0 (initial load). Implement OnUnveiledMarksDisplayUpdated: update marks text block, teal shimmer when Delta > 0. Add BP_VCurrencyWidget to the exploration HUD at ZOrder CurrencyWidgetZOrder (12). VGameFlowManager calls SetCurrencyVisible on flow state change.

### Phase 29 — Shop Transaction System

**New files:** `Source/Valdruun/Economy/VShopWidget.h/.cpp`, `VShopItemSlotWidget.h/.cpp`, `VTradeWidget.h/.cpp`

**Modified files:** `VGameConstants.h` (Phase 29 constants block)

**VGameConstants.h additions (Phase 29):** `ShopWidgetZOrder` (25), `FettlewickBuyBackRate` (0.75f)

**No VTypes.h changes.** `EVShopMode` and `EVShopFailReason` are defined in VShopWidget.h — both enums are widget-local and used nowhere else.

**No save data additions.** Shop state is fully ephemeral — shops restock from data assets on load.

**No Build.cs changes.**

#### EVShopMode (defined in VShopWidget.h)
- `Buying` — left panel (shop inventory) active
- `Selling` — right panel (player inventory) active

#### EVShopFailReason (defined in VShopWidget.h)
- 6 values: `ShopClosed`, `PlayerExiled`, `CannotAfford`, `ItemNotInStock`, `ItemNotOwned`, `InvalidQuantity`
- Passed to `OnTransactionFailed` BlueprintImplementableEvent so Blueprint shows the correct error message

#### UVShopItemSlotWidget (Abstract UUserWidget)
- One row in either the buy or sell panel; identical widget used for both
- `InitializeSlot(ItemID, Price, bCanAfford, bIsAtMaxStack)` — stores data, fires `OnSlotDataReady` BlueprintImplementableEvent
- `SetSelected(bool)` — no-op if unchanged; fires `OnSelectionChanged`
- `SetNewThisVisit(bool)` — badge state for Fettlewick unique stock; fires `OnNewThisVisitChanged`
- `SetCanAfford(bool)` — updates price text color; fires `OnAffordabilityChanged`
- `NativeOnSlotClicked()` — BlueprintCallable; Blueprint button's OnClicked calls this; broadcasts `OnSlotClicked(ItemID)` delegate; early-outs if `bIsAtMaxStack`
- Visual states Blueprint drives: red price (bCanAfford=false), grey slot (bIsAtMaxStack=true), highlight ring (bIsSelected=true), "NEW" badge (bIsNewThisVisit=true)

#### UVShopWidget (Abstract UUserWidget)
- `OpenShop(ShopComp, PlayerInv)` — caches refs, binds ShopComp and CurrencyMgr delegates, resets to Buying mode, fires `OnShopOpened(ShopInventory, InitialGold)`
- `CloseShop()` — unbinds all delegates, empties slot maps, fires `OnShopClosed`, calls `RemoveFromParent()`
- `SetShopMode(EVShopMode)` — no-op if unchanged; calls `ClearSelection()`, fires `OnShopModeChanged`
- `SelectShopItem(ItemID)` — deselects previous slot widget, selects new one, fires `OnItemSelected(ItemID, Price, bCanAfford)`
- `SelectPlayerItem(ItemID)` — same pattern for sell panel; fires `OnPlayerItemSelected(ItemID, SellPrice, OwnedQty)`
- `ClearSelection()` — deselects both panels; called on mode switch and Cancel
- `ConfirmBuy(ItemID, Qty)` → `ShopComp->SellToPlayer()` → success fires via `HandleItemSold` delegate → `OnPurchaseSucceeded + OnInventoryChanged`; failure dispatches to `OnTransactionFailed(Reason)` using bShopOpen + ExiledPrice + CanAfford checks
- `ConfirmSell(ItemID, Qty)` → validates `HasItem` → `ShopComp->BuyFromPlayer()` → success fires via `HandleItemBoughtBack` → `OnSellSucceeded + OnInventoryChanged`
- `GetBuyPrice(ItemID, BaseValue)` → `ShopComp->CalculateSellPrice()` (standing discounts applied there, returns -1 if Exiled)
- `GetSellPrice(BaseValue)` → `ShopComp->CalculateBuyBackPrice()` (50% standard)
- `CanAffordItem(ItemID, BaseValue, Qty)` → `CurrencyMgr->CanAfford(Price × Qty)`, returns false for -1 price
- `GetShopInventory()` → `ShopComp->GetFilteredInventory(ShopCity)` (empty if Exiled, Standard+Secret if Revered)
- `GetAllPlayerItems()` → `PlayerInv->GetAllItems()` (TMap<FName, int32>) — Blueprint iterates to build sell slots
- `GetPlayerItemCount(ItemID)` → `PlayerInv->GetItemCount(ItemID)`
- `IsShopOpen()` → `ShopComp->bShopOpen`
- `RefreshSlotAffordability()` — private; called from `HandleGoldChanged`; walks all ShopSlots and calls `SetCanAfford(CanAffordItem(...))`
- `ShopSlots` TMap<FName, UVShopItemSlotWidget*> and `PlayerSlots` TMap<FName, UVShopItemSlotWidget*> — keyed by ItemID for O(1) selection updates
- `ShopItemSlotWidgetClass TSubclassOf<>` — UPROPERTY EditDefaultsOnly, set in BP_VShopWidget class defaults

#### UVTradeWidget (Abstract UUserWidget, extends UVShopWidget)
- Fettlewick-specific — open from AVTravelingMerchant Blueprint interaction handler
- `OpenShop()` override — calls Super, then populates `NewThisVisitIDs` from `ShopComp->SecretStockIDs`, fires `OnNewThisVisitStockAvailable(NewItems)` if set is non-empty
- `GetSellPrice(BaseValue)` override — returns `FMath::RoundToInt(BaseValue × FettlewickBuyBackRate)` (75% vs standard 50%)
- `ConfirmSell(ItemID, Qty)` override — validates → calls `ShopComp->BuyFromPlayer()` (pays 50%) → adds bonus `FettlewickPay - StandardPay` via `CurrencyMgr->AddGold()` to reach 75% total; both amounts are 0 until Phase 48
- `IsNewThisVisit(FName)` — checks `NewThisVisitIDs.Contains()`
- `GetNewThisVisitItems()` — returns `NewThisVisitIDs.Array()` for Blueprint
- `GetFettlewickSellPriceText(BaseValue)` — formats as `"{Price} g"` FText
- `NewThisVisitIDs TSet<FName>` — private; populated once per OpenShop call from SecretStockIDs; not persisted

IMPORTANT — Phase 48 TODO: All `const int32 BaseValue = 0` placeholders in ConfirmBuy, ConfirmSell, SelectShopItem, SelectPlayerItem, and RefreshSlotAffordability must be replaced with `DT_Items DataTable row lookup → BaseGoldValue` when Phase 48 is implemented.

IMPORTANT — Sell panel population: `GetAllPlayerItems()` returns the full TMap. Blueprint is responsible for iterating it and creating VShopItemSlotWidget instances. C++ does not create sell-panel slots directly — it only creates slot widgets when Blueprint explicitly calls `CreateWidget<UVShopItemSlotWidget>` and `InitializeSlot()`.

IMPORTANT — Fettlewick bonus double-payment guard: `ConfirmSell()` in VTradeWidget exits early if `BuyFromPlayer()` returns false. The bonus gold is only paid if the standard transaction succeeded — preventing a scenario where the player gets free gold without losing the item.

IMPORTANT — Blueprint setup: Create BP_VShopItemSlotWidget (child of Abstract UVShopItemSlotWidget) — implement `OnSlotDataReady` to bind text blocks, `OnSelectionChanged` for highlight anim, `OnAffordabilityChanged` for price color, `OnNewThisVisitChanged` for badge. Create BP_VShopWidget (child of UVShopWidget), assign `ShopItemSlotWidgetClass = BP_VShopItemSlotWidget`. Create BP_VTradeWidget (child of UVTradeWidget) — implement `OnNewThisVisitStockAvailable` to add badges and a notification dot. Open BP_VShopWidget from shopkeeper NPC interaction; open BP_VTradeWidget from AVTravelingMerchant interaction. Both use `ShopWidgetZOrder` (25) in AddToViewport.

### Phase 30 — Combat Rewards Screen

**New files:** `Source/Valdruun/UI/VXPBarWidget.h/.cpp`, `VCombatRewardsWidget.h/.cpp`

**VGameConstants.h additions (Phase 30):** `CombatRewardsWidgetZOrder` (35), `CombatRewardsGoldCountUpSeconds` (1.5f), `CombatRewardsXPBarFillSeconds` (1.2f), `CombatRewardsSectionStaggerSeconds` (0.3f), `CombatRewardsSkipHoldSeconds` (1.0f)

**No VTypes.h changes.** `EVRewardsSection` and `FVBattleStats` are defined in VCombatRewardsWidget.h — widget-local, not shared across systems.

**No save data additions.** Reward screen state is fully ephemeral.

**No Build.cs changes.**

#### FVCharacterXPData (USTRUCT — defined in VXPBarWidget.h)
- Snapshot of a character's XP state before and after a battle; populated by the battle manager Blueprint
- Fields: CharacterID (FName — VExperienceManager registry key), CharacterDisplayName, PortraitTexture (nullable — null for shadow protagonist), OldLevel, NewLevel, StartNormalizedXP [0,1], EndNormalizedXP [0,1], bIsActive (true = 100% XP active party; false = 50% bench)
- StartNormalizedXP snapshotted BEFORE VExperienceManager grants XP; EndNormalizedXP AFTER

#### FVBattleStats (USTRUCT — defined in VCombatRewardsWidget.h)
- Battle performance counters tracked by the battle manager Blueprint during combat
- Fields: TurnsCompleted, BreaksLanded (Null Shield completions), ChainReactionsTriggered (from VChainReactionSystem::OnChainReactionDetected), BurstPhasesUsed
- VCombatComponent does NOT accumulate these; battle manager Blueprint increments them via delegate bindings

#### EVRewardsSection (UENUM — defined in VCombatRewardsWidget.h)
- 8 values in reveal order: Victory / Items / Gold / UnveiledMarks / XPActive / XPBench / BattleStats / Complete
- Sections with no data are silently skipped (UnveiledMarks if 0 marks; XPBench if no benched companions; XPActive if no active data)

#### UVXPBarWidget (Abstract UUserWidget — VXPBarWidget.h/.cpp)
- Reusable per-character animated XP bar; one instance per character in the rewards screen
- `InitializeForCharacter(FVCharacterXPData)` — snaps bar to StartNormalizedXP, sets fill target, fires OnXPBarDataReady (Blueprint sets portrait, name, level)
- `SkipToEnd()` — fires all pending OnLevelUpThresholdCrossed events then snaps to EndNormalizedXP; called by VCombatRewardsWidget during skip
- NativeTick: `FInterpConstantTo` at 1.0/CombatRewardsXPBarFillSeconds (one full bar width per 1.2s)
- Level-up crossing: when bar reaches 1.0 and LevelUpsSignaled < TotalLevelUps — fires OnLevelUpThresholdCrossed(NewLevel), resets to 0.0, retargets 1.0 (more levels) or EndNormalizedXP (last level)
- Final target reached: fires OnXPBarAnimationComplete — Blueprint calls VCombatRewardsWidget::NotifyXPBarComplete(CharacterID)
- `GetCurrentBarFill()` — Blueprint binds this to UProgressBar Percent each tick (do NOT cache)
- Multiple level-ups: each takes a full CombatRewardsXPBarFillSeconds (1.2s) — consistent rhythmic feel

#### UVCombatRewardsWidget (Abstract UUserWidget — VCombatRewardsWidget.h/.cpp)
- Post-combat rewards screen; AddToViewport at CombatRewardsWidgetZOrder (35)
- `ShowRewardsScreen(FVBattleStats, TArray<FVLootResult>, TArray<FVCharacterXPData>)` — entry point; separates XPData into ActiveXPData/BenchXPData, sums gold/marks totals, resets all state, fires OnRewardsScreenOpened + OnSectionRevealed(Victory) + StartSectionStagger
- Section stagger: NativeTick counts down SectionStaggerCountdown (CombatRewardsSectionStaggerSeconds = 0.3s), calls AdvanceSection on expiry
- Gold count-up: NativeTick lerps DisplayGold from 0 to CachedTotalGold over CombatRewardsGoldCountUpSeconds (1.5s) via alpha interpolation; OnGoldCountUpComplete fires then StartSectionStagger
- XP bar sections: no stagger timer — section advances via NotifyXPBarComplete calls; AreAllActiveXPBarsComplete/AreAllBenchXPBarsComplete guards prevent premature advance
- `CanDismiss()` — requires bAllSectionsComplete AND !VExperienceManager::IsDisplayingLevelUp(); VExperienceManager auto-queues level-ups during combat, player must confirm each
- `NotifySkipHeld(DeltaTime)` / `NotifySkipReleased()` — accumulates SkipHoldProgress; `GetSkipHoldProgress()` [0,1] for Blueprint progress indicator; SkipAllAnimations() fires at CombatRewardsSkipHoldSeconds (1.0s) threshold
- `SkipAllAnimations()` — stops all timers, snaps DisplayGold to CachedTotalGold, marks all XP bar counts as complete, jumps CurrentSection to Complete, fires OnSkipAnimationsTriggered + OnReadyToDismiss
- `TryDismiss()` — no-op if !CanDismiss(); fires OnDismissConfirmed (Blueprint closes screen then RemoveFromParent)
- `XPBarWidgetClass TSubclassOf<UVXPBarWidget>` — UPROPERTY EditDefaultsOnly; set in BP_VCombatRewardsWidget class defaults

IMPORTANT — XP already granted: VExperienceManager grants XP during combat (per VLootManager::NotifyEnemyDefeated). By rewards screen time, XP is already in the characters' stats. FVCharacterXPData.StartNormalizedXP/EndNormalizedXP are cosmetic replay data — the bar animation shows what happened, it doesn't grant XP again.

IMPORTANT — XP bar Blueprint wiring: For each character in OnActiveXPBarsReady/OnBenchXPBarsReady — Blueprint calls CreateWidget, InitializeForCharacter, adds to panel, AND binds OnXPBarAnimationComplete → NotifyXPBarComplete(CharacterID). The C++ rewards widget has no direct reference to the bar widgets — all communication is via NotifyXPBarComplete.

IMPORTANT — Level-up widget interaction: VExperienceManager auto-shows VLevelUpWidget at ZOrder 10 when XP is granted during combat. The rewards screen at ZOrder 35 appears above these. CanDismiss() blocks while IsDisplayingLevelUp() is true, ensuring the player sees each level-up confirmation before the rewards screen closes.

IMPORTANT — Battle stats tracking: VCombatComponent has no counters. Battle manager Blueprint must: bind VCombatComponent::OnTurnBegun (increment TurnsCompleted), bind VBreakSystem delegate (increment BreaksLanded), bind VChainReactionSystem::OnChainReactionDetected (increment ChainReactionsTriggered), bind VBurstSystem delegate (increment BurstPhasesUsed), then pass final counts to ShowRewardsScreen.

IMPORTANT — Blueprint setup: Create BP_VXPBarWidget (child of Abstract UVXPBarWidget) — implement OnXPBarDataReady to set portrait/name/level, OnLevelUpThresholdCrossed to flash level number, OnXPBarAnimationComplete to settle bar and call NotifyXPBarComplete. Create BP_VCombatRewardsWidget (child of Abstract UVCombatRewardsWidget), assign XPBarWidgetClass = BP_VXPBarWidget. Battle manager Blueprint creates widget, calls ShowRewardsScreen, adds to viewport at CombatRewardsWidgetZOrder (35).

### Phase 31 — Character Creation Screen

**New files:**
- `Source/Valdruun/Classes/VClassDisplayData.h/.cpp` — new UDataAsset (display-only, not game logic)
- `Source/Valdruun/UI/VCharacterCreationManager.h/.cpp` — UGameInstanceSubsystem orchestrating the 6-screen flow
- `Source/Valdruun/UI/VCharacterCreationWidget.h/.cpp` — master 6-screen container (Back/Next nav)
- `Source/Valdruun/UI/VRaceSelectWidget.h/.cpp` — screens 1 (race grid) + 2 (half-race confirmation)
- `Source/Valdruun/UI/VClassSelectWidget.h/.cpp` — screen 4 (class grid + Progression Preview panel)
- `Source/Valdruun/UI/VWeaponSelectWidget.h/.cpp` — screen 5 (weapon grid, recommended highlights)
- `Source/Valdruun/UI/VOriginSelectWidget.h/.cpp` — screen 6 (4 origin cards, standing bonuses)
- `Source/Valdruun/UI/VCreationPreviewWidget.h/.cpp` — persistent left-panel shadow protagonist preview

**VGameConstants.h additions (Phase 31):** `CharacterCreationWidgetZOrder` (50), `CharacterCreationNameMaxLength` (24), `CharacterCreationOriginCount` (4)
(Pre-existing reused: `ShadowResolutionFrames`=12, `ShadowResolutionDuration`=0.4f, `SignatureSkillMinLevel`=16, `ForbiddenTechniqueMinLevel`=25, `OriginReputationBonus`=5)

**No VTypes.h changes.** `EVCreationScreen` and `FVCreationDraft` are defined in `VCharacterCreationManager.h`; `FVOriginChoiceData` is defined in `VOriginSelectWidget.h` — all widget-local types.

**No save data additions.** Creation choices flow directly into AVProtagonist and VCityStanding/VQuestManager at FinalizeCreation time. No separate creation save state.

**No Build.cs changes.**

#### UVClassDisplayData (new UDataAsset — VClassDisplayData.h)
- Asset naming: `DA_ClassDisplay_Ruinedge` … `DA_ClassDisplay_BloodriteHealer` (11 total)
- Identity fields: ClassType (EVClassType), ClassDisplayName, ClassShortDescription
- Visual fields: ClassPortraitTexture (256×256 recommended), ClassThemeColor (FLinearColor)
- Stat Growth: StatGrowthProfile (FVStatGrowthProfile, mirrors UVClassBase — duplicated for display-only use during creation without a live runtime object), RecommendedWeapons (TArray<EVWeaponType>)
- Progression Preview fields (class card "Progression Preview" panel):
  - MasteryStatDisplayName — e.g. "DEF Mastery at Level 20" (the Lv20 mastery bonus stat +15% base)
  - SignatureSkillName — name only + "Signature" badge (unlocked at SignatureSkillMinLevel=16)
  - ForbiddenTechniqueName — name only + "Forbidden" badge (unlocked at ForbiddenTechniqueMinLevel=25)
  - ForbiddenTechniqueHint — vague 1-line teaser, never reveals full effect
- Helper: `IsWeaponRecommended(EVWeaponType)` — linear search; VWeaponSelectWidget uses this for "Recommended" badge

#### EVCreationScreen + FVCreationDraft (VCharacterCreationManager.h)
- `EVCreationScreen` (7 values): Race/HalfRace/Name/Class/Weapon/Origin/Complete
- `FVCreationDraft`: PrimaryRace+bRaceChosen, HalfRaceVariant (auto-set), CharacterName, ChosenClass+bClassChosen, ChosenWeapon+bWeaponChosen, OriginChoice (-1=unset)
- Explicit selection flags (bRaceChosen/bClassChosen/bWeaponChosen) are REQUIRED because enum defaults are valid values; cannot use "check if default" to detect no-selection

#### UVCharacterCreationManager (UGameInstanceSubsystem)
- `BeginCreation(AVProtagonist*)` — resets draft, caches protagonist, fires OnCreationStarted + OnScreenChanged(Race)
- `AdvanceScreen()` — guards with CanProceedFromCurrentScreen(); calls FinalizeCreation() when advancing from Origin
- `GoBackScreen()` — no-op with Verbose log on Screen 1
- `CanProceedFromCurrentScreen()` — per-screen rules: Race=bRaceChosen, HalfRace=always, Name=Len>=1, Class=bClassChosen, Weapon=bWeaponChosen, Origin=index in [0,4)
- `SetRaceChoice()` — sets race + auto-determines half-race via GetHalfRaceForRace(); fires OnDraftUpdated + OnHalfRaceAutoSelected
- `SetName()` — trims whitespace; calls TrimStartAndEnd(); fires OnDraftUpdated
- `GetHalfRaceForRace(EVRaceType)` — static; fixed 8-way mapping: Rimvael→Frostkin, Aethori→Galeborn, Maren→Tidesoul, Embral→Ashblood, Dwarf→Stonemarked, LuminaeFae→Glimmerborn, Umbrel→Veilborn, Ferali→Wildheart
- `FinalizeCreation()` (private) — 5 steps: (1) apply draft to protagonist (SetCharacterName/SetRace/SetHalfRace/SetClass/SetStartingWeapon), (2) CachedProtagonist->ResolveFromShadow(), (3) ApplyOriginBonus(), (4) clear bCreationActive, (5) broadcast OnCreationComplete
- `ApplyOriginBonus()` (private) — switch on OriginChoice: 0=CityStanding->ModifyStanding(Selmyra,+5), 1=QuestMgr->SetFlag("Origin_Scholar",1), 2=CityStanding->ModifyStanding(Ferakhul,+5), 3=QuestMgr->SetFlag("MarenTidalCourt_Access",1)
- Delegates: OnCreationStarted, OnScreenChanged(Screen), OnDraftUpdated, OnHalfRaceAutoSelected(HalfRace), OnCreationComplete
- CachedCityStanding + CachedQuestManager cached at Initialize(); fail-open (log warning, bonus skipped) if absent

#### UVCharacterCreationWidget (master — Abstract UUserWidget)
- Binds OnScreenChanged → HandleScreenChanged → OnScreenTransitioned (Blueprint animates panel)
- Binds OnCreationComplete → HandleCreationComplete → OnCreationFinished (Blueprint closes)
- Back button hidden on Screen 1: `ShouldShowBackButton()` = CurrentScreen != Race
- Next button enabled: `CanProceedNow()` delegates to manager->CanProceedFromCurrentScreen()
- Name entry (Screen 3): pure Blueprint UMG TextBox — no C++ sub-widget; Blueprint calls SetName() on text commit

#### UVRaceSelectWidget (Abstract UUserWidget — covers Screens 1 and 2)
- Binds OnHalfRaceAutoSelected → HandleHalfRaceAutoSelected → OnHalfRaceReady (Blueprint populates Screen 2 panel)
- `NotifyRaceClicked(Race)` — SetRaceChoice() + OnRaceSelected (card highlight)
- Screen 2 is a confirmation-only screen; no separate C++ widget — VRaceSelectWidget handles both
- `GetHalfRaceForRace(Race)` — delegates to static manager helper; Blueprint can call on hover for preview

#### UVClassSelectWidget (Abstract UUserWidget — Screen 4 + Progression Preview)
- `ClassDisplayDataAssets TMap<uint8, TObjectPtr<UVClassDisplayData>>` — assigned in BP subclass
- `NotifyClassHovered()` — updates preview WITHOUT committing; fires OnClassHovered + BroadcastProgressionPreview
- `NotifyClassClicked()` — calls SetClassChoice() + fires OnClassSelected + BroadcastProgressionPreview
- `NotifyHoverCleared()` — if class already confirmed, restores preview to confirmed class; no event if none confirmed
- `BroadcastProgressionPreview(Class)` (private) — fires OnProgressionPreviewReady with all 3 milestone fields + level constants (no magic numbers)
- `OnProgressionPreviewReady(DisplayData, MasteryDisplayText, SignatureSkillName, SignatureSkillLevel=16, ForbiddenTechniqueName, ForbiddenTechniqueLevel=25, ForbiddenTechniqueHint)` — Blueprint populates the panel

#### UVWeaponSelectWidget (Abstract UUserWidget — Screen 5)
- `ClassDisplayDataAssets TMap<uint8, TObjectPtr<UVClassDisplayData>>` — same map pattern; only reads the confirmed class entry
- `IsWeaponRecommended(Weapon)` — reads confirmed class's display data; calls UVClassDisplayData::IsWeaponRecommended(); returns false safely if no data
- `OnWeaponListReady(EVClassType RecommendedClass)` — Blueprint builds 13 cards + applies badges

#### UVOriginSelectWidget (Abstract UUserWidget — Screen 6)
- `FVOriginChoiceData` USTRUCT (Index, DisplayName, Description, BonusDescription) — defined in this header
- All origin text defined in static `GetOriginData(int32 Index)` — NSLOCTEXT-wrapped, no hardcoded Blueprint strings
- `NativeConstruct` builds TArray of 4 structs and fires OnOriginListReady — Blueprint creates the 4 cards
- `NotifyOriginClicked(Index)` → SetOriginChoice + OnOriginSelected

#### UVCreationPreviewWidget (Abstract UUserWidget — persistent left panel)
- Binds OnDraftUpdated → HandleDraftUpdated → RefreshPreview()
- `RefreshPreview()` — reads full draft; fires OnPreviewUpdated(Race, HalfRace, Name, Class, Weapon, OriginIndex, bRaceChosen, bClassChosen, bWeaponChosen)
- `TriggerShadowResolve()` — fires OnResolveShadow() BlueprintImplementableEvent; Blueprint drives ShadowMPC timeline (12 frames / 0.4s crossfade from shadow to character)
- Shadow protagonist spec: fill #0A0C14, 15% edge transparency, two white eye-light particles (Niagara, subtle pulse)

IMPORTANT — FinalizeCreation protagonist setters: AVProtagonist::SetCharacterName, SetRace, SetHalfRace, SetClass, SetStartingWeapon, and ResolveFromShadow() are assumed to exist from Phase 2. If any setter name differs, update FinalizeCreation() to match.

IMPORTANT — Blueprint trigger: BeginCreation() is called by Elder Bram's dialogue Blueprint when Quest 3 "The Resonance Disc responds" dialogue beat completes (VDialogueManager::OnDialogueEnded fires → Blueprint checks Q3 creation trigger flag → calls GetSubsystem<UVCharacterCreationManager>()->BeginCreation(Protagonist)).

IMPORTANT — Blueprint setup: Create BP_VCharacterCreationManager (child of UVCharacterCreationManager) — no designer properties needed; subsystem auto-registers. Create BP_VCharacterCreationWidget (Abstract) — implement all BlueprintImplementableEvents (OnCreationWidgetReady, OnScreenTransitioned, OnCreationFinished). Create BP_VCreationPreviewWidget, BP_VRaceSelectWidget, BP_VClassSelectWidget (assign ClassDisplayDataAssets TMap with all 11 DA_ClassDisplay_* assets), BP_VWeaponSelectWidget (assign same ClassDisplayDataAssets TMap), BP_VOriginSelectWidget. Master widget creates and nests all sub-widgets in OnCreationWidgetReady. Use CharacterCreationWidgetZOrder (50) when adding to viewport.

### Phase 32 — Battle Formation Screen

**New files:**
- `Source/Valdruun/UI/VFormationSlotWidget.h/.cpp` — one cell in the 3×3 grid
- `Source/Valdruun/UI/VFormationWidget.h/.cpp` — the full formation screen manager

**Modified files:** `VEncounterData.h` (bShowFormationScreen field), `VGameConstants.h` (Phase 32 constants block)

**VGameConstants.h additions (Phase 32):** `FormationWidgetZOrder` (45), `FormationPartySize` (3), `FormationRowCount` (3)

**No VTypes.h changes.** `FVFormationEntry` is defined in VFormationSlotWidget.h (both widgets use it; VFormationWidget includes VFormationSlotWidget anyway).

**No save data additions.** Formation state lives on `AVBaseCharacter::BattleRow` which is written at confirm. The existing BattleRow field from Phase 2 is the persisted source of truth.

**No Build.cs changes.**

#### VEncounterData.h modification (Phase 32)
- `bool bShowFormationScreen = false` UPROPERTY added in the `Encounter|Formation` category, after `bIsBossEncounter`
- Enables formation screen for boss fights and important story encounters where positioning matters
- When false: combat starts immediately using each character's current BattleRow

#### FVFormationEntry (USTRUCT — VFormationSlotWidget.h)
- One party member's current formation assignment; VFormationWidget owns a TArray (max 3)
- Fields: CharacterID (FName, "Protagonist" for protagonist, VCompanionIDs constants for companions), DisplayName, PortraitTexture (null for shadow protagonist), AssignedRow (EVBattleRow), CharacterClass (EVClassType for recommended-row badge), bIsProtagonist (bool)
- Defined in VFormationSlotWidget.h because the slot widget is the primary consumer; VFormationWidget includes the slot header anyway

#### UVFormationSlotWidget (Abstract UUserWidget — VFormationSlotWidget.h/.cpp)
- One cell in the 3×3 grid; knows its (Row, Column) coordinates after InitializeSlot()
- `InitializeSlot(EVBattleRow, int32)` — sets coordinates, guards bInitialized, fires OnSlotDataReady with empty state
- `SetOccupant(FVFormationEntry)` — computes bShowRecommendedBadge via GetRecommendedRowForClass(), fires OnSlotDataReady
- `ClearOccupant()` — fires OnSlotDataReady with bIsOccupied=false
- `SetSelected(bool)` — no-op guard, fires OnSelectionChanged; managed entirely by VFormationWidget
- `SetDragTarget(bool)` — no-op guard, fires OnDragTargetStateChanged
- `GetRowTooltipText(EVBattleRow) static` — reads MeleeDamageVanguard/Mid/Rearguard + MagicDamageVanguard/MidRear + DefenseBonusMid/Rearguard from VGameConstants; returns NSLOCTEXT FText; Rearguard uses "Ranged 100%" per GDD § 3.3
- `GetRowDisplayName(EVBattleRow) static` — returns NSLOCTEXT short name ("Vanguard"/"Mid"/"Rearguard")
- `GetRecommendedRowForClass(EVClassType) static` — 11-class mapping per GDD § 3.3 + § 4: Vanguard={Gravewarden, Ruinedge, Mirrorclad}, Mid={Nullhunter, Voidtracker, ResonanceBlade, Stormcaller}, Rearguard={Loomcaster, Spiritcaller, Veilthread, BloodriteHealer}
- `NativeOnSlotClicked()` — BlueprintCallable; Blueprint button's OnClicked calls this; broadcasts OnSlotClicked(Row, Column, CharacterID)
- Delegate: `FVOnSlotClicked(EVBattleRow SlotRow, int32 SlotColumn, FName CharacterID)` → OnSlotClicked
- BlueprintImplementableEvents: OnSlotDataReady(bIsOccupied, CharacterID, DisplayName, Portrait, bShowRecommendedBadge), OnSelectionChanged(bool), OnDragTargetStateChanged(bool)

#### UVFormationWidget (Abstract UUserWidget — VFormationWidget.h/.cpp)
- The full formation screen; opened by VEncounterManager (pre-encounter) or pause menu Blueprint
- `OpenFormationScreen(UVEncounterData*)` — BuildFormationFromActiveParty() → fires OnFormationScreenOpened(PendingFormation); EncounterData may be null (pause menu path)
- `ConfirmFormation()` — CommitFormationToCharacters() → OnFormationConfirmed.Broadcast()
- `SkipFormation()` — ApplyDefaultFormation() → CommitFormationToCharacters() → OnFormationSkipped.Broadcast()
- `CancelFormation()` — no commit, ClearSelection(), OnFormationCancelled.Broadcast() (pause menu only)
- `RegisterSlotWidget(Slot, Row, Column)` — called by Blueprint for each of the 9 cells after OnFormationScreenOpened; calls Slot->InitializeSlot(), binds Slot->OnSlotClicked delegate, stores in SlotGrid flat array, calls RefreshSlotsForColumn()
- Grid storage: `TArray<TObjectPtr<UVFormationSlotWidget>> SlotGrid` — flat array, index = (RowInt × FormationPartySize) + Column; pre-filled with nullptr in OpenFormationScreen()
- `HandleSlotClicked(Row, Column, CharacterID)` — 5-case state machine: (1) same slot deselects, (2) different row same column → MoveCharacterToRow, (3) nothing selected + occupied → select, (4) different column → ignored (columns fixed), (5) empty with nothing selected → ignored
- `HandleDragDrop(Column, SourceRow, TargetRow)` — calls MoveCharacterToRow then ClearSelection
- `MoveFocusByDelta(DeltaRow, DeltaColumn)` — wraps at grid edges, fires OnFocusCellChanged
- `ConfirmFocusedSlot()` — fires HandleSlotClicked for the focused cell (gamepad confirm)
- `BuildFormationFromActiveParty()` — reads protagonist via PlayerController→GetPawn()→Cast<AVProtagonist>; reads companions via VCompanionManager::GetActiveParty() + GetCompanionDisplayData(); reads existing BattleRow from VExperienceManager::GetRegisteredCharacter()→BattleRow; uses "neutral" portrait key from VCompanionDisplayData::PortraitTextures; shadow protagonist gets DisplayName="???" + null portrait
- `ApplyDefaultFormation()` — index 0=Vanguard, index 1=Mid, index 2=Rearguard (GDD § 3.3 default)
- `CommitFormationToCharacters()` — protagonist: PC→GetPawn()→Cast<AVProtagonist>→BattleRow; companions: VExperienceManager::GetRegisteredCharacter()→BattleRow
- `MoveCharacterToRow(Column, FromRow, ToRow)` — each column has one character, so it's always a pure move (no in-column swap is possible), fires OnFormationRowChanged
- `RefreshSlotsForColumn(Column)` — walks all 3 rows, calls SetOccupant() on the occupied row, ClearOccupant() on the other two
- `GetRecommendedRowForClass(EVClassType) static BlueprintPure` — delegates to UVFormationSlotWidget::GetRecommendedRowForClass() (one source of truth)
- Delegates: OnFormationConfirmed, OnFormationSkipped, OnFormationCancelled (all no-param multicast)
- BlueprintImplementableEvents: OnFormationScreenOpened(FormationEntries), OnFormationRowChanged(MovedID, FromRow, ToRow, SwappedID), OnFocusCellChanged(NewRow, NewColumn)

IMPORTANT — Column model: each character occupies one column permanently (Protagonist=0, Companion0=1, Companion1=2). Rows are what the player changes. Cross-column swaps are not allowed and are silently ignored by HandleSlotClicked. MoveCharacterToRow operates within a single column only.

IMPORTANT — Shadow protagonist portrait: PortraitTexture=nullptr for bIsShadow=true. Blueprint's OnSlotDataReady must show a silhouette placeholder when Portrait is null. Follows the same pattern as VFormationSlotWidget header doc comment.

IMPORTANT — Blueprint setup: Create BP_VFormationSlotWidget (child of Abstract UVFormationSlotWidget) — implement OnSlotDataReady (portrait card vs empty placeholder), OnSelectionChanged (selection ring animation), OnDragTargetStateChanged (drop-target border). Create BP_VFormationWidget (child of Abstract UVFormationWidget) — implement OnFormationScreenOpened (create 9 slots, call RegisterSlotWidget for each), OnFormationRowChanged (slide card animation). Open from VEncounterManager::OnEncounterInitiated when bShowFormationScreen=true. Use FormationWidgetZOrder (45). Bind OnFormationConfirmed to continue the encounter flow.

IMPORTANT — Pause menu path: when the player opens formation from the pause menu mid-exploration, pass null EncounterData. ConfirmFormation() still writes BattleRow to characters. CancelFormation() is available only on this path — VEncounterManager's pre-encounter path should not expose a cancel option (player must choose confirm or skip).

### Phase 33 — In-Combat Skill Menu + Patch B (Game Speed Multiplier System)

#### Phase 33 Base — VInCombatSkillMenuWidget + VSkillNode Patch

**New files:** `Source/Valdruun/UI/VInCombatSkillMenuWidget.h/.cpp`
**Modified files:** `VSkillNode.h` (Phase 49 preview fields + EVTargetScope field), `VTypes.h` (EVTargetScope + EVGameSpeedContext enums)

**VTypes.h additions:**
- `EVGameSpeedContext` (4 values: Combat/Dialogue/Overworld/Cutscene) — identifies which speed context is being set or queried
- `EVTargetScope` (8 values: SingleEnemy/AllEnemies/VanguardRow/MidRow/RearguardRow/Self/SingleAlly/AllAllies) — describes who a skill can target; used by VInCombatSkillMenuWidget hover panel

**VSkillNode.h additions (two new UPROPERTY sections):**
- **TargetScope** (EVTargetScope, EditDefaultsOnly, Combat Properties section) — ranges inline with other combat fields
- **PHASE 49 PREVIEW FIELDS section** (11 designer-set editorial fields):
  - `bool bIsDamageSkill`, `bIsMagicSkill`, `bIsHealingSkill`, `bIsReviveSkill`, `bIsBuffSkill`, `bIsRepositionSkill`
  - `float PowerMultiplier` (ClampMin=0.1, ClampMax=10.0, default 1.0) — rough power indicator for hover panel math
  - `FText BuffStatChangeDescription` — e.g. "+30% DEF for 2 turns"
  - `EVBattleRow RepositionTargetRow` (EditCondition: bIsRepositionSkill)
  - `EVStatusEffect AppliedStatusEffect`, `int32 StatusEffectDuration`
  - All fields use EditCondition meta so irrelevant fields collapse in the editor
  - NOTE: these are editorial/display data only; Phase 49 (VDamageCalculator) replaces the hover preview with authoritative math

**UVInCombatSkillMenuWidget** (Abstract UUserWidget):
- Manages the in-combat skill selection overlay; one instance mounted on VHUD
- `FVSkillHoverPreviewData` USTRUCT — all fields needed by the hover panel: SkillName, Description, MPCost, bCostsAllMP, bIsForbiddenTechnique, DamageMin/Max, BreakTargetsCount, HealEstimate, StatusEffectName/Duration, RepositionRow, TargetScopeText
- `OpenSkillMenu(AVBaseCharacter*, TArray<UVSkillNode*>)` — takes the acting character + filtered available skills (SP gate + equipped weapon gate must be applied by the caller); fires OnSkillMenuOpened
- `CloseSkillMenu()` — fires OnSkillMenuClosed, clears CachedCharacter + AvailableSkills
- `SelectSkill(UVSkillNode*)` — broadcasts OnSkillSelected(SkillNode); does not close the menu automatically — Battle Manager Blueprint handles close-on-select timing
- `HandleSkillHovered(UVSkillNode*)` — builds FVSkillHoverPreviewData via BuildHoverPreview(), fires OnSkillHoverDataReady; no-op if same node
- `HandleSkillUnhovered()` — fires OnSkillHoverCleared
- `BuildHoverPreview(UVSkillNode*, AVBaseCharacter*) const` (private) — populates preview struct from Phase 49 preview fields + Phase 49 math stub (reads ATK/MAG vs DEF/RES with Phase 49 TODO comment)
- `BuildTargetScopeText(EVTargetScope) const` (private) — switch returning NSLOCTEXT string for each scope value
- `FillDamageEstimate(FVSkillHoverPreviewData&, UVSkillNode*, AVBaseCharacter*) const` (private) — simplified ATK×Power vs DEF for physical, MAG×Power vs RES for magic; clamped ≥ 1; ±15% for min/max spread
- `FillBreakPreview(FVSkillHoverPreviewData&, UVSkillNode*, AVBaseCharacter*) const` (private) — checks VBreakSystem::ShieldLayers.Contains(SkillElement) on a single target; counts matches; "Phase 35: multi-target break preview pending"
- `GetMeleeMultiplierForRow(EVBattleRow) static` / `GetDefenseBonusForRow(EVBattleRow) static` — static private helpers read from VGameConstants (MeleeDamageVanguard/Mid/Rearguard and DefenseBonusMid/Rearguard constants); used by FillDamageEstimate to scale estimates by current target row
- `RefreshIntentIcons()` — returns Unknown for all slots; Phase 35 TODO comment (VTacticalAdvisorSystem not yet implemented)
- Delegates: `FVOnSkillSelected(UVSkillNode*)` → OnSkillSelected; BlueprintImplementableEvents: OnSkillMenuOpened, OnSkillMenuClosed, OnSkillHoverDataReady(PreviewData), OnSkillHoverCleared, OnSkillUnavailable(FText Reason)
- IMPORTANT — MPCost vs SPCost: SkillNode::MPCost is the in-combat mana cost (float → rounded); SkillNode::SPCost is the unlock cost in skill points. The hover panel displays MPCost. Never use SPCost for runtime cost display.
- IMPORTANT — IsAllMPSkill(): Forbidden Technique nodes cost all remaining MP, indicated by SkillNode::IsAllMPSkill() (NodeType == ForbiddenTechnique). Use this; bIsForbiddenTechnique does not exist on VSkillNode.
- IMPORTANT — VBreakSystem API: The only public shield data is `UPROPERTY BlueprintReadOnly TArray<EVElementType> ShieldLayers`. There is no GetShieldCount() or HasShieldElement() — use ShieldLayers.Num() and ShieldLayers.Contains() directly.

---

#### Phase 33 Patch B — Game Speed Multiplier System

**New files:** `Source/Valdruun/Core/VGameSpeedManager.h/.cpp`, `Source/Valdruun/Characters/VAnimationStateComponent.h/.cpp`
**Modified files:** `VHUD.h/.cpp`, `VCombatComponent.h/.cpp`, `VDialogueWidget.h/.cpp`, `VSettingsWidget.h/.cpp`

**VGameConstants.h additions (Phase 33 Patch B):**
- `GameSpeedNormal` (1.0f), `GameSpeedFast` (1.5f), `GameSpeedFaster` (2.0f), `GameSpeedMax` (3.0f) — valid Combat steps
- `DialogueSpeedInstant` (0.0f) — special value meaning auto-advance fires on the next tick
- `GameSpeedLocked` (1.0f) — always-1× value applied during locked moments (informational constant, not a runtime sentinel)
- `CombatTurnTransitionDelay`, `CombatEnemyActionDelay`, `CombatSpeedMinDelay` (0.05f) — used by VGameSpeedManager::GetTurnTransitionDelay/GetEnemyActionDelay

**FVSettingsSaveData additions (VValdruunSaveGame.h):**
- `float SavedCombatSpeed` (default 1.0f)
- `float SavedDialogueSpeed` (default 1.0f)
- `float SavedOverworldSpeed` (default 1.0f)
- `float SavedCutsceneSpeed` (default 1.0f)

#### UVGameSpeedManager (UGameInstanceSubsystem — Core/VGameSpeedManager.h/.cpp)
- `Initialize()` — reads the four speed values from VValdruunGameInstance::GetCurrentSettings() and calls SetSpeedFromSettings(); binds nothing (external objects bind TO its delegate, not the reverse)
- `Deinitialize()` — no delegate cleanup required; external bindings via OnGameSpeedChanged are managed by the binding objects
- `GetEffectiveMultiplier(EVGameSpeedContext)` — returns 1.0 if LockCount > 0, else returns SpeedSettings[context] (the player's raw setting)
- `GetRawMultiplier(EVGameSpeedContext)` — always returns SpeedSettings[context], bypassing lock; for the Settings UI to display the player's saved preference even during a locked moment
- `SetSpeedMultiplier(EVGameSpeedContext, float)` — validates via ValidateSpeedValue(), stores, calls BroadcastSpeedChanged(context)
- `SetSpeedFromSettings(Combat, Dialogue, Overworld, Cutscene)` — four separate SetSpeedMultiplier calls; used by VValdruunGameInstance::ApplySettings()
- `NotifyLockedMomentStarted(FName Reason)` — increments LockCount; if 0→1 (first lock), broadcasts all four contexts at 1.0; logs the reason for debugging nested locks
- `NotifyLockedMomentEnded(FName Reason)` — decrements LockCount (floor 0); if 1→0 (final unlock), broadcasts all four contexts at their actual settings; nested locks (LockCount > 1 after decrement) do nothing
- `IsSpeedLocked()` — returns LockCount > 0
- `GetTurnTransitionDelay()` — `FMath::Max(CombatSpeedMinDelay, CombatTurnTransitionDelay / GetEffectiveMultiplier(Combat))`
- `GetEnemyActionDelay()` — same pattern with CombatEnemyActionDelay
- `IsDialogueInstant()` — returns FMath::IsNearlyZero(GetEffectiveMultiplier(Dialogue))
- `ValidateSpeedValue(EVGameSpeedContext, float)` (private) — snaps to nearest valid discrete step: Combat={1.0,1.5,2.0,3.0}, Dialogue={0.0,1.0,1.5,2.0} (default snap to 1.0, not 0.0/Instant), Overworld={1.0,1.5,2.0}, Cutscene={1.0,1.5,2.0}
- `BroadcastSpeedChanged(EVGameSpeedContext)` (private) — fires `OnGameSpeedChanged.Broadcast(Context, GetEffectiveMultiplier(Context))`
- Private: `float SpeedSettings[4]` (indexed by EVGameSpeedContext cast to int32); `int32 LockCount` (counts nested locked moments)
- Delegate: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnGameSpeedChanged, EVGameSpeedContext, Context, float, NewEffectiveMultiplier)` → `OnGameSpeedChanged`
- Locked moments that must call NotifyLockedMomentStarted: boss phase transitions, Burst Phase window, Sevenfold Motif playback, True Ending cutscene, death sequence

IMPORTANT — Re-entrant lock design: two systems can start a locked moment simultaneously (e.g. Burst Phase starts during a boss phase transition). LockCount handles this — speed resumes only when both are resolved. Always pass a unique FName reason for debugging.

IMPORTANT — VValdruunGameInstance::ApplySettings() must call `GetSubsystem<UVGameSpeedManager>()->SetSpeedFromSettings(...)` after applying other settings. This is a Phase 59 Blueprint hookup for the GameInstance's existing ApplySettings path.

#### VHUD additions (VHud.h/.cpp — Phase 33 Patch B)
- `ToggleCombatSpeed()` (BlueprintCallable) — cycles raw multiplier 1.0→1.5→2.0→3.0→1.0; no-op if VGameSpeedManager absent or IsSpeedLocked(); calls SetSpeedMultiplier(Combat, Next)
- `GetCurrentCombatSpeed()` (BlueprintPure) — returns VGameSpeedManager::GetRawMultiplier(Combat), or 1.0 if absent
- `GetCombatSpeedLabelText()` (BlueprintPure) — returns NSLOCTEXT FText "1×"/"1.5×"/"2×"/"3×" using Unicode × (U+00D7); any unmapped value returns "1×"
- `OnCombatSpeedChanged(float NewMultiplier)` (BlueprintImplementableEvent) — Blueprint updates the speed button label and plays a brief pulse animation

#### VCombatComponent additions (VCombatComponent.h/.cpp — Phase 33 Patch B)
- `GetTurnTransitionDelay()` (BlueprintPure, Category="Combat|Speed") — delegates to VGameSpeedManager::GetTurnTransitionDelay(); falls back to ValdruunConstants::CombatTurnTransitionDelay if subsystem absent
- `GetEnemyActionDelay()` (BlueprintPure, Category="Combat|Speed") — delegates to VGameSpeedManager::GetEnemyActionDelay(); falls back to ValdruunConstants::CombatEnemyActionDelay if subsystem absent
- IMPORTANT — Battle Manager Blueprint must use these helpers instead of hardcoded delays for turn timing. No direct access to VGameSpeedManager is needed from Blueprint.

#### VDialogueWidget additions (VDialogueWidget.h/.cpp — Phase 33 Patch B)
- `GetDialogueSpeedMultiplier()` (private, const) — reads VGameSpeedManager::GetEffectiveMultiplier(Dialogue); returns 1.0 if subsystem absent (fail-open)
- `NativeTick` modified: reads speed multiplier each tick; if IsNearlyZero(multiplier) → Instant mode fires AdvanceLinear immediately on the first tick without a countdown; otherwise `AutoAdvanceTimer -= InDeltaTime * SpeedMultiplier` (multiplier >1 drains faster)

#### UVAnimationStateComponent (UActorComponent — Characters/VAnimationStateComponent.h/.cpp)
- ClassGroup="Characters", BlueprintSpawnableComponent; PrimaryComponentTick.bCanEverTick=false (delegate-driven, no per-frame polling)
- `BeginPlay` — caches VGameSpeedManager via GetOwner()->GetGameInstance()->GetSubsystem<>; binds HandleGameSpeedChanged to OnGameSpeedChanged; applies current Overworld multiplier immediately (character may be spawning after speed was already set)
- `EndPlay` — unbinds HandleGameSpeedChanged to prevent stale callbacks after actor ends
- `SetSpineComponent(UActorComponent*)` — caches via TWeakObjectPtr; calls ApplyTimeScale(CurrentTimeScale) immediately so the Spine skeleton starts at the correct rate on first assignment; Blueprint calls this in its BeginPlay after the Spine component is available
- `GetCurrentTimeScale()` (BlueprintPure) — returns CurrentTimeScale
- `SetTimeScaleOverride(float)` (BlueprintCallable) — clamps to [0, 10], calls ApplyTimeScale; for one-off skill animations or special effects; call ApplySpeedManagerTimeScale() to restore manager-driven value
- `ApplySpeedManagerTimeScale()` (BlueprintCallable) — re-reads VGameSpeedManager::GetEffectiveMultiplier(Overworld) and applies it; call after any SetTimeScaleOverride to clean up
- `OnTimeScaleChanged(float NewTimeScale)` (BlueprintImplementableEvent) — Blueprint calls USpineSkeletonComponent::SetTimeScale(NewTimeScale) here; C++ cannot call Spine methods directly (avoids hard plugin dependency)
- `HandleGameSpeedChanged(EVGameSpeedContext, float)` (private UFUNCTION) — early-return if Context != Overworld; combat animations play at 1× always (turn timing is controlled by VCombatComponent::GetTurnTransitionDelay, not animation rate)
- `ApplyTimeScale(float)` (private) — sets CurrentTimeScale; fires OnTimeScaleChanged; all time scale changes route through here
- Private: `TWeakObjectPtr<UActorComponent> CachedSpineComponent`, `float CurrentTimeScale = 1.0f`
- DO NOT add a hard `#include` of Spine headers — Spine is a plugin that may not be present in all build configurations

#### VSettingsWidget additions (VSettingsWidget.h/.cpp — Phase 33 Patch B)
- `SetPendingCombatSpeed(float)`, `SetPendingDialogueSpeed(float)`, `SetPendingOverworldSpeed(float)`, `SetPendingCutsceneSpeed(float)` (BlueprintCallable, Category="Settings|Speed") — store values in PendingSettings; sanity-warn for values outside [0,10]; validation to discrete steps happens in VGameSpeedManager on ApplySettings
- `ResetSpeedToDefault()` (BlueprintCallable, Category="Settings|Speed") — sets all four to GameSpeedNormal (1.0f); fires OnSpeedSettingsReset; does NOT apply to game — player must still Confirm
- `OnSpeedSettingsReset()` (BlueprintImplementableEvent, Category="Settings|Speed") — Blueprint resets the four toggle buttons to their 1× display state without the player clicking each

IMPORTANT — Blueprint setup (all Patch B): Create BP_VGameSpeedManager (child of UVGameSpeedManager) — no designer fields needed; subsystem auto-registers. Assign four speed toggles in BP_VSettingsWidget (Gameplay section) to call SetPendingCombat/Dialogue/Overworld/CutsceneSpeed. Add Reset button calling ResetSpeedToDefault. Attach UVAnimationStateComponent to BP_VBaseCharacter; implement OnTimeScaleChanged to call Spine::SetTimeScale. VHUD toggle button calls ToggleCombatSpeed and binds OnCombatSpeedChanged for label refresh. Call NotifyLockedMomentStarted/Ended from battle manager (Burst Phase), VCinematicManager Blueprint (cutscene), and boss phase transition Blueprint.

### Phase 34 — Chain Reaction Tracker

**New files:** `Source/Valdruun/Combat/VChainReactionData.h`, `VChainReactionTracker.h/.cpp`, `Source/Valdruun/UI/VChainReactionWidget.h/.cpp`
**Modified files:** `VTypes.h` (EVChainTargets enum), `VGameConstants.h` (Phase 34 constants block)

**VTypes.h additions:**
- `EVChainTargets` (3 values: Single/Row/All) — describes which enemies receive a chain reaction's bonus damage and status effect

**VGameConstants.h additions (Phase 34):**
- `ChainReactionNotificationSeconds` (2.0f) — how long each chain flash banner displays before auto-dismissing
- `WeaveReactionCount` (4) — total number of distinct Loomcaster Weave Reactions; used for "The True Weave" achievement check
- `ChainReactionWidgetZOrder` (30) — sits above the combat HUD (ZOrder 0) but below the skill menu overlays

**How this differs from VChainReactionSystem (existing architecture fix):**
- `VChainReactionSystem` — status-based chains (Frozen + Fire hit = Melt); uses a short round-based event history; cleared each round
- `VChainReactionTracker` — element-sequence chains (Character A's LAST element was Fire → Character B NOW uses Ice = Glacial Burst); tracks the last action per party member persistently across the entire battle; intended for the four Loomcaster Weave Reactions

Both attach to the battle manager actor as UActorComponent. Both broadcast their own delegates. The battle manager Blueprint binds to both.

#### UVChainReactionData (new UDataAsset — VChainReactionData.h)
- Asset naming: `DA_Chain_<ChainID>` (e.g. DA_Chain_GlacialBurst, DA_Chain_Stormtide)
- **Identity:** ChainID (FName, unique key), ChainDisplayName (FText, shown in widget banner)
- **Trigger:** TriggerSkills (TArray<FName>, empty = element-only match), TriggerElements (TArray<EVElementType>, must have exactly 2: [0]=setup, [1]=trigger), OwningClass (EVClassType, default Loomcaster — attribution/UI only, not a restriction), bIsCrossParty (bool, true = requires two different party members), bIsWeaveReaction (bool, true for the four Loomcaster chains)
- **Effect:** EffectDescription (FText), BonusDamageMultiplier (float, 1.0–10.0), AppliedStatusEffect (EVStatusEffect), StatusEffectDuration (int32, EditCondition: status != None), AffectedTargets (EVChainTargets), MomentumBonus (float, 0–100)
- **Visual:** SetupElementIcon (UTexture2D*, left icon in widget), TriggerElementIcon (UTexture2D*, right icon), BannerColor (FLinearColor)
- IMPORTANT — Lightning→Air: GDD Stormtide is "Water + Lightning" but EVElementType has no Lightning. Correct code mapping is Water+Air (Stormcaller is the storm/air class). Fully documented in VGameConstants.h comment and the data asset header.

**The four Loomcaster Weave Reactions (bIsWeaveReaction = true):**
| Chain | TriggerElements | BonusDamageMultiplier | AffectedTargets | AppliedStatusEffect |
|---|---|---|---|---|
| Glacial Burst | [Fire, Ice] | 2.5 | All | Frozen |
| Stormtide | [Water, Air] | 2.0 | All | Slow |
| Null Pulse | [Light, Shadow] | 1.8 | All | Blind |
| Erosion Gale | [Earth, Air] | 2.2 | All | Brunt |

#### FVLastCharacterAction (internal USTRUCT — VChainReactionTracker.h)
- Stores the most recent skill action taken by one party member
- Fields: Character (TWeakObjectPtr<AVBaseCharacter> — safe if character dies), LastElement (EVElementType, None = hasn't acted yet), LastSkillID (FName, NAME_None = hasn't acted yet)
- One entry per active party member in LastActionPerCharacter; found by scanning for Character pointer equality

#### UVChainReactionTracker (UActorComponent — VChainReactionTracker.h/.cpp)
- `ClassGroup="Combat"`, BlueprintSpawnableComponent; `PrimaryComponentTick.bCanEverTick = false` (event-driven)
- Delegate: `FVOnChainReactionFired(UVChainReactionData* ChainData, AVBaseCharacter* Attacker, AVBaseCharacter* Target)` → OnChainReactionFired
- **Setup API:**
  - `RegisterChainData(UVChainReactionData*)` — validates non-null, non-empty ChainID, ≥2 TriggerElements, no duplicate ChainID; appends to RegisteredChains; logs warning on any validation failure
  - `ResetForNewBattle()` — clears RegisteredChains, LastActionPerCharacter, FiredWeaveReactionIDs, bTrueWeaveAchievementFired, CachedMomentumGauge
  - `SetMomentumGauge(UVMomentumGauge*)` — stores as TWeakObjectPtr; warns if null (chains will fire without momentum award)
- **Per-skill recording:**
  - `RecordCharacterAction(Character, SkillID, ElementUsed, Target)` — call AFTER each skill resolves (damage + status already applied); for party members only
  - Critical ordering: (1) PruneDeadCharacters → (2) FindMatchingChain (scans existing history) → (3) update this character's record → (4) ExecuteChain if match found
  - FindMatchingChain is called BEFORE the record is updated to prevent a character matching their own just-used element as the "setup"
- **Query API:** GetRegisteredChainCount(), GetWeaveReactionsThisBattle() → TArray<FName>, AreAllWeaveReactionsFired() → bool
- **Private helpers:**
  - `FindMatchingChain(Character, SkillID, ElementUsed) const` — checks TriggerElements[1] matches current element; checks TriggerSkills[1] if defined; scans LastActionPerCharacter for a DIFFERENT character whose LastElement == TriggerElements[0] (and optionally LastSkillID == TriggerSkills[0]); returns first match or nullptr
  - `ExecuteChain(ChainData, Attacker, Target)` — (1) broadcasts OnChainReactionFired, (2) VMomentumGauge::AddMomentum(ChainData->MomentumBonus), (3) adds ChainID to FiredWeaveReactionIDs if bIsWeaveReaction, (4) NotifyCombatConditionMet("Notify_TheTrueWeave") when all 4 Weave Reactions fired and !bTrueWeaveAchievementFired
  - `FindOrAddActionRecord(Character)` — linear scan of LastActionPerCharacter; creates new entry if not found; returns mutable reference
  - `PruneDeadCharacters()` — removes entries whose Character TWeakObjectPtr is stale (actor garbage collected); called at top of RecordCharacterAction
  - `GetAchievementManager() const` — GetOwner() → GetGameInstance() → GetSubsystem<UVAchievementManager>(); returns nullptr with warning if absent
- **Private state:** RegisteredChains (TArray<TObjectPtr<UVChainReactionData>>), LastActionPerCharacter (TArray<FVLastCharacterAction>), FiredWeaveReactionIDs (TSet<FName>), CachedMomentumGauge (TWeakObjectPtr<UVMomentumGauge>), bTrueWeaveAchievementFired (bool)

#### UVChainReactionWidget (Abstract UUserWidget — UI/VChainReactionWidget.h/.cpp)
- Flash notification shown when a chain reaction fires; supports a built-in display queue
- **Lifecycle:** NativeConstruct sets NotificationDuration = ChainReactionNotificationSeconds (2.0f); NativeTick counts DismissCountdown down and fires OnAutoDismiss() when it hits 0; sets bChainActive=false before firing so NativeTick stops counting during exit animation
- **Public API:**
  - `ShowChain(UVChainReactionData*)` — if idle: DisplayChain() immediately; if already showing: appends to PendingChains TArray
  - `DismissAndShowNext()` — Blueprint calls this from OnAutoDismiss after exit animation; clears current data; pops PendingChains[0] and DisplayChain() it, or fires OnAllChainsDismissed() if queue empty
  - `GetDismissProgress()` — returns (elapsed / NotificationDuration) clamped [0,1]; goes 0→1 as timer counts down; Blueprint binds to progress bar Percent each tick
  - `GetPendingChainCount()` — count of chains waiting in queue; readable by battle manager for combo counter badge
  - `GetCurrentChainData()` — DataAsset for the currently-showing chain; null when idle
- **BlueprintImplementableEvents:** OnChainDataReady(ChainData) — populate icons, name, color, play entrance anim; OnAutoDismiss() — play exit anim, MUST call DismissAndShowNext() at end; OnAllChainsDismissed() — hide or RemoveFromParent
- **Private state:** CurrentChainData, PendingChains, bChainActive, DismissCountdown
- **Private helper:** DisplayChain(ChainData) — sets CurrentChainData, resets DismissCountdown to NotificationDuration, sets bChainActive=true, fires OnChainDataReady

IMPORTANT — Momentum award: VChainReactionTracker calls VMomentumGauge::AddMomentum(ChainData->MomentumBonus) directly when a chain fires. The battle manager Blueprint does NOT need to call VCombatComponent::NotifyChainReaction() for DataAsset-driven chains — this prevents double-counting.

IMPORTANT — "The True Weave" achievement: fires automatically via VChainReactionTracker::ExecuteChain when all 4 Weave Reactions (bIsWeaveReaction=true) have fired in one battle. The achievement condition string is "Notify_TheTrueWeave". bTrueWeaveAchievementFired prevents re-notification if a 5th bIsWeaveReaction chain somehow fires.

IMPORTANT — Widget queue contract: Blueprint MUST call DismissAndShowNext() after its OnAutoDismiss exit animation finishes. Failing to call it leaves the queue permanently stalled. Each OnAutoDismiss is one call, one DismissAndShowNext.

IMPORTANT — Blueprint setup: Battle manager Blueprint binds OnChainReactionFired. On fire: create or reuse UVChainReactionWidget → call ShowChain(ChainData) → AddToViewport at ChainReactionWidgetZOrder (30) if not already added. The widget handles all queuing internally — do not manage a separate queue in Blueprint. Register all DA_Chain_* DataAssets via RegisterChainData() at combat start. Call SetMomentumGauge() at the same time. Call ResetForNewBattle() at combat end.

### Phase 35 — Skill State Tracker + Patch J (Skill & Weapon Combat Display Data)

**New files:** `Source/Valdruun/Classes/VSkillStateTracker.h/.cpp`, `Source/Valdruun/UI/VSkillSlotWidget.h/.cpp`
**Modified files:** `Source/Valdruun/Classes/VSkillNode.h` (EVSkillActionSlot enum + ActionSlotType + CooldownTurns + 7 Patch J display fields), `Source/Valdruun/Items/VWeaponData.h` (5 Patch J display fields), `VTypes.h` (no new enums), `VGameConstants.h` (Phase 35 constants block)

**VGameConstants.h additions (Phase 35):** `SkillMaxCooldownTurns` (5), `ForbiddenTechniqueMP_DrainFraction` (1.0f — drains all MP), `SignatureSkillMinLevel` already existed (16), `ForbiddenTechniqueMinLevel` already existed (25)

**No VTypes.h additions.** `EVSkillUnavailableReason` (8 values) and `EVSkillActionSlot` (3 values) are defined in their respective headers — VSkillStateTracker.h and VSkillNode.h.

**No save data additions.** Skill cooldowns and ForbiddenTechniqueUsedThisBattle are battle-session state only; they reset at ResetForNewBattle(). They are NOT persisted.

**No Build.cs changes.**

#### EVSkillActionSlot (defined in VSkillNode.h)
- 3 values: `Primary` (offensive/attacks), `Quick` (buffs/repositions), `Passive` (always-on, never manually activated)
- Added to VSkillNode as `ActionSlotType UPROPERTY` — determines which of the character's 3 action economy slots is consumed by this skill
- RefreshAvailability() reads `CombatComponent->bPrimaryActionUsed` or `bQuickActionUsed` based on ActionSlotType; Passive skills always have UnavailableReason = IsPassive regardless of slot state

#### Patch J — VSkillNode display fields (7 new UPROPERTYs, category "Display (Patch J)")
- `SkillIcon` (UTexture2D*) — slot icon; null = Blueprint fallback grey icon
- `SkillIconColor` (FLinearColor, default White) — tint multiplied by Blueprint over the icon
- `TooltipIllustration` (UTexture2D*) — larger art for the hover preview panel; null = text only
- `ActivationParticleSystem` (UParticleSystem*) — legacy particle for on-use VFX; Blueprint should prefer Niagara
- `NodeTierBackgroundTexture` (UTexture2D*) — background card art per tier; null = solid color fallback
- `SignatureGlowTexture` (UTexture2D*, EditCondition: NodeType==Signature) — amber glow overlay; null = procedural amber pulse
- `ForbiddenGlowTexture` (UTexture2D*, EditCondition: NodeType==Forbidden) — crimson glow overlay; null = procedural crimson pulse
- Also added `CooldownTurns` (int32, ClampMin=0, ClampMax=5) — turns before this skill can be used again after activation; 0 = no cooldown; Forbidden Techniques use 0 (once-per-battle is handled by bForbiddenTechniqueUsedThisBattle, not CooldownTurns)

#### Patch J — VWeaponData display fields (5 new UPROPERTYs, category "Display (Patch J)")
- `WeaponIcon` (UTexture2D*) — equipment slot icon
- `WeaponIllustration` (UTexture2D*) — larger art for hover/inspect panels
- `WeaponIconColor` (FLinearColor, default White)
- `AttackAnimationTag` (FName) — Spine animation name played on basic attack (e.g. "Attack_Sword_01")
- `WeaponSFXEntry` (FName — key into VSpineEventSoundMap) — weapon swing/hit sound lookup

#### UVSkillStateTracker (UActorComponent on AVBaseCharacter — Classes/VSkillStateTracker.h/.cpp)
- `ClassGroup="Combat"`, BlueprintSpawnableComponent; `PrimaryComponentTick.bCanEverTick = false` (event-driven)
- `FVSkillTrackerEntry` USTRUCT — per-skill live state: NodeData, bUnlocked, bAvailableThisTurn, CurrentCooldown, UnavailableReason; stored in `TMap<FName, FVSkillTrackerEntry> TrackedSkills`
- `EVSkillUnavailableReason` (8 values): Available, NotUnlocked, IsPassive, OnCooldown, InsufficientMP, LevelRequirementNotMet, ActionSlotUsed, ForbiddenAlreadyUsed
- Battle setup: `InitializeForBattle(ClassNodes, UnlockedClassIDs, WeaponNodes, UnlockedWeaponIDs, CharacterLevel)` — rebuilds TrackedSkills from scratch; safe to call on a fresh or previously-used tracker
- Per-turn sequence: `TickCooldowns()` first (decrements all non-zero cooldowns), then `RefreshAvailability()` (re-evaluates bAvailableThisTurn using MP, level, ActionSlot state from VCombatComponent)
- `NotifySkillUsed(NodeID)` — sets CurrentCooldown = NodeData->CooldownTurns; sets bForbiddenTechniqueUsedThisBattle if Forbidden; calls RefreshAvailability() immediately to grey slot in UI
- Query API: `GetAvailableSkills()`, `GetAllTrackedSkills()`, `GetSkillEntry(NodeID, bFound)`, `IsSkillAvailable(NodeID)`, `GetUnavailableReason(NodeID)`, `GetSkillCooldown(NodeID)`, `IsForbiddenTechniqueUsedThisBattle()`, `GetTrackedCharacterLevel()`
- Private helpers: `RegisterNode(Node, bIsUnlocked)` builds one entry; `EvaluateEntry(Entry, CurrentMP, CombatComp)` evaluates one entry — VCombatComponent may be null (fails open, ActionSlot checks skipped)
- `BeginPlay()` caches the owning AVBaseCharacter as TWeakObjectPtr; logs error if owner is not a VBaseCharacter
- `ResetForNewBattle()` empties TrackedSkills, clears bForbiddenTechniqueUsedThisBattle, resets CachedCharacterLevel to 1

#### UVSkillSlotWidget (Abstract UUserWidget — UI/VSkillSlotWidget.h/.cpp)
- One slot in the in-combat skill menu; VInCombatSkillMenuWidget creates one per tracked skill
- `InitializeSlot(Entry, Tracker)` — stores CachedEntry + CachedTracker TWeakObjectPtr; fires `OnSlotDataReady(bIsAvailable, bShowCooldown, CooldownCount)`
- `RefreshSlotState()` — re-reads live entry from Tracker->GetSkillEntry(CachedNodeID); fires OnSlotDataReady + OnGlowStateChanged; no-op with warning if not initialized
- Click/hover: `NativeOnSlotClicked()` — early-outs if !bAvailableThisTurn (unavailable slots cannot be clicked); broadcasts `OnSlotClicked(NodeID)`; `NativeOnSlotHovered()` → `OnSlotHovered(NodeID)`; `NativeOnSlotUnhovered()` → `OnSlotUnhovered(NodeID)`
- Pure queries: `GetNodeID()`, `IsAvailableThisTurn()`, `GetCurrentCooldown()`, `GetUnavailableTooltipText()`, `ShouldShowSignatureGlow()` (Signature + available), `ShouldShowForbiddenGlow()` (Forbidden + available), `GetMPCostText()` ("All MP" for Forbidden, empty for 0-cost passives), `GetSkillIcon()`, `GetSkillIconColor()`, `GetSkillName()`, `GetGlowTexture()`
- BlueprintImplementableEvents: `OnSlotDataReady(bIsAvailable, bShowCooldown, CooldownCount)`, `OnGlowStateChanged(bShowSignatureGlow, bShowForbiddenGlow)`
- `BuildTooltipText(Reason, Entry)` static private — all "reason → text" mapping in one place: OnCooldown shows "On Cooldown: N turns", LevelRequirementNotMet shows "Requires Level N", etc.
- Delegates: `OnSlotClicked(FName)`, `OnSlotHovered(FName)`, `OnSlotUnhovered(FName)` — VInCombatSkillMenuWidget binds all three

IMPORTANT — Tracker location: VSkillStateTracker lives in `Source/Valdruun/Classes/` (not `Source/Valdruun/Combat/`) because it is character-owned and tightly coupled to the skill node definitions. The include path from VSkillSlotWidget.h is `"../Classes/VSkillStateTracker.h"`.

IMPORTANT — ForbiddenTechnique vs CooldownTurns: Forbidden Techniques set CooldownTurns=0 in the DataAsset. The once-per-battle restriction is enforced by bForbiddenTechniqueUsedThisBattle. Do NOT add a cooldown to Forbidden nodes to simulate once-per-battle — the two mechanisms are intentionally separate.

IMPORTANT — Action slot checking: EvaluateEntry() reads from VCombatComponent. If VCombatComponent is null (e.g. unit not yet in combat), ActionSlot checks are skipped and the skill appears available. This is fail-open, not fail-closed.

IMPORTANT — Blueprint setup: Attach VSkillStateTracker component to BP_VBaseCharacter. Battle manager calls InitializeForBattle() at combat start. At start of each turn: call TickCooldowns() then RefreshAvailability() on the active character. VInCombatSkillMenuWidget calls GetAllTrackedSkills() then creates one BP_VSkillSlotWidget per entry. After skill resolves, call NotifySkillUsed(NodeID). Call ResetForNewBattle() at combat end (after rewards screen dismissal).

---

### Phase 36 — Zone & Level Manager + Patch K (Kingdom & Zone Display Data)

**New files:**
- `Source/Valdruun/World/VKingdomDisplayData.h` — UDataAsset, one per kingdom (9 total); pure display data for transition widget, minimap, world map (Patch K)
- `Source/Valdruun/World/VZoneData.h` — UDataAsset per zone; defines ZoneID, Kingdom, ZoneType, NullriftLevel, weather, music, connections, chapter gate; includes all Patch K display fields
- `Source/Valdruun/World/VZoneManager.h/.cpp` — UGameInstanceSubsystem; zone registry, TransitionToZone(), NotifyZoneLevelLoaded(), save/load support

- `Source/Valdruun/UI/VZoneTransitionWidget.h/.cpp` — Abstract UUserWidget; 3-phase fade (FadeOut → TextDisplay → FadeIn), 1.5s total; shows kingdom name + zone name + loading indicator

**VTypes.h additions (Phase 36):**
- `EVKingdom` (10 values: None + 9 kingdoms — Selmyra/Rimvael/Aethori/MarenCourt/Embral/Durmghal/Lumaveth/Noxvael/Ferakhul)
- `EVZoneType` (5 values: City/Overworld/Dungeon/BossArena/SafeZone)

**VGameConstants.h additions (Phase 36):**
- `ZoneTransitionWidgetZOrder` (100), `ZoneTransitionFadeOutSeconds` (0.5f), `ZoneTransitionTextHoldSeconds` (0.5f), `ZoneTransitionFadeInSeconds` (0.5f)
- Total transition duration: 0.5 + 0.5 + 0.5 = 1.5s (matches GDD spec)

**No VTypes.h struct additions.** `EVZoneTransitionPhase` is defined in VZoneTransitionWidget.h — widget-local, not shared.

**No save data additions.** VisitedZones (TSet<FName>) and CurrentZoneID are stored via VZoneManager::GetVisitedZonesForSave() + RestoreFromSaveData() which VSaveManager must call. VSaveManager integration is a Phase 59 hookup TODO.

**No Build.cs changes.**

#### UVKingdomDisplayData (UDataAsset — World/VKingdomDisplayData.h — Patch K)
- Asset naming: `DA_Kingdom_<KingdomName>` (e.g. DA_Kingdom_Selmyra, DA_Kingdom_Rimvael)
- Fields: Kingdom (EVKingdom), KingdomName/KingdomSubtitle/RulerTitle (FText), CrestTexture, LoadingScreenArt, ChapterAnnouncementBG, MinimapColorTint, PrimaryColor/SecondaryColor, DominantElement (EVElementType), ElementIconTexture, AmbientMusicAsset/AmbientNightMusicAsset/NullriftWeatherMusicAsset (USoundBase*), FogArtTexture/RevealedMapTexture
- Used by: VZoneTransitionWidget (loading screen art, colors), VWorldMapWidget (map tint, fog), VMinimapWidget (minimap color)

#### UVZoneData (UDataAsset — World/VZoneData.h)
- Asset naming: `DA_Zone_<ZoneID>` (e.g. DA_Zone_Firstaria, DA_Zone_GlacierPass)
- Core identity fields: ZoneID (FName), ZoneName (FText), Kingdom (EVKingdom), ZoneType (EVZoneType)
- Environment fields: StartingNullriftLevel (float 0–1, first visit seed only), DefaultWeather (EVWeatherType), AmbientMusicOverride (USoundBase* — zone-specific override, null = kingdom music auto), bIsDungeon (bool — controls time pause, NOT redundant with ZoneType: allows SafeZone that is still timeless)
- Connection fields: ConnectedZones (TArray<FName>), RequiredChapter (int32 0–10)
- Patch K display fields: KingdomDisplayData (UVKingdomDisplayData*), ZonePortraitTexture, ZoneTypeIcon
- Helper: `IsSafeZone()` BlueprintPure — returns true for City and SafeZone types; VZoneManager calls this to suppress enemy spawning and Nullrift ticks

#### UVZoneManager (UGameInstanceSubsystem — World/VZoneManager.h/.cpp)
- `AllZoneDataAssets TArray<TObjectPtr<UVZoneData>>` UPROPERTY(EditDefaultsOnly) — assign all DA_Zone_* in BP_VZoneManager class defaults; Initialize() builds ZoneRegistry TMap<FName, UVZoneData*> for O(1) lookup
- `TransitionToZone(FName ZoneID)` — 9-step sequence: validate → update IDs + VisitedZones → HandleDungeonTimePause → SetZoneWeather → SetCurrentKingdom (audio) → DespawnAllVolumes → SetZoneNullriftLevel (first visit only) → SetFlag("FirstVisit_"+ZoneID) + MarkDirty (first visit) → Broadcast OnZoneTransitioned
- `NotifyZoneLevelLoaded()` — called by Blueprint after level streaming finishes; calls SpawnAllEligibleVolumes (if not safe zone) + broadcasts OnZoneLevelReady
- `ValidateTransition()` — 5 checks: not NAME_None, in registry, not already in zone, chapter unlocked, no transition in progress
- `HandleDungeonTimePause(NewZoneData)` — calls TimeSubsystem::ResumeTime() if bTimePausedForDungeon=true (leaving dungeon), then PauseTime() if NewZoneData->bIsDungeon (entering dungeon); bTimePausedForDungeon tracks if VZoneManager specifically paused time (avoids calling ResumeTime on a pause held by combat or menus)
- `KingdomEnumToFName(EVKingdom)` static private — maps EVKingdom enum to FName matching VKingdomIDs namespace; returns NAME_None for EVKingdom::None (no music switch)
- Delegates: `OnZoneTransitioned(PreviousZoneID, NewZoneID, ZoneData)`, `OnZoneLevelReady(ZoneID)`, `OnZoneFirstVisit(ZoneID)`
- Query API: GetCurrentZoneID, GetPreviousZoneID, GetCurrentZoneData, GetZoneDataByID, IsCurrentZoneSafe, IsCurrentZoneTimeless, HasVisitedZone, GetAllVisitedZones, GetCurrentZoneNullriftLevel, GetRegisteredZoneCount
- Save API: RestoreFromSaveData(VisitedZones[], CurrentZoneID), GetVisitedZonesForSave()

#### UVZoneTransitionWidget (Abstract UUserWidget — UI/VZoneTransitionWidget.h/.cpp)
- ZOrder: ZoneTransitionWidgetZOrder (100) — highest in the project, covers all other UI
- `EVZoneTransitionPhase` (5 values: Idle/FadeOut/TextDisplay/FadeIn/Complete) — defined in header
- `PopulateDisplayData(ZoneName, KingdomData*, bShowLoadingIcon)` — call BEFORE BeginFadeOut; stores data for Blueprint getters
- `BeginFadeOut()` — starts FadeOut phase; auto-advances to TextDisplay when complete; fires OnScreenFullyBlack
- `BeginFadeIn()` — called by Blueprint after OnZoneLevelReady; enforces minimum ZoneTransitionTextHoldSeconds (0.5s) before FadeIn starts even if called early; bFadeInRequested flag handles the race between "level ready" and "minimum hold elapsed"
- FadeAlpha drives: FadeOut = 0→1 over 0.5s, TextDisplay = held at 1.0, FadeIn = 1→0 over 0.5s
- `GetFadeAlpha()`, `GetCurrentPhase()`, `ShouldShowText()` (true during TextDisplay+FadeIn), `ShouldShowLoadingIndicator()`, `GetZoneName()`, `GetKingdomDisplayData()`, `GetTextDisplayProgress()` (0→1 during hold)
- BlueprintImplementableEvents: OnScreenFullyBlack (cue level streaming), OnTransitionComplete (call RemoveFromParent), OnPhaseChanged(NewPhase)

IMPORTANT — Two-step transition: TransitionToZone() does all subsystem state work synchronously and fires OnZoneTransitioned. Blueprint triggers level streaming. After streaming finishes, Blueprint calls NotifyZoneLevelLoaded() which calls SpawnAllEligibleVolumes() and fires OnZoneLevelReady. Blueprint then calls widget.BeginFadeIn(). Never call SpawnAllEligibleVolumes() directly from Blueprint for zone transitions — let NotifyZoneLevelLoaded() handle it.

IMPORTANT — bIsDungeon vs ZoneType: bIsDungeon on UVZoneData controls time pause separately from ZoneType. Edge case: a dungeon-tier zone that is a SafeZone (Ley Line sanctuary, story-protected room) should have ZoneType=SafeZone AND bIsDungeon=true — it's safe but still timeless. VZoneManager reads bIsDungeon for time and IsSafeZone() for spawn/Nullrift.

IMPORTANT — Nullrift seeding: VZoneManager::SetZoneNullriftLevel(ZoneID, StartingNullriftLevel) is called only on first visit. After that, VLeyLineSubsystem manages the level independently. Do NOT reset the Nullrift level on subsequent entries to the same zone — you would erase player-driven purification progress.

IMPORTANT — Phase 45 TODO: UVZoneData::DefaultWeather is a single EVWeatherType. Phase 45 will replace this with a VWeatherData asset defining a weighted weather pool. Until then, TransitionToZone() calls WeatherSystem->SetZoneWeather(ZoneID, DefaultWeather) on every entry.

IMPORTANT — Phase 59 Blueprint hookup: VZoneManager::RestoreFromSaveData and GetVisitedZonesForSave() must be wired into VSaveManager's load/save flow. The VisitedZones TSet and CurrentZoneID are not yet persisted — Phase 59 will add them to FVWorldSaveData.

IMPORTANT — Blueprint setup: Create BP_VZoneManager (child of UVZoneManager), assign all DA_Zone_* assets to AllZoneDataAssets in class defaults. Create BP_VZoneTransitionWidget (child of Abstract UVZoneTransitionWidget), bind GetFadeAlpha() to the black overlay material each tick. Implement OnScreenFullyBlack to trigger level streaming. Bind VZoneManager::OnZoneLevelReady to call widget.BeginFadeIn(). Implement OnTransitionComplete to call RemoveFromParent.

---

### Phase 70 — Character Page and Progression Display

**New files:**
- `Source/Valdruun/UI/VStatBreakdownWidget.h/.cpp`
- `Source/Valdruun/UI/VStatSheetWidget.h/.cpp`
- `Source/Valdruun/UI/VLandmarkProgressWidget.h/.cpp`
- `Source/Valdruun/UI/VActiveBuffPanelWidget.h/.cpp`
- `Source/Valdruun/UI/VSkillTreePreviewWidget.h/.cpp`
- `Source/Valdruun/UI/VCharacterPageWidget.h/.cpp`

**Modified files:** `VTypes.h` (EVCharacterStatID enum + FullMasteryStat field on FVCharacterStats), `VGameConstants.h` (Phase 70 constants block)

**VTypes.h additions:**
- `EVCharacterStatID` (8 values: None/HP/MP/ATK/DEF/SPD/MAG/RES) — added to Phase 70 section; used by the Full Mastery (Level 30) system to record the player's chosen stat
- `FullMasteryStat EVCharacterStatID` UPROPERTY added to `FVCharacterStats` — default None; must be persisted by VSaveManager; only meaningful on the protagonist (companions do not have Full Mastery)

**VGameConstants.h additions (Phase 70):**
- `CharacterPageWidgetZOrder` (60), `LandmarkLevel_BurstMastery` (10), `LandmarkLevel_HalfRaceAwakening` (15), `LandmarkLevel_ClassMastery` (20), `LandmarkLevel_ForbiddenTechnique` (25), `LandmarkLevel_FullMastery` (30), `LandmarkStatBreakdownMaxRacialRows` (4), `StatSheetBarFillSeconds` (0.35f)

**No save data additions beyond FullMasteryStat on FVCharacterStats** — already persisted by the existing FVCharacterStats save serialization path in VSaveManager.

**No Build.cs changes.**

**Out-of-order phase note:** Phase 70 (Character Page) was implemented early — before Phases 36–69 — because the character page is a standalone read-only display system with no unsatisfied C++ dependencies. It reads from already-completed systems (VStatusEffectManager, VHalfRaceComponent, VSkillTree, VWeaponSkillTree, VClassBase, VSkillStateTracker) without requiring any of the pending phases.

#### UVStatBreakdownWidget (Abstract UUserWidget — Tab 1 sub-panel)
- Shown inside VStatSheetWidget when the player selects a stat for drill-down detail
- `PopulateForStat(Character, ClassBase, StatID)` — builds one FVStatBreakdownEntry per modifier source; fires OnBreakdownReady(Entries, StatID, FinalValue)
- `FVStatBreakdownEntry` USTRUCT: SourceLabel (FText), BaseValue (float), ModifiedValue (float), Delta (float), bIsPositive (bool, Delta>=0)
- Sources displayed: Base stat → Class growth modifier → Racial modifier (delta from VHalfRaceComponent) → Equipment total (Phase 58 TODO placeholder)
- Racial bonus delta pattern: runs VHalfRaceComponent::ApplyRacialModifiers on a zeroed FVCharacterStats, reads the delta fields to show "+X from [Race] passive"
- `ClearBreakdown()` — fires OnBreakdownCleared so Blueprint hides the panel
- BlueprintImplementableEvents: `OnBreakdownReady(Entries, StatID, FinalValue)`, `OnBreakdownCleared`

#### UVStatSheetWidget (Abstract UUserWidget — Tab 1 of character page)
- `PopulateForCharacter(Character, ClassBase)` — builds 7 FVStatDisplayRow entries; fires `OnStatSheetReady(StatRows, CharLevel, ClassDisplayName)`
- `FVStatDisplayRow` USTRUCT: StatID, StatName, CurrentValue, MaxValue (class growth ceiling), NormalizedFill [0,1], GrowthGrade (EVStatGrowthGrade), GrowthGradeLabel (FText), StatBarColor (FLinearColor — mapped from grade: S=gold, A=green, B=cyan, C=white, D/F=grey)
- `NotifyStatSelected(EVCharacterStatID)` — calls PopulateBreakdown(StatID) on the cached BreakdownWidget (if assigned); fires `OnStatSelected(StatID, RowData)` for Blueprint highlight animation
- `AssignBreakdownWidget(UVStatBreakdownWidget*)` — registers the drill-down sub-panel; populates immediately if page is open
- `GetGrowthGradeText(EVStatGrowthGrade)` static — returns NSLOCTEXT "S / A / B / C / D / F"
- `GetGrowthGradeColor(EVStatGrowthGrade)` static — S=#FFD700 (gold), A=#4CAF50 (green), B=#29B6F6 (cyan), C=#FFFFFF, D/F=#888888
- BlueprintImplementableEvents: `OnStatSheetReady(StatRows, CharLevel, ClassDisplayName)`, `OnStatSelected(StatID, RowData)`, `OnStatBarAnimationComplete`

#### UVLandmarkProgressWidget (Abstract UUserWidget — Tab 3 of character page)
- `PopulateForCharacter(Character, ClassBase, ClassTree)` — builds 6 FVLandmarkNode entries (Lv5/10/15/20/25/30); fires `OnLandmarkNodesReady(Nodes, CharLevel)`
- `FVLandmarkNode` USTRUCT: LandmarkLevel (5/10/15/20/25/30), DisplayTitle, SupplementaryText, Status (EVLandmarkStatus), bIsCurrentTarget, bRequiresInput (Lv30 Full Mastery only)
- `EVLandmarkStatus` (3 values: Unlocked/Next/Locked) — Next = the single "you're working toward this" node highlighted in the timeline
- Status determination: PopulateForCharacter pre-scans to find FirstLockedLevel; all builder functions (BuildLv5Node etc.) use `ComputeStatus(CharLevel, LandmarkLevel, bIsFirstLocked)` with bIsFirstLocked=false for initial build; PopulateForCharacter then upgrades the FirstLockedLevel node's status from Locked to Next in a post-scan
- Lv5 node: shows companion slot unlock text
- Lv10 node: shows Burst Phase duration bonus — "4s → 5s" using `BurstPhaseDurationBase + BurstPhaseDurationLv10Bonus`
- Lv15 node: shows half-race secondary passive name — reads from VHalfRaceComponent->GetSecondaryRace() and maps EVHalfRaceType (8 values) to passive names via switch; passive names are hardcoded NSLOCTEXT in the .cpp
- Lv20 node: finds the Class Mastery stat — scans `ClassBase->StatGrowthProfile` for the field with grade `EVStatGrowthGrade::S`; shows "X Mastery (+15% base at Level 20)"
- Lv25 node: finds the Forbidden Technique — iterates `ClassBase->Nodes` for `NodeType == EVSkillNodeType::Forbidden`; shows name + SP cost + "(Unlocked)" suffix if tree is provided and node is unlocked
- Lv30 node: Full Mastery — shows chosen stat name if `Character->BaseStats.FullMasteryStat != EVCharacterStatID::None`, else "Choice pending"; bRequiresInput=true until chosen
- `NotifyFullMasteryChosen(EVCharacterStatID)` — BlueprintCallable; Blueprint calls this from the stat picker UI; calls `CommitFullMasteryStat(Character, ChosenStat)` which writes `Character->BaseStats.FullMasteryStat = ChosenStat` then calls `VSaveManager::MarkDirty()`; fires `OnFullMasteryCommitted(StatID)`
- BlueprintImplementableEvents: `OnLandmarkNodesReady(Nodes, CharLevel)`, `OnFullMasteryCommitted(EVCharacterStatID)`

#### UVActiveBuffPanelWidget (Abstract UUserWidget — Tab 4 of character page)
- `PopulateForCharacter(Character)` — fires `OnBuffPanelDataReady(Buffs, Debuffs)` + `OnNullriftDataReady(...)` (separate event for Nullrift because it has a dedicated bar widget)
- `FVStatusEffectDisplayEntry` USTRUCT: EffectType, EffectName, TurnsRemaining, StackCount, bIsNullriftStack, bIsWarning (3+ Nullrift stacks), bIsFullyCorrupted (5 stacks), ClearingItemName, RowColor
- `FVActiveBuffEntry` USTRUCT (Phase stub): BuffName, TurnsRemaining, SourceName, RowColor
- `OnBuffPanelDataReady(Buffs TArray<FVActiveBuffEntry>, Debuffs TArray<FVStatusEffectDisplayEntry>)` — Buffs array is ALWAYS empty (VBuffStackManager does not exist yet — Phase TODO); Blueprint shows "No active buffs" when empty
- `OnNullriftDataReady(CurrentStacks, MaxStacks, bIsWarning, bIsFullyCorrupted)` — separate event; Blueprint drives NullriftStack fill bar from these values
- NullriftStack special handling: not in the Debuffs array; fires OnNullriftDataReady instead; color lerps from Amber (#D4880E) to Crimson (#8B0000) using HSV lerp based on (stackCount-1)/(maxStacks-1); bIsWarning fires at 3+ stacks; bIsFullyCorrupted at MaxStacks (5)
- `GetClearingItemName(EVStatusEffect)` — switch covering NullriftStack ("Nullward Tonic"), Bleed ("Wound Serum"), Poison ("Antidote Vial"), Burn ("Aqua Compress"), Frozen ("Ember Salve"); remaining effects return empty FText
- `GetEffectRowColor(FVStatusEffectInstance)` — Nullrift uses HSV lerp; Bleed=red, Poison=green, Burn=orange, Stun/Dizzy/Frozen=cyan, Blind=grey, Slow=violet, Paranoia=magenta, Stagger/Frenzy/Brunt/Echo=default parchment
- Reads from `Character->StatusEffectManager->ActiveEffects` TArray<FVStatusEffectInstance> directly

#### UVSkillTreePreviewWidget (Abstract UUserWidget — Tab 2 of character page)
- Read-only skill tree view (NOT for spending SP — that is VSkillTreeWidget)
- `FVSkillNodePreviewData` USTRUCT: NodeID, NodeName, NodeDescription, NodeTier, SPCost, bIsUnlocked, bCanUnlockNow, NodeType, EffectiveMinLevel, SkillIcon, SkillIconColor, PrerequisiteNodeIDs
- `EVSkillPreviewTab` (3 values: ClassTree/WeaponSlot1/WeaponSlot2) — tab state enum
- `PopulateClassTree(Character, ClassBase, ClassTree)` — iterates ClassBase->Nodes; calls BuildClassNodePreview per node; fires `OnClassTreeReady(ClassNodes, ClassName, CharLevel, AvailableSP)`
- `PopulateWeaponTrees(WeaponTree1, WeaponTree2)` — bSlot2Locked = (CachedCharLevel < SecondWeaponSlotLevel=5); calls WeaponTree->GetAllNodes() for each non-null tree; fires `OnWeaponTreesReady(Slot1Nodes, Slot2Nodes, bSlot2Locked, Slot1WeaponName, Slot2WeaponName)`
- `SetActiveTab(EVSkillPreviewTab)` — no-op guard; fires `OnTabChanged(NewTab)`
- SP progress queries: `GetClassTreeSPSpent()` → ClassTree->GetTotalSPSpent(); `GetClassTreeSPTotal()` → ClassTree->GetClassData()->GetTotalTreeSPCost(), fallback 28
- `IsSecondWeaponSlotUnlocked()` — CachedCharLevel >= SecondWeaponSlotLevel
- BlueprintImplementableEvents: `OnClassTreeReady(ClassNodes, ClassName, CharLevel, AvailableSP)`, `OnWeaponTreesReady(Slot1Nodes, Slot2Nodes, bSlot2Locked, Slot1WeaponName, Slot2WeaponName)`, `OnTabChanged(NewTab)`
- Static private: `BuildClassNodePreview(Node, ClassTree, CharLevel, AvailableSP)` and `BuildWeaponNodePreview(Node, WeaponTree, CharLevel, AvailableSP)` — same structure, different tree types

#### UVCharacterPageWidget (Abstract UUserWidget — master 4-tab character page)
- `EVCharacterPageTab` (4 values: Stats/Skills/Progression/Buffs) — defined in this header
- `OpenForCharacter(Character, ClassBase, ClassTree, WeaponTree1, WeaponTree2)` — caches all refs; determines display name (AVProtagonist→CharacterName FString, AVCompanion→CompanionDataAsset->DisplayName FText, fallback to actor name); detects shadow via `GetIsShadowProtagonist()` (casts to AVProtagonist, checks bIsShadow); fires `OnCharacterPageReady(CharacterName, CharLevel, bIsShadow)`
- `SwitchTab(EVCharacterPageTab)` — only populates the newly-active tab; fires `OnTabChanged(NewTab, PreviousTab)`
- `RefreshAllTabs()` — populates all 4 tabs; fires `OnPageRefreshed(CharLevel)`
- `ClosePage()` — sets bPageOpen=false; fires `OnCharacterPageClosed()`
- Sub-widget assignment pattern: Blueprint creates sub-widgets in OnCharacterPageReady and registers them via `AssignStatSheetWidget()`, `AssignLandmarkWidget()`, `AssignBuffPanelWidget()`, `AssignSkillTreePreviewWidget()`; each Assign* calls PopulateTab() immediately if bPageOpen is already true
- `PopulateTab(EVCharacterPageTab)` switch: Stats→StatSheetWidget->PopulateForCharacter, Skills→SkillTreePreviewWidget->PopulateClassTree+PopulateWeaponTrees, Progression→LandmarkWidget->PopulateForCharacter, Buffs→BuffPanelWidget->PopulateForCharacter
- XP queries: `GetXPBarNormalized()` (CurrentXP/XPToNextLevel, returns 1.0 at max level), `GetXPProgressText()` ("1240 / 2000 XP" format)
- Race query: `GetCharacterRaceDisplayName()` — reads VHalfRaceComponent->GetPrimaryRace() for protagonist; returns "Unknown" for companions (race is on UVCompanionDisplayData which requires VCompanionManager dependency — Blueprint reads it independently from VCompanionDisplayData)
- Class query: `GetCharacterClassDisplayName()` — reads CachedClassBase->ClassDisplayName
- BlueprintImplementableEvents: `OnCharacterPageReady(CharacterName, CharLevel, bIsShadow)`, `OnTabChanged(NewTab, PreviousTab)`, `OnPageRefreshed(NewLevel)`, `OnCharacterPageClosed()`
- Cached refs: TWeakObjectPtr for Character/ClassTree/WeaponTree1/WeaponTree2 (can be GC'd); TObjectPtr for ClassBase/StatSheetWidget/LandmarkWidget/BuffPanelWidget/SkillTreePreviewWidget

IMPORTANT — Race display for companions: UVCompanionData (on AVCompanion::CompanionDataAsset) does NOT have a Race field. Race is on UVCompanionDisplayData (Phase 19 Patch D). VCharacterPageWidget::GetCharacterRaceDisplayName() returns "Unknown" for companions — Blueprint should read the race label from VCompanionDisplayData independently and display it in the always-visible header.

IMPORTANT — Widget opening: the character page is opened from the pause menu or exploration HUD — NEVER during combat. VGameFlowManager (or the pause menu Blueprint) gates access by checking the current flow state is Exploring, not Combat.

IMPORTANT — VBuffStackManager missing: The positive buff section in VActiveBuffPanelWidget always fires an empty TArray<FVActiveBuffEntry>. VBuffStackManager is a pending system. Blueprint should show a "No active buffs" placeholder when the array is empty. The section header/layout can be built now.

IMPORTANT — FullMasteryStat persistence: FVCharacterStats::FullMasteryStat (EVCharacterStatID) must be read and written by VSaveManager. If the save system doesn't yet handle this field, it will silently default to None on load. Add it to the FVCharacterStats save serialization when updating VSaveManager.

IMPORTANT — Blueprint setup: Create BP_VCharacterPageWidget (child of Abstract UVCharacterPageWidget, ZOrder CharacterPageWidgetZOrder=60). Implement OnCharacterPageReady to create and nest the four sub-widgets, then call all four Assign* functions. Implement OnTabChanged to animate tab switch and show/hide correct panel. Create BP_VStatSheetWidget, BP_VStatBreakdownWidget, BP_VLandmarkProgressWidget, BP_VActiveBuffPanelWidget, BP_VSkillTreePreviewWidget as children of their respective Abstract base classes.

---

### Phase 36 — Zone & Level Manager + Patch K (Kingdom & Zone Display Data)

**New files:** `Source/Valdruun/World/VZoneManager.h/.cpp`, `Source/Valdruun/World/VZoneTransitionWidget.h/.cpp`, `Source/Valdruun/World/VKingdomDisplayData.h` (Patch K), `Source/Valdruun/World/VZoneData.h`

**VTypes.h additions (Phase 36):** `EVZoneType` (5 values: Overworld/City/Dungeon/BossArena/SafeZone)

**VGameConstants.h additions (Phase 36):** `ZoneTransitionFadeDuration` (0.5f), `ZoneTransitionCardDisplaySeconds` (2.0f), `ZoneTransitionWidgetZOrder` (70), `KingdomCount` (9), `ZonesPerKingdom` (varies — editorial comment only; not a compile-time constant)

#### UVZoneData (UDataAsset — VZoneData.h)
- Asset naming: `DA_Zone_<ZoneID>` (e.g. DA_Zone_Firstaria)
- Core identity: ZoneID (FName), ZoneName (FText), Kingdom (EVKingdom), ZoneType (EVZoneType, default Overworld)
- Environment: StartingNullriftLevel (0–1), DefaultWeather (EVWeatherType), AmbientMusicOverride (USoundBase*, null = kingdom music), bIsDungeon (bool)
- Connections: ConnectedZones (TArray<FName>), RequiredChapter (int32, 0–10)
- Patch K display: KingdomDisplayData (UVKingdomDisplayData*), ZonePortraitTexture (UTexture2D*, 256×144), ZoneTypeIcon (UTexture2D*, 32×32)
- Phase 37 addition: DungeonData (TObjectPtr<UVDungeonData>, EditCondition: bIsDungeon) — added when Phase 37 needed a way for VDungeonManager::FindDungeonData() to locate the dungeon's data asset via the zone registry

#### UVKingdomDisplayData (UDataAsset — VKingdomDisplayData.h — Patch K)
- Asset naming: `DA_Kingdom_<KingdomName>` (e.g. DA_Kingdom_Rimvael)
- Fields: Kingdom (EVKingdom), KingdomName (FText), KingdomSubtitle (FText), PrimaryColor/SecondaryColor (FLinearColor), KingdomBannerTexture, KingdomPortraitTexture, KingdomMapTexture

#### UVZoneManager (UGameInstanceSubsystem — VZoneManager.h/.cpp)
- Registry: `TMap<FName, TObjectPtr<UVZoneData>> RegisteredZones` — populated by RegisterZone(); all DA_Zone_* assets call this at game start
- `TransitionToZone(TargetZoneID, TransitionType)` — validates registered + chapter gate; calls VTimeSubsystem::PauseTime(bIsDungeon) and UnpauseTime(!bIsDungeon); calls VWeatherSystem::SetZoneWeather; calls VSpawnManager::SpawnAllEligibleVolumes or SuppressSpawning based on IsSafeZone()
- `GetZoneDataByID(FName)` — primary lookup used by VDungeonManager::FindDungeonData()
- `GetCurrentZoneData()` — returns the active zone's UVZoneData
- `IsInDungeon()` — returns CachedCurrentZone && CachedCurrentZone->bIsDungeon
- Delegate: `FVOnZoneTransitioned(FName OldZoneID, FName NewZoneID)` → OnZoneTransitioned

#### UVZoneTransitionWidget (Abstract UUserWidget — VZoneTransitionWidget.h/.cpp)
- Shown during zone transitions; Z-order 70 (above all in-game UI)
- `PlayTransition(UVZoneData*)` — fires OnTransitionDataReady(ZoneData); Blueprint plays fade-in, holds on card, fires NotifyTransitionHoldComplete(), C++ fires OnTransitionComplete
- BlueprintImplementableEvents: OnTransitionDataReady(ZoneData), OnTransitionComplete

IMPORTANT — Zone vs Dungeon ID: ZoneID on UVZoneData doubles as the DungeonID on UVDungeonData for dungeon zones. VDungeonManager::FindDungeonData() looks up VZoneManager by DungeonID and returns ZoneData->DungeonData. This only works if designers set ZoneID == DungeonID on their assets.

IMPORTANT — bIsDungeon vs ZoneType: Two separate fields on UVZoneData. A SafeZone-type zone can still set bIsDungeon=true for a story sanctuary that pauses time but has no enemies. VZoneManager reads bIsDungeon (not ZoneType) for time pause logic.

---

### Phase 37 — Dungeon Manager

**New files:** `Source/Valdruun/World/VDungeonData.h`, `Source/Valdruun/World/VDungeonManager.h/.cpp`, `Source/Valdruun/World/VDungeonCheckpointActor.h/.cpp`

**Modified files:** `Source/Valdruun/Save/VValdruunSaveGame.h` (two new save structs), `Source/Valdruun/World/VZoneData.h` (DungeonData field added), `VGameConstants.h` (Phase 37 constants block)

**VGameConstants.h additions (Phase 37):** `DungeonZoneCount` (3), `DungeonTotalCount` (9)

**VValdruunSaveGame.h additions:** `FVDungeonProgressEntry` USTRUCT (DungeonID, ActivatedCheckpoints, ClearedEnemyGroups, OpenedChests, PuzzlesSolved, bBossDefeated), `FVDungeonSaveData` USTRUCT (TArray<FVDungeonProgressEntry> DungeonProgress), `FVDungeonSaveData DungeonData` field on `UVValdruunSaveGame`

**VZoneData.h additions (Phase 37):** `TObjectPtr<UVDungeonData> DungeonData` UPROPERTY (Category: "Zone|Dungeon (Phase 37)", EditCondition: bIsDungeon); forward declaration `class UVDungeonData` added at top

#### UVDungeonData (UDataAsset — VDungeonData.h)
- Asset naming: `DA_Dungeon_<DungeonName>` (e.g. DA_Dungeon_VethkarrUnderice)
- Key fields: DungeonID (FName, must match ZoneID on the DA_Zone_* asset), DungeonName (FText), DungeonSubtitle (FText), ZoneCount (int32, always 3 per GDD § 9.1), BossEncounter (TObjectPtr<UVEncounterData>), RequiredChapter (int32), MemoryStoneIDs (TArray<FName>), HiddenChestCount (int32, default 1), EliteEncounterCount (int32, default 1), bNullriftPuzzleRequired (bool), RewardKeyItem (TObjectPtr<UVItemData>)
- 9 dungeons: VethkarrUnderice (Rimvael Ch.6, Nullrift=true), DriftfallSpire (Aethori Ch.3), SunkenWound (MarenCourt Ch.2), CinderhollowVaults (Embral Ch.5, Nullrift=true), RingSeven (Durmghal Ch.2, Nullrift=true), WitheringGrove (Lumaveth Ch.4), MirroredDeep (Noxvael Ch.8, Nullrift=true), PridefieldGrounds (Ferakhul Ch.4), UndercryptFraterna (Selmyra Ch.8)

#### FVDungeonRunState (USTRUCT — VDungeonManager.h)
- Runtime session state per dungeon (not persisted directly — serialized via FVDungeonProgressEntry)
- Fields: DungeonID (FName), ActivatedCheckpoints (TArray<FName>, insertion-ordered), ClearedEnemyGroups (TArray<FName>), OpenedChests (TArray<FName>), PuzzlesSolved (TArray<FName>), bBossDefeated (bool)

#### UVDungeonManager (UGameInstanceSubsystem — VDungeonManager.h/.cpp)
- `Initialize()` — caches VWaystoneSubsystem, VQuestManager, VSaveManager as TWeakObjectPtr; logs warning if any absent
- `NotifyCheckpointActivated(DungeonID, BeaconID)` — guards against double-activation; calls VWaystoneSubsystem::UnlockBeacon(BeaconID); sets quest flag `"Checkpoint_<DungeonID>_<BeaconID>"`; calls VSaveManager::MarkDirty(); broadcasts OnDungeonCheckpointActivated
- `NotifyEnemyGroupCleared(DungeonID, EncounterID)` — adds to ClearedEnemyGroups; calls MarkDirty()
- `NotifyChestOpened(DungeonID, ChestID)` — adds to OpenedChests; calls MarkDirty()
- `NotifyPuzzleSolved(DungeonID, PuzzleID)` — adds to PuzzlesSolved; calls MarkDirty()
- `NotifyBossDefeated(DungeonID)` — sets bBossDefeated; sets quest flag `"DungeonBossDefeated_<DungeonID>"`; if dungeon bNullriftPuzzleRequired → sets `"NullAnchorExposed_<DungeonID>"`; calls VSaveManager::NotifyBossDefeated(); broadcasts OnDungeonBossDefeated
- Query API: `IsCheckpointActivated(DungeonID, BeaconID)`, `IsEnemyGroupCleared`, `IsChestOpened`, `IsPuzzleSolved`, `IsBossDefeated`, `GetLastActivatedCheckpoint`, `GetDungeonRunState`, `HasEnteredDungeon`, `GetDefeatedBossCount`
- `SaveToSaveGame(UVValdruunSaveGame*)` — packs DungeonRunStates TMap into FVDungeonSaveData::DungeonProgress TArray
- `LoadFromSaveGame(const UVValdruunSaveGame*)` — clears then rebuilds DungeonRunStates from FVDungeonProgressEntry array
- Private: `GetOrCreateRunState(DungeonID)` using TMap::FindOrAdd; `FindDungeonData(DungeonID)` — gets VZoneManager, calls GetZoneDataByID(DungeonID), returns ZoneData->DungeonData
- Delegates: `FVOnDungeonBossDefeated(FName DungeonID)` → OnDungeonBossDefeated; `FVOnDungeonCheckpointActivated(FName DungeonID, FName BeaconID)` → OnDungeonCheckpointActivated

#### AVDungeonCheckpointActor (AActor + IVInteractable — VDungeonCheckpointActor.h/.cpp)
- Identity: DungeonID (FName), BeaconID (FName) — both set in editor Details panel per placed actor
- Beacon ID convention: `"Beacon_<DungeonID>_<Location>"` (e.g. "Beacon_RingSeven_Entrance")
- `BeginPlay` — caches 3 subsystems via TWeakObjectPtr; checks VWaystoneSubsystem::IsBeaconUnlocked(BeaconID) → sets bActivatedThisSession (restores visual state on level reload)
- `Interact_Implementation` — first activation: calls NotifyCheckpointActivated, sets bActivatedThisSession, fires OnFirstActivation BIE; always: fires OnBeaconInteracted(bIsFirstActivation) BIE
- `GetInteractPromptText_Implementation` — "Activate Beacon" (dormant) vs "Rest at Beacon" (active)
- `CanInteract_Implementation` — false ONLY if DungeonID or BeaconID IsNone (misconfiguration guard); always interactable otherwise
- `ConfirmRest(Interactor)` — BlueprintCallable; called by Blueprint from checkpoint menu; calls MarkDirty (BEFORE HP/MP restore so session checkpoint is saved even if player quits during rest); fires OnRestConfirmed BIE (Blueprint restores HP/MP); deliberately does NOT advance time or restore Waystone charges
- `RequestManualSave(SlotIndex)` — BlueprintCallable; validates slot 0–2 (slot 3 = auto-save, blocked); calls VSaveManager::SaveToSlot(SlotIndex)
- `IsActivated()` — BlueprintPure; returns bActivatedThisSession
- BlueprintImplementableEvents: OnFirstActivation (pillar glow-up anim), OnBeaconInteracted(bIsFirstActivation) (show checkpoint menu), OnRestConfirmed (animate rest + restore HP/MP + call OnRestComplete)
- `OnRestComplete()` — BlueprintCallable + BlueprintNativeEvent; Blueprint calls this after rest animation; C++ default is a no-op with Verbose log

IMPORTANT — DungeonID == ZoneID: VDungeonManager::FindDungeonData() routes through VZoneManager using DungeonID as the lookup key. This only works if the designer sets DungeonID on VDungeonCheckpointActor AND on UVDungeonData to the same value as ZoneID on the zone's UVZoneData asset.

IMPORTANT — Checkpoint rest vs Inn: Three explicit differences — (1) no gold cost, (2) no time advance (dungeons are timeless, VTimeSubsystem is paused), (3) no Waystone charge restore (inn-exclusive per GDD § 3.5). ConfirmRest does NOT call VTimeSubsystem::SetTimeOfDay or VWaystoneSubsystem::RestoreCharges.

IMPORTANT — HP/MP restore in Blueprint: C++ fires OnRestConfirmed; Blueprint iterates the active party and calls HP/MP restore on each character. This matches VInnInteractable's pattern — the party composition and character stat API are Blueprint-driven.

IMPORTANT — VSaveManager::NotifyBossDefeated(): Called by VDungeonManager on boss defeat. This is a more significant auto-save trigger than MarkDirty — it should write the save immediately, not wait for the 15-minute timer.

IMPORTANT — Blueprint setup: Create BP_VDungeonCheckpointActor (child of AVDungeonCheckpointActor). Implement OnFirstActivation (pillar glow particle, crystal beam Niagara effect). Implement OnBeaconInteracted (show checkpoint UMG widget: Rest / Save / Cancel). Implement OnRestConfirmed (rest animation, then iterate party and restore HP/MP, then call OnRestComplete). Assign VDungeonManager::RegisterChainData all DA_Dungeon_* assets via the zone registry — VDungeonManager finds them automatically through VZoneManager, no manual asset list needed.

---

### Phase 38 — Map Reveal System + Patch L (Map Visual Data)

**New files:** `Source/Valdruun/World/VMapRegionData.h`, `VMapRevealManager.h/.cpp`, `VMapDisplayData.h` (Patch L)

**Modified files:** `VValdruunSaveGame.h` (FVMapRevealSaveData struct + MapRevealData field), `VGameConstants.h` (Phase 38 constants block)

**VGameConstants.h additions (Phase 38):** `TotalLeyBeacons` (47), `StandardLeyBeacons` (31), `DungeonLeyBeacons` (9), `SeraphveilLeyBeacons` (7) + static_assert that all three sum to TotalLeyBeacons

**VValdruunSaveGame.h additions:** `FVMapRevealSaveData` USTRUCT (TMap<FName,uint8> RegionRevealStates, TArray<FName> PurchasedRegions); `FVMapRevealSaveData MapRevealData` field on `UVValdruunSaveGame`

#### UVMapRegionData (UDataAsset — VMapRegionData.h)
- Asset naming: `DA_Region_<RegionID>` (e.g. DA_Region_Firstaria, DA_Region_GlacierPass)
- Identity: RegionID (FName), RegionName/Subtitle (FText)
- Reveal triggers: RevealedByBeaconID (TArray<FName> — beacon activation → FullyRevealed), RevealedByZoneVisit (TArray<FName> — zone IDs that give PartialReveal), RevealedByQuestFlag (FName — Explorer's Record → FullyRevealed)
- Cartographer: CartographerCityID (FName), CartographerCost (int32)
- Connections: ConnectedRegions (TArray<FName>)
- Seraphveil: bIsSeraphveilControlled (bool) — blocks reveals until "SeraphveilAccess_<RegionID>" flag
- Visual: MapLabelPosition (FVector2D), FogOverlayMin/Max (FVector2D)

#### EVMapRevealState (enum in VMapRevealManager.h)
- 3 values: `Unrevealed / PartiallyRevealed / FullyRevealed`
- States only upgrade, never downgrade
- Stored as TMap<FName, uint8> in save data for Blueprint serialization compatibility

#### UVMapRevealManager (UGameInstanceSubsystem — VMapRevealManager.h/.cpp)
- `AllMapRegionDataAssets TArray<TObjectPtr<UVMapRegionData>>` — assign all DA_Region_* in BP_VMapRevealManager
- `Initialize()` — builds RegionRegistry TMap; caches 5 subsystems (Waystone, ZoneManager, QuestManager, CurrencyManager, SaveManager) as TWeakObjectPtr; binds HandleBeaconUnlocked to VWaystoneSubsystem::OnBeaconUnlocked; binds HandleZoneTransitioned to VZoneManager::OnZoneTransitioned
- `RevealRegion(FName, EVMapRevealState)` — upgrade-only; validates Seraphveil lock; adds to map; MarkDirty; broadcasts
- `PurchaseMapSection(FName)` — validates → Seraphveil check → CanAfford → SpendGold → PurchasedRegions.Add → RevealRegion(Full) → broadcasts FVOnMapSectionPurchased
- `HandleBeaconUnlocked(FName BeaconID)` — scans registry for RevealedByBeaconID match → FullyRevealed; returns after first match (one beacon = one region)
- `HandleZoneTransitioned(FName Previous, FName New, UVZoneData*)` — scans ALL regions for NewZoneID in RevealedByZoneVisit → PartiallyRevealed; does NOT return early (multiple regions can match)
- `CheckAllExplorerRecords()` — iterates registry; calls RevealRegion(Full) if QuestManager flag != 0
- `IsSeraphveilAccessGranted(FName RegionID)` — builds FName "SeraphveilAccess_<RegionID>"; fail-closed if no QuestManager
- Delegates: FVOnRegionRevealChanged(FName, EVMapRevealState), FVOnMapSectionPurchased(FName, int32)
- Save API: `GetRevealDataForSave(TMap<FName,uint8>&, TArray<FName>&)`, `RestoreFromSaveData(...)` — RestoreFromSaveData clamps uint8 values + calls CheckAllExplorerRecords after restore

#### UVMapDisplayData (UDataAsset — VMapDisplayData.h — Patch L)
- Asset naming: `DA_MapDisplayData` (single global asset)
- `EVMapIconType` enum (12 values: Inn/GuildPost/LeyBeacon/QuestObjective/Chest/NPC/Enemy/BossZone/CityGate/NullAnchor/Dungeon/FastTravelPoint)
- `LocationPinTextures TMap<uint8, UTexture2D*>` — keyed by EVMapIconType cast to uint8 (TMap<EVMapIconType,...> not reliably Blueprint-serializable)
- `GetPinIcon(EVMapIconType) const` — inline helper; casts enum to uint8 for lookup
- Region art: RevealedRegionStyle, UnrevealedRegionStyle, SeraphveilBlockedIcon
- Markers: PlayerPositionIcon, ActiveQuestMarkerIcon
- Overlays: LeyLineTexture (full-map ley network), NullriftOverlayTexture (tiling silver corruption)

IMPORTANT — Seraphveil lock is a bool on UVMapRegionData, not a separate EVMapRevealState value. RevealRegion() checks IsSeraphveilAccessGranted() and returns false for locked Seraphveil regions regardless of the requested state. This keeps the three-tier model clean.

IMPORTANT — VZoneManager::OnZoneTransitioned is a THREE-parameter delegate: (FName PreviousZoneID, FName NewZoneID, UVZoneData* NewZoneData). HandleZoneTransitioned accepts all three even though only NewZoneID is used.

IMPORTANT — Phase 59 Blueprint hookup: VMapRevealManager::GetRevealDataForSave and RestoreFromSaveData must be wired into VSaveManager's save/load flow. MapRevealData on UVValdruunSaveGame is defined but not yet read/written by VSaveManager.

IMPORTANT — Blueprint setup: Create BP_VMapRevealManager (child of UVMapRevealManager). Assign all DA_Region_* assets to AllMapRegionDataAssets. Create DA_MapDisplayData and assign it in BP_VWorldMapWidget and BP_VMinimapWidget class defaults.

---

### Phase 39 — Null Anchor Tracker

**New files:** `Source/Valdruun/World/VNullAnchorData.h`, `VNullAnchorManager.h/.cpp`, `VNullAnchorActor.h/.cpp`, `VNullAnchorWidget.h/.cpp`

**Modified files:** `VValdruunSaveGame.h` (FVNullAnchorSaveData struct + NullAnchorData field), `VGameConstants.h` (Phase 39 constants block)

**VGameConstants.h additions (Phase 39):** `AnchorWeakenedOutputMultiplier` (0.50f), `AnchorDiscoveryNullriftReduction` (0.05f), `ResonanceDiscItemID` (FName "ResonanceDisc")

**VValdruunSaveGame.h additions:** `FVNullAnchorSaveData` USTRUCT (TMap<FName,uint8> AnchorStates); `FVNullAnchorSaveData NullAnchorData` field on `UVValdruunSaveGame`

#### EVAnchorState (enum in VNullAnchorData.h)
- 5 values: `Unknown / Located / Discovered / PartiallyWeakened / Destroyed`
- States only advance; stored as TMap<FName, uint8> in save data

#### Nine Null Anchors (per GDD § 7)
| AnchorID | Kingdom | Element | bIsHushAnchor |
|---|---|---|---|
| Anchor_TheHush | Selmyra | Null | true (tutorial) |
| Anchor_GlacierCore | Rimvael | Ice | false |
| Anchor_StormNavel | Aethori | Air | false |
| Anchor_TideMaw | MarenCourt | Water | false |
| Anchor_CinderhollowDepth | Embral | Fire | false |
| Anchor_IronwombNode | Durmghal | Earth | false |
| Anchor_GroveRoot | Lumaveth | Light | false |
| Anchor_VoidHeart | Noxvael | Shadow | false |
| Anchor_FraternalCore | Ferakhul | Null | false |

#### UVNullAnchorData (UDataAsset — VNullAnchorData.h)
- Asset naming: `DA_Anchor_<AnchorID>` (e.g. DA_Anchor_TheHush)
- Identity: AnchorID, AnchorName, AnchorSubtitle, AnchorLoreText, bIsHushAnchor
- Location: ZoneID (FName — matches DA_Zone_* ZoneID), Kingdom, MapPosition (FVector2D 0–1)
- Element: KingdomElement (EVElementType), ElementIcon (UTexture2D*)
- Nullrift: NullriftRadius (float), NullriftOutputRate (float 0–1), RequiredChapter (int32)
- Visual: AnchorIllustration, AnchorMapIcon, AnchorThemeColor (FLinearColor)

#### UVNullAnchorManager (UGameInstanceSubsystem — VNullAnchorManager.h/.cpp)
- `AllAnchorDataAssets TArray<TObjectPtr<UVNullAnchorData>>` — assign all 9 DA_Anchor_* in BP_VNullAnchorManager
- `Initialize()` — builds AnchorRegistry TMap<FName, TObjectPtr<UVNullAnchorData>>; initializes AnchorStates to Unknown; caches QuestManager and SaveManager; validates ZoneIDs against VZoneManager; warns if count != 9
- `SetAnchorState(FName, EVAnchorState)` — upgrade-only; dispatches to HandleDiscoveredTransition/HandleWeakenedTransition/HandleDestroyedTransition; calls MarkDirty; broadcasts OnAnchorStateChanged
- `LocateTutorialAnchor()` — finds anchor with bIsHushAnchor=true; advances to Located
- Side effects: Discovered → SetFlag("AnchorDiscovered_<ID>") + ReduceZoneNullriftLevel(ZoneID, 0.05f); Weakened → SetFlag("AnchorWeakened_<ID>") + SetAnchorOutputMultiplier(ZoneID, 0.50); Destroyed → SetFlag("AnchorDestroyed_<ID>") + CleanseZone(ZoneID) + check AreAllAnchorsDestroyed()
- `GetLeyLineSubsystem()` — lazy (not cached); called only during transitions; TWeakObjectPtr not used since VLeyLineSubsystem is world-level
- Delegates: FVOnAnchorStateChanged(FName, EVAnchorState), FVOnAllAnchorsDestroyed
- Save API: `SaveToSaveGame(UVValdruunSaveGame*)`, `LoadFromSaveGame(const UVValdruunSaveGame*)` — uint8 clamp on load

#### AVNullAnchorActor (AActor + IVInteractable — VNullAnchorActor.h/.cpp)
- Identity: `AnchorID FName` — set in editor Details panel per placed actor
- `BeginPlay` — caches AnchorManager + SaveManager; binds HandleExternalStateChange to OnAnchorStateChanged; applies current visual state immediately (level reload)
- `EndPlay` — unbinds HandleExternalStateChange
- `Interact_Implementation` — Unknown/Located → AdvanceToDiscovered(); Discovered/PartiallyWeakened → ShowAnchorMenu() (fires OnShowAnchorMenu BIE); Destroyed → no-op (CanInteract returns false)
- `CanInteract_Implementation` — false if AnchorID.IsNone() OR state == Destroyed
- `GetInteractPromptText` — "Investigate Anchor" (Unknown/Located) vs "Examine Anchor" (Discovered+)
- `UseResonanceDisc(PlayerInventory)` — validates state == Discovered + HasItem("ResonanceDisc"); removes 1 disc; calls SetAnchorState(PartiallyWeakened); fires OnResonanceDiscUsed BIE; on fail: OnResonanceDiscUseFailed("no_disc" or "wrong_state")
- `CanUseResonanceDisc(PlayerInventory)` — BlueprintPure query for menu button enable state
- `HandleExternalStateChange(AnchorID, NewState)` — filters to own AnchorID; fires OnAnchorStateVisualChanged(NewState) for Cascade-driven destruction
- BlueprintImplementableEvents: OnAnchorStateVisualChanged(NewState), OnFirstDiscovery, OnResonanceDiscUsed, OnResonanceDiscUseFailed(Reason), OnShowAnchorMenu(CurrentState)

#### UVNullAnchorWidget (Abstract UUserWidget — VNullAnchorWidget.h/.cpp)
- Codex/map tracker showing all 9 anchors; opened from codex or pause menu
- `FVAnchorDisplayEntry` USTRUCT: AnchorID, DisplayName (??? rule), SubtitleText, Kingdom, State, bIsVisibleOnMap, MapPosition, Illustration, ThemeColor, ElementIcon
- "???" rule: Unknown/Located anchors → DisplayName="???", SubtitleText="", Illustration=null, MapPosition=Zero
- `NativeConstruct` — caches AnchorManager; binds HandleAnchorStateChanged; calls RefreshWidget()
- `NativeDestruct` — unbinds delegate
- `RefreshWidget()` — rebuilds CachedEntries from GetAllAnchorData(); fires OnAnchorListReady(Entries) + OnProgressCountersUpdated(discovered, destroyed)
- `SelectAnchor(FName)` — finds entry in CachedEntries; sets SelectedAnchorID; fires OnAnchorSelected(Entry)
- `HandleAnchorStateChanged(FName, EVAnchorState)` — rebuilds single entry; updates CachedEntries; fires OnAnchorStateUpdated(Entry) + OnProgressCountersUpdated; re-fires OnAnchorSelected if selected
- BlueprintImplementableEvents: OnAnchorListReady(Entries), OnAnchorSelected(Entry), OnAnchorStateUpdated(Entry), OnProgressCountersUpdated(DiscoveredCount, DestroyedCount)

IMPORTANT — Located shows "???" in widget: The Located state means a rumor or document has hinted at the anchor's existence but the player hasn't been there. DisplayName stays "???" until Discovered. Map pin IS shown for Located (bIsVisibleOnMap=true) with a question-mark overlay so the player has a destination.

IMPORTANT — VLeyLineSubsystem API expected: VNullAnchorManager calls ReduceZoneNullriftLevel(ZoneID, Delta), SetAnchorOutputMultiplier(ZoneID, Multiplier), and CleanseZone(ZoneID) on VLeyLineSubsystem. These must exist or be added to VLeyLineSubsystem.h/.cpp. If missing, add them in Phase 45 (VLeyLineSubsystem expansion).

IMPORTANT — ResonanceDiscItemID is "ResonanceDisc" (VGameConstants::ResonanceDiscItemID). Phase 48 DataTable integration will validate this FName against DT_Items. Until then it's a known constant.

IMPORTANT — Blueprint setup: Create BP_VNullAnchorManager (child of UVNullAnchorManager), assign all 9 DA_Anchor_* assets. Create BP_VNullAnchorActor (child of AVNullAnchorActor) — implement OnAnchorStateVisualChanged to drive Niagara/material per state, OnFirstDiscovery for discovery VFX, OnResonanceDiscUsed for weakening animation, OnShowAnchorMenu to open anchor menu UMG. Create BP_VNullAnchorWidget (child of Abstract UVNullAnchorWidget) — implement OnAnchorListReady to build 9 anchor cards, OnAnchorSelected to populate detail panel. Open from codex screen or pause menu; no specific ZOrder constraint.

---

### Phase 40 — Cascade Finale System

**New files:** `Source/Valdruun/Story/VCascadeTeamData.h`, `VCascadeManager.h/.cpp`, `VCascadeWidget.h/.cpp`
**New directory:** `Source/Valdruun/Story/` — first use of this module (story orchestration layer)

**Modified files:** `VGameConstants.h` (TrueEndingBondCompanionCount constant added)

**VGameConstants.h additions (Phase 40):** `CascadeTeamCount` (9), `CascadePlayerTeamID` (1), `CascadeWidgetZOrder` (80), `CascadeMinSuccessChance` (0.35f), `CascadeCompanionBonus` (0.25f), `CascadeAnchorElementMatchBonus` (0.20f), `TrueEndingBondCompanionCount` (2)

**No VTypes.h additions.** `EVCascadePhase` (4 values: Planning/Executing/Complete/TrueEnding) and `FVCascadeTeamAssignment` USTRUCT are defined in VCascadeManager.h. `FVCascadeCompanionBenchEntry` and `FVCascadeTeamCardData` USTRUCTs are in VCascadeWidget.h.

**No VValdruunSaveGame.h additions.** Cascade results are narrative; they are stored via VQuestManager flags ("CascadeComplete", "TrueEndingAchieved") set by the cinematic Blueprint after OnCascadeComplete fires.

#### UVCascadeTeamData (UDataAsset — Story/VCascadeTeamData.h)
- Asset naming: `DA_CascadeTeam_<N>_<Name>` (e.g. DA_CascadeTeam_1_Player, DA_CascadeTeam_9_Coalition)
- Fields: TeamID (1–9), TeamName/TeamDescription (FText), TargetAnchorID (FName), bIsPlayerTeam (bool), RecommendedElement (EVElementType), BaseDifficulty (float 0–1), PreassignedNPCAllyIDs (TArray<FName>), TeamPortrait, TeamColor, MapMarkerPosition
- 9 teams (see header for full table — Team 1 Player / The Hush through Team 9 Coalition / FraternalCore)

#### EVCascadePhase (defined in VCascadeManager.h)
- 4 values: Planning / Executing / Complete / TrueEnding

#### FVCascadeTeamAssignment (USTRUCT — VCascadeManager.h)
- Runtime state: TeamData (UVCascadeTeamData*), AssignedCompanionID (FName), AssignedNPCAllyIDs (TArray<FName>), CachedSuccessChance (float), bSucceeded (bool)

#### UVCascadeManager (UGameInstanceSubsystem — Story/VCascadeManager.h/.cpp)
- `AllTeamDataAssets TArray<TObjectPtr<UVCascadeTeamData>>` — assign 9 DA_CascadeTeam_* in BP_VCascadeManager class defaults
- `Initialize()` — caches 5 subsystems (AnchorManager, CompanionManager, QuestManager, SaveManager, AudioManager); calls BuildTeamAssignments()
- `StartCascadePlanning()` — resets assignments; advances to Planning; broadcasts OnCascadePhaseChanged
- `AssignCompanionToTeam(TeamID, CompanionID)` — upgrade-only swap: removes companion from current team first; recalculates success chance; broadcasts OnCascadeTeamAssignmentChanged
- `ConfirmCascadeAssignments()` — validates Planning phase; advances to Executing; calls ExecuteCascade()
- `ExecuteCascade()` (private) — Team 1 always succeeds; NPC teams roll FMath::FRand() < CachedSuccessChance; broadcasts OnCascadeTeamResultResolved per team; calls FireSevenfoldMotif; advances to Complete or TrueEnding; broadcasts OnCascadeComplete
- **Success formula:** `FinalChance = Clamp(1 - BaseDifficulty + CompanionBonus(0.25) + ElementMatchBonus(0.20), 0.35, 1.0)`
- **True Ending conditions (all 4 required):**
  1. AreAllNPCTeamsSuccessful() — all 8 NPC teams won their assaults
  2. QuestManager flag "HasKaelsEmber" != 0 (set by KaelsEmber item on pickup)
  3. GetBondCompanionCount() >= TrueEndingBondCompanionCount (2)
  4. QuestManager flag "DossierDeliveredToCoalition" != 0
- `FireSevenfoldMotif(bTrueEnding)` — calls VAudioManager->GetSevenfoldTracker()->NotifyMotifComplete(bAllSeven); Standard=notes 1–6, True=notes 1–7
- `ClassTypeToElement(EVClassType)` (private static free function in .cpp) — 11-class mapping to primary element used by GetCompanionClassElement
- Delegates: FVOnCascadeTeamAssignmentChanged(TeamID), FVOnCascadePhaseChanged(Phase), FVOnCascadeTeamResultResolved(TeamID, bSucceeded), FVOnCascadeComplete(bIsTrueEnding)

#### UVCascadeWidget (Abstract UUserWidget — Story/VCascadeWidget.h/.cpp)
- `ShowPlanningScreen()` — builds TeamCards (9 FVCascadeTeamCardData) + BenchEntries; fires OnPlanningScreenReady(TeamCards, BenchEntries)
- `OnCompanionDropped(CompanionID, TeamID)` — routes to AssignCompanionToTeam; delegate handles refresh
- `OnCompanionRemovedFromTeam(TeamID)` — calls AssignCompanionToTeam(TeamID, NAME_None)
- `HandleTeamAssignmentChanged(TeamID)` — rebuilds one card; fires OnTeamCardUpdated; rebuilds bench; checks True Ending eligibility change → OnTrueEndingEligibilityChanged if changed
- `BuildTeamCardData(Assignment)` — resolves anchor name via VNullAnchorManager::GetAnchorDisplayName (respects "???" rule); maps all assignment fields
- `BuildBenchEntries()` — reads all unlocked companions from VCompanionManager; sets bIsAssigned/AssignedToTeamID from VCascadeManager
- BlueprintImplementableEvents: OnPlanningScreenReady(TeamCards, BenchEntries), OnTeamCardUpdated(Card), OnBenchUpdated(Entries), OnCascadePhaseChanged(Phase), OnTeamResultRevealed(TeamID, bSucceeded), OnCascadeResolved(bIsTrueEnding), OnTrueEndingEligibilityChanged(bIsNowEligible)

IMPORTANT — True Ending KaelsEmber check: IsTrueEndingEligible() uses a QuestManager flag "HasKaelsEmber" as a proxy for inventory check (VInventoryComponent requires world context unavailable in GameInstanceSubsystem). The Blueprint responsible for KaelsEmber item pickup must call VQuestManager::SetFlag("HasKaelsEmber", 1) when the item is obtained.

IMPORTANT — Sevenfold Motif: VSevenfoldTracker::NotifyMotifComplete(bool bAllSeven) is the expected API. If the method signature differs (e.g. separate NotifyStandardEnd/NotifyTrueEnd), update FireSevenfoldMotif() in VCascadeManager.cpp accordingly.

IMPORTANT — Phase 59 Blueprint hookup: VCascadeManager needs VCompanionManager::GetAllUnlockedCompanionIDs(), GetCompanionDisplayData(), GetBondedCompanionCount(), IsCompanionUnlocked(), GetCompanionClass(), and IsCompanionAssigned() to all exist on VCompanionManager. These are assumed from Phase 7/19. If any method names differ, update VCascadeManager.cpp calls.

IMPORTANT — Blueprint setup: Create BP_VCascadeManager (child of UVCascadeManager), assign all 9 DA_CascadeTeam_* assets to AllTeamDataAssets. Create BP_VCascadeWidget (child of Abstract UVCascadeWidget, ZOrder CascadeWidgetZOrder=80). Implement OnPlanningScreenReady to build the 9 team cards, planning map, and companion bench. Implement OnTeamResultRevealed for sequential result animation (one card flips per team). Implement OnCascadeResolved to trigger the Standard or True Ending cinematic. Bind VNullAnchorManager::OnAllAnchorsDestroyed to StartCascadePlanning (auto-trigger when all anchors are destroyed), or expose a "Plan the Cascade" option in the pause menu that calls StartCascadePlanning manually.
