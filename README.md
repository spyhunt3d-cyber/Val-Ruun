# Valdruun: The Waking Continent

A turn-based action RPG built in Unreal Engine 5.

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
│   └── game-bible/          Full design documentation (5 documents)
├── Source/
│   └── Valdruun/            C++ gameplay systems
│       ├── Combat/          ATB+, Break, Burst, Status Effects
│       ├── Characters/      Protagonist, Companions, Stats
│       ├── Classes/         11 playable classes, skill trees
│       ├── World/           Ley lines, weather, time, dungeons
│       ├── Quests/          Quest manager, guild system, city standing
│       ├── Items/           Inventory, weapons, crafting
│       ├── Companions/      Roster, approval, campfire scenes
│       ├── Save/            Save slots, decision flags
│       └── UI/              HUD, menus, map
├── Content/                 UE5 assets (Blueprints, Maps, Audio, Sprites)
├── Config/                  UE5 configuration files
├── CLAUDE.md                Claude Code project context (read first)
└── ARCHITECTURE.md          Full engineering specification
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
- Unreal Engine 5 (latest stable) — [Download from Epic Games Launcher](https://www.unrealengine.com)
- Node.js >= 18.0.0 — for UnrealClaude MCP bridge
- Claude Code CLI — `npm install -g @anthropic-ai/claude-code`
- Git

### UnrealClaude Plugin (Claude Code inside UE5 Editor)
```bash
git clone https://github.com/Natfii/UnrealClaude.git
# Follow installation instructions at:
# https://github.com/Natfii/UnrealClaude
```

### First Time Setup
```bash
git clone git@github.com:spyhunt3d-cyber/valdruun.git
cd valdruun
# Open valdruun.uproject in UE5 once the project file is generated
```

---

## Development Approach

**Brenden handles:** Visual elements (sprites, environments, lighting, shaders), audio implementation, Blueprint visual scripting for non-logic elements.

**Claude Code handles:** All C++ gameplay architecture — combat engine, character systems, save system, quest logic, UI data binding.

**Workflow:** Use Claude Code CLI (via UnrealClaude plugin or terminal) for all C++ work. Always read `CLAUDE.md` first for full project context.

---

## Build Status

- [x] Game bible documentation complete
- [x] Repository structure initialized
- [x] UE5 project created
- [x] UnrealClaude plugin installed
- [x] Phase 1 — Core C++ foundation (VGameConstants.h, VTypes.h, Build.cs)
- [x] Phase 2 — Character system (VBaseCharacter, VProtagonist)
- [x] Phase 3 — Combat system (VStatusEffectManager, VBreakSystem, VBurstSystem, VMomentumGauge, VCombatComponent)
- [x] Phase 4 — World systems (VDifficultySubsystem, VLeyLineSubsystem, VTimeSubsystem, VWeatherSystem, VWaystoneSubsystem)
- [x] Phase 5 — Classes & skill trees (VSkillNode, VSkillTree, VClassBase, VWeaponSkillTree)
- [x] Phase 6 — Items & economy (VItemData, VWeaponData, VInventoryComponent, VCraftingSystem, VQuestData, VQuestManager, VGuildPost, VCityStanding)
- [x] Phase 7 — Companion system (VCompanionData, VCompanionManager, VApprovalSystem, VCampfireSystem)
- [x] Phase 8 — Save system (VDecisionFlag, VValdruunSaveGame, VSaveManager)
- [x] Phase 9 — UI foundation (VHUD, VInventoryWidget, VSkillTreeWidget, VWorldMapWidget)
- [x] Phase 9B — Menu system (VValdruunGameInstance, VMainMenuWidget, VPauseMenuWidget, VSettingsWidget, VSaveLoadWidget)
- [x] Phase 10 — Input system (VInputConfig, VValdruunInputComponent, VPlayerController, VInputMappingContext)
- [x] Phase 11 — Game flow manager (VValdruunGameMode, VValdruunGameState, VGameFlowManager)
- [x] Phase 12 — Enemy AI (VEnemyData, VEnemyAIController, VEnemyCharacter, VBossCharacter, VRiftbornCharacter)
- [ ] Phase 13 — Pending

---

## Architecture Stats

| Metric | Count |
|--------|-------|
| C++ source files | 97 |
| Total lines of C++ | ~29,000 |
| Game subsystems (UGameInstanceSubsystem) | 12 |
| Actor components | 5 |
| Data asset types (UDataAsset) | 6 |
| UUserWidget screens | 7 |
| Save structs | 7 |

---

## Remaining Systems

The following systems from CLAUDE.md's module structure are not yet implemented:

- `Combat/VChainReactionSystem` — cross-skill combo detection
- `Characters/VCompanion` — companion actor class with approval/campfire wiring
- `Characters/VHalfRaceComponent` — dual racial passive management
- `World/VDungeonZone` — zone structure, checkpoint beacons

---

## Next Steps

1. Phase 13 — Battle Manager actor (spawns combatants, builds TurnQueue, calls SetCombatContext on VHUD)
2. Wire Blueprint visual implementations for all UI widgets
3. Level streaming and campfire trigger volumes
4. First playable prototype: combat encounter in Firstaria

---

## License

Private repository — all rights reserved.