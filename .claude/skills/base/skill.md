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
- `docs/claude-phases.md` — per-phase implementation record (phases 84–98+)
- `docs/claude-phases-archive-*.md` — archived phases 1–83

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

## UHT Rules (Unreal Header Tool — stricter than the compiler)
UHT parses headers before clang; violations cause build failure at parse time, not compile time:
- **Delegate macros must be single-line** — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMyDelegate, int32, Value);` never split across lines
- **`DECLARE_DYNAMIC_MULTICAST_DELEGATE` must appear BEFORE `UCLASS()`** in the header — placing it inside or after the class body causes a UHT parse error
- **No nested containers in UPROPERTY** — `TArray<TArray<T>>` is not allowed; wrap the inner array in a USTRUCT (`FVBossPhaseLineSet` pattern used in VBossDialogueData.h)
- **No `#if` / `#ifdef` guards inside USTRUCT or UCLASS bodies** — preprocessor conditionals inside reflected types confuse UHT; move guards outside the struct or use a separate non-reflected helper
- **TObjectPtr only for UPROPERTY members** — raw pointers are fine for locals and function params; `TObjectPtr<T>` is UHT-required for reflected GC-tracked references

## DO NOT Recreate
~630 source files already exist. Full list in `CLAUDE.md` under "DO NOT RECREATE". Key roots:
- All `Combat/`, `Characters/`, `Classes/`, `World/`, `Quests/`, `Items/`, `UI/`, `Save/`, `Audio/`, `NPC/`, `Economy/`, `Core/`, `Data/`, `Companions/`, `AI/`, `Dialogue/` subdirectories are populated

## Phase Workflow (when completing a phase)
1. Add phase notes to `docs/claude-phases.md` using the template at the top of that file
2. Update `CLAUDE.md`: "Current Build Status" line + "DO NOT RECREATE" file list
3. Update `README.md` phase table + stats
4. Archive rule: every 15 phases, move oldest 15 into a new `docs/claude-phases-archive-<X>-<Y>.md`

## Current Build Status
Phases 1–98 complete. ~630 source files, ~182,870 lines C++. **Next phase: 99.**

## Data Registry Pattern
- `UVDataRegistry` (UGameInstanceSubsystem in `Data/VDataRegistry.h`) — 7 lookup TMaps
- Lookup pattern: `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)`
- Namespaces: `VItemIDs`, `VWeaponTypeIDs`, `VSkillIDs`, `VQuestIDs`, `VEnemyIDs`, `VNPCIDs`, `VZoneIDs/VCityIDs`
- **Phase 92:** `VEncounterIDs` namespace tree in `Data/VAllEncountersData.h`; sub-namespaces per kingdom (e.g. `VEncounterIDs::Rimvael::ArchonValdris`); use these constants when calling `VEncounterManager::InitiateEncounter()` — never raw string literals

## Encounter & Enemy Data Pattern (Phase 92)
- `VAllEncountersData.h` — 43 named encounters; `FVEncounterEntry` POD struct + `VEncounterIDs` + `VEncounterDefs` (mirrors VAllEnemiesData.h pattern); reference-only, not loaded at runtime
- `FVEncounterEntry.EnemyGroup0–3` are `const TCHAR*` **designer note strings** ("EnemyID × Count (Row)") — NOT FName arrays; actual enemy arrays live in `UVEncounterData::EnemyGroups[]` DataAssets in the editor
- `VAllEnemiesData.h` `FVEnemyDef` now has 6 stat budget fields (BaseHP/ATK/DEF/SPD/MAG/RES) — Chapter 1 Normal baselines; use these when filling in `DA_Enemy_*` DataAssets
- **Difficulty scaling rule (GDD §12.3):** `VDifficultySubsystem` multiplies HP and ATK at spawn; DEF and RES are **NOT scaled** (difficulty increases offense, not enemy tankiness)
- `LRD_TheUnlitMonarch` encounter (`VEncounterIDs::Noxvael::UnlitMonarchAlliance`) has `bBossEncounter = false` by design — it is an alliance dialogue encounter; combat only triggers if the player attacks first

## Blueprint Accessibility Pattern (value-copy wrappers)
Blueprint cannot pass structs by mutable reference, so several C++ pointer/ref APIs have BlueprintPure value-copy companions:
- `VDialogueManager::GetCurrentNodeData()` → returns `FVDialogueNode` by value (BP reads DialogueText, SpeakerID, VoiceAsset, Expression, Choices); use alongside `IsDialogueActive()` to distinguish "no dialogue" from empty node
- `VStatusEffectManager::GetStatsWithModifiers(FVCharacterStats BaseStats)` → returns modified copy; C++ callers should use `ApplyStatModifiers(InOutStats)` directly to avoid the copy overhead
- When adding new C++ APIs, add a `UFUNCTION(BlueprintPure)` value-copy overload whenever the primary function takes a struct by mutable reference or returns a pointer

