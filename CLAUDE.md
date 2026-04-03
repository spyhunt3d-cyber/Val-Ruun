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
- Active party: protagonist + max 2 companions (3 total)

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
**`Valdruun/Source/Valdruun/`** — this is the path UBT compiles.
The outer `Source/Valdruun/` directory (repo root level) is outside the `.uproject`
and is NOT compiled by UBT. Do NOT write new files there.

```
Valdruun/Source/Valdruun/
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
│   └── VVeilboundDetectionSystem   3-method detection, exposure pipeline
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

**Phases complete:** 1 through 9, 9B (menu system), 10 (input system), 11 (game flow manager), 12 (enemy AI), 13 (dialogue system + Patch B speaker portraits), 14 (audio manager + Patch C Spine sound map), 15 (cosmetic pet companions + cinematic system), 15B (overworld party breadcrumb trail), 16 (XP and level-up flow), 17 (camera system), 18 (interaction system), 19 (party swap screen + Patch D companion display data), 20 (minimap and compass), 21 (achievement system + Patch E visual fields), 22 (bestiary + Patch F enemy display data), 23 (memory stone system + Patch G visual data), 24 (codex / lore system + Patch H category display data), 25 (spawn system), 26 (NPC system + Patch I: NPC portrait display data), 27 (loot system), 28 (currency manager + persistent HUD widget), 29 (shop transaction system), 30 (combat rewards screen), 31 (character creation screen — 6-screen flow, class progression preview, shadow resolve), 32 (battle formation screen — 3x3 grid, slot widgets, drag/drop, class recommendations), 33 (in-combat skill menu + Patch B game speed multiplier system), 34 (chain reaction tracker — element-sequence chains, Weave Reactions, chain notification widget), 35 (skill state tracker + Patch J skill & weapon combat display data), 36 (zone & level manager + Patch K kingdom & zone display data), 37 (dungeon manager — dungeon data assets, per-dungeon progress tracking, checkpoint actor), 38 (map reveal system — fog of war, beacon/cartographer/zone reveals, Patch L map visual data), 39 (Null Anchor tracker — 9 anchors, EVAnchorState, weakening/destruction, codex widget), 40 (Cascade Finale System — 9 teams, success formula, True Ending conditions, Sevenfold Motif, planning widget), 41 (New Game Plus Manager — carry-over/reset, exclusive content unlocks, enemy scaling, HUD badge), 42 (Chapter State Machine — VChapterStateMachine subsystem, 5-chapter progression, milestone/unlock/lock-out tracking), 43 (True Ending Tracker — VTrueEndingTracker subsystem, 4-condition real-time monitoring, VTrueEndingWidget vague checklist), 44 (Veilbound Detection System — VVeilboundData DataAsset, VVeilboundDetectionSystem subsystem, 3 detection methods: ID Kit/Null Scent/Cassin dossier, exposure pipeline with quest flags and city standing), 45 (Unveiled Rank System — VUnveiledRankManager subsystem: automatic advancement via cumulative marks + quest counts, story-forced advance for Quest 3, Black Board access gate; VUnveiledRankWidget: rank badge + progress bar + live delegate bindings), 46 (Fast Travel Screen — VFastTravelWidget: destination list from unlocked beacons, inn free travel mode, confirmation step, Seraphveil block, quest lock; VFastTravelDestinationWidget: per-row entry widget with current-location badge and unavailability reason), 70 (character page and progression display — stat sheet, landmark progress, buff panel, skill tree preview)
**Architecture fixes applied:** VChainReactionSystem (Phase 34), VCompanion actor (Phase 7), VHalfRaceComponent (Phase 52 refactor), VDungeonZone (Phase 37)
**Next task:** Phase 47

UE5 project is created and all foundation C++ is written.
Total: **~334 source files**, **~106,500 lines** of C++ (estimate after Phase 46).

---

## DO NOT RECREATE — Completed Files

These files already exist. Never rewrite or recreate them. If a change is
needed, read the file first and edit only the specific part that requires
updating.

```
Valdruun/Source/Valdruun/VGameConstants.h
Valdruun/Source/Valdruun/VTypes.h

Valdruun/Source/Valdruun/Characters/VBaseCharacter.h/.cpp
Valdruun/Source/Valdruun/Characters/VProtagonist.h/.cpp

Valdruun/Source/Valdruun/Combat/VStatusEffectManager.h/.cpp
Valdruun/Source/Valdruun/Combat/VBreakSystem.h/.cpp
Valdruun/Source/Valdruun/Combat/VBurstSystem.h/.cpp
Valdruun/Source/Valdruun/Combat/VMomentumGauge.h/.cpp
Valdruun/Source/Valdruun/Combat/VCombatComponent.h/.cpp

