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

**Phases complete:** 1 through 9, 9B (menu system), 10 (input system), 11 (game flow manager), 12 (enemy AI), 13 (dialogue system + Patch B speaker portraits), 14 (audio manager + Patch C Spine sound map), 15 (cosmetic pet companions + cinematic system), 15B (overworld party breadcrumb trail), 16 (XP and level-up flow)
**Architecture fixes applied:** VChainReactionSystem (Phase 34), VCompanion actor (Phase 7), VHalfRaceComponent (Phase 52 refactor), VDungeonZone (Phase 37)
**Next task:** Phase 17 (TBD)

UE5 project is created and all foundation C++ is written.
Total: **~126 source files**, **~39,000 lines** of C++ (estimate after Phase 16).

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
- `VCompanion` (Architecture Fix) — AVBaseCharacter subclass; EVCompanionMode enum (Exploration/Combat) in VCompanion.h; CompanionDataAsset (UVCompanionData), CompanionID (FName key for all subsystem lookups); SetCompanionMode() disables Tick on →Combat, re-enables on →Exploration, sets BattleRow from data, fires OnModeChanged; InitializeFromData() caches ID/name/row/level, fires OnCompanionInitialized; GetApprovalTier()/GetIsAtLeastTier() read VApprovalSystem via GetGameInstance()->GetSubsystem; Tick follow-AI: AddMovementInput toward ProtagonistLocation+FollowOffset, dead zone=FollowAcceptanceRadius (50cm), max speed=FollowSpeed (300 cm/s); stub UPROPERTYs for AnimationState (Phase 18), EquipmentComponent (Phase 22), SkillStateTracker (Phase 26) — forward-declared, always null until those phases; CachedProtagonist is TWeakObjectPtr<AActor>

### Phase 8 — Save
- `VDecisionFlag.h` — VDecisionFlags namespace of FName constants (no raw strings elsewhere); KaelBossFight_Path, KaelsEmber_Obtained, TrueEnding_Eligible, MissingMiller_Choice, SevenfoldMotif_Bits, CascadeMechanism_Choice
- `VValdruunSaveGame` — USaveGame subclass; 6 nested save structs (FVActiveQuestSaveData, FVProtagonistSaveData, FVCompanionSaveData, FVInventorySaveData, FVWorldSaveData, FVCraftingSaveData); bTrueEndingEligible + bKaelsEmberObtained as top-level bools for slot-select UI
- `VSaveManager` — UGameInstanceSubsystem; VSaveSlots namespace (SaveSlot_0/1/2/Auto); 15-min auto-save timer via SetTimer looping; 1-second playtime lambda; CollectSaveData/DistributeLoadedData; protagonist actor restore is STUBBED with Warning log

### Phase 9 — UI Foundation
- `VHUD` — AHUD subclass; SetCombatContext binds OnTurnBegun from all VCombatComponents + OnMomentumChanged from VMomentumGauge; GetElementColor(EVElementType) → FLinearColor; DrawHUD routes to 6 BlueprintImplementableEvent hooks; per-character burst/stagger binding left to Blueprint
- `VInventoryWidget` — UUserWidget; SetInventoryComponent; RefreshDisplay reads owner level for Slot 2 gate; TryEquipWeapon/UnequipWeapon delegate to VInventoryComponent
- `VSkillTreeWidget` — UUserWidget; SetSkillTree caches level+SP; TryUnlockNode passes CachedAvailableSP by ref for auto-deduction; CanUnlockNode is pure query
- `VWorldMapWidget` — UUserWidget; NativeConstruct gets VWaystoneSubsystem + binds 3 delegates; NativeDestruct unbinds; RequestFastTravel delegates to subsystem; HandleFastTravelCompleted fires OnFastTravelConfirmed for Blueprint level-load