## Voice Line Registry (VAudioManager — Phase 89 Polish)
All FName-based VO systems (boss dialogue, banter, ambient NPC) broadcast a `VoiceLineID FName`. Blueprint resolves that ID to a playable asset via:
- **`UVAudioManager::VoiceLineRegistry`** — `TMap<FName, TObjectPtr<USoundBase>>` UPROPERTY; populate in UE5 editor under `BP_VAudioManager → Audio|Voice → Voice Line Registry`
- **`UVAudioManager::GetVoiceLineAsset(FName VoiceLineID)`** — BlueprintPure; returns null and logs Warning if ID is missing (treat as "VO not yet recorded", show subtitles only)
- Blueprint VO routing: bind to `OnBossDialogueLine` / `OnBanterLineReady` → call `GetVoiceLineAsset(VoiceLineID)` → play via `PlaySound2D`; hold subtitle for `BossDialogueSubtitleHoldSeconds` (3.5s)
- **Full dialogue tree lines** (`FVDialogueNode::VoiceAsset`) use a direct `TObjectPtr<USoundBase>` on the node — they do NOT use VoiceLineRegistry; registry is only for the ambient/boss/banter FName-based systems

## Key Subsystems (all UGameInstanceSubsystem unless noted)
- `VDifficultySubsystem` — live difficulty multipliers; `GetCampRestorePercent()` scales inn HP/MP restore (1.0 on Normal/Easy, reduced on Hard); always query live, never cache
- `VStatRecalculationSystem` — 5-stage stat pipeline (base→equip→buffs→racial→difficulty); **Phase 98:** `RecalculateAll(Owner)` is called by `VBuffStackManager::TriggerStatRecalculation()` after every buff apply/expire, and by `VHalfRaceComponent::ActivateSecondaryPassive()` after the Lv15 racial modifier activates — always access via `GetGameInstance()->GetSubsystem<UVStatRecalculationSystem>()` (NOT a component or plain UObject)
- `VGameEventDispatcher` — 23 unified DYNAMIC_MULTICAST delegates (20 original + 3 Phase 78 relationship delegates); Blueprint binds here, not to individual subsystems
- `VDataTableRegistry` — balance DataTables (XP curve, gold multiplier, shop price)
- `VMusicCrossfadeManager` — click-free kingdom music transitions; wraps VAudioManager with timer-sequenced fade pipeline; replaces direct `SetCurrentKingdom()` calls; calls `UVSoundTestWidget::UnlockTrack()` on first-heard to record unlock state
- `VAmbientAudioManager` — zone-based environmental ambient audio; A/B crossfade pair + weather channel; components hosted on a spawned RF_Transient anchor AActor (subsystems cannot own components directly); binds to 5 dispatcher events; reference-counted PauseCount for combat mute
- `VEquipmentEnhancementSystem` — tracks enhancement levels keyed by `DataAsset::GetFName()`; max level 5; costs scale by `Base + (Level × PerLevel)`; `SaveToSaveData / RestoreFromSaveData` called by VSaveManager (wired Phase 91)
- `VFettlewickScheduler` — global query API for Fettlewick's current city and per-chapter inventory seed; bridges actor-level schedule to quest/achievement systems
- `VFirstBootManager` — first-launch detection + settings persistence; reads/writes `VSaveSlots::Settings` (`"SaveSlot_Settings"`); fires `OnFirstBootSequenceBegin` / `OnFirstBootSequenceComplete`; **never delete this slot via VSaveManager**
- `VTacticalAdvisorSystem` — zone threat intelligence, companion recommendations, combat advisories; reads `UVZoneThreatData` DataAssets assigned to `UVZoneData::ThreatProfile`; advisory is info-only, never gameplay-gating; Nullborn difficulty suppresses combat advisory display; **Phase 95D:** WovenPath adds `AdvisoryScoreEasyOffensiveBonus` (+1) on top of class affinity when element matches RecommendedElements (total +4 vs. +3 on Normal for matched companions)
- `VBanterManager` — companion banter selection and queueing; binds to 8 VGameEventDispatcher delegates; 6-gate eligibility filter (party, approval, context, quest flag, per-line cooldown, per-companion cooldown); staleness selection (least-recently-spoken companion first); `NullriftWarnedZones TSet<FName>` member (not local static) for debounce; banter is transient — cooldowns reset per session, no save data; **Phase 89:** `TriggerAmbientLine(FVBanterLine)` BlueprintCallable fires ambient NPC lines through the same OnBanterLineReady pipeline — fires immediately if banter is not active, discards if banter is active (ambient = lowest priority)
- `VCompanionRelationshipManager` — directional companion-to-companion relationship values; keyed by `"SubjectID|ObjectID"` **FString** (NOT FName — FName is case-insensitive, causing hash collisions on composite keys); tier thresholds at 20/50/80; `SaveToSaveData / RestoreFromSaveData` called by VSaveManager (wired Phase 91); `ResetAllRelationships()` called by VNewGamePlusManager; **Phase 90:** `OnRelationshipTierChanged` (`FOnRelationshipTierChangedBP`, BlueprintAssignable) fires in `ApplyDelta()` BEFORE the VGameEventDispatcher path — Blueprint campfire managers bind here directly; fires once per direction (bBidirectional=true → fires twice); pair scene wiring must gate on EITHER direction reaching Close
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
- `VBattleManager` — ATB combat orchestrator (Phase 86); zero-tick event-driven; bridges VEncounterManager → VCombatComponent → all combat subsystems; owns MomentumGauge + ChainSystem + InterruptSystem + **DownedStateSystem + EscapeSystem** via `NewObject<>(this)` per encounter; turn loop: BeginNextTurn → OnTurnEnded → ChainCheck (0.15s) → StatusTick (0.10s) → CheckCombatEnd; Victory path calls `VLootManager::GenerateEncounterRewards` + `VExperienceManager::GrantCombatXP`; **Phase 93 wired:** holds `TWeakObjectPtr<AVBossCharacter> BattleBossActor`; Victory path calls `BattleBossActor->PlayDefeatDialogue(bTrueEndingEligible)` before ClearCombatState; **Phase 95:** `AttemptEscape()` UFUNCTION delegates to `VEscapeSystem::AttemptEscape(ProtagInventory)`, calls `EndCombat(false)` on success (defeat path, no rewards); `DownedStateSystem` is ticked each turn via `TickDownedTimers(CurrentRound, MaxDownedTurns)`; `ClearCombatState()` calls `DownedStateSystem->Shutdown()` then nulls both systems

