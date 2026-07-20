# Valdruun HD-2D Visual Lab Spec

Purpose: define the smallest Unreal visual proof required before continuing full Firstaria production.

This spec exists because Valdruun's hardest current risk is not C++ architecture. It is whether Brenden can create, import, animate, light, and iterate the actual HD-2D asset pipeline on CachyOS without the process becoming a resource leak.

## Goal

Build a controlled Unreal test scene that answers one question:

Can Valdruun's 2D hand-drawn characters and creatures live convincingly inside 3D hand-painted environments with Octopath-like lighting, camera, VFX, and UI?

If yes, proceed with Unreal and Firstaria.

If no, isolate why before expanding production.

## Intended Unreal Content Location

Use first-party Valdruun paths, not marketplace pack roots:

`Valdruun/Content/VisualLab/`

Suggested runtime/import structure:

- `Maps/`
- `Characters/`
- `Environments/`
- `Materials/`
- `Lighting/`
- `VFX/`
- `UI/`
- `Cameras/`
- `Blueprints/`
- `Captures/`

Suggested first map name:

`LVL_VisualLab_HD2D`

## Source Art Location

Source files go outside Unreal Content:

`ArtSource/02_VisualLab/`

Use:

- `TestSprites/`
- `TestEnvironments/`
- `TestMaterials/`
- `TestVFX/`
- `TestLighting/`
- `Captures/Review/`
- `Captures/Approved/`
- `Notes/`

## Camera Baseline

Initial target from the art direction:

- View: 3/4 isometric
- Camera angle: 55 degrees from horizontal
- FOV: 60 degrees
- Camera lag: 0.15 seconds target
- Depth of field: moderate
- Focus: active character plane
- Foreground: slight blur only, never smear the active actor

Pass condition:

The player can immediately read character position, pathing, target, and foreground/background depth.

Fail condition:

The camera makes walking, targeting, or sprite readability ambiguous.

## Sprite / Character Test

Minimum test actors:

1. Shadow Protagonist placeholder
2. Full-color protagonist or companion placeholder
3. NPC placeholder
4. Small enemy placeholder
5. Large enemy/boss-scale placeholder

Overworld target:

- 32 x 48 px source at 1x
- displayed around 96 x 144 px

Battle target:

- 48 x 64 px source at 1x
- displayed around 144 x 192 px

Required animation samples:

- idle
- walk
- basic attack
- hit reaction

Pass condition:

Sprites are crisp, grounded, readable, and intentional against both bright and dark 3D backgrounds.

Fail condition:

Sprites look pasted on, blurry, incorrectly filtered, too dark, too bright, or visually disconnected from the environment.

## Shadow Protagonist Test

Required features:

- silhouette body around `#0A0C14`
- roughly 15 percent transparent edge treatment
- additive glowing white eye-lights
- dark motes from silhouette edge
- no standard environment shadow
- transformation cross-fade test to full-color sprite over 12 frames / 0.4 seconds

Pass condition:

The Shadow Protagonist reads as an intentional void-character, not a missing texture or broken material.

Fail condition:

The Shadow reads like a black placeholder, an invisible actor, or a bug.

## Environment Test

Minimum scene:

- one small Selmyra-style ground tile
- one vertical wall/building element
- one tree/foreground occluder
- one prop
- one walkable path strip
- one background element

Material direction:

- hand-painted/painterly albedo
- simple readable large shapes
- restrained normal maps
- no photoreal marketplace noise
- no excessive detail behind sprites

Pass condition:

The environment has real 3D depth but still feels like a painterly stage for 2D actors.

Fail condition:

The environment looks like unmodified marketplace assets or photoreal clutter behind stylized sprites.

## Lighting Test

Create at least three lighting tiles first:

1. Selmyra
   - warm afternoon
   - about 4800K
   - grounded, welcoming, readable

2. Rimvael
   - cold blue-white
   - about 8000K
   - icy, carved, high contrast

3. Noxvael or Embral
   - dark stress test
   - proves sprite/UI readability in hostile lighting

Later expand to all kingdoms:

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

Pass condition:

A screenshot of each tile is identifiable by lighting/color alone.

Fail condition:

All kingdoms look like generic Unreal lighting presets.

## Material Test

Test both sprite material approaches:

1. Unlit sprite material with environment tint
2. Lit/stylized-lit sprite material

Compare against:

- warm light
- cold light
- dark background
- bright background
- fog/post-process
- Nullrift desaturation

Pass condition:

One material approach clearly preserves sprite clarity and integrates with the scene.

Fail condition:

Lighting destroys sprite readability or makes characters feel detached.

Initial recommendation:

Start with unlit sprites plus controlled fake tint/contact shadow. Only move to physically/stylized lit sprites if they improve the look.

