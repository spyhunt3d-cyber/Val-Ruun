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
- ATB+ system: turn order by SPD stat, displayed as scrolling queue
- Each turn: 1 Primary Action + 1 Reaction Action + 1 Quick Action
- Burst Bar: individual per character (0–100), triggers Burst Phase at 100
- Break System: enemies have 1–5 Null Shield layers by element color
- Stagger: depleting all layers = enemy loses next turn + takes 1.5x damage
- Momentum Gauge: team-wide resource, fills via kills/Breaks/chains
- Positioning: 3 rows (Vanguard, Mid, Rearguard) with damage multipliers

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

**Phases complete:** 1 through 9
**Phase in progress:** 10
**Next task after Phase 10:** Phase 11

UE5 project is created and all foundation C++ is written.
Total: **66 source files**, **~18,300 lines** of C++.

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
```

---

## Completed Systems — Key Facts for Future Sessions

### Phase 1 — Foundation
- `VGameConstants.h` — all numeric constants; namespace `ValdruunConstants`
- `VTypes.h` — all enums (EVElementType, EVStatusEffect, EVDifficulty, EVRaceType, EVClassType, EVWeaponType, EVBattleRow, EVSkillNodeType, EVStandingLevel) + structs (FVCharacterStats, FVStatusEffectInstance) + namespaces VCompanionIDs + VCityIDs

### Phase 2 — Characters
- `VBaseCharacter` — ACharacter subclass; owns CombatComponent, StatusEffectManager, BreakSystem, BurstSystem as UPROPERTY subobjects; TakeDamage/Heal/UseMP/Die/AddXP/LevelUp
- `VProtagonist` — AVBaseCharacter subclass; Shadow render state via Material Parameter Collection; creation triggers at Quest 3 Elder Bram scene

### Phase 3 — Combat
- `VStatusEffectManager` — ApplyEffect/TickEffects/RemoveEffect/ApplyStatModifiers; 14 effects; NullriftStack stacks up to 5
- `VBreakSystem` — ShieldLayers (TArray<EVElementType>); TryBreakLayer/ForceBreakLayer/ApplyStagger/TickStagger; difficulty modifier on InitializeShields
- `VBurstSystem` — BurstBar 0–100; AddBurstCharge applies difficulty fill multiplier; TriggerBurstPhase/EndBurstPhase; tick-based countdown
- `VMomentumGauge` — team-wide; attaches to BATTLE MANAGER actor, not characters; AddMomentum/SpendMomentum/GetMomentumPercent
- `VCombatComponent` — ATB+ turn queue; 3-action economy (Primary/Reaction/Quick); BeginTurn/EndTurn; coordinates all sibling combat components

### Phase 4 — World
- `VDifficultySubsystem` — UGameInstanceSubsystem; live difficulty readable by all systems; GetEnemyHPMultiplier etc.
- `VLeyLineSubsystem` — UGameInstanceSubsystem; zone nullrift levels (TMap<FName, float>); GetAllZoneLevels()
- `VTimeSubsystem` — UGameInstanceSubsystem; RealSecondsPerGameDay = 2880.0; NormalizedTimeOfDay 0.0–1.0; GetTimeOfDayName()
- `VWeatherSystem` — UGameInstanceSubsystem; EVWeatherType per zone; combat modifier accessors
- `VWaystoneSubsystem` — UGameInstanceSubsystem; UnlockBeacon/FastTravel/RestoreCharges; GetAllUnlockedBeacons/GetCurrentCharges/GetMaxCharges; OnBeaconUnlocked/OnFastTravelCompleted/OnWaystoneChargesChanged delegates

### Phase 5 — Classes
- `VSkillNode.h` — UDataAsset; NodeID, Tier, SPCost, NodeType (Standard/Signature/Forbidden/Mastery), PrerequisiteNodeIDs, MinLevel; GetEffectiveMinLevel()
- `VSkillTree` — UObject per character; Initialize(UVClassBase*); TryUnlockNode/CanUnlockNode; GetAllNodes/GetUnlockedNodes; RestoreUnlockedNodes for save/load
- `VClassBase` — UDataAsset; FVStatGrowthProfile; ApplyStatGrowth(BaseStats); GetAllNodes
- `VWeaponSkillTree` — UObject; same pattern as VSkillTree but for weapon nodes

### Phase 6 — Items & Economy
- `VItemData.h` — UDataAsset; ItemID, DisplayName, Description, bIsStackable, MaxStackSize, GoldValue
- `VWeaponData.h` — UDataAsset; WeaponID, WeaponType, BaseATK; reference to VWeaponSkillTree
- `VInventoryComponent` — UActorComponent; Items (TMap<UVItemData*, int32>); EquippedWeapons (TArray, max 2); slot 2 gated behind Level 5 (SecondWeaponSlotLevel)
- `VCraftingSystem` — UGameInstanceSubsystem; 3 disciplines (Blacksmithing/AlchemicalBrewing/Enchanting) leveled 1–5; LearnRecipe/TryCraft; discipline level gates
- `VQuestData.h` — UDataAsset; QuestID, Tier (EVQuestTier), ObjectiveIDs, PrerequisiteFlags, FlagsSetOnComplete, Rewards
- `VQuestManager` — UGameInstanceSubsystem; ActiveQuests (TArray<FVQuestInstance>); CompletedQuests (TSet<FName>); DecisionFlags (TMap<FName, int32>); IsTrueEndingEligible(); RecordCityVisit returns bool for auto-save trigger
- `VGuildPost` — UGameInstanceSubsystem; UnveiledRank 0–5; commission board; CanAccessTier(EVQuestTier); IsBlackMarketAccessible at Rank 5
- `VCityStanding` — UGameInstanceSubsystem; per-city EVStandingLevel (0=Exiled to 5=Revered); GetShopPriceMultiplier; OnStandingChanged delegate

### Phase 7 — Companions
- `VCompanionData.h` — UDataAsset; CompanionID, RecruitChapter, RecruitCityID, DefaultClass, PersonalQuestID, BondItemRecipeID; EVApprovalTier enum defined here (Guarded/Open/Trusted/Bond)
- `VCompanionManager` — UGameInstanceSubsystem; RecruitedCompanions (TSet); ActiveParty (TArray, max 2); GrantXPToAll (active=full, bench=0.5x)
- `VApprovalSystem` — UGameInstanceSubsystem; ModifyApproval only broadcasts on tier boundary crossings; SetApproval is PRIVATE/SILENT (used only on load); seeds all 8 companions at 0 in Initialize
- `VCampfireSystem` — UGameInstanceSubsystem; FVCampfireScene struct (SceneID, CompanionID_A, B, MinApprovalTier, PrerequisiteQuestID, ExpiryQuestID); RegisteredScenes NOT serialized; PlayedScenes IS serialized; TriggerInnRest fires first eligible scene

### Phase 8 — Save
- `VDecisionFlag.h` — VDecisionFlags namespace of FName constants (no raw strings elsewhere); KaelBossFight_Path, KaelsEmber_Obtained, TrueEnding_Eligible, MissingMiller_Choice, SevenfoldMotif_Bits, CascadeMechanism_Choice
- `VValdruunSaveGame` — USaveGame subclass; 6 nested save structs (FVActiveQuestSaveData, FVProtagonistSaveData, FVCompanionSaveData, FVInventorySaveData, FVWorldSaveData, FVCraftingSaveData); bTrueEndingEligible + bKaelsEmberObtained as top-level bools for slot-select UI
- `VSaveManager` — UGameInstanceSubsystem; VSaveSlots namespace (SaveSlot_0/1/2/Auto); 15-min auto-save timer via SetTimer looping; 1-second playtime lambda; CollectSaveData/DistributeLoadedData; protagonist actor restore is STUBBED with Warning log

### Phase 9 — UI Foundation
- `VHUD` — AHUD subclass; SetCombatContext binds OnTurnBegun from all VCombatComponents + OnMomentumChanged from VMomentumGauge; GetElementColor(EVElementType) → FLinearColor; DrawHUD routes to 6 BlueprintImplementableEvent hooks; per-character burst/stagger binding left to Blueprint
- `VInventoryWidget` — UUserWidget; SetInventoryComponent; RefreshDisplay reads owner level for Slot 2 gate; TryEquipWeapon/UnequipWeapon delegate to VInventoryComponent
- `VSkillTreeWidget` — UUserWidget; SetSkillTree caches level+SP; TryUnlockNode passes CachedAvailableSP by ref for auto-deduction; CanUnlockNode is pure query
- `VWorldMapWidget` — UUserWidget; NativeConstruct gets VWaystoneSubsystem + binds 3 delegates; NativeDestruct unbinds; RequestFastTravel delegates to subsystem; HandleFastTravelCompleted fires OnFastTravelConfirmed for Blueprint level-load

---

## When In Doubt

Read the GDD first. If the answer isn't there, ask Brenden.
Never invent game design decisions — implement only what the docs specify.
