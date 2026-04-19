# Val'Ruun — Blueprint Runtime Integration Guide

This guide answers: **"How does the game actually run?"**

Where the blueprint-wiring-guide tells you *what* to implement in each widget/Blueprint,
this guide tells you *when* each system is alive, *who* creates it, *what* event chains
through to the next system, and *how* everything links together at runtime.

Use this guide when building the prototype and when integrating systems end-to-end.

---

## How to read this guide

Each section covers one **runtime flow** — a path the game takes in response to a player
action or game event. Each flow shows:

- **Trigger** — what starts this flow
- **Owner** — which object creates/manages the actors and widgets
- **Flow steps** — numbered sequence of what fires what
- **Key delegates/events** — the C++ events that hand off between systems
- **Teardown** — how the flow ends and what gets cleaned up

---

## System Initialization Order

This is the order systems come online when the game starts. Getting this wrong causes
null-pointer crashes because a subsystem tries to call another that isn't ready yet.

```
UE5 Engine boots
  └── UGameInstance::Init()
        └── All UGameInstanceSubsystems initialized (automatic, UE5 manages order):
              VDataRegistry          ← loads all DataAsset arrays; MUST be first
              VCurrencyManager
              VInventoryComponent    (on protagonist actor, not a subsystem — see below)
              VQuestManager
              VUnveiledRankManager
              VCityStanding
              VWaystoneSubsystem
              VLeyLineSubsystem
              VTimeSubsystem
              VWeatherSystem
              VZoneManager
              VMapRevealManager
              VNullAnchorManager
              VDifficultySubsystem
              VNewGamePlusManager
              VBattleManager
              VEncounterManager
              VSpawnManager
              VCompanionManager
              VBanterManager
              VCampfireSystem
              VExperienceManager
              VLevelDespawnSystem
              VPuzzleHintSystem
              VAudioManager / VMusicCrossfadeManager
              VSaveManager           ← runs last; loads save data and distributes to all above
        └── UWorld loads
              └── AVValdruunGameMode::BeginPlay()
                    ├── Check UVFirstBootManager::IsFirstBoot()
                    │     Yes → CreateWidget(BP_VAccessibilityPreScreenWidget) → AddToViewport(300)
                    │     No  → Proceed to main menu
                    ├── CreateWidget(BP_VHUD) → AddToPlayerScreen(0)     ← persistent HUD
                    └── Spawn BP_VProtagonist into world
```

**IMPORTANT:** `VDataRegistry` must be fully populated (all DataAssets assigned in BP_DataRegistry
Class Defaults) before any other subsystem runs. A missing DataAsset causes a null crash in
`UVDataRegistry::GetItem()` the first time any system tries to look up an item.

---

## Flow 1 — First Boot (one time only)

**Trigger:** `UVFirstBootManager::IsFirstBoot()` returns true on very first game launch.

```
AVValdruunGameMode::BeginPlay()
  └── IsFirstBoot() == true
        └── CreateWidget(BP_VAccessibilityPreScreenWidget)
              └── AddToViewport(300)    ← above everything else
                    └── Player adjusts Text Size / Subtitles / Colorblind
                          └── NotifyConfirmPressed()
                                ├── VFirstBootManager::NotifyAccessibilitySettingsConfirmed()
                                │     └── Writes settings to save slot; sets IsFirstBoot = false
                                └── OnConfirmed() BIE fires
                                      └── Blueprint: RemoveFromParent()
                                            └── Load main menu level
```

---

## Flow 2 — Main Menu

**Trigger:** Main menu level is loaded.

```
Main menu level loads
  └── AVValdruunGameMode::BeginPlay()
        └── CreateWidget(BP_VMainMenuWidget) → AddToViewport(0)
              └── VSaveManager checks for existing save → fires OnSaveStateChecked(bHasSave)
                    └── Blueprint: show/hide "Continue" button based on bHasSave

Player presses New Game:
  OnNewGamePressed() → BP calls VGameFlowManager::StartNewGame()
    └── Load first game level → AVValdruunGameMode::BeginPlay() runs (see Flow 3)

Player presses Continue:
  OnContinuePressed() → BP calls VSaveManager::LoadMostRecentSave()
    └── Loads save → DistributeLoadedData() to all subsystems
          └── Load saved world level → Flow 3 runs with restored state

Player presses Load Game:
  OnLoadGamePressed() → OnSaveStateChecked fires → BP fires OpenSaveLoadScreen() BIE
    └── CreateWidget(BP_VSaveLoadWidget) → AddToViewport(10)
          └── Player selects slot → VSaveManager::LoadGame(SlotIndex)
                └── Same as Continue path above
```

