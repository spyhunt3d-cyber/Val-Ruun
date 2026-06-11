# CLAUDE.md — Val'Ruun: The Waking Continent

This file gives Claude Code full context about the Val'Ruun project.
Read this entire file before writing or editing any code.

---

## Project Identity

**Title:** Val'Ruun: The Waking Continent
**Engine:** Unreal Engine 5 (latest stable)
**Language:** C++ for all gameplay systems. Blueprints for visual/audio hooks only.
**Genre:** Turn-based action RPG (HD-2D art style)
**Developer:** Solo developer — Brenden. Beginner-to-intermediate C++ level.
  → Always explain what code does in comments. Never write unexplained code.
  → Prefer clarity over cleverness. Simple, readable implementations first.
  → If there are two ways to do something, use the UE5-idiomatic way.

---

## Skills

- `.claude/skills/base/skill.md` — Core conventions, tech stack, and project structure
- `.claude/skills/dialogue/skill.md` — VDialogueWidget BIE contract, VDialogueManager delegate lifecycle, Blueprint wiring
- `.claude/skills/enchantment/skill.md` — Enchantment slot system: UVEnchantmentSystem, UVEnchantmentData, stat pipeline integration
- `.claude/skills/valdruun-cpp-review/skill.md` — C++ code review + Blueprint hook audit: severity-rated checklist for naming, macros, BIEs, delegates, save wiring, constants, UHT rules, and common phase mistakes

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
Val'Ruun's combat is read-and-react, not predict-and-plan.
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
- Pre-confirm skill preview panel showing projected damage, shield breaks, and status effects before committing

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
├── Combat/         VCombatComponent, VBreakSystem, VStatusEffectManager, VBurstSystem, VMomentumGauge, VChainReactionSystem
├── Characters/     VBaseCharacter, VProtagonist, VCompanion, VCharacterStats, VHalfRaceComponent
├── Classes/        VClassBase, VSkillNode, VSkillTree, VWeaponSkillTree, VSkillEffect*
├── World/          VLeyLineSubsystem, VWeatherSystem, VTimeSubsystem, VDungeonZone, VWaystoneSubsystem, + Veilbound/Overworld systems
├── Quests/         VQuestManager, VQuestData, VGuildPost, VCityStanding, VUnveiledRank*
├── Items/          VInventoryComponent, VItemData, VWeaponData, VCraftingSystem, VEquipmentComponent
├── Companions/     VCompanionManager, VApprovalSystem, VCampfireSystem
├── Pets/           VPetData, VPetFollowerSubsystem, VPetCompanionActor
├── Cinematics/     VCinematicData, VCinematicManager, VCutsceneWidget
├── Save/           VValdruunSaveGame, VDecisionFlag, VSaveManager
├── UI/             VHUD, VInventoryWidget, VSkillTreeWidget, VWorldMapWidget, + all screen widgets
├── Core/           VGameEventDispatcher, VBlueprintEventLibrary, VBlueprintQueryLibrary
└── Data/           VAllItemsData, VAllWeaponsData, VAllSkillsData, VAllQuestsData, VAllEnemiesData, VAllNPCsData, VAllZonesData, VDataRegistry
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
    Ice, Fire, Water, Earth, Air, Light, Shadow,
    Null    UMETA(DisplayName = "Null"),   // Seraphveil element — bypasses resistances
    None
};
```

Null bypasses elemental resistances but is countered by Resonance Magic (Vethran artifacts). Core late-game mechanic.

---

## Status Effects Reference

14 status effects in EVStatusEffect:
Bleed, Poison, Burn, Stun, Dizzy, Frozen, Blind, Slow, Paranoia,
NullriftStack, Stagger, Frenzy, Brunt, Echo

NullriftStack stacks up to 5, each stack −20% all stats. At 5 stacks: full Nullrift corruption.
Cleared by Nullward Tonic or the Bloodrite Healer's Nulldrain skill.

---

## Important Implementation Notes

1. ALWAYS comment every function explaining what it does and why.
2. NEVER silently fail — use UE_LOG for all error states.
3. Data-driven design preferred — use UDataAsset for skills, items, quests.
4. No magic numbers — all constants go in a central VGameConstants.h file.
5. Every system that touches save state must notify VSaveManager.
6. The Shadow Protagonist render state is a Material Parameter Collection — not a separate character class.
7. Difficulty can change at runtime — all scaling must read from a live difficulty subsystem, never cache difficulty at spawn time.
8. The Sevenfold Motif (7-note musical phrase) is tracked as a game flag — each partial appearance sets a bit in the save data.

---

## Current Build Status

**Phases complete:** 1–9, 9B, 10–35, 36 (zones), 37 (dungeons), 38 (map reveal), 39 (Null Anchors), 40 (Cascade Finale), 41 (NG+), 42 (Chapter State Machine), 43 (True Ending Tracker), 44 (Veilbound Detection), 45 (Unveiled Rank), 46 (Fast Travel Screen), 47 (Overworld Encounter Zone), 48 (Data Asset Population), 49 (Damage Calc & Elemental Table), 50 (Skill Effect Executor), 52 (Half-Race Passive), 57 (Chapter Announcement), 58 (Equipment System), 59 (Blueprint Event Hook Library), 60 (Animation State Driver), 61 (NPC Navigation), 62 (Tutorial System), 63 (Loading Screen & Credits), 64 (Combat Utility Systems), 65 (Settings & DataTable Integration), 66 (Music Crossfade & Fettlewick Scheduler), 67 (Game Over Screen & First Boot), 68 (Button Prompt System & Inventory Sort), 69 (Quest HUD, Subtitle Sync & Platform Hooks), 70 (Character Page & Progression Display), 71 (Hotbar & Control Layout System), 72 (Companion Tactical Advisory & Zone Intelligence), 73 (Enemy Skill System & Archon AI), 74 (Combat Banter & World Reactivity), 75 (Target Lock, AOE Preview & Interrupts), 76 (Ambient Audio & World Audio Systems), 77 (Crafting UI & Equipment Enhancement), 78 (Companion Relationships & Party Reactions), 79 (Underwater Movement & Tidestone System), 80 (Guided Traversal System), 81 (Day/Night Visual Driver, Gold Sinks, Lore Reader, Dynamic Difficulty & Color Accessibility), 82 (Combat Systems Completion — Downed State, Flee, Hazard Zones, Boss Arena, Combat Log, Death Effects), 83 (Companion Exploration Abilities, Post-Boss World State, Elemental Terrain & NPC Schedule Exceptions), 84 (Quest Journal, Narrative Log, Buyback, Stack Limits, Key Item Protection & Loot Comparison), 85 (Follow Formation, Loot Despawn, Puzzle Hints, Cutscene Gallery, Sound Test, Post-Game Stats & Colorblind Test), 86 (VBattleManager — ATB Combat Orchestrator), 87 (Black Market Shop Wiring), 88 (QA Polish Pass — GDD Part 14 verification, no code changes), 89 (Dialogue Flesh-Out — Ambient Bank System, Boss Dialogue, Voryn Script, 72 Ambient Lines, Campfire Scenes, Quest-Giver Templates), 90 (Content Completion & BP Surface Area — Maren ambient lines, 37 companion scenes, 36 quest dialogues, BP wiring guide Parts 5–7, OnRelationshipTierChanged BlueprintAssignable delegate), 91 (Save System Completeness Audit — 17 missing subsystem save/load paths wired in VSaveManager), 92 (Encounter Tuning & Spawn Population — FVEnemyDef stat budgets for 38 enemies, VAllEncountersData.h with 43 encounters), 93 (Integration Correctness Pass — VBattleManager boss dialogue/BossID/camera wiring, VProtagonist shadow MPC else-branch, VSaveManager protagonist actor save/restore stub replaced), 94 (Pre-Confirm Preview + NG+ Phase Gates + Difficulty AI Audit — VSkillPreviewSystem, VSkillPreviewWidget, bRequiresNGPlus gate in VBossCharacter, VBurstSystem live difficulty wiring, VDownedStateSystem Easy auto-revive, deleted empty Magic/ directory), 95 (Gap Closure & Save Audit — Inn HP/MP restore difficulty-scaled, VDownedStateSystem + VEscapeSystem wired into VBattleManager, EVMasteryStatChoice Lv30 delegate + persistence, Easy companion AI aggressiveness boost, comprehensive VSaveManager audit with inventory/hotbar/companion/achievement blocks), 96 (Character Creation Save + Bond Items — CharacterName/ChosenRace/ChosenHalfRace/ChosenClass/OriginChoice wired in VSaveManager; 8 companion bond item definitions added to VAllItemsData.h), 97 (Stat TODO Closure — ClassDataAsset UPROPERTY on VBaseCharacter, difficulty HP scaling wired, Lv20 class mastery bonus wired, NullriftStack zone+difficulty scaling wired, ApplyStatGrowth via ClassDataAsset in VProtagonist, OriginChoice 4-path switch wired, VInCombatSkillMenuWidget 3 stubs replaced with VDamageCalculator + VBreakSystem), 98 (Codebase Audit — VStatBreakdownWidget mastery+difficulty display fixed, VActiveBuffPanelWidget VBuffStackManager wired, VBaseCharacter NG+ level cap live, Die() cleanup, VDungeonZone lock gate + OnDungeonZoneLocked BIE, VHalfRaceComponent RecalculateAll on secondary passive, VBuffStackManager RecalculateAll on apply/expire), 99 (Economy Integration — VShopWidget + VTradeWidget 4× BaseValue=0 stubs wired to VDataRegistry::Get()->GetItem()->GoldValue; VEnemyCharacter gold drop routed through VCurrencyManager::AddGold; stale HasElementShield() TODO comment in VInCombatSkillMenuWidget clarified), 100 (Enemy & Boss HP Bar Widgets — VEnemyHPBarWidget floating Screen-space bar via UWidgetComponent on AVEnemyCharacter; VBossHPBarWidget full-width viewport bar managed by VHUD Blueprint; VBattleManager OnBossHPChanged delegate; Phase 100 constants; BP wiring guide Part 20; runtime guide Flows 19–20), 101 (Enchantment Slot System + Bond Recipe Auto-Learn — UVEnchantmentData DataAsset, UVEnchantmentSystem GameInstanceSubsystem, UVEnchantmentWidget UI, FVEnchantmentSlotIDs UHT wrapper, stat pipeline wired via VEquipmentComponent::GetAggregateStatBonuses, save/load in VSaveManager, bond recipe auto-learn via VCraftingSystem::HandlePersonalQuestCompleted; BP wiring guide Part 21; runtime guide Flows 21–22), 102 (Armor & Accessory Data System — VAllArmorData.h 33 definitions, VAllAccessoriesData.h 21 definitions, VArmorData.h ATK/MAG/MaxHP/MaxMP bonus fields, VEquipmentComponent aggregate stat pipeline extended, VDataRegistry armor/accessory lookup methods), 103 (Hit Feedback & Damage Numbers — UVHitFeedbackComponent with EVHitType flash durations, VBattleManager OnDamageDealt delegate + NotifyDamageResolved, VDamageNumberWidget wiring via VHUD Blueprint pool), 104 (Weather Combat Modifiers — UVWeatherCombatModifier stateless utility, WeatherMultiplier in FVDamageParams/FVDamageResult, VBattleManager weather turn effects + guard reset), 105 (Enemy Content Expansion — 30 new FVEnemyDef entries across 9 kingdoms: Traderna/Aethori/Rimvael/Embral/Durmghal/Lumaveth/Ferakhul/Noxvael/Selmyra, total enemy roster now 68), 106 (Combat Speed Toggle — UVCombatSpeedWidget HUD button cycles 1×/2×/3×, VBattleManager timer delays scaled by speed multiplier, CycleSpeed()/GetCombatSpeedMultiplier() UFUNCTIONs added, VGameSpeedManager locked-moment override wired via OnSpeedLocked/OnSpeedUnlocked BIEs), 107 (Quest Waypoint System — FVQuestObjectiveLocation struct + ObjectiveLocations array in VQuestData, AVQuestWaypointActor level-placed invisible marker with proximity sphere, UVQuestWaypointSubsystem GameInstanceSubsystem managing show/hide via OnTrackedQuestChanged, UVQuestWaypointWidget compass HUD with arrow mode + cross-zone hint mode; no floating 3D markers per GDD §5.2), 108 (Camp Rest System — UVCampRestSystem GameInstanceSubsystem: CanRest() 3-gate check, BeginCampRest() party HP/MP restore + dawn encounter roll, RollAndTriggerDawnEncounter with FRandRange; UVCampRestWidget confirmation screen with GetPartyRestPreview(); RegisterEncounterAsset() + GetRandomEncounterForZone() added to VEncounterManager; ZoneGroupID added to UVEncounterData; bForbidCampRest added to AVDungeonZone), 109 (Stagger Celebration System — UVStaggerCelebrationSystem GameInstanceSubsystem: TriggerCelebration() with 0.6 s locked-moment window via VGameSpeedManager, reentrancy guard extends timer on double-stagger, ForceEndCelebration() in ClearCombatState; FVStaggerCelebrationParams USTRUCT; GetBaseShieldCount() added to VBreakSystem; VBattleManager NotifyBreakCompleted extended with BreakElement param; BP wiring guide Part 26; runtime guide Flow 26), 110 (TODO/Stub Closure — equipment bonuses wired in VBaseCharacter via FindComponentByClass, VShopkeeperComponent DataRegistry gold lookup + Fisher-Yates RefreshStock + ActiveRotatingStock, VCompanion constructor creates AnimationState/EquipmentComponent/SkillStateTracker, VStatBreakdownWidget armor bonus rows via GetAggregateStatBonuses, BestiaryTotalEntryCount updated to 68, stale Phase 4/70 TODO comments cleaned), 111 (Combat Feedback Completion — VTacticalAdvisorSystem weapon element match +2 scoring via TActorIterator + VInventoryComponent, racial passive +1 scoring via CompanionRaceElementMap, VTurnOrderWidget stale Phase 35 stub comment replaced, VStatBreakdownWidget active buff modifier rows via VBuffStackManager GetTotalStatModifier/GetTotalFlatBonus with EVCharacterStatID→EVStatType mapping), 112 (Character Systems Completion — bIsSummonSkill/SpiritBeastClass/MaxSpiritBeasts added to UVSkillNode, VSkillEffectExecutor section 6 summon wiring creates UVSkillEffectSummon with bConfluenceOverride, Maren origin case 3 raised to +5 standing + Protagonist_MarenDeepDiverAccess flag via VQuestManager), 113 (Final Stub Closure — FOnWeaponSlotUnlocked delegate on VInventoryComponent + Lv5 broadcast in VBaseCharacter; ForbiddenSelfDamagePercent on VSkillNode wired to VSkillEffectExecutor; Perfect Mirror populates MirroredSkillSlots via VSkillStateTracker::GetAvailableSkills(); ActorHasTag("PartyMember") heuristic documented as final implementation; BaseDamage comparison row in VEquipmentWidget::BuildWeaponComparisonRows; VAchievementManager beacon count replaced with ValdruunConstants::TotalLeyBeacons), 114 (Development Gap Closure Prep — docs/development-gap-closure.md vertical-slice checklist, tools/valdruun_readiness_check.py non-UE readiness checks, stale DataRegistry counts aligned, missing Hearthpost NPC definition added)

**Next task:** Phase 115 — Firstaria playable vertical slice implementation in UE5 editor/PIE

Total: ~664 source files, ~187,650 lines of C++ (Phase 114: 2 new readiness files — docs/development-gap-closure.md and tools/valdruun_readiness_check.py; next executable game work is Phase 115 Firstaria vertical slice).

@docs/claude-phases.md

**Phase archives:**
- `docs/claude-phases-archive-1-10.md` — Phases 1–10
- `docs/claude-phases-archive-11-25.md` — Phases 11–25
- `docs/claude-phases-archive-26-40.md` — Phases 26–40

---

## DO NOT RECREATE — Completed Files

These files already exist. Never rewrite or recreate them. If a change is needed, read the file first and edit only the specific part that requires updating.

```
Valdruun/Source/VGame/VGameConstants.h
Valdruun/Source/VGame/VTypes.h

