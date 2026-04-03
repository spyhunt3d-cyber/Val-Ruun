# ARCHITECTURE.md — Valdruun Engineering Specification

This document maps every game system from the GDD to its C++ implementation.
Read alongside `CLAUDE.md` and the game bible documents.

---

## 1. Project Setup

### UE5 Project Configuration
- Project name: `Valdruun`
- Default map: `Content/Maps/Firstaria` (starting zone)
- Game mode: `AVValdruunGameMode`
- Player controller: `AVValdruunPlayerController`
- Game instance: `UVValdruunGameInstance` (persists across levels)
- Game state: `AVValdruunGameState`

### Module Structure
The game uses a single primary module `VGame` with the following `Build.cs` dependencies:
```
PublicDependencyModuleNames: Core, CoreUObject, Engine, InputCore,
    EnhancedInput, UMG, SlateCore, Slate, GameplayTasks, AIModule
```

---

## 2. Combat System

### VCombatComponent
**File:** `Source/VGame/Combat/VCombatComponent.h/.cpp`
**Attached to:** All characters (protagonist, companions, enemies)
**Purpose:** Manages the ATB+ turn system, action economy, and combat state.

```
Key members:
- TurnQueue: TArray<AVBaseCharacter*>     // Ordered by SPD stat
- BurstBar: float (0.0–100.0)            // Individual per character
- bIsInBurstPhase: bool
- BurstPhaseDuration: float              // 4–6 seconds, extended at Lv10
- PrimaryActionUsed: bool
- ReactionActionUsed: bool
- QuickActionUsed: bool

Key functions:
- BeginTurn()         // Called when this character's turn starts
- EndTurn()           // Called when actions are exhausted or player confirms
- TriggerBurstPhase() // Called when BurstBar reaches 100
- AddBurstCharge(float Amount)
- ResetActionsForNewTurn()
```

### VBreakSystem
**File:** `Source/VGame/Combat/VBreakSystem.h/.cpp`
**Purpose:** Manages enemy Null Shield layers and Stagger state.

```
Key members:
- ShieldLayers: TArray<EVElementType>    // Current shield stack
- bIsStaggered: bool
- StaggerTurnsRemaining: int32
- DamageMultiplierWhileStaggered: float  // 1.5x

Key functions:
- TryBreakLayer(EVElementType AttackElement) -> bool
- ApplyStagger()
- TickStagger()       // Called on each enemy turn start
- GetLayerCount() -> int32
- AdjustLayersForDifficulty(EVDifficulty Difficulty)
```

### VStatusEffectManager
**File:** `Source/VGame/Combat/VStatusEffectManager.h/.cpp`
**Purpose:** Applies, ticks, and removes all 14 status effects.

```cpp
UENUM(BlueprintType)
enum class EVStatusEffect : uint8
{
    None,
    Bleed,        // 5% max HP/turn, 3 turns, cleared by Antidote
    Poison,       // 3% max HP/turn, 3 turns, cleared by Antidote
    Burn,         // 4% max HP/turn, 3 turns, cleared by water skill/Antidote
    Stun,         // Lose all actions, 1 turn, cleared by Clearstone
    Dizzy,        // -30% accuracy, 2 turns, cleared by Clearstone
    Frozen,       // No actions + next phys hit +50% dmg, cleared by fire
    Blind,        // -40% accuracy + no HP view, 2 turns, cleared by Clearstone
    Slow,         // SPD halved, acts last, 2 turns, cleared by speed buff
    Paranoia,     // Attacks random entity, 1 turn
    NullriftStack,// Stacking debuff (max 5), -20% all stats per stack
    Stagger,      // Enemy-only: lose turn + 1.5x damage received, 2 turns
    Frenzy,       // +50% ATK -30% DEF, until stacks clear
    Brunt,        // DEF -15%, 3 turns
    Echo          // Copies next skill used against bearer, 2 turns
};

struct FVStatusEffectInstance
{
    EVStatusEffect Type;
    int32 TurnsRemaining;
    int32 Stacks;           // For NullriftStack only
    AActor* Instigator;     // Who applied it
};
```

### VBurstSystem
**File:** `Source/VGame/Combat/VBurstSystem.h/.cpp`
**Purpose:** Manages the Burst Phase — the real-time free attack window.

```
BurstPhase rules:
- Window duration: 4.0 seconds base (5.0 at Level 10)
- During Burst Phase: player chains attacks freely
- Enemy AI is paused during Burst Phase
- Music Layer 4 activates on entry, fades 1.2s on exit
- Burst Bar resets to 0 after Burst Phase ends
```

### VMomentumGauge
**File:** `Source/VGame/Combat/VMomentumGauge.h/.cpp`
**Purpose:** Team-wide shared resource, fills via kills/Breaks/chains.

```
- Current: float (0.0–100.0)
- Fills on: enemy kill (+15), Break (+20), chain reaction (+10)
- Depleted by: Ultimate skills and Forbidden Techniques
- Shared across all 3 active party members
- Displayed as a separate bar beneath party HP bars
```

---

## 3. Character System

### VBaseCharacter
**File:** `Source/VGame/Characters/VBaseCharacter.h/.cpp`
**Inherits from:** ACharacter
**Purpose:** Shared base for protagonist, companions, and enemies.