---

## Flow 3 — Game World Initialization (Exploration begins)

**Trigger:** A gameplay level finishes loading.

```
World level loads
  └── BP_VHUD (created in GameMode::BeginPlay(), persists across levels):
        ├── CreateWidget(BP_VMinimapWidget)          → AddToPlayerScreen(10)
        ├── CreateWidget(BP_VQuestTrackerWidget)     → AddToPlayerScreen(20)
        ├── CreateWidget(BP_VCurrencyWidget)         → AddToPlayerScreen(30)
        ├── CreateWidget(BP_VSubtitleWidget)         → AddToPlayerScreen(40)
        ├── CreateWidget(BP_VButtonPromptWidget)     → AddToPlayerScreen(5)
        ├── CreateWidget(BP_VHotbarWidget)           → AddToPlayerScreen(25)
        ├── CreateWidget(BP_VCompanionQuickStatusWidget) → AddToPlayerScreen(15)
        ├── CreateWidget(BP_VBanterWidget)           → AddToPlayerScreen(50)
        └── CreateWidget(BP_VActiveBuffPanelWidget)  → AddToPlayerScreen(60)

  └── VZoneManager::OnZoneTransitioned fires
        └── VMinimapWidget: OnKingdomChanged() BIE fires → update tint + region art
        └── VMusicCrossfadeManager: crossfades to new zone music
        └── VAmbientAudioManager: loads new zone ambient banks

  └── VTimeSubsystem begins ticking (24 real minutes = 1 in-game day)
        └── VDayNightVisualDriver: updates sky/lighting per time
        └── VFettlewickScheduler: checks NPC schedule entries
```

**HUD persistence:** `BP_VHUD` is added to the **player screen** (not viewport), so it
survives level transitions. All its children are created once in `NativeConstruct`
and remain for the entire play session.

---

## Flow 4 — NPC Interaction → Dialogue

**Trigger:** Player presses interact near an NPC with a `VNPCInteractable` component.

```
Player input → VInputComponent fires interact action
  └── VInteractionComponent::TryInteract()
        └── VNPCInteractable::Interact_Implementation()
              ├── If AmbientDialogueBankAsset assigned:
              │     └── VBanterManager::TriggerAmbientLine()
              │           └── BP_VBanterWidget: OnBanterShown(Line) BIE fires
              │                 └── Display NPC one-liner; auto-dismiss after BanterAutoDismissSeconds
              │
              └── If DialogueAsset assigned:
                    └── VDialogueManager::StartDialogue(DialogueAsset, SpeakerID)
                          └── BP_VHUD: CreateWidget(BP_VDialogueWidget) → AddToViewport(50)
                                └── Set Input Mode UI Only + Show Cursor
                                      └── VDialogueManager::OnNodeChanged fires
                                            └── BP_VDialogueWidget:
                                                  OnNodeDisplayed(Text, Name, bHasChoices) BIE fires
                                                    └── [player reads / presses confirm]
                                                          └── HandleConfirmPressed()
                                                                └── VDialogueManager advances to next node
                                                                      └── OnNodeChanged fires again (loop)

                                      └── When VDialogueManager reaches a terminal node:
                                            └── OnDialogueEnded() BIE fires
                                                  └── Blueprint: Anim_DialogueClose → RemoveFromParent()
                                                        └── Set Input Mode Game Only + Hide Cursor
                                                              └── VGameEventDispatcher::OnDialogueEnded fires
                                                                    (quest system listens for flag-setting nodes)
```

---

## Flow 5 — Combat: Full Lifecycle

**Trigger:** Player enters a `VOverworldEncounterZone` or `VSpawnVolume` fires.