Valdruun/Source/VGame/Characters/VBaseCharacter.h/.cpp
Valdruun/Source/VGame/Characters/VProtagonist.h/.cpp
Valdruun/Source/VGame/Characters/VCompanion.h/.cpp
Valdruun/Source/VGame/Characters/VHalfRaceComponent.h/.cpp
Valdruun/Source/VGame/Characters/VAnimationStateData.h
Valdruun/Source/VGame/Characters/VAnimationStateComponent.h/.cpp

Valdruun/Source/VGame/Combat/VStatusEffectManager.h/.cpp
Valdruun/Source/VGame/Combat/VBreakSystem.h/.cpp
Valdruun/Source/VGame/Combat/VBurstSystem.h/.cpp
Valdruun/Source/VGame/Combat/VMomentumGauge.h/.cpp
Valdruun/Source/VGame/Combat/VCombatComponent.h/.cpp
Valdruun/Source/VGame/Combat/VChainReactionSystem.h/.cpp
Valdruun/Source/VGame/Combat/VChainReactionData.h
Valdruun/Source/VGame/Combat/VChainReactionTracker.h/.cpp
Valdruun/Source/VGame/Combat/VSkillStateTracker.h/.cpp
Valdruun/Source/VGame/Combat/VElementalTable.h
Valdruun/Source/VGame/Combat/VDamageCalculator.h/.cpp
Valdruun/Source/VGame/Combat/VCriticalHitSystem.h/.cpp
Valdruun/Source/VGame/Combat/VGuardParrySystem.h/.cpp
Valdruun/Source/VGame/Combat/VEscapeSystem.h/.cpp
Valdruun/Source/VGame/Combat/VItemCombatUse.h/.cpp
Valdruun/Source/VGame/Combat/VTurnTiebreaker.h
Valdruun/Source/VGame/Combat/VNullShieldVisualComponent.h/.cpp

