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

```
Source/Valdruun/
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
│   ├── VLeyLineSubsystem       Ley line network, Nullrift spread
│   ├── VWeatherSystem          Regional weather, combat modifiers
│   ├── VTimeSubsystem          24-min day cycle, time flags
│   ├── VDungeonZone            Zone structure, checkpoint Beacons
│   └── VWaystoneSubsystem      Fast travel, charge management
│
├── Quests/
│   ├── VQuestManager           Flag system, decision tracking
│   ├── VQuestData              Quest definition data assets
│   ├── VGuildPost              Commission tiers, Unveiled Marks
│   └── VCityStanding           Per-city reputation, 6-tier system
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

**Phases complete:** 1 through 9, 9B (menu system), 10 (input system), 11 (game flow manager), 12 (enemy AI), 13 (dialogue system + Patch B speaker portraits), 14 (audio manager + Patch C Spine sound map), 15 (cosmetic pet companions + cinematic system), 15B (overworld party breadcrumb trail), 16 (XP and level-up flow), 17 (camera system), 18 (interaction system), 19 (party swap screen + Patch D companion display data), 20 (minimap and compass), 21 (achievement system + Patch E visual fields), 22 (bestiary + Patch F enemy display data), 23 (memory stone system + Patch G visual data), 24 (codex / lore system + Patch H category display data), 25 (spawn system), 26 (NPC system + Patch I: NPC portrait display data), 27 (loot system), 28 (currency manager + persistent HUD widget), 29 (shop transaction system), 30 (combat rewards screen), 31 (character creation screen — 6-screen flow, class progression preview, shadow resolve), 32 (battle formation screen — 3×3 grid, slot widgets, drag/drop, class recommendations), 33 (in-combat skill menu + Patch B game speed multiplier system), 34 (chain reaction tracker — element-sequence chains, Weave Reactions, chain notification widget), 35 (skill state tracker + Patch J skill & weapon combat display data), 36 (zone & level manager + Patch K kingdom & zone display data), 37 (dungeon manager — dungeon data assets, per-dungeon progress tracking, checkpoint actor), 38 (map reveal system — fog of war, beacon/cartographer/zone reveals, Patch L map visual data), 39 (Null Anchor tracker — 9 anchors, EVAnchorState, weakening/destruction, codex widget), 40 (Cascade Finale System — 9 teams, success formula, True Ending conditions, Sevenfold Motif, planning widget), 41 (New Game Plus Manager — carry-over/reset, exclusive content unlocks, enemy scaling, HUD badge), 70 (character page and progression display — stat sheet, landmark progress, buff panel, skill tree preview)
**Architecture fixes applied:** VChainReactionSystem (Phase 34), VCompanion actor (Phase 7), VHalfRaceComponent (Phase 52 refactor), VDungeonZone (Phase 37)
**Next task:** Phase 42 — Chapter State Machine

UE5 project is created and all foundation C++ is written.
Total: **~308 source files**, **~98,200 lines** of C++ (estimate after Phase 41).

---

## DO NOT RECREATE — Completed Files

These files already exist. Never rewrite or recreate them. If a change is
needed, read the file first and edit only the specific part that requires
updating.

```
Source/Valdruun/VGameConstants.h
Source/Valdruun/VTypes.h

Source/Valdruun/Characters/VBaseCharacter.h/.cpp
Source/Valdruun/Characters/VProtagonist.h/.cpp

Source/Valdruun/Combat/VStatusEffectManager.h/.cpp
Source/Valdruun/Combat/VBreakSystem.h/.cpp
Source/Valdruun/Combat/VBurstSystem.h/.cpp
Source/Valdruun/Combat/VMomentumGauge.h/.cpp
Source/Valdruun/Combat/VCombatComponent.h/.cpp

Source/Valdruun/World/VDifficultySubsystem.h/.cpp
Source/Valdruun/World/VLeyLineSubsystem.h/.cpp
Source/Valdruun/World/VTimeSubsystem.h/.cpp
Source/Valdruun/World/VWeatherSystem.h/.cpp
Source/Valdruun/World/VWaystoneSubsystem.h/.cpp

Source/Valdruun/Classes/VSkillNode.h
Source/Valdruun/Classes/VSkillTree.h/.cpp
Source/Valdruun/Classes/VClassBase.h/.cpp
Source/Valdruun/Classes/VWeaponSkillTree.h/.cpp

Source/Valdruun/Items/VItemData.h
Source/Valdruun/Items/VWeaponData.h
Source/Valdruun/Items/VInventoryComponent.h/.cpp
Source/Valdruun/Items/VCraftingSystem.h/.cpp

Source/Valdruun/Quests/VQuestData.h
Source/Valdruun/Quests/VQuestManager.h/.cpp
Source/Valdruun/Quests/VGuildPost.h/.cpp
Source/Valdruun/Quests/VCityStanding.h/.cpp

Source/Valdruun/Companions/VCompanionData.h
Source/Valdruun/Companions/VCompanionManager.h/.cpp
Source/Valdruun/Companions/VApprovalSystem.h/.cpp
Source/Valdruun/Companions/VCampfireSystem.h/.cpp