```
Core stats (FVCharacterStats struct):
- MaxHP, CurrentHP
- MaxMP, CurrentMP
- ATK, DEF, SPD, MAG, RES
- Level (1–30, extended to 50 in NG+)
- CurrentXP, XPToNextLevel

Components attached:
- VCombatComponent
- VStatusEffectManager
- VInventoryComponent (protagonist and companions only)

Key functions:
- TakeDamage(float Amount, EVElementType Element, AActor* Instigator)
- Heal(float Amount)
- UseMP(float Amount) -> bool   // Returns false if insufficient MP
- Die()
- LevelUp()
- GetStatWithModifiers() -> FVCharacterStats  // Applies all buffs/debuffs
```

### VProtagonist
**File:** `Source/VGame/Characters/VProtagonist.h/.cpp`
**Inherits from:** VBaseCharacter
**Purpose:** Player character with Shadow state and creation system.

```
Shadow state:
- bIsShadow: bool = true at game start
- Shadow material is a Material Parameter Collection
- Eye-light particles are a Niagara system on the character
- ResolveFromShadow() called when character creation completes
- Triggers: material transition (12 frames / 0.4 seconds)

Half-race system:
- PrimaryRace: EVRaceType
- SecondaryRace: EVRaceType (the half component)
- Both racial passives active simultaneously (see Level 15 unlock)
- HalfRaceComponent manages dual passive logic

Creation data (set during character creation screen):
- CharacterName: FString
- ChosenRace: EVRaceType
- ChosenClass: EVClassType
- ChosenWeapon: EVWeaponType
- OriginChoice: int32 (0–3, sets starting reputation bonuses)
```

### VCharacterStats
**File:** `Source/VGame/Characters/VCharacterStats.h`
**Purpose:** Stat growth tables and level-up calculation.

```
Growth grades: S, A, B, C, D
Each grade maps to a per-level stat increase amount.

XP curve (cumulative):
Lv2: 100 | Lv5: 1500 | Lv10: 8000 | Lv15: 22500
Lv20: 50000 | Lv25: 92000 | Lv30: 145000

Skill Points per level: 2 base + 1 bonus every 5 levels
Total by Lv30: 66 SP

Landmark level bonuses:
Lv5:  Second weapon slot unlocked
Lv10: Burst Phase +1 second
Lv15: Half-race second passive activates
Lv20: Class Mastery (+15% strongest stat)
Lv25: Forbidden Technique unlockable
Lv30: Full Mastery (one stat permanent S treatment)
```

---

## 4. Class & Skill System

### VClassBase
**File:** `Source/VGame/Classes/VClassBase.h/.cpp`
**Purpose:** Base for all 11 player classes.

```
11 classes:
Ruinedge, Mirrorclad, Gravewarden, Loomcaster, Nullhunter,
Spiritcaller, Veilthread, Voidtracker, Stormcaller,
ResonanceBlade, BloodriteHealer

Each class has:
- ClassType: EVClassType
- SkillTree: UVSkillTree*         // 8 nodes across 5 tiers
- RecommendedWeapons: TArray<EVWeaponType>
- StatGrowthProfile: FVStatGrowthProfile
```

### VSkillNode (Data Asset)
**File:** `Source/VGame/Classes/VSkillNode.h`
**Inherits from:** UDataAsset

```
Properties:
- NodeID: FName
- NodeName: FText
- Description: FText
- Tier: int32 (1–5)
- SPCost: int32
- MPCost: float
- Prerequisites: TArray<FName>   // IDs of required prior nodes
- NodeType: EVSkillNodeType      // Standard, Signature, Forbidden
- MinLevel: int32                // Forbidden = 25+

EVSkillNodeType:
- Standard    // Normal skill
- Signature   // Tier 4, costs 3 SP, unlocks at Lv16+
- Forbidden   // Tier 5, costs 5 SP, unlocks at Lv25+, uses All MP
- Mastery     // Weapon tree capstone
```

---

## 5. World Systems

### VLeyLineSubsystem
**File:** `Source/VGame/World/VLeyLineSubsystem.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Manages the ley line network state and Nullrift spread.

```
NullriftLevel per zone: float (0.0–1.0)
- 0.0: Clean
- 0.25: Stage 1 — slight desaturation, silver motes
- 0.5:  Stage 2 — 50% desaturation, vein patterns on terrain
- 0.75: Stage 3 — heavy desaturation, cracking terrain
- 1.0:  Stage 4 — The Hush state, total desaturation

Effects at runtime:
- Drives the NullriftIntensity material parameter
- Modifies ambient audio bass filter (0.0–1.0 maps to AudioFilterCutoff)
- Spell misfire chance = NullriftLevel * 0.4 (40% at max corruption)
- NullriftStack accumulation rate scaled by zone level
```

### VTimeSubsystem
**File:** `Source/VGame/World/VTimeSubsystem.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** 24-minute day cycle, time-of-day effects.

```
TimeOfDay: float (0.0 = midnight, 0.5 = noon, wraps 0.0–1.0)
RealSecondsPerGameDay: float = 1440.0 (24 minutes, configurable)

Time zones:
Dawn  (0.25–0.33): Markets opening, some quests only trigger here
Day   (0.33–0.75): Full activity, all shops open
Dusk  (0.75–0.83): Ferali prayers, Fae rituals, some enemies emerge
Night (0.83–0.25): Reduced NPCs, night encounters

Pauses during: combat, cutscenes, menus, dungeons (dungeons are timeless)
```