Valdruun/Source/VGame/Classes/VSkillNode.h
Valdruun/Source/VGame/Classes/VSkillTree.h/.cpp
Valdruun/Source/VGame/Classes/VClassBase.h/.cpp
Valdruun/Source/VGame/Classes/VWeaponSkillTree.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffect.h
Valdruun/Source/VGame/Classes/VSkillEffectDamage.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectStatus.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectBuff.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectReposition.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectHeal.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectSummon.h/.cpp
Valdruun/Source/VGame/Classes/VSkillEffectExecutor.h/.cpp
Valdruun/Source/VGame/Classes/VClassDisplayData.h/.cpp

Valdruun/Source/VGame/World/VDifficultySubsystem.h/.cpp
Valdruun/Source/VGame/World/VLeyLineSubsystem.h/.cpp
Valdruun/Source/VGame/World/VTimeSubsystem.h/.cpp
Valdruun/Source/VGame/World/VWeatherSystem.h/.cpp
Valdruun/Source/VGame/World/VWaystoneSubsystem.h/.cpp
Valdruun/Source/VGame/World/VDungeonZone.h/.cpp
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
Valdruun/Source/VGame/World/VKingdomDisplayData.h
Valdruun/Source/VGame/World/VZoneData.h
Valdruun/Source/VGame/World/VZoneManager.h/.cpp
Valdruun/Source/VGame/World/VVeilboundData.h
Valdruun/Source/VGame/World/VVeilboundDetectionSystem.h/.cpp
Valdruun/Source/VGame/World/VOverworldPathData.h
Valdruun/Source/VGame/World/VOverworldEncounterZone.h/.cpp
Valdruun/Source/VGame/World/VOverworldPathWidget.h/.cpp
Valdruun/Source/VGame/World/VOverworldFollowSubsystem.h/.cpp
Valdruun/Source/VGame/World/VUnderwaterMovementComponent.h/.cpp
Valdruun/Source/VGame/World/VUnderwaterZoneComponent.h/.cpp
Valdruun/Source/VGame/World/VTraversalPath.h/.cpp
Valdruun/Source/VGame/World/VTraversalManager.h/.cpp
Valdruun/Source/VGame/World/VTraversalTriggerActor.h/.cpp
Valdruun/Source/VGame/World/VLiftActor.h/.cpp
Valdruun/Source/VGame/Audio/VMusicCrossfadeManager.h/.cpp
Valdruun/Source/VGame/NPC/VFettlewickScheduler.h/.cpp
Valdruun/Source/VGame/Audio/VZoneAmbientData.h
Valdruun/Source/VGame/Audio/VAmbientAudioManager.h/.cpp

