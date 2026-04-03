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

