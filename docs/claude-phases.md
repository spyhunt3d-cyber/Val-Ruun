# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**Phase archives (read only when modifying a finalized system):**
- Phases 1–10: `docs/claude-phases-archive-1-10.md` — foundation, combat math, world subsystems, save, UI base, input
- Phases 11–25: `docs/claude-phases-archive-11-25.md` — game flow, enemy AI, dialogue, audio, pets, XP, camera, interaction, party swap, minimap, achievements, bestiary, memory stones, codex, spawn
- Phases 26–40: `docs/claude-phases-archive-26-40.md` — NPC system, loot, shops, currency, rewards screens, character creation, formation, skill menus, chain reactions, skill states, zones, dungeons, map reveal, Null Anchors, Cascade finale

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

### Phase 75 — Target Lock, AOE Preview & Interrupts

**New files:**
- `Source/VGame/Combat/VTargetLockSystem.h/.cpp` — `UObject` owned by battle manager. Manages a `TArray<TWeakObjectPtr<AVBaseCharacter>> LivingEnemies` list with a `CurrentEnemyIndex` cursor. `InitializeTargets()` auto-locks the first enemy. `CycleTargetForward/Back()` wraps using safe modulo `(i-1+N)%N`. `NotifyEnemyDied()` removes the entry, clamps index, and re-locks or clears. `OnTargetLockChanged` DYNAMIC_MULTICAST delegate broadcasts `(OldTarget, NewTarget)` on every lock change — wire to `VInCombatSkillMenuWidget::SetCurrentTarget()` in Blueprint.
- `Source/VGame/Combat/VTurnInterruptSystem.h/.cpp` — `UObject` owned by battle manager. Wraps `VCombatComponent`'s three new queue manipulation methods behind validation (alive check, null guard, position clamping). `GetInterruptPreviewText()` is static BlueprintPure — used by `VInCombatSkillMenuWidget` pre-confirm panel. `Initialize(CanonicalComponent)` / `Shutdown()` pattern matches `VEscapeSystem`.
- `Source/VGame/UI/VAOEPreviewWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder `AOEPreviewWidgetZOrder`=40). `ShowAoEPreview(TArray<FVAOETargetPreview>)` / `HideAoEPreview()` with redundancy guard (`bPreviewVisible`). Aggregate queries: `GetTotalEstimatedDamageMax()`, `GetShieldBreakCount()`. All visual logic delegated to `OnAoEPreviewShown(Targets)` and `OnAoEPreviewHidden()` BlueprintImplementableEvents.

**Modified files:**
- `VTypes.h` — Phase 75 block: `EVInterruptType` (4 values: None/Delay/Advance/InsertNow)
- `VGameConstants.h` — Phase 75 block: `TurnDelayMaxPositions` (3), `TurnAdvanceMaxPositions` (3), `AOEPreviewWidgetZOrder` (40), `TargetLockReticleZOrder` (42), `AOEPreviewHighlightOpacity` (0.75f)
- `Combat/VCombatComponent.h/.cpp` — Added `FOnTurnQueueChanged` DYNAMIC_MULTICAST delegate (no params, broadcasts after any queue reorder); `ShiftTurnQueueEntry(Target, Delta)` clamps new position to `[CurrentTurnIndex+1, Num-1]`; `InsertTurnAfterCurrent(Target)` with post-RemoveAt index adjustment (if `TargetPos > CurrentPos`, adjusted = `TargetPos - 1`); `GetTurnQueueSnapshot()` returns raw `TArray<AVBaseCharacter*>` for Blueprint queue display.
- `UI/VInCombatSkillMenuWidget.h/.cpp` — Added `FVAOETargetPreview` USTRUCT (requires full `#include "Characters/VBaseCharacter.h"`, not forward decl); added `bIsAoESkill`, `AoETargets`, `InterruptPreviewText` fields to `FVSkillPreviewData`; added `CachedEnemies TArray<TWeakObjectPtr<AVBaseCharacter>>` to STATE section; added `SetCombatEnemies(const TArray<AVBaseCharacter*>&)` BlueprintCallable; extended `FillDamagePreview()` with AoE loop that temporarily swaps `CachedTarget` per-enemy to reuse the single-target damage math.

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 75):**
- `EVInterruptType` (4 values: None/Delay/Advance/InsertNow) — routes to different `VCombatComponent` queue manipulation methods; `None` is a no-op with log

**VGameConstants.h additions (Phase 75):**
- `TurnDelayMaxPositions` (3), `TurnAdvanceMaxPositions` (3) — clamped in `VTurnInterruptSystem::ApplyInterrupt()`; prevents trivial guaranteed-last interrupt skills
- `AOEPreviewWidgetZOrder` (40) — above banter widget (38), below target-lock reticle (42) and HUD (45)
- `TargetLockReticleZOrder` (42) — reserved for the Blueprint reticle widget that visually marks the locked target
- `AOEPreviewHighlightOpacity` (0.75f) — Blueprint uses this for the per-target highlight overlay alpha

#### VCombatComponent queue manipulation details

**ShiftTurnQueueEntry:** Finds the target's position with a linear `.Get()` scan (TWeakObjectPtr comparison). Clamps `NewPos` to `[CurrentTurnIndex+1, Num-1]` — cannot move an entry before the current turn or past the last slot. Early-returns if `NewPos == CurrentPos`. Broadcasts `OnTurnQueueChanged` after reorder.

**InsertTurnAfterCurrent:** Moves target to `CurrentTurnIndex + 1`. CRITICAL: after `TurnQueue.RemoveAt(CurrentPos)`, all indices above `CurrentPos` shift down by 1. If `TargetPos > CurrentPos`, the correct insert position is `TargetPos - 1`. Without this adjustment, the entry inserts one slot too late.

**GetTurnQueueSnapshot:** Returns a raw `TArray<AVBaseCharacter*>` (not TWeakObjectPtr) — filters out any null/expired entries automatically. Blueprint queue display widgets consume this each frame after `OnTurnQueueChanged`.

#### FVAOETargetPreview USTRUCT placement

Defined in `VInCombatSkillMenuWidget.h` (not a separate header) because it is exclusively used by this widget and `VAOEPreviewWidget`. Full `#include "Characters/VBaseCharacter.h"` required — forward declaration is insufficient when `TObjectPtr<AVBaseCharacter>` appears inside a `USTRUCT` with `UPROPERTY()` (UHT needs the complete type).

#### CachedEnemies deviation from plan

The plan assumed `CachedEnemies` pre-existed on the widget. It did not. The field `TArray<TWeakObjectPtr<AVBaseCharacter>> CachedEnemies` and method `SetCombatEnemies(const TArray<AVBaseCharacter*>& Enemies)` were added in this phase. Battle manager Blueprint must call `SetCombatEnemies()` at combat start (alongside `OpenSkillMenu()`) and again after each enemy death to keep the list accurate.

IMPORTANT — Blueprint setup for Phase 75:
1. Battle manager BeginPlay: `TargetLockSystem = NewObject<UVTargetLockSystem>(this)` + `InitializeTargets(EnemyArray)`; `TurnInterruptSystem = NewObject<UVTurnInterruptSystem>(this)` + `Initialize(VCombatComponent)`.
2. Bind `TargetLockSystem::OnTargetLockChanged` → call `VInCombatSkillMenuWidget::SetCurrentTarget(NewTarget)` and update the target-lock reticle widget.
3. Bind `VInCombatSkillMenuWidget::OnSkillPreviewReady` → if `PreviewData.bIsAoESkill`, call `VAOEPreviewWidget::ShowAoEPreview(PreviewData.AoETargets)`; else call `HideAoEPreview()`.
4. On enemy death: call `TargetLockSystem::NotifyEnemyDied(DeadEnemy)` + `VInCombatSkillMenuWidget::SetCombatEnemies(RemainingEnemies)`.
5. On combat end: call `TargetLockSystem::Shutdown()` + `TurnInterruptSystem::Shutdown()`.
6. For interrupt skills: after skill confirm, call `TurnInterruptSystem::ApplyInterrupt(InterruptType, TargetCharacter, Positions)`. Use `GetInterruptPreviewText()` to populate `FVSkillPreviewData::InterruptPreviewText` in the pre-confirm panel.

---

### Phase 77 — Crafting UI & Equipment Enhancement

**New files:**
- `Source/VGame/Items/VArmorData.h` — header-only `UDataAsset` subclass. Defines per-armor-piece stat bonuses: `DEFBonus`, `RESBonus`, `SPDBonus` (all float); identity fields `ItemID`, `DisplayName`, `Description`, `ValidSlot`; display fields `HUDIcon`, `RarityColor`, `EquipParticleSystem`; economy field `GoldValue`. Completes the Phase 58 DEF/RES stub pipeline. Create `DA_Armor_<ItemID>` assets; `ItemID` must match the corresponding VAllItemsData.h entry so `ReturnArmorToInventory()` (via `AddItem(ItemID)`) correctly restores the item on unequip.
- `Source/VGame/Items/VEquipmentEnhancementSystem.h/.cpp` — `UGameInstanceSubsystem`. Tracks enhancement levels per `DataAsset::GetFName()` key in `TMap<FName, int32> EnhancementLevels`. Max level 5 (`EnhancementMaxLevel`). Material costs: weapons use `WhetstoneFragment`, armor uses `ReinforcementKit`. Cost formula: `Base + (CurrentLevel × PerLevel)` for both materials and gold. Bonus formula: `Level × PerLevelConstant` (3.0 ATK/level weapon; 2.0 DEF + 1.5 RES/level armor). `TryEnhanceWeapon/Armor()` → 8-step pipeline: null guard → max level check → material check → gold check → ConsumeResources → level++ → `OnEquipmentEnhanced.Broadcast(AssetName, NewLevel)` → `RecalculateAll()`. `SaveToSaveData / RestoreFromSaveData` — VSaveManager must call both (see save section). `CanEnhanceWeapon/Armor(WorldContext)` — Blueprint uses these to enable/disable the Enhance button.
- `Source/VGame/UI/VCraftingWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder 55). Two-tab screen: Recipes | Enhancement. Three display structs: `FVIngredientDisplayRow` (ItemID, RequiredCount, OwnedCount, bRequirementMet), `FVRecipeDisplayData` (RecipeID, ingredient rows, GoldCost, bCanCraft, WeaponOutput/ArmorOutput refs), `FVEnhancementDisplayData` (CurrentLevel, MaterialCostNext, GoldCostNext, CurrentStatBonus, NextLevelStatBonus, bCanEnhance, bIsMaxLevel). Recipe DataAsset resolution delegates to Blueprint — `OpenCrafting()` fires `OnRecipeListReady(EmptyArray)` and Blueprint populates via VDataRegistry. Enhancement tab uses staging pattern: `NotifyEnhanceWeaponPressed/ArmorPressed()` stages the target; `NotifyEnhanceConfirmed()` executes and refreshes the detail panel on success.

**Modified files:**
- `VGameConstants.h` — Phase 77 block: `CraftingWidgetZOrder` (55), `EnhancementMaxLevel` (5), `EnhancementMaterialCostBase` (3), `EnhancementMaterialCostPerLevel` (2), `EnhancementGoldFeeBase` (50), `EnhancementGoldFeePerLevel` (75), `EnhancementWeaponATKPerLevel` (3.0f), `EnhancementArmorDEFPerLevel` (2.0f), `EnhancementArmorRESPerLevel` (1.5f)
- `VTypes.h` — Phase 77 block: `EVEnhancementResult` (4 values: Success/AlreadyMaxLevel/InsufficientMaterials/InsufficientGold)
- `Items/VEquipmentComponent.h/.cpp` — Added `EquipArmor(UVArmorData*, EVEquipmentSlot)` (6-step pipeline; rejects weapon slots; clears legacy VItemData occupying same slot), `GetEquippedArmor(EVEquipmentSlot)` (returns from EquippedArmorData TMap), `SetEquippedArmorDirect()` (save/load bypass path). `EquippedArmorData` stored as `TMap<uint8, TObjectPtr<UVArmorData>>` keyed by `static_cast<uint8>(EVEquipmentSlot)`. `IsSlotOccupied()` and `Unequip()` updated to check BOTH `EquippedArmorData` AND legacy `Armor/Accessory` pointer paths. `GetAggregateStatBonuses()` now reads live DEF/RES/SPD from equipped VArmorData assets PLUS enhancement bonuses from `UVEquipmentEnhancementSystem` — completing the Phase 58 stubs.
- `Save/VValdruunSaveGame.h` — `TMap<FName, int32> EquipmentEnhancementLevels` field added to `FVProtagonistSaveData`. VSaveManager must call `VEquipmentEnhancementSystem::SaveToSaveData(ProtagonistSave.EquipmentEnhancementLevels)` on save and `RestoreFromSaveData(...)` on load.
- `UI/VEquipmentWidget.h/.cpp` — Added `NotifyArmorHoveredWithData(UVArmorData*)` (Blueprint calls this instead of `NotifyItemHovered` when hovering VArmorData items), `GetEquippedArmor(EVEquipmentSlot)` query, `OnArmorHovered(FName ArmorItemID)` BlueprintImplementableEvent, `BuildArmorComparisonRows(UVArmorData*)` private helper. DEF and RES always shown; SPD shown only when either current or hovered armor has a non-zero value.

**VGameConstants.h additions (Phase 77):**
- `CraftingWidgetZOrder` (55) — above inventory/equipment (50), below character page (60)
- `EnhancementMaxLevel` (5) — cap applied by CanEnhanceWeapon/Armor and TryEnhance*
- `EnhancementMaterialCostBase` (3) / `EnhancementMaterialCostPerLevel` (2) — cost at Level N = `3 + N×2` materials
- `EnhancementGoldFeeBase` (50) / `EnhancementGoldFeePerLevel` (75) — gold at Level N = `50 + N×75`
- `EnhancementWeaponATKPerLevel` (3.0f) / `EnhancementArmorDEFPerLevel` (2.0f) / `EnhancementArmorRESPerLevel` (1.5f) — bonus per level

**VTypes.h additions (Phase 77):**
- `EVEnhancementResult` (4 values) — returned by TryEnhanceWeapon/Armor; VCraftingWidget maps to NSLOCTEXT failure reasons

**Save data additions (Phase 77):**
- `FVProtagonistSaveData::EquipmentEnhancementLevels TMap<FName,int32>` — only enhanced items (level > 0) stored; stale entries (items no longer owned) are kept — reactivate if item re-enters inventory

#### Dual-Path Armor Storage

`VEquipmentComponent` now has two armor storage paths:
- **Legacy path** — `TObjectPtr<UVItemData> Armor` and `TObjectPtr<UVItemData> Accessory` (Phase 58; used by `Equip()`). These remain for backward compat with content already set up via `Equip()`.
- **VArmorData path** — `TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData` (Phase 77; used by `EquipArmor()`). Provides real DEF/RES/SPD stat fields.

`IsSlotOccupied(Armor/Accessory)` checks both. `Unequip(Armor/Accessory)` tries VArmorData path first, falls back to legacy. `EquipArmor()` clears any legacy VItemData in the same slot when called. Content should migrate to `EquipArmor()` + `DA_Armor_*` assets going forward.

#### VEquipmentEnhancementSystem — Key Design Decisions

**FName keying:** Enhancement levels are keyed by `DataAsset::GetFName()` (e.g. `"DA_Weapon_SilverLongsword"`). This key is stable across equip/unequip cycles. Stale keys for items the player no longer owns are harmlessly kept — they become active again if the item re-enters the inventory, enabling pre-enhancement by finding items in the world, unequipping, re-equipping, etc.

**Stat recalculation targeting:** `TryEnhance*` targets `World->GetFirstPlayerController()->GetPawn()` cast to `AVBaseCharacter`. This covers the protagonist only — companions are handled by Blueprint if they also equip the same weapon asset (uncommon; companions use fixed gear in early phases).

**Duplicate crossfade suppression (analog):** `CanEnhanceWeapon/Armor()` performs all four validation checks — null, max level, materials, gold — idempotently. Blueprint may call `CanEnhance*()` on every tick for button enable/disable without side effects.

IMPORTANT — Blueprint setup for Phase 77:
1. Create `DA_Armor_<ItemID>` DataAssets for all armor items in `Content/Data/Items/Armor/`. `ItemID` must match VAllItemsData.h VItemIDs entries so `ReturnArmorToInventory()` works correctly.
2. VSaveManager save path: call `VEquipmentEnhancementSystem::SaveToSaveData(ProtagonistSave.EquipmentEnhancementLevels)`. VSaveManager load path: call `RestoreFromSaveData(ProtagonistSave.EquipmentEnhancementLevels)`.
3. `BP_VCraftingWidget` (ZOrder 55): implement `OnRecipeListReady` to build recipe list from VDataRegistry; implement `OnEnhancementTabOpened` to show equipped slot icons; wire Enhance button to `NotifyEnhanceConfirmed()`. Bind `VEquipmentEnhancementSystem::OnEquipmentEnhanced` to refresh enhancement badge overlays on VEquipmentWidget slot icons.
4. `VEquipmentWidget`: when the player hovers a VArmorData item, call `NotifyArmorHoveredWithData(ArmorData)` — not `NotifyItemHovered`. Implement `OnArmorHovered(ArmorItemID)` to cross-reference VDataRegistry for display name/icon.

---

### Phase 76 — Ambient Audio & World Audio Systems

**New files:**
- `Source/VGame/Audio/VZoneAmbientData.h` — header-only `UPrimaryDataAsset` (not UDataAsset — uses UPrimaryDataAsset for Asset Manager FPrimaryAssetId support). Defines per-zone ambient soundscape: `DayLoop / NightLoop / DawnLoop / DuskLoop` (with fallback chain: Dawn→Day if null, Dusk→Night if null), `TMap<EVWeatherType, USoundBase*> WeatherOverrides` for additive weather SFX, `WeatherLayerVolume` (0.8f), `ZoneVolumeMultiplier` (1.0f), `CustomCrossfadeSeconds` (0.0f = use global constant). Three inline BlueprintPure helpers: `GetLoopForTimeZone()`, `GetWeatherOverride()`, `GetEffectiveCrossfadeSeconds()`. Create `DA_ZoneAmbient_<ZoneID>` assets in `Content/Data/Audio/Ambient/`.
- `Source/VGame/Audio/VAmbientAudioManager.h/.cpp` — `UGameInstanceSubsystem` driving all zone-based environmental ambient audio. Three `UAudioComponent` slots hosted on a spawned RF_Transient anchor AActor (subsystems cannot own components directly): `ChannelA / ChannelB` (A/B crossfade pair for time-of-day base loop) and `WeatherChannel` (additive weather SFX layer). All three use `bIsUISound = true` (2D/global, no 3D attenuation). `EVAmbientCrossfadeState` enum (Idle/FadingOut/FadingIn). Five delegate bindings: `VTimeSubsystem::OnTimezoneChanged` → crossfade to correct loop, `VWeatherSystem::OnWeatherChanged` → switch weather overlay, `VGameEventDispatcher::OnZoneTransitioned` → full ambient switch, `VGameEventDispatcher::OnCombatStarted` → PauseAmbient(), `VGameEventDispatcher::OnCombatEnded` → ResumeAmbient(). Reference-counted PauseCount int32 — ambient resumes only when PauseCount returns to 0. Duplicate crossfade suppression: if `StartCrossfade()` called while already FadingOut, only PendingAmbientData is updated (no timer restart).

**Modified files:**
- `VGameConstants.h` — Phase 76 block: `AmbientCrossfadeSeconds` (1.5f), `AmbientCombatFadeOutSeconds` (0.5f), `AmbientCombatFadeInSeconds` (1.2f), `AmbientWeatherTransitionSeconds` (2.0f), `AmbientVolumeDefault` (0.7f)
- `World/VZoneData.h` — `TObjectPtr<UVZoneAmbientData> AmbientData` UPROPERTY added (Phase 76 section); forward declaration for `UVZoneAmbientData` added at top. Separate from existing `AmbientMusicOverride` (that is for special zone music tracks; `AmbientData` is the environmental soundscape layer).

**No VTypes.h additions. No save data additions. No Build.cs changes.**

**VGameConstants.h additions (Phase 76):**
- `AmbientCrossfadeSeconds` (1.5f) — default A/B crossfade duration; overridden per-zone via `UVZoneAmbientData::CustomCrossfadeSeconds`
- `AmbientCombatFadeOutSeconds` (0.5f) — fast fade-out when combat starts; keeps music feel sharp at battle entry
- `AmbientCombatFadeInSeconds` (1.2f) — gentle fade-in on combat end; avoids jarring snap-back to nature sounds
- `AmbientWeatherTransitionSeconds` (2.0f) — weather overlay blend time; longer than base crossfade for a natural build-in
- `AmbientVolumeDefault` (0.7f) — master ambient volume initial value; Phase 81 settings screen calls `SetAmbientVolume(float)` to change

#### UVAmbientAudioManager — Crossfade Pipeline

**StartCrossfade(NewData, NewZoneID, CrossfadeSecs):** Splits CrossfadeSecs 50/50 — half fades old track out (via `UAudioComponent::FadeOut`), half fades new track in (via `UAudioComponent::FadeIn`) after the timer fires. This prevents the audio click that would occur if the SoundBase asset was swapped while volume was non-zero. All fade calls clamp to 0.05f minimum (mirrors VMusicCrossfadeManager's SafeFade floor).

**OnCrossfadeTimerFired():** Toggles `bChannelAIsActive`, calls `FadeIn` on the (now-active) pending channel, calls `SwitchWeatherLayer()` to re-establish the weather overlay, fires `OnAmbientTrackChanged(ZoneID, TimeZone, Weather)` BlueprintImplementableEvent.

**Duplicate crossfade suppression:** If `StartCrossfade()` is called while state is `FadingOut`, only `PendingAmbientData` and `PendingZoneID` are updated — the in-flight timer is NOT restarted. The already-fading track completes its fade, then the most recently queued data plays. This prevents audio stutter when zone transitions arrive in quick succession.

#### HandleTimezoneChanged optimization

Only initiates a crossfade when `GetLoopForTimeZone(NewZone) != GetLoopForTimeZone(OldZone)`. Zones without a DawnLoop or DuskLoop defined will not trigger unnecessary crossfades on Dawn/Dusk transitions — the fallback returns the same DayLoop/NightLoop already playing.

#### UVZoneAmbientData — WeatherOverrides TMap

`TMap<EVWeatherType, TObjectPtr<USoundBase>> WeatherOverrides` — additive weather SFX played simultaneously with the base time-of-day loop. Clear and Cloudy typically have no entry (no audio change from baseline). Rain, Storm, Fog, Snow, etc. each point to a looping SFX asset. `GetWeatherOverride(Weather)` returns `nullptr` on missing key — callers treat null as "no weather SFX for this weather."

#### Audio Component Anchor Actor Pattern

UGameInstanceSubsystem cannot directly hold `UPROPERTY()` UAudioComponents — UE5 requires components to have an owning actor. The system spawns an `AActor` with `RF_Transient | RF_RootSet` flags in `CreateAudioChannels()` and creates all three components on it. The actor is never added to any level and exists purely as a component host for the subsystem's lifetime. Same pattern recommended for any subsystem that needs audio.

**Deviation from plan:** `GetZoneDataByID(FName)` used in `GetAmbientDataForZone()` instead of the plan's assumed `GetZoneData()`. Read of `VZoneManager.h` before implementing caught the correct method name.

IMPORTANT — Blueprint setup for Phase 76:
1. Create `DA_ZoneAmbient_<ZoneID>` DataAssets for each zone that needs ambient audio. Assign to `UVZoneData::AmbientData` in each `DA_Zone_<ZoneID>` asset.
2. `UVAmbientAudioManager` auto-initializes as a GameInstanceSubsystem — no manual creation required.
3. Optionally create `BP_VAmbientAudioManager` (child of this class) only if you need to implement `OnAmbientTrackChanged` (for UI indicators like minimap weather icon).
4. Phase 81 settings screen: call `GetGameInstance()->GetSubsystem<UVAmbientAudioManager>()->SetAmbientVolume(NewValue)` when the ambient volume slider changes.
5. Zone DataAssets with no ambient audio (boss arenas, loading screens): leave `AmbientData` null — `SetZoneAmbient()` silences all channels gracefully.

---

### Phase 74 — Combat Banter & World Reactivity

**New files:**
- `Source/VGame/Companions/VBanterData.h` — header-only `UPrimaryDataAsset`; 8 UPROPERTY fields defining one banter line (SpeakerID, TriggerEvent, ContextFilter, MinApprovalTier, RequiredQuestFlag, BanterText, VoiceLineID, LineCooldownSeconds)
- `Source/VGame/Companions/VBanterManager.h/.cpp` — `UGameInstanceSubsystem`; binds to 8 VGameEventDispatcher delegates in Initialize(); runs a 6-gate eligibility filter (active party, approval tier, context filter, quest flag, per-line cooldown, per-companion cooldown); selects by staleness algorithm (least-recently-spoken companion first, then random among that companion's lines); FireOrEnqueue pattern (fire immediately if idle, else queue up to BanterQueueMaxDepth=2, else discard); `HandleNullriftLevelChanged` uses `NullriftWarnedZones TSet<FName>` member (not local static) for debounce
- `Source/VGame/UI/VBanterWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder 38); `ShowBanter(FVBanterLine)` public entry point; auto-dismiss via NativeTick with `if (!bIsShowing) return;` guard (zero overhead when idle); `GetDismissProgress()` [0,1] for Blueprint countdown indicator; calls `VBanterManager::DismissBanter()` in `ExecuteDismiss()` to trigger queue processing

**Modified files:**
- `VTypes.h` — Phase 74 block: `EVBanterTrigger` (11 values: None/EnemyKilled/EnemyStaggered/BurstActivated/AllyDowned/CombatVictory/ZoneEntered/AnchorDestroyed/NullriftWarning/ChapterAnnounced/LevelUp)
- `VGameConstants.h` — Phase 74 block: 7 constants (BanterGlobalCooldownSeconds=12.0, BanterCombatCooldownSeconds=8.0, BanterPerCompanionCooldownSeconds=30.0, BanterLineCooldownSeconds=120.0, BanterDisplaySeconds=3.5, BanterQueueMaxDepth=2, BanterWidgetZOrder=38)

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 74):**
- `EVBanterTrigger` (11 values) — maps gameplay events to banter categories; EnemyStaggered is registered as a trigger but HandleBurstPhaseStarted internally uses BurstActivated (the dispatcher fires OnBurstPhaseStarted, not an explicit stagger event); full Null Shield break stagger banter must be wired from Blueprint's battle manager at the stagger resolution point

**VGameConstants.h additions (Phase 74):**
- `BanterGlobalCooldownSeconds` (12.0f) — exploration; `BanterCombatCooldownSeconds` (8.0f) — combat
- `BanterPerCompanionCooldownSeconds` (30.0f) — prevents one companion monopolising all banter
- `BanterLineCooldownSeconds` (120.0f) — prevents identical line back-to-back; overridden per-line by UVBanterData::LineCooldownSeconds
- `BanterDisplaySeconds` (3.5f) — auto-dismiss timer counted in VBanterWidget::NativeTick
- `BanterQueueMaxDepth` (2) — max pending lines buffered while active line shows
- `BanterWidgetZOrder` (38) — above quest tracker (35), below subtitles (95)

#### FVBanterLine USTRUCT (VBanterManager.h)
Broadcast struct decoupling Blueprint from DataAsset lifecycle — Blueprint receives resolved plain data (SpeakerID, BanterText, VoiceLineID, TriggerEvent) rather than a raw pointer that could be GC-collected. Same pattern as FVCombatAdvisory (Phase 72).

#### UVBanterManager — 8 Dispatcher Bindings

| Handler | Dispatcher Delegate | Banter Trigger |
|---|---|---|
| HandleCharacterDied(bIsPartyMember=false) | OnCharacterDied | EnemyKilled |
| HandleCharacterDied(bIsPartyMember=true) | OnCharacterDied | AllyDowned |
| HandleBurstPhaseStarted | OnBurstPhaseStarted | BurstActivated |
| HandleCombatEnded(bVictory=true) | OnCombatEnded | CombatVictory |
| HandleZoneTransitioned | OnZoneTransitioned | ZoneEntered (ContextID=NewZoneID) |
| HandleAnchorDestroyed | OnAnchorDestroyed | AnchorDestroyed (ContextID=AnchorID) |
| HandleNullriftLevelChanged | OnNullriftLevelChanged | NullriftWarning (debounced) |
| HandleChapterAnnounced | OnChapterAnnounced | ChapterAnnounced (ContextID="Chapter_N") |
| HandleLevelUp | OnLevelUp | LevelUp (protagonist only) |

#### Staleness Selection Algorithm (UVBanterManager::SelectLine)
1. Group eligible lines by SpeakerID
2. Find the SpeakerID with the lowest (oldest) `CompanionLastBanterTime` value
3. Pick one line at random from that speaker's eligible pool

This produces natural conversational balance without needing weighted-random tuning per companion.

#### 6-Gate Eligibility Filter (UVBanterManager::GetEligibleLines)
Applied in order. A line must pass ALL gates to appear in the eligible pool:
1. `VCompanionManager::IsCompanionActive(SpeakerID)` — must be in active party (not bench)
2. `VApprovalSystem::IsAtLeastTier(SpeakerID, MinApprovalTier)` — approval gate
3. `ContextFilter == NAME_None OR ContextFilter == ContextID` — event context match
4. `RequiredQuestFlag == NAME_None OR VQuestManager::GetFlag(Flag) != 0` — story gate
5. `Now - LineLastPlayedTime[LineID] >= LineCooldown` — per-line cooldown
6. `Now - CompanionLastBanterTime[SpeakerID] >= PerCompanionCooldown` — per-companion cooldown