Valdruun/Source/VGame/Items/VArmorData.h
Valdruun/Source/VGame/Items/VEquipmentEnhancementSystem.h/.cpp
Valdruun/Source/VGame/UI/VCraftingWidget.h/.cpp

Valdruun/Source/VGame/UI/VGameOverWidget.h/.cpp
Valdruun/Source/VGame/Core/VFirstBootManager.h/.cpp
Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.h/.cpp
Valdruun/Source/VGame/World/VSoftLockManager.h/.cpp
Valdruun/Source/VGame/UI/VButtonPromptLibrary.h/.cpp
Valdruun/Source/VGame/UI/VButtonPromptWidget.h/.cpp
Valdruun/Source/VGame/Characters/VHotbarComponent.h/.cpp
Valdruun/Source/VGame/UI/VHotbarWidget.h/.cpp
Valdruun/Source/VGame/UI/VHotbarAssignWidget.h/.cpp
Valdruun/Source/VGame/UI/VControlLayoutWidget.h/.cpp
Valdruun/Source/VGame/UI/VQuestTrackerWidget.h/.cpp
Valdruun/Source/VGame/UI/VSubtitleWidget.h/.cpp
Valdruun/Source/VGame/UI/VPlatformHookLibrary.h/.cpp
Valdruun/Source/VGame/UI/VZoneTooltipWidget.h/.cpp
Valdruun/Source/VGame/UI/VZoneBiomeInfoPanel.h/.cpp
Valdruun/Source/VGame/UI/VCompanionRecommendationWidget.h/.cpp
Valdruun/Source/VGame/UI/VCombatAdvisoryWidget.h/.cpp
Valdruun/Source/VGame/UI/VBanterWidget.h/.cpp

