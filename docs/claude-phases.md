# Val'Ruun — Completed Phase Reference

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

### Phase 86 — VBattleManager: ATB Combat Orchestrator

- `UVBattleManager` (UGameInstanceSubsystem, Combat/VBattleManager.h/.cpp) — the missing ATB conductor; bridges VEncounterManager → VCombatComponent → all combat subsystems; persists across level loads; zero-tick event-driven design
- `FVCombatInitParams` (Combat/VBattleManagerData.h) — USTRUCT bundling encounter params: `UVEncounterData*`, `FVector BattleCenter`, `float AmbushChance`, `bool bIsBossEncounter`
- **Core lifecycle:** `Initialize()` caches 5 subsystems, creates MomentumGauge + ChainSystem + InterruptSystem via `NewObject<>(this)`, binds to `VEncounterManager::OnEncounterInitiated` and `VChainReactionSystem::OnChainReactionDetected`
- **InitiateCombat():** Collects protagonst via TActorIterator<AVProtagonist>, companions via VCompanionManager::IsInActiveParty(), enemies via "CombatEnemy" actor tag; calls SetTurnQueue/SortTurnQueueBySPD on canonical VCombatComponent; distributes MomentumGauge ref to all combatants; binds OnTurnEnded on each
- **Turn loop (event-driven, no Tick):** BeginNextTurn → VCombatComponent::BeginTurn → OnTurnEnded fires → HandleTurnEnded → ChainCheckTimerHandle (0.15 s) → OnChainCheckDelayElapsed → StatusTickTimerHandle (0.10 s) → OnStatusTickDelayElapsed → TickEndOfTurnEffects → CheckCombatEnd → (loop or Victory/Defeat)
- **End condition:** alive enemies == 0 → Victory (VLootManager::GenerateEncounterRewards + VExperienceManager::GrantCombatXP); alive party == 0 → Defeat (VGameFlowManager GameOver path)
- **Delegates:** `FVOnBattleStateChanged`, `FVOnTurnQueueUpdated`, `FVOnTurnStarted`, `FVOnChainFiredInBattle` — all BlueprintAssignable; VHUD Blueprint calls VTurnOrderWidget::InitializeForBattle() via OnTurnQueueUpdated (no C++ widget changes needed)
- **VTypes.h addition (Phase 86):** `EVBattleState` — Idle, Initializing, AwaitingInput, ResolvingAction, CheckingChains, ApplyingEffects, CheckingEndCondition, Victory, Defeat
- **VGameConstants.h addition (Phase 86):** `BattleManagerMaxCombatants` (16), `BattleManagerChainCheckDelay` (0.15f), `BattleManagerStatusTickDelay` (0.10f)
- **VValdruunGameState:** Added `GetBattleManager()` BlueprintPure convenience accessor — routes to `GetGameInstance()->GetSubsystem<UVBattleManager>()` so in-level actors never need to navigate up themselves
- IMPORTANT — Enemy identification during AllCombatants collection uses `Actor->ActorHasTag("CombatEnemy")` — all spawned enemy characters must have this tag set at spawn time (VSpawnVolume responsibility)
- IMPORTANT — MomentumGauge, ChainReactionSystem, and TurnInterruptSystem are all owned by the subsystem via `NewObject<>(this)` — they are NOT UGameInstanceSubsystems themselves; GC lifetime is tied to VBattleManager
- IMPORTANT — `CanonicalCombatComponent` is the first combatant's VCombatComponent; VTurnInterruptSystem must be initialized with this same component (it stores the TurnQueue reference internally)
- IMPORTANT — `ClearCombatState()` unbinds OnTurnEnded from every combatant to prevent stale delegate calls after combat ends; always call this on both Victory and Defeat paths

---

### Phase 87 — Black Market Shop Wiring

- **`UVShopkeeperComponent`** (NPC/VShopkeeperComponent.h/.cpp) — extended with Black Market inventory tier; no new files created
- **New UPROPERTY `BlackMarketStockIDs`** (`TArray<FName>`, EditAnywhere) — editor-assigned item IDs visible only to BlackMark operatives; empty by default on all non-Black-Market shopkeepers
- **New private `CachedRankManager`** (`TObjectPtr<UVUnveiledRankManager>`) — cached in `BeginPlay()` alongside the existing `CachedCityStanding` pattern; null-safe in all paths
- **`GetFilteredInventory()` extended** — after the Revered/SecretStockIDs check, appends `BlackMarketStockIDs` when `CachedRankManager->GetCurrentRank() == EVUnveiledRank::BlackMark`; guard on `BlackMarketStockIDs.Num() > 0` makes this a no-op for all standard shops
- **No `EVShopFailReason` enum created** — the existing false + UE_LOG pattern is correct; Blueprint reads only what's in filtered inventory, so Black Market items simply don't appear for non-qualifying players
- **`EVUnveiledRank::BlackMark`** defined in `VUnveiledRankDisplayData.h` (included transitively via `VUnveiledRankManager.h`)
- **Architecture note:** Black Market gate is guild rank (`EVUnveiledRank`), NOT city standing (`EVStandingLevel`). These are orthogonal — a BlackMark operative in a Neutral city still sees Black Market stock. A Revered player without BlackMark does NOT.
- IMPORTANT — `BlackMarketStockIDs` defaults to empty; `GetFilteredInventory()` guards on `Num() > 0` so standard shops have zero overhead from Phase 87 code
- IMPORTANT — Include `VUnveiledRankManager.h` in the .cpp (not the .h); forward declare `UVUnveiledRankManager` in the .h to keep the header lightweight

---

### Phase 88 — QA Polish Pass (GDD Part 14 Verification)

**No code changes made** — all three C++ gaps were verified correct upon inspection.

- **Gap A — Pause/Unpause Subsystem Sync (GDD Item 19):** `VWeatherSystem` is a pure data store (`TMap<FName, EVWeatherType>`) with no timers or Tick — inherently pause-safe. `VSpawnManager` and `VSpawnVolume` are entirely event-driven via `HandleFlowStateChanged` and `HandleChapterTransition` delegates — no `FTimerHandle`, no delta-time accumulators. `VTimeSubsystem` was already confirmed ref-counted. All three pass the GDD requirement.
- **Gap B — Voryn Copy-Skill Session vs. Lifetime (GDD Item 12):** The "copy-skill" is `VSkillEffectExecutor::ActivatePerfectMirror()` (Mirrorclad class ability). It reads `LastAttacker`'s currently equipped `UVSkillNode` slots from the live actor — inherently session-scoped (live actor refs cannot persist across saves). `VSkillStateTracker` tracks only per-battle cooldown state, reset by `ResetForNewBattle()`. `VSkillNode.h` has no lifetime usage counter. No persistent usage data exists anywhere. GDD requirement already satisfied.
- **Gap C — Waystone Restore Timing (GDD Item 17):** `VInnInteractable::ConfirmRest()` step 4 calls `VWaystoneSubsystem::RestoreCharges()` — triggered on rest confirmation, not on inn entry. Already correct.
- IMPORTANT — Mirrorclad's Perfect Mirror reads the last attacker's **currently equipped skill slots**, not a historical usage list; this is the intended session-scoped behavior per GDD
- IMPORTANT — `VWeatherSystem` and `VSpawnManager` are `UGameInstanceSubsystem` objects (not world-bound Actors), so world-pause doesn't affect them — but neither has timers to pause anyway; they're pure reactive event handlers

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

