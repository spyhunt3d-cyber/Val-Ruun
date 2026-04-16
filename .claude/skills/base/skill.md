---
name: base
description: Core conventions, tech stack, and project structure for Val'Ruun — UE5 C++ JRPG
---

## Activation

This is a **base skill** that always loads when working in this repository.

---

You are working in **Val'Ruun: The Waking Continent** — an HD-2D turn-based action RPG built in Unreal Engine 5.7 with C++ gameplay systems and Blueprint for visual/audio wiring only.

## Tech Stack
Unreal Engine 5.7 | C++17 | UMG/Slate UI | Enhanced Input | AIModule + NavigationSystem | Paper2D + Niagara | GameplayTags

## Project Layout
- `Valdruun/Valdruun.uproject` — UE5 project file (Engine: 5.7, Module: `VGame`)
- `Valdruun/Source/VGame/` — **ALL C++ lives here** (compiled by UBT as module `VGame`)
- `Valdruun/Source/VGame/VGame.Build.cs` — adds all subdirs as private include paths; bare `#include "VTypes.h"` works everywhere
- `Valdruun/Source/VGame/VGameConstants.h` — **every numeric constant**; no magic numbers anywhere else
- `Valdruun/Source/VGame/VTypes.h` — **all shared enums and structs** (elements, status effects, difficulty, etc.)
- `docs/game-bible/` — GDD + technical spec; read before implementing any system
- `docs/claude-phases.md` — per-phase implementation record (phases 41–85+)
- `docs/claude-phases-archive-*.md` — archived phases 1–40

## Critical Naming Conventions
- Classes: `V` prefix — `VCombatComponent`, `VBaseCharacter`
- Interfaces: `IV` prefix — `IVInteractable`
- Enums: `EV` prefix — `EVElementType`, `EVStatusEffect`, `EVDifficulty`
- Structs: `FV` prefix — `FVCharacterStats`, `FVSaveSlot`
- Locals: camelCase; UPROPERTY members: PascalCase; Functions: PascalCase
- Always include `UCLASS()`, `USTRUCT()`, `UENUM()`, `UPROPERTY()`, `UFUNCTION()` macros on exposed types

## Mandatory Implementation Rules
1. **Comment every function** — explain what it does AND why (solo dev, beginner-to-intermediate C++)
2. **No magic numbers** — all constants go in `VGameConstants.h` inside `namespace ValdruunConstants`
3. **Never silently fail** — use `UE_LOG(LogTemp, Warning, ...)` for all error states
4. **Data-driven** — use `UDataAsset` for skills, items, quests; use `UDataTable` for balance numbers
5. **Data IDs** — look up IDs from `VAllItemsData.h` / `VAllSkillsData.h` etc. namespaces; never use raw string literals
6. **Save state** — every system touching save data must notify `VSaveManager`
7. **Difficulty is live** — always read from `VDifficultySubsystem` at runtime; never cache at spawn time
8. **Read before editing** — never rewrite a completed file; read it first and edit only what's needed

## DO NOT Recreate
~614 source files already exist. Full list in `CLAUDE.md` under "DO NOT RECREATE". Key roots:
- All `Combat/`, `Characters/`, `Classes/`, `World/`, `Quests/`, `Items/`, `UI/`, `Save/`, `Audio/`, `NPC/`, `Economy/`, `Core/`, `Data/`, `Companions/`, `AI/` subdirectories are populated

## Phase Workflow (when completing a phase)
1. Add phase notes to `docs/claude-phases.md` using the template at the top of that file
2. Update `CLAUDE.md`: "Current Build Status" line + "DO NOT RECREATE" file list
3. Update `README.md` phase table + stats
4. Archive rule: every 15 phases, move oldest 15 into a new `docs/claude-phases-archive-<X>-<Y>.md`

## Current Build Status
Phases 1–85 complete. ~614 source files, ~179,500 lines C++. **Next phase: 86.**

## Data Registry Pattern
- `UVDataRegistry` (UGameInstanceSubsystem in `Data/VDataRegistry.h`) — 7 lookup TMaps
- Lookup pattern: `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)`
- Namespaces: `VItemIDs`, `VWeaponTypeIDs`, `VSkillIDs`, `VQuestIDs`, `VEnemyIDs`, `VNPCIDs`, `VZoneIDs/VCityIDs`

