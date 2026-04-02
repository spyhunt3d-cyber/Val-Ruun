# Valdruun — Phase Archive (Phases 1–10)

> **This file has been superseded.** The renamed canonical version is `docs/claude-phases-archive-1-10.md`.
> This file is kept for git history continuity only. Do not edit it.

This file contains the completed phase records for Phases 1–10.
These systems are finalized. Only read this file if you are modifying a foundational system
(combat math, character base class, world subsystems, save structure, UI foundation, input).

Archives: Phases 1–10 → `docs/claude-phases-archive-1-10.md` | Phases 11–25 → `docs/claude-phases-archive-11-25.md`
Active phases (26+) are in `docs/claude-phases.md`.

---

## Completed Phases (Archive)

### Phase 1 — Foundation
- `VGameConstants.h` — all numeric constants; namespace `ValdruunConstants`
- `VTypes.h` — all enums (EVElementType, EVStatusEffect, EVDifficulty, EVRaceType, EVClassType, EVWeaponType, EVBattleRow, EVSkillNodeType, EVStandingLevel) + structs (FVCharacterStats, FVStatusEffectInstance) + namespaces VCompanionIDs + VCityIDs

### Phase 2 — Characters
- `VBaseCharacter` — ACharacter subclass; owns CombatComponent, StatusEffectManager, BreakSystem, BurstSystem as UPROPERTY subobjects; TakeDamage/Heal/UseMP/Die/AddXP/LevelUp
- `VProtagonist` — AVBaseCharacter subclass; Shadow render state via Material Parameter Collection; creation triggers at Quest 3 Elder Bram scene

### Phase 2 Addendum — VHalfRaceComponent (Architecture Fix, was VHalfRacePassiveManager subsystem)
- `VHalfRaceComponent` — UActorComponent on AVProtagonist ONLY (companions use fixed class stat profiles); Initialize(EVRaceType, EVHalfRaceType) called from CompleteCharacterCreation(); ActivateSecondaryPassive() called from ApplyLandmarkBonus(15) — permanent once set; ApplyRacialModifiers(FVCharacterStats&) applies primary passives always, secondary only when bSecondaryPassiveActive; primary passives: Rimvael(+8 RES), Aethori(+5 SPD), Maren(+5 RES), Embral(+ATK×6%), Dwarf(+DEF×0.5 of constant), LuminaeFae(+6 RES +20 HP), Umbrel(+7 RES), Ferali(+6 ATK +15 HP); secondary passives: Frostkin(+20 RES), Galeborn(+8 SPD), Tidesoul(dodge via GetDodgeChanceBonus()=0.15), Ashblood(+ATK×12%), Stonemarked(+StonemarkedDefenseBonus=18 DEF), Glimmerborn(bonus action via HasBonusActionAtFullHP()), Veilborn(+14 RES), Wildheart(Primal Surge: +ATK×25% +DEF×25% when HP<PrimalSurgeTriggerHPPercent, reads owner BaseStats directly); VProtagonist.cpp was updated to uncomment 3 lines: #include, CreateDefaultSubobject in constructor, Initialize()/ActivateSecondaryPassive() calls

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
