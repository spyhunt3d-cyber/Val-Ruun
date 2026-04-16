# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**Phase archives (read only when modifying a finalized system):**
- Phases 1–10: `docs/claude-phases-archive-1-10.md` — foundation, combat math, world subsystems, save, UI base, input
- Phases 11–25: `docs/claude-phases-archive-11-25.md` — game flow, enemy AI, dialogue, audio, pets, XP, camera, interaction, party swap, minimap, achievements, bestiary, memory stones, codex, spawn
- Phases 26–40: `docs/claude-phases-archive-26-40.md` — NPC system, loot, shops, currency, rewards screens, character creation, formation, skill menus, chain reactions, skill states, zones, dungeons, map reveal, Null Anchors, Cascade finale
- Phases 40-83: `docs/claude-phases-archive-41-83.md` - various

**How to add a new phase:** Copy the template below and append it before the
closing comment at the bottom. Then update CLAUDE.md in two places:
  1. "Current Build Status" — update the phases complete line + file count
  2. "DO NOT RECREATE" — add new file paths

**Archive rule:** Every 15 completed phases, move the oldest 15 phase entries from this
file into a new `docs/claude-phases-archive-<X>-<Y>.md`, update both archive lists above,
and update the CLAUDE.md archive reference block.

---

### Phase 84 — Quest Journal, Narrative Log, Buyback, Stack Limits, Key Item Protection & Loot Comparison

- `UVStackLimitData` (VItems/VStackLimitData.h) — UDataAsset defining per-item-type stack caps; referenced by VInventoryProtectionSystem
- `UVInventoryProtectionSystem` (UActorComponent) — enforces stack limits and key item lock; AddItem in VInventoryComponent delegates through this component before committing
- `UVShopBuybackSystem` (UGameInstanceSubsystem) — FIFO ring of up to 10 sold items; `RecordSale`, `GetBuybackList`, `BuyBack`; persisted as `BuybackDataBlob` (TArray<uint8>) on FVProtagonistSaveData to avoid circular includes with VShopBuybackSystem.h
- `UVQuestJournalWidget` (UUserWidget, Abstract) — main quest journal screen; tabs (Active/Completed/Guild), sort/filter, per-entry selection; fires BIEs `OnJournalOpened`, `OnTabChanged`, `OnQuestEntrySelected`, `OnFilteredListReady`
- `UVQuestJournalEntryWidget` (UUserWidget, Abstract) — one row in the journal list; initialized via `InitEntry(FVQuestJournalEntry, bool bTracked)`; fires `OnEntryClicked(FName)`
- `UVNarrativeChoicesLogWidget` (UUserWidget, Abstract) — pause-menu choices log; reads 6 static decision flags from VQuestManager and True Ending item from VInventoryComponent; all flag names and chapter indices stored in anonymous-namespace static array
- `UVCompanionQuickStatusWidget` (UUserWidget, Abstract) — party status bar in pause menu; `RefreshStatus()` uses TActorIterator<AVCompanion> to resolve FName IDs to actors; binds to VGameEventDispatcher OnCombatEnded + OnLevelUp
- `UVLootComparisonWidget` (UUserWidget, Abstract) — hover stat delta panel; 0.3 s FTimerHandle delay; `TWeakObjectPtr` for non-owned weapon/item/equip refs; `BuildWeaponComparisonRows` + `MakeComparisonRow`; uses `FVStatComparisonRow` from VEquipmentWidget.h
- `UVGuildQuestTimerWidget` (UUserWidget, Abstract) — countdown timer inside quest journal rows; repeating FTimerHandle at QuestExpiryCheckIntervalSeconds (360 s); expiry = `SetFlag({questid}_expired, 1)` + `ForceCompleteQuest` (VQuestManager has no FailQuest)
- **VTypes.h additions:** `EVQuestJournalTab` (Active, Completed, Guild), `EVQuestSortFilter` (Default, ByTier, GuildOnly, MainQuestOnly)
- **VGameConstants.h additions (Phase 84 block):** InventoryDefaultStackLimit, InventoryKeyItemStackLimit, InventoryMaxGoldStack, BuybackListMaxSize, LootComparisonHoverDelaySeconds, QuestExpiryCheckIntervalSeconds, GuildQuestTimerWarnSeconds, GuildQuestTimerCriticalSeconds, CompanionQuickStatusWidgetZOrder, LootComparisonWidgetZOrder, GuildQuestTimerWidgetZOrder, QuestJournalWidgetZOrder, NarrativeChoicesLogWidgetZOrder
- **Save data:** `BuybackDataBlob TArray<uint8>` added to FVProtagonistSaveData (byte blob avoids circular header dependency)
- IMPORTANT — `VQuestManager::GetEquippedWeapon` slot uses `EVEquipmentSlot::PrimaryWeapon`; `GetAllCompletedQuestIDs()` (not `GetCompletedQuestIDs()`); `VQuestData::Tier` (not `QuestTier`); `ObjectiveDescriptions` is `TArray<FText>` (parallel array, not TMap)
- IMPORTANT — Quest expiry uses `ForceCompleteQuest` + `SetFlag({id}_expired, 1)` — never a non-existent `FailQuest()`

---

### Phase 85 — Follow Formation, Loot Despawn, Puzzle Hints, Cutscene Gallery, Sound Test, Post-Game Stats & Colorblind Test