Valdruun/Source/VGame/Quests/VQuestData.h
Valdruun/Source/VGame/Quests/VQuestManager.h/.cpp
Valdruun/Source/VGame/Quests/VGuildPost.h/.cpp
Valdruun/Source/VGame/Quests/VCityStanding.h/.cpp
Valdruun/Source/VGame/Quests/VUnveiledRankDisplayData.h
Valdruun/Source/VGame/Quests/VUnveiledRankManager.h/.cpp
Valdruun/Source/VGame/Quests/VUnveiledRankWidget.h/.cpp

Valdruun/Source/VGame/Items/VItemData.h
Valdruun/Source/VGame/Items/VWeaponData.h
Valdruun/Source/VGame/Items/VInventoryComponent.h/.cpp
Valdruun/Source/VGame/Items/VCraftingSystem.h/.cpp
Valdruun/Source/VGame/Items/VLootTable.h
Valdruun/Source/VGame/Items/VLootManager.h/.cpp
Valdruun/Source/VGame/Items/VLootPickupActor.h/.cpp
Valdruun/Source/VGame/Items/VEquipmentSlot.h
Valdruun/Source/VGame/Items/VEquipmentComponent.h/.cpp
Valdruun/Source/VGame/Items/VStatRecalculationSystem.h/.cpp
Valdruun/Source/VGame/Items/VTidestoneData.h