### VWaystoneSubsystem
**File:** `Source/VGame/World/VWaystoneSubsystem.h/.cpp`
**Purpose:** Fast travel charge management and beacon registry.

```
MaxCharges: int32 = 6 (upgradeable to 10 via Vethran artifact)
CurrentCharges: int32
UnlockedBeacons: TSet<FName>    // Beacon IDs the player has activated

FastTravel(FName DestinationID) -> bool
- Returns false if: no charges, destination not unlocked, quest lock active
- Deducts 1 charge on success
- Does not advance time

RestoreCharges()   // Called on inn rest — restores to MaxCharges
```

---

## 6. Quest System

### VQuestManager
**File:** `Source/VGame/Quests/VQuestManager.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Central hub for all quest state.

```
ActiveQuests: TArray<FVQuestInstance>
CompletedQuests: TSet<FName>
DecisionFlags: TMap<FName, int32>   // Major choices stored here

SetFlag(FName FlagName, int32 Value)
GetFlag(FName FlagName) -> int32
IsQuestComplete(FName QuestID) -> bool
StartQuest(FName QuestID)
CompleteQuestObjective(FName QuestID, FName ObjectiveID)

Major decision flags (examples):
- "MissingMiller_Choice": 0=arrested, 1=informant, 2=escaped
- "KaelBossFight_Path": 0=said nothing, 1=path B, 2=path C (true ending), 3=path D
- "TrueEnding_Eligible": 0 or 1
- "KaelsEmber_Obtained": 0 or 1
```

### VCityStanding
**File:** `Source/VGame/Quests/VCityStanding.h/.cpp`
**Purpose:** Per-city reputation system, 6 tiers.

```cpp
UENUM(BlueprintType)
enum class EVStandingLevel : uint8
{
    Exiled      = 0,   // Guards attack on sight
    Suspicious  = 1,   // Prices +20%, limited quest access
    Neutral     = 2,   // Standard access
    Known       = 3,   // Minor perks
    Honored     = 4,   // Discounts, priority intel
    Revered     = 5    // Secret shop, hidden quests, NPC recruitment
};

9 cities tracked independently:
Fraterna, Traderna, Firstaria, Irongate, Tidegate,
Dawnmere, Duskfall, Cloudfall, Maulvast, Scorchwall

Starting standing varies by race — stored in race definition data assets.
```

### VVeilboundData
**File:** `Source/VGame/World/VVeilboundData.h`
**Inherits from:** UVNPCData → UDataAsset
**Purpose:** Data asset for a Veilbound NPC — extends the base NPC definition with
infiltration rank, cover identity, and the flag/reward to apply on exposure.

```
EVVeilboundRank: Scout | Cultist | Knight | Inquisitor
bIsVeilbound: bool            (safety flag — must be true to register)
VeilboundRank: EVVeilboundRank
InfiltrationDepth: int32      (years embedded, flavour only)
KingdomRole: FText            (cover identity shown post-detection)
ExposureFlag: FName           (written to VQuestManager on exposure)
ExposureStandingReward: int32 (VCityStanding::ModifyStanding delta on exposure)

Asset naming: DA_Veilbound_<NPCName>  e.g. DA_Veilbound_LordCaerus
Known agents: Lord Veilbound Caerus (Fraterna, Inquisitor), two Selmyra Royal Court
agents, scattered Scouts/Cultists, Dovvan in Firstaria (informant path).
```

### VVeilboundDetectionSystem
**File:** `Source/VGame/World/VVeilboundDetectionSystem.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Tracks all registered Veilbound NPCs and the three detection methods.
Manages exposure events that set quest flags and adjust city standing.

```
VeilboundRegistry: TMap<FName, UVVeilboundData*>  (NPCID → data, built at Initialize())
ExposedVeilboundIDs: TSet<FName>                  (serialized by VSaveManager)
bDossierRevealed: bool                            (serialized by VSaveManager)

Detection methods:
  Method 1 — IsKitDetectionActive(Inventory): HasItem("VeilboundIdentificationKit")
              → portrait shimmer on Veilbound NPCs in dialogue
  Method 2 — IsNullScentActive(SkillTree): IsNodeUnlocked("Voidtracker_T3_NullScent")
              → minimap markers via GetVeilboundNPCIDsInCity(CityID)
  Method 3 — SetDossierRevealed(): Chapter 3+ Cassin story event
              → all agents permanently identified

IsVeilboundDetectable(NPCID, Inventory, SkillTree, CurrentCityID) → combines all 3
ExposeVeilbound(NPCID) → sets ExposureFlag, applies ExposureStandingReward, fires delegate

Decision flag examples for Veilbound:
  "Veilbound_LordCaerus_Exposed"  → 1 when Caerus exposed
  "Veilbound_Dovvan_Exposed"      → 1 when Dovvan confronted (vs. kept as informant)
```

### VUnveiledRankDisplayData
**File:** `Source/VGame/Quests/VUnveiledRankDisplayData.h`
**Inherits from:** UDataAsset
**Purpose:** DataAsset mapping one EVUnveiledRank to its badge texture, tint color, and
UI copy strings. One asset per rank (DA_Rank_Outsider through DA_Rank_BlackMark).