### Phase 9B — Menu System
- `VTypes.h` additions — EVColorblindMode (None/Protanopia/Deuteranopia/Tritanopia) + EVTextSize (Small/Normal/Large/ExtraLarge) enums
- `VGameConstants.h` additions — DayLengthShortMinutes=24, DayLengthNormalMinutes=48, DayLengthLongMinutes=72
- `VValdruunSaveGame.h` addition — FVSettingsSaveData struct (Difficulty, ColorblindMode, TextSize, bSubtitlesEnabled, bReducedVisualEffects, DayLengthMinutes) + SettingsData field on save class
- `VValdruunGameInstance` — UGameInstance subclass (NOT a subsystem — persists across level loads); Init loads settings from "SaveSlot_Settings" dedicated slot; VLevelNames namespace (L_MainMenu/L_OpeningCinematic/L_Firstaria); ApplySettings calls VDifficultySubsystem::SetDifficulty + broadcasts OnSettingsChanged; SaveCurrentSettings always writes dedicated slot + active slot if loaded; GetTextSizeMultiplier/GetDayLengthSeconds convert enum→float at runtime; lives in UI/ folder
- `VMainMenuWidget` — checks all 4 slots via VSaveManager::DoesSaveExist in RefreshSaveState; MostRecentSaveSlot is lowest-index occupied slot (timestamp comparison deferred to Phase 10); overlay pattern: fires BP events OpenSaveLoadScreen/OpenSettingsScreen for overlays
- `VPauseMenuWidget` — NativeConstruct pauses playtime via VSaveManager; NativeDestruct resumes ONLY if bPausedPlaytime is true (prevents double-resume); OnQuitToMenuPressed checks IsDirty() → ShowUnsavedChangesDialog or ExecuteReturnToMenu; SaveAndReturnToMenu defaults to slot 0 for unsaved new games (slot == -1)
- `VSettingsWidget` — snapshot pattern: OriginalSettings captured at NativeConstruct; PendingSettings mutated by Set* functions; ApplyAndSave calls ApplySettings+SaveCurrentSettings then fires OnSettingsApplied; RevertChanges discards PendingSettings and fires OnSettingsReverted(OriginalSettings); SetPendingDayLength validates 24/48/72 only
- `VSaveLoadWidget` — EVSaveLoadMode enum (Save/Load); FVSaveSlotDisplayData struct for slot rows; Save mode: occupied slot→ShowOverwriteConfirmation, empty→ExecuteSave directly; auto-save slot (3) is not writable in Save mode; RefreshSlotDisplayData reads ChapterDisplayName/PlaytimeSeconds/bTrueEndingEligible directly from UVValdruunSaveGame (no nested Meta struct); FormatPlaytime converts seconds→"HH:MM"

### Phase 10 — Input System
- `VInputConfig.h` — UDataAsset; all UInputAction* (21 total: 9 combat, 7 exploration, 4 menu, 1 cutscene) + 4 UInputMappingContext* references (IMC_Exploration/Combat/Menu/Cutscene); EVInputContext enum (None/Exploration/Combat/Menu/Cutscene) defined here
- `VValdruunInputComponent` — UEnhancedInputComponent subclass; BindActionSafe<> template: logs error + skips if action is null (prevents crash on missing DataAsset slot); static helpers AddMappingContext/RemoveMappingContext/ClearAllMappingContexts use FModifyContextOptions.bForceImmediately=true for instant transitions
- `VPlayerController` — APlayerController subclass; InputComponentClass set to UVValdruunInputComponent in constructor; context rules: Exploration+Combat mutually exclusive (ClearAll+Add), Menu stacks on top (Add only), Cutscene replaces all (ClearAll+Add); bMenuContextActive tracks whether Menu is stacked; cutscene skip: bSkipHoldInProgress + SkipHoldElapsedSeconds accumulated in Tick, ExecuteSkipCutscene() fires OnSkipCutsceneConfirmed when ≥ CutsceneSkipHoldSeconds (3.0); all actions broadcast delegates — no direct calls to combat/UI systems; MoveForward/MoveRight broadcast as FVector2D.X; SelectTarget/Navigate are FVector2D axis actions
- `VGameConstants.h` additions — CutsceneSkipHoldSeconds=3.0, InputPriorityExploration=0, InputPriorityCombat=0, InputPriorityMenu=10, InputPriorityCutscene=100
- `Config/Input/VInputMappingContext.h` — documentation-only header (not compiled); full key binding tables for all 4 contexts (KB/mouse + gamepad); editor setup checklist; Value Type notes (1D float for movement, 2D for navigate/target, bool for all buttons)

### Phase 11 — Game Flow Manager
- `EVGameFlowState` enum — defined in VGameFlowManager.h (not VTypes.h); 12 states: Booting/MainMenu/OpeningCinematic/CharacterCreation/Exploring/Combat/Cutscene/ChapterTransition/BossReward/GameOver/TrueEndingCheck/Credits
- `VValdruunGameMode` — AGameModeBase subclass; constructor sets PlayerControllerClass/DefaultPawnClass/GameStateClass/HUDClass; BeginPlay calls VGameFlowManager::OnLevelLoaded(); GetFlowManager() helper via GetGameInstance()->GetSubsystem<>
- `VValdruunGameState` — AGameStateBase subclass; mirrors VGameFlowManager state for in-level actors; holds CurrentFlowState/CurrentChapter/LastInnName; SetFlowState/SetCurrentChapter/SetLastInnName called by VGameFlowManager; IsInGameplay() returns true only for Exploring or Combat; broadcasts OnFlowStateChanged + OnChapterChanged delegates
- `VGameFlowManager` — UGameInstanceSubsystem; 8 flow paths; TransitionToState() is the only place CurrentFlowState is written; SetChapter() propagates chapter to VDifficultySubsystem (adds 1 for 1-based) and AVValdruunGameState; OnLevelLoaded() determines state from level name (L_MainMenu/L_OpeningCinematic/gameplay); chapter display names are a static array in .cpp (placeholder names, update from GDD); True Ending check evaluates 6 conditions: KaelBossFight_Path==2, KaelsEmber_Obtained==1, TrueEnding_Eligible==1, NoxvaelDossier_Delivery==1, CascadeMechanism_Choice==2, ≥2 Bond companions; game over behavior is difficulty-driven — Woven Path auto-revives (no state change), Normal/Hard transition to GameOver state; Finale chapter (8) queues bPendingTrueEndingCheck instead of loading a new level; SyncChapterToLevelSystems() called from OnLevelLoaded() to push state into freshly-loaded level actors
- Chapter indices: 0=Prologue, 1–7=Chapters 1–7, 8=Finale (VGameFlowManager 0-based) vs VDifficultySubsystem 1-based (always +1 when passing to VDifficultySubsystem)