```
VEncounterManager::OnEncounterInitiated delegate fires
  └── VBattleManager::HandleEncounterInitiated(FVCombatInitParams)
        │
        ├── STEP 1 — Collect combatants
        │     └── TActorIterator<AVProtagonist> → protagonist
        │     └── VCompanionManager::GetActivePartyMembers() → companions
        │     └── ActorHasTag("CombatEnemy") → enemies
        │
        ├── STEP 2 — Sort turn queue by SPD
        │     └── VCombatComponent::SortTurnQueueBySPD() on canonical VCombatComponent
        │
        ├── STEP 3 — Initialize subsystems
        │     └── VDownedStateSystem::InitializeCombatants(party, enemies)
        │     └── VEscapeSystem::Initialize(party, enemies)
        │     └── VMomentumGauge::Reset()
        │     └── VChainReactionSystem::Reset()
        │     └── VTargetLockSystem::Initialize(enemies)
        │
        ├── STEP 4 — Camera switch
        │     └── AVCameraManager::NotifyCombatStarted(BattleCenter)
        │           └── Blend from exploration camera → combat camera
        │
        ├── STEP 5 — Boss check
        │     └── If AVBossCharacter found:
        │           └── VCameraManager::NotifyBossEncounterStarted()
        │           └── BossDialogueComp::TryPlayOpeningLine() → fires OnBossDialogueLine delegate
        │                 └── BP_VHUD: play VO + subtitle via BP_VSubtitleWidget
        │
        ├── STEP 6 — Fire OnTurnQueueUpdated delegate (BlueprintAssignable)
        │     └── BP_VHUD listens → calls VTurnOrderWidget::InitializeForBattle(SortedCombatants)
        │           └── Creates BP_VTurnPortraitWidget per combatant
        │           └── OnQueueBuilt(Portraits) BIE fires → Blueprint adds to scroll panel
        │
        └── STEP 7 — Begin first turn
              └── VBattleManager::BeginNextTurn()
                    └── VCombatComponent::BeginTurn() on current combatant
                          └── OnTurnBegun delegate → VTurnOrderWidget::HandleTurnBegun()
                                └── OnTurnAdvanced(ActivePortrait) BIE fires → Blueprint animates
                                └── RefreshIntentIcons() → updates enemy telegraph icons

─────────────────────────────────
DURING COMBAT — Per-Turn Loop
─────────────────────────────────

Player's turn:
  BP_VHUD (or VPlayerController) → CreateWidget(BP_VInCombatSkillMenuWidget) → AddToViewport(30)
    └── Player hovers skill → ShowPreviewForSkill() → VSkillPreviewSystem::CalculateSkillPreview()
          └── BP_VSkillPreviewWidget: OnPreviewRefreshed(Result) BIE fires → update damage labels
    └── Player confirms skill → HandleConfirmPressed() → VSkillEffectExecutor::Execute()
          └── Damage applied → VBreakSystem::TryBreakLayer() (if attack matches shield element)
                └── If all layers broken → VStatusEffectManager::ApplyStatus(Stagger)
                      └── VChainReactionSystem::NotifySkillUsed() → checks chain condition
                            └── If chain: OnChainReactionDetected fires
                                  └── BP_VChainReactionWidget: OnChainDataReady(ChainData) BIE fires
    └── VMomentumGauge::AddMomentum() → if full: fires OnBurstBarFull → Burst Phase begins

Enemy's turn (AI):
  VEnemyAIController::SelectSkill() → sets PendingIntentType
    └── VEnemyAIDecisionTree::Evaluate() → chooses skill
          └── VSkillEffectExecutor::Execute() (same path as player)

End of each turn:
  VCombatComponent::EndTurn() → VBattleManager::HandleTurnEnded()
    └── Wait BattleManagerChainCheckDelay (0.15s) → check chains
    └── Wait BattleManagerStatusTickDelay (0.10s) → VStatusEffectManager::TickAllEffects()
          └── VBattleManager::CheckCombatEnd()

─────────────────────────────────
COMBAT END — Victory
─────────────────────────────────

All enemies HP == 0:
  VBattleManager::EndCombat(Victory)
    ├── If boss: BossCharacter->PlayDefeatDialogue(bTrueEndingEligible)
    │     └── OnBossDialogueLine fires → BP plays VO + subtitle
    ├── VBattleManager::ClearCombatState()
    │     ├── VDownedStateSystem::Shutdown()
    │     ├── VTurnOrderWidget::ClearBattle() → OnQueueCleared() BIE fires → Blueprint clears scroll panel
    │     └── VCameraManager::NotifyCombatEnded() → blend back to exploration camera
    ├── VLootManager::GenerateEncounterRewards() → builds reward list
    ├── VExperienceManager::GrantCombatXP() → fires OnXPGranted per character
    └── VGameEventDispatcher::OnCombatEnded fires
          └── BP_VHUD: CreateWidget(BP_VCombatRewardsWidget) → AddToViewport(60)
                └── OnRewardsScreenOpened(ItemRewards, GoldAmount, TotalXP) BIE fires
                      └── [12-step rewards reveal sequence plays]
                            └── OnReadyToDismiss() BIE → player presses confirm
                                  └── RemoveFromParent()
                                        └── Set Input Mode Game Only

─────────────────────────────────
COMBAT END — Defeat
─────────────────────────────────

All party HP == 0 (and Easy auto-revive used):
  VBattleManager::EndCombat(Defeat)
    └── VBattleManager::ClearCombatState()
          └── VGameFlowManager::HandleGameOver()
                └── BP_VHUD: CreateWidget(BP_VGameOverWidget) → AddToViewport(100)
                      └── Player chooses Continue (load last save) or Main Menu
```