Valdruun/Source/VGame/Companions/VCompanionData.h
Valdruun/Source/VGame/Companions/VCompanionManager.h/.cpp
Valdruun/Source/VGame/Companions/VApprovalSystem.h/.cpp
Valdruun/Source/VGame/Companions/VCampfireSystem.h/.cpp
Valdruun/Source/VGame/Companions/VCompanionDisplayData.h/.cpp
Valdruun/Source/VGame/Companions/VTacticalAdvisorSystem.h/.cpp
Valdruun/Source/VGame/Companions/VZoneThreatData.h
Valdruun/Source/VGame/Companions/VBanterData.h
Valdruun/Source/VGame/Companions/VBanterManager.h/.cpp
Valdruun/Source/VGame/UI/VBanterWidget.h/.cpp
Valdruun/Source/VGame/Companions/VRelationshipData.h
Valdruun/Source/VGame/Companions/VPartyReactionData.h
Valdruun/Source/VGame/Companions/VObservationData.h
Valdruun/Source/VGame/Companions/VCompanionRelationshipManager.h/.cpp
Valdruun/Source/VGame/Companions/VPartyReactionSystem.h/.cpp
Valdruun/Source/VGame/Companions/VCompanionObservationSystem.h/.cpp

Valdruun/Source/VGame/Combat/VTargetLockSystem.h/.cpp
Valdruun/Source/VGame/Combat/VTurnInterruptSystem.h/.cpp
Valdruun/Source/VGame/UI/VAOEPreviewWidget.h/.cpp

Valdruun/Source/VGame/Pets/VPetData.h
Valdruun/Source/VGame/Pets/VPetFollowerSubsystem.h/.cpp
Valdruun/Source/VGame/Pets/VPetCompanionActor.h/.cpp

Valdruun/Source/VGame/Cinematics/VCinematicData.h
Valdruun/Source/VGame/Cinematics/VCinematicManager.h/.cpp
Valdruun/Source/VGame/Cinematics/VCutsceneWidget.h/.cpp

Valdruun/Source/VGame/Save/VDecisionFlag.h
Valdruun/Source/VGame/Save/VValdruunSaveGame.h/.cpp
Valdruun/Source/VGame/Save/VSaveManager.h/.cpp

Valdruun/Source/VGame/Progression/VLevelUpData.h/.cpp
Valdruun/Source/VGame/Progression/VExperienceManager.h/.cpp
Valdruun/Source/VGame/Progression/VLevelUpWidget.h/.cpp
Valdruun/Source/VGame/Progression/VNewGamePlusManager.h/.cpp

Valdruun/Source/VGame/Camera/VCameraManager.h/.cpp
Valdruun/Source/VGame/Camera/VExplorationCamera.h/.cpp
Valdruun/Source/VGame/Camera/VCombatCamera.h/.cpp

Valdruun/Source/VGame/Interaction/IVInteractable.h
Valdruun/Source/VGame/Interaction/VInteractionComponent.h/.cpp
Valdruun/Source/VGame/Interaction/VInnInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VNPCInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VChestInteractable.h/.cpp
Valdruun/Source/VGame/Interaction/VLeyBeaconInteractable.h/.cpp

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

Valdruun/Source/VGame/Dialogue/VDialogueChoice.h
Valdruun/Source/VGame/Dialogue/VDialogueNode.h
Valdruun/Source/VGame/Dialogue/VDialogueData.h/.cpp
Valdruun/Source/VGame/Dialogue/VSpeakerDisplayData.h/.cpp
Valdruun/Source/VGame/Dialogue/VDialogueManager.h/.cpp
Valdruun/Source/VGame/Dialogue/VDialogueWidget.h/.cpp
Valdruun/Source/VGame/Dialogue/VAmbientDialogueBank.h
Valdruun/Source/VGame/Dialogue/VAmbientDialogueBankComponent.h/.cpp
Valdruun/Source/VGame/Dialogue/VBossDialogueData.h
Valdruun/Source/VGame/Dialogue/VBossDialogueComponent.h/.cpp

Valdruun/Source/VGame/Audio/VMusicLayer.h
Valdruun/Source/VGame/Audio/VAudioManager.h/.cpp
Valdruun/Source/VGame/Audio/VSevenfoldTracker.h/.cpp
Valdruun/Source/VGame/Audio/VSpineEventSoundMap.h/.cpp

Valdruun/Source/VGame/Achievements/VAchievementData.h
Valdruun/Source/VGame/Achievements/VAchievementCategoryData.h
Valdruun/Source/VGame/Achievements/VAchievementManager.h/.cpp
Valdruun/Source/VGame/Achievements/VAchievementWidget.h/.cpp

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

Valdruun/Source/VGame/AI/VEnemyData.h
Valdruun/Source/VGame/AI/VEnemyAIController.h/.cpp
Valdruun/Source/VGame/AI/VEnemyCharacter.h/.cpp
Valdruun/Source/VGame/AI/VBossCharacter.h/.cpp
Valdruun/Source/VGame/AI/VRiftbornCharacter.h/.cpp
Valdruun/Source/VGame/AI/VBossDisplayData.h
Valdruun/Source/VGame/AI/VEnemySkillData.h
Valdruun/Source/VGame/AI/VEnemySkillSet.h/.cpp
Valdruun/Source/VGame/AI/VBossSkillPhaseData.h
Valdruun/Source/VGame/AI/VEnemyAIDecisionTree.h/.cpp
Valdruun/Source/VGame/AI/VArchonSkillComponent.h/.cpp

