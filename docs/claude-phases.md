# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**How to add a new phase:** Copy the template below and append it before the
closing comment at the bottom. Then update CLAUDE.md in two places:
  1. "Current Build Status" — update the phases complete line + file count
  2. "DO NOT RECREATE" — add new file paths

---

## Template — Copy This For Each New Phase

```
### Phase N — Short Title
- `ClassName` — what it is and its role in the system
- Key design decisions made (data asset vs subsystem, actor vs component, etc.)
- Any enums/structs added to VTypes.h or VGameConstants.h
- Any save data additions (fields on FVWorldSaveData, FVProtagonistSaveData, etc.)
- Any Build.cs module additions
- IMPORTANT — anything non-obvious that must not be changed later
```

---

## Completed Phases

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

### Phase 11 — Game Flow Manager
- `EVGameFlowState` enum — defined in VGameFlowManager.h (not VTypes.h); 12 states: Booting/MainMenu/OpeningCinematic/CharacterCreation/Exploring/Combat/Cutscene/ChapterTransition/BossReward/GameOver/TrueEndingCheck/Credits
- `VValdruunGameMode` — AGameModeBase subclass; constructor sets PlayerControllerClass/DefaultPawnClass/GameStateClass/HUDClass; BeginPlay calls VGameFlowManager::OnLevelLoaded(); GetFlowManager() helper via GetGameInstance()->GetSubsystem<>
- `VValdruunGameState` — AGameStateBase subclass; mirrors VGameFlowManager state for in-level actors; holds CurrentFlowState/CurrentChapter/LastInnName; SetFlowState/SetCurrentChapter/SetLastInnName called by VGameFlowManager; IsInGameplay() returns true only for Exploring or Combat; broadcasts OnFlowStateChanged + OnChapterChanged delegates
- `VGameFlowManager` — UGameInstanceSubsystem; 8 flow paths; TransitionToState() is the only place CurrentFlowState is written; SetChapter() propagates chapter to VDifficultySubsystem (adds 1 for 1-based) and AVValdruunGameState; OnLevelLoaded() determines state from level name (L_MainMenu/L_OpeningCinematic/gameplay); chapter display names are a static array in .cpp (placeholder names, update from GDD); True Ending check evaluates 6 conditions: KaelBossFight_Path==2, KaelsEmber_Obtained==1, TrueEnding_Eligible==1, NoxvaelDossier_Delivery==1, CascadeMechanism_Choice==2, ≥2 Bond companions; game over behavior is difficulty-driven — Woven Path auto-revives (no state change), Normal/Hard transition to GameOver state; Finale chapter (8) queues bPendingTrueEndingCheck instead of loading a new level; SyncChapterToLevelSystems() called from OnLevelLoaded() to push state into freshly-loaded level actors
- Chapter indices: 0=Prologue, 1–7=Chapters 1–7, 8=Finale (VGameFlowManager 0-based) vs VDifficultySubsystem 1-based (always +1 when passing to VDifficultySubsystem)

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

### Phase 17 — Camera System

**New files:** `Source/Valdruun/Camera/VCameraManager.h/.cpp`, `VExplorationCamera.h/.cpp`, `VCombatCamera.h/.cpp`

**VGameConstants.h additions:** 14 camera constants in the CAMERA CONSTANTS (Phase 17) block —
`CameraExplorationPitchDegrees` (-55°), `CameraExplorationFOV` (60°), `CameraFollowLagSpeed` (6.67 ≈ 1/0.15s),
`CameraExplorationDOFFstop` (5.6), blend times, pullback distances, shake scales.