- `UVCompanionFollowFormation` (UActorComponent) — companion formation following for Exploration mode; `PrimaryComponentTick.bCanEverTick = false`; parent AVCompanion calls `TickFollow(DeltaTime)` directly; slot 0 = right, slot 1 = left in Loose; single-file stacks behind; auto-switches to SingleFile on DetectNarrowCorridor() via `UNavigationSystemV1::ProjectPointToNavigation`; emergency teleport after FollowFormationTeleportSeconds (3 s) of NavMesh failure; `FVOnFormationTypeChanged` delegate fires on formation change
- `UVLootDespawnSystem` (UGameInstanceSubsystem) — time-based loot pickup cleanup; standard loot 300 s, gold-only 60 s, key items never; zone transition clears all via `OnZoneTransitioned`; TMap<TWeakObjectPtr<AVLootPickupActor>, FTimerHandle> with lambda capture (never raw pointer); `EVLootDespawnReason` (TimerExpired, ZoneExited, Collected, ForceCleared)
- `UVPuzzleHintSystem` (UGameInstanceSubsystem) — opt-in puzzle hints; single repeating 30 s timer ticks all active puzzles; tiers gate L2 on L1 delivered, L3 on L2; Nullborn returns FLT_MAX from GetThresholdForLevel (hints never fire); WovenPath = 180/420/720 s, Unveiled = 300/600/900 s; hint state is transient (not saved); two delegates: `FVOnPuzzleHintAvailable` (offer) + `FVOnPuzzleHintDelivered` (text)
- `UVCutsceneGalleryWidget` (UUserWidget, Abstract) — pause-menu cutscene gallery; queries `VCinematicManager::GetAllScenes()`; unlock checked via `VQuestManager::GetFlag("scene_{SceneID}_seen")`; `EVGalleryCategory` filter tabs (StoryMoments, CompanionScenes, ArchonEncounters, MemoryStones, Endings); binds to `VCinematicManager::OnCinematicFinished` to restore itself after playback
- `UVSoundTestWidget` (UUserWidget, Abstract) — sound test screen; static `UnlockTrack(World, TrackID, ZoneID)` called by VMusicCrossfadeManager to record first-heard; unlock state in `FVSoundTestSaveData` on FVProtagonistSaveData; `StopTrack()` restores world music via `PreviewPreviousTrackID`; NativeDestruct calls StopTrack() so music is never lost on widget close
- `UVPostGameStatsWidget` (UUserWidget, Abstract) — lifetime stats screen post-credits; reads `FVPostGameStatsData` from FVProtagonistSaveData; 5 sections: Combat, Economy, Guild, World, Story; `MakeRow` + `MakeNamedRow` factory helpers; `GetFormattedPlayTime()` formats MinutesPlayed as "Xh Ym"; `IsNewGamePlus()` queries VNewGamePlusManager
- `UVColorblindTestWidget` (UUserWidget, Abstract) — accessibility colorblind preview; calls `GetElementColorForMode(Element, Mode)` (NOT ApplyColorblindMode) to preview palettes without changing settings; flat TArray swatch grid (4 modes × 8 elements); `ApplyPreviewMode()` is the ONLY function that commits the change
- **VColorAccessibilitySystem additions:** `GetElementColorForMode(EVElementType, EVColorblindMode)` static BlueprintPure overload — dispatches to existing private palette statics without WorldContext requirement; used by VColorblindTestWidget for side-by-side preview
- **VTypes.h additions (Phase 85):** `EVFormationType` (Loose, VFormation [reserved, behaves as Loose], SingleFile), `EVGalleryCategory` (StoryMoments, CompanionScenes, ArchonEncounters, MemoryStones, Endings), `EVLootDespawnReason` (TimerExpired, ZoneExited, Collected, ForceCleared)
- **VGameConstants.h additions (Phase 85):** FollowFormation* offset constants, FollowFormationFollowLagSeconds (0.3), FollowFormationTeleportSeconds (3.0), FollowFormationNavNarrowThreshold (250.0), FollowFormationArrivalTolerance (60.0); LootDespawnTimeDefault (300.0), LootDespawnTimeGold (60.0), LootDespawnFadeSeconds (0.5); PuzzleHintTickInterval (30.0), PuzzleHintWoven_L1/L2/L3 (180/420/720), PuzzleHintUnveiled_L1/L2/L3 (300/600/900); Z-orders: CutsceneGalleryWidgetZOrder (60), SoundTestWidgetZOrder (60), PostGameStatsWidgetZOrder (60), ColorblindTestWidgetZOrder (70)
- **VValdruunSaveGame.h additions (Phase 85):** `FVSoundTestSaveData` (UnlockedTrackIDs TArray<FName>, TrackFirstHeardZone TMap<FName,FName>), `FVPostGameStatsData` (combat/economy/guild/world/story int32 counters + MostKilledEnemyID FName); both added to FVProtagonistSaveData — structs must be defined BEFORE FVProtagonistSaveData in the header
- IMPORTANT — `UVLootDespawnSystem::IsKeyItemPickup` uses `ItemType == EVItemType::KeyItem` (NOT a `bIsKeyItem` field on VItemData)
- IMPORTANT — `UVColorblindTestWidget` calls `GetElementColorForMode()` for preview; only `ApplyPreviewMode()` calls `ApplyColorblindMode()` — never call ApplyColorblindMode for preview as it broadcasts OnColorblindModeChanged and refreshes all live widgets
- IMPORTANT — `UVPuzzleHintSystem` hint state is intentionally transient — NOT saved. Loading a save inside a puzzle resets the hint timer (fresh attempt design rule)
- IMPORTANT — `UVCompanionFollowFormation::DetectNarrowCorridor` projects ±(NavNarrowThreshold * 0.5f) from protagonist position; returns true if EITHER side fails to project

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