```
EVUnveiledRank: Outsider(0) | Iron(1) | Bronze(2) | Silver(3) | Gold(4) | BlackMark(5)

UVUnveiledRankDisplayData fields:
  Rank: EVUnveiledRank           (which rank this asset represents)
  RankName: FText                (short title — "Iron Brand", "Bronze Cipher", etc.)
  RankBadgeTexture: UTexture2D*  (64×64 badge icon)
  RankColor: FLinearColor        (badge tint — Gray/Silver/Bronze/Blue/Gold/Red-Black)
  RankDescription: FText         (in-world rank-up pop-up body text)
  UnlockSummary: FText           (tooltip copy — what THIS rank newly unlocks)

Note: EVUnveiledRank mirrors the int32 rank in VGuildPost (cast directly).
```

### VUnveiledRankManager
**File:** `Source/VGame/Quests/VUnveiledRankManager.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Manages rank advancement logic for The Unveiled guild.
Tracks cumulative marks earned and tier quest counts; decides when to advance rank.
Syncs VGuildPost::SetRank() on every change. VGuildPost remains the commission gate.

```
State:
  CurrentRank: EVUnveiledRank           (Outsider → BlackMark)
  CumulativeMarksEarned: int32          (all-time; never decremented; separate from balance)
  QuestCountsByTier: TMap<int32, int32> (EVQuestTier key → completion count)

Advancement thresholds (VUnveiledRankConstants namespace):
  Iron → Bronze:   150 marks + 3 Iron quests
  Bronze → Silver: 400 marks + 3 Bronze quests
  Silver → Gold:   900 marks + 3 Silver quests
  Gold → BlackMark: 1800 marks + 3 Gold quests
  Outsider → Iron: story-forced only (Quest 3 — ForceAdvanceToRank(Iron))

Key methods:
  NotifyQuestCompleted(QuestID, Tier)  → increments tier count, calls TryAdvanceRank()
  NotifyMarksAwarded(Amount)           → adds to cumulative total, calls TryAdvanceRank()
  ForceAdvanceToRank(TargetRank)       → story events; bypasses thresholds
  CheckBlackBoardAccess(CityID)        → rank >= Bronze
  GetProgressData()                    → FVRankProgressData snapshot for widgets

Delegates:
  OnRankAdvanced(OldRank, NewRank)     → rank-up widget animation
  OnProgressUpdated(CurrentRank)       → progress bar update without rank-up
```

### VUnveiledRankWidget
**File:** `Source/VGame/Quests/VUnveiledRankWidget.h/.cpp`
**Inherits from:** UUserWidget (Abstract)
**Purpose:** Rank badge, progress bar, and cumulative marks display for Guild Post
screen and pause menu guild tab.

```
UPROPERTY: DisplayDataAssets — TArray<UVUnveiledRankDisplayData*> (6 slots, set in BP)

Blueprint events (implement in WBP_UnveiledRankWidget):
  OnRankDataReady(ProgressData, DisplayData)  — initial populate on NativeConstruct/Refresh()
  OnProgressUpdated(ProgressData)             — bar + marks label update (no rank-up)
  OnRankUp(NewProgressData, NewDisplayData)   — rank-up animation; call Refresh() after

C++ methods callable from Blueprint:
  GetCurrentProgressData() → FVRankProgressData
  GetDisplayDataForRank(Rank) → UVUnveiledRankDisplayData*
  Refresh()                   → fires OnRankDataReady with current state
```

---

## Phase 46 — Fast Travel Screen

### VFastTravelWidget
**File:** `Source/VGame/UI/VFastTravelWidget.h/.cpp`
**Inherits from:** UUserWidget
**Purpose:** Scrollable destination list for Waystone fast travel. Opened from the world
map (standard charges) or inns (free travel). Confirmation step before travel commits.

```
FVFastTravelEntry struct — per-destination payload:
  ZoneID, ZoneName, KingdomName, ZoneTypeIcon
  bIsCurrentLocation — "You are here" badge
  bIsUnavailable + UnavailableReason — locked row with tooltip

Open modes:
  Open()        — standard, consumes WaystoneCostPerTravel (1) charge
  OpenFromInn() — sets bInnFreeTravel=true, no charge consumed

Unavailability checks (BuildDestinationList):
  Quest-locked  → "Unavailable during current objective"
  Seraphveil    → "Blocked — Seraphveil territory"
  No charges    → "No Waystone charges remaining"

Blueprint events:
  PopulateDestinationList()              — build scroll rows from CachedDestinations
  UpdateChargeDisplay()                  — filled/empty icons; hidden when inn-free
  ShowConfirmationPanel(Entry)           — Confirm / Cancel UI
  DismissConfirmationPanel()             — cancel returns to list

Confirmation:
  ConfirmTravel(ZoneID) → calls WaystoneSubsystem::FastTravel() or inn bypass
  OnFastTravelConfirmed(ZoneID) delegate → caller loads the level
```

### VFastTravelDestinationWidget
**File:** `Source/VGame/UI/VFastTravelDestinationWidget.h/.cpp`
**Inherits from:** UUserWidget
**Purpose:** Single row in the fast travel list. Receives one FVFastTravelEntry from the
parent VFastTravelWidget and renders location name, kingdom, zone icon, and availability state.

```
SetEntry(Entry, ParentWidget) — cache data and fire OnEntryReady()
NotifySelected()              — Blueprint calls this on tap/click; forwards to parent delegate

Blueprint event:
  OnEntryReady() — populate all visual fields from CachedEntry
    ZoneName text, KingdomName sub-label, ZoneTypeIcon image
    "You are here" badge (bIsCurrentLocation)
    Greyed-out overlay + reason tooltip (bIsUnavailable, UnavailableReason)
