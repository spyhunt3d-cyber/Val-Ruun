# CLAUDE.md — Valdruun: The Waking Continent

This file gives Claude Code full context about the Valdruun project.
Read this entire file before writing or editing any code.

---

## Project Identity

**Title:** Valdruun: The Waking Continent
**Engine:** Unreal Engine 5 (latest stable)
**Language:** C++ for all gameplay systems. Blueprints for visual/audio hooks only.
**Genre:** Turn-based action RPG (HD-2D art style)
**Developer:** Solo developer — Brenden. Beginner-to-intermediate C++ level.
  → Always explain what code does in comments. Never write unexplained code.
  → Prefer clarity over cleverness. Simple, readable implementations first.
  → If there are two ways to do something, use the UE5-idiomatic way.

---

## Full Game Documentation

All design documents are in `/docs/game-bible/`. Read them before implementing any system.

| File | Contents |
|------|----------|
| `valdruun_complete_game_bible.md` | Master reference — world, story, all systems |
| `valdruun_gdd_technical.md` | Technical specs — combat math, economy, QA checklist |
| `valdruun_dialogue_scripts.md` | Full scripted scenes with voice direction |
| `valdruun_localization_guide.md` | Naming conventions, Old Druun language, voice casting |
| `valdruun_art_direction.md` | HD-2D visual spec, sprite sizes, lighting per kingdom |

---

## Core Design Rules (Never Violate These)

### Combat
DESIGN DECISION — No Player Command Queue:
Valdruun's combat is read-and-react, not predict-and-plan.
Do NOT implement a player command queue or move pre-planning 
system. This contradicts the fast-paced action design goal.