---

## Flow 6 — Level Up

**Trigger:** `VExperienceManager::OnXPGranted` fires and XP crosses a level threshold.

```
VExperienceManager::GrantXP(Character, Amount)
  └── AVBaseCharacter::AddXP(Amount)
        └── If XP >= NextLevelXP:
              └── LevelUp()
                    ├── BaseStats.Level++
                    ├── ApplyStatGrowth() → ClassDataAsset::ApplyStatGrowth(BaseStats)
                    ├── ApplyLandmarkBonus(Level) →
                    │     Level 20: GetStatWithModifiers applies class mastery bonus (live)
                    │     Level 30: OnMasteryChoiceRequired delegate fires (protagonist only)
                    │               └── BP_VHUD: CreateWidget(BP_VMasteryChoiceWidget) → AddToViewport(55)
                    └── VGameEventDispatcher::OnLevelUp(Character, NewLevel) fires
                          └── BP_VHUD: CreateWidget(BP_VLevelUpWidget) → AddToViewport(55)
                                └── OnLevelUpDataReady(Character, NewLevel, StatDeltas) BIE fires
                                      └── [player views stat gains, presses dismiss]
                                            └── OnDismissRequested() BIE fires
                                                  └── Anim_LevelUpDismiss → RemoveFromParent()
```

---

## Flow 7 — Inn Rest Sequence

**Trigger:** Player interacts with `VInnInteractable` and confirms rest.

```
VInnInteractable::Interact_Implementation()
  └── BP_VHUD: CreateWidget(BP_VInnRestSequenceWidget) → AddToViewport(70)

VInnRestSequenceWidget — 12-step sequence:

Step 1: C++ fires OnCostConfirmation() BIE
  └── Blueprint: CreateWidget(BP_VConfirmationDialogWidget) → bind OnConfirmed/OnCancelled
        Player confirms → NotifyCostConfirmed()
        Player cancels  → NotifyCostCancelled() → C++ aborts → RemoveFromParent()

Step 2: C++ deducts gold (VCurrencyManager::SubtractGold) — automatic

Step 3: C++ fires OnPlayRestAnimation() BIE
  └── Blueprint: plays Anim_RestFade (screen fade to black + rest montage)
        On complete → NotifyRestAnimationComplete()

Step 4: C++ restores HP/MP (VInnInteractable, difficulty-scaled) — automatic

Step 5: C++ restores Waystone charges (VWaystoneSubsystem::RestoreCharges) — automatic

Step 6: C++ advances time 8 hours (VTimeSubsystem::AdvanceTime) — automatic

Step 7: C++ checks VCampfireSystem for eligible scenes — automatic

Step 8: If campfire scene eligible → C++ fires OnPlayCampfireScene(SceneID) BIE
  └── Blueprint: VDialogueManager::StartDialogue(DA_Dialogue_Campfire_<ID>)
        → companion scene plays (same as Flow 4 dialogue)
        On complete → NotifyCampfireSceneComplete()

Step 9: C++ updates quest board timers (VGuildPost) — automatic

Step 10: C++ fires OnShowCompanionSwap() BIE
  └── Blueprint: CreateWidget(BP_VPartySwapWidget) → AddToViewport(75)
        Player adjusts party → presses confirm → NotifyCompanionSwapComplete()

Step 11: C++ fires OnShowTacticalAdvisory(NextZoneID) BIE
  └── Blueprint: CreateWidget(BP_VCompanionRecommendationWidget) → AddToViewport(75)
        OnRecommendationsReady(Recommendations) BIE fires → show companion suggestions
        Player dismisses → NotifyTacticalAdvisoryDismissed()

Step 12: C++ fires OnShowSaveOffer() BIE
  └── Blueprint: CreateWidget(BP_VConfirmationDialogWidget) (reused modal)
        Player confirms → VSaveManager::SaveGame() → NotifySaveOfferComplete()
        Player skips    → NotifySaveOfferComplete() immediately

After Step 12 → C++ fires OnSequenceComplete() BIE
  └── Blueprint: Anim_InnFadeOut → RemoveFromParent()
        → Set Input Mode Game Only
```