- `AVCameraManager` — APlayerCameraManager subclass; spawns both camera actors in BeginPlay; binds to VGameFlowManager::OnFlowStateChanged — auto-transitions on Combat↔Exploring; Notify API (no polling): NotifyCombatStarted(BattleCenter), NotifyCombatEnded, NotifyActiveCharacterChanged, NotifyBurstPhaseStarted/Ended, NotifyBossEncounterStarted, NotifyBossPhaseTransition, NotifyHeavyAttackLanded, NotifyStaggerOccurred, NotifyEnteredBuilding, NotifyExitedBuilding; three TSubclassOf<UCameraShakeBase> shake class references (set in Blueprint subclass); bReduceShake flag reads from VValdruunGameInstance::GetCurrentSettings().bReducedVisualEffects; HandleFlowStateChanged — on Combat→Exploring calls NotifyCombatEnded() directly; on Exploring→Combat, only logs — BattleManager must call NotifyCombatStarted(BattleCenter); SetViewTargetWithBlend_Internal wraps PC->SetViewTarget() with FViewTargetTransitionParams
- `AVExplorationCamera` — AActor with UCameraComponent root; Pitch: −55°, FOV: 60°; DOF: f/5.6 aperture, focal distance updated each Tick; Tick: FMath::VInterpTo at CameraFollowLagSpeed (6.67) toward ProtagonistLocation + ActiveTargetOffset; Initialize(APawn*) caches protagonist, snaps to starting position; TransitionToInterior/Exterior interpolates ActiveTargetOffset between ExteriorFollowOffset (-500, 0, 715) and InteriorFollowOffset (-350, 0, 500) over CameraBuildingTransitionTime (0.3s)
- `AVCombatCamera` — AActor with UCameraComponent root; Pitch: −55°; InitializeForCombat(FVector BattleCenter) positions camera at BattleCenter + BaseOffset + PullbackDir × 350cm; FocusOnCharacter(AActor*) lerps to a 40% horizontal shift toward the character over CameraFocusBlendTime (0.35s); StartBurstPushIn/PullBack lerp by CameraBurstPushInDistance (200cm); SetBossFightMode(bool) calls CameraComponent->SetFieldOfView(75° or 60°); StartPhaseTransition() 2-stage: pull back CameraCombatPullbackDistance over 0.6s, push back in over 0.4s; phase transition takes priority in Tick over Burst and focus moves

IMPORTANT — Blueprint setup required: Create BP_VCameraManager (child of AVCameraManager), assign ExplorationCameraClass, CombatCameraClass, and all three ShakeClass_* assets. Set PlayerCameraManagerClass = BP_VCameraManager in BP_VPlayerController. BattleManager must call NotifyCombatStarted(BattleCenter) — not automatic. Call NotifyEnteredBuilding/ExitedBuilding from level overlap volumes.

---

## Architecture Fixes

These were implemented out-of-order to correct earlier design decisions.
Logged separately so the future phase they preview is clear.

### Architecture Fix — VChainReactionSystem (previews Phase 34)
- `VChainReactionSystem` — UActorComponent on the BATTLE MANAGER actor (not on characters); FVChainEvent struct (ElementUsed, StatusApplied, Attacker TWeakObjectPtr, Target TWeakObjectPtr); FVChainPattern struct (ChainID, DisplayName, RequiredStatus, TriggerElement, bRequireDifferentAttacker); RegisterPattern()/ClearAllPatterns() called at battle start; RecordSkillEvent() called by VCombatComponent/Blueprint after every skill — builds FVChainEvent, calls FindMatchingPattern BEFORE appending to history (uses prior events only), then appends (capped at MaxChainHistoryDepth=16); FindMatchingPattern: (1) element matches Pattern.TriggerElement or None, (2) target HasEffect(RequiredStatus), (3) if bRequireDifferentAttacker scans backward for prior event on same target by different attacker that applied RequiredStatus; OnChainReactionDetected delegate fires (ChainID, Attacker, Target) — battle manager is responsible for bonus effects, momentum award (MomentumOnChain=10), and chain banner display; ClearEventHistory() called at start of each combat round; no Tick

### Architecture Fix — VDungeonZone (previews Phase 37)
- `VDungeonZone` — AActor placed in levels; DungeonID (FName, identifies the dungeon), ZoneIndex (0-based ordering within dungeon), ZoneName (FName, shown in HUD and used as quest flag key); ZoneBoundingBox (UBoxComponent root, OverlapAllDynamic, sized to walkable area in editor); CheckpointBeaconTags (TArray<FName>, beacon actor tags in this zone); ActivatedBeaconTags (TSet<FName>, session-only, not serialized); EnemySpawnEntries (TArray<FVEnemySpawnEntry> — each has VolumeTag, EncounterID, bRequiredForClear, bIsDefeated); NotifyBeaconActivated(FName) — marks activated, broadcasts OnCheckpointBeaconActivated(BeaconTag, ZoneName); NotifyEncounterDefeated(FName) — marks entry defeated, calls CheckAllEncountersCleared() which fires OnDungeonZoneCleared and OnZoneFullyCleared() when all required encounters down; OnZoneBoundaryOverlap checks player pawn only, broadcasts OnDungeonZoneEntered every entry, fires OnZoneFirstEntered on first entry only; bIsLocked/LockFlagID fields stubbed (Phase 6 TODO for actual gating); no Tick