#### NullriftWarnedZones Debounce
`TSet<FName> NullriftWarnedZones` is a member UPROPERTY on UVBanterManager. It is NOT a local static — a local static cannot be cleared in Deinitialize() or NotifyNewGamePlus(). The set tracks zones where the warning has already fired. Remove on level drop below 0.5 allows re-warning if Nullrift re-escalates.

#### HandleLevelUp Companion Disambiguation
LevelUp banter only fires for the protagonist. Detection uses `GetWorld()->GetFirstPlayerController()->GetPawn()` actor label comparison. This is a name-based heuristic — a more robust approach (Cast to AVProtagonist + CharacterName match) was avoided to prevent a VProtagonist.h dependency in VBanterManager. If CharacterName-based matching is preferred, include VProtagonist.h and check `Pawn->CharacterName == CharacterID`.

IMPORTANT — Blueprint setup for Phase 74:
1. Create `BP_VBanterManager` (child of UVBanterManager) — no designer properties; subsystem auto-registers.
2. At game startup (GameMode BeginPlay or DataRegistry), call `RegisterAllBanterLines(AllBanterAssets)`. Create one `DA_Banter_<CompanionID>_<Trigger>_<N>` DataAsset per line in `Content/Data/Banter/`.
3. In VHUD::NativeConstruct, bind `VBanterManager::OnBanterLineReady` → create/show `BP_VBanterWidget`. Bind `OnBanterLineDismissed` → hide/RemoveFromParent.
4. Create `BP_VBanterWidget` (child of UVBanterWidget, ZOrder BanterWidgetZOrder=38). Implement `OnBanterShown(Line, bHasVoiceLine)` to set portrait (resolve from VCompanionManager/VCompanionDisplayData by SpeakerID) and subtitle text. Implement `OnBanterDismissed` to animate out then RemoveFromParent. Implement `OnVoiceLineRequested(VoiceLineID, SpeakerID)` to call VAudioManager voice playback.
5. For EnemyStaggered banter: Blueprint battle manager should call `VBlueprintEventLibrary::TriggerBanterDirect` — NOTE: no such function exists yet. Instead, Blueprint must call `VBanterManager::TriggerBanter_EnemyStaggered()` — but TriggerBanter is private. Solution: expose a BlueprintCallable `NotifyEnemyStaggered()` method on VBanterManager if stagger-specific banter is needed (Phase 74 ships without this — stagger fires through OnBurstPhaseStarted → BurstActivated instead).

---

### Phase 71 — Hotbar & Control Layout System

**New files:**
- `Source/VGame/Characters/VHotbarComponent.h/.cpp` — `UActorComponent` attached to `AVProtagonist` only. Manages 4 named-item slots (`TArray<FName> HotbarSlots`, always exactly `HotbarSlotCount = 4` entries, `NAME_None` = empty). `AssignItemToSlot(SlotIndex, ItemID)` validates inventory membership before writing. `UseItemInSlot(SlotIndex)` deducts 1 from `VInventoryComponent` and fires `OnHotbarItemUsed` — it does NOT apply gameplay effects; that is Blueprint's job. Slots are NOT auto-cleared when count reaches 0 (intentional UX "restock me" cue). `SaveToSaveData` / `LoadFromSaveData` handle forward/backward save compatibility by padding short arrays with `NAME_None` and truncating oversized ones.
- `Source/VGame/UI/VHotbarWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder 30, below quest tracker at 35). Binds to `VHotbarComponent::OnHotbarSlotChanged` and `OnHotbarItemUsed` in `NativeConstruct`; unbinds in `NativeDestruct`. Binds to `AVValdruunPlayerController::OnInputContextChanged` to hide outside `EVInputContext::Exploration`. `bIsVisible` redundancy guard prevents duplicate `OnHotbarShown`/`OnHotbarHidden` events (mirrors Phase 69 pattern). `NotifyOpenAssignMenu(SlotIndex)` fires `OnOpenAssignMenu(SlotIndex, AllItems)` BIE — passes all inventory items; Blueprint filters to `EVItemType::Consumable` via `VDataRegistry` (same delegation boundary as `VEquipmentWidget` Phase 58).
- `Source/VGame/UI/VHotbarAssignWidget.h/.cpp` — Abstract `UUserWidget`; modal overlay for assigning a consumable to a slot. `OpenForSlot(InSlotIndex, InItems, bSlotOccupied)` caches `VHotbarComponent` and fires `OnPopulated` BIE. `NotifyItemSelected(ItemID)` → `VHotbarComponent::AssignItemToSlot()` → `OnAssignConfirmed(SlotIndex, ItemID)`. `NotifyClearSlot()` → `ClearSlot()` → `OnAssignConfirmed(SlotIndex, NAME_None)`. `NotifyCancel()` → `OnAssignCancelled()`. `bChoiceMade` guard prevents double-fire from input buffering.
- `Source/VGame/UI/VControlLayoutWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder 65). Read-only button-reference screen. `FVControlEntry` USTRUCT (ActionLabel, ButtonLabel, Category). `OpenScreen()` builds 14 entries via `BuildControlEntries(Device)` and fires `OnControlsReady(Entries, DeviceType)` BIE. Binds to `AVValdruunPlayerController::OnInputDeviceChanged`; fires `OnDeviceChanged(NewEntries, NewDeviceType)` BIE for hot-swap while open. All button label resolution delegates to `UVButtonPromptLibrary::GetShortButtonLabel()` — single source of truth shared with the Phase 68 inline prompt system.

**Modified files:**
- `VGameConstants.h` — Phase 71 block: `HotbarSlotCount` (4), `HotbarWidgetZOrder` (30), `ControlLayoutWidgetZOrder` (65)
- `Save/VValdruunSaveGame.h` — `FVHotbarSaveData` USTRUCT (`TArray<FName> SlotItemIDs`) added before `FVProtagonistSaveData`; `FVHotbarSaveData HotbarData` field added to `FVProtagonistSaveData`

**No VTypes.h additions. No Build.cs changes.**

**VGameConstants.h additions (Phase 71):**
- `HotbarSlotCount` (4) — always use this constant in loop bounds; never hardcode `4`
- `HotbarWidgetZOrder` (30) — below quest tracker (35) and all other HUD layers
- `ControlLayoutWidgetZOrder` (65) — above equipment widget (50) and character page (60)

#### UVHotbarComponent (UActorComponent — Characters/VHotbarComponent.h/.cpp)

**UseItemInSlot() intent split:** C++ calls `VInventoryComponent::RemoveItem(ItemID, 1)` and fires `OnHotbarItemUsed(SlotIndex, ItemID, RemainingCount)`. It does NOT call healing, status clear, or any gameplay system. Blueprint binds `OnHotbarItemUsed` and routes to `VStatusEffectManager`, character stats, etc. This is an intentional responsibility split — the hotbar component is pure bookkeeping.

**Empty-slot UX intent:** When `RemainingCount` reaches 0 after a use, the slot assignment (`HotbarSlots[SlotIndex]`) is NOT cleared. The occupied-but-empty slot is a visible "restock me" cue. `VHotbarWidget` should grey out slots where `GetSlotItemCount()` returns 0.

**LoadFromSaveData broadcast:** Broadcasts `OnHotbarSlotChanged` for every slot after loading. VHotbarWidget doesn't need a "refresh all" — it just binds the delegate and receives slot updates from save restore automatically.

**AssignItemToSlot inventory gate:** Passing an ItemID that is not currently in inventory is rejected (logs Warning, returns false). This prevents ghost-assignment of items the player doesn't own.

IMPORTANT — `FVHotbarSaveData` must appear BEFORE `FVProtagonistSaveData` in `VValdruunSaveGame.h` because it is an inline embedded field (not a pointer). C++ requires the complete type at the point of embedding.

IMPORTANT — Blueprint setup for Phase 71:
1. Attach `BP_VHotbarComponent` to `BP_VProtagonist`. In VSaveManager, call `SaveToSaveData(ProtagonistSave.HotbarData)` and `LoadFromSaveData(ProtagonistSave.HotbarData)`.
2. `BP_VHotbarWidget` (ZOrder 30): implement `OnSlotUpdated` to resolve icon via VDataRegistry and update count badge; implement `OnSlotItemUsed` for brief use animation; implement `OnHotbarShown/Hidden` for slide/fade. Wire D-pad/1–4 keys to `NotifySlotActivated(Index)`. Wire long-press to `NotifyOpenAssignMenu(Index)`. **Separately** bind `VHotbarComponent::OnHotbarItemUsed` in Blueprint to apply the item's gameplay effect.
3. `BP_VHotbarAssignWidget`: implement `OnPopulated` to build list filtered to `EVItemType::Consumable` via VDataRegistry; implement `OnAssignConfirmed/OnAssignCancelled` with RemoveFromParent().
4. `BP_VControlLayoutWidget` (ZOrder 65): implement `OnControlsReady` to populate grouped table; implement `OnDeviceChanged` to rebuild on device swap; implement `OnControlsClosed` with RemoveFromParent(). Open from pause menu.

---

### Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks

**New files:**
- `Source/VGame/UI/VQuestTrackerWidget.h/.cpp` — Abstract UUserWidget; exploration HUD card showing tracked quest name + active objective. Binds to `VQuestManager::OnTrackedQuestChanged` and `VPlayerController::OnInputContextChanged`. Visible only in Exploration context; hidden in Combat/Menu/Cutscene. `FVQuestTrackerEntry` USTRUCT (QuestID, DisplayName, CurrentObjectiveText, ActiveObjectiveIndex, TotalObjectives) — populated from `VQuestManager::GetQuestData()` + `GetActiveObjectiveIndex()`. `OnTrackerFlash()` BIE fires on quest switch (QuestTrackerCycleFlashSeconds = 0.15s flash cue). `SetTrackerVisible(bool)` private guard prevents duplicate Show/Hide events.
- `Source/VGame/UI/VSubtitleWidget.h/.cpp` — Abstract UUserWidget; driven subtitle display layer. `ShowSubtitle(FText, Duration, EVSubtitleSource)` with `FTimerHandle` auto-hide (Duration=0 waits for explicit `HideSubtitle()`). `SyncWithDialogueLine(FText, float)` — called by VDialogueManager per dialogue line. `AreSubtitlesEnabled()` reads `VValdruunGameInstance::GetCurrentSettings().bSubtitlesEnabled`. Hides automatically when Combat context entered (battle has its own text layer). `EVSubtitleSource` (None/Dialogue/Cutscene) tags which system is driving the subtitle.
- `Source/VGame/UI/VPlatformHookLibrary.h/.cpp` — UBlueprintFunctionLibrary; static `GetButtonLabel(ActionName, DeviceType)` maps 11 action names × 3 device types to platform-correct button label text. Internal `static const FButtonRow GButtonTable[]` — zero heap allocation per call. `GetShortButtonLabel()` (same result, separate function for Blueprint layout distinction). `IsGamepadActive()` convenience query. 11 supported actions: Confirm/Cancel/PrimaryAction/ReactionAction/QuickAction/TriggerBurst/SwitchRowForward/SwitchRowBack/OpenMenu/Interact/Skip.

**Modified files:**
- `VTypes.h` — Phase 69 block: `EVSubtitleSource` enum (3 values: None/Dialogue/Cutscene)
- `VGameConstants.h` — Phase 69 block: `QuestTrackerWidgetZOrder` (35), `SubtitleWidgetZOrder` (95), `QuestTrackerCycleFlashSeconds` (0.15f), `SubtitleFadeSeconds` (0.25f)
- `Input/VPlayerController.h` — `FOnInputContextChanged` delegate declared at file scope; `OnInputContextChanged` UPROPERTY added (BlueprintAssignable)
- `Input/VPlayerController.cpp` — All 5 context-switch methods now broadcast `OnInputContextChanged(OldContext, NewContext)`: `SetInputContextExploration` (capture-before-assign), `SetInputContextCombat` (capture-before-assign), `SetInputContextMenu` (broadcasts CurrentContext→Menu without modifying CurrentContext), `ExitMenuContext` (broadcasts Menu→CurrentContext on menu close), `SetInputContextCutscene` (capture-before-assign)

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 69):**
- `EVSubtitleSource` (3 values: None/Dialogue/Cutscene) — tags which system is driving the active subtitle; Blueprint uses this to apply different styling (speaker name shown for Dialogue, cinematic style for Cutscene)

**VGameConstants.h additions (Phase 69):**
- `QuestTrackerWidgetZOrder` (35) — below HUD (45) and subtitle (95); exploration layer
- `SubtitleWidgetZOrder` (95) — above HUD/tracker, below tutorial hints (150) and loading screen (200)
- `QuestTrackerCycleFlashSeconds` (0.15f) — duration hint for the Blueprint flash animation on quest switch
- `SubtitleFadeSeconds` (0.25f) — fade duration hint for Blueprint subtitle panel animation

#### FOnInputContextChanged (VPlayerController.h)
`DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams` — fires on EVERY context transition (Exploration↔Combat, stacked Menu open/close, Cutscene entry). Both `VQuestTrackerWidget` and `VSubtitleWidget` bind to this in `NativeConstruct` and unbind in `NativeDestruct`. No per-frame polling needed.

**Capture-before-assign pattern (SetInputContextExploration/Combat/Cutscene):**
The old context MUST be captured into a local `const EVInputContext OldContext_X = CurrentContext` BEFORE `CurrentContext` is overwritten. Reversing the order would broadcast (NewContext, NewContext) — both params identical. This pattern is used by all three full-swap methods.

**SetInputContextMenu stacked model:**
`SetInputContextMenu` does NOT modify `CurrentContext` — it layers Menu on top of the base. So it broadcasts `(CurrentContext, Menu)` using the base value directly (no OldContext capture needed). `ExitMenuContext` broadcasts `(Menu, CurrentContext)` — symmetric restoration. `GetCurrentInputContext()` NEVER returns `EVInputContext::Menu`; the delegate stream is the only way to receive Menu open/close signals.

#### UVQuestTrackerWidget context-hide behavior

Show condition: `NewContext == EVInputContext::Exploration`. Hide condition: any other context. The redundancy guard (`bIsVisible` flag) in `SetTrackerVisible()` prevents Blueprint from receiving duplicate `OnTrackerShown`/`OnTrackerHidden` events when two identical contexts arrive in sequence (e.g. two Exploration broadcasts).

IMPORTANT — `HandleTrackedQuestChanged` and `HandleInputContextChanged` MUST have `UFUNCTION()` macros. UE5 dynamic delegates locate callbacks via reflection — without `UFUNCTION()` the `AddDynamic()` call compiles silently but the callback never fires at runtime.

IMPORTANT — `VQuestManager::GetTrackedQuestID()`, `GetQuestData(FName)`, and `GetActiveObjectiveIndex(FName)` are used by VQuestTrackerWidget. If any of these don't exist yet on VQuestManager, they must be added. `GetTrackedQuestID()` should return `NAME_None` when nothing is tracked.

#### UVSubtitleWidget auto-hide timer

`FTimerHandle AutoHideTimerHandle` — `GetWorld()->GetTimerManager().SetTimer(...)` schedules `HandleAutoHideTimer()` after `Duration` seconds. `ClearTimer()` is called in both `HideSubtitle()` and `NativeDestruct()` to prevent callbacks into destroyed objects. Duration=0 path intentionally skips `SetTimer` — caller must call `HideSubtitle()` explicitly (used for player-input-gated dialogue).

IMPORTANT — Blueprint setup for Phase 69:
1. Create `BP_VQuestTrackerWidget` (child of UVQuestTrackerWidget, ZOrder 35). Implement `OnTrackerUpdated(Entry)` to set text widgets from Entry fields. Implement `OnTrackerShown/Hidden` with slide-in/slide-out animations. Implement `OnTrackerFlash` with a 0.15s highlight pulse. VHUD adds the widget and calls `RefreshTrackedQuest()` on first show.
2. Create `BP_VSubtitleWidget` (child of UVSubtitleWidget, ZOrder 95). Implement `OnSubtitleShown(Text, Source)` to fade in the subtitle panel and set text; use Source to conditionally show speaker-name header. Implement `OnSubtitleHidden` to fade out. VDialogueManager calls `SyncWithDialogueLine(LineText, LineDuration)` per line; cinematic system calls `ShowSubtitle(Text, Duration, Cutscene)`.
3. No new Blueprint required for VPlatformHookLibrary — it's a static BFL; any Blueprint can call `GetButtonLabel(ActionName, GetCurrentInputDevice())` to get the correct label for the current device. Pair with `VButtonPromptWidget` (Phase 68) where icon + label are both needed.

---

### Phase 73 — Enemy Skill System & Archon AI

**New files:**
- `Source/VGame/AI/VEnemySkillData.h` — header-only `UPrimaryDataAsset`; 18 UPROPERTY fields defining one skill (ID, type, targets, damage, effects, weighting, cooldown, telegraph, summon)
- `Source/VGame/AI/VEnemySkillSet.h/.cpp` — `UPrimaryDataAsset` grouping a boss's full skill list; `FVPhaseSkillOverride` USTRUCT for per-phase skill lists + behavior modes; `GetSkillsForPhase()`, `GetBehaviorModeForPhase()`, `ValidateSkillSet()`
- `Source/VGame/AI/VBossSkillPhaseData.h` — header-only `UPrimaryDataAsset`; phase transition event data (voice, music, summons, NullriftStacksOnEntry, shield restoration, behavior mode)
- `Source/VGame/AI/VEnemyAIDecisionTree.h/.cpp` — `UObject` (not UActorComponent) owned by `VEnemyAIController`; 5-step selection pipeline: GetSkillsForPhase → FilterEligibleSkills → ComputeWeights (behavior mode weighted) → WeightedRandomIndex → fallback to BasicAttackFallback; cooldown tracking via `TMap<FName, int32> SkillCooldowns`
- `Source/VGame/AI/VArchonSkillComponent.h/.cpp` — `UActorComponent` attached to `AVBossCharacter`; dispatches by `ArchonIndex (1–7)` to per-Archon handlers; implements Glacial Entombment, Ashen Eruption, Tidelock Spiral, Rootbind Surge, Gale Fracture, Radiant Crucible, Null Consuming; Mirror state tracking for Seraphveil

**Modified files:**
- `VTypes.h` — Phase 73 block: `EVEnemySkillType` (13 values), `EVEnemyTargetType` (9 values), `EVAIBehaviorMode` (6 values: Balanced/Aggressive/Defensive/Erratic/Desperate/Passive)
- `VGameConstants.h` — Phase 73 constants: `AIDesperateModeHPThreshold` (0.20f), `AIDefensiveModeHPThreshold` (0.45f), `AIDesperateSignatureWeightMultiplier` (3.0f), `AIDefensiveSkillWeightMultiplier` (2.5f), `AIAggressiveDamageWeightMultiplier` (2.0f), `GravityAbilityMinHPPercent` (0.01f), `MirrorAbilityActiveTurns` (2), `EnemySkillSetMaxSkills` (12), `EnemySkillMinCooldownTurns` (1), `EnemySkillMaxCooldownTurns` (10), `EnemySummonMaxUnitsPerSkill` (3), `EnemyMaxBuffStacks` (5)
- `AI/VEnemyData.h` — `TObjectPtr<UVEnemySkillSet> SkillSet` UPROPERTY added; full `#include "VEnemySkillSet.h"` required (not forward declaration) because `TObjectPtr` appears in UPROPERTY
- `AI/VEnemyAIController.h/.cpp` — `ExecuteAISkill(Target, UVEnemySkillData*)` BIE added; `NotifySkillExecuted(FName)` BlueprintCallable; `SetBehaviorMode()`/`GetBehaviorMode()`; `TObjectPtr<UVEnemyAIDecisionTree> DecisionTree` UPROPERTY; `EVAIBehaviorMode CurrentBehaviorMode`; `OnPossess` creates tree when `EnemyData->SkillSet` is present; `HandleTurnBegun` dual-path: SkillSet present → decision tree path, null → legacy `SelectAction`/`ExecuteAITurn`
- `AI/VBossCharacter.h/.cpp` — `TArray<TObjectPtr<UVBossSkillPhaseData>> PhaseDataAssets` UPROPERTY; `UpdatePhaseSkills(int32 TransitionIndex)` private method; inserted as Step 2.5 in `ExecutePhaseTransition` between shield reset (Step 2) and party status application (Step 3)

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 73):**
- `EVEnemySkillType` (13 values): BasicAttack/ElementalAttack/StatusAttack/HealSelf/Shield/SummonMinion/AoEAttack/Signature/NullAbility/MirrorAbility/GravityAbility/BuffSelf/Taunt
- `EVEnemyTargetType` (9 values): SingleEnemy/AllEnemies/LowestHPEnemy/HighestHPEnemy/RandomEnemy/LowestMPEnemy/Self/AllAllies/RandomAlly
- `EVAIBehaviorMode` (6 values): Balanced/Aggressive/Defensive/Erratic/Desperate/Passive

**VGameConstants.h additions (Phase 73):** (see modified files above for all 12 values)

#### Dual-Path Design — Zero Blueprint Breakage

IMPORTANT — `EnemyData->SkillSet == null` → existing enemy path unchanged: `SelectAction()` + `ExecuteAITurn(Target, EVAIActionType)` BIE. `EnemyData->SkillSet != null` → new path: `DecisionTree->SelectSkill()` + `ExecuteAISkill(Target, UVEnemySkillData*)` BIE. Both BIEs can exist in the same Blueprint without conflict. Never assign a SkillSet to an enemy without also implementing `ExecuteAISkill` in that enemy's Blueprint.

#### UVEnemyAIDecisionTree (UObject — AI/VEnemyAIDecisionTree.h/.cpp)

Owned via `UPROPERTY()` on `AVEnemyAIController`. Created with `NewObject<>(this)` in `OnPossess`. Selection pipeline:
1. Passive mode early return → fires `ExecuteAISkill` with `BasicAttackFallback`
2. `GetSkillsForPhase(CurrentPhaseIndex)` → phase-specific or base skill list
3. `FilterEligibleSkills()` — removes: cooldown > 0, bNullbornOnly without Nullborn difficulty, HP outside [RequiredMinHPPercent, RequiredMaxHPPercent]
4. `ComputeWeights()` — behavior mode multipliers applied: Erratic=random 1–100, Aggressive=×2.0 on damage types, Defensive=×2.5 on Shield/SelfBuff, Desperate=×3.0 on Signature/NullAbility; floor at 1.0f
5. `WeightedRandomIndex()` — `FMath::FRand() * TotalWeight` walk
6. Falls back to `BasicAttackFallback` if all skills filtered out

`RegisterSkillUsed(skill)` sets cooldown at selection time (before BIE fires). `TickCooldowns()` is called by `NotifySkillExecuted()` after Blueprint animation resolves.

#### UVArchonSkillComponent (UActorComponent — AI/VArchonSkillComponent.h/.cpp)

IMPORTANT — Blueprint setup: Create `BP_VArchonSkillComponent` (child of `UVArchonSkillComponent`). Implement all 7 `On*` BIEs for VFX, camera shake, and voice lines. Set `ArchonIndex` in class defaults per Archon boss Blueprint. Attach to the AVBossCharacter actor. When `VEnemyAIController` selects a skill with `SkillType == Signature/NullAbility/MirrorAbility/GravityAbility`, Blueprint must call `ExecuteCustomSkill(SkillID, Targets)` — the routing from `ExecuteAISkill` to this component is done in Blueprint, not C++.

IMPORTANT — Mirror state (`bMirrorStateActive`): `IsMirrorStateActive()` returns true after Seraphveil's Null Consuming fires. Battle manager Blueprint must check this before resolving player skills — the next player skill is reflected at the user. Call `TickMirrorState()` at the END of each enemy turn to decrement the counter. State clears automatically after `MirrorAbilityActiveTurns` (2) turns.

IMPORTANT — Archon 4 (Verdant) Rootbind Surge: The `OnRootbindSurge(BoundTarget, BruntTargets)` BIE receives separate arrays for the stunned target and the Brunt-applied targets. Blueprint handles the visual distinction; C++ already applied both effects mechanically before the BIE fires.

IMPORTANT — Archon 5 (Aethori) Gale Fracture: C++ applies 50% current HP damage (floored at `GravityAbilityMinHPPercent` × MaxHP = 1%). Blueprint must handle pushing all surviving party members to Rearguard row — C++ cannot manipulate formation directly.

#### VBossCharacter::UpdatePhaseSkills (AI/VBossCharacter.cpp)

Called in `ExecutePhaseTransition` between Step 2 (shield reset) and Step 3 (party status). Uses `CurrentPhaseIndex` **after** it has been incremented in Step 1 — reads the behavior mode for the NEW phase, not the old one. Casts `GetController()` to `AVEnemyAIController` to call `SetBehaviorMode()`. No-op with Warning if controller is null (boss not yet possessed). NullriftStacksOnEntry loops call `AddNullriftStack()` per stack per target (caps at 5 are handled by VStatusEffectManager).

#### EVActionIntentType Reuse

IMPORTANT — `EVActionIntentType` was NOT added to VTypes.h in Phase 73. It already existed from Phase 33 (line 933 in VTypes.h). `VEnemySkillData::TelegraphIntentType` is `EVActionIntentType`. Do not redefine it.

---

### Phase 72 — Companion Tactical Advisory & Zone Intelligence

**New files:**
- `Source/VGame/Companions/VTacticalAdvisorSystem.h/.cpp`
- `Source/VGame/Companions/VZoneThreatData.h`
- `Source/VGame/UI/VZoneTooltipWidget.h/.cpp`
- `Source/VGame/UI/VZoneBiomeInfoPanel.h/.cpp`
- `Source/VGame/UI/VCompanionRecommendationWidget.h/.cpp`
- `Source/VGame/UI/VCombatAdvisoryWidget.h/.cpp`

**Modified files:**
- `VTypes.h` — Phase 72 block: `EVThreatLevel`, `EVPartyMatchState`, `EVBriefingQuality` enums + `FVCombatAdvisory` struct
- `VGameConstants.h` — Phase 72 constants block
- `World/VZoneData.h` — `TObjectPtr<UVZoneThreatData> ThreatProfile` field added
- `UI/VWorldMapWidget.h/.cpp` — hover tooltip, biome info panel, element overlay toggle
- `UI/VFastTravelWidget.h/.cpp` — `ThreatLevel`, `DominantElement`, `PartyMatchState` on `FVFastTravelEntry`
- `UI/VInnRestSequenceWidget.h/.cpp` — `ShowTacticalAdvisory` added to `EInnRestStep` enum
- `World/VDungeonZone.h/.cpp` — `NotifyFirstRoomEntered()` + `FOnFirstRoomEntered` delegate + `bFirstRoomEntered` guard
- `Quests/VGuildPost.h/.cpp` — `GetBriefingForQuest(FName QuestID, FName ZoneID)` with zone intel section
- `UI/VPartySwapWidget.h/.cpp` — `SetZoneAdvisoryContext()`, `GetAdvisoryZoneID()`, `AdvisoryZoneID` private field
- `UI/VHUD.h/.cpp` — `ShowCombatAdvisory()`, `DismissCombatAdvisory()`, Nullborn gate, `bAdvisoryShowing` guard

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 72):**
- `EVThreatLevel` (4 values: Low/Medium/High/Boss)
- `EVPartyMatchState` (3 values: GoodMatch/NeutralMatch/RoughMatch) — computed by VTacticalAdvisorSystem against the active party
- `EVBriefingQuality` (3 values: Basic/Standard/Full) — gated by Cassin approval tier in GetBriefingForQuest()
- `FVCombatAdvisory` USTRUCT: `ZoneID, ThreatLevel, PartyMatchState, BriefingQuality, DominantEnemyElements, RecommendedCompanionIDs, PartyMatchText`

**VGameConstants.h additions (Phase 72):**
- `AdvisoryWidgetAutoDismissSeconds` (5.0f) — default auto-dismiss duration for VCombatAdvisoryWidget
- `ZoneTooltipHoverDelaySeconds` (0.4f) — delay before VZoneTooltipWidget appears on world map hover
- `VCombatAdvisoryWidgetZOrder` (120) — below loading screen (200) and chapter announcements (110)
- `ZoneTooltipWidgetZOrder` (105), `ZoneBiomeInfoPanelWidgetZOrder` (50)

#### UVZoneThreatData (UDataAsset — Companions/VZoneThreatData.h)
Read-only data asset assigned via `UVZoneData::ThreatProfile`. Fields: `ThreatLevel`, `DominantEnemyElements TArray<EVElementType>`, `BestiaryCodes TArray<FName>`, `RecommendedCompanionIDs TArray<FName>`, `ThreatSummary FText`, `bIsSafeZone bool`.

Create one per zone: `DA_ZoneThreatData_<ZoneID>` — assign in VAllZonesData.h zone ThreatProfile fields. Safe zones (cities, hubs) leave ThreatProfile null; advisory is skipped silently.

#### UVTacticalAdvisorSystem (UGameInstanceSubsystem — Companions/VTacticalAdvisorSystem.h/.cpp)
Central advisory engine. Key methods:
- `GetZoneThreatData(ZoneID)` → `UVZoneThreatData*` — null on safe zones / unmapped zones
- `BuildCombatAdvisory(ZoneID)` → `FVCombatAdvisory` — assembles full advisory struct from ThreatData + active party state
- `GetRecommendedCompanions(ZoneID)` → `TArray<FVCompanionRecommendation>` — up to 3 companions with suitability reason; reads `VCompanionManager::GetActiveParty()` + bench state
- `GetPartyMatchText(ZoneID)` → `FText` — brief localized string ("Party well-matched / manageable / rough match")
- `GetZoneElementColor(EVElementType)` → `FLinearColor` — same color table as `AVHUD::GetElementColor()`