Valdruun/Source/Valdruun/World/VDifficultySubsystem.h/.cpp
Valdruun/Source/Valdruun/World/VLeyLineSubsystem.h/.cpp
Valdruun/Source/Valdruun/World/VTimeSubsystem.h/.cpp
Valdruun/Source/Valdruun/World/VWeatherSystem.h/.cpp
Valdruun/Source/Valdruun/World/VWaystoneSubsystem.h/.cpp
Valdruun/Source/Valdruun/World/VVeilboundData.h
Valdruun/Source/Valdruun/World/VVeilboundDetectionSystem.h/.cpp

Valdruun/Source/Valdruun/Classes/VSkillNode.h
Valdruun/Source/Valdruun/Classes/VSkillTree.h/.cpp
Valdruun/Source/Valdruun/Classes/VClassBase.h/.cpp
Valdruun/Source/Valdruun/Classes/VWeaponSkillTree.h/.cpp

Valdruun/Source/Valdruun/Items/VItemData.h
Valdruun/Source/Valdruun/Items/VWeaponData.h
Valdruun/Source/Valdruun/Items/VInventoryComponent.h/.cpp
Valdruun/Source/Valdruun/Items/VCraftingSystem.h/.cpp

Valdruun/Source/Valdruun/Quests/VQuestData.h
Valdruun/Source/Valdruun/Quests/VQuestManager.h/.cpp
Valdruun/Source/Valdruun/Quests/VGuildPost.h/.cpp
Valdruun/Source/Valdruun/Quests/VCityStanding.h/.cpp
Valdruun/Source/Valdruun/Quests/VUnveiledRankDisplayData.h
Valdruun/Source/Valdruun/Quests/VUnveiledRankManager.h/.cpp
Valdruun/Source/Valdruun/Quests/VUnveiledRankWidget.h/.cpp

Valdruun/Source/Valdruun/Companions/VCompanionData.h
Valdruun/Source/Valdruun/Companions/VCompanionManager.h/.cpp
Valdruun/Source/Valdruun/Companions/VApprovalSystem.h/.cpp
Valdruun/Source/Valdruun/Companions/VCampfireSystem.h/.cpp

Valdruun/Source/Valdruun/Save/VDecisionFlag.h
Valdruun/Source/Valdruun/Save/VValdruunSaveGame.h/.cpp
Valdruun/Source/Valdruun/Save/VSaveManager.h/.cpp

Valdruun/Source/Valdruun/UI/VHUD.h/.cpp
Valdruun/Source/Valdruun/UI/VInventoryWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VSkillTreeWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VWorldMapWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VFastTravelWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VFastTravelDestinationWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VValdruunGameInstance.h/.cpp
Valdruun/Source/Valdruun/UI/VMainMenuWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VPauseMenuWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VSettingsWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VSaveLoadWidget.h/.cpp

Valdruun/Source/Valdruun/Input/VInputConfig.h
Valdruun/Source/Valdruun/Input/VValdruunInputComponent.h/.cpp
Valdruun/Source/Valdruun/Input/VPlayerController.h/.cpp
Config/Input/VInputMappingContext.h

Valdruun/Source/Valdruun/VValdruunGameMode.h/.cpp
Valdruun/Source/Valdruun/VValdruunGameState.h/.cpp
Valdruun/Source/Valdruun/VGameFlowManager.h/.cpp

Valdruun/Source/Valdruun/AI/VEnemyData.h
Valdruun/Source/Valdruun/AI/VEnemyAIController.h/.cpp
Valdruun/Source/Valdruun/AI/VEnemyCharacter.h/.cpp
Valdruun/Source/Valdruun/AI/VBossCharacter.h/.cpp
Valdruun/Source/Valdruun/AI/VRiftbornCharacter.h/.cpp

Valdruun/Source/Valdruun/Combat/VChainReactionSystem.h/.cpp
Valdruun/Source/Valdruun/Characters/VCompanion.h/.cpp
Valdruun/Source/Valdruun/Characters/VHalfRaceComponent.h/.cpp
Valdruun/Source/Valdruun/World/VDungeonZone.h/.cpp

Valdruun/Source/Valdruun/Dialogue/VDialogueChoice.h
Valdruun/Source/Valdruun/Dialogue/VDialogueNode.h
Valdruun/Source/Valdruun/Dialogue/VDialogueData.h/.cpp
Valdruun/Source/Valdruun/Dialogue/VSpeakerDisplayData.h/.cpp
Valdruun/Source/Valdruun/Dialogue/VDialogueManager.h/.cpp
Valdruun/Source/Valdruun/Dialogue/VDialogueWidget.h/.cpp

