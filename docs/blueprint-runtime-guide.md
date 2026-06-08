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

## Runtime Concepts Glossary

These terms appear throughout every flow. Read this section once before diving in.

---

### UGameInstanceSubsystem

> **What it is:** A C++ object that is created once when the game starts and lives until the
> game exits. There is exactly one copy. Every level load, every scene change, every combat —
> the same subsystem instance is always there.
>
> **In practice:** When a flow says "VQuestManager checks a flag," that means the one
> VQuestManager that has been alive since boot. You do not create it; UE5 creates it
> automatically when the game starts.
>
> **To tweak:** Subsystem settings (like max stack sizes, timer durations) are constants in
> `VGameConstants.h`. Change them there — they affect the subsystem everywhere immediately.

---

### Delegate / BlueprintAssignable

> **What it is:** A C++ event broadcaster. One system fires the delegate; any number of other
> systems can listen and react. `BlueprintAssignable` means Blueprint can also bind to it.
>
> **In practice:** When a flow says `OnCombatEnded fires`, that is C++ broadcasting to everyone
> who subscribed. `BP_VHUD` binds to it and creates the rewards widget. VQuestManager also
> binds to it and checks quest completion. Both happen simultaneously from one fire.
>
> **To tweak:** To add a new system that reacts to combat ending, bind to
> `VGameEventDispatcher::OnCombatEnded` in your new object's BeginPlay. You do not need to
> edit VBattleManager.

---

### BlueprintImplementableEvent (BIE)

> **What it is:** A function that C++ *declares and calls* but Blueprint *defines*. Think of
> it as C++ saying "Blueprint, do your part now" without knowing what Blueprint will do.
>
> **In practice:** When a flow says `OnNodeDisplayed(Text, Name, bHasChoices) BIE fires`,
> C++ called that function. Your Blueprint's Event Graph overrides it (via the Override list).
> Blueprint decides how to display the text, animate it, whatever.
>
> **To tweak:** In your Blueprint, open the Override list (top bar → Override) and find the
> BIE name. Add your implementation there. If you do not override it, nothing happens — no
> crash, just silence.

---

### TActorIterator

> **What it is:** A C++ tool that scans all actors in the current world and returns every actor
> of a specific type.
>
> **In practice:** When a flow says `TActorIterator<AVProtagonist>`, C++ is walking through
> every actor in the level looking for the protagonist. This is how VBattleManager finds the
> player character at combat start — it does not hold a stored reference.
>
> **To tweak:** Nothing to tweak here. If actors are not found (wrong type, not spawned yet),
> C++ logs a Warning and skips gracefully.

---

### AddToViewport vs AddToPlayerScreen

> **What it is:** Two different ways to show a widget on screen.
>
> | Method | What it does | When to use |
> |--------|-------------|-------------|
> | `AddToViewport(ZOrder)` | Attached to the level viewport. Removed when the level unloads. | Menus, dialogue, in-level popups |
> | `AddToPlayerScreen(ZOrder)` | Attached to the player controller. Survives level transitions. | HUD, minimap, hotbar — anything that must persist |
>
> **To tweak:** If a widget disappears when you enter a new area, it was added to Viewport
> instead of PlayerScreen. Change the call in NativeConstruct.

---

### ZOrder

> **What it is:** A number that controls which widget appears on top when two overlap.
> Higher number = drawn on top.
>
> **In practice:** The HUD is ZOrder 0. The dialogue widget is 50 (on top of the HUD).
> The game-over screen is 100 (on top of everything). All ZOrder values are defined as
> constants in `VGameConstants.h`.
>
> **To tweak:** If a widget is hidden behind another, increase its ZOrder. Check
> `VGameConstants.h` for the existing values before picking a new number — gaps are
> intentional (e.g. 80, 81, 82 for pause sub-screens so they stack predictably).

---

### NativeConstruct

> **What it is:** The C++ equivalent of Event BeginPlay for widgets. Runs once when the
> widget is created (when `CreateWidget()` is called), before it is visible on screen.
>
> **In practice:** `BP_VHUD::NativeConstruct` creates the minimap, tracker, hotbar, and
> all other persistent child widgets. This is why those widgets are always available —
> they were all born when VHUD was born at game start.
>
> **To tweak:** If you want a widget to load data when it first appears, override
> `NativeConstruct` in Blueprint (via the Override list).

---

### CollectSaveData / DistributeLoadedData

> **What they are:** The two halves of the save system.
>
> | Function | What it does |
> |----------|-------------|
> | `CollectSaveData()` | Asks every subsystem "what's your current state?" and packs it all into a save object |
> | `DistributeLoadedData()` | Unpacks a loaded save and pushes each subsystem's data back to it |
>
> **In practice:** When you press Save, `CollectSaveData()` runs a checklist — protagonist
> stats, inventory, quest flags, companion levels, zone state, etc. — then writes the
> packed object to disk. When you load, `DistributeLoadedData()` reverses this.
>
> **To tweak:** If a new subsystem's data is not saving, it needs its own block added to
> both functions in `VSaveManager.cpp`. See Phase 91 notes in `docs/claude-phases.md`.

---

### "fires" vs "calls"

> These two words mean different things in the flow diagrams:
>
> - **fires** — a delegate or event is *broadcast*. Multiple listeners can react. Used when
>   one system notifies many others (e.g. `OnCombatEnded fires`).
> - **calls** — a direct function invocation. One caller, one function, one result (e.g.
>   `VCurrencyManager::SubtractGold()`).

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

> **Why subsystems initialize in this order:** UE5 starts all `UGameInstanceSubsystem`
> objects automatically and in no guaranteed order — but Val'Ruun's systems are designed
> so that any subsystem that *reads* data (VQuestManager, VInventoryComponent, etc.) does
> its actual data work only when `VSaveManager::DistributeLoadedData()` calls it, not during
> its own `Initialize()`. This is why VSaveManager intentionally runs last: by the time it
> distributes save data, all the other subsystems are already alive and ready to receive it.
>
> **To tweak:** If you add a new subsystem that must be ready before others, you do not need
> to change initialization order. Instead, design it to be safe with empty/default state and
> populate it from `DistributeLoadedData()` when the save loads.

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