`FVCompanionRecommendation` USTRUCT: `CompanionID (FName)`, `RecommendationReason (FText)`, `SuitabilityState (EVCompanionSuitability)`.

`EVCompanionSuitability` (3 values: Recommended/Manageable/RoughMatch) — Blueprint-visible enum for companion card badge tinting.

#### VDungeonZone additions (World/VDungeonZone.h/.cpp)
- `FOnFirstRoomEntered` — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFirstRoomEntered, FName, DungeonID)`
- `NotifyFirstRoomEntered()` — BlueprintCallable; single-fire guard via `bFirstRoomEntered` (mirrors existing `bHasBeenEntered` pattern for `OnZoneFirstEntered`); Blueprint calls this from the first room's BeginOverlap
- `OnFirstRoomEntered` — BlueprintAssignable delegate; Blueprint wires to `AVHUD::ShowCombatAdvisory(DungeonID)`

IMPORTANT — `bFirstRoomEntered` is per-session (not saved). On reloading a save mid-dungeon, it resets to false — the advisory fires again on the first room overlap. This is intentional: the player just loaded in and the advisory is a one-time contextual reminder, not a gated event.

#### VGuildPost additions (Quests/VGuildPost.h/.cpp)
- `GetBriefingForQuest(FName QuestID, FName ZoneID) const` — BlueprintCallable; returns `FText` combining:
  1. Quest `Description` from `FindCommissionOnBoard(QuestID)` (fallback: `"No commission brief available."`)
  2. If ZoneID is valid and ThreatData exists: separator + zone threat/element/party match intel rows
- `EVBriefingQuality` gates are computed inside `VTacticalAdvisorSystem::BuildCombatAdvisory()` based on Cassin approval tier; `GetBriefingForQuest()` always returns the full assembled text

IMPORTANT — `UVQuestData` has no `TargetZoneID` field. The ZoneID must be passed explicitly by the caller (VGuildPostWidget knows which zone a commission targets — it reads from its own UI context). Never add a ZoneID field to VQuestData; quests can span multiple zones.

#### VPartySwapWidget additions (UI/VPartySwapWidget.h/.cpp)
- `SetZoneAdvisoryContext(FName ZoneID)` — must be called BEFORE `OpenSwapScreen()`; caches `AdvisoryZoneID`; fires `OnAdvisoryContextSet(ZoneID, Recommendations)` if ThreatData exists; fires `OnAdvisoryContextUnavailable()` for safe zones
- `GetAdvisoryZoneID()` — BlueprintPure; Blueprint reads in `OnSwapScreenOpened` to decide whether to render suitability badge layer
- `OnAdvisoryContextSet(ZoneID, TArray<FVCompanionRecommendation>)` — BlueprintImplementableEvent; Blueprint updates "Recommended for zone" banner
- `OnAdvisoryContextUnavailable()` — BlueprintImplementableEvent; Blueprint hides advisory banner for safe zones

IMPORTANT — Full `#include "Companions/VTacticalAdvisorSystem.h"` is required in VPartySwapWidget.h (not just forward declaration) because `FVCompanionRecommendation` appears in a `BlueprintImplementableEvent` parameter signature. The `UFUNCTION` macro needs the complete struct definition at compile time.

#### VHUD additions (UI/VHUD.h/.cpp)
- `ShowCombatAdvisory(FName ZoneID)` — BlueprintCallable entry point; guards: `bAdvisoryShowing`, `ZoneID.IsNone()`, Nullborn difficulty gate via `VDifficultySubsystem::GetCurrentDifficulty()`, null ThreatData (safe zones); calls `OnShowCombatAdvisory(Advisory)` BIE
- `DismissCombatAdvisory()` — BlueprintCallable; clears `bAdvisoryShowing`; calls `OnDismissCombatAdvisory()` BIE
- `OnShowCombatAdvisory(FVCombatAdvisory)` / `OnDismissCombatAdvisory()` — BlueprintImplementableEvents; Blueprint creates/animates `VCombatAdvisoryWidget`

IMPORTANT — Nullborn gate is in C++ (not Blueprint). `EVDifficulty::Nullborn` players will always receive a no-op from `ShowCombatAdvisory()`. Blueprint callers do not need to know about difficulty.

IMPORTANT — Blueprint setup for the full Phase 72 wiring:
1. VDungeonZone: Blueprint first-room trigger → `NotifyFirstRoomEntered()` → `OnFirstRoomEntered` delegate → `AVHUD::ShowCombatAdvisory(DungeonID)`
2. VInnRestSequenceWidget: `ShowTacticalAdvisory` step → create `VCompanionRecommendationWidget`, call `PopulateForZone(ZoneID, Recommendations)`
3. VGuildPostWidget: commission briefing panel → `GetBriefingForQuest(QuestID, ZoneID)` → display returned FText
4. VPartySwapWidget: call `SetZoneAdvisoryContext(ZoneID)` before `OpenSwapScreen()`; implement `OnAdvisoryContextSet` to show recommendation banner
5. VHUD: implement `OnShowCombatAdvisory` to create/add `VCombatAdvisoryWidget`, call `PopulateFromAdvisory(Advisory)`; implement `OnDismissCombatAdvisory` to remove/animate out

---

### Phase 68 — Button Prompt System & Inventory Sort

**New files:**
- `Source/VGame/UI/VButtonPromptLibrary.h/.cpp`
- `Source/VGame/UI/VButtonPromptWidget.h/.cpp`

**Modified files:**
- `VTypes.h` — Phase 68 block added: `EVInputDeviceType`, `EVInventorySortMode`, `FVItemEntry`
- `Input/VPlayerController.h/.cpp` — device detection + `OnInputDeviceChanged` delegate added
- `Items/VInventoryComponent.h/.cpp` — `GetAllItemsAsArray()` + `GetItemsSortedByQuantity()` added
- `UI/VInventoryWidget.h/.cpp` — `NotifySortModeChanged()` + `CurrentSortMode` added

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 68):**
- `EVInputDeviceType` (3 values: KeyboardMouse/XboxGamepad/PlayStationGamepad)
- `EVInventorySortMode` (5 values: Default/ByType/ByNameAscending/ByValueDescending/ByQuantityDescending)
- `FVItemEntry` USTRUCT: `ItemID (FName)`, `Count (int32)` — placed here (not in VInventoryComponent.h) to avoid circular dependency with VInventoryWidget

#### FOnInputDeviceChanged (VPlayerController.h)
`DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam` — fires when the player's active input device family changes. `VButtonPromptWidget` binds via `AddDynamic` on NativeConstruct; must unbind in NativeDestruct to prevent dangling pointers.

#### AVValdruunPlayerController additions (Input/VPlayerController.h/.cpp)
- `bIsPlayStationPlatform` (EditDefaultsOnly bool, default false) — set per platform build in BP_VPlayerController to select PS vs Xbox icon sets. `FKey::IsGamepadKey()` cannot distinguish the two families at runtime.
- `GetCurrentInputDevice()` — BlueprintPure; returns `CurrentInputDevice`
- `OnInputDeviceChanged` — BlueprintAssignable delegate
- `InputKey(const FInputKeyParams& Params)` override — fires before Enhanced Input; `Params.Key.IsGamepadKey()` detects gamepad family; `Super::InputKey()` always called and returned
- `SetInputDevice(NewDevice)` — private; redundancy guard prevents broadcast on every key press of same device

#### UVButtonPromptLibrary (UDataAsset — UI/VButtonPromptLibrary.h/.cpp)
- `FVButtonIconSet` USTRUCT: `TMap<FName, TObjectPtr<UTexture2D>> ActionIcons`
- Three icon set fields: `KeyboardMouseIcons`, `XboxGamepadIcons`, `PlayStationGamepadIcons`
- `GetIcon(EVInputDeviceType, FName)` — switch on device type → `FindRef(ActionName).Get()`; logs Warning if null so designers know missing icons
- Create one asset: `DA_ButtonPromptLibrary` — assign to `BP_VButtonPromptWidget::PromptLibrary` class defaults

#### UVButtonPromptWidget (Abstract UUserWidget — UI/VButtonPromptWidget.h/.cpp)
- Inline widget placed inside any HUD/menu wherever a button prompt is needed
- `ActionName (FName)` + `PromptLibrary (TObjectPtr<UVButtonPromptLibrary>)` — EditAnywhere; set per-instance or in BP_VButtonPromptWidget class defaults
- `GetCurrentDevice()` BlueprintPure — Blueprint reads this for label text ("Press A" vs "Press Cross")
- `OnIconUpdated(UTexture2D* NewIcon, EVInputDeviceType NewDeviceType)` BlueprintImplementableEvent — Blueprint sets Image brush; `NewIcon` may be nullptr (show text fallback)
- `NativeConstruct`: finds VPC → caches device → `AddDynamic(HandleDeviceChanged)` → `RefreshIcon()`
- `NativeDestruct`: removes delegate binding (prevents dangling pointer crash)
- `HandleDeviceChanged` must have `UFUNCTION()` — required for dynamic delegate binding (without it the AddDynamic compiles but silently never fires)

IMPORTANT — `HandleDeviceChanged` requires `UFUNCTION()` macro on the private method declaration. This is the only way UE4/5 dynamic delegates can locate the function via reflection at runtime.

IMPORTANT — `RefreshIcon()` fires `OnIconUpdated(nullptr, CachedDevice)` on guard failure (null library or None ActionName) so Blueprint can show a text fallback rather than an invisible prompt.

IMPORTANT — Blueprint setup: Create `BP_VButtonPromptWidget` (child of Abstract UVButtonPromptWidget). In class defaults, assign `DA_ButtonPromptLibrary` to PromptLibrary. Set ActionName per-instance in each UMG layout. Implement `OnIconUpdated` to set the Image widget's Brush texture; show a text fallback ("Press A") when `NewIcon` is nullptr.

#### VInventoryComponent additions (Items/VInventoryComponent.h/.cpp)
- `GetAllItemsAsArray()` — flattens `ItemStacks TMap` into `TArray<FVItemEntry>`; TMap iteration is hash-order (non-deterministic); use for sorts that require DataAsset lookups in Blueprint
- `GetItemsSortedByQuantity(bool bDescending)` — calls `GetAllItemsAsArray()` then `TArray::Sort` with a lambda capturing `bDescending` **by value** (not reference — the lambda must not hold a dangling reference after the stack frame is reused)

#### VInventoryWidget additions (UI/VInventoryWidget.h/.cpp)
- `NotifySortModeChanged(EVInventorySortMode NewMode)` — sets `CurrentSortMode` then immediately calls `RefreshDisplay()` so `PopulateItemGrid` fires with the new sort applied
- `CurrentSortMode` (BlueprintReadOnly, default Default) — Blueprint reads inside `PopulateItemGrid` to choose its sort strategy: `ByQuantityDescending` → call `GetItemsSortedByQuantity(true)` on CachedInventory; other modes → `GetAllItemsAsArray()` + Blueprint VDataRegistry sort

IMPORTANT — Blueprint sort delegation: `ByType`, `ByNameAscending`, `ByValueDescending` modes require DataAsset field lookups (type enum, localized name, gold value) that only exist on `UVItemData` DataAssets. C++ avoids a DataRegistry dependency by delegating these three modes to Blueprint. Only `ByQuantityDescending` is fully handled in C++.

---

### Phase 67 — Game Over Screen & First Boot Sequence

**New files:**
- `Source/VGame/UI/VGameOverWidget.h/.cpp`
- `Source/VGame/Core/VFirstBootManager.h/.cpp`
- `Source/VGame/UI/VAccessibilityPreScreenWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 67 constants block added
- `Save/VSaveManager.h` — `VSaveSlots::Settings` slot name added

**No VTypes.h additions. No Build.cs changes. No save data struct additions** — first-boot flags stored in existing `DecisionFlags TMap<FName, int32>` on `UVValdruunSaveGame` using `"Settings_"` prefixed keys.

**VGameConstants.h additions (Phase 67):**
- `GameOverOptionsDelaySeconds` (2.0f) — seconds before "Try Again"/"Return to Last Save" buttons appear
- `GameOverFadeInSeconds` (0.6f) — fade-in duration; reused for fade-out symmetry
- `GameOverWidgetZOrder` (200) — same tier as loading screen; covers all HUD
- `AccessibilityPreScreenWidgetZOrder` (300) — highest Z-order in the game; shown before main menu

#### EVGameOverPhase (defined in VGameOverWidget.h)
6 values: `Idle / FadeIn / Hold / OptionsVisible / FadingOut / Complete`

#### UVGameOverWidget (Abstract UUserWidget — UI/VGameOverWidget.h/.cpp)
- Shown on party wipe. On Easy difficulty (bAutoRevive=true): early return, widget does nothing.
- `HandleGameOverTriggered(bool bAutoRevive)` — entry point; bind to `VGameFlowManager::OnGameOverTriggered`.
- `NotifyTryAgainPressed()` / `NotifyReturnToLastSavePressed()` — Blueprint button bindings; both guarded by `bChoiceMade` to prevent double-fire.
- Phase flow: FadeIn (0.6s) → Hold (2.0s) → OptionsVisible (waits for input) → FadingOut (0.6s) → Complete.
- `ExecutePlayerChoice()` fires at end of FadingOut — calls `VGameFlowManager::NotifyGameOverRetry()` or `NotifyGameOverReturnToInn()` based on which button was pressed.
- `GetOverlayAlpha()` — 0→1 during FadeIn, 1.0 during Hold/Options, 1→0 during FadingOut; Blueprint binds root widget opacity.
- `GetHoldProgress()` — 0→1 during Hold; available for Blueprint title-text reveal effects.
- One BlueprintImplementableEvent: `OnPhaseChanged(NewPhase)` — handles all visual responses.

IMPORTANT — `bChoiceMade` guard: UMG button events can fire multiple times due to input buffering. `bChoiceMade=true` is set on the first press and blocks any subsequent call. Never reset it while the widget is active.

IMPORTANT — `ExecutePlayerChoice()` fires BEFORE `SetPhase(Complete)` in `TickFadingOut()`. Blueprint's `OnPhaseChanged(Complete)` calls `RemoveFromParent()` — the widget must not be destroyed before the VGameFlowManager call fires.

IMPORTANT — Blueprint setup: In VHUD, bind `HandleGameOverTriggered` to `VGameFlowManager::OnGameOverTriggered`. On `OnPhaseChanged(Complete)`, call `RemoveFromParent()`. On `OnPhaseChanged(Hold)`, fire the Nullrift ambient audio via VAudioManager and begin fading in the "The Unveiled Fall" title text. On `OnPhaseChanged(OptionsVisible)`, fade-in the two option buttons and enable their hit tests.

#### UVFirstBootManager (UGameInstanceSubsystem — Core/VFirstBootManager.h/.cpp)
- Loads `VSaveSlots::Settings` (`"SaveSlot_Settings"`) in `Initialize()` to detect first launch.
- `IsFirstBoot()` — returns true if no settings save was found; false after settings confirmed.
- `CanSkipOpeningCinematic()` — returns false until `NotifyOpeningCinematicComplete()` is called and written.
- `NotifyAccessibilitySettingsConfirmed(TextSize, bSubtitles, ColorblindMode)` — writes settings save immediately (so they survive a quit before the cinematic), sets `bIsFirstBoot=false`, fires `OnFirstBootSequenceBegin`.
- `NotifyOpeningCinematicComplete()` — sets `bOpeningCinematicComplete=true`, re-loads existing settings save to preserve them, writes updated save, fires `OnFirstBootSequenceComplete`. No-op on repeat launches.
- Flags stored in `DecisionFlags` map: `"Settings_FirstBootComplete"` (0=not complete, 1=complete) and `"Settings_CinematicComplete"`.

**Why separate save slot:** If the player deletes all gameplay saves, the first-boot flag must survive. `VSaveSlots::Settings` is never shown in the save/load UI and never deleted by VSaveManager.

**Quit-between-steps behavior:** After step 2 (settings confirm), `bIsFirstBoot=false` is written. The pre-screen will not re-appear. But `bOpeningCinematicComplete` remains false, so the cinematic still plays without skip on the next launch. Graceful fallback — no data is lost.

IMPORTANT — Blueprint setup: In the main menu level's BeginPlay, call `IsFirstBoot()`. If true, create and add `BP_VAccessibilityPreScreenWidget`. Bind to `OnFirstBootSequenceBegin` to proceed to main menu after confirm. Bind to `OnFirstBootSequenceComplete` for post-cinematic flow. In the opening cinematic Blueprint, read `CanSkipOpeningCinematic()` to show/hide the skip input prompt; when the cinematic ends, call `NotifyOpeningCinematicComplete()`.

#### UVAccessibilityPreScreenWidget (Abstract UUserWidget — UI/VAccessibilityPreScreenWidget.h/.cpp)
- Shown once before the main menu on first launch. No cancel/back button — player must confirm.
- Exposes: `NotifyTextSizeChanged(EVTextSize)`, `NotifySubtitleToggled(bool)`, `NotifyColorblindModeChanged(EVColorblindMode)` — each fires `OnSettingChanged()` for a live preview.
- `NotifyConfirmPressed()` — calls `VFirstBootManager::NotifyAccessibilitySettingsConfirmed()` then fires `OnConfirmed()`.
- Default selections: `EVTextSize::Normal`, `bSubtitlesEnabled=true`, `EVColorblindMode::None` — all accessibility-friendly defaults.
- `OnSettingChanged()` BlueprintImplementableEvent for live preview (e.g. re-read `GetTextSizeMultiplier()` from `VValdruunGameInstance` to update all visible text widgets immediately).
- `OnConfirmed()` BlueprintImplementableEvent — Blueprint removes the widget and loads the main menu.

IMPORTANT — Blueprint setup: Create `BP_VAccessibilityPreScreenWidget` (child of Abstract class, ZOrder `AccessibilityPreScreenWidgetZOrder`=300). Wire the three selectors to the three `Notify*` functions. Implement `OnSettingChanged` to apply live preview. Implement `OnConfirmed` to remove the widget and load the main menu level. No save call needed in Blueprint — `NotifyConfirmPressed` handles all persistence via `VFirstBootManager`.

---

### Phase 66 — Music Crossfade & Fettlewick Scheduler

**New files:**
- `Source/VGame/Audio/VMusicCrossfadeManager.h/.cpp`
- `Source/VGame/NPC/VFettlewickScheduler.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 66 constants block added
- `NPC/VTravelingMerchant.cpp` — added `RegisterMerchant(this)` in BeginPlay + `UnregisterMerchant()` in EndPlay

**No VTypes.h additions. No Build.cs changes. No save data additions** — crossfade state is transient; Fettlewick city/seed state rebuilds from chapter index on every session.

**VGameConstants.h additions (Phase 66):**
- `MusicCrossfadeDefaultFadeOutSeconds` (1.0f) — default fade-out duration for `BeginKingdomCrossfade`
- `MusicCrossfadeDefaultFadeInSeconds` (1.2f) — default fade-in duration for `BeginKingdomCrossfade`
- `MusicCrossfadeInstantFadeSeconds` (0.15f) — "instant" transition duration (both in and out); used by `BeginInstantTransition` and `AbortCrossfade`
- `FettlewickInventorySubsetSize` (6) — items shown per chapter in Fettlewick's rotating shop

#### UVMusicCrossfadeManager (UGameInstanceSubsystem — Audio/VMusicCrossfadeManager.h/.cpp)

Wraps `UVAudioManager` to provide click-free, timer-sequenced music transitions between kingdoms.

**WHY THIS EXISTS:** `VAudioManager::SetCurrentKingdom()` calls `ConfigureLayerComponent()` which calls `Stop()` before setting the new `SoundBase` asset — producing an audible click at the kingdom boundary. This class sequences the transition as: Fade OUT all layers → Timer fires → Switch assets (inaudible at volume 0) → Fade IN Layer 1 ambient.

**EVCrossfadeState** (3 values): `Idle / FadingOut / FadingIn`

**API:**
- `BeginKingdomCrossfade(KingdomID, FadeOutSecs=1.0, FadeInSecs=1.2)` — queues a crossfade; if one is already in FadingOut phase, only replaces `PendingKingdomID` (no timer restart)
- `BeginInstantTransition(KingdomID)` — calls `BeginKingdomCrossfade` with `MusicCrossfadeInstantFadeSeconds` (0.15s) both ways; for cutscenes
- `FadeToSilence(FadeOutSecs=1.0)` — fades all 4 layers to zero, sets `PendingKingdomID = NAME_None`; no new music starts after timer fires
- `AbortCrossfade()` — clears the timer; snaps Layer1 back to full volume (fast 0.15s fade-in); Layers 2–4 are combat-gated and not auto-restored

**Queries:** `GetCrossfadeState()`, `IsCrossfadeInProgress()`, `GetPendingKingdomID()`

**BlueprintImplementableEvents:** `OnCrossfadeStarted(FromKingdom, ToKingdom)`, `OnCrossfadeComplete(NewKingdom)` — for UI updates (kingdom indicators, visual border effects)

**Internal pipeline:**
- `StartFadeOut(FadeOutSecs, FadeInSecs)` — calls `FadeOutLayer()` on all 4 `EVMusicLayerIndex` values simultaneously; caches `StoredFadeInSeconds`; sets `FadeOutTimerHandle`
- `OnFadeOutTimerFired()` — calls `CachedAudioManager->SetCurrentKingdom(PendingKingdomID)` (inaudible because layers are at volume 0); then `FadeInLayer(Layer1_Ambient, StoredFadeInSeconds)`; only Layer 1 fades in — Layers 2–4 are re-activated by VAudioManager's combat notify functions when combat begins
- Fallback: if `GetWorld()` returns null in `StartFadeOut`, `OnFadeOutTimerFired()` is called immediately (no stuck state)

IMPORTANT — Blueprint setup: Replace all `VAudioManager::SetCurrentKingdom()` calls in Blueprint with `VMusicCrossfadeManager::BeginKingdomCrossfade(KingdomID)`. Keep direct VAudioManager calls only for boss music (`StartArchonBattleMusic()`, `ResumeAdaptiveMusic()`). `VChapterAnnouncementWidget::OnAnnouncementComplete()` should call `BeginKingdomCrossfade()` instead of `SetCurrentKingdom()`.

IMPORTANT — `SafeFadeOut` floor (0.05s): Both `StartFadeOut` and `FadeToSilence` clamp the fade duration to at minimum 0.05s. This prevents passing 0.0 to `UAudioComponent::FadeOut`, which can produce undefined behaviour on some audio backends.

IMPORTANT — Layer 1 only on fade-in: `OnFadeOutTimerFired()` calls `FadeInLayer(Layer1_Ambient, ...)` only. It does NOT restore Layers 2–4. These are combat-gated — their activation is managed by `VAudioManager::NotifyCombatStarted()`, `NotifyFirstBreak()`, `NotifyBurstPhaseStarted()`. Do not add Layer 2–4 fade-in here.

#### UVFettlewickScheduler (UGameInstanceSubsystem — NPC/VFettlewickScheduler.h/.cpp)

Global query API for Fettlewick's current city and per-chapter inventory state.

**WHY THIS EXISTS:** `AVTravelingMerchant` handles per-actor logic (shop stock, dialogue, schedule). Quest/achievement/rumor systems need to query "where is Fettlewick?" without holding an actor reference that could be GC'd across level boundaries. The scheduler bridges this gap.

**Binding strategy:** VFettlewickScheduler binds to `VChapterStateMachine::OnChapterTransitionBegin` directly — the same event source AVTravelingMerchant uses (via VGameFlowManager). It does NOT attempt to bind to `OnFettlewickArrived/Departed` on the actor because those are `BlueprintImplementableEvent` (not multicast delegates). The scheduler fires its own `OnFettlewickArrived/Departed` BlueprintImplementableEvents independently.

**Registration:**
- `AVTravelingMerchant::BeginPlay()` calls `VFettlewickScheduler::RegisterMerchant(this)` — syncs initial city state
- `AVTravelingMerchant::EndPlay()` calls `UnregisterMerchant()` — clears cached ref and city
- Two simultaneous Fettlewick actors: last RegisterMerchant() wins; a Warning is logged (content error)

**Queries (BlueprintPure):**
- `GetCurrentCityID()` — FName of city Fettlewick is in; NAME_None if not present
- `IsInCity(FName)` — convenience wrapper
- `IsFettlewickActive()` — delegates to `CachedMerchant->IsActiveThisChapter()`; false if no actor
- `GetLastActiveChapter()` — chapter index when Fettlewick was last seen; -1 if never seen this session
- `GetInventorySubsetSeed()` — deterministic int32 seed for 6-item inventory shuffle; same chapter always same subset
- `HasPlayerVisitedThisChapter()` — true after `NotifyPlayerVisited()` called; Blueprint calls this from VShopWidget open event

**Inventory seed formula:** `(ChapterIndex * 7919) ^ 0xDEADBEEF` — 7919 is prime (spreads chapter indices apart), XOR prevents seed = 0 at Chapter 0. Blueprint uses this seed in its own shuffle to select `FettlewickInventorySubsetSize` (6) items from `FettlewickInventoryIDs`.

**HandleChapterTransition(OldChapterIndex, UVChapterData*):** Gets new chapter index from `VChapterStateMachine::GetCurrentChapterIndex()`; fires `OnFettlewickDeparted(PreviousCity)` if was in a city; reads `CachedMerchant->GetCityForChapter(NewChapter)` for new city; fires `OnFettlewickArrived(NewCity)` if present; resets `bPlayerVisitedThisChapter`; calls `RefreshInventorySeed()`.

IMPORTANT — Blueprint setup: Create `BP_VFettlewickScheduler` (child of UVFettlewickScheduler). Implement `OnFettlewickArrived(CityID)` to show a minimap Fettlewick marker and optionally fire a rumor board hint. Implement `OnFettlewickDeparted(CityID)` to remove the marker. In BP_VShopWidget (when opened for Fettlewick): call `GetInventorySubsetSeed()`, use it to shuffle `AVTravelingMerchant::FettlewickInventoryIDs` and take the first 6 items; call `NotifyPlayerVisited()` to mark the chapter as visited.

IMPORTANT — `CurrentChapterIndex` defaults to 0: The scheduler initialises at chapter 0 (Prologue). If `RegisterMerchant()` fires before the first chapter transition event, it reads `GetCityForChapter(0)` which returns NAME_None (Fettlewick not present in Prologue). This is correct.

IMPORTANT — VChapterStateMachine delegate signature: `FOnChapterTransitionBegin` has two params: `(int32 OldChapterIndex, UVChapterData* NewChapterData)`. `HandleChapterTransition` signature matches this exactly. It reads the actual new index via `VChapterStateMachine::GetCurrentChapterIndex()` rather than computing `OldChapterIndex + 1` to stay consistent with the authoritative state machine.

---

### Phase 65 — Settings & DataTable Integration

