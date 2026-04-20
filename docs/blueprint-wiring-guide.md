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

### Viewport call reference
- `AddToViewport(Z)` — places the widget on the global viewport. It is tied to the world/level, so it gets removed when you load a new level. Use for full-screen menus, dialogue, combat screens, and anything that should only exist in one level.
  - **Z** = sort order (ZOrder). Higher numbers draw on top. 0 = bottom, 300 = near-topmost. If two widgets have the same Z, the one added later draws on top.
  - **To tweak later:** If a widget appears behind another that it should be in front of, increase its Z value.
- `AddToPlayerScreen(Z)` — places the widget on the local player controller's screen layer. It **survives level transitions** because it belongs to the player, not the world. Use for the HUD and anything that must persist across level loads (hotbar, minimap, tracker, currency display, banter bubble).
  - **To tweak later:** If a HUD element disappears when you transition between levels, you used `AddToViewport` instead of `AddToPlayerScreen`.
- Always restore **Game Only** input + hide cursor when closing a full-screen menu — if you don't, the player will be stuck unable to move or will have a cursor permanently visible.

### Blueprint parameter name convention

UE5 Blueprint strips the `b` prefix from booleans and inserts spaces between CamelCase words for display. The C++ name is listed first; the Blueprint pin label follows in parentheses.

| C++ param | Blueprint pin label |
|---|---|
| `bShowShadow` | **Show Shadow** |
| `bHasChoices` | **Has Choices** |
| `bIsLocked` | **Is Locked** |
| `bHasVoiceLine` | **Has Voice Line** |
| `EVShopMode NewMode` | **New Mode** (enum) |

### How to open Class Defaults and assign properties

"Assign X in class defaults" means:
1. Open the Blueprint (double-click in Content Browser)
2. In the Blueprint editor toolbar, click **Class Defaults** (the orange clipboard icon near the top)
3. The **Details** panel on the right shows all `UPROPERTY(EditDefaultsOnly)` / `EditAnywhere` fields
4. Find the property by name → click the dropdown or the picker icon (magnifying glass) next to it → browse to the asset and select it
5. Press **Compile** + **Save**

"Assign X on an actor Blueprint" means the same thing — open that actor's Blueprint, go to Class Defaults, find the property, assign the asset.

For `TMap` properties (e.g. `DisplayDataAssets`):
1. In Class Defaults, find the TMap field → click the **+** button to add an element
2. Set the key (usually a `FName` — type the exact FName string, e.g. `Keth`)
3. Set the value (click the dropdown → browse to the DataAsset)
4. Repeat for each entry

For `TArray` properties (e.g. `PhaseDataAssets`):
1. Find the array field → click **+** to add elements
2. Click each element's dropdown → browse to the asset
3. Index order matters — `[0]` = first phase transition, `[1]` = second, etc.

---

### How to access named child widgets in the Event Graph

For any widget listed in a layout tree (Image, Text Block, Button, Progress Bar, etc.):
1. Select it in the UMG **Designer** hierarchy panel
2. In the **Details** panel, check **"Is Variable"**
   - **What "Is Variable" does:** By default, child widgets in UMG Designer are anonymous — Blueprint code cannot reference them. Checking "Is Variable" promotes the widget to a named Blueprint variable, which lets you GET a reference to it in the Event Graph and call functions on it (Set Text, Set Brush, Set Visibility, etc.). Without this, the widget exists visually but is invisible to code.
3. The widget now appears in the **My Blueprint → Variables** panel with its exact widget type
4. Drag it from Variables into the Event Graph → select **Get [WidgetName]** → wire from the return pin
   - **Why GET and not SET:** You are reading a reference to the existing widget that was already placed in the Designer. You're not creating a new widget — just getting a pointer to the one that's already there. Once you have the reference, you can call functions on it.
   - **To tweak later:** If you rename a widget in the Designer hierarchy after checking "Is Variable", the variable name won't auto-update. Right-click the variable in My Blueprint → Rename it to match.

Every `Set Brush from Texture`, `Set Text`, `Set Percent` call in the BIE tables below assumes you retrieved the widget reference this way first.

### UMG Animations — exact steps

Wherever a BIE says `Play Animation with Finished event → Anim_X`:

1. In the widget editor, open the **Animations** panel (bottom panel, tab next to Timeline)
2. Click **+ Animation** → rename it to `Anim_X`
3. Select the target widget in the **Designer** hierarchy → click **+ Track** in the animation timeline → pick the property (`Render Opacity`, `Render Translation X`, etc.)
   - **What "Render Opacity" does:** Controls how visible the widget is — 0.0 = invisible, 1.0 = fully visible. This is the most common track. It fades the whole widget (and all its children) in or out.
   - **What "Render Translation X/Y" does:** Slides the widget left/right (X) or up/down (Y) in pixels, relative to its normal position. Use this for slide-in/slide-out effects. Positive X = right, negative X = left, positive Y = down, negative Y = up.
   - **To tweak later:** The end time of the last keyframe is the animation duration. Move it left to make the animation shorter/snappier, right to make it slower. Change the keyframe values to change how far things move or how opaque they are.
4. Move the timeline cursor to 0.0 s → press the diamond (keyframe) → set starting value; move to end time → add keyframe → set ending value
5. In the Event Graph: right-click → search **"Play Animation with Finished event"** (latent node — has a clock icon; only works in Event Graphs, not functions)
   - **In Animation** pin: select `Anim_X` from the dropdown
   - **Play Mode**: `Forward` (start→end) for opening; `Reverse` (end→start) for closing — lets you reuse the same animation in both directions
   - **Playback Speed**: `1.0` = normal speed. `2.0` = plays twice as fast. Use this to make an animation snappier without re-keying it.
   - **On Finished** exec pin: wire your follow-up nodes here (e.g. `Remove From Parent`). This fires AFTER the animation completes — important for cleanup that must happen after the fade-out finishes, not immediately.
   - **To tweak later:** If you want the animation to loop (e.g. a pulsing glow), change Play Mode to `Loop`. If you want it to ping-pong back and forth, use `PingPong`.

Common animation tracks:
| Effect | Track property | Keyframes | To tweak |
|---|---|---|---|
| Fade in | Render Opacity | 0.0 at t=0 → 1.0 at t=0.2 | Increase end time for slower fade; change 0.0 start to 0.3 for a partial fade-in |
| Fade out | Render Opacity | 1.0 at t=0 → 0.0 at t=0.2 | Decrease end time for a snap-out |
| Slide in from right | Render Translation X | +320 at t=0 → 0 at t=0.3 | Change +320 to match how far off-screen the widget starts |
| Slide out to right | Render Translation X | 0 at t=0 → +320 at t=0.25 | Negative values slide left instead |

### Animating numbers (counters)

UMG Animations cannot drive Text Block text content. Use a **Timeline** node instead:
1. Right-click Event Graph → **Add Timeline** → name it e.g. `TL_GoldCount`
   - **What a Timeline does:** Plays a curve over time and fires an Update exec pin every frame while it runs. You read the float output value each frame and use it to drive something. Unlike UMG animations, you can do math on the output, which is why it works for text counters.
2. In the Timeline editor: **+ Float Track** → keyframe `0.0` at `t=0.0`, keyframe `1.0` at `t=0.4`
   - The track goes from 0→1 over 0.4 seconds. You use this as a progress value (Alpha), not as the actual gold amount. The actual numbers come from Lerp.
   - **To tweak later:** Change `t=0.4` to adjust how long the count-up takes. The track values always go 0→1; the Lerp below handles converting that to actual amounts.
3. Wire: **Update** exec pin → `Lerp (float)` (Alpha = Timeline float output, A = store OldAmount in a local variable, B = NewAmount pin from BIE) → `To Text (integer)` → `Set Text` on your counter Text Block
   - **What this does:** Each frame, Lerp blends between the old amount and the new amount based on how far through the timeline you are. At t=0 you see the old number; at t=0.4 you see the new number; in between you see all the numbers in between — creating a smooth count-up.
4. In the BIE: store the incoming old value as a local variable → then call **Play** on the timeline node

### Modifying a Canvas Panel Slot at runtime

To reposition or resize a widget in code:
1. Get the child widget variable (see "Is Variable" above)
2. Drag from it → search **"Slot as Canvas Slot"** → returns a `Canvas Panel Slot` reference
   - **What this does:** Every widget inside a Canvas Panel has a "slot" that stores its position, size, and anchor. `Slot as Canvas Slot` gives you a reference to that slot so you can read or change those values at runtime. Without this cast, you can't move a widget programmatically.
3. From that reference drag out:
   - **Set Position** (In Position: `Make Vector2D(X, Y)`) — moves the widget to that pixel position within the Canvas Panel. Position is relative to the anchor point. If anchored bottom-left, (0,0) = the bottom-left corner of the screen.
   - **Set Size** (In Size: `Make Vector2D(W, H)`) — changes the widget's pixel dimensions
   - **Set Anchors** (In Anchors: `Make Anchors` — set Minimum and Maximum Vector2D) — moves the anchor preset. Minimum=(0,0) Maximum=(0,0) = top-left corner. Minimum=(0.5,0.5) Maximum=(0.5,0.5) = center screen.
   - **To tweak later:** If a widget isn't appearing where you expect at different resolutions, the anchor is wrong. Anchor to the corner/edge where the widget should stay pinned as the screen scales.
4. Chain all setters sequentially off the same `Canvas Panel Slot` reference

### Input mode nodes (all target `Get Player Controller`)

These control whether keyboard/gamepad input goes to the game (character movement) or to the UI (button clicks), and whether the mouse cursor is visible.

| Input mode | Node name | What it does | When to use |
|---|---|---|---|
| Game Only | `Set Input Mode Game Only` | All input → game. Cursor hidden by default. | Resuming play after a menu closes |
| Game and UI | `Set Input Mode Game And UI` | Input goes to both. Cursor visible. | HUD overlays that need clicks but also allow movement (e.g. hotbar during exploration) |
| UI Only | `Set Input Mode UI Only` | All input → UI. Game character stops responding. | Full-screen menus, dialogue, shops, pause |
| Show/hide cursor | `Set Show Mouse Cursor` | Toggles cursor visibility without changing input routing | Use alongside the above — most menus need both UI Only AND Show Cursor = true |

**To tweak later:** If the player can't click buttons after a widget opens, you forgot `Set Input Mode UI Only`. If the player can't move after a widget closes, you forgot `Set Input Mode Game Only` in the close path.

---

### How to read the UMG layout trees

Every widget section below includes a `UMG Designer layout` code block. Here is how to interpret it:

```
Canvas Panel  (Fill Screen — root)         ← Root widget. As the root, it has no anchor slot.
│                                              In Designer, its size fills screen automatically.
├── [bottom-left]   Portrait Left  pos (60, -220)  size 140×180
│                                          ← Each child line is a widget you drag into the Canvas Panel.
│                                            [bracket] = the Anchor Preset to set in that child's
│                                            Canvas Panel Slot (Details panel → Anchors dropdown).
│                                            pos (X, Y) = Position in that same Slot.
│                                            size WxH = the widget's size in that Slot.
│
│   └── Image  [Speaker Portrait]          ← The widget TYPE to use. If the parent line uses a
│                                            friendly name (e.g. "Portrait Left"), this line tells
│                                            you what widget to actually drag in (Image, TextBlock,
│                                            Button, ProgressBar, etc.).
│
└── [center]  Menu Panel  size 900×640
    └── Vertical Box                       ← If a child contains sub-children, the sub-items are
        └── Text Block  [Title]              listed indented underneath. These are children of the
                                             container widget (Vertical Box, Horizontal Box, Overlay,
                                             etc.) — NOT additional Canvas Panel slots.
```

**Anchor cheatsheet — preset name → min/max values to type in manually if needed:**

| Preset name | Anchor min | Anchor max | Typical use |
|---|---|---|---|
| `[fill]` | 0, 0 | 1, 1 | Full-screen overlays, background blur |
| `[center]` | 0.5, 0.5 | 0.5, 0.5 | Modal dialogs, popups |
| `[top-left]` | 0, 0 | 0, 0 | Currency counter, debug panel |
| `[top-center]` | 0.5, 0 | 0.5, 0 | Turn order strip, chapter announce |
| `[top-right]` | 1, 0 | 1, 0 | Quest tracker, element toggle |
| `[left-center]` | 0, 0.5 | 0, 0.5 | Party bars, combat log |
| `[right-center]` | 1, 0.5 | 1, 0.5 | Skill preview panel |
| `[bottom-left]` | 0, 1 | 0, 1 | Banter bubble, speaker portrait |
| `[bottom-center]` | 0.5, 1 | 0.5, 1 | Subtitle bar, hotbar, dialogue box |
| `[bottom-right]` | 1, 1 | 1, 1 | Listener portrait |

**Position sign convention:** With a bottom anchor, `pos Y = -220` means **220 px UP from the bottom edge**. Negative Y = move up; positive Y = move down (would go off screen with bottom anchor).

---