## Key Components & Actors (not subsystems)
- `VHotbarComponent` (UActorComponent on `AVProtagonist` only) — 4 named consumable slots; `UseItemInSlot` deducts inventory and fires `OnHotbarItemUsed`; Blueprint applies gameplay effect; slots are NOT auto-cleared at 0 count (intentional restock cue)
- `VArchonSkillComponent` (UActorComponent on `AVBossCharacter`) — dispatches by `ArchonIndex (1–7)` to per-Archon skill handlers; Blueprint wires VFX/audio via `On*` BIEs
- `VCompanionExplorationAbility` (UActorComponent on each `AVCompanion`) — manages one exploration ability per companion; `PrimaryComponentTick.bStartWithTickEnabled = false` — enabled only for Passive/OnProximity triggers; 3-gate eligibility (party active, approval tier, quest flag); assign `DA_CompanionAbility_<CompanionID>` in component defaults
- `VCompanionFollowFormation` (UActorComponent on `AVCompanion`) — exploration formation following; `PrimaryComponentTick.bCanEverTick = false`; parent AVCompanion calls `TickFollow(DeltaTime)` directly; slot 0 = right, slot 1 = left in Loose; auto-switches to SingleFile via `DetectNarrowCorridor()` (UNavigationSystemV1::ProjectPointToNavigation ±NavNarrowThreshold*0.5f from protagonist); emergency teleport after `FollowFormationTeleportSeconds` (3s) of NavMesh failure; fires `FVOnFormationTypeChanged` delegate on switch
- `VAmbientDialogueBankComponent` (UActorComponent on NPC actors, Phase 89) — holds per-NPC-instance cooldown state (`TMap<int32, float> LineLastPlayedTime`); `TryGetLine(FText&, FName&)` does weighted-random pick after quest flag + cooldown eligibility; `PrimaryComponentTick.bCanEverTick = false`; cooldown state is NOT serialized (resets on load by design); `VNPCInteractable::Interact_Implementation()` lazily creates this component if missing
- `UVBossDialogueComponent` (UActorComponent on `AVBossCharacter`, Phase 89) — scripted boss voice-lines; `TSet<FName> PlayedLineKeys` for one-shot session tracking (not serialized); `TryPlayOpeningLine()` / `TryPlayPhaseTransitionLine(NewPhaseIndex)` / `TryPlayDefeatLine(bTrueEndingEligible)`; broadcasts `FOnBossDialogueLine(BossID, LineText, VoiceLineID)`; **created by AVBossCharacter::BeginPlay() via NewObject<>** if BossDialogueData is assigned; `TryPlayDefeatLine` is NOT called from VBossCharacter — VBattleManager calls `BossChar->PlayDefeatDialogue()` on victory (wired Phase 93)
- `AVExamineSystem` (AActor + IVInteractable) — lore-tagged world objects; assign `DA_Examine_*` per instance; `CanInteract_Implementation` checks `RequiredChapter`; `ResolveDisplayText()` switches between normal and alternate text based on quest flags; `OnExaminePopupRequested` BIE fires after eligibility resolves; auto-dismiss timer uses `ExamineAutoDismissSeconds` (5.0s)
- `UVBuffStackManager` (UActorComponent on characters) — **Phase 98:** `ApplyBuff()` and `TickBuffs()` (on buff expire) both call private `TriggerStatRecalculation()` after modifying `ActiveBuffs`; `TriggerStatRecalculation()` resolves owner via `OwnerCharacter.Get()` → `GetGameInstance()->GetSubsystem<UVStatRecalculationSystem>()->RecalculateAll(Owner)`; no-op if owner or subsystem invalid

