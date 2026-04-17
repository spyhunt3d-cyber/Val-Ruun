# Val'Ruun — Blueprint Wiring Reference

This document is your complete editor checklist for all Blueprint implementation work.
It covers three areas: UI widget event implementations, VoiceLineRegistry population,
and BP_DataRegistry DataAsset assignment.

**How to use this doc:**
Open it alongside the UE5 editor. Work through each section top to bottom.
Every BIE listed here is a function you need to implement in the Blueprint event graph.
Every row in the VoiceLineRegistry section is one TMap entry to add.
Every DataAsset row is one array element to create and assign in BP_DataRegistry.

---

## Part 1 — Widget Blueprint Implementations

### How to create a Blueprint widget from a C++ class
1. Right-click the C++ class in the Content Browser → **Create Blueprint class based on UVXxxWidget**
2. Name it using the convention below
3. Open the new Blueprint → **Event Graph**
4. Implement every BIE listed for that widget (they appear under "Override" in the function list)
5. The C++ `NativeConstruct` fires automatically — do not re-call subsystem initialization from Blueprint

### Widget convention
- Widget Blueprints live in `Content/UI/<Category>/`
- Name format: `WBP_<WidgetName>` (e.g. `WBP_DialogueWidget`, `WBP_HUD`)
- The C++ class is the parent — always create *based on* the C++ class, never from scratch

---