### VHUD
**Blueprint name:** `WBP_HUD`  
**Content path:** `Content/UI/HUD/WBP_HUD`  
**Type:** AHUD subclass — assign in **GameMode → HUD Class**. NOT added via AddToViewport; engine spawns it automatically.  
**Input mode:** Game Only (HUD does not change input mode itself)

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [left-center]   Party Bar Container     pos (20, -120)   size 220×240
├── [top-center]    Turn Order Strip        pos (-480, 10)   size 960×72
├── [bottom-left]   Burst Bar Row           pos (20, -90)    size 400×36
├── [bottom-center] Momentum Gauge          pos (-160, -24)  size 320×24
├── [top-right]     Enemy Shield Panel      pos (-340, 10)   size 320×60
└── [fill]          Combat Flash Overlay    opacity 0, ZOrder 0  (reserved for VFX)
```
> NativeConstruct creates all persistent child HUD widgets via CreateWidget → AddToPlayerScreen.
> Store TObjectPtr refs to each so you can show/hide them on OnCombatEnded / state changes.
> Do NOT inline all panels here — each is its own WBP_* managed by reference.

**BlueprintReadOnly properties available directly in the graph (no function call needed):**
- `CachedParty` — `TArray<AVBaseCharacter*>` — active party members
- `CachedEnemies` — `TArray<AVBaseCharacter*>` — current combat enemies
- `CachedTurnQueue` — `TArray<AVBaseCharacter*>` — sorted by turn order
- `ActiveTurnIndex` — `int32` — index into CachedTurnQueue for whose turn it is
- `CachedMomentumGauge` — weak ref to `UVMomentumGauge`
- `CachedMomentumPercent` — `float` — pre-computed momentum 0–1

**BlueprintCallable functions:**
- `SetCombatContext(Party, Enemies, TurnQueue, MomentumGauge)` — called by C++ (VBattleManager); do NOT call from Blueprint
- `GetElementColor(EVElementType)` — static BlueprintPure; returns `FLinearColor` for element tinting
- `ToggleCombatSpeed()` — call from speed button OnClicked
- `GetCurrentCombatSpeed()` / `GetCombatSpeedLabelText()` — pure; use to display current speed

| BIE | Trigger | What to implement |
|-----|---------|-------------------|
| `DrawPartyBars()` | HP/MP changes | **For Each Loop** over `CachedParty` → for each character: **Get Stat With Modifiers** (read `CurrentHP`, `MaxHP`, `CurrentMP`, `MaxMP`) → **Set Percent** on the matching party bar Progress Bar widget |
| `DrawTurnQueue()` | Turn order changes | **For Each Loop** over `CachedTurnQueue` → for each character: **Set Brush from Texture** on its portrait Image using the character's portrait texture; highlight the `ActiveTurnIndex` entry with a border tint |
| `DrawBurstBars()` | Burst bar changes | **For Each Loop** over `CachedParty` → get `UVBurstSystem` from each character's component → **Get Burst Percent** → **Set Percent** on that character's burst bar |
| `DrawMomentumGauge()` | Momentum changes | **Set Percent** on Momentum Gauge Progress Bar using `CachedMomentumPercent` |
| `DrawEnemyShields()` | Break changes | **For Each Loop** over `CachedEnemies` → get `UVBreakSystem` → **Get Layer Count** → rebuild shield icon row (one icon per layer, tinted by element using `GetElementColor`) |
| `DrawStatusEffects()` | Status changes | **For Each Loop** over `CachedParty` + `CachedEnemies` → get `UVStatusEffectManager` → **Get Active Effects** → rebuild the effect icon strip on each portrait |
| `OnBurstPhaseStarted(Burst Character)` | Burst begins | Find the portrait slot matching **Burst Character** → **Play Animation with Finished event → `Anim_BurstGlow`** (create: portrait Image Color and Opacity gold pulse loop) |
| `OnBurstPhaseEnded(Burst Character)` | Burst ends | Find matching portrait slot → stop or reverse `Anim_BurstGlow` → restore normal tint |
| `OnEnemyStaggered(Staggered Enemy)` | Enemy staggered | Find the matching turn-queue portrait → **Play Animation with Finished event → `Anim_StaggerFlash`** (create: portrait border Color 1→red→1, 0.3 s) |
| `OnCombatEnded()` | Combat over | **Set Visibility** (Hidden) on Party Bar Container, Turn Order Strip, Burst Bar Row, Momentum Gauge, Enemy Shield Panel; **Set Visibility** (Visible) on exploration HUD elements |
| `OnCombatSpeedChanged(New Multiplier)` | Speed cycles | **Set Text** on speed label using `GetCombatSpeedLabelText()` |
| `OnShowCombatAdvisory(Advisory)` | Advisory ready | **Create Widget** (WBP_CombatAdvisoryWidget) → **Add to Viewport(20)** → pass Advisory data via a custom function on the advisory widget |
| `OnDismissCombatAdvisory()` | Advisory dismissed | Get stored advisory widget ref → **Remove From Parent** |

---

### VDialogueWidget
**Blueprint name:** `WBP_DialogueWidget`  
**Content path:** `Content/UI/Dialogue/WBP_DialogueWidget`  
**Created by:** `VDialogueManager::StartDialogue()` → `AddToViewport(50)`  
**Input mode:** Game and UI (player can still look; choices are UI)

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [bottom-center] Dialogue Box            pos (-560, -180)  size 1120×160
│   └── Overlay
│       ├── Image  [dark translucent panel bg]   fill
│       ├── Text Block  [Speaker Name]            top-left, bold 13pt, pos (16, 8)
│       └── Text Block  [Dialogue Text]           fill with 16px padding, 14pt, wrap
├── [bottom-left]   Portrait Left           pos (60, -220)   size 140×180
│   └── Image  [Speaker Portrait]
├── [bottom-right]  Portrait Right          pos (-200, -220) size 140×180
│   └── Image  [Listener Portrait]
├── [bottom-center] Choice Panel            pos (-300, -380)  size 600×180
│   └── Vertical Box  [choice buttons — built dynamically in RebuildChoiceButtons()]
└── [bottom-center] Auto-Advance Bar        pos (-560, -188)  size 1120×6
    └── Progress Bar  [fills left-to-right over Duration seconds]
```
> **STEP A — Create the M_PortraitShadow material (do this once in the Content Browser)**
>
> 1. **Content Browser** → navigate to `Content/UI/Materials/` (create the folder if it doesn't exist)
> 2. Right-click empty space → **Material** → name it `M_PortraitShadow`
> 3. Double-click to open the **Material Editor**
> 4. In the **Details panel** (left side), set:
>    - `Material Domain` → **User Interface** ← critical: Surface domain will not work in UMG widgets
>    - `Blend Mode` → **TranslucentGreyTransmittance** ← in User Interface domain, this is the standard translucent option; it uses your Opacity pin (wired to Texture.A) to control per-pixel transparency, preserving sprite alpha edges. Do NOT pick TranslucentColoredTransmittance (ignores Opacity pin) or AlphaComposite (requires premultiplied alpha textures, which game sprites usually are not)
> 5. In the **Material Graph**, right-click empty space and add these nodes:
>
>    - Search `scalar parameter` → place **Scalar Parameter**
>      - In Details: `Parameter Name` = `ShadowIntensity` | `Default Value` = `0.0`
>      - **What it does:** A Scalar Parameter is a single float number (0.0 to 1.0) that Blueprint can change at runtime via `Set Scalar Parameter Value`. This is the dial that controls how shadowed the portrait is. `0.0` = fully normal, `1.0` = fully black silhouette. You can set Default Value to anything between 0–1 if you want the portrait to start partially shadowed.
>      - **To tweak later:** Change Default Value to pre-shadow the portrait in editor preview. Raise the max beyond 1.0 only if you also want to overdrive the lerp (which just clamps to black anyway — no benefit here).
>
>    - Search `texture sample parameter 2d` → place **Texture Sample Parameter 2D**
>      - In Details: `Parameter Name` = `PortraitTexture` | `Texture` = leave None
>      - **What it does:** Samples a 2D texture and exposes its color channels as outputs. The **RGB** output is the portrait's visible color. The **A** (alpha) output is the transparency mask — pixels where alpha=0 are invisible, alpha=1 are fully visible. Making it a *Parameter* (not a plain Texture Sample) means Blueprint can swap the texture at runtime. We leave the default None because the DialogueWidget will always assign the correct portrait texture before showing the widget.
>      - **To tweak later:** If you want a fallback/placeholder portrait in editor, assign any texture to the `Texture` field in Details. This won't affect runtime — the Dynamic Material Instance always overrides it.
>
>    - Search `lerp` → place **LinearInterpolate**
>      - **What it does:** Blends between two inputs (A and B) based on a third input (Alpha, 0–1). When Alpha=0 the output is A; when Alpha=1 the output is B; values in between produce a smooth blend. Here: A=portrait texture, B=black, Alpha=ShadowIntensity. So at ShadowIntensity=0.5 the portrait is 50% blended with black — a half-silhouette. This is what allows a smooth fade-to-shadow effect if you ever animate ShadowIntensity from 0→1 instead of snapping it.
>      - **To tweak later:** If you want a tinted silhouette instead of pure black, change B from the black Constant3Vector to a colored one (e.g. deep purple R=0.05, G=0, B=0.1 for a magical shadow look).
>
>    - Search `constant3vector` → place **Constant3Vector**
>      - Double-click it → set R=0, G=0, B=0 (pure black)
>      - **What it does:** A fixed RGB color value that never changes. This is the target color the portrait blends toward when ShadowIntensity increases. R/G/B=0 is pure black, which gives the featureless silhouette look. It has no Alpha because alpha is handled separately by the Opacity pin.
>      - **To tweak later:** Change the RGB values to tint the shadow. R=0.1, G=0, B=0.2 gives a dark purple silhouette. R=0, G=0.05, B=0.1 gives a deep blue. Keep all values very low (under 0.15) or it won't read as a shadow.
>
> 6. **Wire the nodes** (drag from output pin to input pin):
>    - `Texture Sample Parameter` → **RGB** output → wire to **LinearInterpolate** `A` input
>      *(A = the "start" color — the normal portrait. When ShadowIntensity=0, this is what you see.)*
>    - `Constant3Vector` (black) → wire to **LinearInterpolate** `B` input
>      *(B = the "end" color — pure black. When ShadowIntensity=1, this is what you see.)*
>    - `Scalar Parameter (ShadowIntensity)` → wire to **LinearInterpolate** `Alpha` input
>      *(Alpha = the blend amount, driven by the runtime parameter Blueprint sets.)*
>    - `LinearInterpolate` output → wire to output node **Final Color** pin
>      *(Final Color = what actually gets drawn on screen. This drives the RGB color of each pixel.)*
>    - `Texture Sample Parameter` → **A** (alpha) output → wire to output node **Opacity** pin
>      *(Opacity = how transparent each pixel is. Wiring the texture's own alpha here means the portrait's original transparent edges are always respected — even at full shadow, the background stays invisible.)*
>
> 7. Click **Apply** then **Save** in the Material Editor toolbar
>    - Result: `ShadowIntensity=0.0` → portrait renders normally; `ShadowIntensity=1.0` → pure black silhouette with original alpha edges preserved
>    - **If you want to animate the shadow transition** (fade from normal to silhouette): instead of snapping ShadowIntensity directly to 1.0 in Blueprint, use a Timeline node that interpolates from 0.0→1.0 over 0.3s and call `Set Scalar Parameter Value` on each Tick output
>
> ---
>
> **STEP B — Shadow protagonist setup in Event Construct (runs once when widget is created)**
>
> 1. Open `BP_VDialogueWidget` Event Graph
> 2. Find or place the **Event Construct** node
> 3. Drag off its exec pin → search `Create Dynamic Material Instance` → place it
>    - `Source Material` pin → assign `M_PortraitShadow` (click the dropdown, browse to it)
>    - `Outer` pin → leave unconnected (defaults to self)
> 4. Right-click the **Return Value** output pin → **Promote to Variable**
>    - Rename the variable to `ShadowPortraitMID`
>    - Variable type will auto-set to `Material Instance Dynamic` — correct
> 5. Chain the exec pin from **Create Dynamic Material Instance** → continue your Event Construct chain
>
> ---
>
> **STEP C — RefreshPortrait wiring**
>
> In the `RefreshPortrait` BIE override, **Show Shadow = True** branch:
> - **GET** `ShadowPortraitMID` variable → drag off → search `Set Scalar Parameter Value` → place it
>   - `Target` pin → auto-wired from ShadowPortraitMID GET
>   - `Parameter Name` → type exactly `ShadowIntensity` (must match the material parameter name)
>   - `Parameter Value` → `1.0`
> - Drag off the **exec out** pin of Set Scalar Parameter Value → get a reference to the `Portrait Left` Image widget (drag from My Blueprint panel → Variables → Portrait Left) → search `Set Brush from Material` → place it
>   - `Target` pin → wire from `Portrait Left` image ref
>   - `Material` pin → **GET** `ShadowPortraitMID` (place a second GET node) → wire here
>
> **Show Shadow = False** branch:
> - Get a reference to `Portrait Left` Image widget → search `Set Brush from Texture` → place it
>   - `Target` pin → wire from `Portrait Left` image ref
>   - `Texture` pin → drag off **Speaker Data** input pin → search `Break VSpeakerDisplayData` → place it → from its `Portrait Textures` output pin → search `Get (a copy)` → place it → `Index` pin → wire from **Expression Key** input pin → `Return Value` → wire to the `Texture` pin on Set Brush from Texture

**BlueprintReadOnly properties (get these directly, no function call):**
- `bAutoAdvanceEnabled` — bool pin label **Auto Advance Enabled**
- `AutoAdvanceSeconds` — float, total seconds for current auto-advance node
- `PortraitCrossfadeSeconds` — float, used if you want to match crossfade timing

**BlueprintCallable functions (have exec pins):**
- `TrySkipVoiceLine()` — call from a "skip" button OnClicked or any input action
- `HandleConfirmPressed()` — call from the dialogue box OnClicked or confirm input action
- `HandleChoiceSelected(FilteredChoiceIndex)` — call from each choice button's OnClicked (pass the index)
- `GetDisplayChoiceText(FilteredChoiceIndex)` → `FText` — pure; use this to set choice button text in `RebuildChoiceButtons`
- `GetFilteredChoiceCount()` → `int32` — pure; use as loop bound in `RebuildChoiceButtons`
- `GetChoiceTone(FilteredChoiceIndex)` → `EVDialogueTone` — pure; tint choice button by tone (Aggressive = red, Empathetic = blue, Neutral = white)

**BlueprintPure queries (no exec pin, right-click to find by name):**
- `GetCurrentNodeData()` → `FVDialogueNode` — Break the struct to read VoiceAsset, SpeakerID, Expression
- `IsProtagonistShadow()` → `bool` — alternate shadow check
- `IsDialogueActive()` → `bool` — safety guard before calling RemoveFromParent

**VO routing:** In `OnNodeDisplayed` → **GetCurrentNodeData** → Break → `VoiceAsset` pin → **Is Valid** → True: **Play Sound 2D** (Sound = VoiceAsset). VoiceAsset is a direct `USoundBase` reference, not a VoiceLineID string.

| BIE | Trigger | What to implement |
|-----|---------|-------------------|
| `OnNodeDisplayed(DialogueText, SpeakerName, bHasChoices)` | New node shown | **Set Text** on Speaker Name Text Block using **Speaker Name** pin; **Set Text** on Dialogue Text Block using **Dialogue Text** pin; **Play Animation with Finished event → `Anim_TextReveal`** (create: Dialogue Text Render Opacity 0→1, 0.15 s); **Branch** on **Has Choices** → True: call `RebuildChoiceButtons()` + **Set Visibility** (Choice Panel, Visible) → False: **Set Visibility** (Choice Panel, Hidden) |
| `RefreshPortrait(SpeakerData, ExpressionKey, Show Shadow)` | Node shown | **Branch** on **Show Shadow** → True: `ShadowPortraitMID` → **Set Scalar Parameter Value** (Parameter Name `ShadowIntensity`, Value `1.0`) → Speaker Portrait Image → **Set Brush from Material** (In Material: `ShadowPortraitMID`) → False: Speaker Portrait Image → **Set Brush from Texture** (In Texture: **Speaker Data** → **Break VSpeakerDisplayData** → `PortraitTextures` → **Get (a copy)** with key **Expression Key**) |
| `RebuildChoiceButtons()` | New choice node | **Clear Children** on Choice Vertical Box → **Get Filtered Choice Count** → **For Loop** (Last Index = count − 1) → body: **Create Widget** (class `WBP_ChoiceButton`) → **Set Text** on the new widget's label using **Get Display Choice Text** (pass **For Loop Index**) → **Add Child to Vertical Box**; bind the new widget's button **OnClicked** → **Handle Choice Selected** (pass the same **For Loop Index**) |
| `OnDialogueEnded()` | Dialogue ends | **Play Animation with Finished event → `Anim_DialogueClose`** (create: whole Canvas Panel Render Opacity 1→0, 0.2 s) → **On Finished** exec pin → **Remove From Parent** → **Set Input Mode Game Only** (target: **Get Player Controller**) → **Set Show Mouse Cursor** (false) |
| `SetAutoAdvanceBarVisible(bVisible, TotalSeconds)` | Linear node | **Branch** on **b Visible** → True: **Set Visibility** (Auto-Advance Progress Bar, Visible) → **Set Percent** (0.0) → **Play Animation with Finished event → `Anim_ProgressFill`** (create: Progress Bar Percent 0→1 over 1 s; then set **Playback Speed** = `1.0 / TotalSeconds` so the animation duration scales to match line length) → **On Finished**: call `HandleConfirmPressed()` to advance → False: **Set Visibility** (Auto-Advance Progress Bar, Hidden) |

---

### VInventoryWidget
**Blueprint name:** `WBP_InventoryWidget`  
**Content path:** `Content/UI/Inventory/WBP_InventoryWidget`  
**Created by:** VPlayerController on pause input action → `AddToViewport(50)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur                  blur strength 6.0
└── [center]  Menu Panel                       size 900×640
    └── Vertical Box
        ├── Text Block  "INVENTORY"            header 18pt
        ├── Horizontal Box
        │   ├── Scroll Box  [Item Grid]        size 580×500
        │   │   └── Uniform Grid Panel         columns 6, built by PopulateItemGrid()
        │   └── Vertical Box  [Detail Panel]  size 280×500
        │       ├── Image  [Item Icon]         100×100, center
        │       ├── Text Block  [Item Name]    bold 14pt
        │       ├── Text Block  [Item Desc]    12pt, wrap
        │       └── Button  [Use / Equip]
        └── WBP_LootComparisonWidget           (CreateWidget here; shown on hover at ZOrder 52)
```

**BlueprintReadOnly properties:**
- `CachedInventory` — `UVInventoryComponent*` ref; use this to call inventory functions
- `CachedCharacterLevel` — `int32`; pass to `TryEquipWeapon` for level-requirement checks
- `CurrentSortMode` — `EVInventorySortMode`; reflect in a sort-mode label

**BlueprintCallable functions:**
- `SetInventoryComponent(InInventory)` — called by the opener before adding to viewport; C++ sets it automatically if opened via VPlayerController
- `RefreshDisplay()` — call after any transaction to rebuild the grid
- `TryEquipWeapon(WeaponData, SlotIndex, CharLevel)` → `bool` — call from equip button OnClicked; returns false if level requirement not met
- `TryUnequipWeapon(SlotIndex)` — call from an equipped-slot OnClicked
- `NotifySortModeChanged(NewMode)` — call from sort-mode buttons; triggers `PopulateItemGrid` automatically via C++

| BIE | What to implement |
|-----|-------------------|
| `PopulateItemGrid()` | **Get** `CachedInventory` → call **Get All Items** → **For Each Loop** → body: **Create Widget** (WBP_InventoryItemSlot) → pass item data → **Add Child** to Uniform Grid Panel (use **For Each Index** to place in a 6-column grid: Column = Index % 6, Row = Index / 6) |
| `PopulateWeaponSlots()` | Get `CachedInventory`'s owning character's **VEquipmentComponent** → call **Get Equipped Weapons** → fill weapon slot Images and stat Text Blocks |
| `ShowItemDetail(SelectedItem)` | **Break** `UVItemData` ref → **Set Text** on Name, Description Text Blocks; **Set Brush from Texture** on Item Icon Image; **Branch** on item type → Weapon: show equip button calling `TryEquipWeapon`; Consumable: show use button; KeyItem: disable use/equip buttons |

---

### VSkillTreeWidget
**Blueprint name:** `WBP_SkillTreeWidget`  
**Content path:** `Content/UI/SkillTree/WBP_SkillTreeWidget`  
**Created by:** VPlayerController (character menu — Skills tab) → `AddToViewport(50)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Skill Tree Panel                 size 1100×680
    └── Horizontal Box
        ├── Vertical Box  [Left — Class Info]  size 240×640
        │   ├── Image  [Class Badge]           80×80
        │   ├── Text Block  [Class Name]       bold 16pt
        │   ├── Text Block  [Skill Points]     14pt, gold
        │   └── Scroll Box  [Tier Labels]      Tier 1–5
        └── Canvas Panel  [Right — Skill Graph] size 820×640
            └── [×N] WBP_SkillNodeButton       placed at node (x,y) from VClassBase::GetSkillTree()
```
Each `WBP_SkillNodeButton` child: Button 80×80 → Overlay → Image (dim=locked/bright=unlocked/gold=mastered) + Image (skill icon) + Image (connector line below, 2px).

**BlueprintReadOnly properties:**
- `CachedSkillTree` — `UVSkillTree*` ref; call **Get All Nodes** on it to build the graph
- `CachedCharacterLevel` — `int32`; use to grey out nodes above the character's level
- `CachedAvailableSP` — `int32`; display in the skill points label and gate the unlock button
- `CachedTotalSPSpent` — `int32`; optional display for class mastery tracking

**BlueprintCallable functions:**
- `SetSkillTree(InSkillTree, CharacterLevel, AvailableSP)` — called once when the widget is opened; do NOT call from Blueprint
- `RefreshTree()` — call after any unlock to rebuild node states
- `TryUnlockNode(NodeID)` → `bool` — call from WBP_SkillNodeButton's OnClicked; returns false if SP insufficient or prerequisite not met
- `CanUnlockNode(NodeID)` → `bool` — pure; use to set button IsEnabled state when building the graph

| BIE | What to implement |
|-----|-------------------|
| `PopulateNodeWidgets()` | `CachedSkillTree` → **Get All Nodes** → **For Each Loop** → body: **Create Widget** (WBP_SkillNodeButton) → call **CanUnlockNode** to set initial enabled state → set icon Image from node data → **Add Child to Canvas Panel** at the node's (X, Y) position from the skill tree data; draw connector lines below each node |
| `OnNodeUnlocked(UnlockedNodeID)` | A node was just unlocked | Find the WBP_SkillNodeButton whose bound NodeID matches **Unlocked Node ID** → swap its border Image to the "unlocked" variant; **Update SP Display** (call the BIE below); re-evaluate `CanUnlockNode` on all adjacent nodes and update their button enabled state |
| `UpdateSPDisplay()` | SP changes | **Set Text** on Skill Points label using `CachedAvailableSP` (format: "X SP Available") |

---

### VWorldMapWidget
**Blueprint name:** `WBP_WorldMapWidget`  
**Content path:** `Content/UI/WorldMap/WBP_WorldMapWidget`  
**Created by:** VPlayerController on map input action → `AddToViewport(90)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]          Map Background             dark world-map art
├── [fill]          Map Container              scrollable surface — apply scale+translate for pan/zoom
│   └── Canvas Panel
│       └── [×N] WBP_WaystonePin              placed at zone world-to-screen coordinates
├── [fill]          Zone Tooltip               WBP_ZoneTooltipWidget child (Z 80) — hidden until hover
├── [right-center]  Biome Info Panel           WBP_ZoneBiomeInfoPanel child (Z 75) — hidden until select
├── [bottom-center] Fast Travel UI             pos (-200, -40)  size 400×60
│   └── Horizontal Box
│       ├── Text Block  "Charges: X / 6"
│       └── Button  "FAST TRAVEL"
└── [top-right]     Element Overlay Toggle     pos (-180, 20)  size 160×36
    └── Button  "ELEMENT VIEW"
```
> WBP_ZoneTooltipWidget and WBP_ZoneBiomeInfoPanel are child widgets **inside** WBP_WorldMapWidget's
> Designer — do NOT AddToViewport for these two; use SetVisibility(Hidden/Visible) on demand.

| BIE | What to implement |
|-----|-------------------|
| `PopulateBeaconPins()` | Get **VWaystoneSubsystem** → call **Get All Unlocked Beacons** → **For Each Loop** → body: **Create Widget** (WBP_WaystonePin) → position on Map Container Canvas Panel using the beacon's map coordinates → **Add Child**; beacon texture = look up zone art from VDataRegistry |
| `OnNewBeaconAdded(BeaconID)` | **Create Widget** (WBP_WaystonePin) → look up the new beacon's map coordinates from VWaystoneSubsystem → **Add Child** to Map Container Canvas Panel at that position |
| `UpdateChargeDisplay()` | Get **VWaystoneSubsystem** → **Get Charges** → **Set Text** on "Charges: X / 6" label (format as string: **Get Charges** → **To Text (Int)** → Append " / " → Append Max Charges) |
| `OnFastTravelLockChanged(bIsLocked)` | **Branch** on **b Is Locked** → True: **Set Visibility** (lock overlay, Visible) + grey-tint all pins via a **For Each** over child WBP_WaystonePin and **Set Color and Opacity** → False: remove tint + **Set Visibility** (lock overlay, Hidden) |
| `OnFastTravelConfirmed(DestinationID)` | **Play Animation with Finished event → `Anim_MapClose`** (create: Map Background Render Opacity 1→0, 0.3 s) → **On Finished**: **Open Level (by Name)** (level name from zone data lookup on **Destination ID**) → **Remove From Parent** |
| `OnZoneHovered(ZoneID)` | Get WBP_ZoneTooltipWidget child → call its populate function with **Zone ID** data → **Set Visibility** (Visible); reposition it near the hovered pin via **Slot as Canvas Slot → Set Position** |
| `OnZoneSelected(ZoneID)` | **Set Visibility** (WBP_ZoneBiomeInfoPanel child, Visible) → populate it with zone biome data |
| `OnZoneDeselected()` | **Set Visibility** (WBP_ZoneTooltipWidget, Hidden); **Set Visibility** (WBP_ZoneBiomeInfoPanel, Hidden) |
| `OnElementOverlayToggled(bEnabled)` | **Branch** → True: **For Each** over all WBP_WaystonePin children → call a custom function to switch their Image tint to the zone's element color (use `GetElementColor` on VHUD or VBlueprintQueryLibrary) → False: restore default white tint |

---

### VQuestTrackerWidget
**Blueprint name:** `WBP_QuestTrackerWidget`  
**Content path:** `Content/UI/HUD/WBP_QuestTrackerWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(35)`  
**Input mode:** no change (lives behind gameplay)

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-right]  Tracker Panel                 pos (-280, 60)  size 260×80
    └── Vertical Box
        ├── Text Block  "ACTIVE QUEST"          label 10pt
        ├── Text Block  [Quest Name]            bold 14pt
        └── Text Block  [Current Objective]     body 11pt, wrap
