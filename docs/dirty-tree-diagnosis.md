# Valdruun Dirty Tree Diagnosis

Generated: local Hermes scan on CachyOS.

Purpose: classify the current working tree before new Valdruun work. This is a diagnosis file, not a cleanup commit.

## Current Status

Repo:

`/home/brenden/Documents/ValdruunTheWakingContinent/valdruun`

Observed state before this pipeline work:

- Branch: `main`
- HEAD: `7ec88e8ee3aa2b1736ab01e67ce41653ce8e3e02`
- Last commit: `chore: add development gap readiness checks`
- Dirty tree: many tracked modifications plus untracked Python cache.

After this pipeline setup, new intended files/directories are also present:

- `tools/launch_editor.sh`
- `tools/build_editor.sh`
- `tools/run_readiness.sh`
- `ArtSource/`
- `Valdruun/Content/VisualLab/`
- `docs/dirty-tree-diagnosis.md`
- `docs/hd2d-visual-lab.md`

Build validation also exposed and fixed several compile blockers in existing source:

- `Valdruun/Source/VGame/NPC/VShopkeeperComponent.h`
  - Added `meta = (AllowPrivateAccess = "true")` for private BlueprintReadOnly shop arrays.
- `Valdruun/Source/VGame/Companions/VCompanionAbilityData.h`
  - Added `Companions/VCompanionData.h` include for `EVApprovalTier`.
- `Valdruun/Source/VGame/World/VQuestWaypointActor.h`
  - Renamed the actor-local proximity delegate type to avoid collision with the subsystem delegate.
- `Valdruun/Source/VGame/Combat/VBattleManager.cpp`
  - Updated status-effect query to current `UVStatusEffectManager::HasEffect()` API.
- `Valdruun/Source/VGame/Combat/VWeatherCombatModifier.cpp`
  - Updated status-effect apply/remove/query calls to current `ApplyEffect()`, `RemoveEffect()`, and `HasEffect()` APIs.
- `Valdruun/Source/VGame/World/VCampRestSystem.cpp`
  - Updated ambush property from old `AmbushChance` to current `BaseAmbushChance`.

Verified after those fixes:

- `./tools/build_editor.sh Development` succeeded.
- `./tools/run_readiness.sh all` completed with 43 findings: 21 warnings, 22 info, no readiness errors.

Do not use `git add .` in this repo. Stage exact paths only.

## Source Changes Worth Keeping / Reviewing

These are real C++ source edits under the compiled Unreal module path:

`Valdruun/Source/VGame/`

They look intentional and should be preserved until build/UHT validation proves otherwise.

### `Valdruun/Source/VGame/Companions/VBanterManager.cpp`

Diagnosis:

- Fixes `IsInCombat()` so it gets `UVGameFlowManager` from `UGameInstanceSubsystem` instead of incorrectly casting `GameMode` to `UVGameFlowManager`.

Recommendation:

- Keep for review/build validation.
- This looks like a real correctness fix.

### `Valdruun/Source/VGame/Core/VObjectPoolSystem.cpp`

Diagnosis:

- Changes `Pool->Pop(false)` to `Pool->Pop(EAllowShrinking::No)`.

Recommendation:

- Keep for review/build validation.
- This looks like UE API modernization/compatibility work.

### `Valdruun/Source/VGame/Items/VEnchantmentSystem.cpp`
### `Valdruun/Source/VGame/Items/VEnchantmentSystem.h`

Diagnosis:

Adds or changes:

- `EVEnchantFailReason::InsufficientGold`
- `GetAllRegisteredEnchantments()`
- manual `AddReferencedObjects()` GC reporting for nested `TMap<FName, TArray<TObjectPtr<UVEnchantmentData>>>`
- `UPROPERTY()` on `EnchantmentRegistry`

Recommendation:

- Keep for review/build validation.
- This looks like real enchantment UI/data/GC safety work.

Validation note:

- UHT/build should verify whether the `AddReferencedObjects` implementation compiles cleanly for this subsystem class.

### `Valdruun/Source/VGame/Save/VSaveManager.cpp`
### `Valdruun/Source/VGame/Save/VSaveManager.h`

Diagnosis:

Adds or changes:

- Replaces playtime lambda timer with `CreateUObject()` + `TickPlaytime()`.
- Adds cached Sound Test and Post-Game Stats save data methods and fields.
- Saves/restores those caches through `CollectSaveData()` and `DistributeLoadedData()`.

Recommendation:

- Keep for review/build validation.
- This looks like intentional save-system integration and safer timer binding.

Validation note:

- Verify with UHT/build because added `BlueprintCallable` methods appear in the private section. C++ allows private methods, but Blueprint exposure/access may need review.

### `Valdruun/Source/VGame/UI/VEnchantmentWidget.cpp`

Diagnosis:

Adds or changes:

- explicit insufficient-gold failure handling
- safer order: apply enchantment before spending gold
- available enchantments populated from new registry query

Recommendation:

- Keep for review/build validation.
- This removes a known empty/fallback behavior in the enchantment UI.