## Key UObjects (per-battle-manager instances, not subsystems)
- `VTargetLockSystem` — tracks focused enemy; `InitializeTargets` / `CycleTargetForward/Back` / `NotifyEnemyDied`; `OnTargetLockChanged` delegate; wraps array as `TWeakObjectPtr` list; battle manager calls `NewObject<>(this)` at combat start
- `VTurnInterruptSystem` — validates and applies Delay/Advance/InsertNow to `VCombatComponent` turn queue; `Initialize(CanonicalComponent)` + `Shutdown()`; `GetInterruptPreviewText()` is BlueprintPure static for skill preview panel
- `VDownedStateSystem` — companion downed state (0 HP, removed from turn queue, revivable); protagonist blocked (routes to game-over path); WovenPath auto-revive once at 25% MaxHP; `MaxDownedTurns = 3` (`ValdruunConstants::MaxDownedTurns`); `IsWholePartyDowned()` triggers game-over check; `TMap<AVBaseCharacter*, EVCharacterCombatState>` tracks all combatant states; **wired into VBattleManager Phase 95:** `CheckCombatEnd()` routes newly-dead party members through `NotifyCharacterKnockedOut()` before counting; Active/Downed/Revived all count as alive for end-condition; only `Dead` state (downed window expired) removes them from count
- `VEnemyFleeSystem` — F/E/D tier enemies may flee below HP threshold (25/15/10%); VeilboundCultist + boss encounters hard-blocked; one flee attempt per enemy; SPD delta modifies 60% base chance; partial loot (50%) and XP (25%) on success
- `VEscapeSystem` — flee-from-combat mechanic for the player party; **wired into VBattleManager Phase 95:** `AttemptEscape()` on VBattleManager delegates to `EscapeSystem->AttemptEscape(ProtagInventory)`; on success VBattleManager calls `EndCombat(false)` (defeat path, no rewards); on failure one random enemy gets a free action (Blueprint handles the free action from the returned `FVEscapeResult`)
- `VEnvironmentalHazardSystem` — 7 hazard types (LeyWeb/NullLabyrinth/ResonanceChamber/FireTerrain/IceTerrain/NullriftPatch/VoidCrack); `ApplyHazardOnEntry()` vs `ApplyHazardOnTurnStart()` for entry vs per-turn effects; `GetResonanceDamageMultiplier()` read by damage calculator
- `VCombatTextLog` — stateless entry builder; `BuildDamageEntry/HealEntry/StatusEntry/DeathEntry/FleeEntry/RevivalEntry/HazardEntry()`; `GetColorForEntryType()` static; `FVLogEntry` USTRUCT with type, text, color, timestamp, source/target IDs
- `VEnemyDeathSystem` — routes enemy death to `EVEnemyDeathType` via `ResolveDeathType()`; Archon detection by `EnemyID.StartsWith("archon_")`; `HandleArchonDeath()` calls `VBossArenaSystem::UnsealArena()`; fires `OnDeathEffectTriggered` BIE for Blueprint VFX dispatch

## Key Controllers & Input
- `AVValdruunPlayerController` — `OnInputContextChanged` (Phase 69) fires on every context switch (Exploration/Combat/Cutscene/Menu); `OnInputDeviceChanged` (Phase 68) fires on KB↔Gamepad swap; `GetCurrentInputContext()` never returns `EVInputContext::Menu` — use the delegate stream for menu open/close signals

## Enemy AI — Dual-Path Design (Phase 73)
- `EnemyData->SkillSet == null` → legacy path: `SelectAction()` + `ExecuteAITurn` BIE (zero Blueprint breakage)
- `EnemyData->SkillSet != null` → new path: `VEnemyAIDecisionTree::SelectSkill()` + `ExecuteAISkill` BIE
- Never assign a SkillSet to an enemy without also implementing `ExecuteAISkill` in that enemy's Blueprint

