# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**Phases 1–10 are archived in `docs/claude-phases-archive.md`.**
Read the archive only if modifying a foundational system (combat math, character base,
world subsystems, save structure, UI foundation, input).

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

### Phase 22 — Bestiary + Patch F (Enemy Display Data)

**New files:** `Source/Valdruun/Codex/VBestiaryData.h`, `VBestiaryManager.h/.cpp`, `VBestiaryWidget.h/.cpp`
**New files:** `Source/Valdruun/AI/VBossDisplayData.h`
**Modified files:** `VEnemyData.h` (Patch F display + VFX fields), `VEnemyCharacter.h/.cpp` (bestiary notify calls), `VValdruunSaveGame.h` (FVBestiarySaveData struct + field), `VGameConstants.h` (4 bestiary constants)

**VTypes.h additions:** none (EVEnemyTier was already in VEnemyData.h)
**VGameConstants.h additions (Phase 22):** `BestiaryWidgetZOrder` (15), `BestiaryGridColumnCount` (4), `BestiaryTotalEntryCount` (0 — placeholder until DA_Bestiary_ assets exist), `BestiaryRiftbornSpawnNullriftThreshold` (0.40f)

#### Patch F — UVEnemyData additions (VEnemyData.h)
Two new sections added before the REWARDS section:
- **DISPLAY:** `PortraitTexture`, `BestiaryIllustration`, `BeforeCorruptionTexture` (EditCondition: bIsRiftborn), `TierBadgeColor` (FLinearColor, default grey), `ElementIconTexture`, `BestiaryLoreText` (FText), `BestiaryLocationText` (FText), `OriginalCreatureType` (FText, EditCondition: bIsRiftborn)
- **VISUAL EFFECTS:** `DeathParticleSystem`, `HitParticleSystem`, `StaggerParticleSystem` (all `TObjectPtr<UNiagaraSystem>`)
- NOTE: `bIsRiftborn` already existed — NOT duplicated

#### UVBossDisplayData (new UDataAsset — VBossDisplayData.h)
- Asset naming: `DA_BossDisplay_<BossID>`
- Key fields: BossID, BossTitle, bIsArchon, ArchonIndex (1–7 story order), ArchonElementColor, PhaseNames TArray<FText>, PhaseTransitionTextures TArray<UTexture2D*>, BossPortraitTexture, BossFullIllustration, DefeatQuoteText
- ArchonIndex story order: 1=Selmyra, 2=Durmghal, 3=Ferakhul, 4=Embral, 5=Maren, 6=Vethkarr (Valdris), 7=Kael/True Archon