Valdruun/Source/Valdruun/Audio/VMusicLayer.h
Valdruun/Source/Valdruun/Audio/VAudioManager.h/.cpp
Valdruun/Source/Valdruun/Audio/VSevenfoldTracker.h/.cpp
Valdruun/Source/Valdruun/Audio/VSpineEventSoundMap.h/.cpp

Valdruun/Source/Valdruun/Pets/VPetData.h
Valdruun/Source/Valdruun/Pets/VPetFollowerSubsystem.h/.cpp
Valdruun/Source/Valdruun/Pets/VPetCompanionActor.h/.cpp

Valdruun/Source/Valdruun/World/VOverworldFollowSubsystem.h/.cpp

Valdruun/Source/Valdruun/Cinematics/VCinematicData.h
Valdruun/Source/Valdruun/Cinematics/VCinematicManager.h/.cpp
Valdruun/Source/Valdruun/Cinematics/VCutsceneWidget.h/.cpp

Valdruun/Source/Valdruun/Progression/VLevelUpData.h/.cpp
Valdruun/Source/Valdruun/Progression/VExperienceManager.h/.cpp
Valdruun/Source/Valdruun/Progression/VLevelUpWidget.h/.cpp

Valdruun/Source/Valdruun/Camera/VCameraManager.h/.cpp
Valdruun/Source/Valdruun/Camera/VExplorationCamera.h/.cpp
Valdruun/Source/Valdruun/Camera/VCombatCamera.h/.cpp

Valdruun/Source/Valdruun/Interaction/IVInteractable.h
Valdruun/Source/Valdruun/Interaction/VInteractionComponent.h/.cpp
Valdruun/Source/Valdruun/Interaction/VInnInteractable.h/.cpp
Valdruun/Source/Valdruun/Interaction/VNPCInteractable.h/.cpp
Valdruun/Source/Valdruun/Interaction/VChestInteractable.h/.cpp
Valdruun/Source/Valdruun/Interaction/VLeyBeaconInteractable.h/.cpp

Valdruun/Source/Valdruun/Companions/VCompanionDisplayData.h/.cpp
Valdruun/Source/Valdruun/UI/VCompanionCardWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VPartySwapWidget.h/.cpp

Valdruun/Source/Valdruun/UI/VMapIconData.h/.cpp
Valdruun/Source/Valdruun/UI/VMinimapWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VCompassWidget.h/.cpp

Valdruun/Source/Valdruun/Achievements/VAchievementData.h
Valdruun/Source/Valdruun/Achievements/VAchievementCategoryData.h
Valdruun/Source/Valdruun/Achievements/VAchievementManager.h/.cpp
Valdruun/Source/Valdruun/Achievements/VAchievementWidget.h/.cpp

Valdruun/Source/Valdruun/AI/VBossDisplayData.h
Valdruun/Source/Valdruun/Codex/VBestiaryData.h
Valdruun/Source/Valdruun/Codex/VBestiaryManager.h/.cpp
Valdruun/Source/Valdruun/Codex/VBestiaryWidget.h/.cpp

Valdruun/Source/Valdruun/Codex/VMemoryStoneData.h
Valdruun/Source/Valdruun/Codex/VMemoryStoneManager.h/.cpp
Valdruun/Source/Valdruun/Codex/VMemoryStoneWidget.h/.cpp

Valdruun/Source/Valdruun/Codex/VCodexData.h
Valdruun/Source/Valdruun/Codex/VCodexCategoryData.h
Valdruun/Source/Valdruun/Codex/VCodexManager.h/.cpp
Valdruun/Source/Valdruun/Codex/VCodexWidget.h/.cpp

Valdruun/Source/Valdruun/Spawning/VSpawnData.h
Valdruun/Source/Valdruun/Spawning/VEncounterData.h
Valdruun/Source/Valdruun/Spawning/VSpawnVolume.h/.cpp
Valdruun/Source/Valdruun/Spawning/VSpawnManager.h/.cpp
Valdruun/Source/Valdruun/Spawning/VEncounterManager.h/.cpp

Valdruun/Source/Valdruun/NPC/VNPCData.h
Valdruun/Source/Valdruun/NPC/VNPCSchedule.h
Valdruun/Source/Valdruun/NPC/VNPCCharacter.h/.cpp
Valdruun/Source/Valdruun/NPC/VNPCManager.h/.cpp
Valdruun/Source/Valdruun/NPC/VShopkeeperComponent.h/.cpp
Valdruun/Source/Valdruun/NPC/VGuildContactComponent.h/.cpp
Valdruun/Source/Valdruun/NPC/VTravelingMerchant.h/.cpp
Valdruun/Source/Valdruun/NPC/VNPCDisplayData.h
Valdruun/Source/Valdruun/NPC/VGenericPortraitLibrary.h

