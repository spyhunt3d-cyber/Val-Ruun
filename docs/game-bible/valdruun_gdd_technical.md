# Val'Ruun: The Waking Continent
## Technical Game Design Document (GDD) v1.0

---

## DOCUMENT HEADER

Title: Val'Ruun: The Waking Continent
Genre: Turn-based action RPG
Platform: PC (primary), Console (secondary — PS5, Xbox Series X, Nintendo Switch)
Engine: Unreal Engine 5 (recommended) / Unity HDRP (alternative)
Art Style: HD-2D (pixel sprites on 3D environments)
Target Rating: T (Teen) — fantasy violence, thematic darkness, mild language
Version: GDD v1.0
Target Playtime: 50–65 hours (main story) / 90–120 hours (full completion) / 140+ hours (NG+)

---

## PART 1: GAME OVERVIEW

### 1.1 Concept Summary

Val'Ruun is a single-player narrative-driven turn-based RPG. The player creates a half-race protagonist who begins as a literal shadow figure — a nameless, featureless silhouette — and resolves into their full chosen identity at a specific story-driven moment early in the game. They travel across the continent of Val'Ruun, uncovering the Seraphveil conspiracy, recruiting 8 companions, destroying 9 Null Anchors, and confronting 7 Archon bosses across a structured 8-chapter main story with an optional True Ending path.

### 1.2 Core Pillars

NARRATIVE DEPTH: Every named NPC has a secret. Every kingdom has a hidden agenda. The game's central mystery — the Seraphveil's true origin and nature — is a genuine moral dilemma with no clean resolution, not a simple villain defeat.

COMBAT MASTERY: The Break/Burst system rewards player engagement and punishes passivity. Understanding enemy elemental shield structures is the difference between efficient combat and costly attrition. Three difficulty tiers ensure accessibility without compromising the system's integrity.

COMPANION INVESTMENT: 8 recruitable characters with complete backstories, personal quest chains, and approval-based relationship arcs. They are not party slots — they are people.

WORLD COHERENCE: Every lore element connects to every other lore element. Nothing is decorative. The Old Druun linguistic system makes the world feel inhabited rather than invented.

### 1.3 Setting Overview

Continent: Val'Ruun ("The Land of Many Roots")
Nine kingdoms: Selmyra (human), Rimvael Ascendancy (ice), Aethori Concordat (air — sky islands), Maren Tidal Court (water), Embral Dominion (fire), Durmghal Underhome (earth/dwarven), Lúmaveth (light/fae), Noxvael (shadow/underground), Ferakhul (beastkin)

Current crisis: The Seraphveil — a species called Vael-Shar who predate all other races on the continent — have infiltrated all nine kingdoms over 28 years of trusted presence. 14 years ago, in a coordinated act called the Silver Convergence, they installed nine Null Anchors at ley line intersections across the continent, releasing a corruption called Nullrift. Governments are suppressing the truth to prevent panic. An underground network called The Unveiled is piecing together what's actually happening.

---

## PART 2: OPENING SEQUENCE & CHARACTER CREATION

### 2.1 Opening Intro Sequence

PRESS START TO BEGIN appears on a black screen over the Sevenfold motif (Notes 1 and 2 only).

The opening cinematic runs 3 minutes 20 seconds and is divided into 6 beats:

BEAT 1 (0:00–0:28): The continent of Val'Ruun viewed from above. Ley lines briefly visible beneath the surface. Narrator establishes the world as it was.

BEAT 2 (0:28–1:05): Fourteen years ago. The Seraphveil arrive. They are beautiful. They are welcomed. Rapid montage of 28 years of trusted integration compressed into 30 seconds.

BEAT 3 (1:05–1:48): The Silver Convergence. Nine cities simultaneously. Nine acts of sabotage. The ley lines corrupt. Governments close their reports. The Seraphveil are known to be dangerous — and the knowledge is buried.

BEAT 4 (1:48–2:18): Present day. Firstaria. The Hush — a dead forest that has been growing four feet per year for fourteen years. Elder Bram at his window with a rope of notches.

BEAT 5 (2:18–3:00): A shadow figure walking the road into Firstaria. Human-shaped but featureless — a silhouette with two faint white eye-lights. The Shadow Protagonist. The narrator asks whether the player is willing to be the person who looks.

BEAT 6 (3:00–3:20): Title card. VALDRUUN — The Waking Continent. Fade to inn interior.

SKIP RULE: Cannot be skipped on first playthrough. On subsequent playthroughs, hold any button 3 seconds to skip.

### 2.2 Shadow Protagonist System