## Key Subsystems (all UGameInstanceSubsystem unless noted)
- `VDifficultySubsystem` — live difficulty multipliers
- `VStatRecalculationSystem` — 5-stage stat pipeline (base→equip→buffs→racial→difficulty)
- `VGameEventDispatcher` — 23 unified DYNAMIC_MULTICAST delegates (20 original + 3 Phase 78 relationship delegates); Blueprint binds here, not to individual subsystems
- `VDataTableRegistry` — balance DataTables (XP curve, gold multiplier, shop price)
- `VMusicCrossfadeManager` — click-free kingdom music transitions; wraps VAudioManager with timer-sequenced fade pipeline; replaces direct `SetCurrentKingdom()` calls; calls `UVSoundTestWidget::UnlockTrack()` on first-heard to record unlock state
- `VAmbientAudioManager` — zone-based environmental ambient audio; A/B crossfade pair + weather channel; components hosted on a spawned RF_Transient anchor AActor (subsystems cannot own components directly); binds to 5 dispatcher events; reference-counted PauseCount for combat mute
- `VEquipmentEnhancementSystem` — tracks enhancement levels keyed by `DataAsset::GetFName()`; max level 5; costs scale by `Base + (Level × PerLevel)`; `SaveToSaveData / RestoreFromSaveData` must be called by VSaveManager
- `VFettlewickScheduler` — global query API for Fettlewick's current city and per-chapter inventory seed; bridges actor-level schedule to quest/achievement systems
- `VFirstBootManager` — first-launch detection + settings persistence; reads/writes `VSaveSlots::Settings` (`"SaveSlot_Settings"`); fires `OnFirstBootSequenceBegin` / `OnFirstBootSequenceComplete`; **never delete this slot via VSaveManager**
- `VTacticalAdvisorSystem` — zone threat intelligence, companion recommendations, combat advisories; reads `UVZoneThreatData` DataAssets assigned to `UVZoneData::ThreatProfile`; advisory is info-only, never gameplay-gating; Nullborn difficulty suppresses combat advisory display
- `VBanterManager` — companion banter selection and queueing; binds to 8 VGameEventDispatcher delegates; 6-gate eligibility filter (party, approval, context, quest flag, per-line cooldown, per-companion cooldown); staleness selection (least-recently-spoken companion first); `NullriftWarnedZones TSet<FName>` member (not local static) for debounce; banter is transient — cooldowns reset per session, no save data
- `VCompanionRelationshipManager` — directional companion-to-companion relationship values; keyed by `"SubjectID|ObjectID"` **FString** (NOT FName — FName is case-insensitive, causing hash collisions on composite keys); tier thresholds at 20/50/80; `SaveToSaveData / RestoreFromSaveData` must be called by VSaveManager; `ResetAllRelationships()` called by VNewGamePlusManager
- `VPartyReactionSystem` — fires companion reaction lines to party events; binds to 4 dispatcher delegates; 6-gate eligibility filter; global cooldown 20s, per-companion 45s; applies `RelationshipValueDelta` after each fired line; cooldowns are session-only
- `VCompanionObservationSystem` — fires world-observation lines on zone/nullrift/anchor/day events; tracks `FirstVisitedZones TSet<FName>` (zone added BEFORE observation fires); nullrift threshold at 0.5 (crossing from below only); `FiredObservationAssetNames TSet<FName>` for once-per-playthrough tracking; 60s global cooldown
- `VSaveManager` — 3 manual slots + 1 auto-save + 1 settings-only slot (`VSaveSlots::Settings`); settings slot is never shown in the save/load UI
- `VBossArenaSystem` — **UGameInstanceSubsystem** (NOT UObject); seals/unseals boss arenas globally; `SealArena(ArenaID, BossID)` locks `VWaystoneSubsystem` fast travel; `UnsealArena()` called by `VEnemyDeathSystem` on Archon death; Blueprint gates zone transitions via `IsAnySealActive()`; `Deinitialize()` force-unseals with Warning if still active
- `VDayNightVisualDriver` — C++→Blueprint data bridge for sky sphere; 7 BlueprintPure getters (sun angle/color, moon intensity, fog, sky tint, nullrift desaturation); `OnVisualStateChanged` delegate replaces per-frame polling; `SetKingdomColorOverride()` blends per-kingdom palette tints
- `VGoldSinkSystem` — 4 structured spend pipelines (ley beacon restore, temple donation, Fae Grove, intel report); all follow 5-step `GOLD_SPEND_PATTERN` (null guard → AlreadyCompleted → CanAfford → SpendGold → return `FVGoldSinkResult`)
- `VDynamicDifficultyAdjuster` — WovenPath-only invisible cushion; activates at 3 consecutive wipes; ATK floor 60%, HP cap 140%; `NotifyPartyWipe()` / `NotifyCombatVictory()`; no UI, no save flag, transient per-encounter
- `VColorAccessibilitySystem` — single authority for element→color under colorblind modes; static `GetElementColor(WorldContext, EVElementType)` — zero allocation, safe in Tick; also exposes `GetElementColorForMode(EVElementType, EVColorblindMode)` static overload (no WorldContext) used by `VColorblindTestWidget` for preview without committing the mode; `DECLARE_DYNAMIC_MULTICAST_DELEGATE` must appear BEFORE `UCLASS()` macro
- `VPostBossWorldState` — tracks defeated Archon bosses; binds to `VGameEventDispatcher::OnCombatEnded`; maps BossID → affected zones; broadcasts `OnBossWorldStateApplied(BossID, AffectedZones)` and `OnAllArchonsDefeated`; exception state NOT saved — re-applied via `VNPCScheduleExceptionSystem` on save load; `RestoreDefeatedBosses()` called by VSaveManager after load
- `VElementalTerrainSystem` — zone-wide passive elemental terrain modifiers distinct from per-tile `VEnvironmentalHazardSystem` hazards; binds to `OnZoneTransitioned`; caches `TArray<EVTerrainModifierType>` from `VZoneData::TerrainModifiers`; `GetFireZoneBurnChance()`, `GetIceZoneExtraMovementCost()`, `GetNullZoneStackInterval()` read by battle manager each turn
- `VNPCScheduleExceptionSystem` — registry of named temporary NPC schedule overrides; `ApplyExceptionSet(SetID, ZoneID, Exceptions)` (idempotent re-apply); C++ auto-processes only `HideNPC` type — `ForceLocation/ForceDialogue/AddNPC` require Blueprint to bind `OnExceptionApplied` (those types need live actor references unsafe to hold in C++); exception state is transient (NOT saved); re-applied on load by VPostBossWorldState and quest scripts
- `VInventoryProtectionSystem` — enforces per-type stack limits and key item guards; `GetAddableCount()` used by `VInventoryComponent::AddItem()` before committing; `IsProtectedKeyItem()` blocks sell/discard; `StackLimitData` (UVStackLimitData DataAsset) assigned in Blueprint subclass defaults; `OnStackLimitReached` delegate fires for Blueprint notification
- `VShopBuybackSystem` — per-shop FIFO ring of up to 10 sold items (`BuybackListMaxSize`); `NotifyItemSold()` called by VShopWidget on confirm-sell; `BuybackItem()` deducts gold and restores item; clears all lists on chapter announced event; buyback list persisted as `TMap<FName, TArray<FVBuybackEntry>>` in `FVProtagonistSaveData`
- `VLootDespawnSystem` — time-based loot pickup cleanup; standard loot 300s, gold-only 60s, key items never despawn; zone transition clears all via `OnZoneTransitioned`; uses `TMap<TWeakObjectPtr<AVLootPickupActor>, FTimerHandle>` with lambda capture (never raw pointer)
- `VPuzzleHintSystem` — opt-in puzzle hints; single repeating 30s timer ticks all active puzzles; tiers gate L2 on L1 delivered, L3 on L2; Nullborn returns FLT_MAX (hints never fire); hint state is transient (NOT saved — loading inside a puzzle resets timer by design)

