# Valdruun ArtSource Pipeline

This directory is the source-art operating room for Val'Ruun.

Unreal runtime assets live in:

`Valdruun/Content/`

Editable art source files live here:

`ArtSource/`

## Core Rule

Every production asset should have three layers:

1. Source file
   - layered/editable work
   - examples: `.kra`, `.psd`, `.blend`, `.aseprite`, `.spine`, `.svg`
   - stored in `ArtSource/`

2. Export file
   - flattened/import-ready work
   - examples: `.png`, `.fbx`, `.wav`, `.json`, `.atlas`
   - stored in `ArtSource/10_Exports_To_Unreal/`

3. Unreal asset
   - imported runtime `.uasset`
   - stored in `Valdruun/Content/`

Do not use Unreal `Content/` as a raw sketchbook. That creates asset chaos, binary churn, and source-control noise.

## Visual Target

Val'Ruun is HD-2D:

- 2D hand-drawn/pixel characters and creatures
- 3D hand-painted environments
- isometric 3/4 camera
- dynamic lighting, fog, VFX, depth of field, and post-process
- strong kingdom-specific lighting identity
- Shadow Protagonist as a visual void before character creation

Primary reference document:

`docs/game-bible/valdruun_art_direction.md`

## Directory Map

### `00_Admin/`

Operational files:

- asset indexes
- export logs
- vendor licenses
- naming references

### `01_StyleBible/`

Approved look references:

- moodboards
- palettes
- lighting keys
- material references
- UI references
- HD-2D screenshots/captures

### `02_VisualLab/`

The testing ground.

Use this before production-scale asset creation.

Contains:

- test sprites
- test environments
- test materials
- test lighting
- test VFX
- review captures
- notes

The Visual Lab must prove that the art direction works before we mass-produce assets.

### `03_Characters/`

Source art for:

- protagonist
- companions
- NPCs
- enemies
- bosses
- portraits
- sprite sheets
- Spine rigs
- animation templates

### `04_Environments/`

Source art for 3D hand-painted environments.

Kingdom folders:

- Selmyra
- Rimvael
- Aethori
- Maren_Surface
- Maren_Deep
- Embral
- Durmghal
- Lumaveth
- Noxvael
- Ferakhul

Shared materials/props/foliage go in `04_Environments/Shared/`.

### `05_Props/`

Source art for:

- interactables
- loot
- crafting materials
- weapons
- armor
- accessories
- waystones
- ley-line objects
- Null Anchors

### `06_UI/`

Source art for:

- HUD
- menus
- dialogue UI
- icons
- fonts
- prompt icons
- frames/panels

### `07_VFX/`

Source references/exports for:

- elemental effects
- Nullrift stages
- combat effects
- weather effects
- ambient effects

### `08_Cinematics/`

Source art for:

- in-engine storyboard/shot planning
- illustrated panels
- chapter/loading screens

### `09_Animation/`

Animation timing, templates, and QA references:

- shared timings
- character templates
- enemy templates
- combat actions
- exploration loops
- emotes
- Spine exports

### `10_Exports_To_Unreal/`

Clean import-ready files only.

If a file is not ready to import, it does not belong here.

### `99_Archive/`

Deprecated, superseded, or experimental files.

Archive instead of deleting when there is creative uncertainty.

## Naming Pattern

Use:

`<AssetType>_<Domain>_<Subject>_<Descriptor>_<Variant>_<Version>`

Examples:

- `SPR_CHR_Protagonist_Shadow_Idle_v001.aseprite`
- `POR_CHR_SerivaThal_Neutral_v001.psd`
- `BLEND_ENV_Selmyra_FirstariaRoad_Kit_v001.blend`
- `T_ENV_Embral_BasaltWall_Handpaint_v003.png`
- `VFX_Nullrift_Stage02_SilverMotes_v002.png`
- `UI_Icon_Element_Null_v001.svg`

Use ASCII-safe names in filenames. Lore names can keep apostrophes/accents in docs, not in asset filenames.

## Approval States

Use these states in folders, filenames, or tracking notes:

- `WIP`
- `Review`
- `Approved`
- `NeedsRevision`
- `Deprecated`

Only approved exports go to:

`ArtSource/10_Exports_To_Unreal/_ReadyForImport/`

## Sprite Technical Targets

Overworld:

- source: 32 x 48 px at 1x
- display target: 3x, roughly 96 x 144 px

Battle:

- source: 48 x 64 px at 1x
- display target: 3x, roughly 144 x 192 px

Portraits:

- 512 x 512 painted
- not pixel art

Initial animation budgets:

- idle: 4 frames
- walk: 6 frames per direction
- run: 8 frames
- basic attack: 6 frames
- skill cast: 10-14 frames
- burst entry: 12 frames
- hit: 4 frames
- knockdown: 8 frames
- victory: 6 frames
- defeat: 8 frames

These are targets, not prison bars. The Visual Lab decides what survives contact with the engine.

## Environment Targets

- 3D, real depth, real occlusion
- hand-painted/painterly textures
- low-to-mid complexity geometry
- readable from 55-degree isometric camera
- no photoreal texture noise competing with sprites
- kingdom identity visible through lighting and color temperature

## Export Checklist

Before exporting to Unreal:

- correct dimensions
- correct filename
- transparent background for sprites/icons
- no hidden junk layers
- palette checked against style reference
- pivot/feet position documented for sprites
- version incremented
- export copied to `10_Exports_To_Unreal/`
- review capture saved if visual style changed

## Current First Goal

Do not begin with all kingdoms or all characters.

Begin with:

`Visual Lab Slice 001`

Minimum proof:

- Shadow Protagonist placeholder
- one full-color character placeholder
- one small enemy/creature placeholder
- one Selmyra-style ground/wall/prop diorama
- one Rimvael-style cold lighting tile
- Nullrift Stage 1-4 post-process/material test
- combat readability mock
- one UI overlay capture

If this passes, Valdruun has a production artery.
If this fails, we isolate the pipeline failure before wasting months.