Valdruun/Source/Valdruun/Items/VLootTable.h
Valdruun/Source/Valdruun/Items/VLootManager.h/.cpp
Valdruun/Source/Valdruun/Items/VLootPickupActor.h/.cpp
Valdruun/Source/Valdruun/UI/VLootResultWidget.h/.cpp

Valdruun/Source/Valdruun/Economy/VCurrencyManager.h/.cpp
Valdruun/Source/Valdruun/Economy/VCurrencyWidget.h/.cpp
Valdruun/Source/Valdruun/Economy/VShopItemSlotWidget.h/.cpp
Valdruun/Source/Valdruun/Economy/VShopWidget.h/.cpp
Valdruun/Source/Valdruun/Economy/VTradeWidget.h/.cpp

Valdruun/Source/Valdruun/UI/VXPBarWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VCombatRewardsWidget.h/.cpp

Valdruun/Source/Valdruun/Classes/VClassDisplayData.h/.cpp
Valdruun/Source/Valdruun/UI/VCharacterCreationManager.h/.cpp
Valdruun/Source/Valdruun/UI/VCharacterCreationWidget.h/.cpp

Valdruun/Source/Valdruun/UI/VFormationSlotWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VFormationWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VRaceSelectWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VClassSelectWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VWeaponSelectWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VOriginSelectWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VCreationPreviewWidget.h/.cpp

Valdruun/Source/Valdruun/UI/VInCombatSkillMenuWidget.h/.cpp

Valdruun/Source/Valdruun/Core/VGameSpeedManager.h/.cpp
Valdruun/Source/Valdruun/Characters/VAnimationStateComponent.h/.cpp

Valdruun/Source/Valdruun/Combat/VChainReactionData.h
Valdruun/Source/Valdruun/Combat/VChainReactionTracker.h/.cpp
Valdruun/Source/Valdruun/UI/VChainReactionWidget.h/.cpp

Valdruun/Source/Valdruun/Combat/VSkillStateTracker.h/.cpp
Valdruun/Source/Valdruun/UI/VSkillSlotWidget.h/.cpp

Valdruun/Source/Valdruun/UI/VStatBreakdownWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VStatSheetWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VLandmarkProgressWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VActiveBuffPanelWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VSkillTreePreviewWidget.h/.cpp
Valdruun/Source/Valdruun/UI/VCharacterPageWidget.h/.cpp

Valdruun/Source/Valdruun/World/VKingdomDisplayData.h
Valdruun/Source/Valdruun/World/VZoneData.h
Valdruun/Source/Valdruun/World/VZoneManager.h/.cpp
Valdruun/Source/Valdruun/UI/VZoneTransitionWidget.h/.cpp

Valdruun/Source/Valdruun/World/VDungeonData.h
Valdruun/Source/Valdruun/World/VDungeonManager.h/.cpp
Valdruun/Source/Valdruun/World/VDungeonCheckpointActor.h/.cpp

Valdruun/Source/Valdruun/World/VMapRegionData.h
Valdruun/Source/Valdruun/World/VMapRevealManager.h/.cpp
Valdruun/Source/Valdruun/World/VMapDisplayData.h

Valdruun/Source/Valdruun/World/VNullAnchorData.h
Valdruun/Source/Valdruun/World/VNullAnchorManager.h/.cpp
Valdruun/Source/Valdruun/World/VNullAnchorActor.h/.cpp
Valdruun/Source/Valdruun/World/VNullAnchorWidget.h/.cpp

Valdruun/Source/Valdruun/Story/VCascadeTeamData.h
Valdruun/Source/Valdruun/Story/VCascadeManager.h/.cpp
Valdruun/Source/Valdruun/Story/VCascadeWidget.h/.cpp

Valdruun/Source/Valdruun/Progression/VNewGamePlusManager.h/.cpp
```

---

## DataTable Pipeline (Phase 48)

All game data lives in UE5 DataTables editable in the editor.
**DO NOT hardcode game data in C++.**
**DO NOT recreate data that belongs in DataTables.**

DataTables defined in `VDataTableRegistry.h` (Phase 48):
```
DT_Items          DT_Weapons        DT_Skills         DT_Enemies
DT_Quests         DT_NPCs           DT_Zones          DT_Companions
DT_ChapterScaling DT_ShopInventory  DT_LootTables     DT_Credits
DT_Tutorials      DT_Tips           DT_Dialogue       DT_Rumors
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
