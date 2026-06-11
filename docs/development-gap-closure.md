# Val'Ruun Development Gap Closure Checklist

This document turns the structural review findings into actionable, engine-facing work. It is intentionally focused on proving existing systems work together instead of adding more backend systems.

## Goal

Build confidence that Val'Ruun is playable end-to-end by validating one complete Firstaria prototype loop:

1. Start PIE in a real map.
2. Move the protagonist.
3. Trigger one encounter.
4. Show the combat HUD and turn order.
5. Select a skill and show pre-confirm preview.
6. Resolve damage, shield break, stagger, hit feedback, and combat log.
7. Win combat and receive XP, gold, and loot.
8. Save after victory.
9. Reload and verify persistent state.

## Phase 114 Recommendation — Firstaria Vertical Slice Readiness

Do this before adding new major systems.

### Required map/content

| Area | Required asset or setup | Validation |
| --- | --- | --- |
| Map | Firstaria test/prototype map | PIE starts without fatal load errors |
| Player | Protagonist Blueprint using AVProtagonist | Can move and interact |
| Encounter | One UVEncounterData asset for Firstaria | Encounter starts from trigger or debug call |
| Enemy | One UVEnemyData + enemy Blueprint | Enemy appears, has HP/shields, can act |
| Skills | At least one protagonist skill DataAsset | Skill appears in menu and resolves damage |
| Rewards | Loot/XP/gold configured | Victory reward screen shows nonzero expected values |
| Save | One manual slot or autosave trigger | Reload preserves post-combat state |

### Required runtime flow

| Step | Expected result | Blocking if missing? |
| --- | --- | --- |
| PIE start | No fatal warnings for missing GameInstance/DataRegistry | Yes |
| DataRegistry initialized | ValidateRegistry-style checks pass or show actionable warnings | Yes |
| Combat begins | VBattleManager enters active battle state | Yes |
| Combat UI appears | HUD, turn order, skill menu, target info visible | Yes |
| Skill preview appears | Projected damage/shield/status panel updates before confirm | Yes |
| Action resolves | Damage, hit feedback, HP bar, combat log update | Yes |
| Break/Stagger works | Enemy shield layer decreases; stagger can trigger | Yes |
| Enemy turn works | Enemy either uses legacy action or ExecuteAISkill path | Yes |
| Victory resolves | XP/gold/loot awarded once | Yes |
| Save/load works | Inventory/gold/XP/quest/zone state survives reload | Yes |

## Blueprint Wiring Matrix

Use this as the minimum matrix for the first playable slice. Add rows as more screens enter the prototype.

| System | C++ class | Expected Blueprint | Required binding/implementation | Test |
| --- | --- | --- | --- | --- |
| HUD root | AVHUD / UVHUD | BP_VHUD or WBP_HUD host | Creates combat widgets and listens to battle delegates | Start combat; all major widgets appear |
| Turn order | UVTurnOrderWidget | WBP_TurnOrder | On turn queue/intent updates | Queue updates after each turn |
| Skill preview | UVSkillPreviewWidget | WBP_SkillPreview | OnPreviewRefreshed, OnPreviewHidden | Hover/select skill shows and hides preview |
| Enemy HP | UVEnemyHPBarWidget | WBP_EnemyHPBar | HP/shield/stagger BIEs | Damage enemy; bar updates |
| Boss HP | UVBossHPBarWidget | WBP_BossHPBar | Boss HP/phase/shield BIEs | Boss encounter only; hidden otherwise |
| Combat log | UVCombatLogWidget | WBP_CombatLog | Adds FVLogEntry rows | Damage/status/victory entries appear |
| Damage numbers | Damage number widget/pool | WBP_DamageNumber | Spawn/update from OnDamageDealt | Numbers appear at target |
| Skill menu | UVInCombatSkillMenuWidget | WBP_InCombatSkillMenu | Select target/skill and call preview system | Can confirm one skill |
| Dialogue | UVDialogueWidget | WBP_Dialogue | Node display and choice BIEs | Talk to one NPC or scripted trigger |
| Subtitles | UVSubtitleWidget | WBP_Subtitle | Voice/subtitle delegates | Ambient/boss line shows subtitle |
| Banter | UVBanterWidget | WBP_Banter | OnBanterLineReady path | Optional in slice; no crash if absent |
| Quest tracker | UVQuestTrackerWidget | WBP_QuestTracker | Track active quest objective | Objective text appears |
| Quest waypoint | UVQuestWaypointWidget | WBP_QuestWaypoint | Arrow/cross-zone mode BIEs | Tracks test objective |
| Save/load | UVSaveLoadWidget | WBP_SaveLoad | Slot display/select actions | Manual save/load works |
| Game over | Game over widget | WBP_GameOver | Defeat path display | Party wipe opens screen |
| Combat speed | UVCombatSpeedWidget | WBP_CombatSpeed | CycleSpeed button | 1x/2x/3x changes timer pacing |