**New files:**
- `Source/VGame/World/VSoftLockManager.h/.cpp`
- `Source/VGame/Data/VDataTableRegistry.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 65 constants block added (`SoftLockGoldFloor`)

**No VTypes.h additions. No Build.cs changes. No save data additions** — gold floor is enforced at runtime; dungeon exemption state is transient.

**VGameConstants.h additions (Phase 65):**
- `SoftLockGoldFloor` (50) — minimum gold after any non-dungeon combat; matches `InnCostHamlet`

#### UVSoftLockManager (UGameInstanceSubsystem — World/VSoftLockManager.h/.cpp)
- Invisible background safety net. No UI indicator. The player never knows this system fired.
- `Initialize()` — binds to `VLootManager::OnLootGranted` and `VZoneManager::OnZoneTransitioned`; calls `RefreshDungeonState()` immediately to set the correct exemption flag for the starting zone.
- `HandleLootGranted(FVLootResult)` — post-drop check: if `bCurrentZoneIsDungeon`, return immediately; else read `VCurrencyManager::GetGold()` after the drop; if still < `SoftLockGoldFloor`, call `EnforceGoldFloor(CurrentGold)`.
- `EnforceGoldFloor(CurrentGold)` — injects exactly `SoftLockGoldFloor - CurrentGold` gold via `AddGold(Deficit)`. Never injects more than necessary. Logs at `LogTemp, Log`.
- `HandleZoneTransitioned(NewZone, PrevZone)` — calls `RefreshDungeonState()` on every zone change.
- `RefreshDungeonState()` — reads `VZoneManager::GetCurrentZoneData()->bIsDungeon`; caches result in `bCurrentZoneIsDungeon`. Safe no-op if zone data is null (pre-game, main menu).
- `IsCurrentZoneExempt()` BlueprintPure — exposes `bCurrentZoneIsDungeon` for debug tools.
- `GetGoldFloor()` BlueprintPure — returns `SoftLockGoldFloor` (50).

**Design decisions:**
- Post-drop check (not pre-check): VLootManager adds gold before broadcasting. Checking post-drop is simpler and handles multiple kills per turn naturally — if the first kill brought gold above the floor, no injection is needed for subsequent kills.
- Dungeon exemption uses `bIsDungeon` on `UVZoneData`, not `ZoneType`, for consistency with Phase 37 time-pause logic.
- 1.0× gold is always injected (never more) — this is a survival guarantee, not a reward.

#### UVDataTableRegistry (UGameInstanceSubsystem — Data/VDataTableRegistry.h/.cpp)
- Separate from `VDataRegistry` (Phase 48, UDataAsset-based structural definitions). This registry handles balance-tunable spreadsheet data that designers need to tweak without recompiling.
- Three row structs (all extend `FTableRowBase`):
  - `FVXPCurveRow`: `XPToNextLevel (int32)`, `CumulativeXP (int32)` — row names `"Level_1"` through `"Level_50"`
  - `FVGoldMultiplierRow`: `GoldMultiplier (float)` — row names `"WovenPath" / "Unveiled" / "Nullborn"`
  - `FVShopPriceRow`: `PriceMultiplier (float)` — row names `"WovenPath" / "Unveiled" / "Nullborn"`
- Three `EditDefaultsOnly` table fields on the subsystem: `XPCurveTable`, `GoldMultiplierTable`, `ShopPriceTable` — assigned in Blueprint subclass defaults.
- `Initialize()` — validates all three tables; logs `Warning` for each null assignment with instructions on where to create the DataTable assets.
- `GetXPForLevel(Level)` / `GetCumulativeXPAtLevel(Level)` / `GetXPCurveRow(Level, OutRow)` — XP lookups; return 0/false on null table or missing row.
- `GetGoldMultiplier(Difficulty)` / `GetShopPriceMultiplier(Difficulty)` — difficulty-keyed economy lookups; return 1.0f on null table or missing row.
- `LevelToRowName(Level)` static — builds `"Level_N"` FName.
- `DifficultyToRowName(Difficulty)` static — maps `EVDifficulty` enum to `"WovenPath" / "Unveiled" / "Nullborn"` FName; logs Warning and defaults to `"Unveiled"` for unknown values.
- All getters fail safe (return 0 or 1.0) — systems using this registry remain functional even before tables are populated.

IMPORTANT — Blueprint setup: Create `BP_VDataTableRegistry` (child of `UVDataTableRegistry`). In the class defaults, assign `XPCurveTable → DT_XPCurve`, `GoldMultiplierTable → DT_GoldMultiplier`, `ShopPriceTable → DT_ShopPrice`. Create the three DataTable assets in `Content/Data/Balance/` using the matching row struct types. Row names must match the naming convention exactly (`"Level_1"` format for XP, difficulty name strings for economy tables).

IMPORTANT — VExperienceManager hookup: `VExperienceManager` currently has hardcoded XP thresholds. When Brenden is ready to make XP balance designer-editable, `VExperienceManager::GetXPToNextLevel(Level)` should call `GI->GetSubsystem<UVDataTableRegistry>()->GetXPForLevel(Level)`. Until that hookup is made, VDataTableRegistry's XP table is unused but available.

IMPORTANT — VLootManager / VShopWidget hookup: Same pattern for economy multipliers. `VLootManager::RollGold()` can multiply its result by `GetGoldMultiplier(CurrentDifficulty)`. `VShopWidget` can multiply displayed prices by `GetShopPriceMultiplier(CurrentDifficulty)`. Neither hookup is required for Phase 65 — the registry is infrastructure; hookups happen as each system is revised.

---

### Phase 64 — Combat Utility Systems

**New files:**
- `Source/VGame/Combat/VEscapeSystem.h/.cpp`
- `Source/VGame/Combat/VItemCombatUse.h/.cpp`
- `Source/VGame/Combat/VTurnTiebreaker.h` (header-only static utility — no .cpp)
- `Source/VGame/Combat/VNullShieldVisualComponent.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 64 constants block added (escape, item use)

**No VTypes.h additions. No Build.cs changes. No save data additions.**

**VGameConstants.h additions (Phase 64):**
- `EscapeBaseChance` (0.30f), `EscapeChanceMin` (0.05f), `EscapeChanceMax` (0.90f), `EscapeSPDNormalizationDivisor` (100)
- `HearthvialHPPercent` (0.30f), `GreaterHearthvialHPPercent` (0.70f), `SpiritdraftMPRestore` (40)
- `ReviveDustHPPercent` (0.25f), `NullwardTonicSuppressTurns` (3)
- `ElixirOfHasteSPDBonus` (20), `ElixirOfHasteDurationTurns` (3)

#### UVEscapeSystem (UObject — Combat/VEscapeSystem.h/.cpp)
- One instance per combat encounter, owned by the battle manager.
- `InitializeCombatants(PartyMembers, Enemies, WorldContext)` — caches combatants; `bIsBossEncounter` via `Cast<AVBossCharacter>()` at init time.
- `AttemptEscape(Inventory)` → `FVEscapeResult`:
  1. Boss → `bBlockedByBoss=true`, no retaliation
  2. SmokeBomb → `HasItem(VItemIDs::SmokeBomb, 1)` → consume + `bUsedSmokeBomb=true`
  3. SPD roll → `EscapeBaseChance + (partyAvgSPD - enemyAvgSPD) / 100`, clamped [5%,90%]; fail → `FreeAttackEnemyIndex` = random living enemy
- `GetEscapeChance()` — tooltip display ("Est. escape chance: XX%"), 0.0 for boss.
- `FVEscapeResult` USTRUCT: `bEscapeSucceeded, bUsedSmokeBomb, bBlockedByBoss, EscapeChanceRolled, FreeAttackEnemyIndex (-1 = no retaliation)`.

#### UVItemCombatUse (UObject — Combat/VItemCombatUse.h/.cpp)
- Stateless; one instance per battle manager.
- `UseItemInCombat(ItemData, Target, Inventory)` → `EVItemUseResult`.
- Routes by `ItemData->ItemID` to 10 private Apply* methods:
  - `Hearthvial` → `Heal(MaxHP * 0.30)`
  - `GreaterHearthvial` → `Heal(MaxHP * 0.70)`
  - `Spiritdraft` → `BaseStats.CurrentMP += 40` (clamped to MaxMP)
  - `ReviveDust` → requires dead target; `Revive(MaxHP * 0.25)`
  - `AntidoteSalve` → `RemoveEffect(Poison/Bleed/Burn)`
  - `Clearstone` → `RemoveEffect(Stun/Dizzy/Blind)`
  - `NullwardTonic` → `SuppressNullriftStacking(3 turns)`
  - `NullAntidote` → `RemoveNullriftStacks(NullriftMaxStacks)`
  - `ElixirOfHaste` → `AddBuff(SPD, +20, flat, 3 turns)`
  - `BurstTonic` → `BurstSystem->AddBurstCharge(100.0f)`
- SmokeBomb handled by VEscapeSystem, not here.
- `IsItemUsableInCombat(ItemData)` — static check for combat item menu filter.
- `EVItemUseResult`: Success / UnknownItem / InvalidTarget / ItemNotInInventory / ConsumeFailed.

#### VTurnTiebreaker (plain C++ static class — Combat/VTurnTiebreaker.h, header-only)
- NOT a UObject. No instances. All methods `static inline`.
- `ResolveTie(A, B)` → int32 (negative=A first, positive=B first):
  1. Party member (AVProtagonist or AVCompanion cast) beats enemy
  2. Protagonist beats companions
  3. Lower `PartySlotIndex` wins (companion vs companion)
  4. Lower `SpawnIndex` wins (enemy vs enemy)
- Fully deterministic — reads properties set once at spawn/party-build time.

#### UVNullShieldVisualComponent (UActorComponent — Combat/VNullShieldVisualComponent.h/.cpp)
- Attach to AVEnemyCharacter. Tick disabled; updated on demand.
- `BeginPlay()` — caches `UVBreakSystem`; binds `OnStaggerApplied` → `HandleStaggerApplied()`; calls `RefreshGemStates()`.
- `RefreshGemStates()` — rebuilds `GemStates` from `VBreakSystem->ShieldLayers`; detects broken layer (Num() drop); fires `OnGemShattered(element, 0)`; fires `OnGemStatesUpdated(GemStates)`.
- `TriggerStaggerPulse()` — sets `bStaggerPulse=true` + `GemColor=#FF1A1A` on all gems; fires `OnStaggerPulseTriggered()`.
- `ClearStaggerPulse()` — restores `GemColor` to `ElementBaseColor`.
- `FVShieldGemState` USTRUCT: ElementType, Shape, GemColor, ElementBaseColor, bPlayShatterAnimation, bStaggerPulse, LayerIndex.
- `EVNullShieldGemShape` (8 values): Pentagon(Ice)/Triangle(Fire)/Wave(Water)/Square(Earth)/Circle(Air)/StarEight(Light)/StarFour(Shadow)/DiamondHollow(Null).
- `GetElementColor(Element)` / `GetElementShape(Element)` — static BlueprintPure.

**Element colors:** Ice=#A8D4F0, Fire=#E87030, Water=#3090A8, Earth=#906030, Air=#D8E8F0, Light=#F0D848, Shadow=#4A2870, Null=#E4E0E0

IMPORTANT — `SuppressNullriftStacking()` on VStatusEffectManager: must be added to VStatusEffectManager if not present. Signature: `void SuppressNullriftStacking(int32 TurnCount)`. Prevents `AddNullriftStack()` from adding stacks for TurnCount turns.

IMPORTANT — `AddBuff(EVBuffStatTarget, float, bool, int32, FString)` on AVBaseCharacter: must match the signature used by VSkillEffectBuff (Phase 50). Align if different.

IMPORTANT — `PartySlotIndex` on AVCompanion and `SpawnIndex` on AVEnemyCharacter: must be set by the battle manager at combat start for VTurnTiebreaker to work. Add as `int32 PartySlotIndex = 0` / `int32 SpawnIndex = 0` if not present.

IMPORTANT — Blueprint must call `RefreshGemStates()` after the stagger-pulse animation finishes so the gem row empties. `HandleStaggerApplied()` fires `TriggerStaggerPulse()` but does NOT auto-call `RefreshGemStates()` — the gems need to exist briefly for the shatter VFX.

---

### Phase 63 — Loading Screen & Credits

**New files:**
- `Source/VGame/UI/VLoadingScreenWidget.h/.cpp`
- `Source/VGame/UI/VCreditsWidget.h/.cpp`
- `Source/VGame/UI/VCreditsData.h`

**Modified files:**
- `VGameConstants.h` — Phase 63 constants block added

**No VTypes.h additions. No Build.cs changes. No save data additions.**

**VGameConstants.h additions (Phase 63):**
- `LoadingScreenWidgetZOrder` (200) — highest Z-order, covers all UI
- `CreditsWidgetZOrder` (200) — same tier as loading screen
- `LoadingScreenMinDisplaySeconds` (1.5f) — prevents screen flash on fast SSDs
- `LoadingScreenTipIntervalSeconds` (6.0f) — tip rotation speed
- `LoadingScreenTipCount` (15) — total tips in pool
- `CreditsScrollDurationSeconds` (180.0f) — ~3 minutes scroll
- `CreditsSkipHoldSeconds` (3.0f) — hold-to-skip threshold (Scrolling phase only)
- `CreditsFadeInSeconds` (1.5f) — initial fade from black
- `CreditsFadeOutSeconds` (1.5f) — final fade to black before main menu

#### UVCreditsData (UDataAsset — UI/VCreditsData.h)
- `FVCreditsSection` USTRUCT: `SectionTitle (FText)`, `Names TArray<FText>`
- `CreditsSections TArray<FVCreditsSection>` — editable in editor
- Create one asset: `DA_CreditsData` — assign to `BP_VCreditsWidget::CreditsDataAsset`
- Suggested section order: Story, Characters, World Design, Systems, Music, Special Thanks