---

### Phase 18 — Interaction System

**New files:** `Source/Valdruun/Interaction/IVInteractable.h`, `VInteractionComponent.h/.cpp`, `VInnInteractable.h/.cpp`, `VNPCInteractable.h/.cpp`, `VChestInteractable.h/.cpp`, `VLeyBeaconInteractable.h/.cpp`

**VGameConstants.h additions:** `InteractionSearchRadius` (150cm), `InnRestCostHamlet` (50g), `InnRestCostCapital` (200g), `InnRestMorningTime` (0.333 ≈ 8am)

- `IVInteractable` — UInterface; three BlueprintNativeEvent methods: `Interact(Interactor)`, `GetInteractPromptText()`, `CanInteract(Interactor)`; C++ overrides use `_Implementation` suffix; call sites use `Execute_` prefix
- `UVInteractionComponent` — UActorComponent on AVProtagonist; Tick-driven detection via `GetAllActorsWithInterface`; filters by radius + `CanInteract`; fires `OnInteractableFound(AActor*, FText)` and `OnInteractableLost()` BlueprintImplementableEvents; binds `HandleInteractInput()` to `AVValdruunPlayerController::OnInteract` delegate in BeginPlay
- `AVInnInteractable` — `EVInnType` enum (Hamlet=50g / Capital=200g); `Interact_Implementation` checks gold then fires `OnRestConfirmationRequested(Cost)` or `OnCannotAffordRest(Cost, PlayerHasGold)`; `ConfirmRest(Interactor)` 8-step sequence: SpendGold → restore protagonist HP/MP → TActorIterator<AVCompanion> restore party HP/MP → WaystoneSubsystem::RestoreCharges → TimeSubsystem::SetTimeOfDay(0.333) → CampfireSystem::TriggerInnRest → SaveManager::SaveToSlot(3) → OnRestComplete(bCampfireTriggered); `CanInteract` always true (player sees "can't afford" message rather than no prompt)
- `AVNPCInteractable` — `DialogueAsset` (UVDialogueData*) + `NPCDisplayName`; `Interact_Implementation` calls `VDialogueManager::StartDialogue(DialogueAsset)` → fires `OnDialogueStarted()`; `CanInteract_Implementation` returns `!DlgMgr->IsDialogueActive()`; `BeginPlay`/`EndPlay` bind/unbind `HandleDialogueEnded` to `VDialogueManager::OnDialogueEnded` delegate; prompt: "Talk to [Name]" or "Talk"
- `AVChestInteractable` — `FVChestLootEntry` USTRUCT (ItemID, Count); `ChestFlagID` + `LootTable`; `Interact_Implementation`: guard `IsOpened()` → iterate LootTable, `Inventory->AddItem(ItemID, Count)` → `QuestMgr->SetFlag(ChestFlagID, 1)` → `OnChestOpened(GrantedItems)`; `IsOpened()` returns `QuestMgr->GetFlag(ChestFlagID) != 0`; `CanInteract_Implementation` returns `!IsOpened()`; prompt: "Open" / "Empty"
- `AVLeyBeaconInteractable` — `BeaconID`, `BeaconDisplayName`, `DiscoveryFlagOverride`; first activation: `WaystoneSubsystem::UnlockBeacon(BeaconID)` → `QuestMgr->SetFlag(GetDiscoveryFlagKey(), 1)` → `OnBeaconActivated(BeaconID)`; already-active path: logs Phase 38 placeholder; `IsActivated()` reads flag; `CanInteract` always true; `GetDiscoveryFlagKey()` returns DiscoveryFlagOverride if set, else BeaconID

IMPORTANT — VDungeonZone integration: when a beacon is activated, call `DungeonZone->NotifyBeaconActivated(BeaconID)` from Blueprint's `OnBeaconActivated` event so the zone tracks checkpoint progress.