```

| BIE | What to implement |
|-----|-------------------|
| `OnTrackerUpdated(Entry)` | Swap tracked quest display — show quest name + current objective |
| `OnTrackerShown()` | **Play Animation → `Anim_TrackerFadeIn`** (create: Tracker Panel Render Opacity 0→1, 0.2 s) |
| `OnTrackerHidden()` | **Play Animation → `Anim_TrackerFadeOut`** (create: Tracker Panel Render Opacity 1→0, 0.2 s) |
| `OnTrackerFlash()` | Brief flash/pulse when tracked quest switches — scale animation 1.0→1.05→1.0 over 0.2 s |

---

### VSubtitleWidget
**Blueprint name:** `WBP_SubtitleWidget`  
**Content path:** `Content/UI/HUD/WBP_SubtitleWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(95)`  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [bottom-center]  Subtitle Box              pos (-320, -80)  size 640×60
    └── Overlay
        ├── Image  [dark background]           fill, opacity 0.55, black
        └── Text Block  [Subtitle Text]        center-align, 14pt, wrap, padding 8px
```
> When `Source == Cutscene`, switch Canvas Slot to pos (-480, -140) size 960×48 — wider lower-third bar.
> Do this in `OnSubtitleShown` by reading the Source parameter before playing the fade animation.

**Also used for boss dialogue:** The `OnBossDialogueLine` delegate on `VBossDialogueComponent` should call `VSubtitleWidget::OnSubtitleShown` with the line text, then call `GetVoiceLineAsset(VoiceLineID)` on VAudioManager to play audio. Hold for `BossDialogueSubtitleHoldSeconds` (3.5s) before `OnSubtitleHidden`.

| BIE | What to implement |
|-----|-------------------|
| `OnSubtitleShown(Text, Source)` | **Set Text** on Subtitle Text Block; **Branch** on Source == Cutscene → True: get Subtitle Box Canvas Slot → **Set Position** (-480, -140) + **Set Size** (960, 48) → False: Set Position (-320, -80) + Set Size (640, 60); then **Play Animation → `Anim_SubtitleFadeIn`** (Subtitle Box Render Opacity 0→1, 0.15 s) |
| `OnSubtitleHidden()` | **Play Animation → `Anim_SubtitleFadeOut`** (Subtitle Box Render Opacity 1→0, 0.15 s) → bind **On Animation Finished** → **Set Text** ("") |

---

### VBanterWidget
**Blueprint name:** `WBP_BanterWidget`  
**Content path:** `Content/UI/HUD/WBP_BanterWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(38)`  
**Input mode:** no change  
**Lifetime:** C++ calls `ShowBanter(Line)` → fires `OnBanterShown` BIE → widget displays → auto-dismiss after `BanterDisplaySeconds` (set in C++ NativeTick) → fires `OnBanterDismissed` BIE → Blueprint animates out + calls `RemoveFromParent`

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [bottom-left]  Banter Bubble              pos (220, -100)  size 340×72
    └── Overlay
        ├── Image  [speech bubble sprite]     fill, 9-slice
        └── Vertical Box  (padding 10px)
            ├── Text Block  [Speaker Name]    bold 11pt
            └── Text Block  [Banter Text]     12pt, wrap
```
> Do NOT call `DismissBanter()` (that's on VBanterManager). The correct callable on this widget is `ManualDismiss()` — use it for a skip button or gesture.

**BlueprintCallable functions:**
- `ManualDismiss()` — call from a skip button OnClicked or a dismiss gesture; C++ handles the VBanterManager notification
- `GetCurrentLine()` → `FVBanterLine` — pure; Break it to read SpeakerID, BanterText, VoiceLineID
- `IsShowingBanter()` → `bool` — pure; safety guard
- `GetDismissProgress()` → `float` — pure; returns 0→1 as the auto-dismiss timer counts up; use to drive a countdown fill bar

| BIE | Trigger | What to implement |
|-----|---------|-------------------|
| `OnBanterShown(Line, bHasVoiceLine)` | New banter line arrives | **Break** the **Line** pin → **Set Text** on Speaker Name (**Speaker ID** → optionally look up display name) + **Set Text** on Banter Text (**Banter Text** pin); **Play Animation with Finished event → `Anim_BubbleFadeIn`** (create: Banter Bubble Render Opacity 0→1, 0.15 s); **Branch** on **b Has Voice Line** → True: fire `OnVoiceLineRequested` is already called by C++ — no need to re-call it here |
| `OnBanterDismissed()` | Auto-dismiss or `ManualDismiss()` | **Play Animation with Finished event → `Anim_BubbleFadeOut`** (create: Banter Bubble Render Opacity 1→0, 0.2 s) → **On Finished** exec pin → **Remove From Parent** |
| `OnVoiceLineRequested(VoiceLineID, SpeakerID)` | Line has VO | Get **VAudioManager** subsystem → call **Get Voice Line Asset** (pass **Voice Line ID**) → **Is Valid** → True: **Play Sound 2D** (Sound = returned `USoundBase`) |

---

### VAchievementWidget
**Blueprint name:** `WBP_AchievementWidget`  
**Content path:** `Content/UI/Achievements/WBP_AchievementWidget`  
**Created by:** VAchievementManager on unlock → `AddToViewport(20)`  
**Input mode:** no change (auto-dismisses, never takes focus)  
**Lifetime:** slide-in → hold 3 s → slide-out → RemoveFromParent

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-right]  Achievement Toast            pos (-340, 20)  size 300×64
                                              default off-screen: start pos X at +320 (just outside right edge)
    └── Horizontal Box
        ├── Image  [Achievement Icon]         48×48
        └── Vertical Box
            ├── Text Block  "ACHIEVEMENT"     label 9pt, gold
            └── Text Block  [Title]           bold 13pt
```
> **Slide animations:** Create `Anim_ToastSlideIn`: Achievement Toast Render Translation X from `320` → `0` over `0.3 s`. Create `Anim_ToastSlideOut`: X from `0` → `320` over `0.2 s`.
> After `Anim_ToastSlideIn` finishes, start a **Delay** node (3.0 s) → then call `OnDismissRequested`.

| BIE | What to implement |
|-----|-------------------|
| `OnAchievementDataReady(AchievementData)` | **Set Brush from Texture** on Achievement Icon (AchievementData → Icon); **Set Text** on Title Text Block (AchievementData → Title); **Play Animation → `Anim_ToastSlideIn`**; bind **On Animation Finished** → **Delay (3.0)** → call `OnDismissRequested` |
| `OnDismissRequested()` | **Play Animation → `Anim_ToastSlideOut`**; bind **On Animation Finished** → **Remove From Parent** |

---

### VBestiaryWidget
**Blueprint name:** `WBP_BestiaryWidget`  
**Content path:** `Content/UI/Codex/WBP_BestiaryWidget`  
**Created by:** VPlayerController codex action → `AddToViewport(15)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Bestiary Panel                  size 1020×700
    └── Horizontal Box
        ├── Vertical Box  [Left — Filter + Grid]  size 420×660
        │   ├── Horizontal Box  [Filter Buttons]  one per category tab
        │   ├── Text Block  [Progress Counter]    "X / Y Discovered"
        │   └── Scroll Box  [Entry Grid]
        │       └── Uniform Grid Panel            columns 4, built by OnBestiaryOpened
        └── Vertical Box  [Right — Detail]         size 560×660
            ├── Image  [Enemy Art]                 280×280, center
            ├── Text Block  [Enemy Name]           bold 18pt
            ├── Text Block  [Lore / Stats]         12pt, wrap, scroll
            └── Horizontal Box  [Stat Bars]
```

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
**Created by:** VPlayerController codex action → `AddToViewport(11)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:** Same two-column structure as VBestiaryWidget. Left column: category tab buttons + Scroll Box entry list. Right column: lore text + illustration Image + search bar (shown via OnSearchModeEntered).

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
**Created by:** VPlayerController → `AddToViewport(12)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:** Same two-column structure as VBestiaryWidget. Left: Uniform Grid Panel (collected = art, uncollected = silhouette). Right: memory playback panel with art + lore text + optional voice playback button.

| BIE | What to implement |
|-----|-------------------|
| `OnGalleryOpened(Stones)` | Build stone grid (collected = art, uncollected = silhouette) |
| `OnGalleryClosed()` | Play close animation |
| `OnStoneEntrySelected(Data, bIsNew, bHasVoice)` | Show memory playback panel with art + lore text |
| `OnLockedStoneClicked(StoneID)` | Show "Not yet collected" hint |
| `OnNewStoneCollectedWhileOpen(StoneID)` | Find the grid cell whose bound StoneID matches → **Set Brush from Texture** (replace silhouette with real art) → **Play Animation → `Anim_StoneReveal`** on that cell (create: Render Opacity 0→1 + Scale 0.8→1.0, 0.3 s) |
| `OnProgressUpdated(Collected, Total)` | Update progress counter |

---

### VCutsceneWidget
**Blueprint name:** `WBP_CutsceneWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneWidget`  
**Created by:** VCinematicManager::PlayScene() → `AddToViewport(90)`  
**Input mode:** UI Only, no cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]          Panel Image               primary art panel
├── [bottom-center] Caption Box               pos (-480, -80)  size 960×60
│   └── Text Block  [CaptionText]             center, 14pt, drop shadow
└── [bottom-right]  Continue Prompt           pos (-80, -32)
    └── WBP_ButtonPromptWidget  [A / Enter]   visible only when bIsLastPanel = true
```

| BIE | What to implement |
|-----|-------------------|
| `OnPanelDisplayed(Texture, CaptionText, bIsLastPanel)` | Crossfade to new panel art; show caption; if bIsLastPanel show "continue" prompt |
| `OnFadeToNextPanel()` | Play fade-out transition before next panel |
| `OnAllPanelsComplete()` | Final fade-out → broadcast `OnPanelSequenceComplete` |

---

### VGameOverWidget
**Blueprint name:** `WBP_GameOverWidget`  
**Content path:** `Content/UI/GameOver/WBP_GameOverWidget`  
**Created by:** VGameFlowManager on Defeat → `AddToViewport(200)`  
**Input mode:** UI Only, no cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Black Fade                      starts Render Opacity 0 (set in Details → Render Opacity)
└── [center]  Content Panel                  size 480×280  starts opacity 0
    └── Vertical Box  (spacing 24px)
        ├── Text Block  "GAME OVER"           28pt, white, center
        ├── Button  "RETRY FROM CHECKPOINT"   starts disabled
        ├── Button  "LOAD SAVE"               starts disabled
        └── Button  "MAIN MENU"              starts disabled
```
> Create three UMG Animations:
> - `Anim_BlackFadeIn`: Black Fade Image Render Opacity 0→1 over 0.8 s
> - `Anim_TextReveal`: Content Panel Render Opacity 0→1 over 0.4 s
> - `Anim_ShowOptions`: each Button Render Opacity 0→1 over 0.3 s (staggered: 0 s / 0.1 s / 0.2 s start delays)
>
> `EVGameOverPhase` values: `Idle` | `FadeIn` | `Hold` | `OptionsVisible` | `FadingOut` | `Complete`

**BlueprintCallable functions (wire to buttons):**
- `NotifyTryAgainPressed()` — wire to "RETRY FROM CHECKPOINT" button OnClicked
- `NotifyReturnToLastSavePressed()` — wire to "LOAD SAVE" button OnClicked
- `GetHoldProgress()` → `float` (0→1) — pure; optional countdown progress bar fill while waiting for options

| BIE | What to implement |
|-----|-------------------|
| `OnPhaseChanged(NewPhase)` | **Switch on EVGameOverPhase** → `FadeIn`: **Play Animation with Finished event → `Anim_BlackFadeIn`** (no callback needed) → `Hold`: **Set Visibility** (Content Panel, Visible) + **Play Animation with Finished event → `Anim_TextReveal`** → `OptionsVisible`: **Set Is Enabled** (all 3 buttons, true) + **Play Animation with Finished event → `Anim_ShowOptions`** → `FadingOut`: **Play Animation with Finished event → `Anim_BlackFadeIn`** in Reverse mode → `Complete`: no visual work needed (C++ handles level transition) → `Idle`: ignore |

---

### VShopWidget
**Blueprint name:** `WBP_ShopWidget`  
**Content path:** `Content/UI/Economy/WBP_ShopWidget`  
**Created by:** VShopkeeperComponent on Interact() → `AddToViewport(25)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur                 blur strength 5.0
└── [center]  Shop Panel                     size 960×680
    └── Vertical Box
        ├── Horizontal Box  [Tab Bar]
        │   ├── Button  "BUY"
        │   ├── Button  "SELL"
        │   └── Button  "BUYBACK"
        ├── Horizontal Box  [Content Area]
        │   ├── Scroll Box  [Stock List]     size 520×480
        │   │   └── WBP_ShopItemSlotWidget ×N  (built by OnShopOpened)
        │   └── Vertical Box  [Item Detail]  size 380×480
        │       ├── Image  [Item Icon]
        │       ├── Text Block  [Name + Price]
        │       └── Button  [Buy / Sell]
        └── Horizontal Box  [Footer]
            ├── Text Block  [Gold Amount]     read directly from VCurrencyManager
            └── Button  "CLOSE"
```
> Do NOT create a new WBP_CurrencyWidget here. Read gold from VCurrencyManager and update a local
> Text Block. The persistent WBP_CurrencyWidget (AddToPlayerScreen Z 12) stays visible underneath.

**BlueprintCallable functions:**
- `SelectShopItem(ItemID)` — call from WBP_ShopItemSlotWidget OnClicked (buy mode)
- `SelectPlayerItem(ItemID)` — call from WBP_ShopItemSlotWidget OnClicked (sell mode)
- `ConfirmBuy(ItemID, Quantity)` — call from "BUY" button OnClicked; pass selected ItemID + quantity (default 1)
- `ConfirmSell(ItemID, Quantity)` — call from "SELL" button OnClicked
- `SetShopMode(NewMode)` — call from tab buttons; pass `EVShopMode::Buy`, `Sell`, or `Buyback`
- `GetBuyPrice(ItemID, BaseValue)` → `int32` — pure; returns price with city-standing markup applied
- `GetSellPrice(BaseValue)` → `int32` — pure; returns 50% of base value
- `CanAffordItem(ItemID, BaseValue, Quantity)` → `bool` — pure; use to enable/disable buy button