## Banter System — Key Rules (Phase 74 + 89)
- `VBanterManager::TriggerBanter()` is the only public entry point for companion banter — do NOT call it for events already handled by the 8 auto-bound dispatcher events (double-fire)
- `TriggerAmbientLine(FVBanterLine)` is the entry point for ambient NPC one-liners (Phase 89); fires immediately if banter channel is clear, discards otherwise (ambient = lowest priority)
- `NullriftWarnedZones` is a `UPROPERTY TSet<FName>` member on VBanterManager — NOT a local static (must be clearable in Deinitialize and on NG+ reset)
- Banter ≠ dialogue: no player input, no VDialogueManager involvement, no save state

## Dialogue System — Ambient Bank Pattern (Phase 89)
- Generic NPCs (guards, shopkeepers, townsfolk) use `UVAmbientDialogueBank` (UDataAsset) + `UVAmbientDialogueBankComponent` (UActorComponent) instead of full VDialogueData node trees
- Asset naming: `DA_AmbientBank_<NPCArchetype>_<Kingdom>` (e.g. `DA_AmbientBank_Guard_Selmyra`); Phase 90B added 3 Maren banks (total: 27)
- `VNPCInteractable::Interact_Implementation()` checks ambient path FIRST — before the `!DialogueAsset` guard; lazily creates the component if missing; falls through to full dialogue tree if no eligible line
- Ambient lines route through `VBanterManager::TriggerAmbientLine()` → `OnBanterLineReady` → Blueprint VBanterWidget — **zero new UI wiring needed**
- `AmbientLineDefaultCooldownSeconds = 60.0f` in `ValdruunConstants::`; overridden per-bank by `UVAmbientDialogueBank::CooldownSeconds`
- `VDialogueManager::GetCurrentNodeData()` (BlueprintPure) — returns current node by value; use in `OnNodeDisplayed` handlers to read DialogueText, SpeakerID, VoiceAsset, Expression; returns empty `FVDialogueNode{}` if no dialogue is active; always pair with `IsDialogueActive()`

## Boss Dialogue System — Key Rules (Phase 89 + 93)
- `UVBossDialogueData` (DataAsset) naming: `DA_BossDialogue_<BossID>` (e.g. `DA_BossDialogue_Voryn`)
- `AVBossCharacter::BeginPlay()` creates `UVBossDialogueComponent` via `NewObject<>` if `BossDialogueData` is assigned; immediately calls `TryPlayOpeningLine()`
- `ExecutePhaseTransition()` calls `BossDialogueComp->TryPlayPhaseTransitionLine(CurrentPhaseIndex)` **after** `OnPhaseTransition()` BIE
- **`TryPlayDefeatLine` is NOT called from VBossCharacter** — VBattleManager owns defeat (wired Phase 93); call `BossChar->PlayDefeatDialogue(bTrueEndingEligible)` from `VBattleManager::EndCombat()` victory path
- `PhaseTransitionLines` index: `[0]` = entering Phase 2 (`NewPhaseIndex=1`); `ArrayIndex = NewPhaseIndex - 1`
- Voryn audio bus routing: all lines → `VoiceBus_Voryn_Echo`; final True Ending defeat line (`VA_Voryn_Defeat_TE_Final`, text "Good.") → `VoiceBus_Clean`; Blueprint checks `VoiceLineID` in `OnBossDialogueLine` handler
- `BossDialogueSubtitleHoldSeconds = 3.5f` in `ValdruunConstants::`
- **True Ending eligibility** — `NoxvaelDossier_Delivered` quest flag (int > 0); read from `UVQuestManager::GetFlag()` in VBattleManager victory path; requires `#include "Quests/VQuestManager.h"` in VBattleManager.cpp

## Campfire System — Key Rules (Phase 89 Polish + Phase 90)
- `VCampfireSystem::TriggerInnRestFromCurrentParty()` (BlueprintCallable) — convenience overload that auto-queries `VCompanionManager::GetAllRecruitedCompanions()` and `GetActiveParty()` then calls `TriggerInnRest()`; use this from inn rest Blueprints to avoid manually querying VCompanionManager first
- `TriggerInnRest(RecruitedCompanions, ActiveParty)` remains the primary C++ entry point for cases where the caller already has the party arrays
- **Phase 90 approval-tier scenes:** 32 scenes (8 companions × 4 tiers); all registered in `AVValdruunGameMode::BeginPlay()` via `RegisterScene()`; triggered by `OnApprovalTierChanged`; see `docs/blueprint-wiring-guide.md` Part 5 for full asset table
- **Phase 90 pair scenes:** 4 pair scenes (`SerivaEssa`, `CassinSylara`, `TalvaraVoss`, `DavanKeth`); triggered by `VCompanionRelationshipManager::OnRelationshipTierChanged` at ≥ Close; see `docs/blueprint-wiring-guide.md` Part 7 for Blueprint pseudo-code