## Key Components & Actors (not subsystems)
- `VHotbarComponent` (UActorComponent on `AVProtagonist` only) — 4 named consumable slots; `UseItemInSlot` deducts inventory and fires `OnHotbarItemUsed`; Blueprint applies gameplay effect; slots are NOT auto-cleared at 0 count (intentional restock cue)
- `VArchonSkillComponent` (UActorComponent on `AVBossCharacter`) — dispatches by `ArchonIndex (1–7)` to per-Archon skill handlers; Blueprint wires VFX/audio via `On*` BIEs
- `VCompanionExplorationAbility` (UActorComponent on each `AVCompanion`) — manages one exploration ability per companion; `PrimaryComponentTick.bStartWithTickEnabled = false` — enabled only for Passive/OnProximity triggers; 3-gate eligibility (party active, approval tier, quest flag); assign `DA_CompanionAbility_<CompanionID>` in component defaults
- `VCompanionFollowFormation` (UActorComponent on `AVCompanion`) — exploration formation following; `PrimaryComponentTick.bCanEverTick = false`; parent AVCompanion calls `TickFollow(DeltaTime)` directly; slot 0 = right, slot 1 = left in Loose; auto-switches to SingleFile via `DetectNarrowCorridor()` (UNavigationSystemV1::ProjectPointToNavigation ±NavNarrowThreshold*0.5f from protagonist); emergency teleport after `FollowFormationTeleportSeconds` (3s) of NavMesh failure; fires `FVOnFormationTypeChanged` delegate on switch
- `AVExamineSystem` (AActor + IVInteractable) — lore-tagged world objects; assign `DA_Examine_*` per instance; `CanInteract_Implementation` checks `RequiredChapter`; `ResolveDisplayText()` switches between normal and alternate text based on quest flags; `OnExaminePopupRequested` BIE fires after eligibility resolves; auto-dismiss timer uses `ExamineAutoDismissSeconds` (5.0s)