IMPORTANT — Phase 38 placeholder: `AVLeyBeaconInteractable::Interact_Implementation` on an already-active beacon currently only logs. Phase 38 (World Map) replaces this with the fast-travel screen open call.

---

### Phase 19 — Party Swap Screen + Patch D (Companion Display Data)

**New files:** `Source/Valdruun/Companions/VCompanionDisplayData.h/.cpp`, `Source/Valdruun/UI/VCompanionCardWidget.h/.cpp`, `Source/Valdruun/UI/VPartySwapWidget.h/.cpp`

**VGameConstants.h additions:** `CompanionCardBenchedOpacity` (0.75f), `CompanionCardUnrecruitedOpacity` (0.4f), `CompanionCardMaxTraitTags` (4)

**Modified files:** `VCompanionManager.h/.cpp` (added `CompanionDisplayDataAssets` TMap + `GetCompanionDisplayData()`), `VExperienceManager.h/.cpp` (added `GetRegisteredCharacter(FName)` public accessor)

#### Patch D — UVCompanionDisplayData
- `UVCompanionDisplayData` — UDataAsset (one per companion, 8 total: DA_CompanionDisplay_Keth etc.); holds all UI-only fields: DisplayName, FullName, Age, Race (EVRaceType), Class (EVClassType), HomelandName; PortraitTextures TMap<FName, UTexture2D*> (keys: neutral/happy/sad/determined/angry/surprised/guarded/bond); FullBodyTexture, CardBackgroundTexture; ApprovalTierIcons TMap<int32, UTexture2D*> (keys 0–3 = Guarded/Open/Trusted/Bond); PersonalQuestName, PersonalQuestTeaser; SpineSkeletonAsset (UObject*), SpineDefaultSkin (FString); BioShort (visible always), BioFull (Trusted+ only); TraitTags TArray<FText> (max 4, truncated by widget); RecruitmentZone (FName), RecruitmentChapter (int32)
- `GetPortraitTexture(ExpressionKey, CurrentTier)` — "bond" portrait gated behind ApprovalThresholdBond (86); falls back to "neutral" if key absent or null
- `GetApprovalTierIcon(Tier)` — casts EVApprovalTier to int32 for TMap lookup; logs warning if icon is unassigned

#### VCompanionCardWidget
- `EVCompanionCardState` enum (defined in header) — Active / Benched / Unrecruited; Benched uses CompanionCardBenchedOpacity (0.75), Unrecruited uses CompanionCardUnrecruitedOpacity (0.4); Unrecruited is non-interactive (CanBeSwapped() returns false)
- `EVPersonalQuestStatus` enum (defined in header) — Locked (below Trusted) / Available / InProgress / Complete; computed from VApprovalSystem + VQuestManager; no raw numbers displayed to player
- `InitializeCard(CompanionID, DisplayData, CardState)` — queries VApprovalSystem for tier, VQuestManager for quest status, VExperienceManager::GetRegisteredCharacter() for HP/MP/Level; fires OnCardDataReady BlueprintImplementableEvent with all data
- `SetCardState(NewState)` — no-op if state unchanged; fires OnCardStateChanged
- `SetSelected(bool)` — fires OnSelectionChanged; managed entirely by VPartySwapWidget, never by the card itself
- `NativeOnCardClicked()` — broadcasts OnCardClicked(CompanionID) delegate; VPartySwapWidget handles all swap logic
- `GetCurrentPortraitTexture()` — selects "bond" at Bond tier, "guarded" at Guarded, "neutral" otherwise
- `ShouldShowFullBio()` — true at Trusted or Bond tier only
- `CacheCharacterStats()` — reads BaseStats (CurrentHP, MaxHP, CurrentMP, MaxMP, Level) from registered actor; safe to call when actor is null (benched companions without actor → zeroed stats)
- IMPORTANT — approval is INVISIBLE to the player: the card shows tier ICONS only (no tier name, no approval number). ApprovalTierIcons TMap<int32, UTexture2D*> on VCompanionDisplayData provides the icons.