## Quest Dialogue Phase Wiring (Phase 90)
- 36 quest dialogue assets (`DA_Dialogue_Quest_<QuestID>`); root node selected by VDialogueManager based on flags: `{ID}_Complete=1` → Complete node; `{ID}_Started=1` → Repeat node; no flag → Intro/Offer node
- `MillerChoice` flag uses int values 1=Report, 2=Bribe, 3=TurnIn (NOT a 0/1 flag); read with `GetFlag() == 1/2/3` in downstream quest checks
- See `docs/blueprint-wiring-guide.md` Part 6 for full 36-quest asset table

## Dungeon Zone Lock Gate (Phase 98)
- `AVDungeonZone::bIsLocked` + `LockFlagID` (UPROPERTY fields since Phase 37) are now enforced in `OnZoneBoundaryOverlap`
- If `bIsLocked && LockFlagID != NAME_None`, queries `UVQuestManager::GetFlag(LockFlagID)`; if flag == 0, calls `OnDungeonZoneLocked(ZoneName, LockFlagID)` BIE and returns without broadcasting `OnDungeonZoneEntered`
- `OnDungeonZoneLocked(FName InZoneName, FName InLockFlagID)` is a BlueprintImplementableEvent — implement in Blueprint for door-rattle VFX, ambient VO hint, or UI prompt
- Requires `VQuestManager` to be initialized before any zone boundary fires (guaranteed — both are UGameInstanceSubsystem)

## Equipment System — Dual-Path Armor Storage (Phases 58 + 77)
- **Legacy path** — `TObjectPtr<UVItemData> Armor/Accessory` on `VEquipmentComponent`; used by `Equip()`; backward-compat
- **VArmorData path** — `TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData`; used by `EquipArmor()`; provides real DEF/RES/SPD stats
- `IsSlotOccupied()` and `Unequip()` check BOTH paths; `EquipArmor()` clears legacy occupant in same slot
- `GetAggregateStatBonuses()` reads live DEF/RES/SPD from VArmorData PLUS enhancement bonuses from `VEquipmentEnhancementSystem`

## Inventory Protection — Key Rules (Phase 84)
- `VInventoryComponent::AddItem()` delegates through `UVInventoryProtectionSystem::GetAddableCount()` before writing to `ItemStacks`; partial adds are allowed (adds as many as fit)
- `IsProtectedKeyItem()` uses `ItemID.ToString().StartsWith("item_memory_stone_")` prefix check for memory stones (FName→FString required — FName comparison is case-insensitive but `StartsWith` on FString is correct)
- `FVBuybackEntry.SoldAtGameTime` uses `VTimeSubsystem::GetTotalGameTimeSeconds()` float accumulator (NOT in-game days) for FIFO ordering
- Quest expiry uses `ForceCompleteQuest()` + `SetFlag("{id}_expired", 1)` — there is no `FailQuest()` on VQuestManager
- **Phase 95:** `VInventoryComponent::GetAllFavorValues()` — BlueprintPure inline getter that returns a copy of the private `FavorValues` map; used only by VSaveManager for save collection, not for gameplay logic

## Colorblind Widget — Key Rule (Phase 85)
- `UVColorblindTestWidget` calls `GetElementColorForMode()` for preview swatches; only `ApplyPreviewMode()` calls `ApplyColorblindMode()` — calling `ApplyColorblindMode()` directly broadcasts `OnColorblindModeChanged` and refreshes all live widgets

## Sound Test — Key Rule (Phase 85)
- Track unlocks recorded by `VMusicCrossfadeManager` calling static `UVSoundTestWidget::UnlockTrack(World, TrackID, ZoneID)` on first-heard; unlock state stored in `FVSoundTestSaveData` on `FVProtagonistSaveData`; `StopTrack()` (and NativeDestruct) restores world music via `PreviewPreviousTrackID`