- ATB+ system: turn order by SPD stat, displayed as scrolling queue
- Each turn: 1 Primary Action + 1 Reaction Action + 1 Quick Action
- Burst Bar: individual per character (0–100), triggers Burst Phase at 100
- Break System: enemies have 1–5 Null Shield layers by element color
- Stagger: depleting all layers = enemy loses next turn + takes 1.5x damage
- Momentum Gauge: team-wide resource, fills via kills/Breaks/chains
- Positioning: 3 rows (Vanguard, Mid, Rearguard) with damage multipliers
- Enemy action telegraph icons on turn order queue portraits
  (earned via Hunter's Mark, Foresight, Woven Path difficulty)
- Pre-confirm skill preview panel showing projected damage,
  shield breaks, and status effects before committing
- These give strategic depth without slowing pace


### Characters
- Protagonist starts as a SHADOW — featureless silhouette sprite
- Character creation triggers at end of Quest 3 (Elder Bram scene)
- 8 races, each with a half-race variant
- 11 playable classes with 8-skill trees each (Tiers 1–5)
- 13 weapons each with 5-node skill trees
- Active party: protagonist + max 3 companions (4 total)

### World
- 9 kingdoms, each with distinct elemental identity
- Ley Line Network underlies the continent — powers all magic
- Nullrift corruption: spreads from 9 Null Anchors, damages ley lines
- Day/night cycle: 24 real minutes per in-game day
- Fast travel via Waystone charges (6 default, restores on inn rest)

### Save System
- 3 manual slots + 1 auto-save
- Auto-saves: chapter transitions, post-boss, first city visit, every 15 min
- Major decision flags stored in save metadata

### Difficulty
- The Woven Path (Easy): enemy HP 70%, ATK 60%, party HP 130%
- The Unveiled (Normal): all values baseline
- The Nullborn (Hard): enemy HP 140%, ATK 150%, party HP 80%
- Changeable at any inn, any time, no penalty

---

## C++ Module Structure

All C++ source files live inside the UE5 project:
**`Valdruun/Source/VGame/`** — this is the path UBT compiles. (Module renamed from `Valdruun` to `VGame`)
The outer `Source/VGame/` directory (repo root level) is outside the `.uproject`
and is NOT compiled by UBT. Do NOT write new files there.

```
Valdruun/Source/VGame/
├── Combat/
│   ├── VCombatComponent        ATB+ turn queue, action economy
│   ├── VBreakSystem            Null Shield layers, Stagger
│   ├── VStatusEffectManager    14 status effects
│   ├── VBurstSystem            Burst Bar, Burst Phase window
│   ├── VMomentumGauge          Team-wide momentum resource
│   └── VChainReactionSystem    Cross-skill combo detection
│
├── Characters/
│   ├── VBaseCharacter          Shared base for all characters
│   ├── VProtagonist            Shadow state, creation trigger
│   ├── VCompanion              Approval system, campfire logic
│   ├── VCharacterStats         Stat tables, growth rates, level-up
│   └── VHalfRaceComponent      Dual racial passive management
│
├── Classes/
│   ├── VClassBase              Skill tree base, SP system
│   ├── VSkillNode              Individual node: tier, cost, prereqs
│   ├── VSkillTree              Full tree for one class
│   └── VWeaponSkillTree        Weapon-specific skill nodes
│
├── World/
│   ├── VLeyLineSubsystem           Ley line network, Nullrift spread
│   ├── VWeatherSystem              Regional weather, combat modifiers
│   ├── VTimeSubsystem              24-min day cycle, time flags
│   ├── VDungeonZone                Zone structure, checkpoint Beacons
│   ├── VWaystoneSubsystem          Fast travel, charge management
│   ├── VVeilboundData              Veilbound NPC data asset (extends VNPCData)
│   ├── VVeilboundDetectionSystem   3-method detection, exposure pipeline
│   ├── VOverworldPathData          Path DataAsset (encounters, events, walk time)
│   ├── VOverworldEncounterZone     Walk sequencer (encounter draw, event rolling)
│   └── VOverworldPathWidget        Walk-or-fast-travel prompt widget
│
├── Quests/
│   ├── VQuestManager               Flag system, decision tracking
│   ├── VQuestData                  Quest definition data assets
│   ├── VGuildPost                  Commission tiers, Unveiled Marks
│   ├── VCityStanding               Per-city reputation, 6-tier system
│   ├── VUnveiledRankDisplayData    EVUnveiledRank enum + badge/color DataAsset (6 ranks)
│   ├── VUnveiledRankManager        Rank progression, cumulative marks, Black Board gate
│   └── VUnveiledRankWidget         Rank badge + progress bar widget (Abstract)
│
├── Items/
│   ├── VInventoryComponent     Item stacks, equipment slots
│   ├── VItemData               Item definition data assets
│   ├── VWeaponData             Weapon definition, skill tree ref
│   └── VCraftingSystem         3 disciplines, recipe lookup
│
├── Companions/
│   ├── VCompanionManager       Roster, active party, bench XP
│   ├── VApprovalSystem         Invisible approval, thresholds
│   └── VCampfireSystem         Scene trigger, pair tracking
│
├── Pets/
│   ├── VPetData              Pet definition data asset (one per pet)
│   ├── VPetFollowerSubsystem Unlock state, spawn, save integration (GameInstanceSubsystem)
│   └── VPetCompanionActor    In-world pet actor — breadcrumb follow, state machine, Niagara
│
├── Cinematics/
│   ├── VCinematicData        Cinematic definition DataAsset (TypeA/TypeB, panels, flags)
│   ├── VCinematicManager     GameInstanceSubsystem — orchestrates all cinematic playback
│   └── VCutsceneWidget       UUserWidget — TypeB illustrated-panel display + voiceover
│
├── Save/
│   ├── VValdruunSaveGame       Save structure, 3 slots + auto
│   ├── VDecisionFlag           Major choice flag definitions
│   └── VSaveManager            Save/load operations
│
└── UI/
    ├── VHUD                    Combat HUD, turn queue display
    ├── VInventoryWidget        Inventory screen
    ├── VSkillTreeWidget        Skill tree screen
    └── VWorldMapWidget         Map, fast travel interface
```

---

## Naming Conventions

All Valdruun C++ classes are prefixed with `V`:
- Classes: `VCombatComponent`, `VBaseCharacter`, `VSkillNode`
- Interfaces: `IVInteractable`, `IVDamageable`
- Enums: `EVElementType`, `EVStatusEffect`, `EVDifficulty`
- Structs: `FVCharacterStats`, `FVSkillNodeData`, `FVSaveSlot`
- Variables: camelCase for locals, PascalCase for UPROPERTY members
- Functions: PascalCase — `CalculateDamage()`, `ApplyStatusEffect()`

UE5 standard macros always included:
- `UCLASS()`, `USTRUCT()`, `UENUM()` on all exposed types
- `UPROPERTY()` on all Blueprint-visible members
- `UFUNCTION()` on all Blueprint-callable functions

---

## Element System

```cpp
UENUM(BlueprintType)
enum class EVElementType : uint8
{
    Ice     UMETA(DisplayName = "Ice"),
    Fire    UMETA(DisplayName = "Fire"),
    Water   UMETA(DisplayName = "Water"),
    Earth   UMETA(DisplayName = "Earth"),
    Air     UMETA(DisplayName = "Air"),
    Light   UMETA(DisplayName = "Light"),
    Shadow  UMETA(DisplayName = "Shadow"),
    Null    UMETA(DisplayName = "Null"),     // Seraphveil element
    None    UMETA(DisplayName = "None")
};
```

Null is the anti-element. It bypasses elemental resistances but is countered
by Resonance Magic (Vethran artifacts). This is the core late-game mechanic.

---

## Status Effects Reference

14 status effects defined in EVStatusEffect enum:
Bleed, Poison, Burn, Stun, Dizzy, Frozen, Blind, Slow, Paranoia,
NullriftStack, Stagger, Frenzy, Brunt, Echo

NullriftStack is special: stacks up to 5, each stack -20% all stats.
At 5 stacks: full Nullrift corruption (special visual state).
Cleared by Nullward Tonic or the Bloodrite Healer's Nulldrain skill.

---

## Difficulty Scaling

```cpp
UENUM(BlueprintType)
enum class EVDifficulty : uint8
{
    WovenPath   UMETA(DisplayName = "The Woven Path"),
    Unveiled    UMETA(DisplayName = "The Unveiled"),
    Nullborn    UMETA(DisplayName = "The Nullborn")
};
```

Multipliers apply to BASE stats only, never modified stats.
See GDD technical doc for full scaling table per chapter.

---

## Important Implementation Notes

1. ALWAYS comment every function explaining what it does and why.
2. NEVER silently fail — use UE_LOG for all error states.
3. Data-driven design preferred — use UDataAsset for skills, items, quests.
4. No magic numbers — all constants go in a central VGameConstants.h file.
5. Every system that touches save state must notify VSaveManager.
6. The Shadow Protagonist render state is a Material Parameter Collection —
   not a separate character class. It's a visual layer on VProtagonist.
7. Difficulty can change at runtime — all scaling must read from a live
   difficulty subsystem, never cache difficulty at spawn time.
8. The Sevenfold Motif (7-note musical phrase) is tracked as a game flag —
   each partial appearance sets a bit in the save data.

---

## Current Build Status

**Phases complete:** 1 through 9, 9B (menu system), 10 (input system), 11 (game flow manager), 12 (enemy AI), 13 (dialogue system + Patch B speaker portraits), 14 (audio manager + Patch C Spine sound map), 15 (cosmetic pet companions + cinematic system), 15B (overworld party breadcrumb trail), 16 (XP and level-up flow), 17 (camera system), 18 (interaction system), 19 (party swap screen + Patch D companion display data), 20 (minimap and compass), 21 (achievement system + Patch E visual fields), 22 (bestiary + Patch F enemy display data), 23 (memory stone system + Patch G visual data), 24 (codex / lore system + Patch H category display data), 25 (spawn system), 26 (NPC system + Patch I: NPC portrait display data), 27 (loot system), 28 (currency manager + persistent HUD widget), 29 (shop transaction system), 30 (combat rewards screen), 31 (character creation screen — 6-screen flow, class progression preview, shadow resolve), 32 (battle formation screen — 3x3 grid, slot widgets, drag/drop, class recommendations), 33 (in-combat skill menu + Patch B game speed multiplier system), 34 (chain reaction tracker — element-sequence chains, Weave Reactions, chain notification widget), 35 (skill state tracker + Patch J skill & weapon combat display data), 36 (zone & level manager + Patch K kingdom & zone display data), 37 (dungeon manager — dungeon data assets, per-dungeon progress tracking, checkpoint actor), 38 (map reveal system — fog of war, beacon/cartographer/zone reveals, Patch L map visual data), 39 (Null Anchor tracker — 9 anchors, EVAnchorState, weakening/destruction, codex widget), 40 (Cascade Finale System — 9 teams, success formula, True Ending conditions, Sevenfold Motif, planning widget), 41 (New Game Plus Manager — carry-over/reset, exclusive content unlocks, enemy scaling, HUD badge), 42 (Chapter State Machine — VChapterStateMachine subsystem, 5-chapter progression, milestone/unlock/lock-out tracking), 43 (True Ending Tracker — VTrueEndingTracker subsystem, 4-condition real-time monitoring, VTrueEndingWidget vague checklist), 44 (Veilbound Detection System — VVeilboundData DataAsset, VVeilboundDetectionSystem subsystem, 3 detection methods: ID Kit/Null Scent/Cassin dossier, exposure pipeline with quest flags and city standing), 45 (Unveiled Rank System — VUnveiledRankManager subsystem: automatic advancement via cumulative marks + quest counts, story-forced advance for Quest 3, Black Board access gate; VUnveiledRankWidget: rank badge + progress bar + live delegate bindings), 46 (Fast Travel Screen — VFastTravelWidget: destination list from unlocked beacons, inn free travel mode, confirmation step, Seraphveil block, quest lock; VFastTravelDestinationWidget: per-row entry widget with current-location badge and unavailability reason), 47 (Overworld Encounter Zone — VOverworldPathData DataAsset: path definition, FVPathEvent struct, EVPathEventType; VOverworldEncounterZone subsystem: encounter sequencing, night ambush warning, Nullrift stage warning injection, companion-gated dialogue event rolling; VOverworldPathWidget: walk-or-fast-travel prompt with inn free travel mode, charge display, encounter count hint, optional event hint), 48 (Data Asset Population — VAllItemsData.h: 35 items across consumables/key/materials; VAllWeaponsData.h: 15 weapon types with tier stat ranges and VWeaponAssetIDs; VAllSkillsData.h: 153 skill nodes — 88 class nodes across 11 classes + 65 weapon nodes across 13 types; VAllQuestsData.h: 36 quests — 6 story + 20 side + 10 Black Board; VAllEnemiesData.h: 38 enemies — Riftborn/Veilbound/Seraphveil/8 Wardens/9 Lords/7 Archons; VAllNPCsData.h: 30 named NPCs — story/companions/leaders/guild contacts; VAllZonesData.h: 36 zones — 27 overworld + 9 dungeons, VCityIDs re-export; VDataRegistry: UGameInstanceSubsystem with 7 lookup TMaps, typed getters, validation against expected counts), 49 (Damage Calculation & Elemental Table — VElementalTable: static 9×9 constexpr lookup, full element web with 2.0/1.0/0.5 multipliers, Null always 1.0; VDamageCalculator: static CalculateDamage(FVDamageParams) returning FVDamageResult, soft-cap DEF formula DEF/(DEF+100), row-position multipliers, stagger/crit/difficulty modifiers, status-effect ATK/DEF mod pass; VCriticalHitSystem: static RollCrit(BonusCritChance), GetEffectiveCritChance(); VGuardParrySystem: UActorComponent — ActivateGuard/DeactivateGuard/ProcessIncomingDamage, 3-step QTE parry sequence via SubmitQTEInput(EVQTEPromptButton) with 0.5s per-step window, AttemptDodge costing Quick Action, OnPerfectParry delegate for Mirrorclad class handler; Patch: replaced single-button parry with EVQTEPromptButton 3-step sequence; parry class-gated via bCanParry on UVClassBase — only Ruinedge/Mirrorclad/Resonance Blade can parry; SetCanParry() called at class assignment time), 50 (Skill Effect Executor — UVSkillEffect abstract base + EVSkillEffectType enum; 6 concrete subclasses: UVSkillEffectDamage (calls VDamageCalculator/VBreakSystem/VCriticalHitSystem), UVSkillEffectStatus (calls VStatusEffectManager), UVSkillEffectBuff (FVActiveBuff on AVBaseCharacter::ActiveBuffs), UVSkillEffectReposition (BattleRow change), UVSkillEffectHeal (HP via Heal() + MP direct stat), UVSkillEffectSummon (World::SpawnActor, TActorIterator cap check); UVSkillEffectExecutor UActorComponent: 8-step pipeline (MP drain → target resolve → build effects → execute → ChainTracker → CombatComponent action slot → OnSkillExecuted); Forbidden Technique: drain MP + lock flag; Spirit Confluence: bConfluenceActive all-entity override + 30s EndConfluence(); Perfect Mirror: LastAttacker record, ActivatePerfectMirror/EndPerfectMirror Burst Phase hook; EVBuffStatTarget + FVActiveBuff added to VTypes.h; ActiveBuffs TArray added to AVBaseCharacter), 52 (Half-Race Passive Manager — UVHalfRaceComponent: UActorComponent on AVProtagonist only; Initialize(PrimaryRace, SecondaryRace) activates primary passive immediately; ActivateSecondaryPassive() called at Lv15 landmark; ApplyRacialModifiers(FVCharacterStats&) folds active bonuses into stat struct; query functions GetDodgeChanceBonus/HasBonusActionAtFullHP/IsPrimalSurgeActive; 8 primary passives + 8 half-race secondary passives; OnSecondaryPassiveActivated BlueprintImplementableEvent for Lv15 visual celebration), 57 (Chapter Announcement System — VChapterAnnouncementWidget: 7-phase card sequence bound to OnChapterTransitionBegin, per-chapter kingdom icon sets, alpha-per-element tick system, 2s hold-to-skip on repeat visits, VAudioManager music duck, Sevenfold Motif FinaleAnnouncement trigger for chapter 9; VPrologueCardWidget: standalone 4-phase opening card for Prologue, no skip, "Prologue" + "The Hearthpost" only; EVMotifScene::FinaleAnnouncement added to VSevenfoldTracker — notes 1–6 for Finale, note 7 withheld), 58 (Equipment System — VEquipmentSlot.h: EVEquipmentSlot (4 values) + FVEquipmentStatBonuses USTRUCT; VEquipmentComponent: UActorComponent with 4 slots, EquipWeapon/Equip/Unequip pipeline, SecondaryWeapon lock at Level 5, GetAggregateStatBonuses, save-safe direct setters; VStatRecalculationSystem: UGameInstanceSubsystem with 5-stage pipeline (base→equipment→buffs→racial→difficulty HP), RecalculateAll/RecalculateAfterEquipChange/RecalculateDifficulty, OnStatsRecalculated delegate; VEquipmentWidget: 4-slot display, filtered inventory events, FVStatComparisonRow struct with green/red/white delta coloring, stat comparison on hover, lock overlay for SecondaryWeapon; armor/accessory stat bonuses stubbed — requires VArmorData in a future patch), 59 (Blueprint Event Hook Library — UVGameEventDispatcher: UGameInstanceSubsystem with 20 DYNAMIC_MULTICAST delegates, binds to 7 existing subsystem delegates in Initialize(), re-broadcasts through unified hub; holds traversal state bIsTraversing/bIsUnderwater/CurrentTraversalType; UVBlueprintEventLibrary: 27 static BlueprintCallable trigger functions across 5 groups — combat/progression/world/economy/misc; UVBlueprintQueryLibrary: 30 static BlueprintPure query functions — read-only subsystem accessors returning safe defaults on failure; EVTraversalPathType added to VTypes.h), 63 (Loading Screen & Credits — VLoadingScreenWidget: two-flag pattern bLoadComplete+bMinTimeElapsed prevents screen flash, 15-tip pool rotates every 6s, progress bar 0–0.9 time-based then 1.0 on ready, OnLoadReadyToClose Blueprint event; VCreditsWidget: 6-phase state machine FadeIn/Scrolling/PostCreditScene/FadeOut/Complete, Standard=kingdom HSV cycle/True=black→gold background, hold-3s skip Scrolling-only, post-credits 5-beat scene True Ending only, TriggerTrueEndingNote7() Blueprint-timed, VSevenfoldTracker integration; VCreditsData: UDataAsset FVCreditsSection array editable in editor), 64 (Combat Utility Systems — VEscapeSystem: boss-block/SmokeBomb-guaranteed/SPD-ratio flee with FVEscapeResult + retaliation enemy index; VItemCombatUse: 10-item combat routing via VItemIDs constants, each with consume+apply pipeline, EVItemUseResult; VTurnTiebreaker: header-only static class, 4-rule deterministic SPD-tie resolution; VNullShieldVisualComponent: UActorComponent on enemies, 8-element color+shape gem table, stagger-pulse red animation, OnGemShattered/OnStaggerPulseTriggered BlueprintImplementableEvents), 65 (Settings & DataTable Integration — VSoftLockManager: UGameInstanceSubsystem binding to VLootManager::OnLootGranted, post-drop gold floor check at SoftLockGoldFloor=50, dungeon exemption via bIsDungeon, EnforceGoldFloor injects exact deficit; VDataTableRegistry: UGameInstanceSubsystem with 3 row structs FVXPCurveRow/FVGoldMultiplierRow/FVShopPriceRow, 3 EditDefaultsOnly UDataTable fields, typed getters GetXPForLevel/GetGoldMultiplier/GetShopPriceMultiplier all returning safe defaults), 70 (character page and progression display — stat sheet, landmark progress, buff panel, skill tree preview)
**Architecture fixes applied:** VChainReactionSystem (Phase 34), VCompanion actor (Phase 7), VDungeonZone (Phase 37)
**Next task:** Phase 66

UE5 project is created and all foundation C++ is written.
Total: **~420 source files**, **~136,000 lines** of C++ (estimate after Phase 65).

---

## DO NOT RECREATE — Completed Files

These files already exist. Never rewrite or recreate them. If a change is
needed, read the file first and edit only the specific part that requires
updating.

```
Valdruun/Source/VGame/VGameConstants.h
Valdruun/Source/VGame/VTypes.h

Valdruun/Source/VGame/Characters/VBaseCharacter.h/.cpp
Valdruun/Source/VGame/Characters/VProtagonist.h/.cpp

Valdruun/Source/VGame/Combat/VStatusEffectManager.h/.cpp
Valdruun/Source/VGame/Combat/VBreakSystem.h/.cpp
Valdruun/Source/VGame/Combat/VBurstSystem.h/.cpp
Valdruun/Source/VGame/Combat/VMomentumGauge.h/.cpp
Valdruun/Source/VGame/Combat/VCombatComponent.h/.cpp

Valdruun/Source/VGame/World/VDifficultySubsystem.h/.cpp
Valdruun/Source/VGame/World/VLeyLineSubsystem.h/.cpp
Valdruun/Source/VGame/World/VTimeSubsystem.h/.cpp
Valdruun/Source/VGame/World/VWeatherSystem.h/.cpp
Valdruun/Source/VGame/World/VWaystoneSubsystem.h/.cpp
Valdruun/Source/VGame/World/VVeilboundData.h
Valdruun/Source/VGame/World/VVeilboundDetectionSystem.h/.cpp
Valdruun/Source/VGame/World/VOverworldPathData.h
Valdruun/Source/VGame/World/VOverworldEncounterZone.h/.cpp
Valdruun/Source/VGame/World/VOverworldPathWidget.h/.cpp

Valdruun/Source/VGame/Classes/VSkillNode.h
Valdruun/Source/VGame/Classes/VSkillTree.h/.cpp
Valdruun/Source/VGame/Classes/VClassBase.h/.cpp
Valdruun/Source/VGame/Classes/VWeaponSkillTree.h/.cpp

Valdruun/Source/VGame/Items/VItemData.h
Valdruun/Source/VGame/Items/VWeaponData.h
Valdruun/Source/VGame/Items/VInventoryComponent.h/.cpp
Valdruun/Source/VGame/Items/VCraftingSystem.h/.cpp

Valdruun/Source/VGame/Quests/VQuestData.h
Valdruun/Source/VGame/Quests/VQuestManager.h/.cpp
Valdruun/Source/VGame/Quests/VGuildPost.h/.cpp
Valdruun/Source/VGame/Quests/VCityStanding.h/.cpp
Valdruun/Source/VGame/Quests/VUnveiledRankDisplayData.h
Valdruun/Source/VGame/Quests/VUnveiledRankManager.h/.cpp
Valdruun/Source/VGame/Quests/VUnveiledRankWidget.h/.cpp

Valdruun/Source/VGame/Companions/VCompanionData.h
Valdruun/Source/VGame/Companions/VCompanionManager.h/.cpp
Valdruun/Source/VGame/Companions/VApprovalSystem.h/.cpp
Valdruun/Source/VGame/Companions/VCampfireSystem.h/.cpp

Valdruun/Source/VGame/Save/VDecisionFlag.h
Valdruun/Source/VGame/Save/VValdruunSaveGame.h/.cpp
Valdruun/Source/VGame/Save/VSaveManager.h/.cpp

Valdruun/Source/VGame/UI/VHUD.h/.cpp
Valdruun/Source/VGame/UI/VInventoryWidget.h/.cpp
Valdruun/Source/VGame/UI/VSkillTreeWidget.h/.cpp
Valdruun/Source/VGame/UI/VWorldMapWidget.h/.cpp
Valdruun/Source/VGame/UI/VFastTravelWidget.h/.cpp
Valdruun/Source/VGame/UI/VFastTravelDestinationWidget.h/.cpp
Valdruun/Source/VGame/UI/VValdruunGameInstance.h/.cpp
Valdruun/Source/VGame/UI/VMainMenuWidget.h/.cpp
Valdruun/Source/VGame/UI/VPauseMenuWidget.h/.cpp
Valdruun/Source/VGame/UI/VSettingsWidget.h/.cpp
Valdruun/Source/VGame/UI/VSaveLoadWidget.h/.cpp

Valdruun/Source/VGame/Input/VInputConfig.h
Valdruun/Source/VGame/Input/VValdruunInputComponent.h/.cpp
Valdruun/Source/VGame/Input/VPlayerController.h/.cpp
Config/Input/VInputMappingContext.h

Valdruun/Source/VGame/VValdruunGameMode.h/.cpp
Valdruun/Source/VGame/VValdruunGameState.h/.cpp
Valdruun/Source/VGame/VGameFlowManager.h/.cpp

Valdruun/Source/VGame/AI/VEnemyData.h
Valdruun/Source/VGame/AI/VEnemyAIController.h/.cpp
Valdruun/Source/VGame/AI/VEnemyCharacter.h/.cpp
Valdruun/Source/VGame/AI/VBossCharacter.h/.cpp
Valdruun/Source/VGame/AI/VRiftbornCharacter.h/.cpp

Valdruun/Source/VGame/Combat/VChainReactionSystem.h/.cpp
Valdruun/Source/VGame/Characters/VCompanion.h/.cpp
Valdruun/Source/VGame/Characters/VHalfRaceComponent.h/.cpp
Valdruun/Source/VGame/World/VDungeonZone.h/.cpp

Valdruun/Source/VGame/Dialogue/VDialogueChoice.h
Valdruun/Source/VGame/Dialogue/VDialogueNode.h
Valdruun/Source/VGame/Dialogue/VDialogueData.h/.cpp
Valdruun/Source/VGame/Dialogue/VSpeakerDisplayData.h/.cpp
Valdruun/Source/VGame/Dialogue/VDialogueManager.h/.cpp
Valdruun/Source/VGame/Dialogue/VDialogueWidget.h/.cpp

Valdruun/Source/VGame/Audio/VMusicLayer.h
Valdruun/Source/VGame/Audio/VAudioManager.h/.cpp
Valdruun/Source/VGame/Audio/VSevenfoldTracker.h/.cpp
Valdruun/Source/VGame/Audio/VSpineEventSoundMap.h/.cpp

Valdruun/Source/VGame/Pets/VPetData.h
Valdruun/Source/VGame/Pets/VPetFollowerSubsystem.h/.cpp
Valdruun/Source/VGame/Pets/VPetCompanionActor.h/.cpp

Valdruun/Source/VGame/World/VOverworldFollowSubsystem.h/.cpp

Valdruun/Source/VGame/Cinematics/VCinematicData.h
Valdruun/Source/VGame/Cinematics/VCinematicManager.h/.cpp
Valdruun/Source/VGame/Cinematics/VCutsceneWidget.h/.cpp

Valdruun/Source/VGame/Progression/VLevelUpData.h/.cpp
Valdruun/Source/VGame/Progression/VExperienceManager.h/.cpp
Valdruun/Source/VGame/Progression/VLevelUpWidget.h/.cpp

Valdruun/Source/VGame/Camera/VCameraManager.h/.cpp
Valdruun/Source/VGame/Camera/VExplorationCamera.h/.cpp
Valdruun/Source/VGame/Camera/VCombatCamera.h/.cpp

Valdruun/Source/VGame/Interaction/IVInteractable.h
Valdruun/Source/VGame/Interaction/VInteractionComponent.h/.cpp
Valdruun/Source/VGame/Interaction/VInnInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VNPCInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VChestInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VLeyBeaconInteractable.h/.cpp

Valdruun/Source/VGame/Companions/VCompanionDisplayData.h/.cpp
Valdruun/Source/VGame/UI/VCompanionCardWidget.h/.cpp
Valdruun/Source/VGame/UI/VPartySwapWidget.h/.cpp

Valdruun/Source/VGame/UI/VMapIconData.h/.cpp
Valdruun/Source/VGame/UI/VMinimapWidget.h/.cpp
Valdruun/Source/VGame/UI/VCompassWidget.h/.cpp

Valdruun/Source/VGame/Achievements/VAchievementData.h
Valdruun/Source/VGame/Achievements/VAchievementCategoryData.h
Valdruun/Source/VGame/Achievements/VAchievementManager.h/.cpp
Valdruun/Source/VGame/Achievements/VAchievementWidget.h/.cpp

Valdruun/Source/VGame/AI/VBossDisplayData.h
Valdruun/Source/VGame/Codex/VBestiaryData.h
Valdruun/Source/VGame/Codex/VBestiaryManager.h/.cpp
Valdruun/Source/VGame/Codex/VBestiaryWidget.h/.cpp

Valdruun/Source/VGame/Codex/VMemoryStoneData.h
Valdruun/Source/VGame/Codex/VMemoryStoneManager.h/.cpp
Valdruun/Source/VGame/Codex/VMemoryStoneWidget.h/.cpp

Valdruun/Source/VGame/Codex/VCodexData.h
Valdruun/Source/VGame/Codex/VCodexCategoryData.h
Valdruun/Source/VGame/Codex/VCodexManager.h/.cpp
Valdruun/Source/VGame/Codex/VCodexWidget.h/.cpp

Valdruun/Source/VGame/Spawning/VSpawnData.h
Valdruun/Source/VGame/Spawning/VEncounterData.h
Valdruun/Source/VGame/Spawning/VSpawnVolume.h/.cpp
Valdruun/Source/VGame/Spawning/VSpawnManager.h/.cpp
Valdruun/Source/VGame/Spawning/VEncounterManager.h/.cpp

Valdruun/Source/VGame/NPC/VNPCData.h
Valdruun/Source/VGame/NPC/VNPCSchedule.h
Valdruun/Source/VGame/NPC/VNPCCharacter.h/.cpp
Valdruun/Source/VGame/NPC/VNPCManager.h/.cpp
Valdruun/Source/VGame/NPC/VNPCNavigationComponent.h/.cpp
Valdruun/Source/VGame/NPC/VNPCScheduleExecutor.h/.cpp
Valdruun/Source/VGame/NPC/VShopkeeperComponent.h/.cpp
Valdruun/Source/VGame/NPC/VGuildContactComponent.h/.cpp
Valdruun/Source/VGame/NPC/VTravelingMerchant.h/.cpp
Valdruun/Source/VGame/NPC/VNPCDisplayData.h
Valdruun/Source/VGame/NPC/VGenericPortraitLibrary.h

Valdruun/Source/VGame/Items/VLootTable.h
Valdruun/Source/VGame/Items/VLootManager.h/.cpp
Valdruun/Source/VGame/Items/VLootPickupActor.h/.cpp
Valdruun/Source/VGame/UI/VLootResultWidget.h/.cpp

Valdruun/Source/VGame/Economy/VCurrencyManager.h/.cpp
Valdruun/Source/VGame/Economy/VCurrencyWidget.h/.cpp
Valdruun/Source/VGame/Economy/VShopItemSlotWidget.h/.cpp
Valdruun/Source/VGame/Economy/VShopWidget.h/.cpp
Valdruun/Source/VGame/Economy/VTradeWidget.h/.cpp

Valdruun/Source/VGame/UI/VXPBarWidget.h/.cpp
Valdruun/Source/VGame/UI/VCombatRewardsWidget.h/.cpp

Valdruun/Source/VGame/Classes/VClassDisplayData.h/.cpp
Valdruun/Source/VGame/UI/VCharacterCreationManager.h/.cpp
Valdruun/Source/VGame/UI/VCharacterCreationWidget.h/.cpp

Valdruun/Source/VGame/UI/VFormationSlotWidget.h/.cpp
Valdruun/Source/VGame/UI/VFormationWidget.h/.cpp
Valdruun/Source/VGame/UI/VRaceSelectWidget.h/.cpp
Valdruun/Source/VGame/UI/VClassSelectWidget.h/.cpp
Valdruun/Source/VGame/UI/VWeaponSelectWidget.h/.cpp
Valdruun/Source/VGame/UI/VOriginSelectWidget.h/.cpp
Valdruun/Source/VGame/UI/VCreationPreviewWidget.h/.cpp

Valdruun/Source/VGame/UI/VInCombatSkillMenuWidget.h/.cpp

Valdruun/Source/VGame/Core/VGameSpeedManager.h/.cpp
Valdruun/Source/VGame/Characters/VAnimationStateData.h
Valdruun/Source/VGame/Characters/VAnimationStateComponent.h/.cpp

Valdruun/Source/VGame/Combat/VChainReactionData.h
Valdruun/Source/VGame/Combat/VChainReactionTracker.h/.cpp
Valdruun/Source/VGame/UI/VChainReactionWidget.h/.cpp

Valdruun/Source/VGame/Combat/VSkillStateTracker.h/.cpp
Valdruun/Source/VGame/UI/VSkillSlotWidget.h/.cpp

Valdruun/Source/VGame/UI/VStatBreakdownWidget.h/.cpp
Valdruun/Source/VGame/UI/VStatSheetWidget.h/.cpp
Valdruun/Source/VGame/UI/VLandmarkProgressWidget.h/.cpp
Valdruun/Source/VGame/UI/VActiveBuffPanelWidget.h/.cpp
Valdruun/Source/VGame/UI/VSkillTreePreviewWidget.h/.cpp
Valdruun/Source/VGame/UI/VCharacterPageWidget.h/.cpp

Valdruun/Source/VGame/World/VKingdomDisplayData.h
Valdruun/Source/VGame/World/VZoneData.h
Valdruun/Source/VGame/World/VZoneManager.h/.cpp
Valdruun/Source/VGame/UI/VZoneTransitionWidget.h/.cpp
Valdruun/Source/VGame/UI/VChapterAnnouncementWidget.h/.cpp
Valdruun/Source/VGame/UI/VPrologueCardWidget.h/.cpp

Valdruun/Source/VGame/Items/VEquipmentSlot.h
Valdruun/Source/VGame/Items/VEquipmentComponent.h/.cpp
Valdruun/Source/VGame/Items/VStatRecalculationSystem.h/.cpp
Valdruun/Source/VGame/UI/VEquipmentWidget.h/.cpp

Valdruun/Source/VGame/UI/VLoadingScreenWidget.h/.cpp
Valdruun/Source/VGame/UI/VCreditsWidget.h/.cpp
Valdruun/Source/VGame/UI/VCreditsData.h

Valdruun/Source/VGame/Combat/VEscapeSystem.h/.cpp
Valdruun/Source/VGame/Combat/VItemCombatUse.h/.cpp
Valdruun/Source/VGame/Combat/VTurnTiebreaker.h
Valdruun/Source/VGame/Combat/VNullShieldVisualComponent.h/.cpp

Valdruun/Source/VGame/World/VSoftLockManager.h/.cpp
Valdruun/Source/VGame/Data/VDataTableRegistry.h/.cpp

Valdruun/Source/VGame/UI/VTutorialData.h
Valdruun/Source/VGame/UI/VTutorialManager.h/.cpp
Valdruun/Source/VGame/UI/VTutorialWidget.h/.cpp
Valdruun/Source/VGame/UI/VTutorialHighlightWidget.h/.cpp
Valdruun/Source/VGame/UI/VTutorialLogWidget.h/.cpp

Valdruun/Source/VGame/World/VDungeonData.h
Valdruun/Source/VGame/World/VDungeonManager.h/.cpp
Valdruun/Source/VGame/World/VDungeonCheckpointActor.h/.cpp

Valdruun/Source/VGame/World/VMapRegionData.h
Valdruun/Source/VGame/World/VMapRevealManager.h/.cpp
Valdruun/Source/VGame/World/VMapDisplayData.h

Valdruun/Source/VGame/World/VNullAnchorData.h
Valdruun/Source/VGame/World/VNullAnchorManager.h/.cpp
Valdruun/Source/VGame/World/VNullAnchorActor.h/.cpp
Valdruun/Source/VGame/World/VNullAnchorWidget.h/.cpp

Valdruun/Source/VGame/Story/VCascadeTeamData.h
Valdruun/Source/VGame/Story/VCascadeManager.h/.cpp
Valdruun/Source/VGame/Story/VCascadeWidget.h/.cpp

Valdruun/Source/VGame/Progression/VNewGamePlusManager.h/.cpp

Valdruun/Source/VGame/Data/VAllItemsData.h
Valdruun/Source/VGame/Data/VAllWeaponsData.h
Valdruun/Source/VGame/Data/VAllSkillsData.h
Valdruun/Source/VGame/Data/VAllQuestsData.h
Valdruun/Source/VGame/Data/VAllEnemiesData.h
Valdruun/Source/VGame/Data/VAllNPCsData.h
Valdruun/Source/VGame/Data/VAllZonesData.h
Valdruun/Source/VGame/Data/VDataRegistry.h/.cpp
Valdruun/Source/VGame/Combat/VElementalTable.h
Valdruun/Source/VGame/Combat/VDamageCalculator.h/.cpp
Valdruun/Source/VGame/Combat/VCriticalHitSystem.h/.cpp
Valdruun/Source/VGame/Combat/VGuardParrySystem.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffect.h
Valdruun/Source/VGame/Classes/VSkillEffectDamage.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectStatus.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectBuff.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectReposition.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectHeal.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectSummon.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectExecutor.h/.cpp

Valdruun/Source/VGame/Core/VGameEventDispatcher.h/.cpp
Valdruun/Source/VGame/Core/VBlueprintEventLibrary.h/.cpp
Valdruun/Source/VGame/Core/VBlueprintQueryLibrary.h/.cpp
```

---

## Data Registry (Phase 48)

All game data definitions live in `Source/VGame/Data/`.
**DO NOT recreate these files or duplicate their namespace constants.**
**Look up IDs from these namespaces — never use raw string literals.**

Registry class: `UVDataRegistry` (UGameInstanceSubsystem)
Lookup: `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)`

Data definition namespaces (static const FName IDs + default value structs):
```
VItemIDs / VItemDefs             → VAllItemsData.h  (35 items)
VWeaponTypeIDs / VWeaponAssetIDs → VAllWeaponsData.h (15 types, tier variants)
VSkillIDs / VSkillNodeDefs       → VAllSkillsData.h  (153 nodes)
VQuestIDs / VQuestDefs           → VAllQuestsData.h  (36 quests)
VEnemyIDs / VEnemyDefs           → VAllEnemiesData.h (38+ enemies)
VNPCIDs / VNPCDefs               → VAllNPCsData.h    (30+ NPCs)
VZoneIDs / VCityIDs / VZoneDefs  → VAllZonesData.h   (36 zones)
```

When asked to add a new item / skill / enemy / NPC:
- Define the row struct in C++ **if new fields are needed**
- Tell Brenden to fill in the actual data values in the UE5 editor
- **Do NOT hardcode the actual data values in C++**

When implementing a system that reads game data (damage formulas, shop prices,
drop tables, quest rewards, NPC lines), look up the value via the appropriate
DataTable at runtime — never embed the numbers directly in code.

**Exception — Pet system (Phase 15):** Pets use UDataAsset per-pet (DA_Pet_Kenai,
DA_Pet_Diesel), NOT DataTables. There are only 2 pets and they hold direct asset
references (Niagara systems, flipbooks, materials) that DataTables cannot store.
This is correct and intentional — same pattern as UVCompanionData.

---

## Completed Systems — Key Facts

All per-phase implementation details live in a separate file to keep this file readable.
Read it when you need to understand what a specific system does or what was decided.

@docs/claude-phases.md

**Phase archives (not auto-imported — open manually when modifying a finalized system):**
- `docs/claude-phases-archive-1-10.md` — Phases 1–10: foundation, combat math, world subsystems, save structure, UI base, input
- `docs/claude-phases-archive-11-25.md` — Phases 11–25: game flow, enemy AI, dialogue, audio, pets, XP, camera, interaction, party swap, minimap, achievements, bestiary, memory stones, codex, spawn
- `docs/claude-phases-archive-26-40.md` — Phases 26–40: NPC system, loot, shops, currency, rewards screens, character creation, formation, skill menus, chain reactions, skill states, zones, dungeons, map reveal, Null Anchors, Cascade finale

---

## When In Doubt

Read the GDD first. If the answer isn't there, ask Brenden.
Never invent game design decisions — implement only what the docs specify.