### VHUD
**Blueprint name:** `WBP_HUD`  
**Content path:** `Content/UI/HUD/WBP_HUD`  
**Type:** AHUD subclass (not UUserWidget — add to GameMode's HUD class slot)

| BIE | Trigger | What to implement |
|-----|---------|-------------------|
| `DrawPartyBars()` | HP/MP changes | Redraw party HP + MP bars with current values from `GetAllPartyStats()` |
| `DrawTurnQueue()` | Turn order changes | Rebuild turn-order portrait strip from `VBattleManager::GetTurnQueue()` |
| `DrawBurstBars()` | Burst bar changes | Update all burst bar fill levels |
| `DrawMomentumGauge()` | Momentum changes | Update gauge fill from `VMomentumGauge::GetNormalizedMomentum()` |
| `DrawEnemyShields()` | Break changes | Rebuild shield element icons from `VBreakSystem::GetShieldLayers()` |
| `DrawStatusEffects()` | Status changes | Redraw status effect icons on portraits |
| `OnBurstPhaseStarted(Character)` | Burst begins | Play burst phase visual effect on that character's portrait |
| `OnBurstPhaseEnded(Character)` | Burst ends | Remove burst effect |
| `OnEnemyStaggered(Character)` | Enemy staggered | Play stagger flash on enemy's turn-queue portrait |
| `OnCombatEnded()` | Combat over | Hide combat HUD overlay, show exploration HUD |
| `OnCombatSpeedChanged(float)` | Speed cycles | Show speed indicator (1×/2×/3×) |
| `OnShowCombatAdvisory(Advisory)` | Advisory ready | Display WBP_CombatAdvisoryWidget in corner |
| `OnDismissCombatAdvisory()` | Advisory dismissed | Remove advisory widget |
| `OnZoneHovered(ZoneID)` | World map hover | Start tooltip hover delay, then show WBP_ZoneTooltipWidget |
| `OnZoneSelected(ZoneID)` | Zone selected | Open WBP_ZoneBiomeInfoPanel |
| `OnZoneDeselected()` | Zone deselected | Clear tooltip and close biome panel |
| `OnElementOverlayToggled(bool)` | Overlay toggled | Refresh all zone pin tint colors |

---

### VDialogueWidget
**Blueprint name:** `WBP_DialogueWidget`  
**Content path:** `Content/UI/Dialogue/WBP_DialogueWidget`

| BIE | Trigger | What to implement |
|-----|---------|-------------------|
| `OnNodeDisplayed(SpeakerName, LineText, bIsProtagonist)` | New node shown | Animate text into the dialogue box; update speaker name label |
| `RefreshPortrait(SpeakerData, ExpressionKey, bIsShadow)` | Node shown | Swap portrait texture to `SpeakerData.PortraitTextures[ExpressionKey]`; apply shadow silhouette if bIsShadow |
| `RebuildChoiceButtons()` | Choice node shown | Call `GetFilteredChoices()` → rebuild choice button list; bind each button's OnClicked to `SelectChoice(index)` |
| `OnDialogueEnded()` | Dialogue ends | Play close animation, `RemoveFromParent`, re-enable player input |
| `SetAutoAdvanceBarVisible(bool, Duration)` | Linear node | Show/hide auto-advance countdown bar; animate fill over Duration seconds |

**Key queries available in Blueprint:**
- `GetCurrentNodeData()` → `FVDialogueNode` — read DialogueText, SpeakerID, VoiceAsset, Expression
- `GetFilteredChoices()` → `TArray<FVDialogueChoice>` — flag-filtered choice list
- `IsProtagonistShadow()` → `bool`
- `IsDialogueActive()` → `bool`

**VO routing:** When `OnNodeDisplayed` fires, check `GetCurrentNodeData().VoiceAsset` — if non-null, play it directly. The VoiceAsset on full dialogue nodes is a direct USoundBase reference (not a VoiceLineID).

---

### VInventoryWidget
**Blueprint name:** `WBP_InventoryWidget`  
**Content path:** `Content/UI/Inventory/WBP_InventoryWidget`

| BIE | What to implement |
|-----|-------------------|
| `PopulateItemGrid()` | Call `GetInventoryItems()` on VInventoryComponent → build item grid entries |
| `PopulateWeaponSlots()` | Call `GetEquippedWeapons()` on VEquipmentComponent → fill weapon slot panels |
| `ShowItemDetail(ItemData)` | Display item detail panel with stats, lore, equip/use buttons |

---

### VSkillTreeWidget
**Blueprint name:** `WBP_SkillTreeWidget`  
**Content path:** `Content/UI/SkillTree/WBP_SkillTreeWidget`

Fully abstract — no BIEs. The widget reads `VClassBase::GetSkillTree()` directly via BlueprintPure. Build the node graph entirely in UMG using those query results.

---

### VWorldMapWidget
**Blueprint name:** `WBP_WorldMapWidget`  
**Content path:** `Content/UI/WorldMap/WBP_WorldMapWidget`

| BIE | What to implement |
|-----|-------------------|
| `PopulateBeaconPins()` | Call `VWaystoneSubsystem::GetAllRevealedWaystones()` → place pin widgets on map |
| `OnNewBeaconAdded(ZoneID)` | Add a single new pin at the zone's map coordinates |
| `UpdateChargeDisplay()` | Update charge counter (e.g. "4 / 6") from `VWaystoneSubsystem::GetCharges()` |
| `OnFastTravelLockChanged(bool)` | Show/hide fast travel locked overlay |
| `OnFastTravelConfirmed(ZoneID)` | Play close animation → trigger level load |
| `OnZoneHovered/Selected/Deselected` | Same as HUD — tooltip and biome panel |
| `OnElementOverlayToggled(bool)` | Recolor zone pins by element |

---

### VQuestTrackerWidget
**Blueprint name:** `WBP_QuestTrackerWidget`  
**Content path:** `Content/UI/HUD/WBP_QuestTrackerWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnTrackerUpdated(Entry)` | Swap tracked quest display — show quest name + current objective |
| `OnTrackerShown()` | Animate in (exploration context) |
| `OnTrackerHidden()` | Animate out (combat/menu/cutscene context) |
| `OnTrackerFlash()` | Brief flash/pulse when tracked quest switches |

---

### VSubtitleWidget
**Blueprint name:** `WBP_SubtitleWidget`  
**Content path:** `Content/UI/HUD/WBP_SubtitleWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnSubtitleShown(Text, Source)` | Fade in subtitle text; position differs by Source (Dialogue = center-bottom, Cutscene = lower-third) |
| `OnSubtitleHidden()` | Fade out and clear |

**Also used for boss dialogue:** The `OnBossDialogueLine` delegate on `VBossDialogueComponent` should call `VSubtitleWidget::OnSubtitleShown` with the line text, then call `GetVoiceLineAsset(VoiceLineID)` on VAudioManager to play audio. Hold for `BossDialogueSubtitleHoldSeconds` (3.5s) before `OnSubtitleHidden`.

---

### VBanterWidget
**Blueprint name:** `WBP_BanterWidget`  
**Content path:** `Content/UI/HUD/WBP_BanterWidget`

Binds to `VBanterManager::OnBanterLineReady`. In the delegate handler: display the FVBanterLine's BanterText as a floating speech bubble near the speaker's portrait. Call `GetVoiceLineAsset(VoiceLineID)` on VAudioManager if VoiceLineID is set. Call `DismissBanter()` when done.

---

### VAchievementWidget
**Blueprint name:** `WBP_AchievementWidget`  
**Content path:** `Content/UI/Achievements/WBP_AchievementWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnAchievementDataReady(AchievementData)` | Play slide-in animation; populate icon + title from AchievementData |
| `OnDismissRequested()` | Play slide-out animation → on complete, broadcast `OnPopupDismissed` |

---

### VBestiaryWidget
**Blueprint name:** `WBP_BestiaryWidget`  
**Content path:** `Content/UI/Codex/WBP_BestiaryWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnBestiaryOpened(Entries, UnlockedCount, TotalCount)` | Build entry grid; populate progress counter |
| `OnBestiaryClosed()` | Play close animation |
| `OnFilterChanged(Entries, FilterState)` | Rebuild filtered grid |
| `OnEntrySelected(Data, bUnlocked, KillCount, bIsNew)` | Show detail panel with enemy art, stats, kill counter |
| `OnGridModeResumed()` | Switch from detail back to grid |
| `OnNewEntryUnlockedWhileOpen(EnemyID)` | Flash the newly-unlocked grid cell |

---

### VCodexWidget
**Blueprint name:** `WBP_CodexWidget`  
**Content path:** `Content/UI/Codex/WBP_CodexWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnCodexOpened()` | Show default category tab |
| `OnCodexClosed()` | Play close animation |
| `OnCategoryChanged(Category, CategoryData, Count, Total)` | Rebuild entry list for selected category |
| `OnEntrySelected(CodexData, Illustration)` | Show lore text + illustration in detail panel |
| `OnLockedEntrySelected(CodexData)` | Show locked placeholder ("???") |
| `OnDetailViewCleared()` | Return to list view |
| `OnSearchModeEntered(Query, ResultCount)` | Show search results list |
| `OnSearchModeExited()` | Restore category view |
| `OnNewEntryUnlockedWhileOpen(CodexData)` | Flash new entry in list |

---

### VMemoryStoneWidget
**Blueprint name:** `WBP_MemoryStoneWidget`  
**Content path:** `Content/UI/Codex/WBP_MemoryStoneWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnGalleryOpened(Stones)` | Build stone grid (collected = art, uncollected = silhouette) |
| `OnGalleryClosed()` | Play close animation |
| `OnStoneEntrySelected(Data, bIsNew, bHasVoice)` | Show memory playback panel with art + lore text |
| `OnLockedStoneClicked(StoneID)` | Show "Not yet collected" hint |
| `OnNewStoneCollectedWhileOpen(StoneID)` | Animate the newly revealed stone |
| `OnProgressUpdated(Collected, Total)` | Update progress counter |

---

### VCutsceneWidget
**Blueprint name:** `WBP_CutsceneWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnPanelDisplayed(Texture, CaptionText, bIsLastPanel)` | Crossfade to new panel art; show caption; if bIsLastPanel show "continue" prompt |
| `OnFadeToNextPanel()` | Play fade-out transition before next panel |
| `OnAllPanelsComplete()` | Final fade-out → broadcast `OnPanelSequenceComplete` |

---

### VGameOverWidget
**Blueprint name:** `WBP_GameOverWidget`  
**Content path:** `Content/UI/GameOver/WBP_GameOverWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnPhaseChanged(Phase)` | Phase = FadeIn → show black; Phase = ShowText → reveal "GAME OVER"; Phase = ShowOptions → reveal Retry/Load/MainMenu buttons |

---

### VShopWidget
**Blueprint name:** `WBP_ShopWidget`  
**Content path:** `Content/UI/Economy/WBP_ShopWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnShopOpened(StockIDs, PlayerGold)` | Build buy-panel item list from StockIDs; show player gold |
| `OnShopClosed()` | Play close animation |
| `OnShopModeChanged(Mode)` | Switch between Buy/Sell/Buyback tabs |
| `OnItemSelected(ItemID, Price, bCanAfford)` | Highlight selected row; show detail panel; enable/disable buy button |
| `OnPlayerItemSelected(ItemID, SellPrice, Quantity)` | Show sellable item detail; enable sell button |
| `OnPurchaseSucceeded(ItemID, NewGold)` | Play purchase SFX; update gold display |
| `OnSellSucceeded(ItemID, EarnedGold, NewGold)` | Play sell SFX; update gold display |
| `OnTransactionFailed(Reason)` | Show "Not enough gold" / "Inventory full" flash |
| `OnGoldDisplayRefreshed(Gold)` | Update gold counter |
| `OnInventoryChanged()` | Rebuild sell-panel list |

---

### VQuestJournalWidget
**Blueprint name:** `WBP_QuestJournalWidget`  
**Content path:** `Content/UI/Quests/WBP_QuestJournalWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnJournalOpened(ActiveList, CompletedList)` | Build tab panels; default to Active tab |
| `OnJournalClosed()` | Play close animation |
| `OnTabChanged(Tab)` | Switch visible list panel |
| `OnQuestEntrySelected(Entry, Objectives)` | Show quest detail panel with description + objective checklist |
| `OnFilteredListReady(FilteredList)` | Replace current list with filtered result |

---

### VNarrativeChoicesLogWidget
**Blueprint name:** `WBP_NarrativeChoicesLogWidget`  
**Content path:** `Content/UI/Quests/WBP_NarrativeChoicesLogWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnChoicesReady(Entries, bTrueEndingEligible)` | Render 6 decision rows with chapter name + choice made; add True Ending indicator if eligible |
| `OnChoicesLogClosed()` | Close and return to pause menu |

---

### VCompanionQuickStatusWidget
**Blueprint name:** `WBP_CompanionQuickStatusWidget`  
**Content path:** `Content/UI/Companions/WBP_CompanionQuickStatusWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnStatusReady(Entries)` | Build portrait strip for up to 3 active companions; show HP bar + status effect icons |
| `OnPortraitTapped(CompanionID)` | Navigate to that companion's character page |

---

### VCutsceneGalleryWidget
**Blueprint name:** `WBP_CutsceneGalleryWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneGalleryWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnGalleryListReady(Entries)` | Build scrollable grid; locked entries show silhouette + "???" |
| `OnScenePlaybackStarted(SceneID)` | Hide gallery UI while scene plays |
| `OnScenePlaybackFinished()` | Restore gallery UI |

---

### VSoundTestWidget
**Blueprint name:** `WBP_SoundTestWidget`  
**Content path:** `Content/UI/SoundTest/WBP_SoundTestWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnTrackListReady(Entries)` | Build scrollable track list; locked tracks show "???" |
| `OnTrackStarted(TrackID)` | Highlight playing row; show stop button |
| `OnTrackStopped()` | Clear highlight; show play button |

---

### VPostGameStatsWidget
**Blueprint name:** `WBP_PostGameStatsWidget`  
**Content path:** `Content/UI/EndGame/WBP_PostGameStatsWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnStatsReady(Rows)` | Build the 5-section stat display (Combat / Economy / Guild / World / Story) from the row array |

---

### VColorblindTestWidget
**Blueprint name:** `WBP_ColorblindTestWidget`  
**Content path:** `Content/UI/Accessibility/WBP_ColorblindTestWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnSwatchGridReady(Swatches)` | Build 4×8 swatch grid (4 modes, 8 elements); call `GetElementColorForMode()` for each cell |
| `OnPreviewModeChanged(Mode)` | Highlight the active mode row |
| `OnModeApplied(Mode)` | Dismiss or show confirmation |

---

### VCombatLogWidget
**Blueprint name:** `WBP_CombatLogWidget`  
**Content path:** `Content/UI/Combat/WBP_CombatLogWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnLogRefreshed(Entries, bCanScrollUp, bCanScrollDown)` | Rebuild visible log window; update scroll arrows |
| `OnScrollIndicatorChanged(bCanUp, bCanDown)` | Show/hide scroll arrows |

---

### VAOEPreviewWidget
**Blueprint name:** `WBP_AOEPreviewWidget`  
**Content path:** `Content/UI/Combat/WBP_AOEPreviewWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnAoEPreviewShown(Targets)` | Highlight affected target portraits; show projected damage per target |
| `OnAoEPreviewHidden()` | Clear highlights |

---

### VHotbarWidget
**Blueprint name:** `WBP_HotbarWidget`  
**Content path:** `Content/UI/HUD/WBP_HotbarWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnSlotUpdated(SlotIndex, ItemID, Quantity)` | Refresh that slot's icon + quantity badge |
| `OnSlotItemUsed(SlotIndex, ItemID, RemainingQty)` | Play use animation; update quantity |
| `OnHotbarShown()` | Fade in (Exploration context) |
| `OnHotbarHidden()` | Fade out |
| `OnOpenAssignMenu(SlotIndex, AvailableItems)` | Open WBP_HotbarAssignWidget for that slot |

---

### VControlLayoutWidget
**Blueprint name:** `WBP_ControlLayoutWidget`  
**Content path:** `Content/UI/Settings/WBP_ControlLayoutWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnControlsReady(Entries, DeviceType)` | Build control reference table with correct button icons for device |
| `OnDeviceChanged(Entries, DeviceType)` | Rebuild with new device's icons |
| `OnControlsClosed()` | Close and return to settings |

---

### VUnveiledRankWidget
**Blueprint name:** `WBP_UnveiledRankWidget`  
**Content path:** `Content/UI/Quests/WBP_UnveiledRankWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnRankDataReady(Progress, DisplayData)` | Show current rank badge, mark count, next rank threshold bar |
| `OnProgressUpdated(Progress)` | Animate mark counter increase |
| `OnRankUp(Progress, DisplayData)` | Play rank-up fanfare; swap rank badge to new rank art |

---

### VCurrencyWidget
**Blueprint name:** `WBP_CurrencyWidget`  
**Content path:** `Content/UI/Economy/WBP_CurrencyWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnGoldDisplayUpdated(OldAmount, NewAmount)` | Animate gold counter from old to new value |
| `OnUnveiledMarksDisplayUpdated(OldAmount, NewAmount)` | Animate mark counter |
| `OnCurrencyVisibilityChanged(bool)` | Show/hide widget |

---

### VLootComparisonWidget
**Blueprint name:** `WBP_LootComparisonWidget`  
**Content path:** `Content/UI/Inventory/WBP_LootComparisonWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnComparisonReady(Rows, EquippedName, NewItemName)` | Show comparison table with ▲/▼ indicators; show both item names at top |
| `OnComparisonHidden()` | Fade out and `RemoveFromParent` |

---

### VGuildQuestTimerWidget
**Blueprint name:** `WBP_GuildQuestTimerWidget`  
**Content path:** `Content/UI/Quests/WBP_GuildQuestTimerWidget`

| BIE | What to implement |
|-----|-------------------|
| `OnTimerTick(Hours, Minutes, NormalizedRemaining)` | Update countdown text (e.g. "2h 14m"); drive progress bar fill |
| `OnWarningThresholdCrossed(RemainingSeconds)` | Switch timer to orange/red tint |
| `OnQuestExpired(QuestID)` | Show "EXPIRED" label; disable quest buttons |

---

### VLevelUpWidget
**Blueprint name:** `WBP_LevelUpWidget`  
**Content path:** `Content/UI/Progression/WBP_LevelUpWidget`

Binds to `VExperienceManager::OnLevelUp`. In the delegate handler: receive `FVLevelUpResult` → display new level, stat deltas, and any new skills unlocked. Show "NEW SKILL" indicator if a skill node unlocked this level.

---

## Part 2 — VoiceLineRegistry Population

Open `BP_VAudioManager` → **Class Defaults** → **Audio|Voice** → **Voice Line Registry**.  
Add one TMap entry per row below.  
**Key** = the FName shown. **Value** = the imported SoundWave asset at the suggested Content path.

All audio files go in `Content/Audio/VO/`. Import WAV files through the Content Browser.  
Until actual recordings are available, create a placeholder SoundWave at each path (Content Browser → Add → Sounds → Sound Wave).

### Boss — Voryn Archon (13 lines)

| FName Key | Suggested Content Path | Audio Bus |
|-----------|----------------------|-----------|
| `VA_Voryn_Opening_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Opening_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Opening_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Opening_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase2_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase2_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase2_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase2_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase3_Standard_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase3_Standard_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase3_Standard_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase3_Standard_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase3_TE_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase3_TE_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase3_TE_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase3_TE_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Phase3_TE_03` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Phase3_TE_03` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_Standard_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_Standard_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_Standard_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_Standard_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_TE_01` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_TE_01` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_TE_02` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_TE_02` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_TE_03` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_TE_03` | VoiceBus_Voryn_Echo |
| `VA_Voryn_Defeat_TE_Final` | `Content/Audio/VO/Bosses/Voryn/VA_Voryn_Defeat_TE_Final` | ⚠ **VoiceBus_Clean** — no echo/delay processing |

> The Blueprint `OnBossDialogueLine` handler must check if `VoiceLineID == "VA_Voryn_Defeat_TE_Final"` and route to `VoiceBus_Clean` instead of `VoiceBus_Voryn_Echo`.

### Ambient NPC Lines — Guards (24 lines)

| FName Key | Content Path |
|-----------|-------------|
| `VA_Guard_Selmyra_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Selmyra/VA_Guard_Selmyra_Ambient_01` |
| `VA_Guard_Selmyra_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Selmyra/VA_Guard_Selmyra_Ambient_02` |
| `VA_Guard_Selmyra_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Selmyra/VA_Guard_Selmyra_Ambient_03` |
| `VA_Guard_Rimvael_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Rimvael/VA_Guard_Rimvael_Ambient_01` |
| `VA_Guard_Rimvael_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Rimvael/VA_Guard_Rimvael_Ambient_02` |
| `VA_Guard_Rimvael_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Rimvael/VA_Guard_Rimvael_Ambient_03` |
| `VA_Guard_Aethori_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Aethori/VA_Guard_Aethori_Ambient_01` |
| `VA_Guard_Aethori_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Aethori/VA_Guard_Aethori_Ambient_02` |
| `VA_Guard_Aethori_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Aethori/VA_Guard_Aethori_Ambient_03` |
| `VA_Guard_Embral_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Embral/VA_Guard_Embral_Ambient_01` |
| `VA_Guard_Embral_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Embral/VA_Guard_Embral_Ambient_02` |
| `VA_Guard_Embral_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Embral/VA_Guard_Embral_Ambient_03` |
| `VA_Guard_Durmghal_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Durmghal/VA_Guard_Durmghal_Ambient_01` |
| `VA_Guard_Durmghal_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Durmghal/VA_Guard_Durmghal_Ambient_02` |
| `VA_Guard_Durmghal_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Durmghal/VA_Guard_Durmghal_Ambient_03` |
| `VA_Guard_Lumaveth_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Lumaveth/VA_Guard_Lumaveth_Ambient_01` |
| `VA_Guard_Lumaveth_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Lumaveth/VA_Guard_Lumaveth_Ambient_02` |
| `VA_Guard_Lumaveth_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Lumaveth/VA_Guard_Lumaveth_Ambient_03` |
| `VA_Guard_Noxvael_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Noxvael/VA_Guard_Noxvael_Ambient_01` |
| `VA_Guard_Noxvael_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Noxvael/VA_Guard_Noxvael_Ambient_02` |
| `VA_Guard_Noxvael_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Noxvael/VA_Guard_Noxvael_Ambient_03` |
| `VA_Guard_Ferakhul_Ambient_01` | `Content/Audio/VO/Ambient/Guards/Ferakhul/VA_Guard_Ferakhul_Ambient_01` |
| `VA_Guard_Ferakhul_Ambient_02` | `Content/Audio/VO/Ambient/Guards/Ferakhul/VA_Guard_Ferakhul_Ambient_02` |
| `VA_Guard_Ferakhul_Ambient_03` | `Content/Audio/VO/Ambient/Guards/Ferakhul/VA_Guard_Ferakhul_Ambient_03` |

### Ambient NPC Lines — Shopkeepers (24 lines)

Same pattern as Guards. Replace `Guard` with `Shopkeeper` and folder `Guards` with `Shopkeepers`.  
Keys: `VA_Shopkeeper_<Kingdom>_Ambient_01/02/03` for all 8 kingdoms.

### Ambient NPC Lines — Townsfolk (24 lines)

Same pattern. Replace with `Townsfolk` and folder `Townsfolk`.  
Keys: `VA_Townsfolk_<Kingdom>_Ambient_01/02/03` for all 8 kingdoms.

**Total VoiceLineRegistry entries: 87**  
(15 Voryn + 24 Guards + 24 Shopkeepers + 24 Townsfolk)

---

## Part 3 — BP_DataRegistry DataAsset Population

`BP_DataRegistry` is a Blueprint subclass of `UVDataRegistry` (a `UGameInstanceSubsystem`).  
It lives in `Content/Data/BP_DataRegistry`.  
All DataAssets must be created and assigned before first play.

### How to create DataAssets
1. Content Browser → Add → Miscellaneous → **Data Asset**
2. Pick the parent class (e.g. `VItemData`, `VEnemyData`)
3. Name using the convention below
4. Fill in the fields per the GDD / data docs
5. Open `BP_DataRegistry` → Class Defaults → add the asset to the correct TArray

### Items — `AllItemAssets` (35 entries)
**Parent class:** `UVItemData`  
**Content path:** `Content/Data/Items/`  
**Naming:** `DA_Item_<ItemID>`

| DataAsset Name | ItemID | Type |
|---------------|--------|------|
| DA_Item_Hearthvial | Hearthvial | Consumable |
| DA_Item_GreaterHearthvial | GreaterHearthvial | Consumable |
| DA_Item_Spiritdraft | Spiritdraft | Consumable |
| DA_Item_ReviveDust | ReviveDust | Consumable |
| DA_Item_AntidoteSalve | AntidoteSalve | Consumable |
| DA_Item_Clearstone | Clearstone | Consumable |
| DA_Item_NullwardTonic | NullwardTonic | Consumable |
| DA_Item_NullAntidote | NullAntidote | Consumable |
| DA_Item_ElixirOfHaste | ElixirOfHaste | Consumable |
| DA_Item_SmokeBomb | SmokeBomb | Consumable |
| DA_Item_Whetstone | Whetstone | Consumable |
| DA_Item_LeyCrystalShard | LeyCrystalShard | Consumable |
| DA_Item_EmergencyWard | EmergencyWard | Consumable |
| DA_Item_BurstTonic | BurstTonic | Consumable |
| DA_Item_UnveiledSigil | UnveiledSigil | KeyItem |
| DA_Item_ResonanceDisc | ResonanceDisc | KeyItem |
| DA_Item_MemoryStone | MemoryStone | KeyItem |
| DA_Item_VethranKey | VethranKey | KeyItem |
| DA_Item_SoulShellFragment | SoulShellFragment | KeyItem |
| DA_Item_NullAnchorFragment | NullAnchorFragment | KeyItem |
| DA_Item_FettlewicksCard | FettlewicksCard | KeyItem |
| DA_Item_KaelsEmber | KaelsEmber | KeyItem |
| DA_Item_ElderBramsNote | ElderBramsNote | KeyItem |
| DA_Item_NoxvaelIntelligenceDossier | NoxvaelIntelligenceDossier | KeyItem |
| DA_Item_VeilboundIDKit | VeilboundIDKit | KeyItem |
| DA_Item_GlacialCrystal | GlacialCrystal | Material |
| DA_Item_EmberStone | EmberStone | Material |
| DA_Item_RiftbornShard | RiftbornShard | Material |
| DA_Item_ResonantOre | ResonantOre | Material |
| DA_Item_MoonveilSilk | MoonveilSilk | Material |
| DA_Item_ShadowEssence | ShadowEssence | Material |
| DA_Item_Tidecrystal | Tidecrystal | Material |
| DA_Item_PrimalFang | PrimalFang | Material |
| DA_Item_NullriteShard | NullriteShard | Material |
| DA_Item_AncientPlate | AncientPlate | Material |

### Weapons — `AllWeaponAssets`
**Parent class:** `UVWeaponData`  
**Content path:** `Content/Data/Weapons/`  
**Naming:** `DA_Weapon_<WeaponID>`

Create one DataAsset per weapon type × tier. Standard tiers: Iron, Bronze, Silver, Gold, Resonant.  
Types: Longsword, Greatsword, DualBlades, Shortbow, SpiritRifle, ThrowingKnives, WarHammer, BattleAxe, Gauntlets, Spear, BattleStaff, OracleStaff (12 types × 5 tiers = 60).  
Plus Runesword elemental variants (7) and special weapons VoidBlade + BoneLance = **69 total**.

### Enemies — `AllEnemyAssets` (38+ entries)
**Parent class:** `UVEnemyData`  
**Content path:** `Content/Data/Enemies/`  
**Naming:** `DA_Enemy_<EnemyID>`

| Category | Enemy IDs |
|----------|-----------|
| Riftborn | HollowWolf, HollowStag, PlagueCrow, Ashwolf, GlassbackBear, TideWraith |
| Veilbound | VB_Scout, VB_Cultist, VB_Knight, VB_Inquisitor |
| Seraphveil | SV_NullSeraph, SV_VeilChoir, SV_MirrorSeraph, SV_JudgmentSeraph |
| Zone Wardens | WRD_IceSentinel, WRD_CloudbreakSentry, WRD_AbyssalWatcher, WRD_NullForgedGolem, WRD_DeepveinDreadnought, WRD_ThornColossus, WRD_ApexRiftborn, WRD_LordVeilboundCaerus |
| Zone Lords | LRD_FrostmotherKaelveth, LRD_VeilCommanderSolarath, LRD_DeepRegentsShadow, LRD_EmbralAshenEmperor, LRD_TheVeilGateItself, LRD_VerdanisHollow, LRD_TheUnlitMonarch, LRD_VoidHerald, LRD_NullCrownedAspirant |
| Archons | ARCH_Valdris, ARCH_Syreth, ARCH_Thessan, ARCH_Kael, ARCH_Morruth, ARCH_Elareth, ARCH_Voryn |

Archon enemies also need a matching `DA_BossDisplay_<BossID>` (`UVBossDisplayData`) at `Content/Data/Bosses/`.

### NPCs — `AllNPCAssets` (30+ entries)
**Parent class:** `UVNPCData`  
**Content path:** `Content/Data/NPCs/`  
**Naming:** `DA_NPC_<NPCID>`

| Category | NPC IDs |
|----------|---------|
| Story | ElderBram, Dovvan, Pelrath |
| Companions | Keth, SerivaThal, BrotherVoss, Sylara, Cassin, TalvaraAsh, EssaWindcall, Davan |
| Kingdom Leaders | FrozenSovereign, DeepRegent, AshenEmperor, HighStonelord, RadiantQueen, UnlitMonarch, GreatAlpha |
| Guild Contacts | GC_AmberCourt, GC_CoinAndVeil, GC_Hearthpost, GC_StoneLedger, GC_TidalExchange, GC_Bloomwatch, GC_GrayLamp, GC_WindPost, GC_Pridepost, GC_CinderRegister |
| Special | Fettlewick, Aveth |

### Quests — `AllQuestAssets` (36 entries)
**Parent class:** `UVQuestData`  
**Content path:** `Content/Data/Quests/`  
**Naming:** `DA_Quest_<QuestID>`

| Category | Quest IDs |
|----------|-----------|
| Story | SmokeOnTheRidge, TheMissingMiller, ElderBramsSecret, IntoTheHush, TheRoadOpens, AKitNamedKeth |
| Side (20) | HearthpostsDebt, CoinVeilExchange, ShadowsInAmberCourt, TheBorderCold, CrystallineTrespass, GlaciersRecord, WindAmbassadorsLedger, WhatCurrentsCarry, RiverTrade, TidalExchangeFraud, CinderRegisterSilence, WhatBurnsBeneath, ContaminatedStock, SeventhRingSurvey, BloomwatchsBurden, SilenceOfTheGrove, GrayLampsMessage, UnlitMonarchsTest, PridepostsWarning, VoiceOfAncientTree |
| Black Board (10) | BB_AmberCourtDeepSecret, BB_CoinOfTwoMasters, BB_HearthpostReckoning, BB_RingSevenFinalSeal, BB_SunkenIntelligence, BB_RadiantQueensFile, BB_DossierDelivery, BB_WindPostCoordinates, BB_PridepostConvergence, BB_AshenDealExposed |

### Zones — `AllZoneAssets` (36 entries)
**Parent class:** `UVZoneData`  
**Content path:** `Content/Data/Zones/`  
**Naming:** `DA_Zone_<ZoneID>`

| Kingdom | City/Zone IDs | Dungeon ID |
|---------|--------------|------------|
| Selmyra | Firstaria, Traderna, Fraterna | DNG_UndercroftFraterna |
| Rimvael | Frostmark, Iceveil, Vethkarr | DNG_VethkarrUnderice |
| Aethori | Gusthaven, Cloudfall, Solanthi | DNG_DriftfallSkyIsland |
| Maren | Shallowfen, Tidegate, Thymerel | DNG_SunkenWound |
| Embral | Cinderhollow, Scorchwall, Korratheum | DNG_CinderhollowVaults |
| Durmghal | Deepvein, Irongate, DurmghalDeep | DNG_RingSeven |
| Lumaveth | Dawnmere, TheFirstlight, LumavethPrime | DNG_WitheringGrove |
| Noxvael | Veilwatch, Duskfall, NoxvaelDepths | DNG_MirroredDeep |
| Ferakhul | Pridefields, Thornreach, Maulvast | DNG_PridefieldsAncientGrounds |

### Skills — `AllSkillAssets` (153 entries)
**Parent class:** `UVSkillNode`  
**Content path:** `Content/Data/Skills/`  

153 skill nodes across 11 classes × 8-node trees. Naming: `DA_Skill_<ClassName>_<TierN>_<SkillName>`.  
See `VAllSkillsData.h` for the complete ID list organized by class and tier.

---

## Part 4 — Other DataAssets to Create

These are additional DataAssets referenced by specific systems. They do NOT go in BP_DataRegistry (they are assigned directly on actors/components in the editor).

### Boss Dialogue DataAssets
**Parent class:** `UVBossDialogueData`  
**Content path:** `Content/Data/Dialogue/Bosses/`

| Asset Name | BossID | Notes |
|-----------|--------|-------|
| `DA_BossDialogue_Voryn` | VorynArchon | OpeningLines (2), PhaseTransitionLines (2 sets), DefeatLines (2), TrueEndingDefeatLines (4) |

Assign on the Archon boss actor Blueprint → `BossDialogueData` property.

### Ambient Dialogue Bank DataAssets
**Parent class:** `UVAmbientDialogueBank`  
**Content path:** `Content/Data/Dialogue/AmbientBanks/`  
**Naming:** `DA_AmbientBank_<Archetype>_<Kingdom>`

Create 24 banks: 3 archetypes (Guard, Shopkeeper, Townsfolk) × 8 kingdoms.  
Each bank contains 3 `FVAmbientLine` entries with the text from `valdruun_dialogue_scripts.md`.  
Assign to the NPC actor Blueprint → `AmbientDialogueBankAsset` property.

### Boss Phase DataAssets
**Parent class:** `UVBossSkillPhaseData`  
**Content path:** `Content/Data/Bosses/PhaseData/`  
**Naming:** `DA_BossPhase_<BossID>_Phase<N>`

For Voryn: `DA_BossPhase_Voryn_Phase2`, `DA_BossPhase_Voryn_Phase3`.  
Assign on the Voryn boss actor Blueprint → `PhaseDataAssets[0]` and `[1]`.

### Campfire Scene DataAssets
**Parent class:** `UVDialogueData` (standard dialogue tree)  
**Content path:** `Content/Data/Dialogue/Campfire/`  
**Naming:** `DA_Dialogue_Campfire_<CompanionID>_<SceneNum>`

| Asset Name | CompanionID_A | CompanionID_B | PrerequisiteQuestID |
|-----------|--------------|--------------|---------------------|
| `DA_Dialogue_Campfire_Keth_02` | Keth | — | Q_Firstaria_Complete |
| `DA_Dialogue_Campfire_Voss_02` | BrotherVoss | — | Q_IronsoundVaults_Complete |
| `DA_Dialogue_Campfire_Essa_01` | EssaWindcall | — | Q_Cloudfall_Arrival |
| `DA_Dialogue_Campfire_Cassin_02` | Cassin | — | Q_Cassin_Recruited |
| `DA_Dialogue_Campfire_Keth_Voss_01` | Keth | BrotherVoss | Q_IronsoundVaults_Complete |

Register each via `VCampfireSystem::RegisterScene()` in the game initialization Blueprint.

### Regional Music DataAssets
**Parent class:** `UVRegionalMusicData`  
**Content path:** `Content/Audio/Music/`  
**Naming:** `DA_Music_<KingdomID>`

Create one per kingdom (9 total) + any special locations (overworld, dungeons). Assign to `BP_VAudioManager` → `AllRegionalMusicData` array.

---

## Summary — Total Asset Count

| Category | Count |
|----------|-------|
| Widget Blueprints (WBP_*) | ~40 |
| VoiceLineRegistry entries | 87 |
| Item DataAssets | 35 |
| Weapon DataAssets | 69 |
| Enemy DataAssets | 38 |
| Boss Display DataAssets | 24 |
| NPC DataAssets | 30 |
| Quest DataAssets | 36 |
| Zone DataAssets | 36 |
| Skill DataAssets | 153 |
| Boss Dialogue DataAssets | 1 (Voryn) + future bosses |
| Ambient Dialogue Banks | 24 |
| Campfire Dialogue DataAssets | 5 |
| Regional Music DataAssets | 9+ |
| **Total** | **~587** |

---

## Part 5: Companion Approval Scene Wiring

### Event Chain Overview

Approval campfire scenes trigger automatically when `VApprovalSystem` fires `OnApprovalTierChanged`. The wiring runs through three systems: `VApprovalSystem` → `VCampfireSystem` → scene playback.

**Full event chain:**
1. Any approval-modifying action calls `UVApprovalSystem::ModifyApproval()`
2. If tier crosses a threshold, `OnApprovalTierChanged` fires (FName CompanionID, EVApprovalTier NewTier)
3. In BP_VCampfireManager (bind in BeginPlay):
   - Check `UVCampfireSystem::HasScenePlayed(SceneID)` — skip if already played
   - Check `UVCompanionManager::IsCompanionActive(CompanionID)` — skip if not in party
   - Check `UVQuestManager::GetFlag(PrerequisiteQuestFlag) >= 1` — skip if prereq not met
   - If all pass: call `UVCampfireSystem::QueueScene(SceneID)` to stage it
4. Scene plays on next `UVCampfireSystem::TriggerInnRestFromCurrentParty()` call (inn rest)

**C++ delegate signature:**
```
OnApprovalTierChanged (FName CompanionID, EVApprovalTier NewTier)
```

**VCampfireSystem call sites:**
- `RegisterScene()`: Call in `AVValdruunGameMode::BeginPlay()` for all 32 approval scenes + 5 Phase 89 scenes
- `QueueScene()`: Call from BP_VCampfireManager's `OnApprovalTierChanged` handler
- `TriggerInnRestFromCurrentParty()`: Already wired in `UVInnInteractable::ConfirmRest()` (Phase 14 file)

### Approval Tier Thresholds Reference
| Tier | Value Range | Scene suffix |
|------|------------|--------------|
| Guarded → Open | 31 | _B (Guarded breakout) |
| Open → Trusted | 61 | _C (Trusted milestone) |
| Trusted → Bond | 86 | _D (Bond threshold) |
| Bond milestone | 100 | _D (Bond gift scene, same suffix) |

### Complete Approval-Tier Campfire Scene Asset List
Register all of these in `AVValdruunGameMode::BeginPlay()` via `UVCampfireSystem::RegisterScene()`.

| Asset Name | Companion | Tier Trigger | Prerequisite Quest Flag |
|------------|-----------|--------------|------------------------|
| DA_Dialogue_Campfire_Keth_S03 | Keth | Guarded→Open | Q_Firstaria_Complete=1 |
| DA_Dialogue_Campfire_Keth_S04 | Keth | Open→Trusted | Q_Firstaria_Complete=1 |
| DA_Dialogue_Campfire_Keth_S05 | Keth | Trusted→Bond | Q_Firstaria_Complete=1 |
| DA_Dialogue_Campfire_Keth_S06 | Keth | Bond | Q_Firstaria_Complete=1 |
| DA_Dialogue_Campfire_Seriva_S01 | Seriva | Guarded→Open | Q_Tidegate_Arrival=1 |
| DA_Dialogue_Campfire_Seriva_S02 | Seriva | Open→Trusted | Q_Tidegate_Arrival=1 |
| DA_Dialogue_Campfire_Seriva_S03 | Seriva | Trusted→Bond | Q_Tidegate_Arrival=1 |
| DA_Dialogue_Campfire_Seriva_S04 | Seriva | Bond | Q_Tidegate_Arrival=1 |
| DA_Dialogue_Campfire_Voss_S03 | Voss | Guarded→Open | Q_IronsoundVaults_Complete=1 |
| DA_Dialogue_Campfire_Voss_S04 | Voss | Open→Trusted | Q_IronsoundVaults_Complete=1 |
| DA_Dialogue_Campfire_Voss_S05 | Voss | Trusted→Bond | Q_IronsoundVaults_Complete=1 |
| DA_Dialogue_Campfire_Voss_S06 | Voss | Bond | Q_IronsoundVaults_Complete=1 |
| DA_Dialogue_Campfire_Sylara_S01 | Sylara | Guarded→Open | Q_Dawnmere_Arrival=1 |
| DA_Dialogue_Campfire_Sylara_S02 | Sylara | Open→Trusted | Q_Dawnmere_Arrival=1 |
| DA_Dialogue_Campfire_Sylara_S03 | Sylara | Trusted→Bond | Q_Dawnmere_Arrival=1 |
| DA_Dialogue_Campfire_Sylara_S04 | Sylara | Bond | Q_Dawnmere_Arrival=1 |
| DA_Dialogue_Campfire_Cassin_S03 | Cassin | Guarded→Open | Q_Cassin_Recruited=1 |
| DA_Dialogue_Campfire_Cassin_S04 | Cassin | Open→Trusted | Q_Cassin_Recruited=1 |
| DA_Dialogue_Campfire_Cassin_S05 | Cassin | Trusted→Bond | Q_Cassin_Recruited=1 |
| DA_Dialogue_Campfire_Cassin_S06 | Cassin | Bond | Q_Cassin_Recruited=1 |
| DA_Dialogue_Campfire_Talvara_S01 | Talvara | Guarded→Open | Q_Scorchwall_Arrival=1 |
| DA_Dialogue_Campfire_Talvara_S02 | Talvara | Open→Trusted | Q_Scorchwall_Arrival=1 |
| DA_Dialogue_Campfire_Talvara_S03 | Talvara | Trusted→Bond | Q_Scorchwall_Arrival=1 |
| DA_Dialogue_Campfire_Talvara_S04 | Talvara | Bond | Q_Scorchwall_Arrival=1 |
| DA_Dialogue_Campfire_Essa_S02 | Essa | Guarded→Open | Q_Cloudfall_Arrival=1 |
| DA_Dialogue_Campfire_Essa_S03 | Essa | Open→Trusted | Q_Cloudfall_Arrival=1 |
| DA_Dialogue_Campfire_Essa_S04 | Essa | Trusted→Bond | Q_Cloudfall_Arrival=1 |
| DA_Dialogue_Campfire_Essa_S05 | Essa | Bond | Q_Cloudfall_Arrival=1 |
| DA_Dialogue_Campfire_Davan_S01 | Davan | Guarded→Open | Q_Fraterna_Arrival=1 |
| DA_Dialogue_Campfire_Davan_S02 | Davan | Open→Trusted | Q_Fraterna_Arrival=1 |
| DA_Dialogue_Campfire_Davan_S03 | Davan | Trusted→Bond | Q_Fraterna_Arrival=1 |
| DA_Dialogue_Campfire_Davan_S04 | Davan | Bond | Q_Fraterna_Arrival=1 |

**Total: 32 approval-tier campfire scenes** (8 companions × 4 tiers)

### MinApprovalTier per scene
Set `MinApprovalTier` on the `UVCampfireSceneData` asset:
- _S01/_S03 scenes (Guarded→Open trigger): `EVApprovalTier::Open`
- _S02/_S04 scenes (Open→Trusted trigger): `EVApprovalTier::Trusted`
- _S03/_S05 scenes (Trusted→Bond trigger): `EVApprovalTier::Bond`
- _S04/_S06 scenes (Bond milestone): `EVApprovalTier::Bond`

---

## Part 6: Quest Giver Dialogue Phase Wiring

### Flag-Switching Pattern

Each quest has one dialogue DataAsset (`DA_Dialogue_Quest_<QuestID>`). The root node selected at runtime depends on which flags are set. This avoids duplicating tree nodes for each dialogue phase.

**Root node selection order (VDialogueManager picks first matching node):**
1. `{QuestID}_Complete=1` → Complete/reward node
2. `{QuestID}_Started=1` → Repeat/board-reset node
3. (no flag) → Intro/offer node

**Flag naming convention:**
- Quest accepted: `{QuestID}_Started` = 1 (set on YES choice in offer node)
- Quest finished: `{QuestID}_Complete` = 1 (set by VQuestManager on ForceCompleteQuest or manual completion)
- Special decision flags: `MillerChoice` = Report/Bribe/TurnIn (set by node choice)

**In VDialogueManager:** `StartDialogue(DataAsset, ContextID)` already evaluates `RequiredFlag` on each root node in order. No additional Blueprint logic needed — just set the correct `RequiredFlag` values on each root node in the DataAsset editor.

### Complete Quest Dialogue Asset List (36 quests)
All assets root in `Content/Dialogue/Quests/`.

**Story Quests:**
| Asset | Quest ID | Root Node Count | Key Flag Set |
|-------|----------|-----------------|--------------|
| DA_Dialogue_Quest_SmokeOnTheRidge | SmokeOnTheRidge | 3 roots (Intro/Repeat/Complete) | SmokeOnTheRidge_Started, _Complete |
| DA_Dialogue_Quest_TheMissingMiller | TheMissingMiller | 3 roots | TheMissingMiller_Started, _Complete, MillerChoice |
| DA_Dialogue_Quest_IntoTheHush | IntoTheHush | 3 roots | IntoTheHush_Started, _Complete |
| DA_Dialogue_Quest_TheRoadOpens | TheRoadOpens | 3 roots | TheRoadOpens_Started, _Complete |
| DA_Dialogue_Quest_AKitNamedKeth | AKitNamedKeth | 2 roots (Keth_Started/Complete) | AKitNamedKeth_Started, _Complete |

**Side Quests:**
| Asset | Quest ID | Guild Contact City |
|-------|----------|--------------------|
| DA_Dialogue_Quest_HearthpostsDebt | HearthpostsDebt | Firstaria |
| DA_Dialogue_Quest_CoinVeilExchange | CoinVeilExchange | Traderna |
| DA_Dialogue_Quest_ShadowsInAmberCourt | ShadowsInAmberCourt | Fraterna |
| DA_Dialogue_Quest_TheBorderCold | TheBorderCold | Frostmark |
| DA_Dialogue_Quest_CrystallineTrespass | CrystallineTrespass | Iceveil |
| DA_Dialogue_Quest_GlaciersRecord | GlaciersRecord | Vethkarr |
| DA_Dialogue_Quest_WindAmbassadorsLedger | WindAmbassadorsLedger | Gusthaven |
| DA_Dialogue_Quest_WhatCurrentsCarry | WhatCurrentsCarry | Cloudfall |
| DA_Dialogue_Quest_RiverTrade | RiverTrade | Shallowfen |
| DA_Dialogue_Quest_TidalExchangeFraud | TidalExchangeFraud | Tidegate |
| DA_Dialogue_Quest_CinderRegisterSilence | CinderRegisterSilence | Scorchwall |
| DA_Dialogue_Quest_WhatBurnsBeneath | WhatBurnsBeneath | Cinderhollow |
| DA_Dialogue_Quest_ContaminatedStock | ContaminatedStock | Irongate |
| DA_Dialogue_Quest_SeventhRingSurvey | SeventhRingSurvey | Deepvein |
| DA_Dialogue_Quest_BloomwatchsBurden | BloomwatchsBurden | Dawnmere |
| DA_Dialogue_Quest_SilenceOfTheGrove | SilenceOfTheGrove | The Firstlight |
| DA_Dialogue_Quest_GrayLampsMessage | GrayLampsMessage | Duskfall |
| DA_Dialogue_Quest_UnlitMonarchsTest | UnlitMonarchsTest | Noxvael Depths |
| DA_Dialogue_Quest_PridepostsWarning | PridepostsWarning | Thornreach |
| DA_Dialogue_Quest_VoiceOfAncientTree | VoiceOfAncientTree | Maulvast |

**Black Board Quests:**
| Asset | Quest ID | Gating Flag |
|-------|----------|-------------|
| DA_Dialogue_Quest_BB_AmberCourtDeepSecret | BB_AmberCourtDeepSecret | NoxvaelDossier_Started=1 |
| DA_Dialogue_Quest_BB_CoinOfTwoMasters | BB_CoinOfTwoMasters | CoinVeilExchange_Complete=1 |
| DA_Dialogue_Quest_BB_HearthpostReckoning | BB_HearthpostReckoning | HearthpostsDebt_Complete=1 |
| DA_Dialogue_Quest_BB_RingSevenFinalSeal | BB_RingSevenFinalSeal | SeventhRingSurvey_Complete=1 |
| DA_Dialogue_Quest_BB_SunkenIntelligence | BB_SunkenIntelligence | RiverTrade_Complete=1 |
| DA_Dialogue_Quest_BB_RadiantQueensFile | BB_RadiantQueensFile | BloomwatchsBurden_Complete=1 |
| DA_Dialogue_Quest_BB_DossierDelivery | BB_DossierDelivery | GrayLampsMessage_Complete=1 |
| DA_Dialogue_Quest_BB_WindPostCoordinates | BB_WindPostCoordinates | WindAmbassadorsLedger_Complete=1 |
| DA_Dialogue_Quest_BB_PridepostConvergence | BB_PridepostConvergence | PridepostsWarning_Complete=1 |
| DA_Dialogue_Quest_BB_AshenDealExposed | BB_AshenDealExposed | CinderRegisterSilence_Complete=1 |

### VNPCInteractable Assignment
For each guild contact NPC actor in the level:
- Assign `DialogueAsset` → corresponding `DA_Dialogue_Quest_<ID>`
- The flag-switching happens automatically in `VDialogueManager::StartDialogue()`
- No additional Blueprint branching needed at the interactable level

---

## Part 7: Pair Scene Relationship Wiring

### Event Chain Overview

Pair campfire scenes trigger when `VCompanionRelationshipManager::OnRelationshipTierChanged` fires at `EVRelationshipTier::Close` or higher. This delegate was added in Phase 90A and is `BlueprintAssignable`.

**Full event chain:**
1. Any relationship-modifying event calls `UVCompanionRelationshipManager::ModifyRelationship()` or `ProcessRelationshipEvent()`
2. If tier crosses Close threshold (value ≥ 50), `OnRelationshipTierChanged` fires:
   `(FName SubjectCompanionID, FName ObjectCompanionID, EVRelationshipTier NewTier)`
3. In BP_VCampfireManager (bind in BeginPlay alongside the approval tier handler):
   - Check `NewTier >= EVRelationshipTier::Close`
   - Check both companion IDs match the scene's companion pair
   - Check `UVCampfireSystem::HasScenePlayed(SceneID)`
   - Check both companions are in active party (`UVCompanionManager::IsCompanionActive()`)
   - If all pass: `UVCampfireSystem::QueueScene(SceneID)`
4. Scene plays at next inn rest

**Important:** `OnRelationshipTierChanged` fires **per direction**. Cassin→Sylara reaching Close fires once; Sylara→Cassin reaching Close fires again. Gate the pair scene on EITHER direction reaching Close — check both: `IsAtLeastTier(IDa, IDb, Close) OR IsAtLeastTier(IDb, IDa, Close)`.

**C++ delegate signature (Phase 90A addition):**
```
OnRelationshipTierChanged (FName SubjectCompanionID, FName ObjectCompanionID, EVRelationshipTier NewTier)
Subsystem: UVCompanionRelationshipManager (UGameInstanceSubsystem)
Access: GetGameInstance()->GetSubsystem<UVCompanionRelationshipManager>()->OnRelationshipTierChanged
```

### Pair Scene Asset List (4 scenes)

| Asset Name | Companion A | Companion B | Minimum Tier | Prerequisite |
|------------|-------------|-------------|--------------|--------------|
| DA_Dialogue_Campfire_SerivaEssa_01 | Seriva | Essa | Close (≥50) | Both recruited |
| DA_Dialogue_Campfire_CassinSylara_01 | Cassin | Sylara | Close (≥50) | Both recruited |
| DA_Dialogue_Campfire_TalvaraVoss_01 | Talvara | Voss | Close (≥50) | Both recruited |
| DA_Dialogue_Campfire_DavanKeth_01 | Davan | Keth | Close (≥50) | Both recruited |

### Blueprint Pseudo-Code (BP_VCampfireManager)

```
// In BeginPlay:
RelMgr = GetGameInstance()->GetSubsystem(UVCompanionRelationshipManager)
RelMgr.OnRelationshipTierChanged.AddDynamic(this, HandleRelTierChanged)

// Handler:
function HandleRelTierChanged(SubjectID, ObjectID, NewTier):
    if NewTier < EVRelationshipTier::Close: return
    
    for each PairScene in PairScenes:
        IDa = PairScene.CompanionA
        IDb = PairScene.CompanionB
        // Check if this event involves this pair (either direction)
        if not ((SubjectID == IDa and ObjectID == IDb) or
                (SubjectID == IDb and ObjectID == IDa)): continue
        // Prevent double-queue: check both directions of the pair
        if not (RelMgr.IsAtLeastTier(IDa, IDb, Close) or
                RelMgr.IsAtLeastTier(IDb, IDa, Close)): continue
        if CampfireSys.HasScenePlayed(PairScene.SceneID): continue
        if not CompMgr.IsCompanionActive(IDa): continue
        if not CompMgr.IsCompanionActive(IDb): continue
        CampfireSys.QueueScene(PairScene.SceneID)
        break  // one trigger per event is sufficient
```

---

## Part 8 — Phase 98 Blueprint Events (Dungeon Lock Gate)

### OnDungeonZoneLocked — Locked Dungeon Door Response

**What fires it:** `AVDungeonZone::OnZoneBoundaryOverlap()` — when a player enters a VDungeonZone
trigger volume and `bIsLocked == true` AND `VQuestManager::GetFlag(LockFlagID) == 0`.

**Pattern:** BlueprintImplementableEvent (not a delegate). Override this in the Blueprint
subclass of your VDungeonZone Actor (or a child Blueprint of BP_VDungeonZone).

**Signature:**
```cpp
void OnDungeonZoneLocked(FName InZoneName, FName InLockFlagID)
```

**What Blueprint should do:**
- Play a door-rattle or sealed-gate animation on the dungeon entrance mesh
- Show a brief UI prompt explaining the unlock condition (read `InLockFlagID` to look
  up the relevant quest via `VQuestManager::GetQuestByID`)
- Optionally: play a short VO hint ("The gate won't budge…")

**Important notes:**
- `OnDungeonZoneEntered` does NOT fire when the zone is locked — the gate blocks entry
  entirely; both events are mutually exclusive for a given overlap
- Once the lock flag is set (quest completed), the overlap fires normally and
  `OnDungeonZoneEntered` broadcasts instead
- `bIsLocked` and `LockFlagID` are both `EditAnywhere` UPROPERTYs — set them per
  dungeon zone instance in the Details panel of each placed VDungeonZone actor

---

## Updated Summary — Total Asset Count (Phase 90)

| Category | Count |
|----------|-------|
| Widget Blueprints (WBP_*) | ~40 |
| VoiceLineRegistry entries | 87 |
| Item DataAssets | 35 |
| Weapon DataAssets | 69 |
| Enemy DataAssets | 38 |
| Boss Display DataAssets | 24 |
| NPC DataAssets | 30 |
| Quest DataAssets | 36 |
| Quest Dialogue DataAssets | 36 |
| Zone DataAssets | 36 |
| Skill DataAssets | 153 |
| Boss Dialogue DataAssets | 1 (Voryn) + future bosses |
| Ambient Dialogue Banks | 27 (Phase 90B added 3 Maren banks) |
| Approval-tier Campfire Dialogue DataAssets | 37 (5 Phase 89 + 32 Phase 90C) |
| Pair Campfire Dialogue DataAssets | 4 |
| Companion Recruitment Dialogue DataAssets | 5 |
| Regional Music DataAssets | 9+ |
| **Total** | **~667** |