```

---

## Phase 47 — Overworld Encounter Zone

### VOverworldPathData
**File:** `Source/VGame/World/VOverworldPathData.h`
**Inherits from:** UDataAsset
**Purpose:** Defines one walkable path between two zones — encounter pool, optional
event table, walk time estimate, and chapter gate.

```
EVPathEventType: RareMaterial | CompanionDialogue | AmbientLore |
                 StreetMerchant | HiddenChest | NullriftWarning

FVPathEvent struct:
  EventID: FName              (unique event key)
  EventType: EVPathEventType
  TriggerChance: float        (0.0–1.0; rolled after each encounter)
  RequiredCompanionID: FName  (NAME_None = any party; set for Keth/Voss/Cassin events)

UVOverworldPathData fields:
  PathID: FName
  FromZone / ToZone: FName
  EncounterCount: int32       (3–5 per GDD; clamped at runtime)
  EncounterTable: TArray<UVEncounterData*>   (pool drawn without replacement)
  OptionalEventTable: TArray<FVPathEvent>
  WalkTimeMinutes: float      (display-only time estimate)
  RequiredChapter: int32

Asset naming: DA_Path_<FromZone>_To_<ToZone>
```

### VOverworldEncounterZone
**File:** `Source/VGame/World/VOverworldEncounterZone.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** State machine for a path crossing — sequences encounters, rolls events,
handles night warnings, Nullrift injections, and companion dialogue filtering.

```
Key flow:
  BeginPathWalk(PathData) → BuildEncounterSequence() → AdvanceToNextEncounter()
  VEncounterManager::OnEncounterComplete → HandleEncounterComplete()
  After each battle: RollOptionalEvents() → AdvanceToNextEncounter() or CompleteWalk()

Night handling:  fires OnNightAmbushWarning before encounter 1 when IsNight()
Nullrift:        injects a NullriftWarning event when departure zone is Stage 2+
Companion events: RequiredCompanionID checked against VCompanionManager::IsCompanionActive()
Dedup:           FiredEventTypes (TSet<EVPathEventType>) prevents repeat types per crossing

Delegates:
  OnPathEncounterReady(EncounterData, EncounterIndex, TotalEncounters)
  OnPathEventFired(PathEvent)
  OnPathWalkComplete(DestinationZoneID)
  OnNightAmbushWarning()

Queries: IsWalkInProgress(), GetCurrentEncounterIndex(), GetDestinationZoneID(), IsNightWalk()
```

### VOverworldPathWidget
**File:** `Source/VGame/World/VOverworldPathWidget.h/.cpp`
**Inherits from:** UUserWidget (Abstract)
**Purpose:** "Walk or fast travel?" prompt shown on zone transitions.

```
Open(PathData)        — standard open; Waystone charges apply
OpenFromInn(PathData) — inn free travel; charge panel hidden; always available
OnChooseWalk()        — broadcasts OnWalkChoiceConfirmed(PathData)
OnChooseFastTravel()  — deducts charge (or skips for inn), broadcasts OnFastTravelChoiceConfirmed(ZoneID)

Blueprint queries:
  GetEncounterCountHint() → clamped 3–5 for display
  HasOptionalEventHint()  → true if any event in table has TriggerChance > 0
  GetCurrentCharges() / GetMaxCharges() → for charge icon row
  IsFastTravelAvailable() → false if charges == 0 OR quest-locked
  IsInnFreeTravel()       → Blueprint hides charge cost panel

Blueprint events (implement in WBP subclass):
  OnPathDataReady()                          — populate all display fields
  OnChargeDisplayReady(Current, Max)         — refresh charge icon row
```

---

## Phase 48 — Data Asset Population

### Overview
All game content is now defined as **static const POD structs** in 6 header files under
`Source/VGame/Data/`. These serve as the designer reference — they do not allocate UObjects.
The **VDataRegistry** subsystem is the single runtime lookup point for all DataAssets.

**Files created:**
| File | Contents |
|---|---|
| `VAllItemsData.h` | 35 items (14 consumables, 11 key items, 10 materials) |
| `VAllWeaponsData.h` | 15 weapon types × 5 tiers + tier base stats |
| `VAllSkillsData.h` | 153 skill nodes (11 class trees + 13 weapon trees) |
| `VAllQuestsData.h` | 36 quests (6 story, 20 side, 10 Black Board) |
| `VAllEnemiesData.h` | 38+ enemies (Riftborn, Veilbound, Seraphveil, Wardens, Lords, Archons) |
| `VAllNPCsData.h` | 30+ NPCs (Story, Companions, Leaders, Guild Contacts, Special) |
| `VAllZonesData.h` | 36 zones (9 kingdoms × 4 zones each) + VCityIDs namespace |
| `VDataRegistry.h/.cpp` | UGameInstanceSubsystem — runtime lookup for all DataAssets |

### Namespace Pattern
Each file exposes three parallel namespaces:
```
VItemIDs       — FName constants (prevent typos at call sites)
VItemDefs      — constexpr FVItemDef structs (designer reference, zero UObject overhead)
```
All FName constants are `inline const FName` at file scope.
All struct definitions are `inline constexpr`.

