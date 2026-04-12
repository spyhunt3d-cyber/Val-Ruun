---
name: base
description: Core conventions, tech stack, and project structure for Valdruun — UE5 C++ JRPG
---

## Activation

This is a **base skill** that always loads when working in this repository.

---

You are working in **Valdruun: The Waking Continent** — an HD-2D turn-based action RPG built in Unreal Engine 5.7 with C++ gameplay systems and Blueprint for visual/audio wiring only.

## Tech Stack
Unreal Engine 5.7 | C++17 | UMG/Slate UI | Enhanced Input | AIModule + NavigationSystem | Paper2D + Niagara | GameplayTags

## Project Layout
- `Valdruun/Valdruun.uproject` — UE5 project file (Engine: 5.7, Module: `VGame`)
- `Valdruun/Source/VGame/` — **ALL C++ lives here** (compiled by UBT as module `VGame`)
- `Valdruun/Source/VGame/VGame.Build.cs` — adds all subdirs as private include paths; bare `#include "VTypes.h"` works everywhere
- `Valdruun/Source/VGame/VGameConstants.h` — **every numeric constant**; no magic numbers anywhere else
- `Valdruun/Source/VGame/VTypes.h` — **all shared enums and structs** (elements, status effects, difficulty, etc.)
- `docs/game-bible/` — GDD + technical spec; read before implementing any system
- `docs/claude-phases.md` — per-phase implementation record (phases 41–71+)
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
~460 source files already exist. Full list in `CLAUDE.md` under "DO NOT RECREATE". Key roots:
- All `Combat/`, `Characters/`, `Classes/`, `World/`, `Quests/`, `Items/`, `UI/`, `Save/`, `Audio/`, `NPC/`, `Economy/`, `Core/`, `Data/` subdirectories are populated

## Phase Workflow (when completing a phase)
1. Add phase notes to `docs/claude-phases.md` using the template at the top of that file
2. Update `CLAUDE.md`: "Current Build Status" line + "DO NOT RECREATE" file list
3. Update `README.md` phase table + stats
4. Archive rule: every 15 phases, move oldest 15 into a new `docs/claude-phases-archive-<X>-<Y>.md`

## Current Build Status
Phases 1–71 complete (incl. 69 & 70). ~460 source files, ~142,000 lines C++. **Next phase: 72.**

## Data Registry Pattern
- `UVDataRegistry` (UGameInstanceSubsystem in `Data/VDataRegistry.h`) — 7 lookup TMaps
- Lookup pattern: `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)`
- Namespaces: `VItemIDs`, `VWeaponTypeIDs`, `VSkillIDs`, `VQuestIDs`, `VEnemyIDs`, `VNPCIDs`, `VZoneIDs/VCityIDs`

## Key Subsystems (all UGameInstanceSubsystem unless noted)
- `VDifficultySubsystem` — live difficulty multipliers
- `VStatRecalculationSystem` — 5-stage stat pipeline (base→equip→buffs→racial→difficulty)
- `VGameEventDispatcher` — 20 unified DYNAMIC_MULTICAST delegates; Blueprint binds here, not to individual subsystems
- `VDataTableRegistry` — balance DataTables (XP curve, gold multiplier, shop price)
- `VMusicCrossfadeManager` — click-free kingdom music transitions; wraps VAudioManager with timer-sequenced fade pipeline; replaces direct `SetCurrentKingdom()` calls
- `VFettlewickScheduler` — global query API for Fettlewick's current city and per-chapter inventory seed; bridges actor-level schedule to quest/achievement systems
- `VFirstBootManager` — first-launch detection + settings persistence; reads/writes `VSaveSlots::Settings` (`"SaveSlot_Settings"`); fires `OnFirstBootSequenceBegin` / `OnFirstBootSequenceComplete`; **never delete this slot via VSaveManager**
- `VPlatformManager` — wraps IOnlineSubsystem for rich presence, cloud saves, achievement routing; OSS headers in .cpp only (not .h); all ops null-check `IOnlineSubsystem::Get()` for PIE safety
- `VSaveManager` — 3 manual slots + 1 auto-save + 1 settings-only slot (`VSaveSlots::Settings`); settings slot is never shown in the save/load UI; `HotbarData` field on save game persists the 8-slot hotbar

---
**Last Updated:** 2026-04-11