## VSaveManager — Integration Conventions (Phase 91 + 93 + 95)
- All subsystem headers in `VSaveManager.cpp` use **full path prefixes**: `#include "World/VZoneManager.h"`, `#include "Economy/VShopBuybackSystem.h"` — bare includes (`"VZoneManager.h"`) still compile but are banned in this file for clarity
- All subsystem access pattern: `GI->GetSubsystem<UVSubsystem>()` where `GI` is the `UGameInstance*` already resolved at the top of `CollectSaveData` / `DistributeLoadedData`
- **Protagonist actor save/restore (Phase 93+95):** `Level`, `CurrentXP`, `CurrentHP`, `CurrentMP`, `SkillPointsAvailable` are all on `FVCharacterStats BaseStats`; `bIsShadow` is a direct member; `ResolveFromShadow()` is called on restore if `!bIsShadow` (idempotent); protagonist found via `TActorIterator<AVProtagonist>`; requires `#include "Characters/VProtagonist.h"` and `#include "EngineUtils.h"` in VSaveManager.cpp
- **Companion stats (Phase 95):** `TActorIterator<AVCompanion>` loop collects Level/XP/HP/MP/SkillPoints into `SaveGame->CompanionData`; restore matches by `CompanionID` (ordering may differ); requires `#include "Characters/VCompanion.h"` in VSaveManager.cpp
- **Inventory (Phase 95):** `VInventoryComponent::RestoreFromSaveData(ItemStacks, Gold, UnveiledMarks, FavorValues)` — 4-param signature; save uses `GetAllItems()`, `GetGold()`, `GetUnveiledMarks()`, `GetAllFavorValues()`
- **Hotbar (Phase 95):** `VHotbarComponent::SaveToSaveData(HotbarData)` / `LoadFromSaveData(HotbarData)` called in the protagonist block
- **Achievements (Phase 95):** `UVAchievementManager::SaveToSaveGame(SaveGame)` / `LoadFromSaveGame(SaveGame)` — these are the ONLY correct API names; `RestoreFromSaveData` does NOT exist on this class
- **Lv30 Mastery restore (Phase 95):** restore `SelectedMasteryBonus` via **direct member assignment** (`Proto->SelectedMasteryBonus = SaveGame->ProtagonistData.SelectedMasteryBonus`) — NEVER call `SetMasteryStatChoice()` on load because the stat values are already saved post-bonus; calling it again would double-apply the permanent boost
- **Shadow MPC — both branches required (Phase 93):** `AVProtagonist::BeginPlay()` must have BOTH the `if (bIsShadow)` branch (set ShadowIntensity = 1) AND the `else if (ShadowMPC)` branch (set ShadowIntensity = 0); missing the else branch leaves a stale editor-default value on level reload when `bIsShadow == false`
- **Enum TMaps** — USaveGame cannot serialize `TMap<FName, EVWeatherType>` directly; cast enum values to/from `uint8` and store as `TMap<FName, uint8>` (ZoneWeather pattern); same for TMap keys that are enums (cast to int32, as in QuestCountsPerTier)
- **Complex type blobs** — serialize `TMap<FName, TArray<T>>` to `TArray<uint8>` via `FMemoryWriter(Blob, /*bIsPersistent=*/true)`; deserialize via `FMemoryReader(Blob, /*bIsPersistent=*/true)`; omitting `bIsPersistent` corrupts the reader offset; guard restore with `Blob.Num() > 0` (BuybackDataBlob pattern); **`T` must have `friend FArchive& operator<<` defined** — `GENERATED_BODY()` USTRUCTs do NOT auto-generate this (only NetSerialize does); see `FVBuybackEntry` in `Economy/VShopBuybackSystem.h` for the pattern
- **Restore-order dependency** — if subsystem A needs a flag that subsystem B restores, read the flag directly from `SaveGame->DecisionFlags.Find(FName("..."))` instead of querying B; this avoids order-of-restore bugs (NoxvaelDossier_Delivered / VVeilboundDetectionSystem pattern)
- **PQT/RumorBoard restore order** — `UVPersonalQuestTracker` and `UVRumorBoard` restore blocks must come AFTER the VQuestManager restore block; PQT validates stage IDs against live quest flags, so quest flags must be stable first
- **Intentionally NOT saved** (by design): puzzle hint state (transient), formation state (reconstructed from actor positions), loot despawn timers (cleared on zone exit)