---

## Flow 8 — Shop Interaction

**Trigger:** Player interacts with `VShopkeeperComponent` on an NPC.

```
VNPCInteractable::Interact_Implementation()
  └── VShopkeeperComponent::OpenShop()
        └── BP_VHUD: CreateWidget(BP_VShopWidget) → AddToViewport(50)
              └── Set Input Mode UI Only + Show Cursor
                    └── VShopWidget::NativeConstruct():
                          └── VShopkeeperComponent::GetFilteredInventory() → builds stock list
                                (filters by city standing + guild rank + Black Market status)
                          └── VCurrencyManager::GetGold() → currency display

Player selects item:
  SelectShopItem(ItemID)
    └── VDataRegistry::GetItem(ItemID)->GoldValue → × 2 markup → buy price
          └── OnItemDetailReady(ItemData, BuyPrice) BIE fires

Player confirms purchase:
  ConfirmPurchase()
    └── VCurrencyManager::SubtractGold(BuyPrice)
    └── VInventoryComponent::AddItem(ItemID, 1)
    └── VShopBuybackSystem::RecordSale() (for sell-back history)
    └── OnPurchaseConfirmed() BIE fires

Player sells:
  SelectPlayerItem(ItemID)
    └── VDataRegistry::GetItem(ItemID)->GoldValue × 0.5 → sell price
  ConfirmSell()
    └── VInventoryComponent::RemoveItem(ItemID, 1)
    └── VCurrencyManager::AddGold(SellPrice)
    └── VShopBuybackSystem::RecordSale()

Player closes:
  OnShopClosed() BIE fires
    └── Anim_ShopClose → RemoveFromParent()
          └── Set Input Mode Game Only + Hide Cursor
```

**Fettlewick (traveling merchant):** Same flow but `VTradeWidget` instead of `VShopWidget`.
Fettlewick pays 75% of GoldValue (vs standard 50%) — `OnNewThisVisitStockAvailable` BIE
fires with items refreshed since last visit.

---

## Flow 9 — World Map + Fast Travel

**Trigger:** Player presses Map input action.

```
VPlayerController: Map input → VGameFlowManager::OpenWorldMap()
  └── BP_VHUD: CreateWidget(BP_VWorldMapWidget) → AddToViewport(40)
        └── Set Input Mode UI Only + Show Cursor
              └── VMapRevealManager::GetAllRevealedRegions() → build revealed map
              └── VWaystoneSubsystem::GetAllUnlockedBeacons() → PopulateBeaconPins()

Player hovers zone node (0.4s delay):
  VZoneTooltipWidget::ShowTooltip(FVZoneTooltipData)
    └── OnTooltipShown(Data) BIE fires → populate hover card

Player clicks zone node:
  VZoneBiomeInfoPanel::PopulateForZone(ZoneID)
    └── VTacticalAdvisorSystem builds FVBiomePanelData
          └── OnPanelPopulated(Data) BIE fires → fill 5-section panel

Player presses Fast Travel button:
  VWorldMapWidget → CreateWidget(BP_VFastTravelWidget) → AddToViewport(45)
    └── PopulateDestinationList() BIE fires
          └── VWaystoneSubsystem::GetReachableDestinations() → list
    └── Player selects destination → ShowConfirmationPanel(Entry) BIE fires
          → Player confirms → OnFastTravelConfirmed(DestID) BIE fires
                └── VWaystoneSubsystem::ConsumeCharge()
                └── Play Anim_MapClose → RemoveFromParent()
                      └── Open Level by name (from zone data)
                            └── Flow 3 runs again in the new level
```

---

## Flow 10 — Pause Menu

**Trigger:** Player presses Pause input action during exploration or before combat.