#### UVLoadingScreenWidget (Abstract UUserWidget — UI/VLoadingScreenWidget.h/.cpp)
- `BeginLoad(FText ZoneName, UVKingdomDisplayData*)` — starts minimum display timer + tip rotation; picks starting tip from zone name hash so different destinations feel distinct
- `NotifyLoadComplete()` — sets bLoadComplete; if bMinTimeElapsed already true, fires OnLoadReadyToClose immediately; otherwise waits
- **Two-flag pattern:** `bLoadComplete` AND `bMinTimeElapsed` must both be true before `OnLoadReadyToClose` fires — prevents screen flash on SSDs where load finishes before first frame
- `GetLoadProgressNormalized()` — [0.0–0.9] during load (time-based), 1.0 only when both flags true
- `GetCurrentTip()` — current tip from 15-entry pool
- Tip pool: 15 entries (Break system, benched XP, inn charges, Voidtracker, difficulty, campfire, Resonance Discs, Tidesoul, approval, Woven Faith, Fettlewick, Hunter's Mark, Forbidden Techniques, Break bosses, Keth tracking)
- NativeTick: advances ElapsedTime and TipTimer; rotates tip every LoadingScreenTipIntervalSeconds (6s)
- BlueprintImplementableEvents: `OnLoadReadyToClose()`, `OnTipChanged(NewTip)`

#### EVCreditsPhase (defined in VCreditsWidget.h)
6 values: Idle, FadeIn, Scrolling, PostCreditScene, FadeOut, Complete

#### UVCreditsWidget (Abstract UUserWidget — UI/VCreditsWidget.h/.cpp)
- `BeginCredits(bool bTrueEnding)` — guard against re-entry; triggers VSevenfoldTracker::NotifyMotifAppearance (FinaleAnnouncement for standard, TrueEnding for true); fires OnCreditsStarted; starts FadeIn
- `NotifySkipInputHeld(DeltaTime)` — accumulates hold time; fires skip (→FadeOut) at CreditsSkipHoldSeconds only during Scrolling phase; Blueprint calls this from input binding
- `NotifySkipInputReleased()` — resets hold accumulator (must hold continuously)
- `TriggerTrueEndingNote7()` — called by Blueprint at the green root beat in PostCreditScene; guarded by bNote7Triggered; logs for designer timing confirmation
- `NotifyNewGamePlusConfirmed()` / `NotifyPostCreditSceneComplete()` — both advance to FadeOut from PostCreditScene
- `GetCurrentBackgroundColor()` — during Scrolling: Standard = HSV cycle through 9 kingdom colors (one per ~20s); True Ending = black→warm gold (#C8A84B) lerp; Blueprint binds this every tick
- `GetScrollProgress()` — [0,1] PhaseTimer/CreditsScrollDurationSeconds during Scrolling, 1.0 after
- `GetSkipHoldProgress()` — [0,1] skip accumulator / threshold; Blueprint drives skip indicator fill bar

**Standard Ending flow:** FadeIn → Scrolling → FadeOut → Complete → Blueprint calls VGameFlowManager::OnCreditsComplete()
**True Ending flow:** FadeIn → Scrolling → PostCreditScene (Blueprint-driven scene) → FadeOut → Complete

**Post-Credits Scene beats (Blueprint implements; C++ manages phase):**
1. Elder Bram at his desk
2. Resonance Disc glowing clean
3. His laugh — voice line `VL_Bram_PostCredits_Laugh`
4. Green root appears → Blueprint calls `TriggerTrueEndingNote7()`
5. Final title card: "VALDRUUN"
6. NG+ prompt: "Begin New Journey?" → Blueprint calls `NotifyNewGamePlusConfirmed()` or `NotifyPostCreditSceneComplete()`

**Sevenfold Motif usage:**
- Standard: `EVMotifScene::FinaleAnnouncement` (notes 1–6; note 7 withheld)
- True Ending: `EVMotifScene::TrueEnding` (notes 1–6 at start; note 7 is a Blueprint-only audio trigger at the green root beat — not fired by VSevenfoldTracker)

IMPORTANT — Note 7 in True Ending: `TriggerTrueEndingNote7()` logs a message and sets the guard flag but does NOT call VSevenfoldTracker. The tracker's TrueEnding scene already marks notes 1–6. Note 7's actual audio must be triggered by Blueprint via VAudioManager at the exact green root beat — C++ cannot time this precisely enough.

IMPORTANT — Kingdom colors: 9 placeholder `FLinearColor` values are defined in `GetKingdomColors()`. Brenden should update these once the final kingdom brand palette is locked in the art direction document.

IMPORTANT — Blueprint setup: Create `BP_VLoadingScreenWidget` (child of Abstract UVLoadingScreenWidget, ZOrder LoadingScreenWidgetZOrder=200). In `OnLoadReadyToClose`, play a fade-out animation then call `RemoveFromParent()`. Bind the tip text widget to `GetCurrentTip()` in `OnTipChanged`. Bind the progress bar to `GetLoadProgressNormalized()` each tick. Create `BP_VCreditsWidget` (ZOrder CreditsWidgetZOrder=200). Assign `DA_CreditsData` to CreditsDataAsset. Implement `OnCreditsStarted(bTrueEnding)` to build the scroll list from `CreditsDataAsset->CreditsSections`. Bind background panel color to `GetCurrentBackgroundColor()` each tick. Bind scroll panel offset to `GetScrollProgress()`. Wire skip input binding to `NotifySkipInputHeld/Released`. Implement `OnPostCreditSceneBegin` to play the 5-beat scene sequence. Implement `OnCreditsComplete` to call `VGameFlowManager::OnCreditsComplete()`.

---

### Phase 62 — Tutorial System

**New files:**
- `Source/VGame/UI/VTutorialData.h`
- `Source/VGame/UI/VTutorialManager.h/.cpp`
- `Source/VGame/UI/VTutorialWidget.h/.cpp`
- `Source/VGame/UI/VTutorialHighlightWidget.h/.cpp`
- `Source/VGame/UI/VTutorialLogWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 62 constants block added
- `Save/VValdruunSaveGame.h` — `FVTutorialSaveData` struct + `TutorialData` field on `UVValdruunSaveGame`

**No VTypes.h additions. No Build.cs changes.**

**VGameConstants.h additions (Phase 62):**
- `TutorialWidgetZOrder` (150) — toast pop-up Z-order
- `TutorialHighlightWidgetZOrder` (145) — highlight ring overlay Z-order
- `TutorialLogWidgetZOrder` (55) — Tutorial Log full-screen Z-order
- `TutorialHintAutoDismissSeconds` (5.0f) — default auto-dismiss duration for Tier 2 hints
- `TutorialQueueMaxSize` (4) — max pending queue depth before drops
- `TutorialTier1Count` (5), `TutorialTier2Count` (15), `TutorialTier3Count` (17) — count constants for validation

**VValdruunSaveGame.h additions:**
- `FVTutorialSaveData` USTRUCT: `ShownHintIDs TArray<FName>` + `UnlockedLogEntryIDs TArray<FName>` — stored as TArray (TSet not serializable in USaveGame)
- `FVTutorialSaveData TutorialData` field on `UVValdruunSaveGame`

#### Three-Tier Tutorial Architecture

**Tier 1 — Forced (5 entries):**
IDs: `Tutorial_Movement`, `Tutorial_Interact`, `Tutorial_DialogueChoice`, `Tutorial_CombatStart`, `Tutorial_ItemPickup`
- Must be dismissed by the player (game does not pause)
- Never auto-dismiss regardless of AutoDismissSeconds
- Called directly from Blueprint at specific gameplay moments

**Tier 2 — Contextual (15 entries):**
IDs: `Hint_BreakSystem`, `Hint_BurstBar`, `Hint_StatusEffect`, `Hint_ChainReaction`, `Hint_InCombatSkillMenu`, `Hint_SecondWeaponSlot`, `Hint_DungeonEntry`, `Hint_WaystoneCharge`, `Hint_InnRest`, `Hint_CraftingBench`, `Hint_GuildPost`, `Hint_NullriftWarning`, `Hint_CompanionApproval`, `Hint_CampfireScene`, `Hint_EquipmentScreen`
- Fire once per playthrough; subsequent calls are no-ops
- Auto-dismiss after AutoDismissSeconds (default 5.0s) unless HoldCurrentHint() called
- On The Woven Path (Easy): all Tier 2 hints show automatically via IsWovenPathDifficulty()
- HoldCurrentHint() pauses the timer; player must press dismiss button to close

**Tier 3 — Tutorial Log (17 entries, Elder Bram's voice):**
IDs: `Log_ATBSystem`, `Log_BreakMechanic`, `Log_BurstPhase`, `Log_StatusEffects`, `Log_ChainReactions` (Combat), `Log_LeyLines`, `Log_Nullrift`, `Log_DayNightCycle` (World), `Log_GuildSystem`, `Log_Crafting` (Economy), `Log_ClassSystem`, `Log_Companions`, `Log_ApprovalSystem` (Characters), `Log_ShadowProtagonist`, `Log_TheCascade` (Story), `Log_DifficultySettings`, `Log_AccessibilityOptions` (Accessibility)
- Never shown as toast — only accessible from pause menu Tutorial Log
- UnlockLogEntry() called automatically by VTutorialManager event handlers
- VoiceLineID field plays Elder Bram voice line in detail panel via Blueprint → VAudioManager
- "New" badge shown on newly-unlocked entries; cleared by MarkEntryRead()

#### UVTutorialData (UDataAsset — UI/VTutorialData.h)
- Fields: TutorialID (FName), Tier (EVTutorialTier), Category (EVTutorialCategory), Title, BodyText, ElderBramCitation (FText), VoiceLineID (FName), AutoDismissSeconds (float, default 5.0f)
- Create one DataAsset per tutorial entry: `DA_Tutorial_<TutorialID>`
- Register all assets at startup via `UVTutorialManager::RegisterAllTutorials()`

#### UVTutorialManager (UGameInstanceSubsystem — UI/VTutorialManager.h/.cpp)
- `TryFireTutorial(FName)` — main entry point: looks up registry, checks ShownHintIDs, marks seen, broadcasts `OnTutorialTriggered`; Tier 3 IDs route to `UnlockLogEntry()`
- `UnlockLogEntry(FName)` — adds to UnlockedLogEntryIDs, broadcasts `OnLogEntryUnlocked`; idempotent
- `RegisterTutorial/RegisterAllTutorials` — must be called at startup from Blueprint before any TryFireTutorial calls
- `SaveToSaveGame/LoadFromSaveGame` — serializes TSet↔TArray; VSaveManager must call both
- `ResetAllProgress()` — called by VNewGamePlusManager; clears all sets
- `GetUnlockedLogEntries(EVTutorialCategory)` — returns filtered array for VTutorialLogWidget
- Bound delegates: `OnCombatStarted` (→ Tutorial_CombatStart + Log_ATBSystem/BreakMechanic/StatusEffects), `OnItemPickedUp` (→ Tutorial_ItemPickup), `OnLevelUp` (Lv5 → Hint_SecondWeaponSlot + Log_ClassSystem; Lv10 → Log_Companions), `OnCompanionRecruited` (→ Hint_CompanionApproval + Log_Companions/ApprovalSystem), `OnZoneTransitioned` (city → Hint_WaystoneCharge + Log_LeyLines/DayNightCycle/GuildSystem), `OnNullriftLevelChanged` (≥0.5 → Hint_NullriftWarning + Log_Nullrift), `OnBurstPhaseStarted` (→ Hint_BurstBar + Log_BurstPhase), `OnQuestCompleted` (Quest_ElderBramsSecret → Log_ShadowProtagonist/TheCascade/DifficultySettings/AccessibilityOptions)

#### UVTutorialWidget (Abstract UUserWidget — UI/VTutorialWidget.h/.cpp)
- `ShowTutorial(UVTutorialData*)` — if idle: BeginShow; if showing: queue (max TutorialQueueMaxSize=4)
- `Dismiss()` — fires OnTutorialDismissed; dequeues next pending entry
- `HoldCurrentHint()` — pauses auto-dismiss timer; player must then manually dismiss
- `GetAutoDismissProgress()` — [0.0–1.0] countdown normalized; Blueprint drives a progress bar
- NativeTick only runs while bIsShowing AND bAutoDissmissActive (idle overhead zero)
- BlueprintImplementableEvents: `OnTutorialShown(Data, bAutoDissmiss)`, `OnTutorialDismissed()`

#### UVTutorialHighlightWidget (Abstract UUserWidget — UI/VTutorialHighlightWidget.h/.cpp)
- Optional companion to the toast — draws a ring over a UI element at screen-space position
- `ShowHighlight(FVector2D ScreenPosition, FText HintText)` → fires `OnHighlightShown`
- `NotifyHighlightAcknowledged()` → fires `OnHighlightAcknowledged` + `OnHighlightCleared`
- `ClearHighlight()` → fires `OnHighlightCleared` (forced cancel)
- Not every tutorial uses this; Blueprint decides whether to call ShowHighlight per entry

#### UVTutorialLogWidget (Abstract UUserWidget — UI/VTutorialLogWidget.h/.cpp)
- `PopulateLog(EVTutorialCategory)` → calls VTutorialManager::GetUnlockedLogEntries → fires `OnLogPopulated(Entries, TotalUnlocked)`
- `SetSearchText(FText)` → case-insensitive title+body filter, re-calls PopulateLog
- `NotifyEntrySelected(FName)` → fires `OnEntrySelected(FVLogEntryDisplay)` + calls MarkEntryRead
- `NotifyVoiceRequested()` → fires `OnVoicePlaybackRequested(VoiceLineID)` → Blueprint routes to VAudioManager
- `FVLogEntryDisplay` USTRUCT: TutorialID, Title, BodyText, ElderBramCitation, VoiceLineID, Category, bIsNew
- `NewEntrySinceLastOpen TSet<FName>` — built on first PopulateLog() call; entries removed by MarkEntryRead
- `GetEntryCountForCategory(EVTutorialCategory)` — Blueprint uses for category chip badges

IMPORTANT — DataAsset registration: All 37 tutorial DataAssets must be registered via `RegisterAllTutorials()` before any TryFireTutorial() call. Do this in the GameMode or a Blueprint DataRegistry BeginPlay — before gameplay starts.

IMPORTANT — VSettingsSaveGame.h does NOT exist. Tutorial persistence uses `FVTutorialSaveData` on `UVValdruunSaveGame`, not a separate save file.

IMPORTANT — Tier 3 entries are never toasted. TryFireTutorial() on a Tier 3 ID silently routes to UnlockLogEntry(). Blueprint should NOT call ShowTutorial(widget) for Tier 3 entries — only the log widget shows them.

IMPORTANT — Tutorial_CombatStart Tier 1 fires inside HandleCombatStarted() automatically. Blueprint does NOT need to call TryFireTutorial("Tutorial_CombatStart") manually — doing so would be redundant (no harm, just redundant since ShownHintIDs guards against double-fire).

IMPORTANT — Blueprint setup: Create BP_VTutorialWidget (child of Abstract UVTutorialWidget, ZOrder TutorialWidgetZOrder=150). Bind to VTutorialManager::OnTutorialTriggered and call ShowTutorial(Data) from the handler. Implement OnTutorialShown to animate the toast card in and populate Title/Body text widgets. Wire the dismiss button to call Dismiss(). Create BP_VTutorialHighlightWidget (ZOrder=145) — optional; only add it when a tutorial entry is pointing at a specific UI element. Create BP_VTutorialLogWidget (ZOrder=55) accessible from the pause menu. Wire category filter chips to call PopulateLog(Category). Wire the search field text change to SetSearchText(). Wire row selection to NotifyEntrySelected. Wire the voice button to NotifyVoiceRequested. Call MarkAllEntriesRead() on widget close.

---

### Phase 52 — Half-Race Passive Manager

**New files:** `Source/VGame/Characters/VHalfRaceComponent.h/.cpp`

**No VTypes.h additions** (EVRaceType and EVHalfRaceType were already defined in earlier phases).

**No VGameConstants.h additions** — passive values (AshbloodFireDamageBonus, StonemarkedDefenseBonus, TidesoulPhaseDodgeChance, PrimalSurgeTriggerHPPercent, PrimalSurgeStatBonus) must be defined in VGameConstants.h. If any are missing, add them there — never inline numbers in the component.

**No Build.cs changes.**

#### UVHalfRaceComponent (UActorComponent — Characters/VHalfRaceComponent.h/.cpp)
- Attach to AVProtagonist only. Companions have fixed racial profiles via class stats, not this component.
- `Initialize(EVRaceType InPrimaryRace, EVHalfRaceType InSecondaryRace)` — call from `AVProtagonist::CompleteCharacterCreation()`. Activates primary passive immediately. Guard against double-init (logs warning, returns early).
- `ActivateSecondaryPassive()` — call from `AVProtagonist::ApplyLandmarkBonus(15)`. No-op if already active. Fires `OnSecondaryPassiveActivated(SecondaryRace)` BlueprintImplementableEvent on success.
- `ApplyRacialModifiers(FVCharacterStats& InOutStats)` — called by `AVBaseCharacter::GetStatWithModifiers()`. Modifies DEF/SPD/ATK/MAG/RES/MaxHP in-place. Primary passives always apply after Initialize(); secondary passives only apply after ActivateSecondaryPassive().
- `GetDodgeChanceBonus()` — returns TidesoulPhaseDodgeChance (0.15) for Tidesoul secondary, 0.0 otherwise. Combat resolver reads this before applying physical hits.
- `HasBonusActionAtFullHP()` — returns true for Glimmerborn secondary. VCombatComponent reads in BeginTurn() to grant extra Quick Action slot.
- `IsPrimalSurgeActive(float CurrentHPPercent)` — Wildheart secondary; true when HP < PrimalSurgeTriggerHPPercent (30%). Blueprint reads this to show Surge portrait indicator.
- `IsInitialized()` / `IsSecondaryPassiveActive()` — query functions; Blueprint uses them for character page display.

**Primary passive mapping (8 races):**
- Rimvael: RES +8 (Ice resistance)
- Aethori: SPD +5 (Wind stride)
- Maren: RES +5 (Tidal grace)
- Embral: ATK +(AshbloodFireDamageBonus × 0.5) (Ashblood base — full value at half-race)
- Dwarf: DEF +(StonemarkedDefenseBonus × 0.5) (Stonemarked base — full value at half-race)
- LuminaeFae: RES +6, MaxHP +20 (Auric glow)
- Umbrel: RES +7 (Shadow veil)
- Ferali: ATK +6, MaxHP +15 (Beastkin vigor)

**Secondary passive mapping (8 half-races, active at Lv15):**
- Frostkin: RES +20 (Ice immunity — stacks with Rimvael primary)
- Galeborn: SPD +8 (Gale step — stacks with Aethori primary)
- Tidesoul: no stat mod; 15% physical dodge via GetDodgeChanceBonus()
- Ashblood: ATK +(AshbloodFireDamageBonus × 1.0) additive; fire taken −20% handled at damage formula level
- Stonemarked: DEF +StonemarkedDefenseBonus (stacks with Dwarf primary)
- Glimmerborn: no stat mod; bonus Quick Action via HasBonusActionAtFullHP()
- Veilborn: RES +14 (Shadow step)
- Wildheart: ATK/DEF +(PrimalSurgeStatBonus = 25%) when HP < 30%; applied inside ApplyRacialModifiers() by reading CurrentHP from owner cast to AVBaseCharacter

IMPORTANT — Primary passive vs secondary passive for Embral/Dwarf: the primary half-value and secondary full-value are additive. At Lv15 an Embral/Ashblood protagonist gets both the 0.5× and 1.0× ATK bonus, totalling 1.5× AshbloodFireDamageBonus on ATK. Same pattern for Dwarf/Stonemarked on DEF. This is intentional.

IMPORTANT — Wildheart ApplyRacialModifiers() casts GetOwner() to AVBaseCharacter to read CurrentHP. If the owner is null or the cast fails it skips the bonus silently. Do NOT change this to a stored HP reference — it must read live values.

IMPORTANT — Non-stat passives (Tidesoul dodge, Glimmerborn bonus action, Wildheart Surge) are implemented as query functions, not stat modifiers. The combat systems that need these must call the query functions at the moment of decision — do not cache the result between turns.

IMPORTANT — Blueprint setup: Create BP_VHalfRaceComponent (child of UVHalfRaceComponent). Implement OnSecondaryPassiveActivated to play the Lv15 racial awakening effect and push a one-line HUD notification with the passive name. VCharacterPageWidget reads GetPrimaryRace() and IsSecondaryPassiveActive() for the character page header.

---

### Phase 49 Patch — QTE Parry System

**Modified files:**
- `VTypes.h` — added `EVQTEPromptButton` enum (4 values: ButtonA/B/C/D, maps to face buttons)
- `VGameConstants.h` — added `QTEParrySequenceLength` (3) and `QTEParryStepWindowSeconds` (0.5f)
- `VGuardParrySystem.h/.cpp` — replaced single-button parry with 3-step QTE sequence
- `VClassBase.h` — added `bCanParry` (EditAnywhere bool, default false) under "Combat Capabilities" section

**Design change:** The original parry was a single `AttemptParry(float)` call within a 0.3s window. This patch replaces it with a QTE sequence of 3 randomly generated button prompts, each with a 0.5s per-step window. Effects on success are identical (0 damage, 50% return, +20 Burst).

**Parry-capable classes:** Ruinedge, Mirrorclad, Resonance Blade only. All other classes can Guard (−30% damage) or Dodge (Quick Action) but cannot Parry. Set `bCanParry = true` on `DA_Class_Ruinedge`, `DA_Class_Mirrorclad`, `DA_Class_ResonanceBlade` in the editor. Leave false on all 8 others. Enemies always have `bCanParry = false`.

**API changes (Blueprint must update):**
- `OpenParryWindow()` → `OpenParryWindow(float RawAttackDamage)` — now takes the attack damage upfront (stored as `PendingRawAttackDamage` for use at sequence completion)
- `AttemptParry(float)` — **REMOVED**. Replaced by `SubmitQTEInput(EVQTEPromptButton)` which the input system calls once per player button press
- New query functions: `GetQTESequence()` (returns current 3-prompt array), `GetQTECurrentStep()` (returns -1 when inactive)
- `SetCanParry(bool)` — call once at class assignment from `AVProtagonist::CompleteCharacterCreation()` and `AVCompanion::InitFromData()`, passing `ClassDataAsset->bCanParry`
- `CanParry()` — Blueprint reads this to show/hide QTE prompt icons in the reaction UI

**New delegates:**
- `OnParryWindowOpened(EVQTEPromptButton FirstButton)` — fires with the FIRST button only; subsequent buttons delivered one at a time via `OnQTEStepCompleted`
- `FOnQTEStepCompleted(int32 CompletedStepIndex, EVQTEPromptButton NextButton, bool bIsLastStep)` — fires after each correct press; UI fades out current icon and fades in next
- `FOnQTEStepFailed` — fires before state clears on wrong button; UI plays a failure flash

**Flow:** Enemy calls `OpenParryWindow(damage)` → class gate checked (`bCanParry`) → if false, silently returns and hit resolves via `ProcessIncomingDamage()` → if true, sequence generated → `OnParryWindowOpened(FirstButton)` broadcast → player presses 3 correct buttons via `SubmitQTEInput()` → `CompleteQTESequence()` fires `OnPerfectParry`. Wrong button or step timeout → `FailQTESequence()` fires `OnParryWindowClosed`.

IMPORTANT — `GenerateQTESequence()` picks each button fully randomly (allows repeats). This prevents the player from memorising fixed patterns.

IMPORTANT — `PendingRawAttackDamage` is set when the enemy commits the attack. By the time all 3 buttons are pressed the original call stack is gone — storing it at open time is the only valid approach.

IMPORTANT — Blueprint `SubmitQTEInput()` should be wired to all four face button inputs while `IsParryWindowOpen()` is true AND `CanParry()` is true. Pressing a face button outside a parry window is a no-op.

IMPORTANT — Reaction UI: read `CanParry()` at character page open time to decide whether to show QTE prompt slots or only the Guard/Dodge options. Non-parry classes should not see the parry icon at all.

---

### Phase 41 — New Game Plus Manager

**New files:** `Source/Valdruun/Progression/VNewGamePlusManager.h/.cpp`

**Modified files:** `Source/Valdruun/Save/VValdruunSaveGame.h` (FVNewGamePlusSaveData struct + NGPlusData field), `VGameConstants.h` (Phase 41 NG+ constants block)

**VGameConstants.h additions (Phase 41):**
- `NGPlusEnemyScalingUnveiled` (1.5f) — extra HP/ATK multiplier for Normal in NG+
- `NGPlusEnemyScalingNullborn` (2.0f) — extra HP/ATK multiplier for Hard in NG+
- `NGPlusRequiredDestroyedAnchors` (9) — all anchors must be Destroyed for Unveiled Archive

**VValdruunSaveGame.h additions:**
- `FVNewGamePlusSaveData` USTRUCT (bIsNewGamePlus bool, NGPlusRunNumber int32, UnlockedExclusiveContentIDs TArray<uint8> — circular-include-safe uint8 serialization of EVNGPlusExclusiveUnlock)
- `FVNewGamePlusSaveData NGPlusData` field on `UVValdruunSaveGame`

**No Build.cs changes.**

#### EVNGPlusExclusiveUnlock (defined in VNewGamePlusManager.h)
- 4 values: `ArchonRematches / HeraldGauntlet / UnveiledArchive / TrueEndingRoute`
- ArchonRematches and HeraldGauntlet: always granted on every NG+ run
- UnveiledArchive: requires all 9 Null Anchors Destroyed (NGPlusRequiredDestroyedAnchors = 9)
- TrueEndingRoute: requires `bKaelsEmberObtained == true` on the completed save

#### UVNewGamePlusManager (UGameInstanceSubsystem — Progression/VNewGamePlusManager.h/.cpp)
- `CanStartNewGamePlus(CompletedSave)` — checks `DecisionFlags["CascadeComplete"] != 0`
- `StartNewGamePlus(Save)` — transforms a completed save IN-PLACE in 6 steps:
  1. Determine new run number (Save->NGPlusData.NGPlusRunNumber + 1)
  2. Snapshot carry-over data before reset
  3. Reset story-critical fields (DecisionFlags, quests, dungeons, anchors, world corruption, chapter→0)
  4. Re-apply carry-over data (protagonist/companions/inventory/world/map/bestiary/codex/settings)
  5. Call SetNGPlusFlags() — writes NG+ DecisionFlags into the clean map
  6. Write NGPlusData struct onto the save
- `IsNewGamePlus()`, `GetNGPlusRunNumber()`, `IsExclusiveContentUnlocked(EVNGPlusExclusiveUnlock)` — query API
- `GetCurrentLevelCap()` — returns LevelCapNewGamePlus (50) in NG+, LevelCapStandard (30) otherwise
- `GetEnemyHPScaling()` / `GetEnemyATKScaling()` — reads VDifficultySubsystem for difficulty, returns 1.0/1.5/2.0
- `GetNGPlusBadgeText()` — FText::GetEmpty() if not NG+; "NG+" for run 1; "NG+N" for run N ≥ 2
- `SaveToSaveGame(SaveGame)` / `LoadFromSaveGame(SaveGame)` — persistence hooks for VSaveManager
- Private helpers: `CountDestroyedAnchors()`, `UnlockExclusiveContent()`, `ApplyProtagonistCarryOver()`, `ApplyCompanionCarryOver()`, `ApplyWorldCarryOver()`, `SetNGPlusFlags()`

**What carries over:** protagonist level/skills/SP/weapons/race/class/origin, companion data (level/skills/SP/weapons), approval values, campfire history, pets, all inventory, city standings, Unveiled Rank, crafting, Waystone beacons, max charge cap, Memory Stones, Resonance Discs found, map reveals, Bestiary, Codex, achievements, settings

**What resets:** chapter (→0 Prologue), DecisionFlags (story replays fresh), quests, dungeon progress, Null Anchor states (→Unknown), zone Nullrift levels, DayNumber, CurrentWaystoneCharges, companion recruitment state (must re-recruit), first-city-visit triggers, active guild commissions

**NG+ DecisionFlags set by SetNGPlusFlags():**
- `"NGPlus_Active"` = 1 (always)
- `"NGPlus_RunNumber"` = run number (always)
- `"NGPlus_ArchonRematches_Active"` = 1 (always)
- `"NGPlus_HeraldGauntlet_Unlocked"` = 1 (always)
- `"NGPlus_UnveiledArchive_Unlocked"` = 1 (conditional: all 9 anchors destroyed)
- `"NGPlus_TrueEndingRoute_Unlocked"` = 1 + `"HasKaelsEmber"` = 1 (conditional: Kael's Ember obtained)

IMPORTANT — In-place transformation: StartNewGamePlus() modifies the UVValdruunSaveGame pointer directly. Blueprint must NOT continue using any snapshotted references to the save's data after calling StartNewGamePlus() — the object's fields will have changed.

IMPORTANT — Phase 59 hookups required:
1. VSaveManager::CollectSaveData() must call VNewGamePlusManager::SaveToSaveGame()
2. VSaveManager::ApplySaveData() must call VNewGamePlusManager::LoadFromSaveGame()
3. VExperienceManager must call VNewGamePlusManager::GetCurrentLevelCap() instead of LevelCapStandard directly
4. VCompanionManager::RecruitCompanion() must check for existing CompanionData entries and restore them (companion carry-over stats will not activate otherwise)
5. VHUD must call GetNGPlusBadgeText() and IsNewGamePlus() to show/hide the badge widget
6. VSaveLoadWidget must call IsNewGamePlus() + GetNGPlusBadgeText() for save slot display

IMPORTANT — Protagonist XP reset: CurrentXP resets to 0; Level does NOT. This is intentional. The player earned their level in the previous run — they keep it, but re-earn XP toward 50.

IMPORTANT — Companion recruitment: RecruitedCompanionIDs is emptied but CompanionData entries remain in the save. VCompanionManager::RecruitCompanion() in a NG+ run should check for an existing CompanionData entry by CompanionID before initializing from defaults. Without Phase 59 hookup, companions initialize at Level 1 even though their NG+ carry-over data is present.

IMPORTANT — Blueprint setup: Create BP_VNewGamePlusManager (child of UVNewGamePlusManager) — no designer properties needed; subsystem auto-registers. Main menu "New Game+" button calls CanStartNewGamePlus(LoadedSave). On slot confirm, call StartNewGamePlus(Save) then VSaveManager::SaveToSlot() then load from that slot. VHUD: add a text widget calling GetNGPlusBadgeText(), visible only when IsNewGamePlus() is true.

---

### Phase 57 — Chapter Announcement System

**New files:**
- `Source/VGame/UI/VChapterAnnouncementWidget.h/.cpp`
- `Source/VGame/UI/VPrologueCardWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 57 constants block added
- `Audio/VSevenfoldTracker.h` — `EVMotifScene::FinaleAnnouncement` added to enum
- `Audio/VSevenfoldTracker.cpp` — `GetNotesForScene()` case for FinaleAnnouncement

**VGameConstants.h additions (Phase 57):**
- `ChapterAnnouncementWidgetZOrder` (110) — supersedes ZoneTransitionWidgetZOrder (100) as highest Z
- `PrologueCardWidgetZOrder` (110) — same Z-order tier
- `ChapterAnnouncementFadeToBlackSeconds` (0.5f), `ChapterAnnouncementIconFadeInSeconds` (0.5f), `ChapterAnnouncementNumberFadeInSeconds` (0.3f), `ChapterAnnouncementTitleFadeInSeconds` (0.4f), `ChapterAnnouncementSubtitleFadeInSeconds` (0.3f)
- `ChapterAnnouncementHoldSeconds` (2.0f), `ChapterAnnouncementFadeFromBlackSeconds` (0.5f)
- `ChapterAnnouncementSkipHoldSeconds` (2.0f) — hold-to-skip threshold (repeat visits only)
- `ChapterAnnouncementMusicDuckFadeSeconds` (0.3f)
- VPrologueCardWidget reuses ChapterAnnouncement* constants — no separate Prologue-only durations

**VSevenfoldTracker additions:**
- `EVMotifScene::FinaleAnnouncement` — returns `{0,1,2,3,4,5}` (notes 1–6). Note 7 (index 6) deliberately absent — withheld for True Ending only. Called from VChapterAnnouncementWidget::TickHold() when ChapterIndex == 9.

**No VTypes.h additions. No Build.cs changes. No save data additions.**

#### EVAnnouncementPhase (defined in VChapterAnnouncementWidget.h)
9 states: Idle, FadeToBlack, IconFadeIn, NumberFadeIn, TitleFadeIn, SubtitleFadeIn, Hold, FadeFromBlack, Complete

#### FVChapterKingdomIconSet USTRUCT (defined in VChapterAnnouncementWidget.h)
Wrapper struct: `TArray<TObjectPtr<UVKingdomDisplayData>> Kingdoms`
Needed because UE5 UPROPERTY does not support `TArray<TArray<>>`. ChapterIconSets is a `TArray<FVChapterKingdomIconSet>` with 10 entries (one per chapter, assigned in editor).

#### UVChapterAnnouncementWidget (Abstract UUserWidget — UI/VChapterAnnouncementWidget.h/.cpp)
- Binds to `VChapterStateMachine::OnChapterTransitionBegin` (step 2 of 9 in the chapter transition pipeline). The save, zone unlock, and spawn refresh run in the background while the card plays — the widget is purely cosmetic.
- `BeginAnnouncement(UVChapterData* Chapter, bool bIsFirstVisit)` — guard against double-trigger (logs warning, returns early). First-visit: skip disabled. Repeat-visit: skip unlocked after SkipHoldSeconds.
- `NotifySkipInputHeld(float DeltaTime)` / `NotifySkipInputReleased()` — Blueprint calls these from the skip input action binding. Skip only fires during Hold phase.
- `SkipToFadeOut()` — forces all alphas to 1.0, fires hold events if they haven't fired, jumps to FadeFromBlack.
- `DuckAllMusic()` — calls `FadeOutLayer()` on all 4 EVMusicLayerIndex values with ChapterAnnouncementMusicDuckFadeSeconds. Called once when FadeToBlack completes. Music restore is Blueprint's job inside `OnAnnouncementComplete()` via `VAudioManager::SetCurrentKingdom()`.
- Per-element alpha floats: `OverlayAlpha`, `IconAlpha`, `NumberAlpha`, `TitleAlpha`, `SubtitleAlpha`. All BlueprintPure getters. Blueprint binds these to individual widget render opacities every tick.
- `GetCurrentKingdomIconSet()` — returns `ChapterIconSets[ChapterIndex].Kingdoms` (empty for Chapter 7 — Archon Hunt has no single kingdom; Blueprint handles composite Archon seal).
- `GetChapterTextColor()` — returns PrimaryColor from the first kingdom in the set, fallback FLinearColor::White (used for Chapter 7 and any misconfigured entries).
- `ShouldShowContent()` — true from IconFadeIn through FadeFromBlack (hides in Idle, FadeToBlack, Complete).
- `ShouldShowSkipIndicator()` — true only during Hold when `!bIsFirstVisit && !bSkipAvailable` (counts up) or `bSkipAvailable` (counts down).
- Chapter number strings: "Prologue", "Chapter One" through "Chapter Eight", "Finale" — static helper, hardcoded NSLOCTEXT in .cpp.
- Chapter subtitle strings: 10 hardcoded NSLOCTEXT lines per GDD § 17 (e.g., Prologue: "A town. A rope. Fourteen years of counting." — Finale: "Nine points. One answer. No guarantees.").
- Hold phase fires `EVMotifScene::FinaleAnnouncement` via VSevenfoldTracker when ChapterIndex == 9. Guard: `bHoldEventsHaveFired` prevents double-fire on fast-skip path.
- BlueprintImplementableEvents: `OnPhaseChanged(EVAnnouncementPhase)`, `OnScreenFullyBlack()`, `OnHoldPhaseBegin()`, `OnAnnouncementComplete()`

#### UVPrologueCardWidget (Abstract UUserWidget — UI/VPrologueCardWidget.h/.cpp)
- Triggered explicitly by the opening cinematic Blueprint when the scene resolves to the Hearthpost exterior. NOT bound to OnChapterTransitionBegin — that handles all other chapters via VChapterAnnouncementWidget.
- 4-phase sequence (Idle → FadeToBlack → TextFadeIn → Hold → FadeOut → Complete), total ≈ 3.5s.
- No skip. No subtitle. No kingdom icon. The card always plays in full.
- Two fixed display lines: "Prologue" and "The Hearthpost" — hardcoded NSLOCTEXT, not sourced from any DataAsset.
- Both text lines share one `TextAlpha` — they reveal together (no stagger).
- `ShouldShowText()` — true from TextFadeIn through FadeOut; text lingers as the world reveals during FadeOut.
- BlueprintImplementableEvents: `OnPhaseChanged(EVPrologueCardPhase)`, `OnCardComplete()` — Blueprint must call `RemoveFromParent()` in OnCardComplete before starting Elder Bram dialogue.
- Phase timing reuses ChapterAnnouncement* constants: FadeToBlack=0.5s, TextFadeIn=0.5s (IconFadeInSeconds), Hold=2.0s, FadeOut=0.5s.

IMPORTANT — VChapterAnnouncementWidget binds to OnChapterTransitionBegin (step 2). Chapters 1–9 all go through this path. The Prologue (chapter 0) does NOT — the cinematic Blueprint handles it directly with VPrologueCardWidget.

IMPORTANT — Chapter 7 (Archon Hunt) has no single kingdom identity. `ChapterIconSets[7].Kingdoms` is left empty by the designer. Blueprint detects an empty array from `GetCurrentKingdomIconSet()` and renders a composite Archon seal icon instead. The text color falls back to white.

IMPORTANT — Music duck is one-way from C++. `DuckAllMusic()` fades all 4 layers out over 0.3s. The music does not auto-restore — Blueprint must call `VAudioManager::SetCurrentKingdom(NewKingdomTag)` inside `OnAnnouncementComplete()` to reload the correct kingdom track. If AudioManager is not found, a warning is logged and the announcement continues without ducking (no crash).

IMPORTANT — Skip system: `bSkipAvailable` is only set to true when `bIsFirstVisit == false`. The input binding should call NotifySkipInputHeld/Released regardless — the system gates skip activation internally.

IMPORTANT — bHoldEventsHaveFired guard: TickHold fires the Sevenfold Motif (Finale only) exactly once. SkipToFadeOut also fires it if the skip happens before TickHold runs. Both paths check and set this flag.

IMPORTANT — Blueprint setup: Create BP_VChapterAnnouncementWidget (child of Abstract UVChapterAnnouncementWidget, ZOrder ChapterAnnouncementWidgetZOrder=110). Assign ChapterIconSets array (10 entries) in defaults. Bind to VChapterStateMachine::OnChapterTransitionBegin in the Level Blueprint or Game Mode Blueprint — call `BeginAnnouncement(ChapterData, bIsFirstVisit)` from the delegate. In OnAnnouncementComplete, call RemoveFromParent(), restore music via VAudioManager::SetCurrentKingdom(), and allow gameplay to resume. Create BP_VPrologueCardWidget (child of Abstract UVPrologueCardWidget, same Z=110). Opening cinematic Blueprint creates and adds it, calls BeginCard(). Implements OnCardComplete to RemoveFromParent and start Bram dialogue.

---

### Phase 58 — Equipment System

**New files:**
- `Source/VGame/Items/VEquipmentSlot.h`
- `Source/VGame/Items/VEquipmentComponent.h/.cpp`
- `Source/VGame/Items/VStatRecalculationSystem.h/.cpp`
- `Source/VGame/UI/VEquipmentWidget.h/.cpp`

**Modified files:** `VGameConstants.h` — Phase 58 constants block added

**VGameConstants.h additions (Phase 58):**
- `EquipmentWidgetZOrder` (50) — below character page (60) and chapter announcements (110)
- `EquipmentStatDeltaThreshold` (0.01f) — minimum delta to show a stat comparison row (prevents noise from float rounding)

**No VTypes.h additions. No Build.cs changes. No save data additions** (save-safe setters on VEquipmentComponent handle load restoration without new save fields).

#### EVEquipmentSlot (defined in VEquipmentSlot.h)
4 values: `PrimaryWeapon / SecondaryWeapon / Armor / Accessory`

#### FVEquipmentStatBonuses USTRUCT (defined in VEquipmentSlot.h)
- `ATKBonus` (float) — **live in Phase 58**; summed from PrimaryWeapon->ATKBonus + SecondaryWeapon->ATKBonus
- `DEFBonus / MAGBonus / RESBonus / SPDBonus / MaxHPBonus` — all 0.0f stubs; VArmorData does not exist yet. These fields are present so the pipeline is wired correctly — they will go live when VArmorData is created.

#### UVEquipmentComponent (UActorComponent — Items/VEquipmentComponent.h/.cpp)
- Attach to AVBaseCharacter. BeginPlay caches owner via `Cast<AVBaseCharacter>(GetOwner())`.
- `EquipWeapon(UVWeaponData*, EVEquipmentSlot)` — validates slot is a weapon slot + not locked; returns old weapon to inventory via `VInventoryComponent::AddItem(FName, 1)`; stores new weapon; calls TriggerStatRecalculation(); broadcasts OnEquipmentChanged.
- `Equip(UVItemData*, EVEquipmentSlot)` — same pipeline for Armor/Accessory slots.
- `Unequip(EVEquipmentSlot)` — returns current item/weapon to inventory; clears slot; triggers stat recalc + broadcasts.
- `IsSlotLocked(EVEquipmentSlot)` — returns true for SecondaryWeapon when `OwnerCharacter->BaseStats.Level < ValdruunConstants::SecondWeaponSlotLevel` (5). All other slots are always unlocked.
- `GetAggregateStatBonuses()` — sums ATKBonus from both weapon slots only. DEF/MAG/RES/SPD/MaxHP bonus fields are 0.0f stubs.
- `SetEquippedWeaponDirect(UVWeaponData*, EVEquipmentSlot)` / `SetEquippedItemDirect(UVItemData*, EVEquipmentSlot)` — bypass the full pipeline (no inventory return, no stat recalc, no broadcast). Called by VSaveManager only during load restoration. Never call from gameplay code.
- `OnEquipmentChanged` delegate — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentChanged, EVEquipmentSlot, Slot, bool, bEquipped)`. Blueprint/VEquipmentWidget binds to this for automatic slot icon refresh.

**Equip pipeline order (must not change):**
1. Guard: slot type must match item type (weapon slot ↔ weapon, armor/accessory ↔ item)
2. Guard: slot must not be locked (SecondaryWeapon Level 5 gate)
3. Return old item to inventory (if slot occupied)
4. Store new item in slot
5. Call VSkillEffectExecutor::NotifyWeaponChanged() stub (no-op until Phase 59 hookup)
6. TriggerStatRecalculation() — `GI->GetSubsystem<UVStatRecalculationSystem>()->RecalculateAll(OwnerCharacter)`
7. Broadcast OnEquipmentChanged

#### UVStatRecalculationSystem (UGameInstanceSubsystem — Items/VStatRecalculationSystem.h/.cpp)
- `RecalculateAll(AVBaseCharacter*)` — runs all 5 stages in order, returns FVCharacterStats, broadcasts OnStatsRecalculated.
- `RecalculateAfterEquipChange(AVBaseCharacter*)` — alias for RecalculateAll(); exists to make call sites at VEquipmentComponent more readable.
- `RecalculateDifficulty(AVBaseCharacter*)` — applies only Stage 5 (difficulty HP scaling) on top of Character->BaseStats. Used when only difficulty changed, not the full modifier stack.
- `OnStatsRecalculated` delegate — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStatsRecalculated, AVBaseCharacter*, Character, FVCharacterStats, FinalStats)`. VEquipmentWidget and stat sheet listen to avoid per-frame polling.

**Pipeline stages (order must not change):**
1. `Stage_GetBaseStats` — copies Character->BaseStats directly (raw unmodified numbers, not GetStatWithModifiers)
2. `Stage_ApplyEquipmentBonuses` — reads VEquipmentComponent::GetAggregateStatBonuses(); clamps CurrentHP to new MaxHP
3. `Stage_ApplyBuffModifiers` — per stat: `Stat *= (1.0 + GetTotalStatModifier()); Stat += GetTotalFlatBonus(); Stat = Max(0, Stat)`. MaxHP floor is 1.0 not 0.
4. `Stage_ApplyRacialModifiers` — FindComponentByClass<UVHalfRaceComponent>(); no-op for companions and enemies (component absent)
5. `Stage_ApplyDifficultyHP` — `MaxHP *= DifficultySystem->GetPartyHPMultiplier()` (Easy=1.30, Normal=1.00, Hard=0.80); clamped to min 1.0

IMPORTANT — RecalculateAll() does NOT write back to BaseStats. BaseStats are the authoritative raw numbers managed by VExperienceManager/LevelUp. The pipeline returns a FVCharacterStats with live values and broadcasts it — callers decide what to do with the result. GetStatWithModifiers() on VBaseCharacter is the existing per-frame read path and is not replaced by this system.

#### FVStatComparisonRow USTRUCT (defined in VEquipmentWidget.h)
- `StatLabel` (FText), `CurrentValue` (float), `NewValue` (float), `Delta` (float, NewValue−CurrentValue), `DeltaColor` (FLinearColor)
- DeltaColor assignment: `Delta > 0.01f` → green (0.2, 0.9, 0.2); `Delta < -0.01f` → red (0.9, 0.2, 0.2); else → White

#### UVEquipmentWidget (Abstract UUserWidget — UI/VEquipmentWidget.h/.cpp)
- `OpenForCharacter(AVBaseCharacter*)` — caches character + VEquipmentComponent (TWeakObjectPtr for GC safety); fires OnSlotsRefreshed().
- `Close()` — fires OnWidgetClosed(), clears cached refs, calls RemoveFromParent().
- `NotifySlotSelected(EVEquipmentSlot)` — checks IsSlotLocked(); if locked fires OnLockedSlotClicked(); if valid: sets ActiveSlot, calls BuildFilteredInventory(), fires OnInventoryFiltered().
- `NotifyItemHovered(UVWeaponData*, UVItemData*)` — computes comparison rows (weapon: BuildWeaponComparisonRows; item: BuildItemComparisonRows); fires OnStatComparisonReady(). Fires even if Rows is empty — Blueprint shows "No stat changes" fallback.
- `NotifyEquipConfirmed(UVWeaponData*, UVItemData*)` — calls EquipWeapon() or Equip() on component; on success: OnSlotsRefreshed() + OnStatComparisonCleared(); on failure: OnEquipFailed(Reason).
- `BuildFilteredInventory()` — **defers to Blueprint**. Resolving FName→UVWeaponData* DataAssets requires VDataRegistry, which is only safe to call from Blueprint EventGraph at runtime. C++ logs an explanation and fires OnInventoryFiltered with empty arrays. Blueprint must call GetAllItems() on VInventoryComponent and resolve via UVDataRegistry weapon lookup.
- `BuildWeaponComparisonRows()` — simulates swapping hovered weapon into ActiveSlot: subtracts current slot's ATKBonus from aggregate, adds hovered weapon's ATKBonus, computes delta vs current ATK. Only adds a row if `|delta| > 0.01f`.
- `BuildItemComparisonRows()` — always returns empty TArray. VItemData has no stat bonus fields; Phase 58 stub until VArmorData exists.

IMPORTANT — VArmorData does not exist. FVEquipmentStatBonuses::DEFBonus and all non-ATK fields are permanent 0.0f stubs until a future patch creates VArmorData. BuildItemComparisonRows() always returns empty, and Blueprint should show "No stat changes" for all armor/accessory hovers.

IMPORTANT — BuildFilteredInventory() is a Blueprint delegation boundary. The C++ method fires OnInventoryFiltered with two empty arrays and logs a message explaining that Blueprint must populate them via VDataRegistry. This is the correct architecture — VDataRegistry DataAsset lookups require the async object loading pipeline available in Blueprint.

IMPORTANT — Phase 59 hookup stubs required:
1. VBuffStackManager::ApplyBuff() and TickBuffs() should call RecalculateAll()
2. VDifficultySubsystem::SetDifficulty() should call RecalculateAll() for all active party members
3. VHalfRaceComponent::ActivateSecondaryPassive() should call RecalculateAll()
4. VSkillEffectExecutor should call VEquipmentComponent::NotifyWeaponChanged() when weapon skill trees need updating

IMPORTANT — Save/load pattern: VSaveManager calls SetEquippedWeaponDirect() / SetEquippedItemDirect() when restoring save data. These bypass the full equip pipeline intentionally — no inventory return, no stat recalc. After all slots are restored, VSaveManager should call RecalculateAll() once to rebuild live stats from the restored state.

IMPORTANT — Blueprint setup: Create BP_VEquipmentWidget (child of Abstract UVEquipmentWidget, ZOrder EquipmentWidgetZOrder=50). Bind four slot buttons to call NotifySlotSelected(Slot). Bind inventory item hover/unhover to NotifyItemHovered/NotifyItemUnhovered. Bind equip confirm button to NotifyEquipConfirmed. Implement OnSlotsRefreshed to re-query GetEquippedWeapon/GetEquippedItem for all 4 slots. Implement OnInventoryFiltered to populate the item list panel using VDataRegistry lookups from the VInventoryComponent::GetAllItems() result. Implement OnStatComparisonReady to show the comparison panel. Implement OnLockedSlotClicked to show "Requires Level 5" tooltip.

---

### Phase 61 — NPC Navigation System

**New files:**
- `Source/VGame/NPC/VNPCNavigationComponent.h/.cpp`
- `Source/VGame/NPC/VNPCScheduleExecutor.h/.cpp`

**No VTypes.h additions. No VGameConstants.h additions. No Build.cs changes. No save data additions** — navigation state is transient; schedule positions rebuild from VTimeSubsystem on every zone load.

#### UVNPCNavigationComponent (UActorComponent — NPC/VNPCNavigationComponent.h/.cpp)
- Attach to AVNPCCharacter. `BeginPlay()` caches owner, sets CharacterMovement::MaxWalkSpeed from WalkSpeed (150 cm/s default), and enables bUseRVOAvoidance.
- `MoveToSchedulePosition(FVScheduleSlot)` — looks up destination actor by Slot.LocationTag via GetAllActorsWithTag(); checks nav path via UNavigationSystemV1::FindPathSync(); falls back to teleport on nav failure with a designer warning; calls BeginMove() if path found.
- `PauseNavigation()` — stops movement (StopMovementImmediately), sets bIsPaused, preserves PendingDestination so ResumeNavigation() can restart. Called by AVNPCCharacter::Interact() at dialogue start.
- `ResumeNavigation()` — calls BeginMove(PendingDestination) if bIsPaused and destination is valid. Called from Blueprint or VDialogueManager::OnDialogueEnded.
- `StopNavigation()` — full stop: clears bIsMoving, bIsPaused, PendingDestination, disables Tick.
- `BeginMove(FVector)` — calls UAIBlueprintHelperLibrary::SimpleMoveToLocation, enables TickComponent, calls SetWalkingAnimation(true).
- `TickComponent` — enabled only while bIsMoving; checks 2D distance to PendingDestination; calls OnArrived() when distance ≤ ArrivalTolerance (60 cm default). Uses flat XY distance to handle uneven terrain.
- `OnArrived()` — snaps NPC to exact destination, disables Tick, calls SetWalkingAnimation(false), broadcasts OnMoveCompleted(LocationTag).
- `SetWalkingAnimation(bool)` — writes MovementSpeed to UVAnimationStateComponent (WalkSpeed or 0.0f); graceful no-op if component absent (not all NPC types use Spine).
- `FindLocationForTag(FName, FVector&)` — GetAllActorsWithTag(); uses first match; warns if multiple actors share the same tag.
- `HasNavPathTo(FVector)` — UNavigationSystemV1::FindPathSync(); returns false if no NavSys or no NavData.
- `OnMoveCompleted` DYNAMIC_MULTICAST_DELEGATE — fired on arrival; VNPCScheduleExecutor and Blueprint can bind.

**Settings:** `WalkSpeed` (150 cm/s), `ArrivalTolerance` (60 cm) — both EditAnywhere so designers can tune per-NPC.

IMPORTANT — NavMesh requirement: Every city/zone level must have a RecastNavMesh volume covering all NPC path areas. If no path is found, the NPC teleports directly and a Warning is logged so the designer knows to fix the NavMesh. NPCs never get permanently stuck.

IMPORTANT — Collision setup: NPC capsule collision vs. Player channel should be set to Overlap (not Block) in Blueprint so NPCs never physically block the player. bUseRVOAvoidance handles NPC-to-NPC avoidance automatically.

IMPORTANT — Tick is disabled at rest: Tick is enabled by BeginMove() and disabled by OnArrived() or StopNavigation(). Zero overhead while NPC is stationary.

#### UVNPCScheduleExecutor (UObject — NPC/VNPCScheduleExecutor.h/.cpp)
- `Initialize(UObject* WorldContext, FName ZoneID)` — binds to VTimeSubsystem::OnTimezoneChanged; calls RefreshAllNPCs(CurrentZone) immediately so NPCs spawn at correct positions mid-day.
- `Shutdown()` — removes delegate binding, clears all state.
- `RefreshAllNPCs(EVTimeZone)` — gets TArray<AVNPCCharacter*> from VNPCManager::GetNPCsInCity(ManagedZoneID); calls DispatchScheduleToNPC() for each valid NPC.
- `RefreshSingleNPC(AVNPCCharacter*, EVTimeZone)` — for NPCs spawned after Initialize() that missed the last zone event.
- `HandleTimezoneChanged(OldZone, NewZone)` — calls RefreshAllNPCs(NewZone).
- `DispatchScheduleToNPC(NPC, Zone)` — reads NPC->NPCDataAsset->Schedule->GetSlotForZone(Zone); if slot found: calls VNPCNavigationComponent::MoveToSchedulePosition(Slot). Calls ApplyNightVisibility() first.
- `ApplyNightVisibility(NPC, bNight)` — EVNPCType::Generic NPCs: SetActorHiddenInGame(bNight) + SetActorEnableCollision(!bNight). All other types (KeyNPC, Shopkeeper, etc.) stay visible and navigate to indoor Night slot.

IMPORTANT — One executor per zone: Level Blueprint or VZoneManager creates one UVNPCScheduleExecutor per populated city/zone, calls Initialize(WorldContext, ZoneID), and calls Shutdown() on zone unload.

IMPORTANT — ManagedZoneID vs HomeCity: VNPCManager::GetNPCsInCity() filters by NPC->HomeCity. ManagedZoneID should match the city ID used in VAllZonesData.h / VCityIDs namespace. Dungeon zones with no NPC population return an empty array — RefreshAllNPCs is a no-op.

IMPORTANT — Blueprint setup: Create BP_VNPCNavigationComponent (child of UVNPCNavigationComponent). In BP_VNPCCharacter's BeginPlay, call Interact → PauseNavigation; bind VDialogueManager::OnDialogueEnded to ResumeNavigation. In Level Blueprint, create UVNPCScheduleExecutor, call Initialize(self, ZoneID). On Level EndPlay, call Shutdown().

---

### Phase 60 — Animation State Driver

**New files:**
- `Source/VGame/Characters/VAnimationStateData.h`

**Modified files:**
- `Source/VGame/Characters/VAnimationStateComponent.h/.cpp` — fully expanded from Phase 33 Patch B stub
- `VGameConstants.h` — Phase 60 constants block added (`WalkSpeedThreshold`, `RunSpeedThreshold`)

**VGameConstants.h additions (Phase 60):**
- `WalkSpeedThreshold` (10.0f) — minimum cm/s for Walk state (filters standing jitter)
- `RunSpeedThreshold` (350.0f) — minimum cm/s for Run state (Walk is between the two thresholds)

**No VTypes.h additions. No Build.cs changes. No save data additions** — animation state is transient; component fields default-initialize every session.

**Phase 33 Patch B code preserved:** Constructor (`PrimaryComponentTick.bCanEverTick = false`), BeginPlay speed-manager binding, EndPlay unbind, SetSpineComponent, SetTimeScaleOverride, ApplySpeedManagerTimeScale, HandleGameSpeedChanged, ApplyTimeScale, OnTimeScaleChanged BlueprintImplementableEvent — all unchanged.

#### EVAnimationState (defined in VAnimationStateData.h)

31 values split into 4 groups:

**Ground (13):** Idle, Walk, Run, CombatStance, Attack, CastSpell, TakeDamage, Stagger, Guard, Death, Victory, Interact, Sleep

**Burst Phase (3):** BurstPhaseEntry (one-shot, entry flash), BurstPhaseActive (looping burst idle), BurstPhaseExit (one-shot, exit animation)

**Underwater (8):** SwimIdle, SwimMove, SwimCombat, SwimAttack, SwimCast, SwimHit, WaterEntry, WaterExit

**Traversal (8):** ClimbUp, ClimbDown, RopeCross, WindFloat, LiftRide, RootClimb, IceLedge, ShadowDescend, TraversalIdle

#### UVAnimationStateComponent (Phase 60 additions to existing component)

**New fields (all BlueprintReadOnly except bIsGuarding and MovementSpeed which are BlueprintReadWrite):**
- `EVAnimationState CurrentState` — resolved looping state, updated by UpdateFromCharacter()
- `EVWeaponType EquippedWeaponType` — read from VEquipmentComponent::GetEquippedWeapon(PrimaryWeapon)
- `bool bIsStaggered`, `bIsBursting`, `bIsGuarding`, `bIsDead`, `bIsShadow`, `bIsUnderwater`, `bIsTraversing`
- `EVTraversalPathType CurrentTraversalType` — from VGameEventDispatcher
- `float MovementSpeed` — Blueprint writes from ACharacter::GetVelocity().Size() each frame
- `float HPPercent` — CurrentHP/MaxHP from BaseStats
- `EVStatusEffect MostRecentStatus` — last non-Stagger active effect (for Track 2 overlay)
- `TObjectPtr<UVSpineEventSoundMap> SpineEventSoundMap` — assign per character in BP defaults
- `FName CurrentSurface` — Blueprint writes from LineTrace physical material tag on movement

**State update pipeline (UpdateFromCharacter):**
1. bIsDead ← !CachedOwner->IsAlive()
2. HPPercent ← CurrentHP / MaxHP
3. bIsBursting ← BurstSystem->bIsBurstPhaseActive
4. bIsStaggered / MostRecentStatus ← scan StatusEffectManager->ActiveEffects by Type
5. bIsShadow ← Cast<AVProtagonist>->bIsShadow (false for companions/enemies)
6. EquippedWeaponType ← VEquipmentComponent::GetEquippedWeapon(PrimaryWeapon)->WeaponType
7. bIsTraversing, bIsUnderwater, CurrentTraversalType ← VGameEventDispatcher fields
8. DetermineCurrentState() → if state changed: OnAnimationStateChanged() + SetAnimation(0, name, loop=true)

**DetermineCurrentState() priority (from the spec in VAnimationStateData.h):**
1. Death (bIsDead)
2. BurstPhaseActive (bIsBursting) — Entry/Exit are one-shots; Blueprint triggers them on transitions
3. SwimMove or SwimIdle (bIsUnderwater, by MovementSpeed vs WalkSpeedThreshold)
4. Traversal — Climbing→ClimbUp, Aerial→WindFloat, Standard→TraversalIdle
5. Stagger (bIsStaggered)
6. Guard (bIsGuarding)
7. Run (speed > RunSpeedThreshold), Walk (speed > WalkSpeedThreshold), else Idle

**GetAnimationNameForState() special cases:**
- Attack → `"attack_" + GetWeaponTypeSuffix(EquippedWeaponType)` (e.g. "attack_longsword")
- SwimAttack → `"swim_attack_" + GetWeaponTypeSuffix(EquippedWeaponType)`
- Idle when bIsShadow → `"shadow_idle"`; Walk when bIsShadow → `"shadow_walk"`
- WindFloat when IsOwnerGaleborn() → `"wind_float_fast"` (Galeborn secondary passive active at Lv15)
- All other states → fixed lowercase strings (e.g. "burst_loop", "swim_idle", "climb_up")

**GetWeaponTypeSuffix() static** — switch over all 16 EVWeaponType values → lowercase FString suffix. EVWeaponType::None → "unarmed".

**NotifySpineEvent(EventName, SurfaceName):** Finds entry in SpineEventSoundMap; picks sound via PickSoundForSurface() if SurfaceName != NAME_None, else PickRandomSound(); gets pitch via GetRandomizedPitch(); calls UGameplayStatics::SpawnSoundAtLocation at owner's world position with entry's AttenuationAsset.

**IsOwnerGaleborn() private:** Casts CachedOwner to AVProtagonist → finds UVHalfRaceComponent → checks IsInitialized() guard → returns (GetSecondaryRace() == Galeborn && IsSecondaryPassiveActive()). Always false for companions and enemies.

IMPORTANT — One-shot animation states (Attack, CastSpell, TakeDamage, BurstPhaseEntry, BurstPhaseExit, WaterEntry, WaterExit, Victory, etc.) are NOT resolved by DetermineCurrentState(). They are triggered directly by Blueprint calling SetAnimation() at the moment of the event. DetermineCurrentState() only resolves persistent looping states that UpdateFromCharacter() can observe from component fields.

IMPORTANT — Three Spine tracks:
- Track 0: body animations (idle, walk, attack, death) — looping; driven by UpdateFromCharacter()
- Track 1: hit reaction overlays (one-shot blend) — Blueprint calls SetAnimation(1, "hit_react", false) on damage
- Track 2: status effect overlays (poison shimmer, frozen glow, etc.) — Blueprint drives from MostRecentStatus

IMPORTANT — bIsGuarding is BlueprintReadWrite: Guard is activated by the player holding a button input, not by a C++ delegate. Blueprint writes this field from its input binding. DetermineCurrentState() reads it.

IMPORTANT — MovementSpeed is BlueprintReadWrite: character velocity changes every frame from ACharacter::GetVelocity().Size(). Blueprint writes this from the character's velocity magnitude each frame — more efficient than C++ polling per update call.

IMPORTANT — Blueprint setup: Create BP_VAnimationStateComponent (child of UVAnimationStateComponent). In BeginPlay, call SetSpineComponent(YourSpineSkeletonComponent). Implement OnSetAnimation to call USpineSkeletonAnimationComponent::SetAnimation(Track, AnimName, bLoop). Implement OnTimeScaleChanged to call USpineSkeletonComponent::SetTimeScale(NewTimeScale). Wire USpineSkeletonComponent::OnAnimationEvent to a custom function that calls NotifySpineEvent(EventName, CurrentSurface). Each frame, write MovementSpeed from GetVelocity().Size(). Call UpdateFromCharacter() at: turn start, burst activated/deactivated, status applied/cleared, damage taken, zone/traversal transitions.

---

### Phase 59 — Blueprint Event Hook Library

**New files:**
- `Source/VGame/Core/VGameEventDispatcher.h/.cpp`
- `Source/VGame/Core/VBlueprintEventLibrary.h/.cpp`
- `Source/VGame/Core/VBlueprintQueryLibrary.h/.cpp`

**Modified files:** `VTypes.h` — `EVTraversalPathType` enum added (Phase 59 section)

**VTypes.h additions (Phase 59):**
- `EVTraversalPathType` (4 values: Standard/Climbing/Underwater/Aerial) — owned by VGameEventDispatcher to track overworld traversal state; query functions read from dispatcher fields

**No VGameConstants.h additions. No Build.cs changes. No save data additions** — traversal state is transient (not saved); the dispatcher is a live subsystem.

#### UVGameEventDispatcher (UGameInstanceSubsystem — Core/VGameEventDispatcher.h/.cpp)

The central Blueprint event hub. Binds to 7 existing subsystem delegates in Initialize() and re-broadcasts through 20 unified DYNAMIC_MULTICAST delegates.

**20 delegates (grouped):**
- Combat (6): `OnCombatStarted(FName FirstEnemy, bool bIsBoss)`, `OnCombatEnded(bool bVictory, int32 Gold, int32 XP)`, `OnTurnBegan(FName Character, bool bIsPlayer)`, `OnBurstPhaseStarted(FName)`, `OnBurstPhaseEnded(FName)`, `OnCharacterDied(FName, bool bIsPartyMember)`
- Progression (5): `OnLevelUp(FName, int32 NewLevel)`, `OnSkillUnlocked(FName Character, FName NodeID)`, `OnQuestCompleted(FName QuestID)`, `OnCompanionRecruited(FName)`, `OnApprovalChanged(FName, EVApprovalTier Old, EVApprovalTier New)`
- World (4): `OnZoneTransitioned(FName NewZone, FName PrevZone)`, `OnChapterAnnounced(int32)`, `OnAnchorDestroyed(FName AnchorID)`, `OnNullriftLevelChanged(FName Zone, float Level)`
- Economy (3): `OnGoldChanged(int32 NewTotal, int32 Delta)`, `OnUnveiledMarksChanged(int32 NewTotal, int32 Delta)`, `OnItemPickedUp(FName ItemID, int32 Quantity)`
- Misc (2): `OnShadowResolved(FName CharName)`, `OnSevenfoldNoteTriggered(int32 NoteIndex)`, `OnDayChanged(int32 NewDay)` (total 20 including OnDayChanged)

**Traversal state:** `bIsTraversing`, `bIsUnderwater`, `CurrentTraversalType` — transient UPROPERTY fields, never saved. Cleared automatically by BroadcastCombatStarted() and HandleZoneTransitioned().

**Subsystem bindings in Initialize() (7 total):**
VCurrencyManager → OnGoldChanged + OnUnveiledMarksChanged; VQuestManager → OnQuestCompleted; VCompanionManager → OnCompanionRecruited; VApprovalSystem → OnApprovalTierChanged; VLeyLineSubsystem → OnNullriftLevelChanged; VNullAnchorManager → OnAnchorStateChanged (only re-broadcasts on Destroyed state); VZoneManager → OnZoneTransitioned

**Critical handler signature — must not change:**
`HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage)` — the NewStage parameter is discarded; VLeyLineSubsystem::FOnNullriftLevelChanged has 3 params, not 2. Blueprint that needs stage must bind to VLeyLineSubsystem directly.

#### UVBlueprintEventLibrary (UBlueprintFunctionLibrary — Core/VBlueprintEventLibrary.h/.cpp)

27 static BlueprintCallable trigger functions. All use `meta=(WorldContext="WorldContextObject")`. Each function finds UVGameEventDispatcher and calls the appropriate Broadcast* method.

**Group 1 — Combat (6):** TriggerCombatStarted, TriggerCombatEnded, TriggerTurnBegan, TriggerBurstPhaseStarted, TriggerBurstPhaseEnded, TriggerCharacterDied

**Group 2 — Progression (6):** TriggerLevelUp, TriggerSkillUnlocked, TriggerQuestCompleted (validates quest state before re-broadcasting), TriggerCompanionRecruited (calls VCompanionManager::RecruitCompanion first), TriggerApprovalChanged (calls VApprovalSystem::ModifyApproval), TriggerShadowResolved (casts player pawn to AVProtagonist, calls ResolveFromShadow())

**Group 3 — World (6):** TriggerZoneTransitioned (calls VZoneManager::TransitionToZone), TriggerChapterAnnounced, TriggerAnchorDestroyed (calls VNullAnchorManager::SetAnchorState(Destroyed)), TriggerNullriftLevelChanged, TriggerTraversalStarted (sets dispatcher state), TriggerTraversalCompleted (clears dispatcher state)

**Group 4 — Economy (3):** TriggerGoldGained (calls VCurrencyManager::AddGold), TriggerUnveiledMarksGained (calls VCurrencyManager::AddUnveiledMarks), TriggerItemPickedUp (notify only — does NOT add to inventory; caller must use VInventoryComponent::AddItem separately)

**Group 5 — Misc (6):** TriggerSevenfoldNote (calls VSevenfoldTracker::NotifyMotifAppearance + broadcasts each note index), TriggerDayChanged, TriggerUnderwaterEntered (sets bIsUnderwater=true), TriggerUnderwaterExited (clears bIsUnderwater only — bIsTraversing unchanged), TriggerCutsceneStarted (log only — VCinematicManager owns cutscene events), TriggerCutsceneEnded (log only)

#### UVBlueprintQueryLibrary (UBlueprintFunctionLibrary — Core/VBlueprintQueryLibrary.h/.cpp)

~30 static BlueprintPure query functions. Read-only, no side effects. All return safe defaults on failure.

**Combat (3):** IsInCombat (reads VGameFlowManager::GetCurrentFlowState() == Combat), GetCurrentTurnCharacterName (NAME_None — requires BP_BattleManager hookup), IsPlayerTurn (false — requires BP_BattleManager hookup)

**World (10):** GetCurrentZoneID, IsCurrentZoneSafe, GetCurrentKingdom (reads VZoneManager::GetCurrentZoneData()->Kingdom), GetTimeOfDay, GetCurrentTimeZone, GetCurrentDayNumber, IsTraversing (reads dispatcher->bIsTraversing), IsUnderwater (reads dispatcher->bIsUnderwater), GetNullriftLevel, GetAnchorState

**Protagonist (7):** GetProtagonistLevel, GetProtagonistName (converts FString CharacterName to FName), GetProtagonistClass, GetProtagonistRace, GetAvailableSkillPoints, IsSkillUnlocked (takes UVSkillTree* param — cannot look up from static context; Blueprint callers pass it from Character Page), IsProtagonistRevealed (returns !P->bIsShadow)

**Economy (4):** GetPlayerGold, CanAfford, GetUnveiledMarks, GetUnveiledRank

**Companions (4):** IsCompanionRecruited, IsCompanionInParty, GetCompanionApproval, GetCompanionApprovalTier

**Quests/Story (4):** IsQuestComplete, GetQuestFlag, GetCurrentChapterIndex (reads VZoneManager::GetCurrentChapter() — authoritative source), GetCityStanding

**World Resources (4):** GetWaystoneCharges, GetMemoryStoneCount, IsNewGamePlus, IsTrueEndingUnlocked

IMPORTANT — GetCurrentTurnCharacterName and IsPlayerTurn return NAME_None/false with a VeryVerbose log. Blueprint battle managers must call TriggerTurnBegan (VBlueprintEventLibrary) to push this data — there is no global "current turn owner" accessible from a static function without a BP_BattleManager reference.

IMPORTANT — IsSkillUnlocked takes `UVSkillTree*` as an explicit parameter rather than looking it up. Blueprint Character Page and Skill Tree widgets already hold the tree reference — pass it directly. Returns false with a warning if null is passed.

IMPORTANT — VGameEventDispatcher holds traversal state because no existing subsystem owns it. bIsTraversing/bIsUnderwater are transient (not persisted in save data). On load, they default to false — correct, because save/load always happens outside traversal.

IMPORTANT — HandleAnchorStateChanged only re-broadcasts OnAnchorDestroyed when NewState == EVAnchorState::Destroyed. Blueprint that needs PartiallyWeakened or other anchor states must bind to VNullAnchorManager::OnAnchorStateChanged directly.

IMPORTANT — Blueprint setup: Create BP_VGameEventDispatcher (child of UVGameEventDispatcher) — no designer properties needed; GameInstanceSubsystem auto-registers. All Blueprint listeners bind to this dispatcher's 20 delegates instead of binding to each individual subsystem. This is the primary intent of the system — one binding target for the entire event surface.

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

### Phase 78 — Companion Relationships & Party Reactions

**New files:**
- `Source/VGame/Companions/VRelationshipData.h` — header-only `UPrimaryDataAsset`. Defines a relationship value event: `SubjectCompanionID / ObjectCompanionID` (NAME_None = wildcard), `TriggerEvent (EVPartyReactionTrigger)`, `RelationshipValueDelta` (ClampMin=-50, ClampMax=100), `bBidirectional`, `bFireOncePerPlaythrough`, `EventID (FName)` for tracking, `ContextFilter`, `MinApprovalTier`, `RequiredQuestFlag`, `TierPromotionOverrideText`. Create `DA_RelationshipEvent_<SubjectID>_<ObjectID>_<TriggerType>_<N>` assets.
- `Source/VGame/Companions/VPartyReactionData.h` — header-only `UPrimaryDataAsset`. Defines one reaction line: `SpeakerID`, `AboutCompanionID` (NAME_None = wildcard), `TriggerEvent (EVPartyReactionTrigger)`, `MinApprovalTier`, `MinRelationshipTier (EVRelationshipTier)`, `ContextFilter`, `RequiredQuestFlag`, `ReactionText (FText)`, `VoiceLineID`, `RelationshipValueDelta`, `bBidirectionalDelta`. Create `DA_PartyReaction_<SpeakerID>_<AboutID>_<Trigger>_<N>` assets.
- `Source/VGame/Companions/VObservationData.h` — header-only `UPrimaryDataAsset`. Defines one world observation line: `SpeakerID`, `TriggerEvent (EVObservationTrigger)`, `ContextFilter`, `bFireOncePerPlaythrough`, `MinApprovalTier`, `RequiredQuestFlag`, `ObservationText (FText)`, `VoiceLineID`. Create `DA_Observation_<SpeakerID>_<Trigger>_<N>` assets.
- `Source/VGame/Companions/VCompanionRelationshipManager.h/.cpp` — `UGameInstanceSubsystem` managing directional companion-to-companion relationship values. Stores values as `TMap<FString, int32>` keyed by `"SubjectID|ObjectID"` FString (NOT FName — FName is case-insensitive, causing hash collisions for composite keys). Tier thresholds: Cordial=20, Close=50, Bonded=80, clamped [-50, 100]. `ModifyRelationship(SubjectID, ObjectID, Delta, bBidirectional)` — direct delta (called by VPartyReactionSystem). `ProcessRelationshipEvent(Trigger, ContextID, SubjectID, ObjectID)` — 6-gate filter through registered VRelationshipData assets (context, subject, object, bFireOncePerPlaythrough, approval tier on both companions, quest flag). `ApplyDelta` checks OldTier vs NewTier and calls `VGameEventDispatcher::BroadcastRelationshipTierChanged` on tier change. `SaveToSaveData / RestoreFromSaveData` — VSaveManager must call both. `ResetAllRelationships()` called by VNewGamePlusManager at NG+.
- `Source/VGame/Companions/VPartyReactionSystem.h/.cpp` — `UGameInstanceSubsystem` firing companion party reaction lines. Binds to 4 VGameEventDispatcher delegates: `OnCharacterDied`, `OnBurstPhaseStarted`, `OnCombatEnded`, `OnLevelUp`. 6-gate eligibility filter (speaker in active party, AboutCompanionID match, context filter, approval tier, relationship tier, quest flag). Staleness selection: picks the speaker with the oldest `CompanionLastReactionTime`, then random among that speaker's eligible pool. Global cooldown (20s) checked first; per-companion cooldown (45s) checked after selection. `FireReactionLine` builds `FVBanterLine` (TriggerEvent = EVBanterTrigger::None is correct), calls `BroadcastPartyReactionFired`, then applies `RelationshipValueDelta` via `VCompanionRelationshipManager::ModifyRelationship`. Cooldowns are session-only (not saved).
- `Source/VGame/Companions/VCompanionObservationSystem.h/.cpp` — `UGameInstanceSubsystem` firing companion world-observation lines. Binds to 4 VGameEventDispatcher delegates: `OnZoneTransitioned`, `OnNullriftLevelChanged`, `OnAnchorDestroyed`, `OnDayChanged`. Tracks `FirstVisitedZones TSet<FName>` — zone added BEFORE observation fires. Nullrift threshold: fires `NullriftZoneEntered` only when crossing 0.5 upward (PreviousLevel < 0.5, NewLevel >= 0.5). 5-gate eligibility filter (bFireOncePerPlaythrough, speaker in active party, context filter, approval tier, quest flag). Global + per-companion cooldown both 60s. `FiredObservationAssetNames TSet<FName>` tracks once-per-playthrough observations by DataAsset `GetFName()`.

**Modified files:**
- `VTypes.h` — Phase 78 block: `EVRelationshipTier` (4: Distant/Cordial/Close/Bonded), `EVPartyReactionTrigger` (9: None/AllyLandedKillingBlow/AllyBurstActivated/AllyDowned/AllyUsedSignatureSkill/CombatVictory/BossDefeated/AllyLeveledUp/AllyResurrected), `EVObservationTrigger` (8: None/ZoneFirstVisit/NullriftZoneEntered/AnchorDestroyed/DayNightTransition/RareLootFound/InnRestComplete/BossArenaEntered)
- `VGameConstants.h` — Phase 78 block: `RelationshipValueCordialThreshold` (20), `RelationshipValueCloseThreshold` (50), `RelationshipValueBondedThreshold` (80), `RelationshipValueMax` (100), `RelationshipValueMin` (-50), `PartyReactionGlobalCooldownSeconds` (20.0f), `PartyReactionPerCompanionCooldownSeconds` (45.0f), `ObservationGlobalCooldownSeconds` (60.0f), `ObservationQueueMaxDepth` (2)
- `Core/VGameEventDispatcher.h` — Phase 78 Group 6 delegates: `FVOnRelationshipTierChanged`, `FVOnPartyReactionFired`, `FVOnObservationFired`; 3 UPROPERTY fields; 3 plain C++ `BroadcastXxx` declarations; `#include "Companions/VBanterManager.h"` for FVBanterLine (no circular include)
- `Core/VGameEventDispatcher.cpp` — 3 `BroadcastXxx` implementations (one-line Broadcast wrappers)
- `Save/VValdruunSaveGame.h` — Added to `FVProtagonistSaveData`: `TMap<FString, int32> CompanionRelationshipValues`, `TMap<FString, int32> CompanionRelationshipEventFlags`, `TArray<FName> FirstTimeZonesVisited`

**VTypes.h additions (Phase 78):**
- `EVRelationshipTier` — Distant (default/negative values), Cordial (≥20), Close (≥50), Bonded (≥80)
- `EVPartyReactionTrigger` — `AllyUsedSignatureSkill`, `BossDefeated`, `AllyResurrected` not auto-detected; Blueprint must call `TriggerReactionCheck()` for these
- `EVObservationTrigger` — `RareLootFound`, `InnRestComplete`, `BossArenaEntered` not auto-detected; Blueprint must call `TriggerObservationCheck()` for these

**VGameConstants.h additions (Phase 78):**
- Relationship value range [-50, 100] with tier thresholds at 20/50/80
- `PartyReactionGlobalCooldownSeconds` (20.0f) / `PartyReactionPerCompanionCooldownSeconds` (45.0f) — combat-paced; shorter than banter
- `ObservationGlobalCooldownSeconds` (60.0f) — longer; world observations should feel genuine and infrequent

**Save data additions (Phase 78):**
- `CompanionRelationshipValues TMap<FString,int32>` — non-zero values only; FString key because FName is case-insensitive
- `CompanionRelationshipEventFlags TMap<FString,int32>` — FiredEventIDs (FName) converted to FString
- `FirstTimeZonesVisited TArray<FName>` — TSet at runtime, serialized as TArray (TSet not serializable in USaveGame)

#### Key Design Decisions

**FString composite key (not FName):** `"SubjectID|ObjectID"` stored as FString. FName case-insensitivity would cause `"Cassin|Vael"` and `"cassin|vael"` to hash identically, breaking directional tracking. Pipe `|` is not a valid FName character so no accidental collisions.

**Relationship delta applied AFTER line fires:** In `VPartyReactionSystem::FireReactionLine`, `ModifyRelationship` is called after `BroadcastPartyReactionFired`. Relationship grows from genuine voiced moments, not from background accumulation.

**Approval gate on BOTH companions:** `ProcessRelationshipEvent` checks `MinApprovalTier` for BOTH Subject and Object. An event between Vael and Cassin won't fire if either has insufficient approval with the protagonist.

**Nullrift threshold detection:** Fires only when crossing from below 0.5 to above 0.5. `LastKnownNullriftLevel TMap<FName, float>` tracks previous level per zone. Minor fluctuations around the threshold don't trigger re-observations.

**First-visit zone tracking:** Zone is added to `FirstVisitedZones` BEFORE the observation fires. Callbacks can query `FirstVisitedZones` and find the zone already tracked.

IMPORTANT — Blueprint setup for Phase 78:
1. At startup (GameMode BeginPlay): `VCompanionRelationshipManager::RegisterAllRelationshipEvents(...)`, `VPartyReactionSystem::RegisterAllReactionLines(...)`, `VCompanionObservationSystem::RegisterAllObservations(...)`.
2. VSaveManager save: `VCompanionRelationshipManager::SaveToSaveData(ProtSave.CompanionRelationshipValues, ProtSave.CompanionRelationshipEventFlags)` + `VCompanionObservationSystem::SaveFirstVisitedZones(ProtSave.FirstTimeZonesVisited)`.
3. VSaveManager load: `VCompanionRelationshipManager::RestoreFromSaveData(...)` + `VCompanionObservationSystem::RestoreFirstVisitedZones(...)`.
4. VNewGamePlusManager NG+: `VCompanionRelationshipManager::ResetAllRelationships()` + `VCompanionObservationSystem::ResetObservationHistory()`.
5. Bind `VGameEventDispatcher::OnPartyReactionFired` and `OnObservationFired` → `VBanterWidget::ShowBanter(Line)` (apply distinct visual treatment per delegate — different portrait frame or badge).
6. Bind `VGameEventDispatcher::OnRelationshipTierChanged` → tier milestone portrait effect + campfire dialogue unlock notification.
7. For unhandled triggers (`AllyUsedSignatureSkill`, `BossDefeated`, `RareLootFound`, etc.): Blueprint must call `TriggerReactionCheck(Trigger, SubjectID, NAME_None)` or `TriggerObservationCheck(Trigger, ContextID)`.

---

### Phase 79 — Underwater Movement & Tidestone System

**New files:**
- `Source/VGame/Items/VTidestoneData.h` — header-only `UDataAsset`. Fields: `ItemID` (FName, default `"item_tidestone_amulet"`), `UnderwaterSpeedMultiplier` (float, 0.80, ClampMin 0.1 ClampMax 1.5), `bExtendsToCompanions` (bool, false). Standard Tidestone: only protagonist enters. Blessed Tidestone (post-game): `bExtendsToCompanions = true` — whole party follows. Create `DA_Item_TidestoneAmulet` in editor.
- `Source/VGame/World/VUnderwaterMovementComponent.h/.cpp` — `UActorComponent` on both `AVProtagonist` and every `AVCompanion`. Tick disabled — all state is event-driven. Caches `UVHalfRaceComponent` (null on companions, handled gracefully) and `UVEquipmentComponent` in `BeginPlay`. `EndPlay` restores `MaxWalkSpeed` if destroyed mid-dive.
- `Source/VGame/World/VUnderwaterZoneComponent.h/.cpp` — `UActorComponent` on water-arch level actors. Blueprint calls `HandleCharacterEntered(Actor)` / `HandleCharacterExited(Actor)` from overlap events. Entry flow: eligibility gate → protagonist enters → `UpdateCompanionUnderwaterEligibility()` → eligible companions enter. `OnEligibilityDenied(Protagonist)` BIE fires once per session (`bHintFiredThisSession` guard).

**Modified files:**
- `VGameConstants.h` — Phase 79 block: `UnderwaterMovementSpeedMultiplier` (0.80f), `UnderwaterMovementSpeedTidesoul` (1.00f), `UnderwaterMovementSpeedMaren` (1.10f), `UnderwaterFireDamageModifier` (-0.40f), `UnderwaterWaterDamageModifier` (0.30f), `UnderwaterIceDamageModifier` (-0.20f), `UnderwaterAirDamageModifier` (0.20f), `UnderwaterSerivaBonusStatMultiplier` (0.15f)
- `Characters/VHalfRaceComponent.h/.cpp` — Added `IsTidesoulActive()` (`IsSecondaryPassiveActive() && SecondaryRace == Tidesoul`) and `IsFullMarenRace()` (`IsInitialized() && PrimaryRace == Maren`) BlueprintPure queries.
- `Items/VEquipmentComponent.h/.cpp` — Added `HasTidestoneEquipped()` BlueprintPure. Checks BOTH legacy `Accessory` (VItemData, Phase 58) AND `EquippedArmorData` TMap keyed by `EVEquipmentSlot::Accessory` (VArmorData, Phase 77). ItemID compared against `FName("item_tidestone_amulet")`.
- `World/VZoneData.h` — Phase 79 section: `bIsUnderwater` (bool), `UnderwaterVisibilityRange` (float, 1000 cm), `UnderwaterCurrentDirection` (FVector::ZeroVector), `BioluminescenceLevel` (float, 0.5, Clamp 0–1). All three conditional on `bIsUnderwater`. Underwater zone IDs: thymerel_approach, thymerel_city, sunken_wound_approach, sunken_wound_arena.
- `Characters/VProtagonist.h/.cpp` — Added `TObjectPtr<UVUnderwaterMovementComponent> UnderwaterMovementComponent`; CreateDefaultSubobject in constructor; `UpdateCompanionUnderwaterEligibility()` BlueprintCallable iterates `TActorIterator<AVCompanion>` + `VCompanionManager::GetActiveParty()` to set/clear `bForcedEligible` based on `IsTidesoulActive()`.
- `Characters/VCompanion.h/.cpp` — Added `TObjectPtr<UVUnderwaterMovementComponent> UnderwaterMovementComponent`; CreateDefaultSubobject in constructor. No extra logic — component handles everything.

**No VTypes.h additions. No save data additions. No Build.cs changes.**

#### Eligibility Check Priority (CheckUnderwaterEligibility)
Seriva Thal name check → bForcedEligible → IsFullMarenRace → IsTidesoulActive → HasTidestoneEquipped. Early-returns at first true.

#### Speed Multiplier Tier Priority (GetUnderwaterSpeedMultiplier)
Seriva Thal (1.00) → Full Maren (1.10) → Tidesoul passive (1.00) → Tidestone/Forced (0.80).

#### Global Dispatcher Flag Ownership
Only the protagonist sets/clears `VGameEventDispatcher::bIsUnderwater`. Companions scale their own speed but never touch the flag. `VAnimationStateComponent::UpdateFromCharacter()` reads this single authoritative source.

#### CachedPreWaterWalkSpeed Pattern
Stored before multiplying on enter; restored exactly on exit. Never back-multiplies (float drift prevention). EndPlay restores if actor destroyed mid-dive.

#### Companion Actor Access Pattern
`TActorIterator<AVCompanion>` + `VCompanionManager::GetActiveParty()` (returns `TArray<FName>`) — same pattern as `VOverworldFollowSubsystem` and `VInnInteractable`.

IMPORTANT — Blueprint setup for Phase 79:
1. Attach `BP_VUnderwaterZoneComponent` to water-arch actors in all four underwater zones. Wire entry trigger OnBeginOverlap → `HandleCharacterEntered(OtherActor)`; surface-exit trigger OnBeginOverlap → `HandleCharacterExited(OtherActor)`.
2. Implement `OnEligibilityDenied(Protagonist)` BIE to show "A Tidestone Amulet is required" hint (one-shot per session).
3. Set `bIsUnderwater = true` on zone DataAssets and tune `UnderwaterVisibilityRange`, `UnderwaterCurrentDirection`, `BioluminescenceLevel`.
4. Create `DA_Item_TidestoneAmulet` as `UVTidestoneData`: `ItemID = "item_tidestone_amulet"`, `UnderwaterSpeedMultiplier = 0.80`, `bExtendsToCompanions = false`.
5. Blueprint battle manager: call `UnderwaterMovementComponent->GetUnderwaterElementModifier(Element)` on attacker/defender; add result (additive) to weather modifier before VDamageCalculator.
6. Bind `UnderwaterMovementComponent->OnUnderwaterStateChanged` to toggle underwater post-process volume and trigger WaterEntry/WaterExit one-shot Spine animations via VAmbientAudioManager mute.
7. Seriva Thal: verify `BP_VCompanion_SerivaThal` class defaults have `SerivaThalCompanionID = "seriva_thal"`. For a more robust check, cast `GetOwner()` to `AVCompanion` and compare `CompanionDataAsset->CompanionID` instead of actor name.

---

### Phase 80 — Guided Traversal System

**New files:**
- `Source/VGame/World/VTraversalPath.h/.cpp` — `AVTraversalPath : public AActor`. Data-holder for a single guided path. Fields: `PathSpline (USplineComponent)`, `PathType (EVTraversalPathType)`, `TraversalDuration`, `bAllowsDirectionalInput`, `RequiredItemID`, `BlockedUntilChapter`, `DestinationZoneID`, `ArrivalPosition`. `GetPositionAtProgress(float Alpha)` uses **distance-based** spline sampling (`GetWorldLocationAtDistanceAlongSpline`) — guarantees uniform visual speed regardless of keyframe density. `IsGalbornBonusPath()` returns true for `WindCurrent` and `RopeBridge`.
- `Source/VGame/World/VTraversalManager.h/.cpp` — `UVTraversalManager : public UGameInstanceSubsystem`. The traversal runtime. **No UE5 tick registered** — `AVProtagonist::Tick()` calls `TickTraversal(DeltaTime)` directly. `StartTraversal(Path, Protagonist)` caches weak refs, resolves effective duration, broadcasts `OnTraversalStarted`. `TickTraversal` interpolates protagonist position via `GetPositionAtProgress`, broadcasts `OnTraversalProgressTick`. `CompleteTraversal` clears state BEFORE broadcasting, snaps to `ArrivalPosition`, calls `VZoneManager::TransitionToZone` if `DestinationZoneID != NAME_None`. `CancelTraversal` fires on `OnZoneTransitioned` and `OnCombatStarted`. `ResolveEffectiveDuration`: if `IsGalbornBonusPath()` and `UVHalfRaceComponent::IsGalebornActive()`, divides duration by `TraversalGalbornWindBonus (1.3f)`.
- `Source/VGame/World/VTraversalTriggerActor.h/.cpp` — `AVTraversalTriggerActor : public AActor, public IVInteractable`. Placed at path entry points. Checks two gates before starting traversal: (1) `RequiredItemID` via `VInventoryComponent::HasItem`, (2) `BlockedUntilChapter` via `VZoneManager::GetCurrentChapter`. Fires `OnTraversalGateBlocked(BlockReason, Detail)` BIE on failure so Blueprint can show a hint widget. Default prompt text derives from `PathType` (Climb/Descend/RopeBridge/WindCurrent/MineLift/RootClimb/IceLedge/ShadowDescend).
- `Source/VGame/World/VLiftActor.h/.cpp` — `AVLiftActor : public AActor`. State machine: `AtBottom → Ascending → AtTop → Descending`. Tick **disabled at rest** — `SetActorTickEnabled(true/false)` toggled by `BeginMovement`/`OnArrivalComplete`. `ResolveMovementDuration`: ascent = `BaseDuration / TraversalLiftAscendMultiplier (0.5f)` → 2× slower; descent = `BaseDuration * TraversalLiftDescendMultiplier (1.0f)` → unchanged. Calls `VTraversalManager::StartTraversal` in `BeginMovement`. Delegates: `OnLiftMovementStarted`, `OnLiftMovementTick`, `OnLiftArrived`.

**Modified files:**
- `VTypes.h` — Phase 80 block: Expanded `EVTraversalPathType` with 8 new values (Climb/Descend/RopeBridge/WindCurrent/MineLift/RootClimb/IceLedge/ShadowDescend); added `EVLiftState` enum (4 values: AtBottom/Ascending/AtTop/Descending). Phase 59 values (Standard/Climbing/Underwater/Aerial) preserved for backward compat.
- `VGameConstants.h` — Phase 80 block: `TraversalSpeedMultiplierBase (1.0f)`, `TraversalGalbornWindBonus (1.3f)`, `TraversalLiftAscendMultiplier (0.5f)`, `TraversalLiftDescendMultiplier (1.0f)`, `TraversalTriggerPromptRadius (200.0f)`.
- `Characters/VHalfRaceComponent.h/.cpp` — Added `IsGalebornActive()` BlueprintPure. Mirrors `IsTidesoulActive()` exactly: `IsSecondaryPassiveActive() && SecondaryRace == EVHalfRaceType::Galeborn`. Used by `VTraversalManager::ResolveEffectiveDuration`.
- `Characters/VAnimationStateComponent.cpp` — Expanded the Priority 4 Traversal section of `DetermineCurrentState()` from a 3-case stub to a 10-case switch. Each `EVTraversalPathType` now maps to a dedicated `EVAnimationState`: Climb→ClimbUp, Descend→ClimbDown, RopeBridge→RopeCross, WindCurrent→WindFloat, MineLift→LiftRide, RootClimb→RootClimb, IceLedge→IceLedge, ShadowDescend→ShadowDescend. Phase-59 compat: Climbing→ClimbUp, Aerial→WindFloat, Standard/default→TraversalIdle.
- `World/VZoneData.h` — Added `bHasGuidedTraversal (bool, default false)` in a Phase 80 section. VWorldMapWidget reads this to display a traversal-path icon on zone nodes.
- `Core/VBlueprintEventLibrary.h/.cpp` — Added `TriggerLiftStart(LiftActorName, bAscending, Duration)` and `TriggerLiftComplete(LiftActorName, bAtTop)` in the Phase 80 Group 3 World section. Notification-only — `AVLiftActor` delegates are the primary binding target; these are Blueprint convenience wrappers.

**VTypes.h additions (Phase 80):**
- `EVTraversalPathType` expansion — 8 new values appended after Phase-59 values; existing serialized values unchanged
- `EVLiftState` (4 values) — drives `AVLiftActor` state machine; never saved (transient per session)

**VGameConstants.h additions (Phase 80):**
- `TraversalGalbornWindBonus (1.3f)` — 30% speed increase on WindCurrent/RopeBridge paths for Galeborn secondary racial passive (Level 15+)
- `TraversalLiftAscendMultiplier (0.5f)` — lift ascent is 2× slower than base duration (immersive — lifting up a mine shaft should feel weighty)
- `TraversalLiftDescendMultiplier (1.0f)` — descent at base speed (gravity assist, no change needed)

**No save data additions. No Build.cs changes.**

#### VTraversalManager — Protagonist-Driven Tick (IMPORTANT)
`UVTraversalManager` does NOT register its own UE5 tick or FTicker. `AVProtagonist::Tick(DeltaTime)` calls `TraversalManager->TickTraversal(DeltaTime)`. This means traversal respects game pause automatically (protagonist tick pauses with the game), and there is zero overhead when not traversing. **If you add a companion traversal system later:** do NOT add a subsystem tick — add a `TickTraversal` call to `AVCompanion::Tick` instead.

#### State Cleared Before Broadcast (IMPORTANT)
Both `CompleteTraversal` and `CancelTraversal` clear `bIsTraversing`, `ActivePath`, `ActiveProtagonist`, and `TraversalProgress` **before** broadcasting their completion delegates. This ensures that if a Blueprint handler immediately starts a new traversal in response to the completion event, it does not see stale state from the previous traversal.

#### Distance-Based Spline Sampling
`GetPositionAtProgress(float Alpha)` calls `PathSpline->GetWorldLocationAtDistanceAlongSpline(Alpha * TotalLength)` rather than the default `GetLocationAtTime(Alpha, ...)` which uses spline time (non-uniform). Distance-based sampling guarantees the protagonist moves at a constant visual speed regardless of how spline keyframes are placed by the designer. This is especially important for mine lifts where the spline has only two keyframes — both methods would give the same result there, but the distance-based approach is correct for all future path designs.

#### Galeborn Speed Bonus Stacks With Companion SPD Bonus
The Galeborn wind bonus applies only to traversal duration (divides effective duration by 1.3). It is independent of Galeborn's `SPD +8` stat bonus in `VHalfRaceComponent::ApplyRacialModifiers`. The stat bonus affects ATB queue position; the traversal bonus affects how long the player watches the animation. Both fire simultaneously — no double-counting issue.

IMPORTANT — Blueprint setup for Phase 80:
1. Create `BP_VTraversalTriggerActor` (child of `AVTraversalTriggerActor`). In the Level Editor, set `PathToTraverse` to the matching `BP_VTraversalPath`. Implement `OnTraversalGateBlocked(BlockReason, Detail)` to show the appropriate hint widget.
2. Create `BP_VTraversalPath` (child of `AVTraversalPath`). Lay the `PathSpline` component along the visual path. Set `TraversalDuration`, `PathType`, `DestinationZoneID`, and `ArrivalPosition`. For mine lifts, leave `DestinationZoneID = NAME_None` (the lift doesn't zone-transition; it just moves a mesh).
3. Create `BP_VLiftActor` (child of `AVLiftActor`). Assign `LiftPath`. Set `BottomPosition` and `TopPosition` to match the mine shaft floor and upper level. Wire `OnLiftMovementStarted` for motor SFX; `OnLiftMovementTick` for camera shake; `OnLiftArrived` for arrival clank.
4. `BP_VLiftActor` interaction: place a `BP_VTraversalTriggerActor` at the lift base with `PathType = MineLift`. In its `OnTraversalGateBlocked`, show "Use Lift?" UI. On `Interact_Implementation` confirmation, call `ActivateLift(PC)` on the `BP_VLiftActor`.
5. Set `bHasGuidedTraversal = true` on all zone DataAssets that contain `BP_VTraversalTriggerActor` placements.
6. Protagonist Tick hookup: `AVProtagonist::Tick()` must call `GetGameInstance()->GetSubsystem<UVTraversalManager>()->TickTraversal(DeltaTime)` every frame. This is a C++ change if not already present.

---

### Phase 81 — Day/Night Visual Driver, Gold Sinks, Lore Reader, Dynamic Difficulty & Color Accessibility

**New files:**
- `Source/VGame/World/VDayNightVisualDriver.h/.cpp` — `UGameInstanceSubsystem`. C++→Blueprint data bridge for sky sphere visuals. Binds to `VTimeSubsystem::OnTimezoneChanged` and `VWeatherSystem::OnWeatherChanged` in `Initialize()`. Seven `BlueprintPure` getters: `GetSunAngle()` (0–360, driven by `EVTimeZone` via linear spread Day=45, Dawn=15, Dusk=165, Night=225), `GetSunColor()`, `GetMoonIntensity()` (0/0.5/1.0 based on timezone), `GetAmbientIntensity()` (0.2–1.2 clamped), `GetFogDensity()`, `GetSkyTintColor()`, `GetNullriftDesaturation()` (reads `VLeyLineSubsystem` for current zone corruption, 0–1). `SetKingdomColorOverride()` / `ClearKingdomColorOverride()` — per-kingdom palette tints blended into sun color at 0.3× weight. `OnVisualStateChanged` DYNAMIC_MULTICAST_DELEGATE fires after every timezone/weather update — Blueprint sky sphere binds once and refreshes on each event rather than polling each tick.
- `Source/VGame/Economy/VGoldSinkSystem.h/.cpp` — `UGameInstanceSubsystem`. Four structured gold spend pipelines. `EVGoldSinkResult` (6 values: Success/AlreadyCompleted/InsufficientGold/InvalidAmount/InvalidTarget/SystemUnavailable). `FVGoldSinkResult` USTRUCT (Result, GoldSpent, GoldRemaining, UnveiledMarksGranted, SupplementaryText). All four methods follow the 5-step `GOLD_SPEND_PATTERN`; anonymous namespace helpers `MakeFail` / `MakeSuccess` eliminate repetitive struct construction.
  - `RestoreLeyBeacon(BeaconID)`: 500g → `WaystoneSubsystem::UnlockBeacon` + 50 Unveiled Marks
  - `DonateToTemple(CityID, Amount)`: validates {100/500/1000}; 100g=+1 standing; 500g=+2 standing+10UM; 1000g=+3 standing + sets Codex flag `"Codex_Temple_<CityID>"`
  - `ContributeToGrove(SectionCount)`: 200g/section; cumulative via `"FaeGroveTotal"` flag; at 1000g total: `ApprovalSystem::ModifyApproval("sylara", 10)` + `"FaeGroveComplete"=1`
  - `PurchaseIntelReport(ReportID, EVIntelReportType)`: validates {200/500/800}; per-report AlreadyCompleted flag
- `Source/VGame/UI/VLoreItemReaderWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder `LoreReaderWidgetZOrder`=45). Multi-page parchment viewer for readable lore items. Page 1 = `UVItemData::ReadableContent`; Pages 2–N = `AdditionalPages[Index-2]`. All navigation funnels through private `ApplyPageChange(int32)` — single authoritative path for `OnPageTurned` BIE. `EnableAutoAdvance(DelaySeconds)` — single-page notes only; clamped to [3.0, 30.0s]; one-shot `FTimerHandle` → `HandleAutoAdvanceTimer()` → `CloseReader()`. `NativeDestruct` cancels timer to prevent crash on GC'd widget. BlueprintImplementableEvents: `OnReaderOpened(Title, Author, bMultiPage)`, `OnPageTurned(NewPage, TotalPages)`, `OnReaderClosed()`.
- `Source/VGame/World/VDynamicDifficultyAdjuster.h/.cpp` — `UGameInstanceSubsystem`. Invisible WovenPath-only difficulty cushion. `NotifyPartyWipe()` increments `ConsecutiveWipeCount` then calls `RecalculateMultipliers()`. `NotifyCombatVictory()` resets all state. `RecalculateMultipliers()`: activates at `DDAWipeThreshold` (3) wipes. `Tier = WipeCount - Threshold`. Enemy ATK: `FMath::Max(1.0f - (Tier+1)*0.10f, 0.60f)`. Party HP: `FMath::Min(1.0f + (Tier+1)*0.10f, 1.40f)`. Both multiplier getters return 1.0f when `!bDDAActive || !IsWovenPathDifficulty()`. All UE_LOG at Verbose — never player-visible. No UI. No save flag. Temporary per-encounter.
- `Source/VGame/World/VColorAccessibilitySystem.h/.cpp` — `UGameInstanceSubsystem`. Single authority for element→color mapping under colorblind modes. `Initialize()` reads `VValdruunGameInstance::GetCurrentSettings().ColorblindMode` for warm-up. `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnColorblindModeChanged)` declared before class (UHT ordering). `ApplyColorblindMode(NewMode)` — same-mode guard, then broadcast. Static `BlueprintPure GetElementColor(WorldContext, EVElementType)` dispatches to one of four static palette tables — allocation-free, safe for Blueprint Tick.

**Modified files:**
- `VGameConstants.h` — Phase 81 block: `LoreReaderWidgetZOrder` (45), `LoreReaderAutoAdvanceMinSeconds` (3.0f), `LoreReaderAutoAdvanceMaxSeconds` (30.0f), `DDAWipeThreshold` (3), `DDAEnemyATKReductionStep` (0.10f), `DDAEnemyATKReductionMax` (0.60f), `DDAPartyHPBonusStep` (0.10f), `DDAPartyHPBonusMax` (1.40f), `TempleSmallDonation` (100), `TempleMediumDonation` (500), `TempleLargeDonation` (1000), `LeyBeaconRestoreCost` (500), `FaeGroveContributionCost` (200), `FaeGroveTotalCost` (1000), `IntelReportCostZone` (200), `IntelReportCostArchon` (500), `IntelReportCostDossier` (800)
- `Items/VItemData.h` — Phase 81 Lore section: `bIsReadable (bool, EditCondition: ItemType==Lore)`, `ReadableTitle / ReadableAuthor / ReadableContent (FText, EditCondition: bIsReadable)`, `PageCount (int32, ClampMin=1, ClampMax=20, EditCondition: bIsReadable)`, `AdditionalPages (TArray<FText>, EditCondition: bIsReadable && PageCount>1)`. Cascading EditCondition chain hides all lore fields for non-readable items.

**No VTypes.h additions. No save data additions. No Build.cs changes.**

**VGameConstants.h additions (Phase 81):**
- `DDAWipeThreshold` (3) — first 2 wipes are skill-issue; DDA only activates on the 3rd
- `DDAEnemyATKReductionMax` (0.60f) — floor: ATK never drops below 60% even after many wipes
- `DDAPartyHPBonusMax` (1.40f) — ceiling: HP never exceeds 140% of WovenPath base (already 130%)
- `LoreReaderWidgetZOrder` (45) — sits between hotbar (30) and equipment (50)
- Gold sink amounts match Phase 81 spec verbatim

#### VDayNightVisualDriver — Sky Visual Pipeline

Blueprint sky sphere binds to `OnVisualStateChanged` once in BeginPlay and calls all 7 getters on receipt — no per-frame C++ polling. `GetNullriftDesaturation()` reads `VLeyLineSubsystem::GetZoneNullriftLevel(CurrentZoneID)` from `VZoneManager::GetCurrentZoneData()` — sky desaturates toward grey as Nullrift corruption worsens.

**Deviation:** `EVKingdom::None` does not exist in VTypes.h. `GetSunColor()` uses `EVKingdom::Selmyra` as the no-override sentinel. Blueprint should call `ClearKingdomColorOverride()` rather than setting None.

#### VGoldSinkSystem — GOLD_SPEND_PATTERN (5 steps, never deviate)
1. Null guard → SystemUnavailable
2. AlreadyCompleted check via VQuestManager flag → AlreadyCompleted
3. `CanAfford(Cost)` → InsufficientGold
4. `SpendGold(Cost)` + apply reward
5. Return `MakeSuccess(Cost)`

**API note:** `VQuestManager::SetFlag(FName, int32)` and `GetFlag(FName)` are the correct methods — no `SetDecisionFlag`/`GetDecisionFlag` exist (confirmed by grep).

#### VLoreItemReaderWidget — Timer Safety Pattern

`FTimerHandle AutoAdvanceTimerHandle` must be cleared in three places: `CloseReader()`, `CancelAutoAdvance()`, and `NativeDestruct()`. The `NativeDestruct` clear is critical — if Blueprint removes the widget while the timer is counting down, the UE5 timer manager will call `HandleAutoAdvanceTimer()` on a GC'd UObject, causing a crash.

#### VColorAccessibilitySystem — Four Palette Tables

Static palette methods are plain switch statements returning `FLinearColor` literals — zero allocation per call. The **None palette** matches Phase 64 `VNullShieldVisualComponent::GetElementColor()` for consistency. Colorblind palettes follow WCAG contrast principles:
- **Protanopia** (red-weak): Fire→#CC9900 amber, Earth→#784F00 dark gold, Shadow→#331899 blue-violet
- **Deuteranopia** (green-weak): Fire→#E88C1A, Water→#0D80CC cyan-blue, Earth→#997F1A gold-brown, Light→#FFE433
- **Tritanopia** (blue-yellow): Ice→#66CCCC cyan-green, Air→near-white, Light→#F07878 pink-red, Null→slightly darker grey

IMPORTANT — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnColorblindModeChanged, EVColorblindMode, NewMode)` must be declared BEFORE the `UCLASS()` macro. UHT processes delegate declarations first; placing it inside or after the class definition causes a compile error.

IMPORTANT — Blueprint setup for Phase 81:
1. VSettingsWidget: call `ApplyColorblindMode(NewMode)` after saving the colorblind setting. Bind `OnColorblindModeChanged` in all widgets that cache element `FLinearColor` (VAOEPreviewWidget, VNullShieldVisualComponent, VCombatAdvisoryWidget) to rebuild their color tables. Replace all hardcoded element `FLinearColor` with `UVColorAccessibilitySystem::GetElementColor(this, Element)`.
2. Battle manager: call `NotifyPartyWipe()` on full-party wipe, `NotifyCombatVictory()` on victory, `NotifyCombatStarted()` at encounter start. Multiply in `GetCurrentEnemyATKMultiplier()` / `GetCurrentPartyHPMultiplier()` inside VDamageCalculator and HP calculation paths — guarded by `IsDDAActive()`.
3. Sky sphere Blueprint: bind to `VDayNightVisualDriver::OnVisualStateChanged`. Call `SetKingdomColorOverride(Kingdom)` on zone transition.
4. Gold sinks: surface via inn NPC dialogue (RestoreLeyBeacon, DonateToTemple), Fae Grove location Blueprint (ContributeToGrove), Maren intel shop NPC (PurchaseIntelReport).
5. `BP_VLoreItemReaderWidget` (ZOrder 45): implement `OnReaderOpened` (animate parchment in), `OnPageTurned` (page-flip animation + content update), `OnReaderClosed` (animate out + RemoveFromParent). Wire page-forward/back inputs to `GoToNextPage()` / `GoToPreviousPage()`. For single-page notes, call `EnableAutoAdvance(DelaySeconds)` after open.

---

### Phase 82 — Combat Systems Completion

**New files:**
- `Source/VGame/Combat/VDownedStateSystem.h/.cpp` — `UObject` per encounter. Manages companion downed state (0 HP but not dead). `InitializeCombatants(Party, CombatLog)` / `Shutdown()`. `NotifyCharacterKnockedOut(Character)` — blocks protagonists (game over path) via `IsA<AVProtagonist>()`, companions enter `FVDownedEntry`. `TickDownedTimers(DeltaTime)` — uses `TArray<AVBaseCharacter*> ToKill` accumulator to avoid modifying `DownedEntries` mid-iteration. `ReviveCompanion(Character)` — removes from downed list, heals to `DownedReviveHPPercent` (20%). Three DYNAMIC_MULTICAST delegates: `FVOnCompanionDowned`, `FVOnCompanionRevived`, `FVOnPartyMemberDied` (fires when all 3 companions are downed — game over trigger). `CombatStates TMap<TWeakObjectPtr<AVBaseCharacter>, EVCharacterCombatState>` tracks per-character state.
- `Source/VGame/Combat/VEnemyFleeSystem.h/.cpp` — `UObject` per encounter. `CheckFleeAttempt(Enemy)` → `FVFleeResult`. Hard-blocked (returns `bFleeBlocked=true`) for boss encounters, `EnemyID == "enemy_veilbound_cultist"`, and `EnemyID.StartsWith("archon_")`. `GetFleeThresholdForEnemy` switch: S/A tier → blocked; F tier → 25%; E tier → 15%; D tier → 10%; fallback → blocked. `GetFleeChance = FleeBaseChance + (EnemySPD - PartySPD) / FleeSPDNormalizationDiv`, clamped [5%, 90%]. `CachedEnemyAvgSPD / CachedPartyAvgSPD` pre-computed at `InitializeCombat()` to avoid per-attempt stat scans. `FledEnemies TSet<TWeakObjectPtr<AVBaseCharacter>>` prevents double-processing. On flee success: partial loot via `FleeSuccessLootMultiplier` (0.50f) and XP via `FleeSuccessXPMultiplier` (0.25f).
- `Source/VGame/Combat/VEnvironmentalHazardSystem.h/.cpp` — `UObject` per encounter. `FVHazardZone` USTRUCT: ZoneID, HazardType, Radius (200 cm), Center, bIsActive. `NotifyTurnStarted(Character)` loops all active zones and applies effects via `ApplyHazardEffect()`. Proximity check: `FVector::DistSquaredXY(CharLoc, Zone.Center) <= FMath::Square(Zone.Radius)` — flat XY distance matches VNPCNavigationComponent arrival pattern. Seven hazard types: LeyWeb (30% Stun 1t), NullLabyrinth (always NullriftStack), ResonanceChamber (no damage — +25% bonus flag), FireTerrain (Burn 3t), IceTerrain (Slow 2t), NullriftPatch (50% NullriftStack), VoidCrack (5% MaxHP Null damage). `IsCharacterInResonanceChamber(Character)` — BlueprintPure; battle manager reads before damage calc. `FVOnHazardTriggered` DYNAMIC_MULTICAST delegate (AffectedCharacter, HazardType, bEffectApplied). `VoidCrackDamagePct = 0.05f` is a file-scope `static constexpr float` (not in VGameConstants — single-use value).
- `Source/VGame/Combat/VBossArenaSystem.h/.cpp` — `UGameInstanceSubsystem` (NOT UObject per encounter). Must be globally queryable by VZoneManager, VTraversalManager, and VEnemyDeathSystem without holding battle manager references. `SealArena(BossID, BossActor=nullptr)` — sets `bArenaSealed=true`, calls `VWaystoneSubsystem::SetFastTravelLocked(true)`, broadcasts `FVOnArenaSealed(BossID)`. `UnsealArena()` — clears flag, unlocks fast travel, broadcasts `FVOnArenaUnsealed(SealedBossID)`. `CanExitZone(bForced=false)` — returns false when sealed, unless `bForced=true` (emergency exit for crashes/soft-lock prevention). `Initialize()` binds to `VGameEventDispatcher::OnCombatEnded` to auto-unseal on victory. `Deinitialize()` force-unseals with a Warning log if still sealed.
- `Source/VGame/Combat/VCombatTextLog.h/.cpp` — `UObject` per encounter. Ring buffer: `TArray<FVCombatLogEntry> LogEntries` capped at `CombatLogMaxStoredEntries` (200), newest-first (`Insert(Entry, 0)` + `RemoveAt(Num-1)` if over cap). `AddEntry()` always resets `ScrollOffset = 0` on new push, then broadcasts `OnCombatLogUpdated`. `GetVisibleEntries()`: returns 8-entry window from `[ScrollOffset, ScrollOffset + CombatLogMaxVisibleEntries)`. `CanScrollUp()` = `(ScrollOffset + CombatLogMaxVisibleEntries) < LogEntries.Num()`. 12 Push methods covering damage (miss/critical/normal), healing, status, hazard, break, burst, flee, revive, death, turn marker, and custom text. All display strings via `NSLOCTEXT` for localization. `FVOnCombatLogUpdated` DYNAMIC_MULTICAST (no params).
- `Source/VGame/Combat/VEnemyDeathSystem.h/.cpp` — `UObject` per encounter. `KilledEnemies TSet<TWeakObjectPtr<AVBaseCharacter>>` guards against double-processing (e.g. multi-hit kills). `NotifyEnemyKilled(DeadEnemy, KillerID)` → `ResolveDeathType(Enemy)` → push log entry → `OnEnemyDied.Broadcast(Enemy, DeathType)`. `ResolveDeathType()`: checks `Cast<AVBossCharacter>` first — Archon bosses (`EnemyID.StartsWith("archon_")`) → `ArchonDestruction`; non-Archon bosses → read `EnemyData->DeathType`; then `Cast<AVEnemyCharacter>` → read `EnemyData->DeathType`; fallback `StandardPhysical`. `FVOnEnemyDied DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(DeadEnemy, DeathType)`.
- `Source/VGame/UI/VCombatLogWidget.h/.cpp` — Abstract `UUserWidget` (ZOrder `CombatLogWidgetZOrder`=32). Binds to `UVCombatTextLog::OnCombatLogUpdated` in `SetCombatLog()`. `NativeDestruct()` removes binding to prevent callbacks into GC'd widget. `RefreshDisplay(bool bScrollOnly)`: always fires `OnLogRefreshed(Entries, bCanScrollUp, bCanScrollDown)` BIE; fires `OnScrollIndicatorChanged(bCanScrollUp, bCanScrollDown)` BIE only when `bScrollOnly=true` (scroll events, not push events). `bLogBound` bool guards against double-binding and double-unbinding.

**Modified files:**
- `VTypes.h` — Phase 82 block: `EVCharacterCombatState` (4 values: Active/Downed/Dead/Fled), `EVHazardType` (7 values: LeyWeb/NullLabyrinth/ResonanceChamber/FireTerrain/IceTerrain/NullriftPatch/VoidCrack), `EVEnemyDeathType` (6 values: StandardPhysical/Dissolve/Shatter/Explode/Vanish/ArchonDestruction), `EVLogEntryType` (10 values: Damage/Healing/StatusApplied/StatusCleared/HazardEffect/ShieldBreak/BurstActivated/FleeAttempt/DeathEvent/TurnMarker)
- `VGameConstants.h` — Phase 82 block: `FleeThresholdF/E/D`, `FleeBaseChance`, `FleeSuccessLootMultiplier/XPMultiplier`, `FleeSPDNormalizationDiv`, `DownedReviveHPPercent`, `DownedCompanionReviveHP`, `CombatLogMaxVisibleEntries` (8), `CombatLogMaxStoredEntries` (200), `CombatLogWidgetZOrder` (32), `HazardLeyWebStunChance`, `HazardNullPatchStackChance`, `HazardResonanceDamageBonus`, `HazardBurnDurationTurns`, `HazardSlowDurationTurns`, `HazardStunDurationTurns`
- `AI/VEnemyData.h` — `EVEnemyDeathType DeathType = EVEnemyDeathType::StandardPhysical` UPROPERTY added (Category = "Combat|Death"); default value is StandardPhysical so existing enemy DataAssets require no changes

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 82):**
- `EVCharacterCombatState`: Active (fighting), Downed (at 0 HP, companion-only), Dead (permanently removed), Fled (successfully escaped)
- `EVHazardType`: 7 environmental hazard categories with different effect types; `ResonanceChamber` is flagged as beneficial (grants +25% damage bonus) rather than harmful
- `EVEnemyDeathType`: 6 typed death sequences; `ArchonDestruction` is reserved exclusively for Archon bosses detected by `EnemyID.StartsWith("archon_")`
- `EVLogEntryType`: 10 event categories mapped from push method calls; Blueprint uses to apply different text styling per type