Valdruun/Source/VGame/Story/VCascadeTeamData.h
Valdruun/Source/VGame/Story/VCascadeManager.h/.cpp
Valdruun/Source/VGame/Story/VCascadeWidget.h/.cpp

Valdruun/Source/VGame/Core/VGameSpeedManager.h/.cpp
Valdruun/Source/VGame/Core/VGameEventDispatcher.h/.cpp
Valdruun/Source/VGame/Core/VBlueprintEventLibrary.h/.cpp
Valdruun/Source/VGame/Core/VBlueprintQueryLibrary.h/.cpp

Valdruun/Source/VGame/Data/VAllItemsData.h
Valdruun/Source/VGame/Data/VAllWeaponsData.h
Valdruun/Source/VGame/Data/VAllSkillsData.h
Valdruun/Source/VGame/Data/VAllQuestsData.h
Valdruun/Source/VGame/Data/VAllEnemiesData.h
Valdruun/Source/VGame/Data/VAllEncountersData.h
Valdruun/Source/VGame/Data/VAllNPCsData.h
Valdruun/Source/VGame/Data/VAllZonesData.h
Valdruun/Source/VGame/Data/VDataRegistry.h/.cpp
Valdruun/Source/VGame/Data/VDataTableRegistry.h/.cpp

Valdruun/Source/VGame/Economy/VCurrencyManager.h/.cpp
Valdruun/Source/VGame/Economy/VCurrencyWidget.h/.cpp
Valdruun/Source/VGame/Economy/VShopItemSlotWidget.h/.cpp
Valdruun/Source/VGame/Economy/VShopWidget.h/.cpp
Valdruun/Source/VGame/Economy/VTradeWidget.h/.cpp

Valdruun/Source/VGame/UI/ [all widget files from phases 1–70]
Valdruun/Source/VGame/Input/ [VInputConfig.h, VValdruunInputComponent.h/.cpp, VPlayerController.h/.cpp]
Valdruun/Source/VGame/VValdruunGameMode.h/.cpp
Valdruun/Source/VGame/VValdruunGameState.h/.cpp
Valdruun/Source/VGame/VGameFlowManager.h/.cpp

Valdruun/Source/VGame/World/VDayNightVisualDriver.h/.cpp
Valdruun/Source/VGame/World/VDynamicDifficultyAdjuster.h/.cpp
Valdruun/Source/VGame/World/VColorAccessibilitySystem.h/.cpp
Valdruun/Source/VGame/Economy/VGoldSinkSystem.h/.cpp
Valdruun/Source/VGame/UI/VLoreItemReaderWidget.h/.cpp

Valdruun/Source/VGame/Combat/VDownedStateSystem.h/.cpp
Valdruun/Source/VGame/Combat/VEnemyFleeSystem.h/.cpp
Valdruun/Source/VGame/Combat/VEnvironmentalHazardSystem.h/.cpp
Valdruun/Source/VGame/Combat/VBossArenaSystem.h/.cpp
Valdruun/Source/VGame/Combat/VCombatTextLog.h/.cpp
Valdruun/Source/VGame/Combat/VEnemyDeathSystem.h/.cpp
Valdruun/Source/VGame/UI/VCombatLogWidget.h/.cpp

Valdruun/Source/VGame/Companions/VCompanionAbilityData.h
Valdruun/Source/VGame/Companions/VCompanionExplorationAbility.h/.cpp
Valdruun/Source/VGame/World/VPostBossWorldState.h/.cpp
Valdruun/Source/VGame/World/VElementalTerrainSystem.h/.cpp
Valdruun/Source/VGame/World/VExamineData.h
Valdruun/Source/VGame/World/VExamineSystem.h/.cpp
Valdruun/Source/VGame/NPC/VNPCScheduleExceptionSystem.h/.cpp

Valdruun/Source/VGame/Items/VStackLimitData.h
Valdruun/Source/VGame/Items/VInventoryProtectionSystem.h/.cpp
Valdruun/Source/VGame/Economy/VShopBuybackSystem.h/.cpp
Valdruun/Source/VGame/UI/VQuestJournalWidget.h/.cpp
Valdruun/Source/VGame/UI/VQuestJournalEntryWidget.h/.cpp
Valdruun/Source/VGame/UI/VNarrativeChoicesLogWidget.h/.cpp
Valdruun/Source/VGame/UI/VCompanionQuickStatusWidget.h/.cpp
Valdruun/Source/VGame/UI/VLootComparisonWidget.h/.cpp
Valdruun/Source/VGame/UI/VGuildQuestTimerWidget.h/.cpp