#### VPartySwapWidget
- Only accessible at inns (opened from AVInnInteractable::OnRestComplete via Blueprint); the widget has no inn-access enforcement of its own — access control is entirely the inn's responsibility
- Left panel = 2 active party slot cards; right panel = all 8 companions (bench + unrecruited), in fixed recruitment order (Keth/Seriva/Voss/Sylara/Cassin/Talvara/Essa/Davan)
- Swapping does NOT call VApprovalSystem — no approval change on any swap
- Unrecruited companions (CanBeSwapped() = false) are display-only locked cards with recruitment zone + chapter hint
- `OpenSwapScreen()` — snapshots OriginalActiveParty; builds all 8 cards via CreateCompanionCard(); binds OnCardClicked on each card to HandleCardClicked(); fires OnSwapScreenOpened(ActiveCards, BenchCards)
- `ConfirmSwap()` — diffs PendingActiveParty vs OriginalActiveParty; calls RemoveFromParty for companions no longer active, AddToParty for newly active; fires OnSwapConfirmed then CloseSwapScreen()
- `CancelSwap()` — fires OnSwapCancelled then CloseSwapScreen(); no changes made
- Button path: HandleCardClicked() — first click selects card (sets bHasPendingSelection + SelectedCompanionID, calls SetSelected(true), fires OnCardSelected); second click on different card calls TrySwapCompanions then ClearSelection; second click on same card deselects
- Drag path: HandleDragDrop(DraggedID, TargetID, bDroppedOnEmptySlot) — same TrySwapCompanions logic; Blueprint handles UMG DragDropOperation detection and calls this when drop lands
- `TrySwapCompanions(A, B)` — 5-scenario dispatch: Active↔Benched (swap), Active↔Active (visual slot swap only), Benched→EmptySlot (if party not full), Benched↔Benched (A moves to active if slot free); fires OnPendingSwapOccurred(A, B) for Blueprint animation
- `HasPendingChanges()` — compares PendingActiveParty against OriginalActiveParty for Confirm button highlight
- `AllCards` TMap<FName, UVCompanionCardWidget*> — keyed by CompanionID; used for O(1) card state updates after each swap
- `CompanionCardWidgetClass` + `DisplayDataAssets` TMap — UPROPERTY EditDefaultsOnly, set in BP_VPartySwapWidget class defaults (same pattern as VExperienceManager::LevelUpWidgetClass)
- IMPORTANT — CloseSwapScreen() unbinds all OnCardClicked delegates before RemoveFromParent to prevent stale callbacks
- IMPORTANT — Blueprint setup: create BP_VPartySwapWidget, assign CompanionCardWidgetClass and all 8 DisplayDataAssets entries. Call OpenSwapScreen() before AddToViewport. Open from AVInnInteractable::OnRestComplete Blueprint event.

### Phase 20 — Minimap and Compass

**New files:** `Source/Valdruun/UI/VMapIconData.h/.cpp`, `VMinimapWidget.h/.cpp`, `VCompassWidget.h/.cpp`

**VGameConstants.h additions (Phase 20):** `MinimapScaleDefault` (1.0), `MinimapScaleMin` (0.5), `MinimapScaleMax` (2.0), `MinimapWorldRadius` (2000cm = 20m), `MinimapTintLerpSpeed` (2.0/s), `CompassDisplayFOV` (90°), `CompassPOIRevealAngle` (90°), `CompassPOIMaxDistance` (10000cm = 100m), `CompassMaxVisiblePOIs` (8)