## Key UObjects (per-battle-manager instances, not subsystems)
- `VTargetLockSystem` — tracks focused enemy; `InitializeTargets` / `CycleTargetForward/Back` / `NotifyEnemyDied`; `OnTargetLockChanged` delegate; wraps array as `TWeakObjectPtr` list; battle manager calls `NewObject<>(this)` at combat start
- `VTurnInterruptSystem` — validates and applies Delay/Advance/InsertNow to `VCombatComponent` turn queue; `Initialize(CanonicalComponent)` + `Shutdown()`; `GetInterruptPreviewText()` is BlueprintPure static for skill preview panel
- `VDownedStateSystem` — companion downed state (0 HP, removed from turn queue, revivable); protagonist blocked (routes to game-over path); WovenPath auto-revive once at 20% MaxHP; `IsWholePartyDowned()` triggers game-over check; `TMap<AVBaseCharacter*, EVCharacterCombatState>` tracks all combatant states
- `VEnemyFleeSystem` — F/E/D tier enemies may flee below HP threshold (25/15/10%); VeilboundCultist + boss encounters hard-blocked; one flee attempt per enemy; SPD delta modifies 60% base chance; partial loot (50%) and XP (25%) on success
- `VEnvironmentalHazardSystem` — 7 hazard types (LeyWeb/NullLabyrinth/ResonanceChamber/FireTerrain/IceTerrain/NullriftPatch/VoidCrack); `ApplyHazardOnEntry()` vs `ApplyHazardOnTurnStart()` for entry vs per-turn effects; `GetResonanceDamageMultiplier()` read by damage calculator
- `VCombatTextLog` — stateless entry builder; `BuildDamageEntry/HealEntry/StatusEntry/DeathEntry/FleeEntry/RevivalEntry/HazardEntry()`; `GetColorForEntryType()` static; `FVLogEntry` USTRUCT with type, text, color, timestamp, source/target IDs
- `VEnemyDeathSystem` — routes enemy death to `EVEnemyDeathType` via `ResolveDeathType()`; Archon detection by `EnemyID.StartsWith("archon_")`; `HandleArchonDeath()` calls `VBossArenaSystem::UnsealArena()`; fires `OnDeathEffectTriggered` BIE for Blueprint VFX dispatch

## Key Controllers & Input
- `AVValdruunPlayerController` — `OnInputContextChanged` (Phase 69) fires on every context switch (Exploration/Combat/Cutscene/Menu); `OnInputDeviceChanged` (Phase 68) fires on KB↔Gamepad swap; `GetCurrentInputContext()` never returns `EVInputContext::Menu` — use the delegate stream for menu open/close signals

## Enemy AI — Dual-Path Design (Phase 73)
- `EnemyData->SkillSet == null` → legacy path: `SelectAction()` + `ExecuteAITurn` BIE (zero Blueprint breakage)
- `EnemyData->SkillSet != null` → new path: `VEnemyAIDecisionTree::SelectSkill()` + `ExecuteAISkill` BIE
- Never assign a SkillSet to an enemy without also implementing `ExecuteAISkill` in that enemy's Blueprint

## Banter System — Key Rules (Phase 74)
- `VBanterManager::TriggerBanter()` is the only public entry point — do NOT call it for events already handled by the 8 auto-bound dispatcher events (double-fire)
- `NullriftWarnedZones` is a `UPROPERTY TSet<FName>` member on VBanterManager — NOT a local static (must be clearable in Deinitialize and on NG+ reset)
- Banter ≠ dialogue: no player input, no VDialogueManager involvement, no save state
- `FVBanterLine` broadcast struct decouples Blueprint from DataAsset lifetime (same pattern as `FVCombatAdvisory`)
- Blueprint must NOT call TriggerBanter for combat/world events — the dispatcher bindings handle those automatically

