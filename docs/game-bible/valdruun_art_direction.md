# Val'Ruun: The Waking Continent
## Art Direction Document v1.0

---

## 1. Recommended Visual Style: HD-2D

### Definition
HD-2D combines hand-crafted pixel art character sprites with fully three-dimensional environments rendered in real-time. The technique was pioneered commercially by Square Enix in Octopath Traveler (2018) and Triangle Strategy (2022). Characters exist as 2D pixel sprites; the world around them has genuine depth, dynamic lighting, and real-time atmospheric effects.

### Why HD-2D for Val'Ruun

The Shadow Protagonist — the nameless silhouette figure who exists before character creation — is the single most compelling reason to choose HD-2D. A flat 2D silhouette sprite in a fully three-dimensional, dynamically lit world creates a visual disconnection that reads immediately as intentional and meaningful. When the character resolves into their full form at the moment of creation, the transition from 2D shadow to fully realized pixel sprite, still within the 3D world, carries enormous visual weight.

Additional reasons:
- Nullrift corruption benefits from 3D rendering: ley line distortion, environmental darkening, and root-level corruption can be shown in depth
- Weather systems (blizzard in Rimvael, ash fall in Embral, bioluminescent deep ocean in Maren) are far more impactful with 3D volumetrics
- The nine-kingdom environmental diversity — ice glaciers, sky islands, volcanic caldera, underground caves — each has distinct three-dimensional character that flat 2D struggles to convey
- Proven commercial success in the exact genre and audience

---

## 2. Character Sprite Specifications

### Base Sprite Size
- Overworld: 32×48 pixels at 1x, scaled up 3x for display (96×144 display pixels)
- Battle sprites: 48×64 pixels at 1x, scaled up 3x (144×192 display pixels)
- Portrait art (dialogue): Hand-painted 512×512, not pixel art — painted in a style consistent with Octopath's portrait system

### Animation Frame Counts
| Action | Frames | Notes |
|--------|--------|-------|
| Idle | 4 | Subtle breathing loop |
| Walk (4 directions) | 6 per direction | |
| Run | 8 | |
| Attack basic | 6 | |
| Skill cast | 10–14 | Per skill, varies |
| Burst Phase entry | 12 | Dramatic pose hold |
| Hit received | 4 | |
| Knockdown | 8 | |
| Victory | 6 | |
| Defeat | 8 | |
| Emote (rest, investigate, surprised) | 4–6 each | |