> **What this flow does:** Runs exactly once per installation. Lets the player set
> accessibility options before they ever see a menu. After confirming, `IsFirstBoot()` is
> permanently false — this widget never appears again on that machine.
>
> **To tweak:** To add a new first-boot option (e.g. controller layout), add a BIE to
> `BP_VAccessibilityPreScreenWidget` and call `VFirstBootManager::NotifyAccessibilitySettingsConfirmed()`
> only after the new option is also handled. The confirmation writes all settings atomically.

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

> **What this flow does:** Sets up the persistent HUD layer that everything else sits on
> top of. Every other widget in the game is either a child of VHUD or is stacked above it
> using a higher ZOrder.
>
> **To tweak:**
> - To add a new permanent HUD element (e.g. a status icon bar), create the widget inside
>   `BP_VHUD NativeConstruct` using `AddToPlayerScreen(your_zorder)`.
> - To change zone music, edit the `DA_Music_*` DataAsset assigned in
>   `VMusicCrossfadeManager`'s zone bank. No C++ changes needed.
> - To change how fast day/night cycles, edit `VTimeSubsystem::DayDurationSeconds` in
>   `VGameConstants.h` (default: 24 real minutes = 1440 seconds).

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


> **What this flow does:** Every NPC interaction in the game goes through this same path.
> The key fork is: if `AmbientDialogueBankAsset` is set, the NPC plays a random one-liner
> from their bank (no UI, just a banter bubble). If `DialogueAsset` is set, the full
> dialogue tree opens.
>
> **To tweak:**
> - To change the auto-dismiss time on ambient one-liners, edit
>   `ValdruunConstants::BanterAutoDismissSeconds` in `VGameConstants.h`.
> - To add voice audio to a dialogue node, set the `VoiceLineID` field on the
>   `FVDialogueNode` in the DataAsset. Blueprint reads this in `OnNodeDisplayed()` and
>   plays the sound asset.
> - To prevent a dialogue tree from reopening after it's been seen, set a quest flag in
>   the terminal node and check `VQuestManager::GetFlag()` inside
>   `VNPCInteractable::Interact_Implementation` before calling StartDialogue.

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

> **What this flow does:** `VBattleManager` is the conductor — it does not fight, it
> organizes. It collects all combatants, sorts the turn queue, then runs an event-driven
> loop: each turn ends by firing `OnTurnEnded`, which kicks off a short delay for chain
> checks, then a delay for status ticks, then end-condition check. No Tick function runs
> during combat. Every step is a reaction to the previous step's event.
>
> **To tweak:**
> - **Turn queue sort order** — controlled by `VCombatComponent::SortTurnQueueBySPD()`.
>   Characters with higher SPD go first. SPD stat is in `FVCharacterStats`.
> - **Chain check delay** (0.15s between turn end and chain evaluation) — change
>   `BattleManagerChainCheckDelay` in `VGameConstants.h`.
> - **Status tick delay** (0.10s between chain check and status effects) — change
>   `BattleManagerStatusTickDelay` in `VGameConstants.h`.
> - **Momentum gauge fill rate** — controlled by `VDifficultySubsystem::GetBurstBarFillMultiplier()`.
>   Easy fills faster, Hard fills slower. Edit in `VDifficultySubsystem.cpp`.
> - **Adding a new combat phase event** (e.g. a round-start effect) — bind a new function
>   to `VBattleManager::OnTurnQueueUpdated` and check `CurrentRound` inside it.
> - **Enemy AI decisions** — edit `VEnemyAIDecisionTree::Evaluate()`. The decision tree
>   reads the enemy's stat loadout and current battle state; returning a different skill
>   node changes what the enemy does on their turn.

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


> **What this flow does:** Level up is entirely event-driven. `VExperienceManager` grants XP;
> `AVBaseCharacter::AddXP()` handles the level-up logic and fires `OnLevelUp` when the
> threshold is crossed; the HUD listens to that delegate and creates the level-up widget.
> These three systems never directly call each other — they communicate through the event.
>
> **To tweak:**
> - **XP required per level** — defined in `UVLevelUpData` DataAsset. Assign the asset in
>   the Character Blueprint's Class Defaults under `LevelUpDataAsset`.
> - **Stat growth per level** — edit the `StatGrowthProfile` inside the `UVClassBase`
>   DataAsset for each class. Higher grade = bigger per-level stat increase.
> - **Level 20 mastery bonus** — activates automatically in `GetStatWithModifiers()` when
>   Level ≥ 20. The bonus stat is whichever stat in the class growth profile matches
>   `MasteryPrimaryStat`. To change which stat gets the bonus, change `MasteryPrimaryStat`
>   on the class DataAsset.
> - **Level 30 mastery choice** — `OnMasteryChoiceRequired` delegate fires once. Blueprint
>   shows `BP_VMasteryChoiceWidget` (ZOrder 55). The player picks a stat; this calls
>   `SetMasteryStatChoice()` which permanently bakes the bonus into `BaseStats`.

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

> **What this flow does:** The inn rest is a 12-step C++ state machine inside
> `VInnRestSequenceWidget`. C++ does all the data work (deducting gold, restoring HP,
> advancing time) and uses BIEs to hand visual control to Blueprint at each step. Blueprint
> plays animations and creates sub-widgets, then calls `Notify*Complete()` functions to
> advance to the next step. C++ never proceeds until Blueprint tells it to.
>
> **To tweak:**
> - **Rest cost** — set the `RestCostGold` property on `VInnInteractable` in the Level
>   Blueprint or NPC Blueprint subclass. A value of 0 makes the inn free.
> - **HP/MP restore amount** — controlled by `VDifficultySubsystem::GetCampRestorePercent()`.
>   Normal/Easy = 100% (full restore). Hard = partial. Edit in `VDifficultySubsystem.cpp`.
> - **Time advanced** — `VTimeSubsystem::AdvanceTime(8 * 3600)` in Step 6 (8 hours).
>   Change the multiplier to advance a different amount.
> - **Skip the companion swap step** (Step 10) — override `OnShowCompanionSwap()` BIE
>   in Blueprint and call `NotifyCompanionSwapComplete()` immediately without creating
>   the party swap widget. The sequence advances without showing it.
> - **Add a new step** — add a new BIE to the C++ class, call it from the state machine,
>   and create a corresponding `Notify*Complete()` function. Blueprint overrides the BIE
>   and calls Notify when done.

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