```
VPlayerController: Pause input
  └── Set Game Paused = true
        └── BP_VHUD: CreateWidget(BP_VPauseMenuWidget) → AddToViewport(80)
              └── Set Input Mode UI Only + Show Cursor

Pause sub-screens (all created on demand, removed on back):

  Inventory:
    BP_VPauseMenuWidget → CreateWidget(BP_VInventoryWidget) → AddToViewport(81)
      └── On close: RemoveFromParent → return to pause menu

  Skills:
    → CreateWidget(BP_VSkillTreeWidget) → AddToViewport(81)

  Equipment:
    → CreateWidget(BP_VEquipmentWidget) → AddToViewport(81)
      └── Player hovers item → VLootComparisonWidget::ShowComparison() (ZOrder 82)

  Quest Journal:
    → CreateWidget(BP_VQuestJournalWidget) → AddToViewport(81)

  Codex:
    → CreateWidget(BP_VCodexWidget) → AddToViewport(81)

  Bestiary:
    → CreateWidget(BP_VBestiaryWidget) → AddToViewport(81)

  Save (from pause):
    BP_VPauseMenuWidget: OpenSaveScreen() BIE fires
      → CreateWidget(BP_VSaveLoadWidget) → AddToViewport(82)
          └── VSaveManager::SaveGame(SlotIndex) on confirm

Player unpauses (or Return to Menu):
  If SaveAndReturnToMenu(): VSaveManager::SaveGame() → VGameFlowManager::ReturnToMainMenu()
  If ReturnToMenuWithoutSaving(): VGameFlowManager::ReturnToMainMenu() directly
  If simply Resume: BP_VPauseMenuWidget → RemoveFromParent() → Set Game Paused = false
```

---

## Flow 11 — Zone Transition

**Trigger:** Player walks through a level transition trigger, or `OpenLevel` is called.

```
VZoneManager::OnZoneTransitioned(NewZoneID) fires
  └── BP_VHUD: CreateWidget(BP_VZoneTransitionWidget) → AddToViewport(90)
        └── OnPhaseChanged(FadeOut) BIE fires → Blueprint plays black-fade
              └── OnScreenFullyBlack() BIE fires → Blueprint calls NotifyReadyToLoad()
                    └── C++ loads new level (or streams new sublevel)
                          └── New level loaded → NotifyLoadComplete() called
                                └── OnPhaseChanged(FadeIn) BIE fires → Blueprint fades back in
                                      └── OnTransitionComplete() BIE fires
                                            └── RemoveFromParent()

Simultaneously with black screen:
  VChapterAnnouncementWidget (if chapter changed):
    OnPhaseChanged(BlackScreenHold) BIE fires → OnScreenFullyBlack() BIE fires
      → Blueprint shows chapter title text (OnHoldPhaseBegin BIE)
          → waits ChapterHoldSeconds
            → OnAnnouncementComplete() BIE fires → fade in continues
```

---

## Flow 12 — Save and Load

**Trigger:** VSaveManager::SaveGame() called from inn rest, pause menu, or auto-save.

```
VSaveManager::SaveGame(SlotIndex)
  └── CollectSaveData():
        ├── TActorIterator<AVProtagonist> → reads Level, XP, HP, MP, bIsShadow, CharacterName,
        │     PrimaryRace, SecondaryRace, ChosenClass, OriginChoice, SelectedMasteryBonus
        ├── TActorIterator<AVCompanion> → reads per-companion Level/XP/HP/MP
        ├── VInventoryComponent → GetAllItems(), GetGold()
        ├── VHotbarComponent → SaveToSaveData()
        ├── VQuestManager → GetAllActiveQuests(), GetAllCompletedQuests(), GetAllFlags()
        ├── VZoneManager → GetVisitedZonesForSave(), CurrentZoneID
        ├── VWaystoneSubsystem → WaystoneCharges, DiscoveredWaystoneIDs
        ├── VCompanionManager → active party, approval values
        ├── VCompanionRelationshipManager → CompanionRelationshipValues
        ├── VEquipmentEnhancementSystem → EquipmentEnhancementLevels
        ├── VUnveiledRankManager → rank, marks, quest counts
        ├── VCityStanding → CityStandingData TMap
        ├── VAchievementManager → SaveToSaveGame()
        ├── VNewGamePlusManager → NGPlusCount, bIsNewGamePlus
        ├── + 9 more subsystems (see Phase 91 notes)
        └── SaveGame object serialized → UGameplayStatics::SaveGameToSlot()

VSaveManager::LoadGame(SlotIndex)
  └── UGameplayStatics::LoadGameFromSlot()
        └── DistributeLoadedData():
              └── Same subsystems in reverse — each gets its data back
                    └── Protagonist actor restored last (level/XP/HP/shadow)
                          └── ResolveFromShadow() called if shadow already resolved
```

**Auto-save triggers:**
- Chapter transition (VGameFlowManager::HandleChapterTransition)
- First visit to a city (VZoneManager::OnZoneTransitioned when IsCity==true and not yet visited)
- Post-boss victory (VBattleManager victory path when bIsBossEncounter==true)
- Every 15 real minutes (VGameFlowManager repeating timer)

