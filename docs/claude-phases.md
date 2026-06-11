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

### Phase 89 — Dialogue Flesh-Out (Ambient Banks, Boss Dialogue, Scripts, Wiring)

**Sub-Phase 89A — Ambient Dialogue Bank System**
- `UVAmbientDialogueBank` (Dialogue/VAmbientDialogueBank.h) — UDataAsset; holds a pool of `FVAmbientLine` entries (LineText, VoiceLineID, RequiredFlag, RequiredFlagMinValue, ExcludeAfterFlag, Weight, CooldownSeconds); one asset shared across all NPCs of the same archetype+kingdom
- `UVAmbientDialogueBankComponent` (Dialogue/VAmbientDialogueBankComponent.h/.cpp) — UActorComponent; per-NPC-instance cooldown tracking (`TMap<int32, float> LineLastPlayedTime`); `TryGetLine(FText&, FName&)` runs weighted-random selection after quest flag + cooldown eligibility filter; `MarkLinePlayed()` updates the map; PrimaryComponentTick.bCanEverTick = false
- `VNPCData.h` — Added `TObjectPtr<UVAmbientDialogueBank> AmbientDialogueBank` UPROPERTY after LowStandingDialogue; forward declares `UVAmbientDialogueBank`
- `VNPCInteractable.h/.cpp` — Added `AmbientDialogueBankAsset` and `AmbientSpeakerID` UPROPERTYs; `Interact_Implementation()` checks ambient path FIRST (before `!DialogueAsset` guard): lazily creates `UVAmbientDialogueBankComponent`, calls `TryGetLine()`, broadcasts via `VBanterManager::TriggerAmbientLine()`; falls through to full dialogue tree if no ambient line is available
- `VBanterManager.h/.cpp` — Added `TriggerAmbientLine(FVBanterLine Line)` BlueprintCallable; fires immediately if no banter active (broadcasts `OnBanterLineReady`); discards if banter active (ambient lines are lowest priority; can't store `FVBanterLine` in the `UVBanterData*` queue)
- **VGameConstants.h addition (Phase 89A):** `AmbientLineDefaultCooldownSeconds = 60.0f` (used when `UVAmbientDialogueBank::CooldownSeconds` is not set); constant is in `ValdruunConstants::` namespace

**Sub-Phase 89B — Boss Dialogue Trigger System**
- `FVBossDialogueLine` (Dialogue/VBossDialogueData.h) — USTRUCT; LineText, VoiceLineID, RequiredFlagName, RequiredFlagMinValue, ExcludesIfFlagName, bIsOneShot (default true)
- `FVBossPhaseLineSet` (Dialogue/VBossDialogueData.h) — USTRUCT wrapper around `TArray<FVBossDialogueLine>` to support `TArray<TArray<T>>` pattern in UPROPERTY
- `UVBossDialogueData` (Dialogue/VBossDialogueData.h) — UDataAsset; BossID, OpeningLines, PhaseTransitionLines (`TArray<FVBossPhaseLineSet>`, index 0 = entering Phase 2), DefeatLines, TrueEndingDefeatLines
- `UVBossDialogueComponent` (Dialogue/VBossDialogueComponent.h/.cpp) — UActorComponent; `TSet<FName> PlayedLineKeys` for one-shot session tracking; `TryPlayOpeningLine()`, `TryPlayPhaseTransitionLine(int32 NewPhaseIndex)`, `TryPlayDefeatLine(bool bTrueEndingEligible)`; `TryFireFromArray()` scans array, picks first eligible+unplayed line; `IsLineEligible()` checks VQuestManager flags; `FireLine()` synthesizes key `"<BossID>_<Context>_<LineIndex>"`, broadcasts `FOnBossDialogueLine`
- `AVBossCharacter.h/.cpp` — Added `BossDialogueComp (TObjectPtr<UVBossDialogueComponent>)` and `BossDialogueData (TObjectPtr<UVBossDialogueData>)` UPROPERTYs; `BeginPlay()` creates the component via `NewObject<>` if `BossDialogueData` is assigned, then immediately calls `TryPlayOpeningLine()`; `ExecutePhaseTransition()` calls `BossDialogueComp->TryPlayPhaseTransitionLine(CurrentPhaseIndex)` after `OnPhaseTransition()` BIE; added public `PlayDefeatDialogue(bool bTrueEndingEligible)` UFUNCTION for VBattleManager to call on boss kill
- **VGameConstants.h addition (Phase 89B):** `BossDialogueSubtitleHoldSeconds = 3.5f`
- IMPORTANT — `TryPlayDefeatLine` is NOT called from VBossCharacter itself — defeat detection is VBattleManager's responsibility; call `BossChar->PlayDefeatDialogue(bTrueEndingEligible)` from the Victory path in VBattleManager::CheckCombatEnd() after confirming all enemies dead
- IMPORTANT — The final Voryn True Ending line (`VoiceLineID: VA_Voryn_Defeat_TE_Final`, text "Good.") must route to `VoiceBus_Clean` — Blueprint checks for this specific VoiceLineID in the `OnBossDialogueLine` handler and routes accordingly; all other Voryn lines use `VoiceBus_Voryn_Echo`
- IMPORTANT — `FVBossPhaseLineSet[0]` = entering Phase 2 (NewPhaseIndex=1); `FVBossPhaseLineSet[1]` = entering Phase 3 (NewPhaseIndex=2); index mapping: `ArrayIndex = NewPhaseIndex - 1`

**Sub-Phase 89C — Script Content**
- Added 779 lines to `docs/game-bible/valdruun_dialogue_scripts.md` (645 → 1424 lines)
- Voryn combat dialogue: Opening (2 lines), Phase 2 transition (2 lines), Phase 3 standard (2 lines), Phase 3 True Ending (3 lines), Standard defeat (2 lines), True Ending defeat (4 lines including the clean-bus "Good.")
- 72 kingdom ambient one-liners: 3 archetypes (Guards, Shopkeepers, Townsfolk) × 8 kingdoms × 3 lines each; full VA convention IDs included
- 5 campfire scenes: Keth_Scene_02, Voss_Scene_02, Essa_Scene_01, Cassin_Scene_02, Keth_Voss_Pair_01 — each with 4-choice protagonist branch converging to shared ending
- Quest-giver template: 4-phase Guild Contact dialogue (Intro, Quest Offer, Quest Complete, Board Empty with chapter flag gate)

**Sub-Phase 89D — Data Asset Wiring Reference**
- Editor wiring notes appended to scripts doc: Elder Bram node table, Voryn BossID + audio bus routing, campfire asset naming table with prerequisite quests, ambient bank full asset list (24 banks × 3 lines)
- IMPORTANT — All campfire scenes use `EVBanterTrigger::CampfireRest`; VCampfireSystem is the caller, not the player
- IMPORTANT — BramsDisc_Accepted flag must be set on all 4 choice paths; items granted by quest system `OnDialogueEnded`, not by dialogue flags

---

### Phase 90 — Content Completion & Blueprint Surface Area

**Sub-Phase 90A — C++ Blueprint Surface Area Fix**
- `VCompanionRelationshipManager` (Companions/VCompanionRelationshipManager.h/.cpp) — added `FOnRelationshipTierChangedBP` `DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams` and `UPROPERTY(BlueprintAssignable)` `OnRelationshipTierChanged` delegate; `ApplyDelta()` now broadcasts this delegate BEFORE the existing `VGameEventDispatcher` path so Blueprint campfire managers can bind directly without routing through the dispatcher
- **Compile fixes also in this phase:** `VDownedStateSystem.h` replaced `class AVBaseCharacter;` forward declaration with `#include "Characters/VBaseCharacter.h"` (TWeakObjectPtr needs complete type); `VBanterManager.cpp` added `#include "GameFramework/GameModeBase.h"` (AGameModeBase was incomplete for Cast<>)
- IMPORTANT — `OnRelationshipTierChanged` fires **per direction**; bBidirectional=true triggers it twice; pair scene wiring must gate on EITHER direction reaching the threshold, not both

**Sub-Phase 90B — Maren Ambient Lines**
- Added 9 Maren ambient lines to `docs/game-bible/valdruun_dialogue_scripts.md` — 3 Guard (VA_Maren_Guard_01-03), 3 Shopkeeper (VA_Maren_Shopkeeper_01-03), 3 Townsfolk (VA_Maren_Townsfolk_01-03)
- Voice pillars: resonant consonants (TH, M, R, D), water-adjacent vocabulary, surface-dweller (-an/-en) vs deep-dweller (-al/-ell) class distinction
- 3 new ambient bank assets: `DA_AmbientBank_Guard_Maren`, `DA_AmbientBank_Shopkeeper_Maren`, `DA_AmbientBank_Townsfolk_Maren` (total banks now 27)

**Sub-Phase 90C — Companion Dialogue (37 scenes)**
- 5 companion recruitment scenes added to scripts: `DA_Dialogue_Quest_AKitNamedKeth` (Keth, Firstaria), `DA_Dialogue_Seriva_Intro` (Tidegate dockside), `DA_Dialogue_Sylara_Intro` (Dawnmere grove), `DA_Dialogue_Talvara_Intro` (Scorchwall ember-forge), `DA_Dialogue_Davan_Intro` (Fraterna ruins); each ~6 nodes, 4-choice branch at node 3, YES/NO recruitment at node 5
- 32 approval-tier campfire scenes: all 8 companions × 4 tiers (Guarded→Open, Open→Trusted, Trusted→Bond, Bond milestone); Keth _S03-_S06, Seriva _S01-_S04, Voss _S03-_S06, Sylara _S01-_S04, Cassin _S03-_S06, Talvara _S01-_S04, Essa _S02-_S05, Davan _S01-_S04; each with bond keepsake item at Bond tier
- 4 pair campfire scenes: `DA_Dialogue_Campfire_SerivaEssa_01`, `CassinSylara_01`, `TalvaraVoss_01`, `DavanKeth_01`; triggered by `OnRelationshipTierChanged` at ≥ Close tier
- IMPORTANT — Asset numbering continues Phase 89: Keth starts at _S03 (not _S01), Voss at _S03, Essa at _S02; check CLAUDE.md Phase 89 notes for existing scene numbers

**Sub-Phase 90D — Quest Chain Dialogue (36 quests)**
- 5 story quests with full node trees added to scripts: SmokeOnTheRidge (8 nodes, Pelrath contact), TheMissingMiller (12 nodes, MillerChoice flag = Report/Bribe/TurnIn), IntoTheHush (8 nodes, Aldric contact), TheRoadOpens (6 nodes, Verel cartographer), AKitNamedKeth acceptance beat (4 nodes, Keth rules scene)
- 20 side quests × 4 dialogue phases each: Intro, Offer (YES/NO sets {QuestID}_Started=1), Complete, Repeat; kingdom voice applied per contact city
- 10 Black Board quests × 3 phases: Board Description (clinical, gated by prerequisite flag), Contact Intro (anonymous operative, sets BB_{QuestID}_Started=1), Complete (terse); BB_DossierDelivery sets `NoxvaelDossier_Delivered=1` on complete (True Ending flag)
- Asset naming: `DA_Dialogue_Quest_<QuestID>` for all 36 — IDs match `VQuestIDs` namespace exactly
- IMPORTANT — `MillerChoice` flag is not a 0/1 flag; it takes string-equivalent values Report/Bribe/TurnIn stored as FName; VQuestManager `SetFlag` using value 1=Report, 2=Bribe, 3=TurnIn; read with `GetFlag() == 1/2/3` in downstream quest checks

**Sub-Phase 90E — Blueprint Wiring Guide Expansion**
- `docs/blueprint-wiring-guide.md`: appended Parts 5–7 (+249 lines, 714 → 963 lines total)
- Part 5: Companion approval scene wiring — full event chain `OnApprovalTierChanged → HasScenePlayed → IsCompanionActive → GetFlag → QueueScene → TriggerInnRestFromCurrentParty`; complete 32-scene asset table with MinApprovalTier and prerequisite quest flags; `RegisterScene()` call site is `AVValdruunGameMode::BeginPlay()`
- Part 6: Quest giver dialogue phase wiring — flag-switching mechanism (Complete > Started > none), full 36-quest asset table, VNPCInteractable assignment notes
- Part 7: Pair scene relationship wiring — `OnRelationshipTierChanged` → 4 pair DataAssets; Blueprint pseudo-code for BP_VCampfireManager handler; note on bidirectional firing

---

### Phase 91 — Save System Completeness Audit

- **VSaveManager.cpp** — sole file changed; no new C++ files created; 0 new headers
- **Problem solved:** 17 subsystems added in Phases 84–90 were writing data to save structs (FVWorldSaveData, FVProtagonistSaveData) but VSaveManager's CollectSaveData() and DistributeLoadedData() had no wiring for any of them — all data was silently discarded on save and never restored on load
- **17 subsystems wired (CollectSaveData + DistributeLoadedData):**
  1. `UVZoneManager` — VisitedZoneIDs, CurrentZoneID; uses `GetVisitedZonesForSave()` / `RestoreVisitedZones()`
  2. `UVWeatherSystem` — ZoneWeather TMap (uint8-cast pattern; USaveGame cannot serialize `TMap<FName, EVWeatherType>` directly)
  3. `UVMapRevealManager` — RegionRevealStates (already uint8-keyed)
  4. `UVNullAnchorManager` — AnchorStates (existing uint8 pattern extended)
  5. `UVVeilboundDetectionSystem` — ExposedVeilboundIDs + NoxvaelDossier_Delivered bool; dossier flag read from `SaveGame->DecisionFlags.Find()` on restore to avoid subsystem restore-order dependency
  6. `UVWaystoneSubsystem` — WaystoneCharges, DiscoveredWaystoneIDs
  7. `UVUnveiledRankManager` — UnveiledRank (uint8 cast), CumulativeUnveiledMarks, QuestCountsPerTier
  8. `UVCityStanding` — CityStandingData TMap
  9. `UVNewGamePlusManager` — NGPlusCount, bIsNewGamePlus, NGPlusBonusFlags
  10. `UVDynamicDifficultyAdjuster` — DDADifficultyBias float
  11. `UVSoundTestWidget` — routed through `FVSoundTestSaveData` on FVProtagonistSaveData; restore calls `VMusicCrossfadeManager::RestoreUnlockedTracks()`
  12. `UVPostGameStatsData` — `FVPostGameStatsData` on FVProtagonistSaveData (direct struct copy)
  13. `UVShopBuybackSystem` — **FMemoryWriter/FMemoryReader pattern**: `SaveToSaveData(TMap<FName,TArray<FVBuybackEntry>>&)` serialized to `BuybackDataBlob TArray<uint8>` via FMemoryWriter; FMemoryReader deserializes on restore; guards on `BuybackDataBlob.Num() > 0`
  14. `UVCompanionRelationshipManager` — CompanionRelationshipValues, CompanionRelationshipEventFlags (TMap<FString,int32>)
  15. `UVEquipmentEnhancementSystem` — EquipmentEnhancementLevels TMap<FName,int32>
  16. `VHotbarComponent` — HotbarData `FVHotbarSaveData` struct
  17. `UVAchievementManager` — CompletedAchievementIDs, AchievementProgress TMap<FName,int32>
- **Key include additions to VSaveManager.cpp:** `Serialization/MemoryWriter.h`, `Serialization/MemoryReader.h`, and 17 subsystem headers with full path prefixes (e.g. `World/VZoneManager.h`, `Economy/VShopBuybackSystem.h`)
- **Intentional gaps left as stubs:** Puzzle hint state (transient by design — resets on save load per Phase 85 rule), formation state (actor-bound, reconstructed from companion positions), loot despawn timers (cleared on zone exit, no restore needed)
- **All 17 subsystems use `UGameInstance::GetSubsystem<>()` pattern** — accessed via `GetWorld()->GetGameInstance()->GetSubsystem<T>()` inside CollectSaveData / DistributeLoadedData, consistent with the existing UnveiledRank and CityStanding pattern already in the file
- IMPORTANT — ZoneWeather uses `static_cast<uint8>(EVWeatherType)` on save and `static_cast<EVWeatherType>(uint8)` on restore; the same pattern as RegionRevealStates and AnchorStates
- IMPORTANT — BuybackDataBlob FMemoryWriter writes with `bIsPersistent = true`; FMemoryReader reads with `bIsPersistent = true`; omitting the flag causes the reader to start at a non-zero offset and corrupt deserialization
- IMPORTANT — NoxvaelDossier_Delivered is read from `SaveGame->DecisionFlags` on the DistributeLoadedData path — NOT from VQuestManager — because QuestManager flags are restored in a separate block that may execute after VVeilboundDetectionSystem restore

**Phase 91 Gap Fix (post-audit, wired during Phase 92 session):**
- Two subsystems discovered missing after Phase 91 shipped:
  1. `UVPersonalQuestTracker` — companion multi-stage quest progress; save fields `PersonalQuestActiveStages TMap<FName,FName>` + `PersonalQuestCompleted TArray<FName>`; API: `GetActivePersonalQuestCompanionIDs()`, `GetCurrentStage(CompID).StageID`, `RestoreFromSaveData()`
  2. `UVRumorBoard` — rumor read-history driving 3-read hidden quest unlock; save field `ReadRumorIDs TArray<FName>`; API: `GetAllReadRumorIDs()`, `RestoreFromSaveData()`
- `FVBuybackEntry` (VShopBuybackSystem.h) — added `friend FArchive& operator<<` — required for `FMemoryWriter << TMap<FName, TArray<FVBuybackEntry>>` to compile; GENERATED_BODY() USTRUCTs do NOT auto-generate FArchive operator<< (only NetSerialize does); build error was latent in Phase 91 but surfaced here
- IMPORTANT — include order in VSaveManager.cpp: `Quests/VPersonalQuestTracker.h` and `Quests/VRumorBoard.h` inserted immediately after `Quests/VQuestManager.h`; restore blocks inserted after VQuestManager restore block in DistributeLoadedData (quest flags must be stable before PQT restores stage validity)

---

### Phase 92 — Encounter Tuning & Spawn Population

- **`VAllEnemiesData.h`** — extended `FVEnemyDef` with 6 stat budget fields (BaseHP, BaseATK, BaseDEF, BaseSPD, BaseMAG, BaseRES); all 38 enemy definitions updated with Chapter 1 Normal baseline values; comments explain role differentiation within each tier (e.g. fast vs. tank within C-tier)
- **`VAllEncountersData.h`** (new file, Data/) — encounter catalog; 42 named encounters across all 9 kingdoms + dungeon zones; defines `FVEncounterEntry` POD struct, `VEncounterIDs` FName constant namespace tree, and `VEncounterDefs` entries; mirrors `VAllEnemiesData.h` pattern
- **Stat budget tier reference (Chapter 1, Normal):**
  - F: HP=80, ATK=18, DEF=8, SPD=12, MAG=0, RES=5
  - E: HP=110–130, ATK=20–26, DEF=10–14, SPD=10–16, MAG=0–18, RES=8–10
  - D: HP=200–220, ATK=35–40, DEF=15–18, SPD=12–16, MAG=0–35, RES=12–14
  - C: HP=380–560 (Wardens ~500–560), ATK=50–68, DEF=22–36, SPD=8–16, MAG=0–50, RES=16–24
  - B: HP=700, ATK=78, DEF=32, SPD=14, MAG=62, RES=26
  - A: HP=1100–2800 (Lords), ATK=85–125, DEF=40–46, SPD=12–16, MAG=88–118, RES=32–42
  - S: HP=2800–3800, ATK=155–170, DEF=52–70, SPD=10–20, MAG=130–165, RES=45–55
  - SS: HP=4500–5000, ATK=200–210, DEF=65–68, SPD=14–15, MAG=170–185, RES=55–60
  - EX: HP=8500, ATK=285, DEF=78, SPD=18, MAG=240, RES=72
- **Archon stat differentiation:** Syreth fastest (SPD 20), Morruth tankiest (HP 3500/DEF 70/SPD 10), Voryn highest combined offense (ATK+MAG), Thessan highest HP (3100)
- **Encounter catalog scope:** 3 Firstaria encounters, 2 Traderna, 5 Rimvael, 5 Aethori, 4 Maren, 5 Embral, 5 Durmghal, 5 Lumaveth, 3 Noxvael, 3 Ferakhul, 3 Selmyra — total 43 entries
- **`FVEncounterEntry` fields:** EncounterID, ZoneID, AmbushChance, bBossEncounter, bShowFormation, RequiredChapter, EnemyGroup0–3 (descriptive strings), DesignerNote — reference-only, not loaded at runtime
- IMPORTANT — `FVEncounterEntry` EnemyGroup fields are `const TCHAR*` designer notes, NOT FName arrays; actual enemy arrays live in `UVEncounterData::EnemyGroups[]` DataAsset in the editor
- IMPORTANT — `LRD_TheUnlitMonarch` encounter (`UnlitMonarchAlliance`) has `bBossEncounter = false` by design — it is an alliance dialogue encounter; combat only triggers if player attacks first
- IMPORTANT — `FVEnemyDef` stat budgets are "use these in the editor" values; `UVEnemyData` DataAssets remain the authoritative runtime source; `VDifficultySubsystem` multiplies HP and ATK at spawn but NOT DEF or RES

---

### Phase 93 — Integration Correctness Pass

**No new files created.** Four correctness gaps closed across three existing files.

**Gap 1 — VBattleManager: Boss Dialogue + Camera (VBattleManager.h/.cpp)**
- Added `AVBossCharacter` and `AVCameraManager` forward declarations to VBattleManager.h
- Added `TWeakObjectPtr<AVBossCharacter> BattleBossActor` private UPROPERTY — set in InitiateCombat by scanning AllCombatants for the first AVBossCharacter; cleared in ClearCombatState
- Added includes: `AI/VBossCharacter.h`, `Dialogue/VBossDialogueData.h` (required because VBossCharacter.h only forward-declares UVBossDialogueData — accessing `->BossID` requires the full type), `Camera/VCameraManager.h`, `Quests/VQuestManager.h`
- InitiateCombat Step 12b: boss scan + TActorIterator<AVCameraManager> → `NotifyCombatStarted(BattleCenter)` + `NotifyBossEncounterStarted()` on boss fights
- EndCombat victory path: `BattleBossActor->PlayDefeatDialogue(bTrueEndingEligible)` fires boss VO before ClearCombatState; BossID resolved from `BattleBossActor->BossDialogueData->BossID` for `NotifyBossDefeated()` (was hardcoded NAME_None)
- ClearCombatState: `BattleBossActor.Reset()` added alongside the other weak-ptr clears

**Gap 2 — VProtagonist: Shadow MPC else-branch (VProtagonist.cpp)**
- BeginPlay was missing an `else if (ShadowMPC)` clause — on any level reload with a save where `bIsShadow == false`, ShadowIntensity stayed at the editor default instead of being explicitly zeroed
- Added `else if (ShadowMPC)` branch that calls `GetParameterCollectionInstance(ShadowMPC)->SetScalarParameterValue(TEXT("ShadowIntensity"), 0.0f)` — mirrors the existing true-branch pattern; both branches now explicit

**Gap 3 — VSaveManager: Protagonist actor save/restore (VSaveManager.cpp)**
- Replaced long-standing "Wire up in Phase 9" stub warnings with real TActorIterator<AVProtagonist> blocks in both CollectSaveData and DistributeLoadedData
- CollectSaveData: reads `Proto->BaseStats.Level`, `Proto->BaseStats.CurrentXP`, `Proto->bIsShadow` → `FVProtagonistSaveData`
- DistributeLoadedData: writes Level/XP back to `BaseStats`, restores `bIsShadow`, then calls `Proto->ResolveFromShadow()` if shadow is already resolved (so MPC and Blueprint-visible state match the save)
- Added includes: `Characters/VProtagonist.h`, `EngineUtils.h`
- IMPORTANT — `Level` and `CurrentXP` are on `FVCharacterStats BaseStats`, NOT direct members of AVProtagonist; access as `Proto->BaseStats.Level`
- IMPORTANT — Companion Level/XP are NOT restored here — per-companion data is tracked by VCompanionManager; scoped to protagonist only to avoid unbounded scope creep

---

### Phase 94 — Pre-Confirm Preview + NG+ Phase Gates + Difficulty AI Audit

**Sub-Phase 94A — Pre-Confirm Skill Preview Panel (Core Design Rule fix)**
- `UVSkillPreviewSystem` (Combat/VSkillPreviewSystem.h/.cpp) — stateless pure-function UObject (no Tick, no state); single static BlueprintCallable entry point `CalculateSkillPreview(WorldContext, Skill, Attacker, Targets) → FVSkillPreviewResult`; private static helper `SimulateBreaks(BreakComp, SkillElement) → int32`; follows the same stateless pattern as `UVDamageCalculator`
- `FVSkillPreviewResult` (defined in VSkillPreviewSystem.h) — USTRUCT with: `bIsValid`, damage range (`ProjectedDamageMin/Max` for normal/crit), `bIsTrueDamage`, `ElementMultiplier`, `bIsWeakness/bIsResisted`, `ShieldLayersWouldBreak`, `bWouldStagger`, status effect + duration, heal estimate, buff description, reposition row, target scope — all BlueprintReadOnly
- `UVSkillPreviewWidget` (UI/VSkillPreviewWidget.h/.cpp) — Abstract UUserWidget; C++ owns calculation/state/cache; Blueprint owns labels/animations/icons; ZOrder 31 (`SkillPreviewPanelZOrder`, already in VGameConstants.h); BIEs: `OnPreviewRefreshed(FVSkillPreviewResult)`, `OnPreviewHidden()`; query helpers: `GetDamageRangeText()` (U+2013 en-dash "XX – YY"), `GetElementEffectivenessText()` ("WEAK!"/RESIST/empty), `GetBreakSummaryText()` ("Breaks N Shield(s) — STAGGER" with U+2014 em-dash)
- **Damage range calculation:** Calls `UVDamageCalculator::CalculateDamage()` twice — `bIsCritical=false` → min (normal hit), `bIsCritical=true` → max (crit hit). Uses `BaseStats` not `GetStatWithModifiers()` (approximate clean-state preview by design). `DifficultyMultiplier=1.0` for player damage (per VDamageCalculator docs)
- **Defender element lookup:** Casts target to `AVEnemyCharacter`, reads `GetEnemyData()->PrimaryElement`; non-enemy targets (allies, party members) default to `EVElementType::None`
- **True damage signal:** `SkillElement == EVElementType::Null && bIsMagicSkill` → sets `bIsTrueDamage = true`, bypasses all resistances in the calc
- **Break simulation:** Reads `BreakSystem->ShieldLayers[0]` directly (read-only, no `TryBreakLayer` call to avoid state mutation); Null element always breaks, other elements must match outermost layer exactly; returns 1 if break would occur, 0 otherwise
- **Heal estimate:** `Attacker->BaseStats.MAG * Skill->PowerMultiplier` — matches `VSkillEffectHeal` formula
- `ShowPreviewForSkill()` guards on `GetBattleState() == EVBattleState::AwaitingInput` — preview only runs when it's the player's turn
- IMPORTANT — `UVSkillPreviewSystem` is a plain `UObject` subclass (not a subsystem, not a component); instantiated as a stateless calculation helper; never stored as a persistent object
- IMPORTANT — Blueprint skill menu must call `ShowPreviewForSkill(Skill, TargetArray)` on hover/select and `HidePreview()` on navigate-away, menu close, turn end, or combat end; `RefreshTargets(NewTargets)` for target-lock changes with same skill hovered

**Sub-Phase 94B — NG+ Archon Rematch Phase Gate**
- `UVBossSkillPhaseData` (AI/VBossSkillPhaseData.h) — added `bRequiresNGPlus bool` UPROPERTY (default false); GDD: "NG+ exclusive: Archon Rematches (additional phase per Archon)"; assign to a DA named `DA_BossPhase_<BossID>_NGPlusPhase`
- `AVBossCharacter::ExecutePhaseTransition()` (AI/VBossCharacter.cpp) — added NG+ gate immediately after bounds check; checks `PhaseDataAssets[TransitionIndex]->bRequiresNGPlus` → if true and not NG+, increments `CurrentPhaseIndex` (consumes the slot to prevent re-trigger) and returns without applying any phase effects; uses `UVNewGamePlusManager::IsNewGamePlus()`
- Phase transition cap in `InitializeFromData` raised from 2 to 3 (supports standard 2 transitions + 1 NG+ extra per Archon)
- IMPORTANT — The NG+ gate advances `CurrentPhaseIndex` even when skipping; this is intentional — `CheckPhaseTransition()` uses index comparison, so consuming the slot prevents it retriggering on every subsequent HP hit below that threshold
- IMPORTANT — `UVNewGamePlusManager` include already in VBossCharacter.cpp from Phase 89/93; `UGameplayStatics::GetGameInstance(this)` is used (same pattern as DiffSys lookup elsewhere in the file)

**Sub-Phase 94C — Difficulty AI Fixes**
- `UVBurstSystem::AddBurstCharge()` (Combat/VBurstSystem.cpp) — replaced Phase 4 hardcoded `NormalBurstFillMultiplier` with live `VDifficultySubsystem::GetBurstBarFillMultiplier()` lookup via `GetOwner()->GetGameInstance()->GetSubsystem<>()`; falls back to `NormalBurstFillMultiplier` if subsystem unavailable (editor PIE)
- `UVBurstSystem::TriggerBurstPhase()` (Combat/VBurstSystem.cpp) — replaced hardcoded `EVDifficulty::Unveiled` with `DS->GetCurrentDifficulty()` passed to `GetBurstPhaseDuration()`; Hard (Nullborn) now correctly applies the −1.0 s burst window penalty; added `#include "World/VDifficultySubsystem.h"` to VBurstSystem.cpp
- `UVDownedStateSystem` (Combat/VDownedStateSystem.h/.cpp) — added Easy difficulty 1×-per-battle auto-revive: `bEasyAutoReviveUsed bool` (private, reset by `InitializeCombatants()`); in `NotifyCharacterKnockedOut()`, if Easy + `!bEasyAutoReviveUsed`, immediately removes the character from `DownedEntries`, sets state to `Revived`, calls `ApplyReviveHP(Character, nullptr)` (restores 25% MaxHP via companion-rate path), sets `bEasyAutoReviveUsed = true`, broadcasts `OnCompanionRevived` (not `OnCompanionDowned`) and returns; GDD: "The Woven Path (Easy): 1× auto-revive per battle"
- IMPORTANT — Easy auto-revive fires BEFORE `OnCompanionDowned` is broadcast; from Blueprint's perspective the companion never enters the downed state — `OnCompanionRevived` fires instead; Blueprint should play a brief "save" flash VFX, not the full KO animation
- IMPORTANT — `ApplyReviveHP(Character, nullptr)` with null reviver uses `DownedCompanionReviveHP` (25% MaxHP) for the auto-revive restore amount, not `DownedReviveHPPercent` (20%); this is correct by design (auto-revive is slightly more generous)

**Sub-Phase 94D — Cleanup**
- Deleted empty `Valdruun/Source/VGame/Magic/` directory (contained zero files); Resonance magic systems (`VResonanceMagicSystem`, `VResonanceDiscComponent`) live in `World/` — documented in CLAUDE.md Notes section
- IMPORTANT — `Magic/` directory is intentionally absent; do not recreate it

---

### Phase 95 — Gap Closure & Save Audit

**Sub-Phase 95A — Inn/Rest HP+MP Restore (difficulty-scaled)**
- `VInnInteractable::ConfirmRest()` (Interaction/VInnInteractable.cpp) — replaced hardcoded full HP/MP restore with `VDifficultySubsystem::GetCampRestorePercent()` scaling; protagonist and all active companions restore HP+MP to `ceil(MaxHP/MaxMP * RestorePercent)`, clamped to max; Normal/Easy = 1.0 (full), Hard reads from subsystem
- IMPORTANT — Restore uses `FMath::CeilToInt` so fractional restores never leave characters at 0 HP when MaxHP is small

**Sub-Phase 95B — VDownedStateSystem + VEscapeSystem wired into VBattleManager**
- `UVBattleManager` (Combat/VBattleManager.h/.cpp) — added `TObjectPtr<UVDownedStateSystem> DownedStateSystem` and `TObjectPtr<UVEscapeSystem> EscapeSystem` private UPROPERTYs
- `InitiateCombat()` — creates both systems via `NewObject<>(this)` with party/enemy member arrays; party = non-"CombatEnemy" AllCombatants; enemies = Cast<AVEnemyCharacter> on "CombatEnemy" combatants
- `CheckCombatEnd()` — when a character hits 0 HP and `GetCombatState() == Active`, routes through `DownedStateSystem->NotifyCharacterKnockedOut()` instead of counting as immediately dead; Active/Downed/Revived all count as "alive" for end-condition
- `TickEndOfTurnEffects()` — calls `DownedStateSystem->TickDownedTimers(CurrentRound, ValdruunConstants::MaxDownedTurns)` each turn
- `ClearCombatState()` — calls `DownedStateSystem->Shutdown()` then nulls both system pointers
- `AttemptEscape()` UFUNCTION — delegates to `EscapeSystem->AttemptEscape(ProtagInventory)`, calls `EndCombat(false)` on success
- **VGameConstants.h addition (Phase 95B):** `MaxDownedTurns = 3`
- IMPORTANT — `EVCharacterCombatState::Active` is the check for "newly dead this turn" in CheckCombatEnd — a character routed to DownedStateSystem retains its old combat state until DownedStateSystem updates it; do NOT also increment the dead-party count for those characters

**Sub-Phase 95C — Lv30 Mastery Stat Choice**
- **VTypes.h addition:** `EVMasteryStatChoice` enum — None, ATK, DEF, MAG, RES, SPD, MaxHP, MaxMP
- **VValdruunSaveGame.h addition:** `EVMasteryStatChoice SelectedMasteryBonus = EVMasteryStatChoice::None` on `FVProtagonistSaveData`
- **AVProtagonist** (Characters/VProtagonist.h/.cpp) — added `FVOnMasteryChoiceRequired` delegate + `OnMasteryChoiceRequired` BlueprintAssignable; `SelectedMasteryBonus` private UPROPERTY; `SetMasteryStatChoice(EVMasteryStatChoice)` applies permanent stat bonus (+10% for ATK/DEF/MAG/RES/SPD, +15% for MaxHP/MaxMP, also raises CurrentHP/MP proportionally); fires delegate at Level 30 landmark if choice not yet made
- **VSaveManager.cpp** — `CollectSaveData`: `SelectedMasteryBonus = Proto->GetMasteryStatChoice()`; `DistributeLoadedData`: `Proto->SelectedMasteryBonus = SaveGame->ProtagonistData.SelectedMasteryBonus` (direct assignment — NOT SetMasteryStatChoice, to avoid double-applying the bonus to already-saved stats)
- IMPORTANT — Always restore SelectedMasteryBonus via direct member assignment on load, never via SetMasteryStatChoice(); the saved stat values already include the one-time bonus

**Sub-Phase 95D — Easy Companion Tactical AI Aggressiveness**
- `UVTacticalAdvisorSystem::ScoreCompanion()` (Companions/VTacticalAdvisorSystem.cpp) — added WovenPath check after the class affinity block; if difficulty is WovenPath AND companion element is in ThreatData->RecommendedElements, adds `AdvisoryScoreEasyOffensiveBonus` (+1) on top of the existing class affinity score
- **VGameConstants.h addition (Phase 95D):** `AdvisoryScoreEasyOffensiveBonus = 1`
- IMPORTANT — The bonus is additive with `AdvisoryScoreClassAffinity` (+3), giving WovenPath offensive-match companions a total of +4 vs. +3 on Normal; unmatched companions are unaffected

**VSaveManager Completeness Audit — Remaining Gaps Closed**
- **Inventory**: `FVInventorySaveData` was populated on save (`GetAllItems`, `GetGold`, `GetUnveiledMarks`, `GetAllFavorValues`) but restore called wrong signature; fixed to `RestoreFromSaveData(ItemStacks, Gold, UnveiledMarks, FavorValues)` matching the 4-param signature
- **FavorValues getter**: `VInventoryComponent::GetAllFavorValues()` inline getter added to expose private `FavorValues` map for save collection
- **Hotbar**: `VHotbarComponent::SaveToSaveData/LoadFromSaveData` wired in protagonist block
- **Protagonist runtime stats**: `CurrentHP`, `CurrentMP`, `SkillPointsAvailable` now saved and restored from `Proto->BaseStats`
- **Companion stats**: loop over `TActorIterator<AVCompanion>` collects Level/XP/HP/MP/SkillPoints per companion into `SaveGame->CompanionData`; restore matches by CompanionID
- **Achievements**: `AchMgr->SaveToSaveGame(SaveGame)` and `AchMgr->LoadFromSaveGame(SaveGame)` — uses the existing save/load API on VAchievementManager (NOT GetAllUnlockedIDs/RestoreFromSaveData which don't exist)
- IMPORTANT — Achievement save/restore uses `SaveToSaveGame` / `LoadFromSaveGame` on `UVAchievementManager` — these are the correct API names; `RestoreFromSaveData` does NOT exist on that class

---

### Phase 96 — Character Creation Save + Bond Items

**Sub-Phase 96A — Character Creation Fields Wired in VSaveManager**
- **Problem solved:** `CharacterName`, `PrimaryRace`, `SecondaryRace`, `ChosenClass`, `OriginChoice` existed in both `AVProtagonist` and `FVProtagonistSaveData` since character creation was built, but VSaveManager's `CollectSaveData` never read them and `DistributeLoadedData` never wrote them back. Every load silently reset the protagonist's identity to defaults.
- **Sole file changed:** `Save/VSaveManager.cpp` — two blocks added, one in `CollectSaveData` (after Phase 95 stats block) and one in `DistributeLoadedData` (after Phase 95 additional stats, before shadow resolution)
- **Collect block:** `SaveGame->ProtagonistData.CharacterName = Proto->CharacterName`, `ChosenRace = Proto->PrimaryRace`, `ChosenHalfRace = Proto->SecondaryRace`, `ChosenClass = Proto->ChosenClass`, `OriginChoice = Proto->OriginChoice`
- **Restore block:** Direct member assignment on all 5 fields — `Proto->CharacterName = SaveGame->ProtagonistData.CharacterName`, etc. `CompleteCharacterCreation()` is NOT called on restore (that path fires delegates and is for first-time creation only); shadow resolution fires separately via the existing `ResolveFromShadow()` block below
- No new includes needed — `Characters/VProtagonist.h` was already included in Phase 93

**Deferred (confirmed blocked by missing C++ prerequisites):**
- `UnlockedClassSkillNodeIDs / UnlockedWeaponSkillNodeIDs` — VSkillTree not yet attached to AVProtagonist (Phase 4 TODO on VBaseCharacter.cpp:356)
- `EquippedWeaponSlot0/1` — VEquipmentComponent not yet a UPROPERTY on AVProtagonist or AVBaseCharacter (Phase 22 TODO); companion fields same dependency
- These save fields exist in `FVProtagonistSaveData` and `FVCompanionSaveData` and will be wired when the underlying Phase 4/22 work is completed

**Sub-Phase 96B — Companion Bond Items Added to VAllItemsData.h**
- **8 new FName constants** in `VItemIDs` namespace: `BondItem_Keth`, `BondItem_Seriva`, `BondItem_Voss`, `BondItem_Sylara`, `BondItem_Cassin`, `BondItem_Talvara`, `BondItem_Essa`, `BondItem_Davan`
- **8 new FVItemDef entries** in `VItemDefs` namespace: all `EVItemType::KeyItem`, `bIsStackable=false`, `StackLimit=1`, `bCanBeSold=false`, `bCanBeDiscarded=false`, `GoldValue=0`, `BlackMarketPrice=0`
- Each item is the keepsake given at the Bond-tier campfire scene for its companion (per Phase 90 scripts)
- GDD §22 True Ending requirement: "Kael's Ember + 2 companion Bond items + Noxvael dossier" — `KaelsEmber` and `NoxvaelIntelligenceDossier` already existed; the 8 bond items were the missing piece
- No DataAsset editor work required — FName IDs are defined; Brenden assigns display names, icons, and lore text in UE5 Editor as `UVItemData` DataAssets named `DA_Item_BondItem_<Companion>`
- IMPORTANT — Bond items are granted by `VCampfireSystem` / Blueprint at the Bond tier campfire scene trigger; they are NOT auto-granted by VSaveManager or VCompanionRelationshipManager — the campfire scene dialogue tree is the grant point (per Phase 90C scripts: "bond keepsake item at Bond tier")
- IMPORTANT — `VInventoryProtectionSystem::bCanBeDiscarded = false` prevents the player from accidentally dropping a bond item; no extra code needed since that field is already set in the FVItemDef entry

---

### Phase 97 — Stat TODO Closure, Skill Menu Accuracy & Origin Wiring

**Sub-Phase 97A — VBaseCharacter ClassDataAsset + Stat Wiring**
- `TObjectPtr<UVClassBase> ClassDataAsset` (VBaseCharacter.h) — new `EditAnywhere/BlueprintReadWrite` UPROPERTY in "Class" category; null-safe in all callers; forward-declared in .h, included in .cpp; enables mastery + growth wiring
- `AVBaseCharacter::GetStatWithModifiers()` (VBaseCharacter.cpp) — two Phase 4 TODO stubs replaced:
  1. **Lv20 Class Mastery bonus:** if `Modified.Level >= LandmarkLevel_ClassMastery (20)` and `ClassDataAsset`, find which stat in `StatGrowthProfile` matches `MasteryPrimaryStat` grade and apply `ClassMasteryStatBonus (+15%)` to that stat; HP/MP excluded (Lv30 `SetMasteryStatChoice` permanently bakes those into BaseStats to avoid double-scaling)
  2. **Difficulty HP multiplier:** reads `DS->GetEnemyHPMultiplier()` for `IsA<AVEnemyCharacter>() || IsA<AVBossCharacter>()`, otherwise `GetPartyHPMultiplier()`; `CurrentHP` clamped to new `MaxHP`; ALWAYS live-read, never cached
- **NullriftStack scaling** (VBaseCharacter.cpp ~line 110): Null hits now apply `Max(1, Round(NullriftMult × (1 + ZoneCorruption)))` stacks; `NullriftMult` from `VDifficultySubsystem::GetNullriftAccumulationMultiplier()`; `ZoneCorruption` from `VZoneManager::GetCurrentZoneNullriftLevel()`; both live-read
- **New includes in VBaseCharacter.cpp:** `Classes/VClassBase.h`, `World/VDifficultySubsystem.h`, `World/VZoneManager.h`, `AI/VEnemyCharacter.h`, `AI/VBossCharacter.h` (all in .cpp only — no circular header dependency)

**Sub-Phase 97B — VProtagonist::ApplyStatGrowth() wired**
- `AVProtagonist::ApplyStatGrowth()` (VProtagonist.cpp) — replaced the Phase 4 TODO stub with `ClassDataAsset->ApplyStatGrowth(BaseStats)`; null-guards with UE_LOG Warning if `ClassDataAsset` not assigned; logs class type on success via `UEnum::GetValueAsString(ClassDataAsset->ClassType)`
- **New includes in VProtagonist.cpp:** `Quests/VCityStanding.h`, `Quests/VUnveiledRankManager.h`, `Classes/VClassBase.h`

**Sub-Phase 97C — OriginChoice reputation wiring**
- `AVProtagonist::CompleteCharacterCreation()` (VProtagonist.cpp ~line 314) — Phase 6 TODO comment replaced with full switch block; accesses `UVCityStanding` and `UVUnveiledRankManager` via `GetWorld()->GetGameInstance()->GetSubsystem<>()`
  - case 0: `ModifyStanding(VCityIDs::Fraterna, 5)` — Fraterna Guild Contact
  - case 1: `NotifyMarksAwarded(5)` — Unveiled Operative with prior covert field marks
  - case 2: `ModifyStanding(VCityIDs::Maulvast, 5)` — Ferakhul Merchant ties
  - case 3: `ModifyStanding(VCityIDs::Tidegate, 3)` — Maren Coastal Contact stub (TODO Phase 6: define full mechanic)
  - default: `UE_LOG Warning` with OriginChoice value

**Sub-Phase 97D — VInCombatSkillMenuWidget stub replacement**
- `FillDamagePreview()` (VInCombatSkillMenuWidget.cpp) — three stubs replaced:
  1. **Damage estimate:** builds `FVDamageParams` (AttackerStats, DefenderStats, SkillMultiplier, AttackElement, DefenderElement, AttackerRow); calls `CalculateDamage()` twice (`bIsCritical=false` → min, `bIsCritical=true` → max); `DifficultyMultiplier=1.0` for previews (shows base skill math regardless of active difficulty); `DefenderElement` read from `Cast<AVEnemyCharacter>->GetEnemyData()->PrimaryElement` (non-enemies default to `EVElementType::None`)
  2. **Weakness/resist color:** `bIsElementWeakness/bIsElementResisted` now from `FVDamageResult::bWasWeakness/bWasResisted`; green = weakness, dim gray = resisted, white = neutral
  3. **AoE bWouldBreakShield heuristic:** replaced text-string parsing with direct `BreakSys->ShieldLayers.Contains(SkillElem)` query; Null always sets `bWouldBreakShield = true`
- **New includes in VInCombatSkillMenuWidget.cpp:** `Combat/VDamageCalculator.h`, `AI/VEnemyCharacter.h`, `AI/VEnemyData.h`
- IMPORTANT — `ClassDataAsset` must be assigned in the editor on all protagonist and companion Blueprint subclasses; `ApplyStatGrowth()` logs a Warning and returns early when it is null — the character still levels up, just without grade-based growth
- IMPORTANT — `MasteryPrimaryStat` on `UVClassBase` is typed `EVStatGrowthGrade` (S/A/B/C/D), not `EVStatType`; the mastery implementation iterates all 5 combat stats and applies the bonus to whichever stat's growth grade matches `MasteryPrimaryStat`; HP/MP are explicitly excluded (handled by Lv30 `SetMasteryStatChoice`)
- IMPORTANT — Difficulty HP scaling in `GetStatWithModifiers()` multiplies `MaxHP` but does NOT change `BaseStats.MaxHP` — it is a live modifier recalculated every call; `BaseStats.MaxHP` retains the growth-table value
- IMPORTANT — `FillDamagePreview()` uses `DifficultyMultiplier = 1.0` by design; the preview panel shows the "pure" skill damage value regardless of current difficulty; this matches the VSkillPreviewSystem (Phase 94) precedent

---

### Phase 98 — Codebase Audit: TODO Drift Closure

**No new files created.** Six targeted edits across existing files to close actionable TODO stubs found by systematic audit.

**VStatBreakdownWidget.cpp — two display stubs fixed**
- Class Mastery row was unconditional (showed +15% for ALL stats at Lv20+); now checks `Character->ClassDataAsset->MasteryPrimaryStat` against `StatGrowthProfile.ATK/DEF/SPD/MAG/RES` and shows the label only for the matching stat; fallback (unconditional row) still fires if `ClassDataAsset` is null
- Difficulty HP row showed `0.0f` placeholder; now reads actual `DiffSub->GetPartyHPMultiplier()`, computes delta (`Multiplier - 1.0f`), and skips the row entirely on Normal (delta ≈ 0.0) to avoid a meaningless "+0%" line
- Added `#include "../Classes/VClassBase.h"` to access `MasteryPrimaryStat` + `StatGrowthProfile`

**VActiveBuffPanelWidget.cpp — VBuffStackManager wiring**
- Stale Phase 70 comment "VBuffStackManager does not exist yet" — system has existed since Phase 51
- Now iterates `BuffMgr->ActiveBuffs`, filters `bIsDebuff == false`, builds `FVActiveBuffEntry` per positive buff (name, turns remaining, source, green row color), passes to `OnBuffPanelDataReady`
- Added `#include "../Combat/VBuffStackManager.h"` and `#include "../Combat/VBuffData.h"`

**VBaseCharacter.cpp — NG+ level cap + Die() cleanup**
- `AddXP()` while-loop and `LevelUp()` guard both read the active level cap live via `UVNewGamePlusManager::IsNewGamePlus()`: 50 in NG+, 30 otherwise; previously hardcoded to `LevelCapStandard` in both places
- Added `#include "Progression/VNewGamePlusManager.h"` (in .cpp only)
- `Die()` Phase 5 TODO replaced with explanatory comment: VBattleManager::CheckCombatEnd() handles party-wipe detection in the turn loop; no direct notification needed from Die()
- `ApplyLandmarkBonus(30)` comment clarified: AVProtagonist overrides and fires `OnMasteryChoiceRequired` at case 30; base class only logs

**VDungeonZone.h/.cpp — quest flag lock gate**
- `OnZoneBoundaryOverlap` previously ignored `bIsLocked` / `LockFlagID` (UPROPERTY fields existed since Phase 37; Phase 6 TODO comment in the .h)
- Now checks: if `bIsLocked && LockFlagID != NAME_None`, queries `UVQuestManager::GetFlag(LockFlagID)`; if flag == 0, calls `OnDungeonZoneLocked(ZoneName, LockFlagID)` BIE and returns without broadcasting `OnDungeonZoneEntered`
- Added `OnDungeonZoneLocked(FName InZoneName, FName InLockFlagID)` as a `BlueprintImplementableEvent` — Blueprint implements the locked-door response (rattle, hint VO, UI prompt)
- Added `#include "Quests/VQuestManager.h"` to VDungeonZone.cpp

**VHalfRaceComponent.cpp — RecalculateAll on secondary passive activation**
- `ActivateSecondaryPassive()` previously ended at `OnSecondaryPassiveActivated(SecondaryRace)` BIE with no stat rebuild
- Now calls `UVStatRecalculationSystem::RecalculateAll(Owner)` after the BIE so the secondary racial modifier (half-race bonus applied at Lv15) is immediately reflected in live stats and any open stat panels
- Access pattern: `Owner->GetGameInstance()->GetSubsystem<UVStatRecalculationSystem>()` — consistent with VEquipmentComponent and VEquipmentEnhancementSystem
- Added `#include "Items/VStatRecalculationSystem.h"` to VHalfRaceComponent.cpp

**VBuffStackManager.h/.cpp — RecalculateAll on buff apply/expire**
- `ApplyBuff()` — after `ActiveBuffs.Add(InBuff)`, calls `TriggerStatRecalculation()`
- `TickBuffs()` — after `ActiveBuffs.RemoveAt(i)` (buff expired), calls `TriggerStatRecalculation()`
- `TriggerStatRecalculation()` — new private helper; resolves owner via `OwnerCharacter.Get()`, routes to `GI->GetSubsystem<UVStatRecalculationSystem>()->RecalculateAll(Owner)`; no-op if owner or subsystem unavailable
- Declared in VBuffStackManager.h private section; implemented at end of VBuffStackManager.cpp
- Added `#include "Items/VStatRecalculationSystem.h"` to VBuffStackManager.cpp

- IMPORTANT — `UVStatRecalculationSystem` is a `UGameInstanceSubsystem`, NOT a component or plain UObject; always access via `GetGameInstance()->GetSubsystem<UVStatRecalculationSystem>()`
- IMPORTANT — VDungeonZone lock check queries the flag through `GetWorld()->GetGameInstance()->GetSubsystem<UVQuestManager>()` — requires QuestManager to be initialized before any zone boundary can be triggered (guaranteed since both are UGameInstanceSubsystem)
- IMPORTANT — NG+ level cap in `AddXP()` resolves `NGPlusMgr` once before the while loop (not inside it) because NG+ state cannot change mid-XP-gain; the comment notes the rare edge case but the resolution is correct

---

---

### Phase 99 — Economy Integration (Shop Gold + Enemy Gold Drop)

**No new files created.** Four targeted edits across four existing files. Phase 99 connects shop pricing and enemy gold rewards — both structural stubs since Phases 28/29 — to the systems that now exist.

**Sub-Phase 99A — Shop Gold Value Wiring**
- `UVShopWidget::SelectShopItem()` (Economy/VShopWidget.cpp ~line 224) — replaced `const int32 BaseValue = 0; // TODO Phase 48` with `UVDataRegistry::Get(this)->GetItem(ItemID)->GoldValue` lookup; Warning log on null item; `GetBuyPrice()` now receives the actual gold value and applies the correct ×2 markup + city-standing modifier
- `UVShopWidget::SelectPlayerItem()` (Economy/VShopWidget.cpp ~line 253) — same DataRegistry lookup pattern; `GetSellPrice()` now returns 50% of actual gold value instead of 0
- `UVShopWidget::RefreshSlotAffordability()` (Economy/VShopWidget.cpp ~line 531) — same lookup per `Pair.Key` in `for (auto& Pair : ShopSlots)` loop; NO Warning log (would spam on every affordability pass); affordability check now uses real buy price
- `UVTradeWidget::ConfirmSell()` (Economy/VTradeWidget.cpp ~line 116) — replaced `const int32 BaseValue = 0; // TODO Phase 48: DT_Items lookup` with DataRegistry lookup; `FettlewickPay` (75%) and `StandardPay` (50%) now calculated from real `GoldValue`; Fettlewick bonus (`FettlewickPay - StandardPay`) paid correctly via `CachedCurrencyMgr->AddGold(BonusGold)`
- **Includes added to VShopWidget.cpp and VTradeWidget.cpp:** `#include "Data/VDataRegistry.h"` and `#include "Items/VItemData.h"`
- **Access pattern used:** `UVDataRegistry::Get(this)` static accessor (established in CLAUDE.md — same as `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)` example); `UVItemData::GoldValue` int32 UPROPERTY confirmed at VItemData.h ~line 138

**Sub-Phase 99B — Enemy Gold Drop via VCurrencyManager**
- `AVEnemyCharacter::Die()` (AI/VEnemyCharacter.cpp) — replaced the `// TODO (Phase 12B - Battle Manager): route gold through VInventoryComponent` log-only stub with a real `UVCurrencyManager::AddGold(EnemyDataAsset->GoldReward)` call; zero-reward enemies (GoldReward == 0) silently skipped; VCurrencyManager unavailable logs a Warning with the lost amount
- `#include "Economy/VCurrencyManager.h"` added after `#include "Kismet/GameplayStatics.h"`
- **Access pattern:** `GetWorld()->GetGameInstance()->GetSubsystem<UVCurrencyManager>()` — null-safe via nested ternary guards on GetWorld() and GetGameInstance(); matches the pattern already used for VExperienceManager in the same function
- Log line now reads `[VEnemyCharacter] %s dropped %d Vethri.` (currency unit is Vethri per GDD)

**Sub-Phase 99D — Stale TODO Removal**
- `UVInCombatSkillMenuWidget::FillDamagePreview()` (UI/VInCombatSkillMenuWidget.cpp ~line 316) — removed misleading `// TODO: Replace bWouldBreakShield heuristic with VBreakSystem::HasElementShield().`; `HasElementShield()` was never designed and does not exist on VBreakSystem; Phase 97's `ShieldLayers.Contains(SkillElem)` query IS the correct final implementation; replaced with an explanatory comment confirming this
- IMPORTANT — `VBreakSystem::HasElementShield()` does NOT exist; never add it; `ShieldLayers.Contains(Element)` (TSet direct lookup) is the canonical shield-presence query
- IMPORTANT — `UVDataRegistry::Get(this)` may return null in PIE before `BP_DataRegistry` Blueprint subclass is configured in Project Settings → Game Instance; all three VShopWidget paths and the VTradeWidget path null-guard correctly and default to 0 gold (existing behavior) rather than crashing
- IMPORTANT — Enemy gold is routed exclusively through `VCurrencyManager::AddGold()` from this phase forward; do NOT add a parallel path through VInventoryComponent (the old Phase 12B TODO mentioned this — it was incorrect; VCurrencyManager IS the gold entry point per Phase 28)

---

### Phase 113 — Final Stub Closure

**No new files created.** Six targeted fixes across 6 existing files closing the last actionable TODO stubs accumulated since Phases 4–72.

**Fix A — VInventoryComponent.h + VBaseCharacter.cpp: Second weapon slot notification**
- `FOnWeaponSlotUnlocked` — new `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam` added to VInventoryComponent.h; `OnWeaponSlotUnlocked` `BlueprintAssignable` UPROPERTY added below `OnWeaponEquipped`
- `AVBaseCharacter::ApplyLandmarkBonus()` case 5 (VBaseCharacter.cpp) — replaced Phase 4 TODO with `FindComponentByClass<UVInventoryComponent>()->OnWeaponSlotUnlocked.Broadcast(1)`; log preserved
- New include: `Items/VInventoryComponent.h` in VBaseCharacter.cpp
- Design: VInventoryComponent's `EquipWeapon()` already self-gates on `CharacterLevel >= SecondWeaponSlotLevel`; no "enable" call is needed — the broadcast is exclusively for UI refresh (inventory screen reveals the second slot without polling)
- IMPORTANT — Blueprint inventory widget should bind `OnWeaponSlotUnlocked` in BeginPlay and use it only for visual reveal; the actual gate remains in EquipWeapon() — a companion without a slot-1 weapon simply can't equip there, the delegate fires for the UI only

**Fix B — VSkillNode.h + VSkillEffectExecutor.cpp: ForbiddenSelfDamagePercent wired**
- `VSkillNode.h` — added `float ForbiddenSelfDamagePercent = 0.15f` UPROPERTY in "Costs" category; `ClampMin=0, ClampMax=1`, `EditCondition = "NodeType == EVSkillNodeType::Forbidden"`; 0.15 default = 15% HP cost per GDD § 5.3
- `VSkillEffectExecutor.cpp` section 1 (damage effect block) — replaced `SelfDamagePercent = 0.0f` stub with `SkillNode->ForbiddenSelfDamagePercent`
- IMPORTANT — `ForbiddenSelfDamagePercent` defaults to 0.15 for all new Forbidden nodes; designers can lower it to 0 if a specific skill should have no self-cost, but must do so explicitly in the DataAsset

**Fix C — VSkillEffectExecutor.cpp: Perfect Mirror skill slot population**
- `ActivatePerfectMirror()` — replaced the Phase 51 TODO block with real `FindComponentByClass<UVSkillStateTracker>()` calls on both Owner and Attacker; `OriginalSkillSlots` captures owner's skills (for reference), `MirroredSkillSlots` captures attacker's `GetAvailableSkills()`; `OnMirrorActivated.Broadcast()` now passes the real `MirroredSkillSlots` array instead of an empty array
- `EndPerfectMirror()` — replaced Phase 51 TODO comment with an accurate explanation: VSkillStateTracker is the source-of-truth, no `SetActiveSkillNodes()` method is needed; clearing the arrays ends the mirror window cleanly
- New include: `VSkillStateTracker.h` in VSkillEffectExecutor.cpp
- Design decision: `GetAvailableSkills()` on `UVSkillStateTracker` returns only unlocked, battle-registered skills — the mirror correctly excludes skills the attacker has data for but hasn't unlocked yet
- IMPORTANT — `MirroredSkillSlots` is used read-only by VCombatComponent's action menu during `bMirrorSkillsActive`; it is never written back to the attacker's tracker; the attacker's skill data is completely unmodified by mirror

**Fix D — VSkillEffectExecutor.cpp: IsAlly/IsEnemy comment accuracy**
- `ResolveTargets()` ally/enemy identification block — replaced the "Phase 51 TODO: replace with explicit IsAlly()/IsEnemy()" comment with an accurate explanation: `ActorHasTag("PartyMember")` is the canonical final implementation; it correctly handles Perfect Mirror (caster is party member even while using enemy skills); "CombatEnemy" tag is the complementary enemy-side tag set by VBattleManager

**Fix E — VEquipmentWidget.cpp: BaseDamage comparison row**
- `BuildWeaponComparisonRows()` — replaced Phase 58 TODO comment with a new `BaseDamage` comparison block after the ATK row; reads `CurrentWeapon->BaseDamage` from the active slot and `WeaponData->BaseDamage` from the hovered weapon; uses the same `FMath::IsNearlyEqual` guard and `MakeComparisonRow` factory as the ATK row; localization key `"StatLabel_BaseDmg"` = "Base Dmg"
- Design: BaseDamage is an intrinsic weapon property (not a stat bonus), so it is compared directly without routing through `GetAggregateStatBonuses()` — two weapons with the same ATKBonus can still have different BaseDamage

**Fix F — VAchievementManager.cpp: Beacon count canonical constant**
- `AllBeaconsUnlocked()` — replaced `constexpr int32 TotalLeyBeaconCount = 31` (wrong, stale) with `ValdruunConstants::TotalLeyBeacons` (47, defined in VGameConstants.h); removed the Phase 38 TODO comment (Phase 38 is complete; TotalLeyBeacons is already the authoritative constant)
- IMPORTANT — `ValdruunConstants::TotalLeyBeacons` must be incremented in VGameConstants.h whenever a new `DA_LeyBeacon_*` DataAsset is created; the achievement manager reads it live, so no code change is needed at asset addition time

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

### Phase 100 — Enemy & Boss HP Bar Widgets

**New files (4):**
- `UVEnemyHPBarWidget` (UI/VEnemyHPBarWidget.h/.cpp) — UUserWidget (Abstract) hosted by UWidgetComponent on AVEnemyCharacter; floating Screen-space bar above enemy sprites; C++ owns data/state, Blueprint implements all visuals via BIEs
- `UVBossHPBarWidget` (UI/VBossHPBarWidget.h/.cpp) — UUserWidget (Abstract) managed by VHUD Blueprint as a viewport widget; full-width screen-space boss bar with phase dots, shield layers, and stagger flash

**VEnemyHPBarWidget interface:**
- `InitFromEnemy(AVEnemyCharacter*)` — caches TWeakObjectPtr, DisplayName, TotalShieldLayers; fires initial OnHPUpdated + OnShieldLayersChanged (snap, no animation)
- `UpdateHP(float CurrentHP, float MaxHP)` — computes NormalizedPercent, fires OnHPUpdated
- `NotifyShieldLayerBroken(int32 RemainingLayers)` — fires OnShieldLayersChanged
- `SetStaggered(bool)` — fires OnStaggerStateChanged
- `SetTargetHighlight(bool)` — fires OnTargetHighlightChanged
- BIEs: `OnHPUpdated`, `OnShieldLayersChanged`, `OnStaggerStateChanged`, `OnTargetHighlightChanged`

**VBossHPBarWidget interface:**
- `InitFromBoss(AVBossCharacter*)` — caches weak ptr, DisplayName, TotalShieldLayers; fires OnBossBarShown + OnBossHPUpdated + OnBossShieldsChanged + OnBossPhaseChanged(0, TotalPhases)
- `SetTotalPhases(int32)` — set separately by VHUD Blueprint after InitFromBoss (avoids including VBossSkillPhaseData.h in widget header)
- `UpdateBossHP(float, float)`, `NotifyPhaseTransition(int32)`, `NotifyShieldLayerBroken(int32)`, `SetBossStaggered(bool)`
- BIEs: `OnBossHPUpdated`, `OnBossPhaseChanged`, `OnBossShieldsChanged`, `OnBossStaggerStateChanged`, `OnBossBarShown`, `OnBossBarHidden`

**AVEnemyCharacter modifications (VEnemyCharacter.h/.cpp):**
- Constructor creates `UWidgetComponent* HPBarWidgetComponent` in `EWidgetSpace::Screen`, offset Z=120, draw size 180×36, no collision
- BeginPlay: sets widget class from `HPBarWidgetClass`, caches `HPBarWidget`, calls `HPBarWidget->InitFromEnemy(this)`
- Die(): hides `HPBarWidgetComponent` before Super call
- New UFUNCTIONs: `RefreshHPBar()`, `NotifyHPBarShieldBroken(int32)`, `NotifyHPBarStaggered(bool)`, `GetCurrentHP()`, `GetMaxHP()`, `GetCurrentShieldLayerCount()`
- UPROPERTYs: `HPBarWidgetComponent`, `HPBarWidgetClass` (EditAnywhere — assign WBP_EnemyHPBar in each enemy Blueprint), `HPBarWidget`
- `GetCurrentShieldLayerCount()` reads `BreakSystem->ShieldLayers.Num()` — public accessor needed because BreakSystem is protected

**VBattleManager modifications (VBattleManager.h/.cpp):**
- `FVOnBossHPChanged` delegate (TwoParams: CurrentHP, MaxHP) + `OnBossHPChanged` BlueprintAssignable UPROPERTY
- `GetBattleBossCharacter()` BlueprintPure — returns `BattleBossActor.Get()`
- `NotifyActionResolved(Attacker, Target)` end: Cast<AVBossCharacter> first → `OnBossHPChanged.Broadcast`; else Cast<AVEnemyCharacter> → `EnemyTarget->RefreshHPBar()`
- `NotifyBreakCompleted(Target, RemainingLayers)` end: same cast order → boss broadcasts OnBossHPChanged; enemy calls `NotifyHPBarShieldBroken` + `NotifyHPBarStaggered(true)` when RemainingLayers==0

**VGameConstants.h additions (Phase 100 block):**
- `EnemyHPBarWorldOffsetZ = 120.0f` — Z offset above sprite anchor
- `EnemyHPBarDrawWidth = 180.0f` — pixel width of floating bar
- `EnemyHPBarDrawHeight = 36.0f` — pixel height of floating bar
- `BossHPBarWidgetZOrder = 16` — above combat HUD (15), below skill preview (31)

**docs/blueprint-wiring-guide.md additions:** Part 20 — WBP_EnemyHPBar (180×36 UMG layout tree; STEP A/B/C editor wiring; target highlight via VTargetLockSystem delegate) and WBP_BossHPBar (fill-width×72h anchored BottomCenter; STEP A/B/C/D; VHUD Blueprint OnBattleStateChanged + OnBossHPChanged wiring)
**docs/blueprint-runtime-guide.md additions:** Flow 19 (Enemy HP bar update chain: skill → NotifyActionResolved → RefreshHPBar/OnBossHPChanged → widget BIE; shield-break and stagger-end sub-chains) and Flow 20 (Boss phase transition dot update: CheckPhaseTransition → VHUD OnTurnStarted → NotifyPhaseTransition → OnBossPhaseChanged)

- IMPORTANT — `HPBarWidgetClass` must be assigned in the Details panel of EACH enemy Blueprint; leaving it null is valid (no bar shown) — boss enemies should leave it null (VBossHPBarWidget handles those)
- IMPORTANT — Cast order in VBattleManager is always `Cast<AVBossCharacter>` FIRST, then `Cast<AVEnemyCharacter>` — AVBossCharacter extends AVEnemyCharacter; reversing the order routes all bosses through the enemy path
- IMPORTANT — `SetTotalPhases()` is called by VHUD Blueprint after `InitFromBoss()` — VHUD reads `GetBattleBossCharacter()->PhaseDataAssets.Num()` to get the count; this avoids including VBossSkillPhaseData.h in the widget header
- IMPORTANT — `EnemyHPBarWorldOffsetZ = 120.0f` is in world units (cm); adjust per enemy if a sprite is unusually tall or short — set on the `HPBarWidgetComponent` RelativeLocation.Z in the Blueprint editor
- IMPORTANT — Stagger-end must be driven externally: VBattleManager calls `NotifyHPBarStaggered(false)` at the end of the stagger window (when stagger expires and the enemy regains full turn speed); no automatic timer in the widget

---

### Phase 101 — Enchantment Slot System & Bond Recipe Auto-Learn

**Gap 1 — Bond Recipe Auto-Learn (~10-line fix)**
- `UVCraftingSystem` (Items/VCraftingSystem.h/.cpp) — two additions:
  1. `RegisterBondItemRecipe(FName RewardRecipeID, UVRecipeData* RecipeData)` UFUNCTION — call from `BP_DataRegistry::BeginPlay` for each companion bond recipe DA
  2. `HandlePersonalQuestCompleted(FName CompanionID, FName RewardRecipeID)` — UFUNCTION bound to `VPersonalQuestTracker::OnPersonalQuestCompleted` in `Initialize()`; calls `LearnRecipe()` on the registered DataAsset when a companion arc completes
- `BondItemRecipeRegistry TMap<FName, TObjectPtr<UVRecipeData>>` — private UPROPERTY storing registered assets
- Delegate binding in Initialize(): `PQT->OnPersonalQuestCompleted.AddDynamic(this, &UVCraftingSystem::HandlePersonalQuestCompleted)`
- `BondItemRecipeRegistry.Empty()` added to Initialize() alongside the existing KnownRecipes/DisciplineLevels clears
- New include: `Quests/VPersonalQuestTracker.h` in VCraftingSystem.cpp

**Gap 2 — Enchantment Slot System**
- **`VTypes.h`** — `EVEnchantmentType` enum added (None/Imprint/Weave/Binding)
- **`VGameConstants.h`** — Phase 101 block: `EnchantmentMaxSlotsHardCap = 3`, `EnchantmentWidgetZOrder = 35`, `EnchantmentHiredEnchanterCostMultiplier = 2.0f`
- **`VWeaponData.h`** — new `MaxEnchantmentSlots int32` UPROPERTY, `Category = "Enchantment"`, ClampMin=0 ClampMax=3, default=1
- **`VArmorData.h`** — same `MaxEnchantmentSlots` UPROPERTY added
- **`VEquipmentSlot.h`** — `MaxMPBonus float` field added to `FVEquipmentStatBonuses` (was missing; needed by Weave enchantments with `StatTag = "MaxMP"`)
- **`UVEnchantmentData`** (new Items/VEnchantmentData.h) — UDataAsset: EnchantmentID, DisplayName, Description, EVEnchantmentType; Imprint fields (ImprintATKBonus, ImprintMAGBonus); Weave fields (WeaveStatTag FName, WeaveStatBonus); Binding field (BindingRESBonus); RequiredEnchantingLevel (1–5), GoldCost, EnchantmentIcon, EnchantmentColor
- **`FVEnchantmentSlotIDs`** (defined in VEnchantmentSystem.h) — USTRUCT wrapping `TArray<FName> EnchantmentIDs`; UHT does not allow `TArray<FName>` as a direct TMap value in UPROPERTY
- **`UVEnchantmentSystem`** (new Items/VEnchantmentSystem.h/.cpp) — UGameInstanceSubsystem; state: `TMap<FName, TArray<TObjectPtr<UVEnchantmentData>>> AppliedEnchantments`; `TMap<FName, TObjectPtr<UVEnchantmentData>> EnchantmentRegistry`; key methods: `RegisterEnchantmentData`, `GetEnchantmentData`, `CanApplyEnchantment`, `GetAppliedEnchantments`, `GetUsedSlotCount`, `GetEnchantmentStatBonuses`, `ApplyEnchantment`, `RemoveEnchantment`, `ClearEnchantments`, `SaveToSaveData`, `LoadFromSaveData`; delegates: `OnEnchantmentApplied`, `OnEnchantmentRemoved`; `EVEnchantFailReason` enum for UI error display
- **`UVEnchantmentWidget`** (new UI/VEnchantmentWidget.h/.cpp) — Abstract UUserWidget at ZOrder 35; entry points `ShowEnchantmentsForWeapon(UVWeaponData*)` and `ShowEnchantmentsForArmor(UVArmorData*)`; C++ owns logic, Blueprint implements visuals via BIEs; weapon ItemKey = `WeaponData->GetFName()`, armor ItemKey = `ArmorData->ItemID`; implements `ConfirmApply()`, `ConfirmRemove()`, `SetSelectedEnchantment()`, `SetSelectedAppliedSlot()`; triggers `VStatRecalculationSystem::RecalculateAll` on protagonist after apply/remove
- **`VEquipmentComponent.cpp`** — `GetAggregateStatBonuses()` extended with Phase 101 enchantment block; queries `VEnchantmentSystem::GetEnchantmentStatBonuses(ItemKey)` for all 4 equipped slots and sums into `FVEquipmentStatBonuses`; no changes to VStatRecalculationSystem — enchantments fold into the existing Stage 2 pipeline transparently
- **`VValdruunSaveGame.h`** — `FVEnchantmentSaveData` struct (holds `TMap<FName, FVEnchantmentSlotIDs> EnchantedItems`); added `EnchantmentData FVEnchantmentSaveData` UPROPERTY at top-level save game class (same level as `CraftingData`)
- **`VSaveManager.cpp`** — `VEnchantmentSystem` collect block (after Enhancement System): `EncSys->SaveToSaveData(SaveGame->EnchantmentData.EnchantedItems)`; distribute block: `EncSysLoad->LoadFromSaveData(SaveGame->EnchantmentData.EnchantedItems)`; new include `Items/VEnchantmentSystem.h`
- **docs/blueprint-wiring-guide.md** — Part 21: WBP_EnchantmentPanel layout tree + STEP A/B/C/D + wiring checklist
- **docs/blueprint-runtime-guide.md** — Flow 21: Enchantment apply chain (ConfirmApply → SpendGold → ApplyEnchantment → RecalculateAll → GetEnchantmentStatBonuses → BIE); Flow 22: Bond recipe auto-learn chain (OnPersonalQuestCompleted → HandlePersonalQuestCompleted → LearnRecipe)

**IMPORTANT notes:**
- `FVEnchantmentSlotIDs` is the canonical wrapper for `TArray<FName>` as a TMap value in UPROPERTY — UHT rejects bare `TMap<FName, TArray<FName>>` in UPROPERTY context
- `ItemKey` for weapons = `UVWeaponData::GetFName()` (DataAsset object name, unique per asset); for armor = `UVArmorData::ItemID` (must be unique across all armor DataAssets — naming convention enforced by wiring guide)
- `RegisterEnchantmentData()` and `RegisterBondItemRecipe()` must be called from `BP_DataRegistry::BeginPlay` before any save load triggers `LoadFromSaveData`; both registrations are idempotent (safe to call multiple times)
- `GetEnchantmentStatBonuses()` returns a zeroed `FVEquipmentStatBonuses` for unenchanted items — zero overhead for items with no enchantments
- Enchantment Remove: removes enchantment permanently, no refund (by design per GDD §5.3); player must re-apply with a new enchantment

---

### Phase 102 — Armor & Accessory Data System

**No new gameplay logic.** Two new data-definition headers, one data-class extension, stat pipeline wiring, and registry support.

**New files (2):**
- `VAllArmorData.h` (Data/) — 33 body armor definitions; `FVArmorDef` POD struct, `VArmorIDs` FName namespace, `VArmorDefs` default-value namespace; 6 tiers (Iron→Null-forged) × 3 weight classes (heavy/medium/light) + 10 kingdom-flavored pieces + 3 named specials; follows exact `VAllItemsData.h` pattern
- `VAllAccessoriesData.h` (Data/) — 21 accessory definitions; `FVAccessoryDef` POD struct, `VAccessoryIDs` FName namespace, `VAccessoryDefs` default-value namespace; 4 stat focus categories (survivability/combat/magic/mobility) + 3 high-tier specials

**Extended files (4):**
- `VArmorData.h` — 4 new UPROPERTY fields in "Stats|Accessory" category: `ATKBonus`, `MAGBonus`, `MaxHPBonus`, `MaxMPBonus` (float, default 0); allows accessories to provide offense/survival bonuses without a separate class; DEF/RES/SPD stay primary armor stats, ATK/MAG/MaxHP/MaxMP are accessory primary stats (but all 7 are valid on any piece)
- `VEquipmentComponent.cpp` — `GetAggregateStatBonuses()` now reads all 7 stat fields from both Armor and Accessory slots; previously only read DEF/RES/SPD (Phase 77); ATK/MAGBonus are now additive with weapon ATK via the same pipeline; comment block updated to explain hybrid piece support
- `VDataRegistry.h` — added `UVArmorData` forward declaration; 3 new lookup UFUNCTIONs each for armor and accessories (`GetArmor`, `GetAllArmor`, `GetArmorByMaxLevel`, `GetAccessory`, `GetAllAccessories`, `GetAccessoriesByMaxLevel`); `AllArmorAssets` and `AllAccessoryAssets` TArray<TObjectPtr<>> UPROPERTYs for BP_DataRegistry population; private `ArmorMap` and `AccessoryMap` TMap fields; `BuildArmorMap()` and `BuildAccessoryMap()` private helpers; `ExpectedArmorMinCount = 33` and `ExpectedAccessoryMinCount = 21` validation constants
- `VDataRegistry.cpp` — added `#include "Items/VArmorData.h"`; `BuildAllMaps()` now calls `BuildArmorMap()` + `BuildAccessoryMap()`; `Deinitialize()` clears both new maps; `ValidateRegistry()` checks both new counts; full implementations for all 6 new lookup methods and both map builders

**Tier stat reference (sell prices are from VArmorDefs / VAccessoryDefs):**
- Iron (Lv1): Heavy DEF=8, Medium DEF=5/SPD=2, Light DEF=3/SPD=5/RES=4
- Bronze (Lv8): Heavy DEF=14, Medium DEF=10/SPD=3, Light DEF=6/SPD=6/RES=7
- Silver (Lv15): Heavy DEF=22, Medium DEF=16/SPD=4, Light DEF=10/SPD=8/RES=12
- Gold (Lv22): Heavy DEF=34, Medium DEF=26/SPD=5, Light DEF=16/SPD=10/RES=18
- Resonant (Lv30): Heavy DEF=48, Medium DEF=38/SPD=7, Light DEF=24/SPD=12/RES=26; 2 enchantment slots; light tier gains small MAGBonus
- Null-forged (Lv40): Heavy DEF=65/MaxHP=80, Medium DEF=52, Light DEF=32/RES=35/MaxMP=50; 3 enchantment slots

**Accessory stat reference:**
- Iron/Bronze: +8–25 ATK or MAG or MaxHP or MaxMP; +2–4 SPD
- Silver: +14–22 ATK/MAG, +80 MaxHP, +40 MaxMP
- Gold: +30–36 ATK/MAG, +120 MaxHP
- Resonant: LeylineAmber (+45 MAG +50 MaxMP); ResonantOrb (+30 ATK +30 MAG); 2 slots
- Null-forged: NullforgedFocusSeal (+55 MAG +80 MaxMP); 3 slots; best-in-slot caster

**Editor wiring (required before first playtest with equipment):**
1. Create `DA_Armor_<ArmorID>` DataAssets for each VArmorIDs entry — assign DEFBonus/RESBonus/SPDBonus per VArmorDefs values; set ValidSlot = Armor
2. Create `DA_Accessory_<AccessoryID>` DataAssets for each VAccessoryIDs entry — assign ATKBonus/MAGBonus/MaxHPBonus/MaxMPBonus per VAccessoryDefs values; set ValidSlot = Accessory
3. Open BP_DataRegistry → assign all DA_Armor_* to `AllArmorAssets`; all DA_Accessory_* to `AllAccessoryAssets`
4. ValidateRegistry() called automatically on PIE start — check Output Log for any count mismatches

IMPORTANT — `GetArmorByMaxLevel()` and `GetAccessoriesByMaxLevel()` use `RequiredLevel <=` (inclusive); shop widgets should call these to filter stock by zone chapter
IMPORTANT — `VethranMemoryFragment` has `MaxEnchantSlots = 0` and `GoldValue = 0` — it cannot be enchanted and cannot be sold; treat it as a key-item-adjacent accessory (but stored in the accessory slot, not inventory)
IMPORTANT — `ResonantMysticVestments` has both `MAGBonus = 8` and `MaxMPBonus = 30` — it is the only armor piece with Accessory-category stat bonuses by design; light-armor mage hybrid build support
IMPORTANT — `NullforgedEternalArmor` has `MaxHPBonus = 80` — it's not an accessory, but the pipeline now reads `MaxHPBonus` on armor too; no special handling needed, both slots read all 7 fields

---

### Phase 103 — Hit Feedback & Damage Numbers

**New files (2):**
- `UVHitFeedbackComponent` (Combat/VHitFeedbackComponent.h/.cpp) — UActorComponent; attach one to every combat character; drives a "HitFlashIntensity" scalar on the character's `UMaterialInstanceDynamic` over `HitFlashTickInterval` (0.033 s) repeating timers; `TriggerHitFlash(EVHitType)` is the single entry point; `CancelHitFlash()` silently resets material on death; `bTriggerCameraShake` (default false) enables camera shake on the protagonist only via `VCameraManager::NotifyHeavyAttackLanded()` / `NotifyStaggerOccurred()`; delegates `OnHitFlashStarted(EVHitType)` + `OnHitFlashEnded` for Blueprint portrait overlays and SFX

**VTypes additions — `EVHitType`:** None, Normal, Weakness, Critical, WeaknessCrit, Resisted, Stagger — defined in `VHitFeedbackComponent.h`

**VGameConstants.h additions (Phase 103 block):** `HitFlashTickInterval` (0.033f); `HitFlashDurationNormal` (0.10f), `HitFlashDurationResisted` (0.08f), `HitFlashDurationWeakness` (0.18f), `HitFlashDurationCritical` (0.18f), `HitFlashDurationWeaknessCrit` (0.26f), `HitFlashDurationStagger` (0.35f); `DamageNumberWidgetZOrder = 20`

**VBattleManager modifications (VBattleManager.h/.cpp):**
- `FVOnDamageDealt` — new `DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams` (Attacker, Target, DamageAmount int32, HitType EVHitType, ElementUsed EVElementType)
- `OnDamageDealt` — new `BlueprintAssignable` UPROPERTY; Blueprint VHUD binds this to acquire a pooled `UVDamageNumberWidget` and call `ShowDamageNumber()`
- `NotifyDamageResolved(const FVDamageResult&, EVElementType, AVBaseCharacter* Attacker, Target)` — new `BlueprintCallable` UFUNCTION; resolves `EVHitType` from `FVDamageResult.bWasWeakness/bWasCritical/bWasResisted` flags plus Stagger status check; calls `TriggerHitFlash()` on target; broadcasts `OnDamageDealt`
- New includes: `Combat/VHitFeedbackComponent.h` (EVHitType + TriggerHitFlash), `Combat/VDamageCalculator.h` (FVDamageResult), `UI/VDamageNumberWidget.h`

**VDamageNumberWidget.h — ALREADY EXISTS (Phase 55):** Phase 103 wires into it via `OnDamageDealt` delegate; the widget's `ShowDamageNumber()` / `EVDamageNumberType` / `GetElementDisplayColor()` APIs are unchanged; Blueprint pool manager calls `ShowDamageNumber()` when it receives the `OnDamageDealt` broadcast

**Blueprint wiring (Part 22):** VHUD Blueprint
1. Bind `OnDamageDealt` in `BeginPlay`
2. Handler: `AcquireFromPool()` → `UVDamageNumberWidget*`; map `EVHitType` → `EVDamageNumberType` (Weakness/Critical/WeaknessCrit → Critical; Resisted → Normal with grey tint; Stagger → Normal with blue tint); call `ShowDamageNumber(DamageAmount, MappedType, ElementUsed)`
3. `WBP_DamageNumber::OnDamageNumberReady()`: set Canvas Slot position from projected world location of Target actor; play fly-up/fade UMG animation; call `ReturnToPool()` at animation end

**Skill effect wiring:** After `VSkillEffectDamage` calls `VDamageCalculator::CalculateDamage()` and applies the result to the target's HP, it should call:
  1. `BattleManager->NotifyDamageResolved(Result, ElementUsed, Attacker, Target)` — hit flash + damage number
  2. `BattleManager->NotifyActionResolved(ElementUsed, StatusApplied, Attacker, Target)` — chain detection + HP bar

IMPORTANT — `NotifyDamageResolved` and `NotifyActionResolved` are TWO separate calls; one does NOT call the other; skill effects must call both in the order above
IMPORTANT — `EVHitType` is defined in `VHitFeedbackComponent.h` NOT in VTypes.h; include `Combat/VHitFeedbackComponent.h` wherever EVHitType is needed
IMPORTANT — `bTriggerCameraShake = true` must be set ONLY on the protagonist Blueprint's `VHitFeedbackComponent` — setting it on enemy/companion components would fire shake on every hit in a group fight (nauseating)
IMPORTANT — `UVDamageNumberWidget::ShowDamageNumber()` is called by Blueprint, NOT by `NotifyDamageResolved`; C++ only broadcasts the delegate; the pool logic stays 100% in Blueprint (Phase 55 design)

---

### Phase 104 — Weather Combat Modifiers

**New files (2):**
- `UVWeatherCombatModifier` (Combat/VWeatherCombatModifier.h/.cpp) — stateless utility UObject; all methods are static BlueprintPure/BlueprintCallable; no Tick, no UPROPERTYs; queries `UVWeatherSystem` for zone weather and maps (weather, element) → multiplier per the GDD § 3.1 table; `friend class UVBattleManager` grants access to `ResetBattleStartGuard()`

**Weather → element multiplier table (GDD § 3.1):**
- Rain: Water ×1.10, Fire ×0.90
- Storm: Air ×1.10, Fire ×0.90
- Snow: Ice ×1.10
- Blizzard: Ice ×1.10 (same bonus as Snow; stronger Slow side-effect)
- Sandstorm: Earth ×1.10
- Fog, Clear, Cloudy: ×1.0 (no modifier)

**`FVDamageParams` additions (VDamageCalculator.h):**
- `float WeatherMultiplier = 1.0f` — set by skill effects calling `GetDamageMultiplier()` before `CalculateDamage()`; defaults to 1.0 so all existing callers are backward compatible

**`FVDamageResult` additions (VDamageCalculator.h):**
- `bool bWasWeatherModified = false` — true when `WeatherMultiplier` differs from 1.0 by more than 0.001
- `float WeatherMultiplier = 1.0f` — stores the multiplier for Blueprint tooltip display ("Weather: +10%")

**VDamageCalculator.cpp — Step 8:** Final damage formula now includes `× Params.WeatherMultiplier` (Phase 104); result flags are populated after the multiplication

**VBattleManager.cpp modifications:**
- Include added: `Combat/VWeatherCombatModifier.h`, `World/VZoneManager.h`
- `InitiateCombat()`: calls `UVWeatherCombatModifier::ResetBattleStartGuard()` before collecting combatants — resets the Snow/Blizzard Slow once-per-battle guard at the start of each new encounter
- `BeginNextTurn()` round-wrap block (index == 0): calls `UVWeatherCombatModifier::ApplyWeatherTurnEffects(this, CurrentZoneID, AllCombatants)` via `UVZoneManager::GetCurrentZoneID()`; fires once per full ATB round

**`ApplyWeatherTurnEffects` behavior per weather:**
- Rain / Storm: clears `EVStatusEffect::Burn` from ALL combatants each round; Storm shares rain's Burn-clear because it "also brings heavy rain"
- Snow: applies `EVStatusEffect::Slow` (1 stack, 2 turns) to all combatants ONCE per battle (guarded by `bBattleStartWeatherApplied` static bool); non-flying exemption is a TODO for Phase 6 creature traits
- Blizzard: same as Snow but explicitly extends Slow to companions too (currently same code path until flying flag exists)
- Fog, Sandstorm, Clear, Cloudy: no turn-start effects

**VGameConstants.h additions (Phase 104 block):**
`WeatherRainWaterBonus` (1.10f), `WeatherRainFirePenalty` (0.90f), `WeatherStormAirBonus` (1.10f), `WeatherSnowIceBonus` (1.10f), `WeatherSandstormEarthBonus` (1.10f)

**Skill effect call order (VSkillEffectDamage):**
```
Params.WeatherMultiplier = UVWeatherCombatModifier::GetDamageMultiplier(
    this, VZoneManager::GetCurrentZoneID(), AttackElement);
FVDamageResult Result = UVDamageCalculator::CalculateDamage(Params);
```
The multiplier is set on `FVDamageParams` BEFORE calling `CalculateDamage()` — not after.

**VSkillPreviewWidget:** `FVDamageResult::WeatherMultiplier` is available for the "Weather: +10%" tooltip; read `Result.bWasWeatherModified` to decide whether to show the row.

IMPORTANT — `UVWeatherCombatModifier` is a plain `UObject` subclass (not a subsystem, not a component); never store a persistent pointer to it — call static methods directly
IMPORTANT — `bBattleStartWeatherApplied` is a `static bool` on the class (not per-instance); it is shared across all calls; `ResetBattleStartGuard()` MUST be called at every `InitiateCombat()` start or Snow/Blizzard Slow will never fire after the first encounter in a session
IMPORTANT — `ResetBattleStartGuard()` is private with `friend class UVBattleManager`; only VBattleManager may call it; do not make it public
IMPORTANT — Storm gets `Air +10%` (not Water); storm is electrostatic, not watery — it also gets `Fire -10%` because heavy rain accompanies storms
IMPORTANT — `GetMultiplierForWeather()` returns 1.0 for any combination not in the GDD table; do NOT add extra modifiers here without updating the GDD § 3.1 reference

---

### Phase 105 — Enemy Content Expansion

**No new files created.** Extended `VAllEnemiesData.h` with 30 enemy definitions covering 9 kingdoms that were under-represented after Phase 92's initial 38-enemy roster.

**Problem solved:** Phase 92 populated 38 enemies primarily for Firstaria, Rimvael Wardens, Embral Wardens, and the Archons. Mid-game kingdoms (Traderna, Aethori, non-Warden Rimvael, non-Warden Embral, Durmghal, Lumaveth, Ferakhul, Noxvael, Selmyra) had sparse or zero standard encounter coverage.

**New FName sub-namespaces added to `VEnemyIDs` (9):**
- `VEnemyIDs::Traderna` — RoadProwler, IronhideContract, MireRatSwarm
- `VEnemyIDs::Aethori` — GaleMantis, SkyshellTortoise, ThunderSprite, NullwindColossus
- `VEnemyIDs::Rimvael` — GlacierHatchling, FrostGolem, BlizzardStalker
- `VEnemyIDs::Embral` — EmberSalamander, MagmaCrab, AshforgedGuard
- `VEnemyIDs::Durmghal` — DeepTroll, FungalHorror, RiftbornColossus, VoidboreWyrm
- `VEnemyIDs::Lumaveth` — HollowDryad, LightWispSwarm, NullbarkTreant, RadiantConstruct
- `VEnemyIDs::Ferakhul` — PridelandsHunter, RuinFragment, AncientSentinel, SavageRiftstrider
- `VEnemyIDs::Noxvael` — ShadowOperative, MirrorPhantom, NightWarden
- `VEnemyIDs::Selmyra` — UndercroftRevenant, FragmentedKnight, VeilboundConsecrate

**Stat tier assignment (all at Chapter-appropriate Normal baseline):**
- E-tier (HP 110–130, ATK 20–26): RoadProwler, MireRatSwarm, GaleMantis, GlacierHatchling, EmberSalamander
- D-tier (HP 200–220, ATK 35–40): IronhideContract, SkyshellTortoise, ThunderSprite, FrostGolem, BlizzardStalker, MagmaCrab, DeepTroll, FungalHorror, HollowDryad, LightWispSwarm, PridelandsHunter, RuinFragment, ShadowOperative, MirrorPhantom, UndercroftRevenant, FragmentedKnight
- C-tier (HP 380–560, ATK 50–68): NullwindColossus, AshforgedGuard, RiftbornColossus, NullbarkTreant, RadiantConstruct, AncientSentinel, NightWarden, VeilboundConsecrate
- B-tier (HP 700, ATK 78): VoidboreWyrm, SavageRiftstrider

**Element coverage by kingdom:**
- Traderna: Earth + Shadow (trade route neutral ground, corruption seeping in)
- Aethori: Air + Shadow (mountain winds; NullwindColossus is Null-element)
- Rimvael: Ice (pure ice kingdom; BlizzardStalker exploits Blizzard weather modifier from Phase 104)
- Embral: Fire (volcanic; AshforgedGuard Warden-class C-tier)
- Durmghal: Earth + Shadow + Null (deep mines; VoidboreWyrm is Null-element B-tier)
- Lumaveth: Light + Null (holy forest; NullbarkTreant represents corruption spreading into Lumaveth)
- Ferakhul: Earth + Shadow (ancient ruins, pride-land apex predators)
- Noxvael: Shadow (espionage capital; all 3 enemies are Shadow-element operatives)
- Selmyra: Shadow + Light (ruined sacred kingdom; VeilboundConsecrate is Light-element C-tier)

**Total enemy roster after Phase 105:** 68 enemies (38 original + 30 new)

- IMPORTANT — `FVEnemyDef` stat fields are "editor reference values" — the authoritative runtime values live in `UVEnemyData` DataAssets; these constants tell Brenden what to enter in the UE5 editor
- IMPORTANT — `VoidboreWyrm` and `NullwindColossus` have `PrimaryElement = EVElementType::Null` — they bypass elemental resistances; place them in late-game encounters only (RequiredChapter ≥ 4)
- IMPORTANT — `NullbarkTreant` in Lumaveth has `NullShieldLayers = 1` (Light shield) — breaking it requires a Shadow skill; this is intentional for encounter design variety
- IMPORTANT — Noxvael enemies have `bHasPhases = false` — espionage-themed encounters end quickly (no drawn-out multi-phase fights); GDD espionage combat design principle
- IMPORTANT — All 30 new enemies follow the same `FVEnemyDef` POD struct field order as Phase 92 entries; `VAllEnemiesData.h` was not restructured, only appended

---

### Phase 106 — Combat Speed Toggle

**New files (2):**
- `UVCombatSpeedWidget` (UI/VCombatSpeedWidget.h/.cpp) — Abstract UUserWidget; small battle HUD button that cycles combat speed between 1×, 2×, and 3×; ZOrder 18 (`CombatSpeedWidgetZOrder`)

**VCombatSpeedWidget interface:**
- `CycleSpeed()` BlueprintCallable — advances through CombatSpeedSteps[] (1.0→2.0→3.0→1.0), calls `VGameSpeedManager::SetSpeedMultiplier(Combat, NextSpeed)`; reads raw multiplier so cycles during locked moments queue up the next speed correctly
- `GetCurrentSpeedMultiplier()` BlueprintPure — returns effective multiplier (1.0 during locks regardless of player setting)
- `GetSpeedDisplayText()` BlueprintPure — returns `FText` "1×", "2×", or "3×" for Blueprint label binding
- `IsSpeedLocked()` BlueprintPure — true during boss phase transitions, Burst Phase, Sevenfold Motif, etc.
- `OnCombatSpeedChanged(NewMultiplier)` BlueprintAssignable delegate — external systems can bind without polling
- BIEs: `OnSpeedChanged(NewMultiplier)`, `OnSpeedLocked()`, `OnSpeedUnlocked()` — Blueprint overrides for label refresh, button dim, and lock indicator
- `NativeConstruct()` caches VGameSpeedManager and binds `HandleGameSpeedChanged` to `OnGameSpeedChanged`; fires `OnSpeedChanged` immediately so the label is correct on first frame
- `NativeDestruct()` unbinds `HandleGameSpeedChanged` before destruction to prevent stale-pointer callbacks
- `bWasLockedLastFrame` private bool — detects lock-state transitions to fire the right BIE (OnSpeedLocked vs OnSpeedUnlocked vs OnSpeedChanged)

**VBattleManager modifications (VBattleManager.h/.cpp):**
- New forward decl: `class UVGameSpeedManager;`
- New `CycleSpeed()` BlueprintCallable — convenience wrapper over `VGameSpeedManager::SetSpeedMultiplier(Combat, ...)` for Blueprint bindings that have a BattleManager ref but not a SpeedManager ref; reads raw multiplier to cycle correctly during locks
- New `GetCombatSpeedMultiplier()` BlueprintPure — returns effective multiplier via VGameSpeedManager; returns 1.0 if unavailable; lets Blueprint speed widgets read from BattleManager without an extra subsystem ref
- `HandleTurnEnded()` — `ChainCheckTimerHandle` delay now computed as `BattleManagerChainCheckDelay / CombatSpeed`, clamped to `CombatSpeedMinDelay`; same for `StatusTickTimerHandle` with `BattleManagerStatusTickDelay / CombatSpeed`; speed read fresh on every timer set so it reflects mid-combat speed changes immediately; separate local vars (`CombatSpeedForStatus`) to keep reads explicit and avoid accidental sharing
- Include added: `Core/VGameSpeedManager.h`

**VGameConstants.h additions (Phase 106 block):**
- `CombatSpeedSteps[3] = { 1.0f, 2.0f, 3.0f }` — constexpr array of valid cycle values; VCombatSpeedWidget and VBattleManager::CycleSpeed() both iterate this array
- `CombatSpeedStepCount = 3` — avoids magic numbers at call sites
- `CombatSpeedWidgetZOrder = 18` — above enemy HP bars (16), below skill preview (31)

**Blueprint wiring:**
1. Add `WBP_CombatSpeedWidget` to the combat HUD at ZOrder 18 (corner placement, e.g. top-right)
2. In `BeginPlay`: call `InitialRefresh()` or just rely on `NativeConstruct` firing `OnSpeedChanged(1.0)`
3. Bind a Button `OnClicked` → `CycleSpeed()` (or map to an input action for controller)
4. Override `OnSpeedChanged(NewMultiplier)` → set button label text to `GetSpeedDisplayText()`
5. Override `OnSpeedLocked()` → set button `IsEnabled = false`, apply dimmed brush
6. Override `OnSpeedUnlocked()` → set button `IsEnabled = true`, restore brush; call `OnSpeedChanged(GetCurrentSpeedMultiplier())` to refresh label

- IMPORTANT — `CycleSpeed()` reads the raw multiplier (not effective) so cycling during a locked moment (boss phase, Burst Phase) correctly queues the next speed; the new setting takes effect when the lock ends via `OnGameSpeedChanged`
- IMPORTANT — `VGameSpeedManager::SetSpeedMultiplier(Combat, 3.0)` is valid — 3.0 is in the allowed set for the Combat context (defined in VGameSpeedManager's `ValidateSpeedValue()`); do NOT pass 4.0 or other values
- IMPORTANT — Both `ChainCheckTimerHandle` and `StatusTickTimerHandle` delays are now divided by the speed multiplier; they are already clamped to `CombatSpeedMinDelay (0.05s)` so they never reach zero even at extreme values
- IMPORTANT — `GetCombatSpeedMultiplier()` returns the EFFECTIVE multiplier (1.0 during locks); use `VGameSpeedManager::GetRawMultiplier(Combat)` if you need what the player has set regardless of lock state

---

### Phase 107 — Quest Waypoint System

**New files (6):**
- `AVQuestWaypointActor` (World/VQuestWaypointActor.h/.cpp) — level-placed invisible marker actor; `UBillboardComponent` (editor-visible, bHiddenInGame=true) as root, `USphereComponent` (proximity trigger, collision disabled by default); `ActivateWaypoint()` enables overlaps, `DeactivateWaypoint()` disables; `HandleProximityOverlap()` checks `IsA<AVProtagonist>()` before firing `OnProximityReached` delegate; `PrimaryActorTick.bCanEverTick = false`; `bIsActive bool` private state; tag convention: every placed actor must have `"QuestWaypoint"` actor tag
- `UVQuestWaypointSubsystem` (World/VQuestWaypointSubsystem.h/.cpp) — UGameInstanceSubsystem; binds to `VQuestManager::OnTrackedQuestChanged(FName QuestID)`; calls `GetActiveObjectiveIndex(QuestID)` then reads `QuestData->ObjectiveLocations[index]`; `TransitionToWaypoint()` deactivates old actor, TActorIterator finds new actor by WaypointID tag, activates it, binds proximity callback, broadcasts `OnActiveWaypointChanged`; `FindWaypointActorByID()` iterates actors with `"QuestWaypoint"` tag; `HandleWaypointProximityReached()` re-broadcasts `OnWaypointProximityReached` upward
- `UVQuestWaypointWidget` (UI/VQuestWaypointWidget.h/.cpp) — Abstract UUserWidget; caches `UVQuestWaypointSubsystem` in `NativeConstruct`; `CompassUpdateTimerHandle` repeating at `WaypointArrowUpdateInterval (0.1 s)`; `TickCompassUpdate()` compares `WaypointZoneID` vs `VZoneManager::GetCurrentZoneID()` → arrow mode or hint mode; angle computed via `FVector::DotProduct + Atan2(CrossZ, Dot)` on XY plane (protagonist forward vs. direction to waypoint); BIEs: `OnCompassArrowUpdated(float AngleDegrees, float DistanceMeters)`, `OnArrowModeActivated()`, `OnHintModeActivated(FText)`, `OnWaypointHidden()`, `OnProximityReached()`

**Modified files (2):**
- `VQuestData.h` — added `FVQuestObjectiveLocation` USTRUCT before `UVQuestData`; added `TArray<FVQuestObjectiveLocation> ObjectiveLocations` UPROPERTY to `UVQuestData` (parallel with ObjectiveIDs); `FVQuestObjectiveLocation` fields: `WaypointActorID FName`, `WaypointZoneID FName`, `ZoneHintName FText`
- `VGameConstants.h` — Phase 107 block: `WaypointProximityRadius (800.0f cm)`, `WaypointArrowUpdateInterval (0.1f s)`, `WaypointCompassWidgetZOrder (19)`

**Design decisions:**
- No floating 3D world-space markers (GDD §5.2); compass direction only
- `WaypointZoneID == NAME_None` = no zone restriction, always show arrow
- Arrow angle = signed Atan2(CrossZ, Dot) on XY plane — correct regardless of camera rotation
- `TickCompassUpdate()` runs every 0.1 s (timer), not every frame — avoids TActorIterator<AVProtagonist> on tick
- `bWasLockedLastFrame` pattern NOT used here (no speed lock needed for compass); the timer continues during speed locks (it is not combat-speed-sensitive)

**Blueprint wiring:** WBP_QuestWaypointCompass; Part 24 in blueprint-wiring-guide.md; Flow 24 in blueprint-runtime-guide.md

- IMPORTANT — Every placed `AVQuestWaypointActor` must have the `"QuestWaypoint"` actor tag in the Details panel; without it `FindWaypointActorByID()` skips it
- IMPORTANT — `ObjectiveLocations` is parallel with `ObjectiveIDs`; if `ObjectiveLocations` is shorter than `ObjectiveIDs`, trailing objectives silently get no waypoint (treated as NAME_None)
- IMPORTANT — `HandleTrackedQuestChanged(FName QuestID)` matches the existing `FOnTrackedQuestChanged` delegate signature (one param, FName only); objective index is read separately via `GetActiveObjectiveIndex(QuestID)` — do NOT add a two-param override to the delegate
- IMPORTANT — `ProximitySphere` radius is set again in `ActivateWaypoint()` in case the designer changed `ProximityRadius` UPROPERTY in the editor after construction (ensures the sphere matches the property value at activation time)
- IMPORTANT — `TWeakObjectPtr<AVQuestWaypointActor> ActiveWaypointActor` in the subsystem — weak because the actor is level-placed (not owned by the subsystem) and may be GC'd on level unload; always check `.IsValid()` before dereferencing

---

### Phase 108 — Camp Rest System

**New files (4):**
- `UVCampRestSystem` (World/VCampRestSystem.h/.cpp) — UGameInstanceSubsystem; field rest mechanic per GDD §7.4; caches 5 subsystems in Initialize(); `CanRest()` has 3 gates (battle active, safe zone, dungeon bForbidCampRest); `BeginCampRest()` restores HP/MP + rolls dawn encounter + broadcasts delegates; `RestorePartyHPMP()` uses CeilToInt to avoid zero-HP edge cases; `RollAndTriggerDawnEncounter()` uses FRandRange vs difficulty-scaled threshold
- `UVCampRestWidget` (UI/VCampRestWidget.h/.cpp) — Abstract UUserWidget at ZOrder 45; `FVCampRestMemberPreview` USTRUCT for per-member HP/MP before/after display; `GetPartyRestPreview()` iterates protagonist+companions via TActorIterator; `ConfirmRest()` re-checks CanRest() at confirm time; `HandleCampRestComplete()` is one-shot (removes dynamic binding after firing); BIEs: `OnRestConfirmed`, `OnRestComplete(bHad, Gold)`, `OnWidgetDataReady`

**Modified files (5):**
- `VGameConstants.h` — Phase 108 block: `CampRestDawnEncounterChanceNormal` (0.20f), `CampRestDawnEncounterChanceNullborn` (0.35f), `CampRestDawnGoldMin` (12), `CampRestDawnGoldMax` (40), `CampRestWidgetZOrder` (45)
- `AVDungeonZone.h` — added `bForbidCampRest bool` UPROPERTY (default `true`) in "Zone" category; `CanRest()` iterates dungeon zones checking `bHasBeenEntered && bForbidCampRest`; designers set to `false` on safe-room floors
- `UVEncounterData` (Spawning/VEncounterData.h) — added `ZoneGroupID FName` UPROPERTY; used by `GetRandomEncounterForZone()` to filter candidates; NAME_None = not bound to any zone (scripted-only)
- `UVEncounterManager` (Spawning/VEncounterManager.h/.cpp) — added `RegisterEncounterAsset(UVEncounterData*)` BlueprintCallable (idempotent); `GetRandomEncounterForZone(FName ZoneID)` BlueprintPure — filters `RegisteredEncounterAssets` by `ZoneGroupID` and `bIsBossEncounter=false`, returns a random match; `RegisteredEncounterAssets TArray<TObjectPtr<UVEncounterData>>` private UPROPERTY keeps assets alive

**BP wiring guide:** Part 25 (WBP_CampRestWidget)
**BP runtime guide:** Flow 25 (Camp Rest Sequence: confirm → night fade → restore → dawn roll → OnRestComplete)

- IMPORTANT — `RegisterEncounterAsset()` must be called from `BP_DataRegistry::BeginPlay` for every `DA_Encounter_*` asset, AND `ZoneGroupID` must be set on each DataAsset in the editor before dawn encounters can fire
- IMPORTANT — `GetCurrentDawnEncounterChance()` and `GetCurrentRestorePercent()` are live-read at rest time — difficulty changes between menu-open and confirm are reflected correctly
- IMPORTANT — Dawn encounter uses `AmbushChance = 1.0f` set directly on the EncounterData object before calling `InitiateEncounter()` — enemies always act first (simulates surprise attack); note this mutates the DataAsset for the duration of the encounter
- IMPORTANT — `bForbidCampRest = true` is the default on `AVDungeonZone` — ALL dungeon zones forbid camping unless the designer explicitly sets it to `false`; this is intentional
- IMPORTANT — Camp rest DOES NOT restore Waystone charges — that is inn-rest-only per GDD §7.4
- IMPORTANT — `GetRandomEncounterForZone()` returns `nullptr` if no registered non-boss encounters exist for the zone; `RollAndTriggerDawnEncounter()` treats nullptr as a peaceful wakeup (graceful degradation — no crash)

---

### Phase 109 — Stagger Celebration System

**New files (2):**
- `UVStaggerCelebrationSystem` (Combat/VStaggerCelebrationSystem.h/.cpp) — UGameInstanceSubsystem; manages the "payoff moment" when all Null Shield layers are broken; C++ owns timing + dispatch, Blueprint owns all visual effects (Niagara particles, radial blur MPC, camera shake)
- `FVStaggerCelebrationParams` (defined in VStaggerCelebrationSystem.h) — USTRUCT bundling `Target`, `TotalShieldCount`, `LastBreakElement` for the `TriggerCelebration()` call

**VStaggerCelebrationSystem design:**
- `Initialize()` — caches `UVGameSpeedManager`; the locked-moment system ensures the celebration plays at 1× speed even if the player has set 2× or 3× combat speed
- `TriggerCelebration(Params)` — starts `NotifyLockedMomentStarted("StaggerCelebration")`, broadcasts `OnStaggerCelebrationStarted(Target, NumShields, LastElement)`, sets one-shot `FTimerHandle` for `StaggerCelebrationDurationSeconds` (0.6 s)
- **Reentrancy guard:** if a second stagger fires while a celebration is active (chain reaction), `TriggerCelebration()` extends the existing timer instead of calling `NotifyLockedMomentStarted` a second time — prevents double-locking VGameSpeedManager
- `ForceEndCelebration()` — called by `VBattleManager::ClearCombatState()`; always releases the locked moment even if the timer hasn't fired (prevents permanent speed lock on battle end mid-celebration)
- `OnCelebrationTimerFired()` — private; calls `NotifyLockedMomentEnded("StaggerCelebration")`, broadcasts `OnStaggerCelebrationEnded(Target)`, resets state
- Delegates: `FVOnStaggerCelebrationStarted` (ThreeParams: Target, NumShieldsShattered, LastBreakElement) + `FVOnStaggerCelebrationEnded` (OneParam: Target)

**Modified files (4):**
- `VBreakSystem.h/.cpp` — added `GetBaseShieldCount()` BlueprintPure returning `BaseShieldConfiguration.Num()` (total layers at battle start, after difficulty modifier); used by VBattleManager to scale VFX intensity
- `VBattleManager.h` — added `CachedStaggerCelebration TObjectPtr<UVStaggerCelebrationSystem>` UPROPERTY; extended `NotifyBreakCompleted()` signature to accept `EVElementType BreakElement = EVElementType::Null` as a third parameter (Blueprint callers passing 2 args still work via the default)
- `VBattleManager.cpp` — `Initialize()` caches `VStaggerCelebrationSystem`; `NotifyBreakCompleted()` calls `TriggerCelebration()` after HP bar update with target, base shield count, and break element; `ClearCombatState()` calls `ForceEndCelebration()` before clearing combatant arrays
- `VGameConstants.h` — Phase 109 block: `StaggerCelebrationDurationSeconds` (0.6f), `StaggerRadialBlurPeak` (0.35f), `StaggerCameraShakeScaleSmall` (0.6f), `StaggerCameraShakeScaleLarge` (1.2f), `StaggerLargeShakeThreshold` (3)

**Blueprint wiring (VHUD Blueprint):**
1. Bind `OnStaggerCelebrationStarted` in BeginPlay
2. Handler: spawn `NS_ShieldShatter` Niagara system at `Target->GetActorLocation()`; tint to `LastBreakElement` element color
3. Compute shake scale: `TotalShieldCount >= StaggerLargeShakeThreshold` → use `StaggerCameraShakeScaleLarge`, else `StaggerCameraShakeScaleSmall`; call `PlayWorldCameraShake` with that scale
4. Set `MPC_CombatPostProcess.RadialBlurIntensity = StaggerRadialBlurPeak`; play a timeline lerping it back to 0 over ~0.4 s
5. Bind `OnStaggerCelebrationEnded` to ensure `RadialBlurIntensity` is reset to 0 if the timeline is still running when the window ends

- IMPORTANT — `StaggerCelebrationDurationSeconds` (0.6 s) is the locked-moment window; Blueprint VFX timelines must complete within this duration — anything that runs past it will continue but combat speed will resume normally
- IMPORTANT — `NotifyBreakCompleted(Attacker, Target, BreakElement)` — the third param defaults to `EVElementType::Null`; existing Blueprint callers passing only 2 args continue to compile; new call sites should pass the actual skill element for correct particle tinting
- IMPORTANT — `GetBaseShieldCount()` returns the count AFTER the difficulty modifier (e.g. Easy reduces by 1, Hard adds 1); on Nullborn difficulty a 3-shield enemy has `GetBaseShieldCount() == 4`; this is correct — we want the VFX to reflect what the player actually had to break
- IMPORTANT — `ClearCombatState()` calls `ForceEndCelebration()` BEFORE clearing `AllCombatants` — `ForceEndCelebration` may broadcast `OnStaggerCelebrationEnded(Target)` to Blueprint; the Target weak pointer is valid at this point

---

### Phase 110 — TODO/Stub Closure

**No new files created.** Targeted edits across 7 existing files to close the highest-impact deferred stubs accumulated over Phases 18–98.

**Fix 1 — VBaseCharacter: Equipment stat bonuses wired (Phase 22 blocker)**
- `VBaseCharacter.cpp::GetStatWithModifiers()` — replaced the Phase 22 TODO stub with `FindComponentByClass<UVEquipmentComponent>()` → `GetAggregateStatBonuses()`; all 7 stat fields (ATK/DEF/MAG/RES/SPD/MaxHP/MaxMP) now fold into the live stat pipeline; `CurrentHP/MP` clamped to new `MaxHP/MaxMP` after bonuses applied
- The Phase 22 TODO said "blocked until VEquipmentComponent is a UPROPERTY" — `FindComponentByClass<T>()` works without a stored UPROPERTY since the component is already in the actor's component array; no new UPROPERTY needed
- New include: `Items/VEquipmentComponent.h` added to VBaseCharacter.cpp

**Fix 2 — VShopkeeperComponent: DataRegistry gold value + rotating stock (Phase 48/28 stubs)**
- `SellToPlayer()` and `BuyFromPlayer()` — replaced `const int32 BaseValue = 0` stubs with `ResolveGoldValue(ItemID)` calls; shop transactions now use real item gold values
- `ResolveGoldValue(FName ItemID)` — new private method; tries `UVDataRegistry::Get(this)->GetItem()`, then `->GetWeapon()`, then `->GetArmor()` in order, returning `GoldValue` from whichever matches; returns 0 with Warning log if none found; covers consumables, key items, weapons, and armor in a single code path
- `RefreshStock()` — replaced the no-op stub with a Fisher-Yates shuffle of `RotatingStockIDs`, sampling `ShopRotatingStockDisplayCount (6)` entries into `ActiveRotatingStock`
- `GetFilteredInventory()` — appended `ActiveRotatingStock` at the end (after the BlackMark check) with a `Num() > 0` guard; rotating items are now visible like permanent stock
- New private UPROPERTYs on VShopkeeperComponent: `RotatingStockIDs TArray<FName>` (EditAnywhere — full pool assigned in editor) and `ActiveRotatingStock TArray<FName>` (BlueprintReadOnly — current sampled subset)
- New includes: `Data/VDataRegistry.h`, `Items/VItemData.h`, `Items/VWeaponData.h`, `Items/VArmorData.h`

**Fix 3 — VCompanion: Component creation wired (Phases 18/22/26 stubs)**
- `VCompanion.cpp` — replaced the three `// Phase N: CreateDefaultSubobject<T>` comment-stubs with real `CreateDefaultSubobject<>` calls: `AnimationState`, `EquipmentComponent`, `SkillStateTracker` now created in the constructor
- Replaced three "TODO include" comment stubs with real includes: `Characters/VAnimationStateComponent.h`, `Items/VEquipmentComponent.h`, `Classes/VSkillStateTracker.h`
- `VCompanion.h` — uncommented `TObjectPtr<UVEquipmentComponent> EquipmentComponent` and added `UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")` to match AnimationState and SkillStateTracker

**Fix 4 — VStatBreakdownWidget: Armor/accessory bonus rows (Phase 70 stub)**
- `VStatBreakdownWidget.cpp::GetEquipmentBonus()` — extended past weapon ATK only; after the weapon loop, calls `FindComponentByClass<UVEquipmentComponent>()→GetAggregateStatBonuses()` and routes DEF/RES/SPD/MAG/MaxHP/MaxMP from armor+accessories+enchantments into the displayed breakdown; ATK is skipped (already counted by the weapon loop above)
- New include: `Items/VEquipmentComponent.h`
- The "Flat bonus from equipped weapons — expand when armor slots are added" comment was accurate; armor slots now exist (Phase 102)

**Fix 5 — VStatBreakdownWidget: Stale TODO comment cleaned**
- Section 6 "Active buff modifier" — replaced the "Phase 70 TODO: VBuffStackManager does not exist yet" comment with an explanatory note: VActiveBuffPanelWidget (Phase 98) handles active buff display separately; breakdown widget shows only structural stat sources, not transient combat buffs

**Fix 6 — VBurstSystem.h: Stale Phase 4 TODO comments cleaned**
- Class header comment and `GetBurstPhaseDuration()` doc comment — replaced two "Phase 4 TODO: Replace with VDifficultySubsystem call" notes with accurate references to Phase 94's live implementation in VBurstSystem.cpp

**Fix 7 — VActiveBuffPanelWidget.h: Stale TODO comment cleaned**
- `FVActiveBuffEntry` doc comment — replaced "Currently a stub — VBuffStackManager does not exist yet" with an accurate reference to Phase 98 wiring

**VGameConstants.h additions (Phase 110 block):**
- `ShopRotatingStockDisplayCount = 6` — how many items RefreshStock() samples from RotatingStockIDs into ActiveRotatingStock each chapter transition

**VGameConstants.h correction:**
- `BestiaryTotalEntryCount` — changed from `0` (Phase 22 placeholder) to `68` (actual enemy count after Phase 105 expansion); comment updated to say "increment when a new DA_Bestiary_ asset is added"

- IMPORTANT — `ResolveGoldValue()` tries item → weapon → armor in order; items not yet assigned a DataAsset in the editor return 0 gold (graceful fallback per Phase 99 precedent)
- IMPORTANT — `RotatingStockIDs` defaults to empty; `RefreshStock()` is a no-op on shops with no rotating pool (the `Num() == 0` early return); call `RefreshStock()` from `BP_VFettlewickScheduler` or `VGameFlowManager::HandleChapterTransition()` on each chapter change
- IMPORTANT — `ActiveRotatingStock` is NOT saved — it is a session-only cache; shops restock fresh on each load/chapter transition, which is the intended design (GDD § 8.2 "stock refreshes on chapter transitions")
- IMPORTANT — `VCompanion` now creates all three components in the constructor; Blueprint companion subclasses that previously assigned NULL to any of these must be updated in the editor to not override the defaults
- IMPORTANT — Weapon ATK is NOT double-added in VStatBreakdownWidget: the weapon loop adds `Weapon->ATKBonus` to `TotalBonus`; the VEquipmentComponent block skips ATK entirely (`default: break`); DEF/RES/SPD/MAG/HP/MP come only from the aggregate path

---

### Phase 111 — Combat Feedback Completion

**No new files created.** Three targeted edits across three existing files. Phase 111 closes the last advisory scoring stubs and the last stat-breakdown display gap.

**Fix 1 — VTacticalAdvisorSystem: Weapon element match scoring (+2)**
- `VTacticalAdvisorSystem.h` — added `CompanionRaceElementMap TMap<FName, EVElementType>` UPROPERTY (BlueprintReadOnly, "Advisory|Internal"); removed "(stub)" annotations from `FVCompanionRecommendation::Score` comment and class docstring scoring formula lines
- `VTacticalAdvisorSystem.cpp` — added includes: `Characters/VCompanion.h`, `Items/VInventoryComponent.h`, `Items/VWeaponData.h`, `EngineUtils.h`
- `Initialize()` — `CompanionRaceElementMap` populated before `ClassElementMap`: all 8 companions mapped to their origin-kingdom racial element (Keth=Earth, Seriva=Water, Voss=Ice, Sylara=Light, Cassin=Shadow, Talvara=Fire, Essa=Air, Davan=None)
- `ScoreCompanion()` — new block after `AdvisoryScoreEasyOffensiveBonus` check, before AvoidElements penalty: iterates `TActorIterator<AVCompanion>` matching by `CompanionID`, reads `VInventoryComponent::GetEquippedWeapon(SlotIdx)` for both slots, adds `AdvisoryScoreWeaponMatch (+2)` if `Weapon->ElementType` is in `ThreatData->RecommendedElements`; benched companions not spawned in level silently skip (graceful fallback)
- Uses `UVWeaponData::ElementType` (not WeaponElement — confirmed field name); guards on `ElementType != EVElementType::None`; breaks after first matching slot to avoid double-scoring dual-wielders; sets `ReasonText` to "Companion's weapon is effective here." if ReasonText was empty

**Fix 2 — VTacticalAdvisorSystem: Racial passive scoring (+1)**
- `ScoreCompanion()` — new block after weapon match block: looks up `CompanionRaceElementMap.Find(CompanionID)`, guards on `RaceElem != EVElementType::None && RaceElem != ClassElem`; the `RaceElem != ClassElem` guard prevents double-scoring when a companion's racial element matches their class element (e.g. Cassin: Voidtracker class=Shadow/Null, racial=Shadow — treated separately); adds `AdvisoryScoreRacialPassive (+1)` if `ThreatData->RecommendedElements.Contains(RaceElem)`
- No new constants needed — `AdvisoryScoreWeaponMatch=2` and `AdvisoryScoreRacialPassive=1` already existed in `VGameConstants.h` (Phase 72)

**Fix 3 — VTurnOrderWidget: Stale Phase 35 stub comment cleaned**
- `VTurnOrderWidget.cpp::InitializeForBattle()` — replaced the stale `// Phase 35 stub — intent icon system not yet implemented` comment with an accurate description: "Apply initial intent icons — reads enemy pending intent from GetPendingIntentType(), gated by difficulty: WovenPath=all shown, Unveiled=earned intel only, Nullborn=none."
- `RefreshIntentIcons()` itself was already fully and correctly implemented since Phase 33/75 — the "stub" was only a comment in the call site, not in the implementation

**Fix 4 — VStatBreakdownWidget: Active buff modifier rows (section 6)**
- `VStatBreakdownWidget.cpp` — included `Combat/VBuffStackManager.h` and `Combat/VBuffData.h` (for `EVStatType`)
- Section 6 "Active buff modifier" in `PopulateForStat()` — replaced the comment-only placeholder with real VBuffStackManager logic:
  1. `FindComponentByClass<UVBuffStackManager>()` + `ActiveBuffs.Num() > 0` guard (no rows during most exploration)
  2. Inline switch maps `EVCharacterStatID` → `EVStatType` (ATK/DEF/SPD/MAG/RES/HP/MP; default `bStatMapped=false` skips EVCharacterStatID::None)
  3. `GetTotalStatModifier(TargetStatType)` → appended as `bMultiplier=true` row labelled "Active Buff (modifier)" if non-zero
  4. `GetTotalFlatBonus(TargetStatType)` → appended as `bMultiplier=false` row labelled "Active Buff (flat bonus)" if non-zero
- Both rows use `FMath::IsNearlyZero()` guards so zero-contribution buffs never generate empty rows
- Design: both rows can appear simultaneously for buffs that apply both a multiplier and a flat bonus; each buff type shows its own row for clarity

- IMPORTANT — `VHalfRaceComponent` is protagonist-only; companions have no racial data on their component tree; `CompanionRaceElementMap` in `VTacticalAdvisorSystem` is the canonical source for companion racial elements — do NOT try to call `FindComponentByClass<UVHalfRaceComponent>()` on companion actors
- IMPORTANT — Benched companions (not currently spawned in the level) are correctly handled: `TActorIterator<AVCompanion>` simply finds nothing, the weapon match block fires no score, and the advisory continues — this is the intended fallback per GDD party-bench design
- IMPORTANT — `EVStatType` (in VBuffData.h) and `EVCharacterStatID` (in VBaseCharacter/VTypes) are two separate enums; VBuffStackManager's API uses `EVStatType`; VStatBreakdownWidget's `PopulateForStat()` receives `EVCharacterStatID`; the inline switch in section 6 is the canonical mapping between them
- IMPORTANT — `GetTotalStatModifier()` returns a signed fractional value (0.25 = +25%, −0.10 = −10%); it passes directly as `Value` to `AppendLine` with `bMultiplier=true`; the existing `AppendLine` color logic already handles negative multipliers as red — no special case needed

---

### Phase 112 — Character Systems Completion

**No new files created.** Three targeted edits across three existing files closing the last class-system stubs.

**Fix 1 — VSkillNode.h: Spiritcaller summon fields added**
- Forward declaration `class AVBaseCharacter;` added before the UCLASS (matches the pattern in VSkillEffectSummon.h)
- New "Summon" UPROPERTY category with three fields:
  - `bIsSummonSkill bool` (default false) — designer toggle; only set on Spiritcaller DataAssets
  - `SpiritBeastClass TSubclassOf<AVBaseCharacter>` (EditCondition bIsSummonSkill) — the BP_SpiritBeast_* subclass to spawn
  - `MaxSpiritBeasts int32` (ClampMin=1, ClampMax=6, EditCondition bIsSummonSkill) — per-skill cap; Spirit Confluence bypasses this via bConfluenceOverride
- All non-Spiritcaller skills leave `bIsSummonSkill = false`; the new fields are zero-cost for all other skill assets

**Fix 2 — VSkillEffectExecutor.cpp: Section 6 summon wiring**
- Replaced the "Phase 51 TODO" stub with a real `if (SkillNode->bIsSummonSkill)` block
- Creates `UVSkillEffectSummon* SummonEffect = NewObject<>(GetTransientPackage())`; sets `SpiritBeastClass`, `MaxActiveSpiritBeasts`, and `bConfluenceOverride = bConfluenceActive`
- Null-guards on `SpiritBeastClass` with a clear editor-actionable Warning log; non-null path adds to Effects array normally
- `VSkillEffectSummon::Execute()` was already fully implemented since Phase 50 — this fix is the missing bridge from DataAsset data to that execution path

**Fix 3 — VProtagonist.cpp: Maren origin closure (case 3)**
- Added `#include "Quests/VQuestManager.h"` (Phase 112 comment in include block)
- Replaced `+3 Tidegate standing (placeholder)` with two operations:
  1. `CityStanding->ModifyStanding(VCityIDs::Tidegate, 5)` — raised from +3 to +5 to match the other three origins for balance
  2. `QuestMgr->SetFlag("Protagonist_MarenDeepDiverAccess", 1)` — gates entry to the Tidegate underwater city (Deepmarket Thalweg) without completing the introductory dive quest; VDungeonZone lock gates check this flag
- Removed Phase 6 TODO comment

- IMPORTANT — `bIsSummonSkill = false` is the default on all skill nodes; adding these fields to VSkillNode.h does not change existing DataAsset behavior — the new fields appear as unchecked in the UE5 Editor and the executor block is guarded by `bIsSummonSkill`
- IMPORTANT — `SpiritBeastClass` must be assigned in the DataAsset editor for every Spiritcaller skill with `bIsSummonSkill = true`; leaving it null logs a Warning with the NodeID and silently skips the summon (no crash)
- IMPORTANT — `Protagonist_MarenDeepDiverAccess` flag is set once at character creation (CompleteCharacterCreation) and saved via VSaveManager's existing flag persistence path (VQuestManager decision flags are saved in `CollectSaveData`); no additional save wiring needed
- IMPORTANT — Maren-origin standing is now +5 (not +3); the previous +3 was a placeholder; all four origins now grant equivalent reputation weight (+5 city standing or +5 Unveiled Marks) for balance


---

### Phase 114 — Development Gap Closure Prep

**New files (2):**
- `docs/development-gap-closure.md` — engine-facing acceptance checklist for the Firstaria vertical slice; includes Blueprint wiring matrix, DataRegistry/static-data validation notes, save/load coverage matrix, TODO marker policy, and non-UE readiness commands.
- `tools/valdruun_readiness_check.py` — text-only Python readiness checker that runs without Unreal; checks TODO/STUB categories, static data namespace/count drift, and Blueprint-facing header surface hotspots.

**Static-data fixes:**
- `VDataRegistry.h` — aligned stale expected counts with the current static data headers: items 43, weapon assets 69 minimum, enemies 69 minimum, armor 31, accessories 22.
- `VAllNPCsData.h` — added missing `VNPCDefs::HearthpostContact` entry for `VNPCIDs::GuildContacts::HearthpostContact` so the Guild Contact ID namespace and definition namespace both have 30 entries.

**Stale comment cleanup:**
- `VAchievementManager.h` — MemoryKeeper beacon comment now points to `ValdruunConstants::TotalLeyBeacons`.
- `VCompanion.h` — removed stale future-phase wording for components that Phase 110 now creates in the constructor.
- `VActiveBuffPanelWidget.h` and `VStatBreakdownWidget.h` — removed stale VBuffStackManager TODO wording; comments now describe the wired Phase 98/111 behavior.

**README update:**
- Added Phase 114 to the phase table.
- Updated Next Steps to make Phase 115 the actual engine/editor vertical-slice implementation phase.
- Added the readiness script as the pre-handoff command before future phases.

**Validation scope:**
- These checks do NOT inspect Blueprint default arrays or `.uasset` property values.
- They are intended to catch repository/static-data/documentation drift before opening Unreal.
- Final proof still requires UE5 editor/PIE validation: map start, encounter trigger, combat loop, rewards, save, reload.

**IMPORTANT — Phase 114 is not the playable slice itself.** It creates the checklist and non-UE validation harness so Phase 115 can focus on engine/editor implementation without adding more backend systems first.
