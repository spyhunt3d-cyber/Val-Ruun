# Val'Ruun: The Waking Continent

A turn-based action RPG built in Unreal Engine 5.7.

> *"Seven elements shaped the land. One people named it. All others fight over what it means."*

---

## Overview

Nine kingdoms. Eight companions. Seven Archon bosses. One shadow that becomes a person.

Valdruun is a single-player narrative RPG featuring:
- **ATB+ combat** — fast-paced turn-based system with Break mechanics, Burst Phases, and elemental strategy
- **HD-2D art style** — pixel sprites on 3D environments with dynamic lighting
- **Shadow Protagonist** — you begin as a nameless silhouette; character creation triggers mid-story
- **8 recruitable companions** — each with full backstory, approval system, and personal quest chain
- **9 kingdoms** — each with distinct races, biomes, and political agendas hiding a shared secret

---

## Repository Structure

```
valdruun/
├── docs/
│   ├── game-bible/              Full design documentation (5 documents)
│   └── phases.md                Per-phase implementation notes
├── Valdruun/                    UE5 project root (.uproject lives here)
│   ├── Source/
│   │   ├── VGame/               C++ module — compiled by UBT into VGame.so
│   │   │   ├── Combat/          ATB+, Break, Burst, Status Effects, Chain Reactions
│   │   │   ├── Characters/      Protagonist, Companions, Stats, Animation State
│   │   │   ├── Classes/         11 playable classes, skill trees, weapon trees
│   │   │   ├── World/           Ley lines, weather, time, dungeons, zones, map reveal
│   │   │   ├── Quests/          Quest manager, guild system, city standing
│   │   │   ├── Items/           Inventory, weapons, crafting, loot
│   │   │   ├── Companions/      Roster, approval, campfire scenes
│   │   │   ├── Save/            Save slots, decision flags
│   │   │   ├── UI/              HUD, menus, map, widgets
│   │   │   ├── Progression/     XP system, level-up flow, New Game Plus
│   │   │   ├── AI/              Enemy AI controllers, boss characters
│   │   │   ├── Audio/           Audio manager, Sevenfold tracker, MetaSounds
│   │   │   ├── Camera/          Exploration and combat cameras
│   │   │   ├── Cinematics/      Cinematic manager, cutscene widget
│   │   │   ├── Codex/           Bestiary, memory stones, lore codex
│   │   │   ├── Dialogue/        Dialogue manager, speaker data, dialogue widget
│   │   │   ├── Economy/         Currency, shops, trade
│   │   │   ├── Input/           Enhanced Input config, player controller
│   │   │   ├── Interaction/     Interactable interface, inn/NPC/chest/beacon
│   │   │   ├── NPC/             NPC data, schedules, shopkeeper, guild contact
│   │   │   ├── Pets/            Pet data, follower subsystem, pet actor
│   │   │   ├── Spawning/        Spawn volumes, encounter manager
│   │   │   ├── Story/           Cascade Finale, Chapter State Machine, True Ending Tracker
│   │   │   └── Core/            Game speed manager, shared utilities
│   │   ├── Valdruun.Target.cs   Game target (produces Valdruun executable)
│   │   └── ValdruunEditor.Target.cs
│   ├── Content/                 UE5 assets (Blueprints, Maps, Audio, Sprites)
│   ├── Config/                  UE5 configuration files
│   └── Plugins/
│       └── SpinePlugin/         2D skeletal animation runtime
└── ARCHITECTURE.md              Full engineering specification
```

---

## Design Documents

All documents are in `docs/game-bible/`:

| Document | Description |
|----------|-------------|
| `valdruun_complete_game_bible.md` | Master reference — everything |
| `valdruun_gdd_technical.md` | Combat math, economy, QA checklist |
| `valdruun_dialogue_scripts.md` | Full scripted key scenes |
| `valdruun_localization_guide.md` | Naming conventions, language system |
| `valdruun_art_direction.md` | HD-2D visual spec, lighting, UI |

---

## Engine Setup