### VDataRegistry
**File:** `Source/VGame/Data/VDataRegistry.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Indexes all DataAssets by FName ID for O(1) runtime lookup.

```
Typed getters (all BlueprintCallable):
  GetItem(FName)    → UVItemData*
  GetWeapon(FName)  → UVWeaponData*
  GetSkill(FName)   → UVSkillNode*
  GetQuest(FName)   → UVQuestData*
  GetEnemy(FName)   → UVEnemyData*
  GetNPC(FName)     → UVNPCData*
  GetZone(FName)    → UVZoneData*

Filtered getters:
  GetWeaponsByType(WeaponTypeID)           → TArray sorted by tier
  GetClassSkillNodes(ClassID)              → TArray sorted by tier
  GetGuildCommissions(MinUnveiledRank)     → filtered TArray

Validation (CallInEditor):
  ValidateRegistry() — logs errors for count mismatches or null entries

Expected counts checked at Initialize():
  Items: 35 | Weapons: 75 (15×5) | Skills: 153
  Quests: 36 | Enemies: 38 | NPCs: 30 | Zones: 36

Designer workflow:
  1. Create Blueprint subclass BP_DataRegistry
  2. Assign all DataAssets to the EditDefaultsOnly TArray properties
  3. Set as GameInstanceSubsystem default in Project Settings
  4. Call ValidateRegistry() from editor to catch missing assets
```

### Skill Tree Layout
```
Class trees  (11 classes, 5 tiers each):
  T1: 2 nodes (SP cost 1, any level)
  T2: 2 nodes (SP cost 1–2, Lv6+)
  T3: 2 nodes (SP cost 2, Lv11+)
  T4: 1 Signature node (SP cost 3, Lv16+)
  T5: 1 Forbidden node (SP cost 5, Lv25+)     ← Total: 8 per class × 11 = 88 nodes

Weapon trees (13 types, 5 nodes each):
  T1: 1 node (SP 1, Lv1+)
  T2: 2 nodes (SP 1–2, Lv7+)
  T3: 1 node (SP 2, Lv14+)
  Mastery: 1 passive node (SP 0, Lv20+)       ← Total: 5 per type × 13 = 65 nodes

Grand total: 88 + 65 = 153 skill nodes
```

---

## 7. Companion System

### VCompanionManager
**File:** `Source/VGame/Companions/VCompanionManager.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Manages the full companion roster, active party, and bench XP.

```
8 companions: Keth, Seriva, Voss, Sylara, Cassin, Talvara, Essa, Davan
ActiveParty: TArray<UVCompanionData*>   // Max 2 (protagonist not included)
BenchCompanions: TArray<UVCompanionData*>

Rules:
- Active party members: 100% XP
- Bench companions: 50% XP
- Swap only at inns
- Removing companion does NOT affect approval
```

### VApprovalSystem
**File:** `Source/VGame/Companions/VApprovalSystem.h/.cpp`
**Purpose:** Tracks companion approval (invisible to player).

```
ApprovalValues: TMap<FName, int32>   // CompanionID -> 0–100

Thresholds:
0–30:   Guarded — minimal dialogue, personal quest locked
31–60:  Open — personal quest unlocks, pre-boss advice
61–85:  Trusted — backstory cutscene, approval-locked skill
86–100: Bond — Bond Item recipe unlocks, alternate ending access

Each companion's approval axis (what they care about):
Keth:   Sincerity and fairness
Cassin: Strategic correctness
Voss:   Honesty and follow-through
Sylara: Integrity and the natural world
Seriva: Operational competence
Talvara: Accountability and growth
Essa:   Loyalty and humor
Davan:  Justice and moral clarity
```

---

## 8. Save System

### VValdruunSaveGame
**File:** `Source/VGame/Save/VValdruunSaveGame.h`
**Inherits from:** USaveGame

```
Saved data:
- ProtagonistData: FVProtagonistSaveData
- CompanionData: TArray<FVCompanionSaveData>
- QuestFlags: TMap<FName, int32>
- CityStanding: TMap<FName, int32>
- InventoryData: FVInventorySaveData
- WorldState: FVWorldSaveData    // Nullrift levels, unlocked beacons, etc.
- PlaytimeSeconds: float
- CurrentChapter: int32
- Difficulty: EVDifficulty
- UnlockedBeacons: TArray<FName>
- MemoryStonesCollected: TArray<FName>
- ResonanceDiscsCollected: int32
- ApprovalValues: TMap<FName, int32>
- TrueEndingEligible: bool
- DecisionFlags: TMap<FName, int32>

3 manual slots + 1 auto slot = 4 total save files.
Slot names: "SaveSlot_0", "SaveSlot_1", "SaveSlot_2", "SaveSlot_Auto"
```

### Auto-Save Triggers
Auto-save fires on:
1. Chapter transitions
2. Post-boss fight (after reward screen dismissal)
3. First visit to any city (FName-keyed, fires once per city)
4. Every 15 real-world minutes (timer in VValdruunGameInstance)

---

## 9. Difficulty System

### VDifficultySubsystem
**File:** `Source/VGame/World/VDifficultySubsystem.h/.cpp`
**Inherits from:** UGameInstanceSubsystem
**Purpose:** Live difficulty values read by all scaling systems.

```
IMPORTANT: All scaling reads from this subsystem at runtime.
Never cache difficulty at spawn time — it can change at any inn.

GetEnemyHPMultiplier() -> float
GetEnemyATKMultiplier() -> float
GetPartyHPMultiplier() -> float
GetBurstBarFillMultiplier() -> float
GetNullShieldModifier() -> int32    // -1, 0, or +1
GetNullriftAccumulationMultiplier() -> float

Chapter scaling multiplier also lives here:
GetChapterScalingMultiplier(int32 Chapter) -> float
```