## DataRegistry and static data validation

The repository now includes a lightweight text-only checker:

```bash
python3 tools/valdruun_readiness_check.py static-data
```

This does not replace Unreal/editor validation. It checks what can be safely checked without loading `.uasset` files:

- duplicate static FName values
- ID namespace count vs definition namespace count
- drift between VDataRegistry expected counts and static headers
- obvious stale count constants
- known risky mismatch: weapon registry comments/IDs vs DisplayName lookup

Editor-side validation still needs to confirm:

- BP_DataRegistry has all DataAsset arrays populated
- no null entries in registry arrays
- DataAsset fields match static C++ reference values
- skills, enemies, encounters, zones, quests, and audio references resolve

## Save/Load Coverage Matrix

| Save area | Runtime source | Save target | Slice test |
| --- | --- | --- | --- |
| Protagonist stats | AVProtagonist / FVCharacterStats | FVProtagonistSaveData | Gain XP, save, reload |
| Shadow state | AVProtagonist::bIsShadow | FVProtagonistSaveData | Toggle/create character, reload |
| Inventory | UVInventoryComponent | FVProtagonistSaveData | Gain item, reload |
| Gold/currency | UVCurrencyManager / inventory economy path | Save manager currency fields | Gain gold, reload |
| Hotbar | UVHotbarComponent | FVProtagonistSaveData | Assign item, reload |
| Equipment | UVEquipmentComponent | FVProtagonistSaveData | Equip weapon/armor, reload |
| Enchantments | UVEnchantmentSystem | Save data via VSaveManager | Apply enchantment, reload |
| Quest flags | UVQuestManager | Decision flags | Set objective flag, reload |
| Current zone | UVZoneManager | FVWorldSaveData | Change zone, reload |
| Map reveal | UVMapRevealManager | FVWorldSaveData | Reveal region, reload |
| Weather | UVWeatherSystem | FVWorldSaveData | Change weather, reload |
| Boss/post-boss state | VPostBossWorldState / VBossArenaSystem | FVWorldSaveData | Defeat boss later, reload |
| Companions | AVCompanion / managers | Companion save blocks | Approval/relation change, reload |
| Achievements | UVAchievementManager | UVValdruunSaveGame | Unlock achievement, reload |

## TODO/Stub Audit Policy

Run:

```bash
python3 tools/valdruun_readiness_check.py todo
```

Policy:

- `ACTIONABLE_GAP`: open work in executable code; should block final vertical-slice signoff.
- `DOC_STALE_OR_HISTORICAL`: old phase notes, resolved breadcrumbs, or comments that should be reworded later.
- `EXTERNAL_DEPENDENCY`: platform SDK, OnlineSubsystem, Niagara, or other optional module work.
- `BP_OR_DATA_HOOKUP`: work intentionally completed in Blueprint/DataAsset/editor setup.
- `FUTURE_FEATURE`: known future expansion not required for the slice.

Going forward, reserve `TODO`, `FIXME`, and `STUB` for open work only. Use `PHASE_NOTE`, `RESOLVED`, `PLATFORM_TODO`, `BP_HOOKUP`, or `DATA_HOOKUP` for non-blocking notes.

## Dirty Tree Rule

Before starting each phase:

```bash
git status --short
```

If generated files under Binaries/ or Intermediate/ are modified, separate them from source changes before committing. Do not mix generated Unreal artifacts, Marketplace asset imports, and source-code fixes in the same commit unless that is explicitly intentional.

## Non-UE readiness commands

These commands are safe to run without opening Unreal:

```bash
python3 tools/valdruun_readiness_check.py all
python3 tools/valdruun_readiness_check.py todo --all
python3 tools/valdruun_readiness_check.py static-data
python3 tools/valdruun_readiness_check.py blueprint-surface
```

The final proof still requires Unreal Editor / PIE because these scripts cannot inspect Blueprint default arrays or actual `.uasset` property values.