## Nullrift Test

Create four test states:

- Stage 1: minimal corruption, about 20 percent desaturation
- Stage 2: moderate corruption, about 50 percent desaturation, silver-white veins/motes
- Stage 3: heavy corruption, near-total desaturation, cracking, grey sky shift
- Stage 4: The Hush, total desaturation, no environmental motion, only silver-white veins and Shadow eye-lights remain strong

Pass condition:

The Nullrift reads as supernatural absence/corruption, not generic grey fog.

Fail condition:

Nullrift looks like ordinary poison, darkness, or a post-process accident.

## Combat Readability Test

Minimum combat stage:

- one party actor
- one enemy actor
- party row markers
- enemy target marker
- damage number mock
- Null Shield icon mock
- hit flash material test
- Stagger flash test
- one attack VFX
- minimal combat HUD overlay

Pass condition:

Within one second, the player can identify:

- active actor
- target
- row/position
- damage result
- shield state
- stagger/break feedback

Fail condition:

VFX, UI, camera, or background obscures the important combat information.

## UI Overlay Test

Test the existing stone-and-light palette:

- panel slate: `#0E1A2E`
- gold accent: `#C4960A`
- primary text: `#E8E4D8`
- secondary text: `#9A9080`
- danger red: `#C83A1A`
- Nullrift indicator: `#E0DEDE`
- Shadow body: `#0A0C14`

Required overlays:

- minimal combat HUD
- HP/MP bars
- Null Shield icons
- dialogue panel with portrait placeholder
- button prompt row

Pass condition:

UI stays readable over bright, cold, and dark scenes.

Fail condition:

Text, icons, or health bars become hard to read over any test lighting tile.

## Export / Import Path

Initial source-to-engine artery:

1. Create/edit source art in `ArtSource/`.
2. Export import-ready files to `ArtSource/10_Exports_To_Unreal/_ReadyForImport/`.
3. Import into `Valdruun/Content/VisualLab/`.
4. Create or update material/Blueprint in VisualLab folders.
5. Capture screenshots to `ArtSource/02_VisualLab/Captures/Review/`.
6. Promote successful captures to `ArtSource/02_VisualLab/Captures/Approved/`.

No unfinished experiment should go straight into production `Content/Valdruun/Characters` or `Content/Valdruun/Maps` paths.

## Initial Unreal Naming

Use these names for the first lab assets:

- `LVL_VisualLab_HD2D`
- `BP_LAB_CameraRig_HD2D`
- `BP_LAB_SpriteReadabilityStand`
- `BP_LAB_ShadowProtagonist`
- `BP_LAB_KingdomLightingTile`
- `BP_LAB_NullriftStageSwitcher`
- `WBP_LAB_ReadabilityOverlay`
- `M_CHR_ShadowSilhouette`
- `MI_CHR_Protagonist_Shadow`
- `M_CHR_Sprite_UnlitTinted`
- `M_CHR_Sprite_StylizedLit`
- `NS_VFX_ShadowMotes`
- `NS_VFX_Nullrift_SilverMotes`
- `PP_VFX_Nullrift_Stage01`
- `PP_VFX_Nullrift_Stage02`
- `PP_VFX_Nullrift_Stage03`
- `PP_VFX_Nullrift_Stage04_TheHush`

## Overall Pass Criteria

The Visual Lab passes only if all are true:

1. The scene immediately reads as intentional HD-2D.
2. 2D actors and 3D environments feel like one art direction.
3. The Shadow Protagonist is readable and compelling.
4. At least three lighting tiles are distinguishable without labels.
5. Nullrift stages are readable in still screenshots.
6. Combat state is readable within one second.
7. UI stays readable over bright, cold, and dark scenes.
8. The asset export/import process is repeatable without confusion.

## Overall Fail Criteria

The Visual Lab fails if any are true:

- sprite filtering blurs the art
- characters disappear into lighting
- sprites look pasted over 3D backgrounds
- environment looks like unmodified marketplace content
- Shadow Protagonist reads like a bug
- Nullrift reads like generic grey fog
- UI text becomes hard to read
- VFX obscures combat information
- import/export steps are too confusing to repeat

## Decision Rule

If the lab passes:

Continue Unreal and build the Firstaria vertical slice.

If the lab fails because of Unreal 2D/animation workflow:

Prototype the same Visual Lab in Unity before writing more backend systems.

If the lab fails because asset creation is too slow regardless of engine:

Downscope art production before changing engines.

## Current Next Action

The next real editor task is to create `LVL_VisualLab_HD2D` in Unreal and build the first camera/sprite/material test bay.

This requires opening the Unreal Editor. The scripts now exist for that operation:

- `tools/launch_editor.sh`
- `tools/build_editor.sh`
- `tools/run_readiness.sh`