Valdruun/Source/VGame/Companions/VCompanionFollowFormation.h/.cpp
Valdruun/Source/VGame/World/VLootDespawnSystem.h/.cpp
Valdruun/Source/VGame/World/VPuzzleHintSystem.h/.cpp
Valdruun/Source/VGame/UI/VCutsceneGalleryWidget.h/.cpp
Valdruun/Source/VGame/UI/VSoundTestWidget.h/.cpp
Valdruun/Source/VGame/UI/VPostGameStatsWidget.h/.cpp
Valdruun/Source/VGame/UI/VColorblindTestWidget.h/.cpp

Valdruun/Source/VGame/Combat/VBattleManagerData.h
Valdruun/Source/VGame/Combat/VBattleManager.h/.cpp

Valdruun/Source/VGame/Combat/VSkillPreviewSystem.h/.cpp
Valdruun/Source/VGame/UI/VSkillPreviewWidget.h/.cpp

Valdruun/Source/VGame/UI/VEnemyHPBarWidget.h/.cpp
Valdruun/Source/VGame/UI/VBossHPBarWidget.h/.cpp

Valdruun/Source/VGame/Items/VEnchantmentData.h
Valdruun/Source/VGame/Items/VEnchantmentSystem.h/.cpp
Valdruun/Source/VGame/UI/VEnchantmentWidget.h/.cpp
Valdruun/Source/VGame/UI/VCombatSpeedWidget.h/.cpp

Valdruun/Source/VGame/World/VQuestWaypointActor.h/.cpp
Valdruun/Source/VGame/World/VQuestWaypointSubsystem.h/.cpp
Valdruun/Source/VGame/UI/VQuestWaypointWidget.h/.cpp

Valdruun/Source/VGame/World/VCampRestSystem.h/.cpp
Valdruun/Source/VGame/UI/VCampRestWidget.h/.cpp

Valdruun/Source/VGame/Data/VAllArmorData.h
Valdruun/Source/VGame/Data/VAllAccessoriesData.h

Valdruun/Source/VGame/Combat/VHitFeedbackComponent.h/.cpp
Valdruun/Source/VGame/Combat/VWeatherCombatModifier.h/.cpp

Valdruun/Source/VGame/Combat/VStaggerCelebrationSystem.h/.cpp
```

**Notes:**
- `Magic/` directory has been deleted (was empty). Resonance/Null magic systems (`VResonanceMagicSystem`, `VResonanceDiscComponent`) live in `World/`.

---

## Data Registry (Phase 48)

All game data definitions live in `Source/VGame/Data/`.
**DO NOT recreate these files or duplicate their namespace constants.**
**Look up IDs from these namespaces — never use raw string literals.**

Registry class: `UVDataRegistry` (UGameInstanceSubsystem)
Lookup: `UVDataRegistry::Get(this)->GetItem(VItemIDs::Hearthvial)`

| Namespace | Source | Count |
|-----------|--------|-------|
| `VItemIDs / VItemDefs` | VAllItemsData.h | 35 items |
| `VWeaponTypeIDs / VWeaponAssetIDs` | VAllWeaponsData.h | 15 types |
| `VSkillIDs / VSkillNodeDefs` | VAllSkillsData.h | 153 nodes |
| `VQuestIDs / VQuestDefs` | VAllQuestsData.h | 36 quests |
| `VEnemyIDs / VEnemyDefs` | VAllEnemiesData.h | 38+ enemies |
| `VNPCIDs / VNPCDefs` | VAllNPCsData.h | 30+ NPCs |
| `VZoneIDs / VCityIDs / VZoneDefs` | VAllZonesData.h | 36 zones |

When adding new items/skills/enemies/NPCs: define the row struct in C++ if new fields are needed, then tell Brenden to fill data values in the UE5 editor. **Never hardcode actual data values in C++.**

---

## Key Files

**Hub files (most depended-on):**
- `Valdruun/Plugins/UnrealClaude/Resources/mcp-bridge/lib.js` - 6 dependents
- `Valdruun/Plugins/UnrealClaude/Resources/mcp-bridge/context-loader.js` - 4 dependents
- `Valdruun/Plugins/UnrealClaude/Resources/mcp-bridge/tests/helpers/mock-fetch.js` - 4 dependents
- `Valdruun/Plugins/UnrealClaude/Resources/mcp-bridge/tool-router.js` - 4 dependents
- `Valdruun/Plugins/UnrealClaude/Resources/mcp-bridge/tests/helpers/fixtures.js` - 3 dependents

## When In Doubt

Read the GDD first. If the answer isn't there, ask Brenden.
Never invent game design decisions — implement only what the docs specify.

---

## Behavior

- **Verify before claiming** — Never state that something is configured, running, scheduled, or complete without confirming it first. If you haven't verified it in this session, say so rather than assuming.
- **Make sure code is running** — If you suggest code changes, ensure the code is running and tested before claiming the task is done.