- `EVMapIconType` — enum (uint8, 12 values): Inn, GuildPost, LeyBeacon, QuestObjective, Chest, NPC, Enemy, BossZone, CityGate, Protagonist, Companion, Pet
- `FVMapIconEntry` — USTRUCT: IconTexture (UTexture2D*), TintColor (FLinearColor), SizeScale (0.25–3.0), RenderPriority (0–100), bPulses (bool), bAlwaysVisible (bool)
- `UVMapIconData` — UDataAsset; `IconEntries TMap<uint8, FVMapIconEntry>` (key = EVMapIconType cast to uint8); `GetIconEntry(EVMapIconType)` — warns on miss, returns default; `KingdomTints TMap<FName, FLinearColor>` (9 kingdoms from art direction doc § 3 environmental lighting table); `GetKingdomTint(FName)` — Verbose log on miss, returns DefaultTint (#0E1A2E); 4 texture slots: MinimapBackgroundTexture, MinimapMaskTexture, CompassBarTexture, CompassNeedleTexture

- `FVMinimapMarker` — USTRUCT: MarkerID (FName), IconType (EVMapIconType), WorldPosition (FVector), Label (FText), bVisible (bool)
- `UVMinimapWidget` — Abstract UUserWidget; actor self-registration pattern (RegisterMarker/UnregisterMarker/UpdateMarkerPosition/SetMarkerVisible) — no TActorIterator polling; marker registry is TMap<FName, FVMinimapMarker>; `WorldToMinimapPosition(FVector)` returns normalized [-1,1] 2D (UE X→North = NormalizedY negative DeltaX, UE Y→East = NormalizedX DeltaY); `GetBearingToPosition(FVector)` uses `Fmod(90 - atan2_degrees + 360, 360)` — same formula in VCompassWidget; kingdom tint lerps in NativeTick at MinimapTintLerpSpeed; NativeConstruct binds VWaystoneSubsystem::OnBeaconUnlocked + VQuestManager::OnQuestStarted/OnQuestCompleted; `HandleBeaconUnlocked` finds marker with matching ID and sets bVisible=true (beacons register hidden); `HandleQuestCompleted` clears ActiveQuestObjectiveWorldPos; quest objective position is set externally by level scripts via `SetActiveQuestObjectivePosition(FVector)` — no world position in VQuestData (Phase 38 integration point); `GetProtagonistFacingAngle()` returns pawn actor rotation yaw normalized 0–360; `GetNormalizedTimeOfDay()` and `GetCurrentTimeZone()` read VTimeSubsystem; BlueprintImplementableEvents: OnMinimapVisibilityChanged(bool), OnMinimapTick(), OnKingdomChanged(FName, FLinearColor)

- `FVCompassPOI` — USTRUCT: MarkerID, IconType, BearingDegrees, DistanceCm, Label
- `UVCompassWidget` — Abstract UUserWidget; reads marker data from `MinimapReference (TObjectPtr<UVMinimapWidget>)` — no independent marker registry; `GetFacingYaw()` reads CachedProtagonist actor rotation yaw, normalized 0–360; `GetCompassScrollFraction()` = GetFacingYaw() / 360.0f (UV offset for scrolling bar material); `GetQuestObjectiveBearing()` uses atan2(DeltaY, DeltaX) same bearing formula as minimap; `GetQuestObjectiveDistanceText()` formats as "142m" or "1.4km" using cm/100/1000; `BearingToCompassPosition(float)` = 0.5 + (ShortestAngleDelta(FacingYaw, Bearing) / CompassDisplayFOV) — returns values outside [0,1] for off-screen; `GetQuestObjectiveCompassPosition(bool& bOutIsOffScreen)` clamps to [0,1] and sets bOutIsOffScreen flag; `GetVisiblePOIs()` — filters AllMarkers by angular offset (|ShortestAngleDelta| ≤ CompassPOIRevealAngle/2) AND distance (≤ CompassPOIMaxDistance), excludes QuestObjective and Protagonist types, sorts by DistanceCm ascending, truncates to CompassMaxVisiblePOIs; `static ShortestAngleDelta(A, B)` — `Fmod(B-A+540, 360) - 180` → result in (-180, 180]; BlueprintImplementableEvents: OnCompassVisibilityChanged(bool), OnCompassTick()

IMPORTANT — Quest objective world position: VQuestData has no world position. Level scripts/quest triggers must call `MinimapWidget->SetActiveQuestObjectivePosition(FVector)` when a new objective becomes active. This is a Phase 38 (World Map) integration point.

IMPORTANT — Beacon visibility: LeyBeacon markers should be registered with `bVisible = false` by AVLeyBeaconInteractable (so undiscovered beacons do not spoil their location). HandleBeaconUnlocked() reveals them when VWaystoneSubsystem fires.

IMPORTANT — Blueprint setup: Create BP_VMinimapWidget (child of UVMinimapWidget), assign MapIconData. Create BP_VCompassWidget (child of UVCompassWidget), assign MapIconData and MinimapReference. VGameFlowManager Blueprint bindings call SetMinimapVisible/SetCompassVisible on flow state changes.

### Phase 21 — Achievement System + Patch E (Visual Fields)

**New files:** `Source/Valdruun/Achievements/VAchievementData.h`, `VAchievementCategoryData.h`, `VAchievementManager.h/.cpp`, `VAchievementWidget.h/.cpp`

**VTypes.h additions:** `EVAchievementCategory` (9 values: Story/Choice/Relationship/Combat/Exploration/Guild/Challenge/Secret/Endgame), `EVAchievementRarity` (4 values: Common/Rare/Epic/Secret), `EVUnlockAnimation` (3 values: Standard/Dramatic/Secret)

**VGameConstants.h additions:** `AchievementTotalCount` (22), `AchievementNotificationDisplaySeconds` (4.0f), `AchievementWidgetZOrder` (20)

**VValdruunSaveGame.h addition:** `TArray<FName> UnlockedAchievementIDs` on the save class root (alongside SettingsData)

#### VAchievementData (UDataAsset — Patch E visual fields included)
- `VAchievementIDs` namespace — 22 FName constants (Ach_FirstLight through Ach_ValdruunsChosen); same pattern as VCompanionIDs; use these constants everywhere, never raw strings
- `UVAchievementData` — fields: AchievementID, DisplayName, Description, SecretHintText; Category (EVAchievementCategory), RarityLevel (EVAchievementRarity), bIsSecret, UnlockCondition (FName — informational for designers); AchievementIcon (UTexture2D*), CategoryIcon (UTexture2D* per-achievement override), NotificationColor (FLinearColor default #C4960A), UnlockAnimationType (EVUnlockAnimation)
- UnlockCondition naming convention: `Quest_<QuestID>`, `Flag_<FlagName>_<Value>`, `Approval_<Who>_<Tier>`, `Notify_<ConditionID>`; informational only — actual logic lives in VAchievementManager handlers

**22 achievements by category:**
- Story: FirstLight, TheUnveiled
- Choice: CleanHands, TheHardWay
- Relationship: AKitNamedKeth, FullHouse, Trusted, Family
- Combat: TheSeven, MercyBreak, VorynsBlindSpot
- Exploration: ResonanceScholar, MemoryKeeper, TheLongWay
- Guild: FullyUnveiled, Revered, CitizenOfTheWorld, FettlewicksFavorite
- Challenge: NoShieldRequired
- Endgame: TrueEnding, TheTrueWeave, ValdruunsChosen

#### VAchievementCategoryData (UDataAsset — Patch E)
- 9 instances: DA_AchCat_Story through DA_AchCat_Endgame
- Fields: Category (EVAchievementCategory), CategoryName (FText), CategoryDescription (FText), CategoryIcon (UTexture2D*), CategoryColor (FLinearColor default parchment #D4B483)
- Used by achievement menu widget for filter tabs and icon fallback when VAchievementData::CategoryIcon is null

#### VAchievementManager (UGameInstanceSubsystem)
- **Delegate bindings at Initialize():** VQuestManager::OnQuestCompleted → HandleQuestCompleted; VQuestManager::OnDecisionFlagChanged → HandleDecisionFlagChanged; VApprovalSystem::OnApprovalTierChanged → HandleApprovalTierChanged; VWaystoneSubsystem::OnFastTravelCompleted → HandleFastTravelCompleted; VWaystoneSubsystem::OnBeaconUnlocked → HandleBeaconUnlocked
- **Public Notify API:** NotifyCombatConditionMet(FName ConditionID), NotifyCompanionRecruited(FName), NotifyGuildRankChanged(int32), NotifyCityStandingChanged(FName, int32), NotifyNewGamePlusStarted() — called explicitly by battle manager / guild / city standing systems
- **Trigger routing:** HandleQuestCompleted matches "Quest_<QuestID>" condition; HandleDecisionFlagChanged matches "Flag_<Name>_<Value>"; HandleApprovalTierChanged matches "Approval_<CompanionID>_<Tier>"; NotifyCombatConditionMet matches "Notify_<ConditionID>" or raw ConditionID
- **Special cases:** TheLongWay — blocked permanently the moment HandleFastTravelCompleted fires (bFastTravelEverUsed=true); granted at finale quest (Q_FinaleComplete) if flag never set; MemoryKeeper — AllBeaconsUnlocked() checks VWaystoneSubsystem::GetAllUnlockedBeacons() >= TotalLeyBeaconCount (31, GDD § 10); ResonanceScholar — triggered when flag "AllResonanceDiscsCollected"==1 is checked in HandleBeaconUnlocked; CitizenOfTheWorld — AllCitiesAtStanding(3) checks all 9 VCityIDs against CityStandingCache; Revered — AllCompanionsAtLeastTrusted() queries VApprovalSystem for all 8 VCompanionIDs
- **Queue management:** UnlockAchievement() → EnqueueNotification() → ProcessNextPendingNotification(); bIsCutscenePlaying gate — queue held while cutscene plays, FlushPendingNotifications() drains on NotifyCutsceneEnded(); bIsShowingNotification prevents double-show
- **Save integration:** SaveToSaveGame() copies UnlockedIDs TSet to SaveGame->UnlockedAchievementIDs TArray; LoadFromSaveGame() populates set (no notifications re-fired on load)
- **Platform stubs:** TryUnlockPlatformAchievement() — Steam code commented out (requires Online Subsystem — not yet in Build.cs); Xbox GDK TODO; PlayStation PSN Trophy TODO
- **Editor assignment (Blueprint subclass):** AchievementDataAssets TArray (22 entries), CategoryDataAssets TArray (9 entries), AchievementWidgetClass — same pattern as VExperienceManager::LevelUpWidgetClass

#### VAchievementWidget (Abstract UUserWidget)
- **Lifecycle:** VAchievementManager calls CreateWidget + AddToViewport(20) + InitializeForAchievement(Data); NativeTick counts DismissCountdown down from AchievementNotificationDisplaySeconds (4s); bPauseCountdown halts timer (Blueprint sets during Secret dissolve); StartDismiss() fires OnDismissRequested (Blueprint plays slide-out); Blueprint calls NotifyDismissComplete() when animation done → OnPopupDismissed broadcasts + VAchievementManager::NotifyPopupDismissed() called
- **Secret achievements:** bIsSecret starts with bPauseCountdown=true; GetDisplayName() returns "???" until SetRevealComplete() is called; GetDisplayDescription() returns empty until reveal complete; Blueprint calls SetRevealComplete() after dissolve animation, which resumes countdown
- **Accessors:** GetDisplayName(), GetDisplayDescription(), GetCategoryIcon() (per-achievement override → category fallback via VAchievementManager), GetDismissProgress() [0,1], GetAchievementData()
- **ForceDismiss()** — bypasses countdown for queue-clear scenarios (game over / quit)
- BlueprintImplementableEvents: OnAchievementDataReady(AchievementData), OnDismissRequested()

IMPORTANT — Blueprint setup: Create BP_VAchievementWidget (child of Abstract UVAchievementWidget). Create BP_VAchievementManager (child of UVAchievementManager), assign all 22 DataAssets, all 9 CategoryDataAssets, and BP_VAchievementWidget as AchievementWidgetClass. Call NotifyCutsceneStarted/Ended from VCinematicManager Blueprint. Call NotifyCombatConditionMet from battle manager Blueprint for MercyBreak, VorynsBlindSpot, TheSeven. Call NotifyCompanionRecruited from VCompanionManager Blueprint. Call NotifyGuildRankChanged from VGuildPost. Call NotifyCityStandingChanged from VCityStanding. Call NotifyNewGamePlusStarted from VGameFlowManager on NG+ entry.

IMPORTANT — TheLongWay achievement: the player must complete the entire game WITHOUT using fast travel. bFastTravelEverUsed is permanently set on the first VWaystoneSubsystem fast-travel event. Not persisted directly — if the player loads a save that already has TheLongWay in UnlockedIDs, it was already granted; if not, bFastTravelEverUsed state resets on load (new session) but the achievement can't be granted again without completing the finale with no prior fast travel.

IMPORTANT — Beacon count (MemoryKeeper): TotalLeyBeaconCount = 31 is hardcoded in VAchievementManager.cpp. Phase 38 TODO: replace with a beacon registry DataTable query.

<!-- ============================================================
     FUTURE PHASES — add new phase entries above this line.
     Copy the template from the top of this file.
     Also update CLAUDE.md after each phase:
       1. "Current Build Status" — update phases complete + file count
       2. "DO NOT RECREATE" — add new source file paths
     ============================================================ -->
