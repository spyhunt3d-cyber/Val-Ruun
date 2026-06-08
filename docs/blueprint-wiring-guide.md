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

UMG Animations cannot drive Text Block text content. **Widget Blueprints also cannot use Timeline nodes** — Timeline nodes only work in Actor Blueprints. Use **Event Tick** instead:

**Variables to add (My Blueprint → Variables):**
- `CountStart` (float) — value at animation start
- `CountTarget` (float) — value at animation end
- `CountElapsed` (float) — seconds elapsed so far
- `CountDuration` (float, default `0.4`) — total duration in seconds
- `bCounting` (bool) — whether the count-up is active

**In the BIE** (e.g. OnGoldDisplayUpdated):
```
SET CountStart ← currently displayed value (or 0.0 on first run)
SET CountTarget ← New Amount (cast to float)
SET CountElapsed ← 0.0
SET bCounting ← true
```

**In Event Tick** (right-click Event Graph → search "Event Tick"; UE5 automatically enables ticking on the widget when this node is present and connected):
```
Branch: GET bCounting
  True →
    SET CountElapsed ← CountElapsed + Delta Seconds
    Alpha ← Clamp(CountElapsed / CountDuration, 0.0, 1.0)
    Displayed ← Lerp(CountStart, CountTarget, Alpha)
    Round to Int → To Text → Set Text on label
    Branch: Alpha >= 1.0
      True → SET bCounting ← false
             SET CountStart ← CountTarget  (snap exact on finish)
```
> **Why the bCounting flag matters:** Without it, Event Tick runs every frame even when idle. The flag makes the tick body a near-zero-cost branch when no animation is running.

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

### Prerequisites Checklist — Create These Before Wiring Any Widget

Complete this list once before you start implementing BIEs. Everything here is referenced by at least one step-by-step section in this guide.

---

#### Materials (create in Content Browser)

| Asset name | Content path | How to create | Parameters needed |
|---|---|---|---|
| `M_PortraitShadow` | `Content/UI/Materials/M_PortraitShadow` | Right-click Content Browser → Material | `ShadowIntensity` (Scalar, 0–1), `PortraitTexture` (Texture2D) — see STEP A in VDialogueWidget section for full creation steps |

---

#### Placeholder Textures (import from docs/placeholders/)

These SVG files are in `docs/placeholders/`. Import them into UE5 as Texture2D assets — drag each into the Content Browser or right-click → Import.

| SVG file | Import to | Used by |
|---|---|---|
| `portrait_listener.svg` | `Content/UI/Portraits/T_ListenerPortrait_Shadow` | VDialogueWidget — Listener Portrait shadow state |
| `portrait_listener_real.svg` | `Content/UI/Portraits/T_ListenerPortrait_Real` | VDialogueWidget — Listener Portrait real state (post-Quest 3) |
| `portrait_speaker.svg` | `Content/UI/Portraits/T_SpeakerPortrait_Placeholder` | VDialogueWidget — Speaker Portrait placeholder |

> After importing: In the texture asset details, set **Compression Settings** = `Uncompressed (RGBA8)` and **Never Stream** = true for all UI textures. Uncompressed preserves sharp edges and exact colors for portrait art — compressed formats like BC1/BC3 introduce visible artifacts on flat UI images.

---

#### Sub-Widget Blueprints (create before the parent widget that uses them)

Five of these have a C++ parent class and must be created a specific way. The rest are pure Blueprint widgets.

**How to create a C++ parent Blueprint:**
1. In the Content Browser, enable **Show C++ Classes** (View Options → Show C++ Classes)
2. Search for the C++ class name (e.g. `VShopItemSlotWidget`) — it appears with a grey C++ icon
3. Right-click it → **Create Blueprint class based on…**
4. Name it `WBP_<ClassName>` and save to the path shown in the table

**How to create a pure Blueprint widget:**
1. Right-click in the Content Browser → **User Interface → Widget Blueprint**
2. In the "Pick Parent Class" dialog, select **UserWidget**
3. Name it as shown below

| Blueprint name | Content path | How to create | Minimum contents | Used by |
|---|---|---|---|---|
| `WBP_ChoiceButton` | `Content/UI/Dialogue/WBP_ChoiceButton` | Pure Blueprint (UserWidget parent) | Button (Is Variable, name: `Button`) + child Text Block (Is Variable, name: `Label`) | VDialogueWidget → RebuildChoiceButtons |
| `WBP_InventoryItemSlot` | `Content/UI/Inventory/WBP_InventoryItemSlot` | Pure Blueprint (UserWidget parent) | Button (Is Variable) + child Image for item icon (Is Variable, name: `ItemIcon`) + Text Block for quantity (Is Variable, name: `QuantityLabel`) | VInventoryWidget → PopulateItemGrid |
| `WBP_SkillNodeButton` | `Content/UI/SkillTree/WBP_SkillNodeButton` | Pure Blueprint (UserWidget parent) | Button 80×80 (Is Variable) + Overlay → Image for border state (Is Variable, name: `BorderImage`) + Image for skill icon (Is Variable, name: `SkillIcon`); needs `InitNode(NodeData)` custom function | VSkillTreeWidget → PopulateNodeWidgets |
| `WBP_WaystonePin` | `Content/UI/WorldMap/WBP_WaystonePin` | Pure Blueprint (UserWidget parent) | Button (Is Variable) + Image for pin icon (Is Variable, name: `PinIcon`); needs a stored `ZoneID` FName variable and `SetElementTint(Color)` custom function | VWorldMapWidget → PopulateBeaconPins |
| `WBP_AoETargetIcon` | `Content/UI/Combat/WBP_AoETargetIcon` | Pure Blueprint (UserWidget parent) | Image for portrait (Is Variable, name: `PortraitImage`) + Text Block for projected damage (Is Variable, name: `DamageLabel`) | VAOEPreviewWidget → OnAoEPreviewShown |
| `WBP_HotbarSlot` | `Content/UI/Hotbar/WBP_HotbarSlot` | Pure Blueprint (UserWidget parent) | Button (Is Variable) + Image for item icon (Is Variable, name: `SlotIcon`) + Text Block for quantity (Is Variable, name: `QuantityLabel`); needs `InitSlot(SlotIndex)` | VHotbarWidget → OnOpenAssignMenu |
| `WBP_ShopItemSlotWidget` | `Content/UI/Shop/WBP_ShopItemSlotWidget` | **C++ parent: right-click `UVShopItemSlotWidget` → Create Blueprint class based on** | Button (Is Variable) + Image for item icon (Is Variable) + Text Block for item name + Text Block for price; needs `InitSlot(ItemID, Price)` custom function | VShopWidget → OnShopOpened |
| `WBP_CombatAdvisoryWidget` | `Content/UI/Combat/WBP_CombatAdvisoryWidget` | **C++ parent: right-click `UVCombatAdvisoryWidget` → Create Blueprint class based on** | Text Block for advisory text + optional portrait Image; needs `PopulateAdvisory(Advisory)` custom function | VHUD → OnShowCombatAdvisory |
| `WBP_ZoneTooltipWidget` | `Content/UI/WorldMap/WBP_ZoneTooltipWidget` | **C++ parent: right-click `UVZoneTooltipWidget` → Create Blueprint class based on** | Text Block for zone name + Text Block for biome type + element icon Image; needs `PopulateTooltip(ZoneID)` custom function | VWorldMapWidget → OnZoneHovered |
| `WBP_ZoneBiomeInfoPanel` | `Content/UI/WorldMap/WBP_ZoneBiomeInfoPanel` | **C++ parent: right-click `UVZoneBiomeInfoPanel` → Create Blueprint class based on** | Text Blocks for zone detail info; needs `PopulateBiomeInfo(ZoneID)` custom function | VWorldMapWidget → OnZoneSelected |
| `WBP_QuestJournalEntryWidget` | `Content/UI/Journal/WBP_QuestJournalEntryWidget` | **C++ parent: right-click `UVQuestJournalEntryWidget` → Create Blueprint class based on** | Button (Is Variable) + Text Block for quest name + Text Block for tier; needs `InitEntry(Entry, bTracked)` custom function and OnClicked bound to parent | VQuestJournalWidget → OnJournalOpened |
| `WBP_PartyPortraitSlot` | `Content/UI/HUD/WBP_PartyPortraitSlot` | Pure Blueprint (UserWidget parent) | Image for portrait (Is Variable, name: `PortraitImage`) + Progress Bar for HP (Is Variable, name: `HPBar`) + Progress Bar for MP (Is Variable, name: `MPBar`) + Progress Bar for burst (Is Variable, name: `BurstBar`) + Image for portrait border highlight (Is Variable, name: `BorderHighlight`); custom functions: `PlayBurstGlow()`, `StopBurstGlow()`, `PlayStaggerFlash()`; owns `Anim_BurstGlow` and `Anim_StaggerFlash` | WBP_HUD → DrawPartyBars, DrawBurstBars, OnBurstPhaseStarted, OnBurstPhaseEnded, OnEnemyStaggered |

---

#### Animations — Full Reference

Create each of these inside the widget that owns it (Animations panel → + Animation). They are NOT shared assets — each lives inside its own widget Blueprint.

| Animation name | Widget | What to animate | Keyframes |
|---|---|---|---|
| `Anim_DialogueOpen` | WBP_DialogueWidget | Canvas Panel (root) → Render Opacity | 0.0 at t=0, 1.0 at t=0.2 (fired by OnDialogueOpened) |
| `Anim_TextReveal` | WBP_DialogueWidget | Dialogue Text Block → Render Opacity | 0.0 at t=0, 1.0 at t=0.15 |
| `Anim_DialogueClose` | WBP_DialogueWidget | Canvas Panel (root) → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |
| `Anim_ProgressFill` | WBP_DialogueWidget | Auto-Advance Bar → Percent | 0.0 at t=0, 1.0 at t=1.0 (Playback Speed scaled at runtime) |
| `Anim_BurstGlow` | **WBP_PartyPortraitSlot** | `PortraitImage` → Color and Opacity | white at t=0, gold (R=1,G=0.85,B=0,A=1) at t=0.4, white at t=0.8; Num Loops = 0 (infinite). Called via `PlayBurstGlow()` custom function. |
| `Anim_StaggerFlash` | **WBP_PartyPortraitSlot** | `BorderHighlight` Image → Color and Opacity | white at t=0, red (R=1,G=0,B=0,A=1) at t=0.15, white at t=0.3. Called via `PlayStaggerFlash()` custom function. |
| `Anim_TrackerFadeIn` | WBP_QuestTrackerWidget | Tracker Panel → Render Opacity | 0.0 at t=0, 1.0 at t=0.2 |
| `Anim_TrackerFadeOut` | WBP_QuestTrackerWidget | Tracker Panel → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |
| `Anim_TrackerFlash` | WBP_QuestTrackerWidget | Tracker Panel → Render Scale (or Transform Scale) | 1.0 at t=0, 1.05 at t=0.1, 1.0 at t=0.2 |
| `Anim_SubtitleFadeIn` | WBP_SubtitleWidget | Subtitle Box → Render Opacity | 0.0 at t=0, 1.0 at t=0.15 |
| `Anim_SubtitleFadeOut` | WBP_SubtitleWidget | Subtitle Box → Render Opacity | 1.0 at t=0, 0.0 at t=0.15 |
| `Anim_BubbleFadeIn` | WBP_BanterWidget | Banter Bubble → Render Opacity | 0.0 at t=0, 1.0 at t=0.15 |
| `Anim_BubbleFadeOut` | WBP_BanterWidget | Banter Bubble → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |
| `Anim_ToastSlideIn` | WBP_AchievementWidget | Toast Container → Render Translation Y | +80 at t=0, 0 at t=0.3 (slides up from below) |
| `Anim_ToastSlideOut` | WBP_AchievementWidget | Toast Container → Render Translation Y | 0 at t=0, +80 at t=0.25 |
| `Anim_MapOpen` | WBP_WorldMapWidget | Map Background → Render Opacity | 0.0 at t=0, 1.0 at t=0.3. **Set Map Background Render Opacity = 0 in the Designer** so it starts invisible. |
| `Anim_MapClose` | WBP_WorldMapWidget | Map Background → Render Opacity | 1.0 at t=0, 0.0 at t=0.3 |
| `Anim_ShopOpen` | WBP_ShopWidget | Shop Panel → Render Opacity | 0.0 at t=0, 1.0 at t=0.2. **Set Shop Panel Render Opacity = 0 in the Designer** so it starts invisible. |
| `Anim_ShopClose` | WBP_ShopWidget | Shop Panel → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |
| `Anim_BlackFadeIn` | WBP_GameOverWidget | Black Overlay → Render Opacity | 0.0 at t=0, 1.0 at t=1.0 |
| `Anim_ShowOptions` | WBP_GameOverWidget | Options Button Panel → Render Opacity | 0.0 at t=0, 1.0 at t=0.4 |
| `Anim_StoneReveal` | WBP_MemoryStoneWidget | Stone Cell widget → Render Opacity 0→1 AND Render Scale 0.8→1.0 | Both tracks 0→target over t=0.3 |
| `Anim_SlotFlash` | WBP_HotbarWidget | Hotbar Slot Image → Render Opacity | 1.0 at t=0, 0.4 at t=0.075, 1.0 at t=0.15 |
| `Anim_HotbarFadeIn` | WBP_HotbarWidget | Hotbar Row → Render Opacity | 0.0 at t=0, 1.0 at t=0.2 |
| `Anim_HotbarFadeOut` | WBP_HotbarWidget | Hotbar Row → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |
| `Anim_RankUpFlash` | WBP_UnveiledRankWidget | Rank Badge Image → Render Scale 1.0→1.3→1.0 AND Render Opacity 0→1→1 | Both tracks over t=0.4 |
| `Anim_LevelUpReveal` | WBP_LevelUpWidget | Level-Up Panel → Render Opacity 0→1 AND Render Scale 0.9→1.0 | Both tracks over t=0.3 |
| `Anim_LevelUpDismiss` | WBP_LevelUpWidget | Level-Up Panel → Render Opacity | 1.0 at t=0, 0.0 at t=0.2 |

---

#### Smooth animations in Widget Blueprints

**Widget Blueprints cannot use Timeline nodes** — Timeline is an Actor Blueprint feature only. For smooth count-ups, lerps, and looping motion in widgets, use **Event Tick** with elapsed-time tracking variables (see "Animating numbers" section above for the full pattern). Each widget section below describes the required variables and tick logic inline.

---

### VHUD
**Blueprint name:** `WBP_HUD`  
**Content path:** `Content/UI/HUD/WBP_HUD`  
**Type:** AHUD subclass — assign in **GameMode → HUD Class**. NOT added via AddToViewport; engine spawns it automatically.  
**Input mode:** Game Only (HUD does not change input mode itself)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  [Party Bars]  [Turn Order Strip ─────────────────]│
│  Portrait 1    [P1][P2][P3][P4][E1][E2][E3]        │
│  HP ░░░░░░──   [Burst Bar Row ░░░░░░░░────────]    │
│  MP ░░░────                                        │
│  Portrait 2    [──── Momentum Gauge ─────────]     │
│  HP ░░░░────   [Shield Panel ■ ■ ■ ──────────]     │
│  MP ░░░░░──                                        │
│  Portrait 3                                        │
│  HP ░░────     (Combat Flash Overlay — hidden)     │
│  MP ░────                                         │
└────────────────────────────────────────────────────┘
```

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
| `DrawTurnQueue()` | Turn order changes | **For Each Loop** over `CachedTurnQueue` → for each character: GET the portrait Image widget → **Set Brush from Texture** (Target: portrait Image widget; Texture: character portrait texture); highlight the `ActiveTurnIndex` entry with a border tint |
| `DrawBurstBars()` | Burst bar changes | **For Each Loop** over `CachedParty` → get `UVBurstSystem` from each character's component → **Get Burst Percent** → **Set Percent** on that character's burst bar |
| `DrawMomentumGauge()` | Momentum changes | **Set Percent** on Momentum Gauge Progress Bar using `CachedMomentumPercent` |
| `DrawEnemyShields()` | Break changes | **For Each Loop** over `CachedEnemies` → get `UVBreakSystem` → **Get Layer Count** → rebuild shield icon row (one icon per layer, tinted by element using `GetElementColor`) |
| `DrawStatusEffects()` | Status changes | **For Each Loop** over `CachedParty` + `CachedEnemies` → get `UVStatusEffectManager` → **Get Active Effects** → rebuild the effect icon strip on each portrait |
| `OnBurstPhaseStarted(Burst Character)` | Burst begins | Find the `WBP_PartyPortraitSlot` matching **Burst Character** → call **`PlayBurstGlow()`** custom function on that slot widget (slot internally plays `Anim_BurstGlow`) |
| `OnBurstPhaseEnded(Burst Character)` | Burst ends | Find matching `WBP_PartyPortraitSlot` → call **`StopBurstGlow()`** custom function on that slot widget (slot stops `Anim_BurstGlow` and restores white tint) |
| `OnEnemyStaggered(Staggered Enemy)` | Enemy staggered | Find the matching turn-queue portrait `WBP_PartyPortraitSlot` → call **`PlayStaggerFlash()`** custom function on that slot widget (slot plays `Anim_StaggerFlash` internally) |
| `OnCombatEnded()` | Combat over | **Set Visibility** (Hidden) on Party Bar Container, Turn Order Strip, Burst Bar Row, Momentum Gauge, Enemy Shield Panel; **Set Visibility** (Visible) on exploration HUD elements |
| `OnCombatSpeedChanged(New Multiplier)` | Speed cycles | **Set Text** on speed label using `GetCombatSpeedLabelText()` |
| `OnShowCombatAdvisory(Advisory)` | Advisory ready | **Create Widget** (WBP_CombatAdvisoryWidget) → **Add to Viewport(20)** → pass Advisory data via a custom function on the advisory widget |
| `OnDismissCombatAdvisory()` | Advisory dismissed | Get stored advisory widget ref → **Remove From Parent** |

**STEP H — DrawPartyBars wiring**

Fires whenever HP or MP changes. Refreshes all party member health and mana bars.

Pins on the event node: none (reads from `CachedParty`).

1. Drag exec out → place **For Each Loop**
   - **Array** pin ← **GET `CachedParty`** (BlueprintReadOnly, TArray of AVBaseCharacter*)
2. From **Loop Body** exec → drag off the **Array Element** pin → search **Get Stat With Modifiers** → call it twice: once with StatType `CurrentHP`, once with `MaxHP`. Repeat for `CurrentMP` and `MaxMP`.
3. Calculate the HP ratio: divide CurrentHP by MaxHP using a **Divide (Float)** node.
4. GET the matching party bar Progress Bar widget for this index (you need a TArray of Progress Bar widget refs stored as a variable — promote each from Designer, or store them in an array variable in NativeConstruct).
   - **Set Percent** on the HP bar → `Percent` ← HP ratio from step 3.
5. Repeat step 3–4 for the MP bar using CurrentMP / MaxMP.

> **Note:** `CachedParty` may have 1–4 elements. Guard against index out-of-bounds by checking that the loop index is less than your party bar widget array length.

```
Event: DrawPartyBars (custom — called from OnHPChanged/OnMPChanged)
  │ (no params — reads CachedParty)
  │
  ▼
[For Each Loop] ◄── GET CachedParty (BlueprintReadOnly TArray<AVBaseCharacter*>)
    │ Loop Body — Array Element  │ Array Index
    ▼
Array Element ── [Get Stat With Modifiers (CurrentHP)] (Pure) ──►┐
Array Element ── [Get Stat With Modifiers (MaxHP)]     (Pure) ──►┤ [Divide (float)] ──► HP ratio
                                                                  │
Array Element ── [Get Stat With Modifiers (CurrentMP)] (Pure) ──►┐
Array Element ── [Get Stat With Modifiers (MaxMP)]     (Pure) ──►┤ [Divide (float)] ──► MP ratio

GET HPBarWidgets (TArray) ── [Get (Array Index)] ──► [Set Percent] ◄── HP ratio
GET MPBarWidgets (TArray) ── [Get (Array Index)] ──► [Set Percent] ◄── MP ratio
```

---

**STEP I — DrawTurnQueue wiring**

Fires when turn order changes. Rebuilds the portrait strip showing who acts in what order.

Pins on the event node: none (reads from `CachedTurnQueue` and `ActiveTurnIndex`).

1. Drag exec out → **For Each Loop** → **Array** pin ← **GET `CachedTurnQueue`**
2. From **Loop Body**: GET the portrait Image widget at the loop index (store portrait widget refs in a TArray variable).
3. Drag off the **Array Element** pin (AVBaseCharacter*) → call a custom function on the character to get its portrait texture → **Set Brush from Texture** on that portrait Image.
4. Place a **Branch** → Condition: **For Each Index** == **GET `ActiveTurnIndex`**
   - **True**: **Set Color and Opacity** on the portrait to a gold highlight color (R=1.0, G=0.85, B=0.2, A=1.0)
   - **False**: **Set Color and Opacity** to white (R=1, G=1, B=1, A=1) — restores normal tint

> **Note:** The portrait widget array must be pre-built in NativeConstruct with a fixed max (e.g. 16 slots matching `BattleManagerMaxCombatants`). Hide slots beyond the actual queue length with **Set Visibility (Hidden)**.

```
Event: DrawTurnQueue (custom — called from OnTurnQueueUpdated)
  │ (no params — reads CachedTurnQueue, ActiveTurnIndex)
  │
  ▼
[For Each Loop] ◄── GET CachedTurnQueue (TArray<AVBaseCharacter*>)
    │ Loop Body — Array Element    │ For Each Index
    ▼                              │
Array Element ──► [Get Portrait Texture] (custom Pure) ──► portrait texture
GET PortraitWidgets ── [Get (For Each Index)] ──► portrait Image widget
portrait Image widget ──► [Set Brush from Texture] ◄── portrait texture
                     │
                     └──► [Branch] ◄── [Equal (Int)] ◄── For Each Index
                                ◄── GET ActiveTurnIndex (BlueprintReadOnly int32)
                          │ True  ──► [Set Color and Opacity] ◄── portrait Image widget
                          │          ◄── [Make Linear Color] R=1.0, G=0.85, B=0.2, A=1.0 (gold)
                          │ False ──► [Set Color and Opacity] ◄── portrait Image widget
                                      ◄── [Make Linear Color] R=1.0, G=1.0, B=1.0, A=1.0 (white)
```
> **Why index check matters:** The gold tint on the active portrait tells players at a glance whose turn it is without them needing to read a name — critical for fast-paced ATB reads.

---

**STEP J — DrawBurstBars wiring**

Fires when any character's Burst charge changes. Updates the burst progress bars beneath each party portrait.

Pins on the event node: none.

1. **For Each Loop** → **Array** ← **GET `CachedParty`**
2. From **Loop Body**: drag off the **Array Element** → **Get Component by Class** → Class = `UVBurstSystem` → cast result to `UVBurstSystem`
3. From the cast output → call **Get Burst Percent** (returns float 0–1)
4. GET the matching burst bar Progress Bar widget at the loop index → **Set Percent** → `Percent` ← Get Burst Percent result

> **Note:** If `Get Component by Class` returns null (companion without a burst bar yet assigned), wrap step 2 in an **Is Valid** check and skip that iteration.

```
Event: DrawBurstBars (custom — called from OnBurstChargeChanged)
  │ (no params — reads CachedParty)
  │
  ▼
[For Each Loop] ◄── GET CachedParty (TArray<AVBaseCharacter*>)
    │ Loop Body — Array Element    │ For Each Index
    ▼
Array Element ──► [Get Component by Class] Class=UVBurstSystem ──► Burst Comp
[Is Valid] ◄── Burst Comp
    │ Not Valid ──► (skip — no burst bar for this combatant)
    │ Is Valid  ──►
          Burst Comp ──► [Get Burst Percent] (Pure) ──► burst float (0–1)
          GET BurstBarWidgets ── [Get (For Each Index)] ──► burst Progress Bar widget
          burst Progress Bar ──► [Set Percent] ◄── burst float
```

---

**STEP K — DrawMomentumGauge wiring**

Fires when the Momentum Gauge value changes. Simple single-bar update.

Pins on the event node: none.

1. GET `CachedMomentumPercent` (BlueprintReadOnly float, pre-computed 0–1)
2. GET the Momentum Gauge Progress Bar widget (marked Is Variable in Designer) → **Set Percent** → `Percent` ← `CachedMomentumPercent`

```
Event: DrawMomentumGauge (custom — called from OnMomentumChanged)
  │ (no params)
  │
  ▼
GET CachedMomentumPercent (BlueprintReadOnly float, 0–1) ──►┐
GET MomentumGaugeBar (Progress Bar, Is Variable)         ──►┘ [Set Percent]
```
> **To tweak:** Tint the progress bar fill color gold below 0.5 and orange above 0.5 by branching on the percent value and calling **Set Fill Color and Opacity** — adds a visual urgency ramp at high momentum.

---

**STEP L — DrawEnemyShields wiring**

Fires when any enemy's break shield changes. Rebuilds the shield icon row for each enemy.

Pins on the event node: none.

1. **For Each Loop** → **Array** ← **GET `CachedEnemies`**
2. From **Loop Body**: drag off **Array Element** → **Get Component by Class** → Class = `UVBreakSystem` → cast → call **Get Layer Count** (returns int32)
3. GET the shield icon row widget for this enemy (a Horizontal Box or similar container, Is Variable) → **Clear Children**
4. Place a **For Loop** → First = 0, Last = `Get Layer Count − 1`
   - **Loop Body**: **Create Widget** (a small icon widget — e.g. WBP_ShieldIcon) → set its element tint using **GetElementColor** (VHUD static function) → **Add Child** to the shield row container

> **Note:** `GetElementColor(EVElementType)` is a static BlueprintPure function on VHUD. Right-click the event graph → search `GetElementColor` to find it without needing a VHUD reference.

```
Event: DrawEnemyShields (custom — called from OnShieldsChanged)
  │ (no params — reads CachedEnemies)
  │
  ▼
[For Each Loop] ◄── GET CachedEnemies (TArray<AVEnemyCharacter*>)
    │ Loop Body — Array Element    │ For Each Index
    ▼
Array Element ──► [Get Component by Class] Class=UVBreakSystem ──► Break Comp
Break Comp ──► [Get Layer Count] (Pure) ──► layer count (int32)
GET ShieldRowWidgets ── [Get (For Each Index)] ──► shield row Horizontal Box
shield row ──► [Clear Children]
         │
         └──►[For Loop] First=0  Last=[Subtract Int] ◄── layer count, 1
                  │ Loop Body
                  ▼
               [Create Widget] Class=WBP_ShieldIcon → new icon widget
               Array Element ──► [Get Element Type] (Pure) ──► EVElementType
               [GetElementColor] ◄── EVElementType (Pure, static on VHUD) ──► element color
               new icon widget ──► [Set Color and Opacity] ◄── element color
               shield row ──► [Add Child]  ◄── new icon widget
```

---

**STEP M — DrawStatusEffects wiring**

Fires when status effects change on any combatant. Rebuilds the status icon strips on all portraits.

Pins on the event node: none.

1. Build a combined array of all combatants: start with a local variable `TArray<AVBaseCharacter*>` → **Append** `CachedParty` and `CachedEnemies` into it.
2. **For Each Loop** over the combined array.
3. From **Loop Body**: drag off **Array Element** → **Get Component by Class** → Class = `UVStatusEffectManager` → call **Get Active Effects** (returns TArray of active status data)
4. GET the status icon strip Horizontal Box for this combatant (Is Variable) → **Clear Children**
5. **For Each Loop** over active effects → body: **Create Widget** (WBP_StatusIcon) → set icon texture from effect data → **Add Child** to the strip

```
Event: DrawStatusEffects (custom — called from OnStatusChanged)
  │ (no params)
  │
  ▼
[Make Array] ◄── GET CachedParty, GET CachedEnemies ──► combined combatants array
[Append] (AppendArray: both arrays into AllCombatants local var)
[For Each Loop] ◄── AllCombatants
    │ Loop Body — Array Element
    ▼
Array Element ──► [Get Component by Class] Class=UVStatusEffectManager ──► Status Mgr
Status Mgr ──► [Get Active Effects] (Pure) ──► active effects array
GET StatusIconRows ── [Get (For Each Index)] ──► status Horizontal Box
status Horizontal Box ──► [Clear Children]
                    │
                    └──► [For Each Loop] ◄── active effects
                              │ Loop Body — effect element
                              ▼
                           [Create Widget] Class=WBP_StatusIcon → new icon
                           effect element ──► [Get Icon Texture] (Pure) ──► texture
                           new icon ──► [Set Brush from Texture] ◄── texture
                           status Horizontal Box ──► [Add Child] ◄── new icon
```

---

**STEP N — OnBurstPhaseStarted wiring**

Fires when a character enters Burst Phase. Adds a glowing pulse animation to that character's portrait.

Pins on the event node:
- **Burst Character** — `AVBaseCharacter*`, the character entering burst

1. Drag off **Burst Character** → find this character's index in `CachedParty` using a **For Each Loop** with a **Branch** checking equality → promote the found index to a local variable.
2. GET the `WBP_PartyPortraitSlot` widget at that index → cast to `WBP_PartyPortraitSlot`.
3. Call **`PlayBurstGlow()`** custom function on the slot widget — the slot internally plays `Anim_BurstGlow` (infinite gold pulse on its `PortraitImage`).

> **Note:** `Anim_BurstGlow` lives inside `WBP_PartyPortraitSlot`, NOT in `WBP_HUD`. WBP_HUD is an Actor (AHUD subclass) with no Animations panel. The custom functions `PlayBurstGlow()`, `StopBurstGlow()`, and `PlayStaggerFlash()` are defined inside `WBP_PartyPortraitSlot` and called from here.

```
Event: OnBurstPhaseStarted (BIE)
  │ Burst Character (AVBaseCharacter*)
  │
  ▼
[For Each Loop] ◄── GET CachedParty
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Branch] ◄── [Equal (Object)] ◄── Array Element, Burst Character
    │ True ──►
         burst_index (local int) ──► [SET burst_index] ◄── For Each Index
         [Break] (exits For Each Loop)
         │
         ▼
GET PortraitSlotWidgets ── [Get (burst_index)] ──► slot widget ref
slot widget ──► [Cast to WBP_PartyPortraitSlot]
                    │ As WBP Party Portrait Slot
                    ▼
              [PlayBurstGlow()]   ← custom function on slot widget
                                    (slot plays Anim_BurstGlow internally)
```

---

**STEP O — OnBurstPhaseEnded wiring**

Fires when the Burst Phase for a character ends. Stops the glow animation and restores normal tint.

Pins on the event node:
- **Burst Character** — `AVBaseCharacter*`

1. Same index-lookup as step 1 in STEP N above → find the `WBP_PartyPortraitSlot` at that index → cast to `WBP_PartyPortraitSlot`.
2. Call **`StopBurstGlow()`** custom function on the slot widget — the slot stops `Anim_BurstGlow` and restores normal white tint internally.

```
Event: OnBurstPhaseEnded (BIE)
  │ Burst Character (AVBaseCharacter*)
  │
  ▼
[same For Each Loop index-lookup as STEP N]
  │ found burst_index
  ▼
GET PortraitSlotWidgets ── [Get (burst_index)] ──► slot widget ref
slot widget ──► [Cast to WBP_PartyPortraitSlot]
                    │ As WBP Party Portrait Slot
                    ▼
              [StopBurstGlow()]   ← custom function on slot widget
                                    (slot stops Anim_BurstGlow, restores white tint)
```

---

**STEP P — OnEnemyStaggered wiring**

Fires when an enemy is staggered (all shield layers broken). Flashes that enemy's turn-queue portrait red.

Pins on the event node:
- **Staggered Enemy** — `AVBaseCharacter*`

1. Find the **Staggered Enemy**'s index in `CachedTurnQueue` using **For Each Loop** + **Branch** equality check.
2. GET the `WBP_PartyPortraitSlot` at that index → cast to `WBP_PartyPortraitSlot`.
3. Call **`PlayStaggerFlash()`** custom function on the slot widget — the slot internally plays `Anim_StaggerFlash` (white→red→white, 0.3 s) on its `BorderHighlight` Image.

> **Note:** `Anim_StaggerFlash` lives inside `WBP_PartyPortraitSlot`. The end keyframe (white at t=0.3) restores normal tint automatically — no OnFinished cleanup needed. `WBP_HUD` only calls the custom function; all animation logic stays encapsulated in the slot widget.

```
Event: OnEnemyStaggered (BIE)
  │ Staggered Enemy (AVBaseCharacter*)
  │
  ▼
[For Each Loop] ◄── GET CachedTurnQueue (TArray<AVBaseCharacter*>)
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Branch] ◄── [Equal (Object)] ◄── Array Element, Staggered Enemy
    │ True ──►
         stagger_idx (local int) ──► [SET stagger_idx] ◄── For Each Index
         [Break]
         │
         ▼
GET TurnPortraitSlotWidgets ── [Get (stagger_idx)] ──► slot widget ref
slot widget ──► [Cast to WBP_PartyPortraitSlot]
                    │ As WBP Party Portrait Slot
                    ▼
              [PlayStaggerFlash()]   ← custom function on slot widget
                                       (slot plays Anim_StaggerFlash internally;
                                        end keyframe restores white automatically)
```

---

**STEP Q — OnCombatEnded wiring**

Fires when combat ends (victory or defeat). Hides all combat HUD panels and reveals exploration UI.

Pins on the event node: none.

1. **Set Visibility (Hidden)** on each of these widget refs (GET each from variables):
   - Party Bar Container
   - Turn Order Strip
   - Burst Bar Row
   - Momentum Gauge
   - Enemy Shield Panel
2. **Set Visibility (Visible)** on any exploration-mode HUD elements you have (minimap, quest tracker — those are on AddToPlayerScreen so they survive; just show them)

> **Note:** WBP_QuestTrackerWidget and WBP_CurrencyWidget persist via AddToPlayerScreen. You do not remove them during combat — just show them here.

```
Event: OnCombatEnded (BIE)
  │ (no params)
  │
  ▼
[Sequence] — run all hide/show actions in order
  │ Then 0 ──► GET PartyBarContainer   ──► [Set Visibility (Hidden)]
  │ Then 1 ──► GET TurnOrderStrip      ──► [Set Visibility (Hidden)]
  │ Then 2 ──► GET BurstBarRow         ──► [Set Visibility (Hidden)]
  │ Then 3 ──► GET MomentumGaugePanel  ──► [Set Visibility (Hidden)]
  │ Then 4 ──► GET EnemyShieldPanel    ──► [Set Visibility (Hidden)]
  │ Then 5 ──► GET QuestTrackerWidget  ──► [Set Visibility (Visible)]
  └── Then 6 ──► GET CurrencyWidget    ──► [Set Visibility (Visible)]
```

---

**STEP R — OnCombatSpeedChanged wiring**

Fires when the player cycles the combat speed (×1 / ×1.5 / ×2). Updates the speed label.

Pins on the event node:
- **New Multiplier** — `float`, the new speed value (1.0, 1.5, or 2.0)

1. GET the speed label Text Block (Is Variable in Designer) → **Set Text** using **Get Combat Speed Label Text** (BlueprintPure — returns an FText like "×1" or "×2")

> **Note:** You do not need the **New Multiplier** pin directly — `GetCombatSpeedLabelText()` already reads the current speed internally. The pin is there if you need the raw float for a custom display.

```
Event: OnCombatSpeedChanged (BIE)
  │ New Multiplier (float)
  │
  ▼
[Get Combat Speed Label Text] (Pure — no exec) ──► speed FText (e.g. "×1", "×2")
GET SpeedLabelText (Text Block, Is Variable) ──► [Set Text] ◄── speed FText
```
> **To tweak:** If you want the label to also tint gold when at ×2, branch on `New Multiplier >= 2.0` → True: **Set Color and Opacity** (gold) → False: reset to white. Uses the direct float pin rather than the label text getter.

---

**STEP S — OnShowCombatAdvisory wiring**

Fires when the tactical advisor has a recommendation ready. Creates and shows the advisory widget.

Pins on the event node:
- **Advisory** — `FVCompanionRecommendation` struct, break it to read the advisory text and companion ID

1. **Create Widget** → Class = `WBP_CombatAdvisoryWidget` → `Owning Player` = **Get Player Controller**
2. Right-click **Return Value** → **Promote to Variable** → name it `ActiveAdvisoryWidget`
3. **Break** the **Advisory** pin → GET the advisory widget's custom populate function → pass the broken fields (recommendation text, companion ID, urgency) into it
4. **GET `ActiveAdvisoryWidget`** → **Add to Viewport(20)**

```
Event: OnShowCombatAdvisory (BIE)
  │ Advisory (FVCompanionRecommendation struct)
  │
  ▼
[Create Widget] Class=WBP_CombatAdvisoryWidget  Owning Player=[Get Player Controller]
    │ Return Value ──► [Promote to Variable: ActiveAdvisoryWidget]
    │
    ▼
Advisory ──► [Break FVCompanionRecommendation]
    ├── Recommendation Text  ──►┐
    ├── Companion ID         ──►┤ advisory widget populate function (custom)
    └── Urgency              ──►┘  ◄── GET ActiveAdvisoryWidget
GET ActiveAdvisoryWidget ──► [Add to Viewport] ZOrder=20
```

---

**STEP T — OnDismissCombatAdvisory wiring**

Fires when the advisory is dismissed (auto-timeout or player action). Removes the advisory widget.

Pins on the event node: none.

1. GET `ActiveAdvisoryWidget` variable → **Is Valid** → True exec:
2. **Remove From Parent** (Target ← `ActiveAdvisoryWidget`)
3. **SET `ActiveAdvisoryWidget`** to null (clear the variable so it doesn't hold a stale ref)

```
Event: OnDismissCombatAdvisory (BIE)
  │ (no params)
  │
  ▼
GET ActiveAdvisoryWidget ──► [Is Valid]
    │ Not Valid ──► (return — nothing to dismiss)
    │ Is Valid  ──►
          GET ActiveAdvisoryWidget ──► [Remove From Parent]
                                   │
                                   └──► [SET ActiveAdvisoryWidget] ◄── null literal
```
> **Why null the variable:** Without the null-SET, a second dismiss event (or any Is Valid check) would find a stale destroyed widget and potentially crash when calling functions on it.

---

### VDialogueWidget
**Blueprint name:** `WBP_DialogueWidget`  
**Content path:** `Content/UI/Dialogue/WBP_DialogueWidget`  
**Created by:** `VDialogueManager::StartDialogue()` → `AddToViewport(50)`  
**Input mode:** Game and UI (player can still look; choices are UI)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│  [Speaker Portrait]          [Listener Portrait]   │
│  140×180 NPC art             140×180 shadow/real   │
│                                                    │
│  ┌──────────────────────────────────────────────┐  │
│  │ Speaker Name                                 │  │
│  │ "Dialogue text appears here, wrapped across  │  │
│  │  multiple lines as needed..."                │  │
│  └──────────────────────────────────────────────┘  │
│  ░░░░░░░░░░░░░░░── Auto-Advance Bar               │
│         [Choice A]  [Choice B]  [Choice C]         │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
├── [bottom-center] Dialogue Box            pos (-560, -180)  size 1120×160
│   └── Overlay
│       ├── Image  [dark translucent panel bg]   fill
│       ├── Text Block  [Speaker Name]            top-left, bold 13pt, pos (16, 8)
│       └── Text Block  [Dialogue Text]           fill with 16px padding, 14pt, wrap
├── [bottom-left]   Portrait Left           pos (60, -220)   size 140×180
│   └── Image  [Speaker Portrait]          ← NPC / companion who is speaking. Always shows a real
│                                            texture via GetPortraitTexture(ExpressionKey). Mark
│                                            "Is Variable" in the Designer so it appears in My
│                                            Blueprint → Variables as "Speaker Portrait".
├── [bottom-right]  Portrait Right          pos (-200, -220) size 140×180
│   └── Image  [Listener Portrait]         ← The protagonist (listener). Before Quest 3 this is
│                                            always the shadow silhouette (ShadowPortraitMID).
│                                            After Quest 3 it switches to the player's chosen
│                                            character portrait. Mark "Is Variable" in the Designer
│                                            so it appears as "Listener Portrait".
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
>    - **If you want to animate the shadow transition** (fade from normal to silhouette): instead of snapping ShadowIntensity directly to 1.0, use Event Tick with elapsed-time variables (see "Animating numbers" section). On each tick, interpolate a float from 0.0→1.0 over 0.3 s and call `Set Scalar Parameter Value` (Target: ShadowPortraitMID, Parameter Name: "ShadowIntensity", Value: interpolated float)
>
> ---
>
> **STEP B — Shadow protagonist setup in Event Construct (runs once when widget is created)**
>
> 1. Open `WBP_VDialogueWidget` Event Graph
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
> `RefreshPortrait` has the exact C++ signature:
> ```
> void RefreshPortrait(UVSpeakerDisplayData* SpeakerData, FName ExpressionKey, bool bShowShadow)
> ```
> - `SpeakerData` — a UObject reference (not a struct; there is no Break node for it)
> - `ExpressionKey` — an `FName` expression string such as `"neutral"`, `"happy"`, `"angry"` — **not** an integer index
> - `bShowShadow` — Blueprint pin label: **Show Shadow**
>
> This BIE has **two independent jobs** — wire both, with no exec connection between them:
>
> ---
>
> **C1 — Speaker Portrait (unconditional, always runs)**
>
> The Speaker Portrait shows the NPC/companion who is speaking. It always uses a real texture.
>
> 1. Drag off the **Speaker Data** input pin → search `GetPortraitTexture` → place it
>    - `Expression` pin → wire from the **Expression Key** input pin
>    - This function is `BlueprintPure` (no exec pin) and automatically falls back to `"neutral"` if the key is missing
> 2. **GET `Speaker Portrait`** (My Blueprint → Variables → Speaker Portrait; mark **Is Variable** in Designer if not there) → drag off its **blue output pin** → search **`Set Brush from Texture`** → place it
>    - `Target` pin → auto-wired from the Speaker Portrait GET
>    - `Texture` pin → drag from the **Return Value** of GetPortraitTexture into this pin
>
> ---
>
> **C2 — Listener Portrait (conditional on Show Shadow)**
>
> The Listener Portrait shows the protagonist. Before Quest 3 they are always a shadow silhouette.
>
> 1. Place a **Branch** node → `Condition` pin → wire from **Show Shadow** input pin
>
> **Show Shadow = True** (protagonist is a shadow):
> - **GET** `ShadowPortraitMID` → drag off its output pin → search `Set Scalar Parameter Value` (choose the version with **Target: Material Instance Dynamic**, not the Collection version) → place it
>   - `Target` pin → auto-wired from the ShadowPortraitMID GET
>   - `Parameter Name` → type exactly `ShadowIntensity`
>   - `Value` → `1.0`
> - **GET `Listener Portrait`** (My Blueprint → Variables → Listener Portrait; mark **Is Variable** in Designer if not there) → drag off its **blue output pin** → search **`Set Brush from Material`** → place it
>   - `Target` pin → auto-wired from the Listener Portrait GET
>   - `In Material` pin → **GET `ShadowPortraitMID`** (place a second GET node) → wire here
>   - Wire the exec out of **Set Scalar Parameter Value** into the exec in of **Set Brush from Material**
>
> **Show Shadow = False** (protagonist has a real portrait — post-Quest 3):
> - **GET `ShadowPortraitMID`** → **Set Scalar Parameter Value** (Parameter Name `ShadowIntensity`; Value `0.0`) — clears the shadow so the material renders the texture normally
> - **GET `ShadowPortraitMID`** → **Set Texture Parameter Value** (Parameter Name `PortraitTexture`; Value: protagonist portrait texture) — assign the protagonist's real portrait into the material's texture slot
> - **Set Brush from Material** (Target: **GET `Listener Portrait`**; In Material: ShadowPortraitMID 3rd GET)
> - The `PortraitTexture` source (which texture to pass) depends on the character creation result — wire that up when protagonist portrait assets are assigned in a later phase. The node structure above is already correct.

---

**STEP D — OnDialogueOpened wiring**

This BIE fires **once per dialogue session**, before the first node is shown. Use it to animate the panel in and switch input mode.

Pins on the event node: `Dialogue ID` (FName) — the ID of the dialogue asset that just started. You can ignore this pin if you don't need to branch on it.

1. Drag exec out → **Play Animation** → `In Animation` = **`Anim_DialogueOpen`**
   - Create this animation: Canvas Panel (root) → Render Opacity, keyframe 0.0 s = 0.0, keyframe 0.2 s = 1.0 (fade-in mirror of `Anim_DialogueClose`)
2. Drag exec out of Play Animation (not On Finished) → **Get Player Controller** → **Set Input Mode Game and UI**
   - `Player Controller` ← Get Player Controller result
   - `In Widget to Focus` ← leave None (focus stays on the game viewport; choice buttons receive clicks via UMG hit-testing)
3. Drag exec out → **Set Show Mouse Cursor**
   - `Target` ← Get Player Controller
   - `Show Mouse Cursor` = true (checked)

```
Event: OnDialogueOpened (BIE)
  │ Dialogue ID (FName) — ignored unless you need to branch
  │
  ▼
[Play Animation] ◄── Anim_DialogueOpen   (Canvas Panel Opacity 0→1, 0.2 s)
  │ (exec out, not On Finished)
  ▼
[Get Player Controller] ──► [Set Input Mode Game and UI]
  ▼
[Get Player Controller] ──► [Set Show Mouse Cursor] ◄── true
```

> **Why set input mode here and not in Event Construct:** The widget may be constructed once and reused; input mode should only be set when a dialogue session *actively begins*. `OnDialogueOpened` fires exactly at that moment. `Event Construct` fires at widget creation, which can happen earlier (e.g. pre-warming the widget pool).

---

**STEP E — OnNodeDisplayed wiring**

This BIE fires every time a new dialogue line is pushed to the screen. It sets the text, plays the reveal animation, and shows or hides the choice panel.

Pins on the event node:
- **Dialogue Text** — `FText`, the line to display
- **Speaker Name** — `FText`, the speaker's display name
- **Has Choices** — `bool`, true if this node has player choice options

1. Drag off the event exec pin → search `Set Text (Text)` → place it
   - `Target` pin → **GET `Dialogue Text Block`** (My Blueprint → Variables → Dialogue Text Block; mark **Is Variable** in Designer if not already)
   - `In Text` pin → wire from **Dialogue Text** input pin
2. Drag off the exec out of the first Set Text → search `Set Text (Text)` again → place a second one
   - `Target` pin → **GET `Speaker Name Text Block`**
   - `In Text` pin → wire from **Speaker Name** input pin
3. Drag off exec → search `Play Animation` → place it
   - `In Animation` → **`Anim_TextReveal`** — you will create this animation (see Note below)
   - Leave **Start At Time** = 0.0, **Num Loops to Play** = 1, **Play Mode** = Forward
4. Right-click the **Play Animation** node header → select **Add On Finished** — this adds an `On Finished` exec output pin
5. From **Play Animation** exec in (not On Finished) also branch the VO:
   - Drag off the exec out of Set Speaker Name Text → place **GetCurrentNodeData** (BlueprintPure, no exec) → right-click result → **Break FVDialogueNode** → find the `VoiceAsset` output pin → place **Is Valid** (Object) → wire `VoiceAsset` into the **Object** pin
   - **Is Valid** True exec pin → **Play Sound 2D** → `Sound` pin ← `VoiceAsset` pin from the Break node
   - Then continue the Is Valid exec (both True after Play Sound 2D, and False) into the **Play Animation** exec
6. From **On Finished** (step 4) → place a **Branch** node → `Condition` → wire from **Has Choices** input pin
   - **True** exec → **GET `Choice Panel`** → **Set Visibility** (Visibility = Visible) → call `RebuildChoiceButtons()` (no params)
   - **False** exec → **GET `Choice Panel`** → **Set Visibility** (Visibility = Hidden)

> **Note — creating Anim_TextReveal:** In UMG Designer with WBP_DialogueWidget open, click **Animations** panel (bottom-left) → **+ Animation** → name it `Anim_TextReveal`. Click the timeline track area → **+ Track** → pick **Dialogue Text Block** → **Add Property** → choose **Render Opacity**. Set keyframe at 0.0 s = 0.0, keyframe at 0.15 s = 1.0. Done — a 0.15-second fade-in.

```
Event: OnNodeDisplayed (BIE)
  │ Dialogue Text (FText)  │ Speaker Name (FText)  │ Has Choices (bool)
  │
  ▼
GET DialogueTextBlock  ──► [Set Text] ◄── Dialogue Text
GET SpeakerNameTextBlock ──► [Set Text] ◄── Speaker Name
  │
  ▼
[Get Current Node Data] (Pure) ──► [Break FVDialogueNode] ──► VoiceAsset (USoundBase*)
[Is Valid (Object)] ◄── VoiceAsset
    │ True  ──► [Play Sound 2D] ◄── VoiceAsset
    │ False ──► (skip)
  │
  ▼
[Play Animation] ◄── Anim_TextReveal
    │ On Finished ──►
         [Branch] ◄── Has Choices
             │ True  ──► GET ChoicePanel ──► [Set Visibility (Visible)]
             │            ──► [Rebuild Choice Buttons] (no params)
             └── False ──► GET ChoicePanel ──► [Set Visibility (Hidden)]
```

---

**STEP F — RebuildChoiceButtons wiring**

This is a custom event you call from `OnNodeDisplayed`. It clears the choice vertical box and re-populates it with fresh buttons for the current node's choices.

Override this BIE from My Blueprint → Functions → Override. Pins: none.

1. Drag exec out → **GET `Choice Vertical Box`** → **Clear Children**
   - This removes all previously created WBP_ChoiceButton widgets
2. Drag exec out of Clear Children → place **GetFilteredChoiceCount** (BlueprintPure) → right-click result → promote to local variable `ChoiceCount` (optional, for clarity)
3. Drag exec → place **For Loop**
   - `First Index` = 0
   - `Last Index` = GetFilteredChoiceCount result − 1 → place a **Subtract (Integer)** node: A ← GetFilteredChoiceCount, B = 1 → wire result to Last Index
4. From **Loop Body** exec → **Create Widget**
   - `Class` = `WBP_ChoiceButton`
   - `Owning Player` = **Get Player Controller** (no index)
5. Right-click the **Return Value** of Create Widget → **Promote to local variable** → name it `NewButton`
6. **GET NewButton** → search for its **Label** text component (your WBP_ChoiceButton must have a Text Block variable named `Label` marked Is Variable) → **Set Text**
   - `In Text` ← **GetDisplayChoiceText** → pass **For Loop Index** pin into its `FilteredChoiceIndex` parameter
7. **GET `Choice Vertical Box`** → **Add Child to Vertical Box** → `Content` ← GET NewButton
8. **GET NewButton** → find its **Button** variable (the UButton inside WBP_ChoiceButton, marked Is Variable) → drag off → **Assign On Clicked** (not Bind — use Assign to get an inline event)
   - From the generated **On Clicked** event: call **HandleChoiceSelected** → `Filtered Choice Index` ← **For Loop Index**
   - **Important:** For Loop Index must be captured per-iteration. Since Blueprint closures don't capture loop vars by value, promote **For Loop Index** to a local int variable first, then wire that local into HandleChoiceSelected.

> **Note — WBP_ChoiceButton setup:** You need a separate widget Blueprint named `WBP_ChoiceButton` with at minimum a `Button` (UButton, Is Variable) and a child `Text Block` named `Label` (Is Variable). The RebuildChoiceButtons loop drives both.

```
Event: RebuildChoiceButtons (BIE — override from My Blueprint)
  │ (no params)
  │
  ▼
GET ChoiceVerticalBox ──► [Clear Children]
[Get Filtered Choice Count] (Pure) ──► count (int32)
[Subtract Int] A=count  B=1 ──► last index
[For Loop] First=0  Last=last index
    │ Loop Body — Index
    ▼
[Create Widget] Class=WBP_ChoiceButton  Owning Player=[Get Player Controller]
    │ Return Value ──► [Promote to local var: NewButton]
    ▼
[Get Display Choice Text] (Pure) ◄── Index ──► choice FText
GET NewButton → Label Text Block ──► [Set Text] ◄── choice FText
GET ChoiceVerticalBox ──► [Add Child to Vertical Box] ◄── GET NewButton
GET NewButton → Button ──► [Assign On Clicked]
    │ On Clicked event ──►
         index_captured (local int) ──► [Handle Choice Selected] ◄── index_captured
```
> **Why promote Index to a local var first:** Blueprint For Loop's Index pin is not captured per-closure — if you wire Index directly into HandleChoiceSelected inside the OnClicked event, all buttons end up calling with the *last* loop value. Promote to a local int each iteration to capture the correct value.

---

**STEP G — OnDialogueEnded wiring**

This BIE fires when the dialogue system has finished all nodes and closed the session. It plays the close animation and removes the widget.

Pins on the event node: none.

1. Drag exec out → place **Play Animation**
   - `In Animation` → **`Anim_DialogueClose`** (create this: Canvas Panel root → Render Opacity 1→0 over 0.2 s)
2. Right-click **Play Animation** header → **Add On Finished**
3. From **On Finished** exec → **Remove From Parent** (Target = self — leave unconnected, defaults to self)
4. Drag exec out of Remove From Parent → **Get Player Controller** (no index) → **Set Input Mode Game Only**
   - `Player Controller` ← Get Player Controller result
5. Drag exec out → **Set Show Mouse Cursor**
   - `Target` ← Get Player Controller (place another GET or promote to variable)
   - `Show Mouse Cursor` = false (unchecked)

> **Note — creating Anim_DialogueClose:** Same process as Anim_TextReveal. + Animation → name `Anim_DialogueClose`. Track → Canvas Panel (the root, named CanvasPanel_Dialogue or similar) → Render Opacity. Keyframe 0.0 s = 1.0, keyframe 0.2 s = 0.0.

```
Event: OnDialogueEnded (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_DialogueClose  (Canvas Panel Render Opacity 1→0, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
              │
              ▼
         [Get Player Controller] ──► [Set Input Mode Game Only] ◄── player controller
                                ──► [Set Show Mouse Cursor] ◄── player controller
                                     Show Mouse Cursor = false (unchecked)
```

---

**STEP G — SetAutoAdvanceBarVisible wiring**

This BIE is called by the dialogue system when a linear (no-choice) node begins. If auto-advance is on, the bar fills over `TotalSeconds` then auto-confirms.

Pins on the event node:
- **Visible** — `bool`, whether to show the bar
- **Total Seconds** — `float`, how long before auto-advance fires

1. Drag exec out → **Branch** → `Condition` ← **Visible** pin
2. **True** exec → **GET `Auto-Advance Bar`** (My Blueprint → Variables → Auto-Advance Bar; mark Is Variable) → **Set Visibility** → Visibility = **Visible**
3. Drag exec out of Set Visibility → **GET `Auto-Advance Bar`** → **Set Percent** → `Percent` = `0.0` (resets the bar to empty before the fill begins)
4. Drag exec out → **Play Animation**
   - `In Animation` → **`Anim_ProgressFill`** (create this: Auto-Advance Bar → Percent 0→1 over exactly **1 second**)
   - `Playback Speed` pin ← place a **Divide (Float)** node: A = `1.0`, B ← **Total Seconds** input pin → wire result here
   - This makes a 3-second line play the animation at 0.333× speed, a 5-second line at 0.2×, etc.
5. Right-click **Play Animation** header → **Add On Finished**
6. From **On Finished** exec → **HandleConfirmPressed** (no params) — this advances dialogue exactly as if the player pressed confirm
7. **False** exec (from the Branch) → **GET `Auto-Advance Bar`** → **Set Visibility** → Visibility = **Hidden**

> **Note — creating Anim_ProgressFill:** + Animation → name `Anim_ProgressFill`. Track → Auto-Advance Bar (Progress Bar widget) → Percent. Keyframe 0.0 s = 0.0, keyframe 1.0 s = 1.0. The animation is always 1 second long — the Playback Speed parameter scales it at runtime.

```
Event: SetAutoAdvanceBarVisible (BIE)
  │ Visible (bool)   │ Total Seconds (float)
  │
  ▼
[Branch] ◄── Visible
    │ True  ──►
    │    GET AutoAdvanceBar ──► [Set Visibility (Visible)]
    │    GET AutoAdvanceBar ──► [Set Percent] ◄── 0.0  (reset before fill starts)
    │         │
    │         ▼
    │    [Divide (float)] A=1.0  B=Total Seconds ──► playback speed
    │    [Play Animation] ◄── Anim_ProgressFill
    │         Playback Speed ◄── playback speed result
    │         │ On Finished ──►
    │              [Handle Confirm Pressed] (no params — advances dialogue)
    │
    └── False ──►
           GET AutoAdvanceBar ──► [Set Visibility (Hidden)]
```
> **Why 1.0 / TotalSeconds:** The animation is always authored at 1-second duration. Dividing gives the correct scalar — a 5-second line plays at 0.2×, a 2-second line at 0.5×. This avoids creating a separate animation per line length.

---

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
| `OnDialogueOpened(DialogueID)` | Dialogue session begins (before first node) | **Play Animation → `Anim_DialogueOpen`** (Canvas Panel Opacity 0→1, 0.2 s); exec out (not On Finished) → **Get Player Controller** → **Set Input Mode Game and UI**; exec out → **Set Show Mouse Cursor** (true) |
| `OnNodeDisplayed(DialogueText, SpeakerName, bHasChoices)` | New node shown | **Set Text** on Speaker Name Text Block using **Speaker Name** pin; **Set Text** on Dialogue Text Block using **Dialogue Text** pin; **Play Animation with Finished event → `Anim_TextReveal`** (create: Dialogue Text Render Opacity 0→1, 0.15 s); **Branch** on **Has Choices** → True: call `RebuildChoiceButtons()` + **Set Visibility** (Choice Panel, Visible) → False: **Set Visibility** (Choice Panel, Hidden) |
| `RefreshPortrait(SpeakerData, ExpressionKey, Show Shadow)` | Node shown | **Two independent paths — no exec link between them.** (1) **Speaker Portrait (always):** **Speaker Data** → **GetPortraitTexture(Expression Key)** [BlueprintPure, FName key e.g. `"neutral"`, auto-fallback built in] → **Set Brush from Texture** (Target: **GET Speaker Portrait**; Texture: GetPortraitTexture result). (2) **Listener Portrait (conditional):** **Branch** on **Show Shadow** → True: **GET ShadowPortraitMID** → **Set Scalar Parameter Value** (Parameter Name `ShadowIntensity`; Value `1.0`) → **Set Brush from Material** (Target: **GET Listener Portrait**; In Material: ShadowPortraitMID 2nd GET) → False: **GET ShadowPortraitMID** → **Set Scalar Parameter Value** (Parameter Name `ShadowIntensity`; Value `0.0`) → **Set Texture Parameter Value** (Parameter Name `PortraitTexture`; Value: protagonist portrait texture) → **Set Brush from Material** (Target: **GET Listener Portrait**; In Material: ShadowPortraitMID 3rd GET). **Note:** `SpeakerData` is `UVSpeakerDisplayData*` (UObject — no Break node). `ExpressionKey` is `FName`, not int32. |
| `RebuildChoiceButtons()` | New choice node | **Clear Children** on Choice Vertical Box → **Get Filtered Choice Count** → **For Loop** (Last Index = count − 1) → body: **Create Widget** (class `WBP_ChoiceButton`) → **Set Text** on the new widget's label using **Get Display Choice Text** (pass **For Loop Index**) → **Add Child to Vertical Box**; bind the new widget's button **OnClicked** → **Handle Choice Selected** (pass the same **For Loop Index**) |
| `OnDialogueEnded()` | Dialogue ends | **Play Animation with Finished event → `Anim_DialogueClose`** (create: whole Canvas Panel Render Opacity 1→0, 0.2 s) → **On Finished** exec pin → **Remove From Parent** → **Set Input Mode Game Only** (target: **Get Player Controller**) → **Set Show Mouse Cursor** (false) |
| `SetAutoAdvanceBarVisible(bVisible, TotalSeconds)` | Linear node | **Branch** on **b Visible** → True: **Set Visibility** (Auto-Advance Progress Bar, Visible) → **Set Percent** (0.0) → **Play Animation with Finished event → `Anim_ProgressFill`** (create: Progress Bar Percent 0→1 over 1 s; then set **Playback Speed** = `1.0 / TotalSeconds` so the animation duration scales to match line length) → **On Finished**: call `HandleConfirmPressed()` to advance → False: **Set Visibility** (Auto-Advance Progress Bar, Hidden) |

---

### VInventoryWidget
**Blueprint name:** `WBP_InventoryWidget`  
**Content path:** `Content/UI/Inventory/WBP_InventoryWidget`  
**Created by:** VPlayerController on pause input action → `AddToViewport(50)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░ Background Blur ░░░░░░░░░░░░░░░░░░░░░ │
│  ┌──────────────────────────────────────────────┐  │
│  │  INVENTORY                                   │  │
│  ├──────────────────────┬───────────────────────┤  │
│  │ Item Grid (6 cols)   │  [Item Icon 100×100]  │  │
│  │ [■][■][■][■][■][■]   │  Item Name            │  │
│  │ [■][■][■][■][■][■]   │  Description text     │  │
│  │ [■][■][■][■][■][■]   │  wraps here...        │  │
│  │ [■][■][■]            │                       │  │
│  │                      │  [Use / Equip]        │  │
│  └──────────────────────┴───────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — PopulateItemGrid wiring**

Fires when the inventory opens or after any transaction. Rebuilds the item grid from scratch.

Pins on the event node: none.

1. GET `CachedInventory` → call **Get All Items** (returns `TArray<FVItemEntry>` or similar)
2. GET the Uniform Grid Panel widget (Is Variable) → **Clear Children**
3. **For Each Loop** over the items array
4. From **Loop Body**: **Create Widget** → Class = `WBP_InventoryItemSlot` → `Owning Player` = **Get Player Controller**
5. Pass item data into the slot widget via a custom function on `WBP_InventoryItemSlot` (e.g. `InitSlot(FVItemEntry)`)
6. Calculate grid position: **Modulo (Int)** → A = **For Each Index**, B = 6 → this gives the Column. **Divide (Int)** → A = **For Each Index**, B = 6 → this gives the Row.
7. GET Uniform Grid Panel → **Add Child to Uniform Grid** → `Content` ← the new slot widget; **Column** ← Modulo result; **Row** ← Divide result

> **Note:** `WBP_InventoryItemSlot` needs its own button OnClicked bound to call `ShowItemDetail` on the parent inventory widget. Do that inside `WBP_InventoryItemSlot` by passing the parent widget ref through the init function.

```
Event: PopulateItemGrid (BIE)
  │ (no params)
  │
  ▼
GET CachedInventory ──► [Get All Items] (Callable) ──► items array
GET ItemGridPanel (Uniform Grid Panel, Is Variable) ──► [Clear Children]
[For Each Loop] ◄── items array
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Create Widget] Class=WBP_InventoryItemSlot  Owning Player=[Get Player Controller]
    │ Return Value ──► [InitSlot(Array Element)] (custom func on slot widget)
    ▼
[Modulo (Int)] A=For Each Index  B=6 ──► column
[Divide (Int)] A=For Each Index  B=6 ──► row
GET ItemGridPanel ──► [Add Child to Uniform Grid]
    Content  ◄── slot widget Return Value
    Column   ◄── column result
    Row      ◄── row result
```

---

**STEP B — PopulateWeaponSlots wiring**

Fires when the inventory opens or after equipping/unequipping. Updates the equipped weapon display.

Pins on the event node: none.

1. GET `CachedInventory` → **Get Outer** (or store the owning character reference) → **Get Component by Class** → Class = `UVEquipmentComponent`
2. **Is Valid** check on the component
3. Call **Get Equipped Weapons** on the equipment component (returns weapon data per slot)
4. For each weapon slot (slot 0 = primary, slot 1 = secondary): GET the slot Image widget (Is Variable) → **Set Brush from Texture** using the weapon's icon texture; GET the slot stat Text Block → **Set Text** using weapon ATK/element data

> **Note:** If a slot is empty, **Set Brush from Texture** to a placeholder "empty slot" texture and clear the stat text.

```
Event: PopulateWeaponSlots (BIE)
  │ (no params)
  │
  ▼
GET CachedInventory ──► [Get Outer] ──► owning character (AVBaseCharacter*)
owning character ──► [Get Component by Class] Class=UVEquipmentComponent ──► equip comp
[Is Valid] ◄── equip comp
    │ Not Valid ──► (return)
    │ Is Valid  ──►
         equip comp ──► [Get Equipped Weapons] ──► weapons array (indexed by slot)
         [For Loop] First=0  Last=1  (slot 0=primary, slot 1=secondary)
             │ Loop Body — Index
             ▼
         [Get (Index)] ◄── weapons array ──► weapon data (UVWeaponData*)
         [Is Valid] ◄── weapon data
             │ Is Valid  ──►
             │    weapon data ──► [Get Icon] (Pure) ──► icon texture
             │    GET WeaponSlotImages ── [Get (Index)] ──► slot Image
             │    slot Image ──► [Set Brush from Texture] ◄── icon texture
             │    weapon data ──► [Get ATK] (Pure) ──► [To Text (Int)] ──► ATK text
             │    GET WeaponStatTexts ── [Get (Index)] ──► stat Text Block
             │    stat Text Block ──► [Set Text] ◄── ATK text
             └── Not Valid ──►
                    GET WeaponSlotImages ── [Get (Index)] ──► [Set Brush from Texture] ◄── empty slot texture
                    GET WeaponStatTexts  ── [Get (Index)] ──► [Set Text] ◄── empty FText
```

---

**STEP C — ShowItemDetail wiring**

Fires when the player clicks an inventory item. Populates the detail panel on the right.

Pins on the event node:
- **Selected Item** — `UVItemData*` object reference (not a struct — no Break node; call functions on it directly)

1. **Is Valid** check on **Selected Item**
2. Call the item's getter functions (these are BlueprintPure on UVItemData): get `ItemName`, `ItemDescription`, `ItemIcon`, `ItemType`
3. **Set Text** on Item Name Text Block ← `ItemName`
4. **Set Text** on Item Desc Text Block ← `ItemDescription`
5. **Set Brush from Texture** on Item Icon Image ← `ItemIcon` texture
6. **Switch on EVItemType** (ItemType):
   - `Weapon`: **Set Is Enabled** (Use/Equip button, true) → **Set Text** ("EQUIP") → bind OnClicked to call `TryEquipWeapon(SelectedItem, 0, CachedCharacterLevel)`
   - `Consumable`: **Set Is Enabled** (Use/Equip button, true) → **Set Text** ("USE") → bind OnClicked to use item via inventory
   - `KeyItem`: **Set Is Enabled** (Use/Equip button, false) → **Set Text** ("KEY ITEM")

```
Event: ShowItemDetail (BIE)
  │ Selected Item (UVItemData* — UObject, no Break node)
  │
  ▼
[Is Valid] ◄── Selected Item
    │ Not Valid ──► (return)
    │ Is Valid  ──►
         Selected Item ──► [Get Item Name]        (Pure) ──► item FText
         Selected Item ──► [Get Item Description] (Pure) ──► desc FText
         Selected Item ──► [Get Item Icon]        (Pure) ──► icon texture
         Selected Item ──► [Get Item Type]        (Pure) ──► EVItemType
         GET ItemNameText   ──► [Set Text] ◄── item FText
         GET ItemDescText   ──► [Set Text] ◄── desc FText
         GET ItemIconImage  ──► [Set Brush from Texture] ◄── icon texture
              │
              ▼
         [Switch on EVItemType] ◄── EVItemType
             │ Weapon     ──► GET UseEquipButton ──► [Set Is Enabled (true)]
             │                                   ──► [Set Text ("EQUIP")]
             │                                   ──► [Assign On Clicked]
             │                                         ──► [Try Equip Weapon]
             │                                              Selected Item, Slot=0
             │                                              GET CachedCharacterLevel
             │ Consumable ──► GET UseEquipButton ──► [Set Is Enabled (true)]
             │                                   ──► [Set Text ("USE")]
             │                                   ──► [Assign On Clicked] ──► use item
             └── Key Item ──► GET UseEquipButton ──► [Set Is Enabled (false)]
                                                 ──► [Set Text ("KEY ITEM")]
```

---

### VSkillTreeWidget
**Blueprint name:** `WBP_SkillTreeWidget`  
**Content path:** `Content/UI/SkillTree/WBP_SkillTreeWidget`  
**Created by:** VPlayerController (character menu — Skills tab) → `AddToViewport(50)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────┬─────────────────────────────────┐│
│  │ [Class Badge]│  Skill Graph                    ││
│  │  Class Name  │  [Node]──[Node]──[Node]          ││
│  │  SP: 5       │     └──[Node]──[Node]            ││
│  │  ──────────  │         └──[Node]                ││
│  │  Tier 1      │  [Node]──[Node]──[Node]          ││
│  │  Tier 2      │     └──[Node]                    ││
│  │  Tier 3      │  [Node]──[Node]──[Node]          ││
│  │  Tier 4      │                                  ││
│  │  Tier 5      │  ●=unlocked  ○=locked  ★=master ││
│  └──────────────┴─────────────────────────────────┘│
└────────────────────────────────────────────────────┘
```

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

**STEP A — PopulateNodeWidgets wiring**

Fires when the skill tree screen opens. Builds all skill node buttons in the graph area.

Pins on the event node: none.

1. GET `CachedSkillTree` → call **Get All Nodes** (returns `TArray<FVSkillNodeData>` or array of `UVSkillNode*`)
2. GET the Skill Graph Canvas Panel (Is Variable) → **Clear Children**
3. **For Each Loop** over the nodes array
4. From **Loop Body**: **Create Widget** → Class = `WBP_SkillNodeButton` → `Owning Player` = **Get Player Controller**
5. Call a custom init function on `WBP_SkillNodeButton` passing the node data (NodeID, icon texture, tier, cost)
6. Call **Can Unlock Node** (BlueprintPure, pass the node's ID) → pass the bool to the slot widget to set button **Set Is Enabled**
7. **Add Child to Canvas Panel** → `Content` ← the new node widget
8. **Slot as Canvas Panel Slot** on the new widget → **Set Position** → `In Position` = **Make Vector2D** (node's X, Y position from the skill tree data)
9. Draw connector lines: for each node that has a prerequisite, draw a 2px Image widget between the node and its prerequisite using the same Canvas Panel (size the Image's height to match the vertical gap)

> **Note:** The prerequisite connector lines can be skipped in a first pass. Build node buttons first, then add connector lines as a second For Each Loop pass once all node positions are established.

```
Event: PopulateNodeWidgets (BIE)
  │ (no params)
  │
  ▼
GET CachedSkillTree ──► [Get All Nodes] (Callable) ──► nodes array
GET SkillGraphCanvas (Canvas Panel, Is Variable) ──► [Clear Children]
[For Each Loop] ◄── nodes array
    │ Loop Body — Array Element (UVSkillNode* or FVSkillNodeData)
    ▼
[Create Widget] Class=WBP_SkillNodeButton  Owning Player=[Get Player Controller]
    │ Return Value ──► new node widget
    ▼
new node widget ──► [InitNode(node data)] (custom func — passes NodeID, icon, tier, cost)
[Can Unlock Node] (Pure) ◄── node data NodeID ──► bool
new node widget ──► [Set Is Enabled] ◄── can unlock bool
GET SkillGraphCanvas ──► [Add Child to Canvas Panel] ◄── new node widget
new node widget ──► [Slot as Canvas Panel Slot]
    │ ──► [Set Position] ◄── [Make Vector2D] ◄── node X, node Y  (from node data)
```

---

**STEP B — OnNodeUnlocked wiring**

Fires after a node is successfully unlocked. Updates the visual state of that node and its neighbors.

Pins on the event node:
- **Unlocked Node ID** — `FName`, the ID of the node that was just unlocked

1. **For Each Loop** over all `WBP_SkillNodeButton` children of the Skill Graph Canvas Panel (use **Get All Children** on the Canvas Panel)
2. Inside loop: call a custom pure function on the child widget to get its bound NodeID → **Branch** on NodeID == **Unlocked Node ID**
3. **True**: call a custom function on the node widget to switch its border/icon to "unlocked" state (e.g. bright tint)
4. After the loop: call **Update SP Display** (the BIE below) to refresh the SP counter
5. Second **For Each Loop** over all children again → for each: call **Can Unlock Node** (pass its NodeID) → **Set Is Enabled** on the node's button to reflect the updated state

```
Event: OnNodeUnlocked (BIE)
  │ Unlocked Node ID (FName)
  │
  ▼
GET SkillGraphCanvas ──► [Get All Children] ──► node widgets array
[For Each Loop] ◄── node widgets array   (pass 1: find and update unlocked node)
    │ Loop Body — Array Element
    ▼
Array Element ──► [Cast to WBP_SkillNodeButton] ──► node btn
node btn ──► [Get Node ID] (custom Pure) ──► this node's FName
[Branch] ◄── [Equal (Name)] ◄── this node FName, Unlocked Node ID
    │ True ──► node btn ──► [Set Unlocked State] (custom func — swaps icon/tint)
    └── False ──► (skip)
[Update SP Display] (call this BIE after loop — refreshes SP counter)
[For Each Loop] ◄── node widgets array   (pass 2: re-evaluate all enabled states)
    │ Loop Body
    ▼
Array Element ──► [Cast to WBP_SkillNodeButton] ──► node btn2
node btn2 ──► [Get Node ID] ──► nodeID2
[Can Unlock Node] (Pure) ◄── nodeID2 ──► bool
node btn2 ──► [Set Is Enabled] ◄── bool
```

---

**STEP C — UpdateSPDisplay wiring**

Fires when SP changes. Updates the skill points counter label.

Pins on the event node: none.

1. GET `CachedAvailableSP` (BlueprintReadOnly int32)
2. **To Text (Int)** → input ← `CachedAvailableSP`
3. **Append** ← " SP Available"
4. GET Skill Points Text Block (Is Variable) → **Set Text** ← Append result

```
Event: UpdateSPDisplay (BIE)
  │ (no params)
  │
  ▼
GET CachedAvailableSP (BlueprintReadOnly int32)
[To Text (Int)] ◄── CachedAvailableSP ──► SP text
[Append] ◄── SP text  ◄── " SP Available" ──► assembled FText
GET SkillPointsTextBlock (Is Variable) ──► [Set Text] ◄── assembled FText
```

---

### VWorldMapWidget
**Blueprint name:** `WBP_WorldMapWidget`  
**Content path:** `Content/UI/WorldMap/WBP_WorldMapWidget`  
**Created by:** VPlayerController on map input action → `AddToViewport(90)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  [World Map Art — dark, continent silhouette]      │
│                                                    │
│    ● Firstaria   ● Traderna   ● Rimvael            │
│              ● Aethori                             │
│    ● Maren               ● Embral                  │
│         ● Durmghal  ● Lumaveth                     │
│                  ● Noxvael                         │
│           [ELEMENT VIEW]              [top-right]  │
│                                                    │
│       Charges: 4 / 6  [FAST TRAVEL]  [bottom]     │
└────────────────────────────────────────────────────┘
```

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
| `PopulateBeaconPins()` | Get **VWaystoneSubsystem** → call **Get All Unlocked Beacons** → **For Each Loop** → body: **Create Widget** (WBP_WaystonePin) → position on Map Container Canvas Panel using the beacon's map coordinates → **Add Child**; beacon texture = look up zone art from VDataRegistry; after loop completes → **Play Animation → `Anim_MapOpen`** (Map Background Render Opacity 0→1, 0.3 s) |
| `OnNewBeaconAdded(BeaconID)` | **Create Widget** (WBP_WaystonePin) → look up the new beacon's map coordinates from VWaystoneSubsystem → **Add Child** to Map Container Canvas Panel at that position |
| `UpdateChargeDisplay()` | Get **VWaystoneSubsystem** → **Get Charges** → **Set Text** on "Charges: X / 6" label (format as string: **Get Charges** → **To Text (Int)** → Append " / " → Append Max Charges) |
| `OnFastTravelLockChanged(bIsLocked)` | **Branch** on **b Is Locked** → True: **Set Visibility** (lock overlay, Visible) + grey-tint all pins via a **For Each** over child WBP_WaystonePin and **Set Color and Opacity** → False: remove tint + **Set Visibility** (lock overlay, Hidden) |
| `OnFastTravelConfirmed(DestinationID)` | **Play Animation with Finished event → `Anim_MapClose`** (create: Map Background Render Opacity 1→0, 0.3 s) → **On Finished**: **Open Level (by Name)** (level name from zone data lookup on **Destination ID**) → **Remove From Parent** |
| `OnZoneHovered(ZoneID)` | Get WBP_ZoneTooltipWidget child → call its populate function with **Zone ID** data → **Set Visibility** (Visible); reposition it near the hovered pin via **Slot as Canvas Slot → Set Position** |
| `OnZoneSelected(ZoneID)` | **Set Visibility** (WBP_ZoneBiomeInfoPanel child, Visible) → populate it with zone biome data |
| `OnZoneDeselected()` | **Set Visibility** (WBP_ZoneTooltipWidget, Hidden); **Set Visibility** (WBP_ZoneBiomeInfoPanel, Hidden) |
| `OnElementOverlayToggled(bEnabled)` | **Branch** → True: **For Each** over all WBP_WaystonePin children → call a custom function to switch their Image tint to the zone's element color (use `GetElementColor` on VHUD or VBlueprintQueryLibrary) → False: restore default white tint |

**STEP A — PopulateBeaconPins wiring**

Fires when the map opens. Creates one waystone pin widget per discovered waystone beacon.

Pins on the event node: none.

1. Get **VWaystoneSubsystem**: right-click event graph → search `Get Game Instance` → drag off → **Get Subsystem** → Class = `UVWaystoneSubsystem`
2. Call **Get All Unlocked Beacons** on the subsystem (returns `TArray<FName>` of beacon IDs)
3. GET the Map Container Canvas Panel (Is Variable) → **Clear Children**
4. **For Each Loop** over beacon IDs
5. From **Loop Body**: **Create Widget** → Class = `WBP_WaystonePin` → `Owning Player` = **Get Player Controller**
6. Pass the beacon ID to a custom init function on the pin widget
7. Look up the beacon's map coordinates: call **Get Beacon Map Position** on VWaystoneSubsystem (pass the beacon FName) → returns `FVector2D` screen coordinates
8. **Add Child to Canvas Panel** → `Content` ← new pin widget
9. **Slot as Canvas Panel Slot** → **Set Position** ← beacon map coordinates from step 7
10. After the For Each Loop **Completed** pin → **Play Animation → `Anim_MapOpen`** (Map Background Render Opacity 0→1, 0.3 s)

> **Designer setup:** Set the **Map Background** Image's **Render Opacity = 0** in the UMG Designer so the map starts invisible and fades in on open.

```
Event: PopulateBeaconPins (BIE)
  │ (no params)
  │
  ▼
[Get Game Instance] ──► [Get Subsystem] Class=UVWaystoneSubsystem ──► waystone sys
waystone sys ──► [Get All Unlocked Beacons] ──► beacon IDs (TArray<FName>)
GET MapContainerCanvas (Is Variable) ──► [Clear Children]
[For Each Loop] ◄── beacon IDs
    │ Loop Body — Array Element (FName beacon ID)
    ▼
[Create Widget] Class=WBP_WaystonePin  Owning Player=[Get Player Controller]
    │ Return Value ──► pin widget
    ▼
pin widget ──► [Init Pin(Array Element)] (custom func — passes beacon FName)
waystone sys ──► [Get Beacon Map Position] ◄── Array Element ──► FVector2D pos
GET MapContainerCanvas ──► [Add Child to Canvas Panel] ◄── pin widget
pin widget ──► [Slot as Canvas Panel Slot] ──► [Set Position] ◄── FVector2D pos
    │ Completed (For Each Loop finished)
    ▼
[Play Animation] ◄── Anim_MapOpen  (Map Background Render Opacity 0→1, 0.3 s)
```

---

**STEP B — OnNewBeaconAdded wiring**

Fires when a new waystone is discovered while the map is open. Adds a single new pin.

Pins on the event node:
- **Beacon ID** — `FName`

1. **Create Widget** → Class = `WBP_WaystonePin`
2. Pass **Beacon ID** to the pin widget's init function
3. Call **Get Beacon Map Position** on VWaystoneSubsystem (pass **Beacon ID**) → result is the position
4. GET Map Container Canvas Panel → **Add Child to Canvas Panel** → `Content` ← new pin
5. **Slot as Canvas Panel Slot** → **Set Position** ← position from step 3

```
Event: OnNewBeaconAdded (BIE)
  │ Beacon ID (FName)
  │
  ▼
[Create Widget] Class=WBP_WaystonePin  Owning Player=[Get Player Controller]
    │ Return Value ──► pin widget
    ▼
pin widget ──► [Init Pin(Beacon ID)]
[Get Game Instance] ──► [Get Subsystem] Class=UVWaystoneSubsystem ──► waystone sys
waystone sys ──► [Get Beacon Map Position] ◄── Beacon ID ──► FVector2D pos
GET MapContainerCanvas ──► [Add Child to Canvas Panel] ◄── pin widget
pin widget ──► [Slot as Canvas Panel Slot] ──► [Set Position] ◄── FVector2D pos
```

---

**STEP C — UpdateChargeDisplay wiring**

Fires when waystone charges change. Updates the "Charges: X / 6" label.

Pins on the event node: none.

1. Get **VWaystoneSubsystem** (same pattern as STEP A step 1)
2. Call **Get Charges** → returns `int32` current charges
3. **To Text (Int)** ← current charges → **Append** " / " → **Append** "6" (or use the subsystem's max charge constant)
4. **Append** "Charges: " at the front (use a second Append or format the string as "Charges: X / 6")
5. GET the charges Text Block (Is Variable) → **Set Text** ← assembled text

```
Event: UpdateChargeDisplay (BIE)
  │ (no params)
  │
  ▼
[Get Game Instance] ──► [Get Subsystem] Class=UVWaystoneSubsystem ──► waystone sys
waystone sys ──► [Get Charges] (Pure) ──► current int
[To Text (Int)] ◄── current ──► current text
[Append] ◄── "Charges: "  ◄── current text  ◄── " / "  ◄── "6" ──► assembled text
GET ChargesTextBlock (Is Variable) ──► [Set Text] ◄── assembled text
```

---

**STEP D — OnFastTravelLockChanged wiring**

Fires when fast travel is locked or unlocked (e.g. in a dungeon, mid-combat). Greys out all pins and shows/hides a lock overlay.

Pins on the event node:
- **b Is Locked** — `bool`

1. **Branch** on **b Is Locked**
2. **True** exec:
   - GET lock overlay widget → **Set Visibility (Visible)**
   - GET Map Container Canvas Panel → **Get All Children** → **For Each Loop** → body: cast each child to `WBP_WaystonePin` → **Is Valid** → **Set Color and Opacity** (R=0.4, G=0.4, B=0.4, A=1.0) — grey tint
3. **False** exec:
   - GET lock overlay → **Set Visibility (Hidden)**
   - **For Each Loop** over Map Container children → **Set Color and Opacity** (R=1, G=1, B=1, A=1.0) — restore white

```
Event: OnFastTravelLockChanged (BIE)
  │ b Is Locked (bool)
  │
  ▼
[Branch] ◄── b Is Locked
    │ True  ──►
    │    GET LockOverlay ──► [Set Visibility (Visible)]
    │    GET MapContainerCanvas ──► [Get All Children] ──► pins array
    │    [For Each Loop] ◄── pins array
    │        │ Loop Body — Array Element
    │        ▼
    │    [Cast to WBP_WaystonePin] ──► pin widget
    │    pin widget ──► [Set Color and Opacity] ◄── [Make Linear Color] R=0.4 G=0.4 B=0.4 A=1.0
    │
    └── False ──►
           GET LockOverlay ──► [Set Visibility (Hidden)]
           GET MapContainerCanvas ──► [Get All Children] ──► pins array
           [For Each Loop] ◄── pins array
               │ Loop Body
               ▼
           [Cast to WBP_WaystonePin] ──► pin widget
           pin widget ──► [Set Color and Opacity] ◄── [Make Linear Color] R=1 G=1 B=1 A=1.0
```

---

**STEP E — OnFastTravelConfirmed wiring**

Fires when the player confirms a fast travel destination. Plays the map close animation then loads the new level.

Pins on the event node:
- **Destination ID** — `FName`, the zone ID to travel to

1. **Play Animation with Finished event → `Anim_MapClose`**
   - Create `Anim_MapClose`: Map Background Image → Render Opacity 1→0 over 0.3 s
2. **On Finished** exec:
   - Look up the level name for **Destination ID** from VDataRegistry or VZoneManager → returns an FName or FString level name
   - **Open Level (by Name)** ← the level name
3. Wire exec from **Open Level** → **Remove From Parent**
4. Chain → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnFastTravelConfirmed (BIE)
  │ Destination ID (FName)
  │
  ▼
[Play Animation] ◄── Anim_MapClose  (Map Background Render Opacity 1→0, 0.3 s)
    │ On Finished ──►
         Destination ID ──► [Get Zone Level Name] (lookup via VDataRegistry/VZoneManager)
                        ──► level name FName/FString
         [Open Level (by Name)] ◄── level name
              │
              ▼
         [Remove From Parent]
              │
              ▼
         [Get Player Controller] ──► [Set Input Mode Game Only]
                                 ──► [Set Show Mouse Cursor] = false
```

---

**STEP F — OnZoneHovered wiring**

Fires when the player hovers over a waystone pin. Shows the zone tooltip near the pin.

Pins on the event node:
- **Zone ID** — `FName`

1. GET the WBP_ZoneTooltipWidget child (Is Variable) → call its populate function with **Zone ID** data (custom function on that widget)
2. GET WBP_ZoneTooltipWidget → **Set Visibility (Visible)**
3. Look up the hovered pin's screen position from the child pin widget → **Slot as Canvas Panel Slot → Set Position** — reposition the tooltip near the pin (offset by e.g. +120 X to place it to the right)

```
Event: OnZoneHovered (BIE)
  │ Zone ID (FName)
  │
  ▼
GET ZoneTooltipWidget (child WBP_ZoneTooltipWidget, Is Variable)
    ──► [PopulateTooltip(Zone ID)] (custom func on tooltip widget)
    ──► [Set Visibility (Visible)]
    │
    ▼
hovered pin widget ──► [Get Desired Position] (custom Pure or Get Cached Position)
                   ──► pin screen pos (FVector2D)
[Add (Vector2D)] ◄── pin screen pos  ◄── [Make Vector2D] X=120, Y=0 ──► tooltip pos
GET ZoneTooltipWidget ──► [Slot as Canvas Panel Slot] ──► [Set Position] ◄── tooltip pos
```

---

**STEP G — OnZoneSelected wiring**

Fires when the player clicks a zone to select it. Shows the biome info panel.

Pins on the event node:
- **Zone ID** — `FName`

1. GET WBP_ZoneBiomeInfoPanel child (Is Variable) → call its populate function with **Zone ID**
2. **Set Visibility (Visible)** on WBP_ZoneBiomeInfoPanel

```
Event: OnZoneSelected (BIE)
  │ Zone ID (FName)
  │
  ▼
GET BiomeInfoPanel (child WBP_ZoneBiomeInfoPanel, Is Variable)
    ──► [PopulateBiomeInfo(Zone ID)] (custom func)
    ──► [Set Visibility (Visible)]
```

---

**STEP H — OnZoneDeselected wiring**

Fires when the player clicks away or presses back. Hides the tooltip and biome info panel.

Pins on the event node: none.

1. GET WBP_ZoneTooltipWidget → **Set Visibility (Hidden)**
2. GET WBP_ZoneBiomeInfoPanel → **Set Visibility (Hidden)**

```
Event: OnZoneDeselected (BIE)
  │ (no params)
  │
  ▼
GET ZoneTooltipWidget   ──► [Set Visibility (Hidden)]
GET BiomeInfoPanel      ──► [Set Visibility (Hidden)]
```

---

**STEP I — OnElementOverlayToggled wiring**

Fires when the player presses the Element View toggle. Switches all pin tints to element colors or back to white.

Pins on the event node:
- **b Enabled** — `bool`

1. GET Map Container Canvas Panel → **Get All Children** → **For Each Loop**
2. Inside loop: cast each child to `WBP_WaystonePin` → **Is Valid**
3. **Branch** on **b Enabled**:
   - **True**: call a custom function on the pin widget to get its zone's element type → call **GetElementColor** (static BlueprintPure) → **Set Color and Opacity** on the pin's Image using that color
   - **False**: **Set Color and Opacity** on the pin's Image → white (R=1, G=1, B=1, A=1)

```
Event: OnElementOverlayToggled (BIE)
  │ b Enabled (bool)
  │
  ▼
GET MapContainerCanvas ──► [Get All Children] ──► pins array
[For Each Loop] ◄── pins array
    │ Loop Body — Array Element
    ▼
[Cast to WBP_WaystonePin] ──► pin widget
[Is Valid] ◄── pin widget
    │ Is Valid ──►
         [Branch] ◄── b Enabled
             │ True  ──►
             │    pin widget ──► [Get Zone Element Type] (custom Pure) ──► EVElementType
             │    [GetElementColor] (static Pure) ◄── EVElementType ──► element color
             │    pin widget ──► [Set Color and Opacity] ◄── element color
             └── False ──►
                    pin widget ──► [Set Color and Opacity] ◄── [Make Linear Color] R=1 G=1 B=1 A=1
```

---

### VQuestTrackerWidget
**Blueprint name:** `WBP_QuestTrackerWidget`  
**Content path:** `Content/UI/HUD/WBP_QuestTrackerWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(35)`  
**Input mode:** no change (lives behind gameplay)

**Visual preview:**
```
                             ┌──────────────────────┐
                             │  ACTIVE QUEST         │
                             │  Quest Name           │
                             │  Current objective    │
                             │  text wraps here...   │
                             └──────────────────────┘
```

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

**STEP A — OnTrackerUpdated wiring**

Fires when the tracked quest or its objective changes. Swaps the displayed quest name and objective text.

Pins on the event node:
- **Entry** — `FVQuestJournalEntry` struct; Break it to access quest name and current objective text

1. **Break** the **Entry** pin → access `QuestName` (FText) and the current objective (from `ObjectiveDescriptions` array — use index 0 for the active objective, or the last non-empty one)
2. GET Quest Name Text Block (Is Variable) → **Set Text** ← `QuestName`
3. GET Current Objective Text Block (Is Variable) → **Set Text** ← current objective text

```
Event: OnTrackerUpdated (BIE)
  │ Entry (FVQuestJournalEntry struct)
  │
  ▼
Entry ──► [Break FVQuestJournalEntry]
    ├── QuestName (FText) ──────────────────────────────────────────────────►┐
    └── ObjectiveDescriptions (TArray<FText>) ──► [Get (0)] ──► objective ──►┘
GET QuestNameTextBlock     (Is Variable) ──► [Set Text] ◄── QuestName
GET CurrentObjectiveText   (Is Variable) ──► [Set Text] ◄── objective
```

---

**STEP B — OnTrackerShown wiring**

Fires when the tracker widget becomes visible. Fades in the panel.

Pins on the event node: none.

1. **Play Animation** → `In Animation` ← **`Anim_TrackerFadeIn`**
   - Create `Anim_TrackerFadeIn`: Tracker Panel → Render Opacity 0→1 over 0.2 s

```
Event: OnTrackerShown (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_TrackerFadeIn  (Tracker Panel Render Opacity 0→1, 0.2 s)
```

---

**STEP C — OnTrackerHidden wiring**

Fires when the tracker widget is hidden. Fades out the panel.

Pins on the event node: none.

1. **Play Animation** → `In Animation` ← **`Anim_TrackerFadeOut`**
   - Create `Anim_TrackerFadeOut`: Tracker Panel → Render Opacity 1→0 over 0.2 s

```
Event: OnTrackerHidden (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_TrackerFadeOut  (Tracker Panel Render Opacity 1→0, 0.2 s)
```

---

**STEP D — OnTrackerFlash wiring**

Fires when the tracked quest switches. Pulses the tracker panel scale briefly to draw attention.

Pins on the event node: none.

1. **Play Animation** → `In Animation` ← **`Anim_TrackerPulse`**
   - Create `Anim_TrackerPulse`: Tracker Panel → Render Scale (X and Y): 1.0 at t=0, 1.05 at t=0.1, 1.0 at t=0.2

> **Note:** Render Scale is under the Render Transform section of the widget in the animation track. Add separate tracks for Scale X and Scale Y, or use Render Transform → Scale with the same keyframe values on both axes.

```
Event: OnTrackerFlash (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_TrackerPulse
    (Tracker Panel Render Scale X+Y: 1.0 → 1.05 → 1.0  over 0.2 s)
```

---

### VSubtitleWidget
**Blueprint name:** `WBP_SubtitleWidget`  
**Content path:** `Content/UI/HUD/WBP_SubtitleWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(95)`  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│                                                    │
│          ┌──────────────────────────────┐          │
│          │ ░░ "Dialogue subtitle text"  │          │
│          └──────────────────────────────┘          │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnSubtitleShown wiring**

Fires when a subtitle line needs to be displayed. Sets the text, repositions for the source type, then fades in.

Pins on the event node:
- **Text** — `FText`, the subtitle content
- **Source** — `EVSubtitleSource` enum (Cutscene, BossDialogue, Ambient, etc.)

1. GET Subtitle Text Block (Is Variable) → **Set Text** ← **Text** pin
2. **Branch**: Condition — **Source** == `EVSubtitleSource::Cutscene` (use a **Switch on EVSubtitleSource** node or an **Equal (Enum)** comparison)
   - **True (Cutscene)**: GET Subtitle Box → **Slot as Canvas Panel Slot** → **Set Position** (In Position: **Make Vector2D**(-480, -140)) → chain exec → **Set Size** (In Size: **Make Vector2D**(960, 48))
   - **False (all other sources)**: GET Subtitle Box → **Slot as Canvas Panel Slot** → **Set Position** (-320, -80) → **Set Size** (640, 60)
3. Chain exec from either branch → **Play Animation** → `In Animation` ← **`Anim_SubtitleFadeIn`**
   - Create `Anim_SubtitleFadeIn`: Subtitle Box → Render Opacity 0→1 over 0.15 s

```
Event: OnSubtitleShown (BIE)
  │ Text (FText)   │ Source (EVSubtitleSource)
  │
  ▼
GET SubtitleTextBlock (Is Variable) ──► [Set Text] ◄── Text pin
[Branch] ◄── [Equal (Enum)] ◄── Source, EVSubtitleSource::Cutscene
    │ True  ──►
    │    GET SubtitleBox ──► [Slot as Canvas Panel Slot]
    │        ──► [Set Position] ◄── [Make Vector2D] X=-480, Y=-140
    │        ──► [Set Size]     ◄── [Make Vector2D] X=960,  Y=48
    └── False ──►
           GET SubtitleBox ──► [Slot as Canvas Panel Slot]
               ──► [Set Position] ◄── [Make Vector2D] X=-320, Y=-80
               ──► [Set Size]     ◄── [Make Vector2D] X=640,  Y=60
  │ (both branches merge here)
  ▼
[Play Animation] ◄── Anim_SubtitleFadeIn  (Subtitle Box Render Opacity 0→1, 0.15 s)
```

---

**STEP B — OnSubtitleHidden wiring**

Fires when the current subtitle line ends. Fades out the subtitle box and clears the text.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_SubtitleFadeOut`**
   - Create `Anim_SubtitleFadeOut`: Subtitle Box → Render Opacity 1→0 over 0.15 s
2. **On Finished** exec → GET Subtitle Text Block → **Set Text** ← empty FText (right-click → Make Literal Text → leave blank)

```
Event: OnSubtitleHidden (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_SubtitleFadeOut  (Subtitle Box Render Opacity 1→0, 0.15 s)
    │ On Finished ──►
         GET SubtitleTextBlock ──► [Set Text] ◄── [Make Literal Text] (empty)
```

---

### VBanterWidget
**Blueprint name:** `WBP_BanterWidget`  
**Content path:** `Content/UI/HUD/WBP_BanterWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(38)`  
**Input mode:** no change  
**Lifetime:** C++ calls `ShowBanter(Line)` → fires `OnBanterShown` BIE → widget displays → auto-dismiss after `BanterDisplaySeconds` (set in C++ NativeTick) → fires `OnBanterDismissed` BIE → Blueprint animates out + calls `RemoveFromParent`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│                                                    │
│  ┌────────────────────────┐                        │
│  │ [speech bubble]        │                        │
│  │ Speaker Name           │                        │
│  │ "Banter text line..."  │                        │
│  └────────────────────────┘                        │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnBanterShown wiring**

Fires when a new banter line arrives. Sets text and fades the bubble in.

Pins on the event node:
- **Line** — `FVBanterLine` struct
- **b Has Voice Line** — `bool`

1. **Break** the **Line** pin → access `SpeakerID` (FName) and `BanterText` (FText)
2. GET Speaker Name Text Block (Is Variable) → **Set Text** ← `SpeakerID` converted to FText (use **Name To String** → **To Text (String)**)
   - Optional: look up a display name from VNPCManager if you want a human-readable name instead of the raw FName
3. GET Banter Text Block (Is Variable) → **Set Text** ← `BanterText`
4. **Play Animation with Finished event → `Anim_BubbleFadeIn`**
   - Create `Anim_BubbleFadeIn`: Banter Bubble → Render Opacity 0→1 over 0.15 s
5. Wire **b Has Voice Line** into a **Branch** — the **True** exec has no work here; C++ has already called `OnVoiceLineRequested` automatically. The **False** exec is also a no-op. This branch is only needed if you want to play a non-voiced banter sound effect on False.

```
Event: OnBanterShown (BIE)
  │ Line (FVBanterLine struct)   │ b Has Voice Line (bool)
  │
  ▼
Line ──► [Break FVBanterLine]
    ├── SpeakerID (FName) ──► [Name To String] ──► [To Text (String)] ──► speaker text
    └── BanterText (FText) ──────────────────────────────────────────────► banter text
GET SpeakerNameTextBlock (Is Variable) ──► [Set Text] ◄── speaker text
GET BanterTextBlock      (Is Variable) ──► [Set Text] ◄── banter text
[Play Animation] ◄── Anim_BubbleFadeIn  (Banter Bubble Render Opacity 0→1, 0.15 s)
  │
  ▼
[Branch] ◄── b Has Voice Line
    │ True  ──► (C++ already fired OnVoiceLineRequested — no additional nodes needed)
    └── False ──► (optional: play a generic banter-received SFX here)
```

---

**STEP B — OnBanterDismissed wiring**

Fires when the banter timer expires or the player manually dismisses. Plays the fade-out and removes the widget.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_BubbleFadeOut`**
   - Create `Anim_BubbleFadeOut`: Banter Bubble → Render Opacity 1→0 over 0.2 s
2. **On Finished** exec → **Remove From Parent**

```
Event: OnBanterDismissed (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_BubbleFadeOut  (Banter Bubble Render Opacity 1→0, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
```

---

**STEP C — OnVoiceLineRequested wiring**

Fires when the banter line has an associated voice-over. Looks up and plays the audio.

Pins on the event node:
- **Voice Line ID** — `FName`, the audio registry key
- **Speaker ID** — `FName`, the NPC or companion speaking

1. Get **VAudioManager**: right-click event graph → **Get Game Instance** → **Get Subsystem** → Class = `UVAudioManager`
2. Call **Get Voice Line Asset** on the subsystem → pass **Voice Line ID** → returns `USoundBase*`
3. **Is Valid** check on the returned sound asset
4. **True** exec → **Play Sound 2D** → `Sound` ← the returned `USoundBase`

> **Note:** **Speaker ID** is available if you need to route different speakers to different audio buses in a later pass. For now, all banter plays through the default 2D audio path.

```
Event: OnVoiceLineRequested (BIE)
  │ Voice Line ID (FName)   │ Speaker ID (FName)
  │
  ▼
[Get Game Instance] ──► [Get Subsystem] Class=UVAudioManager ──► audio mgr
audio mgr ──► [Get Voice Line Asset] ◄── Voice Line ID ──► sound asset (USoundBase*)
[Is Valid] ◄── sound asset
    │ Not Valid ──► (return — no audio for this line)
    │ Is Valid  ──►
         [Play Sound 2D] ◄── sound asset
```

---

### VAchievementWidget
**Blueprint name:** `WBP_AchievementWidget`  
**Content path:** `Content/UI/Achievements/WBP_AchievementWidget`  
**Created by:** VAchievementManager on unlock → `AddToViewport(20)`  
**Input mode:** no change (auto-dismisses, never takes focus)  
**Lifetime:** slide-in → hold 3 s → slide-out → RemoveFromParent

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                               ┌──────────────────┐ │
│                               │[★] ACHIEVEMENT   │ │
│                               │    Title Text    │ │
│                               └──────────────────┘ │
│                                                    │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnAchievementDataReady wiring**

Fires immediately when the achievement toast is created. Populates the icon and title, then plays the slide-in.

Pins on the event node:
- **Achievement Data** — `UVAchievementData*` object reference

1. **Is Valid** check on **Achievement Data**
2. Call **Get Icon** on the achievement data (BlueprintPure getter) → **Set Brush from Texture** on Achievement Icon Image (Is Variable)
3. Call **Get Title** → **Set Text** on Title Text Block (Is Variable)
4. **Play Animation with Finished event → `Anim_ToastSlideIn`**
   - Create `Anim_ToastSlideIn`: Achievement Toast → Render Translation X: 320 at t=0, 0 at t=0.3
5. **On Finished** exec → **Delay** → Duration = `3.0`
6. From **Delay** completed exec → call **On Dismiss Requested** (this is the next BIE below; call it directly as a function from My Blueprint → Functions → Override)

```
Event: OnAchievementDataReady (BIE)
  │ Achievement Data (UVAchievementData* — UObject, no Break)
  │
  ▼
[Is Valid] ◄── Achievement Data
    │ Not Valid ──► (return)
    │ Is Valid  ──►
         Achievement Data ──► [Get Icon]  (Pure) ──► icon texture
         Achievement Data ──► [Get Title] (Pure) ──► title FText
         GET AchievementIconImage  (Is Variable) ──► [Set Brush from Texture] ◄── icon texture
         GET AchievementTitleText  (Is Variable) ──► [Set Text] ◄── title FText
              │
              ▼
         [Play Animation] ◄── Anim_ToastSlideIn
              │ On Finished ──►
                   [Delay] Duration=3.0
                        │ Completed ──►
                             [On Dismiss Requested] (call BIE directly)
```

---

**STEP B — OnDismissRequested wiring**

Fires after the 3-second hold. Slides the toast out and removes it.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_ToastSlideOut`**
   - Create `Anim_ToastSlideOut`: Achievement Toast → Render Translation X: 0 at t=0, 320 at t=0.2
2. **On Finished** exec → **Remove From Parent**

```
Event: OnDismissRequested (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_ToastSlideOut  (Toast Render Translation X: 0→320, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
```

---

### VBestiaryWidget
**Blueprint name:** `WBP_BestiaryWidget`  
**Content path:** `Content/UI/Codex/WBP_BestiaryWidget`  
**Created by:** VPlayerController codex action → `AddToViewport(15)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌───────────────────┬──────────────────────────┐  │
│  │ [All][Beast][Null]│  [Enemy Art 280×280]      │  │
│  │ 12 / 38 Disc.     │                           │  │
│  │ ┌──┬──┬──┬──┐     │  Enemy Name               │  │
│  │ │○ │○ │● │○ │     │  Lore / stat text...      │  │
│  │ ├──┼──┼──┼──┤     │  ─────────────────────    │  │
│  │ │○ │○ │○ │○ │     │  HP ░░░░░░░░░░░░░░░ 480   │  │
│  │ └──┴──┴──┴──┘     │  ATK ░░░░░░░░░░ 62        │  │
│  └───────────────────┴──────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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
| `OnBestiaryOpened(Entries, UnlockedCount, TotalCount)` | Build entry grid; populate progress counter; **Play Animation → `Anim_BestiaryOpen`** (Bestiary Panel Render Opacity 0→1, 0.2 s) |
| `OnBestiaryClosed()` | Play close animation |
| `OnFilterChanged(Entries, FilterState)` | Rebuild filtered grid |
| `OnEntrySelected(Data, bUnlocked, KillCount, bIsNew)` | Show detail panel with enemy art, stats, kill counter |
| `OnGridModeResumed()` | Switch from detail back to grid |
| `OnNewEntryUnlockedWhileOpen(EnemyID)` | Flash the newly-unlocked grid cell |

**STEP A — OnBestiaryOpened wiring**

Fires when the bestiary screen opens. Builds the entry grid and sets the progress counter.

Pins on the event node:
- **Entries** — `TArray<FVBestiaryEntry>` (or array of `UVBestiaryData*`)
- **Unlocked Count** — `int32`
- **Total Count** — `int32`

1. GET the Uniform Grid Panel (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_BestiaryEntryCell` (create a small child widget with a portrait Image and a locked/unlocked state)
4. Call an init function on the cell, passing the entry data and whether it is unlocked
5. Calculate grid position: Column = **For Each Index** % 4, Row = **For Each Index** / 4
6. GET Uniform Grid Panel → **Add Child to Uniform Grid** → Column ← Modulo, Row ← Divide
7. Build progress counter text: **To Text (Int)** ← **Unlocked Count** → **Append** " / " → **Append** **To Text (Int)** ← **Total Count** → GET Progress Counter Text Block → **Set Text**
8. After the For Each Loop **Completed** pin → **Play Animation → `Anim_BestiaryOpen`** (Bestiary Panel Render Opacity 0→1, 0.2 s)

> **Designer setup:** Set the **Bestiary Panel** root widget's **Render Opacity = 0** in the UMG Designer so it starts invisible and fades in once the grid is built.

```
Event: OnBestiaryOpened (BIE)
  │ Entries (TArray<UVBestiaryData*>)  │ Unlocked Count (int32)  │ Total Count (int32)
  │
  ▼
GET EntryGridPanel (Uniform Grid Panel, Is Variable) ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Create Widget] Class=WBP_BestiaryEntryCell  Owning Player=[Get Player Controller]
    │ Return Value ──► cell widget
    ▼
cell widget ──► [InitCell(Array Element)] (custom func — passes entry + unlock state)
[Modulo (Int)] A=For Each Index  B=4 ──► column
[Divide (Int)]  A=For Each Index  B=4 ──► row
GET EntryGridPanel ──► [Add Child to Uniform Grid]
    Content=cell widget  Column=column  Row=row
  │ Completed
  ▼
[To Text (Int)] ◄── Unlocked Count ──► unlocked text
[Append] ◄── unlocked text  " / "  [To Text (Int)] ◄── Total Count ──► counter text
GET ProgressCounterText (Is Variable) ──► [Set Text] ◄── counter text
[Play Animation] ◄── Anim_BestiaryOpen  (Bestiary Panel Render Opacity 0→1, 0.2 s)
```

---

**STEP B — OnBestiaryClosed wiring**

Fires when the player closes the bestiary. Plays a close animation.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_BestiaryClose`**
   - Create `Anim_BestiaryClose`: Bestiary Panel (the center panel) → Render Opacity 1→0 over 0.2 s
2. **On Finished** exec → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnBestiaryClosed (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_BestiaryClose  (Bestiary Panel Render Opacity 1→0, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
              ──► [Get Player Controller] ──► [Set Input Mode Game Only]
                                          ──► [Set Show Mouse Cursor] = false
```

---

**STEP C — OnFilterChanged wiring**

Fires when the player clicks a category filter tab. Rebuilds the grid showing only matching entries.

Pins on the event node:
- **Entries** — filtered `TArray` of entries
- **Filter State** — enum or FName identifying the active filter

1. GET Uniform Grid Panel → **Clear Children**
2. **For Each Loop** over **Entries** (same grid-building logic as STEP A steps 3–6)
3. Optionally update a filter label or highlight the active tab button

```
Event: OnFilterChanged (BIE)
  │ Entries (filtered TArray)   │ Filter State (enum/FName)
  │
  ▼
GET EntryGridPanel ──► [Clear Children]
[For Each Loop] ◄── Entries   (same grid-building as STEP A steps 3–6)
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Create Widget] Class=WBP_BestiaryEntryCell → [InitCell(Array Element)]
[Modulo] ◄── Index, 4 ──► column    [Divide] ◄── Index, 4 ──► row
GET EntryGridPanel ──► [Add Child to Uniform Grid] Content/Column/Row
```

---

**STEP D — OnEntrySelected wiring**

Fires when the player clicks a grid cell. Shows the detail panel on the right.

Pins on the event node:
- **Data** — `UVBestiaryData*`
- **b Unlocked** — `bool`
- **Kill Count** — `int32`
- **b Is New** — `bool`

1. **Branch** on **b Unlocked**
2. **True**: Call getters on **Data** to get enemy art texture, name, lore text, stats → **Set Brush from Texture** on Enemy Art Image; **Set Text** on Enemy Name and Lore/Stats Text Blocks; **Set Text** on a kill counter (format: "Defeated: X")
3. **False**: show locked placeholder — **Set Text** "???" on name and lore fields; **Set Brush from Texture** to a silhouette placeholder texture
4. **Branch** on **b Is New** → True: **Play Animation → `Anim_NewEntryFlash`** (create: detail panel header Render Opacity 0→1, 0.3 s) — optional new-entry highlight

```
Event: OnEntrySelected (BIE)
  │ Data (UVBestiaryData*)  │ b Unlocked (bool)  │ Kill Count (int32)  │ b Is New (bool)
  │
  ▼
[Branch] ◄── b Unlocked
    │ True  ──►
    │    Data ──► [Get Art Texture] (Pure) ──► art texture
    │    Data ──► [Get Enemy Name]  (Pure) ──► enemy name FText
    │    Data ──► [Get Lore Text]   (Pure) ──► lore FText
    │    GET EnemyArtImage   ──► [Set Brush from Texture] ◄── art texture
    │    GET EnemyNameText   ──► [Set Text] ◄── enemy name
    │    GET LoreStatsText   ──► [Set Text] ◄── lore FText
    │    [Append] "Defeated: "  [To Text (Int)] ◄── Kill Count ──► kill text
    │    GET KillCounterText ──► [Set Text] ◄── kill text
    └── False ──►
           GET EnemyNameText  ──► [Set Text] ◄── [Make Literal Text] "???"
           GET LoreStatsText  ──► [Set Text] ◄── [Make Literal Text] "???"
           GET EnemyArtImage  ──► [Set Brush from Texture] ◄── silhouette placeholder texture
  │
  ▼
[Branch] ◄── b Is New
    │ True ──► [Play Animation] ◄── Anim_NewEntryFlash
    └── False ──► (skip)
```

---

**STEP E — OnGridModeResumed wiring**

Fires when the player presses back from the detail view to return to the grid.

Pins on the event node: none.

1. GET Right column detail panel (Is Variable) → **Set Visibility (Hidden)**
2. GET Left column filter+grid section → **Set Visibility (Visible)** (if you hid it when the detail opened)

```
Event: OnGridModeResumed (BIE)
  │ (no params)
  │
  ▼
GET DetailPanel (right column, Is Variable) ──► [Set Visibility (Hidden)]
GET GridPanel   (left column, Is Variable)  ──► [Set Visibility (Visible)]
```

---

**STEP F — OnNewEntryUnlockedWhileOpen wiring**

Fires when a new bestiary entry is unlocked while the player has the bestiary open. Flashes the newly revealed cell.

Pins on the event node:
- **Enemy ID** — `FName`

1. GET all children of the Uniform Grid Panel → **For Each Loop**
2. Inside loop: call a custom pure function on each `WBP_BestiaryEntryCell` to get its bound EnemyID → **Branch** on EnemyID == **Enemy ID**
3. **True**: call a function on the cell widget to switch it from locked to unlocked state (swap silhouette to real art) → **Play Animation → `Anim_CellFlash`** on that cell (create: cell Image → Render Opacity 0→1 over 0.25 s)

```
Event: OnNewEntryUnlockedWhileOpen (BIE)
  │ Enemy ID (FName)
  │
  ▼
GET EntryGridPanel ──► [Get All Children] ──► cells array
[For Each Loop] ◄── cells array
    │ Loop Body — Array Element
    ▼
[Cast to WBP_BestiaryEntryCell] ──► cell widget
cell widget ──► [Get Bound Enemy ID] (custom Pure) ──► cell enemy FName
[Branch] ◄── [Equal (Name)] ◄── cell enemy FName, Enemy ID
    │ True  ──►
    │    cell widget ──► [Set Unlocked State] (custom func — swaps art)
    │    cell widget ──► [Play Animation] ◄── Anim_CellFlash  (cell Render Opacity 0→1, 0.25 s)
    └── False ──► (skip)
```

---

### VCodexWidget
**Blueprint name:** `WBP_CodexWidget`  
**Content path:** `Content/UI/Codex/WBP_CodexWidget`  
**Created by:** VPlayerController codex action → `AddToViewport(11)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌─────────────────────┬────────────────────────┐  │
│  │[Lore][World][NPC]   │ [Illustration 240×200] │  │
│  │ ┌──────────────────┐│                        │  │
│  │ │ Entry Title      ││ Entry Title            │  │
│  │ │ Entry Title      ││ ─────────────────────  │  │
│  │ │ Entry Title      ││ Lore text paragraph    │  │
│  │ │ Entry Title      ││ wrapping across lines  │  │
│  │ └──────────────────┘│ ...                    │  │
│  │ [Search___________] │                        │  │
│  └─────────────────────┴────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:** Same two-column structure as VBestiaryWidget. Left column: category tab buttons + Scroll Box entry list. Right column: lore text + illustration Image + search bar (shown via OnSearchModeEntered).

| BIE | What to implement |
|-----|-------------------|
| `OnCodexOpened()` | Show default category tab; **Play Animation → `Anim_CodexOpen`** (Codex Panel Render Opacity 0→1, 0.2 s) |
| `OnCodexClosed()` | Play close animation |
| `OnCategoryChanged(Category, CategoryData, Count, Total)` | Rebuild entry list for selected category |
| `OnEntrySelected(CodexData, Illustration)` | Show lore text + illustration in detail panel |
| `OnLockedEntrySelected(CodexData)` | Show locked placeholder ("???") |
| `OnDetailViewCleared()` | Return to list view |
| `OnSearchModeEntered(Query, ResultCount)` | Show search results list |
| `OnSearchModeExited()` | Restore category view |
| `OnNewEntryUnlockedWhileOpen(CodexData)` | Flash new entry in list |

**STEP A — OnCodexOpened wiring**

Fires when the codex opens. Shows the default category and its entry list.

Pins on the event node: none.

1. GET the first category tab button (Is Variable) → simulate a click or call a custom function `SwitchToCategory(DefaultCategory)` with your default category enum value
2. Alternatively: call `OnCategoryChanged` manually with the first category's data right from this BIE
3. **Play Animation → `Anim_CodexOpen`** (Codex Panel Render Opacity 0→1, 0.2 s)

> **Designer setup:** Set the **Codex Panel** root widget's **Render Opacity = 0** in the UMG Designer.

```
Event: OnCodexOpened (BIE)
  │ (no params)
  │
  ▼
[Switch To Category] (custom func) ◄── DefaultCategory (first EVCodexCategory value)
[Play Animation] ◄── Anim_CodexOpen  (Codex Panel Render Opacity 0→1, 0.2 s)
```
> **Why call SwitchToCategory here:** Centralizes the tab-switching logic so both the initial open and any tab button OnClicked go through the same path — keeps the graph DRY.

---

**STEP B — OnCodexClosed wiring**

Fires when the player closes the codex. Plays the close animation.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_CodexClose`**
   - Create `Anim_CodexClose`: center Codex Panel → Render Opacity 1→0 over 0.2 s
2. **On Finished** → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnCodexClosed (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_CodexClose  (Codex Panel Render Opacity 1→0, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
              ──► [Get Player Controller] ──► [Set Input Mode Game Only]
                                          ──► [Set Show Mouse Cursor] = false
```

---

**STEP C — OnCategoryChanged wiring**

Fires when the player clicks a category tab. Rebuilds the entry list for the selected category.

Pins on the event node:
- **Category** — `EVCodexCategory` enum
- **Category Data** — array of `UVCodexData*` entries for this category
- **Count** — `int32`, how many entries are in this category
- **Total** — `int32`, total possible (for a "X / Y discovered" label)

1. GET the entry list Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Category Data**
3. From **Loop Body**: **Create Widget** → Class = `WBP_CodexEntryRow` (a simple row: icon + name text) → call an init function on it passing the codex entry and its unlock state → **Add Child** to Scroll Box
4. Bind the row widget's OnClicked to call `OnEntrySelected` (pass the codex entry) or `OnLockedEntrySelected` depending on unlock state
5. Update a category counter label: **To Text (Int)** ← **Count** → **Append** " / " → **Append Total** → **Set Text**

```
Event: OnCategoryChanged (BIE)
  │ Category (EVCodexCategory)  │ Category Data (TArray<UVCodexData*>)
  │ Count (int32)               │ Total (int32)
  │
  ▼
GET EntryListScrollBox (Is Variable) ──► [Clear Children]
[For Each Loop] ◄── Category Data
    │ Loop Body — Array Element (UVCodexData*)
    ▼
[Create Widget] Class=WBP_CodexEntryRow → [InitRow(Array Element)]
GET EntryListScrollBox ──► [Add Child] ◄── new row widget
new row widget ──► [Assign On Clicked] ──► call OnEntrySelected or OnLockedEntrySelected
  │ (based on unlock state from the entry's data)
  ▼
[To Text (Int)] ◄── Count ──► count text
[Append] count text  " / "  [To Text (Int)] ◄── Total ──► counter assembled
GET CategoryCounterText ──► [Set Text] ◄── counter assembled
```

---

**STEP D — OnEntrySelected wiring**

Fires when the player clicks an unlocked entry. Shows lore text and illustration.

Pins on the event node:
- **Codex Data** — `UVCodexData*`
- **Illustration** — `UTexture2D*`

1. GET lore Text Block (Is Variable) → **Set Text** ← codex data's lore text (call a getter on `Codex Data`)
2. **Is Valid** check on **Illustration** → True: GET illustration Image (Is Variable) → **Set Brush from Texture** ← **Illustration**; **Set Visibility (Visible)** on the image; False: **Set Visibility (Hidden)**

```
Event: OnEntrySelected (BIE)
  │ Codex Data (UVCodexData*)   │ Illustration (UTexture2D*)
  │
  ▼
Codex Data ──► [Get Lore Text] (Pure) ──► lore FText
GET LoreTextBlock (Is Variable) ──► [Set Text] ◄── lore FText
[Is Valid (Object)] ◄── Illustration
    │ Is Valid  ──►
    │    GET IllustrationImage ──► [Set Brush from Texture] ◄── Illustration
    │    GET IllustrationImage ──► [Set Visibility (Visible)]
    └── Not Valid ──►
           GET IllustrationImage ──► [Set Visibility (Hidden)]
```

---

**STEP E — OnLockedEntrySelected wiring**

Fires when the player clicks a locked entry. Shows a "???" placeholder.

Pins on the event node:
- **Codex Data** — `UVCodexData*` (partial data — only the display name may be available)

1. GET lore Text Block → **Set Text** ← `"???"` (Make Literal Text)
2. GET illustration Image → **Set Visibility (Hidden)**

```
Event: OnLockedEntrySelected (BIE)
  │ Codex Data (UVCodexData* — partial)
  │
  ▼
GET LoreTextBlock     ──► [Set Text] ◄── [Make Literal Text] "???"
GET IllustrationImage ──► [Set Visibility (Hidden)]
```

---

**STEP F — OnDetailViewCleared wiring**

Fires when the player navigates back from a selected entry to the list.

Pins on the event node: none.

1. GET lore Text Block → **Set Text** ← empty FText
2. GET illustration Image → **Set Visibility (Hidden)**

```
Event: OnDetailViewCleared (BIE)
  │ (no params)
  │
  ▼
GET LoreTextBlock     ──► [Set Text] ◄── [Make Literal Text] (empty)
GET IllustrationImage ──► [Set Visibility (Hidden)]
```

---

**STEP G — OnSearchModeEntered wiring**

Fires when the player activates the search bar. Shows search results in the entry list.

Pins on the event node:
- **Query** — `FText`, the search string
- **Result Count** — `int32`

1. GET entry list Scroll Box → **Clear Children**
2. If **Result Count** == 0: create a single Text Block child with "No results found" and add it; return
3. Otherwise the C++ has already filtered the results — this BIE receives the count but the actual result population is done via `OnCategoryChanged` with the filtered array. Simply update a results-count label: **Set Text** ← **To Text (Int)** ← **Result Count** → **Append** " results"

```
Event: OnSearchModeEntered (BIE)
  │ Query (FText)   │ Result Count (int32)
  │
  ▼
[Branch] ◄── [Equal (Int)] ◄── Result Count, 0
    │ True  ──►
    │    [Create Widget] Class=WBP_CodexEntryRow → init with "No results found" text
    │    GET EntryListScrollBox ──► [Clear Children] ──► [Add Child] ◄── no-result row
    └── False ──►
           [To Text (Int)] ◄── Result Count ──► count text
           [Append] count text  " results" ──► assembled
           GET ResultCountText (Is Variable) ──► [Set Text] ◄── assembled
```

---

**STEP H — OnSearchModeExited wiring**

Fires when the player clears the search bar. Restores the category view.

Pins on the event node: none.

1. Call `OnCategoryChanged` (or the same `SwitchToCategory` helper) with the currently-active category to restore the full list
2. Clear the results-count label text

```
Event: OnSearchModeExited (BIE)
  │ (no params)
  │
  ▼
[Switch To Category] (custom func) ◄── GET CurrentActiveCategory (local var)
GET ResultCountText ──► [Set Text] ◄── [Make Literal Text] (empty)
```

---

**STEP I — OnNewEntryUnlockedWhileOpen wiring**

Fires when a new codex entry is unlocked while the codex is open. Highlights the new entry in the list.

Pins on the event node:
- **Codex Data** — `UVCodexData*`

1. GET entry list Scroll Box → **Get All Children** → **For Each Loop**
2. Inside loop: call a custom function on each `WBP_CodexEntryRow` to compare its bound entry ID to the newly unlocked entry's ID → **Branch** on match
3. **True**: call a function on the row widget to switch it from locked to unlocked state → **Play Animation → `Anim_EntryFlash`** (create: row Render Opacity 0.5→1 over 0.25 s)

```
Event: OnNewEntryUnlockedWhileOpen (BIE — VCodexWidget)
  │ Codex Data (UVCodexData*)
  │
  ▼
Codex Data ──► [Get Entry ID] (Pure) ──► new entry FName
GET EntryListScrollBox ──► [Get All Children] ──► rows array
[For Each Loop] ◄── rows array
    │ Loop Body — Array Element
    ▼
[Cast to WBP_CodexEntryRow] ──► row widget
row widget ──► [Get Entry ID] (custom Pure) ──► row FName
[Branch] ◄── [Equal (Name)] ◄── row FName, new entry FName
    │ True  ──►
    │    row widget ──► [Set Unlocked State] (custom func)
    │    row widget ──► [Play Animation] ◄── Anim_EntryFlash  (0.5→1 opacity, 0.25 s)
    └── False ──► (skip)
```

---

### VMemoryStoneWidget
**Blueprint name:** `WBP_MemoryStoneWidget`  
**Content path:** `Content/UI/Codex/WBP_MemoryStoneWidget`  
**Created by:** VPlayerController → `AddToViewport(12)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────┬─────────────────────────┐│
│  │ ┌──┬──┬──┬──┬──┬──┐  │  [Memory Stone Art]     ││
│  │ │● │● │● │░ │░ │░ │  │  280×200                ││
│  │ ├──┼──┼──┼──┼──┼──┤  │                         ││
│  │ │░ │░ │░ │░ │░ │░ │  │  Memory Stone Title      ││
│  │ └──┴──┴──┴──┴──┴──┘  │  ──────────────────      ││
│  │                       │  Lore text...            ││
│  │  6 / 24 Collected     │  [ ▶ Play Voice Line ]   ││
│  └──────────────────────┴─────────────────────────┘│
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:** Same two-column structure as VBestiaryWidget. Left: Uniform Grid Panel (collected = art, uncollected = silhouette). Right: memory playback panel with art + lore text + optional voice playback button.

| BIE | What to implement |
|-----|-------------------|
| `OnGalleryOpened(Stones)` | Build stone grid (collected = art, uncollected = silhouette); **Play Animation → `Anim_GalleryOpen`** (Gallery Panel Render Opacity 0→1, 0.2 s) |
| `OnGalleryClosed()` | Play close animation |
| `OnStoneEntrySelected(Data, bIsNew, bHasVoice)` | Show memory playback panel with art + lore text |
| `OnLockedStoneClicked(StoneID)` | Show "Not yet collected" hint |
| `OnNewStoneCollectedWhileOpen(StoneID)` | Find the grid cell whose bound StoneID matches → **Set Brush from Texture** (replace silhouette with real art) → **Play Animation → `Anim_StoneReveal`** on that cell (create: Render Opacity 0→1 + Scale 0.8→1.0, 0.3 s) |
| `OnProgressUpdated(Collected, Total)` | Update progress counter |

**STEP A — OnGalleryOpened wiring**

Fires when the Memory Stone gallery opens. Builds the stone grid.

Pins on the event node:
- **Stones** — `TArray<UVMemoryStoneData*>`

1. GET the Uniform Grid Panel (Is Variable) → **Clear Children**
2. **For Each Loop** over **Stones**
3. From **Loop Body**: **Create Widget** → Class = `WBP_MemoryStoneCell`
4. Call an init function on the cell: pass the stone data and its collected status (check if it appears in the collected list via `VMemoryStoneManager`)
5. If collected: **Set Brush from Texture** ← stone art texture; If not collected: set silhouette texture
6. Bind the cell's OnClicked to call `OnStoneEntrySelected` (if collected) or `OnLockedStoneClicked` (if not)
7. Grid position: Column = **For Each Index** % 4, Row = **For Each Index** / 4 → **Add Child to Uniform Grid**
8. After the For Each Loop **Completed** pin → **Play Animation → `Anim_GalleryOpen`** (Gallery Panel Render Opacity 0→1, 0.2 s)

> **Designer setup:** Set the **Gallery Panel** root widget's **Render Opacity = 0** in the UMG Designer.

```
Event: OnGalleryOpened (BIE)
  │ Stones (TArray<UVMemoryStoneData*>)
  │
  ▼
GET StoneGridPanel (Uniform Grid Panel, Is Variable) ──► [Clear Children]
[For Each Loop] ◄── Stones
    │ Loop Body — Array Element    │ For Each Index
    ▼
[Create Widget] Class=WBP_MemoryStoneCell → [InitCell(Array Element)]
Array Element ──► [Is Collected] (Pure via VMemoryStoneManager) ──► bool
[Branch] ◄── bool
    │ True  ──► cell ──► [Set Brush from Texture] ◄── Array Element [Get Art Texture]
    └── False ──► cell ──► [Set Brush from Texture] ◄── silhouette texture
cell ──► [Assign On Clicked] ──► Branch Is Collected
    True  ──► [On Stone Entry Selected]   ◄── Array Element
    False ──► [On Locked Stone Clicked]   ◄── stone ID FName
[Modulo] ◄── For Each Index, 4 ──► column
[Divide]  ◄── For Each Index, 4 ──► row
GET StoneGridPanel ──► [Add Child to Uniform Grid] Content/Column/Row
    │ Completed
    ▼
[Play Animation] ◄── Anim_GalleryOpen  (Gallery Panel Render Opacity 0→1, 0.2 s)
```

---

**STEP B — OnGalleryClosed wiring**

Fires when the player closes the gallery. Plays the close animation.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_GalleryClose`**
   - Create `Anim_GalleryClose`: Gallery Panel → Render Opacity 1→0 over 0.2 s
2. **On Finished** → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnGalleryClosed (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_GalleryClose  (Gallery Panel Render Opacity 1→0, 0.2 s)
    │ On Finished ──►
         [Remove From Parent]
              ──► [Get Player Controller] ──► [Set Input Mode Game Only]
                                          ──► [Set Show Mouse Cursor] = false
```

---

**STEP C — OnStoneEntrySelected wiring**

Fires when the player clicks a collected stone. Shows the memory playback panel.

Pins on the event node:
- **Data** — `UVMemoryStoneData*`
- **b Is New** — `bool`
- **b Has Voice** — `bool`

1. Call getters on **Data** to get the stone's art texture and lore text
2. GET the memory art Image (Is Variable) → **Set Brush from Texture** ← stone art
3. GET the lore Text Block (Is Variable) → **Set Text** ← lore text
4. **Branch** on **b Has Voice** → True: show a voice playback button (Set Visibility Visible); False: hide it
5. **Branch** on **b Is New** → True: **Play Animation → `Anim_StoneReveal`** (create: memory panel Render Opacity 0→1 + Scale 0.9→1.0 simultaneously over 0.3 s)

```
Event: OnStoneEntrySelected (BIE)
  │ Data (UVMemoryStoneData*)   │ b Is New (bool)   │ b Has Voice (bool)
  │
  ▼
Data ──► [Get Art Texture] (Pure) ──► art texture
Data ──► [Get Lore Text]   (Pure) ──► lore FText
GET MemoryArtImage (Is Variable) ──► [Set Brush from Texture] ◄── art texture
GET LoreTextBlock  (Is Variable) ──► [Set Text] ◄── lore FText
[Branch] ◄── b Has Voice
    │ True  ──► GET VoicePlayButton ──► [Set Visibility (Visible)]
    └── False ──► GET VoicePlayButton ──► [Set Visibility (Hidden)]
[Branch] ◄── b Is New
    │ True ──► [Play Animation] ◄── Anim_StoneReveal  (panel Opacity 0→1 + Scale 0.9→1.0, 0.3 s)
    └── False ──► (skip)
```

---

**STEP D — OnLockedStoneClicked wiring**

Fires when the player clicks an uncollected stone silhouette. Shows a hint.

Pins on the event node:
- **Stone ID** — `FName`

1. GET the lore Text Block → **Set Text** ← `"Not yet collected"` (Make Literal Text)
2. GET the memory art Image → **Set Brush from Texture** ← silhouette placeholder texture

```
Event: OnLockedStoneClicked (BIE)
  │ Stone ID (FName)
  │
  ▼
GET LoreTextBlock  ──► [Set Text] ◄── [Make Literal Text] "Not yet collected"
GET MemoryArtImage ──► [Set Brush from Texture] ◄── silhouette placeholder texture
```

---

**STEP E — OnNewStoneCollectedWhileOpen wiring**

Fires when a new memory stone is collected while the gallery is open. Reveals the cell.

Pins on the event node:
- **Stone ID** — `FName`

1. GET all Uniform Grid Panel children → **For Each Loop**
2. Inside loop: call a custom function on each `WBP_MemoryStoneCell` to get its bound StoneID → **Branch** on StoneID == **Stone ID**
3. **True**: call a function on the cell to reveal the stone art (swap silhouette to real texture) → **Play Animation → `Anim_StoneReveal`** on that cell (create: cell Image → Render Opacity 0→1 + Scale 0.8→1.0 over 0.3 s)

```
Event: OnNewStoneCollectedWhileOpen (BIE)
  │ Stone ID (FName)
  │
  ▼
GET StoneGridPanel ──► [Get All Children] ──► cells array
[For Each Loop] ◄── cells array
    │ Loop Body — Array Element
    ▼
[Cast to WBP_MemoryStoneCell] ──► cell widget
cell widget ──► [Get Stone ID] (custom Pure) ──► cell stone FName
[Branch] ◄── [Equal (Name)] ◄── cell stone FName, Stone ID
    │ True  ──►
    │    cell widget ──► [Reveal Stone Art] (custom func — swaps silhouette to real texture)
    │    cell widget ──► [Play Animation] ◄── Anim_StoneReveal  (Opacity 0→1 + Scale 0.8→1.0, 0.3 s)
    └── False ──► (skip)
```

---

**STEP F — OnProgressUpdated wiring**

Fires when the collected count changes. Updates the progress counter.

Pins on the event node:
- **Collected** — `int32`
- **Total** — `int32`

1. **To Text (Int)** ← **Collected** → **Append** " / " → **Append** **To Text (Int)** ← **Total**
2. GET progress counter Text Block (Is Variable) → **Set Text** ← assembled text

```
Event: OnProgressUpdated (BIE)
  │ Collected (int32)   │ Total (int32)
  │
  ▼
[To Text (Int)] ◄── Collected ──► coll text
[Append] coll text  " / "  [To Text (Int)] ◄── Total ──► progress text
GET ProgressCounterText (Is Variable) ──► [Set Text] ◄── progress text
```

---

### VCutsceneWidget
**Blueprint name:** `WBP_CutsceneWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneWidget`  
**Created by:** VCinematicManager::PlayScene() → `AddToViewport(90)`  
**Input mode:** UI Only, no cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│           [ Cutscene Panel Art Fill ]              │
│                                                    │
│                                                    │
│  ┌──────────────────────────────────────────────┐  │
│  │         Caption text centered here           │  │
│  └──────────────────────────────────────────────┘  │
│                                         [A] Next   │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnPanelDisplayed wiring**

Fires for each new cutscene panel. Crossfades to the new art, shows caption, and optionally shows the continue prompt.

Pins on the event node:
- **Texture** — `UTexture2D*`, the panel art
- **Caption Text** — `FText`
- **b Is Last Panel** — `bool`

1. GET Panel Image (Is Variable) → **Set Brush from Texture** ← **Texture**
2. GET Caption Text Block (Is Variable) → **Set Text** ← **Caption Text**
3. **Play Animation** → `Anim_PanelFadeIn` (create: Panel Image Render Opacity 0→1 over 0.4 s; Caption Box Render Opacity 0→1 over 0.3 s starting at 0.1 s)
4. **Branch** on **b Is Last Panel**:
   - **True**: GET Continue Prompt widget (WBP_ButtonPromptWidget child, Is Variable) → **Set Visibility (Visible)**
   - **False**: GET Continue Prompt → **Set Visibility (Hidden)**

```
Event: OnPanelDisplayed (BIE)
  │ Texture (UTexture2D*)   │ Caption Text (FText)   │ b Is Last Panel (bool)
  ▼
GET Panel Image ──► [Set Brush from Texture] ◄── Texture
GET Caption Text Block ──► [Set Text] ◄── Caption Text
[Play Animation] ◄── Anim_PanelFadeIn
[Branch] ◄── b Is Last Panel
    │ True  ──► GET Continue Prompt ──► [Set Visibility (Visible)]
    │ False ──► GET Continue Prompt ──► [Set Visibility (Hidden)]
```

---

**STEP B — OnFadeToNextPanel wiring**

Fires when the player advances to the next panel. Plays the panel crossfade out.

Pins on the event node: none.

1. **Play Animation** → `Anim_PanelFadeOut` (create: Panel Image Render Opacity 1→0 over 0.3 s)
   - C++ calls `OnPanelDisplayed` for the next panel once this animation completes — no manual callback needed here

```
Event: OnFadeToNextPanel (BIE)
  │ (no pins)
  ▼
[Play Animation] ◄── Anim_PanelFadeOut
```
> **Why no On Finished callback?** VCinematicManager's `AdvancePanel()` fires `OnPanelDisplayed` for the next panel based on its own timer, not from a widget callback. The Blueprint's only job here is to play the fade-out; C++ handles sequencing.

---

**STEP C — OnAllPanelsComplete wiring**

Fires after the final panel is confirmed. Plays the full-screen fade-out to end the cutscene.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_CutsceneOut`**
   - Create `Anim_CutsceneOut`: entire Canvas Panel root → Render Opacity 1→0 over 0.5 s
2. **On Finished** exec → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false
   - C++ `VCinematicManager::OnCinematicFinished` fires independently; you do not need to notify it from Blueprint

```
Event: OnAllPanelsComplete (BIE)
  │ (no pins)
  ▼
[Play Animation with Finished event] ◄── Anim_CutsceneOut
    │ On Finished
    ▼
[Remove From Parent]
    ▼
[Set Input Mode Game Only]
    ▼
[Set Show Mouse Cursor] ◄── false
```
> **Why not notify VCinematicManager?** `VCinematicManager::OnCinematicFinished` is a C++ delegate; the manager knows the cutscene is over from its own state machine. The widget only manages visuals — no C++ callback needed from Blueprint here.

---

### VGameOverWidget
**Blueprint name:** `WBP_GameOverWidget`  
**Content path:** `Content/UI/GameOver/WBP_GameOverWidget`  
**Created by:** VGameFlowManager on Defeat → `AddToViewport(200)`  
**Input mode:** UI Only, no cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░   G A M E   O V E R   ░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░ [ RETRY FROM CHECKPOINT ] ░░░░░░░░░░░░░ │
│ ░░░░░░░░░░ [      LOAD SAVE        ] ░░░░░░░░░░░░░ │
│ ░░░░░░░░░░ [      MAIN MENU        ] ░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnPhaseChanged wiring**

Fires each time the game-over sequence advances to a new phase. Drives all animations sequentially.

Pins on the event node:
- **New Phase** — `EVGameOverPhase` enum

1. **Switch on EVGameOverPhase** (right-click event graph → search `Switch on EVGameOverPhase`)
2. **FadeIn** output exec:
   - **Play Animation** → `Anim_BlackFadeIn` (no On Finished needed — C++ advances to Hold after a fixed delay)
3. **Hold** output exec:
   - GET Content Panel (Is Variable) → **Set Visibility (Visible)**
   - **Play Animation** → `Anim_TextReveal`
4. **OptionsVisible** output exec:
   - **Set Is Enabled** (Retry From Checkpoint button, true); **Set Is Enabled** (Load Save button, true); **Set Is Enabled** (Main Menu button, true)
   - **Play Animation** → `Anim_ShowOptions`
5. **FadingOut** output exec:
   - **Play Animation** → `Anim_BlackFadeIn` → set **Play Mode** = **Reverse** on the Play Animation node to run the fade in reverse (fade from black back to the game — actually this runs 1→0 in reverse, i.e. fades TO black again for exit)
6. **Complete** output exec: no Blueprint work. Wire exec to a **no-op** (leave it unconnected or wire to a Print String for debugging).
7. **Idle** output exec: leave unconnected.

> **Note:** Wire the three button OnClicked events in the Designer (not in this BIE): Retry → `NotifyTryAgainPressed()`, Load Save → `NotifyReturnToLastSavePressed()`. These are BlueprintCallable and appear directly in the event graph search.

```
Event: OnPhaseChanged (BIE)
  │ New Phase (EVGameOverPhase)
  ▼
[Switch on EVGameOverPhase]
  │ FadeIn        ──► [Play Animation] ◄── Anim_BlackFadeIn
  │ Hold          ──► GET Content Panel ──► [Set Visibility (Visible)]
  │                   [Play Animation] ◄── Anim_TextReveal
  │ OptionsVisible──► [Set Is Enabled] ◄── Retry Button, true
  │                   [Set Is Enabled] ◄── Load Save Button, true
  │                   [Set Is Enabled] ◄── Main Menu Button, true
  │                   [Play Animation] ◄── Anim_ShowOptions
  │ FadingOut     ──► [Play Animation] ◄── Anim_BlackFadeIn  Play Mode=Reverse
  │ Complete      ──► (leave unconnected)
  │ Idle          ──► (leave unconnected)
```
> **Why Reverse mode for FadingOut?** `Anim_BlackFadeIn` animates opacity 0→1. Playing it in Reverse runs it 1→0, which visually fades the screen TO black — the correct exit effect without needing a second animation asset.

---

### VShopWidget
**Blueprint name:** `WBP_ShopWidget`  
**Content path:** `Content/UI/Economy/WBP_ShopWidget`  
**Created by:** VShopkeeperComponent on Interact() → `AddToViewport(25)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌────────────────────────────────────────────────┐ │
│  │  [ BUY ]  [ SELL ]  [ BUYBACK ]                │ │
│  ├──────────────────────┬─────────────────────────┤ │
│  │ Item Name     120 g  │ [Item Icon 64×64]        │ │
│  │ Item Name     340 g  │ Item Name                │ │
│  │ Item Name      80 g  │ Price: 120 g             │ │
│  │ Item Name     210 g  │                          │ │
│  │ Item Name      55 g  │      [ BUY ]             │ │
│  ├──────────────────────┴─────────────────────────┤ │
│  │ Gold: 2,400 g                        [ CLOSE ] │ │
│  └────────────────────────────────────────────────┘ │
└────────────────────────────────────────────────────┘
```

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
| `OnShopOpened(ShopInventory, InitialGold)` | **For Each Loop** over **Shop Inventory** array → body: **Create Widget** (WBP_ShopItemSlotWidget) → set item data → **Add Child** to Stock List Scroll Box; **Set Text** on Gold Amount using **Initial Gold**; after loop **Completed** → **Play Animation → `Anim_ShopOpen`** (Shop Panel Render Opacity 0→1, 0.2 s) |
| `OnShopClosed()` | **Play Animation with Finished event → `Anim_ShopClose`** (create: Shop Panel Render Opacity 1→0, 0.2 s) → **On Finished**: **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false |
| `OnShopModeChanged(NewMode)` | **Switch on EVShopMode** → `Buy`: show Stock List, hide player items → `Sell`: hide Stock List, show player item grid → `Buyback`: show buyback list |
| `OnItemSelected(ItemID, Price, bCanAfford)` | Highlight selected row; **Set Text** on Name + Price labels; **Branch** on **b Can Afford** → True: **Set Is Enabled** (Buy button, true), tint white → False: **Set Is Enabled** (Buy button, false), tint red |
| `OnPlayerItemSelected(ItemID, SellPrice, OwnedQty)` | Show sell detail panel: **Set Text** name + sell price + quantity owned (**Owned Qty** pin); **Set Is Enabled** (Sell button, `OwnedQty > 0`) |
| `OnPurchaseSucceeded(ItemID, Quantity)` | **Play Sound 2D** (purchase SFX); refresh the gold display row; optionally show a brief "Purchased ×N" flash Text Block |
| `OnSellSucceeded(ItemID, Quantity, GoldReceived)` | **Play Sound 2D** (sell SFX); **Set Text** on a flash label "+N Vethri" using **Gold Received** pin → auto-fade after 1 s |
| `OnTransactionFailed(Reason)` | **Switch on EVShopFailReason** → `InsufficientGold`: flash "Not enough Vethri" in red → `InventoryFull`: flash "Inventory full" in red → other reasons: generic error flash |
| `OnGoldDisplayRefreshed(NewGoldAmount)` | **Set Text** on Gold Amount Text Block using **New Gold Amount** pin |
| `OnInventoryChanged()` | Rebuild the sell-panel item list: call `GetAllPlayerItems()` → rebuild WBP_ShopItemSlotWidget children |

**STEP A — OnShopOpened wiring**

Fires when the shop is first opened. Populates the stock list and shows the player's current gold.

Pins on the event node:
- **Shop Inventory** — `TArray<FName>` of item IDs in the shop's stock
- **Initial Gold** — `int32`

1. GET Stock List Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Shop Inventory**
3. From **Loop Body**: **Create Widget** → Class = `WBP_ShopItemSlotWidget` → call an init function passing the item FName and buy price (call `GetBuyPrice` — a BlueprintPure on this widget — to pre-compute it)
4. Bind the slot's OnClicked to call `SelectShopItem(ItemID)`
5. **Add Child** to Stock List Scroll Box
6. GET Gold Amount Text Block (Is Variable) → **To Text (Int)** ← **Initial Gold** → **Set Text**
7. After the For Each Loop **Completed** pin → **Play Animation → `Anim_ShopOpen`** (Shop Panel Render Opacity 0→1, 0.2 s)

> **Designer setup:** Set the **Shop Panel** root widget's **Render Opacity = 0** in the UMG Designer so the shop starts invisible and fades in once the stock list is fully built.

```
Event: OnShopOpened (BIE)
  │ Shop Inventory (TArray<FName>)   │ Initial Gold (int32)
  ▼
GET Stock List Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Shop Inventory
    │ Loop Body — Array Element (ItemID)
    ▼
  [Create Widget] Class=WBP_ShopItemSlotWidget ──► new slot
  new slot ──► [Call Init function] ◄── Array Element
                                    ◄── [Get Buy Price (Pure)] ◄── Array Element
  [Assign On Clicked] ──► [Select Shop Item] ◄── Array Element
  GET Stock List Scroll Box ──► [Add Child] ◄── new slot
GET Gold Amount Text Block ──► [Set Text] ◄── [To Text (Int)] ◄── Initial Gold
    │ Completed (For Each Loop finished)
    ▼
[Play Animation] ◄── Anim_ShopOpen  (Shop Panel Render Opacity 0→1, 0.2 s)
```
> **To tweak:** The `GetBuyPrice` pure call pre-computes city-standing markup so the slot shows the correct price immediately. If you skip it here, the slot will show 0 until clicked.

---

**STEP B — OnShopClosed wiring**

Fires when the player closes the shop. Plays the close animation and restores game input.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_ShopClose`**
   - Create `Anim_ShopClose`: Shop Panel → Render Opacity 1→0 over 0.2 s
2. **On Finished** → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnShopClosed (BIE)
  │ (no pins)
  ▼
[Play Animation with Finished event] ◄── Anim_ShopClose
    │ On Finished
    ▼
[Remove From Parent]
    ▼
[Set Input Mode Game Only]
    ▼
[Set Show Mouse Cursor] ◄── false
```

---

**STEP C — OnShopModeChanged wiring**

Fires when the player clicks the Buy, Sell, or Buyback tab. Swaps the visible panel.

Pins on the event node:
- **New Mode** — `EVShopMode` enum

1. **Switch on EVShopMode**:
   - **Buy**: GET Stock List Scroll Box → **Set Visibility (Visible)**; GET player item grid (if you have one) → **Set Visibility (Hidden)**
   - **Sell**: GET Stock List → **Set Visibility (Hidden)**; GET player item grid → **Set Visibility (Visible)**; rebuild the sell list by calling `GetAllPlayerItems()` on CachedInventory and building WBP_ShopItemSlotWidget children in the grid
   - **Buyback**: GET buyback list area → **Set Visibility (Visible)**; hide others; fetch buyback entries from VShopBuybackSystem and build the list

```
Event: OnShopModeChanged (BIE)
  │ New Mode (EVShopMode)
  ▼
[Switch on EVShopMode]
  │ Buy      ──► GET Stock List Scroll Box ──► [Set Visibility (Visible)]
  │               GET Player Item Grid ──► [Set Visibility (Hidden)]
  │ Sell     ──► GET Stock List Scroll Box ──► [Set Visibility (Hidden)]
  │               GET Player Item Grid ──► [Set Visibility (Visible)]
  │               [rebuild sell list — see OnInventoryChanged pattern]
  │ Buyback  ──► GET Buyback List Area ──► [Set Visibility (Visible)]
  │               GET Stock List Scroll Box ──► [Set Visibility (Hidden)]
  │               GET Player Item Grid ──► [Set Visibility (Hidden)]
  │               [Get Game Instance] → [Get Subsystem] Class=UVShopBuybackSystem
  │               ──► [Get Buyback List] ──► [build WBP_ShopItemSlotWidget children]
```

---

**STEP D — OnItemSelected wiring**

Fires when the player clicks a shop stock item. Highlights it and shows the detail panel.

Pins on the event node:
- **Item ID** — `FName`
- **Price** — `int32`
- **b Can Afford** — `bool`

1. GET Item Name Text Block in the detail panel → **Set Text** ← look up name from VDataRegistry using **Item ID**
2. **To Text (Int)** ← **Price** → **Append** " Vethri" → GET Price Text Block → **Set Text**
3. **Branch** on **b Can Afford**:
   - **True**: GET Buy button → **Set Is Enabled** (true); **Set Color and Opacity** on Buy button → white
   - **False**: GET Buy button → **Set Is Enabled** (false); **Set Color and Opacity** → dim red (R=0.8, G=0.2, B=0.2, A=1)

```
Event: OnItemSelected (BIE)
  │ Item ID (FName)   │ Price (int32)   │ b Can Afford (bool)
  ▼
[Sequence]
  ├── Then 0: name lookup
  │     [Get Game Instance] → [Get Subsystem UVDataRegistry]
  │     ──► [Get Item (Callable)] ◄── Item ID ──► item ref
  │     item ref ──► [Get Item Name (Pure)] ──► GET Name Text Block ──► [Set Text]
  │
  ├── Then 1: price label
  │     [To Text (Int)] ◄── Price
  │     ──► [Append] ◄── " Vethri" ──► GET Price Text Block ──► [Set Text]
  │
  └── Then 2: afford state
        [Branch] ◄── b Can Afford
            │ True  ──► GET Buy Button ──► [Set Is Enabled] ◄── true
            │           GET Buy Button ──► [Set Color and Opacity] ◄── white
            │ False ──► GET Buy Button ──► [Set Is Enabled] ◄── false
            │           GET Buy Button ──► [Set Color and Opacity] ◄── R=0.8 G=0.2 B=0.2
```

---

**STEP E — OnPlayerItemSelected wiring**

Fires when the player clicks an item in sell mode. Shows the sell detail panel.

Pins on the event node:
- **Item ID** — `FName`
- **Sell Price** — `int32`
- **Owned Qty** — `int32`

1. GET Item Name Text Block → **Set Text** ← look up item name from VDataRegistry
2. **To Text (Int)** ← **Sell Price** → **Append** " Vethri" → GET Sell Price label → **Set Text**
3. **To Text (Int)** ← **Owned Qty** → **Append** "x owned" → GET Quantity label → **Set Text**
4. GET Sell button → **Set Is Enabled** ← **Owned Qty** > 0 (use a **Greater (Int)** node: A = Owned Qty, B = 0)

```
Event: OnPlayerItemSelected (BIE)
  │ Item ID (FName)   │ Sell Price (int32)   │ Owned Qty (int32)
  ▼
[Get Game Instance] → [Get Subsystem UVDataRegistry]
──► [Get Item (Callable)] ◄── Item ID ──► item ref
item ref ──► [Get Item Name (Pure)] ──► GET Name Text Block ──► [Set Text]

[To Text (Int)] ◄── Sell Price ──► [Append] ◄── " Vethri"
──► GET Sell Price Text Block ──► [Set Text]

[To Text (Int)] ◄── Owned Qty ──► [Append] ◄── "x owned"
──► GET Quantity Text Block ──► [Set Text]

[Greater (Int)] ◄── Owned Qty, 0 ──► GET Sell Button ──► [Set Is Enabled]
```

---

**STEP F — OnPurchaseSucceeded wiring**

Fires after a successful buy. Plays a sound and refreshes the gold display.

Pins on the event node:
- **Item ID** — `FName`
- **Quantity** — `int32`

1. **Play Sound 2D** ← assign a purchase SFX sound asset (assign a SoundWave from Class Defaults or directly in the node)
2. No manual gold update needed here — C++ fires `OnGoldDisplayRefreshed` separately after the transaction

```
Event: OnPurchaseSucceeded (BIE)
  │ Item ID (FName)   │ Quantity (int32)
  ▼
[Play Sound 2D] ◄── SFX_ShopPurchase (assign asset in Details)
```
> **Why no gold update here?** C++ calls `OnGoldDisplayRefreshed` as a separate event after deducting gold from VCurrencyManager. Doing it twice would cause a flash. Leave the gold display to STEP I.

---

**STEP G — OnSellSucceeded wiring**

Fires after a successful sell. Plays a sound and briefly shows a gold-gain flash label.

Pins on the event node:
- **Item ID** — `FName`
- **Quantity** — `int32`
- **Gold Received** — `int32`

1. **Play Sound 2D** ← sell SFX
2. GET flash Text Block (a "+" label that auto-hides — Is Variable, starts Hidden) → **To Text (Int)** ← **Gold Received** → **Append** "Append "+" before** → build "+N Vethri" → **Set Text** → **Set Visibility (Visible)**
3. **Delay** → Duration = 1.0 → **Set Visibility (Hidden)** on the flash label

```
Event: OnSellSucceeded (BIE)
  │ Item ID (FName)   │ Quantity (int32)   │ Gold Received (int32)
  ▼
[Play Sound 2D] ◄── SFX_ShopSell
[Append] ◄── "+" + [To Text (Int)] ◄── Gold Received + " Vethri"
──► GET Gold Flash Text Block ──► [Set Text]
GET Gold Flash Text Block ──► [Set Visibility (Visible)]
[Delay] ◄── 1.0
    ▼
GET Gold Flash Text Block ──► [Set Visibility (Hidden)]
```
> **To tweak:** Change the `Delay` duration (default 1.0 s) to control how long the "+N Vethri" flash stays visible.

---

**STEP H — OnTransactionFailed wiring**

Fires when a buy or sell attempt fails. Shows an error flash message.

Pins on the event node:
- **Reason** — `EVShopFailReason` enum

1. **Switch on EVShopFailReason**:
   - **InsufficientGold**: GET error flash Text Block → **Set Text** "Not enough Vethri" → **Set Color and Opacity** → red → **Set Visibility (Visible)**
   - **InventoryFull**: **Set Text** "Inventory full" → red → **Set Visibility (Visible)**
   - Other cases: **Set Text** "Transaction failed" → red → **Set Visibility (Visible)**
2. **Delay** → 1.5 s → GET error flash Text Block → **Set Visibility (Hidden)**

```
Event: OnTransactionFailed (BIE)
  │ Reason (EVShopFailReason)
  ▼
[Switch on EVShopFailReason]
  │ InsufficientGold ──► GET Error Flash Text Block ──► [Set Text] ◄── "Not enough Vethri"
  │                       ──► [Set Color and Opacity] ◄── red (R=1 G=0.2 B=0.2)
  │                       ──► [Set Visibility (Visible)]
  │ InventoryFull    ──► GET Error Flash Text Block ──► [Set Text] ◄── "Inventory full"
  │                       ──► [Set Color and Opacity] ◄── red
  │                       ──► [Set Visibility (Visible)]
  │ Default          ──► GET Error Flash Text Block ──► [Set Text] ◄── "Transaction failed"
  │                       ──► [Set Color and Opacity] ◄── red
  │                       ──► [Set Visibility (Visible)]
[Delay] ◄── 1.5
    ▼
GET Error Flash Text Block ──► [Set Visibility (Hidden)]
```
> **To tweak:** Change the `Delay` (default 1.5 s) to control error message hold time.

---

**STEP I — OnGoldDisplayRefreshed wiring**

Fires after any transaction. Updates the gold amount label in the shop footer.

Pins on the event node:
- **New Gold Amount** — `int32`

1. GET Gold Amount Text Block → **To Text (Int)** ← **New Gold Amount** → **Set Text**

```
Event: OnGoldDisplayRefreshed (BIE)
  │ New Gold Amount (int32)
  ▼
GET Gold Amount Text Block ──► [Set Text] ◄── [To Text (Int)] ◄── New Gold Amount
```

---

**STEP J — OnInventoryChanged wiring**

Fires when the player's inventory changes while the shop is open (e.g. after selling). Rebuilds the sell list.

Pins on the event node: none.

1. GET the player item grid Scroll Box (Is Variable) → **Clear Children**
2. Call `GetAllPlayerItems()` on the CachedInventory → **For Each Loop** over the result
3. From **Loop Body**: **Create Widget** (WBP_ShopItemSlotWidget) → init with item data + sell price → bind OnClicked to `SelectPlayerItem(ItemID)` → **Add Child**

```
Event: OnInventoryChanged (BIE)
  │ (no pins)
  ▼
GET Player Item Grid Scroll Box ──► [Clear Children]
GET CachedInventory ──► [Get All Items] ──► items array
[For Each Loop] ◄── items array
    │ Loop Body — Array Element (item FName)
    ▼
  [Create Widget] Class=WBP_ShopItemSlotWidget ──► new slot
  new slot ──► [Call Init function] ◄── Array Element
                                    ◄── [Get Sell Price (Pure)] ◄── Array Element
  [Assign On Clicked] ──► [Select Player Item] ◄── Array Element
  GET Player Item Grid Scroll Box ──► [Add Child] ◄── new slot
```

---

### VQuestJournalWidget
**Blueprint name:** `WBP_QuestJournalWidget`  
**Content path:** `Content/UI/Quests/WBP_QuestJournalWidget`  
**Created by:** VPlayerController on journal input action → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌─────────────────────┬──────────────────────────┐│
│  │[ACTIVE][DONE][GUILD]│ Quest Title               ││
│  │ ─────────────────── │ ─────────────────────     ││
│  │ ★ Quest Name        │ Quest description text    ││
│  │ ★ Quest Name        │ wrapping across lines...  ││
│  │   Quest Name        │ ─────────────────────     ││
│  │   Quest Name  3:12  │ ◆ Objective one           ││
│  │   Quest Name        │ ◆ Objective two           ││
│  │                     │ ✓ Objective done          ││
│  └─────────────────────┴──────────────────────────┘│
└────────────────────────────────────────────────────┘
```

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
| `OnJournalOpened(ActiveList, CompletedList)` | Build tab panels; default to Active tab; **Play Animation → `Anim_JournalOpen`** (Journal Panel Render Opacity 0→1, 0.2 s) |
| `OnJournalClosed()` | Play close animation |
| `OnTabChanged(Tab)` | Switch visible list panel |
| `OnQuestEntrySelected(Entry, Objectives)` | Show quest detail panel with description + objective checklist |
| `OnFilteredListReady(FilteredList)` | Replace current list with filtered result |

**STEP A — OnJournalOpened wiring**

Fires when the journal opens. Builds the Active and Completed tab content, then defaults to the Active tab.

Pins on the event node:
- **Active List** — `TArray<FVQuestJournalEntry>`
- **Completed List** — `TArray<FVQuestJournalEntry>`

1. Store both arrays in local variables (promote **Active List** and **Completed List** to local variables)
2. GET entry list Scroll Box (Is Variable) → **Clear Children**
3. **For Each Loop** over **Active List** → body: **Create Widget** (WBP_QuestJournalEntryWidget) → call its `InitEntry(Entry, bTracked)` function → **Add Child** to Scroll Box
4. Store completed entries for when the Completed tab is clicked
5. Default to Active tab: highlight the ACTIVE tab button; leave COMPLETED and GUILD dimmed
6. After the For Each Loop **Completed** pin → **Play Animation → `Anim_JournalOpen`** (Journal Panel Render Opacity 0→1, 0.2 s)

> **Note:** The Guild tab content is populated from the same Active List filtered by quest type, or by a separate guild-specific data call. Filter during `OnFilteredListReady`.
> **Designer setup:** Set the **Journal Panel** root widget's **Render Opacity = 0** in the UMG Designer.

```
Event: OnJournalOpened (BIE)
  │ Active List (TArray<FVQuestJournalEntry>)   │ Completed List (TArray<FVQuestJournalEntry>)
  ▼
[SET CachedActiveList] ◄── Active List
[SET CachedCompletedList] ◄── Completed List
GET Entry List Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Active List
    │ Loop Body — Array Element
    ▼
  [Create Widget] Class=WBP_QuestJournalEntryWidget ──► new entry
  new entry ──► [Init Entry] ◄── Array Element, bTracked
  GET Entry List Scroll Box ──► [Add Child] ◄── new entry
[highlight ACTIVE tab button, dim COMPLETED and GUILD buttons]
    │ Completed
    ▼
[Play Animation] ◄── Anim_JournalOpen  (Journal Panel Render Opacity 0→1, 0.2 s)
```

---

**STEP B — OnJournalClosed wiring**

Fires when the player closes the journal. Plays the close animation.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_JournalClose`**
   - Create `Anim_JournalClose`: Journal Panel → Render Opacity 1→0 over 0.2 s
2. **On Finished** → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnJournalClosed (BIE)
  │ (no pins)
  ▼
[Play Animation with Finished event] ◄── Anim_JournalClose
    │ On Finished
    ▼
[Remove From Parent] ──► [Set Input Mode Game Only] ──► [Set Show Mouse Cursor] ◄── false
```

---

**STEP C — OnTabChanged wiring**

Fires when the player clicks a tab (Active / Completed / Guild). Swaps the displayed list.

Pins on the event node:
- **Tab** — `EVQuestJournalTab` enum

1. **Switch on EVQuestJournalTab**:
   - **Active**: rebuild list from stored active entries (same loop as STEP A step 3)
   - **Completed**: rebuild list from stored completed entries
   - **Guild**: filter active entries where quest type is Guild → rebuild list

```
Event: OnTabChanged (BIE)
  │ Tab (EVQuestJournalTab)
  ▼
[Switch on EVQuestJournalTab]
  │ Active    ──► GET Entry List Scroll Box ──► [Clear Children]
  │                [For Each] ◄── GET CachedActiveList ──► [Add Child per entry]
  │ Completed ──► GET Entry List Scroll Box ──► [Clear Children]
  │                [For Each] ◄── GET CachedCompletedList ──► [Add Child per entry]
  │ Guild     ──► GET Entry List Scroll Box ──► [Clear Children]
  │                [For Each] ◄── GET CachedActiveList
  │                [Branch] ◄── [Equal (Name)] ◄── entry.QuestType, "Guild"
  │                True ──► [Create Widget WBP_QuestJournalEntryWidget] ──► [Add Child]
```

---

**STEP D — OnQuestEntrySelected wiring**

Fires when the player clicks a quest row. Shows the detail panel on the right.

Pins on the event node:
- **Entry** — `FVQuestJournalEntry`
- **Objectives** — `TArray<FText>`

1. **Break** the **Entry** pin → GET right-panel Quest Title Text Block → **Set Text** ← `QuestName`
2. GET Description Text Block → **Set Text** ← `Entry.Description` (or a field from the entry struct)
3. GET Objectives Vertical Box (Is Variable) → **Clear Children**
4. **For Each Loop** over **Objectives** → body: **Create Widget** (inline Text Block or WBP_ObjectiveRow) → **Set Text** ← the objective text → **Add Child** to Objectives Vertical Box

```
Event: OnQuestEntrySelected (BIE)
  │ Entry (FVQuestJournalEntry)   │ Objectives (TArray<FText>)
  ▼
[Break FVQuestJournalEntry] ──► QuestName, Description, ...
GET Quest Title Text Block ──► [Set Text] ◄── QuestName
GET Description Text Block ──► [Set Text] ◄── Description
GET Objectives Vertical Box ──► [Clear Children]
[For Each Loop] ◄── Objectives
    │ Array Element (FText)
    ▼
  [Create Widget] Class=WBP_ObjectiveRow (or Text Block)
  ──► [Set Text] ◄── Array Element
  GET Objectives Vertical Box ──► [Add Child]
```

---

**STEP E — OnFilteredListReady wiring**

Fires when the sort/filter result is ready. Replaces the current list with the filtered result.

Pins on the event node:
- **Filtered List** — `TArray<FVQuestJournalEntry>`

1. GET entry list Scroll Box → **Clear Children**
2. **For Each Loop** over **Filtered List** → body: **Create Widget** (WBP_QuestJournalEntryWidget) → `InitEntry(Entry, bTracked)` → **Add Child**

```
Event: OnFilteredListReady (BIE)
  │ Filtered List (TArray<FVQuestJournalEntry>)
  ▼
GET Entry List Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Filtered List
    │ Array Element
    ▼
  [Create Widget] Class=WBP_QuestJournalEntryWidget ──► new entry
  new entry ──► [Init Entry] ◄── Array Element, bTracked
  GET Entry List Scroll Box ──► [Add Child] ◄── new entry
```

---

### VNarrativeChoicesLogWidget
**Blueprint name:** `WBP_NarrativeChoicesLogWidget`  
**Content path:** `Content/UI/Quests/WBP_NarrativeChoicesLogWidget`  
**Created by:** VPlayerController (pause menu sub-screen) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │        CHRONICLE OF CHOICES                  │  │
│  │  ─────────────────────────────────────────   │  │
│  │  Chapter 1     "Helped the miller"           │  │
│  │  Chapter 2     "Sided with the guild"        │  │
│  │  Chapter 3     "Spared the riftborn"    ★    │  │
│  │  Chapter 4     "Revealed the dossier"        │  │
│  │  Chapter 5     "—"                           │  │
│  │  Chapter 6     "—"                           │  │
│  │  ─────────────────────────────────────────   │  │
│  │                                  [ CLOSE ]   │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnChoicesReady wiring**

Fires when the choices log is ready to display. Populates the six decision rows.

Pins on the event node:
- **Entries** — `TArray<FVNarrativeChoiceEntry>` (6 entries, one per major decision)
- **b True Ending Eligible** — `bool`

1. GET the Decision Rows Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries** (should be exactly 6)
3. From **Loop Body**: **Create Widget** (WBP_ChoiceLogRow — a simple Horizontal Box with Chapter Name, Choice Made, and a star Image) → call its init function passing the entry's chapter name, choice text, and whether it contributes to the True Ending
4. **Branch** inside the row init on whether this row is a True Ending flag → True: **Set Visibility** (True Ending Star Image, Visible); False: Hidden
5. **Add Child** to Decision Rows Scroll Box
6. GET the **b True Ending Eligible** overall indicator (a Text Block or icon near the screen title) → **Branch** on **b True Ending Eligible** → True: **Set Visibility (Visible)** on a True Ending indicator label; False: **Set Visibility (Hidden)**

```
Event: OnChoicesReady (BIE)
  │ Entries (TArray<FVNarrativeChoiceEntry>)   │ b True Ending Eligible (bool)
  ▼
GET Decision Rows Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element
    ▼
  [Create Widget] Class=WBP_ChoiceLogRow ──► new row
  new row ──► [Init Row] ◄── Array Element.ChapterName
                         ◄── Array Element.ChoiceText
                         ◄── Array Element.bTrueEndingFlag
      [Branch] ◄── Array Element.bTrueEndingFlag
          True  ──► True Ending Star Image ──► [Set Visibility (Visible)]
          False ──► True Ending Star Image ──► [Set Visibility (Hidden)]
  GET Decision Rows Scroll Box ──► [Add Child] ◄── new row
[Branch] ◄── b True Ending Eligible
    True  ──► GET True Ending Indicator ──► [Set Visibility (Visible)]
    False ──► GET True Ending Indicator ──► [Set Visibility (Hidden)]
```

---

**STEP B — OnChoicesLogClosed wiring**

Fires when the player closes the log. Returns to the pause menu.

Pins on the event node: none.

1. **Remove From Parent**
   - The pause menu widget is still present underneath (it was not removed when the log opened). No input mode changes needed if the pause menu handles that.

```
Event: OnChoicesLogClosed (BIE)
  │ (no pins)
  ▼
[Remove From Parent]
```
> **Why no input mode reset?** The pause menu widget is still on the viewport underneath this log screen. Its own `NativeConstruct` set the input mode to UI Only. Removing this widget returns focus to the pause menu naturally — no manual input mode change needed here.

---

### VCompanionQuickStatusWidget
**Blueprint name:** `WBP_CompanionQuickStatusWidget`  
**Content path:** `Content/UI/Companions/WBP_CompanionQuickStatusWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(33)`  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│  ┌─────────────────────┐                           │
│  │[P] Companion 1      │                           │
│  │    HP ░░░░░░░░░░    │                           │
│  │[P] Companion 2      │                           │
│  │    HP ░░░░░░░░░░    │                           │
│  │[P] Companion 3      │                           │
│  │    HP ░░░░░░░░░░    │                           │
│  └─────────────────────┘                           │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnStatusReady wiring**

Fires when companion status data is ready (after combat ends or on level-up). Builds the party status strip.

Pins on the event node:
- **Entries** — `TArray<FVCompanionStatusEntry>` (up to 3 active companions)

1. GET Companion Strip Vertical Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_CompanionStatusRow` (a small Horizontal Box row with portrait, name, HP bar, status icons)
4. Call an init function on the row widget passing the entry data (CompanionID, portrait texture, current HP, max HP, active status effects)
5. **Add Child** to Companion Strip Vertical Box
6. Bind the row widget's portrait OnClicked to call `OnPortraitTapped(CompanionID)` on this widget

```
Event: OnStatusReady (BIE)
  │ Entries (TArray<FVCompanionStatusEntry>)
  ▼
GET Companion Strip Vertical Box ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element
    ▼
  [Create Widget] Class=WBP_CompanionStatusRow ──► new row
  new row ──► [Init Row] ◄── Array Element (CompanionID, Portrait, CurrentHP, MaxHP, StatusEffects)
  GET Companion Strip Vertical Box ──► [Add Child] ◄── new row
  new row portrait ──► [Assign On Clicked] ──► [On Portrait Tapped] ◄── Array Element.CompanionID
```

---

**STEP B — OnPortraitTapped wiring**

Fires when the player taps a companion portrait. Navigates to the character page.

Pins on the event node:
- **Companion ID** — `FName`

1. **Create Widget** → Class = `WBP_CharacterPageWidget` (the character/progression display widget)
2. Call an init function on it passing **Companion ID** so it knows which companion to display
3. GET the character page widget → **Add to Viewport(50)**
4. **Set Input Mode UI Only** → **Set Show Mouse Cursor** true

```
Event: OnPortraitTapped (BIE)
  │ Companion ID (FName)
  ▼
[Create Widget] Class=WBP_CharacterPageWidget ──► char page
char page ──► [Init For Companion] ◄── Companion ID
char page ──► [Add to Viewport] ◄── 50
[Set Input Mode UI Only]
[Set Show Mouse Cursor] ◄── true
```

---

### VCutsceneGalleryWidget
**Blueprint name:** `WBP_CutsceneGalleryWidget`  
**Content path:** `Content/UI/Cinematics/WBP_CutsceneGalleryWidget`  
**Created by:** VPlayerController (pause menu) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │       CUTSCENE GALLERY                       │  │
│  │  ─────────────────────────────────────────   │  │
│  │  ┌────┬────┬────┬────┐                       │  │
│  │  │[▶] │[▶] │[▶] │[?] │                       │  │
│  │  │Sc.1│Sc.2│Sc.3│??? │                       │  │
│  │  ├────┼────┼────┼────┤                       │  │
│  │  │[?] │[?] │[?] │[?] │                       │  │
│  │  │??? │??? │??? │??? │                       │  │
│  │  └────┴────┴────┴────┘                       │  │
│  │                                   [ CLOSE ]  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnGalleryListReady wiring**

Fires when the gallery data is ready. Builds the scene grid with locked/unlocked states.

Pins on the event node:
- **Entries** — `TArray<FVGalleryEntry>` (scene ID, unlock state, thumbnail)

1. GET Scene Grid Uniform Grid Panel (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_GalleryCell`
4. Call an init function on the cell passing the entry data
5. **Branch** on entry's unlock state:
   - **Unlocked**: **Set Brush from Texture** on the cell's thumbnail image ← entry thumbnail; bind OnClicked to call VCinematicManager's play function with the scene ID
   - **Locked**: set silhouette texture; **Set Text** "???" on the title; disable OnClicked
6. Grid position: Column = **For Each Index** % 4, Row = **For Each Index** / 4 → **Add Child to Uniform Grid**

```
Event: OnGalleryListReady (BIE)
  │ Entries (TArray<FVGalleryEntry>)
  ▼
GET Scene Grid Uniform Grid Panel ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element   │ For Each Index
    ▼
  [Create Widget] Class=WBP_GalleryCell ──► new cell
  new cell ──► [Init Cell] ◄── Array Element
  [Branch] ◄── Array Element.bIsUnlocked
      │ True  ──► new cell thumbnail ──► [Set Brush from Texture] ◄── Array Element.Thumbnail
      │           new cell ──► [Assign On Clicked] ──► [Play Scene] ◄── Array Element.SceneID
      │ False ──► new cell thumbnail ──► [Set Brush] ◄── silhouette texture
      │           new cell title ──► [Set Text] ◄── "???"
  [Modulo (Int)] ◄── For Each Index, 4 ──► column
  [Divide (Int)] ◄── For Each Index, 4 ──► row
  GET Scene Grid ──► [Add Child to Uniform Grid] ◄── new cell  Column ◄── column  Row ◄── row
```

---

**STEP B — OnScenePlaybackStarted wiring**

Fires when a scene begins playing. Hides the gallery so the cutscene panel is visible.

Pins on the event node:
- **Scene ID** — `FName`

1. GET Gallery Panel (Is Variable) → **Set Visibility (Hidden)**
   - The cutscene widget is created and added at ZOrder 90 by VCinematicManager — it will appear on top automatically

```
Event: OnScenePlaybackStarted (BIE)
  │ Scene ID (FName)
  ▼
GET Gallery Panel ──► [Set Visibility (Hidden)]
```
> **Why just hide, not remove?** The gallery needs to restore itself after playback (`OnScenePlaybackFinished`). Keeping it in memory avoids rebuilding the full grid on return.

---

**STEP C — OnScenePlaybackFinished wiring**

Fires when the scene finishes playing. Restores the gallery.

Pins on the event node: none.

1. GET Gallery Panel → **Set Visibility (Visible)**
   - The cutscene widget has already removed itself via `OnAllPanelsComplete`

```
Event: OnScenePlaybackFinished (BIE)
  │ (no pins)
  ▼
GET Gallery Panel ──► [Set Visibility (Visible)]
```

---

### VSoundTestWidget
**Blueprint name:** `WBP_SoundTestWidget`  
**Content path:** `Content/UI/SoundTest/WBP_SoundTestWidget`  
**Created by:** VPlayerController (pause menu) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  SOUND TEST                                  │  │
│  │  ─────────────────────────────────────────   │  │
│  │  01  Firstaria — Overworld Theme  [ ▶ Play ] │  │
│  │  02  Battle Theme (Standard)      [ ▶ Play ] │  │
│  │  03  ??? (locked)                 [ ─────── ] │  │
│  │  04  Tidegate — Port Theme        [ ▶ Play ] │  │
│  │  05  ??? (locked)                 [ ─────── ] │  │
│  │  06  Boss Battle — The Archons    [ ■ Stop  ] │  │
│  │  ─────────────────────────────────────────   │  │
│  │                                   [ CLOSE ]  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnTrackListReady wiring**

Fires when the sound test track list is ready. Builds the scrollable list.

Pins on the event node:
- **Entries** — `TArray<FVSoundTestEntry>` (track ID, display name, unlock state)

1. GET Track List Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_SoundTestRow` (Horizontal Box: track name Text Block + Play/Stop button)
4. **Branch** on entry's unlock state:
   - **Unlocked**: **Set Text** on the row's name label ← entry display name; **Set Is Enabled** (Play button, true)
   - **Locked**: **Set Text** "???"; **Set Is Enabled** (Play button, false)
5. Bind the Play button OnClicked to call `PlayTrack(TrackID)` on the VSSoundTestWidget (a BlueprintCallable)
6. **Add Child** to Track List Scroll Box

```
Event: OnTrackListReady (BIE)
  │ Entries (TArray<FVSoundTestEntry>)
  ▼
GET Track List Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element
    ▼
  [Create Widget] Class=WBP_SoundTestRow ──► new row
  [Branch] ◄── Array Element.bIsUnlocked
      │ True  ──► new row name label ──► [Set Text] ◄── Array Element.DisplayName
      │           new row play button ──► [Set Is Enabled] ◄── true
      │ False ──► new row name label ──► [Set Text] ◄── "???"
      │           new row play button ──► [Set Is Enabled] ◄── false
  new row play button ──► [Assign On Clicked] ──► [Play Track] ◄── Array Element.TrackID
  GET Track List Scroll Box ──► [Add Child] ◄── new row
```

---

**STEP B — OnTrackStarted wiring**

Fires when a track begins playing. Highlights the playing row and shows the stop button.

Pins on the event node:
- **Track ID** — `FName`

1. GET all Track List Scroll Box children → **For Each Loop**
2. Inside loop: call a custom function on each `WBP_SoundTestRow` to get its bound TrackID → **Branch** on TrackID == **Track ID**
3. **True**: **Set Color and Opacity** on the row → highlight color (R=1.0, G=0.9, B=0.3, A=1.0); show Stop button, hide Play button
4. **False**: **Set Color and Opacity** → white; show Play button, hide Stop button

```
Event: OnTrackStarted (BIE)
  │ Track ID (FName)
  ▼
GET Track List Scroll Box ──► [Get All Children] ──► rows array
[For Each Loop] ◄── rows array
    │ Array Element (WBP_SoundTestRow)
    ▼
  Array Element ──► [Get Bound Track ID] (Pure) ──► row track id
  [Branch] ◄── [Equal (Name)] ◄── row track id, Track ID
      │ True  ──► Array Element ──► [Set Color and Opacity] ◄── R=1.0 G=0.9 B=0.3
      │           Array Element stop button ──► [Set Visibility (Visible)]
      │           Array Element play button ──► [Set Visibility (Hidden)]
      │ False ──► Array Element ──► [Set Color and Opacity] ◄── white
      │           Array Element stop button ──► [Set Visibility (Hidden)]
      │           Array Element play button ──► [Set Visibility (Visible)]
```
> **To tweak:** The highlight color `R=1.0, G=0.9, B=0.3` is a warm gold tint. Adjust to match your UI palette.

---

**STEP C — OnTrackStopped wiring**

Fires when playback stops. Clears the highlight and restores the play button on all rows.

Pins on the event node: none.

1. GET all Track List Scroll Box children → **For Each Loop**
2. Inside loop: **Set Color and Opacity** → white on each row; show Play button, hide Stop button on each row

```
Event: OnTrackStopped (BIE)
  │ (no pins)
  ▼
GET Track List Scroll Box ──► [Get All Children] ──► rows array
[For Each Loop] ◄── rows array
    │ Array Element
    ▼
  Array Element ──► [Set Color and Opacity] ◄── white
  Array Element stop button ──► [Set Visibility (Hidden)]
  Array Element play button ──► [Set Visibility (Visible)]
```

---

### VPostGameStatsWidget
**Blueprint name:** `WBP_PostGameStatsWidget`  
**Content path:** `Content/UI/EndGame/WBP_PostGameStatsWidget`  
**Created by:** VPlayerController (post-credits) → `AddToViewport(60)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │         ADVENTURE COMPLETE                   │  │
│  │  COMBAT ─────────────────────────────────    │  │
│  │  Enemies Defeated                  1,482     │  │
│  │  Most Killed Enemy         Nullspawn (×312)  │  │
│  │  ECONOMY ────────────────────────────────    │  │
│  │  Gold Earned                      48,900 g   │  │
│  │  GUILD ──────────────────────────────────    │  │
│  │  Quests Completed                       36   │  │
│  │  WORLD ──────────────────────────────────    │  │
│  │  Zones Visited                          31   │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnStatsReady wiring**

Fires when post-game stat data is ready. Builds the 5-section stat display.

Pins on the event node:
- **Rows** — `TArray<FVStatDisplayRow>` (each row has SectionName, StatName, Value as FText)

1. GET Stat Sections Scroll Box (Is Variable) → **Clear Children**
2. Build section headers and rows. Group rows by section: use a local variable to track the current section name. **For Each Loop** over **Rows**:
   - **Break** each row: access `SectionName`, `StatName`, `Value`
   - **Branch** on SectionName != current section (i.e. a new section starting):
     - **True**: **Create Widget** (WBP_StatSectionHeader or inline Vertical Box) → **Set Text** ← SectionName → **Add Child** to Scroll Box; update current section variable
   - Then always: **Create Widget** (WBP_StatRow — Horizontal Box with Stat Name + Value) → **Set Text** on both → **Add Child** to Scroll Box

> **Note:** `FVPostGameStatsData` has named fields (TotalEnemiesKilled, TotalGoldEarned, etc.) not a generic row array. In NativeConstruct, C++ calls `MakeRow` and `MakeNamedRow` to build the row array passed here. You do not need to read FVPostGameStatsData directly in Blueprint.

```
Event: OnStatsReady (BIE)
  │ Rows (TArray<FVStatDisplayRow>)
  ▼
GET Stat Sections Scroll Box ──► [Clear Children]
SET CurrentSection ◄── "" (local variable, tracks last section header added)
[For Each Loop] ◄── Rows
    │ Array Element
    ▼
  [Break FVStatDisplayRow] ──► SectionName, StatName, Value
  [Branch] ◄── [Not Equal (Name)] ◄── SectionName, GET CurrentSection
      │ True (new section) ──► SET CurrentSection ◄── SectionName
      │                        [Create Widget] Class=WBP_StatSectionHeader
      │                        ──► [Set Text] ◄── SectionName
      │                        GET Stat Sections Scroll Box ──► [Add Child]
  [Create Widget] Class=WBP_StatRow ──► new row
  new row stat name ──► [Set Text] ◄── StatName
  new row value    ──► [Set Text] ◄── Value
  GET Stat Sections Scroll Box ──► [Add Child] ◄── new row
```
> **Why the section header branch?** The row array is ordered by section. When SectionName changes from the previous row, a bold header widget is inserted first, then the row is always appended. This produces the 5-section layout without needing separate arrays per section.

---

### VColorblindTestWidget
**Blueprint name:** `WBP_ColorblindTestWidget`  
**Content path:** `Content/UI/Accessibility/WBP_ColorblindTestWidget`  
**Created by:** VPlayerController (Accessibility Settings) → `AddToViewport(70)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  COLOUR MODE PREVIEW                         │  │
│  │         Normal   Protan   Deutan   Tritan     │  │
│  │  Fire   [■■■■]  [■■■■]  [■■■■]  [■■■■]      │  │
│  │  Ice    [■■■■]  [■■■■]  [■■■■]  [■■■■]      │  │
│  │  Light  [■■■■]  [■■■■]  [■■■■]  [■■■■]      │  │
│  │  Shadow [■■■■]  [■■■■]  [■■■■]  [■■■■]      │  │
│  │  Earth  [■■■■]  [■■■■]  [■■■■]  [■■■■]      │  │
│  │  ──────────────────────────────────────      │  │
│  │  [Normal] [Protanopia] [Deuteranopia] [Tritan]│  │
│  │                                    [ APPLY ] │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnSwatchGridReady wiring**

Fires once (or when the grid is first built). Populates all 32 color swatches (4 modes × 8 elements).

Pins on the event node:
- **Swatches** — `TArray<FVColorSwatchEntry>` (each entry has Mode, ElementType, Color as FLinearColor)

1. GET Swatch Grid Uniform Grid Panel (Is Variable) → **Clear Children**
2. **For Each Loop** over **Swatches**
3. From **Loop Body**: **Break** the swatch entry → access **Color** (FLinearColor), **Mode** index (0–3), **Element** index (0–7)
4. **Create Widget** → Class = `WBP_ColorSwatch` (an Overlay: Image + Element name Text Block)
5. **Set Color and Opacity** on the swatch's Image ← **Color**
6. **Set Text** on the element name label ← element display name (convert enum to display string or use a lookup table)
7. Grid Column = **Mode index** (0–3), Row = **Element index** (0–7) → **Add Child to Uniform Grid**

> **Note:** C++ calls `GetElementColorForMode()` and assembles the swatch array before calling this BIE. You do not need to call `GetElementColorForMode()` in Blueprint — just consume the pre-built array.

```
Event: OnSwatchGridReady (BIE)
  │ Swatches (TArray<FVColorSwatchEntry>)
  ▼
GET Swatch Grid Uniform Grid Panel ──► [Clear Children]
[For Each Loop] ◄── Swatches
    │ Array Element
    ▼
  [Break FVColorSwatchEntry] ──► Color (FLinearColor), ModeIndex (int32), ElementIndex (int32)
  [Create Widget] Class=WBP_ColorSwatch ──► new swatch
  new swatch color image ──► [Set Color and Opacity] ◄── Color
  new swatch label ──► [Set Text] ◄── [element name lookup by ElementIndex]
  GET Swatch Grid ──► [Add Child to Uniform Grid] ◄── new swatch
                                                    Column ◄── ModeIndex
                                                    Row    ◄── ElementIndex
```

---

**STEP B — OnPreviewModeChanged wiring**

Fires when the player clicks a mode button to preview it. Highlights the active mode column.

Pins on the event node:
- **Mode** — `EVColorblindMode` enum

1. Get the mode index (0–3) from **Mode** using a **Switch on EVColorblindMode** → assign each case a local int variable (0, 1, 2, 3)
2. GET all Swatch Grid children → **For Each Loop**
3. Inside loop: get the child's Column position (via **Slot as Uniform Grid Slot** → **Get Column**) → **Branch** on Column == active mode index
4. **True**: **Set Color and Opacity** on the swatch Image → full brightness (A=1.0); **False**: **Set Color and Opacity** → dimmed (A=0.5) to de-emphasize non-active columns

```
Event: OnPreviewModeChanged (BIE)
  │ Mode (EVColorblindMode)
  ▼
[Switch on EVColorblindMode] ──► SET ActiveModeIndex
    Normal=0, Protanopia=1, Deuteranopia=2, Tritanopia=3
GET Swatch Grid ──► [Get All Children] ──► swatches array
[For Each Loop] ◄── swatches array
    │ Array Element
    ▼
  Array Element ──► [Slot as Uniform Grid Slot] ──► [Get Column] ──► swatch column
  [Branch] ◄── [Equal (Int)] ◄── swatch column, GET ActiveModeIndex
      │ True  ──► Array Element color image ──► [Set Color and Opacity] ◄── A=1.0 (full)
      │ False ──► Array Element color image ──► [Set Color and Opacity] ◄── A=0.5 (dimmed)
```
> **To tweak:** Change the `A=0.5` dim value to adjust how strongly non-active columns fade. `0.3` is more dramatic; `0.7` is subtler.

---

**STEP C — OnModeApplied wiring**

Fires after `ApplyPreviewMode()` is called. Shows a confirmation or dismisses.

Pins on the event node:
- **Mode** — `EVColorblindMode` enum

1. GET a confirmation Text Block (Is Variable) → **Set Text** "Colour mode applied." → **Set Visibility (Visible)**
2. **Delay** → 1.5 s → **Set Visibility (Hidden)** on the confirmation label
   - Optionally: GET APPLY button → **Set Is Enabled** (false) to prevent double-application until mode changes again

```
Event: OnModeApplied (BIE)
  │ Mode (EVColorblindMode)
  ▼
GET Confirmation Text Block ──► [Set Text] ◄── "Colour mode applied."
GET Confirmation Text Block ──► [Set Visibility (Visible)]
GET Apply Button ──► [Set Is Enabled] ◄── false
[Delay] ◄── 1.5
    ▼
GET Confirmation Text Block ──► [Set Visibility (Hidden)]
```

---

### VCombatLogWidget
**Blueprint name:** `WBP_CombatLogWidget`  
**Content path:** `Content/UI/Combat/WBP_CombatLogWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(32)`; shown at combat start  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│  ┌───────────────────────┐                         │
│  │         [▲]           │                         │
│  │ Keth hits Nullspawn   │                         │
│  │   → 312 dmg (WEAK!)   │                         │
│  │ Nullspawn attacks...  │                         │
│  │   → 88 dmg to Keth    │                         │
│  │ Chain Reaction x2!    │                         │
│  │         [▼]           │                         │
│  └───────────────────────┘                         │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnLogRefreshed wiring**

Fires whenever a new combat entry is added. Rebuilds the visible log lines and updates scroll arrows.

Pins on the event node:
- **Entries** — `TArray<FVCombatLogEntry>`
- **b Can Scroll Up** — `bool`
- **b Can Scroll Down** — `bool`

1. GET Log Lines Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_CombatLogLine` (a simple Text Block wrapper, or an inline Text Block) → **Set Text** ← entry text
4. **Set Color and Opacity** on the Text Block based on entry type:
   - **Switch on EVCombatLogEntryType** (or check the type field from breaking the entry struct):
     - Damage: white (R=1, G=1, B=1, A=1)
     - Heal: green (R=0.3, G=1, B=0.3, A=1)
     - Status: yellow (R=1, G=0.9, B=0.2, A=1)
     - Break: purple (R=0.8, G=0.3, B=1, A=1)
5. **Add Child** to Log Lines Scroll Box
6. After loop: **Set Visibility** on Scroll Up Arrow — **b Can Scroll Up** → Visible, else Hidden
7. **Set Visibility** on Scroll Down Arrow — **b Can Scroll Down** → Visible, else Hidden

> **Note:** Scroll Box does not auto-scroll to bottom after adding children. After the For Each Loop, right-click the Scroll Box → search **Scroll To End** to jump to the newest entry automatically.

```
Event: OnLogRefreshed (BIE)
  │ Entries (TArray<FVCombatLogEntry>)   │ b Can Scroll Up (bool)   │ b Can Scroll Down (bool)
  ▼
GET Log Lines Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element
    ▼
  [Create Widget] Class=WBP_CombatLogLine ──► new line
  new line ──► [Set Text] ◄── Array Element.Text
  [Switch on EVCombatLogEntryType] ◄── Array Element.EntryType
      │ Damage ──► new line ──► [Set Color and Opacity] ◄── white  (R=1 G=1 B=1)
      │ Heal   ──► new line ──► [Set Color and Opacity] ◄── green  (R=0.3 G=1 B=0.3)
      │ Status ──► new line ──► [Set Color and Opacity] ◄── yellow (R=1 G=0.9 B=0.2)
      │ Break  ──► new line ──► [Set Color and Opacity] ◄── purple (R=0.8 G=0.3 B=1)
  GET Log Lines Scroll Box ──► [Add Child] ◄── new line
GET Log Lines Scroll Box ──► [Scroll To End]
GET Scroll Up Arrow ──► [Set Visibility] ◄── [Select (bool)] ◄── b Can Scroll Up  Visible/Hidden
GET Scroll Down Arrow ──► [Set Visibility] ◄── [Select (bool)] ◄── b Can Scroll Down  Visible/Hidden
```

---

**STEP B — OnScrollIndicatorChanged wiring**

Fires when the scroll position changes. Updates the up/down arrow visibility.

Pins on the event node:
- **b Can Scroll Up** — `bool`
- **b Can Scroll Down** — `bool`

1. GET Scroll Up Arrow Button (Is Variable) → **Set Visibility** ← **b Can Scroll Up** → Visible / Hidden (use a **Branch** or a **Select (Enum)** from the bool)
2. GET Scroll Down Arrow Button (Is Variable) → **Set Visibility** ← **b Can Scroll Down**

```
Event: OnScrollIndicatorChanged (BIE)
  │ b Can Scroll Up (bool)   │ b Can Scroll Down (bool)
  ▼
GET Scroll Up Arrow ──► [Set Visibility] ◄── [Select (bool)] ◄── b Can Scroll Up  Visible/Hidden
GET Scroll Down Arrow ──► [Set Visibility] ◄── [Select (bool)] ◄── b Can Scroll Down  Visible/Hidden
```
> **Why Select (bool)?** `Select` with a bool input is a compact alternative to Branch → two Set Visibility nodes. Input A=Visible (true), B=Hidden (false). One node, same result.

---

### VAOEPreviewWidget
**Blueprint name:** `WBP_AOEPreviewWidget`  
**Content path:** `Content/UI/Combat/WBP_AOEPreviewWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(40)`; shown on AoE skill hover  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│             ┌────────────────────────┐             │
│             │ [P1]  [P2]  [P3]       │             │
│             │ 210   188   245        │             │
│             └────────────────────────┘             │
│                AoE Targets (×3)                    │
│                                                    │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnAoEPreviewShown wiring**

Fires on AoE skill hover. Builds one target icon per enemy in the AoE zone.

Pins on the event node:
- **Targets** — `TArray<FVAOETargetPreview>` (each entry has portrait texture and estimated damage)

1. GET Target Portraits Horizontal Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Targets**
3. From **Loop Body**: **Break** the `FVAOETargetPreview` entry → access `PortraitTexture` and `EstimatedDamageMax`
4. **Create Widget** → Class = `WBP_AoETargetIcon` (Overlay: portrait Image + damage Text Block at bottom)
5. **Set Brush from Texture** on the portrait Image ← `PortraitTexture`
6. **To Text (Int)** ← `EstimatedDamageMax` → **Set Text** on the damage label
7. **Add Child** to Target Portraits Horizontal Box
8. After loop: GET AoE Panel (the top-center container, Is Variable) → **Set Visibility (Visible)**
9. Optional: GET a totals label → **To Text (Int)** ← **Get Total Estimated Damage Max** → **Set Text**

```
Event: OnAoEPreviewShown (BIE)
  │ Targets (TArray<FVAOETargetPreview>)
  ▼
GET Target Portraits Horizontal Box ──► [Clear Children]
[For Each Loop] ◄── Targets
    │ Array Element
    ▼
  [Break FVAOETargetPreview] ──► PortraitTexture, EstimatedDamageMax
  [Create Widget] Class=WBP_AoETargetIcon ──► new icon
  new icon portrait ──► [Set Brush from Texture] ◄── PortraitTexture
  new icon dmg label ──► [Set Text] ◄── [To Text (Int)] ◄── EstimatedDamageMax
  GET Target Portraits Horizontal Box ──► [Add Child] ◄── new icon
GET AoE Panel ──► [Set Visibility (Visible)]
[optional] totals label ──► [Set Text] ◄── [To Text (Int)] ◄── [Get Total Estimated Damage Max (Pure)]
```

---

**STEP B — OnAoEPreviewHidden wiring**

Fires when the player stops hovering the AoE skill. Clears all target icons and hides the panel.

Pins on the event node: none.

1. GET Target Portraits Horizontal Box → **Clear Children**
2. GET AoE Panel → **Set Visibility (Hidden)**

```
Event: OnAoEPreviewHidden (BIE)
  │ (no pins)
  ▼
GET Target Portraits Horizontal Box ──► [Clear Children]
GET AoE Panel ──► [Set Visibility (Hidden)]
```

---

### VSkillPreviewWidget
**Blueprint name:** `WBP_SkillPreviewWidget`  
**Content path:** `Content/UI/Combat/WBP_SkillPreviewWidget`  
**Created by:** WBP_HUD NativeConstruct (hidden) → `AddToPlayerScreen(31)`; shown on skill hover in combat  
**Input mode:** no change (non-interactive display panel)  
**Activation guard:** C++ only fires `OnPreviewRefreshed` when `EVBattleState == AwaitingInput` — the panel never appears outside the player's turn

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                         ┌────────┐ │
│                                         │120–185 │ │
│                                         │WEAK!   │ │
│                                         │────────│ │
│                                         │Breaks 2│ │
│                                         │Shields │ │
│                                         │STAGGER │ │
│                                         │────────│ │
│                                         │Burn 2t │ │
│                                         └────────┘ │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnPreviewRefreshed wiring**

Fires when a skill is hovered during the player's turn. Populates and shows the preview panel.

Pins on the event node:
- **Result** — `FVSkillPreviewResult` struct (break it to access individual fields)

1. GET Damage Range Text Block (Is Variable) → **Set Text** ← call **Get Damage Range Text** (BlueprintPure, no exec pin) — returns formatted "MIN – MAX" or empty FText
2. **Is Valid** check if damage range text is empty (use **Equal (Text)** comparing to a blank FText):
   - **Not empty**: GET Effectiveness Text Block → **Set Text** ← call **Get Element Effectiveness Text** → **Branch** on text being empty:
     - **Not empty**: **Set Visibility** (Effectiveness label, Visible); **Break** the **Result** pin → **Branch** on `bIsWeakness` → True: **Set Color and Opacity** on Effectiveness label → green (R=0.3, G=1, B=0.3, A=1); False: dim gray (R=0.5, G=0.5, B=0.5, A=1)
     - **Empty**: **Set Visibility** (Effectiveness label, Hidden)
3. GET Shield Break Text Block → **Set Text** ← call **Get Break Summary Text** → **Branch** on empty:
   - **Not empty**: **Set Visibility** (Shield Break label, Visible)
   - **Empty**: **Set Visibility** (Shield Break label, Hidden)
4. **Break** the **Result** pin → access `StatusEffect` (enum) → **Branch** on StatusEffect != None:
   - **True**: **Set Visibility** (Status Effect label, Visible) → build text "Applies: [Effect] ([Duration] turns)" → **Set Text**
   - **False**: **Set Visibility** (Status Effect label, Hidden)
5. **Break** the **Result** pin → access `HealEstimate` (int32) → **Branch** on HealEstimate > 0:
   - **True**: **Set Visibility** (Heal label, Visible) → **To Text (Int)** ← HealEstimate → **Append** " HP" → **Append** "+" at front → **Set Text**
   - **False**: **Set Visibility** (Heal label, Hidden)
6. GET Preview Panel container (Is Variable) → **Set Visibility (Visible)**

```
Event: OnPreviewRefreshed (BIE)
  │ Result (FVSkillPreviewResult)
  ▼
[Sequence]
  ├── Then 0: damage range
  │     GET Damage Range Text Block ──► [Set Text] ◄── [Get Damage Range Text (Pure)]
  │
  ├── Then 1: effectiveness label
  │     [Get Element Effectiveness Text (Pure)] ──► eff text
  │     [Branch] ◄── [Equal (Text)] ◄── eff text, ""
  │         False ──► GET Effectiveness Text Block ──► [Set Text] ◄── eff text
  │                   ──► [Set Visibility (Visible)]
  │                   [Break FVSkillPreviewResult] ──► bIsWeakness
  │                   [Branch] ◄── bIsWeakness
  │                       True  ──► [Set Color and Opacity] ◄── R=0.3 G=1 B=0.3 (green)
  │                       False ──► [Set Color and Opacity] ◄── R=0.5 G=0.5 B=0.5 (dim)
  │         True  ──► GET Effectiveness Text Block ──► [Set Visibility (Hidden)]
  │
  ├── Then 2: shield break
  │     [Get Break Summary Text (Pure)] ──► break text
  │     [Branch] ◄── [Equal (Text)] ◄── break text, ""
  │         False ──► GET Shield Break Text Block ──► [Set Text] ◄── break text
  │                   ──► [Set Visibility (Visible)]
  │         True  ──► GET Shield Break Text Block ──► [Set Visibility (Hidden)]
  │
  ├── Then 3: status effect
  │     [Break FVSkillPreviewResult] ──► StatusEffect
  │     [Branch] ◄── [Not Equal (Enum)] ◄── StatusEffect, EVStatusEffect::None
  │         True  ──► GET Status Effect Text Block ──► [Set Visibility (Visible)]
  │                   ──► [Set Text] ◄── [Append] "Applies: " + StatusEffect name + " (" + Duration + " turns)"
  │         False ──► GET Status Effect Text Block ──► [Set Visibility (Hidden)]
  │
  ├── Then 4: heal estimate
  │     [Break FVSkillPreviewResult] ──► HealEstimate
  │     [Branch] ◄── [Greater (Int)] ◄── HealEstimate, 0
  │         True  ──► GET Heal Text Block ──► [Set Visibility (Visible)]
  │                   ──► [Set Text] ◄── [Append] "+" + [To Text (Int)] ◄── HealEstimate + " HP"
  │         False ──► GET Heal Text Block ──► [Set Visibility (Hidden)]
  │
  └── Then 5: show panel
        GET Preview Panel ──► [Set Visibility (Visible)]
```
> **Why Sequence?** Each of the 5 display concerns is independent. Sequence lets you wire them in parallel from one event node without chaining Branch outputs into unrelated logic.

---

**STEP B — OnPreviewHidden wiring**

Fires when the skill hover ends. Hides the preview panel.

Pins on the event node: none.

1. GET Preview Panel container (Is Variable) → **Set Visibility (Hidden)**

```
Event: OnPreviewHidden (BIE)
  │ (no pins)
  ▼
GET Preview Panel ──► [Set Visibility (Hidden)]
```

---

### VHotbarWidget
**Blueprint name:** `WBP_HotbarWidget`  
**Content path:** `Content/UI/HUD/WBP_HotbarWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(30)`  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│                                                    │
│            ┌──┬──┬──┬──┬──┬──┐                    │
│            │[I]│[I]│[I]│  │  │  │                 │
│            │x3 │x1 │x2 │  │  │  │                 │
│            └──┴──┴──┴──┴──┴──┘                    │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnSlotUpdated wiring**

Fires when a hotbar slot's item changes. Updates the icon and quantity display for that slot.

Pins on the event node:
- **Slot Index** — `int32` (0–5)
- **Item ID** — `FName`
- **Item Count** — `int32`

1. GET the `WBP_HotbarSlot` widget at **Slot Index** (store all 6 slot widgets in a TArray variable populated in NativeConstruct)
2. **Is Valid** check on the slot widget
3. Look up the item's icon texture from VDataRegistry: **Get Game Instance** → **Get Subsystem (UVDataRegistry)** → **Get Item** (pass **Item ID**) → access the item's `IconTexture` field
4. **Is Valid** check on the item data
5. GET the slot's Item Icon Image (Is Variable inside WBP_HotbarSlot) → **Set Brush from Texture** ← `IconTexture`
6. **Branch** on **Item Count** > 1 (or > 0 and item is stackable):
   - **True**: GET Quantity Text Block (Is Variable inside WBP_HotbarSlot) → **Set Visibility (Visible)** → **To Text (Int)** ← **Item Count** → **Set Text**
   - **False**: GET Quantity Text Block → **Set Visibility (Hidden)**

```
Event: OnSlotUpdated (BIE)
  │ Slot Index (int32)   │ Item ID (FName)   │ Item Count (int32)
  ▼
GET Hotbar Slot Widgets Array ──► [Get (Slot Index)] ──► slot widget
[Is Valid] ◄── slot widget
    Is Valid ──►
        [Get Game Instance] → [Get Subsystem UVDataRegistry]
        ──► [Get Item (Callable)] ◄── Item ID ──► item data
        [Is Valid] ◄── item data
            Is Valid ──►
                item data ──► [Get Icon Texture (Pure)] ──► icon texture
                slot widget icon image ──► [Set Brush from Texture] ◄── icon texture
        [Branch] ◄── [Greater (Int)] ◄── Item Count, 0
            True  ──► slot widget qty label ──► [Set Text] ◄── [To Text (Int)] ◄── Item Count
                      ──► [Set Visibility (Visible)]
            False ──► slot widget qty label ──► [Set Visibility (Hidden)]
```

---

**STEP B — OnSlotItemUsed wiring**

Fires when an item is used from the hotbar. Flashes the slot and updates the quantity.

Pins on the event node:
- **Slot Index** — `int32`
- **Item ID** — `FName`
- **Remaining Count** — `int32`

1. GET the `WBP_HotbarSlot` at **Slot Index**
2. **Play Animation with Finished event → `Anim_SlotFlash`** on the slot widget (or call a custom function on WBP_HotbarSlot to play the flash animation internally)
   - Create `Anim_SlotFlash` inside WBP_HotbarSlot: Item Icon Image → Render Opacity: 1 → 0.4 → 1, over 0.15 s
3. From **On Finished**: GET Quantity Text Block inside the slot → **To Text (Int)** ← **Remaining Count** → **Set Text**; **Branch** on **Remaining Count** == 0 → True: **Set Visibility (Hidden)**

```
Event: OnSlotItemUsed (BIE)
  │ Slot Index (int32)   │ Item ID (FName)   │ Remaining Count (int32)
  ▼
GET Hotbar Slot Widgets Array ──► [Get (Slot Index)] ──► slot widget
slot widget ──► [Play Animation with Finished event] ◄── Anim_SlotFlash
    │ On Finished
    ▼
slot widget qty label ──► [Set Text] ◄── [To Text (Int)] ◄── Remaining Count
[Branch] ◄── [Equal (Int)] ◄── Remaining Count, 0
    True ──► slot widget qty label ──► [Set Visibility (Hidden)]
```

---

**STEP C — OnHotbarShown wiring**

Fires when the hotbar fades in (e.g. entering combat or during exploration setup).

Pins on the event node: none.

1. **Play Animation** → `In Animation` ← **`Anim_HotbarFadeIn`**
   - Create `Anim_HotbarFadeIn`: Hotbar Row → Render Opacity 0→1 over 0.2 s

```
Event: OnHotbarShown (BIE)
  ▼
[Play Animation] ◄── Anim_HotbarFadeIn
```

---

**STEP D — OnHotbarHidden wiring**

Fires when the hotbar fades out.

Pins on the event node: none.

1. **Play Animation** → `In Animation` ← **`Anim_HotbarFadeOut`**
   - Create `Anim_HotbarFadeOut`: Hotbar Row → Render Opacity 1→0 over 0.2 s

```
Event: OnHotbarHidden (BIE)
  ▼
[Play Animation] ◄── Anim_HotbarFadeOut
```

---

**STEP E — OnOpenAssignMenu wiring**

Fires when the player long-presses or requests the assign menu for a slot. Opens the assign widget.

Pins on the event node:
- **Slot Index** — `int32`
- **Inventory Items** — `TArray<FVItemEntry>`

1. **Create Widget** → Class = `WBP_HotbarAssignWidget` → `Owning Player` = **Get Player Controller**
2. Before adding to viewport: call a custom function on the new widget to pass **Slot Index** and **Inventory Items**
3. GET the assign widget → **Add to Viewport(31)**
4. **Set Input Mode UI Only** → **Set Show Mouse Cursor** true

```
Event: OnOpenAssignMenu (BIE)
  │ Slot Index (int32)   │ Inventory Items (TArray<FVItemEntry>)
  ▼
[Create Widget] Class=WBP_HotbarAssignWidget ──► assign widget
assign widget ──► [Init Assign Menu] ◄── Slot Index
                                     ◄── Inventory Items
assign widget ──► [Add to Viewport] ◄── 31
[Set Input Mode UI Only]
[Set Show Mouse Cursor] ◄── true
```

---

### VControlLayoutWidget
**Blueprint name:** `WBP_ControlLayoutWidget`  
**Content path:** `Content/UI/Settings/WBP_ControlLayoutWidget`  
**Created by:** VPlayerController on controls-reference input → `AddToViewport(65)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  [ KEYBOARD/MOUSE ]  [ GAMEPAD ]             │  │
│  │  ─────────────────────────────────────────   │  │
│  │  [A]  Confirm / Interact                     │  │
│  │  [B]  Cancel / Back                          │  │
│  │  [X]  Quick Action                           │  │
│  │  [Y]  Skills Menu                            │  │
│  │  [LB] Cycle Party Left                       │  │
│  │  [RB] Cycle Party Right                      │  │
│  │  ─────────────────────────────────────────   │  │
│  │                                   [ CLOSE ]  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnControlsReady wiring**

Fires when the controls data is ready. Builds the reference table with correct button icons.

Pins on the event node:
- **Entries** — `TArray<FVControlEntry>` (each entry has an action name and a button prompt data reference)
- **Device Type** — `EVInputDeviceType` enum (Keyboard, Gamepad)

1. GET Control Table Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Entries**
3. From **Loop Body**: **Create Widget** → Class = `WBP_ControlRow` (Horizontal Box: WBP_ButtonPromptWidget + Action Name Text Block)
4. Call an init function on the row widget: pass the entry's action name and button prompt data
5. The `WBP_ButtonPromptWidget` inside the row reads the device type automatically from VButtonPromptLibrary — pass **Device Type** through the init function so the prompt shows the correct icon
6. **Add Child** to Control Table Scroll Box

```
Event: OnControlsReady (BIE)
  │ Entries (TArray<FVControlEntry>)   │ Device Type (EVInputDeviceType)
  ▼
GET Control Table Scroll Box ──► [Clear Children]
[For Each Loop] ◄── Entries
    │ Array Element
    ▼
  [Create Widget] Class=WBP_ControlRow ──► new row
  new row ──► [Init Row] ◄── Array Element.ActionName
                         ◄── Array Element.ButtonPromptData
                         ◄── Device Type
  GET Control Table Scroll Box ──► [Add Child] ◄── new row
```

---

**STEP B — OnDeviceChanged wiring**

Fires when the player switches the device tab (Keyboard vs Gamepad). Rebuilds with new icons.

Pins on the event node:
- **Entries** — `TArray<FVControlEntry>` (same entries, different device)
- **Device Type** — `EVInputDeviceType`

1. GET Control Table Scroll Box → **Clear Children**
2. Same rebuild loop as STEP A (identical logic, different device type passed to the row widgets)

```
Event: OnDeviceChanged (BIE)
  │ Entries (TArray<FVControlEntry>)   │ Device Type (EVInputDeviceType)
  ▼
GET Control Table Scroll Box ──► [Clear Children]
[same For Each loop as STEP A — pass Device Type to each Init Row call]
```

---

**STEP C — OnControlsClosed wiring**

Fires when the player presses Close. Returns to the settings screen.

Pins on the event node: none.

1. **Remove From Parent**
   - Settings screen is still present underneath. No input mode change needed if settings handles that.

```
Event: OnControlsClosed (BIE)
  ▼
[Remove From Parent]
```

---

### VUnveiledRankWidget
**Blueprint name:** `WBP_UnveiledRankWidget`  
**Content path:** `Content/UI/Quests/WBP_UnveiledRankWidget`  
**Created by:** VPlayerController (pause menu — Unveiled tab) → `AddToViewport(75)`  
**Input mode:** UI Only, show cursor

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │                 [★ Badge ★]                  │  │
│  │              UNVEILED AGENT                  │  │
│  │  ─────────────────────────────────────────   │  │
│  │  Marks: ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░   │  │
│  │  14 marks — next rank at 20                  │  │
│  │                                              │  │
│  │                                   [ CLOSE ]  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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
| `OnProgressUpdated(Progress)` | Use **Event Tick** count-up pattern (0.4 s duration). On BIE: SET CountStart=OldMarks, CountTarget=CurrentMarks, CountElapsed=0, bCounting=true. On Tick: Lerp(CountStart, CountTarget, Alpha) → Round to Int → Set Text on marks label; also Set Percent on progress bar (Lerp result / NextThreshold). |
| `OnRankUp(Progress, DisplayData)` | **Set Brush from Texture** on Rank Badge Image (DisplayData → BadgeTexture); **Set Text** on Rank Name (DisplayData → RankName); **Play Sound 2D** (DisplayData → FanfareSound); **Play Animation → `Anim_RankUpFlash`** (create: Rank Badge Scale 1→1.3→1, 0.4 s + Render Opacity 0→1→1, same duration) |

**STEP A — OnRankDataReady wiring**

Fires when the widget opens with current rank data. Shows the rank badge, name, and progress bar.

Pins on the event node:
- **Progress** — `FVUnveiledRankProgress` struct (CurrentMarks, NextThreshold, etc.)
- **Display Data** — `UVUnveiledRankDisplayData*`

1. **Is Valid** check on **Display Data**
2. Call getters on **Display Data**: `GetBadgeTexture()`, `GetRankName()`
3. GET Rank Badge Art Image (Is Variable) → **Set Brush from Texture** ← badge texture
4. GET Rank Name Text Block (Is Variable) → **Set Text** ← rank name
5. **Break** the **Progress** pin → access `CurrentMarks` and `NextThreshold`
6. GET Marks to Next Progress Bar (Is Variable) → **Set Percent** ← **Divide (Float)** (A = CurrentMarks (cast to float), B = NextThreshold (cast to float))
7. Build marks label text: **To Text (Int)** ← CurrentMarks → **Append** " marks — next at " → **Append** **To Text (Int)** ← NextThreshold → GET marks text label → **Set Text**

```
Event: OnRankDataReady (BIE)
  │ Progress (FVUnveiledRankProgress)   │ Display Data (UVUnveiledRankDisplayData*)
  ▼
[Is Valid] ◄── Display Data
    Is Valid ──►
        Display Data ──► [Get Badge Texture (Pure)] ──► badge tex
        Display Data ──► [Get Rank Name (Pure)] ──► rank name
        GET Rank Badge Art Image ──► [Set Brush from Texture] ◄── badge tex
        GET Rank Name Text Block ──► [Set Text] ◄── rank name
[Break FVUnveiledRankProgress] ──► CurrentMarks, NextThreshold
[Divide (Float)] ◄── [Cast to Float] ◄── CurrentMarks
                 ◄── [Cast to Float] ◄── NextThreshold  ──► norm
GET Progress Bar ──► [Set Percent] ◄── norm
[Append] [To Text (Int)] ◄── CurrentMarks + " marks — next at " + [To Text (Int)] ◄── NextThreshold
──► GET Marks Label ──► [Set Text]
```

---

**STEP B — OnProgressUpdated wiring**

Fires when marks are added. Smoothly counts up the marks label and progress bar.

Pins on the event node:
- **Progress** — `FVUnveiledRankProgress`

**Variables to add (My Blueprint):** `CountStart` (float), `CountTarget` (float), `CountElapsed` (float), `CountDuration` (float, default `0.4`), `bCounting` (bool), `CachedNextThreshold` (int32).

1. **Break** the **Progress** pin → access `CurrentMarks` and `NextThreshold`
2. SET `CountStart` ← GET OldMarks (a class float variable, updated at end of each animation)
3. SET `CountTarget` ← Cast to Float ← `CurrentMarks`
4. SET `CountElapsed` ← 0.0
5. SET `CachedNextThreshold` ← `NextThreshold`
6. SET `bCounting` ← true

**Event Tick** (add Event Tick node to Event Graph):
```
Branch: GET bCounting
  True →
    SET CountElapsed ← CountElapsed + Delta Seconds
    Alpha ← Clamp(CountElapsed / CountDuration, 0.0, 1.0)
    Displayed ← Lerp(CountStart, CountTarget, Alpha)
    Round to Int → To Text (Int) → GET Marks Label → Set Text
    Divide(Displayed, CachedNextThreshold as float) → GET Progress Bar → Set Percent
    Branch: Alpha >= 1.0
      True → SET bCounting ← false
             SET OldMarks ← CountTarget
```

```
Event: OnProgressUpdated (BIE)
  │ Progress (FVUnveiledRankProgress)
  ▼
[Break FVUnveiledRankProgress] ──► CurrentMarks, NextThreshold
SET CountStart ◄── GET OldMarks
SET CountTarget ◄── [Cast to Float] ◄── CurrentMarks
SET CountElapsed ◄── 0.0
SET CachedNextThreshold ◄── NextThreshold
SET bCounting ◄── true

Event Tick (runs every frame while bCounting):
Alpha = Clamp(CountElapsed / CountDuration, 0, 1)
Displayed = Lerp(CountStart, CountTarget, Alpha)
  ──► [Round to Int] ──► [To Text (Int)] ──► GET Marks Label ──► [Set Text]
  ──► [Divide (float)] ◄── CachedNextThreshold ──► GET Progress Bar ──► [Set Percent]
Alpha >= 1.0 → SET bCounting false; SET OldMarks = CountTarget
```

---

**STEP C — OnRankUp wiring**

Fires when the player's rank increases. Updates badge, name, plays fanfare and flash animation.

Pins on the event node:
- **Progress** — `FVUnveiledRankProgress`
- **Display Data** — `UVUnveiledRankDisplayData*`

1. **Is Valid** check on **Display Data**
2. GET Rank Badge Art Image → **Set Brush from Texture** ← `GetBadgeTexture()` on Display Data
3. GET Rank Name Text Block → **Set Text** ← `GetRankName()` on Display Data
4. **Play Sound 2D** ← `GetFanfareSound()` on Display Data (returns `USoundBase*`)
5. **Play Animation → `Anim_RankUpFlash`**
   - Create `Anim_RankUpFlash`: Rank Badge Art Image → Render Scale X and Y: 1→1.3→1 over 0.4 s; simultaneously Render Opacity: 0→1→1 (fade in and hold)

```
Event: OnRankUp (BIE)
  │ Progress (FVUnveiledRankProgress)   │ Display Data (UVUnveiledRankDisplayData*)
  ▼
[Is Valid] ◄── Display Data
    Is Valid ──►
        Display Data ──► [Get Badge Texture (Pure)] ──► GET Rank Badge Art Image ──► [Set Brush from Texture]
        Display Data ──► [Get Rank Name (Pure)] ──► GET Rank Name Text Block ──► [Set Text]
        Display Data ──► [Get Fanfare Sound (Pure)] ──► [Play Sound 2D]
        [Play Animation] ◄── Anim_RankUpFlash
```

---

### VCurrencyWidget
**Blueprint name:** `WBP_CurrencyWidget`  
**Content path:** `Content/UI/Economy/WBP_CurrencyWidget`  
**Created by:** WBP_HUD NativeConstruct → `AddToPlayerScreen(12)`  
**Input mode:** no change

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌───────────────┐                                 │
│  │ [G] 2,400 g   │                                 │
│  │ [★] 14 marks  │                                 │
│  └───────────────┘                                 │
│                                                    │
└────────────────────────────────────────────────────┘
```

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
| `OnGoldDisplayUpdated(NewAmount, Delta)` | Use **Event Tick** count-up (0.4 s). SET GoldStart=OldGold, GoldTarget=NewAmount, GoldElapsed=0, bGoldCounting=true. On Tick: Lerp→Round→Set Text on Gold Amount. Optionally flash Delta (green "+N" / red "−N") in a separate label with a Delay 1.0 s hide. |
| `OnUnveiledMarksDisplayUpdated(NewAmount, Delta)` | Same Event Tick pattern (0.3 s duration). Variables: MarksStart, MarksTarget, MarksElapsed, bMarksCounting. |
| `OnCurrencyVisibilityChanged(bool)` | Show/hide widget |

**STEP A — OnGoldDisplayUpdated wiring**

Fires when gold changes. Smoothly counts the gold label from the old amount to the new amount.

Pins on the event node:
- **New Amount** — `int32`
- **Delta** — `int32` (positive = gained, negative = spent)

**Variables to add (My Blueprint):** `GoldStart` (float), `GoldTarget` (float), `GoldElapsed` (float), `GoldDuration` (float, default `0.4`), `bGoldCounting` (bool), `OldGold` (float).

1. SET `GoldStart` ← GET `OldGold` (class variable, 0.0 on first run)
2. SET `GoldTarget` ← Cast to Float ← **New Amount**
3. SET `GoldElapsed` ← 0.0; SET `bGoldCounting` ← true
4. Optional delta flash: **Branch** on **Delta** != 0 → True: GET delta flash Text Block → build "+N" / "−N" text → set green/red tint → **Set Visibility (Visible)** → **Delay** 1.0 → **Set Visibility (Hidden)**

**Event Tick** (add Event Tick node to Event Graph):
```
Branch: GET bGoldCounting
  True →
    SET GoldElapsed ← GoldElapsed + DeltaSeconds
    Alpha ← Clamp(GoldElapsed / GoldDuration, 0.0, 1.0)
    Displayed ← Lerp(GoldStart, GoldTarget, Alpha)
    Round to Int → To Text (Int) → GET Gold Amount Text Block → Set Text
    Branch: Alpha >= 1.0 → True: SET bGoldCounting false; SET OldGold ← GoldTarget
```

```
Event: OnGoldDisplayUpdated (BIE)
  │ New Amount (int32)   │ Delta (int32)
  ▼
SET GoldStart ◄── GET OldGold
SET GoldTarget ◄── [Cast to Float] ◄── New Amount
SET GoldElapsed ◄── 0.0
SET bGoldCounting ◄── true
[Branch] ◄── [Not Equal (Int)] ◄── Delta, 0
    True ──► GET Delta Flash Text Block ──► [Set Text] ◄── [format +N or −N]
             ──► [Set Color] ◄── [Branch] Delta>0 → green / red
             ──► [Set Visibility (Visible)]
             [Delay] ◄── 1.0
             ──► GET Delta Flash Text Block ──► [Set Visibility (Hidden)]

Event Tick (runs every frame while bGoldCounting):
Alpha = Clamp(GoldElapsed / GoldDuration, 0, 1)
Lerp(GoldStart, GoldTarget, Alpha) → Round to Int → To Text (Int) → Gold Amount Text Block → Set Text
Alpha >= 1.0 → SET bGoldCounting false; SET OldGold = GoldTarget
```

---

**STEP B — OnUnveiledMarksDisplayUpdated wiring**

Fires when Unveiled Marks change. Same Event Tick count-up pattern as gold, using separate variables.

Pins on the event node:
- **New Amount** — `int32`
- **Delta** — `int32`

**Variables to add:** `MarksStart` (float), `MarksTarget` (float), `MarksElapsed` (float), `MarksDuration` (float, default `0.3`), `bMarksCounting` (bool), `OldMarks` (float).

1. SET `MarksStart` ← GET `OldMarks`; SET `MarksTarget` ← Cast to Float ← **New Amount**
2. SET `MarksElapsed` ← 0.0; SET `bMarksCounting` ← true

**Event Tick** (same Event Tick node shared with gold count — gate each with its own bool):
```
Branch: GET bMarksCounting
  True →
    SET MarksElapsed ← MarksElapsed + DeltaSeconds
    Alpha ← Clamp(MarksElapsed / MarksDuration, 0.0, 1.0)
    Lerp(MarksStart, MarksTarget, Alpha) → Round to Int → To Text → Mark Amount Text Block → Set Text
    Alpha >= 1.0 → SET bMarksCounting false; SET OldMarks = MarksTarget
```

```
Event: OnUnveiledMarksDisplayUpdated (BIE)
  │ New Amount (int32)   │ Delta (int32)
  ▼
SET MarksStart ◄── GET OldMarks
SET MarksTarget ◄── [Cast to Float] ◄── New Amount
SET MarksElapsed ◄── 0.0
SET bMarksCounting ◄── true

Event Tick (gate: bMarksCounting):
Alpha = Clamp(MarksElapsed / MarksDuration, 0, 1)
Lerp(MarksStart, MarksTarget, Alpha) → Round to Int → To Text → Mark Amount Text Block → Set Text
Alpha >= 1.0 → SET bMarksCounting false; SET OldMarks = MarksTarget
```

---

**STEP C — OnCurrencyVisibilityChanged wiring**

Fires when the currency display should be shown or hidden (e.g. during cutscenes).

Pins on the event node:
- **b Visible** — `bool`

1. **Branch** on **b Visible**:
   - **True**: GET Currency Panel (root Vertical Box or Canvas root, Is Variable) → **Set Visibility (Visible)**
   - **False**: **Set Visibility (Hidden)**

```
Event: OnCurrencyVisibilityChanged (BIE)
  │ b Visible (bool)
  ▼
GET Currency Panel ──► [Set Visibility] ◄── [Select (bool)] ◄── b Visible  Visible/Hidden
```

---

### VLootComparisonWidget
**Blueprint name:** `WBP_LootComparisonWidget`  
**Content path:** `Content/UI/Inventory/WBP_LootComparisonWidget`  
**Created by:** WBP_InventoryWidget on hover (0.3 s delay) → `AddToViewport(52)`  
**Input mode:** no change (mouse-follow, non-interactive)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                      ┌──────────────────────────┐  │
│                      │ IronBlade  SteelBlade    │  │
│                      │ ────────────────────────  │  │
│                      │ ATK   48       62  ▲ +14 │  │
│                      │ DEF    6        4  ▼  -2 │  │
│                      │ SPD   12       12     =  │  │
│                      │ MAG    0        0     =  │  │
│                      └──────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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
| `OnComparisonReady(Rows, EquippedName, NewItemName)` | Show comparison table with ▲/▼ indicators; show both item names at top; **Play Animation → `Anim_ComparisonFadeIn`** (Tooltip Render Opacity 0→1, 0.15 s) |
| `OnComparisonHidden()` | Fade out and `RemoveFromParent` |

**STEP A — OnComparisonReady wiring**

Fires when comparison data is ready (after the 0.3 s hover delay). Shows the stat delta table.

Pins on the event node:
- **Rows** — `TArray<FVStatComparisonRow>` (each row: stat name, equipped value, new item value, delta)
- **Equipped Name** — `FText`
- **New Item Name** — `FText`

1. GET Equipped Name Text Block in the header row (Is Variable) → **Set Text** ← **Equipped Name**
2. GET New Item Name Text Block in the header row (Is Variable) → **Set Text** ← **New Item Name**
3. GET the stat rows Vertical Box (Is Variable) → **Clear Children**
4. **For Each Loop** over **Rows**
5. From **Loop Body**: **Break** the row struct → access `StatName`, `EquippedValue`, `Delta`
6. **Create Widget** → Class = `WBP_StatComparisonRow` (Horizontal Box: stat name, equipped value, delta with ▲/▼)
7. Call an init function on the row widget passing the three values
8. **Set Color and Opacity** on the delta Text Block inside the row:
   - **Branch** on Delta > 0 → True: green; Branch on Delta < 0 → True: red; otherwise: white
9. **Add Child** to stat rows Vertical Box
10. GET the Comparison Tooltip panel (Is Variable) → **Set Visibility (Visible)** → **Play Animation → `Anim_ComparisonFadeIn`** (Comparison Tooltip Render Opacity 0→1, 0.15 s)

> **Note:** Update the Canvas Slot position in a Tick event or an OnMouseMove binding to follow the cursor. Use **Get Mouse Position** on **Get Player Controller** → **Make Vector2D** → offset by (+20, −120) to place the panel above-right of the cursor. Clamp to screen bounds.
> **Designer setup:** Set the **Comparison Tooltip Panel** Render Opacity = 0 and Visibility = Collapsed in the Designer; `OnComparisonReady` sets it to Visible then fades it in.

```
Event: OnComparisonReady (BIE)
  │ Rows (TArray<FVStatComparisonRow>)   │ Equipped Name (FText)   │ New Item Name (FText)
  ▼
GET Equipped Name Text Block ──► [Set Text] ◄── Equipped Name
GET New Item Name Text Block ──► [Set Text] ◄── New Item Name
GET Stat Rows Vertical Box ──► [Clear Children]
[For Each Loop] ◄── Rows
    │ Array Element
    ▼
  [Break FVStatComparisonRow] ──► StatName, EquippedValue, Delta
  [Create Widget] Class=WBP_StatComparisonRow ──► new row
  new row ──► [Init Row] ◄── StatName, EquippedValue, Delta
  new row delta label ──► [Set Color and Opacity] ◄──
      [Select] ◄── [Greater (Int)] ◄── Delta, 0 → green / [Less (Int)] ◄── Delta, 0 → red / white
  GET Stat Rows Vertical Box ──► [Add Child] ◄── new row
GET Comparison Tooltip Panel ──► [Set Visibility (Visible)]
                          └──► [Play Animation] ◄── Anim_ComparisonFadeIn  (Tooltip Render Opacity 0→1, 0.15 s)
```

---

**STEP B — OnComparisonHidden wiring**

Fires when the hover timer lapses or the item is deselected. Fades and removes the tooltip.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_ComparisonFadeOut`**
   - Create `Anim_ComparisonFadeOut`: Comparison Tooltip panel → Render Opacity 1→0 over 0.15 s
2. **On Finished** → **Remove From Parent**

```
Event: OnComparisonHidden (BIE)
  ▼
[Play Animation with Finished event] ◄── Anim_ComparisonFadeOut
    │ On Finished
    ▼
[Remove From Parent]
```

---

### VGuildQuestTimerWidget
**Blueprint name:** `WBP_GuildQuestTimerWidget`  
**Content path:** `Content/UI/Quests/WBP_GuildQuestTimerWidget`  
**Placement:** Child widget **inside WBP_QuestJournalEntryWidget** — NOT added to the viewport.  
Set Visibility to Hidden on non-guild or no-expiry entries.

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  (Inside journal entry row — right-aligned)        │
│  ┌──────────────────────────────────────────────┐  │
│  │ ★ Retrieve the Crate         [⏱ 2h 14m]     │  │
│  └──────────────────────────────────────────────┘  │
│  (timer turns orange below warn threshold)         │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnTimerTick wiring**

Fires each time the 360-second check interval passes. Updates the countdown text.

Pins on the event node:
- **Hours** — `int32`
- **Minutes** — `int32`
- **Normalized Remaining** — `float` (0–1, where 1 = full time remaining)

1. Build countdown text: **To Text (Int)** ← **Hours** → **Append** "h " → **Append** **To Text (Int)** ← **Minutes** → **Append** "m"
2. GET countdown Text Block (Is Variable) → **Set Text** ← assembled text

> **Note:** No progress bar exists in the layout spec for this widget (it is a compact 80×20 row element). Skip progress bar steps — the text is sufficient.

```
Event: OnTimerTick (BIE)
  │ Hours (int32)   │ Minutes (int32)   │ Normalized Remaining (float)
  ▼
[Append] [To Text (Int)] ◄── Hours + "h " + [To Text (Int)] ◄── Minutes + "m"
──► GET Countdown Text Block ──► [Set Text]
```

---

**STEP B — OnWarningThresholdCrossed wiring**

Fires when remaining time drops below the warning threshold. Switches the timer text to an alert color.

Pins on the event node:
- **Remaining Seconds** — `float`

1. GET countdown Text Block → **Set Color and Opacity**:
   - **Branch** on **Remaining Seconds** < `GuildQuestTimerCriticalSeconds` (use a literal float = 300 for 5 minutes, or the constant from VGameConstants) → True: red (R=1, G=0.2, B=0.2, A=1); False: orange (R=1, G=0.6, B=0.1, A=1)

```
Event: OnWarningThresholdCrossed (BIE)
  │ Remaining Seconds (float)
  ▼
[Branch] ◄── [Less (Float)] ◄── Remaining Seconds, 300.0
    True  ──► GET Countdown Text Block ──► [Set Color and Opacity] ◄── R=1 G=0.2 B=0.2 (red)
    False ──► GET Countdown Text Block ──► [Set Color and Opacity] ◄── R=1 G=0.6 B=0.1 (orange)
```

---

**STEP C — OnQuestExpired wiring**

Fires when a guild quest expires. Shows an EXPIRED label and disables interaction.

Pins on the event node:
- **Quest ID** — `FName`

1. GET countdown Text Block → **Set Text** ← `"EXPIRED"` (Make Literal Text)
2. **Set Color and Opacity** on the Text Block → dark red (R=0.6, G=0.1, B=0.1, A=1)
3. GET the clock icon Image (Is Variable) → **Set Color and Opacity** → dim gray (R=0.4, G=0.4, B=0.4, A=1)

```
Event: OnQuestExpired (BIE)
  │ Quest ID (FName)
  ▼
GET Countdown Text Block ──► [Set Text] ◄── "EXPIRED"
GET Countdown Text Block ──► [Set Color and Opacity] ◄── R=0.6 G=0.1 B=0.1 (dark red)
GET Clock Icon Image ──► [Set Color and Opacity] ◄── R=0.4 G=0.4 B=0.4 (dim gray)
```

---

### VLevelUpWidget
**Blueprint name:** `WBP_LevelUpWidget`  
**Content path:** `Content/UI/Progression/WBP_LevelUpWidget`  
**Created by:** VExperienceManager OnLevelUp (via BIE on WBP_HUD) → `AddToViewport(40)`  
**Input mode:** UI Only briefly; restore Game Only on dismiss

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░  ┌──────────────────────────────┐  ░░░░░░░░ │
│ ░░░░░░  │      L E V E L  U P         │  ░░░░░░░░ │
│ ░░░░░░  │         Level 12            │  ░░░░░░░░ │
│ ░░░░░░  │  ──────────────────────     │  ░░░░░░░░ │
│ ░░░░░░  │  ATK           +3           │  ░░░░░░░░ │
│ ░░░░░░  │  MaxHP         +18          │  ░░░░░░░░ │
│ ░░░░░░  │  New Skill: Parry Thrust    │  ░░░░░░░░ │
│ ░░░░░░  │         [ CONTINUE ]        │  ░░░░░░░░ │
│ ░░░░░░  └──────────────────────────────┘  ░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**STEP A — OnLevelUpDataReady wiring**

Fires immediately after C++ calls `InitializeForResult`. Populates the level-up panel and plays the reveal animation.

Pins on the event node:
- **Result** — `FVLevelUpResult` struct

1. **Break** the **Result** pin → access `NewLevel`, `StatDeltas` (TArray), `UnlockedSkillNames` (TArray of FText)
2. GET the "Level [N]" Text Block (Is Variable) → **To Text (Int)** ← `NewLevel` → **Append** "Level " at front → **Set Text** (or format as "Level N" using a format string)
3. GET Stat Delta Scroll Box (Is Variable) → **Clear Children**
4. **For Each Loop** over `StatDeltas` (each entry: stat name FText + delta int32 or FText):
   - **Create Widget** → Class = `WBP_StatDeltaRow` or inline → **Set Text** on stat name + "+N" delta → **Set Color and Opacity** on delta → green (R=0.3, G=1, B=0.3, A=1) → **Add Child**
5. **Branch** on `UnlockedSkillNames.Num() > 0`:
   - **True**: GET New Skill Text Block (Is Variable) → **Set Visibility (Visible)** → **Set Text** ← `UnlockedSkillNames[0]` (use **Get** with index 0 from the array)
   - **False**: GET New Skill Text Block → **Set Visibility (Hidden)**
6. **Play Animation with Finished event → `Anim_LevelUpReveal`**
   - Create `Anim_LevelUpReveal`: Level-Up Panel → Render Opacity 0→1 over 0.3 s; simultaneously Render Scale X and Y: 0.9→1.0

> **Note:** Wire the CONTINUE button OnClicked to `OnContinuePressed()` (BlueprintCallable). `OnContinuePressed()` fires `OnDismissRequested` internally via C++ — do NOT call Remove From Parent directly from the button.

```
Event: OnLevelUpDataReady (BIE)
  │ Result (FVLevelUpResult)
  ▼
[Break FVLevelUpResult]
  │ NewLevel (int32)──────────────────────────────────────────────────────────►[To Text (Int)]──►[Format "Level {0}"]──►GET Txt_Level──►[Set Text]
  │ StatDeltas (TArray)──►[For Each Loop]
  │                            │ Loop Body — Array Element
  │                            ▼
  │                        [Create Widget] Class=WBP_StatDeltaRow ──► new row
  │                        new row ──►[Set Stat Name Text] ◄── Array Element.StatName
  │                        new row ──►[Set Delta Text]     ◄── Array Element.DeltaValue
  │                        new row ──►[Set Color and Opacity] ◄── R=0.3 G=1.0 B=0.3 A=1.0
  │                        GET Scroll_StatDeltas ──►[Add Child] ◄── new row
  │
  │ UnlockedSkillNames (TArray)──►[Array Length]──►[Greater > 0]
  │                                                      │
  │                                               [Branch]
  │                                                  │ True  ──►GET Txt_NewSkill──►[Set Visibility (Visible)]
  │                                                  │           GET Txt_NewSkill──►[Set Text] ◄──[Get (0)] ◄── UnlockedSkillNames
  │                                                  │ False ──►GET Txt_NewSkill──►[Set Visibility (Hidden)]
  ▼
[Sequence]
  │ Then 0 ──►GET Scroll_StatDeltas──►[Clear Children]   ← run BEFORE the For Each above
  │ Then 1 ──►(For Each loop body above)
  │ Then 2 ──►(Branch on UnlockedSkillNames above)
  │ Then 3 ──►[Play Animation with Finished event] ◄── Anim_LevelUpReveal
```

> **Why Sequence:** Clear Children must run before the loop adds new rows, and the skill visibility branch is independent of the loop — Sequence keeps all three concerns ordered and clean without chaining branches.

---

**STEP B — OnDismissRequested wiring**

Fires when C++ confirms the level-up is dismissed. Plays the dismiss animation and removes the widget.

Pins on the event node: none.

1. **Play Animation with Finished event → `Anim_LevelUpDismiss`**
   - Create `Anim_LevelUpDismiss`: Level-Up Panel → Render Opacity 1→0 over 0.2 s
2. **On Finished** exec → **Remove From Parent** → **Set Input Mode Game Only** → **Set Show Mouse Cursor** false

```
Event: OnDismissRequested (BIE)
  ▼
[Play Animation with Finished event] ◄── Anim_LevelUpDismiss
  │ On Finished
  ▼
[Remove From Parent] ──►[Set Input Mode Game Only] ──►[Set Show Mouse Cursor] ◄── false
```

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

<!-- Total asset count is maintained in the "Updated Summary" section near Part 8. See Part 19 for ZOrder reference. -->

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

## Part 18 — Phase 98 Blueprint Events (Dungeon Lock Gate)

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

## Part 19 — Viewport Z-Order Quick Reference

For debugging widget overlap issues. All per-widget layout trees are inline in Parts 1 and 8–17.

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
**Created by:** `BP_VHUD` when `VBattleManager` state enters `AwaitingInput` (player's turn) → `AddToViewport(30)`  
**Input mode:** Game And UI (cursor visible; character movement still active)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                             ┌────────────────────┐ │
│                             │ Character Name     │ │
│                             │ MP: 48 / 64        │ │
│                             │ ──────────────────  │ │
│                             │ [Skill 1]    12mp  │ │
│                             │ [Skill 2]    18mp  │ │
│                             │ [Skill 3]     8mp  │ │
│                             │ [Skill 4]    22mp  │ │
│                             │ [Skill 5]     0mp  │ │
│                             └────────────────────┘ │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [right-center]  Skill Panel Frame          pos (-300, -200)  size 280×400
    └── Vertical Box  (padding 12px, spacing 6px)
        ├── Text Block  [Character Name]        bold 14pt    (Is Variable: CharNameLabel)
        ├── Text Block  [MP Display]            12pt right   "MP: XX / YY"  (Is Variable: MPLabel)
        ├── Separator                           1px grey
        └── Scroll Box  [Skill Slot Container]  height 310   (Is Variable: SkillSlotContainer)
            └── [×8]  WBP_SkillSlotButton       full width, 48px height each
```

> The `WBP_SkillPreviewWidget` (ZOrder 31) is a separate widget — not a child of this layout.
> It renders to the left of the Skill Panel Frame and is added/removed by this widget's BIEs.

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

**STEP A — OnSkillMenuOpened wiring**

Fires when it becomes the player's turn. Populates the skill list and focuses the first slot.

Pins on the event node:
- **Active Character** — `AVBaseCharacter*`
- **b Preview Enabled** — `bool`

1. GET `CharNameLabel` (Is Variable) → call `GetDisplayName()` on **Active Character** → **Set Text**
2. GET `MPLabel` → **Get Stat With Modifiers** on **Active Character** with `CurrentMP` → local var `CurMP`; repeat with `MaxMP` → local var `MaxMP`; build string: **To Text (Int)** ← CurMP → **Append** `" / "` → **Append** **To Text (Int)** ← MaxMP → **Set Text**
3. GET `SkillSlotContainer` Scroll Box → **Clear Children**
4. Drag from **Active Character** → **Get Component by Class** → Class = `UVSkillTree` → call `GetEquippedSkillNodes()` → local var `Nodes`
5. **For Each Loop** over `Nodes`:
   - **Loop Body**: **Create Widget** → Class = `WBP_SkillSlotButton` → call `InitSlot(Node, bPreviewEnabled)` on new widget → **Add Child** to `SkillSlotContainer`
6. After loop: GET child at index 0 from `SkillSlotContainer` → **Set Keyboard Focus**
7. GET Skill Panel Frame → **Set Visibility (Visible)**

```
Event: OnSkillMenuOpened (BIE)
  │ Active Character  │ b Preview Enabled
  │
  ▼
Active Character ── [Get Display Name] (Pure) ──────────────────► [Set Text] ◄── GET CharNameLabel

Active Character ── [Get Stat With Modifiers (CurrentMP)] (Pure) ── [To Text (Int)] ──►┐
                                                                                        │ [Append " / "]
Active Character ── [Get Stat With Modifiers (MaxMP)]    (Pure) ── [To Text (Int)] ──►┘
                                                                                        │
                                                                             ──► [Set Text] ◄── GET MPLabel

──► [Clear Children] ◄── GET SkillSlotContainer

Active Character ── [Get Component by Class (UVSkillTree)] ── [Get Equipped Skill Nodes] (Callable)
                                                                        │ Nodes (TArray)
                                                                        ▼
                                                              [For Each Loop]
                                                                        │ Loop Body
                                                                        ▼
                                                         [Create Widget: WBP_SkillSlotButton]
                                                                        │ Return Value
                                                                        ▼
                                                         [Init Slot]  Target ◄── Return Value
                                                                       Node ◄── Array Element
                                                                       b Preview Enabled ◄── b Preview Enabled
                                                                        │
                                                                        ▼
                                                         [Add Child] ◄── GET SkillSlotContainer
                                                                (Completed)
                                                                        │
                                                                        ▼
                                                         [Get Child At (0)] ◄── SkillSlotContainer
                                                                        ▼
                                                         [Set Keyboard Focus]

──► [Set Visibility = Visible] ◄── GET SkillPanelFrame
```

---

**STEP B — OnSkillPreviewReady wiring**

Fires on skill hover/clear. Shows or hides the preview panel with populated fields.

Pins on the event node:
- **b Visible** — `bool`
- **Preview Data** — `FVSkillPreviewData`

1. **Branch** on **b Visible**:

   **True** (show preview):
   - **Break** the **Preview Data** struct pin
   - **Branch** on **b Is Damage Skill**:
     - True: GET damage range label → call `GetDamageRangeText()` on this widget → **Set Text**; **Set Color and Opacity** ← **Damage Estimate Color**; Branch on **b Is Element Weakness** → True: GET effectiveness label → **Set Text** `"WEAK!"`, color (0,1,0.2,1); branch **b Is Element Resisted** → True: **Set Text** `"RESIST"`, grey (0.5,0.5,0.5,1); else clear text
     - False: GET damage Vertical Box section (Is Variable) → **Set Visibility (Hidden)**
   - **Branch** on **b Is Healing Skill**:
     - True: **Append** `"~"` + **To Text (Int)** ← Estimated Heal Min + `" – ~"` + **To Text (Int)** ← Estimated Heal Max + `" HP"` → GET heal label → **Set Text**
     - False: GET heal section → **Set Visibility (Hidden)**
   - **Branch** on **Applied Status Effect** != None (use Not Equal (Byte/Enum) node):
     - True: **To Text (Enum)** ← Applied Status Effect → GET status label → **Set Text**
     - False: GET status section → **Set Visibility (Hidden)**
   - **Branch** on **b Costs All MP**:
     - True: GET MP label → **Set Color and Opacity** red (1,0.2,0.2,1)
     - False: **Set Color and Opacity** white
   - GET preview panel root → **Set Visibility (Visible)**

   **False** (hide preview):
   - GET preview panel root → **Set Visibility (Hidden)**

```
Event: OnSkillPreviewReady (BIE)
  │ b Visible  │ Preview Data (FVSkillPreviewData)
  │
  ▼
[Branch] ◄── b Visible
    │
    ├── True ─────────────────────────────────────────────────────────────────────────────
    │   Preview Data ──► [Break FVSkillPreviewData (right-click → Split Struct Pin)]
    │       │  b Is Damage Skill  │  Estimated Damage Min/Max  │  Damage Estimate Color
    │       │  b Is Element Weakness  │  b Is Element Resisted  │  b Is Healing Skill
    │       │  Estimated Heal Min/Max  │  Applied Status Effect  │  MP Cost  │  b Costs All MP
    │
    │   [Branch] ◄── b Is Damage Skill
    │       ├── True ──► [Get Damage Range Text] (Pure on self) ──► [Set Text] ◄── GET DamageRangeLabel
    │       │            [Set Color And Opacity] ◄── Damage Estimate Color  (on DamageRangeLabel)
    │       │            [Branch] ◄── b Is Element Weakness
    │       │                ├── True  ──► [Set Text "WEAK!"] ──► [Set Color (0,1,0.2,1)]
    │       │                └── False ─► [Branch] ◄── b Is Element Resisted
    │       │                                ├── True  ──► [Set Text "RESIST"] ──► [Set Color (0.5,0.5,0.5,1)]
    │       │                                └── False ─► [Set Text ""]  (clear)
    │       └── False ─► GET DamageSection ──► [Set Visibility = Hidden]
    │
    │   [Branch] ◄── b Is Healing Skill
    │       ├── True ──► [Append "~" + To Text(Int) ◄ Estimated Heal Min + " – ~" + To Text(Int) ◄ Max + " HP"]
    │       │            ──► [Set Text] ◄── GET HealLabel
    │       └── False ─► GET HealSection ──► [Set Visibility = Hidden]
    │
    │   [Not Equal (Byte)] ◄── Applied Status Effect vs None
    │       ├── True  ──► [To Text (Enum)] ◄── Applied Status Effect ──► [Set Text] ◄── GET StatusLabel
    │       └── False ─► GET StatusSection ──► [Set Visibility = Hidden]
    │
    │   [Branch] ◄── b Costs All MP
    │       ├── True  ──► [Set Color And Opacity (1,0.2,0.2,1)] ◄── GET MPCostLabel   [red]
    │       └── False ─► [Set Color And Opacity (1,1,1,1)] ◄── GET MPCostLabel       [white]
    │
    │   [To Text (Int)] ◄── MP Cost ──► [Append "MP: "] ──► [Set Text] ◄── GET MPCostLabel
    │
    │   ──► GET PreviewPanelRoot ──► [Set Visibility = Visible]
    │
    └── False ──────────────────────────────────────────────────────────────────────────
        ──► GET PreviewPanelRoot ──► [Set Visibility = Hidden]
```

---

**STEP C — OnSkillMenuClosed wiring**

Fires on confirm, cancel, or turn end. Removes the skill menu widget.

Pins on the event node: none.

1. **Remove From Parent**
   Note: Do NOT call `Set Input Mode Game Only` here — VBattleManager handles input mode transitions when advancing the turn state.

---

### VSkillPreviewWidget (Phase 94)

**Blueprint class:** `BP_VSkillPreviewWidget`  
**ZOrder:** 31 (`SkillPreviewPanelZOrder`)  
**Created by:** `WBP_InCombatSkillMenuWidget` alongside itself — added at ZOrder 31, removed when skill menu closes  
**Anchor:** `[right-center]` — renders to the LEFT of the skill panel (pos ~ -590 from right edge)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                   ┌──────────────┐ ┌─────────────┐ │
│                   │ Skill Name   │ │ Character   │ │
│                   │ ──────────── │ │ Name        │ │
│                   │ DMG 120–185  │ │ MP: 48/64   │ │
│                   │ WEAK!        │ │ ──────────  │ │
│                   │ ──────────── │ │ [Skill 1]   │ │
│                   │ Breaks 2 Sh. │ │ [Skill 2]   │ │
│                   │ STAGGER      │ │ [Skill 3]   │ │
│                   │ Burn (2 t)   │ │ [Skill 4]   │ │
│                   │ MP: 18       │ │ [Skill 5]   │ │
│                   └──────────────┘ └─────────────┘ │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [right-center]  Preview Panel              pos (-590, -200)  size 270×400
    └── Vertical Box  (padding 12px, spacing 8px)
        ├── Text Block  [Skill Name]            bold 13pt    (Is Variable: SkillNameLabel)
        ├── Separator                           1px grey
        ├── Vertical Box  [Damage Section]      (Is Variable: DamageSection)
        │   ├── Horizontal Box
        │   │   ├── Text Block  "DMG"           11pt dim
        │   │   └── Text Block  [Range]         "XX – YY" 14pt bold  (Is Variable: DamageRangeLabel)
        │   └── Text Block  [Effectiveness]     "WEAK!" / "RESIST" / ""  (Is Variable: EffectivenessLabel)
        ├── Text Block  [Break Summary]         small amber  (Is Variable: BreakSummaryLabel)
        ├── Vertical Box  [Heal Section]        (Is Variable: HealSection)
        │   └── Text Block  [Heal Range]        "~X – ~Y HP" 12pt green
        ├── Vertical Box  [Status Section]      (Is Variable: StatusSection)
        │   └── Text Block  [Status Name]       12pt tinted by status color
        └── Text Block  [MP Cost]              "MP: XX" 11pt  (Is Variable: MPCostLabel)
```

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

**STEP A — OnPreviewRefreshed wiring**

Fires each time the hovered skill changes. Populates the panel with calculated preview data.

Pins on the event node:
- **Result** — `FVSkillPreviewResult`

1. **Break** the **Result** struct pin (right-click → Split Struct Pin)
2. GET `SkillNameLabel` → call `GetSkillName()` on the cached Skill reference (store the skill node passed to `ShowPreviewForSkill` as a class variable) → **Set Text**
3. **Branch** on **b Is Valid** (if false, hide panel and return):
   - False → GET Preview Panel root → **Set Visibility (Hidden)** → **Return**
4. Damage section:
   - **Branch** on `ShieldLayersWouldBreak` > 0: True → call `GetBreakSummaryText()` → GET `BreakSummaryLabel` → **Set Text** → **Set Visibility (Visible)**; False → **Set Visibility (Hidden)**
   - call `GetDamageRangeText()` → GET `DamageRangeLabel` → **Set Text**
   - call `GetElementEffectivenessText()` → GET `EffectivenessLabel` → **Set Text** (blank string hides visual impact automatically)
5. Heal section:
   - **Branch** on `ProjectedDamageMin` == 0 (no damage means heal or utility):
     - If heal: GET `HealSection` → **Set Visibility (Visible)** and populate heal label
     - else: **Set Visibility (Hidden)**
6. GET `MPCostLabel` → **To Text (Int)** ← `MPCost` field → **Append** prefix `"MP: "` → **Set Text**
7. GET Preview Panel root → **Set Visibility (Visible)**

```
Event: OnPreviewRefreshed (BIE)
  │ Result (FVSkillPreviewResult)
  │
  ▼
Result ──► [Break FVSkillPreviewResult (right-click → Split Struct Pin)]
    │  b Is Valid  │  Shield Layers Would Break  │  Projected Damage Min/Max
    │  Skill Name  │  MP Cost  │  b Is Healing Skill  │  Estimated Heal (optional)
    │
    ├── [Branch] ◄── b Is Valid
    │       └── False ──► GET PreviewPanelRoot ──► [Set Visibility = Hidden]  ──► [Return]
    │
    │   Cached Skill ref ──► [Get Skill Name] (Pure) ──► [Set Text] ◄── GET SkillNameLabel
    │
    │   [Branch] ◄── [Greater (Int)] ◄── Shield Layers Would Break > 0
    │       ├── True  ──► [Get Break Summary Text] (Pure on self) ──► [Set Text] ◄── GET BreakSummaryLabel
    │       │             GET BreakSummaryLabel ──► [Set Visibility = Visible]
    │       └── False ─► GET BreakSummaryLabel ──► [Set Visibility = Hidden]
    │
    │   [Get Damage Range Text] (Pure on self) ──► [Set Text] ◄── GET DamageRangeLabel
    │   [Get Element Effectiveness Text] (Pure on self) ──► [Set Text] ◄── GET EffectivenessLabel
    │
    │   [Branch] ◄── [Equal (Int)] ◄── Projected Damage Min == 0   (heal / utility skill)
    │       ├── True  ──► GET HealSection ──► [Set Visibility = Visible]
    │       │             GET HealLabel   ──► [Set Text] ◄── [Append "~" + heal range + " HP"]
    │       └── False ─► GET HealSection ──► [Set Visibility = Hidden]
    │
    │   [Append "MP: "] ◄── [To Text (Int)] ◄── MP Cost ──► [Set Text] ◄── GET MPCostLabel
    │
    └── ──► GET PreviewPanelRoot ──► [Set Visibility = Visible]
```

> **Why check b Is Valid first:** `ShowPreviewForSkill` can be called while targeting changes mid-hover. If C++ cannot produce a valid preview (no enemy target, utility skill on ally), it sets `bIsValid = false` and hides the panel rather than showing stale data.

---

**STEP B — OnPreviewHidden wiring**

Fires when no skill is hovered or the menu closes. Hides the panel.

Pins on the event node: none.

1. GET Preview Panel root (Is Variable, the Canvas Panel Slot container) → **Set Visibility (Hidden)**

```
Event: OnPreviewHidden (BIE)
  │ (no params)
  │
  ▼
GET PreviewPanelRoot ──► [Set Visibility = Hidden]
```

---

### VTurnOrderWidget

**Blueprint class:** `BP_VTurnOrderWidget`  
**Used by:** VHUD; created once at battle start and kept alive until `ClearBattle()`  
**Created by:** `BP_VHUD` when `VBattleManager::OnTurnQueueUpdated` fires → `AddToPlayerScreen(8)`  
**Input mode:** no change (belongs to HUD layer)

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│   ┌──┬──┬──┬──┬──┬──┬──┬──┬──┬──┬──┬──┬──┬──┐    │
│   │P1│P2│P3│E1│E2│P1│E1│P3│E2│P2│  │  │  │  │    │
│   │░░│  │  │  │  │  │  │  │  │  │  │  │  │  │    │
│   └──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┘    │
│    ↑ gold border = active turn                     │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-center]  Turn Strip Container         pos (-480, 8)   size 960×72
    └── Scroll Box  (Horizontal orientation, no scrollbar visible)  (Is Variable: TurnStripScrollBox)
        └── [×16 max]  WBP_TurnPortraitWidget   64×64 each, 4px gap
            Each portrait contains internally:
            ├── Image  [Portrait]               60×60  (filled by C++ from character's portrait texture)
            ├── Image  [Intent Icon Overlay]    20×20 bottom-right  (enemy only — action telegraph)
            ├── Progress Bar  [HP Thin Bar]     60×4  bottom of portrait
            └── Image  [Active Border]          64×64 frame — gold tint when it's this combatant's turn
```

**Setup (must do before wiring BIEs):** Open `BP_VTurnOrderWidget` → **Class Defaults** → find `Turn Portrait Widget Class` → dropdown → browse to `BP_VTurnPortraitWidget` → select it → **Compile + Save**.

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

**STEP A — OnQueueBuilt wiring**

Fires at battle start. C++ has already created each `WBP_TurnPortraitWidget` and populated portrait, HP bar, and intent icon data. Blueprint just adds them to the scroll box.

Pins on the event node:
- **Portraits** — `TArray<UVTurnPortraitWidget*>` (already created by C++)

1. GET `TurnStripScrollBox` Scroll Box (Is Variable) → **Clear Children**
2. **For Each Loop** over **Portraits**:
   - **Loop Body**: **Add Child** ← Array Element (`UVTurnPortraitWidget*`)
3. After loop: play a brief slide-down animation on the Turn Strip Container (Render Translation Y: -72→0 over 0.3 s) so it feels like the strip drops in from above

```
Event: OnQueueBuilt (BIE)
  │ Portraits (TArray<UVTurnPortraitWidget*>)  ← C++ already built + populated these
  │
  ▼
──► [Clear Children] ◄── GET TurnStripScrollBox
        │
        ▼
[For Each Loop] ◄── Portraits
        │ Loop Body
        ▼
[Add Child]  Target ◄── GET TurnStripScrollBox
             Content ◄── Array Element   (portrait widget, pre-populated by C++)
        (Completed)
        │
        ▼
[Play Animation] ◄── Anim_StripDropIn
  (Turn Strip Container: Render Translation Y -72→0 over 0.3 s, ease out)
```

> **Why no Create Widget here:** C++ builds each `WBP_TurnPortraitWidget` before firing `OnQueueBuilt` and fills in portrait texture, HP bar percent, and intent icon. Blueprint just attaches the ready-made widgets to the scroll box.

---

**STEP B — OnTurnAdvanced wiring**

Fires each time a new combatant's turn begins. Highlights the active portrait.

Pins on the event node:
- **Active Portrait** — `UVTurnPortraitWidget*`

1. GET all children from `TurnStripScrollBox` → **For Each Loop**:
   - **Branch**: Array Element (cast to `UVTurnPortraitWidget*`) == **Active Portrait**?
     - True: call a custom function `SetActiveTint(true)` on the portrait — inside WBP_TurnPortraitWidget, this sets the Active Border image color to gold (1.0, 0.85, 0.2, 1.0) and plays `Anim_ActivateTurn` (Render Scale 1.0→1.1→1.0, 0.2 s)
     - False: call `SetActiveTint(false)` — restores white (1,1,1,1) border tint and cancels any scale animation
2. GET `TurnStripScrollBox` → **Set Scroll Offset** (0.0) — ensure strip starts from the leftmost position (does not scroll out of view)

```
Event: OnTurnAdvanced (BIE)
  │ Active Portrait (UVTurnPortraitWidget*)
  │
  ▼
[Get All Children] ◄── GET TurnStripScrollBox
        │ (TArray<UWidget*>)
        ▼
[For Each Loop]
        │ Loop Body — Array Element (UWidget*)
        ▼
[Cast to BP_VTurnPortraitWidget] ◄── Array Element
        │ (Success)
        ▼
[Equal (Object Reference)] ◄── Cast Result == Active Portrait?
        │
        ├── True  ──► [Set Active Tint (true)]  on Cast Result
        │              (gold border 1,0.85,0.2,1 + Anim_ActivateTurn scale punch 1→1.1→1 over 0.2 s)
        │
        └── False ──► [Set Active Tint (false)] on Cast Result
                       (white border 1,1,1,1 + cancel scale anim)
        (Completed)
        │
        ▼
[Set Scroll Offset (0.0)] ◄── GET TurnStripScrollBox
```

---

**STEP C — OnPortraitRemoved wiring**

Fires when a combatant dies. Removes their card from the strip.

Pins on the event node:
- **Removed Portrait** — `UVTurnPortraitWidget*`

1. **Remove Child** from `TurnStripScrollBox` ← **Removed Portrait**
   (This is `UScrollBox::RemoveChild()` — right-click graph → search `Remove Child`)

```
Event: OnPortraitRemoved (BIE)
  │ Removed Portrait (UVTurnPortraitWidget*)
  │
  ▼
[Remove Child]  Target ◄── GET TurnStripScrollBox
                Content ◄── Removed Portrait
```

---

### VChainReactionWidget

**Blueprint class:** `BP_VChainReactionWidget`  
**Kept as persistent HUD instance; hide on `OnAllChainsDismissed`, don't destroy.**  
**Created by:** `BP_VHUD NativeConstruct` (persistent, always exists) → `AddToPlayerScreen(38)`, starts hidden

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│         ┌──────────────────────────────────┐       │
│         │ [🔥] → [💨]  Fire→Air Chain  ░░░│       │
│         └──────────────────────────────────┘       │
│             (banner fades in/out above HUD)        │
│                                                    │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [top-center]  Chain Banner                 pos (-320, 84)  size 640×80
    └── Horizontal Box  (Is Variable: ChainBannerBox)
        ├── Image  [Element A Icon]             48×48   (Is Variable: ElementAIcon)
        ├── Text Block  "→"                     bold 20pt, centered, left/right padding 8px
        ├── Image  [Element B Icon]             48×48   (Is Variable: ElementBIcon)
        ├── Text Block  [Chain Name]            14pt, left padding 12px  (Is Variable: ChainNameLabel)
        └── Progress Bar  [Countdown Bar]       width 120, 10px tall, right-aligned  (Is Variable: CountdownBar)
```

> Start with `ChainBannerBox` Set Visibility = **Hidden** in Designer (it shows only when a chain fires).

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

**STEP A — OnChainDataReady wiring**

Fires when a chain reaction triggers. Populates the banner and plays the entrance animation.

Pins on the event node:
- **Chain Data** — `UVChainReactionData*`

1. **Is Valid** check on **Chain Data** — if not valid, **Set Visibility (Hidden)** on `ChainBannerBox` and return
2. GET `ElementAIcon` Image → call `GetElementIcon(ChainData→ElementA)` (a custom function or library call that returns a `UTexture2D*` for the element) → **Set Brush from Texture**
3. GET `ElementBIcon` Image → same for `ChainData→ElementB`
4. GET `ChainNameLabel` → call `GetChainName()` on **Chain Data** → **Set Text**
5. GET `CountdownBar` → **Set Percent** (1.0 — full; will count down via Event Tick)
6. GET `ChainBannerBox` → **Set Visibility (Visible)**
7. **Play Animation** → `Anim_ChainBannerSlideIn` (create: Chain Banner → Render Translation Y: -80→0 over 0.25 s + Render Opacity 0→1 over 0.15 s)
8. Wire countdown using Event Tick: SET `CountdownElapsed` ← 0.0; SET `CountdownDuration` ← GET `NotificationDuration`; SET `bCountingDown` ← true. On tick: compute Alpha, Set Percent (1-Alpha), when done call `DismissAndShowNext()`.

**Variables to add:** `CountdownElapsed` (float), `CountdownDuration` (float), `bCountingDown` (bool).

```
Event: OnChainDataReady (BIE)
  │ Chain Data (UVChainReactionData*)
  │
  ▼
[Is Valid] ◄── Chain Data
    ├── Not Valid ──► [Set Visibility = Hidden] ◄── GET ChainBannerBox  ──► [Return]
    │
    └── Is Valid ──────────────────────────────────────────────────────────────────────
            │
            ├── Drag off Chain Data → [Get Element A] (Pure) → [Get Element Icon] (Pure/library)
            │       ──► [Set Brush From Texture] ◄── GET ElementAIcon
            │
            ├── Drag off Chain Data → [Get Element B] (Pure) → [Get Element Icon] (Pure/library)
            │       ──► [Set Brush From Texture] ◄── GET ElementBIcon
            │
            ├── Drag off Chain Data → [Get Chain Name] (Pure)
            │       ──► [Set Text] ◄── GET ChainNameLabel
            │
            ├── GET CountdownBar ──► [Set Percent (1.0)]
            │
            ├── GET ChainBannerBox ──► [Set Visibility = Visible]
            │
            ├── ──► [Play Animation] ◄── Anim_ChainBannerSlideIn
            │         (Render Translation Y: -80→0 over 0.25 s; Render Opacity 0→1 over 0.15 s)
            │
            └── SET CountdownDuration ◄── GET NotificationDuration (BlueprintReadOnly)
                SET CountdownElapsed  ◄── 0.0
                SET bCountingDown     ◄── true

Event Tick (gate: bCountingDown):
  SET CountdownElapsed ← CountdownElapsed + DeltaSeconds
  Alpha ← Clamp(CountdownElapsed / CountdownDuration, 0.0, 1.0)
  GET CountdownBar ──► [Set Percent] ◄── 1.0 - Alpha
  Branch: Alpha >= 1.0
    True → SET bCountingDown ← false → [Dismiss And Show Next]  (BlueprintCallable — REQUIRED)
```

> **Why bCountingDown flag:** It stops the tick body from running every frame when no chain banner is active, keeping the widget's tick overhead near-zero when idle.

---

**STEP B — OnAutoDismiss wiring**

Fires when the countdown expires. Blueprint MUST call `DismissAndShowNext()` — do not skip this.

Pins on the event node: none.

1. **Play Animation with Finished event** → `Anim_ChainBannerSlideOut` (reverse of SlideIn)
2. From **On Finished**: call **Dismiss And Show Next** (BlueprintCallable on this widget)

```
Event: OnAutoDismiss (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_ChainBannerSlideOut
  (reverse of SlideIn: Translation 0→-80, Opacity 1→0 over 0.2 s)
    │
    └── [Bind Animation Finished] or use "On Animation Finished" output:
              │
              ▼
          [Dismiss And Show Next]  ← MUST call this or chain queue stalls permanently
```

**STEP C — OnAllChainsDismissed wiring**

```
Event: OnAllChainsDismissed (BIE)
  │ (no params)
  │
  ▼
GET ChainBannerBox ──► [Set Visibility = Hidden]
```

> Do **not** call `RemoveFromParent`. This widget is persistent — added once in VHUD NativeConstruct and only hidden between chain events.

---

### VActiveBuffPanelWidget

**Blueprint class:** `BP_VActiveBuffPanelWidget`  
**Used in:** VCharacterPageWidget Tab 4  
**Created by:** Pause menu → Character Page when Tab 4 is selected → `AddToViewport(51)`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ACTIVE BUFFS                                      │
│  [★] ATK Up       +3 turns   from Keth            │
│  [★] Regen        +2 turns   self                 │
│  ──────────────────────────────────────────────    │
│  DEBUFFS                                           │
│  [↓] Blind        +1 turns   from Nullspawn       │
│  ──────────────────────────────────────────────    │
│  NULLRIFT                                          │
│  ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  2 / 5 stacks   │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (Fill Screen — root)
└── [fill]  Scroll Box  [Effect List]           (Is Variable: EffectListScrollBox)
    └── Vertical Box  (spacing 4px, padding 8px)
        ├── [Buffs header]  Text Block "ACTIVE BUFFS"   10pt dim caps
        └── [×N]  Horizontal Box  per buff entry        (created dynamically in BIEs)
            ├── Image  [Effect Icon]            32×32
            ├── Text Block  [Effect Name]       12pt
            ├── Text Block  [Duration]          "X turns" 11pt right-align   (green = buff)
            └── Text Block  [Source]            9pt grey e.g. "from Keth"
        ── [Debuffs header]  Text Block "DEBUFFS"       10pt dim caps
        └── [×N]  same row pattern above               (red text for debuffs)
        ── [Nullrift section]  (only visible when NullriftStacks > 0)
            ├── Text Block  "NULLRIFT"          bold 12pt crimson
            └── Progress Bar  [NullriftBar]     amber→crimson tint based on stack count
```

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

**STEP A — OnBuffPanelDataReady wiring**

Fires when character tab opens. Builds the buff and debuff rows.

Pins on the event node:
- **Buffs** — `TArray<FVActiveBuffEntry>` (positive effects)
- **Debuffs** — `TArray<FVStatusEffectDisplayEntry>` (negative effects)

1. GET `EffectListScrollBox` → **Clear Children**
2. **Branch** on `Buffs.Num()` == 0:
   - True: Create a Text Block inline (or a small notice widget) → **Set Text** `"No active buffs"` → **Add Child** to scroll box
   - False: **For Each Loop** over **Buffs** → Loop Body:
     a. **Create Widget** → Class = a simple `WBP_EffectRow` (Horizontal Box: icon Image + name Text Block + duration Text Block)
     b. Call `InitBuffRow(Entry)` on the new widget: set icon texture from `Entry.EffectIcon`, name from `Entry.EffectName`, duration from `To Text (Int)` ← `Entry.TurnsRemaining` + `" turns"`
     c. **Add Child** to scroll box
3. **For Each Loop** over **Debuffs** → same pattern with red tint on duration label
4. Call `GetNullriftStacks()` → **Branch** on result > 0 → True: set NullriftBar percent = stacks / `GetNullriftMaxStacks()`; **Branch** on stacks >= 3 → True: tint bar crimson; else amber

```
Event: OnBuffPanelDataReady (BIE)
  │ Buffs (TArray<FVActiveBuffEntry>)
  │ Debuffs (TArray<FVStatusEffectDisplayEntry>)
  │
  ▼
──► [Clear Children] ◄── GET EffectListScrollBox

[Branch] ◄── [Integer Equal] ◄── [Length] ◄── Buffs  (Buffs.Num() == 0?)
    │
    ├── True (empty) ──► [Construct Text Block widget] → Set Text "No active buffs" (grey)
    │                    ──► [Add Child] ◄── GET EffectListScrollBox
    │
    └── False ──────────────────────────────────────────────────────────────────────────
            ▼
        [For Each Loop] ◄── Buffs
            │ Loop Body — Array Element (FVActiveBuffEntry)
            ▼
        Array Element ──► [Break FVActiveBuffEntry]
            │  Effect Icon (UTexture2D*)  │  Effect Name (FText)  │  Turns Remaining (int32)
            │  Source (FText)             │  Effect Color (FLinearColor)
            ▼
        [Create Widget: WBP_EffectRow] ──────────────────────────────────────────────────►┐
            │ exec                                                                        │ ref
            ├── [Set Brush From Texture] ◄── EffectIcon  (on row's icon image)           │
            ├── [Set Text] ◄── EffectName  (on row's name label)                         │
            ├── [To Text (Int)] ◄── Turns Remaining → [Append " turns"] → [Set Text]    │
            └── [Set Color And Opacity] ◄── EffectColor  (on row's duration label)       │
            │                                                                             │
            ▼                                                                             │
        [Add Child] ◄── GET EffectListScrollBox ◄────────────────────────────────────────┘

(Completed — repeat For Each Loop for Debuffs with red tint (1,0.3,0.3,1) on duration label)

──► [Get Nullrift Stacks] (Pure on self)
        │ int32
        ▼
[Branch] ◄── [Integer > 0]
    ├── True ──► [Divide (float)] ◄── (float cast Stacks) / (float cast [Get Nullrift Max Stacks])
    │                  ──► [Set Percent] ◄── GET NullriftBar
    │            [Branch] ◄── Stacks >= 3
    │                ├── True  ──► [Set Fill Color (1.0,0.1,0.1,1)] ◄── NullriftBar  [crimson]
    │                └── False ─► [Set Fill Color (1.0,0.55,0.0,1)] ◄── NullriftBar  [amber]
    │            GET NullriftSection ──► [Set Visibility = Visible]
    └── False ─► GET NullriftSection ──► [Set Visibility = Collapsed]
```

---

### VDamageNumberWidget

**Blueprint class:** `BP_VDamageNumberWidget`  
**Pattern:** Pool-managed; call `ReturnToPool()` after animation, never `RemoveFromParent()`  
**Created by:** VBattleManager hit-resolve path via pool manager → `AddToViewport(45)` at world-projected position

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│              312!     (floats upward)              │
│         CRIT 488!     (larger, gold)               │
│          WEAK  ↑      (green tinted)               │
│                                                    │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout:**
```
Canvas Panel  (64×32 — small overlay, not fill-screen)
└── [center]  Text Block  [Damage Value]        bold 18pt  (Is Variable: DamageValueLabel)
              (Color set at runtime by DisplayColor; auto-positioned above target by pool manager)
```

> In NativeConstruct: set `Canvas Panel Slot` Anchors to `[center]` and Position to (0,0).
> The pool manager positions the entire widget in screen-space above the hit target using
> `Slot as Canvas Panel Slot → Set Position` on the viewport-level canvas.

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

**STEP A — OnDamageNumberReady wiring**

Fires after C++ sets all read-only fields. Blueprint reads them and plays the float+fade animation.

Pins on the event node: none.

1. GET `DamageValueLabel` → **To Text (Int)** ← **GET `DisplayValue`** → **Set Text**
2. **Set Color and Opacity** on label ← **GET `DisplayColor`** (C++ already computed correct color from element/crit/heal)
3. **Branch** on **GET `bIsNullDamage`** → True: prepend `"NULL "` prefix to the text for extra visibility
4. Play the float-up + fade-out using a **UMG Animation** named `Anim_DamageFloat` (create in the Animations panel — this is a fixed-keyframe animation, so UMG animation IS the right tool here unlike count-ups):
   - Track 1: `DamageValueLabel` → **Render Translation Y**: 0 at t=0, `-48` at t=0.8 (negative = upward)
   - Track 2: `DamageValueLabel` → **Render Opacity**: 1.0 at t=0, 0.0 at t=0.8
   - In Event Graph: **Play Animation with Finished event** → Anim_DamageFloat → **On Finished**: call **Return To Pool** (BlueprintCallable on this widget — NEVER call Remove From Parent)

```
Event: OnDamageNumberReady (BIE)
  │ (no params — C++ already set DisplayValue, DisplayColor, bIsNullDamage on BlueprintReadOnly fields)
  │
  ▼
GET bIsNullDamage ──► [Branch]
    │
    ├── True  ──► [Append "NULL "] ◄── [To Text (Int)] ◄── GET DisplayValue
    │                      ──► [Set Text] ◄── GET DamageValueLabel
    │
    └── False ─► [To Text (Int)] ◄── GET DisplayValue
                        ──► [Set Text] ◄── GET DamageValueLabel

GET DisplayColor ──► [Set Color And Opacity] ◄── GET DamageValueLabel

──► [Play Animation with Finished event] ◄── Anim_DamageFloat
        │ On Finished
        ▼
    [Return To Pool]  ◄── self   ← NEVER call Remove From Parent
```

> **To tweak:** Change the `t=0.8` keyframe time to adjust float duration. Change `-48` (Render Translation Y end value) to float higher or lower. To delay the fade, move the opacity track's first keyframe right (e.g. start opacity fade at t=0.4 so the number stays visible longer).

---

### VCombatRewardsWidget

**Blueprint class:** `BP_VCombatRewardsWidget`  
**Flow:** `ShowRewardsScreen()` → sections reveal in order → `TryDismiss()` → `RemoveFromParent()` inside `OnDismissConfirmed`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░  ┌──────────────────────────────────────┐  ░░ │
│ ░░░░  │           V I C T O R Y             │  ░░ │
│ ░░░░  │   Nullspawn, Riftborn Warden         │  ░░ │
│ ░░░░  │  ──────────────────────────────────  │  ░░ │
│ ░░░░  │  Hearthvial ×1     Gold: +180 g      │  ░░ │
│ ░░░░  │  [Protagonist] XP ░░░░░░░░░░  +420  │  ░░ │
│ ░░░░  │  [Keth]        XP ░░░░░░░░░░  +420  │  ░░ │
│ ░░░░  │               [ CONTINUE ]           │  ░░ │
│ ░░░░  └──────────────────────────────────────┘  ░░ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Image] BackgroundBlur  (fill — anchored 0,0 → 1,1 — Style: brush black 40% opacity, enable BackgroundBlur kernel 12)
 └─ [Border] RewardsPanel  (center — anchored 0.5,0.5 — pos -350,-280 — size 700×560 — Brush: dark panel)
     ├─ [Vertical Box]
     │   ├─ [Text Block] VictoryBanner  (center-aligned — font MedievalHeader 36 — text "VICTORY" — color gold)
     │   ├─ [Text Block] EnemyNamesLabel  (center-aligned — font Body 14 — color light gray)
     │   ├─ [Text Block] DifficultyBanner  (center-aligned — font Body 12 — color amber — Visibility: Hidden by default)
     │   ├─ [Spacer]  (height 8)
     │   ├─ [Scroll Box] SectionsContainer  (size 680×380 — ScrollBarVisibility: AutoHideScrollBar)
     │   │   │   (sections populated dynamically by OnSectionRevealed)
     │   │   ├─ [Border] ItemsSection  (Visibility: Collapsed — brush subtle divider)
     │   │   │   └─ [Vertical Box] ItemRowsContainer  (populated by OnItemsReady)
     │   │   ├─ [Border] GoldSection  (Visibility: Collapsed)
     │   │   │   └─ [Horizontal Box]
     │   │   │       ├─ [Text Block] "Gil:" label
     │   │   │       └─ [Text Block] GoldCountLabel  (animated by GetDisplayGold())
     │   │   ├─ [Border] XPSection  (Visibility: Collapsed)
     │   │   │   └─ [Vertical Box] XPBarsContainer  (WBP_VXPBarWidget instances added here)
     │   │   └─ [Border] StatsSection  (Visibility: Collapsed)
     │   │       └─ [Grid Panel] BattleStatsGrid  (TurnsLabel, BreaksLabel, ChainsLabel, BurstLabel)
     │   └─ [Button] ContinueButton  (size fill×48 — text "Continue" — Is Enabled: false by default)
```

**STEP A — OnRewardsScreenOpened(Stats)**
- **Event** `OnRewardsScreenOpened` (BIE)
- **Set Text** `VictoryBanner` ← "VICTORY"
- **Set Text** `EnemyNamesLabel` ← `Stats` → **Break FVBattleStats** → `EnemyNames` (TArray<FText>) → **Array to Text** (join with ", ")
- Branch on `Stats.DifficultyName != ""`: **Set Visibility** `DifficultyBanner` ← Visible; **Set Text** `DifficultyBanner` ← `Stats.DifficultyName`
- Play `Anim_VictoryFanfare` (entrance animation on VictoryBanner — scale punch + gold glow)
- **Set Is Enabled** `ContinueButton` ← `false`

```
Event: OnRewardsScreenOpened (BIE)
  │ Stats (FVBattleStats)
  │
  ▼
Stats ──► [Break FVBattleStats]
    │  Enemy Names (TArray<FText>)  │  Difficulty Name (FText)
    │
    ├── [Array to Text] ◄── Enemy Names  (separator ", ")
    │       ──► [Set Text] ◄── GET EnemyNamesLabel
    │
    ├── [Is Text Empty] ◄── Difficulty Name
    │       └── False ──► GET DifficultyBanner ──► [Set Visibility = Visible]
    │                    ──► GET DifficultyBanner ──► [Set Text] ◄── Difficulty Name
    │
    ├── ──► [Play Animation] ◄── Anim_VictoryFanfare
    │         (VictoryBanner: Scale 0.8→1.05→1.0 + gold glow over 0.4 s)
    │
    └── ──► [Set Is Enabled (false)] ◄── GET ContinueButton
```

**STEP B — OnSectionRevealed(Section)**
- **Event** `OnSectionRevealed` receives `Section: EVRewardsSection`
- **Switch on EVRewardsSection**:
  - `Items` → **Set Visibility** `ItemsSection` ← Visible → play `Anim_SlideIn` on `ItemsSection`
  - `Gold` → **Set Visibility** `GoldSection` ← Visible → play `Anim_SlideIn` on `GoldSection`
  - `XP` → **Set Visibility** `XPSection` ← Visible → play `Anim_SlideIn` on `XPSection`
  - `BattleStats` → **Set Visibility** `StatsSection` ← Visible → play `Anim_SlideIn` on `StatsSection`
- **Scroll Box** `SectionsContainer` → **Scroll To End** (so newly revealed section is always visible)

```
Event: OnSectionRevealed (BIE)
  │ Section (EVRewardsSection)
  │
  ▼
[Switch on EVRewardsSection]
    ├── Items      ──► [Set Visibility = Visible] ◄── GET ItemsSection
    │              ──► [Play Animation: Anim_SlideIn] on ItemsSection
    ├── Gold       ──► [Set Visibility = Visible] ◄── GET GoldSection
    │              ──► [Play Animation: Anim_SlideIn] on GoldSection
    ├── XP         ──► [Set Visibility = Visible] ◄── GET XPSection
    │              ──► [Play Animation: Anim_SlideIn] on XPSection
    └── BattleStats──► [Set Visibility = Visible] ◄── GET StatsSection
                   ──► [Play Animation: Anim_SlideIn] on StatsSection

(all paths converge) ──► [Scroll To End] ◄── GET SectionsContainer
```

> `Anim_SlideIn`: on each section's root Border — Render Translation Y +24→0 over 0.2 s + Opacity 0→1 over 0.15 s.

**STEP C — OnItemsReady(Results)**
- **Event** `OnItemsReady` receives `Results: TArray<FVLootResult>`
- **Clear Children** `ItemRowsContainer`
- **For Each Loop** `Results`:
  - **Create Widget** `WBP_LootItemRow` → cast → **Set Item Data** (ItemID, Quantity, Rarity color)
  - **Add Child** to `ItemRowsContainer`
  - Play `Anim_RowFadeIn` on new row (stagger using **Delay** 0.05 × loop index)

```
Event: OnItemsReady (BIE)
  │ Results (TArray<FVLootResult>)
  │
  ▼
──► [Clear Children] ◄── GET ItemRowsContainer

[For Each Loop] ◄── Results
    │ Loop Body — Array Element (FVLootResult) — Array Index (int32)
    ▼
[Create Widget: WBP_LootItemRow] ────────────────────────────────────────────────────►┐
    │ exec                                                                            │ ref
    ▼                                                                                 │
[Set Item Data] Target ◄── ref ◄──────────────────────────────────────────────────────┘
    ItemID ◄── Array Element → Break → Item ID
    Quantity ◄── Array Element → Break → Quantity
    Rarity Color ◄── Array Element → Break → Rarity Color
    │
    ▼
[Add Child] ◄── GET ItemRowsContainer  Content ◄── ref

[Delay] ◄── [Multiply (float)] ◄── [Int to Float] ◄── Array Index  * 0.05
    (stagger: row 0 = instant, row 1 = 0.05 s, etc.)
    │
    ▼
[Play Animation: Anim_RowFadeIn] on the new row widget
  (Opacity 0→1 + Translation Y +8→0 over 0.2 s)
```

**STEP D — OnActiveXPBarsReady(ActiveData) / OnBenchXPBarsReady(BenchData)**
- **Event** `OnActiveXPBarsReady` receives `ActiveData: TArray<FVCharacterXPData>`
- **Clear Children** `XPBarsContainer`
- **For Each Loop** `ActiveData`:
  - **Create Widget** `XPBarWidgetClass` (set in Class Defaults) → cast to `BP_VXPBarWidget`
  - **Initialize For Character** ← current element
  - **Bind** `OnXPBarAnimationComplete` → custom event → **Notify XP Bar Complete** ← `Element.CharacterID`
  - **Add Child** `XPBarsContainer` ← new XP bar
- Same pattern for `OnBenchXPBarsReady`; after adding, **Set Text** on a sibling label → "Bench companions received 100% XP"

```
Event: OnActiveXPBarsReady (BIE)
  │ Active Data (TArray<FVCharacterXPData>)
  │
  ▼
──► [Clear Children] ◄── GET XPBarsContainer

[For Each Loop] ◄── Active Data
    │ Loop Body — Array Element (FVCharacterXPData)
    ▼
[Create Widget] ── Class = XPBarWidgetClass (Class Defaults) ───────────────────────►┐
    │ exec                                                                            │ (XP bar ref)
    ▼                                                                                 │
[Initialize For Character]  Target ◄── ref ◄─────────────────────────────────────────┘
  In Data ◄── Array Element
    │
    ▼
[Bind Event to OnXPBarAnimationComplete]
  Target ◄── ref
  Event ──► [Custom Event: LocalOnXPComplete]
                 │ (add FName input pin: CharID)
                 ▼
             [Notify XP Bar Complete]  Target ◄── self (this VCombatRewardsWidget)
               Character ID ◄── CharID

    ▼
[Add Child] ◄── GET XPBarsContainer  Content ◄── ref
```

> **CharID binding:** Right-click the custom event → Add Input → Name "CharID". Before the loop body, drag `Array Element → Break FVCharacterXPData → CharacterID` and route it into the CharID pin via a local variable set before `Initialize For Character`.

**STEP E — OnReadyToDismiss**
- **Event** `OnReadyToDismiss`
- **Set Is Enabled** `ContinueButton` ← `true`
- Play `Anim_ContinuePulse` on `ContinueButton` (looping glow — set **Num Loops Override** = 0 = infinite)

```
Event: OnReadyToDismiss (BIE)
  │ (no params)
  │
  ▼
[Set Is Enabled (true)] ◄── GET ContinueButton
──► [Play Animation] ◄── Anim_ContinuePulse
      Num Loops Override = 0  (infinite loop — stops automatically when widget removes)
```

**STEP F — OnDismissConfirmed**
- **Event** `OnDismissConfirmed`
- Play `Anim_ClosePanel` (scale-out + fade — duration ~0.3 s)
- **Bind** `Anim_ClosePanel` → **On Animation Finished** → **Remove From Parent**

```
Event: OnDismissConfirmed (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_ClosePanel
  (RewardsPanel: Scale 1→0.9, Opacity 1→0 over 0.3 s)
    │
    └── [Bind Animation Finished]  or use the "On Animation Finished" output pin directly:
              │ On Finished
              ▼
          [Remove From Parent]  ◄── self
```

> **Why Finished event not immediate:** If you call `RemoveFromParent` right after `Play Animation`, the widget destroys before the animation runs. Always wait for Finished.

---

### VXPBarWidget

**Blueprint class:** `BP_VXPBarWidget`  
**Parent:** Spawned by VCombatRewardsWidget inside `OnActiveXPBarsReady` / `OnBenchXPBarsReady`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  (inside XPBarsContainer — one row per character)  │
│  ┌──────────────────────────────────────────────┐  │
│  │ [P] Protagonist        Lv 11 → 12            │  │
│  │     ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░       │  │
│  │     +1,240 XP                                │  │
│  ├──────────────────────────────────────────────┤  │
│  │ [K] Keth               Lv 10                 │  │
│  │     ░░░░░░░░░░░░░                            │  │
│  │     +1,240 XP                                │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (size 640×72 — used as child of VCombatRewardsWidget's XPBarsContainer)
 └─ [Horizontal Box]  (fill)
     ├─ [Image] CharPortrait  (size 56×56 — anchor left-center)
     ├─ [Vertical Box]  (fill horizontal — padding left 8)
     │   ├─ [Horizontal Box]
     │   │   ├─ [Text Block] CharNameLabel  (font Body 13 — fill)
     │   │   └─ [Text Block] LevelLabel  (font Body 13 — right-aligned — e.g. "Lv 12 → 13")
     │   ├─ [Progress Bar] XPBar  (fill horizontal — height 10 — fill color: teal — bg: dark gray)
     │   └─ [Text Block] XPAmountLabel  (font Body 11 — color light gray — e.g. "+1,240 XP")
```

**STEP A — OnXPBarDataReady(Data)**
- **Event** `OnXPBarDataReady` receives `Data: FVCharacterXPData`
- **Break FVCharacterXPData** → `CharacterName`, `PortraitBrush`, `CurrentLevel`, `StartXP`, `EndXP`, `XPGained`
- **Set Text** `CharNameLabel` ← `CharacterName`
- **Set Brush** `CharPortrait` ← `PortraitBrush`
- **Set Text** `LevelLabel` ← `"Lv " + CurrentLevel` (level-up text updated in OnLevelUpThresholdCrossed)
- **Set Text** `XPAmountLabel` ← `"+" + XPGained + " XP"`
- **Set Percent** `XPBar` ← `StartXP / XPToNextLevel` (initial fill)
- Play `Anim_BarEntrance` (fade-in slide from left)
- Start the XP fill animation using Event Tick: SET `XPStart` ← StartXP/XPToNextLevel, `XPTarget` ← EndXP/XPToNextLevel, `XPElapsed` ← 0.0, `XPDuration` ← GET `FillDurationSeconds`, `bXPFilling` ← true.

**Variables to add:** `XPStart` (float), `XPTarget` (float), `XPElapsed` (float), `XPDuration` (float), `bXPFilling` (bool).

```
Event: OnXPBarDataReady (BIE)
  │ Data (FVCharacterXPData)
  │
  ▼
Data ──► [Break FVCharacterXPData]
    │  Character Name  │  Portrait Brush  │  Current Level  │  Start XP  │  XP Gained
    │
    ├── [Set Text] ◄── GET CharNameLabel  ◄── Character Name
    ├── [Set Brush] ◄── GET CharPortrait  ◄── Portrait Brush
    ├── [Append "Lv "] ◄── [To Text (Int)] ◄── Current Level ──► [Set Text] ◄── GET LevelLabel
    ├── [Append "+"] ◄── [To Text (Int)] ◄── XP Gained → [Append " XP"] ──► [Set Text] ◄── GET XPAmountLabel
    ├── [Divide (float)] ◄── (float)Start XP / (float)[Get XP To Next Level (Pure)] ──► SET XPStart
    │       (also Set Percent immediately as starting fill snap)
    │       ──► [Set Percent] ◄── GET XPBar
    │
    ├── ──► [Play Animation] ◄── Anim_BarEntrance  (Opacity 0→1 + Translation X -20→0 over 0.3 s)
    │
    ├── SET CachedCharacterID ◄── Character Name (store for Step C)
    ├── SET XPTarget ◄── [Divide] EndXP / XPToNextLevel
    ├── SET XPElapsed ◄── 0.0
    ├── SET XPDuration ◄── GET FillDurationSeconds (BlueprintReadOnly)
    └── SET bXPFilling ◄── true

Event Tick (gate: bXPFilling):
  SET XPElapsed ← XPElapsed + DeltaSeconds
  Alpha ← Clamp(XPElapsed / XPDuration, 0.0, 1.0)
  [Set Percent] ◄── GET XPBar ◄── Lerp(XPStart, XPTarget, Alpha)
  Alpha >= 1.0 → SET bXPFilling false → [OnXPBarAnimationComplete fires — handled in Step C]
```

**STEP B — OnLevelUpThresholdCrossed(NewLevel)**
- **Event** `OnLevelUpThresholdCrossed` receives `NewLevel: int32`
- **Set Text** `LevelLabel` ← `"Lv " + (NewLevel - 1) + " → " + NewLevel`
- **Set Percent** `XPBar` ← 0.0 (reset to empty for new level's fill)
- Play `Anim_LevelUpFlash` (gold glow on portrait + level label scale-up)

```
Event: OnLevelUpThresholdCrossed (BIE)
  │ New Level (int32)
  │
  ▼
[Integer - 1] ◄── New Level  ──► [To Text (Int)]  ──►┐
[To Text (Int)] ◄── New Level                        │ [Append "Lv " + prev + " → " + new]
                                                      ──► [Set Text] ◄── GET LevelLabel

[Set Percent (0.0)] ◄── GET XPBar   (reset bar — Event Tick bXPFilling continues filling the new level)
──► [Play Animation] ◄── Anim_LevelUpFlash
    (CharPortrait + LevelLabel: gold glow + scale 1→1.1→1 over 0.3 s)
```

**STEP C — OnXPBarAnimationComplete**
- **Event** `OnXPBarAnimationComplete`
- Play `Anim_BarSettle` (brief bounce)
- **Get Parent** → **Cast to BP_VCombatRewardsWidget** → **Notify XP Bar Complete** ← `CachedCharacterID` (store CharacterID in a local variable during InitializeForCharacter)

```
Event: OnXPBarAnimationComplete (BIE)
  │ (no params)
  │
  ▼
──► [Play Animation] ◄── Anim_BarSettle  (XPBar: Scale Y 1→1.08→1 over 0.2 s)
        │
        ▼ (no need to wait for Finished — notification fires immediately)
[Get Parent Widget] ──► [Cast to BP_VCombatRewardsWidget]
        │ (Success)
        ▼
[Notify XP Bar Complete]
  Target ◄── Cast result
  Character ID ◄── GET CachedCharacterID  (local variable set in STEP A)
```

---

### VCombatLogWidget

**Blueprint class:** `BP_VCombatLogWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│  ┌────────────────────────────────┐                │
│  │ Combat Log                [▲][▼]│                │
│  │ Keth hits → 312 (WEAK!)        │                │
│  │ Nullspawn attacks Keth → 88    │                │
│  │ Chain Reaction x2 fired!       │                │
│  │ Protagonist: Burst Phase!      │                │
│  └────────────────────────────────┘                │
└────────────────────────────────────────────────────┘
```

**Callables (wire to scroll buttons):**

| Function | Signature |
|----------|-----------|
| `NotifyScrollUp` | `()` |
| `NotifyScrollDown` | `()` |
| `NotifyScrollToNewest` | `()` |

**BIEs:** `OnLogEntryAdded(Entry: FVCombatLogEntry, bCanScrollUp, bCanScrollDown)`, `OnScrollStateChanged(bCanScrollUp, bCanScrollDown)`

**UMG Designer layout:**
```
[Canvas Panel]  (anchor bottom-left — pos 8,-8 — size 360×220 — ZOrder 15)
 └─ [Border]  (fill — Brush: black 55% opacity — Padding 6)
     └─ [Vertical Box]
         ├─ [Horizontal Box]  (height 20)
         │   ├─ [Text Block] "Combat Log"  (font Body Bold 11 — fill — color light gray)
         │   ├─ [Button] ScrollUpButton  (size 18×18 — text "▲")
         │   └─ [Button] ScrollDownButton  (size 18×18 — text "▼")
         ├─ [Scroll Box] LogScrollBox  (fill — ScrollBarVisibility: AlwaysHideScrollBar)
         │   └─ (Text Block rows added dynamically — see STEP A)
         └─ [Button] ScrollToNewestButton  (fill horizontal — height 16 — text "▼ Latest" — Visibility: Collapsed)
```

**STEP A — OnLogEntryAdded(Entry, bCanScrollUp, bCanScrollDown)**
- **Event** `OnLogEntryAdded` receives `Entry: FVCombatLogEntry`, `bCanScrollUp`, `bCanScrollDown`
- **Break FVCombatLogEntry** → `DisplayText`, `EntryColor`, `bIsHighlighted`
- **Create Widget** `WBP_LogTextRow` (simple Text Block row) → **Set Text** ← `DisplayText` → **Set Color** ← `EntryColor`
- Branch on `bIsHighlighted`: **Set Font Size** ← 13 (normal = 11); **Set Color** ← white (highlighted)
- **Add Child** `LogScrollBox` ← new row
- **Scroll Box** `LogScrollBox` → **Scroll To End** (newest entry always visible unless user has scrolled up)
- **Set Visibility** `ScrollUpButton` ← `bCanScrollUp ? Visible : Hidden`
- **Set Visibility** `ScrollDownButton` ← `bCanScrollDown ? Visible : Hidden`

```
Event: OnLogEntryAdded (BIE)
  │ Entry (FVCombatLogEntry)  │ b Can Scroll Up  │ b Can Scroll Down
  │
  ▼
Entry ──► [Break FVCombatLogEntry]
    │  Display Text  │  Entry Color  │  b Is Highlighted
    │
    ▼
[Create Widget: WBP_LogTextRow] ─────────────────────────────────────────────────────►┐
    │ exec                                                                            │ ref
    ├── [Set Text] ◄── Display Text  (on row's text block)                           │
    ├── [Set Color And Opacity] ◄── Entry Color  (on row's text block)               │
    │                                                                                 │
    └── [Branch] ◄── b Is Highlighted                                                │
            ├── True  ──► Set Font Size = 13; Set Color (1,1,1,1) on row label       │
            └── False ─► (keep defaults)                                             │
    │                                                                                 │
    ▼                                                                                 │
[Add Child] ◄── GET LogScrollBox  Content ◄── ref ◄──────────────────────────────────┘
    │
    ▼
[Scroll To End] ◄── GET LogScrollBox

[Set Visibility] ◄── GET ScrollUpButton   ◄── b Can Scroll Up   ? Visible : Hidden
[Set Visibility] ◄── GET ScrollDownButton ◄── b Can Scroll Down ? Visible : Hidden
```

**STEP B — OnScrollStateChanged(bCanScrollUp, bCanScrollDown)**
- **Event** `OnScrollStateChanged`
- **Set Visibility** `ScrollUpButton` ← `bCanScrollUp ? Visible : Hidden`
- **Set Visibility** `ScrollDownButton` ← `bCanScrollDown ? Visible : Hidden`
- Branch on `bCanScrollDown == false` (at bottom): **Set Visibility** `ScrollToNewestButton` ← Collapsed
- Branch on `bCanScrollDown == true` (scrolled away): **Set Visibility** `ScrollToNewestButton` ← Visible

```
Event: OnScrollStateChanged (BIE)
  │ b Can Scroll Up  │ b Can Scroll Down
  │
  ├── [Set Visibility] ◄── GET ScrollUpButton   ◄── b Can Scroll Up   ? Visible : Hidden
  ├── [Set Visibility] ◄── GET ScrollDownButton ◄── b Can Scroll Down ? Visible : Hidden
  │
  └── [Branch] ◄── b Can Scroll Down
          ├── True  ──► GET ScrollToNewestButton ──► [Set Visibility = Visible]
          └── False ─► GET ScrollToNewestButton ──► [Set Visibility = Collapsed]
```

**Wire scroll buttons:**
- `ScrollUpButton` → **On Clicked** → **Notify Scroll Up** (callable)
- `ScrollDownButton` → **On Clicked** → **Notify Scroll Down** (callable)
- `ScrollToNewestButton` → **On Clicked** → **Notify Scroll To Newest** (callable)

---

## Part 9 — Zone, Transition & Navigation Widgets

### VZoneTransitionWidget

**Blueprint class:** `BP_VZoneTransitionWidget`  
**Lifecycle:** `PopulateDisplayData()` → `BeginFadeOut()` → (streaming) → `BeginFadeIn()` → `OnTransitionComplete` → `RemoveFromParent()`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░  [Kingdom Icon]  ░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░  The Hush Depths ░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░   Rimvael        ░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 90)
 └─ [Image] FadeOverlay  (fill — Brush: solid black — Opacity bound to GetFadeAlpha())
 └─ [Vertical Box] ZoneInfoPanel  (center — anchored 0.5,0.5 — pos -300,-80 — size 600×160
 │                                  Visibility bound to ShouldShowText())
 │   ├─ [Image] KingdomBannerIcon  (center — size 64×64 — brush from GetKingdomDisplayData().KingdomIcon)
 │   ├─ [Text Block] ZoneNameLabel  (center — font MedievalHeader 32 — text from GetZoneName()
 │   │                               Opacity driven by GetTextDisplayProgress())
 │   └─ [Text Block] KingdomSubLabel  (center — font Body 14 — color light gray
 │                                     text from GetKingdomDisplayData().DisplayName)
 └─ [Image] LoadingSpinner  (anchor bottom-right — pos -48,-48 — size 32×32
                              Visibility bound to ShouldShowLoadingIndicator()
                              RenderTransformAngle driven by Event Tick in OnPhaseChanged)
```

**STEP A — OnScreenFullyBlack**
- **Event** `OnScreenFullyBlack`
- **Set Visibility** `ZoneInfoPanel` ← Hidden (zone name not shown while black — reveal happens in fade-in)
- Call any level streaming or zone loading here (in the outer Blueprint that owns this widget)

```
Event: OnScreenFullyBlack (BIE)
  │ (no params)
  │
  ▼
GET ZoneInfoPanel ──► [Set Visibility = Hidden]
(level streaming / zone load triggered here by owning Blueprint)
```

**STEP B — OnPhaseChanged(NewPhase)**
- **Event** `OnPhaseChanged` receives `NewPhase: EVZoneTransitionPhase`
- **Switch on EVZoneTransitionPhase**:
  - `FadingOut` → Play `Anim_FadeOut` (FadeOverlay opacity 0 → 1 over ~0.4 s)
  - `Loading` → **Set Visibility** `LoadingSpinner` ← Visible; SET `bSpinnerActive` ← true (Event Tick will rotate it)
  - `FadingIn` → **Set Visibility** `ZoneInfoPanel` ← Visible; Play `Anim_FadeIn` (FadeOverlay opacity 1 → 0 over ~0.6 s; ZoneInfoPanel text fades in with 0.2 s delay)
  - `Complete` → **Set Visibility** `LoadingSpinner` ← Hidden

**Variables to add:** `SpinnerAngle` (float), `bSpinnerActive` (bool), `SpinnerSpeed` (float, default `180.0` — degrees per second).

```
Event: OnPhaseChanged (BIE)
  │ New Phase (EVZoneTransitionPhase)
  │
  ▼
[Switch on EVZoneTransitionPhase]
    ├── FadingOut ──► [Play Animation] ◄── Anim_FadeOut
    │                 (FadeOverlay opacity 0→1 over 0.4 s)
    │
    ├── Loading   ──► GET LoadingSpinner ──► [Set Visibility = Visible]
    │                 SET bSpinnerActive ◄── true
    │
    ├── FadingIn  ──► GET ZoneInfoPanel ──► [Set Visibility = Visible]
    │                 [Play Animation] ◄── Anim_FadeIn
    │                 (FadeOverlay opacity 1→0 over 0.6 s;
    │                  ZoneInfoPanel opacity 0→1 starting at 0.2 s delay)
    │
    └── Complete  ──► GET LoadingSpinner ──► [Set Visibility = Hidden]

Event Tick (gate: bSpinnerActive):
  SET SpinnerAngle ← SpinnerAngle + (DeltaSeconds * SpinnerSpeed)
  [If SpinnerAngle > 360.0]: SET SpinnerAngle ← SpinnerAngle - 360.0
  GET LoadingSpinner ──► [Set Render Transform Angle] ◄── SpinnerAngle
```

**STEP C — OnTransitionComplete**
- **Event** `OnTransitionComplete`
- SET `bSpinnerActive` ← false
- **Remove From Parent**

```
Event: OnTransitionComplete (BIE)
  │ (no params)
  │
  ▼
SET bSpinnerActive ◄── false
    │
    ▼
[Remove From Parent]
```

---

### VLoadingScreenWidget

**Blueprint class:** `BP_VLoadingScreenWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  [Kingdom Background Art — full bleed]             │
│                                                    │
│              [Kingdom Icon 80×80]                  │
│              Entering Lumaveth                     │
│                                                    │
│   Tip: Resonance Magic bypasses elemental          │
│        resistances on Null-type foes.              │
│                                                    │
│  ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 95)
 └─ [Image] Background  (fill — Brush: kingdom art or solid black fallback)
 └─ [Vertical Box] ContentPanel  (center — anchored 0.5,0.5 — pos -360,-200 — size 720×400)
 │   ├─ [Image] KingdomBannerIcon  (center — size 80×80)
 │   ├─ [Text Block] DestinationLabel  (center — font MedievalHeader 28)
 │   └─ [Text Block] TipLabel  (center — font Body 13 — color light gray — AutoWrap=true — max size 640)
 └─ [Progress Bar] LoadProgressBar  (anchor bottom-fill — pos 0,-8 — size fill×6 — fill teal
                                      Percent bound to GetLoadProgressNormalized())
```

**STEP A — OnLoadReadyToClose**
- **Event** `OnLoadReadyToClose`
- Play `Anim_FadeOut` (Background + ContentPanel opacity 1 → 0 over ~0.5 s)
- **Bind** `Anim_FadeOut` → **On Animation Finished** → **Remove From Parent**

```
Event: OnLoadReadyToClose (BIE)
  │ (no params)
  │
  ▼
[Play Animation with Finished event] ◄── Anim_FadeOut
  (Background + ContentPanel Render Opacity 1→0 over 0.5 s)
    │ On Finished
    ▼
[Remove From Parent]
```

**STEP B — OnTipChanged(NewTip)**
- **Event** `OnTipChanged` receives `NewTip: FText`
- Play `Anim_TipFadeOut` on `TipLabel` (opacity 1 → 0 over 0.2 s)
- **Bind** `Anim_TipFadeOut` → **On Animation Finished** → **Set Text** `TipLabel` ← `NewTip` → Play `Anim_TipFadeIn` (opacity 0 → 1 over 0.3 s)

```
Event: OnTipChanged (BIE)
  │ New Tip (FText)
  │
  ▼
[Play Animation with Finished event] ◄── Anim_TipFadeOut
  (TipLabel Render Opacity 1→0 over 0.2 s)
    │ On Finished
    ▼
GET TipLabel ──► [Set Text] ◄── New Tip
    │
    ▼
[Play Animation] ◄── Anim_TipFadeIn
  (TipLabel Render Opacity 0→1 over 0.3 s)
```

> **Why fade out before Set Text:** If you set text while the label is visible you get a jarring pop. Fading out first, swapping text at opacity 0, then fading in gives a clean crossfade that works for any tip length.

---

### VChapterAnnouncementWidget

**Blueprint class:** `BP_VChapterAnnouncementWidget`  
**Lifecycle:** `BeginAnnouncement()` → tick phases automatically → `OnAnnouncementComplete` → `RemoveFromParent()`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░  [K] [K] [K] [K] [K] [K] [K] [K] [K]  ░░░░ │
│ ░░░░░░░░░░░░░░                     ░░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░    C H A P T E R  3  ░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░  The Waking Silence  ░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░  Into the Unknown   ░░░░░░░░░░░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 92)
 └─ [Image] FadeOverlay  (fill — Brush: solid black — Opacity bound to GetOverlayAlpha())
 └─ [Canvas Panel] ContentRoot  (fill — Visibility bound to ShouldShowContent())
 │   ├─ [Image] KingdomIcon0  (anchor center — pos -360,-80 — size 64×64
 │   │                          Opacity bound to GetIconAlpha() — brush from GetCurrentKingdomIconSet()[0])
 │   │   (... icons 1–8 arranged around center with radial offsets, same opacity binding)
 │   ├─ [Text Block] ChapterNumberLabel  (center — font MedievalNumber 64
 │   │                                    text from GetChapterNumberText()
 │   │                                    Opacity bound to GetNumberAlpha()
 │   │                                    color from GetChapterTextColor())
 │   ├─ [Text Block] ChapterTitleLabel  (center — pos 0,48 — font MedievalHeader 28
 │   │                                   text from GetChapterTitleText()
 │   │                                   Opacity bound to GetTitleAlpha())
 │   └─ [Text Block] ChapterSubtitleLabel  (center — pos 0,86 — font Body 16 — color amber
 │                                          text from GetChapterSubtitleText()
 │                                          Opacity bound to GetSubtitleAlpha())
 └─ [Progress Bar] SkipBar  (anchor bottom-fill — pos 0,-4 — size fill×4 — fill white
                              Percent bound to GetSkipProgress()
                              Visibility bound to ShouldShowSkipIndicator())
```

**STEP A — OnPhaseChanged(NewPhase)**
- **Event** `OnPhaseChanged` receives `NewPhase: EVAnnouncementPhase`
- **Switch on EVAnnouncementPhase**:
  - `FadeIn` → Play `Anim_AnnounceFadeIn` (overlay 1 → 0)
  - `IconReveal` → Play `Anim_IconsReveal` (icons scale from 0 + fade in)
  - `TitleReveal` → Play `Anim_TitleReveal` (NumberLabel + TitleLabel fade in sequentially)
  - `HoldPhase` → Play `Anim_TitleHold` (subtle pulse on title); show skip bar
  - `IconConverge` → Play `Anim_IconsConverge` (8 icons translate to center)
  - `FadeOut` → Play `Anim_AnnounceFadeOut` (entire ContentRoot + overlay fade to black)

```
Event: OnPhaseChanged (BIE)
  │ New Phase (EVAnnouncementPhase)
  │
  ▼
[Switch on EVAnnouncementPhase]
    ├── FadeIn       ──► [Play Animation] ◄── Anim_AnnounceFadeIn
    │                    (FadeOverlay opacity 1→0 over 0.5 s — reveals ContentRoot)
    ├── IconReveal   ──► [Play Animation] ◄── Anim_IconsReveal
    │                    (all 9 kingdom icons: Scale 0→1, Opacity 0→1, staggered 0.05 s each)
    ├── TitleReveal  ──► [Play Animation] ◄── Anim_TitleReveal
    │                    (ChapterNumberLabel opacity 0→1 at 0 s; TitleLabel opacity 0→1 at 0.15 s)
    ├── HoldPhase    ──► [Play Animation] ◄── Anim_TitleHold
    │                    (TitleLabel scale 1→1.02→1 looping)
    │                    GET SkipBar ──► [Set Visibility = Visible]
    ├── IconConverge ──► [Play Animation] ◄── Anim_IconsConverge
    │                    (all icons translate to center (0,0) over 0.8 s ease-in-cubic)
    └── FadeOut      ──► [Play Animation] ◄── Anim_AnnounceFadeOut
                         (ContentRoot + FadeOverlay opacity 1→0 over 0.6 s)
```

**STEP B — OnHoldPhaseBegin**
- **Event** `OnHoldPhaseBegin` (only fires on final chapter / Cascade intro)
- Play UMG Animation `Anim_HoldPhaseConverge` — create it in the Animations panel with 9 pairs of Render Translation X/Y tracks (one pair per kingdom icon), each going from 0,0 to the negative of that icon's radial offset (e.g. icon placed at +200,0 in the canvas gets a Render Translation X track from 0→-200 over 1.2 s); set curve type to Cubic (ease-in). When finished, play `Anim_FinalFlash`.

```
Event: OnHoldPhaseBegin (BIE)
  │ (no params — only fires on Cascade finale / last chapter)
  │
  ▼
[Play Animation with Finished event] ◄── Anim_HoldPhaseConverge
  (9 Render Translation X/Y tracks — each icon moves from 0,0 to -(its canvas radial offset) over 1.2 s, ease-in cubic)
    │ On Finished
    ▼
[Play Animation] ◄── Anim_FinalFlash
  (full screen white flash + all text scale-to-0 over 0.3 s)
```

> **To set up Anim_HoldPhaseConverge:** In the Animations panel, add the animation. Select each KingdomIcon widget, click **+ Track**, choose **Render Transform → Translation → X** (then Y). The canvas positions of the icons are fixed in the Designer — the tracks animate Render Translation as a RELATIVE offset from that position to 0. So if an icon sits at canvas position (200,0), its track goes X: 0→-200, Y: 0→0 to pull it to visual center.

**STEP C — OnAnnouncementComplete**
- **Event** `OnAnnouncementComplete`
- **Get Game Instance** → **Get Subsystem** `VAudioManager` → **Set Current Kingdom** ← `GetChapterData().KingdomID`
- **Remove From Parent**

```
Event: OnAnnouncementComplete (BIE)
  │ (no params)
  │
  ▼
[Get Game Instance] ──► [Get Subsystem: VAudioManager]
    │ Is Valid?
    ▼
[Set Current Kingdom]
  Target ◄── VAudioManager subsystem
  Kingdom ID ◄── [Get Chapter Data] (Pure on self) ──► [Break] ──► Kingdom ID
    │
    ▼
[Remove From Parent]
```

---

### VFastTravelWidget

**Blueprint class:** `BP_VFastTravelWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  FAST TRAVEL       Waystone Charges: 4 / 6   │  │
│  │  ─────────────────────────────────────────   │  │
│  │  ▶ Firstaria — Market Square                 │  │
│  │    Tidegate — The Docks                      │  │
│  │    Maulvast — Ember Gate                     │  │
│  │    Dawnmere — Grove Entrance                 │  │
│  │    Fraterna — Guildhouse Steps               │  │
│  │                                              │  │
│  │    ┌ Travel to Tidegate? (1 Charge) ──────┐  │  │
│  │    │       [ CONFIRM ]  [ CANCEL ]        │  │  │
│  │    └──────────────────────────────────────┘  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Border] PanelFrame  (center — anchored 0.5,0.5 — pos -440,-300 — size 880×600 — brush dark panel)
     └─ [Vertical Box]
         ├─ [Text Block] TitleLabel  (center — font MedievalHeader 22 — text "Fast Travel")
         ├─ [Horizontal Box] ChargesRow  (height 24 — Visibility: Visible unless bInnFreeTravel)
         │   ├─ [Text Block] "Waystone Charges:"
         │   └─ [Text Block] ChargesLabel  (bound to GetCurrentCharges() / GetMaxCharges())
         ├─ [Scroll Box] DestinationList  (fill — populated by PopulateDestinationList BIE)
         │   └─ (WBP_FastTravelRow widgets added dynamically)
         └─ [Border] ConfirmPanel  (fill — Visibility: Collapsed by default)
             └─ [Vertical Box]
                 ├─ [Text Block] ConfirmZoneLabel  (center — font Body 18)
                 ├─ [Text Block] CostLabel  (center — font Body 14 — "Free" or "1 Charge")
                 ├─ [Button] ConfirmButton  → OnClicked → ConfirmTravel(SelectedZoneID)
                 └─ [Button] CancelButton  → OnClicked → DismissConfirmationPanel()
```

**STEP A — PopulateDestinationList BIE**
- **Event** `PopulateDestinationList` (BIE — fires after Open / OpenFromInn)
- **Get** `CachedDestinations` (TArray<FVFastTravelEntry>)
- **Clear Children** `DestinationList`
- **For Each Loop** `CachedDestinations`:
  - **Create Widget** `WBP_FastTravelRow` → **Set Entry Data** ← current element
  - **Bind** row's `OnRowClicked` → **Get Game Instance** → **Cast** → call `NotifyDestinationSelected(EntryID)` on this widget (drives `OnDestinationSelected` delegate → `ShowConfirmationPanel`)
  - **Add Child** `DestinationList` ← new row
- Branch on `bInnFreeTravel`: **Set Visibility** `ChargesRow` ← Hidden

```
Event: PopulateDestinationList (BIE)
  │ (no params — reads CachedDestinations)
  │
  ▼
GET DestinationList ──► [Clear Children]

[For Each Loop] ◄── GET CachedDestinations (TArray<FVFastTravelEntry>)
    │ Loop Body — Array Element (FVFastTravelEntry)
    ▼
[Create Widget: WBP_FastTravelRow]  ──────────────────────────────────────────────────►┐
    │ exec                                                                              │ ref
    ▼                                                                                   │
[Set Entry Data]  Target ◄── ref  Entry ◄── Array Element ◄──────────────────────────-┘
    │
    ▼
[Bind Event to OnRowClicked]  Target ◄── ref
    │ On Clicked ──► [Notify Destination Selected]
    │                   Target ◄── self (this widget)
    │                   Entry ID ◄── Array Element.ZoneID
    │
    ▼
[Add Child] ◄── GET DestinationList  Content ◄── ref

(Completed)
    │
    ▼
[Branch] ◄── GET bInnFreeTravel (BlueprintReadOnly)
    └── True ──► GET ChargesRow ──► [Set Visibility = Hidden]
```

**STEP B — ShowConfirmationPanel BIE (Entry)**
- **Event** `ShowConfirmationPanel` receives `Entry: FVFastTravelEntry`
- Store `Entry.ZoneID` in local variable `SelectedZoneID`
- **Set Text** `ConfirmZoneLabel` ← `Entry.DisplayName`
- **Set Text** `CostLabel` ← `bInnFreeTravel ? "Free" : "1 Waystone Charge"`
- **Set Visibility** `ConfirmPanel` ← Visible
- Play `Anim_ConfirmSlideIn`

```
Event: ShowConfirmationPanel (BIE)
  │ Entry (FVFastTravelEntry)
  │
  ▼
Entry ──► [Break FVFastTravelEntry]
    │  Zone ID  │  Display Name
    │
    ├── SET SelectedZoneID ◄── Zone ID  (local variable — read by ConfirmButton OnClicked)
    │
    ├── GET ConfirmZoneLabel ──► [Set Text] ◄── Display Name
    │
    ├── [Branch] ◄── GET bInnFreeTravel
    │       ├── True  ──► GET CostLabel ──► [Set Text ("Free")]
    │       └── False ─► GET CostLabel ──► [Set Text ("1 Waystone Charge")]
    │
    ├── GET ConfirmPanel ──► [Set Visibility = Visible]
    └── ──► [Play Animation] ◄── Anim_ConfirmSlideIn
```

**STEP C — DismissConfirmationPanel BIE**
- **Event** `DismissConfirmationPanel`
- Play `Anim_ConfirmSlideOut`
- **Bind** Finished → **Set Visibility** `ConfirmPanel` ← Collapsed

```
Event: DismissConfirmationPanel (BIE)
  │ (no params)
  │
  ▼
[Play Animation with Finished event] ◄── Anim_ConfirmSlideOut
    │ On Finished
    ▼
GET ConfirmPanel ──► [Set Visibility = Collapsed]
```

---

### VMinimapWidget

**Blueprint class:** `BP_VMinimapWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                        ┌────────┐  │
│                                        │  N ↑   │  │
│                                        │  ·     │  │
│                                        │  ●  ·  │  │
│                                        │·    ◆  │  │
│                                        │  HUS   │  │
│                                        └────────┘  │
│                                                    │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor top-right — pos -8,8 — size 200×200 — ZOrder 10)
 └─ [Image] MinimapBackground  (fill — Brush: circle mask dark panel — Opacity 0.75)
 └─ [Canvas Panel] MarkerContainer  (fill — clip content: true)
 │   └─ (marker dots added/moved dynamically — see STEP B)
 └─ [Image] PlayerDotCenter  (anchor center — pos -6,-6 — size 12×12 — Brush: white circle)
 └─ [Image] NorthIndicator  (anchor top-center — pos -4,4 — size 8×8 — Brush: "N" arrow)
 └─ [Text Block] ZoneAbbrevLabel  (anchor bottom-left — pos 4,-4 — font Body 10 — color light gray)
 └─ [Image] TimeOfDayTint  (fill — Brush: gradient circle — color blend from GetNormalizedTimeOfDay()
                             Blend Mode: Multiply — Opacity 0.3)
```

**STEP A — OnMinimapVisibilityChanged(bNowVisible)**
- **Event** `OnMinimapVisibilityChanged`
- Branch `bNowVisible`:
  - True → Play `Anim_MinimapFadeIn` (root Canvas Panel opacity 0 → 1 over 0.2 s)
  - False → Play `Anim_MinimapFadeOut` → **Bind** Finished → **Set Visibility** Self ← Hidden

```
Event: OnMinimapVisibilityChanged (BIE)
  │ b Now Visible (bool)
  │
  ▼
[Branch] ◄── b Now Visible
    ├── True  ──► [Play Animation] ◄── Anim_MinimapFadeIn
    │              (root Canvas Panel Render Opacity 0→1 over 0.2 s)
    └── False ─► [Play Animation with Finished event] ◄── Anim_MinimapFadeOut
                     │ On Finished
                     ▼
                 self ──► [Set Visibility = Hidden]
```

**STEP B — OnMinimapTick (called each frame from Event Tick)**
- **Event** `OnMinimapTick` (BIE — called from NativeConstruct's Tick binding)
- **For Each** marker in `GetRegisteredMarkers()`:
  - **World To Minimap Position** ← marker.WorldPos → `MapPos: FVector2D`
  - Branch on **Is Position In Minimap Range** ← marker.WorldPos:
    - True: find cached `WBP_MinimapMarker` by MarkerID → **Set Visibility** Visible → **Slot as Canvas Panel Slot** → **Set Position** ← `MapPos`
    - False: **Set Visibility** Hidden (marker exits minimap circle — show compass arrow instead)
- Update **RenderTransformAngle** on `NorthIndicator` ← negate player yaw (keeps N pointing up)
- **Set Brush Color** `TimeOfDayTint` ← interpolate day/night gradient using `GetNormalizedTimeOfDay()`

```
Event: OnMinimapTick (BIE — called each frame)
  │ (no params)
  │
  ▼
[Get Registered Markers] (Pure) ──► markers array
[For Each Loop] ◄── markers
    │ Loop Body — Array Element (FVMinimapMarker)
    ▼
Array Element ──► [World To Minimap Position] (Pure) ◄── Array Element.WorldPos ──► MapPos (FVector2D)
                  [Is Position In Minimap Range] (Pure) ◄── Array Element.WorldPos ──► bool
[Branch] ◄── bool
    ├── True  ──►  GET CachedMarkerWidgets ── [Find (MarkerID)] ──► marker widget ref
    │              [Is Valid] ◄── marker widget ref
    │                  └── Is Valid ──►
    │                         [Set Visibility = Visible] on marker widget
    │                         [Slot as Canvas Panel Slot] ◄── marker widget ──► [Set Position] ◄── MapPos
    └── False ─►  GET CachedMarkerWidgets ── [Find (MarkerID)] ──► marker widget ref
                  [Set Visibility = Hidden] on marker widget

(Completed)
    │
    ▼
[Get Player Pawn] ──► [Get Actor Rotation] ──► Yaw
[Negate (float)] ◄── Yaw ──► [Set Render Transform Angle] ◄── GET NorthIndicator

[Get Normalized Time Of Day] (Pure) ──► day_t (0.0=midnight, 0.5=noon, 1.0=midnight)
[Lerp (Linear Color)] ◄── night color / day color / day_t ──► [Set Brush Color] ◄── GET TimeOfDayTint
```

**STEP C — OnKingdomChanged(NewKingdomID, TargetTint)**
- **Event** `OnKingdomChanged`
- Use Event Tick to lerp minimap background color over 1.0 s.
- **Set Text** `ZoneAbbrevLabel` ← abbreviation for NewKingdomID (use a local function that maps FName → 3-letter code)

**Variables to add:** `TintStart` (LinearColor), `TintTarget` (LinearColor), `TintElapsed` (float), `TintDuration` (float, default `1.0`), `bTinting` (bool).

```
Event: OnKingdomChanged (BIE)
  │ New Kingdom ID (FName)  │ Target Tint (FLinearColor)
  │
  ▼
SET TintStart  ◄── [Get Brush Color] ◄── GET MinimapBackground  (capture current color)
SET TintTarget ◄── Target Tint
SET TintElapsed ◄── 0.0
SET bTinting   ◄── true

[Get Zone Abbreviation (local Pure)] ◄── New Kingdom ID ──► 3-letter FText
    ──► [Set Text] ◄── GET ZoneAbbrevLabel

Event Tick (gate: bTinting):
  SET TintElapsed ← TintElapsed + DeltaSeconds
  Alpha ← Clamp(TintElapsed / TintDuration, 0.0, 1.0)
  [Lerp (Linear Color)] A=TintStart  B=TintTarget  Alpha ──► [Set Brush Color] ◄── GET MinimapBackground
  Alpha >= 1.0 → SET bTinting ← false
```

---

## Part 10 — Menu & UI Screen Widgets

### VMainMenuWidget

**Blueprint class:** `BP_VMainMenuWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  [Background Kingdom Art]                          │
│                                                    │
│  [VAL'RUUN logo]   [ NEW GAME  ]                   │
│                    [ CONTINUE  ]                   │
│                    [ LOAD GAME ]                   │
│                    [ SETTINGS  ]                   │
│                    [ QUIT      ]                   │
│                                          v1.0.0   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Image] Background  (fill — Brush: kingdom splash art or solid dark)
 └─ [Vertical Box] ButtonPanel  (anchor center-left — pos 160,-140 — size 280×360)
 │   ├─ [Button] NewGameButton   → OnClicked → OnNewGamePressed()
 │   ├─ [Button] ContinueButton  → OnClicked → OnContinuePressed() — Is Enabled: from bHasAnySave
 │   ├─ [Button] LoadGameButton  → OnClicked → OnLoadGamePressed()
 │   ├─ [Button] SettingsButton  → OnClicked → OnSettingsPressed()
 │   └─ [Button] QuitButton      → OnClicked → OnQuitPressed()
 └─ [Image] LogoImage  (anchor top-center — pos -200,40 — size 400×120 — Brush: game logo)
 └─ [Text Block] VersionLabel  (anchor bottom-right — pos -8,-8 — font Body 10 — color gray)
```

**STEP A — OnSaveStateChecked(bHasSave)**
- **Event** `OnSaveStateChecked` receives `bHasSave: bool`
- **Set Is Enabled** `ContinueButton` ← `bHasSave`
- Branch on `bHasSave == false`: **Set Color** button text ← dim gray (visual cue that it's locked)

```
Event: OnSaveStateChecked (BIE)
  │ bHasSave (bool)
  ▼
[Set Is Enabled] ◄── GET ContinueButton
  │ Is Enabled ◄── bHasSave
  ▼
[Branch] ◄── Condition: bHasSave == false
  │ True
  ▼
[Set Color and Opacity] ◄── GET ContinueButton child Text Block
  │ Color: LinearColor(0.35, 0.35, 0.35, 0.6)   ← dim gray tint
```
> **Why check false path:** `Set Is Enabled` blocks interaction but doesn't dim the label automatically — the extra color call is the player-facing signal that Continue is unavailable on a fresh install.

**STEP B — OpenSaveLoadScreen BIE**
- **Event** `OpenSaveLoadScreen`
- **Create Widget** `BP_VSaveLoadWidget` → cast → **Set Mode** ← Load
- **Add To Viewport** ← ZOrder 50 (above main menu)

```
Event: OpenSaveLoadScreen (BIE)
  ▼
[Create Widget] ◄── Class: BP_VSaveLoadWidget  ◄── Outer: Self
  │ Return Value
  ▼
[Cast to BP_VSaveLoadWidget]
  │ As BP_VSaveLoadWidget
  ▼
[Set Mode] ◄── Mode: Load          ← EVSaveLoadMode::Load
  ▼
[Add To Viewport] ◄── ZOrder: 50
```
> **To tweak:** ZOrder 50 places the save screen above the main menu (assumed ZOrder 0). Raise to 55 if any other widget overlaps it.

**STEP C — OpenSettingsScreen BIE**
- **Event** `OpenSettingsScreen`
- **Create Widget** `BP_VSettingsWidget`
- **Add To Viewport** ← ZOrder 50

```
Event: OpenSettingsScreen (BIE)
  ▼
[Create Widget] ◄── Class: BP_VSettingsWidget  ◄── Outer: Self
  │ Return Value
  ▼
[Add To Viewport] ◄── ZOrder: 50
```

---

### VPauseMenuWidget

**Blueprint class:** `BP_VPauseMenuWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  ┌────────────────┐  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  │  [ RESUME    ] │  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  │  [ SAVE GAME ] │  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  │  [ LOAD GAME ] │  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  │  [ SETTINGS  ] │  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  │  [ QUIT MENU ] │  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░  └────────────────┘  ░░░░░░░░░░░░░░░░░░░░░░░░░░ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Image] BackgroundBlur  (fill — BackgroundBlur kernel 8 — Color black 60%)
 └─ [Border] MenuPanel  (anchor center-left — pos 48,-160 — size 280×320 — brush dark panel)
     └─ [Vertical Box]  (padding 12)
         ├─ [Button] ResumeButton    → OnClicked → OnResumePressed()
         ├─ [Button] SaveGameButton  → OnClicked → OnSaveGamePressed()
         ├─ [Button] LoadGameButton  → OnClicked → OnLoadGamePressed()
         ├─ [Button] SettingsButton  → OnClicked → OnSettingsPressed()
         └─ [Button] QuitToMenuButton → OnClicked → OnQuitToMenuPressed()
 └─ [Border] UnsavedDialog  (center — size 480×200 — Visibility: Collapsed — brush dark modal)
     └─ [Vertical Box]
         ├─ [Text Block] "You have unsaved progress. Save before leaving?"
         ├─ [Button] SaveBeforeQuitButton  → OnClicked → SaveAndReturnToMenu()
         ├─ [Button] DontSaveButton  → OnClicked → ReturnToMenuWithoutSaving()
         └─ [Button] CancelDialogButton  → OnClicked → Set Visibility UnsavedDialog ← Collapsed
```

**STEP A — ShowUnsavedChangesDialog BIE**
- **Event** `ShowUnsavedChangesDialog`
- **Set Visibility** `UnsavedDialog` ← Visible
- **Set Keyboard Focus** `SaveBeforeQuitButton`
- Play `Anim_DialogFadeIn`

```
Event: ShowUnsavedChangesDialog (BIE)
  ▼
[Set Visibility] ◄── GET UnsavedDialog
  │ Visibility: Visible
  ▼
[Set Keyboard Focus] ◄── GET SaveBeforeQuitButton
  ▼
[Play Animation] ◄── Anim_DialogFadeIn
```
> **Why Set Keyboard Focus:** Moves gamepad/keyboard focus to the Safe choice (Save) so accidentally pressing confirm doesn't quit without saving.

**STEP B — OpenSaveScreen / OpenLoadScreen / OpenSettingsScreen BIEs**
- All three follow the same pattern: **Create Widget** (respective class) → **Add To Viewport** ZOrder 45 → optionally pass mode (Save/Load)

```
Event: OpenSaveScreen (BIE)            Event: OpenLoadScreen (BIE)
  ▼                                       ▼
[Create Widget] ◄── BP_VSaveLoadWidget  [Create Widget] ◄── BP_VSaveLoadWidget
  │ Return Value                           │ Return Value
  ▼                                       ▼
[Cast to BP_VSaveLoadWidget]            [Cast to BP_VSaveLoadWidget]
  ▼                                       ▼
[Set Mode] ◄── Save                    [Set Mode] ◄── Load
  ▼                                       ▼
[Add To Viewport] ZOrder: 45           [Add To Viewport] ZOrder: 45

──────────────────────────────────────────────────────

Event: OpenSettingsScreen (BIE)
  ▼
[Create Widget] ◄── BP_VSettingsWidget
  │ Return Value
  ▼
[Add To Viewport] ◄── ZOrder: 45
```
> **To tweak:** Pause menu ZOrder 45 keeps save/settings below Pause itself (if Pause is 50). Adjust all three together if you change the pause overlay ZOrder.

---

### VSaveLoadWidget

**Blueprint class:** `BP_VSaveLoadWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  SAVE GAME                                   │  │
│  │  ─────────────────────────────────────────   │  │
│  │  Slot 1 — Chapter 3 · The Hush  Lv11  2h30m │  │
│  │  Slot 2 — Chapter 2 · Tidegate  Lv8   1h05m │  │
│  │  Slot 3 — [EMPTY]                            │  │
│  │  Auto  — Chapter 3 · Aethori    Lv11  2h28m │  │
│  │                                              │  │
│  │                                  [ CANCEL ]  │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Image] Overlay  (fill — brush black 50%)
 └─ [Border] SlotPanel  (center — anchored 0.5,0.5 — pos -320,-220 — size 640×440 — brush dark panel)
     └─ [Vertical Box]  (padding 16)
         ├─ [Text Block] ModeLabel  (center — font Body Bold 18 — "Save Game" or "Load Game")
         ├─ [Scroll Box] SlotList  (fill — max 4 slots)
         │   └─ (WBP_SaveSlotRow × 4 — populated by PopulateSlots BIE)
         └─ [Button] CancelButton → OnClicked → OnCancelPressed()
 └─ [Border] ConfirmDialog  (center — size 480×160 — Visibility: Collapsed)
     └─ [Vertical Box]
         ├─ [Text Block] ConfirmLabel  ("Overwrite slot X?" / "Delete slot X?")
         ├─ [Button] YesButton  → OnClicked → ConfirmOverwrite(PendingSlotIndex) or ConfirmDeleteSlot(PendingSlotIndex)
         └─ [Button] NoButton   → OnClicked → Set Visibility ConfirmDialog ← Collapsed
```

**STEP A — PopulateSlots BIE (Slots)**
- **Event** `PopulateSlots` receives `Slots: TArray<FVSaveSlotDisplayData>`
- **Clear Children** `SlotList`
- **For Each Loop** `Slots` (index 0–3):
  - **Create Widget** `WBP_SaveSlotRow` → **Set Slot Data** ← element, index
  - Branch on save mode: **Bind** row's `OnSaveClicked` → `OnSlotSelectedForSave(SlotIndex)`; **Bind** `OnLoadClicked` → `OnSlotSelectedForLoad(SlotIndex)`; **Bind** `OnDeleteClicked` → `OnDeleteSlotPressed(SlotIndex)`
  - **Add Child** `SlotList` ← new row

```
Event: PopulateSlots (BIE)
  │ Slots: TArray<FVSaveSlotDisplayData>
  ▼
[Clear Children] ◄── GET SlotList
  ▼
[For Each Loop] ◄── Slots
  │ Array Element (FVSaveSlotDisplayData)   Loop Body
  │ Array Index
  ▼
[Create Widget] ◄── Class: WBP_SaveSlotRow  ◄── Outer: Self
  │ Return Value
  ▼
[Set Slot Data] ◄── SlotData: Array Element  ◄── SlotIndex: Array Index
  ▼
[Promote Array Index to local var CapturedIndex]    ← capture before bind closure
  ▼
[Bind Event to OnSaveClicked]  ◄── Event: Custom Event → OnSlotSelectedForSave(CapturedIndex)
[Bind Event to OnLoadClicked]  ◄── Event: Custom Event → OnSlotSelectedForLoad(CapturedIndex)
[Bind Event to OnDeleteClicked]◄── Event: Custom Event → OnDeleteSlotPressed(CapturedIndex)
  ▼
[Add Child] ◄── GET SlotList  ◄── Content: widget ref
```
> **Why capture index:** Blueprint For Each loops reuse a single index variable — binding the event directly to `Array Index` without capturing means all 4 delegates end up pointing at index 3. Promote to a new local variable per iteration to fix this.

**STEP B — ShowOverwriteConfirmation BIE / ShowDeleteConfirmation BIE**
- Both events set `PendingSlotIndex` local variable ← `SlotIndex`
- **Set Text** `ConfirmLabel` ← appropriate message
- Wire `YesButton` → correct callable (Overwrite or Delete)
- **Set Visibility** `ConfirmDialog` ← Visible; Play `Anim_DialogSlideIn`

```
Event: ShowOverwriteConfirmation (BIE)       Event: ShowDeleteConfirmation (BIE)
  │ SlotIndex (int32)                           │ SlotIndex (int32)
  ▼                                             ▼
SET PendingSlotIndex ◄── SlotIndex           SET PendingSlotIndex ◄── SlotIndex
  ▼                                             ▼
[Format Text]                                [Format Text]
  "Overwrite Slot {0}?"                        "Delete Slot {0}? This cannot be undone."
  Argument 0 ◄── SlotIndex + 1                 Argument 0 ◄── SlotIndex + 1
  ▼                                             ▼
[Set Text] ◄── GET ConfirmLabel              [Set Text] ◄── GET ConfirmLabel
  ▼                                             ▼
[Bind Event to OnClicked YesButton]          [Bind Event to OnClicked YesButton]
  ──► ConfirmOverwrite(PendingSlotIndex)         ──► ConfirmDeleteSlot(PendingSlotIndex)
  ▼                                             ▼
[Set Visibility] ◄── GET ConfirmDialog       [Set Visibility] ◄── GET ConfirmDialog
  Visibility: Visible                           Visibility: Visible
  ▼                                             ▼
[Play Animation] ◄── Anim_DialogSlideIn      [Play Animation] ◄── Anim_DialogSlideIn
```
> **Why re-bind YesButton each time:** Both Overwrite and Delete share the same YesButton; the binding is replaced on each call so it always calls the correct action for the current dialog type.

**STEP C — OnSaveSuccess / OnSaveFailed BIEs**
- `OnSaveSuccess`: **Set Text** `ModeLabel` ← `"Saved!"` for 1.5 s (use **Delay** node) → restore original label
- `OnSaveFailed`: Play `Anim_ErrorShake` on `SlotPanel`; **Set Text** `ModeLabel` ← `"Save Failed"` briefly

```
Event: OnSaveSuccess (BIE)              Event: OnSaveFailed (BIE)
  │ SlotIndex (int32)                     │ SlotIndex (int32)
  ▼                                       ▼
[Set Text] ◄── GET ModeLabel            [Play Animation] ◄── Anim_ErrorShake  (target SlotPanel)
  Text: "Saved!"                           ▼
  ▼                                     [Set Text] ◄── GET ModeLabel
[Delay] ◄── Duration: 1.5               Text: "Save Failed"
  ▼                                       ▼
[Set Text] ◄── GET ModeLabel            [Delay] ◄── Duration: 2.0
  Text: "Save Game" / "Load Game"          ▼
  (restore based on current mode)        [Set Text] ◄── GET ModeLabel
                                           Text: (restore original mode label)
```
> **To tweak:** The 1.5 s success hold and 2.0 s error hold are adjustable. Keep success shorter (feedback is positive) and error longer (player needs time to read it).

---

### VSettingsWidget

**Blueprint class:** `BP_VSettingsWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌─────────────────────────────────────────────┐   │
│  │ Settings                                    │   │
│  │ ┌──────────┬──────────────────────────────┐ │   │
│  │ │ Gameplay │ Difficulty:                  │ │   │
│  │ │ Display  │  ○ Easy  ● Normal  ○ Hard    │ │   │
│  │ │ Speed    │ Day Length:  ○ 24m  ○ 48m    │ │   │
│  │ │          │ Combat Speed: 1×  1.5×  2×   │ │   │
│  │ │          │ Subtitles: [✓]               │ │   │
│  │ └──────────┴──────────────────────────────┘ │   │
│  │            [ APPLY ]        [ CANCEL ]       │   │
│  └─────────────────────────────────────────────┘   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Image] Overlay  (fill — brush black 60%)
 └─ [Border] SettingsPanel  (center — anchored 0.5,0.5 — pos -480,-300 — size 960×600 — brush dark panel)
     └─ [Vertical Box]
         ├─ [Text Block] "Settings"  (center — font MedievalHeader 24)
         ├─ [Horizontal Box]  (fill)
         │   ├─ [Scroll Box] SettingsList  (size 300×480 — tab-like section list)
         │   └─ [Canvas Panel] SettingsContent  (fill — content swaps per section)
         │       (each section is its own child panel, only one Visible at a time)
         │       ├─ [Border] GameplaySection  (contains Difficulty radio buttons, Day Length, etc.)
         │       ├─ [Border] DisplaySection  (contains Colorblind Mode, Text Size, Subtitles, etc.)
         │       └─ [Border] SpeedSection  (contains Combat/Dialogue/Overworld/Cutscene speed toggles)
         └─ [Horizontal Box] ButtonRow  (height 48)
             ├─ [Button] ApplyButton  → OnClicked → ApplyAndSave()
             └─ [Button] CancelButton → OnClicked → RevertChanges()
```

**STEP A — PopulateControls BIE (CurrentSettings)**
- **Event** `PopulateControls` receives `CurrentSettings: FVSettingsSaveData`
- **Break FVSettingsSaveData** → individual fields
- Set each control to match current settings:
  - Difficulty → **Set active radio** to CurrentSettings.Difficulty (Switch on EVDifficulty)
  - Colorblind → **Set Selection** combo box ← CurrentSettings.ColorblindMode
  - Text Size → **Set active radio** ← CurrentSettings.TextSize
  - Subtitles → **Set Is Checked** checkbox ← CurrentSettings.bSubtitlesEnabled
  - Reduced VFX → **Set Is Checked** ← CurrentSettings.bReducedVFX
  - Speed buttons → match all four speed values to their toggles

```
Event: PopulateControls (BIE)
  │ CurrentSettings: FVSettingsSaveData
  ▼
[Break FVSettingsSaveData]
  │ Difficulty  │ ColorblindMode  │ TextSize  │ bSubtitlesEnabled
  │ bReducedVFX │ CombatSpeed     │ DialogueSpeed │ OverworldSpeed │ CutsceneSpeed
  │
  ├──► [Switch on EVDifficulty] ◄── Difficulty
  │       WovenPath ──► [Set Button Active style] ◄── GET DiffBtn_Easy
  │       Unveiled  ──► [Set Button Active style] ◄── GET DiffBtn_Normal
  │       Nullborn  ──► [Set Button Active style] ◄── GET DiffBtn_Hard
  │
  ├──► [Set Selected Option] ◄── GET ColorblindComboBox  ◄── Option: ColorblindMode as string
  │
  ├──► [Set Is Checked] ◄── GET SubtitlesCheckBox  ◄── Is Checked: bSubtitlesEnabled
  ├──► [Set Is Checked] ◄── GET ReducedVFXCheckBox ◄── Is Checked: bReducedVFX
  │
  └──► (repeat Switch → Set Active for TextSize, then for each speed group)
       [Switch on float] ◄── CombatSpeed
           1.0 ──► activate CombatSpeedBtn_1x
           1.5 ──► activate CombatSpeedBtn_1_5x
           2.0 ──► activate CombatSpeedBtn_2x
           3.0 ──► activate CombatSpeedBtn_3x
       (same pattern for DialogueSpeed, OverworldSpeed, CutsceneSpeed)
```
> **Why Switch on EVDifficulty before setting radio buttons:** There is no "radio group" widget in UMG — each button manages its own active/inactive visual state. Switch routes to the single correct button rather than iterating all three and setting true/false.

**STEP B — OnSettingsApplied BIE**
- **Event** `OnSettingsApplied`
- **Remove From Parent** (BP_ Blueprint Classes have no UMG Animations panel — no fade animation possible here)

> **Note:** `BP_VSettingsWidget` was created via "right-click C++ class → Create Blueprint class", so it has no UMG Designer and no Animations tab. For a close fade, you would need to reparent it as a proper Widget Blueprint (`WBP_`) instead.

```
Event: OnSettingsApplied (BIE)
  ▼
[Remove From Parent]
```

**STEP C — OnSpeedSettingsReset BIE**
- **Event** `OnSpeedSettingsReset`
- **Set active toggle** each speed group ← 1× (Normal)
- Brief **Set Color** all speed buttons ← reset confirmation tint (flash white then back to default)

```
Event: OnSpeedSettingsReset (BIE)
  ▼
[Sequence]
  │ Then 0 ──► (activate 1× buttons for all 4 speed groups — same as PopulateControls speed block at 1.0)
  │             activate CombatSpeedBtn_1x
  │             activate DialogueSpeedBtn_1x
  │             activate OverworldSpeedBtn_1x
  │             activate CutsceneSpeedBtn_1x
  │
  │ Then 1 ──► [Set Color and Opacity] each of the 4 active 1× buttons ← white flash
  │             [Delay] ◄── 0.15 s
  │             [Set Color and Opacity] each button ◄── restore default active tint
```
> **To tweak:** The 0.15 s white flash is a subtle "reset acknowledged" cue. Remove the flash entirely if you prefer a quieter reset.

---

## Part 11 — Inn, Loot & Progression Widgets

### VInnRestSequenceWidget

**Blueprint class:** `BP_VInnRestSequenceWidget`  
**Lifecycle:** `BeginInnRest()` → player responses → notify functions → `OnSequenceComplete`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│ ░░░░░░  ┌──────────────────────────────────┐  ░░░░ │
│ ░░░░░░  │ Rest at Dawnrest Inn for 50g?    │  ░░░░ │
│ ░░░░░░  │                                  │  ░░░░ │
│ ░░░░░░  │  [ CONFIRM REST ]  [ CANCEL ]    │  ░░░░ │
│ ░░░░░░  └──────────────────────────────────┘  ░░░░ │
│ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │
│    (then blackout → campfire scene → party swap)   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 70)
 └─ [Image] BlackoutOverlay  (fill — Brush: solid black — Opacity 0 by default — animated by OnPlayRestAnimation)
 └─ [Border] CostDialog  (center — size 440×180 — Visibility: Collapsed)
 │   └─ [Vertical Box]
 │       ├─ [Text Block] CostPromptLabel  (e.g. "Rest at Dawnrest Inn for 50 Vethri?")
 │       ├─ [Button] ConfirmButton  → OnClicked → NotifyCostConfirmed()
 │       └─ [Button] CancelButton   → OnClicked → NotifyCostCancelled()
 └─ [Border] SaveOfferDialog  (center — size 380×160 — Visibility: Collapsed)
     └─ [Vertical Box]
         ├─ [Text Block] "Save your game?"
         ├─ [Button] SaveYesButton  → OnClicked → (save logic) → NotifySaveOfferComplete()
         └─ [Button] SaveNoButton   → OnClicked → NotifySaveOfferComplete()
```

**Key wiring notes:**
- `OnPlayRestAnimation` BIE: animate `BlackoutOverlay` opacity 0 → 1 over 0.5 s, hold 0.3 s, fade back 1 → 0; on fade-complete call `NotifyRestAnimationComplete()`
- `OnPlayCampfireScene` BIE: **Create Widget** `BP_VCampfireSceneWidget` → pass `SceneID` → **Add To Viewport** ZOrder 75 → bind `OnCampfireSceneClosed` → `NotifyCampfireSceneComplete()`
- `OnShowCompanionSwap` BIE: **Create Widget** `BP_VPartySwapWidget` → **Add To Viewport** ZOrder 72 → bind closed event → `NotifyCompanionSwapComplete()`
- `OnShowSaveOffer` BIE: **Set Visibility** `SaveOfferDialog` ← Visible; both buttons call `NotifySaveOfferComplete()`
- `OnSequenceComplete` BIE: **Remove From Parent** (BP_VInnRestSequenceWidget has no Animations panel — created from C++ class, not as a Widget Blueprint)

---

### VLootResultWidget

**Blueprint class:** `BP_VLootResultWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│              ┌──────────────────────────────────┐  │
│              │  LOOT                            │  │
│              │  ─────────────────────────────   │  │
│              │  [I] Hearthvial           ×2     │  │
│              │  [I] Iron Shard           ×3     │  │
│              │  [I] Nullspawn Scale      ×1     │  │
│              │  ─────────────────────────────   │  │
│              │  Total Gold: +280 g              │  │
│              │  Unveiled Marks: +1              │  │
│              │               [ CONTINUE ]       │  │
│              └──────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (center — anchored 0.5,0.5 — pos -300,-220 — size 600×440 — ZOrder 35)
 └─ [Border]  (fill — brush dark panel)
     └─ [Vertical Box]
         ├─ [Text Block] TitleLabel  (center — "Loot" / "Battle Results")
         ├─ [Scroll Box] LootRowsContainer  (fill — rows added by OnEntryAppended)
         ├─ [Horizontal Box] TotalsRow
         │   ├─ [Text Block] "Total Gil:" + GoldTotalLabel  (bound to GetDisplayTotalGold())
         │   └─ [Text Block] "Unveiled Marks:" + MarksLabel  (bound to GetDisplayTotalUnveiledMarks()
         │                                                     Visibility: Hidden when 0)
         └─ [Button] ContinueButton → OnClicked → OnContinuePressed()
```

**Key wiring notes:**
- `OnEntryAppended` BIE: **Create Widget** `WBP_LootRow` → set item name/icon/qty/rarity → **Add Child** `LootRowsContainer`; **Set Text** `GoldTotalLabel` ← `TotalGoldSoFar`
- `OnAllEntriesPopulated` BIE: **Set Is Enabled** `ContinueButton` ← true (no animation — BP_VLootResultWidget has no Animations panel)
- `OnLootResultDismissed` BIE: **Remove From Parent** (BP_VLootResultWidget has no Animations panel — created from C++ class, not as a Widget Blueprint)

---

### VLevelUpWidget

**Blueprint class:** `BP_VLevelUpWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│       ┌────────────────────────────────────────┐   │
│       │         L E V E L  U P !               │   │
│       │           Protagonist                  │   │
│       │             Level 12                   │   │
│       │  ────────────────────────────────────  │   │
│       │  ATK              +3                   │   │
│       │  MaxHP            +18                  │   │
│       │  New Skill: Parry Thrust               │   │
│       │                 [ CONTINUE ]           │   │
│       └────────────────────────────────────────┘   │
└────────────────────────────────────────────────────┘
```

**BIEs:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnLevelUpDataReady` | `(Result: FVLevelUpResult)` | Populate stat gain labels, new skills list; play entry animation |
| `OnDismissRequested` | `()` | C++ triggers auto-dismiss; Blueprint plays exit animation |

**Callable:** `OnContinuePressed()` — wire to Continue/Confirm button; feeds back to `VCombatRewardsWidget::NotifyXPBarComplete`.

**UMG Designer layout:**
```
[Canvas Panel]  (center — anchored 0.5,0.5 — pos -360,-260 — size 720×520 — ZOrder 40)
 └─ [Border]  (fill — brush dark panel with gold border)
     └─ [Vertical Box]
         ├─ [Text Block] LevelUpBanner  (center — font MedievalHeader 40 — "LEVEL UP!" — color gold)
         ├─ [Text Block] CharNameLabel  (center — font Body 16)
         ├─ [Text Block] NewLevelLabel  (center — font Body Bold 22 — "Level X")
         ├─ [Scroll Box] StatGainsContainer  (size fill×200 — stat gain rows built by OnLevelUpDataReady)
         ├─ [Text Block] NewSkillsLabel  (center — font Body 13 — color teal — Visibility: Collapsed if no new skills)
         └─ [Button] ContinueButton → OnClicked → OnContinuePressed()
```

**Key wiring notes:**
- `OnLevelUpDataReady` BIE: **Break FVLevelUpResult** → populate all labels; for each stat delta in `StatGains`, **Create Widget** `WBP_StatDeltaRow` → **Add Child** `StatGainsContainer`; if `NewSkillIDs.Num() > 0` → **Set Visibility** `NewSkillsLabel` ← Visible; **Set Text** ← comma-joined skill names; play `Anim_LevelUp` (banner scale-bounce + gold flash)
- `OnDismissRequested` BIE: Play `Anim_LevelUpDismiss` → **Remove From Parent**

---

### VStatBreakdownWidget

**Blueprint class:** `BP_VStatBreakdownWidget`  
**Used in:** VCharacterPageWidget stat rows

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  (inline below a tapped stat row in Character Page) │
│  ┌──────────────────────────────────────────────┐  │
│  │ ATK Breakdown: 78                            │  │
│  │  Base Growth            +62                  │  │
│  │  Lv20 Mastery (+15%)    +9                   │  │
│  │  Equipment (SteelBlade) +6                   │  │
│  │  Enchantment (Imprint)  +1                   │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor fill-horizontal — pos 0,0 — size fill×0 — expands on open — ZOrder inline with parent stat row)
 └─ [Border]  (fill — brush dark blue-gray panel — Padding 8)
     └─ [Vertical Box] BreakdownRowsContainer
         ├─ [Text Block] HeaderLabel  (font Body Bold 13 — e.g. "ATK Breakdown")
         └─ (FVStatBreakdownLine rows added dynamically — each is a Horizontal Box: SourceLabel + "+" + ValueLabel)
```

**Key wiring notes:**
- `OnBreakdownReady` BIE: **Set Text** `HeaderLabel` ← `StatName + ": " + FinalValue`; **Clear Children** container; **For Each** `Lines` → **Create Widget** `WBP_BreakdownRow` → populate SourceName, Delta, DeltaColor (green = buff, red = debuff) → **Add Child**; play `Anim_ExpandDown`
- `OnBreakdownCollapsed` BIE: play `Anim_CollapseUp` → when done set size-override to 0

---

## Part 12 — Crafting, Equipment & Party Widgets

### VCraftingWidget

**Blueprint class:** `BP_VCraftingWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  [ALCHEMY] [SMITHING] [ENHANCE]              │  │
│  │  ────────────────────────────────────────    │  │
│  │  ┌────────────────────┬─────────────────┐   │  │
│  │  │ Hearthvial x1      │ Hearthvial       │   │  │
│  │  │ Iron Blade x1      │  ──────────────  │   │  │
│  │  │ Flame Shard x2     │  Ember Root ×2   │   │  │
│  │  │                    │  Iron Ore   ×1   │   │  │
│  │  │                    │                  │   │  │
│  │  │                    │    [ CRAFT ]     │   │  │
│  │  └────────────────────┴─────────────────┘   │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Border] CraftingPanel  (fill — anchor center — pos -560,-320 — size 1120×640 — brush dark panel)
     └─ [Vertical Box]
         ├─ [Horizontal Box] TabRow  (height 40)
         │   ├─ [Button] AlchemyTab  → OnClicked → SwitchDisciplineTab(Alchemy)
         │   ├─ [Button] SmithingTab → OnClicked → SwitchDisciplineTab(Smithing)
         │   └─ [Button] EnhanceTab  → OnClicked → SwitchDisciplineTab(Enhancement)
         └─ [Horizontal Box] ContentRow  (fill)
             ├─ [Scroll Box] RecipeList  (size 340×fill — populated by OnRecipeListReady)
             ├─ [Border] DetailPanel  (size 400×fill — populated by OnRecipeDetailReady)
             │   └─ [Vertical Box]
             │       ├─ [Text Block] RecipeNameLabel
             │       ├─ (ingredient rows: name + qty + have/need indicator)
             │       └─ [Button] CraftButton → OnClicked → NotifyCraftPressed()
             └─ [Border] EnhancePanel  (size 380×fill — Visibility: Collapsed — shown by OnEnhancementTabOpened)
```

**Key wiring notes:**
- `OnRecipeListReady` BIE: **Clear Children** `RecipeList`; **For Each** `Recipes` → **Create Widget** `WBP_RecipeRow` → **Bind** `OnRowClicked` → `NotifyRecipeSelected(RecipeID)` → **Add Child**
- `OnCraftSuccess` BIE: play `Anim_CraftFlash`; delay 0.3 s → re-call `OpenCrafting(CachedChar)` to refresh
- `OnCraftFailed` BIE: **Set Text** error toast label ← `Reason`; play `Anim_FailShake` on `CraftButton`; auto-clear after 2 s

---

### VEquipmentWidget

**Blueprint class:** `BP_VEquipmentWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────┬──────────────────┬──────────────┐    │
│  │ [Wpn0 ↑] │ SteelBlade Lv1   │ ATK  62 → 78 │    │
│  │ [Wpn1  ] │ IronBlade Lv1    │ DEF   4 → 4  │    │
│  │ [Access] │ Ember Ring Lv1   │ SPD  12 → 10 │    │
│  │ [Armor ] │ Cloth Armor Lv1  │              │    │
│  │          │ ...              │ [ EQUIP ]    │    │
│  └──────────┴──────────────────┴──────────────┘    │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Horizontal Box]  (fill — padding 24)
     ├─ [Vertical Box] SlotColumn  (size 160×fill)
     │   ├─ [Image+Button] WeaponSlot0  → OnClicked → NotifySlotSelected(PrimaryWeapon)
     │   ├─ [Image+Button] WeaponSlot1  → OnClicked → NotifySlotSelected(SecondaryWeapon)
     │   ├─ [Image+Button] AccessorySlot → OnClicked → NotifySlotSelected(Accessory)
     │   └─ [Image+Button] ArmorSlot    → OnClicked → NotifySlotSelected(Armor)
     │       (each slot: Icon 56×56, Name label, "Locked" overlay when IsSlotLocked())
     ├─ [Scroll Box] ItemList  (fill — populated by OnInventoryFiltered)
     └─ [Border] ComparisonPanel  (size 280×fill — Visibility: Collapsed
                                   shown by OnStatComparisonReady, hidden by OnStatComparisonCleared)
         └─ (stat delta rows — see VLootComparisonWidget)
```

**Key wiring notes:**
- `OnSlotsRefreshed` BIE: query `GetEquippedWeapon/Item/Armor()` for all 4 slots → **Set Brush** icons; query `IsSlotLocked()` → **Set Visibility** "Locked" overlays
- `OnInventoryFiltered` BIE: **Clear Children** `ItemList`; for each weapon/item in filtered arrays → **Create Widget** `WBP_InventoryItemRow` → bind hover events (`NotifyItemHovered`, `NotifyItemUnhovered`) and confirm → **Add Child**
- `OnWidgetClosed` BIE: **Remove From Parent** (BP_VEquipmentWidget has no Animations panel — created from C++ class, not as a Widget Blueprint)

---

### VFormationWidget

**Blueprint class:** `BP_VFormationWidget`  
**Pattern:** Register slot widgets from Blueprint, then use click/drag events to drive grid state

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  BATTLE FORMATION                                  │
│  ┌────────────────────────────────────────────┐    │
│  │ Vanguard   [Keth]     [Seriva]    [     ]  │    │
│  │ Mid        [Protag]   [     ]    [     ]  │    │
│  │ Rearguard  [     ]    [Essa]     [     ]  │    │
│  └────────────────────────────────────────────┘    │
│  [ CONFIRM ]  [ SKIP ]                             │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Border] FormationPanel  (center — pos -560,-280 — size 1120×560 — brush dark panel)
     └─ [Vertical Box]
         ├─ [Text Block] TitleLabel  (center — "Battle Formation" / "Prepare Formation")
         ├─ [Horizontal Box] GridArea  (fill height)
         │   ├─ [Grid Panel] FormationGrid  (3 rows × 3 columns — each cell = WBP_VFormationSlotWidget)
         │   │   (Row 0=Vanguard, Row 1=Mid, Row 2=Rearguard — row labels shown on left)
         │   └─ [Border] AdvisoryPanel  (size 280×fill — Visibility: Collapsed
         │                               shown by OnAdvisoryContextSet in VPartySwapWidget)
         └─ [Horizontal Box] ButtonRow
             ├─ [Button] ConfirmButton → OnClicked → ConfirmFormation()
             ├─ [Button] SkipButton    → OnClicked → SkipFormation()
             └─ [Button] CancelButton  → OnClicked → CancelFormation() — Visibility: Hidden when not in pause menu
```

**Key wiring notes:**
- `OnFormationScreenOpened` BIE: **Clear Children** `FormationGrid`; **For Each** `FormationEntries` (9 entries, Row×Column) → **Create Widget** `WBP_VFormationSlotWidget` → bind `OnSlotClicked` → `HandleSlotClicked(Row, Column, CharacterID)` → `RegisterSlotWidget` → **Add Child To Grid** with Row/Column span
- `OnFormationRowChanged` BIE: translate the moved card's `WBP_VFormationSlotWidget` to its new grid position using **Event Tick** (store start/target canvas positions + elapsed time per card; lerp over ~0.2 s using Slot as Canvas Panel Slot → Set Position); if `SwappedCharacterID != NAME_None` translate the swapped card simultaneously using the same pattern

---

### VPartySwapWidget

**Blueprint class:** `BP_VPartySwapWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────────────────────────────┐  │
│  │  PARTY SWAP                                  │  │
│  │  !! Recommended for zone: Keth, Essa         │  │
│  │  ─────────────────────────────────────────   │  │
│  │  Active Party        Bench                   │  │
│  │  [Protag] [Keth]     [Seriva] [Voss]         │  │
│  │  [Essa]              [Sylara] [Cassin]        │  │
│  │                      [Talvara][Davan]         │  │
│  │         [ CONFIRM ]          [ CANCEL ]       │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 72)
 └─ [Image] Overlay  (fill — brush black 40%)
 └─ [Border] SwapPanel  (center — pos -480,-300 — size 960×600 — brush dark panel)
     └─ [Vertical Box]
         ├─ [Text Block] "Party Swap"
         ├─ [Border] AdvisoryBanner  (fill-horizontal — height 40 — Visibility: Collapsed
         │                            shown by OnAdvisoryContextSet)
         ├─ [Horizontal Box] CardArea  (fill)
         │   ├─ [Vertical Box] ActivePartyZone  (size 420×fill — label "Active Party")
         │   │   └─ (WBP_VCompanionCard × 3 slots — layout set in OnSwapScreenOpened)
         │   └─ [Vertical Box] BenchZone  (fill — label "Bench")
         │       └─ (remaining companion cards)
         └─ [Horizontal Box] ButtonRow
             ├─ [Button] ConfirmButton → OnClicked → ConfirmSwap()
             └─ [Button] CancelButton  → OnClicked → CancelSwap()
```

**Key wiring notes:**
- `OnSwapScreenOpened` BIE: **Create Widget** `Companion Card Widget Class` per active + bench companion → populate from `Display Data Assets` TMap → add to respective zones; bind each card's `OnClicked` → `HandleCardClicked(CompanionID)`
- `OnPendingSwapOccurred` BIE: find cards for CompanionA and CompanionB by ID → **Lerp** their canvas positions over 0.2 s to swapped slots using **Event Tick** (same elapsed-time lerp pattern — store each card's start/target position, set bSwapAnimating, drive via Slot as Canvas Panel Slot → Set Position on tick)
- `OnCardSelected` BIE: find card by `InSelectedCompanionID` → **Set Border Color** ← gold; all others → default

---

## Part 13 — Utility & Secondary Widgets

### VConfirmationDialogWidget

**Blueprint class:** `BP_VConfirmationDialogWidget`  
**Pattern:** Reusable modal; caller binds `OnConfirmed` / `OnCancelled` delegates before `ShowDialog()`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│              ┌──────────────────────────────────┐  │
│              │  Equip Steel Blade?              │  │
│              │  Replaces currently equipped     │  │
│              │  Iron Blade.                     │  │
│              │                                  │  │
│              │  [ CONFIRM ]     [ CANCEL ]      │  │
│              └──────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (center — anchored 0.5,0.5 — pos -240,-100 — size 480×200 — ZOrder 80)
 └─ [Border]  (fill — brush dark panel + gold border)
     └─ [Vertical Box]  (padding 16)
         ├─ [Text Block] DialogTitleLabel  (font Body Bold 16 — bound to DialogTitle)
         ├─ [Text Block] DialogDescLabel  (font Body 13 — AutoWrap — bound to DialogDescription)
         ├─ [Horizontal Box] CostRow  (height 24 — Visibility: Collapsed when CostAmount == 0)
         │   ├─ [Text Block] CostLabel  (bound to CostLabel)
         │   └─ [Text Block] CostAmountLabel  (color: green when bCanAfford, red when not)
         └─ [Horizontal Box] ButtonRow
             ├─ [Button] ConfirmButton  (Is Enabled: bound to bCanAfford) → OnClicked → NotifyConfirmed()
             └─ [Button] CancelButton → OnClicked → NotifyCancelled()
```
**Key wiring notes:**
- `OnDialogShown` BIE: populate all text labels from ReadOnly properties; **Set Is Enabled** `ConfirmButton` ← `bCanAfford`; branch on `CostAmount > 0` → show/hide `CostRow`; play `Anim_DialogIn`
- `OnDialogHidden` BIE: play `Anim_DialogOut` → **Bind** Finished → **Remove From Parent**

---

### VLoreItemReaderWidget

**Blueprint class:** `BP_VLoreItemReaderWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│     ┌──────────────────────────────────────────┐  │
│     │░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│  │
│     │░░   The Chronicle of Ember Halls      ░░│  │
│     │░░     — Scribe Hadeln, 3rd Age —      ░░│  │
│     │░░                                     ░░│  │
│     │░░  The hall was built when the Ley    ░░│  │
│     │░░  lines still ran hot beneath the    ░░│  │
│     │░░  Durmghal peaks. Workers sang to    ░░│  │
│     │░░  keep the stone from cracking...    ░░│  │
│     │░░                                     ░░│  │
│     │░░  [◀ Prev]   Page 1 of 3   [Next ▶] ░░│  │
│     │░░  ████████████░░░░░░░░░░░░░░░░░░░░   ░░│  │
│     │░░  [          Close          ]        ░░│  │
│     │░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│  │
│     └──────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (center — anchored 0.5,0.5 — pos -300,-220 — size 600×440 — ZOrder 65)
 └─ [Image] ParchmentBackground  (fill — Brush: parchment texture SVG)
     └─ [Vertical Box]  (padding 24)
         ├─ [Text Block] TitleLabel  (center — font MedievalHeader 22)
         ├─ [Text Block] AuthorLabel  (center — font Body Italic 12 — color brown)
         ├─ [Scroll Box] PageTextContainer  (fill — single Text Block inside — AutoWrap)
         │   └─ [Text Block] PageBodyLabel  (bound to GetCurrentPageText())
         ├─ [Horizontal Box] NavRow  (height 32 — Visibility: Collapsed when single page)
         │   ├─ [Button] PrevButton  (Is Enabled: bound to IsOnFirstPage() inverted) → GoToPreviousPage()
         │   ├─ [Text Block] PageIndicator  (center-fill — "Page X of Y")
         │   └─ [Button] NextButton  (Is Enabled: bound to IsOnLastPage() inverted) → GoToNextPage()
         ├─ [Progress Bar] AutoAdvanceBar  (fill-h × 4 — Percent: bound to GetAutoAdvanceProgress()
         │                                  Visibility: Collapsed when no auto-advance)
         └─ [Button] CloseButton  (fill-h — text "Close") → OnClicked → CloseReader()
```
**Key wiring notes:**
- `OnReaderOpened` BIE: **Set Text** `TitleLabel` ← `Title`; **Set Text** `AuthorLabel` ← `Author`; **Set Visibility** `NavRow` ← `bMultiPage ? Visible : Collapsed`; play `Anim_ParchmentUnroll`; **Set Text** `PageBodyLabel` ← `GetCurrentPageText()`
- `OnPageTurned` BIE: play `Anim_PageFlip` → mid-animation callback → **Set Text** `PageBodyLabel` ← `GetCurrentPageText()`; **Set Text** `PageIndicator` ← `"Page " + NewPage + " of " + TotalPgs`
- `OnReaderClosed` BIE: play `Anim_ParchmentRoll` → **Bind** Finished → **Remove From Parent**

---

### VTutorialWidget

**Blueprint class:** `BP_VTutorialWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│  ┌──────────────────────────────────────────────┐  │
│  │ [?]  Breaking Shield Layers                  │  │
│  │      Hit enemies with matching element       │  │
│  │      colors to remove Null Shield layers.    │  │
│  │      ████████░░░░░░░░░░░░░░░░░░░░░░░░░░░    │  │
│  └──────────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor bottom-center — pos -200,−56 — size 400×104 — ZOrder 25)
 └─ [Border]  (fill — brush dark panel with teal left-edge accent — Padding 12)
     └─ [Horizontal Box]
         ├─ [Image] TutorialIcon  (size 40×40 — Brush: from GetCurrentTutorial().Icon)
         └─ [Vertical Box]  (fill — padding left 8)
             ├─ [Text Block] TitleLabel  (font Body Bold 13 — bound to GetCurrentTitle())
             ├─ [Text Block] BodyLabel  (font Body 12 — AutoWrap — bound to GetCurrentBodyText())
             └─ [Progress Bar] AutoDismissBar  (fill-h × 3 — Percent: GetAutoDismissProgress()
                                                Visibility: Collapsed when not auto-dismiss)
```
**Key wiring notes:**
- `OnTutorialShown` BIE: **Set Brush** `TutorialIcon` ← tutorial icon; **Set Text** labels; **Set Visibility** `AutoDismissBar` ← `bAutoDissmiss`; play `Anim_ToastSlideUp`
- `OnTutorialDismissed` BIE: play `Anim_ToastSlideDown` → **Bind** Finished → Branch on `GetQueueCount() == 0` → **Remove From Parent**; else call `ShowTutorial(GetNextQueued())` for back-to-back tutorials

---

### VTrueEndingWidget

**Blueprint class:** `BP_VTrueEndingWidget`  
**Used in:** Pause menu True Ending checklist panel; binds to `UVTrueEndingTracker::OnConditionsChanged`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│      ┌──────────────────────────────────────────┐  │
│      │    ✦  Path to the True Ending  ✦         │  │
│      │                                          │  │
│      │  ● A soldier's name remembered.          │  │
│      │  ● Bonds forged across the journey.      │  │
│      │  ○ Truth shared without walls.           │  │
│      │  ○ The path made clear.                  │  │
│      │                                          │  │
│      │    Two conditions remain unfulfilled.    │  │
│      └──────────────────────────────────────────┘  │
└────────────────────────────────────────────────────┘
```

**BIEs (one per checklist row — implement in Blueprint):**

| Event | Params | Purpose |
|-------|--------|---------|
| `UpdateRowEmber` | `(bComplete: bool)` | "A soldier's name remembered." — Kael's Ember |
| `UpdateRowBonds` | `(bComplete: bool)` | "Bonds forged across the journey." — ≥2 Bond companions |
| `UpdateRowDossier` | `(bComplete: bool)` | "Truth shared without walls." — Noxvael dossier delivered |
| `UpdateRowPathClear` | `(bComplete: bool)` | "The path made clear." — Path C chosen |

> **Note:** All four `UpdateRow*` BIEs fire whenever any condition changes (bound to `OnConditionsChanged`). Blueprint checks the `bComplete` param to show checkmark vs. empty icon.

**UMG Designer layout:**
```
[Canvas Panel]  (center — anchored 0.5,0.5 — pos -240,-120 — size 480×240 — ZOrder 55)
 └─ [Border]  (fill — brush dark panel + gold border)
     └─ [Vertical Box]  (padding 16)
         ├─ [Text Block] "Path to the True Ending"  (center — font MedievalHeader 18)
         ├─ (4 rows — each: Horizontal Box → [Image] checkmark/empty + [Text Block] condition text)
         │   Row 1: UpdateRowEmber    → "A soldier's name remembered."
         │   Row 2: UpdateRowBonds    → "Bonds forged across the journey."
         │   Row 3: UpdateRowDossier  → "Truth shared without walls."
         │   Row 4: UpdateRowPathClear → "The path made clear."
         └─ [Text Block] FooterHint  (center — font Body 11 — color amber)
```
**Key wiring notes:**
- Each `UpdateRow*` BIE: **Set Brush** on checkmark Image ← `bComplete ? CheckmarkBrush : EmptyCircleBrush`; **Set Color** on condition text ← `bComplete ? white : gray`
- Bind to `UVTrueEndingTracker::OnConditionsChanged` in BP_VHUD's Event Graph (not inside the widget itself)

---

### VCombatAdvisoryWidget

**Blueprint class:** `BP_VCombatAdvisoryWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                            ┌───────────────────┐   │
│                            │ Rimvael Ice Drake [📌]│
│                            │ [❄] [❄] [🌊]        │
│                            │ Threat: High         │
│                            │ ████████░░░░░░░░░░   │
│                            └───────────────────┘   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor top-right — pos -8,64 — size 320×200 — ZOrder 22)
 └─ [Border]  (fill — brush dark panel + amber left accent)
     └─ [Vertical Box]  (padding 12)
         ├─ [Horizontal Box]
         │   ├─ [Text Block] EnemyNameLabel  (fill — font Body Bold 14)
         │   └─ [Button] PinButton  (size 20×20 — icon pin) → OnClicked → TogglePin()
         ├─ [Horizontal Box] ElementIconRow  (height 28 — element icons from GetCurrentAdvisory())
         ├─ [Text Block] ThreatLabel  (font Body 12 — e.g. "Threat: High")
         └─ [Progress Bar] DismissBar  (fill-h × 3 — Percent: bound to GetDismissProgress()
                                         Visibility: Collapsed when IsPinned())
```
**Key wiring notes:**
- `OnAdvisoryShown` BIE: **Break FVCombatAdvisory** → populate name, element icons, threat label; play `Anim_AdvisorySlideIn`
- `OnPinStateChanged` BIE: **Set Visibility** `DismissBar` ← `bNewPinnedState ? Collapsed : Visible`; **Set Brush** `PinButton` icon ← pinned/unpinned asset
- `OnAdvisoryDismissed` BIE: play `Anim_AdvisorySlideOut` → **Remove From Parent**

---

### VCompanionRecommendationWidget

**Blueprint class:** `BP_VCompanionRecommendationWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                         ┌──────────────────────┐   │
│                         │ Rimvael Frostpeaks  ✓ │   │
│                         │ [👤] Seriva   ████░ 4 │   │
│                         │ [👤] Voss     ███░░ 3 │   │
│                         │ [👤] Sylara   ██░░░ 2 │   │
│                         │ [    Dismiss    ]     │   │
│                         └──────────────────────┘   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor top-right — pos -8,120 — size 300×280 — ZOrder 20)
 └─ [Border]  (fill — brush dark panel + teal accent)
     └─ [Vertical Box]  (padding 10)
         ├─ [Horizontal Box]
         │   ├─ [Text Block] ZoneLabel  (fill — font Body Bold 13)
         │   └─ [Image] MatchBadge  (size 60×20 — Brush from EVPartyMatchState color/icon)
         ├─ (3 recommendation rows, each: Horizontal Box → Portrait 36×36 + Name + Score)
         └─ [Button] DismissButton  (fill-h — text "Dismiss") → OnClicked → NotifyDismissed()
```
**Key wiring notes:**
- `OnRecommendationsReady` BIE: **Set Text** `ZoneLabel` ← zone display name; set `MatchBadge` color/icon from `MatchState`; for each entry in `Recommendations` (up to 3), populate one recommendation row (portrait, name, score bar); play `Anim_SlideInFromRight`
- `OnDismissed` BIE: play `Anim_SlideOut` → **Set Visibility** Self ← Hidden

---

### VCharacterCreationWidget

**Blueprint class:** `BP_VCharacterCreationWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│  ┌────────────────────┐  ┌────────────────────┐   │
│  │                    │  │  Choose Your Race  │   │
│  │   ░░               │  │                    │   │
│  │   ░█▌  Shadow      │  │ ●Thyrlian ○Maren  │   │
│  │   ░░   Protagonist │  │ ○Kaelthari ○Ashki │   │
│  │                    │  │ ○Feraki  ○Lumian  │   │
│  │   [ Race Selected ]│  │ ○Seraphveil        │   │
│  │                    │  │                    │   │
│  │ Current: Thyrlian  │  │  Half-Race: Maren  │   │
│  └────────────────────┘  │  [Back]     [Next] │   │
│                           └────────────────────┘   │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 85)
 └─ [Horizontal Box]  (fill — padding 32)
     ├─ [Canvas Panel] PreviewPane  (size 480×fill — hosts VCreationPreviewWidget)
     └─ [Vertical Box] StepPanel  (fill)
         ├─ [Text Block] ScreenTitleLabel  (center — font MedievalHeader 24)
         ├─ [Canvas Panel] StepContent  (fill — child panels swap via OnScreenTransitioned)
         │   ├─ [Border] NamePanel  (size fill×180 — screen 1: text input)
         │   ├─ [Border] RacePanel  (size fill×fill — screen 2: race/half-race grid)
         │   ├─ [Border] ClassPanel  (size fill×fill — screen 3: class carousel)
         │   ├─ [Border] WeaponPanel  (size fill×fill — screen 4: weapon grid)
         │   └─ [Border] OriginPanel  (size fill×fill — screen 5: 4 origin cards)
         └─ [Horizontal Box] NavRow  (height 48)
             ├─ [Button] BackButton  (Visibility: Hidden on screen 1) → OnClicked → OnBackPressed()
             └─ [Button] NextButton  (Is Enabled: bound to CanProceedNow()) → OnClicked → OnNextPressed()
```
**Key wiring notes:**
- `OnCreationWidgetReady` BIE: **Create Widget** `BP_VCreationPreviewWidget` → **Add Child** `PreviewPane`; all step panels start Collapsed; show first panel (NamePanel)
- `OnScreenTransitioned` BIE: **Switch on EVCreationScreen** → **Set Visibility** active panel ← Visible, all others ← Collapsed; play `Anim_PanelSlideIn`; update `ScreenTitleLabel`
- `OnCreationFinished` BIE: **Get** `BP_VCreationPreviewWidget` reference → **Trigger Shadow Resolve**; play `Anim_CreationClose` → **Remove From Parent**

---

## Part 14 — Economy & Story Widgets

### VTradeWidget (Fettlewick)

**Blueprint class:** `BP_VTradeWidget`  
**Extends VShopWidget** — all VShopWidget BIEs apply; additional Fettlewick-specific API below

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  │
│  ░  Fettlewick's Wares    NEW items in stock!  ░░  │
│  ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  │
│  [ BUY ] [ SELL ] [ BUYBACK ]          [G] 2,400   │
│  ┌─────────────────────────┐  ┌──────────────────┐ │
│  │ NEW Rimvael Frost Rune   │  │  Rimvael Frost   │ │
│  │     Echo Dust            │  │  Rune            │ │
│  │     Iron Ingot           │  │  Crafting Mat.   │ │
│  │     ...                  │  │  Value: 320 G    │ │
│  └─────────────────────────┘  │  [  BUY (75%)  ] │ │
│                                └──────────────────┘ │
└────────────────────────────────────────────────────┘
```

**Additional BIE:**

| Event | Params | Purpose |
|-------|--------|---------|
| `OnNewThisVisitStockAvailable` | `(NewItems: TArray<FName>)` | Add "NEW" badge on matching slot widgets; optional "New stock!" banner |

**Additional queries:** `IsNewThisVisit(ItemID: FName) → bool`, `GetNewThisVisitItems() → TArray<FName>`, `GetFettlewickSellPriceText(BaseValue: int32) → FText`

**UMG Designer layout:** Identical to VShopWidget (see Part 7 or wherever VShopWidget is documented) with one addition: a `[Border] NewStockBanner` (fill-h × 28 — "New items in stock!" — Visibility: Collapsed — shown briefly on `OnNewThisVisitStockAvailable`). Each item slot `WBP_ShopItemSlotWidget` gains a `[Border] NewBadge` overlay (top-right corner, 24×16, text "NEW", color teal — Visibility: Collapsed by default, set Visible via `IsNewThisVisit(ItemID)`).

---

### VNullAnchorWidget

**Blueprint class:** `BP_VNullAnchorWidget`  
**Used in:** Codex screen; binds to `UVNullAnchorManager::OnAnchorStateChanged`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│  ┌──────────────────────┐  ┌──────────────────────┐│
│  │ Discovered: 5 / 9    │  │  ◈ Embral Null Anchor││
│  │ Destroyed:  3 / 9    │  │  Kingdom: Embral      ││
│  ├──────────────────────┤  │  State: DISCOVERED    ││
│  │ ◈ Embral     [DISC.] │  │                       ││
│  │ ◈ Rimvael    [DEST.] │  │  "A wound in the Ley  ││
│  │ ◈ Aethori    [DEST.] │  │   lines — pulsing     ││
│  │ ◇ Durmghal   [?????] │  │   with dark energy."  ││
│  │ ◇ Lumaveth   [?????] │  │                       ││
│  │ ...                  │  │  [  Locate on Map  ]  ││
│  └──────────────────────┘  └──────────────────────┘│
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1)
 └─ [Horizontal Box]  (fill — padding 24)
     ├─ [Vertical Box] AnchorListPanel  (size 320×fill)
     │   ├─ [Horizontal Box] CounterRow  (height 28)
     │   │   ├─ [Text Block] DiscoveredLabel  (bound to GetDiscoveredCountText())
     │   │   └─ [Text Block] DestroyedLabel   (bound to GetDestroyedCountText())
     │   └─ [Scroll Box] AnchorCardList  (fill — populated by OnAnchorListReady)
     │       └─ (WBP_NullAnchorCard × up to 9 — each has State badge: Dormant/Discovered/Destroyed)
     └─ [Border] DetailPanel  (fill — populated by OnAnchorSelected)
         └─ [Vertical Box]
             ├─ [Text Block] AnchorNameLabel  (font MedievalHeader 22)
             ├─ [Text Block] KingdomLabel  (font Body 14 — color kingdom tint)
             ├─ [Text Block] StateLabel  (font Body Bold 16 — color: gray/amber/red per state)
             └─ [Text Block] DescriptionLabel  (font Body 13 — AutoWrap)
```
**Key wiring notes:**
- `OnAnchorListReady` BIE: **Clear Children** `AnchorCardList`; **For Each** `Entries` → **Create Widget** `WBP_NullAnchorCard` → set state badge/color → **Bind** `OnClicked` → `SelectAnchor(Entry.AnchorID)` → **Add Child**
- `OnAnchorStateUpdated` BIE: find card by AnchorID from `AnchorCardList` children → update its state badge without rebuilding the whole list

---

### VCascadeWidget

**Blueprint class:** `BP_VCascadeWidget`  
**Used in:** Act 3 Cascade planning and execution sequence

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                  THE CASCADE                       │
│  ┌──────┐ ┌──────┐ ┌──────┐    ┌──────────────┐   │
│  │Team 1│ │Team 2│ │Team 3│    │ Bench        │   │
│  │Seriva│ │ Voss │ │ ---- │    │ [Sylara]     │   │
│  │ 74%  │ │ 61%  │ │  ??  │    │ [Talvara]    │   │
│  └──────┘ └──────┘ └──────┘    │ [Cassin]     │   │
│  ┌──────┐ ┌──────┐ ┌──────┐    │ [Essa  ]     │   │
│  │Team 4│ │Team 5│ │Team 6│    │ [Davan ]     │   │
│  │ Keth │ │ ---- │ │ ---- │    └──────────────┘   │
│  │ 58%  │ │  ??  │ │  ??  │    [ CONFIRM PLAN ]   │
│  └──────┘ └──────┘ └──────┘                        │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 88)
 └─ [Vertical Box]  (fill — padding 32)
     ├─ [Text Block] TitleLabel  (center — font MedievalHeader 28 — "The Cascade")
     ├─ [Horizontal Box] PlanningArea  (fill — Visibility: Visible in Planning phase)
     │   ├─ [Grid Panel] TeamGrid  (3×3 — 9 team card slots — populated by OnPlanningScreenReady)
     │   │   └─ (WBP_CascadeTeamCard × 9 — each has Name, MembersArea, SuccessChance label)
     │   └─ [Vertical Box] BenchArea  (size 200×fill — companion bench)
     │       └─ [Scroll Box] BenchList  (populated by OnPlanningScreenReady)
     └─ [Border] ExecutionOverlay  (fill — Visibility: Collapsed in Planning — shown by OnCascadePhaseChanged)
         └─ [Vertical Box]
             ├─ [Text Block] "Cascade in Progress..."
             └─ [Grid Panel] ResultGrid  (matches TeamGrid layout — shows victory/defeat per card)
```
**Key wiring notes:**
- `OnPlanningScreenReady` BIE: **For Each** `TeamCards` → **Create Widget** `WBP_CascadeTeamCard` → add to `TeamGrid` at correct row/column; **For Each** `BenchEntries` → create companion bench rows
- `OnTeamResultRevealed` BIE: find `TeamGrid` child at `TeamID` index → play `Anim_Victory` or `Anim_Defeat` depending on `bSucceeded`; color card green or red
- `OnCascadePhaseChanged` BIE: **Switch on EVCascadePhase** → `Planning`: show PlanningArea, hide ExecutionOverlay; `Executing`: reverse; `Resolved`: show/hide based on `bIsTrueEnding` route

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

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                            ┌─────────────────────┐ │
│                            │ Rimvael Frostpeaks ✕ │ │
│                            │ Threat: ████████░░░ │ │
│                            │                     │ │
│                            │ Enemy Elements:      │ │
│                            │ [❄] [❄] [🌊]        │ │
│                            │ Bring These:         │ │
│                            │ [🔥] [⚡]  green     │ │
│                            │                     │ │
│                            │ ⚠ Blizzard Hazard   │ │
│                            │                     │ │
│                            │ [ Set Waypoint ]    │ │
│                            └─────────────────────┘ │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor right-center — pos -8,-280 — size 360×560 — ZOrder 75)
 └─ [Border]  (fill — brush dark panel + kingdom tint border)
     └─ [Vertical Box]  (padding 16)
         ├─ [Horizontal Box] HeaderRow
         │   ├─ [Text Block] ZoneNameLabel  (fill — font MedievalHeader 20 — bound to ZoneName)
         │   └─ [Button] CloseButton  (size 24×24 — text "✕") → OnClicked → ClearPanel()
         ├─ [Horizontal Box] ThreatRow  (height 24)
         │   ├─ [Text Block] "Threat:"
         │   └─ [Progress Bar] ThreatBar  (fill — color from ThreatLevel: green/amber/red/crimson)
         ├─ [Text Block] "Enemy Elements:"
         ├─ [Horizontal Box] EnemyElemRow  (height 32 — element icon images, filled from DominantEnemyElements)
         ├─ [Text Block] "Bring These:"
         ├─ [Horizontal Box] WeaknessRow  (height 32 — element icons, color: green tint)
         ├─ [Border] BriefingSection  (fill-h — Visibility: Collapsed unless bHasFullIntel)
         │   └─ [Text Block] BriefingLabel  (font Body 12 — AutoWrap — bound to BriefingText)
         ├─ [Text Block] SpecialHazardLabel  (font Body 11 — color amber — bound to SpecialHazard
         │                                    Visibility: Collapsed when SpecialHazard is empty)
         └─ [Button] QuickActionButton  (fill-h — text "Set Waypoint" / "Fast Travel") → NotifyQuickActionPressed()
```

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

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│           ┌──────────────────────┐                 │
│           │ Rimvael Frostpeaks ● │                 │
│           │ [❄] [❄] [🌊]        │                 │
│           │ ░ Party: Good Match  │                 │
│           └──────────────────────┘                 │
│                  ▲ follows cursor                  │
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (anchor: positioned each tick at mouse cursor — ZOrder 80 — size 220×120)
 └─ [Border]  (fill — brush dark panel 85% opacity + thin border)
     └─ [Vertical Box]  (padding 8)
         ├─ [Horizontal Box]  (height 20)
         │   ├─ [Text Block] ZoneNameLabel  (font Body Bold 12 — fill)
         │   └─ [Image] ThreatDot  (size 10×10 — color from ThreatLevel)
         ├─ [Horizontal Box] ElementRow  (height 20 — up to 3 element icons — DominantEnemyElements)
         └─ [Border] MatchBadge  (fill-h — height 16 — color from EVPartyMatchState)
             └─ [Text Block] MatchLabel  (center — font Body 10 — bound to MatchStateText)
```

**Wiring checklist:**
- [ ] Widget created once in VHUD/VWorldMapWidget `NativeConstruct`; added to viewport at ZOrder 80; NOT removed between hovers
- [ ] Zone node hover timer (0.4 s) fires → `ShowTooltip(Data)`
- [ ] Zone node unhover / map closed → `HideTooltip()`
- [ ] `OnTooltipShown` → populate all fields; play fade-in
- [ ] `OnTooltipHidden` → play fade-out; guard Tick cursor-follow on `Is Tooltip Visible`
- [ ] Blueprint Tick: if `Is Tooltip Visible`, call `GetMousePosition()` and set tooltip position near cursor (offset +12, -60 so it appears above-right of cursor)

---

## Part 17 — First Boot Widget

### VAccessibilityPreScreenWidget (Phase 67)

One-time accessibility setup screen shown before the main menu on the very first game launch. ZOrder 300 (`AccessibilityPreScreenWidgetZOrder`). Has **no Cancel/Back button** by design — positive confirmation is required to write the settings save slot.

**Blueprint class:** `BP_VAccessibilityPreScreenWidget`
**C++ parent:** `UVAccessibilityPreScreenWidget`

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│
│░░   ┌─────────────────────────────────────────┐ ░░░│
│░░   │       Accessibility Settings            │ ░░░│
│░░   │  These can be changed in Settings.      │ ░░░│
│░░   │                                         │ ░░░│
│░░   │  Text Size    [ Small ] [●Normal] [Large]│ ░░░│
│░░   │  Subtitles    [✓] On                    │ ░░░│
│░░   │  Colorblind   [ None ▾ ]                │ ░░░│
│░░   │                                         │ ░░░│
│░░   │  [❄][🔥][⚡][🌊][🌿][☀][🌑][⬛]  ← preview│ ░░░│
│░░   │                                         │ ░░░│
│░░   │         [      Continue      ]          │ ░░░│
│░░   └─────────────────────────────────────────┘ ░░░│
│░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│
└────────────────────────────────────────────────────┘
```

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

**UMG Designer layout:**
```
[Canvas Panel]  (fill — anchored 0,0 → 1,1 — ZOrder 300)
 └─ [Image] Background  (fill — Brush: solid deep dark — color #0D0D0D)
 └─ [Border] SetupPanel  (center — anchored 0.5,0.5 — pos -340,-260 — size 680×520 — brush dark panel)
     └─ [Vertical Box]  (padding 24)
         ├─ [Text Block] "Accessibility Settings"  (center — font MedievalHeader 26 — color white)
         ├─ [Text Block] "These can be changed later in the Settings menu."  (center — font Body 12 — color gray)
         ├─ [Spacer]  (height 16)
         ├─ [Horizontal Box] TextSizeRow  (height 48)
         │   ├─ [Text Block] "Text Size"  (size 200×fill — font Body 16)
         │   └─ [Horizontal Box] TextSizePicker  (fill — 3 radio-style buttons: Small | Normal | Large)
         │       each → OnClicked → NotifyTextSizeChanged(EVTextSize value)
         ├─ [Horizontal Box] SubtitleRow  (height 48)
         │   ├─ [Text Block] "Subtitles"  (size 200×fill — font Body 16)
         │   └─ [CheckBox] SubtitleToggle  → OnCheckStateChanged → NotifySubtitleToggled(bEnabled)
         ├─ [Horizontal Box] ColorblindRow  (height 48)
         │   ├─ [Text Block] "Colorblind Mode"  (size 200×fill — font Body 16)
         │   └─ [ComboBoxString] ColorblindDropdown  (fill — options: None/Protanopia/Deuteranopia/Tritanopia)
         │       → OnSelectionChanged → NotifyColorblindModeChanged(NewMode)
         ├─ [Border] PreviewStrip  (fill-h — height 60 — element color swatch row for live preview)
         └─ [Button] ConfirmButton  (fill-h — height 48 — text "Continue") → OnClicked → NotifyConfirmPressed()
```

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

---

## Part 20 — Enemy HP Bars (VEnemyHPBarWidget + VBossHPBarWidget)

### VEnemyHPBarWidget

**C++ class:** `UVEnemyHPBarWidget` — `UI/VEnemyHPBarWidget.h`
**Widget Blueprint:** `WBP_EnemyHPBar` (parent class = `UVEnemyHPBarWidget`, Abstract = true)
**Hosted by:** `UWidgetComponent` (`EWidgetSpace::Screen`) attached to each `AVEnemyCharacter`
**Phase:** 100

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│   ← floating above enemy sprite in world space →  │
│                                                    │
│           ┌────────────────────┐                  │
│           │ Rimvael Ice Drake  │  ← name (targeted)│
│           │ ████████████░░░░░░ │  ← HP bar (cyan) │
│           │          [❄][❄][  ]│  ← shield layers │
│           └────────────────────┘                  │
│            (180 × 36 px Screen space)              │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout tree:**
```
Root: Canvas Panel  (180 × 36 — matches EnemyHPBarDrawWidth × EnemyHPBarDrawHeight)
  ├─ [Background Blur] BGBlur         (fill — BlurStrength 2.0 — dark readability behind bar)
  ├─ [Progress Bar] HPBar             (fill × 8h — Percent driven by OnHPUpdated)
  │     Bar color by element: Ice=cyan, Fire=orange, Water=blue, Earth=brown,
  │     Air=white, Light=gold, Shadow=purple, Null=grey, None=green
  ├─ [Text Block] EnemyNameLabel      (fill × 14h — Body 11 — Visibility: Collapsed at rest,
  │     Visible when bIsCurrentlyTargeted = true; driven in OnTargetHighlightChanged)
  ├─ [Horizontal Box] ShieldRow       (fill × 12h — H-align Right)
  │     └─ (dynamic children built in OnShieldLayersChanged BIE;
  │           active layers = element-tinted small square icon;
  │           broken layers = same icon at 30% opacity / greyscale)
  └─ [Border] StaggerFlash           (fill — ZOrder 10 — Visibility: Hidden;
        orange translucent color — plays repeating pulse animation in OnStaggerStateChanged)
```

**Setup steps:**

**STEP A — Create the Blueprint:**
- Content Browser → right-click → User Interface → Widget Blueprint
- Parent Class = `UVEnemyHPBarWidget`; name `WBP_EnemyHPBar`
- Canvas Panel root: width 180, height 36 (match constants)

**STEP B — Assign to enemy Blueprints:**
- Open any `BP_Enemy_X` Blueprint
- In the Components panel, select `HPBarWidget` (UWidgetComponent)
- Details → Widget Class → set to `WBP_EnemyHPBar`
- **Alternatively:** set `HPBarWidgetClass` on the AVEnemyCharacter Details panel → inherited by all Blueprints
- Boss enemy Blueprints (`BP_Boss_Voryn`, etc.): leave `HPBarWidgetClass` **null** — bosses use `WBP_BossHPBar` instead

**STEP C — Implement BIEs in WBP_EnemyHPBar:**

`OnHPUpdated(CurrentHP, MaxHP, NormalizedPercent)`:
- Set `HPBar.Percent = NormalizedPercent`
- On first call (from `InitFromEnemy`): snap immediately (no lerp needed)
- On damage calls: lerp 0.25 s recommended using Event Tick

**Variables to add:** `HPBarStart` (float), `HPBarTarget` (float), `HPBarElapsed` (float), `HPBarDuration` (float, default `0.25`), `bHPLerping` (bool), `bIsFirstUpdate` (bool, default true).

```
Event: OnHPUpdated (BIE)
  │ CurrentHP (float)  MaxHP (float)  NormalizedPercent (float)
  ▼
[Branch] ◄── Condition: GET bIsFirstUpdate
  │ True (snap)                         False (lerp)
  ▼                                     ▼
[Set Percent] ◄── GET HPBar           SET HPBarStart ◄── [GET HPBar → Get Percent]
  Percent ◄── NormalizedPercent        SET HPBarTarget ◄── NormalizedPercent
                                        SET HPBarElapsed ◄── 0.0
                                        SET bHPLerping ◄── true

SET bIsFirstUpdate ◄── false

Event Tick (gate: bHPLerping):
  SET HPBarElapsed ← HPBarElapsed + DeltaSeconds
  Alpha ← Clamp(HPBarElapsed / HPBarDuration, 0.0, 1.0)
  [Set Percent] ◄── GET HPBar ◄── Lerp(HPBarStart, HPBarTarget, Alpha)
  Alpha >= 1.0 → SET bHPLerping ← false
```
> **To tweak:** 0.25 s lerp duration is a balance between snappy and smooth. Go lower (0.15 s) for faster combat pacing, or keep at 0.25 s for a health-drain feel.

`OnShieldLayersChanged(RemainingLayers, TotalLayers)`:
- Clear `ShieldRow` children (`RemoveAllChildren`)
- Loop 0 to TotalLayers−1:
  - If index < RemainingLayers: add active icon (element tint)
  - Else: add broken icon (30% opacity)

```
Event: OnShieldLayersChanged (BIE)
  │ RemainingLayers (int32)  TotalLayers (int32)
  ▼
[Remove All Children] ◄── GET ShieldRow
  ▼
[For Loop]  First Index: 0   Last Index: TotalLayers − 1
  │ Loop Body   Index (int32)
  ▼
[Branch] ◄── Index < RemainingLayers
  │ True (active shield)              False (broken shield)
  ▼                                   ▼
[Create Widget] WBP_ShieldDot        [Create Widget] WBP_ShieldDot
[Set Color] ◄── element active tint  [Set Color and Opacity] Opacity: 0.3
  ▼                                   ▼
[Add Child] ◄── GET ShieldRow        [Add Child] ◄── GET ShieldRow
```

`OnStaggerStateChanged(bIsStaggered)`:
- `bIsStaggered = true`: show `StaggerFlash`, play repeating `A_StaggerPulse` animation
- `bIsStaggered = false`: stop animation, set `StaggerFlash` Visibility = Hidden

```
Event: OnStaggerStateChanged (BIE)
  │ bIsStaggered (bool)
  ▼
[Branch] ◄── bIsStaggered
  │ True                                    False
  ▼                                         ▼
[Set Visibility] ◄── GET StaggerFlash     [Stop Animation] ◄── A_StaggerPulse
  Visibility: Visible                        ▼
  ▼                                        [Set Visibility] ◄── GET StaggerFlash
[Play Animation] ◄── A_StaggerPulse          Visibility: Hidden
  Play Mode: Loop
```

`OnTargetHighlightChanged(bIsTargeted)`:
- `bIsTargeted = true`: show `EnemyNameLabel`, add highlight border (bright gold outline)
- `bIsTargeted = false`: hide `EnemyNameLabel`, remove border

```
Event: OnTargetHighlightChanged (BIE)
  │ bIsTargeted (bool)
  ▼
[Branch] ◄── bIsTargeted
  │ True                                    False
  ▼                                         ▼
[Set Visibility] ◄── GET EnemyNameLabel   [Set Visibility] ◄── GET EnemyNameLabel
  Visibility: HitTestInvisible              Visibility: Collapsed
  ▼                                         ▼
[Set Color and Opacity] ◄── GET HPBar     [Set Color and Opacity] ◄── GET HPBar
  Color: gold outline tint                  Color: default (no outline)
  (Apply via Set Brush Color on a
   1px border overlay image)
```
> **Why HitTestInvisible for EnemyNameLabel when targeted:** The floating bar sits in screen space above a 3D character. `HitTestInvisible` shows the text but passes click events through so it never accidentally intercepts player input on the game world below it.

**Wiring checklist:**
- [ ] `WBP_EnemyHPBar` parent class = `UVEnemyHPBarWidget` (check in Widget Blueprint settings)
- [ ] `HPBarWidgetClass` assigned on every non-boss enemy Blueprint
- [ ] All 4 BIEs implemented: `OnHPUpdated`, `OnShieldLayersChanged`, `OnStaggerStateChanged`, `OnTargetHighlightChanged`
- [ ] Boss enemy Blueprints have `HPBarWidgetClass` = null (they use `WBP_BossHPBar`)
- [ ] `VTargetLockSystem` Blueprint calls `SetTargetHighlight(true/false)` on the target's `HPBarWidget` when lock changes

---

### VBossHPBarWidget

**C++ class:** `UVBossHPBarWidget` — `UI/VBossHPBarWidget.h`
**Widget Blueprint:** `WBP_BossHPBar` (parent class = `UVBossHPBarWidget`, Abstract = true)
**Hosted by:** VHUD Blueprint — added to viewport at `BossHPBarWidgetZOrder` (16) at combat start
**Phase:** 100

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│                                                    │
│                                                    │
│                                                    │
│  ┌──────────────────────────────────────────────┐  │
│  │ VORYN — THE NULL HERALD  ●●○  [❄][❄][  ]    │  │
│  │ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░ │  │
│  │ ████████████████████████░░░░░░░░░░░░░░░░░░░ │  │
│  └──────────────────────────────────────────────┘  │
│              ← full viewport width, bottom →       │
└────────────────────────────────────────────────────┘
```

**UMG Designer layout tree:**
```
Root: Canvas Panel  (fill-width × 72h — Anchor = Bottom Center, Position Y = −8)
  ├─ [Background Blur] BGBlur         (fill — BlurStrength 3.0 — stronger than enemy bar)
  ├─ [Vertical Box] ContentCol        (fill)
  │   ├─ [Horizontal Box] HeaderRow   (fill × 24h)
  │   │   ├─ [Text Block] BossNameLabel   (fill — font Title 16 — Left align — driven by OnBossBarShown)
  │   │   ├─ [Horizontal Box] PhaseDotsRow (size-to-content — Center)
  │   │   │   └─ (dynamic dot images built in OnBossPhaseChanged;
  │   │   │         filled dot = current + past phases; hollow dot = future phases;
  │   │   │         dot size ~10×10, spacing 6px)
  │   │   └─ [Horizontal Box] ShieldIconRow (size-to-content — Right align)
  │   │       └─ (dynamic shield icons — same pattern as VEnemyHPBarWidget ShieldRow)
  │   └─ [Progress Bar] HPBar         (fill × 24h — dark red gradient — Style: no rounding)
  └─ [Border] StaggerFlash           (fill — ZOrder 10 — Hidden; orange pulse on stagger)
        (boss stagger: also shake BossNameLabel with a brief WiggleAnim on the TextBlock)
```

**Setup steps:**

**STEP A — Create the Blueprint:**
- Content Browser → User Interface → Widget Blueprint
- Parent Class = `UVBossHPBarWidget`; name `WBP_BossHPBar`
- Canvas Panel root: fill-width, 72h; Anchor = BottomCenter; Y offset = −8

**STEP B — Wire VHUD Blueprint to create/destroy the boss bar:**

In VHUD Blueprint `Event Graph`:
- On `BeginPlay`:
  - Get `VBattleManager` subsystem
  - `Bind Event` to `OnBattleStateChanged` → custom event `HandleBattleStateChanged(OldState, NewState)`
  - `Bind Event` to `OnBossHPChanged` → custom event `HandleBossHPChanged(CurrentHP, MaxHP)`
- `HandleBattleStateChanged`:
  - Branch: `NewState == Initializing`
    - `GetBattleBossCharacter()` → Is Valid?
      - True → `Create Widget` (WBP_BossHPBar) → `Add to Viewport` (ZOrder 16)
        → `InitFromBoss(GetBattleBossCharacter())`
        → `SetTotalPhases(N)` where N = boss data asset's phase count + 1
        → Cache ref as `BossHPBarRef`
  - Branch: `NewState == Idle`
    - `BossHPBarRef` Is Valid? → `OnBossBarHidden()` on the widget
    - (Widget removes itself in `OnBossBarHidden` animation's `On Finished` node)
    - Clear `BossHPBarRef`
- `HandleBossHPChanged(CurrentHP, MaxHP)`:
  - `BossHPBarRef Is Valid?` → `UpdateBossHP(CurrentHP, MaxHP)`

**STEP C — Implement BIEs in WBP_BossHPBar:**

`OnBossBarShown(BossName)`:
- Set `BossNameLabel.Text = BossName`
- Play slide-up intro: animate Canvas Panel slot Y offset −72 → −8 over 0.4 s

`OnBossHPUpdated(CurrentHP, MaxHP, NormalizedPercent)`:
- Set `HPBar.Percent = NormalizedPercent`
- Recommended: lerp 0.4 s with slight overshoot (DynamicMaterial or UMG lerp node)

```
Event: OnBossHPUpdated (BIE)
  │ Current HP (float)  │ Max HP (float)  │ Normalized Percent (float)
  │
  ├── GET BossHPBar ──► [Set Percent] ◄── Normalized Percent
  │
  └── [Append [To Text (Int)] ◄── [Float To Int] ◄── Current HP]
        ──► [Append " / "]
        ──► [Append [To Text (Int)] ◄── [Float To Int] ◄── Max HP]
        ──► [Set Text] ◄── GET BossHPValueLabel
```

`OnBossPhaseChanged(NewPhaseIndex, TotalPhases)`:
- Clear `PhaseDotsRow` children
- Loop 0 to TotalPhases−1:
  - If index <= NewPhaseIndex: add filled dot image (current/past)
  - Else: add hollow dot image (future phase)
- Play a brief pop animation on the newly filled dot if NewPhaseIndex > previous

```
Event: OnBossPhaseChanged (BIE)
  │ New Phase Index (int32)   [0 = Phase 1 active, 1 = Phase 2, ...]
  │ Total Phases (int32)
  │
  ▼
──► [Clear Children] ◄── GET PhaseDotsContainer

[For Loop]  First = 0  Last = [Integer - 1] ◄── Total Phases
    │ Loop Body — Index (int32)
    ▼
[Branch] ◄── [Integer <=] ◄── Index <= New Phase Index
    │
    ├── True  (current/past phase dot)
    │   [Create Widget: WBP_PhaseDotWidget] ─────────────────────────────────────────────►┐
    │   [Set Dot Color (1, 0.85, 0.2, 1)] on new dot  (gold = filled)                    │
    │   [Branch] ◄── Index == New Phase Index (just transitioned?)                       │
    │       └── True ──► [Play Animation: Anim_DotPop] on new dot  (scale 1→1.3→1)      │
    │                                                                                     │
    └── False (future phase dot)                                                         │
        [Create Widget: WBP_PhaseDotWidget] ──────────────────────────────────────────────┤
        [Set Dot Color (0.3, 0.3, 0.3, 1)] on new dot  (grey = unfilled)                │
    │                                                                                     │
    ▼                                                                                     │
[Add Child] ◄── GET PhaseDotsContainer  Content ◄── new dot widget ◄────────────────────┘
```

`OnBossShieldsChanged(RemainingLayers, TotalLayers)`:
- Same pattern as VEnemyHPBarWidget `OnShieldLayersChanged`

`OnBossStaggerStateChanged(bIsStaggered)`:
- Same as enemy stagger, plus: play `A_BossNameWiggle` on `BossNameLabel` for drama

```
Event: OnBossStaggerStateChanged (BIE)
  │ b Is Staggered (bool)
  │
  ▼
[Branch] ◄── b Is Staggered
    ├── True  ──► [Set Fill Color (0.9, 0.6, 0.0, 1)] ◄── GET BossHPBar  [amber = staggered]
    │             GET StaggerLabel ──► [Set Visibility = Visible]
    │             [Play Animation: Anim_StaggerFlash]  (HP bar glow, 2 loops)
    │             [Play Animation: A_BossNameWiggle] on BossNameLabel
    │
    └── False ─► [Set Fill Color (0.8, 0.1, 0.1, 1)] ◄── GET BossHPBar  [red = normal]
                  GET StaggerLabel ──► [Set Visibility = Hidden]
```

`OnBossBarHidden()`:
- Play slide-down outro: Y offset −8 → −72 over 0.4 s
- `Bind to OnAnimationFinished` → `RemoveFromParent` on the widget

```
Event: OnBossBarHidden (BIE)
  │ (no params)
  │
  ▼
[Play Animation] ◄── Anim_BossBarSlideOut
  (Canvas Panel slot Y: -8 → -72 over 0.4 s + Opacity 1→0)
    │
    └── On Animation Finished:
              ▼
          [Remove From Parent]  ◄── self
```

**STEP D — Phase transition notification:**

In VHUD Blueprint, also bind to `VBattleManager::OnTurnStarted`:
- If `ActiveCombatant` is boss (`Cast to AVBossCharacter` succeeds):
  - Read `BossActor.CurrentPhaseIndex`
  - If different from `LastKnownPhase`: call `BossHPBarRef.NotifyPhaseTransition(NewPhaseIndex)`
  - Update `LastKnownPhase`

**Wiring checklist:**
- [ ] `WBP_BossHPBar` parent class = `UVBossHPBarWidget`
- [ ] VHUD `OnBattleStateChanged` handler creates/destroys boss bar on Initializing/Idle
- [ ] VHUD `OnBossHPChanged` handler calls `UpdateBossHP()`
- [ ] All 6 BIEs implemented in WBP_BossHPBar
- [ ] `OnBossBarHidden` calls `RemoveFromParent` at animation end (not before)
- [ ] `SetTotalPhases(N)` called immediately after `InitFromBoss()`
- [ ] Boss Blueprints (`BP_Boss_Voryn` etc.) have `HPBarWidgetClass` = null (no floating bar)
- [ ] `NotifyBreakCompleted` path tested: VBattleManager calls `NotifyHPBarShieldBroken(0)` + `NotifyHPBarStaggered(true)` on all-layers-broken

---

## Part 21 — Enchantment Station Panel (WBP_EnchantmentPanel) — Phase 101

### WBP_EnchantmentPanel layout tree

**Visual preview:**
```
┌────────────────────────────────────────────────────┐
│          ┌────────────────────────────────────┐    │
│          │  Steel Longsword                   │    │
│          │  Slots: 1 / 2 Used                 │    │
│          │  ┌──────────────────────────────┐  │    │
│          │  │ [⚡] Swift Weave    [Remove] │  │    │
│          │  │ [  ] Empty Slot              │  │    │
│          │  └──────────────────────────────┘  │    │
│          │  Available Enchantments:            │    │
│          │  [🔥] Steel Imprint   120 G  Lv.1  │    │
│          │  [🛡] Iron Binding    200 G  Lv.2  │    │
│          │  [⚡] Swift Weave     ░░ applied   │    │
│          │  [  Apply Selected  ]  [  Close  ] │    │
│          └────────────────────────────────────┘    │
└────────────────────────────────────────────────────┘
```

```
WBP_EnchantmentPanel (UVEnchantmentWidget)
└── Canvas Panel
    ├── Text_ItemName           ← bound to OnEnchantmentPanelRefreshed → ItemDisplayName
    ├── Text_SlotStatus         ← "X / Y Slots Used" from UsedSlots / MaxSlots
    ├── HBox_AppliedSlots       ← populated in OnEnchantmentPanelRefreshed
    │   └── [per slot] WBP_EnchantedSlotEntry
    │       ├── Image_Icon      ← EnchantmentData->EnchantmentIcon
    │       ├── Text_Name       ← EnchantmentData->DisplayName
    │       └── Btn_Remove      ← calls SetSelectedAppliedSlot(index) + ConfirmRemove()
    ├── ScrollBox_Available     ← built from station's AvailableEnchantments array
    │   └── [per enchant] WBP_EnchantmentListRow
    │       ├── Image_Icon
    │       ├── Text_Name + Text_Cost (GoldCost)
    │       ├── Text_LevelReq   ← grayed if player Enchanting level < RequiredEnchantingLevel
    │       └── Btn_Select      ← calls SetSelectedEnchantment(EnchantmentID)
    ├── Button_Confirm          ← calls ConfirmApply(); disabled if !CanAffordSelected()
    └── Button_Close            ← RemoveFromParent
```

### STEP A — Create widget Blueprint

1. Content Browser → right-click → Blueprint Class → pick `UVEnchantmentWidget` as parent
2. Name it `WBP_EnchantmentPanel`
3. Build the layout tree above in UMG

### STEP B — Wire the enchantment station actor

Each enchantment station in the world (smithy, mage tower, etc.) is a Blueprint actor:

1. Add a component `UVEnchantmentStationComponent` (pure Blueprint — no C++ needed)
2. Add `TArray<UVEnchantmentData*> AvailableEnchantments` as an editor-assigned property
3. On `Interact` event:
   - Create `WBP_EnchantmentPanel` and add to viewport at `EnchantmentWidgetZOrder` (35)
   - Call `WBP_EnchantmentPanel.ShowEnchantmentsForWeapon(EquippedWeapon)` or `ShowEnchantmentsForArmor(EquippedArmor)` depending on which item the player wants to enchant
4. Pass the station's `AvailableEnchantments` array to the scroll box builder in `OnEnchantmentPanelRefreshed`

### STEP C — Register DataAssets in BP_DataRegistry

In `BP_DataRegistry::BeginPlay` (after all existing DA registration calls):

```blueprint
// For each enchantment DataAsset (DA_Enchant_SteelImprint, etc.):
VEnchantmentSystem::RegisterEnchantmentData(DA_Enchant_SteelImprint)
VEnchantmentSystem::RegisterEnchantmentData(DA_Enchant_SwiftWeave)
VEnchantmentSystem::RegisterEnchantmentData(DA_Enchant_IronBinding)
// ... all enchantment DataAssets

// For each companion bond item recipe:
VCraftingSystem::RegisterBondItemRecipe("Recipe_KethBondItem", DA_Recipe_KethBondItem)
VCraftingSystem::RegisterBondItemRecipe("Recipe_SerivaBondItem", DA_Recipe_SerivaBondItem)
// ... all 8 companion bond recipes (one per companion)
```

The `RegisterBondItemRecipe` RewardRecipeID must match the `RewardRecipeID` broadcast by `VPersonalQuestTracker::OnPersonalQuestCompleted` for that companion's arc.

### STEP D — Implement BIEs in WBP_EnchantmentPanel

| BIE | Blueprint Action |
|-----|-----------------|
| `OnEnchantmentPanelRefreshed(Name, Used, Max)` | Rebuild applied slot entries + available list; update header text and slot counter |
| `OnEnchantmentConfirmed(Enchantment)` | Play apply animation; show "+EnchantmentName" flash; call `OnEnchantmentPanelRefreshed` logic |
| `OnEnchantmentFailed(FailReason)` | Show error toast: "Slots Full" / "Already Applied" / "Level Too Low" / "Not Enough Gold" |
| `OnEnchantmentRemoveConfirmed(RemovedID)` | Play remove animation; update slot display |

```
Event: OnEnchantmentPanelRefreshed (BIE)
  │ ItemName (FText)  UsedSlots (int32)  MaxSlots (int32)
  ▼
[Sequence]
  │
  │ Then 0 — Update header
  ├──► [Set Text] ◄── GET ItemNameLabel   ◄── ItemName
  │    [Format Text] "Slots: {0} / {1}"  Arg0=UsedSlots  Arg1=MaxSlots
  │    ──► [Set Text] ◄── GET SlotCountLabel
  │
  │ Then 1 — Rebuild applied slot list
  ├──► [Remove All Children] ◄── GET AppliedSlotBox
  │    [Get Applied Enchantments (Pure)] ◄── GET EnchantmentSystem  ◄── ItemKey
  │    [For Each Loop]
  │      │ Array Element (UVEnchantmentData*)
  │      ▼
  │    [Create Widget] ◄── WBP_EnchantSlotEntry
  │    [Init Slot Entry] ◄── EnchantmentData: Element
  │    [Bind Event to OnRemoveClicked] ──► SetSelectedAppliedSlot(ElementID) → ConfirmRemove()
  │    [Add Child] ◄── GET AppliedSlotBox
  │
  │ Then 2 — Refresh affordability on available list
  └──► [For Each Child] ◄── GET AvailableScrollBox
         │ Each WBP_EnchantOption child
         ▼
       [Update Affordability] ◄── pass current gold from VCurrencyManager

──────────────────────────────────────────────────────

Event: OnEnchantmentConfirmed (BIE)
  │ Enchantment (UVEnchantmentData*)
  ▼
[Play Animation] ◄── Anim_EnchantApply   (glow flash on AppliedSlotBox)
    │ On Finished
    ▼
[Format Text] "+{0}"  Arg0 ◄── Enchantment → DisplayName
──► [Set Text] ◄── GET ConfirmFlashLabel
    ▼
[Set Visibility] ◄── GET ConfirmFlashLabel  ◄── Visible
    ▼
[Play Animation] ◄── Anim_ConfirmFadeOut
    │ On Finished
    ▼
[Set Visibility] ◄── GET ConfirmFlashLabel  ◄── Collapsed

(then re-run OnEnchantmentPanelRefreshed logic to rebuild slot list)

──────────────────────────────────────────────────────

Event: OnEnchantmentFailed (BIE)
  │ FailReason (EVEnchantFailReason)
  ▼
[Switch on EVEnchantFailReason]
  SlotsAtMax     ──► ErrorText = "No enchantment slots remaining"
  AlreadyApplied ──► ErrorText = "Enchantment already applied"
  LevelTooLow    ──► ErrorText = "Enchanting level too low"
  NotEnoughGold  ──► ErrorText = "Not enough Vethri"
  ▼
[Set Text] ◄── GET ErrorToastLabel  ◄── ErrorText
[Set Visibility] ◄── GET ErrorToast  ◄── Visible
[Play Animation] ◄── Anim_ErrorShake  (target ErrorToast)
[Delay] ◄── 2.5 s
[Set Visibility] ◄── GET ErrorToast  ◄── Collapsed

──────────────────────────────────────────────────────

Event: OnEnchantmentRemoveConfirmed (BIE)
  │ RemovedID (FName)
  ▼
[Play Animation] ◄── Anim_EnchantRemove   (fade-out on the removed slot entry)
    │ On Finished
    ▼
(re-run OnEnchantmentPanelRefreshed logic — rebuilds slot list with one fewer entry)
```
> **Why re-run Refreshed logic inside Confirmed/RemoveConfirmed:** Both events change the applied slot count. Re-running the panel refresh keeps the slot counter and applied list always in sync without maintaining a separate update path.
> **Why delay 2.5 s on error toast:** "Level Too Low" is the most complex message — players need a moment to register they need to level their enchanting skill before dismissing it.

**Wiring checklist:**
- [ ] `WBP_EnchantmentPanel` parent class = `UVEnchantmentWidget`
- [ ] All 4 BIEs implemented
- [ ] Station actor passes its `AvailableEnchantments` list to the scroll box
- [ ] `BP_DataRegistry::BeginPlay` calls `RegisterEnchantmentData` for all DA_Enchant assets
- [ ] `BP_DataRegistry::BeginPlay` calls `RegisterBondItemRecipe` for all 8 companion bond recipes
- [ ] `ConfirmApply()` button is disabled (`!CanAffordSelected()`) when player can't afford it
- [ ] Enchanting level-locked options are shown grayed, not hidden
- [ ] `VEnchantmentSystem` is accessed via `GetGameInstance → GetSubsystem` (never construct one manually)

---

## Part 22 — Shop Item Slot Widget (WBP_ShopItemSlotWidget)

### Visual preview
```
┌────────────────────────────────────────────────────┐
│  ┌────────────────────────────────────────────┐    │
│  │ [🧪] Hearthvial              120 G         │    │
│  │      Restores 50% HP      [−] 1 [+] [BUY] │    │
│  ├────────────────────────────────────────────┤    │
│  │ [⚔] Steel Longsword NEW    840 G         │    │
│  │      Two-hand weapon      [−] 1 [+] [BUY] │    │
│  ├────────────────────────────────────────────┤    │
│  │░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│    │
│  │░[🧪] Echo Dust   MAX STACK  ░ 60 G [gray]░│    │
│  │░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░│    │
│  └────────────────────────────────────────────┘    │
│   ↑ each row is one WBP_ShopItemSlotWidget         │
└────────────────────────────────────────────────────┘
```

### What this widget does

`WBP_ShopItemSlotWidget` is a **single row** in either the shop's buy panel or the player's sell panel inside `WBP_ShopWidget`. Every item in the shop's stock list is one instance of this widget. It shows the item icon, name, price, and a quantity spinner (`Btn_Decrease` / `Txt_Quantity` / `Btn_Increase`) so the player can choose how many to buy before hitting `Btn_Buy`.

The C++ class `UVShopItemSlotWidget` owns all state (stored ItemID, Price, affordability, max-stack flag, selection state). Blueprint owns all visuals — it responds to C++ events (`OnSlotDataReady`, `OnSelectionChanged`, `OnAffordabilityChanged`, `OnNewThisVisitChanged`) and calls C++ functions (`NativeOnSlotClicked`, `ConfirmBuy` on the parent shop) when the player interacts.

**C++ class:** `UVShopItemSlotWidget` — `Economy/VShopItemSlotWidget.h`
**Blueprint name:** `WBP_ShopItemSlotWidget`
**Content path:** `Content/UI/Economy/WBP_ShopItemSlotWidget`
**Parent class:** `UVShopItemSlotWidget` (must be selected at creation — NOT plain UserWidget)
**Created by:** `WBP_ShopWidget::OnShopOpened` via `Create Widget` for each item ID in the shop's stock
**Z-Order:** Not viewport-level — added as a child to `WBP_ShopWidget`'s Scroll Box via `Add Child`

---

### STEP A — Designer: Create the widget and build the layout

#### How to create with the correct parent class

> If you create this as a plain UserWidget, none of the C++ BIEs will appear. You MUST use the C++ class as the parent.

1. In the Content Browser, enable **Show C++ Classes**: View Options (bottom right of Content Browser) → toggle on **Show C++ Classes**
2. In the search bar, type `VShopItemSlotWidget` — a grey C++ icon entry appears
3. Right-click it → **Create Blueprint class based on UVShopItemSlotWidget**
4. Name it `WBP_ShopItemSlotWidget`, save to `Content/UI/Economy/`
5. Open the new Blueprint → go to the **Designer** tab

#### UMG layout tree

Build this hierarchy in the Designer panel. Each widget must have **Is Variable** checked (select the widget → Details panel → Is Variable = true) or Blueprint code cannot reference it.

```
Canvas Panel  (root — size-to-content or fixed 480×64)
│
├── [fill]  Btn_Item                    ← Full-slot click area; Is Variable ✓
│                                          This button covers the entire row.
│                                          OnClicked → NativeOnSlotClicked()
│
├── [left]  Img_ItemIcon                ← Item icon image; Is Variable ✓
│           pos (8, 8)  size 48×48         Set Brush from Texture in OnSlotDataReady
│
├──         Txt_ItemName                ← Item display name; Is Variable ✓
│           pos (64, 12)  size 220×20      Set Text in OnSlotDataReady
│
├── [right] Txt_Price                   ← Gold price label; Is Variable ✓
│           pos (-220, 12)  size 120×20    Set Text in OnSlotDataReady
│                                          Color changes in OnAffordabilityChanged
│
├── [right] Horizontal Box [Spinner]    ← Quantity picker row; Is Variable ✓
│           pos (-220, 34)  size 120×22
│   ├── Btn_Decrease  [−]               ← Is Variable ✓; width 22
│   ├── Txt_Quantity                    ← Is Variable ✓; width 40; center-align
│   └── Btn_Increase  [+]               ← Is Variable ✓; width 22
│       (Set Is Enabled on Btn_Increase driven by bIsAtMaxStack)
│
├── [right] Btn_Buy  [BUY]              ← Is Variable ✓; pos (-98, 34)  size 90×22
│                                          Set Is Enabled driven by bIsAtMaxStack
│
├── [fill]  SelectionHighlight          ← Is Variable ✓; default Visibility = Collapsed
│           Border or Image, no hit-test    Shown in OnSelectionChanged(true)
│           ZOrder = 1 (above content, below overlays)
│
├── [fill]  MaxStackOverlay             ← Is Variable ✓; default Visibility = Collapsed
│           Semi-transparent grey Image    Shown when bIsAtMaxStack = true
│           ZOrder = 2
│
└── [fill]  NewBadge                    ← Is Variable ✓; default Visibility = Collapsed
            Small "NEW" Text Block or      Shown in OnNewThisVisitChanged(true)
            Image in top-right corner
            ZOrder = 3
```

> **Tip — setting widget Z-Order inside a Canvas Panel:**
> Select the child widget in the Designer hierarchy → Details panel → scroll to **Slot (Canvas Panel Slot)** → set **ZOrder**. Higher = drawn on top. The overlays (SelectionHighlight, MaxStackOverlay, NewBadge) must be above Btn_Item (ZOrder 0) so they are visually visible, but they should have **No Hit Test** on their Visibility/Collision so click events still pass through to Btn_Item underneath.

---

### STEP B — Variables to add in My Blueprint

Before wiring any events, add two Blueprint variables. In the **My Blueprint** panel → click **+** next to Variables:

| Variable name | Type | Default | Purpose |
|---|---|---|---|
| `CurrentQuantity` | Integer | 1 | Tracks the quantity spinner value; initialized to 1 in OnSlotDataReady |
| `OwningShopWidget` | VShop Widget (Object Reference) | None | Back-reference to the parent WBP_ShopWidget; set by the parent after Create Widget; used by Btn_Buy to call ConfirmBuy |

> **Why `OwningShopWidget` and not Get Owning Player/Get Parent Widget?**
> `Get Parent Widget` in UMG returns the panel container, not the logical parent screen. The safest pattern is a manually assigned back-reference. WBP_ShopWidget sets this immediately after `Create Widget` and before `Add Child`, so it is always valid when Btn_Buy fires.

---

### STEP C — OnSlotDataReady: The init function

`OnSlotDataReady` is a **BlueprintImplementableEvent** — it appears in the **Override** dropdown in the Event Graph (top-left). Do NOT search for it in the graph; select it from the Overrides list.

This is the most complex event. It has **5 independent concerns** that must all run from one event. Use a **Sequence** node to split the single exec into 5 tracks.

> **Why Sequence and not just chaining?**
> Each concern (name, price, afford-color, max-stack state, quantity reset) touches a different widget. They are data-independent — none of them needs the result of another. Sequence makes this explicit and keeps the graph readable. You do NOT need a Sequence if you're inside a Branch arm — branch arms are already sequential within themselves.

#### Full event graph

```
┌───────────────────────────────────────────────────────────────────────────────┐
│  Event OnSlotDataReady                                                        │
│  ────────────────────                                                         │
│  InItemID      [FName]  ──────────────────────────────────────────────────►  │
│  InPrice       [int32]  ──────────────────────────────────────────────────►  │
│  bInCanAfford  [bool]   ──────────────────────────────────────────────────►  │
│  bInIsAtMaxStack [bool] ──────────────────────────────────────────────────►  │
│  ▶ exec out ─────────────────────────────────────────────────────────────►   │
└───────────────────────────────────────────────────────────────────────────────┘
         │ exec
         ▼
┌──────────────┐
│  Sequence    │
│  ▶ Then 0 ──►│── [ Item name track ]
│  ▷ Then 1 ──►│── [ Price + color track ]
│  ▷ Then 2 ──►│── [ Afford-color track ]
│  ▷ Then 3 ──►│── [ Max-stack state track ]
│  ▷ Then 4 ──►│── [ Quantity reset track ]
└──────────────┘
```

---

#### Then 0 — Item name

Sets the item display name from the DataRegistry.

```
Sequence Then 0
    │ exec
    ▼
┌─────────────────────────────────────────────────────────────────────┐
│  Get Data Registry  [Pure — no exec pins, floats inline]            │
│  Return Value ──────────────────────────────────────────────────►   │
└─────────────────────────────────────────────────────────────────────┘
    │ (Return Value) ref to UVDataRegistry
    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  Get Item (Callable — has exec)                                      │
│  ▶ exec in ◄── Sequence Then 0                                       │
│  Item ID ◄──── InItemID (from event node)                            │
│  Return Value ──────────────────────────────────────────────────►    │
│  ▶ exec out ─────────────────────────────────────────────────────►  │
└──────────────────────────────────────────────────────────────────────┘
    │ (Return Value) UVItemData* object reference
    │
    ▼ drag off → search "Display Name"
┌──────────────────────────────────────────────────────────────────────┐
│  Get Display Name  [Pure — member getter, no exec]                   │
│  Return Value (FText) ──────────────────────────────────────────►   │
└──────────────────────────────────────────────────────────────────────┘
    │ (FText)
    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  Set Text  (Txt_ItemName)                                            │
│  ▶ exec in ◄── Get Item exec out                                     │
│  Target ◄──── GET Txt_ItemName (variable)                            │
│  In Text ◄─── Get Display Name return value (FText)                  │
└──────────────────────────────────────────────────────────────────────┘
```

> **Why Get Display Name returns FText and not FString:**
> `FText` is UE5's localization-aware text type. `Set Text` on a UTextBlock also takes `FText`. They connect directly without any conversion node. If you see a pink auto-conversion node (`To Text (String)`) inserted automatically, remove it — it means the chain went through `FString` somewhere. Get Display Name → Set Text In Text is a direct FText→FText connection.

> **Why Get Data Registry has no exec pins:**
> `UVDataRegistry::Get()` is marked `BlueprintPure` in C++. Pure functions have no exec pins — they float inline and evaluate when their output is needed. `GetItem()` is `BlueprintCallable` and has exec pins. This means Get Data Registry does NOT sit in the exec chain, but Get Item does. The exec runs: Sequence → Get Item → Set Text. Get Data Registry floats above as a data supplier.

---

#### Then 1 — Price text

Converts the integer price to text and displays it with a " Vethri" suffix.

```
Sequence Then 1
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  To Text (Integer)  [Pure]                                             │
│  Value ◄──── InPrice (from event node)                                 │
│  Return Value (FText) ─────────────────────────────────────────────►  │
└────────────────────────────────────────────────────────────────────────┘
    │ (FText)
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  Append  [Pure]                                                        │
│  A ◄──── To Text (Integer) return value                                │
│  B ◄──── " Vethri"  (string literal typed directly on the pin)         │
│  Return Value (FText) ─────────────────────────────────────────────►  │
└────────────────────────────────────────────────────────────────────────┘
    │ (FText)
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  Set Text  (Txt_Price)                                                 │
│  ▶ exec in ◄── Sequence Then 1                                         │
│  Target ◄──── GET Txt_Price (variable)                                 │
│  In Text ◄─── Append return value                                      │
└────────────────────────────────────────────────────────────────────────┘
```

> **To tweak later:** Change `" Vethri"` to `" G"` or any other currency shorthand by editing the literal string on the Append B pin. The C++ never touches this string — it is purely visual.

---

#### Then 2 — Affordability color on Txt_Price

Sets the price text color based on whether the player can currently afford this item.

```
Sequence Then 2
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  Branch                                                                │
│  ▶ exec in ◄── Sequence Then 2                                         │
│  Condition ◄── bInCanAfford (from event node)                          │
│  True ───────────────────────────────────────────────────────────────► │
│  False ──────────────────────────────────────────────────────────────► │
└────────────────────────────────────────────────────────────────────────┘
         │ True exec                        │ False exec
         ▼                                  ▼
  ┌─────────────────────────────┐   ┌─────────────────────────────────┐
  │  Set Color and Opacity      │   │  Set Color and Opacity          │
  │  (Txt_Price)                │   │  (Txt_Price)                    │
  │  Target ◄── GET Txt_Price   │   │  Target ◄── GET Txt_Price       │
  │  In Color: R=1 G=1 B=1 A=1 │   │  In Color: R=1 G=0 B=0 A=1     │
  │  (white — normal)           │   │  (red — cannot afford)          │
  └─────────────────────────────┘   └─────────────────────────────────┘
```

> **How to set RGBA without a wire:**
> Right-click the **In Color and Opacity** pin → **Split Struct Pin** → right-click the resulting **Specified Color** pin → **Split Struct Pin** again. This exposes R, G, B, A as individual float pins. Type the literal values directly. No node needed.

---

#### Then 3 — Max-stack state

When the player already has a full stack of this item, the slot becomes non-interactive. This disables the buy/increase buttons and shows the grey overlay.

```
Sequence Then 3
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  Branch                                                                │
│  ▶ exec in ◄── Sequence Then 3                                         │
│  Condition ◄── bInIsAtMaxStack (from event node)                       │
│  True ───────────────────────────────────────────────────────────────► │
│  False ──────────────────────────────────────────────────────────────► │
└────────────────────────────────────────────────────────────────────────┘
         │ True exec                            │ False exec
         ▼                                      ▼
  ┌───────────────────────────────┐    ┌───────────────────────────────┐
  │  Set Is Enabled (Btn_Buy)     │    │  Set Is Enabled (Btn_Buy)     │
  │  New Is Enabled: [ ] = false  │    │  New Is Enabled: [✓] = true   │
  └───────────┬───────────────────┘    └───────────┬───────────────────┘
              │ exec                               │ exec
              ▼                                    ▼
  ┌───────────────────────────────┐    ┌───────────────────────────────┐
  │  Set Is Enabled (Btn_Increase)│    │  Set Is Enabled (Btn_Increase)│
  │  New Is Enabled: [ ] = false  │    │  New Is Enabled: [✓] = true   │
  └───────────┬───────────────────┘    └───────────┬───────────────────┘
              │ exec                               │ exec
              ▼                                    ▼
  ┌───────────────────────────────┐    ┌───────────────────────────────┐
  │  MaxStackOverlay              │    │  MaxStackOverlay              │
  │  Set Visibility [Visible]     │    │  Set Visibility [Collapsed]   │
  └───────────────────────────────┘    └───────────────────────────────┘
```

> **Why no Sequence inside the Branch arms:**
> Each Branch arm is already sequential — exec flows straight down from node to node. Sequence is only needed when ONE exec pin must split into MULTIPLE parallel tracks. Inside a True or False arm, you just chain nodes vertically.

> **Widget category for Set Is Enabled:**
> When you search `Set Is Enabled` after dragging off a Button reference, select the result in the **Widget** category (not Behavior or Actor). The Widget version operates on the UMG button's enabled/disabled interactive state.

---

#### Then 4 — Reset quantity to 1

Initializes the spinner display to 1 every time the slot is initialized (e.g. when opening a new shop).

```
Sequence Then 4
    │ exec
    ▼
┌───────────────────────────────────────────────────────────────────────┐
│  SET  CurrentQuantity                                                 │
│  ▶ exec in ◄── Sequence Then 4                                        │
│  Value ◄──── Integer Literal 1  (click the green dot, type 1)         │
│  ▶ exec out ──────────────────────────────────────────────────────►  │
│  Return Value (int32) ────────────────────────────────────────────►  │
└───────────────────────────────────────────────────────────────────────┘
    │ exec out                │ Return Value (int32 = 1)
    ▼                         ▼
┌──────────────────────────┐  ┌──────────────────────────┐
│  Set Text (Txt_Quantity) │  │  To Text (Integer)       │
│  ▶ exec in ◄─────────────┘  │  Value ◄── SET Return    │
│  Target ◄── Txt_Quantity    │  Return Value (FText) ─► │
│  In Text ◄── To Text Return │                          │
└──────────────────────────┘  └──────────────────────────┘
```

> **Why wire from the SET's output pin and not a separate Literal 1:**
> The SET node passes its assigned value through on the output pin. Wiring SET → To Text reuses the same value without a second literal node, keeping the graph clean. This is the standard UE5 "set then display" pattern.

---

### STEP D — Button events

#### Btn_Item OnClicked → NativeOnSlotClicked

The slot background button. Clicking it selects this item in the parent shop (routes through C++ which broadcasts `OnSlotClicked(ItemID)` to `WBP_ShopWidget`).

**How to wire:**
- In the **Designer** tab, select `Btn_Item`
- Details panel → Events section → click **+** next to **On Clicked**
- This auto-creates an event node in the Event Graph

```
Event  On Clicked  (Btn_Item)
    │ exec
    ▼
┌─────────────────────────────────┐
│  NativeOnSlotClicked            │
│  Target: Self  (default)        │
│  (no inputs — C++ reads state)  │
└─────────────────────────────────┘
```

`NativeOnSlotClicked` is `BlueprintCallable` — it has exec pins. No data pins needed; C++ reads `ItemID` and `bIsAtMaxStack` from its own stored state.

---

#### Btn_Decrease OnClicked

Decrements `CurrentQuantity`, clamps to minimum 1, updates the display.

```
Event  On Clicked  (Btn_Decrease)
    │ exec
    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  SET  CurrentQuantity                                                │
│  ▶ exec in                                                           │
│  Value ◄── Max (Integer)                                             │
│             ▲ A = Subtract Integer                                   │
│                 ▲ A = GET CurrentQuantity                            │
│                 ▲ B = 1  (literal)                                   │
│             ▲ B = 1  (literal — clamp floor)                         │
│  ▶ exec out ─────────────────────────────────────────────────────►  │
│  Return Value ────────────────────────────────────────────────────► │
└──────────────────────────────────────────────────────────────────────┘
    │ exec out                  │ Return Value
    ▼                           ▼
┌─────────────────────────┐  ┌──────────────────┐
│  Set Text (Txt_Quantity)│◄─┤  To Text (Integer)│
│  Target ◄── Txt_Quantity│  │  Value ◄── Return │
└─────────────────────────┘  └──────────────────┘
```

**Search terms for nodes:**
- `Max` → select **Max (Integer)** in Math category
- `Integer - Integer` — appears as a `-` node with two integer inputs

---

#### Btn_Increase OnClicked

Increments `CurrentQuantity`, caps at 99 (UI convenience cap — actual stock validation happens in `ConfirmBuy`).

```
Event  On Clicked  (Btn_Increase)
    │ exec
    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  SET  CurrentQuantity                                                │
│  ▶ exec in                                                           │
│  Value ◄── Min (Integer)                                             │
│             ▲ A = Add Integer                                        │
│                 ▲ A = GET CurrentQuantity                            │
│                 ▲ B = 1  (literal)                                   │
│             ▲ B = 99  (literal — UI cap)                             │
│  ▶ exec out ─────────────────────────────────────────────────────►  │
│  Return Value ────────────────────────────────────────────────────► │
└──────────────────────────────────────────────────────────────────────┘
    │ exec out                  │ Return Value
    ▼                           ▼
┌─────────────────────────┐  ┌──────────────────┐
│  Set Text (Txt_Quantity)│◄─┤  To Text (Integer)│
│  Target ◄── Txt_Quantity│  │  Value ◄── Return │
└─────────────────────────┘  └──────────────────┘
```

**Search terms:** `Min` → select **Min (Integer)**.

> **To tweak later:** Change the `99` literal to adjust the max quantity cap. This does not affect game validation — `ConfirmBuy` in C++ validates the actual purchase. This is purely a UX upper bound on the spinner.

---

#### Btn_Buy OnClicked → ConfirmBuy

Calls `ConfirmBuy` on the parent `WBP_ShopWidget` with the currently selected item ID and chosen quantity.

```
Event  On Clicked  (Btn_Buy)
    │ exec
    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  Confirm Buy                                                         │
│  ▶ exec in ◄── (event)                                               │
│  Target ◄────── GET OwningShopWidget                                 │
│  Item ID ◄───── Get Item ID  [Pure, no exec]                         │
│                 └── Target: Self                                     │
│  Quantity ◄──── GET CurrentQuantity                                  │
└──────────────────────────────────────────────────────────────────────┘
```

- `ConfirmBuy` is `BlueprintCallable` on `VShopWidget` — it has exec pins
- `Get Item ID` is `BlueprintPure` on `UVShopItemSlotWidget` — no exec pins, floats inline
- `OwningShopWidget` is the Blueprint variable you added in STEP B

> **If OwningShopWidget is None at runtime:** The slot was not initialized properly by WBP_ShopWidget. See STEP E below.

---

### STEP E — BIE events

These three events are called by C++ at any time after init to update the visual state. They appear in the **Override** dropdown (top-left of the Event Graph, next to the function list). Do NOT right-click the graph to search for them — select from Overrides.

#### OnSelectionChanged (bNowSelected)

> Fired when the player clicks a slot and the parent shop designates it as selected (or deselected). Show a visual highlight ring.

```
Event OnSelectionChanged  ← bNowSelected [bool]
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────┐
│  Branch                                                            │
│  Condition ◄── bNowSelected                                        │
│  True  ──►  SelectionHighlight  Set Visibility [Visible]           │
│  False ──►  SelectionHighlight  Set Visibility [Collapsed]         │
└────────────────────────────────────────────────────────────────────┘
```

> **To tweak later:** Replace Set Visibility with **Play Animation** (e.g. a short fade-in for the highlight border) for a more polished feel. The bool still drives which animation direction to use.

---

#### OnAffordabilityChanged (bNowAffordable)

> Fired when the player's gold changes mid-session (e.g. they bought something) and C++ re-evaluates whether they can afford this slot.

```
Event OnAffordabilityChanged  ← bNowAffordable [bool]
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────────┐
│  Branch                                                                │
│  Condition ◄── bNowAffordable                                          │
│  True  ──►  Txt_Price  Set Color and Opacity  [R=1 G=1 B=1 A=1 white] │
│  False ──►  Txt_Price  Set Color and Opacity  [R=1 G=0 B=0 A=1 red]   │
└────────────────────────────────────────────────────────────────────────┘
```

> **Relation to OnSlotDataReady Then 2:**
> Then 2 sets the initial color at slot creation. `OnAffordabilityChanged` updates it later if the player's gold changes while the shop is open. Both use the exact same Branch → Set Color and Opacity pattern — you can extract it to a custom function (`UpdatePriceColor(bAffordable)`) and call it from both events to avoid duplication.

---

#### OnNewThisVisitChanged (bNowNew)

> Fired only by `WBP_TradeWidget` (Fettlewick's trading post) to show a "NEW" badge on items that are new to the rotating stock this visit. Standard shops never call this — wire it anyway.

```
Event OnNewThisVisitChanged  ← bNowNew [bool]
    │ exec
    ▼
┌────────────────────────────────────────────────────────────────────┐
│  Branch                                                            │
│  Condition ◄── bNowNew                                             │
│  True  ──►  NewBadge  Set Visibility [Visible]                     │
│  False ──►  NewBadge  Set Visibility [Collapsed]                   │
└────────────────────────────────────────────────────────────────────┘
```

---

### STEP F — OwningShopWidget back-reference (wired in WBP_ShopWidget)

`WBP_ShopItemSlotWidget` needs to know which shop it belongs to so `Btn_Buy` can call `ConfirmBuy`. This reference is set by the parent **WBP_ShopWidget** immediately after creating each slot — not inside the slot itself.

In `WBP_ShopWidget`'s `OnShopOpened` event graph, inside the `For Each Loop` body:

```
For Each Loop  (over ShopInventory array)
    │ exec (Loop Body)
    ▼
┌───────────────────────────────────────────────────────────────────────┐
│  Create Widget                                                        │
│  Class = WBP_ShopItemSlotWidget                                       │
│  Return Value ─────────────────────────────────────────────────────► │
└───────────────────────────────────────────────────────────────────────┘
    │ exec out                    │ Return Value (WBP_ShopItemSlotWidget ref)
    ▼                             │
┌───────────────────────────────┐ │ also wire here ↓
│  SET OwningShopWidget         │◄┘
│  (on the new slot widget)     │  Target = new slot widget ref
│  Value = SELF (this shop)     │  drag from Return Value → SET OwningShopWidget
└───────────────┬───────────────┘
                │ exec
                ▼
┌───────────────────────────────────────────────────────────────────────┐
│  Initialize Slot  (BlueprintCallable)                                 │
│  Target ◄── slot widget ref                                           │
│  In Item ID ◄── Array Element (from For Each Loop)                   │
│  In Price ◄──── Get Buy Price(ItemID, GoldValue)  [Pure]             │
│  b In Can Afford ◄── Can Afford Item(ItemID, GoldValue)  [Pure]      │
│  b In Is At Max Stack ◄── (inventory check — optional, default false) │
└───────────────────────────────────┬───────────────────────────────────┘
                                    │ exec
                                    ▼
┌───────────────────────────────────────────────────────────────────────┐
│  Add Child (Stock List Scroll Box)                                    │
│  Content ◄── slot widget ref                                          │
└───────────────────────────────────────────────────────────────────────┘
```

> **Order matters:** SET OwningShopWidget BEFORE Initialize Slot. Initialize Slot fires OnSlotDataReady which Blueprint implements — if Btn_Buy were somehow clicked before OwningShopWidget is set (it can't be since the widget isn't added to viewport yet, but it's good practice), it would crash.

---

### Wiring checklist — WBP_ShopItemSlotWidget

- [ ] Created with parent class `UVShopItemSlotWidget` (NOT plain UserWidget)
- [ ] All 8 named widgets have **Is Variable** checked: `Btn_Item`, `Img_ItemIcon`, `Txt_ItemName`, `Txt_Price`, `Btn_Decrease`, `Txt_Quantity`, `Btn_Increase`, `Btn_Buy`
- [ ] Overlay widgets created and default Visibility = Collapsed: `SelectionHighlight`, `MaxStackOverlay`, `NewBadge`
- [ ] Two Blueprint variables added: `CurrentQuantity` (int32, default 1) and `OwningShopWidget` (VShop Widget object ref)
- [ ] `OnSlotDataReady` implemented via Sequence with 5 tracks (Then 0–4)
- [ ] Then 0: item name from DataRegistry → Txt_ItemName
- [ ] Then 1: price integer → " Vethri" append → Txt_Price
- [ ] Then 2: bInCanAfford → price text color (white / red)
- [ ] Then 3: bInIsAtMaxStack → disable Btn_Buy + Btn_Increase + show/hide MaxStackOverlay
- [ ] Then 4: SET CurrentQuantity = 1 → To Text → Set Text Txt_Quantity
- [ ] `Btn_Item` OnClicked → `NativeOnSlotClicked` (target: self)
- [ ] `Btn_Decrease` OnClicked → Max(CurrentQuantity−1, 1) → SET + display
- [ ] `Btn_Increase` OnClicked → Min(CurrentQuantity+1, 99) → SET + display
- [ ] `Btn_Buy` OnClicked → `ConfirmBuy` (target: OwningShopWidget, ItemID: GetItemID(), Quantity: GET CurrentQuantity)
- [ ] `OnSelectionChanged(bNowSelected)` → Branch → SelectionHighlight Visibility
- [ ] `OnAffordabilityChanged(bNowAffordable)` → Branch → Txt_Price color
- [ ] `OnNewThisVisitChanged(bNowNew)` → Branch → NewBadge Visibility
- [ ] `OwningShopWidget` is set by WBP_ShopWidget BEFORE `InitializeSlot` is called

---


---

## Part 23 — Combat Speed Toggle (WBP_CombatSpeedWidget) — Phase 106

### Overview

`WBP_CombatSpeedWidget` is a small button on the combat HUD that cycles combat
speed between 1×, 2×, and 3×. C++ owns all logic; Blueprint owns the visual
presentation (label text, button animation, lock dimming).

Add the widget to the combat HUD Blueprint at ZOrder **18** (`CombatSpeedWidgetZOrder`).

---

### UMG Designer Layout

```
[CanvasPanel]
  └── [Button] SpeedButton  (anchor: top-right corner — suggested position)
        └── [HorizontalBox]
              ├── [Image] SpeedIcon        (clock/lightning icon — optional)
              └── [TextBlock] SpeedLabel   (text: "1×", font: Bold, size 18)
```

Suggested button size: 80×40px. Add a dimmed/lock overlay if desired for locked moments.

---

### STEP A — Set Up the Widget

1. Create `WBP_CombatSpeedWidget` as a Blueprint subclass of `UVCombatSpeedWidget`.
2. Add it to the combat HUD Blueprint in `BeginPlay`:
   ```
   Create Widget (WBP_CombatSpeedWidget) → Add to Viewport (ZOrder: 18)
   Store reference as CombatSpeedWidgetRef
   ```
3. The widget caches `VGameSpeedManager` and fires `OnSpeedChanged(1.0)` in `NativeConstruct`
   — no additional setup needed; the label shows "1×" immediately.

---

### STEP B — Bind the Button

In `WBP_CombatSpeedWidget` Graph:

1. Select `SpeedButton` in the Designer.
2. Add `OnClicked` binding → call `CycleSpeed()` (no arguments).
3. Optionally bind a controller input action (e.g. `IA_CycleSpeed`) in the level Blueprint:
   ```
   Enhanced Input → IA_CycleSpeed triggered → Get CombatSpeedWidgetRef → CycleSpeed()
   ```

---

### STEP C — Override BIEs

Override all three Blueprint Implementable Events in `WBP_CombatSpeedWidget`:

**`OnSpeedChanged(NewMultiplier)`:**
```
GetSpeedDisplayText() → Set Text (SpeedLabel)
Play Button "tick" animation (brief scale pulse — optional)
```

**`OnSpeedLocked()`:**
```
SpeedButton → Set IsEnabled (false)
SpeedLabel → Set ColorAndOpacity (dim gray, alpha 0.5)
```

**`OnSpeedUnlocked()`:**
```
SpeedButton → Set IsEnabled (true)
SpeedLabel → Set ColorAndOpacity (white, alpha 1.0)
OnSpeedChanged(GetCurrentSpeedMultiplier())  ← refresh label after lock ends
```

---

### STEP D — Wiring Checklist

- [ ] `WBP_CombatSpeedWidget` created as subclass of `UVCombatSpeedWidget`
- [ ] Added to combat HUD at ZOrder 18
- [ ] `SpeedButton` OnClicked → `CycleSpeed()`
- [ ] `OnSpeedChanged` overridden → updates `SpeedLabel` text
- [ ] `OnSpeedLocked` overridden → dims button
- [ ] `OnSpeedUnlocked` overridden → restores button + refreshes label
- [ ] **Do NOT** call `VGameSpeedManager::SetSpeedMultiplier()` directly from
      Blueprint — always route through `CycleSpeed()` or the widget to maintain
      consistent step progression

---

## Part 24 — WBP_QuestWaypointCompass (Phase 107)

**Purpose:** Directional compass arrow + cross-zone hint text for the active quest objective.
No floating 3D world markers (GDD §5.2 — compass hints only).

### UMG Layout Tree
```
WBP_QuestWaypointCompass (Canvas Panel root)
├── CompassContainer (Overlay, anchored Top-Right, ~120×120)
│   ├── ArrowImage (Image, centered, rotated by C++ angle)
│   └── DistanceText (TextBlock, below arrow — "~42m")
└── HintBar (Horizontal Box, anchored Bottom-Center, visible in hint mode only)
    └── HintText (TextBlock — "Head to Fraterna")
```

### STEP A — Add to HUD
In `BP_VHUD → Event BeginPlay`:
```
GetGameInstance → GetSubsystem (Class: VQuestWaypointSubsystem)
   → IsValid?
       YES → Create Widget (Class: WBP_QuestWaypointCompass)
           → Add to Viewport (ZOrder: 19)
```

### STEP B — Override Blueprint Implementable Events

**`OnCompassArrowUpdated(AngleDegrees, DistanceMeters)`**
```
Set Render Angle (ArrowImage) ← AngleDegrees
Set Text (DistanceText) ← Format "~{DistanceMeters | Round}m"
```

**`OnArrowModeActivated()`**
```
Set Visibility (CompassContainer) ← Visible
Set Visibility (HintBar) ← Collapsed
Play Animation: CompassReveal (fade in)
```

**`OnHintModeActivated(HintText)`**
```
Set Visibility (CompassContainer) ← Collapsed
Set Visibility (HintBar) ← Visible
Set Text (HintText) ← HintText param
Play Animation: HintReveal
```

**`OnWaypointHidden()`**
```
Set Visibility (CompassContainer) ← Collapsed
Set Visibility (HintBar) ← Collapsed
```

**`OnProximityReached()`**
```
Play Animation: ProximityPulse   (brief green flash on arrow)
Play Sound: SFX_Waypoint_Arrived
```

### STEP C — Level Designer Checklist (per AVQuestWaypointActor placed)
- [ ] Set `WaypointID` property to match `ObjectiveLocations[i].WaypointActorID` in the quest DataAsset
- [ ] Add actor tag `"QuestWaypoint"` to the actor's Tags array (Details panel)
- [ ] Optionally adjust `ProximityRadius` (default 800 cm)

### STEP D — Checklist
- [ ] `WBP_QuestWaypointCompass` added at ZOrder 19 in BP_VHUD BeginPlay
- [ ] All 5 BIEs overridden
- [ ] `OnCompassArrowUpdated` rotates the arrow image by `AngleDegrees` (not a normalized 0–1 value — use Set Render Angle directly)
- [ ] `OnProximityReached` plays a sound and animation — silence is jarring at destination
- [ ] Every placed AVQuestWaypointActor has the `"QuestWaypoint"` tag set

---

## Part 25 — WBP_CampRestWidget (Phase 108)

### Purpose
Confirmation and feedback screen for the field camp rest mechanic. Shown when
the player selects "Make Camp" from the pause menu or interacts with a campfire.

### UMG Layout

```
[WBP_CampRestWidget] (Canvas, fills viewport)
├── [Overlay] — darkened modal background
└── [Border] — centre panel
    ├── [TextBlock] TitleLabel     — "Make Camp"
    ├── [TextBlock] RestoreLabel   — "Restores 60% HP/MP"
    ├── [TextBlock] RiskLabel      — "20% dawn encounter risk"
    ├── [VerticalBox] PartyRows   — one row per party member
    │   └── [WBP_CampRestMemberRow] × N  (child widget)
    │       ├── [TextBlock] MemberName
    │       ├── [ProgressBar] HPBar (current → preview)
    │       └── [ProgressBar] MPBar (current → preview)
    ├── [Button] ConfirmButton     — "Make Camp"
    └── [Button] CancelButton      — "Cancel"
```

### STEP A — Add Widget to VHUD

In `BP_VHUD → BeginPlay`:
1. Create Widget → `WBP_CampRestWidget` → `CampRestWidget` variable
2. Add to Viewport → ZOrder **45**
3. Store ref in `CampRestWidget` variable
4. Call `IsRestAvailable()` → if false, set ConfirmButton `IsEnabled = false`

### STEP B — Populate Info Text (in `OnWidgetDataReady`)

```
GetRestorePercent() → × 100 → format "Restores {X}% HP/MP"  → RestoreLabel
GetDawnEncounterChance() → × 100 → format "{X}% dawn encounter risk" → RiskLabel
GetPartyRestPreview() → ForEach → CreateWidget(WBP_CampRestMemberRow) →
    InitRow(Preview) → Add to PartyRows
```

### STEP C — Button Wiring

- `ConfirmButton.OnClicked` → `ConfirmRest()`
- `CancelButton.OnClicked` → `CancelRest()`

### STEP D — BIE Overrides

| BIE | Blueprint action |
|-----|-----------------|
| `OnRestConfirmed()` | Disable both buttons; play night-fade animation |
| `OnRestComplete(bHadDawnEncounter, GoldFound)` | Play dawn-fade animation; if `GoldFound > 0`, show gold pickup widget; if `bHadDawnEncounter`, show "Ambush!" banner; then `RemoveFromParent` |
| `OnWidgetDataReady()` | Populate RestoreLabel, RiskLabel, and PartyRows |

### STEP E — Encounter Registration (in BP_DataRegistry BeginPlay)

```
// For each DA_Encounter_* you create in the editor:
Get Encounter Manager → RegisterEncounterAsset(DA_Encounter_Firstaria_Ambush)
Get Encounter Manager → RegisterEncounterAsset(DA_Encounter_Rimvael_Patrol)
// ... one call per DataAsset
```

Also assign `ZoneGroupID` on each `UVEncounterData` DataAsset in the Details
panel (match to VZoneIDs values, e.g. `Firstaria`, `Rimvael`).

### Checklist

- [ ] `WBP_CampRestWidget` added to viewport at ZOrder 45 when camp option selected
- [ ] All 3 BIEs implemented (`OnRestConfirmed`, `OnRestComplete`, `OnWidgetDataReady`)
- [ ] `ConfirmButton.OnClicked` → `ConfirmRest()`; `CancelButton.OnClicked` → `CancelRest()`
- [ ] `ZoneGroupID` assigned on every `UVEncounterData` DataAsset in editor
- [ ] `RegisterEncounterAsset()` called from `BP_DataRegistry::BeginPlay` for each DA
- [ ] `bForbidCampRest` set to `false` on any dungeon zone safe-rooms in editor (default = true)

**Key rules:**
- `OnRestComplete` fires **after** the rest is done — Blueprint drives all visual transitions
- `GetPartyRestPreview()` uses `CeilToInt` — preview HP/MP values are always ≥ 1 when MaxHP > 0
- Camp rest does NOT restore Waystone charges — only inn rest does
- Dawn encounter uses `AmbushChance = 1.0` (guaranteed enemy-first turn) to simulate surprise

---

## Part 26 — WBP_StaggerCelebration (Phase 109)

`UVStaggerCelebrationSystem` fires two delegates — Blueprint VHUD listens to both,
drives all VFX. C++ owns zero Niagara/post-process knowledge.

### Layout

No UMG widget is created for this phase. The stagger celebration is pure
VFX triggered from the existing VHUD Blueprint. No `WBP_*` asset required.

### STEP A — Bind delegates in BP_VHUD BeginPlay

```
Get Game Instance → Get Subsystem (VStaggerCelebrationSystem)
  → OnStaggerCelebrationStarted → Bind Event → HandleStaggerCelebrationStarted
  → OnStaggerCelebrationEnded  → Bind Event → HandleStaggerCelebrationEnded
```

`HandleStaggerCelebrationStarted` receives three params:
- `Target` — `AVBaseCharacter*` — the enemy that was staggered
- `NumShieldsShattered` — `int32` — use to scale VFX intensity
- `LastBreakElement` — `EVElementType` — use for element-tinted particle color

`HandleStaggerCelebrationEnded` receives:
- `Target` — `AVBaseCharacter*`

### STEP B — HandleStaggerCelebrationStarted implementation

```
// 1. Spawn shield shatter particles at target location
SpawnSystemAtLocation
  → System = NS_ShieldShatter
  → Location = Target.GetActorLocation()
  → Scale = (NumShieldsShattered >= StaggerLargeShakeThreshold) ? 1.5 : 1.0

// 2. Apply radial blur via MPC
GetMaterialParameterCollectionInstance(MPC_CombatPostProcess)
  → SetScalarParameterValue("RadialBlurIntensity", StaggerRadialBlurPeak)   // 0.35

// 3. Compute shake scale
Local bool bLargeShake = (NumShieldsShattered >= StaggerLargeShakeThreshold)   // 3
Local float ShakeScale = bLargeShake
    ? StaggerCameraShakeScaleLarge    // 1.2
    : StaggerCameraShakeScaleSmall    // 0.6

// 4. Play camera shake
PlayWorldCameraShake
  → ShakeClass = BP_CameraShake_StaggerHit
  → Epicenter = Target.GetActorLocation()
  → InnerRadius = 0; OuterRadius = 2000; Falloff = 1.0
  → Scale = ShakeScale

// 5. Play stagger sound cue
PlaySoundAtLocation → SFX_Shield_Shatter → Target.GetActorLocation()
```

`StaggerLargeShakeThreshold`, `StaggerRadialBlurPeak`, `StaggerCameraShakeScaleSmall`,
`StaggerCameraShakeScaleLarge` are all in `ValdruunConstants` — do NOT hardcode.

### STEP C — HandleStaggerCelebrationEnded implementation

```
// 1. Reset radial blur
GetMaterialParameterCollectionInstance(MPC_CombatPostProcess)
  → SetScalarParameterValue("RadialBlurIntensity", 0.0)

// 2. Optional: brief UI stagger icon flash on target HP bar
// VEnemyHPBarWidget::SetStaggered(true) was already called by VBattleManager — no
// extra call needed here; just ensure the blur reset happens reliably.
```

### Checklist

- [ ] `OnStaggerCelebrationStarted` bound in VHUD BeginPlay
- [ ] `OnStaggerCelebrationEnded` bound in VHUD BeginPlay
- [ ] `NS_ShieldShatter` Niagara system exists and accepts scale parameter
- [ ] `MPC_CombatPostProcess` has `RadialBlurIntensity` scalar parameter
- [ ] `BP_CameraShake_StaggerHit` camera shake class exists
- [ ] Radial blur reset to 0.0 in `HandleStaggerCelebrationEnded`
- [ ] Scale thresholds read from `ValdruunConstants` (not hardcoded)

**Key rules:**
- `OnStaggerCelebrationEnded` is the ONLY correct place to reset `RadialBlurIntensity` —
  the 0.6 s window is owned by the subsystem; do not use a Blueprint timer in parallel
- During a locked moment (`IsCelebrationActive() == true`) the `VGameSpeedManager`
  returns 1× effective speed; all Blueprint timeline/animation nodes will run at correct
  perceived speed without any extra handling
- `ForceEndCelebration()` is called by `VBattleManager::ClearCombatState()` on combat end —
  if combat ends mid-celebration the blur will be reset via `OnStaggerCelebrationEnded`;
  Blueprint must handle this delegate even if the timer hasn't fired