> **What this flow does:** Prices are calculated live every transaction from the item's
> `GoldValue` in the DataAsset. The buy markup (×2) and sell discount (×0.5) are applied
> in C++. City standing modifies the final price further — higher standing = better prices.
>
> **To tweak:**
> - **Item base price** — set `GoldValue` on the item's DataAsset in the editor.
> - **Buy markup multiplier** (default ×2) — `ShopBuyMarkupMultiplier` in `VGameConstants.h`.
> - **Sell discount** (default 50%) — `ShopSellPercentage` in `VGameConstants.h`.
> - **Fettlewick bonus** (75%) — `FettlewickSellPercentage` in `VGameConstants.h`.
> - **Black Market items** — add item FNames to `BlackMarketStockIDs` on the shopkeeper's
>   `VShopkeeperComponent`. They only appear for players at Unveiled Rank `BlackMark`.
> - **Shop stock variety** — assign `ShopStockIDs` (standard) or `SecretStockIDs`
>   (Revered standing only) on `VShopkeeperComponent`. All are FName arrays in Class Defaults.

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


> **What this flow does:** The world map reads from two subsystems: `VMapRevealManager`
> (which zones the player has visited/unlocked) and `VWaystoneSubsystem` (which fast-travel
> beacon pins to show). Fast travel consumes one Waystone charge; charges restore on inn rest.
>
> **To tweak:**
> - **Default Waystone charges** — `WaystoneDefaultCharges` in `VGameConstants.h` (default: 6).
> - **Fast travel hover delay** (0.4s before tooltip shows) — `ZoneTooltipHoverDelaySeconds`
>   in `VGameConstants.h`.
> - **Zone tooltip content** — populated from `FVZoneTooltipData` built in
>   `VTacticalAdvisorSystem`. Edit what fields are read there to add new tooltip lines.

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

> **What this flow does:** `Set Game Paused = true` in UE5 freezes all Actor Tick and
> physics. Widgets still update (they are not actors). This is why the pause menu is fully
> interactive while the game world is frozen.
>
> **To tweak:**
> - **Add a new pause sub-screen** — add a button to `BP_VPauseMenuWidget`, create the new
>   widget with a ZOrder of 81, remove it on back-press. Follow the Inventory pattern.
> - **Save slot count** (default 3 manual + 1 auto) — change `SaveSlotCount` in
>   `VGameConstants.h` and update `BP_VSaveLoadWidget` slot row count to match.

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