### Prerequisites
- Unreal Engine 5.7 — [Download from Epic Games Launcher](https://www.unrealengine.com)
- Git

### First Time Setup
```bash
git clone git@github.com:spyhunt3d-cyber/valdruun.git
cd valdruun
# Open valdruun.uproject in UE5 once the project file is generated
```

---

## Development Approach

**Dev handles:** Visual elements (sprites, environments, lighting, shaders), audio implementation, Blueprint visual scripting for non-logic elements.

**C++ gameplay architecture** — combat engine, character systems, save system, quest logic, UI data binding — is AI-assisted and human-reviewed.

---

## Build Status

- [x] Game bible documentation complete
- [x] Repository structure initialized
- [x] UE5 project created
- [x] Editor plugin installed

### Phase Progress

| Phase | Name | Status |
|-------|------|--------|
| 1 | Foundation (VGameConstants, VTypes, Build.cs) | ✅ Complete |
| 2 | Characters (VBaseCharacter, VProtagonist) | ✅ Complete |
| 3 | Combat System | ✅ Complete |
| 4 | Classes & Skills | ✅ Complete |
| 5 | World Systems | ✅ Complete |
| 6 | Quests & Economy | ✅ Complete |
| 7 | Companions | ✅ Complete |
| 8 | Save System | ✅ Complete |
| 9 | UI Foundation | ✅ Complete |
| 9B | Menu System | ✅ Complete |
| 10 | Input System | ✅ Complete |
| 11 | Game Flow Manager | ✅ Complete |
| 12 | Enemy AI | ✅ Complete |
| 13 | Dialogue System | ✅ Complete |
| 14 | Audio Manager | ✅ Complete |
| 15 | Cinematic System | ✅ Complete |
| 16 | XP & Level Up | ✅ Complete |
| 17 | Camera System | ✅ Complete |
| 18 | Interaction System | ✅ Complete |
| 19 | Party Swap Screen | ✅ Complete |
| 20 | Minimap & Compass | ✅ Complete |
| 21 | Achievement System + Patch E | ✅ Complete |
| 22 | Bestiary + Patch F (Enemy Display Data) | ✅ Complete |
| 23 | Memory Stone System + Patch G | ✅ Complete |
| 24 | Codex / Lore System + Patch H (Category Display Data) | ✅ Complete |
| 25 | Spawn System | ✅ Complete |
| 26 | NPC System + Patch I (NPC Portrait Display Data) | ✅ Complete |
| 27 | Loot System | ✅ Complete |
| 28 | Gold & Currency Manager | ✅ Complete |
| 29 | Shop Transaction System | ✅ Complete |
| 30 | Combat Rewards Screen | ✅ Complete |
| 31 | Character Creation Screen | ✅ Complete |
| 32 | Battle Formation Screen | ✅ Complete |
| 33 | In-Combat Skill Menu + Game Speed Multiplier System | ✅ Complete |
| 34 | Chain Reaction Tracker — element-sequence chains, Weave Reactions, notification widget | ✅ Complete |
| 35 | Skill State Tracker + Patch J (Skill & Weapon Combat Display Data) | ✅ Complete |
| 36 | Zone & Level Manager + Patch K (Kingdom & Zone Display Data) | ✅ Complete |
| 37 | Dungeon Manager | ✅ Complete |
| 38 | Map Reveal System + Patch L (Map Visual Data) | ✅ Complete |
| 39 | Null Anchor Tracker | ✅ Complete |
| 40 | Cascade Finale System | ✅ Complete |
| 41 | New Game Plus Manager | ✅ Complete |
| 42 | Chapter State Machine | ✅ Complete |
| 43 | True Ending Tracker | ✅ Complete |
| 44 | Veilbound Detection System | ✅ Complete |
| 45 | Unveiled Rank System | ✅ Complete |
| 46 | Fast Travel Screen | ✅ Complete |
| 47 | Overworld Encounter Zone | ✅ Complete |
| 48 | Data Asset Population | ✅ Complete |
| 49 | Damage Calculation & Elemental Table | ✅ Complete |
| 49 | Patch | QTE Parry System (3-step sequence; class-gated: Ruinedge / Mirrorclad / Resonance Blade only) | ✅ Complete |
| 50 | Skill Effect Executor | ✅ Complete |
| 51 | Party Buff Stack Manager | ✅ Complete |
| 52 | Half-Race Passive Manager | ✅ Complete |
| 53 | Resonance Magic System | ✅ Complete  |
| 54 | Rumor Board & Personal Quests | ✅ Complete  |
| 55 | UI Remaining Systems | ✅ Complete  |
| 56 | Technical Systems | ✅ Complete  |
| 57 | Chapter Announcement System | ✅ Complete |
| 58 | Equipment System | ✅ Complete |
| 59 | Blueprint Event Hook Library ⭐ | ✅ Complete |
| 60 | Animation State Driver ⭐ | ✅ Complete |
| 61 | NPC Navigation System | ✅ Complete |
| 62 | Tutorial System | ✅ Complete |
| 63 | Loading Screen & Credits | ✅ Complete |
| 64 | Combat Utility Systems | ✅ Complete |
| 65 | Settings & DataTable Integration ⭐ | ✅ Complete |
| 66 | Music Crossfade & Fettlewick Scheduler | ✅ Complete |
| 67 | Game Over Screen & First Boot | ✅ Complete |
| 68 | Button Prompts & Inventory Sort | ✅ Complete |
| 69 | Quest HUD, Subtitle Sync & Platform Hooks | ✅ Complete |
| 70 | Character Page & Progression Display | ✅ Complete |
| 71 | Hotbar & Control Layout System | ✅ Complete |
| 72 | Companion Tactical Advisory & Zone Intelligence | ✅ Complete |
| 73 | Enemy Skill System & Archon AI | ✅ Complete |
| 74 | Combat Banter & World Reactivity | ✅ Complete |
| 75 | Target Lock, AOE Preview & Interrupts | ✅ Complete |
| 76 | Ambient Audio & World Audio Systems | ✅ Complete |
| 77 | Crafting UI & Equipment Enhancement | ✅ Complete |
| 78 | Companion Relationships & Party Reactions | ✅ Complete |
| 79 | Underwater Movement & Tidestone System | ✅ Complete |
| 80 | Guided Traversal System | ✅ Complete |
| 81 | Day/Night Driver, Gold Sinks, Lore Reader, Dynamic Difficulty & Color Accessibility | ✅ Complete |
| 82 | Downed State, Enemy Flee, Environmental Hazards, Boss Arena Seal, Combat Log & Death Effects | ✅ Complete |
| 83 | Companion Exploration Abilities, Post-Boss World State, Elemental Terrain, Examine System & NPC Exceptions | ✅ Complete |
| 84 | Quest Journal, Narrative Log, Buyback, Stack Limits, Key Item Protection & Loot Comparison | ✅ Complete |
| 85 | Cutscene Gallery, Sound Test, Post-Game Stats, Colorblind Test, Follow Formation, Puzzle Hints & Loot Despawn | ✅ Complete |
| 86 | VBattleManager — ATB Combat Orchestrator | ✅ Complete |
| 87 | Black Market Shop Wiring | ✅ Complete |
| 88 | QA Polish Pass (GDD Part 14 Verification) | ✅ Complete |
| 89 | Dialogue Flesh-Out — Ambient Banks, Boss Dialogue, Voryn Script, 72 Ambient Lines, 5 Campfire Scenes & Wiring Reference | ✅ Complete |
| 89 Polish | Blueprint Hook Audit — `GetCurrentNodeData`, `VoiceLineRegistry`, `TriggerInnRestFromCurrentParty`, `GetStatsWithModifiers` | ✅ Complete |
| 90 | Content Completion & BP Surface Area — Maren ambient lines, 37 companion scenes, 36 quest dialogues, BP wiring guide Parts 5–7, `OnRelationshipTierChanged` BlueprintAssignable | ✅ Complete |
| 91 | Save System Completeness Audit — 17 missing subsystem save/load paths wired in VSaveManager (ZoneManager, WeatherSystem, Buyback, Veilbound, UnveiledRank, RelationshipManager, etc.) | ✅ Complete |
| 92 | Encounter Tuning & Spawn Population — `FVEnemyDef` stat budgets for all 38 enemies; `VAllEncountersData.h` with 43 named encounters across all 9 kingdoms + dungeon zones | ✅ Complete |
| 93 | Integration Correctness Pass — VBattleManager boss dialogue/BossID/camera wiring, VProtagonist shadow MPC else-branch, VSaveManager protagonist actor save/restore | ✅ Complete |
| 94 | Pre-Confirm Skill Preview + NG+ Phase Gates + Difficulty AI Audit — `VSkillPreviewSystem`, `VSkillPreviewWidget`, `bRequiresNGPlus` gate in VBossCharacter, VBurstSystem live difficulty wiring, VDownedStateSystem Easy auto-revive | ✅ Complete |
| 95 | Gap Closure & Save Audit — Inn HP/MP restore difficulty-scaled, VDownedStateSystem + VEscapeSystem wired into VBattleManager loop, EVMasteryStatChoice Lv30 delegate + persistence, Easy companion AI aggressiveness, inventory/hotbar/companion/achievement save blocks | ✅ Complete |
| 96 | Character Creation Save + Bond Items — CharacterName/race/class/origin wired in VSaveManager; 8 companion bond item definitions added to VAllItemsData.h | ✅ Complete |
| 97 | Stat TODO Closure — ClassDataAsset UPROPERTY on VBaseCharacter, difficulty HP scaling, Lv20 class mastery, NullriftStack zone scaling, ApplyStatGrowth via grade table, OriginChoice 4-path switch, VInCombatSkillMenuWidget 3 stubs replaced | ✅ Complete |
| 98 | Codebase Audit — VStatBreakdownWidget mastery+difficulty display, VActiveBuffPanelWidget VBuffStackManager wiring, VBaseCharacter NG+ cap live, VDungeonZone lock gate + `OnDungeonZoneLocked` BIE, VHalfRaceComponent + VBuffStackManager RecalculateAll hookups | ✅ Complete |
| 99 | Economy Integration — shop gold wired to VDataRegistry (4 stubs), enemy gold drop through VCurrencyManager, stale HasElementShield() TODO removed | ✅ Complete |
| 100 | Enemy & Boss HP Bar Widgets — `VEnemyHPBarWidget` floating Screen-space bar via UWidgetComponent on AVEnemyCharacter; `VBossHPBarWidget` full-width viewport bar managed by VHUD Blueprint; `VBattleManager::OnBossHPChanged` delegate | ✅ Complete |
| 101 | Enchantment Slot System + Bond Recipe Auto-Learn — `UVEnchantmentData` DataAsset, `UVEnchantmentSystem` GameInstanceSubsystem (3 enchantment types: Imprint/Weave/Binding), `UVEnchantmentWidget` UI, stat pipeline integration via `VEquipmentComponent::GetAggregateStatBonuses`, save/load wired in VSaveManager, bond recipe auto-learn via `VCraftingSystem::HandlePersonalQuestCompleted` | ✅ Complete |
| 102 | Armor & Accessory Data System — `VAllArmorData.h` (33 body armor definitions), `VAllAccessoriesData.h` (21 accessory definitions), 4 new UPROPERTY stat fields on `VArmorData` (ATKBonus/MAGBonus/MaxHPBonus/MaxMPBonus), `VEquipmentComponent::GetAggregateStatBonuses` reads all 7 stat fields, `VDataRegistry` armor/accessory lookup API | ✅ Complete |
| 103 | Hit Feedback & Damage Numbers — `UVHitFeedbackComponent` (per-character hit flash via material parameter lerp), `EVHitType` enum (Normal/Weakness/Critical/WeaknessCrit/Resisted/Stagger), `VBattleManager::OnDamageDealt` BlueprintAssignable delegate, `NotifyDamageResolved()` resolves hit type + triggers flash + broadcasts to Blueprint pool | ✅ Complete |
| 104 | Weather Combat Modifiers — `UVWeatherCombatModifier` stateless utility, GDD §3.1 weather×element table (Rain Water+10%/Fire-10%, Storm Air+10%/Fire-10%, Snow/Blizzard Ice+10%, Sandstorm Earth+10%), `FVDamageParams::WeatherMultiplier` field wired into VDamageCalculator Step 8, `ApplyWeatherTurnEffects` fires Rain Burn-clear and Snow/Blizzard Slow at battle start | ✅ Complete |
| 105 | Enemy Content Expansion — 30 new field enemies across 8 kingdoms (Traderna, Aethori, Rimvael, Embral, Durmghal, Lumaveth, Ferakhul, Noxvael, Selmyra); E/D/C/B tier; stat budgets follow Phase 92 tier reference; fills mid-game encounter gaps | ✅ Complete |
| 106 | Combat Speed Toggle — UVCombatSpeedWidget HUD button cycles 1×/2×/3× combat speed; VBattleManager timer delays scaled by multiplier; CycleSpeed()/GetCombatSpeedMultiplier() UFUNCTIONs; locked-moment override via VGameSpeedManager | ✅ Complete |
| 107 | Quest Waypoint System — AVQuestWaypointActor (invisible level marker + proximity sphere), UVQuestWaypointSubsystem (activates correct actor via OnTrackedQuestChanged), UVQuestWaypointWidget compass HUD (arrow mode + cross-zone hint mode); no floating 3D markers per GDD §5.2 | ✅ Complete |
| 108 | Camp Rest System — UVCampRestSystem (3-gate CanRest, BeginCampRest, dawn encounter roll with 20%/35% chance), UVCampRestWidget confirmation screen (party HP/MP preview, FVCampRestMemberPreview); ZoneGroupID on UVEncounterData; RegisterEncounterAsset + GetRandomEncounterForZone on VEncounterManager; bForbidCampRest on AVDungeonZone | ✅ Complete |
| 109 | Stagger Celebration System — UVStaggerCelebrationSystem (0.6 s locked-moment window via VGameSpeedManager, reentrancy guard for chain-reaction double-stagger, ForceEndCelebration on combat end); FVStaggerCelebrationParams; GetBaseShieldCount() on VBreakSystem; VBattleManager NotifyBreakCompleted extended with BreakElement param; BP wiring guide Part 26; runtime guide Flow 26 | ✅ Complete |
| 110 | TODO/Stub Closure — equipment stat bonuses wired in VBaseCharacter::GetStatWithModifiers via FindComponentByClass; VShopkeeperComponent DataRegistry gold lookup + Fisher-Yates RefreshStock + ActiveRotatingStock pipeline; VCompanion constructor now creates AnimationState/EquipmentComponent/SkillStateTracker; VStatBreakdownWidget armor/accessory bonus rows; BestiaryTotalEntryCount corrected to 68; stale Phase 4/70 TODO comments cleaned | ✅ Complete |
| 111 | Combat Feedback Completion — VTacticalAdvisorSystem weapon element match +2 scoring via TActorIterator + VInventoryComponent; racial passive +1 scoring via CompanionRaceElementMap (hardcoded per GDD §12 origin kingdoms); VTurnOrderWidget stale Phase 35 stub comment replaced; VStatBreakdownWidget active buff modifier rows via VBuffStackManager GetTotalStatModifier/GetTotalFlatBonus with EVCharacterStatID→EVStatType mapping | ✅ Complete |
| 112 | Character Systems Completion — `bIsSummonSkill`/`SpiritBeastClass`/`MaxSpiritBeasts` added to `UVSkillNode`; `VSkillEffectExecutor` section 6 creates `UVSkillEffectSummon` with `bConfluenceOverride` when skill flag is set; Maren origin case 3 raised to +5 standing + `Protagonist_MarenDeepDiverAccess` quest flag via VQuestManager | ✅ Complete |
| 113 | Final Stub Closure — `FOnWeaponSlotUnlocked` delegate on `VInventoryComponent` + Lv5 broadcast in `VBaseCharacter`; `ForbiddenSelfDamagePercent` field on `UVSkillNode` wired to `VSkillEffectExecutor`; Perfect Mirror populates `MirroredSkillSlots` via `VSkillStateTracker::GetAvailableSkills()`; `ActorHasTag("PartyMember")` heuristic documented as final implementation; `BaseDamage` comparison row in `VEquipmentWidget`; `VAchievementManager` beacon count replaced with `ValdruunConstants::TotalLeyBeacons` | ✅ Complete |
| 114 | Development Gap Closure Prep — `docs/development-gap-closure.md` vertical-slice checklist, Blueprint/save-load/TODO matrices, `tools/valdruun_readiness_check.py` non-UE static readiness checks, stale DataRegistry expected counts aligned, and missing Hearthpost NPC definition added | ✅ Complete |

> Architecture fixes applied alongside phases: VChainReactionSystem, VCompanion actor, VHalfRaceComponent, VDungeonZone, Overworld party breadcrumb trail (15B)

---

## Architecture Stats

| Metric | Count |
|--------|-------|
| C++ source files | ~664 |
| Total lines of C++ | ~187,650 |
| Game subsystems (UGameInstanceSubsystem) | 56 |
| Actor components | 21 |
| Data asset types (UDataAsset) | 57 |
| UUserWidget screens | 71 |
| Save structs | 14 |
| Static data definitions (items/weapons/skills/quests/enemies/NPCs/zones) | 348 |

---

## Next Steps

1. Phase 115 — Firstaria playable vertical slice implementation (engine/editor work): one map, one encounter, one skill-preview path, one reward path, one save/load proof
2. Use `docs/development-gap-closure.md` as the acceptance checklist before adding more backend systems
3. Wire Blueprint visual implementations for all UI widgets needed by the slice (HUD, turn order, skill preview, enemy HP, combat log, rewards, save/load)
4. Populate `BP_VAudioManager` → `VoiceLineRegistry` with VO assets for all FName-based dialogue systems
5. Populate BP_DataRegistry Blueprint subclass with all DataAssets and run `python3 tools/valdruun_readiness_check.py static-data` before editor validation
6. Level streaming, Firstaria encounter trigger, and campfire trigger volumes
7. Run `python3 tools/valdruun_readiness_check.py all` before each phase handoff; resolve ERROR findings or document why they are engine/editor-only

---

## License

Private repository — all rights reserved.