## Equipment System — Dual-Path Armor Storage (Phases 58 + 77)
- **Legacy path** — `TObjectPtr<UVItemData> Armor/Accessory` on `VEquipmentComponent`; used by `Equip()`; backward-compat
- **VArmorData path** — `TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData`; used by `EquipArmor()`; provides real DEF/RES/SPD stats
- `IsSlotOccupied()` and `Unequip()` check BOTH paths; `EquipArmor()` clears legacy occupant in same slot
- `GetAggregateStatBonuses()` reads live DEF/RES/SPD from VArmorData PLUS enhancement bonuses from `VEquipmentEnhancementSystem`

## Inventory Protection — Key Rules (Phase 84)
- `VInventoryComponent::AddItem()` delegates through `UVInventoryProtectionSystem::GetAddableCount()` before writing to `ItemStacks`; partial adds are allowed (adds as many as fit)
- `IsProtectedKeyItem()` uses `ItemID.ToString().StartsWith("item_memory_stone_")` prefix check for memory stones (FName→FString required — FName comparison is case-insensitive but `StartsWith` on FString is correct)
- `FVBuybackEntry.SoldAtGameTime` uses `VTimeSubsystem::GetTotalGameTimeSeconds()` float accumulator (NOT in-game days) for FIFO ordering
- `UVShopBuybackSystem::BuybackItem()` also checks `IsProtectedKeyItem()` as a safety net (key items cannot be sold, so should never appear in buyback)
- Quest expiry uses `ForceCompleteQuest()` + `SetFlag("{id}_expired", 1)` — there is no `FailQuest()` on VQuestManager

## Colorblind Widget — Key Rule (Phase 85)
- `UVColorblindTestWidget` calls `GetElementColorForMode()` for preview swatches; only `ApplyPreviewMode()` calls `ApplyColorblindMode()` — calling `ApplyColorblindMode()` directly broadcasts `OnColorblindModeChanged` and refreshes all live widgets

## Sound Test — Key Rule (Phase 85)
- Track unlocks recorded by `VMusicCrossfadeManager` calling static `UVSoundTestWidget::UnlockTrack(World, TrackID, ZoneID)` on first-heard; unlock state stored in `FVSoundTestSaveData` on `FVProtagonistSaveData`; `StopTrack()` (and NativeDestruct) restores world music via `PreviewPreviousTrackID`

## VTypes.h Notable Additions (recent phases)
- **Phase 85:** `EVFormationType` (Loose/VFormation[reserved]/SingleFile), `EVGalleryCategory` (StoryMoments/CompanionScenes/ArchonEncounters/MemoryStones/Endings), `EVLootDespawnReason` (TimerExpired/ZoneExited/Collected/ForceCleared)
- **Phase 84:** `EVQuestJournalTab` (Active/Completed/Guild), `EVQuestSortFilter` (Default/ByTier/GuildOnly/MainQuestOnly)
- **Phase 83:** `EVExplorationTrigger` (3: Passive/OnProximity/OnInteract), `EVTerrainModifierType` (8), `EVScheduleExceptionType` (4: HideNPC/ForceLocation/ForceDialogue/AddNPC)
- **Phase 82:** `EVCharacterCombatState` (4: Active/Downed/Dead/Fled), `EVHazardType` (7), `EVEnemyDeathType` (6), `EVLogEntryType` (10)
- **Phase 78:** `EVRelationshipTier` (4: Distant/Cordial/Close/Bonded), `EVPartyReactionTrigger` (9), `EVObservationTrigger` (8)
- **Phase 77:** `EVEnhancementResult` (4: Success/AlreadyMaxLevel/InsufficientMaterials/InsufficientGold)
- **Phase 75:** `EVInterruptType` (4: None/Delay/Advance/InsertNow)
- **Phase 74:** `EVBanterTrigger` (11 values)
- **Phase 73:** `EVEnemySkillType` (13), `EVEnemyTargetType` (9), `EVAIBehaviorMode` (6)
- **Phase 70:** `EVCharacterStatID` (8) + `FullMasteryStat` on `FVCharacterStats`

## VValdruunSaveGame.h Notable Additions (recent phases)
- **Phase 85:** `FVSoundTestSaveData` (UnlockedTrackIDs TArray<FName>, TrackFirstHeardZone TMap<FName,FName>); `FVPostGameStatsData` (combat/economy/guild/world/story int32 counters + MostKilledEnemyID FName) — both added to `FVProtagonistSaveData`; structs must be defined BEFORE FVProtagonistSaveData in the header
- **Phase 84:** `BuybackDataBlob TArray<uint8>` on `FVProtagonistSaveData` (byte-blob serialization avoids circular header dependency with VShopBuybackSystem.h)

---
**Last Updated:** 2026-04-16