> **What this flow does:** The transition widget blacks out the screen so the level load
> happens invisibly. `BP_VHUD` persists through the load (it's on PlayerScreen), which
> is why the minimap, tracker, and HUD elements are already in place when the fade-in
> completes. You never see a "loading" black flash because the widget holds the screen.
>
> **To tweak:**
> - **Fade duration** — edit `Anim_ZoneFade` in `BP_VZoneTransitionWidget` by adjusting
>   the keyframe times in the Animation panel.
> - **Chapter announcement hold time** — `ChapterHoldSeconds` in `VGameConstants.h`.
> - **Chapter announcement trigger** — `VGameFlowManager::HandleChapterTransition()` checks
>   `CurrentChapterIndex` against the save data. To add a new chapter, add an entry to the
>   chapter data table in the editor.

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

> **What this flow does:** `CollectSaveData` is a snapshot — it reads the current live state
> of every subsystem and packs it into a `UVValdruunSaveGame` object (a UE5 serializable
> class). UE5 then writes this object to disk. On load, `DistributeLoadedData` pushes each
> subsystem's data back to it in the right order. The protagonist is always restored last
> because some restoration steps (shadow resolution, mastery state) depend on stats already
> being correct.
>
> **To tweak:**
> - **Auto-save interval** (default 15 min) — `AutoSaveIntervalSeconds` in `VGameConstants.h`.
> - **Manual save slot count** — `SaveSlotCount` in `VGameConstants.h`.
> - **Adding a new field to save** — add the field to `FVProtagonistSaveData` (or
>   `FVWorldSaveData`) in `VValdruunSaveGame.h`, then add a collect block and a distribute
>   block in `VSaveManager.cpp`. See Phase 91 notes for the exact pattern.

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

> **What this flow does:** Quest flags are the backbone of Val'Ruun's progression. A flag is
> just a name+number pair (e.g. `"MillerChoice" = 2`). Dialogue nodes can set flags; quests
> check flags to determine if they should start, advance, or complete. Nothing is hardcoded
> — every narrative branch is a flag comparison.
>
> **To tweak:**
> - **Add a new quest trigger from dialogue** — on the `FVDialogueNode`, set `QuestFlagName`
>   and `QuestFlagValue`. When the player picks that choice, VQuestManager auto-evaluates.
> - **Check the value of a flag in Blueprint** — call `VQuestManager::GetFlag(FlagName)` via
>   the Blueprint Query Library (`VBlueprintQueryLibrary`). It returns 0 if the flag was
>   never set.
> - **Multi-value flags** (like MillerChoice 1/2/3) — use `GetFlag() == 1`, `== 2`, etc.
>   to branch in Blueprint. These are int32, so you can store up to any integer value.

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

> **What this flow does:** The approval system is passive — it runs in the background
> whenever the player makes dialogue choices, completes quests, or acts in ways companions
> react to. When approval crosses a tier threshold, `OnRelationshipTierChanged` fires.
> `BP_VCampfireManager` (a persistent Blueprint in the game level) listens to this delegate
> and queues the appropriate scene for the next inn rest.
>
> **To tweak:**
> - **Approval thresholds** (how much approval to reach each tier) — edit
>   `ApprovalTierThresholds` in `VCompanionRelationshipManager`.
> - **Approval delta per action** — set on individual `FVDialogueNode` entries
>   (`ApprovalDelta` field) or in gameplay code when specific events happen.
> - **Prerequisites for a scene** — set the `RequiredQuestFlag` on the campfire scene
>   registration in `BP_VCampfireManager::BeginPlay`. The scene won't queue until the
>   flag is met, even if approval threshold is already past.
> - **Pair scene condition** — pair scenes trigger when EITHER companion reaches the
>   tier threshold. The `OnRelationshipTierChanged` delegate fires once per direction
>   (A→B and B→A are separate fires). Your Blueprint should gate on the first fire only,
>   using `HasScenePlayed()` as the guard.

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

> **What this flow does:** Destroying a Null Anchor is one of the few events that cascades
> through five separate systems simultaneously (ley line corruption, zone nullrift level,
> quest flags, cascade widget, map reveal). `VGameEventDispatcher::OnNullAnchorDestroyed`
> is what connects them — each system binds to this one delegate independently.
>
> **To tweak:**
> - **Corruption level after destruction** — `VZoneManager::SetZoneNullriftLevel(id, 0.0)`
>   resets to 0. To make a zone only partially cleansed, pass a value like 0.3 instead.
> - **Unlocking a new area after anchor** — add a `VMapRevealManager::RevealRegion()` call
>   or a `VQuestManager::SetFlag()` inside `VPostBossWorldState::HandleAnchorDestroyed()`.
> - **NPC schedule change after anchor** — add a schedule exception in
>   `VNPCScheduleExceptionSystem` keyed to the `"{AnchorID}_Destroyed"` flag.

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

> **What this flow does:** The True Ending tracker is purely a checklist display — it does
> not control the ending itself. `VGameFlowManager::CanAccessTrueEnding()` is the actual
> gate at the final chapter. The widget just shows the player their progress toward it.
>
> **To tweak:**
> - **Bond item count required** (default 2) — change the `>= 2` comparison in
>   `VTrueEndingWidget::RefreshRows()` to require more or fewer companions bonded.
> - **Adding a 5th condition** — add a new BIE (`UpdateRowNewCondition(bMet)`) to
>   `VTrueEndingWidget`, add the check in `CanAccessTrueEnding()`, and wire the new row
>   in Blueprint.
> - **Dossier quest** — `NoxvaelDossier_Delivered` is set by the Black Board quest
>   `BB_DossierDelivery`. The player must complete this quest via the Black Market
>   (requires Unveiled Rank `BlackMark`). This is intentional — True Ending requires
>   engaging with the guild rank system.

---

## Flow 17 — Skill Preview Panel (Pre-Confirm)

**Trigger:** Player hovers over or selects a skill in the in-combat skill menu while it is their turn.

```
Player navigates to a skill in BP_VInCombatSkillMenuWidget
  └── VInCombatSkillMenuWidget::OnSkillHighlighted(SkillNode, TargetArray)
        └── VSkillPreviewWidget::ShowPreviewForSkill(SkillNode, TargetArray)
              ├── Guard: GetBattleState() == EVBattleState::AwaitingInput (no-op if not player's turn)
              └── VSkillPreviewSystem::CalculateSkillPreview(SkillNode, Attacker, Targets)
                    ├── VDamageCalculator::CalculateDamage(bIsCritical=false) → ProjectedDamageMin
                    ├── VDamageCalculator::CalculateDamage(bIsCritical=true) → ProjectedDamageMax
                    ├── VBreakSystem::ShieldLayers.Contains(SkillElement) → ShieldLayersWouldBreak
                    └── returns FVSkillPreviewResult

VSkillPreviewWidget receives FVSkillPreviewResult:
  └── OnPreviewRefreshed(Result) BIE fires
        ├── DamageSection: GetDamageRangeText() → "XX – YY"
        ├── EffectivenessLabel: GetElementEffectivenessText() → "WEAK!" / "RESIST" / ""
        ├── BreakSummaryLabel: GetBreakSummaryText() → "Breaks 2 Shield(s) — STAGGER"
        ├── HealSection: visible if bIsHealSkill → heal estimate text
        └── StatusSection: visible if bHasStatusEffect → status name + duration

Player navigates away / closes menu / turn ends:
  └── VSkillPreviewWidget::HidePreview()
        └── OnPreviewHidden() BIE fires → Set Visibility Hidden
```

> **What this flow does:** Gives the player a read-only damage estimate before committing
> to an action — core to the "read-and-react" combat design. `VSkillPreviewSystem` is a
> stateless UObject: it runs the math once per query and discards the result. All persistent
> display state lives in the widget.
>
> **To tweak:**
> - **Which skills show a preview** — `ShowPreviewForSkill` guards on
>   `GetBattleState() == AwaitingInput`; skills that trigger cutscenes or have no
>   quantifiable effect can return `FVSkillPreviewResult{bIsValid=false}` from
>   `CalculateSkillPreview` to suppress the panel.
> - **Damage range spread** — min = normal hit, max = critical hit. To widen the range
>   (show more uncertainty), multiply min by 0.85 before displaying.
> - **Preview panel position** — ZOrder 31, positioned at `(-590, -200)` in the wiring
>   guide layout tree. Change the Canvas Panel Slot position to move it relative to the
>   skill menu.

---

## Flow 18 — Dungeon Zone Lock Gate

**Trigger:** Player attempts to enter a locked dungeon zone.

```
Player walks into VDungeonZone boundary trigger
  └── VDungeonZone::OnZoneBoundaryOverlap(OtherActor)
        ├── Guard: bIsLocked == true && LockFlagID != NAME_None
        └── VQuestManager::GetFlag(LockFlagID) == 0 (zone is locked)
              ├── OnDungeonZoneLocked(ZoneName, LockFlagID) BIE fires
              │     └── Blueprint implements: rattle door SFX + "Requires: {quest name}" UI prompt
              └── RETURN (OnDungeonZoneEntered does NOT fire)

        OR: GetFlag(LockFlagID) > 0 (zone is unlocked)
              └── OnDungeonZoneEntered(ZoneName) fires normally
                    └── VDungeonManager / streaming proceeds as usual

Later: player completes the unlock quest
  └── VQuestManager::SetFlag(LockFlagID, 1)
        └── No automatic re-trigger — player must walk into the boundary again
              └── GetFlag check now returns 1 → zone enters normally
```

> **What this flow does:** Provides a data-driven dungeon gate: designers set `bIsLocked=true`
> and `LockFlagID` on a `VDungeonZone` actor in the editor; no C++ change required. The
> flag name is arbitrary — it just needs to be set to 1 by whichever quest completes the
> unlock.
>
> **To tweak:**
> - **Lock flag** — set `LockFlagID` on the `AVDungeonZone` actor in the editor to any
>   quest flag name (e.g. `"Quest_ElderBram_Complete"`). The zone unlocks the moment that
>   flag is set to 1 by `VQuestManager::SetFlag()`.
> - **Door rattle / hint VO** — implement `OnDungeonZoneLocked` BIE in `BP_VDungeonZone`.
>   C++ only calls the BIE; all audio/visual feedback is Blueprint's responsibility.
> - **Soft lock protection** — if `VSoftLockManager` has already flagged the player as
>   soft-locked in this zone, you may want `OnDungeonZoneLocked` to also call
>   `VSoftLockManager::NotifySoftLock()` so a hint is offered.

---

## Widget Lifetime Summary

> **How to read this table:**
> - **Created by** — which object calls `CreateWidget()` for this widget.
> - **Persists** — how long the widget stays alive after creation.
> - **Removed by** — what calls `RemoveFromParent()` to destroy it.
>   - "Never" = added to PlayerScreen; it lives for the entire play session and is
>     never explicitly removed (UE5 destroys it when the game closes).
>   - "Self" = the widget removes itself (e.g., plays a close animation, then calls
>     `RemoveFromParent()` in the animation's Finished event).
>   - "Caller removes it" = the widget that created it is responsible for cleanup.
>
> **ZOrder** reminders: higher number = drawn on top. Full list in `VGameConstants.h`.
> HUD is 0 → in-combat is 30 → dialogue/shop is 50 → pause is 80 → game over is 100.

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

---

## Flow 19 — Enemy HP Bar Update Chain

**Trigger:** Any skill or action resolves damage or healing on an enemy during combat.

**Full event chain:**
```
VSkillEffectExecutor::Execute()
  → modifies BaseStats.CurrentHP on the target
  → calls VBattleManager::NotifyActionResolved(Element, Status, Attacker, Target)

VBattleManager::NotifyActionResolved()
  → records to VChainReactionSystem
  → if Target is AVBossCharacter:
      → OnBossHPChanged.Broadcast(CurrentHP, MaxHP)
      → VHUD Blueprint HandleBossHPChanged()
        → VBossHPBarWidget::UpdateBossHP(CurrentHP, MaxHP)
        → BIE OnBossHPUpdated → HPBar.Percent animates
  → else if Target is AVEnemyCharacter:
      → AVEnemyCharacter::RefreshHPBar()
        → HPBarWidget->UpdateHP(CurrentHP, MaxHP)
        → BIE OnHPUpdated → HPBar.Percent animates (0.25 s lerp)
```

**Shield-break sub-chain (all layers depleted):**
```
VBattleManager::NotifyBreakCompleted(Attacker, Target)
  → VMomentumGauge::AddMomentum(MomentumOnBreak)
  → if Target is AVEnemyCharacter (non-boss):
      → NotifyHPBarShieldBroken(0)   ← all icons grey out
      → NotifyHPBarStaggered(true)   ← orange pulse overlay
  → if Target is AVBossCharacter:
      → OnBossHPChanged.Broadcast()  ← VHUD calls NotifyShieldLayerBroken(0) + SetBossStaggered(true)
```

**Stagger end sub-chain:**
```
VBattleManager::TickEndOfTurnEffects()
  → VStatusEffectManager ticks stagger duration
  → on stagger expired: Blueprint calls NotifyHPBarStaggered(false) on the enemy
    or SetBossStaggered(false) on VBossHPBarWidget via VHUD
```

**To tweak:**
- HP bar lerp speed: change the lerp duration in `OnHPUpdated` Blueprint implementation (default 0.25 s enemies, 0.4 s boss)
- Bar world height: adjust `EnemyHPBarWorldOffsetZ` in `VGameConstants.h` (default 120 world units)
- Boss bar viewport Y position: change Canvas Panel slot `Position Y` in WBP_BossHPBar (default −8 from bottom)
- Boss bar Z-order: change `BossHPBarWidgetZOrder` in `VGameConstants.h` (default 16)
- Shield icon count: driven by `TotalShieldLayers` set in `InitFromEnemy` / `InitFromBoss` — no code change needed; comes from enemy DataAsset's `BaseShieldElements.Num()`

---

## Flow 20 — Boss Phase Transition Dot Update

**Trigger:** Boss HP drops below a phase threshold; `AVBossCharacter::ExecutePhaseTransition()` fires.

**Full event chain:**
```
VBattleManager::BeginNextTurn()
  → VCombatComponent::BeginTurn(Boss)
  → VBossCharacter::CheckPhaseTransition()   (called by VEnemyAIController on boss turn)
    → HP% below threshold → ExecutePhaseTransition(NewPhaseIndex)
      → BossDialogueComp->TryPlayPhaseTransitionLine(NewPhaseIndex)
      → OnPhaseTransition(NewPhaseIndex) BIE fires in Blueprint

VHUD Blueprint (bound to VBattleManager::OnTurnStarted):
  → Cast ActiveCombatant to AVBossCharacter succeeds?
    → Read CurrentPhaseIndex
    → If changed from LastKnownPhase:
        → BossHPBarRef->NotifyPhaseTransition(NewPhaseIndex)
          → BIE OnBossPhaseChanged(NewPhaseIndex, TotalPhases) fires
          → Blueprint fills current dot, hollows future dots
          → Brief pop animation on the newly filled dot
        → Update LastKnownPhase
```

**To tweak:**
- Phase dot size/spacing: modify the dot image widget size in WBP_BossHPBar (default 10×10, spacing 6px)
- Phase dot colors: filled = accent gold (#C8A84B recommended), hollow = dark grey with gold border
- Pop animation: scale 1.0 → 1.4 → 1.0 over 0.3 s on the newly filled dot
- NG+ phase (4th dot): appears automatically when `TotalPhases = 4` is set via `SetTotalPhases(4)` in VHUD — no widget changes needed

---

## Flow 21 — Enchantment Apply Chain (Phase 101)

**Trigger:** Player selects an enchantment in WBP_EnchantmentPanel and confirms.

```
WBP_EnchantmentPanel::ConfirmApply()
  │
  ├─ VEnchantmentSystem::CanApplyEnchantment() — validates slots/type/level/gold
  │
  ├─ VCurrencyManager::SpendGold(GoldCost)
  │
  ├─ VEnchantmentSystem::ApplyEnchantment()
  │   └─ AppliedEnchantments[ItemKey].Add(EnchantmentAsset)
  │   └─ Broadcasts OnEnchantmentApplied
  │
  ├─ VStatRecalculationSystem::RecalculateAll(Protagonist)
  │   └─ Stage 2: VEquipmentComponent::GetAggregateStatBonuses()
  │       └─ VEnchantmentSystem::GetEnchantmentStatBonuses(WeaponFName)
  │       └─ VEnchantmentSystem::GetEnchantmentStatBonuses(ArmorItemID)
  │       └─ Returns summed FVEquipmentStatBonuses (base + enhancement + enchantment)
  │
  └─ BIE: OnEnchantmentConfirmed(AppliedEnchantment) → Blueprint plays apply animation
```

**Enchantment stat contribution breakdown:**
- `EVEnchantmentType::Imprint` → adds to `ATKBonus + MAGBonus`
- `EVEnchantmentType::Weave` → adds to whichever stat `WeaveStatTag` names (ATK/DEF/MAG/RES/SPD/MaxHP/MaxMP)
- `EVEnchantmentType::Binding` → adds to `RESBonus`

**To tweak:**
- Gold cost: set `GoldCost` in the enchantment's DataAsset (DA_Enchant_*)
- Hired enchanter markup: `EnchantmentHiredEnchanterCostMultiplier` (×2.0 in VGameConstants.h)
- Max slots per item: set `MaxEnchantmentSlots` (0–3) on each UVWeaponData or UVArmorData DataAsset
- Hard cap across all items: `EnchantmentMaxSlotsHardCap = 3` in VGameConstants.h

---

## Flow 22 — Bond Recipe Auto-Learn (Phase 101)

**Trigger:** Companion personal quest completes, broadcasting `FOnPersonalQuestCompleted`.

```
VPersonalQuestTracker::CompletePersonalQuest(CompanionID, RewardRecipeID)
  └─ Broadcasts OnPersonalQuestCompleted(CompanionID, RewardRecipeID)

VCraftingSystem::HandlePersonalQuestCompleted(CompanionID, RewardRecipeID)
  │
  ├─ BondItemRecipeRegistry.Find(RewardRecipeID) → UVRecipeData*
  │
  └─ LearnRecipe(RecipeData) → KnownRecipes.Add(RecipeID, RecipeData)
      └─ Broadcasts OnRecipeLearned(RecipeID)
          └─ VCraftingMenuWidget refreshes recipe list automatically
```

**Prerequisite:** `BP_DataRegistry::BeginPlay` must call
`VCraftingSystem::RegisterBondItemRecipe(RewardRecipeID, DA_Recipe_*)`
for each companion arc before any personal quest can complete.

---

## Flow 23 — Combat Speed Change Chain (Phase 106)

**Trigger:** Player presses the speed button (or calls `CycleSpeed()` on VBattleManager/VCombatSpeedWidget).

```
Player presses SpeedButton (WBP_CombatSpeedWidget)
  │
  ├── CycleSpeed() called
  │     ├── VGameSpeedManager::GetRawMultiplier(Combat) → current raw speed
  │     ├── Find next step in CombatSpeedSteps[] (1.0→2.0→3.0→1.0)
  │     └── VGameSpeedManager::SetSpeedMultiplier(Combat, NextSpeed)
  │           │
  │           └── OnGameSpeedChanged.Broadcast(Combat, NewEffectiveMultiplier)
  │                 │
  │                 ├── VCombatSpeedWidget::HandleGameSpeedChanged
  │                 │     ├── (no lock transition) → no BIE fires
  │                 │     ├── OnSpeedChanged(NewMultiplier) BIE → label refresh
  │                 │     └── OnCombatSpeedChanged.Broadcast(NewMultiplier)
  │                 │
  │                 └── (any other OnGameSpeedChanged listeners — e.g. VAnimationStateComponent)
  │
  └── New speed is stored — takes effect from the NEXT SetTimer call in VBattleManager
        │
        └── Next HandleTurnEnded() fires:
              ├── ChainCheckDelay = BattleManagerChainCheckDelay / CombatSpeed
              └── StatusTickDelay = BattleManagerStatusTickDelay / CombatSpeed
              (Both clamped to CombatSpeedMinDelay = 0.05s)
```

**Locked Moment Sub-flow (e.g. boss phase transition starts):**

```
VBossCharacter::ExecutePhaseTransition()
  └── VGameSpeedManager::NotifyLockedMomentStarted("BossPhaseTransition")
        └── OnGameSpeedChanged.Broadcast(Combat, 1.0)  ← effective is now forced to 1.0
              └── VCombatSpeedWidget::HandleGameSpeedChanged
                    ├── bIsLockedNow = true, bWasLockedLastFrame = false
                    ├── OnSpeedLocked() BIE → button dimmed
                    └── OnSpeedChanged(1.0) → label shows "1×" during lock

Lock ends:
VBossCharacter (or caller) → NotifyLockedMomentEnded("BossPhaseTransition")
  └── OnGameSpeedChanged.Broadcast(Combat, PlayerRawSpeed)  ← effective resumes
        └── VCombatSpeedWidget::HandleGameSpeedChanged
              ├── bIsLockedNow = false, bWasLockedLastFrame = true
              ├── OnSpeedUnlocked() BIE → button restored
              └── OnSpeedChanged(PlayerRawSpeed) → label shows "2×" or "3×" again
```

**Key rules:**
- Speed changes take effect on the NEXT timer set, not mid-timer — changing from 1× to 2× mid-chain-check does not accelerate the current check; it affects the next turn
- During a lock, `SetSpeedMultiplier()` still saves the new raw value, but `GetEffectiveMultiplier()` returns 1.0 — so queuing up a speed change during Burst Phase works correctly
- `NotifyLockedMomentStarted` is re-entrant (counter-based); speed only resumes when ALL locks end

---

## Flow 24 — Quest Waypoint System (Phase 107)

### Objective-to-Compass Chain

```
Player tracks quest / objective advances
  │
  ▼
VQuestManager::SetTrackedQuest() or CompleteObjective()
  → broadcasts OnTrackedQuestChanged(QuestID)
  │
  ▼
UVQuestWaypointSubsystem::HandleTrackedQuestChanged(QuestID)
  → GetActiveObjectiveIndex(QuestID)           ← reads current incomplete objective
  → GetQuestData(QuestID)->ObjectiveLocations[index]
  → TransitionToWaypoint(WaypointActorID, ZoneID, ZoneHint)
     │
     ├── Deactivate old AVQuestWaypointActor (disable sphere)
     ├── TActorIterator finds new actor by WaypointID tag
     ├── ActivateWaypoint() on new actor (enable sphere overlaps)
     ├── Bind OnProximityReached delegate
     └── Broadcast OnActiveWaypointChanged(NewWaypointID, ZoneID)
           │
           ▼
      UVQuestWaypointWidget::HandleActiveWaypointChanged()
        → Restart CompassUpdateTimerHandle (0.1 s repeating)
        → TickCompassUpdate() immediately
           │
           ├── Compare WaypointZoneID vs VZoneManager::GetCurrentZoneID()
           │
           ├── [Same zone] → OnArrowModeActivated() BIE
           │                  → OnCompassArrowUpdated(angle, distance) BIE
           │                     every 0.1 s
           │
           └── [Different zone] → OnHintModeActivated(ZoneHintName) BIE
```

### Proximity Reached Chain

```
Protagonist walks into ProximitySphere radius
  │
  ▼
AVQuestWaypointActor::HandleProximityOverlap()
  → Checks OtherActor IsA<AVProtagonist>()
  → Broadcasts OnProximityReached(WaypointID)
  │
  ▼
UVQuestWaypointSubsystem::HandleWaypointProximityReached()
  → Re-broadcasts OnWaypointProximityReached(WaypointID)
  │
  ▼
UVQuestWaypointWidget::HandleProximityReached()
  → Fires OnProximityReached() BIE
     → Blueprint: Play ProximityPulse animation + SFX_Waypoint_Arrived
```

### No-Waypoint Objective

```
OnTrackedQuestChanged fires
  → ObjectiveLocations[index].WaypointActorID == NAME_None
  → TransitionToWaypoint(NAME_None, ...)
  → Broadcasts OnActiveWaypointChanged(NAME_None, NAME_None)
  → Widget::HandleActiveWaypointChanged
     → Clears timer
     → Fires OnWaypointHidden() BIE → compass hidden
```

**Key rules:**
- Every placed `AVQuestWaypointActor` must have the `"QuestWaypoint"` actor tag — without it, `TActorIterator` in `FindWaypointActorByID()` will skip it
- `ObjectiveLocations` is parallel with `ObjectiveIDs` — index 0 is the first objective, index 2 is the third; mismatched array lengths cause silent misses (shorter array = no waypoint for trailing objectives)
- `WaypointZoneID == NAME_None` means "no zone restriction" → always show the arrow (useful for objectives accessible from any zone)
- The compass angle is computed in 2D (XY plane) from protagonist forward vector — it correctly handles walking backwards or strafing

---

## Flow 25 — Camp Rest Sequence (Phase 108)

### Trigger
Player selects "Make Camp" from pause menu or campfire interactable →
`BP_VHUD` creates `WBP_CampRestWidget` → `NativeConstruct` caches `UVCampRestSystem`

### Confirm path

```
Player clicks "Make Camp" button
  → WBP_CampRestWidget::ConfirmRest()
      → UVCampRestSystem::CanRest()              [gates: battle, safe zone, dungeon]
      → OnRestConfirmed BIE                       [Blueprint: disable buttons, night fade]
      → UVCampRestSystem::BeginCampRest()
          → OnCampRestBegun.Broadcast()           [Blueprint: campfire ambience, night sky]
          → RestorePartyHPMP(RestorePercent)      [60%/40% by difficulty, CeilToInt]
          → RollAndTriggerDawnEncounter(ZoneID)
              → FRandRange(0,1) vs chance         [20% normal / 35% Nullborn]
              → GetRandomEncounterForZone(ZoneID) [filters registered assets by ZoneGroupID]
              → UVEncounterManager::InitiateEncounter(EncounterData, BattleCenter)
              → UVCurrencyManager::AddGold(gold)  [12–40 Vethri dawn reward]
          → OnCampRestComplete.Broadcast(bHadDawnEncounter, GoldFound)
  → HandleCampRestComplete(bHad, Gold)
      → RemoveDynamic (one-shot)
      → OnRestComplete BIE(bHad, Gold)            [Blueprint: dawn fade, gold popup, remove widget]
```

### Cancel path

```
Player clicks "Cancel"
  → WBP_CampRestWidget::CancelRest()
      → RemoveFromParent()
      → NativeDestruct() → RemoveDynamic from OnCampRestComplete
```

### Peaceful dawn (no encounter)

```
Roll >= threshold  →  RollAndTriggerDawnEncounter returns false, GoldOut = 0
  → OnCampRestComplete(false, 0)
  → OnRestComplete BIE(false, 0)  — Blueprint plays quiet dawn, no encounter banner
```

### Dawn ambush path

```
Roll < threshold  →  VEncounterManager::InitiateEncounter fires
  → VBattleManager::HandleEncounterInitiated
  → Combat begins (enemy-first turn, AmbushChance = 1.0)
  → OnRestComplete BIE(true, GoldFound)  — Blueprint shows "Ambush!" banner
```

### No eligible encounters (zone has no registered assets)

```
GetRandomEncounterForZone() → nullptr
  → RollAndTriggerDawnEncounter returns false (graceful skip)
  → Peaceful wakeup even if dice said encounter
  → Log Warning: "No registered non-boss encounters for zone..."
  → Fix: call RegisterEncounterAsset() in BP_DataRegistry for this zone
```

---

## Flow 26 — Stagger Celebration Chain (Phase 109)

Full event flow from shield break to celebration end.

### Stagger celebration triggered by skill hit

```
VSkillEffectDamage resolves hit
  → VBreakSystem::TryBreakLayer(AttackElement) returns true
  → VSkillEffectDamage calls:
      BattleManager->NotifyBreakCompleted(Attacker, Target, AttackElement)

VBattleManager::NotifyBreakCompleted:
  → Casts Target to AVEnemyCharacter → EnemyTarget->NotifyHPBarShieldBroken(RemainingLayers)
  → If RemainingLayers == 0:
      EnemyTarget->NotifyHPBarStaggered(true)          // VEnemyHPBarWidget blink
  → If CachedStaggerCelebration valid AND RemainingLayers == 0:
      FVStaggerCelebrationParams built:
        .Target            = Target
        .LastBreakElement  = BreakElement (forwarded from skill)
        .TotalShieldCount  = BreakSystem->GetBaseShieldCount()
      CachedStaggerCelebration->TriggerCelebration(Params)

VStaggerCelebrationSystem::TriggerCelebration:
  → If bCelebrationActive (double-stagger chain): extend timer, skip re-lock
  → Else:
      VGameSpeedManager->NotifyLockedMomentStarted("StaggerCelebration")
      bCelebrationActive = true
      OnStaggerCelebrationStarted.Broadcast(Target, TotalShieldCount, BreakElement)
      SetTimer(CelebrationTimerHandle, 0.6 s, OnCelebrationTimerFired)

VHUD Blueprint HandleStaggerCelebrationStarted fires:
  → SpawnSystemAtLocation(NS_ShieldShatter, Target.Location, scale)
  → SetScalarParameterValue(MPC_CombatPostProcess, "RadialBlurIntensity", 0.35)
  → PlayWorldCameraShake(BP_CameraShake_StaggerHit, scale)
  → PlaySoundAtLocation(SFX_Shield_Shatter)
```

### Timer fires (0.6 s later)

```
OnCelebrationTimerFired:
  → VGameSpeedManager->NotifyLockedMomentEnded("StaggerCelebration")
  → OnStaggerCelebrationEnded.Broadcast(Target)
  → bCelebrationActive = false; ActiveCelebrationTarget.Reset()

VHUD Blueprint HandleStaggerCelebrationEnded fires:
  → SetScalarParameterValue(MPC_CombatPostProcess, "RadialBlurIntensity", 0.0)
```

### Combat end mid-celebration (ForceEndCelebration path)

```
VBattleManager::ClearCombatState:
  → CachedStaggerCelebration->ForceEndCelebration()

VStaggerCelebrationSystem::ForceEndCelebration:
  → If !bCelebrationActive: no-op
  → Else:
      ClearTimer(CelebrationTimerHandle)
      VGameSpeedManager->NotifyLockedMomentEnded("StaggerCelebration")
      OnStaggerCelebrationEnded.Broadcast(ActiveCelebrationTarget.Get())
      bCelebrationActive = false; ActiveCelebrationTarget.Reset()

VHUD Blueprint HandleStaggerCelebrationEnded fires (same handler):
  → SetScalarParameterValue("RadialBlurIntensity", 0.0)
  → Cleans up any in-flight VFX
```

### Double-stagger during chain reaction (reentrancy path)

```
First stagger:  TriggerCelebration → locked, timer set for 0.6 s
Second stagger: TriggerCelebration → bCelebrationActive == true
  → GetTimerRemaining → new duration = Max(0.6, remaining + 0.2 s)
  → ClearTimer + SetTimer with extended duration
  → OnStaggerCelebrationStarted.Broadcast again (Blueprint spawns extra particles)
  → VGameSpeedManager NOT called again (already locked)
```

**Key rules:**
- `NotifyBreakCompleted` only triggers celebration when `RemainingLayers == 0` — partial
  shield breaks do NOT trigger celebrations (only full stagger does)
- `GetBaseShieldCount()` returns difficulty-adjusted count (set at battle start by
  `InitializeShields()`) — this is the correct "how impressive was this break" signal
- The locked moment name is `"StaggerCelebration"` — if VGameSpeedManager logs a
  "Locked moment ended but not started" warning, the ForceEndCelebration was called
  without a matching TriggerCelebration; investigate double-clear paths