| BIE | What to implement |
|-----|-------------------|
| `OnShopOpened(ShopInventory, InitialGold)` | **For Each Loop** over **Shop Inventory** array → body: **Create Widget** (WBP_ShopItemSlotWidget) → set item data → **Add Child** to Stock List Scroll Box; **Set Text** on Gold Amount using **Initial Gold** |
| `OnShopClosed()` | **Play Animation with Finished event → `Anim_ShopClose`** (create: Shop Panel Render Opacity 1→0, 0.2 s) → **On Finished**: **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false |
| `OnShopModeChanged(NewMode)` | **Switch on EVShopMode** → `Buy`: show Stock List, hide player items → `Sell`: hide Stock List, show player item grid → `Buyback`: show buyback list |
| `OnItemSelected(ItemID, Price, bCanAfford)` | Highlight selected row; **Set Text** on Name + Price labels; **Branch** on **b Can Afford** → True: **Set Is Enabled** (Buy button, true), tint white → False: **Set Is Enabled** (Buy button, false), tint red |
| `OnPlayerItemSelected(ItemID, SellPrice, OwnedQty)` | Show sell detail panel: **Set Text** name + sell price + quantity owned (**Owned Qty** pin); **Set Is Enabled** (Sell button, `OwnedQty > 0`) |
| `OnPurchaseSucceeded(ItemID, Quantity)` | **Play Sound 2D** (purchase SFX); refresh the gold display row; optionally show a brief "Purchased ×N" flash Text Block |
| `OnSellSucceeded(ItemID, Quantity, GoldReceived)` | **Play Sound 2D** (sell SFX); **Set Text** on a flash label "+N Vethri" using **Gold Received** pin → auto-fade after 1 s |
| `OnTransactionFailed(Reason)` | **Switch on EVShopFailReason** → `InsufficientGold`: flash "Not enough Vethri" in red → `InventoryFull`: flash "Inventory full" in red → other reasons: generic error flash |
| `OnGoldDisplayRefreshed(NewGoldAmount)` | **Set Text** on Gold Amount Text Block using **New Gold Amount** pin |
| `OnInventoryChanged()` | Rebuild the sell-panel item list: call `GetAllPlayerItems()` → rebuild WBP_ShopItemSlotWidget children |

---

### VQuestJournalWidget
**Blueprint name:** `WBP_QuestJournalWidget`  
**Content path:** `Content/UI/Quests/WBP_QuestJournalWidget`  
**Created by:** VPlayerController on journal input action → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Journal Panel                  size 980×680
    └── Horizontal Box
        ├── Vertical Box  [Left — List]       size 380×640
        │   ├── Horizontal Box  [Tab Bar]
        │   │   ├── Button  "ACTIVE"
        │   │   ├── Button  "COMPLETED"
        │   │   └── Button  "GUILD"
        │   └── Scroll Box  [Entry List]
        │       └── WBP_QuestJournalEntryWidget ×N  (built by OnJournalOpened / OnFilteredListReady)
        └── Vertical Box  [Right — Detail]    size 560×640
            ├── Text Block  [Quest Title]     bold 18pt
            ├── Text Block  [Description]     13pt, wrap
            ├── Separator
            └── Vertical Box  [Objectives]    built dynamically in OnQuestEntrySelected
```
`WBP_QuestJournalEntryWidget` (child row — Button 360×44):
```
Horizontal Box
├── Image  [Tier Icon / Guild Badge]          20×20
├── Text Block  [Quest Name]                  13pt, fill
└── WBP_GuildQuestTimerWidget                 80×20  (visible only on guild quests with expiry)
```
> **WBP_GuildQuestTimerWidget lives inside each guild quest entry row** — it is NOT a standalone
> viewport widget. Create it as a Designer child of WBP_QuestJournalEntryWidget and show/hide it
> based on whether the quest has an expiry timer.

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
**Created by:** VPlayerController (pause menu sub-screen) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Log Panel                       size 760×560
    └── Vertical Box
        ├── Text Block  "CHRONICLE OF CHOICES" header 16pt
        ├── Scroll Box  [Decision Rows]
        │   └── [×6] Horizontal Box  per decision
        │       ├── Text Block  [Chapter Name]  12pt, width 180
        │       ├── Text Block  [Choice Made]   12pt, italic, fill
        │       └── Image  [True Ending Star]   20×20, visible if bTrueEndingEligible
        └── Button  "CLOSE"                    bottom-right
```

| BIE | What to implement |
|-----|-------------------|
| `OnChoicesReady(Entries, bTrueEndingEligible)` | Render 6 decision rows with chapter name + choice made; add True Ending indicator if eligible |
| `OnChoicesLogClosed()` | Close and return to pause menu |

---

### VCompanionQuickStatusWidget
**Blueprint name:** `WBP_CompanionQuickStatusWidget`  
**Content path:** `Content/UI/Companions/WBP_CompanionQuickStatusWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(33)`  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [left-center]  Companion Strip            pos (20, 80)  size 200×200
    └── Vertical Box  (spacing 6px)
        └── [×3] Horizontal Box  per companion
            ├── Image  [Portrait]             40×40
            └── Vertical Box
                ├── Text Block  [Name]        10pt
                ├── Progress Bar  [HP Bar]    120×8, green fill
                └── Horizontal Box  [Status Icons]  16×16 each, spacing 2px
```

| BIE | What to implement |
|-----|-------------------|
| `OnStatusReady(Entries)` | Build portrait strip for up to 3 active companions; show HP bar + status effect icons |
| `OnPortraitTapped(CompanionID)` | Navigate to that companion's character page |

---

### VCutsceneGalleryWidget
**Blueprint name:** `WBP_CutsceneGalleryWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneGalleryWidget`  
**Created by:** VPlayerController (pause menu) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Gallery Panel                  size 860×620
    └── Vertical Box
        ├── Text Block  [Screen Title]        bold 18pt
        ├── Separator
        ├── Scroll Box  [Scene Grid]          fill, built by OnGalleryListReady
        │   └── Uniform Grid Panel            columns 4 — locked entries show silhouette + "???"
        └── Button  "CLOSE"                   bottom-right
```

| BIE | What to implement |
|-----|-------------------|
| `OnGalleryListReady(Entries)` | Build scrollable grid; locked entries show silhouette + "???" |
| `OnScenePlaybackStarted(SceneID)` | Hide gallery UI while scene plays |
| `OnScenePlaybackFinished()` | Restore gallery UI |

---

### VSoundTestWidget
**Blueprint name:** `WBP_SoundTestWidget`  
**Content path:** `Content/UI/SoundTest/WBP_SoundTestWidget`  
**Created by:** VPlayerController (pause menu) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Sound Test Panel               size 860×620
    └── Vertical Box
        ├── Text Block  "SOUND TEST"          bold 18pt
        ├── Scroll Box  [Track List]          fill
        │   └── [×N] Horizontal Box  per track
        │       ├── Text Block  [Track Name]  13pt  (locked = "???")
        │       └── Button  [Play / Stop]
        └── Button  "CLOSE"
```

| BIE | What to implement |
|-----|-------------------|
| `OnTrackListReady(Entries)` | Build scrollable track list; locked tracks show "???" |
| `OnTrackStarted(TrackID)` | Highlight playing row; show stop button |
| `OnTrackStopped()` | Clear highlight; show play button |

---

### VPostGameStatsWidget
**Blueprint name:** `WBP_PostGameStatsWidget`  
**Content path:** `Content/UI/EndGame/WBP_PostGameStatsWidget`  
**Created by:** VPlayerController (post-credits) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Stats Panel                    size 860×620
    └── Vertical Box
        ├── Text Block  "ADVENTURE COMPLETE"  bold 20pt
        └── Scroll Box  [Stat Sections]
            └── [×5] Vertical Box  per section (Combat / Economy / Guild / World / Story)
                ├── Text Block  [Section Header]  bold 14pt, gold
                └── [×N] Horizontal Box  per stat row
                    ├── Text Block  [Stat Name]   12pt, width 280
                    └── Text Block  [Value]       12pt, right-align
```

| BIE | What to implement |
|-----|-------------------|
| `OnStatsReady(Rows)` | Build the 5-section stat display (Combat / Economy / Guild / World / Story) from the row array |

---

### VColorblindTestWidget
**Blueprint name:** `WBP_ColorblindTestWidget`  
**Content path:** `Content/UI/Accessibility/WBP_ColorblindTestWidget`  
**Created by:** VPlayerController (Accessibility Settings) → `AddToViewport(70)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Test Panel                     size 740×540
    └── Vertical Box
        ├── Text Block  "COLOUR MODE PREVIEW" header
        ├── Uniform Grid Panel  [Swatch Grid] 4 columns (one per mode), 8 rows (one per element)
        │   └── [×32] Overlay  per swatch
        │       ├── Image  [color block]      80×48, set from GetElementColorForMode() in NativeConstruct
        │       └── Text Block  [Element]     10pt, center
        ├── Horizontal Box  [Mode Buttons]    one per EVColorblindMode
        └── Button  "APPLY"                   calls ApplyPreviewMode(), visible only after selection
```
> Build the swatch grid in **NativeConstruct** (not a BIE) — call `GetElementColorForMode()` for all
> 32 combinations immediately and cache Image references. `OnPreviewModeChanged` only updates which
> row is highlighted, not all 32 colors.

| BIE | What to implement |
|-----|-------------------|
| `OnSwatchGridReady(Swatches)` | Build 4×8 swatch grid (4 modes, 8 elements); call `GetElementColorForMode()` for each cell |
| `OnPreviewModeChanged(Mode)` | Highlight the active mode row |
| `OnModeApplied(Mode)` | Dismiss or show confirmation |

---

### VCombatLogWidget
**Blueprint name:** `WBP_CombatLogWidget`  
**Content path:** `Content/UI/Combat/WBP_CombatLogWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(32)`; shown at combat start  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [left-center]  Log Panel                 pos (16, 80)  size 280×220
    └── Vertical Box
        ├── Button  [Scroll Up Arrow]         16px
        ├── Scroll Box  [Log Lines]           fill height, scrollbar hidden
        │   └── [×N] Text Block per entry     10pt, color-coded by type
        └── Button  [Scroll Down Arrow]       16px
```

**BlueprintCallable functions:**
- `NotifyScrollUp()` — wire to Scroll Up Arrow button OnClicked
- `NotifyScrollDown()` — wire to Scroll Down Arrow button OnClicked
- `NotifyScrollToNewest()` — wire to a "jump to latest" button if you add one
- `CanScrollUp()` → `bool` — pure; use in `OnScrollIndicatorChanged` to show/hide the up arrow
- `CanScrollDown()` → `bool` — pure; use in `OnScrollIndicatorChanged` to show/hide the down arrow
- `GetEntryCount()` → `int32` — pure

| BIE | What to implement |
|-----|-------------------|
| `OnLogRefreshed(Entries, bCanScrollUp, bCanScrollDown)` | **Clear Children** on Log Lines Scroll Box → **For Each Loop** over **Entries** (`TArray<FVCombatLogEntry>`) → body: **Create Widget** (Text Block or a small row widget) → **Set Text** from entry text → **Set Color and Opacity** based on entry type (damage = white, heal = green, status = yellow, break = purple) → **Add Child** to Scroll Box; then **Set Visibility** on Scroll Up Arrow (Visible if **b Can Scroll Up**, Hidden otherwise); same for Scroll Down Arrow |
| `OnScrollIndicatorChanged(bCanScrollUp, bCanScrollDown)` | **Set Visibility** on Scroll Up Arrow (**b Can Scroll Up** → Visible / Hidden); **Set Visibility** on Scroll Down Arrow (**b Can Scroll Down** → Visible / Hidden) |

---

### VAOEPreviewWidget
**Blueprint name:** `WBP_AOEPreviewWidget`  
**Content path:** `Content/UI/Combat/WBP_AOEPreviewWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(40)`; shown on AoE skill hover  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-center]  AoE Panel                  pos (-240, 90)  size 480×60
    └── Horizontal Box  [Target Portraits]
        └── [×N] Overlay  per target
            ├── Image  [Enemy Portrait]       48×48
            └── Text Block  [Projected DMG]   10pt, red, bottom-center of portrait
```

**BlueprintCallable functions:**
- `ShowAoEPreview(Targets)` — called by VBattleManager on AoE skill hover; `Targets` is `TArray<FVAOETargetPreview>`
- `HideAoEPreview()` — called on hover end or skill deselect
- `GetTotalEstimatedDamageMax()` → `int32` — pure; sum of all targets' max estimated damage; use for a totals label
- `GetShieldBreakCount()` → `int32` — pure; how many of the targeted enemies would have a shield layer broken
- `GetTargetCount()` → `int32` — pure; number of targets in the current preview

| BIE | What to implement |
|-----|-------------------|
| `OnAoEPreviewShown(Targets)` | **Clear Children** on Target Portraits Horizontal Box → **For Each Loop** over **Targets** (`TArray<FVAOETargetPreview>`) → body: **Create Widget** (WBP_AoETargetIcon) → **Set Brush from Texture** on portrait Image → **Set Text** on projected damage label (from `FVAOETargetPreview.EstimatedDamageMax`) → **Add Child**; optionally **Set Text** on a totals label using `GetTotalEstimatedDamageMax()` |
| `OnAoEPreviewHidden()` | **Clear Children** on Target Portraits Horizontal Box; hide the whole AoE Panel |

---

### VSkillPreviewWidget
**Blueprint name:** `WBP_SkillPreviewWidget`  
**Content path:** `Content/UI/Combat/WBP_SkillPreviewWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(31)`; shown on skill hover in combat  
**Input mode:** no change (non-interactive display panel)  
**Activation guard:** C++ only fires `OnPreviewRefreshed` when `EVBattleState == AwaitingInput` — the panel never appears outside the player's turn

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [right-center]  Preview Panel              pos (-300, -120)  size 280×240
    └── Vertical Box  (dark background, padding 12px, spacing 6px)
        ├── Text Block  [Damage Range]         bold 14pt, white  — "120 – 185"
        ├── Text Block  [Effectiveness]        11pt — "WEAK!" (green) / "RESIST" (dim) / ""
        ├── Separator
        ├── Text Block  [Shield Break]         11pt — "Breaks 2 Shield(s) — STAGGER"
        ├── Text Block  [Status Effect]        11pt — "Applies: Burn (2 turns)"
        ├── Text Block  [Heal Estimate]        11pt, teal — visible only for heal skills
        └── Text Block  [Reposition]           11pt — visible only for reposition skills
```
> Show this widget only when `IsPreviewVisible()` returns true. Hide it when `OnPreviewHidden` fires.

**BlueprintReadOnly properties:**
- `LastResult` — `FVSkillPreviewResult`; Break it to access all preview fields directly if needed

**BlueprintCallable functions (called by C++; do NOT call from Blueprint):**
- `ShowPreviewForSkill(Skill, Targets)` — C++ calls this on skill hover
- `HidePreview()` — C++ calls this on hover-end, menu close, or turn end
- `RefreshTargets(NewTargets)` — C++ calls this when target lock changes while same skill is hovered

**BlueprintPure getters (no exec pin — use these to populate Text Blocks):**
- `GetDamageRangeText()` → `FText` — returns formatted "MIN – MAX" using en-dash (e.g. "120 – 185"); empty for non-damage skills
- `GetElementEffectivenessText()` → `FText` — returns "WEAK!", "RESIST", or empty FText
- `GetBreakSummaryText()` → `FText` — returns "Breaks N Shield(s) — STAGGER" or "Breaks N Shield(s)" using em-dash; empty if no break

| BIE | What to implement |
|-----|-------------------|
| `OnPreviewRefreshed(Result)` | **Set Text** on Damage Range using `GetDamageRangeText()`; **Set Text** on Effectiveness using `GetElementEffectivenessText()` → **Branch** on it being empty → True: **Set Visibility** (Effectiveness label, Hidden) → False: Visible; **Branch** on `Result.bIsWeakness` → True: set label **Color and Opacity** to green → False (resist): dim gray; **Set Text** on Shield Break using `GetBreakSummaryText()` → **Branch** on empty → hide if blank; **Branch** on `Result.StatusEffect != None` → True: **Set Visibility** (Status label, Visible) + **Set Text** ("Applies: [Effect] ([Duration] turns)") → False: Hidden; **Branch** on `Result.HealEstimate > 0` → True: **Set Visibility** (Heal label, Visible) + **Set Text** ("+[N] HP") → False: Hidden; **Set Visibility** (Preview Panel, Visible) |
| `OnPreviewHidden()` | **Set Visibility** (Preview Panel, Hidden) |

---

### VHotbarWidget
**Blueprint name:** `WBP_HotbarWidget`  
**Content path:** `Content/UI/HUD/WBP_HotbarWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(30)`  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [bottom-center]  Hotbar Row              pos (-192, -20)  size 384×64
    └── Horizontal Box  (spacing 4px)
        └── [×6] WBP_HotbarSlot             60×60 each
```
Each `WBP_HotbarSlot` child:
```
Overlay
├── Image  [Item Icon]                        fill
├── Image  [Slot Border]                      fill, always visible
└── Text Block  [Quantity]                    bottom-right, 10pt
```
> `OnOpenAssignMenu` → CreateWidget(WBP_HotbarAssignWidget) → AddToViewport(31). Pass slot index before adding.

**BlueprintCallable functions:**
- `NotifySlotActivated(SlotIndex)` — call from WBP_HotbarSlot's button OnClicked to use the item in that slot
- `NotifyOpenAssignMenu(SlotIndex)` — call from a long-press or "assign" button to open the assign menu