### `Valdruun/Source/VGame/UI/VSkillPreviewWidget.cpp`
### `Valdruun/Source/VGame/UI/VSkillPreviewWidget.h`

Diagnosis:

Adds or changes:

- cached battle manager from `TWeakObjectPtr` to `TObjectPtr`
- validity checks use `IsValid()`
- destruct resets pointer to `nullptr`

Recommendation:

- Keep for review/build validation.
- This appears consistent with a GameInstanceSubsystem lifetime assumption.

## Generated / Build Files To Revert Or Stop Tracking Later

These are generated Unreal build outputs and should generally not be committed as new work.

Currently dirty generated categories observed:

- `Valdruun/Binaries/Linux/`
- `Valdruun/Intermediate/`
- `Valdruun/Plugins/SpinePlugin/Intermediate/`

Examples observed:

- `Valdruun/Binaries/Linux/UnrealEditor.modules`
- `Valdruun/Binaries/Linux/ValdruunEditor.target`
- `Valdruun/Binaries/Linux/libUnrealEditor-VGame.debug`
- `Valdruun/Binaries/Linux/libUnrealEditor-VGame.so`
- `Valdruun/Binaries/Linux/libUnrealEditor-VGame.sym`
- `Valdruun/Intermediate/Build/BuildRules/ValdruunModuleRulesManifest.json`
- `Valdruun/Intermediate/Build/Linux/ValdruunEditor/Development/ValdruunEditor.uhtmanifest`
- `Valdruun/Intermediate/CachedAssetRegistry_0.bin`
- `Valdruun/Plugins/SpinePlugin/Intermediate/Build/Linux/UnrealEditor/Inc/SpinePlugin/UHT/Timestamp`

Recommendation:

- Revert these from the working tree before committing real source/pipeline work.
- Later, consider a separate repository hygiene commit to remove generated artifacts from tracking if project policy allows.

Safe revert command for generated files only:

```bash
cd /home/brenden/Documents/ValdruunTheWakingContinent/valdruun

git restore -- \
  Valdruun/Binaries/Linux \
  Valdruun/Intermediate \
  Valdruun/Plugins/SpinePlugin/Intermediate
```

## Tool / Config Changes

### `.gitignore`

Observed change:

- Adds ignore notes for `.claude/graph.json`, `.claude/graph-index.json`, and `.claude/code-map.md`.

Recommendation:

- Keep only if the explanatory ignore notes are wanted.
- Revert if you want the next commit limited to Valdruun pipeline files.

### `.serena/project.yml`

Diagnosis:

- Large Serena tool config/template change.

Recommendation:

- Likely revert unless this was intentionally updated.

Safe revert command:

```bash
git restore -- .serena/project.yml
```

## Content Asset Changes Needing User Intent

There are many modified `.uasset` files under:

`Valdruun/Content/CraftResourcesIcons/Textures/`

And these UI placeholder material assets:

- `Valdruun/Content/UI/Materials/ListenerNoShadow_Placeholder.uasset`
- `Valdruun/Content/UI/Materials/Listener_Placeholder.uasset`
- `Valdruun/Content/UI/Materials/Speaker_Placeholer.uasset`

Diagnosis:

- These could be intentional editor reimports/material edits.
- They could also be accidental Unreal resaves or format-version churn.
- They are binary assets; do not blindly revert unless the intent is known.

Recommendation:

- Do not commit them with source/scripts/docs unless they are deliberately part of the same work.
- If accidental, restore them separately:

```bash
git restore -- \
  Valdruun/Content/CraftResourcesIcons/Textures \
  Valdruun/Content/UI/Materials/ListenerNoShadow_Placeholder.uasset \
  Valdruun/Content/UI/Materials/Listener_Placeholder.uasset \
  Valdruun/Content/UI/Materials/Speaker_Placeholer.uasset
```

## Untracked Python Cache

Observed:

`tools/__pycache__/`

Diagnosis:

- Generated Python bytecode.
- Safe to remove.

Safe cleanup:

```bash
rm -rf -- tools/__pycache__
```

## Safe Staging Strategy

When committing this pipeline setup later, stage only intended paths:

```bash
git add \
  tools/launch_editor.sh \
  tools/build_editor.sh \
  tools/run_readiness.sh \
  docs/dirty-tree-diagnosis.md \
  docs/hd2d-visual-lab.md \
  ArtSource \
  Valdruun/Content/VisualLab
```

Do not stage:

- `Valdruun/Binaries/`
- `Valdruun/Intermediate/`
- `Valdruun/Plugins/*/Intermediate/`
- unrelated `.uasset` resaves
- `.serena/project.yml` unless intentionally updated
- unrelated C++ fixes unless this commit is specifically about them

## Recommended Order Before New Feature Work

1. Backup current dirty state if nervous:

```bash
git diff --binary > ../valdruun-dirty-tree-backup.patch
git status --short > ../valdruun-dirty-tree-status.txt
```

2. Revert generated build files.
3. Remove `tools/__pycache__/`.
4. Decide whether `.serena/project.yml` is intentional.
5. Decide whether content asset changes are intentional.
6. Build the editor target.
7. Run readiness checks.
8. Only then proceed into Visual Lab map work.