---

## Flow 13 — Dialogue Choices and Quest Flag Setting

**Trigger:** A dialogue node with choices is reached.

```
VDialogueManager::OnNodeChanged fires (node has choices)
  └── BP_VDialogueWidget: OnNodeDisplayed(Text, Name, bHasChoices=true) BIE fires
        └── Blueprint: RebuildChoiceButtons()
              └── For each choice: CreateWidget(WBP_ChoiceButton) → bind OnClicked → HandleChoiceSelected(i)

Player picks a choice:
  HandleChoiceSelected(FilteredChoiceIndex)
    └── VDialogueManager::SelectChoice(Index)
          └── If choice has a QuestFlag: VQuestManager::SetFlag(FlagName, Value)
                └── VQuestManager::EvaluateQuestConditions()
                      └── If any quest's start/complete condition now met: auto-advance quest state
                            └── VGameEventDispatcher::OnQuestUpdated fires
                                  └── BP_VQuestTrackerWidget: RefreshTracker() → OnTrackerUpdated BIE fires

          └── VDialogueManager advances to next node (loop continues)
```

---

## Flow 14 — Companion Approval and Relationship Scenes

**Trigger:** Any game event that calls `VApprovalSystem::ModifyApproval()`.

```
VApprovalSystem::ModifyApproval(CompanionID, Delta)
  └── New approval value crosses a tier threshold (Guarded→Open, Open→Trusted, Trusted→Bond, Bond)
        └── VCompanionRelationshipManager::ApplyDelta() broadcasts:
              OnRelationshipTierChanged(CompanionID_A, CompanionID_B, NewTier) delegate
                └── BP_VCampfireManager (in GameMode BeginPlay):
                      ├── Check: HasScenePlayed(SceneAssetName)?  → skip if yes
                      ├── Check: IsCompanionActive(CompanionID)?  → skip if not in party
                      ├── Check: VQuestManager::GetFlag(PrerequisiteFlag)?  → skip if not met
                      └── VCampfireSystem::QueueScene(DA_Dialogue_Campfire_<ID>)
                            └── Scene plays at next inn rest (Flow 7 Step 8)
                                  └── On scene complete: VQuestManager::SetFlag(<SceneID>_seen, 1)
```

---

## Flow 15 — Null Anchor Destruction

**Trigger:** Player completes a Null Anchor dungeon and defeats its guardian.

```
AVBossCharacter (Anchor Guardian) dies
  └── VBattleManager::EndCombat(Victory)
        └── VNullAnchorManager::NotifyAnchorDefeated(AnchorID)
              ├── VLeyLineSubsystem::RestoreSegment(AnchorID)
              │     └── Nullrift corruption recedes in that zone
              ├── VZoneManager::SetZoneNullriftLevel(AnchorZoneID, 0.0)
              │     └── NullriftStack scaling reduced in that zone
              ├── VQuestManager::SetFlag(AnchorID + "_Destroyed", 1)
              └── VGameEventDispatcher::OnNullAnchorDestroyed(AnchorID) fires
                    └── VCascadeWidget (if Cascade system active):
                          OnCascadePhaseChanged() BIE fires → update Archon team display
                    └── VMapRevealManager: reveals connected regions if conditions met
                    └── VPostBossWorldState: updates NPC schedules, unlocks new areas
```

---

## Flow 16 — True Ending Tracker

**Trigger:** Player triggers conditions throughout the game.

```
True Ending requires all 4 conditions:

Condition 1 — Kael's Ember (item):
  DA_Item_KaelsEmber in inventory → checked by VTrueEndingWidget::RefreshRows()

Condition 2 — 2+ Companion Bond Items:
  VInventoryComponent::HasItem(BondItem_<X>) for any 2 of 8 companions

Condition 3 — Noxvael Dossier delivered:
  VQuestManager::GetFlag("NoxvaelDossier_Delivered") == 1
  (set by Black Board quest BB_DossierDelivery on complete)

Condition 4 — All 9 Null Anchors destroyed:
  VNullAnchorManager::GetDestroyedCount() == 9

VTrueEndingWidget (accessible from pause menu or final chapter):
  RefreshRows() BIE fires:
    └── UpdateRowEmber(bMet) BIE
    └── UpdateRowBonds(bMet, BondCount) BIE
    └── UpdateRowDossier(bMet) BIE
    └── UpdateRowPathClear(bMet) BIE

Final chapter gate:
  VGameFlowManager::CanAccessTrueEnding()
    └── All 4 conditions → load true ending sequence
    └── Any missing → load standard ending
```