#### UVBestiaryData (new UDataAsset)
- Asset naming: `DA_Bestiary_<EnemyID>`; one per enemy type
- Key fields: EnemyDataRef (UVEnemyData*, REQUIRED), BossDisplayData (optional, Archons only), ElementWeaknesses/Resistances/Immunities TArrays, KingdomIDs TArray<FName> (for filter), TrueEndingLoreExtension + TrueEndingFlagName + TrueEndingFlagMinValue (Kael's entry only)

#### UVBestiaryManager (UGameInstanceSubsystem)
- Designer-assigned `TArray<TObjectPtr<UVBestiaryData>> BestiaryDataAssets` (set in BP_VBestiaryManager class defaults — same pattern as VExperienceManager::LevelUpDataAssets)
- Delegate: `FVOnBestiaryEntryUnlocked(FName UnlockedEnemyID)` → `OnEntryUnlocked`
- Internal state: `TMap<FName, TObjectPtr<UVBestiaryData>> EntryMap` (built from array in Initialize()), `TSet<FName> UnlockedEntries`, `TMap<FName, int32> DefeatCountMap`
- `Initialize()` — builds EntryMap from BestiaryDataAssets; logs warnings for null/duplicate/no-ref entries
- `NotifyEnemyEncountered(FName)` — de-duplicates via TSet; fires OnEntryUnlocked on first encounter only; safe to call every spawn
- `NotifyEnemyDefeated(FName)` — FindOrAdd + increment on DefeatCountMap
- Filter sentinels: EVEnemyTier::EX = "All Tiers", NAME_None = "All Kingdoms", EVElementType::None = "All Elements"
- `GetFilteredEntries()` — skips each filter when its sentinel value is passed
- `SaveToSaveGame()` / `LoadFromSaveGame()` — copies TSet↔TArray, TMap; load does NOT re-fire OnEntryUnlocked
- IMPORTANT — `FVBestiarySaveData` is defined in `VValdruunSaveGame.h` (all save structs live there). VBestiaryManager.h has only `class UVValdruunSaveGame;` forward declaration.

#### UVBestiaryWidget (Abstract UUserWidget)
- `FVBestiaryFilterState` USTRUCT — TierFilter (default EX), KingdomFilter (default NAME_None), ElementFilter (default None), bUnlockedOnly (default false)
- Grid mode / detail mode — `bDetailModeActive` + `CurrentDetailEnemyID`
- `ShowEntryDetail(FName)` — calls ShouldShowTrueEndingLore(), fires OnEntrySelected (Entry, bIsUnlocked, DefeatCount, bShowTrueEnding)
- `ShouldShowTrueEndingLore()` — checks non-empty lore text, non-None flag name, VQuestManager::GetFlag() >= MinValue
- `GetDiscoveryProgressText()` — formats as "{X} / {Total}" via FText::Format
- `HandleEntryUnlocked(FName)` (UFUNCTION) — bound via AddDynamic in NativeConstruct, unbound via RemoveDynamic in NativeDestruct; fires OnNewEntryUnlockedWhileOpen
- BlueprintImplementableEvents: OnBestiaryOpened, OnBestiaryClosed, OnFilterChanged, OnEntrySelected(Entry, bIsUnlocked, DefeatCount, bShowTrueEnding), OnGridModeResumed, OnNewEntryUnlockedWhileOpen(FName)

#### AVEnemyCharacter integration
- `NotifyBestiaryEncountered()` — called at end of InitializeFromData() (Step 9); gets VBestiaryManager via GetGameInstance()->GetSubsystem<>; logs Verbose if manager absent
- `NotifyBestiaryDefeated()` — called in Die() before Super::Die() so EnemyDataAsset is still valid; same subsystem lookup pattern

#### Save data
- `FVBestiarySaveData` struct added to VValdruunSaveGame.h (before UVValdruunSaveGame class): `TArray<FName> UnlockedEnemyIDs`, `TMap<FName, int32> DefeatCounts`
- `FVBestiarySaveData BestiaryData` field added to UVValdruunSaveGame class (Phase 22 section)

IMPORTANT — Blueprint setup: Create BP_VBestiaryManager (child of UVBestiaryManager), assign all DA_Bestiary_* DataAssets. Create BP_VBestiaryWidget (child of Abstract UVBestiaryWidget). Call VSaveManager::SaveToSaveGame/LoadFromSaveGame via BestiaryManager's Save/Load functions.

IMPORTANT — Silhouette mode: locked entries (not yet encountered) show desaturated BestiaryIllustration + "???" name. VBestiaryWidget calls IsEntryUnlocked() to decide display mode — the manager de-duplicates so only the first spawn of each EnemyID fires the unlock event.

IMPORTANT — BestiaryTotalEntryCount constant is 0 (placeholder). Update in VGameConstants.h once all DA_Bestiary_ assets exist in the editor. Do NOT hardcode the actual count in C++ logic — use BestiaryManager::GetTotalEntryCount() at runtime.

### Phase 23 — Memory Stone System + Patch G (Visual Data)

**New files:** `Source/Valdruun/Codex/VMemoryStoneData.h`, `VMemoryStoneManager.h/.cpp`, `VMemoryStoneWidget.h/.cpp`
**Modified files:** `VValdruunSaveGame.h` (MemoryStonesPlayed field on FVWorldSaveData), `VGameConstants.h` (MemoryStoneTotal=31, MemoryStoneWidgetZOrder=12)

**VGameConstants.h additions (Phase 23):** `MemoryStoneTotal` (31), `MemoryStoneWidgetZOrder` (12)
**VTypes.h additions:** none
**Build.cs additions:** none

#### UVMemoryStoneData (new UDataAsset — Patch G fields included)
- Asset naming: `DA_MemoryStone_01` through `DA_MemoryStone_31`
- Core fields: StoneID (FName), StoneTitle (FText), SequenceNumber (int32 1–31), KingdomID (FName — use VKingdomIDs namespace constants), PlaybackContent (UVCinematicData* TypeB), Duration (float, informational), SetsFlag (FName — set on first play via VQuestManager)
- Sevenfold Motif fields: bTriggersSevenfoldMotif (bool), MotifScene (EVMotifScene, EditCondition), SevenfoldNotesPlayed (TArray<int32>, informational/display only — 0-based note indices)
- Stone 31 (Aveth's message): bTriggersSevenfoldMotif=true, MotifScene=FirstArchonDefeat (notes 1–4)
- Patch G display fields: ThumbnailTexture (256×256 gallery image), GlowColor (FLinearColor, element-coded — Vethran/Null stones use off-white #E8E8E0), UnplayedIndicatorIcon, KingdomIconTexture
- Patch G panel fields: PanelTextures (mirrors PlaybackContent panels, for gallery preview), PanelDurations (mirrors panel DisplayDurations), NarratorVoiceAsset (convenience reference)
- Patch G audio: AmbientMusicDuringPlayback (faded in/out by VAudioManager during playback)
- NOTE: bHasBeenPlayed is NOT on the data asset — tracked in save data (FVWorldSaveData::MemoryStonesPlayed)
- NOTE: Kingdom is FName via VKingdomIDs namespace (not an EVKingdom enum — that does not exist; kingdoms use FName across the codebase)

#### UVMemoryStoneManager (UGameInstanceSubsystem)
- Designer-assigned `TArray<TObjectPtr<UVMemoryStoneData>> StoneDataAssets` (set in BP_VMemoryStoneManager class defaults — same pattern as VBestiaryManager)
- Delegates: `FVOnMemoryStoneCollected(FName CollectedStoneID)`, `FVOnMemoryStonePlaybackStarted(FName PlayingStoneID)`, `FVOnAllMemoryStonesCollected` (no params)
- Internal state: `TMap<FName, TObjectPtr<UVMemoryStoneData>> StoneMap` (built in Initialize()), `TSet<FName> CollectedStones`, `TSet<FName> PlayedStones`, `bool bAllStonesCollectedEventFired`
- `CollectStone(FName)` — de-duplicates via TSet; fires OnStoneCollected; fires OnAllMemoryStonesCollected once when Num() >= 31
- `PlayStone(FName)` — 8-step: validate collected → lookup data → validate PlaybackContent → broadcast OnStonePlaybackStarted → VCinematicManager::PlayCinematic → add to PlayedStones → SetFlag (first play only, checks existing value) → VSevenfoldTracker::NotifyMotifAppearance (if bTriggersSevenfoldMotif)
- `GetAllStonesOrdered()` — Algo::Sort by SequenceNumber ascending; includes both collected and uncollected (widget decides display mode)
- `AreAllStonesCollected()` — compares against ValdruunConstants::MemoryStoneTotal (31)
- `SaveToSaveGame()` / `LoadFromSaveGame()` — TSet→TArray for collected + played; load sets bAllStonesCollectedEventFired=true if 31 already collected (no re-fire)

#### Save data
- `MemoryStonesCollected TArray<FName>` already existed in `FVWorldSaveData` (Phase 8)
- `MemoryStonesPlayed TArray<FName>` added to `FVWorldSaveData` (Phase 23)

#### UVMemoryStoneWidget (Abstract UUserWidget)
- Grid mode only (no separate detail mode toggle — detail panel slides in within the same screen)
- `OpenGallery()` — calls GetAllStonesOrdered(), fires OnGalleryOpened(AllStones); Blueprint builds full 31-slot grid
- `HandleStoneClicked(FName)` — collected → fires OnStoneEntrySelected(Data, bIsCollected=true, bHasBeenPlayed); uncollected → fires OnLockedStoneClicked(ID)
- `PlaySelectedStone()` — routes to VMemoryStoneManager::PlayStone(SelectedStoneID); no-op if none selected
- `RefreshSelectedEntry()` — re-fires OnStoneEntrySelected with updated played state; call from Blueprint's OnCinematicEnded binding
- `GetProgressText()` — formats "X of 31 Collected" using ValdruunConstants::MemoryStoneTotal
- `HandleStoneCollected(FName)` (UFUNCTION) — bound via AddDynamic in NativeConstruct, unbound via RemoveDynamic in NativeDestruct; fires OnNewStoneCollectedWhileOpen + OnProgressUpdated
- BlueprintImplementableEvents: OnGalleryOpened(AllStones), OnGalleryClosed, OnStoneEntrySelected(StoneData, bIsCollected, bHasBeenPlayed), OnLockedStoneClicked(StoneID), OnNewStoneCollectedWhileOpen(NewStoneID), OnProgressUpdated(CollectedCount, TotalCount)

IMPORTANT — Stone 31 (Aveth's message): sets SetsFlag="MemStone_Aveth_Heard"; bTriggersSevenfoldMotif=true; MotifScene=FirstArchonDefeat (same note set 1–4). This is the only stone that triggers the Sevenfold Motif.

IMPORTANT — Playback routing: VMemoryStoneManager calls VCinematicManager::PlayCinematic(Stone->PlaybackContent). The stone's UVCinematicData TypeB asset handles all panel timing, voiceover, and skip gating. VMemoryStoneManager marks the stone as played immediately on PlayStone() call (not after cinematic ends) — skipping still counts as played.

IMPORTANT — Kingdom field uses FName (VKingdomIDs namespace), not an EVKingdom enum. EVKingdom does not exist in this codebase.

IMPORTANT — Blueprint setup: Create BP_VMemoryStoneManager (child of UVMemoryStoneManager), assign all 31 DA_MemoryStone_* DataAssets. Create BP_VMemoryStoneWidget (child of Abstract UVMemoryStoneWidget). Open gallery from the Collections menu (alongside the Bestiary). MemoryStoneWidgetZOrder = 12.

### Phase 24 — Codex / Lore System + Patch H (Codex Category Display Data)

**New files:** `Source/Valdruun/Codex/VCodexData.h`, `VCodexCategoryData.h`, `VCodexManager.h/.cpp`, `VCodexWidget.h/.cpp`
**Modified files:** `VTypes.h` (EVCodexCategory enum), `VValdruunSaveGame.h` (FVCodexSaveData struct + CodexData field), `VGameConstants.h` (CodexWidgetZOrder = 11)

**VTypes.h addition:** `EVCodexCategory` (9 values: Kingdoms/Races/TheSeraphveil/MagicAndLeyLines/TheThreeReligions/TheVethranAge/Companions/NullriftAndAnchors/TheArchons)

#### UVCodexCategoryData (new UDataAsset — Patch H)
- Asset naming: `DA_CodexCat_Kingdoms` through `DA_CodexCat_TheArchons` (9 total)
- Fields: Category (EVCodexCategory), CategoryName, CategoryDescription, TotalEntriesInCategory (int32, designer-declared — NOT computed at runtime), CategoryIcon (UTexture2D*), CategoryHeaderArt (UTexture2D*), CategoryColor (FLinearColor default parchment #C4A46A)
- IMPORTANT — TotalEntriesInCategory is designer-declared on this asset, not computed from registered entries. Allows showing a concrete goal (e.g. "0 / 12") even before entries are registered.

#### UVCodexData (new UDataAsset — includes Patch H visual fields)
- Asset naming: `DA_Codex_<CategoryAbbrev>_<EntryName>` (e.g. DA_Codex_KD_Selmyra, DA_Codex_SV_TheVaelShar)
- Core fields: EntryID (FName, unique), Category (EVCodexCategory), Title (FText), Content (FText, 100–300 words), UnlockCondition (FName — quest flag name OR CompanionID), bIsSecret (bool, false = silhouette until unlocked, true = hidden until unlocked)
- Patch H display fields: EntryThumbnail, CategoryHeaderArt (per-entry override — null = use category default), LockedThumbnail, UnlockParticleSystem (UNiagaraSystem* — not legacy UParticleSystem)
- Seraphveil category has 4 progressive unlock levels — each level is a separate entry with progressively deeper UnlockCondition flag
- bIsSecret=true used for True Ending Seraphveil Level 4 reveals (existence would be a spoiler)

#### UVCodexManager (UGameInstanceSubsystem)
- Designer-assigned `TArray<TObjectPtr<UVCodexData>> CodexDataAssets` and `TArray<TObjectPtr<UVCodexCategoryData>> CategoryDataAssets` in BP_VCodexManager class defaults
- Internal state: `EntryMap TMap<FName, TObjectPtr<UVCodexData>>`, `CategoryMap TMap<uint8, TObjectPtr<UVCodexCategoryData>>`, `ConditionToEntriesMap TMap<FName, TArray<FName>>` (reverse index for O(1) flag→entries lookup), `UnlockedEntries TSet<FName>`
- Initialize() binds to VQuestManager::OnDecisionFlagChanged (HandleFlagChanged) AND VCompanionManager::OnCompanionRecruited (HandleCompanionRecruited); builds all three maps from data arrays; logs warnings for null/duplicate/condition-less entries
- HandleFlagChanged(): only acts when NewValue != 0; flag-cleared (0) never re-locks entries; uses ConditionToEntriesMap for O(1) lookup
- HandleCompanionRecruited(): reuses same ConditionToEntriesMap — companion IDs are indexed alongside flag names at Initialize(); no separate handling needed
- GetEntriesByCategory(): includes non-secret locked entries (shown as silhouettes) but excludes secret locked entries; sorted alphabetically by Title
- SearchEntries(): case-insensitive; checks Title and Content; excludes locked entries (both secret and non-secret); sorted by category then title
- GetCategoryTotalCount(): reads UVCodexCategoryData::TotalEntriesInCategory — never computed at runtime from registered entries
- Delegate: `FVOnCodexEntryUnlocked(FName UnlockedEntryID)` → `OnEntryUnlocked` (VCodexWidget binds this while open)
- Save: `SaveToSaveGame(UVValdruunSaveGame*)` copies TSet→TArray into SaveGame->CodexData.UnlockedEntryIDs; `LoadFromSaveGame(const UVValdruunSaveGame*)` restores TSet without re-firing OnEntryUnlocked

#### UVCodexWidget (Abstract UUserWidget)
- Three-panel layout: [Left] 9 category tabs, [Center] scrollable entry list, [Right] detail view
- Category tabs show CategoryIcon + CategoryName + "X/Y" progress counter with CategoryColor accent
- Entry list: unlocked entries = full color + title; locked non-secret = LockedThumbnail + "???"; secret locked = not shown
- Detail view: unlocked = full EntryThumbnail + Title + Content; locked = LockedThumbnail + "???" title + empty content
- Search mode: keyword ≥ 2 chars → cross-category results override center list; category tabs remain visible but don't filter; cleared keyword exits search mode
- NativeConstruct caches VCodexManager + binds HandleEntryUnlocked via AddDynamic; NativeDestruct unbinds via RemoveDynamic
- `GetCurrentEntryList()` — returns SearchEntries() in search mode, GetEntriesByCategory(ActiveCategory) otherwise
- `GetDetailHeaderArt(Entry)` — per-entry CategoryHeaderArt override first, falls back to category's CategoryHeaderArt
- BlueprintImplementableEvents: OnCodexOpened, OnCodexClosed, OnCategoryChanged(Category, CatData, UnlockedCount, TotalCount), OnEntrySelected(Entry, HeaderArt), OnLockedEntrySelected(Entry), OnDetailViewCleared, OnSearchModeEntered(Keyword, ResultCount), OnSearchModeExited, OnNewEntryUnlockedWhileOpen(NewlyUnlockedEntry)

#### Save data
- `FVCodexSaveData` struct added to VValdruunSaveGame.h (before UVValdruunSaveGame class): `TArray<FName> UnlockedEntryIDs`
- `FVCodexSaveData CodexData` field added to UVValdruunSaveGame (Phase 24 section)

IMPORTANT — Unlock architecture: zero coupling to VQuestManager or VCompanionManager at unlock time. Those systems fire their existing delegates; VCodexManager responds automatically. Adding new unlock conditions requires only setting UnlockCondition on the data asset — no code changes.

IMPORTANT — CompanionID unlock: companion lore entries set their UnlockCondition to the CompanionID FName (e.g. "Keth"). These are indexed in ConditionToEntriesMap alongside quest flag names. HandleCompanionRecruited() and HandleFlagChanged() both look up the same map — no separate code path.

IMPORTANT — Blueprint setup: Create BP_VCodexManager (child of UVCodexManager), assign all DA_Codex_* DataAssets and all 9 DA_CodexCat_* DataAssets. Create BP_VCodexWidget (child of Abstract UVCodexWidget). CodexWidgetZOrder = 11. Call VSaveManager::SaveToSaveGame/LoadFromSaveGame via CodexManager's Save/Load functions.

### Phase 25 — Spawn System

**New files:** `Source/Valdruun/Spawning/VSpawnData.h`, `VEncounterData.h`, `VSpawnVolume.h/.cpp`, `VSpawnManager.h/.cpp`, `VEncounterManager.h/.cpp`
**Modified files:** `VTypes.h` (EVRespawnCondition, EVArenaType, EVTimeOfDayMask enums), `VGameConstants.h` (spawn system constants block)

**VTypes.h additions:**
- `EVRespawnCondition` (Never, OnChapterTransition, OnPlayerDistance) — GDD rule: no continuous respawn; OnChapterTransition is the safe default
- `EVArenaType` (Outdoor, Dungeon, City, BossChamber) — tells battle system which background/camera profile to activate
- `EVTimeOfDayMask` (UENUM Bitflags — Dawn=0, Day=1, Dusk=2, Night=3 as bit indices) — OR together for multi-zone spawning; bit index matches EVTimeZone ordinal for direct conversion in CanSpawnNow()

**VGameConstants.h additions (Phase 25 block):**
- `SpawnContactRadius` (80.0f cm) — enemy capsule trigger radius for protagonist contact
- `SpawnPlayerExitRadius` (5000.0f cm) — distance before OnPlayerDistance respawn
- `SpawnMaxPlacementAttempts` (10) — max random point attempts before giving up
- `NightEncounterAmbushBonus` (0.25f) — added to BaseAmbushChance during Night time zone
- `EncounterTransitionDelay` (0.5f s) — pause before combat starts (for transition VFX)
- `SpawnTimeMaskAll` (0x0F) — all four time zone bits set, used as VSpawnVolume default

#### UVSpawnData (UDataAsset)
- Asset naming: `DA_Spawn_<ZoneID>_<EnemyName>`
- Fields: SpawnDataID (FName), EnemyDataRef (UVEnemyData*), SpawnClass (TSubclassOf<AVEnemyCharacter>), SpawnWeight (float, >0), MinGroupSize/MaxGroupSize (int32), RequiredChapter (int32, 1–10)
- SpawnWeight uses probability weighting: higher weight = more likely; SelectEnemyDataByWeight() sums weights and rolls a random float
- RequiredChapter gates entries by chapter — VSpawnVolume filters them during selection

#### FVEnemyGroup + UVEncounterData (UDataAsset)
- `FVEnemyGroup` USTRUCT: SpawnDataRef (UVSpawnData*), GroupSize (1–5), StartingRow (EVBattleRow)
- Asset naming: `DA_Encounter_<ZoneID>_<DescriptiveName>`
- Fields: EncounterID (FName), EnemyGroups (TArray<FVEnemyGroup>), StartingRows (TMap<FName, EVBattleRow> — per-EnemyID row override fallback), ArenaType (EVArenaType), MusicOverride (USoundBase*), BaseAmbushChance (0–1), bIsBossEncounter (bool), CompletionFlagName/Value (set on victory)
- StartingRows is a secondary lookup: battle manager checks this map first, then falls back to FVEnemyGroup::StartingRow

#### AVSpawnVolume (AActor)
- UBoxComponent root defines spawn zone bounds; sized by designer in editor
- Key UPROPERTYs: SpawnDataList (TArray<UVSpawnData*>), EncounterData (UVEncounterData*), MaxActiveEnemies, RespawnCondition, bIsBossZone, BossDefeatFlagID, NullriftThreshold, TimeOfDayMask (int32 bitmask), ZoneID
- `TimeOfDayMask` — int32 with meta=(Bitmask, BitmaskEnum="EVTimeOfDayMask"); default 0x0F (all zones); converted using `(TimeOfDayMask & (1 << static_cast<int32>(EVTimeZone)))` in IsTimeOfDayAllowed()
- `SpawnEnemies()` — guards: bPermanentlyDefeated, CanSpawnNow(), empty SpawnDataList; calls SelectEnemyDataByWeight() then GetRandomSpawnPoint(); uses SpawnActor<AVEnemyCharacter>(SpawnClass); sets EnemyDataAsset + calls InitializeFromData() after spawn; binds OnDestroyed → HandleEnemyDestroyed and capsule OnComponentBeginOverlap → HandleEnemyContact per enemy
- `DespawnAll()` — calls Destroy() on active enemies WITHOUT triggering Die() (no XP/gold on chapter despawn — intentional per GDD)
- `SelectEnemyDataByWeight()` — filters by RequiredChapter and null refs; sums eligible weights; rolls float in [0, totalWeight); iterates accumulating weight until roll exceeded
- `IsTimeOfDayAllowed()` — fail-open if VTimeSubsystem absent; bit index = static_cast<int32>(EVTimeZone) matches EVTimeOfDayMask ordinals
- `IsNullriftConditionMet()` — skipped if ZoneID=None or threshold=0; fail-open if VLeyLineSubsystem absent
- `HandleEnemyDestroyed(AActor*)` — removes from ActiveEnemies; if bIsBossZone and count==0, calls MarkPermanentlyDefeated()
- `HandleEnemyContact(...)` — filters for Cast<AVProtagonist>; validates EncounterData; calls VEncounterManager::InitiateEncounter(EncounterData, capsule location)
- `MarkPermanentlyDefeated()` — sets bPermanentlyDefeated=true; optionally sets BossDefeatFlagID via VQuestManager::SetFlag; fires OnVolumeCleared BlueprintImplementableEvent
- BeginPlay registers with VSpawnManager; EndPlay calls DespawnAll() then unregisters

#### UVSpawnManager (UGameInstanceSubsystem)
- Delegate: `FVOnSpawnVolumeCleared(AVSpawnVolume*)` → OnSpawnVolumeCleared
- Initialize(): binds to VGameFlowManager::OnChapterTransition (HandleChapterTransition) and OnFlowStateChanged (HandleFlowStateChanged)
- Deinitialize(): unbinds delegates, clears RegisteredVolumes
- `RegisterVolume(AVSpawnVolume*)` — adds to TArray<TWeakObjectPtr>; duplicate-safe; called from volume BeginPlay
- `UnregisterVolume(AVSpawnVolume*)` — removes by pointer + prunes stale entries; called from volume EndPlay
- `PruneStaleVolumes()` — called before every public iterator to remove garbage-collected refs
- `SpawnAllEligibleVolumes()` — skips volumes with active enemies; calls CanSpawnNow() as pre-check; calls SpawnEnemies() on eligible ones
- `DespawnAllVolumes()` — calls DespawnAll() on all registered volumes; called before combat and chapter transitions
- `TriggerChapterTransitionRespawn()` — only processes RespawnCondition=OnChapterTransition volumes; explicitly skips boss zones (bIsBossZone=true) with a warning even if their condition says OnChapterTransition
- `TriggerPlayerDistanceRespawn(FVector)` — checks DistSquared >= SpawnPlayerExitRadius² before repopulating; only fires for OnPlayerDistance volumes with no active enemies
- `HandleFlowStateChanged()` — calls DespawnAllVolumes() when entering Combat or ChapterTransition state
- `HandleChapterTransition()` — calls DespawnAllVolumes() then TriggerChapterTransitionRespawn()

#### UVEncounterManager (UGameInstanceSubsystem)
- Delegates: `FVOnEncounterInitiated(UVEncounterData*, FVector, float)` → OnEncounterInitiated; `FVOnEncounterComplete(FName, bool)` → OnEncounterComplete
- Initialize(): caches VTimeSubsystem, VQuestManager, VGameFlowManager (all subsystems — fail-open if absent, just log warnings)
- Deinitialize(): if bTimePaused, calls ResumeTime(); clears all cached state
- `InitiateEncounter(UVEncounterData*, FVector)` — guards: bEncounterPending (duplicate-safe), null data, empty EnemyGroups; calculates GetEffectiveAmbushChance(); calls VTimeSubsystem::PauseTime(); sets bEncounterPending=true; broadcasts OnEncounterInitiated
- `NotifyEncounterComplete(bool)` — called by battle manager Blueprint when combat ends; resumes time (if paused); sets CompletionFlagName via VQuestManager (on victory only); clears state before broadcast; broadcasts OnEncounterComplete(EncounterID, bPlayerWon)
- `GetEffectiveAmbushChance(UVEncounterData*)` — BaseAmbushChance + NightEncounterAmbushBonus(0.25) if EVTimeZone::Night; clamped [0,1]
- Boss encounters: bIsBossEncounter=true logs to OnEncounterInitiated receiver; battle manager Blueprint handles VCameraManager::NotifyBossEncounterStarted() and VAudioManager music because VCameraManager is APlayerCameraManager (not a subsystem — C++ cannot hold a ref cleanly)
- `bTimePaused` flag ensures ResumeTime() is only called once per encounter, even if Deinitialize() fires before combat ends

IMPORTANT — No continuous respawn: GDD rule strictly enforced. SpawnEnemies() is called at level load, on chapter transition, and on player distance exit only. Combat die events do NOT trigger respawn — only chapter transitions do (for OnChapterTransition volumes).

IMPORTANT — Enemy initialization: SpawnActor<> spawns the actor then AVSpawnVolume immediately sets EnemyDataAsset and calls InitializeFromData() again to override the Blueprint default. The second call is necessary because the SpawnClass Blueprint may have a different EnemyDataAsset set as its default. Volume-driven spawning always wins.

IMPORTANT — Boss zones: bIsBossZone=true is checked in TriggerChapterTransitionRespawn() and MarkPermanentlyDefeated(). Boss zones with wrong RespawnCondition (not Never) get a warning log and are skipped anyway.

IMPORTANT — Blueprint setup: No BP subclass required for VSpawnManager or VEncounterManager. For VSpawnVolume, subclass only if custom spawn VFX (OnSpawnEnemiesStarted/Complete) is needed. Battle manager Blueprint must bind to OnEncounterInitiated and call NotifyEncounterComplete(). Call SpawnAllEligibleVolumes() from a level Blueprint or VGameFlowManager after all actors BeginPlay.

### Phase 26 — NPC System + Patch I (NPC Portrait Display Data)

**New files:** `Source/Valdruun/NPC/VNPCData.h`, `VNPCSchedule.h`, `VNPCCharacter.h/.cpp`, `VNPCManager.h/.cpp`, `VShopkeeperComponent.h/.cpp`, `VGuildContactComponent.h/.cpp`, `VTravelingMerchant.h/.cpp`, `VNPCDisplayData.h` (Patch I), `VGenericPortraitLibrary.h` (Patch I)

**VTypes.h additions (Phase 26):**
- `EVNPCType` (10 values): Generic/Shopkeeper/GuildContact/QuestGiver/Innkeeper/Blacksmith/Alchemist/Runesoul/TravelingMerchant/KeyNPC
- `EVShopTier` (5 values): Iron/Bronze/Silver/Gold/Resonant

**VGameConstants.h additions (Phase 26):** `ShopBuyBackRate` (0.50f), `GenericPortraitPoolMaxPerRace` (8), `GuildContactCityCount` (9), `TotalCityCount` (9)
NOTE: `FettlewickPricePremium` (1.20f) already existed in the Economy section — not re-added.

#### UVNPCSchedule (UDataAsset — VNPCSchedule.h)
- `FVScheduleSlot` USTRUCT: TimeZone (EVTimeZone), LocationTag (FName — actor tag of the target location actor), bIndoors (bool)
- `UVNPCSchedule`: TimeSlots TArray<FVScheduleSlot>; inline `GetSlotForZone(EVTimeZone)` returns first matching slot or nullptr; inline `IsIndoorsDuringZone(EVTimeZone)` checks matched slot's bIndoors

#### UVNPCData (UDataAsset — VNPCData.h)
- Asset naming: `DA_NPC_<NPCID>` (e.g. DA_NPC_Fettlewick, DA_NPC_GuildContact_Mirova)
- Identity: NPCID (FName), DisplayName (FText), DesignerNote (FString — editor only), NPCType (EVNPCType), Race (EVRaceType)
- Availability: HomeCity (FName — use VKingdomIDs city name constants), RequiredChapter (int32, 0–10), RequiredStanding (int32 0–5 mapping to VCityStanding tiers)
- Dialogue: DialogueData (UVDialogueData*), LowStandingDialogue (UVDialogueData* — used when RequiredStanding not met but NPC not hidden)
- Schedule: Schedule (UVNPCSchedule* — null = NPC stays fixed at placed position)

#### UVNPCDisplayData (UDataAsset — VNPCDisplayData.h — Patch I)
- Asset naming: `DA_NPCDisplay_<NPCID>` (named NPCs only; generic NPCs use VGenericPortraitLibrary)
- Fields: NPCID (FName), DisplayName (FText), bUseGenericPortrait (bool — true routes to generic library instead)
- PortraitTextures TMap<FName, UTexture2D*> (expression keys matching VSpeakerDisplayData: "neutral"/"happy"/"sad"/etc.)
- PortraitFrameStyle (EVPortraitStyle — matches NPC's race for tinted frame), VoiceID (FName)
- `GetPortraitTexture(ExpressionKey)` — falls back to "neutral" key; logs warning if "neutral" also missing

#### UVGenericPortraitLibrary (UDataAsset — VGenericPortraitLibrary.h — Patch I)
- Asset naming: `DA_GenericPortraitLibrary` (single shared asset, assigned in BP_VNPCManager)
- `PortraitsByRace TMap<uint8, TArray<UTexture2D*>>` — keyed by EVRaceType cast to uint8; up to 8 portraits per race (GenericPortraitPoolMaxPerRace)
- FallbackPortrait (UTexture2D*) — used in development before all portraits are assigned
- `PickPortraitForNPC(FName NPCID, EVRaceType Race)` — deterministic: `GetTypeHash(NPCID) % Pool.Num()`; same NPC always gets same face across sessions; returns FallbackPortrait if pool empty

#### AVNPCCharacter (ACharacter subclass — VNPCCharacter.h/.cpp)
- ACharacter (not AActor) — gets capsule, mesh, CharacterMovementComponent for future NavMesh pathing
- UPROPERTY: NPCDataAsset (UVNPCData*), NPCDisplayData (UVNPCDisplayData*)
- `BeginPlay`: calls InitializeFromData(NPCDataAsset); binds HandleTimezoneChanged to VTimeSubsystem::OnTimezoneChanged if Schedule assigned
- `EndPlay`: unregisters from VNPCManager, unbinds time delegate
- `InitializeFromData(UVNPCData*)` — 6 steps: validate → cache DisplayName/NPCID/NPCType → register with VNPCManager → set initial visibility based on IsAvailableInCurrentChapter() → call UpdateScheduledLocation(CurrentTimezone) → fire OnNPCInitialized BlueprintImplementableEvent
- `Interact(AActor*)` — selects DialogueData vs LowStandingDialogue based on `NPCType==KeyNPC || HasRequiredStanding()`; calls VDialogueManager::StartDialogue()
- `GetInteractPromptText_Implementation` — returns `FText::Format("Talk to {0}", DisplayName)`
- `CanInteract_Implementation` — requires: bInitialized, !VDialogueManager::IsDialogueActive(), IsAvailableInCurrentChapter(), !IsHidden()
- `UpdateScheduledLocation_Implementation` — Night + Generic type → SetActorHiddenInGame(true); else unhide and fire OnScheduledLocationChanged(LocationTag, bIndoors) BlueprintImplementableEvent; Blueprint handles AI MoveToActor and animation
- `IsAvailableInCurrentChapter()` — reads VGameFlowManager::GetCurrentChapter(); checks RequiredChapter threshold (current >= required)
- `HasRequiredStanding()` — KeyNPC always returns true; 0 required or Exiled (0) also true (Exiled NPCs become unavailable via IsAvailableInCurrentChapter before reaching this); else reads VCityStanding::GetStanding(HomeCity)
- BlueprintNativeEvent: UpdateScheduledLocation(EVTimeZone); C++ impl handles visibility, Blueprint impl handles movement
- BlueprintImplementableEvents: OnScheduledLocationChanged(LocationTag, bIndoors), OnNPCInitialized(UVNPCData*)

#### UVShopkeeperComponent (UActorComponent — VShopkeeperComponent.h/.cpp)
- Delegates: `FVOnItemSold(FName ItemID, int32 Quantity)` → OnItemSold; `FVOnItemBoughtBack(FName ItemID, int32 Quantity, int32 GoldReceived)` → OnItemBoughtBack
- Key UPROPERTYs: StandardInventoryIDs (TArray<FName>), SecretStockIDs (TArray<FName>), ShopTier (EVShopTier), ShopCity (FName), bShopOpen (bool default true)
- `BeginPlay`: caches VCityStanding; copies ShopCity from owner NPC's NPCDataAsset->HomeCity if ShopCity not explicitly set in editor
- `SellToPlayer(ItemID, Qty, PlayerInv)` — validates → bShopOpen check → GetFilteredInventory check → BaseValue=0(Phase48TODO) → CalculateSellPrice (-1=Exiled blocked) → HasGold → SpendGold+AddItem → OnItemSold
- `BuyFromPlayer(ItemID, Qty, PlayerInv)` — HasItem → BaseValue=0(Phase48TODO) → CalculateBuyBackPrice → RemoveItem → AddGold → OnItemBoughtBack
- `CalculateSellPrice(ItemID, BaseValue)` — reads VCityStanding::GetShopPriceMultiplier(); -1.0 multiplier → return -1 sentinel; else FMath::RoundToInt(BaseValue × Multiplier)
- `CalculateBuyBackPrice(BaseValue)` — always 50% regardless of standing (GDD § 8.2); `FMath::RoundToInt(BaseValue × ShopBuyBackRate)`
- `GetFilteredInventory(ShopCity)` — Exiled → empty TArray; Revered → Standard + Secret appended; else Standard only
- `RefreshStock()` — no-op until Phase 27 loot rotation; logs Verbose
- Phase 48 TODO comments on both BaseValue=0 placeholders — real lookup will be `ItemRegistry->GetItemData(ItemID)->BaseGoldValue`

#### UVGuildContactComponent (UActorComponent — VGuildContactComponent.h/.cpp)
- Key UPROPERTYs: ContactCity (FName), AvailableCommissions (TArray<TObjectPtr<UVQuestData>>)
- `BeginPlay`: caches VGuildPost; copies ContactCity from owner NPC's NPCDataAsset->HomeCity if not set
- `OpenGuildBoard(Interactor)` — checks VCityStanding::IsExiled(ContactCity) → fires OnGuildBoardRefused; else converts TObjectPtr array to raw TArray<UVQuestData*>, calls VGuildPost::SetAvailableCommissions(RawCommissions), fires OnGuildBoardOpened BlueprintImplementableEvent
- `RefreshCommissions(NewCommissions)` — replaces AvailableCommissions; level design calls this to change commissions per chapter
- `GetPlayerRankDisplayName()` — switch on VGuildPost::GetUnveiledRank(): 0=Outsider, 1=Iron, 2=Bronze, 3=Silver, 4=Gold, 5=Black Mark (GDD § 8.1)
- BlueprintImplementableEvents: OnGuildBoardOpened (Blueprint opens VGuildPostWidget), OnGuildBoardRefused (Blueprint shows dialogue)

#### UVNPCManager (UGameInstanceSubsystem — VNPCManager.h/.cpp)
- UPROPERTY(EditDefaultsOnly): GenericPortraitLibrary (TObjectPtr<UVGenericPortraitLibrary>) — assigned in BP_VNPCManager class defaults
- `Initialize()`: binds HandleChapterTransition to VGameFlowManager::OnChapterTransition
- `Deinitialize()`: unbinds, clears RegisteredNPCs
- `RegisterNPC(AVNPCCharacter*)` — validates NPCID; duplicate guard: same actor → Verbose log skip; different actor same ID (level re-streamed) → replace entry
- `UnregisterNPC(AVNPCCharacter*)` — removes by NPCID
- `GetNPCsInCity(FName)` — calls PruneStaleNPCs(), iterates registry checking GetHomeCity()
- `GetNPCByID(FName)` — returns nullptr + removes stale entry if actor was GC'd
- `IsNPCAvailableNow(NPC)` — delegates to NPC->IsAvailableInCurrentChapter()
- `GetRegisteredNPCCount()` — prunes then returns Num()
- `GetGenericPortraitLibrary()` — inline getter for GenericPortraitLibrary
- Delegate: `FVOnNPCAvailabilityChanged(FName NPCID)` → OnNPCAvailabilityChanged
- `PruneStaleNPCs()` — const with const_cast pattern: collects stale keys, then `const_cast<UVNPCManager*>(this)->RegisteredNPCs.Remove(Key)`
- `UpdateNPCChapterAvailability(int32)` — shows available NPCs, hides unavailable; only touches visibility if needed; broadcasts OnNPCAvailabilityChanged
- `HandleChapterTransition(int32, FName)` — calls UpdateNPCChapterAvailability(NewChapter)
- Registry: `TMap<FName, TWeakObjectPtr<AVNPCCharacter>> RegisteredNPCs` — TWeakObjectPtr prevents GC issues when actors are destroyed

#### AVTravelingMerchant (AVNPCCharacter subclass — VTravelingMerchant.h/.cpp)
- Represents Fettlewick the traveling merchant — one actor placed per city level (9 actors total)
- Key UPROPERTYs: ChapterCitySchedule (TMap<int32, FName> — chapter index → city name), FettlewickInventoryIDs (TArray<FName>), ShopkeeperComp (TObjectPtr<UVShopkeeperComponent>)
- Chapter→City schedule (GDD): Ch0=none, Ch1=Firstaria, Ch2=Traderna, Ch3=Irongate, Ch4=Dawnmere, Ch5=Cloudfall, Ch6=Scorchwall, Ch7=Duskfall, Finale(8)=Fraterna
- `BeginPlay`: Super::BeginPlay() → binds HandleChapterTransition to VGameFlowManager → GetCityForChapter(current) → copies FettlewickInventoryIDs to ShopkeeperComp->StandardInventoryIDs
- `CanInteract_Implementation` — calls Super (base NPC checks: chapter, hidden, dialogue active) → checks !CurrentCityThisChapter.IsNone() → checks `GetHomeCity() == CurrentCityThisChapter`; each city actor has its own HomeCity matching the level; only the correct city's actor passes
- `GetInteractPromptText_Implementation` — returns `"Browse Fettlewick's Wares"` (not the generic Talk prompt)
- `GetCityForChapter(int32)` — TMap lookup; returns NAME_None if Fettlewick isn't present that chapter
- `IsInCity(FName)`, `IsActiveThisChapter()` — public query helpers
- `HandleChapterTransition(int32, FName)` — saves PreviousCity; updates CurrentCityThisChapter; fires OnFettlewickDeparted(PreviousCity) if left; fires OnFettlewickArrived(CurrentCityThisChapter) if present; calls ShopkeeperComp->RefreshStock()
- BlueprintImplementableEvents: OnFettlewickArrived(CityID), OnFettlewickDeparted(CityID)

IMPORTANT — Night visibility: Generic-type NPCs are hidden at Night via UpdateScheduledLocation_Implementation. Named NPCs (Shopkeeper, GuildContact, KeyNPC, etc.) have an indoor Night schedule slot — they move indoors but remain visible and interactable.

IMPORTANT — KeyNPC standing bypass: HasRequiredStanding() returns true immediately for EVNPCType::KeyNPC. Story-critical NPCs must always be accessible regardless of city reputation. Set NPCType=KeyNPC in the data asset for quest-gating characters.

IMPORTANT — Fettlewick multi-actor pattern: 9 AVTravelingMerchant actors placed (one per city level). All share the same ChapterCitySchedule. Only the actor whose HomeCity matches CurrentCityThisChapter passes CanInteract_Implementation. Others are present in their level but are hidden by the base NPC availability system.

IMPORTANT — No save data: NPC system has no save data. Schedule state (current city, visibility) is fully reconstructed from VGameFlowManager chapter and VTimeSubsystem zone on BeginPlay. VNPCManager registry is session-only (TWeakObjectPtr, not persisted).

IMPORTANT — Phase 48 DataTable TODO: Both VShopkeeperComponent::SellToPlayer and BuyFromPlayer use `const int32 BaseValue = 0` as a placeholder. Phase 48 will replace this with DataTable lookup via DT_Items. All price logic is correct — only the base value source needs updating.

IMPORTANT — Blueprint setup: Create BP_VNPCManager (child of UVNPCManager), assign DA_GenericPortraitLibrary. Create BP_VNPCCharacter (child of AVNPCCharacter) — implement OnScheduledLocationChanged to call AI MoveToActor, implement OnNPCInitialized to set mesh/animation. ShopkeeperComp and GuildContactComponent are added in the Blueprint subclass and must be assigned to ShopkeeperComp UPROPERTY reference in BeginPlay. Fettlewick: Create BP_Fettlewick (child of AVTravelingMerchant), fill ChapterCitySchedule TMap, assign ShopkeeperComp reference, implement OnFettlewickArrived/Departed for arrival VFX.

### Phase 27 — Loot System

**New files:** `Source/Valdruun/Items/VLootTable.h`, `VLootManager.h/.cpp`, `VLootPickupActor.h/.cpp`, `Source/Valdruun/UI/VLootResultWidget.h/.cpp`

**Modified files:** `Source/Valdruun/AI/VEnemyData.h` (LootTable field added), `VGameConstants.h` (Phase 27 constants block)

**VTypes.h additions:** None — FVLootEntry and FVLootResult are defined inside VLootTable.h and VLootManager.h respectively.

**VGameConstants.h additions (Phase 27):** `LootPickupAutoCollectSeconds` (1.5f), `LootResultWidgetZOrder` (18), `LootEasyDropBonus` (0.10f)

#### VEnemyData.h modification (Phase 27)
- `TObjectPtr<UVLootTable> LootTable` UPROPERTY added to UVEnemyData (Rewards category)
- Forward declaration `class UVLootTable` added at top of file
- Null LootTable = enemy drops base GoldReward only, no item drops, no Unveiled Marks

#### UVLootTable (UDataAsset — VLootTable.h)
- Asset naming: `DA_Loot_<EnemyID>` (e.g. DA_Loot_Nullspawn, DA_Loot_Archon_Valdris)
- `FVLootEntry` USTRUCT: ItemID (FName), DropChance (0.0–1.0), MinQuantity, MaxQuantity, RequiredChapter (0–10)
- Two arrays on UVLootTable: GuaranteedDrops (always drop if chapter met), ChanceDrops (each rolled independently)
- GuaranteedDrops: boss-unique items, key items, narrative drops (Kael's Ember, Resonance Discs)
- ChanceDrops: standard consumables, materials, occasional equipment
- Gold not in entries: BonusGoldMin/BonusGoldMax add on top of UVEnemyData::GoldReward for elite encounters
- UnveiledMarksChance/Min/Max: independent roll for guild currency; 0.0 = never (normal enemies)

#### UVLootManager (UGameInstanceSubsystem — VLootManager.h/.cpp)
- Central entry point: `NotifyEnemyDefeated(UVEnemyData*, FVector DeathLocation, UVInventoryComponent*)` — battle manager Blueprint calls this per enemy defeat
- `RollLootTable(LootTable, OutResult)` — rolls guaranteed drops (chapter-gated), then each chance drop independently; merges duplicate ItemIDs via FindOrAdd; applies GetDifficultyDropBonus()
- `RollGold(EnemyData, LootTable)` — base GoldReward + RandRange(BonusGoldMin, BonusGoldMax); clamped ≥ 0
- `RollUnveiledMarks(LootTable)` — independent chance roll; returns 0 if no table or chance = 0
- `GetDifficultyDropBonus()` — returns 0.10f for WovenPath, 0.0f for all other difficulties
- `GetCurrentChapter()` — reads VGameFlowManager; fails open (returns 10) if missing
- `SpawnPickupActor(Location, Result)` — spawns LootPickupActorClass at DeathLocation; no-op if class null
- Delegate: `FVOnLootGranted(const FVLootResult&)` → OnLootGranted; fires after every enemy's loot is granted
- Battle accumulator: `TArray<FVLootResult> PendingBattleLoot` — appended per enemy; GetBattleLootSummary(), GetBattleTotalGold(), GetBattleTotalUnveiledMarks(); cleared by ClearBattleLoot()
- `LootPickupActorClass TSubclassOf<AVLootPickupActor>` — assigned in BP_VLootManager class defaults
- `FVLootResult` USTRUCT: EnemyID, DroppedItems TMap<FName,int32>, GoldDropped, UnveiledMarksDropped

#### AVLootPickupActor (AActor — VLootPickupActor.h/.cpp)
- Spawned at enemy death position; PURE visual — loot is already in inventory before it spawns
- `InitializeFromLootResult(FVLootResult)` — stores result, fires OnPickupInitialized Blueprint event, starts FTimerHandle countdown (LootPickupAutoCollectSeconds = 1.5s)
- `HandleAutoCollectTimer()` — fires OnPickupVisualComplete BlueprintImplementableEvent; Blueprint plays fly-to-HUD animation then calls Destroy()
- No tick — entirely timer-driven; timer cleared in EndPlay to prevent stale callbacks
- Blueprint queries: HasItemDrops() (true if DroppedItems.Num() > 0), HasUnveiledMarks() (true if UnveiledMarksDropped > 0)
- Orb color guidance (Blueprint implements): gold-only = dim gold (#B8860B); items present = bright gold (#FFD700); Unveiled Marks = add teal accent (#2FBFAF)
- BlueprintImplementableEvents: OnPickupInitialized(FVLootResult), OnPickupVisualComplete

#### UVLootResultWidget (Abstract UUserWidget — UI/VLootResultWidget.h/.cpp)
- Reward screen shown post-combat; Z-order 18 (above HUD, below achievements)
- Two population modes controlled by bIncrementalMode (EditAnywhere, default false):
  - Incremental (true): binds OnLootGranted in NativeConstruct; AppendLootEntry() fires per enemy during combat
  - Full-summary (false): call PopulateFromBattleSummary() after all enemies defeated
- `AppendLootEntry(FVLootResult)` — adds to DisplayedResults TArray; updates DisplayTotalGold/DisplayTotalUnveiledMarks running totals; fires OnEntryAppended(Result, TotalGoldSoFar) Blueprint event
- `PopulateFromBattleSummary()` — clears then re-populates from CachedLootManager->GetBattleLootSummary(); fires OnAllEntriesPopulated() at end
- `OnContinuePressed()` — calls CachedLootManager->ClearBattleLoot(); fires OnLootResultDismissed() Blueprint event (Blueprint plays close anim then RemoveFromParent)
- NativeDestruct unbinds OnLootGranted before destruction (prevents stale callbacks)
- Queries: GetDisplayTotalGold(), GetDisplayTotalUnveiledMarks(), GetDisplayedResults(), HasAnyLoot(), HasAnyUnveiledMarks()
- BlueprintImplementableEvents: OnEntryAppended(Result, TotalGoldSoFar), OnAllEntriesPopulated, OnLootResultDismissed

IMPORTANT — Loot already granted: AVLootPickupActor grants nothing. VLootManager grants items+gold+marks to VInventoryComponent BEFORE spawning the actor. Destroying the pickup early (level transition, etc.) has no gameplay consequence.

IMPORTANT — Chapter gating: RequiredChapter on FVLootEntry is checked by RollLootTable(). Entries with RequiredChapter > GetCurrentChapter() are silently skipped. This allows adding Chapter 5 upgrade materials to a table used by enemies that appear in all chapters.

IMPORTANT — Unveiled Marks only from tables: VInventoryComponent::AddUnveiledMarks() is ONLY called by VLootManager for loot drops. Guild commissions call it via VGuildPost::NotifyCommissionCompleted(). Normal enemy gold rewards use VInventoryComponent::AddGold().

IMPORTANT — Phase 48 TODO: UVLootTable uses FName ItemIDs that match DT_Items rows. The actual items are not validated in C++ — this validation will happen in Phase 48's DataTable integration. For now, invalid or missing ItemIDs result in AddItem() warnings from VInventoryComponent.

IMPORTANT — Blueprint setup: Create BP_VLootManager (child of UVLootManager), assign BP_LootPickupActor as LootPickupActorClass. Create BP_LootPickupActor (child of AVLootPickupActor) — implement OnPickupInitialized to configure Niagara orb material, implement OnPickupVisualComplete to play fly-to-HUD animation and call Destroy(). Create BP_VLootResultWidget (child of Abstract UVLootResultWidget). Battle manager Blueprint calls NotifyEnemyDefeated() per enemy, then calls GetBattleLootSummary() + PopulateFromBattleSummary() after combat, then creates and AddToViewport(18) the loot widget.

### Phase 28 — Gold and Currency Manager

**New files:** `Source/Valdruun/Economy/VCurrencyManager.h/.cpp`, `Source/Valdruun/Economy/VCurrencyWidget.h/.cpp`

**VGameConstants.h additions (Phase 28):** `CurrencyWidgetZOrder` (12), `GoldMaxBalance` (999999), `UnveiledMarksMaxBalance` (9999)

**VTypes.h additions:** None.

#### UVCurrencyManager (UGameInstanceSubsystem — VCurrencyManager.h/.cpp)
- Façade over VInventoryComponent; delegates all reads and writes to it; does NOT hold a separate copy of gold/marks
- `RegisterInventoryComponent(UVInventoryComponent*)` — called from VProtagonist::BeginPlay(); stores as TWeakObjectPtr; logs current balances on register
- `UnregisterInventoryComponent()` — called from VProtagonist::EndPlay(); clears weak pointer to prevent stale refs
- `AddGold(int32)` / `SpendGold(int32) → bool` / `CanAfford(int32) → bool` / `GetGold() → int32` — full gold API
- `AddUnveiledMarks(int32)` / `SpendUnveiledMarks(int32) → bool` / `GetUnveiledMarks() → int32` — Unveiled Marks API
- SpendGold / SpendUnveiledMarks: check balance first, log warning and return false if insufficient; never allow negative balance
- All Add/Spend operations: snapshot OldAmount before, read NewAmount after, compute Delta = New - Old; broadcast delegates with (NewAmount, Delta)
- `HasInventory(const TCHAR* CallerName)` — internal guard; logs Warning with caller name if no inventory registered
- `NotifySaveManager()` — calls CachedSaveManager->MarkDirty() after every successful transaction (NOT a full save — marks 15-min auto-save as needed)
- Delegates: `FVOnGoldChanged(int32 NewAmount, int32 Delta)` → OnGoldChanged; `FVOnUnveiledMarksChanged(int32 NewAmount, int32 Delta)` → OnUnveiledMarksChanged
- CachedSaveManager (TObjectPtr<UVSaveManager>) cached at Initialize(); fails open with warning if absent
- CachedInventory (TWeakObjectPtr<UVInventoryComponent>) — TWeakObjectPtr prevents dangling ptr if protagonist is destroyed

#### UVCurrencyWidget (Abstract UUserWidget — VCurrencyWidget.h/.cpp)
- Small persistent HUD overlay — top-right corner during exploration, hidden during combat
- `SetCurrencyVisible(bool)` — no-op if state unchanged; sets Visibility = Collapsed (not Hidden, to free layout space); fires OnCurrencyVisibilityChanged(bool) Blueprint event
- NativeConstruct: caches VCurrencyManager, binds HandleGoldChanged + HandleUnveiledMarksChanged via AddDynamic, fires initial OnGoldDisplayUpdated(current, 0) + OnUnveiledMarksDisplayUpdated(current, 0) with Delta=0 (Blueprint skips pulse on Delta 0)
- NativeDestruct: unbinds both delegates via RemoveDynamic
- `GetGoldDisplayText()` → FText via FText::AsNumber (locale-aware thousands separators)
- `GetUnveiledMarksDisplayText()` → FText raw integer
- `ShouldShowUnveiledMarks()` — true if UnveiledMarks > 0 OR GuildPost::GetUnveiledRank() >= 1; hides marks section from Outsider players who haven't encountered the guild
- BlueprintImplementableEvents: OnGoldDisplayUpdated(NewAmount, Delta), OnUnveiledMarksDisplayUpdated(NewAmount, Delta), OnCurrencyVisibilityChanged(bNowVisible)
- HandleGoldChanged / HandleUnveiledMarksChanged are private UFUNCTION() handlers — relay to Blueprint events

IMPORTANT — Source of truth: VInventoryComponent is authoritative for gold and marks. VCurrencyManager is a subsystem façade. VSaveManager's CollectSaveData() still reads from VInventoryComponent directly. VCurrencyManager::NotifySaveManager() only marks dirty to schedule the next auto-save — it does not write save data itself.

IMPORTANT — Existing code compatibility: VLootManager and VShopkeeperComponent call VInventoryComponent->AddGold() / SpendGold() directly. Those calls do NOT fire VCurrencyManager's delegates. Blueprint or C++ that needs the centralized delegate should route gold through VCurrencyManager instead. Phase 59 (Blueprint hookups) will migrate those calls.

IMPORTANT — VProtagonist wiring: VProtagonist::BeginPlay() must call VCurrencyManager::RegisterInventoryComponent(InventoryComponent). VProtagonist::EndPlay() must call UnregisterInventoryComponent(). Without this, all VCurrencyManager calls are no-ops with logged warnings.

IMPORTANT — Combat visibility: VGameFlowManager (or the HUD Blueprint) calls SetCurrencyVisible(false) on combat entry and SetCurrencyVisible(true) on return to exploration. VCurrencyWidget does not automatically detect combat state — it is driven externally.

IMPORTANT — Blueprint setup: Create BP_VCurrencyWidget (child of Abstract UVCurrencyWidget). Implement OnGoldDisplayUpdated: update gold text block, play positive pulse (Delta > 0) or red flash (Delta < 0), skip animation when Delta == 0 (initial load). Implement OnUnveiledMarksDisplayUpdated: update marks text block, teal shimmer when Delta > 0. Add BP_VCurrencyWidget to the exploration HUD at ZOrder CurrencyWidgetZOrder (12). VGameFlowManager calls SetCurrencyVisible on flow state change.

### Phase 29 — Shop Transaction System

**New files:** `Source/Valdruun/Economy/VShopWidget.h/.cpp`, `VShopItemSlotWidget.h/.cpp`, `VTradeWidget.h/.cpp`

**Modified files:** `VGameConstants.h` (Phase 29 constants block)

**VGameConstants.h additions (Phase 29):** `ShopWidgetZOrder` (25), `FettlewickBuyBackRate` (0.75f)

**No VTypes.h changes.** `EVShopMode` and `EVShopFailReason` are defined in VShopWidget.h — both enums are widget-local and used nowhere else.

**No save data additions.** Shop state is fully ephemeral — shops restock from data assets on load.

**No Build.cs changes.**

#### EVShopMode (defined in VShopWidget.h)
- `Buying` — left panel (shop inventory) active
- `Selling` — right panel (player inventory) active

#### EVShopFailReason (defined in VShopWidget.h)
- 6 values: `ShopClosed`, `PlayerExiled`, `CannotAfford`, `ItemNotInStock`, `ItemNotOwned`, `InvalidQuantity`
- Passed to `OnTransactionFailed` BlueprintImplementableEvent so Blueprint shows the correct error message

#### UVShopItemSlotWidget (Abstract UUserWidget)
- One row in either the buy or sell panel; identical widget used for both
- `InitializeSlot(ItemID, Price, bCanAfford, bIsAtMaxStack)` — stores data, fires `OnSlotDataReady` BlueprintImplementableEvent
- `SetSelected(bool)` — no-op if unchanged; fires `OnSelectionChanged`
- `SetNewThisVisit(bool)` — badge state for Fettlewick unique stock; fires `OnNewThisVisitChanged`
- `SetCanAfford(bool)` — updates price text color; fires `OnAffordabilityChanged`
- `NativeOnSlotClicked()` — BlueprintCallable; Blueprint button's OnClicked calls this; broadcasts `OnSlotClicked(ItemID)` delegate; early-outs if `bIsAtMaxStack`
- Visual states Blueprint drives: red price (bCanAfford=false), grey slot (bIsAtMaxStack=true), highlight ring (bIsSelected=true), "NEW" badge (bIsNewThisVisit=true)

#### UVShopWidget (Abstract UUserWidget)
- `OpenShop(ShopComp, PlayerInv)` — caches refs, binds ShopComp and CurrencyMgr delegates, resets to Buying mode, fires `OnShopOpened(ShopInventory, InitialGold)`
- `CloseShop()` — unbinds all delegates, empties slot maps, fires `OnShopClosed`, calls `RemoveFromParent()`
- `SetShopMode(EVShopMode)` — no-op if unchanged; calls `ClearSelection()`, fires `OnShopModeChanged`
- `SelectShopItem(ItemID)` — deselects previous slot widget, selects new one, fires `OnItemSelected(ItemID, Price, bCanAfford)`
- `SelectPlayerItem(ItemID)` — same pattern for sell panel; fires `OnPlayerItemSelected(ItemID, SellPrice, OwnedQty)`
- `ClearSelection()` — deselects both panels; called on mode switch and Cancel
- `ConfirmBuy(ItemID, Qty)` → `ShopComp->SellToPlayer()` → success fires via `HandleItemSold` delegate → `OnPurchaseSucceeded + OnInventoryChanged`; failure dispatches to `OnTransactionFailed(Reason)` using bShopOpen + ExiledPrice + CanAfford checks
- `ConfirmSell(ItemID, Qty)` → validates `HasItem` → `ShopComp->BuyFromPlayer()` → success fires via `HandleItemBoughtBack` → `OnSellSucceeded + OnInventoryChanged`
- `GetBuyPrice(ItemID, BaseValue)` → `ShopComp->CalculateSellPrice()` (standing discounts applied there, returns -1 if Exiled)
- `GetSellPrice(BaseValue)` → `ShopComp->CalculateBuyBackPrice()` (50% standard)
- `CanAffordItem(ItemID, BaseValue, Qty)` → `CurrencyMgr->CanAfford(Price × Qty)`, returns false for -1 price
- `GetShopInventory()` → `ShopComp->GetFilteredInventory(ShopCity)` (empty if Exiled, Standard+Secret if Revered)
- `GetAllPlayerItems()` → `PlayerInv->GetAllItems()` (TMap<FName, int32>) — Blueprint iterates to build sell slots
- `GetPlayerItemCount(ItemID)` → `PlayerInv->GetItemCount(ItemID)`
- `IsShopOpen()` → `ShopComp->bShopOpen`
- `RefreshSlotAffordability()` — private; called from `HandleGoldChanged`; walks all ShopSlots and calls `SetCanAfford(CanAffordItem(...))`
- `ShopSlots` TMap<FName, UVShopItemSlotWidget*> and `PlayerSlots` TMap<FName, UVShopItemSlotWidget*> — keyed by ItemID for O(1) selection updates
- `ShopItemSlotWidgetClass TSubclassOf<>` — UPROPERTY EditDefaultsOnly, set in BP_VShopWidget class defaults

#### UVTradeWidget (Abstract UUserWidget, extends UVShopWidget)
- Fettlewick-specific — open from AVTravelingMerchant Blueprint interaction handler
- `OpenShop()` override — calls Super, then populates `NewThisVisitIDs` from `ShopComp->SecretStockIDs`, fires `OnNewThisVisitStockAvailable(NewItems)` if set is non-empty
- `GetSellPrice(BaseValue)` override — returns `FMath::RoundToInt(BaseValue × FettlewickBuyBackRate)` (75% vs standard 50%)
- `ConfirmSell(ItemID, Qty)` override — validates → calls `ShopComp->BuyFromPlayer()` (pays 50%) → adds bonus `FettlewickPay - StandardPay` via `CurrencyMgr->AddGold()` to reach 75% total; both amounts are 0 until Phase 48
- `IsNewThisVisit(FName)` — checks `NewThisVisitIDs.Contains()`
- `GetNewThisVisitItems()` — returns `NewThisVisitIDs.Array()` for Blueprint
- `GetFettlewickSellPriceText(BaseValue)` — formats as `"{Price} g"` FText
- `NewThisVisitIDs TSet<FName>` — private; populated once per OpenShop call from SecretStockIDs; not persisted

IMPORTANT — Phase 48 TODO: All `const int32 BaseValue = 0` placeholders in ConfirmBuy, ConfirmSell, SelectShopItem, SelectPlayerItem, and RefreshSlotAffordability must be replaced with `DT_Items DataTable row lookup → BaseGoldValue` when Phase 48 is implemented.

IMPORTANT — Sell panel population: `GetAllPlayerItems()` returns the full TMap. Blueprint is responsible for iterating it and creating VShopItemSlotWidget instances. C++ does not create sell-panel slots directly — it only creates slot widgets when Blueprint explicitly calls `CreateWidget<UVShopItemSlotWidget>` and `InitializeSlot()`.

IMPORTANT — Fettlewick bonus double-payment guard: `ConfirmSell()` in VTradeWidget exits early if `BuyFromPlayer()` returns false. The bonus gold is only paid if the standard transaction succeeded — preventing a scenario where the player gets free gold without losing the item.

IMPORTANT — Blueprint setup: Create BP_VShopItemSlotWidget (child of Abstract UVShopItemSlotWidget) — implement `OnSlotDataReady` to bind text blocks, `OnSelectionChanged` for highlight anim, `OnAffordabilityChanged` for price color, `OnNewThisVisitChanged` for badge. Create BP_VShopWidget (child of UVShopWidget), assign `ShopItemSlotWidgetClass = BP_VShopItemSlotWidget`. Create BP_VTradeWidget (child of UVTradeWidget) — implement `OnNewThisVisitStockAvailable` to add badges and a notification dot. Open BP_VShopWidget from shopkeeper NPC interaction; open BP_VTradeWidget from AVTravelingMerchant interaction. Both use `ShopWidgetZOrder` (25) in AddToViewport.

### Phase 30 — Combat Rewards Screen

**New files:** `Source/Valdruun/UI/VXPBarWidget.h/.cpp`, `VCombatRewardsWidget.h/.cpp`

**VGameConstants.h additions (Phase 30):** `CombatRewardsWidgetZOrder` (35), `CombatRewardsGoldCountUpSeconds` (1.5f), `CombatRewardsXPBarFillSeconds` (1.2f), `CombatRewardsSectionStaggerSeconds` (0.3f), `CombatRewardsSkipHoldSeconds` (1.0f)

**No VTypes.h changes.** `EVRewardsSection` and `FVBattleStats` are defined in VCombatRewardsWidget.h — widget-local, not shared across systems.

**No save data additions.** Reward screen state is fully ephemeral.

**No Build.cs changes.**

#### FVCharacterXPData (USTRUCT — defined in VXPBarWidget.h)
- Snapshot of a character's XP state before and after a battle; populated by the battle manager Blueprint
- Fields: CharacterID (FName — VExperienceManager registry key), CharacterDisplayName, PortraitTexture (nullable — null for shadow protagonist), OldLevel, NewLevel, StartNormalizedXP [0,1], EndNormalizedXP [0,1], bIsActive (true = 100% XP active party; false = 50% bench)
- StartNormalizedXP snapshotted BEFORE VExperienceManager grants XP; EndNormalizedXP AFTER

#### FVBattleStats (USTRUCT — defined in VCombatRewardsWidget.h)
- Battle performance counters tracked by the battle manager Blueprint during combat
- Fields: TurnsCompleted, BreaksLanded (Null Shield completions), ChainReactionsTriggered (from VChainReactionSystem::OnChainReactionDetected), BurstPhasesUsed
- VCombatComponent does NOT accumulate these; battle manager Blueprint increments them via delegate bindings

#### EVRewardsSection (UENUM — defined in VCombatRewardsWidget.h)
- 8 values in reveal order: Victory / Items / Gold / UnveiledMarks / XPActive / XPBench / BattleStats / Complete
- Sections with no data are silently skipped (UnveiledMarks if 0 marks; XPBench if no benched companions; XPActive if no active data)

#### UVXPBarWidget (Abstract UUserWidget — VXPBarWidget.h/.cpp)
- Reusable per-character animated XP bar; one instance per character in the rewards screen
- `InitializeForCharacter(FVCharacterXPData)` — snaps bar to StartNormalizedXP, sets fill target, fires OnXPBarDataReady (Blueprint sets portrait, name, level)
- `SkipToEnd()` — fires all pending OnLevelUpThresholdCrossed events then snaps to EndNormalizedXP; called by VCombatRewardsWidget during skip
- NativeTick: `FInterpConstantTo` at 1.0/CombatRewardsXPBarFillSeconds (one full bar width per 1.2s)
- Level-up crossing: when bar reaches 1.0 and LevelUpsSignaled < TotalLevelUps — fires OnLevelUpThresholdCrossed(NewLevel), resets to 0.0, retargets 1.0 (more levels) or EndNormalizedXP (last level)
- Final target reached: fires OnXPBarAnimationComplete — Blueprint calls VCombatRewardsWidget::NotifyXPBarComplete(CharacterID)
- `GetCurrentBarFill()` — Blueprint binds this to UProgressBar Percent each tick (do NOT cache)
- Multiple level-ups: each takes a full CombatRewardsXPBarFillSeconds (1.2s) — consistent rhythmic feel

#### UVCombatRewardsWidget (Abstract UUserWidget — VCombatRewardsWidget.h/.cpp)
- Post-combat rewards screen; AddToViewport at CombatRewardsWidgetZOrder (35)
- `ShowRewardsScreen(FVBattleStats, TArray<FVLootResult>, TArray<FVCharacterXPData>)` — entry point; separates XPData into ActiveXPData/BenchXPData, sums gold/marks totals, resets all state, fires OnRewardsScreenOpened + OnSectionRevealed(Victory) + StartSectionStagger
- Section stagger: NativeTick counts down SectionStaggerCountdown (CombatRewardsSectionStaggerSeconds = 0.3s), calls AdvanceSection on expiry
- Gold count-up: NativeTick lerps DisplayGold from 0 to CachedTotalGold over CombatRewardsGoldCountUpSeconds (1.5s) via alpha interpolation; OnGoldCountUpComplete fires then StartSectionStagger
- XP bar sections: no stagger timer — section advances via NotifyXPBarComplete calls; AreAllActiveXPBarsComplete/AreAllBenchXPBarsComplete guards prevent premature advance
- `CanDismiss()` — requires bAllSectionsComplete AND !VExperienceManager::IsDisplayingLevelUp(); VExperienceManager auto-queues level-ups during combat, player must confirm each
- `NotifySkipHeld(DeltaTime)` / `NotifySkipReleased()` — accumulates SkipHoldProgress; `GetSkipHoldProgress()` [0,1] for Blueprint progress indicator; SkipAllAnimations() fires at CombatRewardsSkipHoldSeconds (1.0s) threshold
- `SkipAllAnimations()` — stops all timers, snaps DisplayGold to CachedTotalGold, marks all XP bar counts as complete, jumps CurrentSection to Complete, fires OnSkipAnimationsTriggered + OnReadyToDismiss
- `TryDismiss()` — no-op if !CanDismiss(); fires OnDismissConfirmed (Blueprint closes screen then RemoveFromParent)
- `XPBarWidgetClass TSubclassOf<UVXPBarWidget>` — UPROPERTY EditDefaultsOnly; set in BP_VCombatRewardsWidget class defaults

IMPORTANT — XP already granted: VExperienceManager grants XP during combat (per VLootManager::NotifyEnemyDefeated). By rewards screen time, XP is already in the characters' stats. FVCharacterXPData.StartNormalizedXP/EndNormalizedXP are cosmetic replay data — the bar animation shows what happened, it doesn't grant XP again.

IMPORTANT — XP bar Blueprint wiring: For each character in OnActiveXPBarsReady/OnBenchXPBarsReady — Blueprint calls CreateWidget, InitializeForCharacter, adds to panel, AND binds OnXPBarAnimationComplete → NotifyXPBarComplete(CharacterID). The C++ rewards widget has no direct reference to the bar widgets — all communication is via NotifyXPBarComplete.

IMPORTANT — Level-up widget interaction: VExperienceManager auto-shows VLevelUpWidget at ZOrder 10 when XP is granted during combat. The rewards screen at ZOrder 35 appears above these. CanDismiss() blocks while IsDisplayingLevelUp() is true, ensuring the player sees each level-up confirmation before the rewards screen closes.

IMPORTANT — Battle stats tracking: VCombatComponent has no counters. Battle manager Blueprint must: bind VCombatComponent::OnTurnBegun (increment TurnsCompleted), bind VBreakSystem delegate (increment BreaksLanded), bind VChainReactionSystem::OnChainReactionDetected (increment ChainReactionsTriggered), bind VBurstSystem delegate (increment BurstPhasesUsed), then pass final counts to ShowRewardsScreen.

IMPORTANT — Blueprint setup: Create BP_VXPBarWidget (child of Abstract UVXPBarWidget) — implement OnXPBarDataReady to set portrait/name/level, OnLevelUpThresholdCrossed to flash level number, OnXPBarAnimationComplete to settle bar and call NotifyXPBarComplete. Create BP_VCombatRewardsWidget (child of Abstract UVCombatRewardsWidget), assign XPBarWidgetClass = BP_VXPBarWidget. Battle manager Blueprint creates widget, calls ShowRewardsScreen, adds to viewport at CombatRewardsWidgetZOrder (35).

### Phase 31 — Character Creation Screen

**New files:**
- `Source/Valdruun/Classes/VClassDisplayData.h/.cpp` — new UDataAsset (display-only, not game logic)
- `Source/Valdruun/UI/VCharacterCreationManager.h/.cpp` — UGameInstanceSubsystem orchestrating the 6-screen flow
- `Source/Valdruun/UI/VCharacterCreationWidget.h/.cpp` — master 6-screen container (Back/Next nav)
- `Source/Valdruun/UI/VRaceSelectWidget.h/.cpp` — screens 1 (race grid) + 2 (half-race confirmation)
- `Source/Valdruun/UI/VClassSelectWidget.h/.cpp` — screen 4 (class grid + Progression Preview panel)
- `Source/Valdruun/UI/VWeaponSelectWidget.h/.cpp` — screen 5 (weapon grid, recommended highlights)
- `Source/Valdruun/UI/VOriginSelectWidget.h/.cpp` — screen 6 (4 origin cards, standing bonuses)
- `Source/Valdruun/UI/VCreationPreviewWidget.h/.cpp` — persistent left-panel shadow protagonist preview

**VGameConstants.h additions (Phase 31):** `CharacterCreationWidgetZOrder` (50), `CharacterCreationNameMaxLength` (24), `CharacterCreationOriginCount` (4)
(Pre-existing reused: `ShadowResolutionFrames`=12, `ShadowResolutionDuration`=0.4f, `SignatureSkillMinLevel`=16, `ForbiddenTechniqueMinLevel`=25, `OriginReputationBonus`=5)

**No VTypes.h changes.** `EVCreationScreen` and `FVCreationDraft` are defined in `VCharacterCreationManager.h`; `FVOriginChoiceData` is defined in `VOriginSelectWidget.h` — all widget-local types.

**No save data additions.** Creation choices flow directly into AVProtagonist and VCityStanding/VQuestManager at FinalizeCreation time. No separate creation save state.

**No Build.cs changes.**

#### UVClassDisplayData (new UDataAsset — VClassDisplayData.h)
- Asset naming: `DA_ClassDisplay_Ruinedge` … `DA_ClassDisplay_BloodriteHealer` (11 total)
- Identity fields: ClassType (EVClassType), ClassDisplayName, ClassShortDescription
- Visual fields: ClassPortraitTexture (256×256 recommended), ClassThemeColor (FLinearColor)
- Stat Growth: StatGrowthProfile (FVStatGrowthProfile, mirrors UVClassBase — duplicated for display-only use during creation without a live runtime object), RecommendedWeapons (TArray<EVWeaponType>)
- Progression Preview fields (class card "Progression Preview" panel):
  - MasteryStatDisplayName — e.g. "DEF Mastery at Level 20" (the Lv20 mastery bonus stat +15% base)
  - SignatureSkillName — name only + "Signature" badge (unlocked at SignatureSkillMinLevel=16)
  - ForbiddenTechniqueName — name only + "Forbidden" badge (unlocked at ForbiddenTechniqueMinLevel=25)
  - ForbiddenTechniqueHint — vague 1-line teaser, never reveals full effect
- Helper: `IsWeaponRecommended(EVWeaponType)` — linear search; VWeaponSelectWidget uses this for "Recommended" badge

#### EVCreationScreen + FVCreationDraft (VCharacterCreationManager.h)
- `EVCreationScreen` (7 values): Race/HalfRace/Name/Class/Weapon/Origin/Complete
- `FVCreationDraft`: PrimaryRace+bRaceChosen, HalfRaceVariant (auto-set), CharacterName, ChosenClass+bClassChosen, ChosenWeapon+bWeaponChosen, OriginChoice (-1=unset)
- Explicit selection flags (bRaceChosen/bClassChosen/bWeaponChosen) are REQUIRED because enum defaults are valid values; cannot use "check if default" to detect no-selection

#### UVCharacterCreationManager (UGameInstanceSubsystem)
- `BeginCreation(AVProtagonist*)` — resets draft, caches protagonist, fires OnCreationStarted + OnScreenChanged(Race)
- `AdvanceScreen()` — guards with CanProceedFromCurrentScreen(); calls FinalizeCreation() when advancing from Origin
- `GoBackScreen()` — no-op with Verbose log on Screen 1
- `CanProceedFromCurrentScreen()` — per-screen rules: Race=bRaceChosen, HalfRace=always, Name=Len>=1, Class=bClassChosen, Weapon=bWeaponChosen, Origin=index in [0,4)
- `SetRaceChoice()` — sets race + auto-determines half-race via GetHalfRaceForRace(); fires OnDraftUpdated + OnHalfRaceAutoSelected
- `SetName()` — trims whitespace; calls TrimStartAndEnd(); fires OnDraftUpdated
- `GetHalfRaceForRace(EVRaceType)` — static; fixed 8-way mapping: Rimvael→Frostkin, Aethori→Galeborn, Maren→Tidesoul, Embral→Ashblood, Dwarf→Stonemarked, LuminaeFae→Glimmerborn, Umbrel→Veilborn, Ferali→Wildheart
- `FinalizeCreation()` (private) — 5 steps: (1) apply draft to protagonist (SetCharacterName/SetRace/SetHalfRace/SetClass/SetStartingWeapon), (2) CachedProtagonist->ResolveFromShadow(), (3) ApplyOriginBonus(), (4) clear bCreationActive, (5) broadcast OnCreationComplete
- `ApplyOriginBonus()` (private) — switch on OriginChoice: 0=CityStanding->ModifyStanding(Selmyra,+5), 1=QuestMgr->SetFlag("Origin_Scholar",1), 2=CityStanding->ModifyStanding(Ferakhul,+5), 3=QuestMgr->SetFlag("MarenTidalCourt_Access",1)
- Delegates: OnCreationStarted, OnScreenChanged(Screen), OnDraftUpdated, OnHalfRaceAutoSelected(HalfRace), OnCreationComplete
- CachedCityStanding + CachedQuestManager cached at Initialize(); fail-open (log warning, bonus skipped) if absent

#### UVCharacterCreationWidget (master — Abstract UUserWidget)
- Binds OnScreenChanged → HandleScreenChanged → OnScreenTransitioned (Blueprint animates panel)
- Binds OnCreationComplete → HandleCreationComplete → OnCreationFinished (Blueprint closes)
- Back button hidden on Screen 1: `ShouldShowBackButton()` = CurrentScreen != Race
- Next button enabled: `CanProceedNow()` delegates to manager->CanProceedFromCurrentScreen()
- Name entry (Screen 3): pure Blueprint UMG TextBox — no C++ sub-widget; Blueprint calls SetName() on text commit

#### UVRaceSelectWidget (Abstract UUserWidget — covers Screens 1 and 2)
- Binds OnHalfRaceAutoSelected → HandleHalfRaceAutoSelected → OnHalfRaceReady (Blueprint populates Screen 2 panel)
- `NotifyRaceClicked(Race)` — SetRaceChoice() + OnRaceSelected (card highlight)
- Screen 2 is a confirmation-only screen; no separate C++ widget — VRaceSelectWidget handles both
- `GetHalfRaceForRace(Race)` — delegates to static manager helper; Blueprint can call on hover for preview

#### UVClassSelectWidget (Abstract UUserWidget — Screen 4 + Progression Preview)
- `ClassDisplayDataAssets TMap<uint8, TObjectPtr<UVClassDisplayData>>` — assigned in BP subclass
- `NotifyClassHovered()` — updates preview WITHOUT committing; fires OnClassHovered + BroadcastProgressionPreview
- `NotifyClassClicked()` — calls SetClassChoice() + fires OnClassSelected + BroadcastProgressionPreview
- `NotifyHoverCleared()` — if class already confirmed, restores preview to confirmed class; no event if none confirmed
- `BroadcastProgressionPreview(Class)` (private) — fires OnProgressionPreviewReady with all 3 milestone fields + level constants (no magic numbers)
- `OnProgressionPreviewReady(DisplayData, MasteryDisplayText, SignatureSkillName, SignatureSkillLevel=16, ForbiddenTechniqueName, ForbiddenTechniqueLevel=25, ForbiddenTechniqueHint)` — Blueprint populates the panel

#### UVWeaponSelectWidget (Abstract UUserWidget — Screen 5)
- `ClassDisplayDataAssets TMap<uint8, TObjectPtr<UVClassDisplayData>>` — same map pattern; only reads the confirmed class entry
- `IsWeaponRecommended(Weapon)` — reads confirmed class's display data; calls UVClassDisplayData::IsWeaponRecommended(); returns false safely if no data
- `OnWeaponListReady(EVClassType RecommendedClass)` — Blueprint builds 13 cards + applies badges

#### UVOriginSelectWidget (Abstract UUserWidget — Screen 6)
- `FVOriginChoiceData` USTRUCT (Index, DisplayName, Description, BonusDescription) — defined in this header
- All origin text defined in static `GetOriginData(int32 Index)` — NSLOCTEXT-wrapped, no hardcoded Blueprint strings
- `NativeConstruct` builds TArray of 4 structs and fires OnOriginListReady — Blueprint creates the 4 cards
- `NotifyOriginClicked(Index)` → SetOriginChoice + OnOriginSelected

#### UVCreationPreviewWidget (Abstract UUserWidget — persistent left panel)
- Binds OnDraftUpdated → HandleDraftUpdated → RefreshPreview()
- `RefreshPreview()` — reads full draft; fires OnPreviewUpdated(Race, HalfRace, Name, Class, Weapon, OriginIndex, bRaceChosen, bClassChosen, bWeaponChosen)
- `TriggerShadowResolve()` — fires OnResolveShadow() BlueprintImplementableEvent; Blueprint drives ShadowMPC timeline (12 frames / 0.4s crossfade from shadow to character)
- Shadow protagonist spec: fill #0A0C14, 15% edge transparency, two white eye-light particles (Niagara, subtle pulse)

IMPORTANT — FinalizeCreation protagonist setters: AVProtagonist::SetCharacterName, SetRace, SetHalfRace, SetClass, SetStartingWeapon, and ResolveFromShadow() are assumed to exist from Phase 2. If any setter name differs, update FinalizeCreation() to match.

IMPORTANT — Blueprint trigger: BeginCreation() is called by Elder Bram's dialogue Blueprint when Quest 3 "The Resonance Disc responds" dialogue beat completes (VDialogueManager::OnDialogueEnded fires → Blueprint checks Q3 creation trigger flag → calls GetSubsystem<UVCharacterCreationManager>()->BeginCreation(Protagonist)).

IMPORTANT — Blueprint setup: Create BP_VCharacterCreationManager (child of UVCharacterCreationManager) — no designer properties needed; subsystem auto-registers. Create BP_VCharacterCreationWidget (Abstract) — implement all BlueprintImplementableEvents (OnCreationWidgetReady, OnScreenTransitioned, OnCreationFinished). Create BP_VCreationPreviewWidget, BP_VRaceSelectWidget, BP_VClassSelectWidget (assign ClassDisplayDataAssets TMap with all 11 DA_ClassDisplay_* assets), BP_VWeaponSelectWidget (assign same ClassDisplayDataAssets TMap), BP_VOriginSelectWidget. Master widget creates and nests all sub-widgets in OnCreationWidgetReady. Use CharacterCreationWidgetZOrder (50) when adding to viewport.

### Phase 32 — Battle Formation Screen

**New files:**
- `Source/Valdruun/UI/VFormationSlotWidget.h/.cpp` — one cell in the 3×3 grid
- `Source/Valdruun/UI/VFormationWidget.h/.cpp` — the full formation screen manager

**Modified files:** `VEncounterData.h` (bShowFormationScreen field), `VGameConstants.h` (Phase 32 constants block)

**VGameConstants.h additions (Phase 32):** `FormationWidgetZOrder` (45), `FormationPartySize` (3), `FormationRowCount` (3)

**No VTypes.h changes.** `FVFormationEntry` is defined in VFormationSlotWidget.h (both widgets use it; VFormationWidget includes VFormationSlotWidget anyway).

**No save data additions.** Formation state lives on `AVBaseCharacter::BattleRow` which is written at confirm. The existing BattleRow field from Phase 2 is the persisted source of truth.

**No Build.cs changes.**

#### VEncounterData.h modification (Phase 32)
- `bool bShowFormationScreen = false` UPROPERTY added in the `Encounter|Formation` category, after `bIsBossEncounter`
- Enables formation screen for boss fights and important story encounters where positioning matters
- When false: combat starts immediately using each character's current BattleRow

#### FVFormationEntry (USTRUCT — VFormationSlotWidget.h)
- One party member's current formation assignment; VFormationWidget owns a TArray (max 3)
- Fields: CharacterID (FName, "Protagonist" for protagonist, VCompanionIDs constants for companions), DisplayName, PortraitTexture (null for shadow protagonist), AssignedRow (EVBattleRow), CharacterClass (EVClassType for recommended-row badge), bIsProtagonist (bool)
- Defined in VFormationSlotWidget.h because the slot widget is the primary consumer; VFormationWidget includes the slot header anyway

#### UVFormationSlotWidget (Abstract UUserWidget — VFormationSlotWidget.h/.cpp)
- One cell in the 3×3 grid; knows its (Row, Column) coordinates after InitializeSlot()
- `InitializeSlot(EVBattleRow, int32)` — sets coordinates, guards bInitialized, fires OnSlotDataReady with empty state
- `SetOccupant(FVFormationEntry)` — computes bShowRecommendedBadge via GetRecommendedRowForClass(), fires OnSlotDataReady
- `ClearOccupant()` — fires OnSlotDataReady with bIsOccupied=false
- `SetSelected(bool)` — no-op guard, fires OnSelectionChanged; managed entirely by VFormationWidget
- `SetDragTarget(bool)` — no-op guard, fires OnDragTargetStateChanged
- `GetRowTooltipText(EVBattleRow) static` — reads MeleeDamageVanguard/Mid/Rearguard + MagicDamageVanguard/MidRear + DefenseBonusMid/Rearguard from VGameConstants; returns NSLOCTEXT FText; Rearguard uses "Ranged 100%" per GDD § 3.3
- `GetRowDisplayName(EVBattleRow) static` — returns NSLOCTEXT short name ("Vanguard"/"Mid"/"Rearguard")
- `GetRecommendedRowForClass(EVClassType) static` — 11-class mapping per GDD § 3.3 + § 4: Vanguard={Gravewarden, Ruinedge, Mirrorclad}, Mid={Nullhunter, Voidtracker, ResonanceBlade, Stormcaller}, Rearguard={Loomcaster, Spiritcaller, Veilthread, BloodriteHealer}
- `NativeOnSlotClicked()` — BlueprintCallable; Blueprint button's OnClicked calls this; broadcasts OnSlotClicked(Row, Column, CharacterID)
- Delegate: `FVOnSlotClicked(EVBattleRow SlotRow, int32 SlotColumn, FName CharacterID)` → OnSlotClicked
- BlueprintImplementableEvents: OnSlotDataReady(bIsOccupied, CharacterID, DisplayName, Portrait, bShowRecommendedBadge), OnSelectionChanged(bool), OnDragTargetStateChanged(bool)

#### UVFormationWidget (Abstract UUserWidget — VFormationWidget.h/.cpp)
- The full formation screen; opened by VEncounterManager (pre-encounter) or pause menu Blueprint
- `OpenFormationScreen(UVEncounterData*)` — BuildFormationFromActiveParty() → fires OnFormationScreenOpened(PendingFormation); EncounterData may be null (pause menu path)
- `ConfirmFormation()` — CommitFormationToCharacters() → OnFormationConfirmed.Broadcast()
- `SkipFormation()` — ApplyDefaultFormation() → CommitFormationToCharacters() → OnFormationSkipped.Broadcast()
- `CancelFormation()` — no commit, ClearSelection(), OnFormationCancelled.Broadcast() (pause menu only)
- `RegisterSlotWidget(Slot, Row, Column)` — called by Blueprint for each of the 9 cells after OnFormationScreenOpened; calls Slot->InitializeSlot(), binds Slot->OnSlotClicked delegate, stores in SlotGrid flat array, calls RefreshSlotsForColumn()
- Grid storage: `TArray<TObjectPtr<UVFormationSlotWidget>> SlotGrid` — flat array, index = (RowInt × FormationPartySize) + Column; pre-filled with nullptr in OpenFormationScreen()
- `HandleSlotClicked(Row, Column, CharacterID)` — 5-case state machine: (1) same slot deselects, (2) different row same column → MoveCharacterToRow, (3) nothing selected + occupied → select, (4) different column → ignored (columns fixed), (5) empty with nothing selected → ignored
- `HandleDragDrop(Column, SourceRow, TargetRow)` — calls MoveCharacterToRow then ClearSelection
- `MoveFocusByDelta(DeltaRow, DeltaColumn)` — wraps at grid edges, fires OnFocusCellChanged
- `ConfirmFocusedSlot()` — fires HandleSlotClicked for the focused cell (gamepad confirm)
- `BuildFormationFromActiveParty()` — reads protagonist via PlayerController→GetPawn()→Cast<AVProtagonist>; reads companions via VCompanionManager::GetActiveParty() + GetCompanionDisplayData(); reads existing BattleRow from VExperienceManager::GetRegisteredCharacter()→BattleRow; uses "neutral" portrait key from VCompanionDisplayData::PortraitTextures; shadow protagonist gets DisplayName="???" + null portrait
- `ApplyDefaultFormation()` — index 0=Vanguard, index 1=Mid, index 2=Rearguard (GDD § 3.3 default)
- `CommitFormationToCharacters()` — protagonist: PC→GetPawn()→Cast<AVProtagonist>→BattleRow; companions: VExperienceManager::GetRegisteredCharacter()→BattleRow
- `MoveCharacterToRow(Column, FromRow, ToRow)` — each column has one character, so it's always a pure move (no in-column swap is possible), fires OnFormationRowChanged
- `RefreshSlotsForColumn(Column)` — walks all 3 rows, calls SetOccupant() on the occupied row, ClearOccupant() on the other two
- `GetRecommendedRowForClass(EVClassType) static BlueprintPure` — delegates to UVFormationSlotWidget::GetRecommendedRowForClass() (one source of truth)
- Delegates: OnFormationConfirmed, OnFormationSkipped, OnFormationCancelled (all no-param multicast)
- BlueprintImplementableEvents: OnFormationScreenOpened(FormationEntries), OnFormationRowChanged(MovedID, FromRow, ToRow, SwappedID), OnFocusCellChanged(NewRow, NewColumn)

IMPORTANT — Column model: each character occupies one column permanently (Protagonist=0, Companion0=1, Companion1=2). Rows are what the player changes. Cross-column swaps are not allowed and are silently ignored by HandleSlotClicked. MoveCharacterToRow operates within a single column only.

IMPORTANT — Shadow protagonist portrait: PortraitTexture=nullptr for bIsShadow=true. Blueprint's OnSlotDataReady must show a silhouette placeholder when Portrait is null. Follows the same pattern as VFormationSlotWidget header doc comment.

IMPORTANT — Blueprint setup: Create BP_VFormationSlotWidget (child of Abstract UVFormationSlotWidget) — implement OnSlotDataReady (portrait card vs empty placeholder), OnSelectionChanged (selection ring animation), OnDragTargetStateChanged (drop-target border). Create BP_VFormationWidget (child of Abstract UVFormationWidget) — implement OnFormationScreenOpened (create 9 slots, call RegisterSlotWidget for each), OnFormationRowChanged (slide card animation). Open from VEncounterManager::OnEncounterInitiated when bShowFormationScreen=true. Use FormationWidgetZOrder (45). Bind OnFormationConfirmed to continue the encounter flow.

IMPORTANT — Pause menu path: when the player opens formation from the pause menu mid-exploration, pass null EncounterData. ConfirmFormation() still writes BattleRow to characters. CancelFormation() is available only on this path — VEncounterManager's pre-encounter path should not expose a cancel option (player must choose confirm or skip).

### Phase 33 — In-Combat Skill Menu + Patch B (Game Speed Multiplier System)

#### Phase 33 Base — VInCombatSkillMenuWidget + VSkillNode Patch

**New files:** `Source/Valdruun/UI/VInCombatSkillMenuWidget.h/.cpp`
**Modified files:** `VSkillNode.h` (Phase 49 preview fields + EVTargetScope field), `VTypes.h` (EVTargetScope + EVGameSpeedContext enums)

**VTypes.h additions:**
- `EVGameSpeedContext` (4 values: Combat/Dialogue/Overworld/Cutscene) — identifies which speed context is being set or queried
- `EVTargetScope` (8 values: SingleEnemy/AllEnemies/VanguardRow/MidRow/RearguardRow/Self/SingleAlly/AllAllies) — describes who a skill can target; used by VInCombatSkillMenuWidget hover panel

**VSkillNode.h additions (two new UPROPERTY sections):**
- **TargetScope** (EVTargetScope, EditDefaultsOnly, Combat Properties section) — ranges inline with other combat fields
- **PHASE 49 PREVIEW FIELDS section** (11 designer-set editorial fields):
  - `bool bIsDamageSkill`, `bIsMagicSkill`, `bIsHealingSkill`, `bIsReviveSkill`, `bIsBuffSkill`, `bIsRepositionSkill`
  - `float PowerMultiplier` (ClampMin=0.1, ClampMax=10.0, default 1.0) — rough power indicator for hover panel math
  - `FText BuffStatChangeDescription` — e.g. "+30% DEF for 2 turns"
  - `EVBattleRow RepositionTargetRow` (EditCondition: bIsRepositionSkill)
  - `EVStatusEffect AppliedStatusEffect`, `int32 StatusEffectDuration`
  - All fields use EditCondition meta so irrelevant fields collapse in the editor
  - NOTE: these are editorial/display data only; Phase 49 (VDamageCalculator) replaces the hover preview with authoritative math

**UVInCombatSkillMenuWidget** (Abstract UUserWidget):
- Manages the in-combat skill selection overlay; one instance mounted on VHUD
- `FVSkillHoverPreviewData` USTRUCT — all fields needed by the hover panel: SkillName, Description, MPCost, bCostsAllMP, bIsForbiddenTechnique, DamageMin/Max, BreakTargetsCount, HealEstimate, StatusEffectName/Duration, RepositionRow, TargetScopeText
- `OpenSkillMenu(AVBaseCharacter*, TArray<UVSkillNode*>)` — takes the acting character + filtered available skills (SP gate + equipped weapon gate must be applied by the caller); fires OnSkillMenuOpened
- `CloseSkillMenu()` — fires OnSkillMenuClosed, clears CachedCharacter + AvailableSkills
- `SelectSkill(UVSkillNode*)` — broadcasts OnSkillSelected(SkillNode); does not close the menu automatically — Battle Manager Blueprint handles close-on-select timing
- `HandleSkillHovered(UVSkillNode*)` — builds FVSkillHoverPreviewData via BuildHoverPreview(), fires OnSkillHoverDataReady; no-op if same node
- `HandleSkillUnhovered()` — fires OnSkillHoverCleared
- `BuildHoverPreview(UVSkillNode*, AVBaseCharacter*) const` (private) — populates preview struct from Phase 49 preview fields + Phase 49 math stub (reads ATK/MAG vs DEF/RES with Phase 49 TODO comment)
- `BuildTargetScopeText(EVTargetScope) const` (private) — switch returning NSLOCTEXT string for each scope value
- `FillDamageEstimate(FVSkillHoverPreviewData&, UVSkillNode*, AVBaseCharacter*) const` (private) — simplified ATK×Power vs DEF for physical, MAG×Power vs RES for magic; clamped ≥ 1; ±15% for min/max spread
- `FillBreakPreview(FVSkillHoverPreviewData&, UVSkillNode*, AVBaseCharacter*) const` (private) — checks VBreakSystem::ShieldLayers.Contains(SkillElement) on a single target; counts matches; "Phase 35: multi-target break preview pending"
- `GetMeleeMultiplierForRow(EVBattleRow) static` / `GetDefenseBonusForRow(EVBattleRow) static` — static private helpers read from VGameConstants (MeleeDamageVanguard/Mid/Rearguard and DefenseBonusMid/Rearguard constants); used by FillDamageEstimate to scale estimates by current target row
- `RefreshIntentIcons()` — returns Unknown for all slots; Phase 35 TODO comment (VTacticalAdvisorSystem not yet implemented)
- Delegates: `FVOnSkillSelected(UVSkillNode*)` → OnSkillSelected; BlueprintImplementableEvents: OnSkillMenuOpened, OnSkillMenuClosed, OnSkillHoverDataReady(PreviewData), OnSkillHoverCleared, OnSkillUnavailable(FText Reason)
- IMPORTANT — MPCost vs SPCost: SkillNode::MPCost is the in-combat mana cost (float → rounded); SkillNode::SPCost is the unlock cost in skill points. The hover panel displays MPCost. Never use SPCost for runtime cost display.
- IMPORTANT — IsAllMPSkill(): Forbidden Technique nodes cost all remaining MP, indicated by SkillNode::IsAllMPSkill() (NodeType == ForbiddenTechnique). Use this; bIsForbiddenTechnique does not exist on VSkillNode.
- IMPORTANT — VBreakSystem API: The only public shield data is `UPROPERTY BlueprintReadOnly TArray<EVElementType> ShieldLayers`. There is no GetShieldCount() or HasShieldElement() — use ShieldLayers.Num() and ShieldLayers.Contains() directly.

---

#### Phase 33 Patch B — Game Speed Multiplier System

**New files:** `Source/Valdruun/Core/VGameSpeedManager.h/.cpp`, `Source/Valdruun/Characters/VAnimationStateComponent.h/.cpp`
**Modified files:** `VHUD.h/.cpp`, `VCombatComponent.h/.cpp`, `VDialogueWidget.h/.cpp`, `VSettingsWidget.h/.cpp`

**VGameConstants.h additions (Phase 33 Patch B):**
- `GameSpeedNormal` (1.0f), `GameSpeedFast` (1.5f), `GameSpeedFaster` (2.0f), `GameSpeedMax` (3.0f) — valid Combat steps
- `DialogueSpeedInstant` (0.0f) — special value meaning auto-advance fires on the next tick
- `GameSpeedLocked` (1.0f) — always-1× value applied during locked moments (informational constant, not a runtime sentinel)
- `CombatTurnTransitionDelay`, `CombatEnemyActionDelay`, `CombatSpeedMinDelay` (0.05f) — used by VGameSpeedManager::GetTurnTransitionDelay/GetEnemyActionDelay

**FVSettingsSaveData additions (VValdruunSaveGame.h):**
- `float SavedCombatSpeed` (default 1.0f)
- `float SavedDialogueSpeed` (default 1.0f)
- `float SavedOverworldSpeed` (default 1.0f)
- `float SavedCutsceneSpeed` (default 1.0f)

#### UVGameSpeedManager (UGameInstanceSubsystem — Core/VGameSpeedManager.h/.cpp)
- `Initialize()` — reads the four speed values from VValdruunGameInstance::GetCurrentSettings() and calls SetSpeedFromSettings(); binds nothing (external objects bind TO its delegate, not the reverse)
- `Deinitialize()` — no delegate cleanup required; external bindings via OnGameSpeedChanged are managed by the binding objects
- `GetEffectiveMultiplier(EVGameSpeedContext)` — returns 1.0 if LockCount > 0, else returns SpeedSettings[context] (the player's raw setting)
- `GetRawMultiplier(EVGameSpeedContext)` — always returns SpeedSettings[context], bypassing lock; for the Settings UI to display the player's saved preference even during a locked moment
- `SetSpeedMultiplier(EVGameSpeedContext, float)` — validates via ValidateSpeedValue(), stores, calls BroadcastSpeedChanged(context)
- `SetSpeedFromSettings(Combat, Dialogue, Overworld, Cutscene)` — four separate SetSpeedMultiplier calls; used by VValdruunGameInstance::ApplySettings()
- `NotifyLockedMomentStarted(FName Reason)` — increments LockCount; if 0→1 (first lock), broadcasts all four contexts at 1.0; logs the reason for debugging nested locks
- `NotifyLockedMomentEnded(FName Reason)` — decrements LockCount (floor 0); if 1→0 (final unlock), broadcasts all four contexts at their actual settings; nested locks (LockCount > 1 after decrement) do nothing
- `IsSpeedLocked()` — returns LockCount > 0
- `GetTurnTransitionDelay()` — `FMath::Max(CombatSpeedMinDelay, CombatTurnTransitionDelay / GetEffectiveMultiplier(Combat))`
- `GetEnemyActionDelay()` — same pattern with CombatEnemyActionDelay
- `IsDialogueInstant()` — returns FMath::IsNearlyZero(GetEffectiveMultiplier(Dialogue))
- `ValidateSpeedValue(EVGameSpeedContext, float)` (private) — snaps to nearest valid discrete step: Combat={1.0,1.5,2.0,3.0}, Dialogue={0.0,1.0,1.5,2.0} (default snap to 1.0, not 0.0/Instant), Overworld={1.0,1.5,2.0}, Cutscene={1.0,1.5,2.0}
- `BroadcastSpeedChanged(EVGameSpeedContext)` (private) — fires `OnGameSpeedChanged.Broadcast(Context, GetEffectiveMultiplier(Context))`
- Private: `float SpeedSettings[4]` (indexed by EVGameSpeedContext cast to int32); `int32 LockCount` (counts nested locked moments)
- Delegate: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnGameSpeedChanged, EVGameSpeedContext, Context, float, NewEffectiveMultiplier)` → `OnGameSpeedChanged`
- Locked moments that must call NotifyLockedMomentStarted: boss phase transitions, Burst Phase window, Sevenfold Motif playback, True Ending cutscene, death sequence

IMPORTANT — Re-entrant lock design: two systems can start a locked moment simultaneously (e.g. Burst Phase starts during a boss phase transition). LockCount handles this — speed resumes only when both are resolved. Always pass a unique FName reason for debugging.

IMPORTANT — VValdruunGameInstance::ApplySettings() must call `GetSubsystem<UVGameSpeedManager>()->SetSpeedFromSettings(...)` after applying other settings. This is a Phase 59 Blueprint hookup for the GameInstance's existing ApplySettings path.

#### VHUD additions (VHud.h/.cpp — Phase 33 Patch B)
- `ToggleCombatSpeed()` (BlueprintCallable) — cycles raw multiplier 1.0→1.5→2.0→3.0→1.0; no-op if VGameSpeedManager absent or IsSpeedLocked(); calls SetSpeedMultiplier(Combat, Next)
- `GetCurrentCombatSpeed()` (BlueprintPure) — returns VGameSpeedManager::GetRawMultiplier(Combat), or 1.0 if absent
- `GetCombatSpeedLabelText()` (BlueprintPure) — returns NSLOCTEXT FText "1×"/"1.5×"/"2×"/"3×" using Unicode × (U+00D7); any unmapped value returns "1×"
- `OnCombatSpeedChanged(float NewMultiplier)` (BlueprintImplementableEvent) — Blueprint updates the speed button label and plays a brief pulse animation

#### VCombatComponent additions (VCombatComponent.h/.cpp — Phase 33 Patch B)
- `GetTurnTransitionDelay()` (BlueprintPure, Category="Combat|Speed") — delegates to VGameSpeedManager::GetTurnTransitionDelay(); falls back to ValdruunConstants::CombatTurnTransitionDelay if subsystem absent
- `GetEnemyActionDelay()` (BlueprintPure, Category="Combat|Speed") — delegates to VGameSpeedManager::GetEnemyActionDelay(); falls back to ValdruunConstants::CombatEnemyActionDelay if subsystem absent
- IMPORTANT — Battle Manager Blueprint must use these helpers instead of hardcoded delays for turn timing. No direct access to VGameSpeedManager is needed from Blueprint.

#### VDialogueWidget additions (VDialogueWidget.h/.cpp — Phase 33 Patch B)
- `GetDialogueSpeedMultiplier()` (private, const) — reads VGameSpeedManager::GetEffectiveMultiplier(Dialogue); returns 1.0 if subsystem absent (fail-open)
- `NativeTick` modified: reads speed multiplier each tick; if IsNearlyZero(multiplier) → Instant mode fires AdvanceLinear immediately on the first tick without a countdown; otherwise `AutoAdvanceTimer -= InDeltaTime * SpeedMultiplier` (multiplier >1 drains faster)

#### UVAnimationStateComponent (UActorComponent — Characters/VAnimationStateComponent.h/.cpp)
- ClassGroup="Characters", BlueprintSpawnableComponent; PrimaryComponentTick.bCanEverTick=false (delegate-driven, no per-frame polling)
- `BeginPlay` — caches VGameSpeedManager via GetOwner()->GetGameInstance()->GetSubsystem<>; binds HandleGameSpeedChanged to OnGameSpeedChanged; applies current Overworld multiplier immediately (character may be spawning after speed was already set)
- `EndPlay` — unbinds HandleGameSpeedChanged to prevent stale callbacks after actor ends
- `SetSpineComponent(UActorComponent*)` — caches via TWeakObjectPtr; calls ApplyTimeScale(CurrentTimeScale) immediately so the Spine skeleton starts at the correct rate on first assignment; Blueprint calls this in its BeginPlay after the Spine component is available
- `GetCurrentTimeScale()` (BlueprintPure) — returns CurrentTimeScale
- `SetTimeScaleOverride(float)` (BlueprintCallable) — clamps to [0, 10], calls ApplyTimeScale; for one-off skill animations or special effects; call ApplySpeedManagerTimeScale() to restore manager-driven value
- `ApplySpeedManagerTimeScale()` (BlueprintCallable) — re-reads VGameSpeedManager::GetEffectiveMultiplier(Overworld) and applies it; call after any SetTimeScaleOverride to clean up
- `OnTimeScaleChanged(float NewTimeScale)` (BlueprintImplementableEvent) — Blueprint calls USpineSkeletonComponent::SetTimeScale(NewTimeScale) here; C++ cannot call Spine methods directly (avoids hard plugin dependency)
- `HandleGameSpeedChanged(EVGameSpeedContext, float)` (private UFUNCTION) — early-return if Context != Overworld; combat animations play at 1× always (turn timing is controlled by VCombatComponent::GetTurnTransitionDelay, not animation rate)
- `ApplyTimeScale(float)` (private) — sets CurrentTimeScale; fires OnTimeScaleChanged; all time scale changes route through here
- Private: `TWeakObjectPtr<UActorComponent> CachedSpineComponent`, `float CurrentTimeScale = 1.0f`
- DO NOT add a hard `#include` of Spine headers — Spine is a plugin that may not be present in all build configurations

#### VSettingsWidget additions (VSettingsWidget.h/.cpp — Phase 33 Patch B)
- `SetPendingCombatSpeed(float)`, `SetPendingDialogueSpeed(float)`, `SetPendingOverworldSpeed(float)`, `SetPendingCutsceneSpeed(float)` (BlueprintCallable, Category="Settings|Speed") — store values in PendingSettings; sanity-warn for values outside [0,10]; validation to discrete steps happens in VGameSpeedManager on ApplySettings
- `ResetSpeedToDefault()` (BlueprintCallable, Category="Settings|Speed") — sets all four to GameSpeedNormal (1.0f); fires OnSpeedSettingsReset; does NOT apply to game — player must still Confirm
- `OnSpeedSettingsReset()` (BlueprintImplementableEvent, Category="Settings|Speed") — Blueprint resets the four toggle buttons to their 1× display state without the player clicking each

IMPORTANT — Blueprint setup (all Patch B): Create BP_VGameSpeedManager (child of UVGameSpeedManager) — no designer fields needed; subsystem auto-registers. Assign four speed toggles in BP_VSettingsWidget (Gameplay section) to call SetPendingCombat/Dialogue/Overworld/CutsceneSpeed. Add Reset button calling ResetSpeedToDefault. Attach UVAnimationStateComponent to BP_VBaseCharacter; implement OnTimeScaleChanged to call Spine::SetTimeScale. VHUD toggle button calls ToggleCombatSpeed and binds OnCombatSpeedChanged for label refresh. Call NotifyLockedMomentStarted/Ended from battle manager (Burst Phase), VCinematicManager Blueprint (cutscene), and boss phase transition Blueprint.

### Phase 34 — Chain Reaction Tracker

**New files:** `Source/Valdruun/Combat/VChainReactionData.h`, `VChainReactionTracker.h/.cpp`, `Source/Valdruun/UI/VChainReactionWidget.h/.cpp`
**Modified files:** `VTypes.h` (EVChainTargets enum), `VGameConstants.h` (Phase 34 constants block)

**VTypes.h additions:**
- `EVChainTargets` (3 values: Single/Row/All) — describes which enemies receive a chain reaction's bonus damage and status effect

**VGameConstants.h additions (Phase 34):**
- `ChainReactionNotificationSeconds` (2.0f) — how long each chain flash banner displays before auto-dismissing
- `WeaveReactionCount` (4) — total number of distinct Loomcaster Weave Reactions; used for "The True Weave" achievement check
- `ChainReactionWidgetZOrder` (30) — sits above the combat HUD (ZOrder 0) but below the skill menu overlays

**How this differs from VChainReactionSystem (existing architecture fix):**
- `VChainReactionSystem` — status-based chains (Frozen + Fire hit = Melt); uses a short round-based event history; cleared each round
- `VChainReactionTracker` — element-sequence chains (Character A's LAST element was Fire → Character B NOW uses Ice = Glacial Burst); tracks the last action per party member persistently across the entire battle; intended for the four Loomcaster Weave Reactions

Both attach to the battle manager actor as UActorComponent. Both broadcast their own delegates. The battle manager Blueprint binds to both.

#### UVChainReactionData (new UDataAsset — VChainReactionData.h)
- Asset naming: `DA_Chain_<ChainID>` (e.g. DA_Chain_GlacialBurst, DA_Chain_Stormtide)
- **Identity:** ChainID (FName, unique key), ChainDisplayName (FText, shown in widget banner)
- **Trigger:** TriggerSkills (TArray<FName>, empty = element-only match), TriggerElements (TArray<EVElementType>, must have exactly 2: [0]=setup, [1]=trigger), OwningClass (EVClassType, default Loomcaster — attribution/UI only, not a restriction), bIsCrossParty (bool, true = requires two different party members), bIsWeaveReaction (bool, true for the four Loomcaster chains)
- **Effect:** EffectDescription (FText), BonusDamageMultiplier (float, 1.0–10.0), AppliedStatusEffect (EVStatusEffect), StatusEffectDuration (int32, EditCondition: status != None), AffectedTargets (EVChainTargets), MomentumBonus (float, 0–100)
- **Visual:** SetupElementIcon (UTexture2D*, left icon in widget), TriggerElementIcon (UTexture2D*, right icon), BannerColor (FLinearColor)
- IMPORTANT — Lightning→Air: GDD Stormtide is "Water + Lightning" but EVElementType has no Lightning. Correct code mapping is Water+Air (Stormcaller is the storm/air class). Fully documented in VGameConstants.h comment and the data asset header.

**The four Loomcaster Weave Reactions (bIsWeaveReaction = true):**
| Chain | TriggerElements | BonusDamageMultiplier | AffectedTargets | AppliedStatusEffect |
|---|---|---|---|---|
| Glacial Burst | [Fire, Ice] | 2.5 | All | Frozen |
| Stormtide | [Water, Air] | 2.0 | All | Slow |
| Null Pulse | [Light, Shadow] | 1.8 | All | Blind |
| Erosion Gale | [Earth, Air] | 2.2 | All | Brunt |

#### FVLastCharacterAction (internal USTRUCT — VChainReactionTracker.h)
- Stores the most recent skill action taken by one party member
- Fields: Character (TWeakObjectPtr<AVBaseCharacter> — safe if character dies), LastElement (EVElementType, None = hasn't acted yet), LastSkillID (FName, NAME_None = hasn't acted yet)
- One entry per active party member in LastActionPerCharacter; found by scanning for Character pointer equality

#### UVChainReactionTracker (UActorComponent — VChainReactionTracker.h/.cpp)
- `ClassGroup="Combat"`, BlueprintSpawnableComponent; `PrimaryComponentTick.bCanEverTick = false` (event-driven)
- Delegate: `FVOnChainReactionFired(UVChainReactionData* ChainData, AVBaseCharacter* Attacker, AVBaseCharacter* Target)` → OnChainReactionFired
- **Setup API:**
  - `RegisterChainData(UVChainReactionData*)` — validates non-null, non-empty ChainID, ≥2 TriggerElements, no duplicate ChainID; appends to RegisteredChains; logs warning on any validation failure
  - `ResetForNewBattle()` — clears RegisteredChains, LastActionPerCharacter, FiredWeaveReactionIDs, bTrueWeaveAchievementFired, CachedMomentumGauge
  - `SetMomentumGauge(UVMomentumGauge*)` — stores as TWeakObjectPtr; warns if null (chains will fire without momentum award)
- **Per-skill recording:**
  - `RecordCharacterAction(Character, SkillID, ElementUsed, Target)` — call AFTER each skill resolves (damage + status already applied); for party members only
  - Critical ordering: (1) PruneDeadCharacters → (2) FindMatchingChain (scans existing history) → (3) update this character's record → (4) ExecuteChain if match found
  - FindMatchingChain is called BEFORE the record is updated to prevent a character matching their own just-used element as the "setup"
- **Query API:** GetRegisteredChainCount(), GetWeaveReactionsThisBattle() → TArray<FName>, AreAllWeaveReactionsFired() → bool
- **Private helpers:**
  - `FindMatchingChain(Character, SkillID, ElementUsed) const` — checks TriggerElements[1] matches current element; checks TriggerSkills[1] if defined; scans LastActionPerCharacter for a DIFFERENT character whose LastElement == TriggerElements[0] (and optionally LastSkillID == TriggerSkills[0]); returns first match or nullptr
  - `ExecuteChain(ChainData, Attacker, Target)` — (1) broadcasts OnChainReactionFired, (2) VMomentumGauge::AddMomentum(ChainData->MomentumBonus), (3) adds ChainID to FiredWeaveReactionIDs if bIsWeaveReaction, (4) NotifyCombatConditionMet("Notify_TheTrueWeave") when all 4 Weave Reactions fired and !bTrueWeaveAchievementFired
  - `FindOrAddActionRecord(Character)` — linear scan of LastActionPerCharacter; creates new entry if not found; returns mutable reference
  - `PruneDeadCharacters()` — removes entries whose Character TWeakObjectPtr is stale (actor garbage collected); called at top of RecordCharacterAction
  - `GetAchievementManager() const` — GetOwner() → GetGameInstance() → GetSubsystem<UVAchievementManager>(); returns nullptr with warning if absent
- **Private state:** RegisteredChains (TArray<TObjectPtr<UVChainReactionData>>), LastActionPerCharacter (TArray<FVLastCharacterAction>), FiredWeaveReactionIDs (TSet<FName>), CachedMomentumGauge (TWeakObjectPtr<UVMomentumGauge>), bTrueWeaveAchievementFired (bool)

#### UVChainReactionWidget (Abstract UUserWidget — UI/VChainReactionWidget.h/.cpp)
- Flash notification shown when a chain reaction fires; supports a built-in display queue
- **Lifecycle:** NativeConstruct sets NotificationDuration = ChainReactionNotificationSeconds (2.0f); NativeTick counts DismissCountdown down and fires OnAutoDismiss() when it hits 0; sets bChainActive=false before firing so NativeTick stops counting during exit animation
- **Public API:**
  - `ShowChain(UVChainReactionData*)` — if idle: DisplayChain() immediately; if already showing: appends to PendingChains TArray
  - `DismissAndShowNext()` — Blueprint calls this from OnAutoDismiss after exit animation; clears current data; pops PendingChains[0] and DisplayChain() it, or fires OnAllChainsDismissed() if queue empty
  - `GetDismissProgress()` — returns (elapsed / NotificationDuration) clamped [0,1]; goes 0→1 as timer counts down; Blueprint binds to progress bar Percent each tick
  - `GetPendingChainCount()` — count of chains waiting in queue; readable by battle manager for combo counter badge
  - `GetCurrentChainData()` — DataAsset for the currently-showing chain; null when idle
- **BlueprintImplementableEvents:** OnChainDataReady(ChainData) — populate icons, name, color, play entrance anim; OnAutoDismiss() — play exit anim, MUST call DismissAndShowNext() at end; OnAllChainsDismissed() — hide or RemoveFromParent
- **Private state:** CurrentChainData, PendingChains, bChainActive, DismissCountdown
- **Private helper:** DisplayChain(ChainData) — sets CurrentChainData, resets DismissCountdown to NotificationDuration, sets bChainActive=true, fires OnChainDataReady

IMPORTANT — Momentum award: VChainReactionTracker calls VMomentumGauge::AddMomentum(ChainData->MomentumBonus) directly when a chain fires. The battle manager Blueprint does NOT need to call VCombatComponent::NotifyChainReaction() for DataAsset-driven chains — this prevents double-counting.

IMPORTANT — "The True Weave" achievement: fires automatically via VChainReactionTracker::ExecuteChain when all 4 Weave Reactions (bIsWeaveReaction=true) have fired in one battle. The achievement condition string is "Notify_TheTrueWeave". bTrueWeaveAchievementFired prevents re-notification if a 5th bIsWeaveReaction chain somehow fires.

IMPORTANT — Widget queue contract: Blueprint MUST call DismissAndShowNext() after its OnAutoDismiss exit animation finishes. Failing to call it leaves the queue permanently stalled. Each OnAutoDismiss is one call, one DismissAndShowNext.

IMPORTANT — Blueprint setup: Battle manager Blueprint binds OnChainReactionFired. On fire: create or reuse UVChainReactionWidget → call ShowChain(ChainData) → AddToViewport at ChainReactionWidgetZOrder (30) if not already added. The widget handles all queuing internally — do not manage a separate queue in Blueprint. Register all DA_Chain_* DataAssets via RegisterChainData() at combat start. Call SetMomentumGauge() at the same time. Call ResetForNewBattle() at combat end.