### Phase 2 Additions — VHalfRaceComponent (Architecture Fix, was VHalfRacePassiveManager subsystem)
- `VHalfRaceComponent` — UActorComponent on AVProtagonist ONLY (companions use fixed class stat profiles); Initialize(EVRaceType, EVHalfRaceType) called from CompleteCharacterCreation(); ActivateSecondaryPassive() called from ApplyLandmarkBonus(15) — permanent once set; ApplyRacialModifiers(FVCharacterStats&) applies primary passives always, secondary only when bSecondaryPassiveActive; primary passives: Rimvael(+8 RES), Aethori(+5 SPD), Maren(+5 RES), Embral(+ATK×6%), Dwarf(+DEF×0.5 of constant), LuminaeFae(+6 RES +20 HP), Umbrel(+7 RES), Ferali(+6 ATK +15 HP); secondary passives: Frostkin(+20 RES), Galeborn(+8 SPD), Tidesoul(dodge via GetDodgeChanceBonus()=0.15), Ashblood(+ATK×12%), Stonemarked(+StonemarkedDefenseBonus=18 DEF), Glimmerborn(bonus action via HasBonusActionAtFullHP()), Veilborn(+14 RES), Wildheart(Primal Surge: +ATK×25% +DEF×25% when HP<PrimalSurgeTriggerHPPercent, reads owner BaseStats directly); VProtagonist.cpp was updated to uncomment 3 lines: #include, CreateDefaultSubobject in constructor, Initialize()/ActivateSecondaryPassive() calls

### Phase 12 — Enemy AI
- `EVEnemyTier` enum — defined in VEnemyData.h; 9 tiers: F/E/D/C/B/A/S/SS/EX (weakest → Seraphveil)
- `FVBossPhaseData` struct — defined in VEnemyData.h; HPThresholdPercent (0.0–1.0), NewShieldElements, TransitionStatusEffect; stored in UVEnemyData::PhaseTransitions (max 2 entries = 3 phases)
- `UVEnemyData` — UDataAsset; EnemyID, DisplayName, Tier, PrimaryElement, bIsRiftborn; BaseHP/ATK/DEF/SPD/MAG/RES; BaseShieldElements; PreferredStatusEffect, bCanHealSelf, HealSelfHPThreshold; PhaseTransitions; XPReward, GoldReward; HP/ATK scaled by difficulty+chapter, DEF/SPD/MAG/RES NOT scaled (difficulty should increase offense not defense)
- `EVAIActionType` enum — defined in VEnemyAIController.h; BasicAttack/ElementalSkill/StatusSkill/DefensiveSkill/HealSelf; passed to BlueprintImplementableEvent ExecuteAITurn()
- `AVEnemyAIController` — AAIController subclass; binds HandleTurnBegun to CombatComponent->OnTurnBegun on Possess, unbinds on UnPossess; SelectTarget: Woven Path=random, Normal/Hard=lowest CurrentHP; SelectAction: Easy=random(Basic/Elemental), Normal=Status→Elemental→Basic, Hard=HealSelf→Status→Elemental; ExecuteAITurn is BlueprintImplementableEvent — Blueprint handles skill execution + EndTurn; no NavMesh (turn-based)
- `AVEnemyCharacter` — AVBaseCharacter subclass; EnemyDataAsset assigned in editor; InitializeFromData() called from BeginPlay(); scales MaxHP=BaseHP×HPMult×ChapterMult, ATK=BaseATK×ATKMult×ChapterMult; CurrentHP set to MaxHP; calls BreakSystem->InitializeShields(BaseShieldElements, Difficulty); Die() override grants XP via VCompanionManager::GrantXPToAll(), logs gold (TODO Phase 12B: wire to VInventoryComponent); GetHPPercent() returns CurrentHP/MaxHP clamped [0,1]
- `AVBossCharacter` — AVEnemyCharacter subclass; CurrentPhaseIndex (0-based, never decrements); TotalPhaseTransitions cached from data (max 2); TakeDamage override calls CheckPhaseTransition() after Super; CheckPhaseTransition scans PhaseTransitions[CurrentPhaseIndex] — fires ExecutePhaseTransition if HP ≤ threshold; ExecutePhaseTransition: increments index, resets shields via BreakSystem->InitializeShields(), calls ApplyStatusToParty(), fires OnPhaseTransition(NewPhase) BlueprintImplementableEvent; ApplyStatusToParty iterates TurnQueue, skips enemies and dead, applies status to alive party members; warns if Tier < S
- `AVRiftbornCharacter` — AVEnemyCharacter subclass; BeginPlay binds ApplyNullriftAura to CombatComponent->OnTurnBegun; ApplyNullriftAura fires when Character==this, iterates TurnQueue, skips enemies and dead, applies 1 NullriftStack to each alive party member via StatusEffectManager->ApplyEffect(); fires OnNullriftAuraPulsed() BlueprintImplementableEvent; warns if EnemyDataAsset->bIsRiftborn is false
- Party member identification across all AI/enemy files: Cast<AVEnemyCharacter>(Character) == nullptr → it's a party member (no separate party registry needed)