The player character is rendered as a dark silhouette sprite (#0A0C14 with 15% edge transparency) until character creation triggers at the end of Quest 3. Two white eye-lights are rendered as additive particles that react to nearby light sources. The shadow does not cast an environmental shadow — intentional absence.

The shadow does not have a name. NPCs use entirely neutral language: "you," "traveler," "friend." Journal entries are written in second person. All dialogue choice text reads as "[Action]" rather than a named response.

CHARACTER CREATION TRIGGER: At the end of Elder Bram's Quest 3 scene, after all dialogue paths converge, Bram sets a Resonance Disc on the table. The Disc pulses twice — the second pulse a different frequency, responding to the shadow figure. The shadow begins to resolve from edges inward. Character creation screen opens. On completion, the protagonist appears fully formed in a single frame. The Disc settles silent.

### 2.3 Character Creation Sequence

Screen 1 — RACE: 8 race options (Rimvael, Aethori, Maren, Embral, Dwarf, Luminae Fae, Umbrel, Ferali). Full race selects pure racial passive.

Screen 2 — HALF-RACE: Each race has a half-race variant (e.g., Frostkin for half-Rimvael). Half-race provides access to ability trees from both parent races at reduced growth rate.

Screen 3 — NAME: Free text entry. The narrator speaks the chosen name once in the post-creation cutscene.

Screen 4 — CLASS: 11 class options with skill preview trees and weapon recommendations.

Screen 5 — WEAPON: Class-recommended weapons shown with combat animation preview.

Screen 6 — ORIGIN: "How did you come to Firstaria?" — 4 dialogue-flavor choices that set opening reputation bonuses with different factions (+5 to one of: Selmyra Standing, Unveiled Rank, Ferakhul Standing, or Maren contact access).

---

## PART 3: COMBAT SYSTEM

### 3.1 ATB+ System (Active Turn Burst)

Turn order is determined by SPD stat at battle start, displayed as a scrolling portrait queue on the right side of the HUD. Turn order can be modified by skills (delay, advance, interrupt).

ACTION ECONOMY: Each character receives per turn:
- 1 Primary Action (attack, skill, or spell)
- 1 Reaction Action (guard, parry, or dodge — can be saved for enemy turns)
- 1 Quick Action (item, reposition, or off-hand ability)

BURST BAR: Individual per character (0–100). Fills via: dealing damage (variable), receiving damage (small), perfect parries (large), and certain passive skills. Player manually triggers Burst Phase at 100. Burst Phase lasts 4–6 seconds (real-time window) for free chained attacks. Enemy AI does not act during player Burst Phase.

Level 10 unlock: Burst Phase extends by 1 second.
Level 15 unlock: Half-race activates second racial passive.

### 3.2 Break System

All non-trivial enemies have 1–5 Null Shield layers, color-coded by element. Breaking a layer requires hitting it with its elemental weakness or a shield-break skill. Depleting all layers triggers STAGGER: the enemy loses their next turn and takes ×1.5 damage for 2 turns.

Null Shield layer counts by difficulty:
- The Woven Path (Easy): standard count minus 1 layer per enemy
- The Unveiled (Normal): standard count
- The Nullborn (Hard): standard count plus 1 layer per enemy

### 3.3 Positioning System

Three rows: Vanguard, Mid, Rearguard.

Vanguard: Melee 100%, Ranged 100%, Magic 80%, Defense standard
Mid: Melee 60%, Ranged 100%, Magic 100%, Defense +5%
Rearguard: Melee 30%, Ranged 100%, Magic 100%, Defense +10%

Moving costs the Quick Action for that turn. Certain skills force repositioning as effects.

### 3.4 Momentum Gauge

Team-wide resource displayed beneath party HP bars. Fills via: kills, Breaks, and chain completions. Depleted by Ultimate skills and the most powerful class abilities. Shared across all party members.

### 3.5 Chain Reactions

Specific skill combinations (within a single character's kit or across party members) trigger visual chain effects providing bonus damage, status application, or turn order interruption. All 11 classes have at least 2 chain reaction conditions. Cross-class chains exist and are discoverable through experimentation or the Voidtracker's Resonance Scan.

### 3.6 Status Effect Registry

| Status | Duration | Effect | Cleansed by |
|--------|----------|--------|-------------|
| Bleed | 3 turns | 5% max HP/turn | Antidote Salve |
| Poison | 3 turns | 3% max HP/turn | Antidote Salve |
| Burn | 3 turns | 4% max HP/turn; fire-based | Water skill or Antidote |
| Stun | 1 turn | Lose all actions | Clearstone |
| Dizzy | 2 turns | -30% accuracy | Clearstone |
| Frozen | 1 turn | No actions; next physical hit +50% damage | Fire skill |
| Blind | 2 turns | -40% accuracy, cannot see enemy HP | Clearstone |
| Slow | 2 turns | SPD halved; acts last | Any speed buff |
| Paranoia | 1 turn | Attacks random entity (any side) | — |
| Nullrift Stack | Persistent | 5 stacks = full corruption; -20% all stats per stack | Nullward Tonic, Nulldrain skill |
| Stagger | 2 turns | Enemy-only; lose turn, take ×1.5 damage | — |
| Frenzy | Until stack clear | +50% ATK, -30% DEF | — |
| Brunt | 3 turns | DEF reduced 15% | — |
| Echo | 2 turns | Copies next skill used against bearer | — |

---

## PART 4: DIFFICULTY SYSTEM

### 4.1 Three Modes

THE WOVEN PATH (Easy):
Enemy HP: 70% | Enemy ATK: 60% | Party HP: 130% | Burst Bar fill: +40%
Null Shields: 1 fewer per enemy | Death: auto-revive once per battle
Companion AI: aggressive cover behavior | Boss telegraph: 1 turn earlier
Nullrift damage in corrupted zones: 50% reduction

THE UNVEILED (Normal):
All values at 100% baseline. Intended design experience.
Break system engagement required for efficiency from Chapter 2 onward.
Enemy AI uses full skill kits from Chapter 2 onward.

THE NULLBORN (Hard):
Enemy HP: 140% | Enemy ATK: 150% | Party HP: 80% | Burst Bar fill: -25%
Null Shields: +1 extra per enemy | Death: return to last inn
New enemy attack patterns added from Chapter 3 onward (not present on other difficulties)
Nullrift accumulates 40% faster | Burst Phase timing window: -1 second
Campfire rest restores 40% HP/MP (not full)
Enemy AI specifically targets lowest-HP party member

### 4.2 Difficulty Change Policy
Difficulty can be changed at any inn at any time with no penalty.
All achievements and trophies are available on all difficulty settings.
No content is locked behind difficulty choice.

### 4.3 Enemy Scaling Multipliers Per Chapter

| Chapter | Woven Path | Unveiled | Nullborn |
|---------|-----------|---------|---------|
| Prologue | ×0.60 | ×1.00 | ×1.20 |
| Ch. 1 | ×0.65 | ×1.05 | ×1.30 |
| Ch. 2 | ×0.68 | ×1.10 | ×1.40 |
| Ch. 3 | ×0.72 | ×1.15 | ×1.52 |
| Ch. 4 | ×0.75 | ×1.20 | ×1.65 |
| Ch. 5 | ×0.78 | ×1.28 | ×1.80 |
| Ch. 6 | ×0.80 | ×1.35 | ×1.95 |
| Ch. 7 | ×0.82 | ×1.42 | ×2.10 |
| Ch. 8 + Finale | ×0.85 | ×1.50 | ×2.30 |
| NG+ Base | ×0.90 | ×1.50 | ×2.50 |

Multipliers apply to base stats, not modified stats, to prevent stacking exploits.

---

## PART 5: PROGRESSION SYSTEMS

### 5.1 Leveling & XP

Level cap: 30 (standard) / 50 (New Game+)

XP Curve:
Lv 2: 100 XP | Lv 5: 1,500 cumulative | Lv 10: 8,000 cumulative
Lv 15: 22,500 cumulative | Lv 20: 50,000 cumulative | Lv 25: 92,000 cumulative | Lv 30: 145,000 cumulative

XP Distribution:
Active party members: 100% XP
Benched companions: 100% XP (same as active — free party swapping, no grind)

XP Sources:
- Combat (primary): scales with enemy tier
- Quest completion (significant): Iron 200 XP, Bronze 350–600 XP, Silver 800–1,200 XP, Gold 2,000–3,500 XP, Black Mark 4,000–6,000 XP
- Exploration discoveries (minor): 50–150 XP

### 5.2 Landmark Level Bonuses

Level 5: Second weapon slot unlocked — carry 2 weapons, swap freely outside combat
Level 10: Burst Phase extends by 1 second
Level 15: Half-race second racial passive activates permanently
Level 20: Class Mastery — passive +15% to class's strongest stat
Level 25: Forbidden Technique becomes unlockable
Level 30: Full Mastery — one player-chosen stat receives permanent S-tier treatment

### 5.3 Skill Points

2 points per level + 1 bonus every 5 levels
Total by Level 30: 66 points
Full class tree cost: 28 points
Full weapon tree cost: 13 points
Signature skill cost: 3 points
Forbidden Technique cost: 5 points (Level 25+ required)

### 5.4 Stat Growth by Class

Classes use letter grades (S/A/B/C/D) for growth rate in HP, MP, ATK, DEF, SPD, MAG, RES.

| Class | HP | MP | ATK | DEF | SPD | MAG | RES |
|-------|----|----|-----|-----|-----|-----|-----|
| Ruinedge | A | C | S | C | B | D | C |
| Mirrorclad | C | B | B | B | A | B | B |
| Gravewarden | S | D | A | S | D | D | B |
| Loomcaster | D | S | C | D | B | S | A |
| Nullhunter | C | B | B | C | A | B | A |
| Spiritcaller | B | A | C | C | B | A | B |
| Veilthread | C | B | B | C | S | B | C |
| Voidtracker | C | B | A | C | A | C | B |
| Stormcaller | C | B | B | D | S | B | C |
| Resonance Blade | B | B | B | B | B | B | B |
| Bloodrite Healer | B | A | D | C | C | S | A |

---

## PART 6: PARTY & COMPANION SYSTEM

### 6.1 Party Rules

Active party: 4 characters maximum (protagonist + 3 companions)
Full roster: 8 recruitable companions
Swapping: any inn, any time, no penalty to approval or progression
Benched companions: 100% XP (full rate — eliminates grind when swapping companions in), appear at next inn with brief acknowledgment dialogue

### 6.2 Companion Approval

Invisible to player (no numerical display). Behavioral indicators:
0–30: Minimal dialogue, guarded demeanor, will not discuss personal quest
31–60: Open engagement, personal quest unlocks, offers pre-boss strategic advice
61–85: Personal backstory cutscene unlocks, new skill from high approval
86–100 (Bond): Optimal combat performance, Bond Item recipe unlocked, alternate ending access

Approval triggers:
- Dialogue choices: ±1–10 per choice
- Quest outcomes: ±5–20 per outcome
- Major story decisions: ±10–30 per decision

### 6.3 Campfire Scenes

Triggers: one optional scene per inn rest when specific companion pairs are in active party
Total scenes: 28 (all combinations of 8 companions across 3.5 per pair)
Viewing all scenes requires different party configurations across the playthrough

### 6.4 Companion Roster Summary

| Name | Race | Class | Recruited | Personal Quest Theme |
|------|------|-------|-----------|---------------------|
| Keth | Ferali (Galeborn) | Voidtracker | Firstaria, Tutorial | Find surviving Foxfen clan |
| Seriva Thal | Maren (Tidesoul) | Mirrorclad | Tidegate, Ch. 2 | Expose Deep Regent's betrayal |
| Brother Voss | Dwarf (Stonemarked) | Gravewarden | Irongate, Ch. 2 | Seal Ring Seven Veil Gate |
| Sylara | Luminae (Glimmerborn) | Loomcaster | Dawnmere, Ch. 3 | Save or make peace with Verdanis |
| Cassin | Umbrel (Veilborn) | Veilthread | Duskfall, Ch. 3 | Deliver dossier without political capture |
| Talvara Ash | Embral (Ashblood) | Bloodrite Healer | Scorchwall, Ch. 4 | Destroy the Null Sanctum beneath Korratheum |
| Essa Windcall | Aethori (Galeborn) | Stormcaller | Cloudfall, Ch. 4 | Board Driftfall, defeat Archon Syreth |
| Davan | Human (Selmyran) | Ruinedge | Fraterna, Ch. 5 | Clear his name, expose Veilbound nobles |

---

## PART 7: WORLD SYSTEMS

### 7.1 Map & Fast Travel

47 Ley Beacons across Val'Ruun: 31 accessible normally, 9 inside dungeons, 7 in Seraphveil-controlled territory (must be reclaimed)

Fast travel: available between all previously visited cities, inns, and Ley Beacons
Cost: 1 Waystone charge per journey (cap 6, upgradeable to 10 via Vethran artifact)
Charges restore fully on inn rest
Unavailable during active quest stages flagged "in-progress"

Overworld sections exist between cities — optional 3–5 encounter sequences. Player chooses: walk (encounters + items + companion dialogue events) or fast-travel (skip). Walking always has upside.

### 7.2 Time System

1 in-game day = 24 real minutes (adjustable to 36 or 12 in settings)
Time advances during overworld travel and inn rest; not during dungeons (dungeons are timeless)

Time of day effects:
- Dawn (6AM–8AM): Some quests only trigger at dawn; certain NPCs only available
- Day (8AM–6PM): Full city activity, all shops open, all guild contacts at posts
- Dusk (6PM–8PM): Ferali clan prayers, Fae ritual windows, certain enemy types emerge
- Night (8PM–6AM): Some shops closed, night-specific overworld encounters, campfire trigger window

### 7.3 Weather System

Each kingdom has a regional weather table with: common states, rare states, and Nullrift weather (rare, increasingly common as story progresses).

Nullrift weather is a kingdom-specific visual indicator that Something Is Worsening. Examples:
- Rimvael: Grey aurora — deadens all ice skills in outdoor encounters
- Lúmaveth: Greying — color leaves the world progressively
- Selmyra: White mist (The Hush creeping) — increases Nullrift stack accumulation rate

Weather effects on outdoor combat: elemental skill bonuses/penalties, accuracy modifiers, and Burst Bar charge rate modifiers based on elemental affinity.

### 7.4 Inn Rest System

Cost: 50g (hamlet) to 200g (capital) per night
Rest effects: full HP/MP restoration for all party members, Waystone charge refill, campfire scene check, quest board update, companion swap availability

Camp rest (no inn): restores 60% HP/MP, no campfire, no Waystones, 20% dawn encounter chance with modest gold reward

### 7.5 City Standing

Levels: Exiled / Suspicious / Neutral / Known / Honored / Revered
Standing affects: shop prices, quest access, NPC dialogue depth, Revered-tier NPC recruitment
Starting standing varies by race (some races start Suspicious in certain cities)
Standing never resets via story events

---

## PART 8: ECONOMY

### 8.1 Currency

Gold (g): universal. All shops, quests, enemy drops.
Unveiled Marks (UM): guild-exclusive. Unveiled quest rewards only. Black Market access.
Favor: non-currency reputation with individual NPCs. Unlocks discounts, secret stock, deep dialogue.

### 8.2 Gold Income by Chapter

| Chapter | Quest Avg | Enemy Drop Avg | Shop Tier |
|---------|-----------|----------------|-----------|
| Prologue | 150g | 15–25g | Iron |
| Ch. 1 | 350g | 30–50g | Iron–Bronze |
| Ch. 2 | 600g | 60–100g | Bronze |
| Ch. 3 | 1,000g | 100–160g | Bronze–Silver |
| Ch. 4 | 1,500g | 150–220g | Silver |
| Ch. 5 | 2,200g | 200–300g | Silver–Gold |
| Ch. 6 | 3,000g | 280–380g | Gold |
| Ch. 7–8 | 4,000g+ | 350–500g | Gold–Resonant |

Economy tuned so side-quest completion enables Silver-tier equipment 1 chapter before it becomes the standard. Grinding is intentionally low-ceiling — enemy respawns occur after chapter transitions only.

**Soft Lock Prevention (Phase 65):** A minimum gold floor is enforced by VSoftLockManager. If the player falls below the cost of the cheapest inn rest in their current zone (dynamically read from VGameConstants), the next enemy kill is guaranteed to drop enough gold to cover it. This prevents the "broke and under-leveled, can't rest" soft lock without telegraphing the mechanic to the player. The floor is per-zone so it scales with the chapter.

**DataTable Integration (Phase 48):** From Phase 48 onward, enemy drop rates, shop stock tables, and gold income values are driven by UDataTable assets loaded through VDataTableRegistry, not hardcoded constants. This allows post-ship balance patches without a code change. The values in the table above represent the initial DataTable targets, not hardcoded constants.

---

## PART 9: DUNGEON DESIGN STANDARDS

### 9.1 Structure Template

Every dungeon follows 3-zone structure:
- Entry Zone: introduce the dungeon's core mechanic through low-risk encounters
- Mid Zone: escalate difficulty, introduce puzzle or environmental hazard
- Boss Zone: full multi-phase boss encounter + post-fight story beat

Every dungeon contains: 1+ collectible Memory Stone, 1 hidden chest (non-obvious path), 1 optional elite encounter, 1 internal Ley Beacon checkpoint

### 9.2 Boss Design Standards

All boss fights must have:
- Minimum 2 phases
- Unique music track
- At least 1 mechanic requiring Break, positioning, or specific skill type (not solvable by damage alone)
- Post-fight story beat of 30+ seconds
- Guaranteed drop (unique item, upgrade material, or key item)
- Visual signal for phase transitions (color shift, particle effect, music transition, or explicit animation)

### 9.3 Puzzle Types

Seal Locks: elemental glyph sequences. Solution guided by Resonance Disc resonance for Null Anchor-related puzzles.
Mirror Tests: duplicate the challenger; the copy uses the challenger's own abilities.
Resonance Chambers: silence-based navigation puzzles.
Ley Webs: exposed ley lines made physical and visible; touching triggers discharge.
Null Labyrinths: Seraphveil-built mazes where all elemental magic misfires. Must navigate using only non-elemental skills.

---

## PART 10: AUDIO SYSTEMS

### 10.1 Adaptive Music Architecture

4 simultaneous layers per location:
Layer 1: Base ambient rhythm (always active)
Layer 2: Melody (activates on COMBAT_START flag, 0.8s fade-in)
Layer 3: Percussion urgency (activates on FIRST_BREAK flag, 0.4s fade-in)
Layer 4: Full orchestral swell (activates on BURST_ACTIVE flag, instant; fades 1.2s on Burst end)

Nullrift zone modifier: all layers lose bass frequencies progressively based on corruption_intensity float (0.0–1.0). At 1.0 (maximum): near-silence with only the Resonance Disc hum tone audible.

### 10.2 The Sevenfold Motif

7-note musical phrase representing the 7 elements. Never complete before the True Ending.

Appearance schedule:
- Opening cinematic: Notes 1, 2 (distant strings)
- Elder Bram's revelation: Notes 1, 2, 3 (hummed by Bram, in-world)
- First Archon defeat: Notes 1–4 (full instrument)
- Kael's Ember drop: Notes 1–4, 7 out of order (solo horn)
- NG+ start screen: Notes 1–7, pauses before 7 (piano)
- True Ending cutscene: Notes 1–7 complete (full orchestra)

### 10.3 Voice Acting Scope

Fully voiced: all cinematic-flagged story scenes, all companion campfire scenes, all Archon boss fight dialogue
Partially voiced: guild quest briefings (ambient NPC speech, no lip-sync)
Text only with voice bark: incidental NPC dialogue (shops, greetings, ambient)

---

## PART 11: SAVE SYSTEM

### 11.1 Save Structure
3 manual save slots
1 auto-save slot (does not overwrite manual saves)

Auto-save triggers:
- Chapter transitions
- Post-boss fights
- First visit to any city
- Every 15 minutes of real time

### 11.2 Major Decision Flags

The game flags all major choice points (quest outcomes with multiple paths, boss fight dialogue choices, companion approval-critical moments) in save metadata. Loading a save from before a flagged decision preserves the decision point — players can replay major choices without losing exploration progress.

---

## PART 12: NEW GAME PLUS

### 12.1 NG+ Carry-Forward

Carries: all levels, skills, equipment, items, money, companion approval, City Standing, map reveals, Memory Stone collection
Resets: story flags, NPC quest states, dungeon completion, enemy levels

Enemy scaling in NG+: ×1.5 (Normal), ×2.0 (Hard)

### 12.2 NG+ Exclusive Content

- Archon Rematches: all 7 Archons gain an additional phase in NG+
- Vothris Herald Gauntlet: 3 EX-tier Herald enemies unlock in specific zones
- The Unveiled Archive: 8th dungeon, requires all 9 Null Anchor fragments collected across main + NG+ playthroughs
- True Ending Route: requires Kael's Ember + 2+ companion Bond items + Noxvael dossier correctly delivered

### 12.3 Level Cap Extension

NG+ extends level cap to 50. Levels 31–50 provide: 2 skill points each + 1 bonus every 5 levels. New skill tier (Tier 6) unlocks at Level 35 for each class — Mastery Evolution abilities that modify existing Forbidden Techniques.

---

## PART 13: ACCESSIBILITY

Full subtitle support: all voice lines with speaker identification
High-contrast mode: status effect icons and Null Shield layer colors
Colorblind modes: Protanopia, Deuteranopia, Tritanopia (affects all color-coded game elements)
Text size scaling: 80%, 100%, 120%, 150%
Controller remapping: full
Trigger alternatives: all trigger inputs have face button alternatives
Auto-advance dialogue: timed option available
Reduced visual effects: removes screen flash from Burst Phase transitions and critical hits
Difficulty: changeable at any time, any inn, no penalty

---

## PART 14: QUALITY ASSURANCE CHECKLIST

Per chapter release gate:
- All story flags resolve correctly across all 3 difficulty settings
- All companion approval triggers fire in sequence without overlap
- Campfire scene triggers do not double-fire on same-night inn rest
- All Null Anchor story flags connect correctly to Cascade finale trigger
- Fast travel disabled flags clear correctly on quest stage completion
- All enemy encounter tables load correct tier for chapter
- Memory Stone collection tracker accurate
- Weather system RNG seeds reset correctly on save load
- Inn cost deduction triggers on rest confirmation, not room selection
- All Archon fights: phase transition animations play before new phase AI activates
- Kael's Ember True Ending flag: verify sets on Paths A and C only
- Voryn fight: verify copy-skill system reads current session usage, not lifetime usage
- Difficulty scaling multipliers apply to base stats, not modified stats
- Shadow Protagonist: verify featureless render across all lighting conditions in Firstaria zones
- Character creation: verify protagonist resolves correctly for all 8 race + 11 class combinations
- Opening cinematic: verify skip function does not activate on first playthrough
- Waystone charges: verify restore correctly on inn rest, not on entry to inn
- NG+ Carry Forward: verify all listed items transfer, all listed items reset
- Pause/unpause: verify VTimeSubsystem, VWeatherSystem, and enemy spawn timers all freeze on pause and resume correctly — no accumulated delta on unpause
- First boot flag: verify VFirstBootManager sets the "first launch" flag after the opening cinematic completes, not on game launch — ensures prologue is locked only on the literal first run
- Button prompts: verify VButtonPromptWidget swaps keyboard/gamepad icons within one frame of input device change (controller connect/disconnect or mouse-move-after-gamepad)
- DataTable load: verify VDataTableRegistry successfully loads all registered DataTable assets at startup; log errors for any missing asset references before gameplay begins
- Settings slot isolation: verify player settings (difficulty, colorblind, text size, subtitles, reduced VFX) save to SaveSlot_Settings and NOT to the active game slot — game slot settings data only writes on manual save, not on settings change
- Soft lock prevention: verify VSoftLockManager gold floor triggers at the correct per-zone threshold and does NOT trigger if the player has sufficient gold (false positive check)

---

## PART 15: UI SYSTEMS AND SCREENS

This section documents all UMG widget screens implemented across the 69-phase build that are not covered in the core HUD section (PART 3).

### Core Menu Screens (Phases 9–10)
- **VMainMenuWidget** — New Game / Continue / Load Game / Settings / Quit. Continue enabled only when a save slot exists; loads the most recently modified slot automatically.
- **VPauseMenuWidget** — Resume / Save / Load / Settings / Quit to Main Menu. Pauses playtime tracking while open. Checks VSaveManager::IsDirty() before allowing quit without a confirmation dialog.
- **VSettingsWidget** — Difficulty selector (live via VDifficultySubsystem), colorblind mode (3 types), text size (4 tiers), subtitles toggle, reduced VFX toggle, day length (24/48/72 min). Snapshot-revert pattern: changes are staged as pending and only committed when the player confirms.
- **VSaveLoadWidget** — Displays all 4 save slots (3 manual + 1 auto-save) with chapter name, formatted playtime (HH:MM), and True Ending indicator. Save mode requires overwrite confirmation on occupied slots. Auto-save slot is display-only in Save mode.
- **VWorldMapWidget** — Interactive world map with Waystone fast-travel pins. Charge display updates live via VWaystoneSubsystem delegate.

### Combat HUD (Phase 9)
- **VHUD** — Party HP/MP bars, scrolling turn queue, individual Burst Bars, team Momentum Gauge, enemy Null Shield gems (color-coded by element), status effect icons. All visual rendering implemented in Blueprint via DrawHUD() BlueprintImplementableEvent hooks. Element color table matches PART 3 shield gem spec.

### Inventory & Progression Screens (Phase 9)
- **VInventoryWidget** — Item grid, weapon slots (slot 2 gated at Level 5), gold/Unveiled Marks display. Updates live from VInventoryComponent delegates.
- **VSkillTreeWidget** — Class tree and weapon tree side-by-side. SP counter updates in real-time as nodes are selected. Locked nodes show level requirement or missing prerequisite.

### Combat Flow Screens (Phase 33)
- **VBattleRewardScreen** — Post-combat XP fanfare, Level Up overlay with stat gains, SP award popup, item drop list. Dismissable after animation completes.

### Dialogue & Narrative UI (Phase 22)
- **VDialogueWidget** — Speaker portrait, subtitle line, speaker name tag. Choice buttons (up to 4) shown for decision-flag branching moments. Font size scales with text size setting.

### Chapter Announcement (Phase 57)
- **VChapterAnnouncementWidget** — Full-screen title card shown at the start of each chapter. Displays chapter number, chapter name, and the hosting kingdom's crest. Background uses a Type B illustrated still panel (see Art Direction § 5) with a soft Nullrift particle overlay for corrupted-zone chapters. Fades in over 1.5 seconds, holds for 3 seconds, fades out. Skippable with any button press.

### Loading Screen (Phase 63)
- **VLoadingScreen** — Shown during zone transitions (async level streaming). Displays a kingdom-specific hand-painted art illustration (one per kingdom — see Art Direction § 7). Includes a progress bar at the bottom, a rotating Val'Ruun sigil, and a contextual lore tip drawn from a DataTable. If loading completes before the minimum display time (1.5 seconds), the screen holds until the timer expires to prevent flicker.

### Game Over Screen (Phase 67)
- **VGameOverWidget** — Displays on full party death. Full-screen deep dark (#0A0C14). Centered text: **"The Unveiled Fall"** in Druun Script at Large text size. Soft silver-white Nullrift ambient particle field behind the text (matching the #E0DEDE Nullrift UI indicator color). Two options after a 2-second delay: **Try Again** (reload from last Beacon checkpoint) and **Return to Last Save** (load from most recent save slot). No music — only the Nullrift ambient audio modifier (bass-stripped silence). See Art Direction § 4 for full visual spec.

### First Boot Sequence (Phase 67)
- **VFirstBootManager** — Manages first-launch behavior. On the very first run: the main menu is not shown immediately. Instead, an accessibility pre-screen appears (text size, subtitles, colorblind mode) before any gameplay begins. After the player confirms accessibility settings, the main menu loads and the opening cinematic is locked to play in full (skip disabled for this first playthrough). VFirstBootManager writes a flag to the settings save slot after cinematic completion to ensure this sequence only runs once.

### Button Prompt System (Phase 68)
- **VButtonPromptWidget** — Inline widget placed wherever a button prompt is needed in the UI (e.g., "Press [A] to Confirm"). Automatically swaps between keyboard/mouse icon set and gamepad icon set based on the last active input device. Device detection is driven by AVVal'RuunPlayerController's input context events — a mouse movement or keyboard keypress switches to KB icons; any gamepad button press switches to controller icons. Swap is instantaneous (no animation).
- **VButtonPromptLibrary** — A UDataAsset holding all button icon textures organized by device (Keyboard, Xbox Gamepad, PlayStation Gamepad) and action name. The library is queried by VButtonPromptWidget at construction time and whenever device type changes. Future platform-specific builds swap only the library asset.

### Quest Tracker HUD (Phase 69)
- **VQuestTrackerWidget** — A persistent overlay in the top-right of the exploration HUD (not shown in combat or cutscenes). Displays the currently tracked active quest's name and the text of its current objective. An optional distance indicator (compass-style arrow) points toward the quest's world marker when one is registered. The player can cycle through tracked quests with a button shortcut. Automatically hides during combat (CombatContext active), cutscenes (CutsceneContext active), and menus (MenuContext active). Re-appears when ExplorationContext is restored.

### Notification System (Phase 60)
- **VNotificationWidget** — A stack-based toast queue in the corner of the HUD. Supports message types: Save Confirmed, Auto-Save, Quest Started, Quest Complete, Level Up (outside combat), Item Obtained. Messages fade in over 0.3 seconds, hold for 2 seconds, fade out over 0.5 seconds. Maximum 3 visible at once; older messages are dismissed if the queue overflows.

---

## PART 16: BUILD ARCHITECTURE — 69 PHASES

The complete C++ build sequence for Val'Ruun. Each phase depends on all prior phases.

**Implemented phases (1–11)** are marked complete. Phases 12–69 are planned.

| Phase | System | Key Classes | Status |
|-------|--------|-------------|--------|
| 1 | Foundation | VGameConstants.h, VTypes.h | ✓ Complete |
| 2 | Character Base | VBaseCharacter, VProtagonist | ✓ Complete |
| 3 | Combat Components | VStatusEffectManager, VBreakSystem, VBurstSystem, VMomentumGauge, VCombatComponent | ✓ Complete |
| 4 | World Subsystems | VDifficultySubsystem, VLeyLineSubsystem, VTimeSubsystem, VWeatherSystem, VWaystoneSubsystem | ✓ Complete |
| 5 | Classes & Skill Trees | VSkillNode, VSkillTree, VClassBase, VWeaponSkillTree | ✓ Complete |
| 6 | Items & Economy | VItemData, VWeaponData, VInventoryComponent, VCraftingSystem, VQuestData, VQuestManager, VGuildPost, VCityStanding | ✓ Complete |
| 7 | Companion System | VCompanionData, VCompanionManager, VApprovalSystem, VCampfireSystem | ✓ Complete |
| 8 | Save System | VDecisionFlag, VVal'RuunSaveGame, VSaveManager | ✓ Complete |
| 9 | UI Foundation | VHUD, VInventoryWidget, VSkillTreeWidget, VWorldMapWidget | ✓ Complete |
| 10 | Menu System | VVal'RuunGameInstance, VMainMenuWidget, VPauseMenuWidget, VSettingsWidget, VSaveLoadWidget | ✓ Complete |
| 11 | Input System | VInputConfig, VVal'RuunInputComponent, VPlayerController | ✓ Complete |
| 12 | Chain Reaction System | VChainReactionSystem | Planned |
| 13 | Companion Actor | VCompanion (actor class with approval/campfire wiring) | Planned |
| 14 | Half-Race Component | VHalfRaceComponent (dual racial passives, Level 15 unlock) | Planned |
| 15 | Dungeon Zone | VDungeonZone (zone structure, checkpoint beacons, timeless flag) | Planned |
| 16 | Game Mode & State | VGameMode, VGameState (match lifecycle, team roster) | Planned |
| 17 | Battle Manager | VBattleManager (encounter lifecycle, combatant spawning, turn queue host) | Planned |
| 18 | Enemy Base & AI | VEnemyBase, VEnemyTurnDecision (weighted skill selection, difficulty scaling) | Planned |
| 19 | Boss AI | VBossAI (multi-phase desperation patterns, stagger recovery, Null Anchor integration) | Planned |
| 20 | Skill Executor | VSkillExecutor (targeting resolution, damage application, status triggers, VFX events) | Planned |
| 21 | Dialogue Manager | VDialogueManager (line sequencing, flag checks, approval-gated variants) | Planned |
| 22 | Dialogue Widget | VDialogueWidget (portrait, subtitle, choice buttons) | Planned |
| 23 | NPC Base & Schedules | VNPCBase, VNPCScheduler (time-of-day positions, standing gate) | Planned |
| 24 | Quest Triggers | VQuestTrigger (collision-driven quest start/completion, flag writes) | Planned |
| 25 | Chapter Manager | VChapterManager (chapter transitions, name updates, auto-save trigger) | Planned |
| 26 | Inn System | VInnSystem (rest, campfire evaluation, Waystone restore, playtime) | Planned |
| 27 | Shop System | VShopSystem (buy/sell, standing-based price modifier, Exiled block) | Planned |
| 28 | Cinematic Manager | VCinematicManager (Level Sequence integration, skip delegate binding) | Planned |
| 29 | Combat Camera | VCombatCameraManager (exploration↔combat transition, skill zoom, Burst wide-shot) | Planned |
| 30 | Null Anchor Arena | VNullAnchorActor (boss zone, Nullrift field emitter, post-defeat collapse VFX) | Planned |
| 31 | Waystone Actor | VWaystoneActor (world beacon, activation, broadcast to VWaystoneSubsystem) | Planned |
| 32 | Loot System | VLootTable, VTreasureChest, VPickupActor (randomized drops, Gold pile) | Planned |
| 33 | Post-Combat Reward | VBattleRewardScreen (XP fanfare, Level Up overlay, SP popup, item list) | Planned |
| 34 | Memory Stones | VMemoryStoneActor, VMemoryStoneWidget (31 collectibles, lore log) | Planned |
| 35 | Resonance Discs | VResonanceDiscActor (12 Vethran collectibles, Resonance Magic breadcrumbs) | Planned |
| 36 | Party Swap Widget | VPartySwapWidget (bench/active swap, active-party max 3 validation) | Planned |
| 37 | Crafting Widget | VCraftingWidget (recipe browser, discipline gate, ingredient checker) | Planned |
| 38 | Shop Widget | VShopWidget (buy/sell interface, standing tier indicator, gold balance) | Planned |
| 39 | Campfire & Approval UI | VCampfireWidget, VApprovalToastWidget (scene overlay, tier-change notification) | Planned |
| 40 | Codex & Bestiary | VCodexManager, VBestiaryManager, VCodexWidget, VBestiaryWidget | Planned |
| 41 | World Map Data | VWorldMapData (zone metadata, discover/unlock state, Nullrift overlay) | Planned |
| 42 | Zone Streaming | VZoneStreamingManager (async level streaming, Nullrift-variant skybox swap) | Planned |
| 43 | Enemy Spawn System | VEnemySpawner (encounter tables by zone/chapter/difficulty, respawn suppression) | Planned |
| 44 | Ley Line & Weather Actors | VLeyLineActor, VWeatherActor (world-space VFX, corruption overlay shader) | Planned |
| 45 | Dungeon Beacon Actor | VBeaconActor (respawn registration, party-wipe teleport to last beacon) | Planned |
| 46 | NPC Dialogue Integration | Wire all named NPCs to VDialogueManager, standing/flag variant routing | Planned |
| 47 | Companion Quest Integration | Personal quest triggers, approval-gated Bond Item recipe unlocks | Planned |
| 48 | Data Table Registry | VDataTableRegistry (centralized UDataTable loading: items, enemies, dialogue, rewards) | Planned |
| 49 | Damage Calculator | VDamageCalculator (formula: ATK × skill multiplier × row × element × stagger × difficulty × chapter) | Planned |
| 50 | Balance Pass I | Enemy HP/ATK calibration, XP curve tuning, gold drop rate audit using DataTable data | Planned |
| 51 | Localization Framework | VLocalizationSubsystem (string tables, per-language font overrides, Old Druun display) | Planned |
| 52 | Achievement System | VAchievementManager (30 achievements, platform trophy API, NG+ exclusives) | Planned |
| 53 | Controller Remapping | VRemapWidget (per-action key binding override, conflict detection, save to settings slot) | Planned |
| 54 | Photo Mode | VPhotoModeComponent (pause free-camera, depth-of-field, sprite hide toggle) | Planned |
| 55 | Audio Manager | VAudioManager (4-layer adaptive music switching, SFX bank management, Sevenfold motif) | Planned |
| 56 | Performance Profiling | VProfilingSubsystem (frame budget tracking, subsystem tick logging, QA memory hooks) | Planned |
| 57 | Chapter Announcement Widget | VChapterAnnouncementWidget (full-screen title card, kingdom crest, Nullrift particle overlay) | Planned |
| 58 | Cutscene Subtitle Widget | VSubtitleWidget (speaker tag, text size scaling, reduced-VFX mode compliance) | Planned |
| 59 | Tutorial Overlay | VTutorialWidget (context-sensitive tip bubbles: Break, Burst, row switching) | Planned |
| 60 | Notification System | VNotificationWidget (stack-based toast queue: save, quest, level up, item obtained) | Planned |
| 61 | New Game Plus Manager | VNGPlusManager (carry-forward selection, NG+ flag, Level 50 cap unlock) | Planned |
| 62 | Speedrun Mode | VSpeedrunComponent (opt-in timer, category selection, chapter splits, IGT display) | Planned |
| 63 | Loading Screen | VLoadingScreen (kingdom art per zone, progress bar, lore tip from DataTable) | Planned |
| 64 | Transition Screen | VTransitionWidget (black fade with Val'Ruun sigil for non-cinematic transitions) | Planned |
| 65 | Soft Lock Prevention | VSoftLockManager (gold floor guarantee, death-warp to last beacon, Exiled exit) | Planned |
| 66 | Balance Pass II | Final difficulty curve audit, True Ending gate conditions, NG+ content sweep | Planned |
| 67 | Game Over Screen & First Boot | VGameOverWidget ("The Unveiled Fall"), VFirstBootManager (first-launch flag, accessibility pre-screen, prologue lock) | Planned |
| 68 | Button Prompt System | VButtonPromptWidget (dynamic icon swap), VButtonPromptLibrary (all icon assets) | Planned |

---

## PART 17: IMPLEMENTED SYSTEMS (Phases 70–85)

This section documents systems implemented beyond the original 69-phase plan. Each entry summarises the key classes, design decisions, and save-data impact. Phases are added here as they are completed.

> **Update rule:** When a phase is completed, add a row to this table and a summary block below. Do not modify the Part 16 table above — that is the original planning record.

| Phase | System | Key Classes | Status |
|-------|--------|-------------|--------|
| 70 | Character Page & Progression Display | VCharacterPageWidget, VStatSheetWidget, VStatBreakdownWidget, VLandmarkProgressWidget, VActiveBuffPanelWidget, VSkillTreePreviewWidget | ✓ Complete |
| 71 | Hotbar & Control Layout | VHotbarComponent, VHotbarWidget, VHotbarAssignWidget, VControlLayoutWidget | ✓ Complete |
| 72 | Companion Tactical Advisory & Zone Intelligence | VTacticalAdvisorSystem, VZoneThreatData, VZoneTooltipWidget, VZoneBiomeInfoPanel, VCompanionRecommendationWidget, VCombatAdvisoryWidget | ✓ Complete |
| 73 | Enemy Skill System & Archon AI | VEnemySkillData, VEnemySkillSet, VBossSkillPhaseData, VEnemyAIDecisionTree, VArchonSkillComponent | ✓ Complete |
| 74 | Combat Banter & World Reactivity | VBanterData, VBanterManager, VBanterWidget | ✓ Complete |
| 75 | Target Lock, AOE Preview & Interrupts | VTargetLockSystem, VTurnInterruptSystem, VAOEPreviewWidget | ✓ Complete |
| 76 | Ambient Audio & World Audio Systems | VZoneAmbientData, VAmbientAudioManager | ✓ Complete |
| 77 | Crafting UI & Equipment Enhancement | VArmorData, VEquipmentEnhancementSystem, VCraftingWidget | ✓ Complete |
| 78 | Companion Relationships & Party Reactions | VRelationshipData, VPartyReactionData, VObservationData, VCompanionRelationshipManager, VPartyReactionSystem, VCompanionObservationSystem | ✓ Complete |

---

### Phase 70 — Character Page & Progression Display

**Purpose:** Read-only 4-tab character screen showing stats, skill trees, landmark progression, and active buffs/debuffs.

**Key classes:**
- `UVCharacterPageWidget` — master container; opens for any `AVBaseCharacter` (protagonist or companion); delegates tab population to sub-widgets
- `UVStatSheetWidget` — 7-stat display with growth-grade bars (S/A/B/C/D/F) and drill-down via `UVStatBreakdownWidget`
- `UVLandmarkProgressWidget` — 6-node timeline (Lv 5/10/15/20/25/30); Full Mastery stat choice committed via `NotifyFullMasteryChosen()`
- `UVActiveBuffPanelWidget` — live debuff rows from `VStatusEffectManager`; NullriftStack rendered separately as a fill bar; positive buff section stub pending VBuffStackManager
- `UVSkillTreePreviewWidget` — 3-tab read-only view of class tree + two weapon trees; SP spent/total shown per tree

**VTypes.h additions:** `EVCharacterStatID` (8 values); `FullMasteryStat` field on `FVCharacterStats`

**Save impact:** `FVCharacterStats::FullMasteryStat` must be persisted by VSaveManager.

---

### Phase 71 — Hotbar & Control Layout

**Purpose:** 4-slot consumable quick-use bar for exploration and a read-only button-reference screen.

**Key classes:**
- `UVHotbarComponent` — attached to `AVProtagonist` only; manages 4 `FName` slots; `UseItemInSlot()` handles inventory deduction only — Blueprint applies gameplay effects via `OnHotbarItemUsed`
- `UVHotbarWidget` — hides outside `EVInputContext::Exploration`; empty slots stay assigned ("restock me" cue)
- `UVHotbarAssignWidget` — modal consumable picker; `bChoiceMade` guard prevents double-fire
- `UVControlLayoutWidget` — 14-entry read-only reference built from `UVButtonPromptLibrary`; updates live on device hot-swap

**VGameConstants.h additions:** `HotbarSlotCount` (4), `HotbarWidgetZOrder` (30), `ControlLayoutWidgetZOrder` (65)

**Save impact:** `FVHotbarSaveData` struct embedded in `FVProtagonistSaveData`; must appear before `FVProtagonistSaveData` in the header (complete-type requirement).

---

### Phase 72 — Companion Tactical Advisory & Zone Intelligence

**Purpose:** Pre-combat zone intelligence system surfaced at dungeon entry, inn rest, fast travel, and party swap.

**Key classes:**
- `UVTacticalAdvisorSystem` (GameInstanceSubsystem) — assembles `FVCombatAdvisory` from `UVZoneThreatData` assets and active party state; Nullborn difficulty skips advisory entirely (gated in `AVHUD::ShowCombatAdvisory`)
- `UVZoneThreatData` (UDataAsset) — per-zone: threat level, dominant elements, bestiary codes, recommended companion IDs
- `UVCombatAdvisoryWidget` — shown on first dungeon room entry via `VDungeonZone::NotifyFirstRoomEntered()`; auto-dismiss at 5 s
- `UVZoneTooltipWidget` / `UVZoneBiomeInfoPanel` — world map hover intelligence; element overlay toggle
- `UVCompanionRecommendationWidget` — inn rest advisory step showing suitability badges

**VTypes.h additions:** `EVThreatLevel`, `EVPartyMatchState`, `EVBriefingQuality`, `FVCombatAdvisory`

**Save impact:** None. Zone threat data is read-only DataAssets.

---

### Phase 73 — Enemy Skill System & Archon AI

**Purpose:** Data-driven enemy skill selection replacing the hardcoded legacy `EVAIActionType` path.

**Key classes:**
- `UVEnemySkillData` (UPrimaryDataAsset) — one skill definition: type, targets, damage multiplier, telegraph, cooldown, weighting
- `UVEnemySkillSet` (UPrimaryDataAsset) — a boss's full skill roster with per-phase override lists and behavior modes
- `UVEnemyAIDecisionTree` (UObject, owned by `AVEnemyAIController`) — 5-step pipeline: phase filter → eligibility filter → weight computation → weighted random → fallback
- `UVArchonSkillComponent` (UActorComponent on `AVBossCharacter`) — per-Archon (1–7) signature skill dispatcher; Mirror state tracking for Seraphveil (Archon 7)

**Dual-path design:** `EnemyData->SkillSet == null` → legacy path unchanged. Assigning a SkillSet activates the new path with zero Blueprint breakage.

**VTypes.h additions:** `EVEnemySkillType` (13), `EVEnemyTargetType` (9), `EVAIBehaviorMode` (6)

**Save impact:** None.

---

### Phase 74 — Combat Banter & World Reactivity

**Purpose:** Companion reaction lines triggered by gameplay events, displayed as portrait-and-text overlays.

**Key classes:**
- `UVBanterData` (UPrimaryDataAsset) — one banter line: speaker, trigger, context filter, approval gate, quest flag, text, voice ID, cooldown
- `UVBanterManager` (GameInstanceSubsystem) — binds to 8 dispatcher delegates; 6-gate eligibility filter; staleness-based speaker selection (least-recently-spoken first); FireOrEnqueue pattern with depth-2 queue
- `UVBanterWidget` — auto-dismiss via NativeTick; zero overhead when idle (`bIsShowing` guard)

**VTypes.h additions:** `EVBanterTrigger` (11 values)

**NullriftWarnedZones debounce:** `TSet<FName>` member (not local static) so it can be cleared in `Deinitialize()` and NG+.

**Save impact:** None. Cooldowns are session-only.

---

### Phase 75 — Target Lock, AOE Preview & Interrupts

**Purpose:** Combat targeting polish — persistent enemy lock, multi-target skill previews, and turn-order manipulation.

**Key classes:**
- `UVTargetLockSystem` (UObject, owned by battle manager) — `TArray<TWeakObjectPtr>` enemy list with cyclic cursor; `OnTargetLockChanged` multicast delegate
- `UVTurnInterruptSystem` (UObject) — wraps three new `VCombatComponent` queue methods (`ShiftTurnQueueEntry`, `InsertTurnAfterCurrent`, `GetTurnQueueSnapshot`) behind validation
- `UVAOEPreviewWidget` — aggregate display of `TArray<FVAOETargetPreview>`; shown/hidden by skill menu on AoE vs single-target selection

**VCombatComponent additions:** `OnTurnQueueChanged` multicast delegate; `ShiftTurnQueueEntry` (clamped to `[CurrentTurnIndex+1, Num-1]`); `InsertTurnAfterCurrent` (post-RemoveAt index adjustment critical: if `TargetPos > CurrentPos`, adjusted = `TargetPos - 1`)

**VTypes.h additions:** `EVInterruptType` (4 values)

**Save impact:** None.

---

### Phase 76 — Ambient Audio & World Audio Systems

**Purpose:** Zone-based environmental soundscape layer independent of the adaptive music system.

**Key classes:**
- `UVZoneAmbientData` (UPrimaryDataAsset) — per-zone: day/dawn/dusk/night loops with fallback chain; `TMap<EVWeatherType, USoundBase*>` additive weather SFX; per-zone crossfade override
- `UVAmbientAudioManager` (GameInstanceSubsystem) — A/B channel crossfade pair + additive weather channel; all hosted on a spawned RF_Transient anchor actor (subsystems cannot own components directly); reference-counted `PauseCount` for combat muting; duplicate crossfade suppression (in-flight timer not restarted on rapid zone transitions)

**VZoneData.h addition:** `TObjectPtr<UVZoneAmbientData> AmbientData` (separate from `AmbientMusicOverride` which controls kingdom music tracks)

**VGameConstants.h additions:** `AmbientCrossfadeSeconds` (1.5f), `AmbientCombatFadeOutSeconds` (0.5f), `AmbientCombatFadeInSeconds` (1.2f), `AmbientWeatherTransitionSeconds` (2.0f), `AmbientVolumeDefault` (0.7f)

**Save impact:** None. Volume setting hookup deferred to Phase 81 settings screen.

---

### Phase 77 — Crafting UI & Equipment Enhancement

**Purpose:** Two-tab crafting screen (recipe browser + equipment enhancement) and VArmorData completing the Phase 58 DEF/RES stub pipeline.

**Key classes:**
- `UVArmorData` (UDataAsset) — per-armor stat bonuses: `DEFBonus`, `RESBonus`, `SPDBonus`; `ItemID` must match VAllItemsData.h entry for `ReturnArmorToInventory()` to work
- `UVEquipmentEnhancementSystem` (GameInstanceSubsystem) — tracks enhancement levels keyed by `DataAsset::GetFName()`; cost formula: `Base + (Level × PerLevel)` for materials and gold; max level 5; `TryEnhanceWeapon/Armor()` → 8-step pipeline ending in `RecalculateAll()`
- `UVCraftingWidget` — two-tab abstract widget; staging pattern for enhancement confirmation

**Dual-path armor storage in VEquipmentComponent:** Legacy path (`TObjectPtr<UVItemData> Armor`) preserved for backward compat; new path (`TMap<uint8, TObjectPtr<UVArmorData>> EquippedArmorData`) activated by `EquipArmor()`. `GetAggregateStatBonuses()` now reads live DEF/RES/SPD from VArmorData + enhancement bonuses.

**VVal'RuunSaveGame.h addition:** `TMap<FName, int32> EquipmentEnhancementLevels` on `FVProtagonistSaveData`

**Save impact:** Stale keys (items no longer owned) are kept — they reactivate if the item re-enters inventory.

---

### Phase 78 — Companion Relationships & Party Reactions

**Purpose:** Directional companion-to-companion relationship values, reaction lines triggered by party events, and world observation lines triggered by exploration events.

**Key classes:**
- `UVCompanionRelationshipManager` (GameInstanceSubsystem) — `TMap<FString, int32>` keyed by `"SubjectID|ObjectID"` (FString, not FName — FName is case-insensitive, causing hash collisions on composite keys); tier thresholds at 20/50/80; fires `OnRelationshipTierChanged` on crossing
- `UVPartyReactionSystem` (GameInstanceSubsystem) — fires companion reaction lines on 4 combat/progression events; 6-gate eligibility filter; relationship tier gate in addition to approval tier gate; cooldowns session-only (not saved)
- `UVCompanionObservationSystem` (GameInstanceSubsystem) — fires world observation lines on 4 exploration events; once-per-playthrough lines tracked by DataAsset FName; Nullrift threshold detection (crossing 0.5 upward only)

**VTypes.h additions:** `EVRelationshipTier` (4), `EVPartyReactionTrigger` (9), `EVObservationTrigger` (8)

**VGameEventDispatcher additions:** 3 new delegates: `OnRelationshipTierChanged`, `OnPartyReactionFired`, `OnObservationFired`

**VVal'RuunSaveGame.h additions on `FVProtagonistSaveData`:** `TMap<FString,int32> CompanionRelationshipValues`, `TMap<FString,int32> CompanionRelationshipEventFlags`, `TArray<FName> FirstTimeZonesVisited` (TSet at runtime, serialized as TArray)
| 69 | Quest Tracker HUD | VQuestTrackerWidget (active quest overlay, objective text, distance indicator, context-hide) | Planned |