| BIE | What to implement |
|-----|-------------------|
| `OnSlotUpdated(SlotIndex, ItemID, ItemCount)` | Find WBP_HotbarSlot at **Slot Index** → **Set Brush from Texture** on Item Icon Image (look up texture from VDataRegistry using **Item ID**); **Set Text** on Quantity Text Block using **Item Count** (hide if 0 or if item is not stackable) |
| `OnSlotItemUsed(SlotIndex, ItemID, RemainingCount)` | **Play Animation with Finished event → `Anim_SlotFlash`** on slot at **Slot Index** (create: slot Image Render Opacity 1→0.4→1, 0.15 s); then **Set Text** on Quantity label with **Remaining Count** |
| `OnHotbarShown()` | **Play Animation with Finished event → `Anim_HotbarFadeIn`** (create: Hotbar Row Render Opacity 0→1, 0.2 s) |
| `OnHotbarHidden()` | **Play Animation with Finished event → `Anim_HotbarFadeOut`** (create: Hotbar Row Render Opacity 1→0, 0.2 s) |
| `OnOpenAssignMenu(SlotIndex, InventoryItems)` | **Create Widget** (WBP_HotbarAssignWidget) → before **Add to Viewport(31)**: call a custom function on the assign widget to pass **Slot Index** and the **Inventory Items** array (`TArray<FVItemEntry>`) so it knows which slot it's configuring and what items to list |

---

### VControlLayoutWidget
**Blueprint name:** `WBP_ControlLayoutWidget`  
**Content path:** `Content/UI/Settings/WBP_ControlLayoutWidget`  
**Created by:** VPlayerController on controls-reference input → `AddToViewport(65)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Controls Panel                 size 640×520
    └── Vertical Box
        ├── Horizontal Box  [Device Tabs]
        │   ├── Button  "KEYBOARD / MOUSE"
        │   └── Button  "GAMEPAD"
        ├── Scroll Box  [Control Table]
        │   └── [×N] Horizontal Box  per binding
        │       ├── WBP_ButtonPromptWidget    40×40  (correct icon per device)
        │       └── Text Block  [Action Name] 13pt
        └── Button  "CLOSE"
```

| BIE | What to implement |
|-----|-------------------|
| `OnControlsReady(Entries, DeviceType)` | Build control reference table with correct button icons for device |
| `OnDeviceChanged(Entries, DeviceType)` | Rebuild with new device's icons |
| `OnControlsClosed()` | Close and return to settings |

---

### VUnveiledRankWidget
**Blueprint name:** `WBP_UnveiledRankWidget`  
**Content path:** `Content/UI/Quests/WBP_UnveiledRankWidget`  
**Created by:** VPlayerController (pause menu — Unveiled tab) → `AddToViewport(75)`  
**Input mode:** UI Only, show cursor

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Background Blur
└── [center]  Rank Panel                     size 500×380
    └── Vertical Box  (padding 24px, spacing 12px)
        ├── Image  [Rank Badge Art]           128×128, center
        ├── Text Block  [Rank Name]           bold 22pt, center
        ├── Separator
        ├── Progress Bar  [Marks to Next]     full width, 16px height
        ├── Text Block  "X marks — next at Y" 12pt, center
        └── Button  "CLOSE"
```

| BIE | What to implement |
|-----|-------------------|
| `OnRankDataReady(Progress, DisplayData)` | Show current rank badge, mark count, next rank threshold bar |
| `OnProgressUpdated(Progress)` | Use **Timeline `TL_MarksCount`** (float 0→1, 0.4 s) → **Update** pin: `Lerp(OldMarks, Progress.CurrentMarks, Alpha)` → `To Text (Int)` → **Set Text** on marks label; **Set Percent** on progress bar (Progress.CurrentMarks / Progress.NextThreshold) |
| `OnRankUp(Progress, DisplayData)` | **Set Brush from Texture** on Rank Badge Image (DisplayData → BadgeTexture); **Set Text** on Rank Name (DisplayData → RankName); **Play Sound 2D** (DisplayData → FanfareSound); **Play Animation → `Anim_RankUpFlash`** (create: Rank Badge Scale 1→1.3→1, 0.4 s + Render Opacity 0→1→1, same duration) |

---

### VCurrencyWidget
**Blueprint name:** `WBP_CurrencyWidget`  
**Content path:** `Content/UI/Economy/WBP_CurrencyWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(12)`  
**Input mode:** no change

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-left]  Currency Panel               pos (20, 20)  size 180×48
    └── Vertical Box
        ├── Horizontal Box  (Gold row)
        │   ├── Image  [Gold Icon]            20×20
        │   └── Text Block  [Gold Amount]     14pt
        └── Horizontal Box  (Marks row)
            ├── Image  [Mark Icon]            20×20
            └── Text Block  [Mark Amount]     12pt
```

| BIE | What to implement |
|-----|-------------------|
| `OnGoldDisplayUpdated(NewAmount, Delta)` | Store **New Amount** in a local variable for the Timeline target. Optionally flash **Delta** (positive = green "+N", negative = red "−N") in a separate float-in/out label. Use **Timeline `TL_GoldCount`** (float 0→1, 0.4 s) → **Update** pin: `Lerp(OldGold, NewAmount, Alpha)` (keep OldGold as a variable set just before Play) → `To Text (Int)` → **Set Text** on Gold Amount Text Block. After Timeline finishes, set OldGold = NewAmount. |
| `OnUnveiledMarksDisplayUpdated(NewAmount, Delta)` | Same pattern as gold. Use **Timeline `TL_MarksCount`** (0.3 s) → **Lerp(OldMarks, NewAmount, Alpha)** → **Set Text** on Mark Amount Text Block. |
| `OnCurrencyVisibilityChanged(bool)` | Show/hide widget |

---

### VLootComparisonWidget
**Blueprint name:** `WBP_LootComparisonWidget`  
**Content path:** `Content/UI/Inventory/WBP_LootComparisonWidget`  
**Created by:** WBP_InventoryWidget on hover (0.3 s delay) → `AddToViewport(52)`  
**Input mode:** no change (mouse-follow, non-interactive)

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-left]  Comparison Tooltip            pos set to cursor + offset each Tick  size 280×240
    └── Vertical Box  (dark panel, padding 12px)
        ├── Horizontal Box  [Header Row]
        │   ├── Text Block  [Equipped Name]   10pt, gray, left
        │   └── Text Block  [New Item Name]   10pt, white, right
        ├── Separator
        └── [×N] Horizontal Box  per stat row
            ├── Text Block  [Stat Name]       11pt, width 80
            ├── Text Block  [Equipped Value]  11pt, center, width 70
            └── Text Block  [Delta ▲/▼]       11pt, right, green=up / red=down
```
> Update Canvas Slot position in Tick or OnMouseMove to follow cursor. Clamp to screen edges.

| BIE | What to implement |
|-----|-------------------|
| `OnComparisonReady(Rows, EquippedName, NewItemName)` | Show comparison table with ▲/▼ indicators; show both item names at top |
| `OnComparisonHidden()` | Fade out and `RemoveFromParent` |

---

### VGuildQuestTimerWidget
**Blueprint name:** `WBP_GuildQuestTimerWidget`  
**Content path:** `Content/UI/Quests/WBP_GuildQuestTimerWidget`  
**Placement:** Child widget **inside WBP_QuestJournalEntryWidget** — NOT added to the viewport.  
Set Visibility to Hidden on non-guild or no-expiry entries.

**UMG Designer layout (inside the entry row):**
```
Horizontal Box  [at right end of the entry row, size 80×20]
├── Image  [clock icon]                       14×14
└── Text Block  [countdown "2h 14m"]          10pt
```

| BIE | What to implement |
|-----|-------------------|
| `OnTimerTick(Hours, Minutes, NormalizedRemaining)` | Update countdown text (e.g. "2h 14m"); drive progress bar fill |
| `OnWarningThresholdCrossed(RemainingSeconds)` | Switch timer to orange/red tint |
| `OnQuestExpired(QuestID)` | Show "EXPIRED" label; disable quest buttons |

---

### VLevelUpWidget
**Blueprint name:** `WBP_LevelUpWidget`  
**Content path:** `Content/UI/Progression/WBP_LevelUpWidget`  
**Created by:** VExperienceManager OnLevelUp (via BIE on WBP_HUD) → `AddToViewport(40)`  
**Input mode:** UI Only briefly; restore Game Only on dismiss

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [fill]    Dark Overlay                    opacity 0.5, black
└── [center]  Level-Up Panel                 size 460×360
    └── Vertical Box  (padding 20px)
        ├── Text Block  "LEVEL UP"            24pt, gold
        ├── Text Block  "Level [N]"           18pt
        ├── Separator
        ├── Scroll Box  [Stat Delta Rows]     max height 180px
        │   └── [×N] Horizontal Box
        │       ├── Text Block  [Stat Name]   12pt, width 120
        │       └── Text Block  [+N]          12pt, green, right-align
        ├── Text Block  [New Skill Name]      bold 14pt, visible only if skill unlocked
        └── Button  "CONTINUE"
```

**BlueprintReadOnly properties:**
- `CurrentResult` — `FVLevelUpResult`; Break it to access NewLevel, StatDeltas array, and UnlockedSkillNames array

**BlueprintCallable functions:**
- `InitializeForResult(InResult)` — called by C++ before the widget is shown; do NOT call from Blueprint
- `OnContinuePressed()` — call from the CONTINUE button OnClicked; C++ handles removing the widget and restoring input

> The `OnLevelUpDataReady` BIE fires immediately after C++ calls `InitializeForResult`. Wire your display logic there, not in Event Construct.

| BIE | What to implement |
|-----|-------------------|
| `OnLevelUpDataReady(Result)` | **Break** the **Result** pin → **Set Text** on "Level [N]" label using `Result.NewLevel`; **For Each Loop** over `Result.StatDeltas` → body: **Create Widget** (inline Horizontal Box or a simple row widget) → set stat name + "+N" value → **Add Child** to Stat Delta Scroll Box; **Branch** on `Result.UnlockedSkillNames.Num() > 0` → True: **Set Visibility** (New Skill label, Visible) + **Set Text** (first unlocked skill name); **Play Animation with Finished event → `Anim_LevelUpReveal`** (create: Level-Up Panel Render Opacity 0→1, 0.3 s + Scale 0.9→1.0 simultaneously) |
| `OnDismissRequested()` | **Play Animation with Finished event → `Anim_LevelUpDismiss`** (create: Level-Up Panel Render Opacity 1→0, 0.2 s) → **On Finished**: **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false |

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

1. **Content Browser** → navigate to the correct subfolder (e.g. `Content/Data/Items/`)
2. Right-click empty space → **Miscellaneous** → **Data Asset**
3. In the picker that appears, search for the parent class name (e.g. `VItemData`) → select it → click **Select**
4. The asset appears in the Content Browser — rename it immediately using the convention below (e.g. `DA_Item_Hearthvial`)
5. Double-click the asset to open its **Details** panel and fill in every field:
   - **FName / FText fields:** type the value directly
   - **Enum fields:** use the dropdown (e.g. `ItemType → Consumable`)
   - **Float/int fields:** type the numeric value
   - **Texture/Sound references:** click the dropdown → browse in the picker, or drag from Content Browser
   - **TArray fields:** click **+** for each element, then fill each one
   - **FName `ItemID`:** must match exactly the FName constant in the C++ namespace (e.g. `VItemIDs::Hearthvial` → type `Hearthvial` into the field)
6. Press **Save** (Ctrl+S) on the asset
7. Open `BP_DataRegistry` → **Class Defaults** → find the correct TArray (e.g. `AllItemAssets`) → click **+** → click the dropdown on the new element → browse to your new asset → select it → **Compile** + **Save**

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

**To assign on the Archon boss actor Blueprint:**
1. Open `Content/Characters/Enemies/Bosses/BP_Voryn` (or the relevant Archon Blueprint) in the Content Browser
2. Click **Class Defaults** in the toolbar
3. Find `Boss Dialogue Data` in the Details panel → click the dropdown → browse to `DA_BossDialogue_Voryn` → select it
4. **Compile** + **Save**

### Ambient Dialogue Bank DataAssets
**Parent class:** `UVAmbientDialogueBank`  
**Content path:** `Content/Data/Dialogue/AmbientBanks/`  
**Naming:** `DA_AmbientBank_<Archetype>_<Kingdom>`

Create 24 banks: 3 archetypes (Guard, Shopkeeper, Townsfolk) × 8 kingdoms.  
Each bank contains 3 `FVAmbientLine` entries with the text from `valdruun_dialogue_scripts.md`.  
**To assign on an NPC actor Blueprint:**
1. Open the NPC's Blueprint (e.g. `Content/Characters/NPCs/BP_Guard_Firstaria`)
2. Click **Class Defaults** in the toolbar
3. Find `Ambient Dialogue Bank Asset` → click the dropdown → browse to the matching bank (e.g. `DA_AmbientBank_Guard_Firstaria`) → select it
4. Find `Ambient Speaker ID` → type the NPC's SpeakerID FName (e.g. `Guard_Firstaria`)
5. **Compile** + **Save**

### Boss Phase DataAssets
**Parent class:** `UVBossSkillPhaseData`  
**Content path:** `Content/Data/Bosses/PhaseData/`  
**Naming:** `DA_BossPhase_<BossID>_Phase<N>`

For Voryn: `DA_BossPhase_Voryn_Phase2`, `DA_BossPhase_Voryn_Phase3`.  
**To assign on the Voryn boss actor Blueprint:**
1. Open `Content/Characters/Enemies/Bosses/BP_Voryn`
2. Click **Class Defaults** → find `Phase Data Assets` (a TArray)
3. Click **+** twice to add two elements
4. Element `[0]` dropdown → browse to `DA_BossPhase_Voryn_Phase2` → select it
5. Element `[1]` dropdown → browse to `DA_BossPhase_Voryn_Phase3` → select it
6. **Compile** + **Save**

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

Create one per kingdom (9 total) + any special locations (overworld, dungeons).

**To assign to BP_VAudioManager:**
1. Open `Content/Audio/BP_VAudioManager`
2. Click **Class Defaults** → find `All Regional Music Data` (TArray)
3. Click **+** for each entry → dropdown → browse to the asset (e.g. `DA_Music_Firstaria`) → select it
4. **Compile** + **Save**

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
2. If tier crosses a threshold, `OnApprovalTierChanged` fires (FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier)
3. No additional staging call is needed in the delegate handler — eligibility is evaluated automatically. The `MinApprovalTier`, prerequisite quest flags, and companion active checks are all baked into each `UVCampfireSceneData` DataAsset. `TriggerInnRestFromCurrentParty()` evaluates all conditions at inn-rest time and picks the first eligible unplayed scene.
4. Scene plays on next `UVCampfireSystem::TriggerInnRestFromCurrentParty()` call (inn rest)

**C++ delegate signature:**
```
OnApprovalTierChanged (FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier)
```
> Note: 3 parameters — `OldTier` AND `NewTier`. Your BP handler node will have three input pins. Wire all three.

**VCampfireSystem call sites:**
- `RegisterScene()`: Call in `AVValdruunGameMode::BeginPlay()` for all 32 approval scenes + 5 Phase 89 scenes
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
   - (No staging call needed — if conditions are met, `TriggerInnRestFromCurrentParty()` picks the scene automatically at inn rest)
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
        // No staging call needed — TriggerInnRestFromCurrentParty() evaluates all conditions
        // automatically at inn rest and plays the first eligible unplayed scene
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

## Part 9 — Viewport Z-Order Quick Reference

For debugging widget overlap issues. All per-widget layout trees are inline in Part 1.

| Z-order | Widget |
|---:|---|
| 8 | WBP_TurnOrderStrip (inside WBP_HUD) |
| 11 | WBP_CodexWidget |
| 12 | WBP_MemoryStoneWidget, WBP_CurrencyWidget |
| 15 | WBP_BestiaryWidget |
| 20 | WBP_AchievementWidget, WBP_CombatAdvisoryWidget |
| 25 | WBP_ShopWidget |
| 30 | WBP_HotbarWidget, WBP_InCombatSkillMenuWidget |
| 31 | WBP_SkillPreviewWidget |
| 32 | WBP_CombatLogWidget |
| 33 | WBP_CompanionQuickStatusWidget |
| 35 | WBP_QuestTrackerWidget |
| 38 | WBP_BanterWidget |
| 40 | WBP_AOEPreviewWidget, WBP_LevelUpWidget |
| 50 | WBP_InventoryWidget, WBP_SkillTreeWidget, Dialogue (≈50) |
| 52 | WBP_LootComparisonWidget |
| 55 | WBP_CraftingWidget |
| 60 | WBP_QuestJournalWidget, WBP_NarrativeChoicesLogWidget, WBP_CutsceneGalleryWidget, WBP_SoundTestWidget, WBP_PostGameStatsWidget |
| 65 | WBP_ControlLayoutWidget |
| 70 | WBP_ColorblindTestWidget |
| 75 | WBP_ZoneBiomeInfoPanel (inside WBP_WorldMapWidget) |
| 80 | WBP_ZoneTooltipWidget (inside WBP_WorldMapWidget), WBP_CascadeWidget |
| 90 | WBP_WorldMapWidget, WBP_CutsceneWidget |
| 95 | WBP_SubtitleWidget |
| 100 | WBP_ZoneTransitionWidget |
| 110 | WBP_ChapterAnnouncementWidget |
| 150 | WBP_TutorialWidget |
| 200 | WBP_GameOverWidget, WBP_LoadingScreenWidget, WBP_CreditsWidget |
| 300 | WBP_AccessibilityPreScreenWidget |

> Rule of thumb: **HUD layer = 0–40 | Full-screen menus = 50–75 | World overlays = 80–100 |
> System screens = 110–200 | First-boot = 300**.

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

---

## Part 8 — Combat & HUD Widgets

### VInCombatSkillMenuWidget

**Blueprint class:** `BP_VInCombatSkillMenuWidget`  
**Added:** Phase 33 (Pre-Confirm Skill Preview)

**Callables (wire to input/buttons):**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OpenSkillMenu` | `(ActiveCharacter, CurrentTarget)` | VBattleManager fires at AwaitingInput; VHUD calls this |
| `CloseSkillMenu` | `()` | On confirm, cancel, or turn end |
| `SetCurrentTarget` | `(NewTarget: AVBaseCharacter*)` | When target-lock changes during hover |
| `SetCombatEnemies` | `(Enemies: TArray<AVBaseCharacter*>)` | Once at battle start so AoE preview has all targets |
| `NotifySkillHovered` | `(HoveredSkillNode: UVSkillNode*)` | When d-pad/mouse moves over a skill slot |
| `NotifySkillConfirmed` | `(ConfirmedSkillNode: UVSkillNode*)` | When player presses confirm on a skill |
| `NotifySkillHoverCleared` | `()` | When cursor leaves all skill slots |

**BIEs (implement in Blueprint):**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnSkillMenuOpened` | `(ActiveCharacter: AVBaseCharacter*, bPreviewEnabled: bool)` | Show the skill list panel; set focus to first slot |
| `OnSkillMenuClosed` | `()` | Hide/remove the panel |
| `OnSkillPreviewReady` | `(bVisible: bool, PreviewData: FVSkillPreviewData)` | Show or hide the compact preview panel; `bVisible=false` when hover cleared |
| `OnSkillConfirmed` | `(ConfirmedSkillNode: UVSkillNode*)` | Play confirm animation, feed skill to BattleManager |