### Architecture Fix — VChainReactionSystem (Phase 34)
- `VChainReactionSystem` — UActorComponent on the BATTLE MANAGER actor (not on characters); FVChainEvent struct (ElementUsed, StatusApplied, Attacker TWeakObjectPtr, Target TWeakObjectPtr); FVChainPattern struct (ChainID, DisplayName, RequiredStatus, TriggerElement, bRequireDifferentAttacker); RegisterPattern()/ClearAllPatterns() called at battle start; RecordSkillEvent() called by VCombatComponent/Blueprint after every skill — builds FVChainEvent, calls FindMatchingPattern BEFORE appending to history (uses prior events only), then appends (capped at MaxChainHistoryDepth=16); FindMatchingPattern: (1) element matches Pattern.TriggerElement or None, (2) target HasEffect(RequiredStatus), (3) if bRequireDifferentAttacker scans backward for prior event on same target by different attacker that applied RequiredStatus; OnChainReactionDetected delegate fires (ChainID, Attacker, Target) — battle manager is responsible for bonus effects, momentum award (MomentumOnChain=10), and chain banner display; ClearEventHistory() called at start of each combat round; no Tick

### Phase 13 — Dialogue System + Patch B (Speaker Portraits)
- `EVDialogueTone` — defined in VDialogueChoice.h; 4 tones: Straightforward/Cautious/Provocative/Compassionate
- `FVDialogueChoice` — USTRUCT; ChoiceText, Tone, NextNodeID (NAME_None = end dialogue), RequiredFlag+RequiredFlagMinValue (visibility gate via VQuestManager::GetFlag), SetsFlagName+SetsFlagValue, ApprovalChanges TMap<FName,int32>, StandingChanges TMap<FName,int32>
- `FVDialogueNode` — USTRUCT; NodeID, SpeakerID, DialogueText, VoiceAsset (nullable), Expression (FName key into portrait map — "neutral"/"happy"/"sad"/etc.), Choices, NextNodeID; on-display effects: DisplaySetsFlagName/Value, DisplayApprovalChanges, DisplayStandingChanges
- `UVDialogueData` — UDataAsset; DialogueID, RootNodeID, Nodes TArray; FindNode()/HasNode() for tree walking; ValidateNodes() in Debug/Development only (stripped from Shipping)
- `EVPortraitStyle` — defined in VSpeakerDisplayData.h; 10 styles: Human/Fae/Dwarf/Maren/Embral/Rimvael/Aethori/Umbrel/Ferali/Seraphveil
- `UVSpeakerDisplayData` — UDataAsset (Patch B); SpeakerID, DisplayName, bIsProtagonist, PortraitTextures TMap<FName,UTexture2D*>, PortraitFrameStyle, RaceElement (tints portrait frame), VoiceID; GetPortraitTexture() falls back to "neutral" key
- `UVDialogueManager` — UGameInstanceSubsystem; AllSpeakerData array registered at Initialize(); RegisterSpeakerData()/GetSpeakerData(); StartDialogue/AdvanceLinear/SelectChoice/ForceEndDialogue; GetFilteredChoices() hides RequiredFlag-gated choices; ApplyNodeDisplayEffects fires before OnNodeDisplayed broadcast; ApplyChoiceEffects fires in SelectChoice; RebuildFilteredChoices rebuilds cache each DisplayNode call; IsProtagonistShadow() reads via PlayerController→Pawn→Cast<AVProtagonist>→bIsShadow; EndDialogueInternal() clears state + broadcasts OnDialogueEnded; CachedFilteredChoices is the widget's source of truth for choice indices
- `UVDialogueWidget` — UUserWidget; binds OnNodeDisplayed+OnDialogueEnded delegates in NativeConstruct, unbinds in NativeDestruct; auto-advance countdown ticks in NativeTick (paused while bVoiceAudioPlaying); TrySkipVoiceLine stops UAudioComponent and clears bVoiceAudioPlaying manually (OnAudioFinishedNative does NOT fire on Stop()); GetDisplayChoiceText returns "[Action]" when IsProtagonistShadow; BlueprintImplementableEvents: OnNodeDisplayed(DialogueText, SpeakerName, bHasChoices), RefreshPortrait(SpeakerData, ExpressionKey, bShowShadow), RebuildChoiceButtons, OnDialogueEnded, SetAutoAdvanceBarVisible(bVisible, TotalSeconds)
- `FVSettingsSaveData` additions — bDialogueAutoAdvance (default false), DialogueAutoAdvanceSeconds (default 3.0f); read by VDialogueWidget in NativeConstruct via VValdruunGameInstance::GetCurrentSettings()
- `VGameConstants.h` additions — DialogueAutoAdvanceSeconds=3.0f, DialoguePortraitCrossfadeSeconds=0.15f