---

## 10. Implementation Priority Order

Build systems in this exact order — each one depends on the previous:

```
Phase 1 — Foundation (build this first)
  1. VGameConstants.h          All magic numbers in one place
  2. VElementType enum         Used everywhere
  3. VStatusEffect enum        Used by combat
  4. VCharacterStats struct    Used by all characters
  5. VValdruunGameInstance     Persistent game state holder
  6. VDifficultySubsystem      Read by all scaling

Phase 2 — Characters
  7. VBaseCharacter            Everything inherits from this
  8. VProtagonist              Player character + shadow state
  9. VCompanionData            Data asset for companion definitions

Phase 3 — Combat
  10. VStatusEffectManager     Needed by combat component
  11. VBreakSystem             Needed by combat component
  12. VBurstSystem             Needed by combat component
  13. VMomentumGauge           Team-wide, needs characters exist
  14. VCombatComponent         Pulls all combat systems together

Phase 4 — World
  15. VTimeSubsystem           Independent, can build anytime
  16. VLeyLineSubsystem        Depends on zones existing
  17. VWaystoneSubsystem       Depends on map data

Phase 5 — Progression
  18. VSkillNode (DataAsset)   Independent data definition
  19. VSkillTree               References VSkillNode
  20. VClassBase               References VSkillTree
  21. VApprovalSystem          Companion relationships
  22. VCompanionManager        Full roster management

Phase 6 — Quests & Economy
  23. VCityStanding            Independent
  24. VQuestManager            References flags and standing
  25. VGuildPost               References quest manager
  26. VInventoryComponent      Item management
  27. VCraftingSystem          References inventory

Phase 7 — Save
  28. VValdruunSaveGame        References all above systems
  29. VSaveManager             Orchestrates save/load

Phase 8 — UI (last, wraps everything)
  30. VHUD                     Combat HUD
  31. VWorldMapWidget          Map + fast travel
  32. VSkillTreeWidget         Skill tree browser
  33. VInventoryWidget         Inventory screen
```

---

## 11. UE5-Specific Notes for Beginners

**What is a UPROPERTY?**
Makes a C++ variable visible to UE5's Blueprint system, editor, and serialization.
Always add this to any variable Blueprints need to read or the save system needs to store.

**What is a UFUNCTION?**
Makes a C++ function callable from Blueprints.
Add BlueprintCallable for functions Blueprints can call.
Add BlueprintPure for getters (no side effects).

**What is a Subsystem?**
A UE5 singleton that lives for the duration of a specific scope (game instance, world, etc.).
UGameInstanceSubsystem lives as long as the game runs — perfect for persistent systems like QuestManager, TimeSubsystem, DifficultySubsystem.

**What is a DataAsset?**
A UE5 content object that holds data without logic.
Perfect for: skill definitions, item definitions, quest definitions.
You create them in the editor and reference them in C++.
All Valdruun data definitions (skills, items, companions) should be DataAssets.

**What is a GameplayTag?**
A hierarchical string identifier (e.g., "Status.Bleed", "Element.Fire").
UE5's preferred way to identify game concepts without hardcoded strings.
Consider using these for status effects and elements in later phases.

---

## Phase 49 — Damage Calculation & Elemental Table

All damage math lives in `Source/VGame/Combat/`.
**DO NOT duplicate this logic in skills, enemies, or anywhere else.**
All combat damage must flow through `UVDamageCalculator::CalculateDamage()`.

### VElementalTable (header-only)
- Static 9×9 constexpr float table indexed by `EVElementType` (uint8)
- `GetMultiplier(AttackElem, DefenderElem)` — 2.0 / 1.0 / 0.5
- Null attacker **always returns 1.0** — bypasses all resistances, gains no bonuses
- None (physical) attacker always returns 1.0
- `IsWeakness()` / `IsResisted()` — convenience checks for FVDamageResult flags

Relationships:
```
Fire  → Ice, Earth (2.0)     Ice   → Air, Water (2.0)
Water → Fire, Earth (2.0)    Earth → Air (2.0)
Air   → Water, Ice (2.0)     Light ↔ Shadow (2.0 both ways, circular)
Air ↔ Ice (2.0 both ways, circular)
```

### VDamageCalculator (static class)
Entry point: `UVDamageCalculator::CalculateDamage(const FVDamageParams&) → FVDamageResult`

Formula (GDD § 3.1):
```
BaseDamage      = ATK (or MAG) × SkillMultiplier
ElementMod      = VElementalTable::GetMultiplier(...)
RowMod          = row multiplier (melee vs magic × attacker row position)
DefenseReduc    = DEF / (DEF + 100)   ← soft cap, never reaches 1.0
StaggerMod      = 1.5 if defender Staggered, else 1.0
CritMod         = 1.5 if bIsCritical, else 1.0
FinalDamage     = Base × Elem × Row × (1 - Defense) × Stagger × Crit × Difficulty
                  clamped to ≥ 1
```

Row multipliers (physical): Vanguard=1.0, Mid=0.6, Rearguard=0.3
Row multipliers (magic):    Vanguard=0.8, Mid/Rear=1.0