**FVSkillPreviewData key fields (read in `OnSkillPreviewReady`):**

| Field | Type | Use |
|-------|------|-----|
| `bIsDamageSkill` | bool | Show damage section |
| `EstimatedDamageMin/Max` | int32 | Display as "~XX – ~YY" |
| `DamageEstimateColor` | FLinearColor | Green=weakness, Red=resist, Gold=crit, White=neutral |
| `bIsElementWeakness/bIsElementResisted` | bool | Label override ("WEAK!" / "RESIST") |
| `ShieldInteractionText` | FText | e.g. "Breaks 1 [Ice] shield" |
| `AppliedStatusEffect` | EVStatusEffect | Show icon + duration when not None |
| `bIsHealingSkill` | bool | Show heal section |
| `EstimatedHealMin/Max` | int32 | Heal estimate range |
| `bIsReviveSkill` | bool | Show "Revives at 25% HP" label |
| `bIsBuffSkill` | bool | Show buff description line |
| `MPCost` | int32 | Show cost; red when `bCostsAllMP` |

---

### VSkillPreviewWidget (Phase 94)

**Blueprint class:** `BP_VSkillPreviewWidget`  
**ZOrder:** 31 (`SkillPreviewPanelZOrder`)

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowPreviewForSkill` | `(Skill: UVSkillNode*, Targets: TArray<AVBaseCharacter*>)` | On skill hover — **only when** `BattleState == AwaitingInput` |
| `HidePreview` | `()` | On navigate-away, menu close, turn end, or combat end |
| `RefreshTargets` | `(NewTargets: TArray<AVBaseCharacter*>)` | When target changes while same skill is hovered |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnPreviewRefreshed` | `(Result: FVSkillPreviewResult)` | Populate all preview panel labels; see helper getters below |
| `OnPreviewHidden` | `()` | Collapse/hide the preview panel |

**Helper getters (BlueprintPure — call after `OnPreviewRefreshed`):**

| Getter | Returns |
|--------|---------|
| `GetDamageRangeText()` | `"XX – YY"` (en-dash) |
| `GetElementEffectivenessText()` | `"WEAK!"`, `"RESIST"`, or empty |
| `GetBreakSummaryText()` | `"Breaks N Shield(s) — STAGGER"` (em-dash) or empty |

---

### VTurnOrderWidget

**Blueprint class:** `BP_VTurnOrderWidget`  
**Used by:** VHUD; created once at battle start and kept alive until `ClearBattle()`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `InitializeForBattle` | `(SortedCombatants: TArray<AVBaseCharacter*>)` | VBattleManager `OnTurnQueueUpdated` fires first time |
| `ClearBattle` | `()` | On victory, defeat, or escape |
| `NotifyCharacterDied` | `(DeadCharacter: AVBaseCharacter*)` | From BattleManager OnCharacterDied |
| `NotifyEnemySpawned` | `(NewEnemy: AVBaseCharacter*, InsertIndex: int32)` | Mid-battle spawns |
| `RefreshQueueOrder` | `()` | After Slow/SPD change reorders the queue |
| `RefreshAllPortraits` | `()` | After OnTurnBegun or OnTurnEnded |
| `RefreshIntentIcons` | `()` | At turn start; also after Hunter's Mark applied |
| `NotifyIntelligenceEarned` | `(EnemyCharacter: AVBaseCharacter*)` | After Hunter's Mark / Foresight / Bestiary unlock |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnQueueBuilt` | `(Portraits: TArray<UVTurnPortraitWidget*>)` | Add each portrait widget to the scroll box |
| `OnQueueCleared` | `()` | Remove all children from scroll box |
| `OnTurnAdvanced` | `(ActivePortrait: UVTurnPortraitWidget*)` | Slide top card off, shift remaining up, highlight new top |
| `OnPortraitRemoved` | `(RemovedPortrait: UVTurnPortraitWidget*)` | Fade and collapse the card |
| `OnPortraitInserted` | `(NewPortrait: UVTurnPortraitWidget*, InsertIndex: int32)` | Slide new card in at position |
| `OnQueueReordered` | `(ReorderedPortraits: TArray<UVTurnPortraitWidget*>)` | Re-parent all portrait widgets in new order |

**Setup:** Open `BP_VTurnOrderWidget` → **Class Defaults** → find `Turn Portrait Widget Class` → dropdown → browse to `BP_VTurnPortraitWidget` → select it → **Compile** + **Save**.

---

### VChainReactionWidget