### Phase 14 — Audio Manager + Patch C (Spine Event Sound Map)
- `VGameConstants.h` additions — MusicLayer2FadeInSeconds=0.8f, MusicLayer3FadeInSeconds=0.4f, MusicLayer4FadeOutSeconds=1.2f, NullriftAudioBassMinVolume=0.05f, NullriftAudioFilterOnsetLevel=0.25f
- `VTypes.h` additions — VKingdomIDs namespace (Selmyra/Rimvael/Aethori/MarenCourt/Embral/Durmghal/Lumaveth/Noxvael/Ferakhul)
- `VMusicLayer.h` — EVMusicLayerIndex enum (Layer1_Ambient/Layer2_Melody/Layer3_Percussion/Layer4_Orchestral); FVMusicLayerData USTRUCT (LayerIndex, SoundAsset, DefaultFadeInSeconds, DefaultFadeOutSeconds); UVRegionalMusicData DataAsset (KingdomID, DisplayName, Layers TArray exactly 4 entries, ResonanceDiscHumAsset, ArchonBattleOverride)
- `UVAudioManager` — UGameInstanceSubsystem; Initialize creates 4 UAudioComponents (MusicLayerComponents) + ArchonOverrideComponent + ResonanceDiscHumComponent, binds VLeyLineSubsystem::OnNullriftLevelChanged; SetCurrentKingdom crossfades all layers; Notify-pattern for combat (NotifyCombatStarted→Layer2, NotifyFirstBreakOccurred→Layer3 once-per-fight, NotifyBurstPhaseStarted→Layer4 instant, NotifyBurstPhaseEnded→Layer4 1.2s fade, NotifyCombatEnded→fades 2/3/4); StartArchonBattleMusic/ResumeAdaptiveMusic for boss fights; ApplyNullriftBassFilter uses SetSoundMixClassOverride on NullriftBassSoundClass, lerp from 1.0 to NullriftAudioBassMinVolume for levels above NullriftAudioFilterOnsetLevel (0.25); Resonance Disc hum plays at Stage 4 corruption; bLayer4Active guards double-trigger; bFirstBreakFiredThisCombat resets on NotifyCombatStarted; SetCurrentPlayerZone(FName) must be called by level actors when the player enters a zone (HandleNullriftLevelChanged compares ZoneID against CurrentPlayerZoneID)
- `UVSevenfoldTracker` — UGameInstanceSubsystem; EVMotifScene enum (OpeningCinematic/BramRevelation/FirstArchonDefeat/KaelEmberDrop/NewGamePlus/TrueEnding); NoteAudioAssets TArray (7 entries, editor-assigned); CachedNoteBitmask int32 (7 bits); persisted as VDecisionFlags::SevenfoldMotif_Bits in VQuestManager; NotifyMotifAppearance marks notes heard, broadcasts OnMotifNotesPlayed(NoteIndices, Scene) and OnAllMotifNotesHeard (once); GetNotesForScene: OpeningCinematic={0,1}, BramRevelation={0,1,2}, FirstArchonDefeat={0,1,2,3}, KaelEmberDrop={0,1,2,3,6} (note 7 early), NewGamePlus={0-6} (Blueprint adds 0.5s pause before index 6), TrueEnding={0-6}; bAllNotesHeardEventFired prevents re-fire on loaded saves
- `UVSpineEventSoundMap` — UDataAsset (Patch C); FVSpineEventSoundEntry USTRUCT (SpineEventName, SoundAssets TArray, SurfaceVariants TMap<FName,USoundBase*>, VolumeMultiplier, PitchVariance [0.0–0.5], AttenuationAsset); FindEntry(FString) linear search; static PickRandomSound skips null entries; static PickSoundForSurface checks SurfaceVariants first, falls back to PickRandomSound; static GetRandomizedPitch returns 1.0 + RandRange(-variance, +variance); VAnimationStateComponent (Phase 18) will hold the reference to this asset and call dispatch logic