Source/Valdruun/Save/VDecisionFlag.h
Source/Valdruun/Save/VValdruunSaveGame.h/.cpp
Source/Valdruun/Save/VSaveManager.h/.cpp

Source/Valdruun/UI/VHUD.h/.cpp
Source/Valdruun/UI/VInventoryWidget.h/.cpp
Source/Valdruun/UI/VSkillTreeWidget.h/.cpp
Source/Valdruun/UI/VWorldMapWidget.h/.cpp
Source/Valdruun/UI/VValdruunGameInstance.h/.cpp
Source/Valdruun/UI/VMainMenuWidget.h/.cpp
Source/Valdruun/UI/VPauseMenuWidget.h/.cpp
Source/Valdruun/UI/VSettingsWidget.h/.cpp
Source/Valdruun/UI/VSaveLoadWidget.h/.cpp

Source/Valdruun/Input/VInputConfig.h
Source/Valdruun/Input/VValdruunInputComponent.h/.cpp
Source/Valdruun/Input/VPlayerController.h/.cpp
Config/Input/VInputMappingContext.h

Source/Valdruun/VValdruunGameMode.h/.cpp
Source/Valdruun/VValdruunGameState.h/.cpp
Source/Valdruun/VGameFlowManager.h/.cpp

Source/Valdruun/AI/VEnemyData.h
Source/Valdruun/AI/VEnemyAIController.h/.cpp
Source/Valdruun/AI/VEnemyCharacter.h/.cpp
Source/Valdruun/AI/VBossCharacter.h/.cpp
Source/Valdruun/AI/VRiftbornCharacter.h/.cpp

Source/Valdruun/Combat/VChainReactionSystem.h/.cpp
Source/Valdruun/Characters/VCompanion.h/.cpp
Source/Valdruun/Characters/VHalfRaceComponent.h/.cpp
Source/Valdruun/World/VDungeonZone.h/.cpp

Source/Valdruun/Dialogue/VDialogueChoice.h
Source/Valdruun/Dialogue/VDialogueNode.h
Source/Valdruun/Dialogue/VDialogueData.h/.cpp
Source/Valdruun/Dialogue/VSpeakerDisplayData.h/.cpp
Source/Valdruun/Dialogue/VDialogueManager.h/.cpp
Source/Valdruun/Dialogue/VDialogueWidget.h/.cpp

Source/Valdruun/Audio/VMusicLayer.h
Source/Valdruun/Audio/VAudioManager.h/.cpp
Source/Valdruun/Audio/VSevenfoldTracker.h/.cpp
Source/Valdruun/Audio/VSpineEventSoundMap.h/.cpp

Source/Valdruun/Pets/VPetData.h
Source/Valdruun/Pets/VPetFollowerSubsystem.h/.cpp
Source/Valdruun/Pets/VPetCompanionActor.h/.cpp

Source/Valdruun/World/VOverworldFollowSubsystem.h/.cpp

Source/Valdruun/Cinematics/VCinematicData.h
Source/Valdruun/Cinematics/VCinematicManager.h/.cpp
Source/Valdruun/Cinematics/VCutsceneWidget.h/.cpp

Source/Valdruun/Progression/VLevelUpData.h/.cpp
Source/Valdruun/Progression/VExperienceManager.h/.cpp
Source/Valdruun/Progression/VLevelUpWidget.h/.cpp

Source/Valdruun/Camera/VCameraManager.h/.cpp
Source/Valdruun/Camera/VExplorationCamera.h/.cpp
Source/Valdruun/Camera/VCombatCamera.h/.cpp

Source/Valdruun/Interaction/IVInteractable.h
Source/Valdruun/Interaction/VInteractionComponent.h/.cpp
Source/Valdruun/Interaction/VInnInteractable.h/.cpp
Source/Valdruun/Interaction/VNPCInteractable.h/.cpp
Source/Valdruun/Interaction/VChestInteractable.h/.cpp
Source/Valdruun/Interaction/VLeyBeaconInteractable.h/.cpp

Source/Valdruun/Companions/VCompanionDisplayData.h/.cpp
Source/Valdruun/UI/VCompanionCardWidget.h/.cpp
Source/Valdruun/UI/VPartySwapWidget.h/.cpp

Source/Valdruun/UI/VMapIconData.h/.cpp
Source/Valdruun/UI/VMinimapWidget.h/.cpp
Source/Valdruun/UI/VCompassWidget.h/.cpp

Source/Valdruun/Achievements/VAchievementData.h
Source/Valdruun/Achievements/VAchievementCategoryData.h
Source/Valdruun/Achievements/VAchievementManager.h/.cpp
Source/Valdruun/Achievements/VAchievementWidget.h/.cpp

Source/Valdruun/AI/VBossDisplayData.h
Source/Valdruun/Codex/VBestiaryData.h
Source/Valdruun/Codex/VBestiaryManager.h/.cpp
Source/Valdruun/Codex/VBestiaryWidget.h/.cpp