## VTypes.h Notable Additions (recent phases)
- **Phase 95:** `EVMasteryStatChoice` — None/ATK/DEF/MAG/RES/SPD/MaxHP/MaxMP; stored as `FVProtagonistSaveData::SelectedMasteryBonus`; bonuses: +10% for ATK/DEF/MAG/RES/SPD, +15% for MaxHP/MaxMP; applied once via `AVProtagonist::SetMasteryStatChoice()`
- **Phase 86:** `EVBattleState` (Idle/Initializing/AwaitingInput/ResolvingAction/CheckingChains/ApplyingEffects/CheckingEndCondition/Victory/Defeat)
- **Phase 85:** `EVFormationType` (Loose/VFormation[reserved]/SingleFile), `EVGalleryCategory` (StoryMoments/CompanionScenes/ArchonEncounters/MemoryStones/Endings), `EVLootDespawnReason` (TimerExpired/ZoneExited/Collected/ForceCleared)
- **Phase 84:** `EVQuestJournalTab` (Active/Completed/Guild), `EVQuestSortFilter` (Default/ByTier/GuildOnly/MainQuestOnly)
- **Phase 83:** `EVExplorationTrigger` (3: Passive/OnProximity/OnInteract), `EVTerrainModifierType` (8), `EVScheduleExceptionType` (4: HideNPC/ForceLocation/ForceDialogue/AddNPC)
- **Phase 82:** `EVCharacterCombatState` (4: Active/Downed/Dead/Fled), `EVHazardType` (7), `EVEnemyDeathType` (6), `EVLogEntryType` (10)
- **Phase 78:** `EVRelationshipTier` (4: Distant/Cordial/Close/Bonded), `EVPartyReactionTrigger` (9), `EVObservationTrigger` (8)
- **Phase 75:** `EVInterruptType` (4: None/Delay/Advance/InsertNow)
- **Phase 74:** `EVBanterTrigger` (11 values)
- **Phase 73:** `EVEnemySkillType` (13), `EVEnemyTargetType` (9), `EVAIBehaviorMode` (6)

## VValdruunSaveGame.h Notable Additions (recent phases)
- **Phase 95:** `EVMasteryStatChoice SelectedMasteryBonus` on `FVProtagonistSaveData` (default None)
- **Phase 91 (FVWorldSaveData):** `VisitedZoneIDs TArray<FName>`; `CurrentZoneID FName`; `DefeatedBossIDs TArray<FName>`; `ZoneBossMap TMap<FName,FName>`; `ExposedVeilboundIDs TArray<FName>`; `ZoneWeather TMap<FName,uint8>` — **USaveGame cannot serialize `TMap<FName, EVWeatherType>` directly; cast to/from uint8 in VSaveManager on both save and load** (same pattern as RegionRevealStates)
- **Phase 91 (UVValdruunSaveGame):** `PersonalQuestActiveStages TMap<FName,FName>` (CompanionID → active stage ID); `PersonalQuestCompleted TArray<FName>`; `ReadRumorIDs TArray<FName>` (board contents NOT saved — only read history); `CumulativeUnveiledMarks int32`; `QuestCountsPerTier TMap<int32,int32>` — **key is EVQuestTier cast to int32** (USaveGame cannot serialize enum TMap keys directly)
- **Phase 85:** `FVSoundTestSaveData` (UnlockedTrackIDs TArray<FName>, TrackFirstHeardZone TMap<FName,FName>); `FVPostGameStatsData` (combat/economy/guild/world/story int32 counters + MostKilledEnemyID FName) — both added to `FVProtagonistSaveData`; structs must be defined BEFORE FVProtagonistSaveData in the header
- **Phase 84:** `BuybackDataBlob TArray<uint8>` on `FVProtagonistSaveData` (byte-blob serialization avoids circular header dependency with VShopBuybackSystem.h)

## AVBaseCharacter — Level Cap (Phase 98)
- `AddXP()` while-loop and `LevelUp()` both resolve the active level cap live via `UVNewGamePlusManager::IsNewGamePlus()`: **50 in NG+, 30 otherwise** — previously hardcoded to `LevelCapStandard`
- `NGPlusMgr` is resolved once before the `AddXP()` while-loop (not inside it); NG+ state cannot change mid-XP-gain
- `Die()` no longer has a "notify battle manager" TODO — party-wipe detection is handled by `VBattleManager::CheckCombatEnd()` after each turn's `OnTurnEnded` event; no direct notification from `Die()` is needed

## AVProtagonist — Lv30 Mastery System (Phase 95)
- `OnMasteryChoiceRequired` (`FVOnMasteryChoiceRequired`, BlueprintAssignable) — fires at Level 30 landmark **only if `SelectedMasteryBonus == None`**; Blueprint UI opens Full Mastery selection screen on this event
- `SetMasteryStatChoice(EVMasteryStatChoice)` — call from Blueprint after player confirms selection; applies permanent stat bonus to `BaseStats` immediately; one-shot guard ignores calls if already set or if called with `None`
- `GetMasteryStatChoice()` — BlueprintPure; returns current choice (or None if not yet made)
- **CRITICAL restore rule:** on load, VSaveManager assigns `Proto->SelectedMasteryBonus` directly — do NOT call `SetMasteryStatChoice()` on load; the saved stats already include the bonus; double-applying would permanently inflate stats

---
**Last Updated:** 2026-04-17