### Phase 15 — Cosmetic Pet Companion System
Two cosmetic pets follow the protagonist through the overworld. No combat role. No approval. Purely visual + narrative.

Pets:
- **Kenai** (Nekomata three-tailed cat, black + amber eyes) — unlocked in Maren ruins zone, early game. Quest flag: `"Pet_Kenai_Unlocked"` = 1. Trigger: player enters zone boundary `"MarenRuins_Kelp"`. `bFlickersNearNullrift = true` — reacts to deep corruption visually.
- **Diesel** (Barghest phantom hound, black and white) — unlocked Chapter 6 (The Frozen Record, Vethkarr) after Archon Valdris defeated. Quest flag: `"Pet_Diesel_Unlocked"` = 1. Trigger: fires after `"Ch6_ArchonValdris_Defeated"` flag fires (reward screen dismissed). `bFlickersNearNullrift = false` — immune to Nullrift; her black fur absorbs it.

- `VPetData` — UDataAsset; one per pet; all fields editor-assigned (PetID, PetType, DisplayName, bFlickersNearNullrift, UnlockFlagName)
- `VPetFollowerSubsystem` — UGameInstanceSubsystem; unlock/active state, spawn/despawn, save integration; `UnlockPet(FName)`, `ActivatePet(FName)`, `DeactivatePet(FName)`, `SpawnActivePets()`, `DespawnAllPets()`; integrates with VValdruunSaveGame (UnlockedPetIDs + ActivePetIDs TArrays)
- `VPetCompanionActor` — AActor; breadcrumb trail follower (circular buffer of protagonist positions, targets index 55 back); EVPetState state machine (Inactive/Following/Idle/PickedUp); teleports if >PetTeleportDistanceThreshold (1200cm) from target; Niagara flicker controlled by Nullrift level when bFlickersNearNullrift; BlueprintImplementableEvents: OnPetInitialized, OnPetEnteredIdle, OnPetResumedFollowing

Enums added to VTypes.h: `EVPetType` (Cat/Dog), `EVPetState` (Inactive/Following/Idle/PickedUp)

Constants added to VGameConstants.h: PetFollowDistanceDefault=180, PetBreadcrumbHistorySeconds=3.0, PetBreadcrumbTargetIndex=55, PetMoveSpeed=220, PetIdleTimeoutSeconds=4.0, PetTeleportDistanceThreshold=1200, KenaiTailWispEmissionRate=8.0, DieselSpectralGlowIntensity=2.4, PetNullriftFlickerAmplitude=0.35

Save additions in VValdruunSaveGame.h: `UnlockedPetIDs TArray<FName>`, `ActivePetIDs TArray<FName>` (on FVWorldSaveData)

Build.cs: "Paper2D" and "Niagara" added to PublicDependencyModuleNames

IMPORTANT — breadcrumb follow (NOT NavMesh): protagonist world positions pushed into circular buffer every tick; pet targets position [55] back; pure position interpolation, no AI pathing.

IMPORTANT — combat: pets are overworld only. `DespawnAllPets()` called in VGameFlowManager pre-combat hook; `SpawnActivePets()` called in post-combat return hook.

IMPORTANT — DataAsset (not DataTable): only 2 pets with asset references (Niagara systems, flipbooks, materials) — DataTables cannot hold asset refs directly. Use DA_Pet_Kenai / DA_Pet_Diesel.

