# Valdruun — Completed Phase Reference

This file is the per-phase implementation record for Claude Code.
It is imported by CLAUDE.md via `@docs/claude-phases.md`.

**Phase archives (read only when modifying a finalized system):**
- Phases 1–10: `docs/claude-phases-archive-1-10.md` — foundation, combat math, world subsystems, save, UI base, input
- Phases 11–25: `docs/claude-phases-archive-11-25.md` — game flow, enemy AI, dialogue, audio, pets, XP, camera, interaction, party swap, minimap, achievements, bestiary, memory stones, codex, spawn
- Phases 26–40: `docs/claude-phases-archive-26-40.md` — NPC system, loot, shops, currency, rewards screens, character creation, formation, skill menus, chain reactions, skill states, zones, dungeons, map reveal, Null Anchors, Cascade finale

**How to add a new phase:** Copy the template below and append it before the
closing comment at the bottom. Then update CLAUDE.md in two places:
  1. "Current Build Status" — update the phases complete line + file count
  2. "DO NOT RECREATE" — add new file paths

**Archive rule:** Every 15 completed phases, move the oldest 15 phase entries from this
file into a new `docs/claude-phases-archive-<X>-<Y>.md`, update both archive lists above,
and update the CLAUDE.md archive reference block.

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

### Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks

**New files:**
- `Source/VGame/UI/VQuestTrackerWidget.h/.cpp`
- `Source/VGame/UI/VSubtitleWidget.h/.cpp`
- `Source/VGame/Core/VPlatformManager.h/.cpp`

**Modified files:**
- `VTypes.h` — Phase 69 block added: `EVPlatformType`
- `VGameConstants.h` — Phase 69 constants block added
- `Quests/VQuestManager.h/.cpp` — `SetTrackedQuest`, `GetTrackedQuestID`, `GetTrackedQuestInstance`, `OnTrackedQuestChanged` delegate, `TrackedQuestID` private field; `FinalizeQuestCompletion` clears tracker on quest completion
- `VGame.Build.cs` — `"OnlineSubsystem"` and `"OnlineSubsystemUtils"` added to PublicDependencyModuleNames

**VTypes.h additions (Phase 69):**
- `EVPlatformType` (4 values: PC/Xbox/PlayStation/Unknown)

**VGameConstants.h additions (Phase 69):**
- `QuestTrackerWidgetZOrder` (40), `SubtitleWidgetZOrder` (45)
- `SubtitleAutoDismissSeconds` (5.0f), `SubtitleFadeInSeconds` (0.2f), `SubtitleFadeOutSeconds` (0.4f)
- `QuestTrackerMaxObjectiveChars` (80)
- `PlatformCloudSavePrefix` (constexpr char[] = "ValdruunSave_")