**Blueprint class:** `BP_VChainReactionWidget`  
**Kept as persistent HUD instance; hide on `OnAllChainsDismissed`, don't destroy.**

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowChain` | `(ChainData: UVChainReactionData*)` | VBattleManager `OnChainFiredInBattle` delegate |
| `DismissAndShowNext` | `()` | Blueprint calls this at end of exit animation in `OnAutoDismiss` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnChainDataReady` | `(ChainData: UVChainReactionData*)` | Set element icons, chain name, banner color; play entrance animation |
| `OnAutoDismiss` | `()` | Play exit animation; **MUST** call `DismissAndShowNext()` when done |
| `OnAllChainsDismissed` | `()` | Hide the widget (don't destroy) |

**BlueprintReadOnly:** `NotificationDuration: float` — use as total duration for the countdown `UProgressBar`.

---

### VActiveBuffPanelWidget

**Blueprint class:** `BP_VActiveBuffPanelWidget`  
**Used in:** VCharacterPageWidget Tab 4

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `PopulateForCharacter` | `(Character: AVBaseCharacter*)` | When tab 4 opens |
| `RefreshFromCharacter` | `()` | After turn ends or buff/debuff changes |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnBuffPanelDataReady` | `(Buffs: TArray<FVActiveBuffEntry>, Debuffs: TArray<FVStatusEffectDisplayEntry>)` | Create one row per entry in each array; show "No active buffs" when `Buffs` is empty |
| `OnNullriftDataReady` | `(CurrentStacks, MaxStacks, bIsWarning, bIsFullyCorrupted)` | Update NullriftStack fill bar; amber at ≥3, crimson + "FULLY CORRUPTED" at 5 |

**Queries:** `HasAnyActiveEffects()`, `GetNullriftStacks()`, `GetNullriftMaxStacks()`.

---

### VDamageNumberWidget

**Blueprint class:** `BP_VDamageNumberWidget`  
**Pattern:** Pool-managed; call `ReturnToPool()` after animation, never `RemoveFromParent()`

**Callable:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowDamageNumber` | `(DamageValue, Type: EVDamageNumberType, Element: EVElementType, StatusEffectApplied=None)` | VBattleManager on hit resolve |
| `ReturnToPool` | `()` | Blueprint calls after float+fade animation completes |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnDamageNumberReady` | `()` | Read cached `DisplayValue`, `NumberType`, `DisplayColor`, `bIsNullDamage`, `StatusApplied` then play animation |
| `OnReadyForPool` | `()` | Pool manager reclaims the widget |

**BlueprintReadOnly fields set before `OnDamageNumberReady`:**
`DisplayValue`, `NumberType`, `HitElement`, `DisplayColor`, `bIsNullDamage`, `StatusApplied`

**Static color getters (BlueprintPure):** `GetElementDisplayColor(Element)`, `GetHealingColor()`, `GetCritColor()`, `GetMissColor()`

---

### VCombatRewardsWidget

**Blueprint class:** `BP_VCombatRewardsWidget`  
**Flow:** `ShowRewardsScreen()` → sections reveal in order → `TryDismiss()` → `RemoveFromParent()` inside `OnDismissConfirmed`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowRewardsScreen` | `(Stats: FVBattleStats, LootResults: TArray<FVLootResult>, XPData: TArray<FVCharacterXPData>)` | After VBattleManager Victory path |
| `NotifySkipHeld` | `(DeltaTime: float)` | Every tick while skip button held |
| `NotifySkipReleased` | `()` | When skip button released before threshold |
| `TryDismiss` | `()` | On confirm input; ignored until `CanDismiss()` is true |
| `NotifyXPBarComplete` | `(CharacterID: FName)` | Inside each `VXPBarWidget::OnXPBarAnimationComplete` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnRewardsScreenOpened` | `(Stats: FVBattleStats)` | Victory fanfare, show enemy names, difficulty banner |
| `OnSectionRevealed` | `(Section: EVRewardsSection)` | Animate panel slide-in for the new section |
| `OnItemsReady` | `(Results: TArray<FVLootResult>)` | Populate item rows (merge same ItemID) |
| `OnGoldCountUpComplete` | `(FinalGold: int32)` | Play coin "ding", stop updating gold text |
| `OnActiveXPBarsReady` | `(ActiveData: TArray<FVCharacterXPData>)` | Create `XPBarWidgetClass` per entry; bind `OnXPBarAnimationComplete → NotifyXPBarComplete(CharacterID)` |
| `OnBenchXPBarsReady` | `(BenchData: TArray<FVCharacterXPData>)` | Same pattern as active; show "100% XP" label |
| `OnBattleStatsReady` | `(Stats: FVBattleStats)` | Fill turns, Breaks, chains, Burst count labels |
| `OnReadyToDismiss` | `()` | Enable confirm button, play "Press any button" pulse |
| `OnDismissConfirmed` | `()` | Play close animation, call `RemoveFromParent()` when done |
| `OnSkipAnimationsTriggered` | `()` | Show all panels in final state; call `SkipToEnd()` on every XP bar |

**Queries:** `CanDismiss()`, `GetSkipHoldProgress()`, `GetCurrentSection()`, `GetDisplayGold()`, `GetLootResults()`, `GetBattleStats()`

**Setup:** Open `BP_VCombatRewardsWidget` → **Class Defaults** → find `XP Bar Widget Class` → dropdown → browse to `BP_VXPBarWidget` → select it → **Compile** + **Save**.

---

### VXPBarWidget

**Blueprint class:** `BP_VXPBarWidget`  
**Parent:** Spawned by VCombatRewardsWidget inside `OnActiveXPBarsReady` / `OnBenchXPBarsReady`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `InitializeForCharacter` | `(InData: FVCharacterXPData)` | Right after `CreateWidget` |
| `SkipToEnd` | `()` | Inside `VCombatRewardsWidget::OnSkipAnimationsTriggered` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnXPBarDataReady` | `(Data: FVCharacterXPData)` | Set name, portrait, level number; play entry animation |
| `OnLevelUpThresholdCrossed` | `(NewLevel: int32)` | Update level display; play flash/glow |
| `OnXPBarAnimationComplete` | `()` | Play settle animation; **call** `RewardsWidget->NotifyXPBarComplete(CachedData.CharacterID)` |

**Queries (bind to UProgressBar each tick):** `GetCurrentBarFill()`, `IsAnimationComplete()`, `IsBenchedCompanion()`

---

### VCombatLogWidget

**Blueprint class:** `BP_VCombatLogWidget`

**Callables (wire to scroll buttons):**

| Function | Signature |
|----------|-----------|
| `NotifyScrollUp` | `()` |
| `NotifyScrollDown` | `()` |
| `NotifyScrollToNewest` | `()` |

**BIEs:** `OnLogEntryAdded(Entry: FVCombatLogEntry, bCanScrollUp, bCanScrollDown)`, `OnScrollStateChanged(bCanScrollUp, bCanScrollDown)`

---

## Part 9 — Zone, Transition & Navigation Widgets

### VZoneTransitionWidget

**Blueprint class:** `BP_VZoneTransitionWidget`  
**Lifecycle:** `PopulateDisplayData()` → `BeginFadeOut()` → (streaming) → `BeginFadeIn()` → `OnTransitionComplete` → `RemoveFromParent()`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `PopulateDisplayData` | `(InZoneName: FText, InKingdomData: UVKingdomDisplayData*, bShowLoadingIcon=false)` | Before `BeginFadeOut` |
| `SetLoadingIndicatorVisible` | `(bVisible: bool)` | When streaming state changes |
| `BeginFadeOut` | `()` | Trigger on zone transition start |
| `BeginFadeIn` | `()` | After VZoneManager `OnZoneLevelReady` fires |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnScreenFullyBlack` | `()` | Cue to trigger level streaming |
| `OnTransitionComplete` | `()` | **Call `RemoveFromParent()`** |
| `OnPhaseChanged` | `(NewPhase: EVZoneTransitionPhase)` | Phase-specific animations |

**Queries (bind each tick):** `GetFadeAlpha()`, `GetCurrentPhase()`, `ShouldShowText()`, `ShouldShowLoadingIndicator()`, `GetZoneName()`, `GetKingdomDisplayData()`, `GetTextDisplayProgress()`

---

### VLoadingScreenWidget

**Blueprint class:** `BP_VLoadingScreenWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `BeginLoad` | `(InZoneName: FText, InKingdomData: UVKingdomDisplayData*)` | Before AddToViewport |
| `NotifyLoadComplete` | `()` | From level streaming completion callback |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnLoadReadyToClose` | `()` | Begin fade-out, then `RemoveFromParent()` |
| `OnTipChanged` | `(NewTip: FText)` | Fade-in tip text animation |

**Queries:** `GetCurrentTip()`, `GetDestinationZoneName()`, `GetKingdomDisplayData()`, `GetLoadProgressNormalized()` (bind to bottom progress bar), `IsReadyToClose()`

---

### VChapterAnnouncementWidget

**Blueprint class:** `BP_VChapterAnnouncementWidget`  
**Lifecycle:** `BeginAnnouncement()` → tick phases automatically → `OnAnnouncementComplete` → `RemoveFromParent()`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `BeginAnnouncement` | `(InChapterData: UVChapterData*, bInIsFirstVisit: bool)` | After `AddToViewport()` |
| `NotifySkipInputHeld` | `(DeltaTime: float)` | Every tick while face button held (no-op on first visit) |
| `NotifySkipInputReleased` | `()` | When face button released |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnPhaseChanged` | `(NewPhase: EVAnnouncementPhase)` | Trigger phase-specific UMG animations |
| `OnScreenFullyBlack` | `()` | Additional setup (icon position init) |
| `OnHoldPhaseBegin` | `()` | Finale only: begin 9-symbol converge animation |
| `OnAnnouncementComplete` | `()` | **Must** call `VAudioManager::SetCurrentKingdom()` then `RemoveFromParent()` |

**Queries (bind each tick):** `GetOverlayAlpha()`, `GetIconAlpha()`, `GetNumberAlpha()`, `GetTitleAlpha()`, `GetSubtitleAlpha()`, `GetSkipProgress()`

**Content getters:** `GetChapterNumberText()`, `GetChapterTitleText()`, `GetChapterSubtitleText()`, `GetCurrentKingdomIconSet()`, `GetChapterTextColor()`, `ShouldShowContent()`, `ShouldShowSkipIndicator()`

---

### VFastTravelWidget

**Blueprint class:** `BP_VFastTravelWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `Open` | `()` | From world map |
| `OpenFromInn` | `()` | From inn (sets `bInnFreeTravel=true`, no charge consumed) |
| `ConfirmTravel` | `(ZoneID: FName) → bool` | Player activates confirmation panel; returns false if validation fails |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `PopulateDestinationList` | `()` | Iterate `CachedDestinations` and create row widgets |
| `UpdateChargeDisplay` | `()` | Read `CachedCurrentCharges / CachedMaxCharges`; hide when `bInnFreeTravel` |
| `ShowConfirmationPanel` | `(Entry: FVFastTravelEntry)` | Show destination name + Confirm/Cancel; label "Free" when `bInnFreeTravel` |
| `DismissConfirmationPanel` | `()` | Called by Cancel; return focus to list |

**Delegates (BlueprintAssignable):**
- `OnDestinationSelected` — bind to call `ShowConfirmationPanel()`
- `OnFastTravelConfirmed(ZoneID)` — bind in WorldMap/PlayerController to load level

---

### VMinimapWidget

**Blueprint class:** `BP_VMinimapWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `SetMinimapVisible` | `(bVisible: bool)` | True in Exploration; false in Combat/Cutscene/Menu |
| `SetCurrentKingdom` | `(KingdomID: FName)` | When player enters a new region |
| `SetMinimapScale` | `(NewScale: float)` | From Settings widget |
| `SetActiveQuestObjectivePosition` | `(WorldPos: FVector)` | When quest objective changes; pass `FVector::ZeroVector` to clear |
| `RegisterMarker` | `(Marker: FVMinimapMarker)` | Actor `BeginPlay` |
| `UnregisterMarker` | `(MarkerID: FName)` | Actor `EndPlay` |
| `UpdateMarkerPosition` | `(MarkerID: FName, NewPosition: FVector)` | Every tick for moving actors |
| `SetMarkerVisible` | `(MarkerID: FName, bNewVisible: bool)` | Chest opened, enemy in safe zone, etc. |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnMinimapVisibilityChanged` | `(bNowVisible: bool)` | Show/hide animation |
| `OnMinimapTick` | `()` | Every tick: call `WorldToMinimapPosition()` per marker, update arrows, time indicator, tint |
| `OnKingdomChanged` | `(NewKingdomID: FName, TargetTint: FLinearColor)` | Start background tint animation |

**Key tick getters:** `WorldToMinimapPosition(WorldPos) → FVector2D`, `IsPositionInMinimapRange(WorldPos)`, `GetBearingToPosition(WorldPos)`, `GetNormalizedTimeOfDay()`, `GetCurrentTimeZone()`

---

## Part 10 — Menu & UI Screen Widgets

### VMainMenuWidget

**Blueprint class:** `BP_VMainMenuWidget`

**Button callables (wire to `OnClicked`):**

| Button | Callable |
|--------|----------|
| New Game | `OnNewGamePressed()` |
| Continue | `OnContinuePressed()` (disabled when `bHasAnySave=false`) |
| Load Game | `OnLoadGamePressed()` |
| Settings | `OnSettingsPressed()` |
| Quit | `OnQuitPressed()` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OpenSaveLoadScreen` | `()` | Create and show VSaveLoadWidget in Load mode |
| `OpenSettingsScreen` | `()` | Create and show VSettingsWidget |
| `OnSaveStateChecked` | `(bHasSave: bool)` | Set Continue button's `IsEnabled` |

**ReadOnly:** `bHasAnySave: bool`, `MostRecentSaveSlot: int32` (−1 when no saves)

---

### VPauseMenuWidget

**Blueprint class:** `BP_VPauseMenuWidget`

**Button callables:**

| Button | Callable |
|--------|----------|
| Resume | `OnResumePressed()` |
| Save Game | `OnSaveGamePressed()` |
| Load Game | `OnLoadGamePressed()` |
| Settings | `OnSettingsPressed()` |
| Quit to Menu | `OnQuitToMenuPressed()` |
| Dialog "Save" | `SaveAndReturnToMenu()` |
| Dialog "Don't Save" | `ReturnToMenuWithoutSaving()` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OpenSaveScreen` | `()` | Show VSaveLoadWidget in Save mode |
| `OpenLoadScreen` | `()` | Show VSaveLoadWidget in Load mode |
| `OpenSettingsScreen` | `()` | Show VSettingsWidget |
| `ShowUnsavedChangesDialog` | `()` | Offer Save / Don't Save / Cancel; wire Yes→`SaveAndReturnToMenu`, No→`ReturnToMenuWithoutSaving` |

**ReadOnly:** `bHasUnsavedChanges: bool`

---

### VSaveLoadWidget

**Blueprint class:** `BP_VSaveLoadWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OnSlotSelectedForSave` | `(SlotIndex: int32)` | Player clicks slot in Save mode |
| `OnSlotSelectedForLoad` | `(SlotIndex: int32)` | Player clicks slot in Load mode |
| `ConfirmOverwrite` | `(SlotIndex: int32)` | Player confirms overwrite dialog |
| `OnDeleteSlotPressed` | `(SlotIndex: int32)` | Delete button on slot |
| `ConfirmDeleteSlot` | `(SlotIndex: int32)` | Player confirms delete dialog |
| `OnCancelPressed` | `()` | Back / Cancel button |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `PopulateSlots` | `(Slots: TArray<FVSaveSlotDisplayData>)` | Build 4 slot rows |
| `ShowOverwriteConfirmation` | `(SlotIndex: int32)` | "Overwrite?" dialog; wire Yes→`ConfirmOverwrite`, Cancel→dismiss |
| `ShowDeleteConfirmation` | `(SlotIndex: int32)` | "Delete?" dialog; wire Yes→`ConfirmDeleteSlot`, Cancel→dismiss |
| `OnSaveSuccess` | `(SlotIndex: int32)` | Brief "Saved" toast |
| `OnSaveFailed` | `(SlotIndex: int32)` | Error message |

**ReadOnly:** `SlotDisplayData: TArray<FVSaveSlotDisplayData>`

---

### VSettingsWidget

**Blueprint class:** `BP_VSettingsWidget`

**Callables (wire to controls):**

| Function | Signature |
|----------|-----------|
| `SetPendingDifficulty` | `(NewDifficulty: EVDifficulty)` |
| `SetPendingColorblindMode` | `(NewMode: EVColorblindMode)` |
| `SetPendingTextSize` | `(NewSize: EVTextSize)` |
| `SetPendingSubtitles` | `(bEnabled: bool)` |
| `SetPendingReducedVFX` | `(bEnabled: bool)` |
| `SetPendingDayLength` | `(Minutes: int32)` — 24/48/72 only |
| `SetPendingCombatSpeed` | `(Multiplier: float)` — valid: 1.0/1.5/2.0/3.0 |
| `SetPendingDialogueSpeed` | `(Multiplier: float)` — valid: 0.0/1.0/1.5/2.0 |
| `SetPendingOverworldSpeed` | `(Multiplier: float)` — valid: 1.0/1.5/2.0 |
| `SetPendingCutsceneSpeed` | `(Multiplier: float)` — valid: 1.0/1.5/2.0 |
| `ResetSpeedToDefault` | `()` — resets all four to 1.0 |
| `ApplyAndSave` | `()` — Confirm button |
| `RevertChanges` | `()` — Cancel button |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `PopulateControls` | `(CurrentSettings: FVSettingsSaveData)` | Pre-fill all controls from saved settings |
| `OnSettingsApplied` | `()` | Close the overlay |
| `OnSettingsReverted` | `(InOriginalSettings: FVSettingsSaveData)` | Reset all controls to original values |
| `OnSpeedSettingsReset` | `()` | Reset all four speed toggle buttons to 1× display |

**ReadOnly:** `PendingSettings: FVSettingsSaveData`, `OriginalSettings: FVSettingsSaveData`

---

## Part 11 — Inn, Loot & Progression Widgets

### VInnRestSequenceWidget

**Blueprint class:** `BP_VInnRestSequenceWidget`  
**Lifecycle:** `BeginInnRest()` → player responses → notify functions → `OnSequenceComplete`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `BeginInnRest` | `(InCostGold: int32, InInnDisplayName: FText)` | `VInnInteractable::Interact_Implementation` |
| `AbortSequence` | `()` | If player enters combat or gold deduct fails |
| `NotifyCostConfirmed` | `()` | Dialog `OnConfirmed` |
| `NotifyCostCancelled` | `()` | Dialog `OnCancelled` |
| `NotifyRestAnimationComplete` | `()` | End of blackout animation |
| `NotifyCampfireSceneComplete` | `()` | Scene renderer signals completion |
| `NotifyCompanionSwapComplete` | `()` | VPartySwapWidget closed |
| `NotifyTacticalAdvisoryDismissed` | `()` | VCombatAdvisoryWidget dismissed |
| `NotifySaveOfferComplete` | `()` | Save dialog closed (accept or skip) |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnPlayRestAnimation` | `()` | Play blackout/fade; call `NotifyRestAnimationComplete()` when done |
| `OnPlayCampfireScene` | `(SceneID: FName)` | Show campfire overlay, play scene; call `NotifyCampfireSceneComplete()` |
| `OnShowCompanionSwap` | `()` | Open VPartySwapWidget; call `NotifyCompanionSwapComplete()` when closed |
| `OnShowTacticalAdvisory` | `(ZoneID: FName)` | Show VCombatAdvisoryWidget; call `NotifyTacticalAdvisoryDismissed()` when dismissed |
| `OnShowSaveOffer` | `()` | "Save game?" dialog; call `NotifySaveOfferComplete()` on response |
| `OnSequenceComplete` | `()` | Hide widget, return to exploration HUD |
| `OnSequenceAborted` | `()` | Hide widget, restore previous UI state |

**Queries:** `GetCurrentStep()`, `GetInnCostGold()`, `WasCampfireSceneTriggered()`

---

### VLootResultWidget

**Blueprint class:** `BP_VLootResultWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `PopulateFromBattleSummary` | `()` | After combat ends (non-incremental mode) |
| `AppendLootEntry` | `(Result: FVLootResult)` | When `bIncrementalMode=true` and `OnLootGranted` fires |
| `OnContinuePressed` | `()` | Continue button |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnEntryAppended` | `(Result: FVLootResult, TotalGoldSoFar: int32)` | Add row to scroll box |
| `OnAllEntriesPopulated` | `()` | Show completed widget |
| `OnLootResultDismissed` | `()` | Play close animation, then `RemoveFromParent()` |

**Queries:** `GetDisplayTotalGold()`, `GetDisplayTotalUnveiledMarks()`, `GetDisplayedResults()`, `HasAnyLoot()`, `HasAnyUnveiledMarks()`

**Setup:** `bIncrementalMode: bool` — set before `AddToViewport()`

---

### VLevelUpWidget

**Blueprint class:** `BP_VLevelUpWidget`

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnLevelUpDataReady` | `(Result: FVLevelUpResult)` | Populate stat gain labels, new skills list; play entry animation |
| `OnDismissRequested` | `()` | C++ triggers auto-dismiss; Blueprint plays exit animation |

**Callable:** `OnContinuePressed()` — wire to Continue/Confirm button; feeds back to `VCombatRewardsWidget::NotifyXPBarComplete`.

---

### VStatBreakdownWidget

**Blueprint class:** `BP_VStatBreakdownWidget`  
**Used in:** VCharacterPageWidget stat rows

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `PopulateForStat` | `(Character: AVBaseCharacter*, StatID: EVCharacterStatID)` | When player taps a stat row |
| `Collapse` | `()` | Tap same row again, or tap another widget |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnBreakdownReady` | `(StatName: FText, FinalValue: float, Lines: TArray<FVStatBreakdownLine>)` | Create one row per entry in `Lines` |
| `OnBreakdownCollapsed` | `()` | Play close animation |

**Queries:** `GetCurrentStat()`, `IsExpanded()`

---

## Part 12 — Crafting, Equipment & Party Widgets

### VCraftingWidget

**Blueprint class:** `BP_VCraftingWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OpenCrafting` | `(Character: AVBaseCharacter*)` | After `AddToViewport()` |
| `CloseCrafting` | `()` | Back/close button |
| `SwitchDisciplineTab` | `(NewTab: EVCraftingTab)` | Tab button `OnClicked` |
| `NotifyRecipeSelected` | `(RecipeID: FName)` | Recipe row selected |
| `NotifyCraftPressed` | `()` | Craft button |
| `NotifyEnhanceWeaponPressed` | `(WeaponData: UVWeaponData*)` | Enhancement tab weapon slot selected |
| `NotifyEnhanceArmorPressed` | `(ArmorData: UVArmorData*)` | Enhancement tab armor slot selected |
| `NotifyEnhanceConfirmed` | `()` | Enhance confirm button |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnRecipeListReady` | `(Recipes: TArray<FVRecipeDisplayData>)` | Build scrollable recipe list |
| `OnRecipeDetailReady` | `(RecipeDetail: FVRecipeDisplayData)` | Populate right-hand detail panel |
| `OnCraftSuccess` | `(CraftedRecipeID: FName)` | Play animation, refresh list |
| `OnCraftFailed` | `(Reason: FText)` | Brief HUD flash with reason |
| `OnEnhancementTabOpened` | `()` | Show equipped item slots for selection |
| `OnEnhancementDataReady` | `(EnhancementData: FVEnhancementDisplayData)` | Populate enhancement detail panel |

**Queries:** `GetActiveTab()`, `HasSelectedRecipe()`

---

### VEquipmentWidget

**Blueprint class:** `BP_VEquipmentWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OpenForCharacter` | `(Character: AVBaseCharacter*)` | After `AddToViewport()` |
| `Close` | `()` | Back button |
| `NotifySlotSelected` | `(EquipSlot: EVEquipmentSlot)` | Slot icon clicked |
| `NotifyItemHovered` | `(WeaponData: UVWeaponData*, ItemData: UVItemData*)` | Hover over item in filtered list |
| `NotifyItemUnhovered` | `()` | Cursor leaves item |
| `NotifyArmorHoveredWithData` | `(ArmorData: UVArmorData*)` | Hover armor in filtered list (Phase 77) |
| `NotifyEquipConfirmed` | `(WeaponData: UVWeaponData*, ItemData: UVItemData*)` | Player confirms equip |
| `NotifyUnequipConfirmed` | `()` | Player confirms unequip |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnSlotsRefreshed` | `()` | Re-query `GetEquippedWeapon/Item()` for all 4 slots |
| `OnInventoryFiltered` | `(EquipSlot, FilteredWeapons, FilteredItems)` | Build filtered inventory list |
| `OnStatComparisonReady` | `(ComparisonRows: TArray<FVStatComparisonRow>)` | Show comparison panel |
| `OnStatComparisonCleared` | `()` | Hide comparison panel |
| `OnArmorHovered` | `(ArmorItemID: FName)` | Show armor comparison (same panel as `OnStatComparisonReady`) |
| `OnLockedSlotClicked` | `()` | Show "Requires Level 5" tooltip |
| `OnEquipFailed` | `(Reason: FText)` | Brief HUD flash |
| `OnWidgetClosed` | `()` | Play close animation |

**Queries:** `GetEquippedWeapon(Slot)`, `GetEquippedItem(Slot)`, `GetEquippedArmor(Slot)`, `IsSlotLocked(Slot)`, `GetActiveSlot()`, `HasActiveSlot()`

---

### VFormationWidget

**Blueprint class:** `BP_VFormationWidget`  
**Pattern:** Register slot widgets from Blueprint, then use click/drag events to drive grid state

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OpenFormationScreen` | `(EncounterData: UVEncounterData*)` | Pass null for pause-menu open |
| `ConfirmFormation` | `()` | Confirm button |
| `SkipFormation` | `()` | Skip button |
| `CancelFormation` | `()` | Back button (pause-menu only) |
| `RegisterSlotWidget` | `(InSlot: UVFormationSlotWidget*, Row: EVBattleRow, Column: int32)` | Called inside `OnFormationScreenOpened` per slot |
| `HandleSlotClicked` | `(Row: EVBattleRow, Column: int32, CharacterID: FName)` | From slot widget click |
| `HandleDragDrop` | `(Column: int32, SourceRow: EVBattleRow, TargetRow: EVBattleRow)` | Drag-drop complete |
| `MoveFocusByDelta` | `(DeltaRow: int32, DeltaColumn: int32)` | D-pad input |
| `ConfirmFocusedSlot` | `()` | Confirm button on gamepad |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnFormationScreenOpened` | `(FormationEntries: TArray<FVFormationEntry>)` | Create 9 slots, call `RegisterSlotWidget` per slot, populate cards |
| `OnFormationRowChanged` | `(MovedCharacterID, FromRow, ToRow, SwappedCharacterID)` | Animate card slide |
| `OnFocusCellChanged` | `(NewRow: EVBattleRow, NewColumn: int32)` | Move focus ring |

**Delegates (BlueprintAssignable):** `OnFormationConfirmed`, `OnFormationSkipped`, `OnFormationCancelled`

**Queries:** `GetFocusedRow()`, `GetFocusedColumn()`, `GetCurrentFormation()`, `GetRecommendedRowForClass(ClassType)` (static)

---

### VPartySwapWidget

**Blueprint class:** `BP_VPartySwapWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `SetZoneAdvisoryContext` | `(ZoneID: FName)` | **Before** `OpenSwapScreen()` |
| `OpenSwapScreen` | `()` | After `AddToViewport()` and zone context set |
| `ConfirmSwap` | `()` | Confirm button |
| `CancelSwap` | `()` | Cancel / Back button |
| `HandleCardClicked` | `(ClickedCompanionID: FName)` | Card `OnClicked` (two-click swap flow) |
| `HandleDragDrop` | `(DraggedID: FName, TargetID: FName, bDroppedOnEmptySlot: bool)` | Drag-drop completion |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnSwapScreenOpened` | `(ActiveCards, BenchCards)` | Animate screen open; lay out cards |
| `OnPendingSwapOccurred` | `(CompanionA: FName, CompanionB: FName)` | Visually move cards to new positions |
| `OnCardSelected` | `(InSelectedCompanionID: FName)` | Draw selection ring |
| `OnSelectionCleared` | `()` | Remove all selection rings |
| `OnSwapConfirmed` | `()` | Close widget, resume inn flow |
| `OnSwapCancelled` | `()` | Close widget |
| `OnAdvisoryContextSet` | `(ZoneID: FName, Recommendations: TArray<FVCompanionRecommendation>)` | Show "Recommended for zone" banner |
| `OnAdvisoryContextUnavailable` | `()` | Hide advisory banner |

**Setup:** Open `BP_VPartySwapWidget` → **Class Defaults**:
- `Companion Card Widget Class` → dropdown → browse to `BP_VCompanionCard` → select it
- `Display Data Assets` (TMap) → click **+** 8 times, one per companion:
  - Key: `Keth` → Value: `DA_CompanionDisplay_Keth`
  - Key: `Seriva` → Value: `DA_CompanionDisplay_Seriva`
  - Key: `BrotherVoss` → Value: `DA_CompanionDisplay_Voss`
  - Key: `Sylara` → Value: `DA_CompanionDisplay_Sylara`
  - Key: `Cassin` → Value: `DA_CompanionDisplay_Cassin`
  - Key: `Talvara` → Value: `DA_CompanionDisplay_Talvara`
  - Key: `EssaWindcall` → Value: `DA_CompanionDisplay_Essa`
  - Key: `Davan` → Value: `DA_CompanionDisplay_Davan`
- **Compile** + **Save**

---

## Part 13 — Utility & Secondary Widgets

### VConfirmationDialogWidget

**Blueprint class:** `BP_VConfirmationDialogWidget`  
**Pattern:** Reusable modal; caller binds `OnConfirmed` / `OnCancelled` delegates before `ShowDialog()`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowDialog` | `(InTitle: FText, InDescription: FText, InCostLabel: FText, InCostAmount: int32, bPlayerCanAfford: bool)` | Before action that needs confirmation |
| `HideDialog` | `()` | External dismiss (e.g. combat interrupt) |
| `NotifyConfirmed` | `()` | Confirm button `OnClicked` |
| `NotifyCancelled` | `()` | Cancel button / Back / Escape |

**ReadOnly:** `DialogTitle`, `DialogDescription`, `CostLabel`, `CostAmount`, `bCanAfford`, `bIsOpen`

**Delegates (BlueprintAssignable):** `OnConfirmed`, `OnCancelled`

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnDialogShown` | `()` | Populate text blocks from ReadOnly props; set Confirm `IsEnabled` from `bCanAfford`; play modal enter animation |
| `OnDialogHidden` | `()` | Play modal exit animation; restore focus to previous widget |

---

### VLoreItemReaderWidget

**Blueprint class:** `BP_VLoreItemReaderWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `OpenReader` | `(ItemData: UVItemData*)` | When player interacts with a readable item |
| `CloseReader` | `()` | Close button |
| `GoToNextPage` | `()` | Next page button |
| `GoToPreviousPage` | `()` | Prev page button |
| `GoToPage` | `(TargetPage: int32)` | Direct page jump |
| `EnableAutoAdvance` | `(DelaySeconds: float)` | Short single-page notes only |
| `CancelAutoAdvance` | `()` | Player interaction while timer running |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnReaderOpened` | `(Title: FText, Author: FText, bMultiPage: bool)` | Animate parchment in; show/hide nav arrows |
| `OnPageTurned` | `(NewPage: int32, TotalPgs: int32)` | Update body text widget with `GetCurrentPageText()`; animate page turn |
| `OnReaderClosed` | `()` | Play close animation; call `RemoveFromParent()` |

**Queries:** `GetCurrentPageText()`, `GetCurrentPage()`, `GetTotalPages()`, `GetPageProgress()`, `IsOnLastPage()`, `IsOnFirstPage()`, `GetAutoAdvanceProgress()`

---

### VTutorialWidget

**Blueprint class:** `BP_VTutorialWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowTutorial` | `(TutorialData: UVTutorialData*)` | When tutorial system flags a new entry |
| `Dismiss` | `()` | Dismiss button (Tier 1: required; Tier 2: optional if auto-dismiss) |
| `HoldCurrentHint` | `()` | Player presses "hold" on a Tier 2 hint to stop auto-dismiss |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnTutorialShown` | `(TutorialData: UVTutorialData*, bAutoDissmiss: bool)` | Animate toast card in; populate text/icon |
| `OnTutorialDismissed` | `()` | Animate toast card out; call `RemoveFromParent()` if `GetQueueCount()==0` |

**Queries:** `IsTutorialShowing()`, `GetCurrentTutorial()`, `GetCurrentTitle()`, `GetCurrentBodyText()`, `IsAutoDissmiss()`, `GetAutoDismissProgress()` (bind to progress bar), `GetQueueCount()`

---

### VTrueEndingWidget

**Blueprint class:** `BP_VTrueEndingWidget`  
**Used in:** Pause menu True Ending checklist panel; binds to `UVTrueEndingTracker::OnConditionsChanged`

**BIEs (one per checklist row — implement in Blueprint):**

| Event | Params | Purpose |
|-------|--------|---------|
| `UpdateRowEmber` | `(bComplete: bool)` | "A soldier's name remembered." — Kael's Ember |
| `UpdateRowBonds` | `(bComplete: bool)` | "Bonds forged across the journey." — ≥2 Bond companions |
| `UpdateRowDossier` | `(bComplete: bool)` | "Truth shared without walls." — Noxvael dossier delivered |
| `UpdateRowPathClear` | `(bComplete: bool)` | "The path made clear." — Path C chosen |

> **Note:** All four `UpdateRow*` BIEs fire whenever any condition changes (bound to `OnConditionsChanged`). Blueprint checks the `bComplete` param to show checkmark vs. empty icon.

---

### VCombatAdvisoryWidget

**Blueprint class:** `BP_VCombatAdvisoryWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowAdvisory` | `(Advisory: FVCombatAdvisory)` | Before encounter; call from VInnRestSequenceWidget `OnShowTacticalAdvisory` |
| `DismissAdvisory` | `()` | Auto-dismiss timer or player skip |
| `TogglePin` | `()` | Pin button to pause auto-dismiss |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnAdvisoryShown` | `(Advisory: FVCombatAdvisory)` | Populate enemy name, element icons, threat level |
| `OnAdvisoryDismissed` | `()` | Fade-out animation; call `RemoveFromParent()` |
| `OnPinStateChanged` | `(bNewPinnedState: bool)` | Show/hide pin icon; pause/resume progress bar |

**Queries:** `GetDismissProgress()` (bind to progress bar), `IsShowing()`, `IsPinned()`, `GetCurrentAdvisory()`

---

### VCompanionRecommendationWidget

**Blueprint class:** `BP_VCompanionRecommendationWidget`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowRecommendationsForZone` | `(ZoneID: FName)` | On zone enter or from inn swap screen |
| `NotifyDismissed` | `()` | Dismiss button |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnRecommendationsReady` | `(Recommendations: TArray<FVCompanionRecommendation>, MatchState: EVPartyMatchState, MatchStateText: FText)` | Create up to 3 companion rows with scores; show match badge |
| `OnDismissed` | `()` | Play close animation; hide widget |

**Queries:** `IsPanelShowing()`, `GetActiveZoneID()`

---

### VCharacterCreationWidget

**Blueprint class:** `BP_VCharacterCreationWidget`

**Button callables:**

| Button | Callable |
|--------|----------|
| Next / Confirm | `OnNextPressed()` |
| Back | `OnBackPressed()` (hidden on Screen 1) |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnCreationWidgetReady` | `()` | Create and position all sub-widgets (preview, race, class, weapon, origin panels) |
| `OnScreenTransitioned` | `(NewScreen: EVCreationScreen)` | Slide/fade correct right-panel sub-widget into view |
| `OnCreationFinished` | `()` | Play close animation; call `RemoveFromParent()`; trigger `VCreationPreviewWidget::TriggerShadowResolve()` |

**Queries:** `CanProceedNow()` (bind to Next button `IsEnabled`), `ShouldShowBackButton()`, `GetCurrentScreen()`

---

## Part 14 — Economy & Story Widgets

### VTradeWidget (Fettlewick)

**Blueprint class:** `BP_VTradeWidget`  
**Extends VShopWidget** — all VShopWidget BIEs apply; additional Fettlewick-specific API below

**Additional BIE:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnNewThisVisitStockAvailable` | `(NewItems: TArray<FName>)` | Add "NEW" badge on matching slot widgets; optional "New stock!" banner |

**Additional queries:** `IsNewThisVisit(ItemID: FName) → bool`, `GetNewThisVisitItems() → TArray<FName>`, `GetFettlewickSellPriceText(BaseValue: int32) → FText`

---

### VNullAnchorWidget

**Blueprint class:** `BP_VNullAnchorWidget`  
**Used in:** Codex screen; binds to `UVNullAnchorManager::OnAnchorStateChanged`

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `RefreshWidget` | `()` | On open and after any session reload |
| `SelectAnchor` | `(AnchorID: FName)` | Anchor card `OnClicked` |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnAnchorListReady` | `(Entries: TArray<FVAnchorDisplayEntry>)` | Clear list, create one card per entry; wire `SelectAnchor` to card click |
| `OnAnchorSelected` | `(Entry: FVAnchorDisplayEntry)` | Populate right-panel detail view |
| `OnAnchorStateUpdated` | `(Entry: FVAnchorDisplayEntry)` | Refresh just that card's badge; re-populate detail if selected |
| `OnProgressCountersUpdated` | `(DiscoveredCount: int32, DestroyedCount: int32)` | Update "X / 9 Discovered/Destroyed" counter text |

**Queries:** `GetSelectedAnchorID()`, `GetEntryForAnchor(AnchorID)`, `GetDiscoveredCountText()`, `GetDestroyedCountText()`, `AreAllAnchorsDestroyed()`

---

### VCascadeWidget

**Blueprint class:** `BP_VCascadeWidget`  
**Used in:** Act 3 Cascade planning and execution sequence

**Callables:**

| Function | Signature | When to call |
|----------|-----------|--------------|
| `ShowPlanningScreen` | `()` | After `AddToViewport()` during Cascade planning phase |
| `OnCompanionDropped` | `(CompanionID: FName, TeamID: int32)` | Drag-drop accept on team slot |
| `OnCompanionRemovedFromTeam` | `(TeamID: int32)` | X button on team card or drag back to bench |

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnPlanningScreenReady` | `(TeamCards: TArray<FVCascadeTeamCardData>, BenchEntries: TArray<FVCascadeCompanionBenchEntry>)` | Create 9 team cards + bench; wire drag-drop to `OnCompanionDropped` |
| `OnTeamCardUpdated` | `(UpdatedCard: FVCascadeTeamCardData)` | Refresh just that card's state |
| `OnBenchUpdated` | `(BenchEntries: TArray<FVCascadeCompanionBenchEntry>)` | Refresh bench available/greyed state |
| `OnCascadePhaseChanged` | `(NewPhase: EVCascadePhase)` | Planning→show cards+bench; Executing→hide bench, show "IN PROGRESS" |
| `OnTeamResultRevealed` | `(TeamID: int32, bSucceeded: bool)` | Animate victory/defeat state on team card |
| `OnCascadeResolved` | `(bIsTrueEnding: bool)` | Begin ending cinematic |

**Queries:** `GetIsTrueEndingEligible()`, `GetCompanionAssignedTeamCount()`, `GetBondCompanionCount()`, `GetTeamSuccessChanceText(TeamID: int32) → FText`

---

## Part 15 — VInnRestSequenceWidget Step Reference

The inn rest sequence has 12 numbered steps. Blueprint's `Notify*` calls advance through them:

| Step | Name | Blueprint Trigger |
|------|------|------------------|
| 1 | CostConfirmation | `VConfirmationDialogWidget` → `NotifyCostConfirmed` or `NotifyCostCancelled` |
| 2 | DeductGold | Automatic (C++ deducts) |
| 3 | RestAnimation | `OnPlayRestAnimation` BIE → `NotifyRestAnimationComplete` |
| 4 | RestorePartyHPMP | Automatic |
| 5 | RefreshWaystones | Automatic |
| 6 | TickNightCycle | Automatic |
| 7 | TriggerCampfireCheck | Automatic (C++ checks `VCampfireSystem`) |
| 8 | CampfireScene | `OnPlayCampfireScene(SceneID)` BIE → `NotifyCampfireSceneComplete` |
| 9 | UpdateQuestBoards | Automatic |
| 10 | CompanionSwap | `OnShowCompanionSwap` BIE → `NotifyCompanionSwapComplete` |
| 11 | TacticalAdvisory | `OnShowTacticalAdvisory(ZoneID)` BIE → `NotifyTacticalAdvisoryDismissed` |
| 12 | SaveOffer | `OnShowSaveOffer` BIE → `NotifySaveOfferComplete` |

---

## Part 16 — World Map Overlay Widgets

### VZoneBiomeInfoPanel (Phase 72)

Full zone intelligence panel opened from the world map when the player clicks a zone node. ZOrder 75. Displays 5 data sections via a single `FVBiomePanelData` struct.

**Blueprint class:** `BP_VZoneBiomeInfoPanel`
**C++ parent:** `UVZoneBiomeInfoPanel`

**BlueprintCallable:**

| Function | Trigger |
|----------|---------|
| `PopulateForZone(ZoneID)` | World map zone node OnClicked |
| `ClearPanel()` | Close button OnClicked |
| `NotifyQuickActionPressed()` | "Set Waypoint" / "Open Fast Travel" button OnClicked |

**BlueprintImplementableEvent (override in BP):**

| Event | Params | What Blueprint does |
|-------|--------|---------------------|
| `OnPanelPopulated` | `Data` (FVBiomePanelData) | Fill all 5 sections from struct; play open animation |
| `OnPanelCleared` | — | Play close animation; hide widget |
| `OnQuickActionActivated` | `ZoneID` (FName) | Set waypoint or open fast travel screen |

**FVBiomePanelData struct fields (BlueprintReadOnly, use as output pins from `OnPanelPopulated`):**

| Field | Type | Section |
|-------|------|---------|
| `ZoneName` | FText | Header |
| `ThreatLevel` | EVThreatLevel | Threat bar color/label |
| `bIsSeraphveilZone` | bool | Identity badge |
| `DominantEnemyElements` | TArray\<EVElementType\> | "Enemy Elements" row (what to resist) |
| `DominantEnemyWeaknesses` | TArray\<EVElementType\> | "Bring These" row (green icons) |
| `AvoidElements` | TArray\<EVElementType\> | "Less Effective" row (red-tinted icons) |
| `MatchState` | EVPartyMatchState | Party match badge color |
| `MatchStateText` | FText | Match badge label |
| `TopRecommendations` | TArray\<FVCompanionRecommendation\> | Top 3 companion suggestions |
| `KnownEnemyIDs` | TArray\<FName\> | Bestiary preview (up to 4 enemies) |
| `BriefingText` | FText | Guild contact briefing (visible when `bHasFullIntel`) |
| `SpecialHazard` | FText | One-line hazard note (empty if none) |
| `bHasFullIntel` | bool | Gate for BriefingText visibility |

**BlueprintReadOnly properties (drag in BP as variables):**

| Property | Type | Note |
|----------|------|------|
| `ActiveZoneID` | FName | Current zone; NAME_None when cleared |
| `Is Panel Open` | bool | b-prefix stripped; true between Populate/Clear |

**Wiring checklist:**
- [ ] Zone node OnClicked → `PopulateForZone(ZoneID)`
- [ ] Close button → `ClearPanel()`
- [ ] Quick action button → `NotifyQuickActionPressed()`
- [ ] `OnPanelPopulated` → fill ZoneName text, ThreatLevel bar tint, element icon rows, companion card row, bestiary preview row, briefing text (gate on `bHasFullIntel`)
- [ ] `OnPanelCleared` → play slide-out anim, hide
- [ ] `OnQuickActionActivated` → branch on button type (waypoint vs fast travel)

---

### VZoneTooltipWidget (Phase 72)

Compact hover popup shown over a world map zone node after `ZoneTooltipHoverDelaySeconds` (0.4 s). ZOrder 80. Created once by VHUD/VWorldMapWidget and reused — never removed/re-added on each hover.

**Blueprint class:** `BP_VZoneTooltipWidget`
**C++ parent:** `UVZoneTooltipWidget`

**BlueprintCallable:**

| Function | Trigger |
|----------|---------|
| `ShowTooltip(Data)` | VWorldMapWidget C++ hover timer fires |
| `HideTooltip()` | Hover ends / zone node OnUnhovered |

**BlueprintImplementableEvent (override in BP):**

| Event | Params | What Blueprint does |
|-------|--------|---------------------|
| `OnTooltipShown` | `Data` (FVZoneTooltipData) | Populate name, threat dot, element icons, party match indicator; play fade-in |
| `OnTooltipHidden` | — | Play fade-out; optionally call `SetVisibility(Hidden)` after anim completes |

**BlueprintReadOnly properties:**

| Property | Type | Note |
|----------|------|------|
| `CurrentData` | FVZoneTooltipData | Last data passed to ShowTooltip |
| `Is Tooltip Visible` | bool | b-prefix stripped; gate for cursor-position tracking in Tick |

**Wiring checklist:**
- [ ] Widget created once in VHUD/VWorldMapWidget `NativeConstruct`; added to viewport at ZOrder 80; NOT removed between hovers
- [ ] Zone node hover timer (0.4 s) fires → `ShowTooltip(Data)`
- [ ] Zone node unhover / map closed → `HideTooltip()`
- [ ] `OnTooltipShown` → populate all fields; play fade-in
- [ ] `OnTooltipHidden` → play fade-out; guard Tick cursor-follow on `Is Tooltip Visible`
- [ ] Blueprint Tick: if `Is Tooltip Visible`, call `GetMousePosition()` and set tooltip position near cursor

---

## Part 17 — First Boot Widget

### VAccessibilityPreScreenWidget (Phase 67)

One-time accessibility setup screen shown before the main menu on the very first game launch. ZOrder 300 (`AccessibilityPreScreenWidgetZOrder`). Has **no Cancel/Back button** by design — positive confirmation is required to write the settings save slot.

**Blueprint class:** `BP_VAccessibilityPreScreenWidget`
**C++ parent:** `UVAccessibilityPreScreenWidget`

**Flow:** Widget added to viewport at game start (first boot only) → player adjusts three settings → live preview fires via `OnSettingChanged` → player presses Confirm → `NotifyConfirmPressed()` → `OnConfirmed` BIE → Blueprint removes widget and loads main menu.

**BlueprintCallable (bind to UI element events):**

| Function | Params | Trigger |
|----------|--------|---------|
| `NotifyConfirmPressed()` | — | Confirm button OnClicked |
| `NotifyTextSizeChanged(NewTextSize)` | EVTextSize | Text size selector OnSelectionChanged |
| `NotifySubtitleToggled(bEnabled)` | bool | Subtitles toggle OnCheckStateChanged |
| `NotifyColorblindModeChanged(NewMode)` | EVColorblindMode | Colorblind dropdown OnSelectionChanged |

**BlueprintPure (use as getters to initialize selector states on widget creation):**

| Function | Returns | Use |
|----------|---------|-----|
| `GetSelectedTextSize()` | EVTextSize | Initialize text size selector on open |
| `GetSelectedSubtitlesEnabled()` | bool | Initialize subtitle toggle on open |
| `GetSelectedColorblindMode()` | EVColorblindMode | Initialize colorblind dropdown on open |

**BlueprintImplementableEvent (override in BP):**

| Event | Params | What Blueprint does |
|-------|--------|---------------------|
| `OnConfirmed` | — | Remove widget from viewport; call `VGameFlowManager` or load main menu level |
| `OnSettingChanged` | — | Apply live preview — resize text via `VValdruunGameInstance::GetTextSizeMultiplier()`, toggle subtitles, apply colorblind tint |

**Defaults (all accessibility-friendly):**

| Setting | Default | Reason |
|---------|---------|--------|
| Text Size | Normal | Readable without setup |
| Subtitles | On | Accessibility compliance |
| Colorblind | None | Majority don't need filter |

**Wiring checklist:**
- [ ] Widget created in `AVValdruunGameMode::BeginPlay()` when `UVFirstBootManager::IsFirstBoot()` returns true; added at ZOrder 300
- [ ] On `NativeConstruct`, call `GetSelectedTextSize/SubtitlesEnabled/ColorblindMode()` to set initial selector states
- [ ] Text size selector `OnSelectionChanged` → `NotifyTextSizeChanged(NewTextSize)`
- [ ] Subtitle toggle `OnCheckStateChanged` → `NotifySubtitleToggled(bEnabled)`
- [ ] Colorblind dropdown `OnSelectionChanged` → `NotifyColorblindModeChanged(NewMode)`
- [ ] Confirm button `OnClicked` → `NotifyConfirmPressed()`
- [ ] `OnSettingChanged` → apply live preview (no Confirm needed to see the effect)
- [ ] `OnConfirmed` → `RemoveFromParent()`; trigger main menu load
- [ ] **No Cancel/Back button** — this is intentional per GDD § 14