---

## Widget Lifetime Summary

| Widget | Created by | Persists | Removed by |
|--------|-----------|----------|------------|
| BP_VHUD | GameMode::BeginPlay | Entire session | Never (player screen) |
| BP_VMinimapWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VQuestTrackerWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VHotbarWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VBanterWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VCurrencyWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VSubtitleWidget | BP_VHUD NativeConstruct | Entire session | Never |
| BP_VDialogueWidget | BP_VHUD on interact | Per-dialogue | Self on OnDialogueEnded |
| BP_VInCombatSkillMenuWidget | BP_VHUD on player turn | Per-turn | Self after skill confirmed |
| BP_VTurnOrderWidget | BP_VHUD on combat start | Per-battle | Self on ClearBattle |
| BP_VCombatRewardsWidget | BP_VHUD on victory | Post-battle | Self on player dismiss |
| BP_VInnRestSequenceWidget | BP_VHUD on inn interact | Per-rest | Self on OnSequenceComplete |
| BP_VShopWidget | BP_VHUD on shop interact | Per-shop session | Self on OnShopClosed |
| BP_VWorldMapWidget | VPlayerController on map input | While map open | Self on close |
| BP_VPauseMenuWidget | VPlayerController on pause | While paused | Self on unpause/menu |
| BP_VLevelUpWidget | BP_VHUD on level up | Per level-up | Self on dismiss |
| BP_VZoneTransitionWidget | BP_VHUD on zone change | During transition | Self on complete |
| BP_VGameOverWidget | BP_VHUD on defeat | Until player choice | Self on choice |
| BP_VAccessibilityPreScreenWidget | GameMode first boot | First boot only | Self on confirm |
| BP_VChapterAnnouncementWidget | BP_VHUD on chapter change | During announcement | Self on complete |
| BP_VConfirmationDialogWidget | Various callers | Until confirmed/cancelled | Caller removes it |
| BP_VSaveLoadWidget | Main menu or pause menu | Until dismissed | Self on slot selected |
| BP_VSkillPreviewWidget | BP_VInCombatSkillMenuWidget | While skill hovered | HidePreview() called |

---

## Prototype Build Order

When building the prototype, bring systems online in this order to avoid dead dependencies:

### Milestone 1 — Game Boots and Walks Around
1. `BP_DataRegistry` — assign all item/enemy/quest DataAssets (even placeholder ones)
2. `BP_VHUD` — implement NativeConstruct, add minimap + tracker + currency
3. `BP_VProtagonist` — movement, collision, interaction radius
4. `BP_VZoneTransitionWidget` — so you can move between levels
5. `VSaveManager` — basic save/load of position and inventory
6. `VMusicCrossfadeManager` + `DA_Music_*` — audio per zone

### Milestone 2 — Talk to NPCs
7. `BP_VDialogueWidget` — OnNodeDisplayed, OnDialogueEnded
8. `VNPCInteractable` — Interact_Implementation wired
9. `BP_VConfirmationDialogWidget` — reusable modal for inn, shop, save offers
10. `VQuestManager` flag system wired to dialogue nodes

### Milestone 3 — Combat Works End to End
11. `VBattleManager` — all 7 initialization steps
12. `BP_VTurnOrderWidget` + `BP_VTurnPortraitWidget` — queue display
13. `BP_VInCombatSkillMenuWidget` — skill selection
14. `BP_VSkillPreviewWidget` — damage preview
15. `BP_VCombatRewardsWidget` — post-battle screen
16. `BP_VLevelUpWidget` — level up on XP gain

### Milestone 4 — Economy and World
17. `BP_VShopWidget` — buy/sell flow
18. `BP_VInventoryWidget` — item management
19. `BP_VEquipmentWidget` — gear slots
20. `BP_VWorldMapWidget` + `BP_VFastTravelWidget` — navigation
21. `BP_VInnRestSequenceWidget` — full 12-step rest

### Milestone 5 — Progression and Story
22. `BP_VSkillTreeWidget` — skill unlock
23. `BP_VQuestJournalWidget` — quest tracking
24. `BP_VCampfireSystem` + companion approval scenes
25. `BP_VCascadeWidget` — Null Anchor storyline
26. `BP_VTrueEndingWidget` — ending gate checker