### Phase 15 — Cinematic System (VCinematicManager + VCutsceneWidget)
- `EVCinematicType` — defined in VCinematicData.h; TypeA (in-engine LevelSequence) vs TypeB (illustrated still panels)
- `FCinematicPanel` — USTRUCT; PanelTexture, SubtitleText, VoiceAsset, DisplayDuration (default 8.0s); BeatFlagName (quest flag set on panel complete); bTriggerSevenfoldMotif + MotifScene (fires VSevenfoldTracker on completion — beat 6 of opening cinematic uses EVMotifScene::OpeningCinematic)
- `UVCinematicData` — UDataAsset; CinematicID, CinematicType, bCanSkip (false on first-play opening), SkipHoldDuration (informational — PlayerController uses global constant), Panels TArray (TypeB), SequenceAsset ULevelSequence* (TypeA), OnCompleteFlagName+Value
- `UVCinematicManager` — UGameInstanceSubsystem; PlayCinematic(UVCinematicData*), SkipCurrentCinematic(), IsPlayingCinematic(), NotifyTypeASequenceComplete() (called by Blueprint when TypeA ends), NotifyBeatCompleted(int32) (TypeA: called by Blueprint at scripted beats; TypeB: called automatically per panel); delegates: OnCinematicStarted, OnCinematicBeatCompleted, OnCinematicEnded, OnTypeACinematicRequested; CutsceneWidgetClass TSubclassOf<> must be set in Blueprint subclass; binds to PlayerController::OnSkipCutsceneConfirmed if bCanSkip=true; calls VQuestManager::SetFlag for beat flags and completion flag; EndCinematic() restores Exploration input context and broadcasts OnCinematicEnded
- `UVCutsceneWidget` — UUserWidget (Abstract); PlayPanels(UVCinematicData*), SkipToEnd(), NotifyAllPanelsDisplayed() (called by Blueprint after closing animation); NativeTick drives panel display timer + cross-fade timer; panel advances only when BOTH timer done AND voiceover done (prevents advancing mid-sentence); OnFadeComplete increments panel index; delegates: OnPanelAdvanced(int32), OnPanelSequenceComplete; BlueprintImplementableEvents: OnPanelDisplayed(Texture, Text, bShowShadowVoid), OnFadeToNextPanel(), OnAllPanelsComplete(); bShowShadowVoid=true for opening cinematic panels at index >=4 (beats 5+6 show the shadow figure per art direction § 5)
- `VGameConstants.h` additions — CinematicPanelFadeSeconds=0.3f, OpeningCinematicBeatCount=6
- `Valdruun.Build.cs` additions — "MovieScene", "LevelSequence" (TypeA), "Paper2D", "Niagara" (pets)

Opening cinematic DataAsset setup (6 panels, TypeB, bCanSkip=false):
  Panel[0]: Beat 1 — continent overview; BeatFlagName="OpeningBeat1_Seen"
  Panel[1]: Beat 2 — Seraphveil arrival; BeatFlagName="OpeningBeat2_Seen"
  Panel[2]: Beat 3 — Silver Convergence; BeatFlagName="OpeningBeat3_Seen"
  Panel[3]: Beat 4 — The Hush / Elder Bram; BeatFlagName="OpeningBeat4_Seen"
  Panel[4]: Beat 5 — Shadow Protagonist walks; BeatFlagName="OpeningBeat5_Seen"; bShowShadowVoid=true
  Panel[5]: Beat 6 — Title card; BeatFlagName="OpeningBeat6_Seen"; bTriggerSevenfoldMotif=true, MotifScene=OpeningCinematic

### Phase 15B — Overworld Party Breadcrumb Trail
- `UVOverworldFollowSubsystem` — UGameInstanceSubsystem; single `TArray<FVector> PositionHistory` (max 300 entries at 60fps) owned here; `UpdateTrail()` called from VProtagonist::Tick every frame — pushes protagonist world position, pops oldest when over cap; `GetTrailPosition(EVTrailSlot)` returns history[slot_ordinal × 55] + lateral offset; `RefreshCompanionSlots()` maps active party order to CompanionSlot0/1; `RefreshPetSlots()` maps active pets to PetSlot0/1; `GetCompanionInSlot(EVTrailSlot)` returns the AVCompanion* assigned to that slot; `ClearHistory()` empties the buffer (called on combat entry / chapter transition)
- `EVTrailSlot` — defined in VTypes.h; CompanionSlot0/CompanionSlot1/PetSlot0/PetSlot1; ordinal × 55 = history look-back index
- Lateral offsets (cm): CompanionSlot0 = -55, CompanionSlot1 = +55, PetSlot0 = +35, PetSlot1 = -35
- `VCompanion.cpp` Tick — replaced legacy AddMovementInput toward protagonist with trail-based version: queries `Trail->GetTrailPosition(MySlot)`, applies dead zone (CompanionFollowAcceptanceRadius), `AddMovementInput` toward target, teleport if > CompanionTeleportDistanceThreshold
- `VProtagonist.cpp` Tick — calls `Trail->UpdateTrail()` at top of every Tick; `SetActorTickEnabled(false)` removed from shadow resolution completion so trail recording persists
- `VCompanionManager` — `AddToParty()` and `RemoveFromParty()` both call `Trail->RefreshCompanionSlots()` after broadcasting OnPartyChanged
- `VPetFollowerSubsystem::SpawnActivePets()` calls `Trail->RefreshPetSlots()` after spawning
- `VGameFlowManager::TransitionToState()` — on Combat/ChapterTransition: `PetSub->DespawnAllPets()` + `Trail->ClearHistory()`; on Exploring: `PetSub->SpawnActivePets()` + `Trail->RefreshCompanionSlots()`