Source/Valdruun/Codex/VMemoryStoneData.h
Source/Valdruun/Codex/VMemoryStoneManager.h/.cpp
Source/Valdruun/Codex/VMemoryStoneWidget.h/.cpp

Source/Valdruun/Codex/VCodexData.h
Source/Valdruun/Codex/VCodexCategoryData.h
Source/Valdruun/Codex/VCodexManager.h/.cpp
Source/Valdruun/Codex/VCodexWidget.h/.cpp

Source/Valdruun/Spawning/VSpawnData.h
Source/Valdruun/Spawning/VEncounterData.h
Source/Valdruun/Spawning/VSpawnVolume.h/.cpp
Source/Valdruun/Spawning/VSpawnManager.h/.cpp
Source/Valdruun/Spawning/VEncounterManager.h/.cpp

Source/Valdruun/NPC/VNPCData.h
Source/Valdruun/NPC/VNPCSchedule.h
Source/Valdruun/NPC/VNPCCharacter.h/.cpp
Source/Valdruun/NPC/VNPCManager.h/.cpp
Source/Valdruun/NPC/VShopkeeperComponent.h/.cpp
Source/Valdruun/NPC/VGuildContactComponent.h/.cpp
Source/Valdruun/NPC/VTravelingMerchant.h/.cpp
Source/Valdruun/NPC/VNPCDisplayData.h
Source/Valdruun/NPC/VGenericPortraitLibrary.h

Source/Valdruun/Items/VLootTable.h
Source/Valdruun/Items/VLootManager.h/.cpp
Source/Valdruun/Items/VLootPickupActor.h/.cpp
Source/Valdruun/UI/VLootResultWidget.h/.cpp

Source/Valdruun/Economy/VCurrencyManager.h/.cpp
Source/Valdruun/Economy/VCurrencyWidget.h/.cpp
Source/Valdruun/Economy/VShopItemSlotWidget.h/.cpp
Source/Valdruun/Economy/VShopWidget.h/.cpp
Source/Valdruun/Economy/VTradeWidget.h/.cpp

Source/Valdruun/UI/VXPBarWidget.h/.cpp
Source/Valdruun/UI/VCombatRewardsWidget.h/.cpp

Source/Valdruun/Classes/VClassDisplayData.h/.cpp
Source/Valdruun/UI/VCharacterCreationManager.h/.cpp
Source/Valdruun/UI/VCharacterCreationWidget.h/.cpp

Source/Valdruun/UI/VFormationSlotWidget.h/.cpp
Source/Valdruun/UI/VFormationWidget.h/.cpp
Source/Valdruun/UI/VRaceSelectWidget.h/.cpp
Source/Valdruun/UI/VClassSelectWidget.h/.cpp
Source/Valdruun/UI/VWeaponSelectWidget.h/.cpp
Source/Valdruun/UI/VOriginSelectWidget.h/.cpp
Source/Valdruun/UI/VCreationPreviewWidget.h/.cpp

Source/Valdruun/UI/VInCombatSkillMenuWidget.h/.cpp

Source/Valdruun/Core/VGameSpeedManager.h/.cpp
Source/Valdruun/Characters/VAnimationStateComponent.h/.cpp

Source/Valdruun/Combat/VChainReactionData.h
Source/Valdruun/Combat/VChainReactionTracker.h/.cpp
Source/Valdruun/UI/VChainReactionWidget.h/.cpp

Source/Valdruun/Combat/VSkillStateTracker.h/.cpp
Source/Valdruun/UI/VSkillSlotWidget.h/.cpp

Source/Valdruun/UI/VStatBreakdownWidget.h/.cpp
Source/Valdruun/UI/VStatSheetWidget.h/.cpp
Source/Valdruun/UI/VLandmarkProgressWidget.h/.cpp
Source/Valdruun/UI/VActiveBuffPanelWidget.h/.cpp
Source/Valdruun/UI/VSkillTreePreviewWidget.h/.cpp
Source/Valdruun/UI/VCharacterPageWidget.h/.cpp

Source/Valdruun/World/VKingdomDisplayData.h
Source/Valdruun/World/VZoneData.h
Source/Valdruun/World/VZoneManager.h/.cpp
Source/Valdruun/UI/VZoneTransitionWidget.h/.cpp

Source/Valdruun/World/VDungeonData.h
Source/Valdruun/World/VDungeonManager.h/.cpp
Source/Valdruun/World/VDungeonCheckpointActor.h/.cpp

Source/Valdruun/World/VMapRegionData.h
Source/Valdruun/World/VMapRevealManager.h/.cpp
Source/Valdruun/World/VMapDisplayData.h

Source/Valdruun/World/VNullAnchorData.h
Source/Valdruun/World/VNullAnchorManager.h/.cpp
Source/Valdruun/World/VNullAnchorActor.h/.cpp
Source/Valdruun/World/VNullAnchorWidget.h/.cpp

Source/Valdruun/Story/VCascadeTeamData.h
Source/Valdruun/Story/VCascadeManager.h/.cpp
Source/Valdruun/Story/VCascadeWidget.h/.cpp

Source/Valdruun/Progression/VNewGamePlusManager.h/.cpp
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