**VGameConstants.h additions (Phase 82):**
- Flee system: `FleeThresholdF/E/D` (0.25/0.15/0.10) — HP% below which each enemy tier attempts flee; `FleeBaseChance` (0.60f) — base success rate before SPD delta; loot/XP multipliers (0.50/0.25) — partial rewards on flee
- Downed system: `DownedReviveHPPercent` (0.20f) — HP at which revived companion is restored; `DownedCompanionReviveHP` (0.25f) — companion revival via revive item
- Combat log: `CombatLogMaxVisibleEntries` (8) — window shown in widget; `CombatLogMaxStoredEntries` (200) — full ring buffer cap; `CombatLogWidgetZOrder` (32) — above hotbar (30), below quest tracker (35)
- Hazard effects: 6 constants matching the exact values used in `VEnvironmentalHazardSystem::ApplyHazardEffect()`

#### VDownedStateSystem — Protagonist Gate Pattern

`IsA<AVProtagonist>()` check runs before `IsA<AVCompanion>()`. When the protagonist reaches 0 HP, `NotifyCharacterKnockedOut()` fires `OnPartyMemberDied` immediately (no downed timer) and returns. This routes directly to the game-over path in the battle manager Blueprint without confusing the downed-state timer with the protagonist. The `AVProtagonist.h` header is NOT included in VDownedStateSystem.h — `IsA<>()` only requires the forward-declared type to be complete at the call site in .cpp (via the Characters/VProtagonist.h include there).