### The Shadow Protagonist — Technical Spec
The shadow protagonist is a specially rendered sprite variant, not a separate character model. Implementation:
- Base sprite silhouette extracted from a generic human-shaped base mesh
- Rendered entirely in a single deep shadow color (hex: #0A0C14) with 15% transparency at edges
- Two white eye-lights rendered as additive particles rather than sprite pixels — they glow softly and react to nearby light sources
- Particle system: 8–12 small dark motes drift off the figure's edges per second, fading within 0.3 seconds
- The shadow does not cast a shadow on the environment — intentional absence
- At the moment of character creation resolution: the sprite cross-fades from shadow to full-color in exactly 12 frames (0.4 seconds at 30fps)

---

## 3. Environment Art Direction

### Camera Setup
- Isometric 3/4 perspective, camera angle: 55 degrees from horizontal
- Camera follows protagonist with soft lag (0.15s catch-up)
- Depth of field: moderate, foreground elements slightly blurred, focus plane at protagonist z-depth
- Field of view: 60 degrees

### Environmental Lighting Philosophy
Each kingdom has a dominant light temperature that defines its visual identity:

| Kingdom | Dominant Light | Color Temperature | Special Effect |
|---------|---------------|-------------------|----------------|
| Selmyra | Warm afternoon sun | 4800K warm white | Seasonal variation — spring/summer most golden |
| Rimvael | Cold blue-white | 8000K ice blue | Aurora borealis particles overhead at night |
| Aethori | Bright diffuse sky | 6500K neutral | God-rays through clouds; no hard shadows at altitude |
| Maren (surface) | Ocean blue-grey | 6000K cool white | Caustic light patterns on wet surfaces |
| Maren (deep) | Bioluminescent blue-green | Custom — no temperature reference | Self-illuminated coral and creature light only |
| Embral | Deep amber-red | 2200K fire/lava | Lava glow as secondary light source; ash particles |
| Durmghal | Crystal cold blue | 7000K cave light | Resonant crystal bloom occasionally illuminates |
| Lúmaveth | Golden-hour eternal | 3800K warm gold | Animated petal and light-mote particles constant |
| Noxvael | Near-black | 1800K ghost-light | Ghost-light fungal glow from below; inverted shadows |
| Ferakhul | Jungle green-gold | 5200K filtered green | Dynamic dappled light through canopy |

### Nullrift Visual Treatment
Nullrift corruption is shown as a progressive environmental effect applied via shader:
- Stage 1 (minimal): Desaturation of color in small radius around Null Anchor or corrupted creature. About 20% grey shift.
- Stage 2 (moderate): Expanded radius, 50% desaturation. Silver-white vein patterns appear on terrain geometry. Particle system of slowly drifting silver motes.
- Stage 3 (heavy): Near-total desaturation within zone. Terrain geometry shows cracking. All ambient sound loses bass frequencies in affected areas. Sky (visible above) shifts to overcast grey.
- Stage 4 (critical — The Hush): Total visual desaturation. No environmental movement (grass, water, leaves all still). The only color visible is the faint silver-white of Nullrift veins and the two eye-lights of the Shadow Protagonist (pre-creation sequence).

---

## 4. UI/HUD Art Direction

### Philosophy
The UI is made of stone and light. Inspired by the Vethran civilization's aesthetic — geometric, precise, functional. No decorative flourishes. The HUD feels like something an ancient architect would recognize as engineering rather than decoration.

### Color System
- Primary UI color: Deep slate blue (#0E1A2E) for panels
- Accent: Warm gold (#C4960A) for important elements, selected states
- Text: Off-white (#E8E4D8) for primary, warm grey (#9A9080) for secondary
- Danger: Ember red (#C83A1A) for health critical states
- Nullrift UI indicator: Silver-white (#E0DEDE) with slight pulse animation
- HP bar color: Progresses from green (#3A7A28) through amber (#B87A10) to red (#B82A10) as HP decreases

### HP/MP Bar Design
Bars are horizontal, segmented (each segment = 10% of max), with a stone-inlaid border. The segmentation helps players read percentage at a glance without checking numbers. At critical HP (below 20%), the entire HP bar frame pulses once per second with a soft red glow.

### Null Shield Layer Display
Enemy Null Shield layers are shown as gem-shaped icons above enemy sprites, color-coded by element:
- Ice: pale blue (#A8D4F0)
- Fire: ember orange (#E87030)
- Water: teal (#3090A8)
- Earth: brown-gold (#906030)
- Air: white-silver (#D8E8F0)
- Light: warm yellow (#F0D848)
- Shadow: purple-black (#4A2870)
- Null (Seraphveil): silver-white (#E4E0E0) — pulses differently from elemental shields

### Font Selection
- Primary display font: Custom designed "Druun Script" — a clean geometric sans-serif with subtle angular details inspired by Vethran stone inscriptions
- Body text (dialogue, item descriptions): A clean, readable humanist sans-serif with generous line spacing
- Numbers (damage, HP): Tabular figures, slightly condensed, always right-aligned

### Button Prompt Icon System (Phase 68)

All in-UI button prompts (e.g., "Press [A] to Confirm", "Hold [B] to Skip") use a unified icon system that automatically swaps between keyboard/mouse and gamepad icon sets based on the last active input device.

**Icon Art Specification:**
- All button prompt icons are 32×32 pixel sprites (scaled up 2x for display at 64×64)
- Keyboard key icons: dark slate background (#0E1A2E), key outline in warm gold (#C4960A), key letter/symbol in off-white (#E8E4D8)
- Xbox gamepad face buttons: standard Xbox coloring (A=green, B=red, X=blue, Y=yellow) with dark outline
- PlayStation gamepad face buttons: standard PlayStation coloring (Cross=blue, Circle=red, Square=pink, Triangle=green)
- Trigger/bumper icons: simplified silhouette of the controller shape with the relevant trigger highlighted in gold
- D-Pad icons: directional arrow on dark background

**Device Detection and Swap:**
- The system detects input device in real-time from VPlayerController input events
- A mouse movement or any keyboard key press switches the visible icon set to Keyboard/Mouse
- Any gamepad button press switches to the appropriate Gamepad set (Xbox vs. PlayStation detected from UE5's platform input type)
- The swap is instantaneous — no animation or transition
- Icons are loaded from VButtonPromptLibrary (a UDataAsset), making it trivial to add a Nintendo Switch icon set in a future platform build

**Usage in UI:**
- Icons appear inline with button prompt text using a Rich Text Block in UMG
- The Druun Script font's clean geometry pairs naturally with the icon's angular button shapes
- In all menus, prompts appear at the bottom of the screen in a single row, smaller than body text, in warm grey (#9A9080) so they recede visually when not actively needed

### Game Over Screen (Phase 67)

The game over screen intentionally contrasts with the game's normal dark-but-warm aesthetic. Where the rest of the UI uses slate blue panels and gold accents, the game over screen uses pure void.

**Visual Specification:**
- Background: Full-screen solid #0A0C14 (the Shadow Protagonist's silhouette color — intentional callback)
- Centered text: **"The Unveiled Fall"** in Druun Script at Large size (120% scale), color #E8E4D8 (off-white)
- Subtext beneath after 1-second delay: a single line of flavor text from a pool of 12 rotating phrases (each references a different aspect of Val'Ruun's world — never generic "You Died" language)
- Ambient particle field: a slow-drifting field of silver-white (#E0DEDE) particles — identical to the Nullrift UI indicator color — filling the entire screen at very low density (approximately 40 particles visible at once). These are the same dark motes from the Shadow Protagonist, rendered in inverted color. The visual implication: the player's shadow has scattered.
- No music. The adaptive audio system plays only the Nullrift ambient modifier at maximum corruption level — bass-stripped near-silence with faint resonance hum.
- UI options (appear after 2 seconds): **Try Again** and **Return to Last Save** — both in standard body text, no buttons or borders. Pressing them is the only interaction available.

---

## 5. Cutscene Art Direction

### Two Cutscene Types

**Type A — In-Engine Cinematic**
Uses the game's HD-2D rendering with enhanced camera work. Characters use special high-frame-count animation sets (24fps vs. gameplay 12fps). Used for: all companion recruitment scenes, campfire dialogues, and most story moments.

**Type B — Illustrated Still Panels**
Key dramatic moments are presented as hand-painted still illustrations in a style inspired by ukiyo-e woodblock prints (fitting the game's Japanese-influenced fantasy aesthetic). Used for: the opening intro sequence, chapter title cards, Archon introductions, and the True Ending sequence. These illustrations are 1920×1080, fully hand-painted, and displayed full-screen with voiceover.

### The Shadow Protagonist in Cutscenes
In Type A in-engine cutscenes, the Shadow Protagonist's particle system is enhanced:
- More motes, slightly brighter
- The camera lingers on them in ways it does not linger on fully-rendered characters — pushing on their featureless face, their blank silhouette against light sources
- NPCs who make eye contact with them look slightly away after a moment — as if looking at the sun

In Type B illustrated panels, the Shadow Protagonist is shown as a literal void in the composition — the painted scene has a human-shaped absence where they stand. Other characters are painted in full detail. The void-shape has visible edges where the paint of the world stops.

---

## 6. Kingdom-Specific Visual References

### Selmyra
Reference aesthetic: Central European medieval with warm tones. Stone architecture, terracotta roofing, market squares. Firstaria is small and warm; Fraterna is grand and slightly cold despite its warmth — the architecture of power. Traderna is chaos, layered, goods hanging from every surface.

### Rimvael
Reference aesthetic: Nordic + geological. Everything is carved rather than built — the civilization is literally inside the glacier. The color palette is almost monochrome: deep blue-grey, white, pale silver. The aurora overhead is the only saturated color in the entire kingdom.

### Aethori
Reference aesthetic: Sky architecture — everything hangs, bridges and platforms rather than ground-contact buildings. The palette is lightest of all kingdoms: pale gold sky, white cloud-stone, silver cable-bridges. The sky island's edge is the most vertiginous visual in the game.

### Maren
Surface: Ocean port, coral-reinforced architecture, tidal marks on all walls. Blues and greens.
Deep: Entirely bioluminescent. No natural light. Every light source is organic. The palette is impossible blues and teals that don't exist on the surface world.

### Embral
Reference aesthetic: Pompeii under siege. Basalt architecture, obsidian decorative elements, lava-glow through every grate and vent. The palette is amber-red with near-black shadows. The sky is permanent amber from ash.

### Durmghal
Reference aesthetic: Mines reimagined as civilization. The deeper the ring, the grander the architecture — underground royalty, carved ceilings twelve stories high in the deepest rings. Crystal formations are the lighting system and the art simultaneously. Palette: deep brown-grey with blue-white crystal light.

### Lúmaveth
Reference aesthetic: Miyazaki Hayao — organic structures, architecture that grew rather than was built. The palette is the warmest in the game: gold, green-gold, pale pink blossom. The Firstlight grove at the heart is the most saturated environment in Val'Ruun — the Nullrift corruption is shown as a sickly desaturation eating this saturation from the roots upward.

### Noxvael
Reference aesthetic: An upside-down city. Everything the player expects architecturally is inverted — buildings hang from the ceiling, streets are overhead, the "ground" is empty air above. The visual language is deeply disorienting by design. Palette: near-black with ghost-light fungal blue-white. The most visually distinctive kingdom.

### Ferakhul
Reference aesthetic: Living city. Maulvast is literally grown into and around a tree the size of a small mountain. The architecture is a collaboration between builders and the natural world. Palette: deep jungle greens, earthy browns, warm fire-gold at night from communal fires.

---

## 7. Production Notes

### Engine Recommendation
Unreal Engine 5 is the recommended engine for HD-2D execution at this quality level. The Lumen global illumination system handles the dynamic lighting essential to the Nullrift corruption visual effects. The Nanite system is less relevant for this art style but beneficial for environment geometry density.

Unity HDRP is a viable alternative with a more accessible development environment for smaller teams.

### Sprite Production Pipeline
1. Character concept art (painted, full color, multiple angles)
2. Pixel art sprite sheet creation from approved concepts
3. Animation key frame blocking in pixel art
4. Animation in-betweening and cleanup
5. Integration into engine with 3D environment test lighting
6. Lighting adjustment pass for each kingdom environment
7. Final QA for sprite-environment visual consistency

### Approximate Sprite Count
- Playable characters (protagonist + 8 companions): 9 full sprite sets
- Major NPCs (named, recurring): ~40 sprite sets
- Enemy types: ~60 sprite sets (including variants)
- Boss sprites (unique high-detail): 20 (7 Archons + 13 zone bosses)
- Total estimated sprite sheets: ~130

### Loading Screen Kingdom Illustrations (Phase 63)

One hand-painted illustration is produced per kingdom, displayed full-screen during zone transitions into that kingdom. These are static images, not animated — the loading progress bar and a rotating lore tip overlay on top of the illustration.

**Art Style:**
Consistent with Type B illustrated still panels (Section 5) — ukiyo-e-influenced, 1920×1080, fully hand-painted. Each illustration is a single iconic establishing view of the destination kingdom, painted with the kingdom's dominant light temperature from the Environmental Lighting table (Section 3).

**Per-Kingdom Subject:**

| Kingdom | Illustration Subject | Dominant Color |
|---------|---------------------|----------------|
| Selmyra | Firstaria at golden hour — market square, terracotta rooftops, warm afternoon sun cutting across stone cobbles | 4800K warm white |
| Rimvael | The glacier interior entry hall — carved blue-white ice walls, aurora faintly visible through a distant opening in the ice ceiling | 8000K ice blue |
| Aethori | The sky island's outer edge — a suspended bridge leading to cloud-stone spires, pale gold sky, the continent far below in haze | 6500K neutral |
| Maren (surface) | The harbor at low tide — coral-reinforced piers, tidal marks on barnacled stone, ocean grey-blue horizon | 6000K cool white |
| Maren (deep) | The abyssal reef — total darkness except self-illuminated coral clusters and bioluminescent creatures, no horizon, infinite impossible blue-teal | Custom bioluminescent |
| Embral | The caldera approach — basalt road descending into the volcanic basin, lava-lit amber sky, obsidian spires framing the path | 2200K fire/lava |
| Durmghal | The deepest ring — a twelve-story-high carved ceiling above a grand underground plaza, crystal formations providing the only light in blue-white bloom | 7000K cave light |
| Lúmaveth | The Firstlight grove entry — organic archway of living wood, gold-and-pink blossom petals drifting, a path of warm light visible ahead | 3800K warm gold |
| Noxvael | The inverted city overview — buildings hanging from the ceiling above, the "ground" an empty void below, ghost-light fungal blue-white illuminating the impossible cityscape | 1800K ghost-light |
| Ferakhul | Maulvast from a distance — the colossal tree filling the frame, the city built into and around its bark at multiple levels, communal fire-gold light dotting the canopy at dusk | 5200K filtered green |

**Technical Notes:**
- Maren has two illustrations — one for the surface zone transition, one for the deep zone transition
- Total: 10 illustrations (9 kingdoms + 1 Maren deep variant)
- The loading bar is a thin horizontal line at the bottom edge — warm gold (#C4960A), consistent with the UI accent color, so it reads against any kingdom's color palette
- Lore tips are displayed in body text font, off-white (#E8E4D8), centered at the bottom of the screen above the loading bar
- No loading screen is shown for the Main Menu or for fast travel within the same zone

---

## 8. Style Reference Summary

**Closest commercial references, in order of relevance:**
1. Octopath Traveler II (Square Enix, 2023) — HD-2D execution, tone, genre
2. Triangle Strategy (Square Enix, 2022) — HD-2D political narrative RPG
3. 13 Sentinels: Aegis Rim (Vanillaware, 2019) — narrative structure, character depth
4. Odin Sphere Leifthrasir (Vanillaware, 2016) — lush world, elemental combat aesthetics
5. Chained Echoes (Matthias Linda, 2022) — indie HD sprite RPG with mature themes

**What Val'Ruun does that none of these do:**
The Shadow Protagonist mechanic — a fully playable character who exists as a visual void until a story-driven moment of creation — has no direct commercial precedent. It is the visual centerpiece of the game's opening act and should be treated as the defining visual set piece of the project.