#### UVQuestTrackerWidget (Abstract UUserWidget — UI/VQuestTrackerWidget.h/.cpp)
- Persistent top-right exploration overlay showing tracked quest name + first incomplete objective.
- **3-bool auto-hide gate:** `bCombatActive || bCutsceneActive || bMenuOpen` — all three must be false + a quest must be tracked. `RefreshVisibility()` compares `ShouldBeVisible()` to `bWasVisible` and fires `OnVisibilityChanged(bool)` only when state changes.
- Binds `VQuestManager::OnTrackedQuestChanged/OnObjectiveCompleted/OnQuestCompleted`, `VGameEventDispatcher::OnCombatStarted/OnCombatEnded`, `VCinematicManager::OnCinematicStarted/OnCinematicEnded` in NativeConstruct; all unbound in NativeDestruct.
- `CycleTrackedQuest()` — advances to next in `GetAllActiveQuests()` via `IndexOfByPredicate` lambda, wraps with `(idx + 1) % Num()`.
- `NotifyMenuStateChanged(bool)` — called by VHUD Blueprint (VPlayerController fires no delegate on input context changes; VHUD is the authority for "a menu is open").
- `GetCurrentObjectiveText()` — iterates `ObjectiveIDs` in order, finds first not in `CompletedObjectiveIDs`, reads `ObjectiveDescriptions[i]` (parallel array — NOT a TMap), truncates at 80 chars + U+2026.
- `GetTrackedQuestTitle()` — reads `Inst.QuestData->DisplayName` (NOT `QuestTitle` — that field doesn't exist).
- Auto-tracks first active quest on NativeConstruct if none tracked.
- BlueprintImplementableEvents: `OnTrackerContentChanged()`, `OnVisibilityChanged(bool bNowVisible)`

**VQuestData field name corrections (IMPORTANT):**
- The field is `DisplayName FText` (not `QuestTitle`).
- Objectives use parallel arrays: `ObjectiveIDs TArray<FName>` + `ObjectiveDescriptions TArray<FText>`. There is NO `TMap<FName, FText>` for objectives. Index-based lookup with `IsValidIndex(i)` guard required.

#### UVSubtitleWidget (Abstract UUserWidget — UI/VSubtitleWidget.h/.cpp)
- Persistent lower-third accessibility subtitle bar. Coexists with VDialogueWidget simultaneously (intentional: subtitle bar uses large scalable text; dialogue box is styled).
- Binds `VDialogueManager::OnNodeDisplayed/OnDialogueEnded`, `VCinematicManager::OnCinematicEnded`.
- `ShowSubtitle(Text, SpeakerTag, Duration)`: Duration=0 → SubtitleAutoDismissSeconds; Duration<0 → indefinite (caller must call ClearSubtitle).
- `ClearSubtitle()`: bReducedVFX=true → hard-cut (bIsShowing=false immediately); otherwise sets bFadingOut=true and fires OnSubtitleCleared for Blueprint fade animation.
- `NativeTick` guard: `if (!bIsShowing) { return; }` — zero overhead at rest.
- `GetSubtitleOpacity()`: fade-in/hold/fade-out curve; bReducedVFX returns 1.0/0.0 (hard cut).
- `GetTextSizeMultiplier()`: returns 1.0f with TODO comment — wires to VValdruunGameInstance settings when Phase 67 hookup is complete.
- `HandleDialogueNodeDisplayed()` reads `GetCurrentNode()->DialogueText` + `GetSpeakerData(SpeakerID)->DisplayName`, calls `ShowSubtitle(..., -1.0f)` (indefinite — dialogue has no fixed timing).
- BlueprintImplementableEvents: `OnSubtitleShown(Text, SpeakerTag, bReducedVFX)`, `OnSubtitleCleared(bReducedVFX)`

#### UVPlatformManager (UGameInstanceSubsystem — Core/VPlatformManager.h/.cpp)
- Wraps IOnlineSubsystem for rich presence, cloud saves, and achievement routing.
- **Header isolation:** IOnlineSubsystem and all OSS interface headers are included ONLY in the .cpp. The .h forward-declares nothing from OSS to keep compile times fast.
- `DetectPlatformType()` in Initialize(): reads `IOnlineSubsystem::GetSubsystemName()` → "PS5"/"PS4"=PlayStation, "LIVE"=Xbox, "Steam"=PC+service, "NULL"=PC no service, null=PC no service.
- All operations null-check `IOnlineSubsystem::Get()` — graceful no-op in PIE, editor, builds without SDK.
- `SaveToCloud/LoadFromCloud`: async via `IOnlineUserCloudPtr::WriteUserFile/ReadUserFile`; slot index cached in `PendingCloudSlotIndex`; result broadcast via `OnCloudSaveComplete/OnCloudLoadComplete`.
- `SlotIndexToCloudFilename(SlotIndex)`: valid range [0,3]; returns "ValdruunSave_Invalid" with Warning for out-of-range.
- `UpdateRichPresence()`: formats "Zone — Quest" (capped at 125+ellipsis chars); fire-and-forget lambda delegate (non-fatal on failure).
- `UnlockPlatformAchievement()`: `WriteAchievements` with `Progress=100.0` (universal unlock signal for PS5/Xbox/Steam).
- `FOnCloudSaveComplete` / `FOnCloudLoadComplete`: DYNAMIC MULTICAST delegates (BlueprintAssignable) — VSaveManager and Blueprint can bind.

IMPORTANT — `FinalizeQuestCompletion` guard: When a tracked quest completes, `SetTrackedQuest(NAME_None)` is called inside FinalizeQuestCompletion, which then broadcasts OnTrackedQuestChanged. VQuestTrackerWidget::HandleTrackedQuestChanged fires automatically — no separate handler needed for quest completion hiding.

IMPORTANT — Blueprint setup for VQuestTrackerWidget: Create BP_VQuestTrackerWidget (child of Abstract class, ZOrder QuestTrackerWidgetZOrder=40). Wire cycle-quest input binding to CycleTrackedQuest(). VHUD Blueprint must call NotifyMenuStateChanged(bool) when menus open/close. Implement OnTrackerContentChanged to refresh TextBlock bindings from GetTrackedQuestTitle() and GetCurrentObjectiveText(). Implement OnVisibilityChanged to play slide-in/slide-out animations.

IMPORTANT — Blueprint setup for VSubtitleWidget: Create BP_VSubtitleWidget (child of Abstract class, ZOrder SubtitleWidgetZOrder=45). Implement OnSubtitleShown to animate panel in and set text/speaker widgets. Implement OnSubtitleCleared to animate panel out. For cinematic beats, Blueprint calls ShowSubtitle() directly from VCinematicManager::OnCinematicBeatCompleted with the caption stored on the beat panel. Auto-clear happens via HandleCinematicEnded.

IMPORTANT — Blueprint setup for VPlatformManager: Create BP_VPlatformManager (child of UVPlatformManager) — no designer properties needed; UGameInstanceSubsystem auto-discovers. VSaveManager calls SaveToCloud/LoadFromCloud when cloud sync is enabled; bind OnCloudSaveComplete/OnCloudLoadComplete from VSaveManager Blueprint. Call UpdateRichPresence from VGameEventDispatcher::OnZoneTransitioned delegate. VAchievementManager calls UnlockPlatformAchievement from its OnAchievementUnlocked handler.

---

### Phase 68 — Button Prompt System & Inventory Sort

**New files:**
- `Source/VGame/UI/VButtonPromptLibrary.h/.cpp`
- `Source/VGame/UI/VButtonPromptWidget.h/.cpp`

**Modified files:**
- `VTypes.h` — Phase 68 block added: `EVInputDeviceType`, `EVInventorySortMode`, `FVItemEntry`
- `Input/VPlayerController.h/.cpp` — device detection + `OnInputDeviceChanged` delegate added
- `Items/VInventoryComponent.h/.cpp` — `GetAllItemsAsArray()` + `GetItemsSortedByQuantity()` added
- `UI/VInventoryWidget.h/.cpp` — `NotifySortModeChanged()` + `CurrentSortMode` added

**No save data additions. No Build.cs changes.**

**VTypes.h additions (Phase 68):**
- `EVInputDeviceType` (3 values: KeyboardMouse/XboxGamepad/PlayStationGamepad)
- `EVInventorySortMode` (5 values: Default/ByType/ByNameAscending/ByValueDescending/ByQuantityDescending)
- `FVItemEntry` USTRUCT: `ItemID (FName)`, `Count (int32)` — placed here (not in VInventoryComponent.h) to avoid circular dependency with VInventoryWidget

#### FOnInputDeviceChanged (VPlayerController.h)
`DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam` — fires when the player's active input device family changes. `VButtonPromptWidget` binds via `AddDynamic` on NativeConstruct; must unbind in NativeDestruct to prevent dangling pointers.

#### AVValdruunPlayerController additions (Input/VPlayerController.h/.cpp)
- `bIsPlayStationPlatform` (EditDefaultsOnly bool, default false) — set per platform build in BP_VPlayerController to select PS vs Xbox icon sets. `FKey::IsGamepadKey()` cannot distinguish the two families at runtime.
- `GetCurrentInputDevice()` — BlueprintPure; returns `CurrentInputDevice`
- `OnInputDeviceChanged` — BlueprintAssignable delegate
- `InputKey(const FInputKeyParams& Params)` override — fires before Enhanced Input; `Params.Key.IsGamepadKey()` detects gamepad family; `Super::InputKey()` always called and returned
- `SetInputDevice(NewDevice)` — private; redundancy guard prevents broadcast on every key press of same device

#### UVButtonPromptLibrary (UDataAsset — UI/VButtonPromptLibrary.h/.cpp)
- `FVButtonIconSet` USTRUCT: `TMap<FName, TObjectPtr<UTexture2D>> ActionIcons`
- Three icon set fields: `KeyboardMouseIcons`, `XboxGamepadIcons`, `PlayStationGamepadIcons`
- `GetIcon(EVInputDeviceType, FName)` — switch on device type → `FindRef(ActionName).Get()`; logs Warning if null so designers know missing icons
- Create one asset: `DA_ButtonPromptLibrary` — assign to `BP_VButtonPromptWidget::PromptLibrary` class defaults

#### UVButtonPromptWidget (Abstract UUserWidget — UI/VButtonPromptWidget.h/.cpp)
- Inline widget placed inside any HUD/menu wherever a button prompt is needed
- `ActionName (FName)` + `PromptLibrary (TObjectPtr<UVButtonPromptLibrary>)` — EditAnywhere; set per-instance or in BP_VButtonPromptWidget class defaults
- `GetCurrentDevice()` BlueprintPure — Blueprint reads this for label text ("Press A" vs "Press Cross")
- `OnIconUpdated(UTexture2D* NewIcon, EVInputDeviceType NewDeviceType)` BlueprintImplementableEvent — Blueprint sets Image brush; `NewIcon` may be nullptr (show text fallback)
- `NativeConstruct`: finds VPC → caches device → `AddDynamic(HandleDeviceChanged)` → `RefreshIcon()`
- `NativeDestruct`: removes delegate binding (prevents dangling pointer crash)
- `HandleDeviceChanged` must have `UFUNCTION()` — required for dynamic delegate binding (without it the AddDynamic compiles but silently never fires)

IMPORTANT — `HandleDeviceChanged` requires `UFUNCTION()` macro on the private method declaration. This is the only way UE4/5 dynamic delegates can locate the function via reflection at runtime.

IMPORTANT — `RefreshIcon()` fires `OnIconUpdated(nullptr, CachedDevice)` on guard failure (null library or None ActionName) so Blueprint can show a text fallback rather than an invisible prompt.

IMPORTANT — Blueprint setup: Create `BP_VButtonPromptWidget` (child of Abstract UVButtonPromptWidget). In class defaults, assign `DA_ButtonPromptLibrary` to PromptLibrary. Set ActionName per-instance in each UMG layout. Implement `OnIconUpdated` to set the Image widget's Brush texture; show a text fallback ("Press A") when `NewIcon` is nullptr.

#### VInventoryComponent additions (Items/VInventoryComponent.h/.cpp)
- `GetAllItemsAsArray()` — flattens `ItemStacks TMap` into `TArray<FVItemEntry>`; TMap iteration is hash-order (non-deterministic); use for sorts that require DataAsset lookups in Blueprint
- `GetItemsSortedByQuantity(bool bDescending)` — calls `GetAllItemsAsArray()` then `TArray::Sort` with a lambda capturing `bDescending` **by value** (not reference — the lambda must not hold a dangling reference after the stack frame is reused)

#### VInventoryWidget additions (UI/VInventoryWidget.h/.cpp)
- `NotifySortModeChanged(EVInventorySortMode NewMode)` — sets `CurrentSortMode` then immediately calls `RefreshDisplay()` so `PopulateItemGrid` fires with the new sort applied
- `CurrentSortMode` (BlueprintReadOnly, default Default) — Blueprint reads inside `PopulateItemGrid` to choose its sort strategy: `ByQuantityDescending` → call `GetItemsSortedByQuantity(true)` on CachedInventory; other modes → `GetAllItemsAsArray()` + Blueprint VDataRegistry sort

IMPORTANT — Blueprint sort delegation: `ByType`, `ByNameAscending`, `ByValueDescending` modes require DataAsset field lookups (type enum, localized name, gold value) that only exist on `UVItemData` DataAssets. C++ avoids a DataRegistry dependency by delegating these three modes to Blueprint. Only `ByQuantityDescending` is fully handled in C++.

---

### Phase 67 — Game Over Screen & First Boot Sequence

**New files:**
- `Source/VGame/UI/VGameOverWidget.h/.cpp`
- `Source/VGame/Core/VFirstBootManager.h/.cpp`
- `Source/VGame/UI/VAccessibilityPreScreenWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 67 constants block added
- `Save/VSaveManager.h` — `VSaveSlots::Settings` slot name added

**No VTypes.h additions. No Build.cs changes. No save data struct additions** — first-boot flags stored in existing `DecisionFlags TMap<FName, int32>` on `UVValdruunSaveGame` using `"Settings_"` prefixed keys.

**VGameConstants.h additions (Phase 67):**
- `GameOverOptionsDelaySeconds` (2.0f) — seconds before "Try Again"/"Return to Last Save" buttons appear
- `GameOverFadeInSeconds` (0.6f) — fade-in duration; reused for fade-out symmetry
- `GameOverWidgetZOrder` (200) — same tier as loading screen; covers all HUD
- `AccessibilityPreScreenWidgetZOrder` (300) — highest Z-order in the game; shown before main menu

#### EVGameOverPhase (defined in VGameOverWidget.h)
6 values: `Idle / FadeIn / Hold / OptionsVisible / FadingOut / Complete`

#### UVGameOverWidget (Abstract UUserWidget — UI/VGameOverWidget.h/.cpp)
- Shown on party wipe. On Easy difficulty (bAutoRevive=true): early return, widget does nothing.
- `HandleGameOverTriggered(bool bAutoRevive)` — entry point; bind to `VGameFlowManager::OnGameOverTriggered`.
- `NotifyTryAgainPressed()` / `NotifyReturnToLastSavePressed()` — Blueprint button bindings; both guarded by `bChoiceMade` to prevent double-fire.
- Phase flow: FadeIn (0.6s) → Hold (2.0s) → OptionsVisible (waits for input) → FadingOut (0.6s) → Complete.
- `ExecutePlayerChoice()` fires at end of FadingOut — calls `VGameFlowManager::NotifyGameOverRetry()` or `NotifyGameOverReturnToInn()` based on which button was pressed.
- `GetOverlayAlpha()` — 0→1 during FadeIn, 1.0 during Hold/Options, 1→0 during FadingOut; Blueprint binds root widget opacity.
- `GetHoldProgress()` — 0→1 during Hold; available for Blueprint title-text reveal effects.
- One BlueprintImplementableEvent: `OnPhaseChanged(NewPhase)` — handles all visual responses.

IMPORTANT — `bChoiceMade` guard: UMG button events can fire multiple times due to input buffering. `bChoiceMade=true` is set on the first press and blocks any subsequent call. Never reset it while the widget is active.

IMPORTANT — `ExecutePlayerChoice()` fires BEFORE `SetPhase(Complete)` in `TickFadingOut()`. Blueprint's `OnPhaseChanged(Complete)` calls `RemoveFromParent()` — the widget must not be destroyed before the VGameFlowManager call fires.

IMPORTANT — Blueprint setup: In VHUD, bind `HandleGameOverTriggered` to `VGameFlowManager::OnGameOverTriggered`. On `OnPhaseChanged(Complete)`, call `RemoveFromParent()`. On `OnPhaseChanged(Hold)`, fire the Nullrift ambient audio via VAudioManager and begin fading in the "The Unveiled Fall" title text. On `OnPhaseChanged(OptionsVisible)`, fade-in the two option buttons and enable their hit tests.

#### UVFirstBootManager (UGameInstanceSubsystem — Core/VFirstBootManager.h/.cpp)
- Loads `VSaveSlots::Settings` (`"SaveSlot_Settings"`) in `Initialize()` to detect first launch.
- `IsFirstBoot()` — returns true if no settings save was found; false after settings confirmed.
- `CanSkipOpeningCinematic()` — returns false until `NotifyOpeningCinematicComplete()` is called and written.
- `NotifyAccessibilitySettingsConfirmed(TextSize, bSubtitles, ColorblindMode)` — writes settings save immediately (so they survive a quit before the cinematic), sets `bIsFirstBoot=false`, fires `OnFirstBootSequenceBegin`.
- `NotifyOpeningCinematicComplete()` — sets `bOpeningCinematicComplete=true`, re-loads existing settings save to preserve them, writes updated save, fires `OnFirstBootSequenceComplete`. No-op on repeat launches.
- Flags stored in `DecisionFlags` map: `"Settings_FirstBootComplete"` (0=not complete, 1=complete) and `"Settings_CinematicComplete"`.

**Why separate save slot:** If the player deletes all gameplay saves, the first-boot flag must survive. `VSaveSlots::Settings` is never shown in the save/load UI and never deleted by VSaveManager.

**Quit-between-steps behavior:** After step 2 (settings confirm), `bIsFirstBoot=false` is written. The pre-screen will not re-appear. But `bOpeningCinematicComplete` remains false, so the cinematic still plays without skip on the next launch. Graceful fallback — no data is lost.

IMPORTANT — Blueprint setup: In the main menu level's BeginPlay, call `IsFirstBoot()`. If true, create and add `BP_VAccessibilityPreScreenWidget`. Bind to `OnFirstBootSequenceBegin` to proceed to main menu after confirm. Bind to `OnFirstBootSequenceComplete` for post-cinematic flow. In the opening cinematic Blueprint, read `CanSkipOpeningCinematic()` to show/hide the skip input prompt; when the cinematic ends, call `NotifyOpeningCinematicComplete()`.

#### UVAccessibilityPreScreenWidget (Abstract UUserWidget — UI/VAccessibilityPreScreenWidget.h/.cpp)
- Shown once before the main menu on first launch. No cancel/back button — player must confirm.
- Exposes: `NotifyTextSizeChanged(EVTextSize)`, `NotifySubtitleToggled(bool)`, `NotifyColorblindModeChanged(EVColorblindMode)` — each fires `OnSettingChanged()` for a live preview.
- `NotifyConfirmPressed()` — calls `VFirstBootManager::NotifyAccessibilitySettingsConfirmed()` then fires `OnConfirmed()`.
- Default selections: `EVTextSize::Normal`, `bSubtitlesEnabled=true`, `EVColorblindMode::None` — all accessibility-friendly defaults.
- `OnSettingChanged()` BlueprintImplementableEvent for live preview (e.g. re-read `GetTextSizeMultiplier()` from `VValdruunGameInstance` to update all visible text widgets immediately).
- `OnConfirmed()` BlueprintImplementableEvent — Blueprint removes the widget and loads the main menu.

IMPORTANT — Blueprint setup: Create `BP_VAccessibilityPreScreenWidget` (child of Abstract class, ZOrder `AccessibilityPreScreenWidgetZOrder`=300). Wire the three selectors to the three `Notify*` functions. Implement `OnSettingChanged` to apply live preview. Implement `OnConfirmed` to remove the widget and load the main menu level. No save call needed in Blueprint — `NotifyConfirmPressed` handles all persistence via `VFirstBootManager`.

---

### Phase 66 — Music Crossfade & Fettlewick Scheduler

**New files:**
- `Source/VGame/Audio/VMusicCrossfadeManager.h/.cpp`
- `Source/VGame/NPC/VFettlewickScheduler.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 66 constants block added
- `NPC/VTravelingMerchant.cpp` — added `RegisterMerchant(this)` in BeginPlay + `UnregisterMerchant()` in EndPlay

**No VTypes.h additions. No Build.cs changes. No save data additions** — crossfade state is transient; Fettlewick city/seed state rebuilds from chapter index on every session.

**VGameConstants.h additions (Phase 66):**
- `MusicCrossfadeDefaultFadeOutSeconds` (1.0f) — default fade-out duration for `BeginKingdomCrossfade`
- `MusicCrossfadeDefaultFadeInSeconds` (1.2f) — default fade-in duration for `BeginKingdomCrossfade`
- `MusicCrossfadeInstantFadeSeconds` (0.15f) — "instant" transition duration (both in and out); used by `BeginInstantTransition` and `AbortCrossfade`
- `FettlewickInventorySubsetSize` (6) — items shown per chapter in Fettlewick's rotating shop

#### UVMusicCrossfadeManager (UGameInstanceSubsystem — Audio/VMusicCrossfadeManager.h/.cpp)

Wraps `UVAudioManager` to provide click-free, timer-sequenced music transitions between kingdoms.

**WHY THIS EXISTS:** `VAudioManager::SetCurrentKingdom()` calls `ConfigureLayerComponent()` which calls `Stop()` before setting the new `SoundBase` asset — producing an audible click at the kingdom boundary. This class sequences the transition as: Fade OUT all layers → Timer fires → Switch assets (inaudible at volume 0) → Fade IN Layer 1 ambient.

**EVCrossfadeState** (3 values): `Idle / FadingOut / FadingIn`

**API:**
- `BeginKingdomCrossfade(KingdomID, FadeOutSecs=1.0, FadeInSecs=1.2)` — queues a crossfade; if one is already in FadingOut phase, only replaces `PendingKingdomID` (no timer restart)
- `BeginInstantTransition(KingdomID)` — calls `BeginKingdomCrossfade` with `MusicCrossfadeInstantFadeSeconds` (0.15s) both ways; for cutscenes
- `FadeToSilence(FadeOutSecs=1.0)` — fades all 4 layers to zero, sets `PendingKingdomID = NAME_None`; no new music starts after timer fires
- `AbortCrossfade()` — clears the timer; snaps Layer1 back to full volume (fast 0.15s fade-in); Layers 2–4 are combat-gated and not auto-restored

**Queries:** `GetCrossfadeState()`, `IsCrossfadeInProgress()`, `GetPendingKingdomID()`

**BlueprintImplementableEvents:** `OnCrossfadeStarted(FromKingdom, ToKingdom)`, `OnCrossfadeComplete(NewKingdom)` — for UI updates (kingdom indicators, visual border effects)

**Internal pipeline:**
- `StartFadeOut(FadeOutSecs, FadeInSecs)` — calls `FadeOutLayer()` on all 4 `EVMusicLayerIndex` values simultaneously; caches `StoredFadeInSeconds`; sets `FadeOutTimerHandle`
- `OnFadeOutTimerFired()` — calls `CachedAudioManager->SetCurrentKingdom(PendingKingdomID)` (inaudible because layers are at volume 0); then `FadeInLayer(Layer1_Ambient, StoredFadeInSeconds)`; only Layer 1 fades in — Layers 2–4 are re-activated by VAudioManager's combat notify functions when combat begins
- Fallback: if `GetWorld()` returns null in `StartFadeOut`, `OnFadeOutTimerFired()` is called immediately (no stuck state)

IMPORTANT — Blueprint setup: Replace all `VAudioManager::SetCurrentKingdom()` calls in Blueprint with `VMusicCrossfadeManager::BeginKingdomCrossfade(KingdomID)`. Keep direct VAudioManager calls only for boss music (`StartArchonBattleMusic()`, `ResumeAdaptiveMusic()`). `VChapterAnnouncementWidget::OnAnnouncementComplete()` should call `BeginKingdomCrossfade()` instead of `SetCurrentKingdom()`.

IMPORTANT — `SafeFadeOut` floor (0.05s): Both `StartFadeOut` and `FadeToSilence` clamp the fade duration to at minimum 0.05s. This prevents passing 0.0 to `UAudioComponent::FadeOut`, which can produce undefined behaviour on some audio backends.

IMPORTANT — Layer 1 only on fade-in: `OnFadeOutTimerFired()` calls `FadeInLayer(Layer1_Ambient, ...)` only. It does NOT restore Layers 2–4. These are combat-gated — their activation is managed by `VAudioManager::NotifyCombatStarted()`, `NotifyFirstBreak()`, `NotifyBurstPhaseStarted()`. Do not add Layer 2–4 fade-in here.

#### UVFettlewickScheduler (UGameInstanceSubsystem — NPC/VFettlewickScheduler.h/.cpp)

Global query API for Fettlewick's current city and per-chapter inventory state.

**WHY THIS EXISTS:** `AVTravelingMerchant` handles per-actor logic (shop stock, dialogue, schedule). Quest/achievement/rumor systems need to query "where is Fettlewick?" without holding an actor reference that could be GC'd across level boundaries. The scheduler bridges this gap.

**Binding strategy:** VFettlewickScheduler binds to `VChapterStateMachine::OnChapterTransitionBegin` directly — the same event source AVTravelingMerchant uses (via VGameFlowManager). It does NOT attempt to bind to `OnFettlewickArrived/Departed` on the actor because those are `BlueprintImplementableEvent` (not multicast delegates). The scheduler fires its own `OnFettlewickArrived/Departed` BlueprintImplementableEvents independently.

**Registration:**
- `AVTravelingMerchant::BeginPlay()` calls `VFettlewickScheduler::RegisterMerchant(this)` — syncs initial city state
- `AVTravelingMerchant::EndPlay()` calls `UnregisterMerchant()` — clears cached ref and city
- Two simultaneous Fettlewick actors: last RegisterMerchant() wins; a Warning is logged (content error)

**Queries (BlueprintPure):**
- `GetCurrentCityID()` — FName of city Fettlewick is in; NAME_None if not present
- `IsInCity(FName)` — convenience wrapper
- `IsFettlewickActive()` — delegates to `CachedMerchant->IsActiveThisChapter()`; false if no actor
- `GetLastActiveChapter()` — chapter index when Fettlewick was last seen; -1 if never seen this session
- `GetInventorySubsetSeed()` — deterministic int32 seed for 6-item inventory shuffle; same chapter always same subset
- `HasPlayerVisitedThisChapter()` — true after `NotifyPlayerVisited()` called; Blueprint calls this from VShopWidget open event

**Inventory seed formula:** `(ChapterIndex * 7919) ^ 0xDEADBEEF` — 7919 is prime (spreads chapter indices apart), XOR prevents seed = 0 at Chapter 0. Blueprint uses this seed in its own shuffle to select `FettlewickInventorySubsetSize` (6) items from `FettlewickInventoryIDs`.

**HandleChapterTransition(OldChapterIndex, UVChapterData*):** Gets new chapter index from `VChapterStateMachine::GetCurrentChapterIndex()`; fires `OnFettlewickDeparted(PreviousCity)` if was in a city; reads `CachedMerchant->GetCityForChapter(NewChapter)` for new city; fires `OnFettlewickArrived(NewCity)` if present; resets `bPlayerVisitedThisChapter`; calls `RefreshInventorySeed()`.

IMPORTANT — Blueprint setup: Create `BP_VFettlewickScheduler` (child of UVFettlewickScheduler). Implement `OnFettlewickArrived(CityID)` to show a minimap Fettlewick marker and optionally fire a rumor board hint. Implement `OnFettlewickDeparted(CityID)` to remove the marker. In BP_VShopWidget (when opened for Fettlewick): call `GetInventorySubsetSeed()`, use it to shuffle `AVTravelingMerchant::FettlewickInventoryIDs` and take the first 6 items; call `NotifyPlayerVisited()` to mark the chapter as visited.

IMPORTANT — `CurrentChapterIndex` defaults to 0: The scheduler initialises at chapter 0 (Prologue). If `RegisterMerchant()` fires before the first chapter transition event, it reads `GetCityForChapter(0)` which returns NAME_None (Fettlewick not present in Prologue). This is correct.

IMPORTANT — VChapterStateMachine delegate signature: `FOnChapterTransitionBegin` has two params: `(int32 OldChapterIndex, UVChapterData* NewChapterData)`. `HandleChapterTransition` signature matches this exactly. It reads the actual new index via `VChapterStateMachine::GetCurrentChapterIndex()` rather than computing `OldChapterIndex + 1` to stay consistent with the authoritative state machine.

---

### Phase 65 — Settings & DataTable Integration

**New files:**
- `Source/VGame/World/VSoftLockManager.h/.cpp`
- `Source/VGame/Data/VDataTableRegistry.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 65 constants block added (`SoftLockGoldFloor`)

**No VTypes.h additions. No Build.cs changes. No save data additions** — gold floor is enforced at runtime; dungeon exemption state is transient.

**VGameConstants.h additions (Phase 65):**
- `SoftLockGoldFloor` (50) — minimum gold after any non-dungeon combat; matches `InnCostHamlet`

#### UVSoftLockManager (UGameInstanceSubsystem — World/VSoftLockManager.h/.cpp)
- Invisible background safety net. No UI indicator. The player never knows this system fired.
- `Initialize()` — binds to `VLootManager::OnLootGranted` and `VZoneManager::OnZoneTransitioned`; calls `RefreshDungeonState()` immediately to set the correct exemption flag for the starting zone.
- `HandleLootGranted(FVLootResult)` — post-drop check: if `bCurrentZoneIsDungeon`, return immediately; else read `VCurrencyManager::GetGold()` after the drop; if still < `SoftLockGoldFloor`, call `EnforceGoldFloor(CurrentGold)`.
- `EnforceGoldFloor(CurrentGold)` — injects exactly `SoftLockGoldFloor - CurrentGold` gold via `AddGold(Deficit)`. Never injects more than necessary. Logs at `LogTemp, Log`.
- `HandleZoneTransitioned(NewZone, PrevZone)` — calls `RefreshDungeonState()` on every zone change.
- `RefreshDungeonState()` — reads `VZoneManager::GetCurrentZoneData()->bIsDungeon`; caches result in `bCurrentZoneIsDungeon`. Safe no-op if zone data is null (pre-game, main menu).
- `IsCurrentZoneExempt()` BlueprintPure — exposes `bCurrentZoneIsDungeon` for debug tools.
- `GetGoldFloor()` BlueprintPure — returns `SoftLockGoldFloor` (50).

**Design decisions:**
- Post-drop check (not pre-check): VLootManager adds gold before broadcasting. Checking post-drop is simpler and handles multiple kills per turn naturally — if the first kill brought gold above the floor, no injection is needed for subsequent kills.
- Dungeon exemption uses `bIsDungeon` on `UVZoneData`, not `ZoneType`, for consistency with Phase 37 time-pause logic.
- 1.0× gold is always injected (never more) — this is a survival guarantee, not a reward.

#### UVDataTableRegistry (UGameInstanceSubsystem — Data/VDataTableRegistry.h/.cpp)
- Separate from `VDataRegistry` (Phase 48, UDataAsset-based structural definitions). This registry handles balance-tunable spreadsheet data that designers need to tweak without recompiling.
- Three row structs (all extend `FTableRowBase`):
  - `FVXPCurveRow`: `XPToNextLevel (int32)`, `CumulativeXP (int32)` — row names `"Level_1"` through `"Level_50"`
  - `FVGoldMultiplierRow`: `GoldMultiplier (float)` — row names `"WovenPath" / "Unveiled" / "Nullborn"`
  - `FVShopPriceRow`: `PriceMultiplier (float)` — row names `"WovenPath" / "Unveiled" / "Nullborn"`
- Three `EditDefaultsOnly` table fields on the subsystem: `XPCurveTable`, `GoldMultiplierTable`, `ShopPriceTable` — assigned in Blueprint subclass defaults.
- `Initialize()` — validates all three tables; logs `Warning` for each null assignment with instructions on where to create the DataTable assets.
- `GetXPForLevel(Level)` / `GetCumulativeXPAtLevel(Level)` / `GetXPCurveRow(Level, OutRow)` — XP lookups; return 0/false on null table or missing row.
- `GetGoldMultiplier(Difficulty)` / `GetShopPriceMultiplier(Difficulty)` — difficulty-keyed economy lookups; return 1.0f on null table or missing row.
- `LevelToRowName(Level)` static — builds `"Level_N"` FName.
- `DifficultyToRowName(Difficulty)` static — maps `EVDifficulty` enum to `"WovenPath" / "Unveiled" / "Nullborn"` FName; logs Warning and defaults to `"Unveiled"` for unknown values.
- All getters fail safe (return 0 or 1.0) — systems using this registry remain functional even before tables are populated.

IMPORTANT — Blueprint setup: Create `BP_VDataTableRegistry` (child of `UVDataTableRegistry`). In the class defaults, assign `XPCurveTable → DT_XPCurve`, `GoldMultiplierTable → DT_GoldMultiplier`, `ShopPriceTable → DT_ShopPrice`. Create the three DataTable assets in `Content/Data/Balance/` using the matching row struct types. Row names must match the naming convention exactly (`"Level_1"` format for XP, difficulty name strings for economy tables).

IMPORTANT — VExperienceManager hookup: `VExperienceManager` currently has hardcoded XP thresholds. When Brenden is ready to make XP balance designer-editable, `VExperienceManager::GetXPToNextLevel(Level)` should call `GI->GetSubsystem<UVDataTableRegistry>()->GetXPForLevel(Level)`. Until that hookup is made, VDataTableRegistry's XP table is unused but available.

IMPORTANT — VLootManager / VShopWidget hookup: Same pattern for economy multipliers. `VLootManager::RollGold()` can multiply its result by `GetGoldMultiplier(CurrentDifficulty)`. `VShopWidget` can multiply displayed prices by `GetShopPriceMultiplier(CurrentDifficulty)`. Neither hookup is required for Phase 65 — the registry is infrastructure; hookups happen as each system is revised.

---

### Phase 64 — Combat Utility Systems

**New files:**
- `Source/VGame/Combat/VEscapeSystem.h/.cpp`
- `Source/VGame/Combat/VItemCombatUse.h/.cpp`
- `Source/VGame/Combat/VTurnTiebreaker.h` (header-only static utility — no .cpp)
- `Source/VGame/Combat/VNullShieldVisualComponent.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 64 constants block added (escape, item use)

**No VTypes.h additions. No Build.cs changes. No save data additions.**

**VGameConstants.h additions (Phase 64):**
- `EscapeBaseChance` (0.30f), `EscapeChanceMin` (0.05f), `EscapeChanceMax` (0.90f), `EscapeSPDNormalizationDivisor` (100)
- `HearthvialHPPercent` (0.30f), `GreaterHearthvialHPPercent` (0.70f), `SpiritdraftMPRestore` (40)
- `ReviveDustHPPercent` (0.25f), `NullwardTonicSuppressTurns` (3)
- `ElixirOfHasteSPDBonus` (20), `ElixirOfHasteDurationTurns` (3)

#### UVEscapeSystem (UObject — Combat/VEscapeSystem.h/.cpp)
- One instance per combat encounter, owned by the battle manager.
- `InitializeCombatants(PartyMembers, Enemies, WorldContext)` — caches combatants; `bIsBossEncounter` via `Cast<AVBossCharacter>()` at init time.
- `AttemptEscape(Inventory)` → `FVEscapeResult`:
  1. Boss → `bBlockedByBoss=true`, no retaliation
  2. SmokeBomb → `HasItem(VItemIDs::SmokeBomb, 1)` → consume + `bUsedSmokeBomb=true`
  3. SPD roll → `EscapeBaseChance + (partyAvgSPD - enemyAvgSPD) / 100`, clamped [5%,90%]; fail → `FreeAttackEnemyIndex` = random living enemy
- `GetEscapeChance()` — tooltip display ("Est. escape chance: XX%"), 0.0 for boss.
- `FVEscapeResult` USTRUCT: `bEscapeSucceeded, bUsedSmokeBomb, bBlockedByBoss, EscapeChanceRolled, FreeAttackEnemyIndex (-1 = no retaliation)`.

#### UVItemCombatUse (UObject — Combat/VItemCombatUse.h/.cpp)
- Stateless; one instance per battle manager.
- `UseItemInCombat(ItemData, Target, Inventory)` → `EVItemUseResult`.
- Routes by `ItemData->ItemID` to 10 private Apply* methods:
  - `Hearthvial` → `Heal(MaxHP * 0.30)`
  - `GreaterHearthvial` → `Heal(MaxHP * 0.70)`
  - `Spiritdraft` → `BaseStats.CurrentMP += 40` (clamped to MaxMP)
  - `ReviveDust` → requires dead target; `Revive(MaxHP * 0.25)`
  - `AntidoteSalve` → `RemoveEffect(Poison/Bleed/Burn)`
  - `Clearstone` → `RemoveEffect(Stun/Dizzy/Blind)`
  - `NullwardTonic` → `SuppressNullriftStacking(3 turns)`
  - `NullAntidote` → `RemoveNullriftStacks(NullriftMaxStacks)`
  - `ElixirOfHaste` → `AddBuff(SPD, +20, flat, 3 turns)`
  - `BurstTonic` → `BurstSystem->AddBurstCharge(100.0f)`
- SmokeBomb handled by VEscapeSystem, not here.
- `IsItemUsableInCombat(ItemData)` — static check for combat item menu filter.
- `EVItemUseResult`: Success / UnknownItem / InvalidTarget / ItemNotInInventory / ConsumeFailed.

#### VTurnTiebreaker (plain C++ static class — Combat/VTurnTiebreaker.h, header-only)
- NOT a UObject. No instances. All methods `static inline`.
- `ResolveTie(A, B)` → int32 (negative=A first, positive=B first):
  1. Party member (AVProtagonist or AVCompanion cast) beats enemy
  2. Protagonist beats companions
  3. Lower `PartySlotIndex` wins (companion vs companion)
  4. Lower `SpawnIndex` wins (enemy vs enemy)
- Fully deterministic — reads properties set once at spawn/party-build time.

#### UVNullShieldVisualComponent (UActorComponent — Combat/VNullShieldVisualComponent.h/.cpp)
- Attach to AVEnemyCharacter. Tick disabled; updated on demand.
- `BeginPlay()` — caches `UVBreakSystem`; binds `OnStaggerApplied` → `HandleStaggerApplied()`; calls `RefreshGemStates()`.
- `RefreshGemStates()` — rebuilds `GemStates` from `VBreakSystem->ShieldLayers`; detects broken layer (Num() drop); fires `OnGemShattered(element, 0)`; fires `OnGemStatesUpdated(GemStates)`.
- `TriggerStaggerPulse()` — sets `bStaggerPulse=true` + `GemColor=#FF1A1A` on all gems; fires `OnStaggerPulseTriggered()`.
- `ClearStaggerPulse()` — restores `GemColor` to `ElementBaseColor`.
- `FVShieldGemState` USTRUCT: ElementType, Shape, GemColor, ElementBaseColor, bPlayShatterAnimation, bStaggerPulse, LayerIndex.
- `EVNullShieldGemShape` (8 values): Pentagon(Ice)/Triangle(Fire)/Wave(Water)/Square(Earth)/Circle(Air)/StarEight(Light)/StarFour(Shadow)/DiamondHollow(Null).
- `GetElementColor(Element)` / `GetElementShape(Element)` — static BlueprintPure.

**Element colors:** Ice=#A8D4F0, Fire=#E87030, Water=#3090A8, Earth=#906030, Air=#D8E8F0, Light=#F0D848, Shadow=#4A2870, Null=#E4E0E0

IMPORTANT — `SuppressNullriftStacking()` on VStatusEffectManager: must be added to VStatusEffectManager if not present. Signature: `void SuppressNullriftStacking(int32 TurnCount)`. Prevents `AddNullriftStack()` from adding stacks for TurnCount turns.

IMPORTANT — `AddBuff(EVBuffStatTarget, float, bool, int32, FString)` on AVBaseCharacter: must match the signature used by VSkillEffectBuff (Phase 50). Align if different.

IMPORTANT — `PartySlotIndex` on AVCompanion and `SpawnIndex` on AVEnemyCharacter: must be set by the battle manager at combat start for VTurnTiebreaker to work. Add as `int32 PartySlotIndex = 0` / `int32 SpawnIndex = 0` if not present.

IMPORTANT — Blueprint must call `RefreshGemStates()` after the stagger-pulse animation finishes so the gem row empties. `HandleStaggerApplied()` fires `TriggerStaggerPulse()` but does NOT auto-call `RefreshGemStates()` — the gems need to exist briefly for the shatter VFX.

---

### Phase 63 — Loading Screen & Credits

**New files:**
- `Source/VGame/UI/VLoadingScreenWidget.h/.cpp`
- `Source/VGame/UI/VCreditsWidget.h/.cpp`
- `Source/VGame/UI/VCreditsData.h`

**Modified files:**
- `VGameConstants.h` — Phase 63 constants block added

**No VTypes.h additions. No Build.cs changes. No save data additions.**

**VGameConstants.h additions (Phase 63):**
- `LoadingScreenWidgetZOrder` (200) — highest Z-order, covers all UI
- `CreditsWidgetZOrder` (200) — same tier as loading screen
- `LoadingScreenMinDisplaySeconds` (1.5f) — prevents screen flash on fast SSDs
- `LoadingScreenTipIntervalSeconds` (6.0f) — tip rotation speed
- `LoadingScreenTipCount` (15) — total tips in pool
- `CreditsScrollDurationSeconds` (180.0f) — ~3 minutes scroll
- `CreditsSkipHoldSeconds` (3.0f) — hold-to-skip threshold (Scrolling phase only)
- `CreditsFadeInSeconds` (1.5f) — initial fade from black
- `CreditsFadeOutSeconds` (1.5f) — final fade to black before main menu

#### UVCreditsData (UDataAsset — UI/VCreditsData.h)
- `FVCreditsSection` USTRUCT: `SectionTitle (FText)`, `Names TArray<FText>`
- `CreditsSections TArray<FVCreditsSection>` — editable in editor
- Create one asset: `DA_CreditsData` — assign to `BP_VCreditsWidget::CreditsDataAsset`
- Suggested section order: Story, Characters, World Design, Systems, Music, Special Thanks

#### UVLoadingScreenWidget (Abstract UUserWidget — UI/VLoadingScreenWidget.h/.cpp)
- `BeginLoad(FText ZoneName, UVKingdomDisplayData*)` — starts minimum display timer + tip rotation; picks starting tip from zone name hash so different destinations feel distinct
- `NotifyLoadComplete()` — sets bLoadComplete; if bMinTimeElapsed already true, fires OnLoadReadyToClose immediately; otherwise waits
- **Two-flag pattern:** `bLoadComplete` AND `bMinTimeElapsed` must both be true before `OnLoadReadyToClose` fires — prevents screen flash on SSDs where load finishes before first frame
- `GetLoadProgressNormalized()` — [0.0–0.9] during load (time-based), 1.0 only when both flags true
- `GetCurrentTip()` — current tip from 15-entry pool
- Tip pool: 15 entries (Break system, benched XP, inn charges, Voidtracker, difficulty, campfire, Resonance Discs, Tidesoul, approval, Woven Faith, Fettlewick, Hunter's Mark, Forbidden Techniques, Break bosses, Keth tracking)
- NativeTick: advances ElapsedTime and TipTimer; rotates tip every LoadingScreenTipIntervalSeconds (6s)
- BlueprintImplementableEvents: `OnLoadReadyToClose()`, `OnTipChanged(NewTip)`

#### EVCreditsPhase (defined in VCreditsWidget.h)
6 values: Idle, FadeIn, Scrolling, PostCreditScene, FadeOut, Complete

#### UVCreditsWidget (Abstract UUserWidget — UI/VCreditsWidget.h/.cpp)
- `BeginCredits(bool bTrueEnding)` — guard against re-entry; triggers VSevenfoldTracker::NotifyMotifAppearance (FinaleAnnouncement for standard, TrueEnding for true); fires OnCreditsStarted; starts FadeIn
- `NotifySkipInputHeld(DeltaTime)` — accumulates hold time; fires skip (→FadeOut) at CreditsSkipHoldSeconds only during Scrolling phase; Blueprint calls this from input binding
- `NotifySkipInputReleased()` — resets hold accumulator (must hold continuously)
- `TriggerTrueEndingNote7()` — called by Blueprint at the green root beat in PostCreditScene; guarded by bNote7Triggered; logs for designer timing confirmation
- `NotifyNewGamePlusConfirmed()` / `NotifyPostCreditSceneComplete()` — both advance to FadeOut from PostCreditScene
- `GetCurrentBackgroundColor()` — during Scrolling: Standard = HSV cycle through 9 kingdom colors (one per ~20s); True Ending = black→warm gold (#C8A84B) lerp; Blueprint binds this every tick
- `GetScrollProgress()` — [0,1] PhaseTimer/CreditsScrollDurationSeconds during Scrolling, 1.0 after
- `GetSkipHoldProgress()` — [0,1] skip accumulator / threshold; Blueprint drives skip indicator fill bar

**Standard Ending flow:** FadeIn → Scrolling → FadeOut → Complete → Blueprint calls VGameFlowManager::OnCreditsComplete()
**True Ending flow:** FadeIn → Scrolling → PostCreditScene (Blueprint-driven scene) → FadeOut → Complete

**Post-Credits Scene beats (Blueprint implements; C++ manages phase):**
1. Elder Bram at his desk
2. Resonance Disc glowing clean
3. His laugh — voice line `VL_Bram_PostCredits_Laugh`
4. Green root appears → Blueprint calls `TriggerTrueEndingNote7()`
5. Final title card: "VALDRUUN"
6. NG+ prompt: "Begin New Journey?" → Blueprint calls `NotifyNewGamePlusConfirmed()` or `NotifyPostCreditSceneComplete()`

**Sevenfold Motif usage:**
- Standard: `EVMotifScene::FinaleAnnouncement` (notes 1–6; note 7 withheld)
- True Ending: `EVMotifScene::TrueEnding` (notes 1–6 at start; note 7 is a Blueprint-only audio trigger at the green root beat — not fired by VSevenfoldTracker)

IMPORTANT — Note 7 in True Ending: `TriggerTrueEndingNote7()` logs a message and sets the guard flag but does NOT call VSevenfoldTracker. The tracker's TrueEnding scene already marks notes 1–6. Note 7's actual audio must be triggered by Blueprint via VAudioManager at the exact green root beat — C++ cannot time this precisely enough.

IMPORTANT — Kingdom colors: 9 placeholder `FLinearColor` values are defined in `GetKingdomColors()`. Brenden should update these once the final kingdom brand palette is locked in the art direction document.

IMPORTANT — Blueprint setup: Create `BP_VLoadingScreenWidget` (child of Abstract UVLoadingScreenWidget, ZOrder LoadingScreenWidgetZOrder=200). In `OnLoadReadyToClose`, play a fade-out animation then call `RemoveFromParent()`. Bind the tip text widget to `GetCurrentTip()` in `OnTipChanged`. Bind the progress bar to `GetLoadProgressNormalized()` each tick. Create `BP_VCreditsWidget` (ZOrder CreditsWidgetZOrder=200). Assign `DA_CreditsData` to CreditsDataAsset. Implement `OnCreditsStarted(bTrueEnding)` to build the scroll list from `CreditsDataAsset->CreditsSections`. Bind background panel color to `GetCurrentBackgroundColor()` each tick. Bind scroll panel offset to `GetScrollProgress()`. Wire skip input binding to `NotifySkipInputHeld/Released`. Implement `OnPostCreditSceneBegin` to play the 5-beat scene sequence. Implement `OnCreditsComplete` to call `VGameFlowManager::OnCreditsComplete()`.

---

### Phase 62 — Tutorial System

**New files:**
- `Source/VGame/UI/VTutorialData.h`
- `Source/VGame/UI/VTutorialManager.h/.cpp`
- `Source/VGame/UI/VTutorialWidget.h/.cpp`
- `Source/VGame/UI/VTutorialHighlightWidget.h/.cpp`
- `Source/VGame/UI/VTutorialLogWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 62 constants block added
- `Save/VValdruunSaveGame.h` — `FVTutorialSaveData` struct + `TutorialData` field on `UVValdruunSaveGame`

**No VTypes.h additions. No Build.cs changes.**

**VGameConstants.h additions (Phase 62):**
- `TutorialWidgetZOrder` (150) — toast pop-up Z-order
- `TutorialHighlightWidgetZOrder` (145) — highlight ring overlay Z-order
- `TutorialLogWidgetZOrder` (55) — Tutorial Log full-screen Z-order
- `TutorialHintAutoDismissSeconds` (5.0f) — default auto-dismiss duration for Tier 2 hints
- `TutorialQueueMaxSize` (4) — max pending queue depth before drops
- `TutorialTier1Count` (5), `TutorialTier2Count` (15), `TutorialTier3Count` (17) — count constants for validation

**VValdruunSaveGame.h additions:**
- `FVTutorialSaveData` USTRUCT: `ShownHintIDs TArray<FName>` + `UnlockedLogEntryIDs TArray<FName>` — stored as TArray (TSet not serializable in USaveGame)
- `FVTutorialSaveData TutorialData` field on `UVValdruunSaveGame`

#### Three-Tier Tutorial Architecture

**Tier 1 — Forced (5 entries):**
IDs: `Tutorial_Movement`, `Tutorial_Interact`, `Tutorial_DialogueChoice`, `Tutorial_CombatStart`, `Tutorial_ItemPickup`
- Must be dismissed by the player (game does not pause)
- Never auto-dismiss regardless of AutoDismissSeconds
- Called directly from Blueprint at specific gameplay moments

**Tier 2 — Contextual (15 entries):**
IDs: `Hint_BreakSystem`, `Hint_BurstBar`, `Hint_StatusEffect`, `Hint_ChainReaction`, `Hint_InCombatSkillMenu`, `Hint_SecondWeaponSlot`, `Hint_DungeonEntry`, `Hint_WaystoneCharge`, `Hint_InnRest`, `Hint_CraftingBench`, `Hint_GuildPost`, `Hint_NullriftWarning`, `Hint_CompanionApproval`, `Hint_CampfireScene`, `Hint_EquipmentScreen`
- Fire once per playthrough; subsequent calls are no-ops
- Auto-dismiss after AutoDismissSeconds (default 5.0s) unless HoldCurrentHint() called
- On The Woven Path (Easy): all Tier 2 hints show automatically via IsWovenPathDifficulty()
- HoldCurrentHint() pauses the timer; player must press dismiss button to close

**Tier 3 — Tutorial Log (17 entries, Elder Bram's voice):**
IDs: `Log_ATBSystem`, `Log_BreakMechanic`, `Log_BurstPhase`, `Log_StatusEffects`, `Log_ChainReactions` (Combat), `Log_LeyLines`, `Log_Nullrift`, `Log_DayNightCycle` (World), `Log_GuildSystem`, `Log_Crafting` (Economy), `Log_ClassSystem`, `Log_Companions`, `Log_ApprovalSystem` (Characters), `Log_ShadowProtagonist`, `Log_TheCascade` (Story), `Log_DifficultySettings`, `Log_AccessibilityOptions` (Accessibility)
- Never shown as toast — only accessible from pause menu Tutorial Log
- UnlockLogEntry() called automatically by VTutorialManager event handlers
- VoiceLineID field plays Elder Bram voice line in detail panel via Blueprint → VAudioManager
- "New" badge shown on newly-unlocked entries; cleared by MarkEntryRead()

#### UVTutorialData (UDataAsset — UI/VTutorialData.h)
- Fields: TutorialID (FName), Tier (EVTutorialTier), Category (EVTutorialCategory), Title, BodyText, ElderBramCitation (FText), VoiceLineID (FName), AutoDismissSeconds (float, default 5.0f)
- Create one DataAsset per tutorial entry: `DA_Tutorial_<TutorialID>`
- Register all assets at startup via `UVTutorialManager::RegisterAllTutorials()`

#### UVTutorialManager (UGameInstanceSubsystem — UI/VTutorialManager.h/.cpp)
- `TryFireTutorial(FName)` — main entry point: looks up registry, checks ShownHintIDs, marks seen, broadcasts `OnTutorialTriggered`; Tier 3 IDs route to `UnlockLogEntry()`
- `UnlockLogEntry(FName)` — adds to UnlockedLogEntryIDs, broadcasts `OnLogEntryUnlocked`; idempotent
- `RegisterTutorial/RegisterAllTutorials` — must be called at startup from Blueprint before any TryFireTutorial calls
- `SaveToSaveGame/LoadFromSaveGame` — serializes TSet↔TArray; VSaveManager must call both
- `ResetAllProgress()` — called by VNewGamePlusManager; clears all sets
- `GetUnlockedLogEntries(EVTutorialCategory)` — returns filtered array for VTutorialLogWidget
- Bound delegates: `OnCombatStarted` (→ Tutorial_CombatStart + Log_ATBSystem/BreakMechanic/StatusEffects), `OnItemPickedUp` (→ Tutorial_ItemPickup), `OnLevelUp` (Lv5 → Hint_SecondWeaponSlot + Log_ClassSystem; Lv10 → Log_Companions), `OnCompanionRecruited` (→ Hint_CompanionApproval + Log_Companions/ApprovalSystem), `OnZoneTransitioned` (city → Hint_WaystoneCharge + Log_LeyLines/DayNightCycle/GuildSystem), `OnNullriftLevelChanged` (≥0.5 → Hint_NullriftWarning + Log_Nullrift), `OnBurstPhaseStarted` (→ Hint_BurstBar + Log_BurstPhase), `OnQuestCompleted` (Quest_ElderBramsSecret → Log_ShadowProtagonist/TheCascade/DifficultySettings/AccessibilityOptions)

#### UVTutorialWidget (Abstract UUserWidget — UI/VTutorialWidget.h/.cpp)
- `ShowTutorial(UVTutorialData*)` — if idle: BeginShow; if showing: queue (max TutorialQueueMaxSize=4)
- `Dismiss()` — fires OnTutorialDismissed; dequeues next pending entry
- `HoldCurrentHint()` — pauses auto-dismiss timer; player must then manually dismiss
- `GetAutoDismissProgress()` — [0.0–1.0] countdown normalized; Blueprint drives a progress bar
- NativeTick only runs while bIsShowing AND bAutoDissmissActive (idle overhead zero)
- BlueprintImplementableEvents: `OnTutorialShown(Data, bAutoDissmiss)`, `OnTutorialDismissed()`

#### UVTutorialHighlightWidget (Abstract UUserWidget — UI/VTutorialHighlightWidget.h/.cpp)
- Optional companion to the toast — draws a ring over a UI element at screen-space position
- `ShowHighlight(FVector2D ScreenPosition, FText HintText)` → fires `OnHighlightShown`
- `NotifyHighlightAcknowledged()` → fires `OnHighlightAcknowledged` + `OnHighlightCleared`
- `ClearHighlight()` → fires `OnHighlightCleared` (forced cancel)
- Not every tutorial uses this; Blueprint decides whether to call ShowHighlight per entry

#### UVTutorialLogWidget (Abstract UUserWidget — UI/VTutorialLogWidget.h/.cpp)
- `PopulateLog(EVTutorialCategory)` → calls VTutorialManager::GetUnlockedLogEntries → fires `OnLogPopulated(Entries, TotalUnlocked)`
- `SetSearchText(FText)` → case-insensitive title+body filter, re-calls PopulateLog
- `NotifyEntrySelected(FName)` → fires `OnEntrySelected(FVLogEntryDisplay)` + calls MarkEntryRead
- `NotifyVoiceRequested()` → fires `OnVoicePlaybackRequested(VoiceLineID)` → Blueprint routes to VAudioManager
- `FVLogEntryDisplay` USTRUCT: TutorialID, Title, BodyText, ElderBramCitation, VoiceLineID, Category, bIsNew
- `NewEntrySinceLastOpen TSet<FName>` — built on first PopulateLog() call; entries removed by MarkEntryRead
- `GetEntryCountForCategory(EVTutorialCategory)` — Blueprint uses for category chip badges

IMPORTANT — DataAsset registration: All 37 tutorial DataAssets must be registered via `RegisterAllTutorials()` before any TryFireTutorial() call. Do this in the GameMode or a Blueprint DataRegistry BeginPlay — before gameplay starts.

IMPORTANT — VSettingsSaveGame.h does NOT exist. Tutorial persistence uses `FVTutorialSaveData` on `UVValdruunSaveGame`, not a separate save file.

IMPORTANT — Tier 3 entries are never toasted. TryFireTutorial() on a Tier 3 ID silently routes to UnlockLogEntry(). Blueprint should NOT call ShowTutorial(widget) for Tier 3 entries — only the log widget shows them.

IMPORTANT — Tutorial_CombatStart Tier 1 fires inside HandleCombatStarted() automatically. Blueprint does NOT need to call TryFireTutorial("Tutorial_CombatStart") manually — doing so would be redundant (no harm, just redundant since ShownHintIDs guards against double-fire).

IMPORTANT — Blueprint setup: Create BP_VTutorialWidget (child of Abstract UVTutorialWidget, ZOrder TutorialWidgetZOrder=150). Bind to VTutorialManager::OnTutorialTriggered and call ShowTutorial(Data) from the handler. Implement OnTutorialShown to animate the toast card in and populate Title/Body text widgets. Wire the dismiss button to call Dismiss(). Create BP_VTutorialHighlightWidget (ZOrder=145) — optional; only add it when a tutorial entry is pointing at a specific UI element. Create BP_VTutorialLogWidget (ZOrder=55) accessible from the pause menu. Wire category filter chips to call PopulateLog(Category). Wire the search field text change to SetSearchText(). Wire row selection to NotifyEntrySelected. Wire the voice button to NotifyVoiceRequested. Call MarkAllEntriesRead() on widget close.

---

### Phase 52 — Half-Race Passive Manager

**New files:** `Source/VGame/Characters/VHalfRaceComponent.h/.cpp`

**No VTypes.h additions** (EVRaceType and EVHalfRaceType were already defined in earlier phases).

**No VGameConstants.h additions** — passive values (AshbloodFireDamageBonus, StonemarkedDefenseBonus, TidesoulPhaseDodgeChance, PrimalSurgeTriggerHPPercent, PrimalSurgeStatBonus) must be defined in VGameConstants.h. If any are missing, add them there — never inline numbers in the component.

**No Build.cs changes.**

#### UVHalfRaceComponent (UActorComponent — Characters/VHalfRaceComponent.h/.cpp)
- Attach to AVProtagonist only. Companions have fixed racial profiles via class stats, not this component.
- `Initialize(EVRaceType InPrimaryRace, EVHalfRaceType InSecondaryRace)` — call from `AVProtagonist::CompleteCharacterCreation()`. Activates primary passive immediately. Guard against double-init (logs warning, returns early).
- `ActivateSecondaryPassive()` — call from `AVProtagonist::ApplyLandmarkBonus(15)`. No-op if already active. Fires `OnSecondaryPassiveActivated(SecondaryRace)` BlueprintImplementableEvent on success.
- `ApplyRacialModifiers(FVCharacterStats& InOutStats)` — called by `AVBaseCharacter::GetStatWithModifiers()`. Modifies DEF/SPD/ATK/MAG/RES/MaxHP in-place. Primary passives always apply after Initialize(); secondary passives only apply after ActivateSecondaryPassive().
- `GetDodgeChanceBonus()` — returns TidesoulPhaseDodgeChance (0.15) for Tidesoul secondary, 0.0 otherwise. Combat resolver reads this before applying physical hits.
- `HasBonusActionAtFullHP()` — returns true for Glimmerborn secondary. VCombatComponent reads in BeginTurn() to grant extra Quick Action slot.
- `IsPrimalSurgeActive(float CurrentHPPercent)` — Wildheart secondary; true when HP < PrimalSurgeTriggerHPPercent (30%). Blueprint reads this to show Surge portrait indicator.
- `IsInitialized()` / `IsSecondaryPassiveActive()` — query functions; Blueprint uses them for character page display.

**Primary passive mapping (8 races):**
- Rimvael: RES +8 (Ice resistance)
- Aethori: SPD +5 (Wind stride)
- Maren: RES +5 (Tidal grace)
- Embral: ATK +(AshbloodFireDamageBonus × 0.5) (Ashblood base — full value at half-race)
- Dwarf: DEF +(StonemarkedDefenseBonus × 0.5) (Stonemarked base — full value at half-race)
- LuminaeFae: RES +6, MaxHP +20 (Auric glow)
- Umbrel: RES +7 (Shadow veil)
- Ferali: ATK +6, MaxHP +15 (Beastkin vigor)

**Secondary passive mapping (8 half-races, active at Lv15):**
- Frostkin: RES +20 (Ice immunity — stacks with Rimvael primary)
- Galeborn: SPD +8 (Gale step — stacks with Aethori primary)
- Tidesoul: no stat mod; 15% physical dodge via GetDodgeChanceBonus()
- Ashblood: ATK +(AshbloodFireDamageBonus × 1.0) additive; fire taken −20% handled at damage formula level
- Stonemarked: DEF +StonemarkedDefenseBonus (stacks with Dwarf primary)
- Glimmerborn: no stat mod; bonus Quick Action via HasBonusActionAtFullHP()
- Veilborn: RES +14 (Shadow step)
- Wildheart: ATK/DEF +(PrimalSurgeStatBonus = 25%) when HP < 30%; applied inside ApplyRacialModifiers() by reading CurrentHP from owner cast to AVBaseCharacter

IMPORTANT — Primary passive vs secondary passive for Embral/Dwarf: the primary half-value and secondary full-value are additive. At Lv15 an Embral/Ashblood protagonist gets both the 0.5× and 1.0× ATK bonus, totalling 1.5× AshbloodFireDamageBonus on ATK. Same pattern for Dwarf/Stonemarked on DEF. This is intentional.

IMPORTANT — Wildheart ApplyRacialModifiers() casts GetOwner() to AVBaseCharacter to read CurrentHP. If the owner is null or the cast fails it skips the bonus silently. Do NOT change this to a stored HP reference — it must read live values.

IMPORTANT — Non-stat passives (Tidesoul dodge, Glimmerborn bonus action, Wildheart Surge) are implemented as query functions, not stat modifiers. The combat systems that need these must call the query functions at the moment of decision — do not cache the result between turns.

IMPORTANT — Blueprint setup: Create BP_VHalfRaceComponent (child of UVHalfRaceComponent). Implement OnSecondaryPassiveActivated to play the Lv15 racial awakening effect and push a one-line HUD notification with the passive name. VCharacterPageWidget reads GetPrimaryRace() and IsSecondaryPassiveActive() for the character page header.

---

### Phase 49 Patch — QTE Parry System

**Modified files:**
- `VTypes.h` — added `EVQTEPromptButton` enum (4 values: ButtonA/B/C/D, maps to face buttons)
- `VGameConstants.h` — added `QTEParrySequenceLength` (3) and `QTEParryStepWindowSeconds` (0.5f)
- `VGuardParrySystem.h/.cpp` — replaced single-button parry with 3-step QTE sequence
- `VClassBase.h` — added `bCanParry` (EditAnywhere bool, default false) under "Combat Capabilities" section

**Design change:** The original parry was a single `AttemptParry(float)` call within a 0.3s window. This patch replaces it with a QTE sequence of 3 randomly generated button prompts, each with a 0.5s per-step window. Effects on success are identical (0 damage, 50% return, +20 Burst).

**Parry-capable classes:** Ruinedge, Mirrorclad, Resonance Blade only. All other classes can Guard (−30% damage) or Dodge (Quick Action) but cannot Parry. Set `bCanParry = true` on `DA_Class_Ruinedge`, `DA_Class_Mirrorclad`, `DA_Class_ResonanceBlade` in the editor. Leave false on all 8 others. Enemies always have `bCanParry = false`.

**API changes (Blueprint must update):**
- `OpenParryWindow()` → `OpenParryWindow(float RawAttackDamage)` — now takes the attack damage upfront (stored as `PendingRawAttackDamage` for use at sequence completion)
- `AttemptParry(float)` — **REMOVED**. Replaced by `SubmitQTEInput(EVQTEPromptButton)` which the input system calls once per player button press
- New query functions: `GetQTESequence()` (returns current 3-prompt array), `GetQTECurrentStep()` (returns -1 when inactive)
- `SetCanParry(bool)` — call once at class assignment from `AVProtagonist::CompleteCharacterCreation()` and `AVCompanion::InitFromData()`, passing `ClassDataAsset->bCanParry`
- `CanParry()` — Blueprint reads this to show/hide QTE prompt icons in the reaction UI

**New delegates:**
- `OnParryWindowOpened(EVQTEPromptButton FirstButton)` — fires with the FIRST button only; subsequent buttons delivered one at a time via `OnQTEStepCompleted`
- `FOnQTEStepCompleted(int32 CompletedStepIndex, EVQTEPromptButton NextButton, bool bIsLastStep)` — fires after each correct press; UI fades out current icon and fades in next
- `FOnQTEStepFailed` — fires before state clears on wrong button; UI plays a failure flash

**Flow:** Enemy calls `OpenParryWindow(damage)` → class gate checked (`bCanParry`) → if false, silently returns and hit resolves via `ProcessIncomingDamage()` → if true, sequence generated → `OnParryWindowOpened(FirstButton)` broadcast → player presses 3 correct buttons via `SubmitQTEInput()` → `CompleteQTESequence()` fires `OnPerfectParry`. Wrong button or step timeout → `FailQTESequence()` fires `OnParryWindowClosed`.

IMPORTANT — `GenerateQTESequence()` picks each button fully randomly (allows repeats). This prevents the player from memorising fixed patterns.

IMPORTANT — `PendingRawAttackDamage` is set when the enemy commits the attack. By the time all 3 buttons are pressed the original call stack is gone — storing it at open time is the only valid approach.

IMPORTANT — Blueprint `SubmitQTEInput()` should be wired to all four face button inputs while `IsParryWindowOpen()` is true AND `CanParry()` is true. Pressing a face button outside a parry window is a no-op.

IMPORTANT — Reaction UI: read `CanParry()` at character page open time to decide whether to show QTE prompt slots or only the Guard/Dodge options. Non-parry classes should not see the parry icon at all.

---

### Phase 41 — New Game Plus Manager

**New files:** `Source/Valdruun/Progression/VNewGamePlusManager.h/.cpp`

**Modified files:** `Source/Valdruun/Save/VValdruunSaveGame.h` (FVNewGamePlusSaveData struct + NGPlusData field), `VGameConstants.h` (Phase 41 NG+ constants block)

**VGameConstants.h additions (Phase 41):**
- `NGPlusEnemyScalingUnveiled` (1.5f) — extra HP/ATK multiplier for Normal in NG+
- `NGPlusEnemyScalingNullborn` (2.0f) — extra HP/ATK multiplier for Hard in NG+
- `NGPlusRequiredDestroyedAnchors` (9) — all anchors must be Destroyed for Unveiled Archive

**VValdruunSaveGame.h additions:**
- `FVNewGamePlusSaveData` USTRUCT (bIsNewGamePlus bool, NGPlusRunNumber int32, UnlockedExclusiveContentIDs TArray<uint8> — circular-include-safe uint8 serialization of EVNGPlusExclusiveUnlock)
- `FVNewGamePlusSaveData NGPlusData` field on `UVValdruunSaveGame`

**No Build.cs changes.**

#### EVNGPlusExclusiveUnlock (defined in VNewGamePlusManager.h)
- 4 values: `ArchonRematches / HeraldGauntlet / UnveiledArchive / TrueEndingRoute`
- ArchonRematches and HeraldGauntlet: always granted on every NG+ run
- UnveiledArchive: requires all 9 Null Anchors Destroyed (NGPlusRequiredDestroyedAnchors = 9)
- TrueEndingRoute: requires `bKaelsEmberObtained == true` on the completed save

#### UVNewGamePlusManager (UGameInstanceSubsystem — Progression/VNewGamePlusManager.h/.cpp)
- `CanStartNewGamePlus(CompletedSave)` — checks `DecisionFlags["CascadeComplete"] != 0`
- `StartNewGamePlus(Save)` — transforms a completed save IN-PLACE in 6 steps:
  1. Determine new run number (Save->NGPlusData.NGPlusRunNumber + 1)
  2. Snapshot carry-over data before reset
  3. Reset story-critical fields (DecisionFlags, quests, dungeons, anchors, world corruption, chapter→0)
  4. Re-apply carry-over data (protagonist/companions/inventory/world/map/bestiary/codex/settings)
  5. Call SetNGPlusFlags() — writes NG+ DecisionFlags into the clean map
  6. Write NGPlusData struct onto the save
- `IsNewGamePlus()`, `GetNGPlusRunNumber()`, `IsExclusiveContentUnlocked(EVNGPlusExclusiveUnlock)` — query API
- `GetCurrentLevelCap()` — returns LevelCapNewGamePlus (50) in NG+, LevelCapStandard (30) otherwise
- `GetEnemyHPScaling()` / `GetEnemyATKScaling()` — reads VDifficultySubsystem for difficulty, returns 1.0/1.5/2.0
- `GetNGPlusBadgeText()` — FText::GetEmpty() if not NG+; "NG+" for run 1; "NG+N" for run N ≥ 2
- `SaveToSaveGame(SaveGame)` / `LoadFromSaveGame(SaveGame)` — persistence hooks for VSaveManager
- Private helpers: `CountDestroyedAnchors()`, `UnlockExclusiveContent()`, `ApplyProtagonistCarryOver()`, `ApplyCompanionCarryOver()`, `ApplyWorldCarryOver()`, `SetNGPlusFlags()`

**What carries over:** protagonist level/skills/SP/weapons/race/class/origin, companion data (level/skills/SP/weapons), approval values, campfire history, pets, all inventory, city standings, Unveiled Rank, crafting, Waystone beacons, max charge cap, Memory Stones, Resonance Discs found, map reveals, Bestiary, Codex, achievements, settings

**What resets:** chapter (→0 Prologue), DecisionFlags (story replays fresh), quests, dungeon progress, Null Anchor states (→Unknown), zone Nullrift levels, DayNumber, CurrentWaystoneCharges, companion recruitment state (must re-recruit), first-city-visit triggers, active guild commissions

**NG+ DecisionFlags set by SetNGPlusFlags():**
- `"NGPlus_Active"` = 1 (always)
- `"NGPlus_RunNumber"` = run number (always)
- `"NGPlus_ArchonRematches_Active"` = 1 (always)
- `"NGPlus_HeraldGauntlet_Unlocked"` = 1 (always)
- `"NGPlus_UnveiledArchive_Unlocked"` = 1 (conditional: all 9 anchors destroyed)
- `"NGPlus_TrueEndingRoute_Unlocked"` = 1 + `"HasKaelsEmber"` = 1 (conditional: Kael's Ember obtained)

IMPORTANT — In-place transformation: StartNewGamePlus() modifies the UVValdruunSaveGame pointer directly. Blueprint must NOT continue using any snapshotted references to the save's data after calling StartNewGamePlus() — the object's fields will have changed.

IMPORTANT — Phase 59 hookups required:
1. VSaveManager::CollectSaveData() must call VNewGamePlusManager::SaveToSaveGame()
2. VSaveManager::ApplySaveData() must call VNewGamePlusManager::LoadFromSaveGame()
3. VExperienceManager must call VNewGamePlusManager::GetCurrentLevelCap() instead of LevelCapStandard directly
4. VCompanionManager::RecruitCompanion() must check for existing CompanionData entries and restore them (companion carry-over stats will not activate otherwise)
5. VHUD must call GetNGPlusBadgeText() and IsNewGamePlus() to show/hide the badge widget
6. VSaveLoadWidget must call IsNewGamePlus() + GetNGPlusBadgeText() for save slot display

IMPORTANT — Protagonist XP reset: CurrentXP resets to 0; Level does NOT. This is intentional. The player earned their level in the previous run — they keep it, but re-earn XP toward 50.

IMPORTANT — Companion recruitment: RecruitedCompanionIDs is emptied but CompanionData entries remain in the save. VCompanionManager::RecruitCompanion() in a NG+ run should check for an existing CompanionData entry by CompanionID before initializing from defaults. Without Phase 59 hookup, companions initialize at Level 1 even though their NG+ carry-over data is present.

IMPORTANT — Blueprint setup: Create BP_VNewGamePlusManager (child of UVNewGamePlusManager) — no designer properties needed; subsystem auto-registers. Main menu "New Game+" button calls CanStartNewGamePlus(LoadedSave). On slot confirm, call StartNewGamePlus(Save) then VSaveManager::SaveToSlot() then load from that slot. VHUD: add a text widget calling GetNGPlusBadgeText(), visible only when IsNewGamePlus() is true.

---

### Phase 57 — Chapter Announcement System

**New files:**
- `Source/VGame/UI/VChapterAnnouncementWidget.h/.cpp`
- `Source/VGame/UI/VPrologueCardWidget.h/.cpp`

**Modified files:**
- `VGameConstants.h` — Phase 57 constants block added
- `Audio/VSevenfoldTracker.h` — `EVMotifScene::FinaleAnnouncement` added to enum
- `Audio/VSevenfoldTracker.cpp` — `GetNotesForScene()` case for FinaleAnnouncement

**VGameConstants.h additions (Phase 57):**
- `ChapterAnnouncementWidgetZOrder` (110) — supersedes ZoneTransitionWidgetZOrder (100) as highest Z
- `PrologueCardWidgetZOrder` (110) — same Z-order tier
- `ChapterAnnouncementFadeToBlackSeconds` (0.5f), `ChapterAnnouncementIconFadeInSeconds` (0.5f), `ChapterAnnouncementNumberFadeInSeconds` (0.3f), `ChapterAnnouncementTitleFadeInSeconds` (0.4f), `ChapterAnnouncementSubtitleFadeInSeconds` (0.3f)
- `ChapterAnnouncementHoldSeconds` (2.0f), `ChapterAnnouncementFadeFromBlackSeconds` (0.5f)
- `ChapterAnnouncementSkipHoldSeconds` (2.0f) — hold-to-skip threshold (repeat visits only)
- `ChapterAnnouncementMusicDuckFadeSeconds` (0.3f)
- VPrologueCardWidget reuses ChapterAnnouncement* constants — no separate Prologue-only durations

**VSevenfoldTracker additions:**
- `EVMotifScene::FinaleAnnouncement` — returns `{0,1,2,3,4,5}` (notes 1–6). Note 7 (index 6) deliberately absent — withheld for True Ending only. Called from VChapterAnnouncementWidget::TickHold() when ChapterIndex == 9.

**No VTypes.h additions. No Build.cs changes. No save data additions.**

#### EVAnnouncementPhase (defined in VChapterAnnouncementWidget.h)
9 states: Idle, FadeToBlack, IconFadeIn, NumberFadeIn, TitleFadeIn, SubtitleFadeIn, Hold, FadeFromBlack, Complete

#### FVChapterKingdomIconSet USTRUCT (defined in VChapterAnnouncementWidget.h)
Wrapper struct: `TArray<TObjectPtr<UVKingdomDisplayData>> Kingdoms`
Needed because UE5 UPROPERTY does not support `TArray<TArray<>>`. ChapterIconSets is a `TArray<FVChapterKingdomIconSet>` with 10 entries (one per chapter, assigned in editor).

#### UVChapterAnnouncementWidget (Abstract UUserWidget — UI/VChapterAnnouncementWidget.h/.cpp)
- Binds to `VChapterStateMachine::OnChapterTransitionBegin` (step 2 of 9 in the chapter transition pipeline). The save, zone unlock, and spawn refresh run in the background while the card plays — the widget is purely cosmetic.
- `BeginAnnouncement(UVChapterData* Chapter, bool bIsFirstVisit)` — guard against double-trigger (logs warning, returns early). First-visit: skip disabled. Repeat-visit: skip unlocked after SkipHoldSeconds.
- `NotifySkipInputHeld(float DeltaTime)` / `NotifySkipInputReleased()` — Blueprint calls these from the skip input action binding. Skip only fires during Hold phase.
- `SkipToFadeOut()` — forces all alphas to 1.0, fires hold events if they haven't fired, jumps to FadeFromBlack.
- `DuckAllMusic()` — calls `FadeOutLayer()` on all 4 EVMusicLayerIndex values with ChapterAnnouncementMusicDuckFadeSeconds. Called once when FadeToBlack completes. Music restore is Blueprint's job inside `OnAnnouncementComplete()` via `VAudioManager::SetCurrentKingdom()`.
- Per-element alpha floats: `OverlayAlpha`, `IconAlpha`, `NumberAlpha`, `TitleAlpha`, `SubtitleAlpha`. All BlueprintPure getters. Blueprint binds these to individual widget render opacities every tick.
- `GetCurrentKingdomIconSet()` — returns `ChapterIconSets[ChapterIndex].Kingdoms` (empty for Chapter 7 — Archon Hunt has no single kingdom; Blueprint handles composite Archon seal).
- `GetChapterTextColor()` — returns PrimaryColor from the first kingdom in the set, fallback FLinearColor::White (used for Chapter 7 and any misconfigured entries).
- `ShouldShowContent()` — true from IconFadeIn through FadeFromBlack (hides in Idle, FadeToBlack, Complete).
- `ShouldShowSkipIndicator()` — true only during Hold when `!bIsFirstVisit && !bSkipAvailable` (counts up) or `bSkipAvailable` (counts down).
- Chapter number strings: "Prologue", "Chapter One" through "Chapter Eight", "Finale" — static helper, hardcoded NSLOCTEXT in .cpp.
- Chapter subtitle strings: 10 hardcoded NSLOCTEXT lines per GDD § 17 (e.g., Prologue: "A town. A rope. Fourteen years of counting." — Finale: "Nine points. One answer. No guarantees.").
- Hold phase fires `EVMotifScene::FinaleAnnouncement` via VSevenfoldTracker when ChapterIndex == 9. Guard: `bHoldEventsHaveFired` prevents double-fire on fast-skip path.
- BlueprintImplementableEvents: `OnPhaseChanged(EVAnnouncementPhase)`, `OnScreenFullyBlack()`, `OnHoldPhaseBegin()`, `OnAnnouncementComplete()`

#### UVPrologueCardWidget (Abstract UUserWidget — UI/VPrologueCardWidget.h/.cpp)
- Triggered explicitly by the opening cinematic Blueprint when the scene resolves to the Hearthpost exterior. NOT bound to OnChapterTransitionBegin — that handles all other chapters via VChapterAnnouncementWidget.
- 4-phase sequence (Idle → FadeToBlack → TextFadeIn → Hold → FadeOut → Complete), total ≈ 3.5s.
- No skip. No subtitle. No kingdom icon. The card always plays in full.
- Two fixed display lines: "Prologue" and "The Hearthpost" — hardcoded NSLOCTEXT, not sourced from any DataAsset.
- Both text lines share one `TextAlpha` — they reveal together (no stagger).
- `ShouldShowText()` — true from TextFadeIn through FadeOut; text lingers as the world reveals during FadeOut.
- BlueprintImplementableEvents: `OnPhaseChanged(EVPrologueCardPhase)`, `OnCardComplete()` — Blueprint must call `RemoveFromParent()` in OnCardComplete before starting Elder Bram dialogue.
- Phase timing reuses ChapterAnnouncement* constants: FadeToBlack=0.5s, TextFadeIn=0.5s (IconFadeInSeconds), Hold=2.0s, FadeOut=0.5s.

IMPORTANT — VChapterAnnouncementWidget binds to OnChapterTransitionBegin (step 2). Chapters 1–9 all go through this path. The Prologue (chapter 0) does NOT — the cinematic Blueprint handles it directly with VPrologueCardWidget.

IMPORTANT — Chapter 7 (Archon Hunt) has no single kingdom identity. `ChapterIconSets[7].Kingdoms` is left empty by the designer. Blueprint detects an empty array from `GetCurrentKingdomIconSet()` and renders a composite Archon seal icon instead. The text color falls back to white.

IMPORTANT — Music duck is one-way from C++. `DuckAllMusic()` fades all 4 layers out over 0.3s. The music does not auto-restore — Blueprint must call `VAudioManager::SetCurrentKingdom(NewKingdomTag)` inside `OnAnnouncementComplete()` to reload the correct kingdom track. If AudioManager is not found, a warning is logged and the announcement continues without ducking (no crash).

IMPORTANT — Skip system: `bSkipAvailable` is only set to true when `bIsFirstVisit == false`. The input binding should call NotifySkipInputHeld/Released regardless — the system gates skip activation internally.

IMPORTANT — bHoldEventsHaveFired guard: TickHold fires the Sevenfold Motif (Finale only) exactly once. SkipToFadeOut also fires it if the skip happens before TickHold runs. Both paths check and set this flag.

IMPORTANT — Blueprint setup: Create BP_VChapterAnnouncementWidget (child of Abstract UVChapterAnnouncementWidget, ZOrder ChapterAnnouncementWidgetZOrder=110). Assign ChapterIconSets array (10 entries) in defaults. Bind to VChapterStateMachine::OnChapterTransitionBegin in the Level Blueprint or Game Mode Blueprint — call `BeginAnnouncement(ChapterData, bIsFirstVisit)` from the delegate. In OnAnnouncementComplete, call RemoveFromParent(), restore music via VAudioManager::SetCurrentKingdom(), and allow gameplay to resume. Create BP_VPrologueCardWidget (child of Abstract UVPrologueCardWidget, same Z=110). Opening cinematic Blueprint creates and adds it, calls BeginCard(). Implements OnCardComplete to RemoveFromParent and start Bram dialogue.

---

### Phase 58 — Equipment System

**New files:**
- `Source/VGame/Items/VEquipmentSlot.h`
- `Source/VGame/Items/VEquipmentComponent.h/.cpp`
- `Source/VGame/Items/VStatRecalculationSystem.h/.cpp`
- `Source/VGame/UI/VEquipmentWidget.h/.cpp`

**Modified files:** `VGameConstants.h` — Phase 58 constants block added

**VGameConstants.h additions (Phase 58):**
- `EquipmentWidgetZOrder` (50) — below character page (60) and chapter announcements (110)
- `EquipmentStatDeltaThreshold` (0.01f) — minimum delta to show a stat comparison row (prevents noise from float rounding)

**No VTypes.h additions. No Build.cs changes. No save data additions** (save-safe setters on VEquipmentComponent handle load restoration without new save fields).

#### EVEquipmentSlot (defined in VEquipmentSlot.h)
4 values: `PrimaryWeapon / SecondaryWeapon / Armor / Accessory`

#### FVEquipmentStatBonuses USTRUCT (defined in VEquipmentSlot.h)
- `ATKBonus` (float) — **live in Phase 58**; summed from PrimaryWeapon->ATKBonus + SecondaryWeapon->ATKBonus
- `DEFBonus / MAGBonus / RESBonus / SPDBonus / MaxHPBonus` — all 0.0f stubs; VArmorData does not exist yet. These fields are present so the pipeline is wired correctly — they will go live when VArmorData is created.

#### UVEquipmentComponent (UActorComponent — Items/VEquipmentComponent.h/.cpp)
- Attach to AVBaseCharacter. BeginPlay caches owner via `Cast<AVBaseCharacter>(GetOwner())`.
- `EquipWeapon(UVWeaponData*, EVEquipmentSlot)` — validates slot is a weapon slot + not locked; returns old weapon to inventory via `VInventoryComponent::AddItem(FName, 1)`; stores new weapon; calls TriggerStatRecalculation(); broadcasts OnEquipmentChanged.
- `Equip(UVItemData*, EVEquipmentSlot)` — same pipeline for Armor/Accessory slots.
- `Unequip(EVEquipmentSlot)` — returns current item/weapon to inventory; clears slot; triggers stat recalc + broadcasts.
- `IsSlotLocked(EVEquipmentSlot)` — returns true for SecondaryWeapon when `OwnerCharacter->BaseStats.Level < ValdruunConstants::SecondWeaponSlotLevel` (5). All other slots are always unlocked.
- `GetAggregateStatBonuses()` — sums ATKBonus from both weapon slots only. DEF/MAG/RES/SPD/MaxHP bonus fields are 0.0f stubs.
- `SetEquippedWeaponDirect(UVWeaponData*, EVEquipmentSlot)` / `SetEquippedItemDirect(UVItemData*, EVEquipmentSlot)` — bypass the full pipeline (no inventory return, no stat recalc, no broadcast). Called by VSaveManager only during load restoration. Never call from gameplay code.
- `OnEquipmentChanged` delegate — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentChanged, EVEquipmentSlot, Slot, bool, bEquipped)`. Blueprint/VEquipmentWidget binds to this for automatic slot icon refresh.

**Equip pipeline order (must not change):**
1. Guard: slot type must match item type (weapon slot ↔ weapon, armor/accessory ↔ item)
2. Guard: slot must not be locked (SecondaryWeapon Level 5 gate)
3. Return old item to inventory (if slot occupied)
4. Store new item in slot
5. Call VSkillEffectExecutor::NotifyWeaponChanged() stub (no-op until Phase 59 hookup)
6. TriggerStatRecalculation() — `GI->GetSubsystem<UVStatRecalculationSystem>()->RecalculateAll(OwnerCharacter)`
7. Broadcast OnEquipmentChanged

#### UVStatRecalculationSystem (UGameInstanceSubsystem — Items/VStatRecalculationSystem.h/.cpp)
- `RecalculateAll(AVBaseCharacter*)` — runs all 5 stages in order, returns FVCharacterStats, broadcasts OnStatsRecalculated.
- `RecalculateAfterEquipChange(AVBaseCharacter*)` — alias for RecalculateAll(); exists to make call sites at VEquipmentComponent more readable.
- `RecalculateDifficulty(AVBaseCharacter*)` — applies only Stage 5 (difficulty HP scaling) on top of Character->BaseStats. Used when only difficulty changed, not the full modifier stack.
- `OnStatsRecalculated` delegate — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStatsRecalculated, AVBaseCharacter*, Character, FVCharacterStats, FinalStats)`. VEquipmentWidget and stat sheet listen to avoid per-frame polling.

**Pipeline stages (order must not change):**
1. `Stage_GetBaseStats` — copies Character->BaseStats directly (raw unmodified numbers, not GetStatWithModifiers)
2. `Stage_ApplyEquipmentBonuses` — reads VEquipmentComponent::GetAggregateStatBonuses(); clamps CurrentHP to new MaxHP
3. `Stage_ApplyBuffModifiers` — per stat: `Stat *= (1.0 + GetTotalStatModifier()); Stat += GetTotalFlatBonus(); Stat = Max(0, Stat)`. MaxHP floor is 1.0 not 0.
4. `Stage_ApplyRacialModifiers` — FindComponentByClass<UVHalfRaceComponent>(); no-op for companions and enemies (component absent)
5. `Stage_ApplyDifficultyHP` — `MaxHP *= DifficultySystem->GetPartyHPMultiplier()` (Easy=1.30, Normal=1.00, Hard=0.80); clamped to min 1.0

IMPORTANT — RecalculateAll() does NOT write back to BaseStats. BaseStats are the authoritative raw numbers managed by VExperienceManager/LevelUp. The pipeline returns a FVCharacterStats with live values and broadcasts it — callers decide what to do with the result. GetStatWithModifiers() on VBaseCharacter is the existing per-frame read path and is not replaced by this system.

#### FVStatComparisonRow USTRUCT (defined in VEquipmentWidget.h)
- `StatLabel` (FText), `CurrentValue` (float), `NewValue` (float), `Delta` (float, NewValue−CurrentValue), `DeltaColor` (FLinearColor)
- DeltaColor assignment: `Delta > 0.01f` → green (0.2, 0.9, 0.2); `Delta < -0.01f` → red (0.9, 0.2, 0.2); else → White

#### UVEquipmentWidget (Abstract UUserWidget — UI/VEquipmentWidget.h/.cpp)
- `OpenForCharacter(AVBaseCharacter*)` — caches character + VEquipmentComponent (TWeakObjectPtr for GC safety); fires OnSlotsRefreshed().
- `Close()` — fires OnWidgetClosed(), clears cached refs, calls RemoveFromParent().
- `NotifySlotSelected(EVEquipmentSlot)` — checks IsSlotLocked(); if locked fires OnLockedSlotClicked(); if valid: sets ActiveSlot, calls BuildFilteredInventory(), fires OnInventoryFiltered().
- `NotifyItemHovered(UVWeaponData*, UVItemData*)` — computes comparison rows (weapon: BuildWeaponComparisonRows; item: BuildItemComparisonRows); fires OnStatComparisonReady(). Fires even if Rows is empty — Blueprint shows "No stat changes" fallback.
- `NotifyEquipConfirmed(UVWeaponData*, UVItemData*)` — calls EquipWeapon() or Equip() on component; on success: OnSlotsRefreshed() + OnStatComparisonCleared(); on failure: OnEquipFailed(Reason).
- `BuildFilteredInventory()` — **defers to Blueprint**. Resolving FName→UVWeaponData* DataAssets requires VDataRegistry, which is only safe to call from Blueprint EventGraph at runtime. C++ logs an explanation and fires OnInventoryFiltered with empty arrays. Blueprint must call GetAllItems() on VInventoryComponent and resolve via UVDataRegistry weapon lookup.
- `BuildWeaponComparisonRows()` — simulates swapping hovered weapon into ActiveSlot: subtracts current slot's ATKBonus from aggregate, adds hovered weapon's ATKBonus, computes delta vs current ATK. Only adds a row if `|delta| > 0.01f`.
- `BuildItemComparisonRows()` — always returns empty TArray. VItemData has no stat bonus fields; Phase 58 stub until VArmorData exists.

IMPORTANT — VArmorData does not exist. FVEquipmentStatBonuses::DEFBonus and all non-ATK fields are permanent 0.0f stubs until a future patch creates VArmorData. BuildItemComparisonRows() always returns empty, and Blueprint should show "No stat changes" for all armor/accessory hovers.

IMPORTANT — BuildFilteredInventory() is a Blueprint delegation boundary. The C++ method fires OnInventoryFiltered with two empty arrays and logs a message explaining that Blueprint must populate them via VDataRegistry. This is the correct architecture — VDataRegistry DataAsset lookups require the async object loading pipeline available in Blueprint.

IMPORTANT — Phase 59 hookup stubs required:
1. VBuffStackManager::ApplyBuff() and TickBuffs() should call RecalculateAll()
2. VDifficultySubsystem::SetDifficulty() should call RecalculateAll() for all active party members
3. VHalfRaceComponent::ActivateSecondaryPassive() should call RecalculateAll()
4. VSkillEffectExecutor should call VEquipmentComponent::NotifyWeaponChanged() when weapon skill trees need updating

IMPORTANT — Save/load pattern: VSaveManager calls SetEquippedWeaponDirect() / SetEquippedItemDirect() when restoring save data. These bypass the full equip pipeline intentionally — no inventory return, no stat recalc. After all slots are restored, VSaveManager should call RecalculateAll() once to rebuild live stats from the restored state.

IMPORTANT — Blueprint setup: Create BP_VEquipmentWidget (child of Abstract UVEquipmentWidget, ZOrder EquipmentWidgetZOrder=50). Bind four slot buttons to call NotifySlotSelected(Slot). Bind inventory item hover/unhover to NotifyItemHovered/NotifyItemUnhovered. Bind equip confirm button to NotifyEquipConfirmed. Implement OnSlotsRefreshed to re-query GetEquippedWeapon/GetEquippedItem for all 4 slots. Implement OnInventoryFiltered to populate the item list panel using VDataRegistry lookups from the VInventoryComponent::GetAllItems() result. Implement OnStatComparisonReady to show the comparison panel. Implement OnLockedSlotClicked to show "Requires Level 5" tooltip.

---

### Phase 61 — NPC Navigation System

**New files:**
- `Source/VGame/NPC/VNPCNavigationComponent.h/.cpp`
- `Source/VGame/NPC/VNPCScheduleExecutor.h/.cpp`

**No VTypes.h additions. No VGameConstants.h additions. No Build.cs changes. No save data additions** — navigation state is transient; schedule positions rebuild from VTimeSubsystem on every zone load.

#### UVNPCNavigationComponent (UActorComponent — NPC/VNPCNavigationComponent.h/.cpp)
- Attach to AVNPCCharacter. `BeginPlay()` caches owner, sets CharacterMovement::MaxWalkSpeed from WalkSpeed (150 cm/s default), and enables bUseRVOAvoidance.
- `MoveToSchedulePosition(FVScheduleSlot)` — looks up destination actor by Slot.LocationTag via GetAllActorsWithTag(); checks nav path via UNavigationSystemV1::FindPathSync(); falls back to teleport on nav failure with a designer warning; calls BeginMove() if path found.
- `PauseNavigation()` — stops movement (StopMovementImmediately), sets bIsPaused, preserves PendingDestination so ResumeNavigation() can restart. Called by AVNPCCharacter::Interact() at dialogue start.
- `ResumeNavigation()` — calls BeginMove(PendingDestination) if bIsPaused and destination is valid. Called from Blueprint or VDialogueManager::OnDialogueEnded.
- `StopNavigation()` — full stop: clears bIsMoving, bIsPaused, PendingDestination, disables Tick.
- `BeginMove(FVector)` — calls UAIBlueprintHelperLibrary::SimpleMoveToLocation, enables TickComponent, calls SetWalkingAnimation(true).
- `TickComponent` — enabled only while bIsMoving; checks 2D distance to PendingDestination; calls OnArrived() when distance ≤ ArrivalTolerance (60 cm default). Uses flat XY distance to handle uneven terrain.
- `OnArrived()` — snaps NPC to exact destination, disables Tick, calls SetWalkingAnimation(false), broadcasts OnMoveCompleted(LocationTag).
- `SetWalkingAnimation(bool)` — writes MovementSpeed to UVAnimationStateComponent (WalkSpeed or 0.0f); graceful no-op if component absent (not all NPC types use Spine).
- `FindLocationForTag(FName, FVector&)` — GetAllActorsWithTag(); uses first match; warns if multiple actors share the same tag.
- `HasNavPathTo(FVector)` — UNavigationSystemV1::FindPathSync(); returns false if no NavSys or no NavData.
- `OnMoveCompleted` DYNAMIC_MULTICAST_DELEGATE — fired on arrival; VNPCScheduleExecutor and Blueprint can bind.

**Settings:** `WalkSpeed` (150 cm/s), `ArrivalTolerance` (60 cm) — both EditAnywhere so designers can tune per-NPC.

IMPORTANT — NavMesh requirement: Every city/zone level must have a RecastNavMesh volume covering all NPC path areas. If no path is found, the NPC teleports directly and a Warning is logged so the designer knows to fix the NavMesh. NPCs never get permanently stuck.

IMPORTANT — Collision setup: NPC capsule collision vs. Player channel should be set to Overlap (not Block) in Blueprint so NPCs never physically block the player. bUseRVOAvoidance handles NPC-to-NPC avoidance automatically.

IMPORTANT — Tick is disabled at rest: Tick is enabled by BeginMove() and disabled by OnArrived() or StopNavigation(). Zero overhead while NPC is stationary.

#### UVNPCScheduleExecutor (UObject — NPC/VNPCScheduleExecutor.h/.cpp)
- `Initialize(UObject* WorldContext, FName ZoneID)` — binds to VTimeSubsystem::OnTimezoneChanged; calls RefreshAllNPCs(CurrentZone) immediately so NPCs spawn at correct positions mid-day.
- `Shutdown()` — removes delegate binding, clears all state.
- `RefreshAllNPCs(EVTimeZone)` — gets TArray<AVNPCCharacter*> from VNPCManager::GetNPCsInCity(ManagedZoneID); calls DispatchScheduleToNPC() for each valid NPC.
- `RefreshSingleNPC(AVNPCCharacter*, EVTimeZone)` — for NPCs spawned after Initialize() that missed the last zone event.
- `HandleTimezoneChanged(OldZone, NewZone)` — calls RefreshAllNPCs(NewZone).
- `DispatchScheduleToNPC(NPC, Zone)` — reads NPC->NPCDataAsset->Schedule->GetSlotForZone(Zone); if slot found: calls VNPCNavigationComponent::MoveToSchedulePosition(Slot). Calls ApplyNightVisibility() first.
- `ApplyNightVisibility(NPC, bNight)` — EVNPCType::Generic NPCs: SetActorHiddenInGame(bNight) + SetActorEnableCollision(!bNight). All other types (KeyNPC, Shopkeeper, etc.) stay visible and navigate to indoor Night slot.

IMPORTANT — One executor per zone: Level Blueprint or VZoneManager creates one UVNPCScheduleExecutor per populated city/zone, calls Initialize(WorldContext, ZoneID), and calls Shutdown() on zone unload.

IMPORTANT — ManagedZoneID vs HomeCity: VNPCManager::GetNPCsInCity() filters by NPC->HomeCity. ManagedZoneID should match the city ID used in VAllZonesData.h / VCityIDs namespace. Dungeon zones with no NPC population return an empty array — RefreshAllNPCs is a no-op.

IMPORTANT — Blueprint setup: Create BP_VNPCNavigationComponent (child of UVNPCNavigationComponent). In BP_VNPCCharacter's BeginPlay, call Interact → PauseNavigation; bind VDialogueManager::OnDialogueEnded to ResumeNavigation. In Level Blueprint, create UVNPCScheduleExecutor, call Initialize(self, ZoneID). On Level EndPlay, call Shutdown().

---

### Phase 60 — Animation State Driver

**New files:**
- `Source/VGame/Characters/VAnimationStateData.h`

**Modified files:**
- `Source/VGame/Characters/VAnimationStateComponent.h/.cpp` — fully expanded from Phase 33 Patch B stub
- `VGameConstants.h` — Phase 60 constants block added (`WalkSpeedThreshold`, `RunSpeedThreshold`)

**VGameConstants.h additions (Phase 60):**
- `WalkSpeedThreshold` (10.0f) — minimum cm/s for Walk state (filters standing jitter)
- `RunSpeedThreshold` (350.0f) — minimum cm/s for Run state (Walk is between the two thresholds)

**No VTypes.h additions. No Build.cs changes. No save data additions** — animation state is transient; component fields default-initialize every session.

**Phase 33 Patch B code preserved:** Constructor (`PrimaryComponentTick.bCanEverTick = false`), BeginPlay speed-manager binding, EndPlay unbind, SetSpineComponent, SetTimeScaleOverride, ApplySpeedManagerTimeScale, HandleGameSpeedChanged, ApplyTimeScale, OnTimeScaleChanged BlueprintImplementableEvent — all unchanged.

#### EVAnimationState (defined in VAnimationStateData.h)

31 values split into 4 groups:

**Ground (13):** Idle, Walk, Run, CombatStance, Attack, CastSpell, TakeDamage, Stagger, Guard, Death, Victory, Interact, Sleep

**Burst Phase (3):** BurstPhaseEntry (one-shot, entry flash), BurstPhaseActive (looping burst idle), BurstPhaseExit (one-shot, exit animation)

**Underwater (8):** SwimIdle, SwimMove, SwimCombat, SwimAttack, SwimCast, SwimHit, WaterEntry, WaterExit

**Traversal (8):** ClimbUp, ClimbDown, RopeCross, WindFloat, LiftRide, RootClimb, IceLedge, ShadowDescend, TraversalIdle

#### UVAnimationStateComponent (Phase 60 additions to existing component)

**New fields (all BlueprintReadOnly except bIsGuarding and MovementSpeed which are BlueprintReadWrite):**
- `EVAnimationState CurrentState` — resolved looping state, updated by UpdateFromCharacter()
- `EVWeaponType EquippedWeaponType` — read from VEquipmentComponent::GetEquippedWeapon(PrimaryWeapon)
- `bool bIsStaggered`, `bIsBursting`, `bIsGuarding`, `bIsDead`, `bIsShadow`, `bIsUnderwater`, `bIsTraversing`
- `EVTraversalPathType CurrentTraversalType` — from VGameEventDispatcher
- `float MovementSpeed` — Blueprint writes from ACharacter::GetVelocity().Size() each frame
- `float HPPercent` — CurrentHP/MaxHP from BaseStats
- `EVStatusEffect MostRecentStatus` — last non-Stagger active effect (for Track 2 overlay)
- `TObjectPtr<UVSpineEventSoundMap> SpineEventSoundMap` — assign per character in BP defaults
- `FName CurrentSurface` — Blueprint writes from LineTrace physical material tag on movement

**State update pipeline (UpdateFromCharacter):**
1. bIsDead ← !CachedOwner->IsAlive()
2. HPPercent ← CurrentHP / MaxHP
3. bIsBursting ← BurstSystem->bIsBurstPhaseActive
4. bIsStaggered / MostRecentStatus ← scan StatusEffectManager->ActiveEffects by Type
5. bIsShadow ← Cast<AVProtagonist>->bIsShadow (false for companions/enemies)
6. EquippedWeaponType ← VEquipmentComponent::GetEquippedWeapon(PrimaryWeapon)->WeaponType
7. bIsTraversing, bIsUnderwater, CurrentTraversalType ← VGameEventDispatcher fields
8. DetermineCurrentState() → if state changed: OnAnimationStateChanged() + SetAnimation(0, name, loop=true)

**DetermineCurrentState() priority (from the spec in VAnimationStateData.h):**
1. Death (bIsDead)
2. BurstPhaseActive (bIsBursting) — Entry/Exit are one-shots; Blueprint triggers them on transitions
3. SwimMove or SwimIdle (bIsUnderwater, by MovementSpeed vs WalkSpeedThreshold)
4. Traversal — Climbing→ClimbUp, Aerial→WindFloat, Standard→TraversalIdle
5. Stagger (bIsStaggered)
6. Guard (bIsGuarding)
7. Run (speed > RunSpeedThreshold), Walk (speed > WalkSpeedThreshold), else Idle

**GetAnimationNameForState() special cases:**
- Attack → `"attack_" + GetWeaponTypeSuffix(EquippedWeaponType)` (e.g. "attack_longsword")
- SwimAttack → `"swim_attack_" + GetWeaponTypeSuffix(EquippedWeaponType)`
- Idle when bIsShadow → `"shadow_idle"`; Walk when bIsShadow → `"shadow_walk"`
- WindFloat when IsOwnerGaleborn() → `"wind_float_fast"` (Galeborn secondary passive active at Lv15)
- All other states → fixed lowercase strings (e.g. "burst_loop", "swim_idle", "climb_up")

**GetWeaponTypeSuffix() static** — switch over all 16 EVWeaponType values → lowercase FString suffix. EVWeaponType::None → "unarmed".

**NotifySpineEvent(EventName, SurfaceName):** Finds entry in SpineEventSoundMap; picks sound via PickSoundForSurface() if SurfaceName != NAME_None, else PickRandomSound(); gets pitch via GetRandomizedPitch(); calls UGameplayStatics::SpawnSoundAtLocation at owner's world position with entry's AttenuationAsset.

**IsOwnerGaleborn() private:** Casts CachedOwner to AVProtagonist → finds UVHalfRaceComponent → checks IsInitialized() guard → returns (GetSecondaryRace() == Galeborn && IsSecondaryPassiveActive()). Always false for companions and enemies.

IMPORTANT — One-shot animation states (Attack, CastSpell, TakeDamage, BurstPhaseEntry, BurstPhaseExit, WaterEntry, WaterExit, Victory, etc.) are NOT resolved by DetermineCurrentState(). They are triggered directly by Blueprint calling SetAnimation() at the moment of the event. DetermineCurrentState() only resolves persistent looping states that UpdateFromCharacter() can observe from component fields.

IMPORTANT — Three Spine tracks:
- Track 0: body animations (idle, walk, attack, death) — looping; driven by UpdateFromCharacter()
- Track 1: hit reaction overlays (one-shot blend) — Blueprint calls SetAnimation(1, "hit_react", false) on damage
- Track 2: status effect overlays (poison shimmer, frozen glow, etc.) — Blueprint drives from MostRecentStatus

IMPORTANT — bIsGuarding is BlueprintReadWrite: Guard is activated by the player holding a button input, not by a C++ delegate. Blueprint writes this field from its input binding. DetermineCurrentState() reads it.

IMPORTANT — MovementSpeed is BlueprintReadWrite: character velocity changes every frame from ACharacter::GetVelocity().Size(). Blueprint writes this from the character's velocity magnitude each frame — more efficient than C++ polling per update call.

IMPORTANT — Blueprint setup: Create BP_VAnimationStateComponent (child of UVAnimationStateComponent). In BeginPlay, call SetSpineComponent(YourSpineSkeletonComponent). Implement OnSetAnimation to call USpineSkeletonAnimationComponent::SetAnimation(Track, AnimName, bLoop). Implement OnTimeScaleChanged to call USpineSkeletonComponent::SetTimeScale(NewTimeScale). Wire USpineSkeletonComponent::OnAnimationEvent to a custom function that calls NotifySpineEvent(EventName, CurrentSurface). Each frame, write MovementSpeed from GetVelocity().Size(). Call UpdateFromCharacter() at: turn start, burst activated/deactivated, status applied/cleared, damage taken, zone/traversal transitions.

---

### Phase 59 — Blueprint Event Hook Library

**New files:**
- `Source/VGame/Core/VGameEventDispatcher.h/.cpp`
- `Source/VGame/Core/VBlueprintEventLibrary.h/.cpp`
- `Source/VGame/Core/VBlueprintQueryLibrary.h/.cpp`

**Modified files:** `VTypes.h` — `EVTraversalPathType` enum added (Phase 59 section)

**VTypes.h additions (Phase 59):**
- `EVTraversalPathType` (4 values: Standard/Climbing/Underwater/Aerial) — owned by VGameEventDispatcher to track overworld traversal state; query functions read from dispatcher fields

**No VGameConstants.h additions. No Build.cs changes. No save data additions** — traversal state is transient (not saved); the dispatcher is a live subsystem.

#### UVGameEventDispatcher (UGameInstanceSubsystem — Core/VGameEventDispatcher.h/.cpp)

The central Blueprint event hub. Binds to 7 existing subsystem delegates in Initialize() and re-broadcasts through 20 unified DYNAMIC_MULTICAST delegates.

**20 delegates (grouped):**
- Combat (6): `OnCombatStarted(FName FirstEnemy, bool bIsBoss)`, `OnCombatEnded(bool bVictory, int32 Gold, int32 XP)`, `OnTurnBegan(FName Character, bool bIsPlayer)`, `OnBurstPhaseStarted(FName)`, `OnBurstPhaseEnded(FName)`, `OnCharacterDied(FName, bool bIsPartyMember)`
- Progression (5): `OnLevelUp(FName, int32 NewLevel)`, `OnSkillUnlocked(FName Character, FName NodeID)`, `OnQuestCompleted(FName QuestID)`, `OnCompanionRecruited(FName)`, `OnApprovalChanged(FName, EVApprovalTier Old, EVApprovalTier New)`
- World (4): `OnZoneTransitioned(FName NewZone, FName PrevZone)`, `OnChapterAnnounced(int32)`, `OnAnchorDestroyed(FName AnchorID)`, `OnNullriftLevelChanged(FName Zone, float Level)`
- Economy (3): `OnGoldChanged(int32 NewTotal, int32 Delta)`, `OnUnveiledMarksChanged(int32 NewTotal, int32 Delta)`, `OnItemPickedUp(FName ItemID, int32 Quantity)`
- Misc (2): `OnShadowResolved(FName CharName)`, `OnSevenfoldNoteTriggered(int32 NoteIndex)`, `OnDayChanged(int32 NewDay)` (total 20 including OnDayChanged)

**Traversal state:** `bIsTraversing`, `bIsUnderwater`, `CurrentTraversalType` — transient UPROPERTY fields, never saved. Cleared automatically by BroadcastCombatStarted() and HandleZoneTransitioned().

**Subsystem bindings in Initialize() (7 total):**
VCurrencyManager → OnGoldChanged + OnUnveiledMarksChanged; VQuestManager → OnQuestCompleted; VCompanionManager → OnCompanionRecruited; VApprovalSystem → OnApprovalTierChanged; VLeyLineSubsystem → OnNullriftLevelChanged; VNullAnchorManager → OnAnchorStateChanged (only re-broadcasts on Destroyed state); VZoneManager → OnZoneTransitioned

**Critical handler signature — must not change:**
`HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage)` — the NewStage parameter is discarded; VLeyLineSubsystem::FOnNullriftLevelChanged has 3 params, not 2. Blueprint that needs stage must bind to VLeyLineSubsystem directly.

#### UVBlueprintEventLibrary (UBlueprintFunctionLibrary — Core/VBlueprintEventLibrary.h/.cpp)

27 static BlueprintCallable trigger functions. All use `meta=(WorldContext="WorldContextObject")`. Each function finds UVGameEventDispatcher and calls the appropriate Broadcast* method.

**Group 1 — Combat (6):** TriggerCombatStarted, TriggerCombatEnded, TriggerTurnBegan, TriggerBurstPhaseStarted, TriggerBurstPhaseEnded, TriggerCharacterDied

**Group 2 — Progression (6):** TriggerLevelUp, TriggerSkillUnlocked, TriggerQuestCompleted (validates quest state before re-broadcasting), TriggerCompanionRecruited (calls VCompanionManager::RecruitCompanion first), TriggerApprovalChanged (calls VApprovalSystem::ModifyApproval), TriggerShadowResolved (casts player pawn to AVProtagonist, calls ResolveFromShadow())

**Group 3 — World (6):** TriggerZoneTransitioned (calls VZoneManager::TransitionToZone), TriggerChapterAnnounced, TriggerAnchorDestroyed (calls VNullAnchorManager::SetAnchorState(Destroyed)), TriggerNullriftLevelChanged, TriggerTraversalStarted (sets dispatcher state), TriggerTraversalCompleted (clears dispatcher state)

**Group 4 — Economy (3):** TriggerGoldGained (calls VCurrencyManager::AddGold), TriggerUnveiledMarksGained (calls VCurrencyManager::AddUnveiledMarks), TriggerItemPickedUp (notify only — does NOT add to inventory; caller must use VInventoryComponent::AddItem separately)

**Group 5 — Misc (6):** TriggerSevenfoldNote (calls VSevenfoldTracker::NotifyMotifAppearance + broadcasts each note index), TriggerDayChanged, TriggerUnderwaterEntered (sets bIsUnderwater=true), TriggerUnderwaterExited (clears bIsUnderwater only — bIsTraversing unchanged), TriggerCutsceneStarted (log only — VCinematicManager owns cutscene events), TriggerCutsceneEnded (log only)

#### UVBlueprintQueryLibrary (UBlueprintFunctionLibrary — Core/VBlueprintQueryLibrary.h/.cpp)

~30 static BlueprintPure query functions. Read-only, no side effects. All return safe defaults on failure.

**Combat (3):** IsInCombat (reads VGameFlowManager::GetCurrentFlowState() == Combat), GetCurrentTurnCharacterName (NAME_None — requires BP_BattleManager hookup), IsPlayerTurn (false — requires BP_BattleManager hookup)

**World (10):** GetCurrentZoneID, IsCurrentZoneSafe, GetCurrentKingdom (reads VZoneManager::GetCurrentZoneData()->Kingdom), GetTimeOfDay, GetCurrentTimeZone, GetCurrentDayNumber, IsTraversing (reads dispatcher->bIsTraversing), IsUnderwater (reads dispatcher->bIsUnderwater), GetNullriftLevel, GetAnchorState

**Protagonist (7):** GetProtagonistLevel, GetProtagonistName (converts FString CharacterName to FName), GetProtagonistClass, GetProtagonistRace, GetAvailableSkillPoints, IsSkillUnlocked (takes UVSkillTree* param — cannot look up from static context; Blueprint callers pass it from Character Page), IsProtagonistRevealed (returns !P->bIsShadow)

**Economy (4):** GetPlayerGold, CanAfford, GetUnveiledMarks, GetUnveiledRank

**Companions (4):** IsCompanionRecruited, IsCompanionInParty, GetCompanionApproval, GetCompanionApprovalTier

**Quests/Story (4):** IsQuestComplete, GetQuestFlag, GetCurrentChapterIndex (reads VZoneManager::GetCurrentChapter() — authoritative source), GetCityStanding

**World Resources (4):** GetWaystoneCharges, GetMemoryStoneCount, IsNewGamePlus, IsTrueEndingUnlocked

IMPORTANT — GetCurrentTurnCharacterName and IsPlayerTurn return NAME_None/false with a VeryVerbose log. Blueprint battle managers must call TriggerTurnBegan (VBlueprintEventLibrary) to push this data — there is no global "current turn owner" accessible from a static function without a BP_BattleManager reference.

IMPORTANT — IsSkillUnlocked takes `UVSkillTree*` as an explicit parameter rather than looking it up. Blueprint Character Page and Skill Tree widgets already hold the tree reference — pass it directly. Returns false with a warning if null is passed.

IMPORTANT — VGameEventDispatcher holds traversal state because no existing subsystem owns it. bIsTraversing/bIsUnderwater are transient (not persisted in save data). On load, they default to false — correct, because save/load always happens outside traversal.

IMPORTANT — HandleAnchorStateChanged only re-broadcasts OnAnchorDestroyed when NewState == EVAnchorState::Destroyed. Blueprint that needs PartiallyWeakened or other anchor states must bind to VNullAnchorManager::OnAnchorStateChanged directly.

IMPORTANT — Blueprint setup: Create BP_VGameEventDispatcher (child of UVGameEventDispatcher) — no designer properties needed; GameInstanceSubsystem auto-registers. All Blueprint listeners bind to this dispatcher's 20 delegates instead of binding to each individual subsystem. This is the primary intent of the system — one binding target for the entire event surface.

---

### Phase 70 — Character Page and Progression Display

**New files:**
- `Source/Valdruun/UI/VStatBreakdownWidget.h/.cpp`
- `Source/Valdruun/UI/VStatSheetWidget.h/.cpp`
- `Source/Valdruun/UI/VLandmarkProgressWidget.h/.cpp`
- `Source/Valdruun/UI/VActiveBuffPanelWidget.h/.cpp`
- `Source/Valdruun/UI/VSkillTreePreviewWidget.h/.cpp`
- `Source/Valdruun/UI/VCharacterPageWidget.h/.cpp`

**Modified files:** `VTypes.h` (EVCharacterStatID enum + FullMasteryStat field on FVCharacterStats), `VGameConstants.h` (Phase 70 constants block)

**VTypes.h additions:**
- `EVCharacterStatID` (8 values: None/HP/MP/ATK/DEF/SPD/MAG/RES) — added to Phase 70 section; used by the Full Mastery (Level 30) system to record the player's chosen stat
- `FullMasteryStat EVCharacterStatID` UPROPERTY added to `FVCharacterStats` — default None; must be persisted by VSaveManager; only meaningful on the protagonist (companions do not have Full Mastery)

**VGameConstants.h additions (Phase 70):**
- `CharacterPageWidgetZOrder` (60), `LandmarkLevel_BurstMastery` (10), `LandmarkLevel_HalfRaceAwakening` (15), `LandmarkLevel_ClassMastery` (20), `LandmarkLevel_ForbiddenTechnique` (25), `LandmarkLevel_FullMastery` (30), `LandmarkStatBreakdownMaxRacialRows` (4), `StatSheetBarFillSeconds` (0.35f)

**No save data additions beyond FullMasteryStat on FVCharacterStats** — already persisted by the existing FVCharacterStats save serialization path in VSaveManager.

**No Build.cs changes.**

**Out-of-order phase note:** Phase 70 (Character Page) was implemented early — before Phases 36–69 — because the character page is a standalone read-only display system with no unsatisfied C++ dependencies. It reads from already-completed systems (VStatusEffectManager, VHalfRaceComponent, VSkillTree, VWeaponSkillTree, VClassBase, VSkillStateTracker) without requiring any of the pending phases.

#### UVStatBreakdownWidget (Abstract UUserWidget — Tab 1 sub-panel)
- Shown inside VStatSheetWidget when the player selects a stat for drill-down detail
- `PopulateForStat(Character, ClassBase, StatID)` — builds one FVStatBreakdownEntry per modifier source; fires OnBreakdownReady(Entries, StatID, FinalValue)
- `FVStatBreakdownEntry` USTRUCT: SourceLabel (FText), BaseValue (float), ModifiedValue (float), Delta (float), bIsPositive (bool, Delta>=0)
- Sources displayed: Base stat → Class growth modifier → Racial modifier (delta from VHalfRaceComponent) → Equipment total (Phase 58 TODO placeholder)
- Racial bonus delta pattern: runs VHalfRaceComponent::ApplyRacialModifiers on a zeroed FVCharacterStats, reads the delta fields to show "+X from [Race] passive"
- `ClearBreakdown()` — fires OnBreakdownCleared so Blueprint hides the panel
- BlueprintImplementableEvents: `OnBreakdownReady(Entries, StatID, FinalValue)`, `OnBreakdownCleared`

#### UVStatSheetWidget (Abstract UUserWidget — Tab 1 of character page)
- `PopulateForCharacter(Character, ClassBase)` — builds 7 FVStatDisplayRow entries; fires `OnStatSheetReady(StatRows, CharLevel, ClassDisplayName)`
- `FVStatDisplayRow` USTRUCT: StatID, StatName, CurrentValue, MaxValue (class growth ceiling), NormalizedFill [0,1], GrowthGrade (EVStatGrowthGrade), GrowthGradeLabel (FText), StatBarColor (FLinearColor — mapped from grade: S=gold, A=green, B=cyan, C=white, D/F=grey)
- `NotifyStatSelected(EVCharacterStatID)` — calls PopulateBreakdown(StatID) on the cached BreakdownWidget (if assigned); fires `OnStatSelected(StatID, RowData)` for Blueprint highlight animation
- `AssignBreakdownWidget(UVStatBreakdownWidget*)` — registers the drill-down sub-panel; populates immediately if page is open
- `GetGrowthGradeText(EVStatGrowthGrade)` static — returns NSLOCTEXT "S / A / B / C / D / F"
- `GetGrowthGradeColor(EVStatGrowthGrade)` static — S=#FFD700 (gold), A=#4CAF50 (green), B=#29B6F6 (cyan), C=#FFFFFF, D/F=#888888
- BlueprintImplementableEvents: `OnStatSheetReady(StatRows, CharLevel, ClassDisplayName)`, `OnStatSelected(StatID, RowData)`, `OnStatBarAnimationComplete`

#### UVLandmarkProgressWidget (Abstract UUserWidget — Tab 3 of character page)
- `PopulateForCharacter(Character, ClassBase, ClassTree)` — builds 6 FVLandmarkNode entries (Lv5/10/15/20/25/30); fires `OnLandmarkNodesReady(Nodes, CharLevel)`
- `FVLandmarkNode` USTRUCT: LandmarkLevel (5/10/15/20/25/30), DisplayTitle, SupplementaryText, Status (EVLandmarkStatus), bIsCurrentTarget, bRequiresInput (Lv30 Full Mastery only)
- `EVLandmarkStatus` (3 values: Unlocked/Next/Locked) — Next = the single "you're working toward this" node highlighted in the timeline
- Status determination: PopulateForCharacter pre-scans to find FirstLockedLevel; all builder functions (BuildLv5Node etc.) use `ComputeStatus(CharLevel, LandmarkLevel, bIsFirstLocked)` with bIsFirstLocked=false for initial build; PopulateForCharacter then upgrades the FirstLockedLevel node's status from Locked to Next in a post-scan
- Lv5 node: shows companion slot unlock text
- Lv10 node: shows Burst Phase duration bonus — "4s → 5s" using `BurstPhaseDurationBase + BurstPhaseDurationLv10Bonus`
- Lv15 node: shows half-race secondary passive name — reads from VHalfRaceComponent->GetSecondaryRace() and maps EVHalfRaceType (8 values) to passive names via switch; passive names are hardcoded NSLOCTEXT in the .cpp
- Lv20 node: finds the Class Mastery stat — scans `ClassBase->StatGrowthProfile` for the field with grade `EVStatGrowthGrade::S`; shows "X Mastery (+15% base at Level 20)"
- Lv25 node: finds the Forbidden Technique — iterates `ClassBase->Nodes` for `NodeType == EVSkillNodeType::Forbidden`; shows name + SP cost + "(Unlocked)" suffix if tree is provided and node is unlocked
- Lv30 node: Full Mastery — shows chosen stat name if `Character->BaseStats.FullMasteryStat != EVCharacterStatID::None`, else "Choice pending"; bRequiresInput=true until chosen
- `NotifyFullMasteryChosen(EVCharacterStatID)` — BlueprintCallable; Blueprint calls this from the stat picker UI; calls `CommitFullMasteryStat(Character, ChosenStat)` which writes `Character->BaseStats.FullMasteryStat = ChosenStat` then calls `VSaveManager::MarkDirty()`; fires `OnFullMasteryCommitted(StatID)`
- BlueprintImplementableEvents: `OnLandmarkNodesReady(Nodes, CharLevel)`, `OnFullMasteryCommitted(EVCharacterStatID)`

#### UVActiveBuffPanelWidget (Abstract UUserWidget — Tab 4 of character page)
- `PopulateForCharacter(Character)` — fires `OnBuffPanelDataReady(Buffs, Debuffs)` + `OnNullriftDataReady(...)` (separate event for Nullrift because it has a dedicated bar widget)
- `FVStatusEffectDisplayEntry` USTRUCT: EffectType, EffectName, TurnsRemaining, StackCount, bIsNullriftStack, bIsWarning (3+ Nullrift stacks), bIsFullyCorrupted (5 stacks), ClearingItemName, RowColor
- `FVActiveBuffEntry` USTRUCT (Phase stub): BuffName, TurnsRemaining, SourceName, RowColor
- `OnBuffPanelDataReady(Buffs TArray<FVActiveBuffEntry>, Debuffs TArray<FVStatusEffectDisplayEntry>)` — Buffs array is ALWAYS empty (VBuffStackManager does not exist yet — Phase TODO); Blueprint shows "No active buffs" when empty
- `OnNullriftDataReady(CurrentStacks, MaxStacks, bIsWarning, bIsFullyCorrupted)` — separate event; Blueprint drives NullriftStack fill bar from these values
- NullriftStack special handling: not in the Debuffs array; fires OnNullriftDataReady instead; color lerps from Amber (#D4880E) to Crimson (#8B0000) using HSV lerp based on (stackCount-1)/(maxStacks-1); bIsWarning fires at 3+ stacks; bIsFullyCorrupted at MaxStacks (5)
- `GetClearingItemName(EVStatusEffect)` — switch covering NullriftStack ("Nullward Tonic"), Bleed ("Wound Serum"), Poison ("Antidote Vial"), Burn ("Aqua Compress"), Frozen ("Ember Salve"); remaining effects return empty FText
- `GetEffectRowColor(FVStatusEffectInstance)` — Nullrift uses HSV lerp; Bleed=red, Poison=green, Burn=orange, Stun/Dizzy/Frozen=cyan, Blind=grey, Slow=violet, Paranoia=magenta, Stagger/Frenzy/Brunt/Echo=default parchment
- Reads from `Character->StatusEffectManager->ActiveEffects` TArray<FVStatusEffectInstance> directly

#### UVSkillTreePreviewWidget (Abstract UUserWidget — Tab 2 of character page)
- Read-only skill tree view (NOT for spending SP — that is VSkillTreeWidget)
- `FVSkillNodePreviewData` USTRUCT: NodeID, NodeName, NodeDescription, NodeTier, SPCost, bIsUnlocked, bCanUnlockNow, NodeType, EffectiveMinLevel, SkillIcon, SkillIconColor, PrerequisiteNodeIDs
- `EVSkillPreviewTab` (3 values: ClassTree/WeaponSlot1/WeaponSlot2) — tab state enum
- `PopulateClassTree(Character, ClassBase, ClassTree)` — iterates ClassBase->Nodes; calls BuildClassNodePreview per node; fires `OnClassTreeReady(ClassNodes, ClassName, CharLevel, AvailableSP)`
- `PopulateWeaponTrees(WeaponTree1, WeaponTree2)` — bSlot2Locked = (CachedCharLevel < SecondWeaponSlotLevel=5); calls WeaponTree->GetAllNodes() for each non-null tree; fires `OnWeaponTreesReady(Slot1Nodes, Slot2Nodes, bSlot2Locked, Slot1WeaponName, Slot2WeaponName)`
- `SetActiveTab(EVSkillPreviewTab)` — no-op guard; fires `OnTabChanged(NewTab)`
- SP progress queries: `GetClassTreeSPSpent()` → ClassTree->GetTotalSPSpent(); `GetClassTreeSPTotal()` → ClassTree->GetClassData()->GetTotalTreeSPCost(), fallback 28
- `IsSecondWeaponSlotUnlocked()` — CachedCharLevel >= SecondWeaponSlotLevel
- BlueprintImplementableEvents: `OnClassTreeReady(ClassNodes, ClassName, CharLevel, AvailableSP)`, `OnWeaponTreesReady(Slot1Nodes, Slot2Nodes, bSlot2Locked, Slot1WeaponName, Slot2WeaponName)`, `OnTabChanged(NewTab)`
- Static private: `BuildClassNodePreview(Node, ClassTree, CharLevel, AvailableSP)` and `BuildWeaponNodePreview(Node, WeaponTree, CharLevel, AvailableSP)` — same structure, different tree types

#### UVCharacterPageWidget (Abstract UUserWidget — master 4-tab character page)
- `EVCharacterPageTab` (4 values: Stats/Skills/Progression/Buffs) — defined in this header
- `OpenForCharacter(Character, ClassBase, ClassTree, WeaponTree1, WeaponTree2)` — caches all refs; determines display name (AVProtagonist→CharacterName FString, AVCompanion→CompanionDataAsset->DisplayName FText, fallback to actor name); detects shadow via `GetIsShadowProtagonist()` (casts to AVProtagonist, checks bIsShadow); fires `OnCharacterPageReady(CharacterName, CharLevel, bIsShadow)`
- `SwitchTab(EVCharacterPageTab)` — only populates the newly-active tab; fires `OnTabChanged(NewTab, PreviousTab)`
- `RefreshAllTabs()` — populates all 4 tabs; fires `OnPageRefreshed(CharLevel)`
- `ClosePage()` — sets bPageOpen=false; fires `OnCharacterPageClosed()`
- Sub-widget assignment pattern: Blueprint creates sub-widgets in OnCharacterPageReady and registers them via `AssignStatSheetWidget()`, `AssignLandmarkWidget()`, `AssignBuffPanelWidget()`, `AssignSkillTreePreviewWidget()`; each Assign* calls PopulateTab() immediately if bPageOpen is already true
- `PopulateTab(EVCharacterPageTab)` switch: Stats→StatSheetWidget->PopulateForCharacter, Skills→SkillTreePreviewWidget->PopulateClassTree+PopulateWeaponTrees, Progression→LandmarkWidget->PopulateForCharacter, Buffs→BuffPanelWidget->PopulateForCharacter
- XP queries: `GetXPBarNormalized()` (CurrentXP/XPToNextLevel, returns 1.0 at max level), `GetXPProgressText()` ("1240 / 2000 XP" format)
- Race query: `GetCharacterRaceDisplayName()` — reads VHalfRaceComponent->GetPrimaryRace() for protagonist; returns "Unknown" for companions (race is on UVCompanionDisplayData which requires VCompanionManager dependency — Blueprint reads it independently from VCompanionDisplayData)
- Class query: `GetCharacterClassDisplayName()` — reads CachedClassBase->ClassDisplayName
- BlueprintImplementableEvents: `OnCharacterPageReady(CharacterName, CharLevel, bIsShadow)`, `OnTabChanged(NewTab, PreviousTab)`, `OnPageRefreshed(NewLevel)`, `OnCharacterPageClosed()`
- Cached refs: TWeakObjectPtr for Character/ClassTree/WeaponTree1/WeaponTree2 (can be GC'd); TObjectPtr for ClassBase/StatSheetWidget/LandmarkWidget/BuffPanelWidget/SkillTreePreviewWidget

IMPORTANT — Race display for companions: UVCompanionData (on AVCompanion::CompanionDataAsset) does NOT have a Race field. Race is on UVCompanionDisplayData (Phase 19 Patch D). VCharacterPageWidget::GetCharacterRaceDisplayName() returns "Unknown" for companions — Blueprint should read the race label from VCompanionDisplayData independently and display it in the always-visible header.

IMPORTANT — Widget opening: the character page is opened from the pause menu or exploration HUD — NEVER during combat. VGameFlowManager (or the pause menu Blueprint) gates access by checking the current flow state is Exploring, not Combat.

IMPORTANT — VBuffStackManager missing: The positive buff section in VActiveBuffPanelWidget always fires an empty TArray<FVActiveBuffEntry>. VBuffStackManager is a pending system. Blueprint should show a "No active buffs" placeholder when the array is empty. The section header/layout can be built now.

IMPORTANT — FullMasteryStat persistence: FVCharacterStats::FullMasteryStat (EVCharacterStatID) must be read and written by VSaveManager. If the save system doesn't yet handle this field, it will silently default to None on load. Add it to the FVCharacterStats save serialization when updating VSaveManager.

IMPORTANT — Blueprint setup: Create BP_VCharacterPageWidget (child of Abstract UVCharacterPageWidget, ZOrder CharacterPageWidgetZOrder=60). Implement OnCharacterPageReady to create and nest the four sub-widgets, then call all four Assign* functions. Implement OnTabChanged to animate tab switch and show/hide correct panel. Create BP_VStatSheetWidget, BP_VStatBreakdownWidget, BP_VLandmarkProgressWidget, BP_VActiveBuffPanelWidget, BP_VSkillTreePreviewWidget as children of their respective Abstract base classes.

---

### Phase 71 — Hotbar & Control Layout

**New files:**
- `Source/VGame/Core/VHotbarSaveData.h` (header-only)
- `Source/VGame/UI/VHotbarComponent.h/.cpp`
- `Source/VGame/UI/VHotbarWidget.h/.cpp`
- `Source/VGame/UI/VHotbarSlotWidget.h/.cpp`
- `Source/VGame/UI/VWeaponSwapWidget.h/.cpp`
- `Source/VGame/UI/VRadialMenuWidget.h/.cpp`
- `Source/VGame/UI/VKeybindMenuWidget.h/.cpp`
- `Source/VGame/UI/VControllerLayoutWidget.h/.cpp`
- `Source/VGame/UI/VKeyboardLayoutWidget.h/.cpp`

**Modified files:**
- `VTypes.h` — Phase 71 block added: `EVHotbarSlotType`, `EVKeybindCategory`
- `VGameConstants.h` — Phase 71 constants block added
- `Save/VValdruunSaveGame.h` — `FVHotbarSaveData HotbarData` field + `#include "Core/VHotbarSaveData.h"`

**No Build.cs changes.**

**VTypes.h additions (Phase 71):**
- `EVHotbarSlotType` (4 values: Empty/Skill/Item/Weapon)
- `EVKeybindCategory` (3 values: Exploration/Combat/Menu)

**VGameConstants.h additions (Phase 71):**
- `HotbarSlotCount` (8), `HotbarSkillSlotStart` (0), `HotbarItemSlotStart` (4), `HotbarWeaponSlot1Index` (6), `HotbarWeaponSlot2Index` (7)
- `WeaponSwapWidgetFadeSeconds` (1.5f), `RadialMenuTimeScaleFactor` (0.2f)
- Z-orders: `HotbarWidgetZOrder` (10), `WeaponSwapWidgetZOrder` (15), `RadialMenuWidgetZOrder` (50), `KeybindMenuWidgetZOrder` (60), `ControllerLayoutWidgetZOrder` (60), `KeyboardLayoutWidgetZOrder` (60)

**VValdruunSaveGame.h additions:**
- `FVHotbarSaveData HotbarData` — persists the 8-slot hotbar state (SlotType + SlotID per slot) to the Settings save slot

#### FVHotbarSlotData / FVHotbarSaveData (Core/VHotbarSaveData.h, header-only)
- `FVHotbarSlotData` USTRUCT: `EVHotbarSlotType SlotType`, `FName SlotID`
- `FVHotbarSaveData` USTRUCT: `TArray<FVHotbarSlotData> HotbarSlots`
- Placed in Core/ (not Items/ or UI/) to avoid circular dependency when VValdruunSaveGame.h includes it

#### UVHotbarComponent (UActorComponent — UI/VHotbarComponent.h/.cpp)
- Attach to AVProtagonist only. BeginPlay caches owner as `AVBaseCharacter`.
- **8-slot layout:** 0–3 = skill slots, 4–5 = item slots, 6 = primary weapon (EVHotbarSlotType::Weapon, always SlotID="PrimaryWeapon"), 7 = secondary weapon (locked until SecondWeaponSlotLevel=5)
- `AssignSkill(int32, FName)` — slot 0–3 only; guards HotbarItemSlotStart boundary
- `AssignItem(int32, FName)` — slot 4–5 only; guards HotbarItemSlotStart and HotbarWeaponSlot1Index
- `ClearSlot(int32)` — blocked for slots 6/7 (weapon slots immutable); logs Warning on attempt
- `UseSlot(int32)` — Skill slots: broadcast `OnHotbarSlotUsed` only; battle manager Blueprint resolves the skill ID. Item slots in combat: find `UVItemCombatUse` component via FindComponentByClass and broadcast. Item slots in exploration: call `VInventoryComponent::ConsumeItem()` then broadcast. Weapon slots: blocked during `bIsInCombatTurn`; calls `VEquipmentComponent::EquipWeapon()` in exploration.
- `IsSlotLocked(int32)` — only slot 7 when Level < SecondWeaponSlotLevel; all others always unlocked
- `SetCombatTurnActive(bool)` — Blueprint battle manager calls to block weapon swaps during a combat turn
- `SaveToSaveGame(FVHotbarSaveData&)` / `LoadFromSaveGame(const FVHotbarSaveData&)` — called by `PersistHotbarNow()` and VSaveManager
- `PersistHotbarNow()` — private; `UGameplayStatics::LoadGameFromSlot(VSaveSlots::Settings, 0)`; create new save if null; calls SaveToSaveGame; calls SaveGameToSlot. Safe to call from any slot mutation function.
- `LoadFromSaveGame()` re-asserts weapon slot types after populating from save to prevent corrupt saves from overwriting slots 6/7
- `OnHotbarSlotChanged` / `OnHotbarSlotUsed` — `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam`; BlueprintAssignable

IMPORTANT — UseSlot delegate-only pattern for skills: `UseSlot()` on a Skill slot only broadcasts `OnHotbarSlotUsed(SlotIndex)`. It does NOT call any VCombatComponent or VSkillEffectExecutor function directly. The Blueprint battle manager reads `GetSlot(SlotIndex).SlotID` and routes the skill use. This keeps VHotbarComponent free of VCombatComponent dependency.

IMPORTANT — VItemCombatUse is a UObject. If `FindComponentByClass<UVItemCombatUse>()` returns null, a VeryVerbose log is emitted and `OnHotbarSlotUsed` is still broadcast so Blueprint can handle item use as a fallback.

IMPORTANT — PersistHotbarNow writes on every slot mutation: This is intentional. The Settings slot is lightweight (first-boot flags + hotbar) — write cost is negligible and ensures hotbar changes survive a crash without a separate save prompt.

IMPORTANT — Blueprint setup: Create BP_VHotbarComponent (child of UVHotbarComponent, ClassGroup="Valdruun"). Attach to BP_VProtagonist. In BeginPlay, call VSaveManager::LoadGame → call VHotbarComponent::LoadFromSaveGame with the loaded save's HotbarData. Bind OnHotbarSlotChanged to the HUD widget's HandleSlotChanged. Wire input actions 1–6 and the radial confirm to UseSlot(). Wire weapon swap action to UseSlot(6) in exploration, blocked in combat via SetCombatTurnActive().

#### UVHotbarWidget (Abstract UUserWidget — UI/VHotbarWidget.h/.cpp)
- Persistent exploration HUD bar. Binds both VHotbarComponent delegates in NativeConstruct; unbinds in NativeDestruct.
- `OpenForProtagonist(AVProtagonist*)` — unbinds previous component, caches new TWeakObjectPtr<UVHotbarComponent>, binds both delegates, fires OnSlotsRefreshed.
- `NotifyMenuStateChanged(bool)` / `NotifyCutsceneStateChanged(bool)` — Blueprint VHUD calls these to control auto-hide; `RefreshVisibility()` gates on `!bMenuOpen && !bCutsceneActive`.
- `GetSlotData(int32)` — BlueprintPure; Blueprint reads per-slot data each tick for icon/quantity display.
- BlueprintImplementableEvents: `OnSlotsRefreshed()`, `OnSlotChanged(int32)`, `OnSlotUsed(int32)`, `OnVisibilityChanged(bool bNowVisible)`
- UFUNCTION handlers: `HandleSlotChanged(int32)` and `HandleSlotUsed(int32)` — both must have UFUNCTION() for AddDynamic to work.

#### UVHotbarSlotWidget (Abstract UUserWidget — UI/VHotbarSlotWidget.h/.cpp)
- Inline per-slot widget. `InitSlot(UVHotbarComponent*, int32)` — caches refs, calls RefreshDisplay().
- `RefreshDisplay()` — reads GetSlot + IsSlotLocked, fires OnSlotDisplayReady with all display data.
- Stub query functions (return 0/false for now; linked when skill system is wired): `GetMPCostForSlot()`, `GetItemQuantityForSlot()`, `IsCooldownActive()`, `GetCooldownProgress()`
- BlueprintImplementableEvent: `OnSlotDisplayReady(FVHotbarSlot, bIsLocked, bIsCooldown, Quantity, MPCost)`
- BlueprintImplementableEvent: `OnSlotActivated()` — Blueprint plays slot-use flash animation

#### UVWeaponSwapWidget (Abstract UUserWidget — UI/VWeaponSwapWidget.h/.cpp)
- Short-lived crossfade overlay shown on weapon swap. Handles re-triggering mid-fade: FadeElapsed resets and OnWeaponSwapShown re-fires with the new weapon IDs.
- `ShowWeaponSwap(FName OldWeaponID, FName NewWeaponID)` — entry point; Blueprint calls from VHotbarComponent::OnHotbarSlotUsed for weapon slots.
- `GetFadeProgress()` — normalized [0,1] over WeaponSwapWidgetFadeSeconds (1.5s); 0 when not fading.
- `IsFading()` — BlueprintPure; for Blueprint to guard re-entry if desired.
- NativeTick zero-overhead guard: `if (!bIsShowing) return;`
- `bIsShowing` is set to false BEFORE `OnWeaponSwapFadeComplete()` fires so `GetFadeProgress()` returns 1.0 exactly on the final frame.
- BlueprintImplementableEvents: `OnWeaponSwapShown(OldWeaponID, NewWeaponID)`, `OnWeaponSwapFadeComplete()`

IMPORTANT — NativeTick zero-overhead pattern: Same as VSubtitleWidget (Phase 69) and VWeatherSystem (Phase 10). The `if (!bIsShowing) return;` guard at the top of NativeTick means no per-frame C++ cost while the widget is idle. Blueprint derives all fade values from GetFadeProgress() each frame only while the widget is visible.

#### FVRadialSector / UVRadialMenuWidget (UI/VRadialMenuWidget.h/.cpp)
- `FVRadialSector` USTRUCT: SectorIndex (0–7), SlotType, SlotID, DisplayLabel, bIsActive
- 8-sector radial quick-select opened by holding LB/L1 or Alt. Sectors 0–3=skills, 4–5=items, 6=weapon swap, 7=cancel.
- `OpenRadial(UVHotbarComponent*)` — builds FVRadialSector array from hotbar state; bIsOpen=true; HighlightedSectorIndex=-1; fires OnRadialOpened(Sectors).
- `NotifyAnalogInput(FVector2D)` — calls ComputeSectorFromInput; fires OnSectorHighlighted only on sector change.
- `NotifyConfirmInput()` — calls CloseRadial(true).
- `CloseRadial(bool bConfirmed)` — ConfirmedSector = bConfirmed ? HighlightedSectorIndex : -1; fires OnRadialClosed(ConfirmedSector, bConfirmed).
- `ComputeSectorFromInput(FVector2D)` — magnitude < RadialDeadZone (0.3f) → sector 7 (cancel); else `FMath::Atan2(-StickInput.X, StickInput.Y)` converts to degrees [0,360), `int32((angle + 22.5f) / 45.0f) % 8` maps to 8 sectors starting at 12 o'clock.
- `static constexpr float RadialDeadZone = 0.3f`
- NativeTick override present but no per-frame logic (analog pushed via NotifyAnalogInput each frame from Blueprint)
- BlueprintImplementableEvents: `OnRadialOpened(TArray<FVRadialSector>)`, `OnSectorHighlighted(int32)`, `OnRadialClosed(int32 SelectedSector, bool bConfirmed)`

TIME DILATION NOTE — Blueprint must call `UGameplayStatics::SetGlobalTimeDilation(GetWorld(), RadialMenuTimeScaleFactor)` BEFORE calling OpenRadial(). C++ does NOT set time dilation — the World context is guaranteed in Blueprint but not in UUserWidget::NativeTick. Blueprint also restores it in the OnRadialClosed handler. The constant `RadialMenuTimeScaleFactor = 0.2f` is defined in VGameConstants.h for Blueprint reference.

#### FVKeybindRow / UVKeybindMenuWidget (UI/VKeybindMenuWidget.h/.cpp)
- `FVKeybindRow` USTRUCT: ActionName (FName), DisplayName, Category, PrimaryKey (FText), SecondaryKey (FText), bIsPrimaryDefault, bIsSecondaryDefault
- NativeConstruct deep-copies `DefaultBindings` into `CurrentBindings` and clears all pending state.
- `GetBindingsForCategory(EVKeybindCategory)` — Blueprint calls for populating the visible list.
- `NotifyRebindRequested(FName, bool bIsPrimary)` — sets PendingActionName, bPendingIsPrimary, bWaitingForKey=true, fires `OnWaitingForKey(ActionName, bIsPrimary)`.
- `NotifyNewKeyPressed(FText NewKey)` — scans CurrentBindings for conflicts (skips the pending row); no conflict → apply + fire `OnBindingApplied`; conflict → cache PendingConflictKey + fire `OnConflictDetected(ConflictingAction, bConflictingIsPrimary)`.
- `NotifyConflictResolved(bool bReplace)` — if bReplace: clears conflicting row's key first, then applies new key; fires `OnBindingApplied` for both rows if replaced; else just `CancelPendingRebind()`.
- `NotifyResetAllToDefault()` — calls CancelPendingRebind first, then `CurrentBindings = DefaultBindings`; fires `OnAllBindingsReset()`.
- `CancelPendingRebind()` — clears all pending state + fires `OnRebindCancelled()`.
- `EditDefaultsOnly TArray<FVKeybindRow> DefaultBindings` — designer populates in BP class defaults.

IMPORTANT — UEnhancedInputUserSettings rebind delegation: C++ handles all conflict detection and CurrentBindings state. After OnBindingApplied fires, Blueprint calls `UEnhancedInputUserSettings::MapPlayerKey()` or equivalent API to actually apply the rebind to the Enhanced Input system. C++ never touches UEnhancedInputUserSettings directly.

IMPORTANT — Controller bindings are NOT remappable via VKeybindMenuWidget. VControllerLayoutWidget is a read-only display only. VKeybindMenuWidget applies to keyboard/mouse only.

#### FVControllerButtonMapping / UVControllerLayoutWidget (UI/VControllerLayoutWidget.h/.cpp)
- `FVControllerButtonMapping` USTRUCT: XboxLabel (FText), PSLabel (FText), ActionDescription (FText), Category (EVKeybindCategory)
- `GetControllerMappings()` — returns TArray of 12 hardcoded entries matching GDD spec: A/Cross (Confirm), B/Circle (Cancel), X/Square (QuickAction), Y/Triangle (OpenMenu), LB/L1 (SwitchRowBack), RB/R1 (SwitchRowForward), LT/L2 (ReactionAction), RT/R2 (TriggerBurst), L3/L3 (SwapWeapon), R3/R3 (TargetLock), Start/Options (PauseMenu), Select/Touchpad (OpenMap).
- `PopulateMappings()` BlueprintCallable — calls GetControllerMappings and fires `OnMappingsReady(Mappings)`.
- `GetButtonLabel(FText Xbox, FText PS)` — returns Xbox or PS label based on `bIsXboxLayout`.
- `bIsXboxLayout` (EditAnywhere, default true) — designer sets per-platform in BP defaults.
- `NotifyAnalogSensitivityChanged(float)` / `NotifyDeadZoneChanged(float)` / `NotifyTriggerThresholdChanged(float)` — fire corresponding OnSensitivityChanged BlueprintImplementableEvent.
- `AnalogSensitivity` (1.0f), `AnalogDeadZone` (0.2f), `TriggerThreshold` (0.5f) — all BlueprintReadOnly.

#### FVKeyboardBindingDisplay / UVKeyboardLayoutWidget (UI/VKeyboardLayoutWidget.h/.cpp)
- `FVKeyboardBindingDisplay` USTRUCT: KeyName (FText), ActionDescription (FText), Category (EVKeybindCategory)
- `PopulateLayout()` BlueprintCallable — builds ~40 hardcoded entries in 3 groups using KB_TEXT macro (wraps NSLOCTEXT "VKeyboardLayout" namespace).
- Exploration (16): WASD, E (Interact), Esc (Menu/Pause), I (Inventory), M (World Map), K (Skill Tree), Tab (Swap Weapon), 1–6 (Hotbar)
- Combat (14): J (Primary), K (Reaction), L (Quick), Space (Burst), W/S (Switch Row), Tab (Target Lock), Enter (Confirm), Backspace (Cancel), 1–6 (Hotbar)
- Menu (8): Arrow/WASD (Navigate), Enter (Confirm), Esc/Backspace (Cancel), Q/E (Tab Left/Right)
- `OnLayoutReady(TArray<FVKeyboardBindingDisplay>)` BlueprintImplementableEvent — Blueprint populates the category panels.

---