`FVDamageParams` fields: AttackerStats, DefenderStats, SkillMultiplier, AttackElement,
DefenderElement, AttackerRow, bIsCritical, bIsStaggered, bIsPhysical, DifficultyMultiplier,
ActiveAttackerEffects, ActiveDefenderEffects.

`FVDamageResult` fields: FinalDamage + breakdown (Base/Element/Row/Defense/Stagger/Crit
multipliers) + hit-type flags (bWasWeakness, bWasResisted, bWasCritical).

### VCriticalHitSystem (static class)
- `RollCrit(BonusCritChance = 0.0) → bool`
  - Total = 0.05 (BaseCritChance) + BonusCritChance, clamped [0,1]
  - Uses FMath::FRand()
- `GetEffectiveCritChance(BonusCritChance) → float` — for UI tooltips

Call `RollCrit()` before `CalculateDamage()` and store result in `FVDamageParams::bIsCritical`.

### VGuardParrySystem (ActorComponent)
Attached to all AVBaseCharacter instances.

**Guard** (Reaction Action):
- `ActivateGuard()` → consumes Reaction, sets bIsGuarding
- `ProcessIncomingDamage(raw)` → returns raw × 0.70 (30% off)
- `DeactivateGuard()` after hit resolves

**Parry** (Reaction Action, 0.3s window):
- `OpenParryWindow()` → starts timer, broadcasts OnParryWindowOpened
- `AttemptParry(rawDamage) → bool`
  - Checks window open + input timing within ParryTimingWindowSeconds
  - On success: negates damage, reflects 50%, grants 20 Burst, broadcasts OnPerfectParry(ReturnDamage)
  - Mirrorclad class handler binds OnPerfectParry to copy attacker buff

**Dodge** (Quick Action, NOT Reaction):
- `AttemptDodge() → bool`
  - Consumes Quick Action; caller applies 0 damage on success

Delegates: OnGuardActivated, OnPerfectParry(float), OnDodgeExecuted,
OnParryWindowOpened, OnParryWindowClosed

---

## Phase 50 — Skill Effect Executor

**Location:** `Source/VGame/Classes/`

### VSkillEffect.h (abstract base)
`EVSkillEffectType` enum: Damage / Status / Buff / Reposition / Heal / Summon / Shield.
Abstract `Execute(Caster, Targets, SkillNode, World)` — implemented by each subclass.
Effects are transient UObjects, constructed per skill-use by BuildEffectsFromSkillNode().

### Effect subclasses
| Class | What it does |
|---|---|
| `UVSkillEffectDamage` | Calls `VDamageCalculator::CalculateDamage()`, `VBreakSystem::TryBreakLayer()`, `VCombatComponent::NotifyDamageDealt()`; `bApplySelfDamage` flag for Forbidden Technique self-damage |
| `UVSkillEffectStatus` | Calls `VStatusEffectManager::ApplyEffect(EVStatusEffect, Duration)` |
| `UVSkillEffectBuff` | Appends `FVActiveBuff` to `AVBaseCharacter::ActiveBuffs`; refreshes existing BuffID instead of double-stacking |
| `UVSkillEffectReposition` | Sets `AVBaseCharacter::BattleRow` to `TargetRow`; skips if already in that row |
| `UVSkillEffectHeal` | HP: calls `AVBaseCharacter::Heal()`; MP: direct `BaseStats.CurrentMP` clamp; `bIsRevive` flag |
| `UVSkillEffectSummon` | `World::SpawnActor<AVBaseCharacter>(SpiritBeastClass)`; TActorIterator cap check; `bConfluenceOverride` skips cap |

### UVSkillEffectExecutor (ActorComponent)
Attach to every AVBaseCharacter alongside VCombatComponent.

**8-step ExecuteSkill() pipeline:**
1. Pre-flight: null check, alive check, Forbidden gate, action slot check, MP cost
2. Forbidden pre-processing: drain all MP to 0, set `bForbiddenTechniqueUsedThisBattle`
3. Target resolution from `EVTargetScope` (Spirit Confluence overrides to ALL)
4. Spirit Confluence activation check (skill NodeID == `Spiritcaller_SpiritConfluence`)
5. Build effect list from SkillNode flags (Damage → Status → Buff → Reposition → Heal)
6. Execute each effect in sequence
7. Record action with `VChainReactionTracker::RecordCharacterAction()`
8. Consume action slot via `VCombatComponent::UsePrimaryAction()` / `UseQuickAction()`

**Mirrorclad Perfect Mirror:**
- `NotifyAttackedBy(Attacker, Skill)` — records last attacker for mirror targeting
- `ActivatePerfectMirror()` — sets `bMirrorSkillsActive`, broadcasts `OnMirrorActivated`
- `EndPerfectMirror()` — bound to `VBurstSystem::OnBurstPhaseEnded`
- Phase 51 will add `VCombatComponent::GetActiveSkillNodes()/SetActiveSkillNodes()` for actual slot swap

**Spiritcaller Spirit Confluence:**
- `bConfluenceActive` — overrides ResolveTargets() to ALL entities
- `EndConfluence()` — called by VCombatComponent timer after 30 seconds

### Types added to existing files
- `VTypes.h`: `EVBuffStatTarget` enum + `FVActiveBuff` struct
- `VBaseCharacter.h`: `TArray<FVActiveBuff> ActiveBuffs` (Phase 51 wires into GetStatWithModifiers)