### Phase 16 — XP and Level-Up Flow
- `EVXPSourceType` — defined in VLevelUpData.h; 3 values: Combat/Quest/Exploration; passed to GrantXP() for logging context
- `FVLevelUpResult` — USTRUCT; CharacterID, CharacterDisplayName, OldLevel, NewLevel, StatDelta (FVCharacterStats — delta values new−old), SkillPointsAwarded, LandmarkBonusText, bIsProtagonist; passed to widget and broadcast on OnLevelUpQueued delegate
- `UVLevelUpData` — UDataAsset; one per class; ClassType, ClassDisplayName, ClassThemeColor, LevelUpBannerTexture; static `GetSkillPointsForLevel(int32)` — returns 2 base + 1 bonus every 5 levels; static `GetLandmarkBonusText(int32)` — returns flavor text for landmark levels (5/10/15/20/25/30), empty for others; lives in Source/Valdruun/Progression/
- `UVExperienceManager` — UGameInstanceSubsystem; single XP entry point for the entire game; `RegisterCharacter(FName, AVBaseCharacter*, FText)` called from BeginPlay of protagonist + companion actors; `UnregisterCharacter(FName)` called from EndPlay; `GrantXP(float BaseXP, EVXPSourceType)` gives protagonist 100% directly, then calls `VCompanionManager::GrantXPToAll` for companion distribution (active=100%, bench=50%); `HandleCompanionXPGranted` bound to VCompanionManager::OnCompanionXPGranted — calls AddXP() on registered companion actors; `GiveXPToCharacter()` snapshots BaseStats before calling AddXP(), detects level-up via OldLevel != NewLevel, calls BuildAndEnqueueResult; `BuildAndEnqueueResult()` computes StatDelta field-by-field (new−old), ComputeTotalSPGained loops each level for SP, GetLandmarkTextForRange scans {30,25,20,15,10,5} highest-first; protagonist result always enqueued first (index 0); `ProcessNextPendingLevelUp()` creates widget via CreateWidget<>, AddToViewport(10), calls InitializeForResult; `NotifyLevelUpDismissed()` calls RemoveFromParent on active widget, shows next queued or clears bDisplayingLevelUp; LevelUpWidgetClass + LevelUpDataAssets are UPROPERTY assigned in Blueprint subclass of VExperienceManager
- `UVLevelUpWidget` — Abstract UUserWidget; `InitializeForResult(FVLevelUpResult)` stores result + fires BlueprintImplementableEvent OnLevelUpDataReady; `OnContinuePressed()` fires OnDismissRequested then calls ExpMgr->NotifyLevelUpDismissed(); fallback RemoveFromParent if subsystem missing; GetCurrentResult() pure query; lives in Source/Valdruun/Progression/
- VProtagonist + VCompanion — both amended: BeginPlay registers with VExperienceManager, EndPlay unregisters; prevents stale TWeakObjectPtr in CharacterRegistry
- VEnemyCharacter::Die() — amended: replaced VCompanionManager::GrantXPToAll direct call with VExperienceManager::GrantXP(XPReward, Combat) — protagonist was previously never receiving combat XP

### Architecture Fix — VDungeonZone (Phase 37)
- `VDungeonZone` — AActor placed in levels; DungeonID (FName, identifies the dungeon), ZoneIndex (0-based ordering within dungeon), ZoneName (FName, shown in HUD and used as quest flag key); ZoneBoundingBox (UBoxComponent root, OverlapAllDynamic, sized to walkable area in editor); CheckpointBeaconTags (TArray<FName>, beacon actor tags in this zone); ActivatedBeaconTags (TSet<FName>, session-only, not serialized); EnemySpawnEntries (TArray<FVEnemySpawnEntry> — each has VolumeTag, EncounterID, bRequiredForClear, bIsDefeated); NotifyBeaconActivated(FName) — marks activated, broadcasts OnCheckpointBeaconActivated(BeaconTag, ZoneName); NotifyEncounterDefeated(FName) — marks entry defeated, calls CheckAllEncountersCleared() which fires OnDungeonZoneCleared and OnZoneFullyCleared() when all required encounters down; OnZoneBoundaryOverlap checks player pawn only, broadcasts OnDungeonZoneEntered every entry, fires OnZoneFirstEntered on first entry only; bIsLocked/LockFlagID fields stubbed (Phase 6 TODO for actual gating); no Tick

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

## When In Doubt

Read the GDD first. If the answer isn't there, ask Brenden.
Never invent game design decisions — implement only what the docs specify.