#### VEnemyFleeSystem — SPD Average Caching

`CachedEnemyAvgSPD` and `CachedPartyAvgSPD` are computed once in `InitializeCombat()` by summing `BaseStats.SPD` across all enemies/party and dividing. Per-attempt stat scanning would be expensive for large encounters with multi-target flee checks. The average never updates mid-encounter (dead characters are already excluded from the initial sum, and the flee system doesn't remove dead characters from its internal lists — only `FledEnemies` tracks successful flees).

#### VBossArenaSystem — Subsystem Choice

`UGameInstanceSubsystem` was chosen over `UObject` per encounter because VZoneManager's `CanZoneTransition()` and VTraversalManager's `StartTraversal()` must be able to query arena seal status without access to the battle manager actor. A per-encounter UObject would require the battle manager to expose itself globally or pass a reference into every zone/traversal call — creating tight coupling. The subsystem pattern avoids this entirely.

#### VCombatTextLog — Ring Buffer Indexing

`ScrollOffset = 0` always means "show the newest entries." Increasing ScrollOffset scrolls backward in time. `CanScrollUp()` = can see older entries (ScrollOffset + VisibleWindow < TotalStored); `CanScrollDown()` = can return to newer entries (ScrollOffset > 0). `AddEntry()` resets ScrollOffset to 0 on every push so new entries are always visible — the player never misses a combat event. `GetVisibleEntries()` uses `FMath::Clamp(ScrollOffset, 0, TotalEntries-1)` to handle the edge case where entries are removed while the player is scrolled back.

#### VCombatLogWidget — Two-Event Refresh Pattern

`RefreshDisplay(bool bScrollOnly)` always fires `OnLogRefreshed` (Blueprint rebuilds the full visible row list). When `bScrollOnly=true` (scroll button pressed), it additionally fires `OnScrollIndicatorChanged` so Blueprint can update just the arrow states without rebuilding rows. When `bScrollOnly=false` (new entry pushed), `OnScrollIndicatorChanged` is NOT fired — `OnLogRefreshed` already carries `bCanScrollUp/bCanScrollDown` flags and Blueprint should update arrows from those. This avoids duplicate Blueprint events on every push.

IMPORTANT — Blueprint setup for Phase 82:
1. Battle manager BeginPlay: create `UVDownedStateSystem`, `UVEnemyFleeSystem`, `UVEnvironmentalHazardSystem`, `UVCombatTextLog`, `UVEnemyDeathSystem` (all via `NewObject<>(this)`). Initialize each with the encounter's character arrays. Pass `CombatTextLog` to both `VDownedStateSystem` and `VEnemyDeathSystem`.
2. Per-turn enemy check: if `Enemy->GetHPPercent() < GetFleeThresholdForEnemy(Enemy)`, call `VEnemyFleeSystem::CheckFleeAttempt(Enemy)`.
3. Per-turn start: call `VEnvironmentalHazardSystem::NotifyTurnStarted(ActiveCharacter)`.
4. Per-turn downed tick: call `VDownedStateSystem::TickDownedTimers(DeltaTime)` or per-turn equivalent.
5. On enemy 0 HP: call `VEnemyDeathSystem::NotifyEnemyKilled(Enemy, KillerID)`. Bind `OnEnemyDied(Enemy, DeathType)` to dispatch death VFX: Standard→collapse, Dissolve→Riftborn shader, Shatter→ice particle, Explode→fire particle, Vanish→blink-out, ArchonDestruction→cinematic.
6. On companion 0 HP: call `VDownedStateSystem::NotifyCharacterKnockedOut(Companion)`.
7. VHUD: create `BP_VCombatLogWidget` (ZOrder 32); call `SetCombatLog(Log)`. Wire L1/LB (gamepad) or H key to scroll controls. Implement `OnLogRefreshed(Entries, bCanScrollUp, bCanScrollDown)` to rebuild the 8-slot visible row list. Implement `OnScrollIndicatorChanged` to toggle scroll arrow visibility.
8. `VBossArenaSystem` is a GameInstanceSubsystem — no creation needed. Call `SealArena(BossID)` at boss encounter start from Battle Manager. `VZoneManager::CanZoneTransition()` and `VTraversalManager::StartTraversal()` should call `GI->GetSubsystem<UVBossArenaSystem>()->CanExitZone()` before proceeding.
9. Combat end: call `Shutdown()` on all per-encounter UObjects; call `ClearCombatLog()` on VCombatLogWidget before destroying the log.

---

### Phase 83 — Companion Exploration Abilities, Post-Boss World State, Elemental Terrain & NPC Schedule Exceptions

**New files:**
- `Source/VGame/Companions/VCompanionAbilityData.h` — header-only `UDataAsset`. Fields: `AbilityID`, `CompanionID`, `ExplorationTrigger (EVExplorationTrigger)`, `ProximityRangeBase/Bond`, `RequiredApprovalTier`, `RequiredQuestFlag`, `AbilityDescription (FText)`. One DataAsset per companion: `DA_CompanionAbility_<CompanionID>`. No ForcedPosition or ForceDialogue on this asset — runtime positioning handled by VCompanionExplorationAbility.
- `Source/VGame/Companions/VCompanionExplorationAbility.h/.cpp` — `UActorComponent` attached to each `AVCompanion`. Manages ONE ability (reads from `AbilityDataAsset`). Tick disabled at construction; enabled only during active zone with valid data asset. `TickComponent` checks proximity (OnProximity), while Passive abilities fire via `NotifyZoneEntered()`. `OnInteract` abilities bound to companion's own `IVInteractable::Interact_Implementation`. Three-gate eligibility: (1) `VCompanionManager::IsCompanionActive(CompanionID)`, (2) `VApprovalSystem::IsAtLeastTier(CompanionID, RequiredApprovalTier)`, (3) `RequiredQuestFlag` check. Per-ability cooldown tracked in `LastFiredTime`. Global cooldown tracked via `VGameEventDispatcher` field `LastCompanionAbilityFiredTime`. `OnAbilityTriggered` DYNAMIC_MULTICAST delegate → Blueprint handles portrait indicator, minimap mark, audio.
- `Source/VGame/World/VPostBossWorldState.h/.cpp` — `UGameInstanceSubsystem`. Binds to `VGameEventDispatcher::OnAnchorDestroyed` in `Initialize()`. `HandleAnchorDestroyed(FName AnchorID)` maps AnchorID → `EVKingdom` → `FVZoneWorldStateTransform` (struct with NPC exception set, ambient override, lore unlock, approval delta). `ApplyZoneTransform(Kingdom, Transform)` calls: `VNPCScheduleExceptionSystem::ApplyExceptionSet(...)` to reposition NPCs (celebration/grief positions), `VApprovalSystem::ModifyApproval(...)` for companion reactions, `VGameEventDispatcher::BroadcastZoneTransitioned(...)` to trigger ambient/music refresh. `GetZoneTransformForKingdom(EVKingdom)` — BlueprintPure for quest/dialogue flag checks. `OnZoneWorldStateChanged` DYNAMIC_MULTICAST delegate broadcasts `(EVKingdom, bIsPostBoss)` — Blueprint wires minimap atmosphere badge and campfire dialogue unlocks.
- `Source/VGame/World/VElementalTerrainSystem.h/.cpp` — `UGameInstanceSubsystem`. Binds to `VZoneManager::OnZoneTransitioned` in `Initialize()`. `HandleZoneTransitioned(NewZone)` reads `UVZoneData::TerrainModifiers` and caches `TArray<EVTerrainModifierType> ActiveModifiers`. `NotifyTurnStarted(Character)` — called by battle manager each turn start; iterates `ActiveModifiers` and applies per-type passive effects (FireZone: 15% Burn, NullZone: stack every 3 turns via `NullZoneTurnCounter++`, IceZone: extra movement cost flag). `GetActiveModifiers()` — BlueprintPure for pre-battle advisory display. `HasModifier(EVTerrainModifierType)` — BlueprintPure for quick checks. `FVOnTerrainModifierChanged DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam` fires on zone change — Blueprint updates combat zone banner.
- `Source/VGame/World/VExamineData.h` — header-only `UDataAsset`. Fields: `ExamineID (FName)`, `Title / BodyText / CompanionCommentText (FText)`, `CommentingCompanionID (FName, NAME_None = no companion)`, `RequiredApprovalTier`, `RequiredQuestFlag`, `bUnlocksCodexEntry`, `LinkedCodexEntryID`. Create `DA_Examine_<ExamineID>` for lore-tagged world objects.
- `Source/VGame/World/VExamineSystem.h/.cpp` — `AActor + IVInteractable`. `AVExamineInteractable` placed in levels. `ExamineDataAsset (UVExamineData*)` assigned per-instance. `Interact_Implementation(PC)` — eligibility: data asset non-null, `CanInteract_Implementation` true; resolves companion comment gate (approval + active party); fires `OnExamineOpened(Title, BodyText, bHasCompanionComment, CommentText, CommentingCompanionID)` BIE; if `bUnlocksCodexEntry`: calls `VCodexManager::UnlockEntry(LinkedCodexEntryID)`; starts `ExamineAutoDismissSeconds` (5.0s) auto-dismiss timer. `GetInteractPromptText_Implementation()` — returns "Examine" (or "Examine [Title]" if title is short). `OnExamineOpened / OnExamineDismissed` BlueprintImplementableEvents — Blueprint shows examine popup widget.

**Modified files:**
- `VTypes.h` — Phase 83 block: `EVExplorationTrigger` (3 values: Passive/OnProximity/OnInteract), `EVTerrainModifierType` (8 values: None/FireZone/IceZone/NullZone/WaterZone/EarthZone/LightZone/ShadowZone), `EVScheduleExceptionType` (4 values: HideNPC/ForceLocation/ForceDialogue/AddNPC)
- `VGameConstants.h` — Phase 83 block: `CassinVeilboundDetectionRange` (2000 cm), `CassinVeilboundDetectionRangeBond` (3500 cm), `KethHiddenEncounterRange` (3000 cm), `KethHiddenEncounterRangeBond` (5000 cm), `TalvaraSanctumDetectionRange` (4000 cm), `TerrainFireBurnChance` (0.15f), `TerrainNullZoneStackIntervalTurns` (3), `TerrainIceZoneExtraMovementCost` (1), `ExamineAutoDismissSeconds` (5.0f), `CompanionAbilityDefaultCooldownSeconds` (30.0f), `CompanionAbilityGlobalCooldownSeconds` (10.0f)
- `World/VZoneData.h` — Phase 83 section: `TArray<EVTerrainModifierType> TerrainModifiers` UPROPERTY added (Category = "Zone|Terrain (Phase 83)")
- `NPC/VNPCScheduleExecutor.cpp` — Phase 83: added `#include "VNPCScheduleExceptionSystem.h"`; added exception pre-check in `DispatchScheduleToNPC` (after `Data` null guard, before `ApplyNightVisibility`): queries `UVNPCScheduleExceptionSystem::IsNPCHidden(Data->NPCID)`; if true, calls `ApplyNightVisibility(NPC, true)` and returns early. Uses `Data->NPCID` — no `GetNPCID()` method exists on `AVNPCCharacter`.

**New NPC subsystem:**
- `Source/VGame/NPC/VNPCScheduleExceptionSystem.h/.cpp` — `UGameInstanceSubsystem`. Registry of named exception sets keyed by `FName ExceptionSetID`. `TMap<FName, TArray<FVScheduleException>> ActiveExceptions` — private, no external mutation except via API. `FVScheduleException` USTRUCT: `NPCID`, `ExceptionType (EVScheduleExceptionType)`, `ForcedPosition`, `ForcedDialogueID`, `DurationSeconds (0 = manual removal only)`. Three query methods: `IsExceptionSetActive()`, `GetExceptionsForNPC(NPCID)`, `IsNPCHidden(NPCID)` — last one is the hot path called by VNPCScheduleExecutor. Two mutation methods: `ApplyExceptionSet(ExceptionSetID, ZoneID, Exceptions)` (idempotent re-apply, broadcasts `OnExceptionApplied`), `ClearExceptionSet(ExceptionSetID)` (broadcasts `OnExceptionCleared`). Exception state is NOT saved — re-applied by VPostBossWorldState and quest systems on load.

**VTypes.h additions (Phase 83):**
- `EVExplorationTrigger` — `Passive` (tick-driven, always active), `OnProximity` (fires once on range-enter, resets on exit), `OnInteract` (player presses Interact near tagged actor)
- `EVTerrainModifierType` — multiple values can coexist in one zone's `TerrainModifiers` array; `None` is the zero-value sentinel
- `EVScheduleExceptionType` — C++ only auto-processes `HideNPC`; `ForceLocation/ForceDialogue/AddNPC` are delegated to Blueprint via `OnExceptionApplied` delegate because they require actor references (nav component, dialogue manager) unsafe to hold across zone transitions

**VGameConstants.h additions (Phase 83):**
- Detection ranges are in cm with `≈ meters` annotation so designers understand scale ("20 units" in spec = 20m = 2000 cm)
- `TerrainNullZoneStackIntervalTurns` (3) — NullriftStack fires every 3rd turn in a NullZone, not every turn; prevents trivially unavoidable corruption accumulation
- `ExamineAutoDismissSeconds` (5.0f) — examine popup closes automatically; player can close early via Interact

#### VNPCScheduleExceptionSystem — Layering Architecture

IMPORTANT — C++ handles **only** `HideNPC`. This is intentional: `HideNPC` requires only `SetActorHiddenInGame + SetActorEnableCollision` which C++ can safely call on any `AVNPCCharacter` without actor reference lifecycle risk. `ForceLocation` requires `UVNPCNavigationComponent`, `ForceDialogue` requires `VDialogueManager`, `AddNPC` requires a character class and spawn point — all of these reference live actor systems that may not be valid across zone transitions. Blueprint binds `OnExceptionApplied` and handles these three types with the full actor context available.

IMPORTANT — Exception state is transient (not saved). `VPostBossWorldState::HandleAnchorDestroyed` re-applies exception sets when the subsystem initializes from a loaded save. Quest systems that use exceptions must re-apply them the same way. This keeps `UVNPCScheduleExceptionSystem` stateless and avoids save-version complexity.

IMPORTANT — NPC identifier path: `VNPCScheduleExecutor::DispatchScheduleToNPC` uses `Data->NPCID` (from `NPC->NPCDataAsset`), NOT a hypothetical `NPC->GetNPCID()` — that method does not exist on `AVNPCCharacter`. The null-guard for `Data` already exists before the exception check, so `Data->NPCID` is always safe at that call site.

#### VCompanionExplorationAbility — Tick Discipline

`PrimaryComponentTick.bStartWithTickEnabled = false`. Tick is enabled only when `InitializeForZone(ZoneData)` is called with a valid data asset, and disabled again in `Deinitialize()`. This mirrors the `VUnderwaterMovementComponent` pattern — zero per-frame overhead for companions not in exploration zones. `OnProximity` abilities check distance every tick; `Passive` abilities fire once on `NotifyZoneEntered()` via the eligibility gate.

#### VPostBossWorldState — One Subsystem Per Archon

`HandleAnchorDestroyed` maps `AnchorID FName` (e.g. `"anchor_selmyra"`) → `EVKingdom` via a switch. Each of the 9 kingdoms gets a `FVZoneWorldStateTransform` struct specifying which NPC exception set to apply, which approval values to adjust, and which lore entries to unlock. The mapping is hardcoded in .cpp — no DataAsset needed since Archon anchor IDs are fixed by GDD § 7 and will not change at runtime.

IMPORTANT — Blueprint setup for Phase 83:
1. Create `DA_CompanionAbility_<CompanionID>` DataAssets for Cassin (Veilbound detection, OnProximity), Keth (hidden encounter detection, OnProximity), Sylara (grove attunement, Passive), Voss (Durmghal passage/ore, OnInteract), Talvara (Null Sanctum detection, OnProximity). Attach `BP_VCompanionExplorationAbility` components to each `BP_VCompanion_*` class; assign ability DataAsset in component defaults.
2. Bind `VCompanionExplorationAbility::OnAbilityTriggered` → show companion portrait indicator; for Keth, also add minimap marker via `VMapRevealManager`.
3. `VPostBossWorldState` is a GameInstanceSubsystem — no Blueprint creation needed. Bind `OnZoneWorldStateChanged` → update minimap zone atmosphere badge + unlock campfire dialogue scenes.
4. Battle manager: call `VElementalTerrainSystem::NotifyTurnStarted(ActiveCharacter)` at turn start. Read `GetActiveModifiers()` in the pre-battle advisory panel to warn player of terrain effects.
5. Place `BP_VExamineInteractable` actors in levels. Assign `DA_Examine_<ID>` DataAssets per instance. Implement `OnExamineOpened` BIE to show examine popup widget (ZOrder above HUD, below tutorial at 145). Wire player Interact binding to `VInteractionComponent` as normal — examine interactables implement `IVInteractable` directly.
6. `VNPCScheduleExceptionSystem` is a GameInstanceSubsystem — no Blueprint creation needed. Blueprint quest scripts call `ApplyExceptionSet(SetID, ZoneID, Exceptions)` for scripted events. `VPostBossWorldState` calls it automatically on anchor destruction. Bind `OnExceptionApplied` for `ForceLocation/ForceDialogue/AddNPC` handling in the zone Level Blueprint.

---

