# Plan: Phase 82 — Combat Systems Completion

## Summary
Phase 82 completes the core combat simulation layer by adding six interacting systems: character downed state management, enemy flee behaviour, environmental hazard zones, boss arena sealing, a scrollable combat text log, and typed enemy death effects. Seven new files are created; three existing files are modified.

## User Story
As a player, I want combat to feel complete and consequential — characters can be knocked out rather than instantly dying, enemies can attempt to flee, environmental hazards punish positioning, boss arenas lock me in, deaths look unique per enemy type, and I can review every combat event in a scrollable log.

## Problem → Solution
Combat currently lacks: downed-state revival, enemy flee logic, hazard zones, arena sealing, per-enemy death VFX routing, and a combat event log. → Add all six systems in one phase, wired to VCombatComponent and VGameEventDispatcher.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` lines 1568–1706
- **PRD Phase**: Phase 82
- **Estimated Files**: 7 new, 3 modified

---

## UX Design

### Before
N/A — internal combat simulation change. No user-facing screen is added. VCombatLogWidget is the one new visible UI element (toggled on/off during combat).

### After
N/A — internal change + one new togglable combat log panel.

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Party member at 0 HP | Instant Game Over | Downed state → GM notified only when all 3 downed | Companion downed removes from turn queue |
| Enemy low HP | Enemy always stays | Enemy may flee (F/E/D tiers only) | Partial loot/XP on flee |
| Combat text log | None | L1/LB or H to toggle; scrollable; last 8 visible | All events auto-logged |
| Boss arena entered | Zone transitions allowed | Zone transitions, waystone, fast travel locked | Unlocked on Archon death |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Valdruun/Source/VGame/Combat/VEscapeSystem.h` | all | Primary pattern for ALL UObject combat systems |
| P0 (critical) | `Valdruun/Source/VGame/Combat/VCombatComponent.h` | all | TurnQueue API, delegates, RemoveFromTurnQueue |
| P0 (critical) | `Valdruun/Source/VGame/AI/VEnemyData.h` | all | EVEnemyTier, bIsRiftborn — add DeathType here |
| P1 (important) | `Valdruun/Source/VGame/AI/VEnemyCharacter.h` | all | GetHPPercent(), Die() — flee and death hook sites |
| P1 (important) | `Valdruun/Source/VGame/World/VWaystoneSubsystem.h` | 1-60 | SetFastTravelLocked(bool) — used by VBossArenaSystem |
| P1 (important) | `Valdruun/Source/VGame/Combat/VItemCombatUse.h` | all | EVItemUseResult pattern — mirrors for EVFleeResult |
| P2 (reference) | `Valdruun/Source/VGame/VGameConstants.h` | 1-80 | namespace ValdruunConstants constexpr pattern |
| P2 (reference) | `Valdruun/Source/VGame/VTypes.h` | 1-80 | Tagged block pattern for new enums |

## External Documentation
| Topic | Source | Key Takeaway |
|---|---|---|
| Phase 82 spec | `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` lines 1568-1706 | Authoritative over any GDD inference |

---

## Patterns to Mirror

### UOBJECT_PER_ENCOUNTER_PATTERN
```cpp
// SOURCE: Combat/VEscapeSystem.h (all)
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEscapeSystem : public UObject
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable)
    void InitializeCombatants(const TArray<AVBaseCharacter*>& InPartyMembers,
                              const TArray<AVBaseCharacter*>& InEnemies,
                              UObject* InWorldContext);
    // main API methods...
    UFUNCTION(BlueprintCallable)
    void Shutdown();
private:
    TArray<TObjectPtr<AVBaseCharacter>> PartyMembers;
    TArray<TObjectPtr<AVBaseCharacter>> Enemies;
    TWeakObjectPtr<UObject> WorldContext;
};
```

### RETURN_STRUCT_PATTERN
```cpp
// SOURCE: Combat/VEscapeSystem.h (FVEscapeResult)
USTRUCT(BlueprintType)
struct FVEscapeResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) bool bEscapeSucceeded = false;
    UPROPERTY(BlueprintReadOnly) bool bUsedSmokeBomb = false;
    UPROPERTY(BlueprintReadOnly) bool bBlockedByBoss = false;
    UPROPERTY(BlueprintReadOnly) float EscapeChanceRolled = 0.0f;
    UPROPERTY(BlueprintReadOnly) int32 FreeAttackEnemyIndex = -1;
};
```

### RESULT_ENUM_PATTERN
```cpp
// SOURCE: Combat/VItemCombatUse.h (EVItemUseResult)
UENUM(BlueprintType)
enum class EVItemUseResult : uint8
{
    Success,
    UnknownItem,
    InvalidTarget,
    ItemNotInInventory,
    ConsumeFailed
};
```

### CONSTANTS_PATTERN
```cpp
// SOURCE: VGameConstants.h (namespace ValdruunConstants)
namespace ValdruunConstants
{
    // Phase N block
    constexpr float SomeValue = 0.30f;
    constexpr int32 SomeInt   = 8;
}
```

### VGAME_INSTANCE_SUBSYSTEM_PATTERN
```cpp
// SOURCE: World/VBossArenaSystem (new) — mirrors VWaystoneSubsystem
UCLASS()
class VGAME_API UVBossArenaSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
};
```

### VTYPES_TAGGED_BLOCK_PATTERN
```cpp
// SOURCE: VTypes.h (existing phase blocks)
// ─── Phase 82 ──────────────────────────────────────────
UENUM(BlueprintType)
enum class EVCharacterCombatState : uint8 { Active, Downed, Revived, Dead };
// ────────────────────────────────────────────────────────
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/Combat/VDownedStateSystem.h` | CREATE | Downed/revive state machine |
| `Valdruun/Source/VGame/Combat/VDownedStateSystem.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/Combat/VEnemyFleeSystem.h` | CREATE | Flee probability + partial rewards |
| `Valdruun/Source/VGame/Combat/VEnemyFleeSystem.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/Combat/VEnvironmentalHazardSystem.h` | CREATE | Hazard type registry + per-type effects |
| `Valdruun/Source/VGame/Combat/VEnvironmentalHazardSystem.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/Combat/VBossArenaSystem.h` | CREATE | Arena seal subsystem |
| `Valdruun/Source/VGame/Combat/VBossArenaSystem.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/Combat/VCombatTextLog.h` | CREATE | Log entry builder (stateless) |
| `Valdruun/Source/VGame/Combat/VCombatTextLog.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/Combat/VEnemyDeathSystem.h` | CREATE | Death type routing |
| `Valdruun/Source/VGame/Combat/VEnemyDeathSystem.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/UI/VCombatLogWidget.h` | CREATE | Scrollable log display |
| `Valdruun/Source/VGame/UI/VCombatLogWidget.cpp` | CREATE | Implementation |
| `Valdruun/Source/VGame/VTypes.h` | UPDATE | Add Phase 82 tagged enum block |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Add Phase 82 constants block |
| `Valdruun/Source/VGame/AI/VEnemyData.h` | UPDATE | Add `EVEnemyDeathType DeathType` UPROPERTY |

## NOT Building
- VBuffStackManager (pending future phase)
- Companion formation repositioning during hazard zones
- Persistent hazard state saved to disk (all hazard state is per-encounter transient)
- Combat log save/export
- Multiplayer considerations

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Add Phase 82 Enum Block
- **ACTION**: Add a `// ─── Phase 82 ───` tagged block to `VTypes.h`
- **IMPLEMENT**:
```cpp
// ─── Phase 82 ──────────────────────────────────────────────────────────────
UENUM(BlueprintType)
enum class EVCharacterCombatState : uint8
{
    Active,   // Normal combat-ready state
    Downed,   // 0 HP but not permanently dead; removed from turn queue
    Revived,  // Brought back mid-combat at partial HP; treated as Active
    Dead      // Permanent; triggers Game Over check
};

UENUM(BlueprintType)
enum class EVHazardType : uint8
{
    LeyWeb,          // Ley line field: chance to Stun on entry
    NullLabyrinth,   // Null-corrupted maze: NullriftStack on every turn
    ResonanceChamber,// Resonance field: boosts magic damage both sides
    FireTerrain,     // Lava/flame tiles: Burn on entry
    IceTerrain,      // Frozen floor: Slow on entry
    NullriftPatch,   // Raw Nullrift pool: NullriftStack + Stagger chance
    VoidCrack        // Seraphveil rifts: applies Null element to attacks
};

UENUM(BlueprintType)
enum class EVEnemyDeathType : uint8
{
    StandardPhysical,    // Generic enemy: slump and fade
    RiftbornDissolve,    // Riftborn enemies: dissolve into void particles
    VeilboundCollapse,   // Veilbound Cultists: cloth collapse + crumble
    SeraphveilShatter,   // Seraphveil entities: crystalline shattering
    ArchonDestruction,   // Archon bosses: cataclysmic destruction
    RiftbornAbsorb       // Special Riftborn: absorbed into a void rift
};

UENUM(BlueprintType)
enum class EVLogEntryType : uint8
{
    Damage,
    Heal,
    Status,
    Break,
    Stagger,
    Miss,
    Critical,
    Flee,
    WindUp,
    Interrupt,
    BurstPhase,
    ChainReaction,
    PhaseTransition,
    Death,
    Revival,
    Banter,
    Hazard
};
// ────────────────────────────────────────────────────────────────────────────
```
- **MIRROR**: VTYPES_TAGGED_BLOCK_PATTERN
- **IMPORTS**: None — these are standalone enums
- **GOTCHA**: `EVLogEntryType` has 17 values (spec says 15 but Hazard and Revival are needed); keep sequential, no explicit value assignments
- **VALIDATE**: File compiles; grep confirms new enum names appear once only

---

### Task 2: VGameConstants.h — Add Phase 82 Constants Block
- **ACTION**: Add a `// Phase 82` comment block inside `namespace ValdruunConstants`
- **IMPLEMENT**:
```cpp
// Phase 82 — Combat Systems Completion
// Flee thresholds (HP percent below which enemy may flee)
constexpr float FleeThresholdF            = 0.25f;
constexpr float FleeThresholdE            = 0.15f;
constexpr float FleeThresholdD            = 0.10f;
// C, B, A, S, SS, EX tiers: never flee (threshold = 0)
constexpr float FleeBaseChance            = 0.60f;  // Base flee probability
constexpr float FleeSuccessLootMultiplier = 0.50f;  // 50% loot on successful flee
constexpr float FleeSuccessXPMultiplier   = 0.25f;  // 25% XP on successful flee
constexpr float FleeSPDNormalizationDiv   = 100.0f; // SPD delta scaling divisor

// Downed state
constexpr float DownedReviveHPPercent     = 0.20f;  // HP % when protagonist auto-revives (WovenPath only)
constexpr float DownedCompanionReviveHP   = 0.25f;  // Companion HP % when revived by ReviveDust

// Combat log
constexpr int32 CombatLogMaxVisibleEntries = 8;
constexpr int32 CombatLogMaxStoredEntries  = 200;    // Ring buffer cap
constexpr int32 CombatLogWidgetZOrder      = 32;     // Below hotbar (30)... actually above at 32

// Environmental hazards
constexpr float HazardLeyWebStunChance     = 0.30f;
constexpr float HazardNullPatchStackChance = 0.50f;  // Per-turn chance for additional stack
constexpr float HazardResonanceDamageBonus = 0.25f;  // +25% magic damage in ResonanceChamber
constexpr int32 HazardBurnDurationTurns    = 3;
constexpr int32 HazardSlowDurationTurns    = 2;
constexpr int32 HazardStunDurationTurns    = 1;
```
- **MIRROR**: CONSTANTS_PATTERN
- **IMPORTS**: None
- **GOTCHA**: `CombatLogWidgetZOrder` — use 32; sits just above the hotbar (30) and below quest tracker (35); do not re-use any existing ZOrder value
- **VALIDATE**: No duplicate constant names; all values match Phase 82 spec

---

### Task 3: VEnemyData.h — Add DeathType Field
- **ACTION**: Add `EVEnemyDeathType DeathType` UPROPERTY to `UVEnemyData`
- **IMPLEMENT**: Inside the existing `UVEnemyData` class, in the display/identity section:
```cpp
// Phase 82 — death VFX routing
UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat|Death")
EVEnemyDeathType DeathType = EVEnemyDeathType::StandardPhysical;
```
- **MIRROR**: Existing UPROPERTY patterns in VEnemyData.h
- **IMPORTS**: `#include "VTypes.h"` already included at top of VEnemyData.h
- **GOTCHA**: Default to `StandardPhysical` so existing enemy DataAssets don't need immediate updating
- **VALIDATE**: Existing DataAssets compile without errors; new field appears in editor

---

### Task 4: VDownedStateSystem.h / .cpp
- **ACTION**: CREATE two files following UObject-per-encounter pattern
- **IMPLEMENT**:

**VDownedStateSystem.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VDownedStateSystem.generated.h"

class AVBaseCharacter;
class AVProtagonist;
class UVCombatComponent;

// Broadcast when any character's combat state changes.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCombatStateChanged,
    AVBaseCharacter*, Character, EVCharacterCombatState, NewState);

/**
 * UVDownedStateSystem
 * Owned by the battle manager (one instance per combat encounter).
 * Tracks downed/dead status for all combatants.
 * Companions go Downed (removed from turn queue, revivable).
 * Protagonist on WovenPath auto-revives once at DownedReviveHPPercent.
 * Second protagonist 0-HP = Game Over regardless of difficulty.
 * All 3 party members Downed simultaneously = Game Over.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVDownedStateSystem : public UObject
{
    GENERATED_BODY()

public:
    // Call before combat begins. Caches all combatants.
    UFUNCTION(BlueprintCallable, Category="Combat|Downed")
    void InitializeCombatants(const TArray<AVBaseCharacter*>& InPartyMembers,
                               const TArray<AVBaseCharacter*>& InEnemies,
                               UObject* InWorldContext,
                               UVCombatComponent* InCombatComponent);

    // Call when any character reaches 0 HP. Returns the new state.
    UFUNCTION(BlueprintCallable, Category="Combat|Downed")
    EVCharacterCombatState NotifyCharacterAtZeroHP(AVBaseCharacter* Character);

    // Attempt to revive a Downed companion (e.g. via ReviveDust item).
    // Returns false if the character is not Downed.
    UFUNCTION(BlueprintCallable, Category="Combat|Downed")
    bool AttemptRevive(AVBaseCharacter* Character, float ReviveHPPercent = 0.25f);

    // Call at battle end (victory or escape). Resets all Downed → Active at 1 HP.
    UFUNCTION(BlueprintCallable, Category="Combat|Downed")
    void ResetDownedAtBattleEnd();

    // Query: is the entire active party (protagonist + companions) Downed?
    UFUNCTION(BlueprintPure, Category="Combat|Downed")
    bool IsWholePartyDowned() const;

    UFUNCTION(BlueprintPure, Category="Combat|Downed")
    EVCharacterCombatState GetCombatState(AVBaseCharacter* Character) const;

    UPROPERTY(BlueprintAssignable, Category="Combat|Downed")
    FOnCombatStateChanged OnCombatStateChanged;

    UFUNCTION(BlueprintCallable, Category="Combat|Downed")
    void Shutdown();

private:
    TArray<TObjectPtr<AVBaseCharacter>> PartyMembers;
    TArray<TObjectPtr<AVBaseCharacter>> Enemies;
    TWeakObjectPtr<UObject> WorldContext;
    TWeakObjectPtr<UVCombatComponent> CombatComponent;

    // Maps character to their current combat state.
    TMap<TObjectPtr<AVBaseCharacter>, EVCharacterCombatState> CombatStates;

    // Tracks if the protagonist has already used their one WovenPath auto-revive.
    bool bProtagonistUsedAutoRevive = false;

    bool IsWovenPathDifficulty() const;
    void SetState(AVBaseCharacter* Character, EVCharacterCombatState NewState);
    void RemoveFromTurnQueue(AVBaseCharacter* Character);
};
```

**VDownedStateSystem.cpp:**
```cpp
#include "Combat/VDownedStateSystem.h"
#include "Characters/VBaseCharacter.h"
#include "Characters/VProtagonist.h"
#include "Combat/VCombatComponent.h"
#include "World/VDifficultySubsystem.h"
#include "VGameConstants.h"
#include "Engine/World.h"

void UVDownedStateSystem::InitializeCombatants(
    const TArray<AVBaseCharacter*>& InPartyMembers,
    const TArray<AVBaseCharacter*>& InEnemies,
    UObject* InWorldContext,
    UVCombatComponent* InCombatComponent)
{
    // Cache all references; initialize every combatant as Active.
    WorldContext = InWorldContext;
    CombatComponent = InCombatComponent;

    for (AVBaseCharacter* Member : InPartyMembers)
    {
        if (Member)
        {
            PartyMembers.Add(Member);
            CombatStates.Add(Member, EVCharacterCombatState::Active);
        }
    }
    for (AVBaseCharacter* Enemy : InEnemies)
    {
        if (Enemy)
        {
            Enemies.Add(Enemy);
            CombatStates.Add(Enemy, EVCharacterCombatState::Active);
        }
    }
}

EVCharacterCombatState UVDownedStateSystem::NotifyCharacterAtZeroHP(AVBaseCharacter* Character)
{
    // Null guard.
    if (!Character)
    {
        UE_LOG(LogTemp, Warning, TEXT("VDownedStateSystem: NotifyCharacterAtZeroHP called with null character."));
        return EVCharacterCombatState::Dead;
    }

    // Enemies always go directly to Dead — no downed state for enemies.
    if (Enemies.Contains(Character))
    {
        SetState(Character, EVCharacterCombatState::Dead);
        return EVCharacterCombatState::Dead;
    }

    // Check if protagonist on WovenPath gets the one-time auto-revive.
    AVProtagonist* Protagonist = Cast<AVProtagonist>(Character);
    if (Protagonist && IsWovenPathDifficulty() && !bProtagonistUsedAutoRevive)
    {
        bProtagonistUsedAutoRevive = true;
        float ReviveHP = Character->BaseStats.MaxHP * ValdruunConstants::DownedReviveHPPercent;
        Character->BaseStats.CurrentHP = FMath::Max(1.0f, ReviveHP);
        SetState(Character, EVCharacterCombatState::Revived);
        UE_LOG(LogTemp, Log, TEXT("VDownedStateSystem: Protagonist auto-revived on WovenPath at %.0f HP."), ReviveHP);
        return EVCharacterCombatState::Revived;
    }

    // Protagonist second time, or non-WovenPath protagonist → Dead → Game Over trigger.
    if (Protagonist)
    {
        SetState(Character, EVCharacterCombatState::Dead);
        // Battle manager Blueprint detects Game Over from this state.
        return EVCharacterCombatState::Dead;
    }

    // Companions go Downed; removed from turn queue but stay visible on field.
    SetState(Character, EVCharacterCombatState::Downed);
    RemoveFromTurnQueue(Character);

    // Check for whole-party wipe.
    if (IsWholePartyDowned())
    {
        UE_LOG(LogTemp, Log, TEXT("VDownedStateSystem: Whole party downed — Game Over."));
        // Battle manager checks IsWholePartyDowned() after this returns.
    }

    return EVCharacterCombatState::Downed;
}

bool UVDownedStateSystem::AttemptRevive(AVBaseCharacter* Character, float ReviveHPPercent)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning, TEXT("VDownedStateSystem: AttemptRevive called with null character."));
        return false;
    }

    EVCharacterCombatState* State = CombatStates.Find(Character);
    if (!State || *State != EVCharacterCombatState::Downed)
    {
        UE_LOG(LogTemp, Warning, TEXT("VDownedStateSystem: AttemptRevive — character is not Downed."));
        return false;
    }

    float ReviveHP = Character->BaseStats.MaxHP * FMath::Clamp(ReviveHPPercent, 0.01f, 1.0f);
    Character->BaseStats.CurrentHP = FMath::Max(1.0f, ReviveHP);
    SetState(Character, EVCharacterCombatState::Revived);
    // Battle manager Blueprint re-adds the character to the turn queue.
    return true;
}

void UVDownedStateSystem::ResetDownedAtBattleEnd()
{
    // At battle victory or escape, all Downed party members return at 1 HP.
    for (TObjectPtr<AVBaseCharacter>& Member : PartyMembers)
    {
        if (!Member) continue;
        EVCharacterCombatState* State = CombatStates.Find(Member);
        if (State && *State == EVCharacterCombatState::Downed)
        {
            Member->BaseStats.CurrentHP = 1.0f;
            SetState(Member.Get(), EVCharacterCombatState::Active);
        }
    }
}

bool UVDownedStateSystem::IsWholePartyDowned() const
{
    // True only when every party member is Downed or Dead.
    for (const TObjectPtr<AVBaseCharacter>& Member : PartyMembers)
    {
        if (!Member) continue;
        const EVCharacterCombatState* State = CombatStates.Find(Member);
        if (!State) continue;
        if (*State == EVCharacterCombatState::Active || *State == EVCharacterCombatState::Revived)
        {
            return false;
        }
    }
    return PartyMembers.Num() > 0;
}

EVCharacterCombatState UVDownedStateSystem::GetCombatState(AVBaseCharacter* Character) const
{
    const EVCharacterCombatState* State = CombatStates.Find(Character);
    return State ? *State : EVCharacterCombatState::Active;
}

void UVDownedStateSystem::Shutdown()
{
    CombatStates.Empty();
    PartyMembers.Empty();
    Enemies.Empty();
    CombatComponent.Reset();
    WorldContext.Reset();
}

bool UVDownedStateSystem::IsWovenPathDifficulty() const
{
    if (!WorldContext.IsValid()) return false;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext.Get(), EGetWorldErrorMode::LogAndReturnNull);
    if (!World) return false;
    UGameInstance* GI = World->GetGameInstance();
    if (!GI) return false;
    UVDifficultySubsystem* DS = GI->GetSubsystem<UVDifficultySubsystem>();
    return DS && DS->GetCurrentDifficulty() == EVDifficulty::WovenPath;
}

void UVDownedStateSystem::SetState(AVBaseCharacter* Character, EVCharacterCombatState NewState)
{
    CombatStates.FindOrAdd(Character) = NewState;
    OnCombatStateChanged.Broadcast(Character, NewState);
}

void UVDownedStateSystem::RemoveFromTurnQueue(AVBaseCharacter* Character)
{
    if (CombatComponent.IsValid())
    {
        CombatComponent->RemoveFromTurnQueue(Character);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VDownedStateSystem: CombatComponent is invalid — cannot remove from turn queue."));
    }
}
```
- **MIRROR**: UOBJECT_PER_ENCOUNTER_PATTERN, RETURN_STRUCT_PATTERN
- **IMPORTS**: VBaseCharacter.h, VProtagonist.h, VCombatComponent.h, VDifficultySubsystem.h, VGameConstants.h
- **GOTCHA**: `TMap<TObjectPtr<AVBaseCharacter>, EVCharacterCombatState>` — TObjectPtr as map key requires correct hash support; if compiler complains, use `TMap<AVBaseCharacter*, EVCharacterCombatState>` with raw pointer (enemies are alive for the map lifetime)
- **VALIDATE**: NotifyCharacterAtZeroHP returns correct state for all 3 cases (WovenPath auto-revive, protagonist second death, companion downed)

---

### Task 5: VEnemyFleeSystem.h / .cpp
- **ACTION**: CREATE two files
- **IMPLEMENT**:

**VEnemyFleeSystem.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnemyFleeSystem.generated.h"

class AVBaseCharacter;
class AVEnemyCharacter;

UENUM(BlueprintType)
enum class EVFleeResult : uint8
{
    FleeSuccess,       // Enemy escaped; apply partial rewards
    FleeFailed,        // Fled attempt failed; no retry
    FleeBlocked,       // Tier C+, Boss, or VeilboundCultist — cannot flee
    FleeThresholdNotMet// Enemy HP is above flee threshold for its tier
};

USTRUCT(BlueprintType)
struct FVFleeResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) EVFleeResult Result = EVFleeResult::FleeBlocked;
    UPROPERTY(BlueprintReadOnly) float FleeChanceRolled = 0.0f;
    UPROPERTY(BlueprintReadOnly) float LootMultiplier   = 1.0f; // 0.50 on success, 1.0 otherwise
    UPROPERTY(BlueprintReadOnly) float XPMultiplier     = 1.0f; // 0.25 on success, 1.0 otherwise
};

/**
 * UVEnemyFleeSystem
 * Evaluates whether an enemy will attempt to flee at the start of its turn.
 * Only F, E, and D tier enemies can flee. VeilboundCultist is hard-blocked.
 * SPD delta modifies the 60% base flee chance.
 * Battle manager calls CheckFleeAtTurnStart() each enemy turn.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnemyFleeSystem : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="Combat|Flee")
    void InitializeCombatants(const TArray<AVBaseCharacter*>& InPartyMembers,
                               const TArray<AVBaseCharacter*>& InEnemies,
                               UObject* InWorldContext);

    // Call at the start of an enemy's turn. Returns flee result.
    UFUNCTION(BlueprintCallable, Category="Combat|Flee")
    FVFleeResult CheckFleeAtTurnStart(AVEnemyCharacter* Enemy);

    // Query: what is this enemy's flee threshold (0 = cannot flee)?
    UFUNCTION(BlueprintPure, Category="Combat|Flee")
    float GetFleeThresholdForEnemy(AVEnemyCharacter* Enemy) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Flee")
    void Shutdown();

private:
    TArray<TObjectPtr<AVBaseCharacter>> PartyMembers;
    TArray<TObjectPtr<AVBaseCharacter>> Enemies;
    TWeakObjectPtr<UObject> WorldContext;

    // True once an enemy has made a flee attempt (succeed or fail) — no retry.
    TSet<TObjectPtr<AVBaseCharacter>> FleeAttemptedEnemies;

    float ComputeFleeChance(AVEnemyCharacter* Enemy) const;
    float GetAveragePartySPD() const;
};
```

**VEnemyFleeSystem.cpp:**
```cpp
#include "Combat/VEnemyFleeSystem.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"

void UVEnemyFleeSystem::InitializeCombatants(
    const TArray<AVBaseCharacter*>& InPartyMembers,
    const TArray<AVBaseCharacter*>& InEnemies,
    UObject* InWorldContext)
{
    WorldContext = InWorldContext;
    for (AVBaseCharacter* M : InPartyMembers) { if (M) PartyMembers.Add(M); }
    for (AVBaseCharacter* E : InEnemies)      { if (E) Enemies.Add(E); }
}

FVFleeResult UVEnemyFleeSystem::CheckFleeAtTurnStart(AVEnemyCharacter* Enemy)
{
    FVFleeResult Result;

    if (!Enemy || !Enemy->EnemyData)
    {
        UE_LOG(LogTemp, Warning, TEXT("VEnemyFleeSystem: CheckFleeAtTurnStart — null enemy or missing EnemyData."));
        Result.Result = EVFleeResult::FleeBlocked;
        return Result;
    }

    // VeilboundCultist hard block.
    if (Enemy->EnemyData->EnemyID == FName("enemy_veilbound_cultist"))
    {
        Result.Result = EVFleeResult::FleeBlocked;
        return Result;
    }

    // Tier gate — C, B, A, S, SS, EX never flee.
    float Threshold = GetFleeThresholdForEnemy(Enemy);
    if (FMath::IsNearlyZero(Threshold))
    {
        Result.Result = EVFleeResult::FleeBlocked;
        return Result;
    }

    // HP threshold gate.
    if (Enemy->GetHPPercent() > Threshold)
    {
        Result.Result = EVFleeResult::FleeThresholdNotMet;
        return Result;
    }

    // No retry — each enemy can only attempt once.
    if (FleeAttemptedEnemies.Contains(Enemy))
    {
        Result.Result = EVFleeResult::FleeFailed;
        return Result;
    }
    FleeAttemptedEnemies.Add(Enemy);

    // Roll flee chance (base + SPD delta modifier).
    float Chance = ComputeFleeChance(Enemy);
    float Roll   = FMath::FRand();
    Result.FleeChanceRolled = Chance;

    if (Roll <= Chance)
    {
        Result.Result         = EVFleeResult::FleeSuccess;
        Result.LootMultiplier = ValdruunConstants::FleeSuccessLootMultiplier;
        Result.XPMultiplier   = ValdruunConstants::FleeSuccessXPMultiplier;
        UE_LOG(LogTemp, Log, TEXT("VEnemyFleeSystem: %s fled successfully (%.1f%% chance, rolled %.1f%%)."),
            *Enemy->GetName(), Chance * 100.f, Roll * 100.f);
    }
    else
    {
        Result.Result = EVFleeResult::FleeFailed;
        UE_LOG(LogTemp, Log, TEXT("VEnemyFleeSystem: %s flee attempt failed."), *Enemy->GetName());
    }

    return Result;
}

float UVEnemyFleeSystem::GetFleeThresholdForEnemy(AVEnemyCharacter* Enemy) const
{
    if (!Enemy || !Enemy->EnemyData) return 0.0f;

    switch (Enemy->EnemyData->Tier)
    {
    case EVEnemyTier::F: return ValdruunConstants::FleeThresholdF;
    case EVEnemyTier::E: return ValdruunConstants::FleeThresholdE;
    case EVEnemyTier::D: return ValdruunConstants::FleeThresholdD;
    default:             return 0.0f; // C through EX: never flee
    }
}

float UVEnemyFleeSystem::ComputeFleeChance(AVEnemyCharacter* Enemy) const
{
    // Base chance adjusted by SPD advantage/disadvantage.
    float EnemySPD  = Enemy->BaseStats.SPD;
    float PartySPD  = GetAveragePartySPD();
    float SPDDelta  = (EnemySPD - PartySPD) / ValdruunConstants::FleeSPDNormalizationDiv;
    float Chance    = FMath::Clamp(ValdruunConstants::FleeBaseChance + SPDDelta, 0.05f, 0.95f);
    return Chance;
}

float UVEnemyFleeSystem::GetAveragePartySPD() const
{
    if (PartyMembers.IsEmpty()) return 0.0f;
    float Total = 0.0f;
    for (const TObjectPtr<AVBaseCharacter>& Member : PartyMembers)
    {
        if (Member) Total += Member->BaseStats.SPD;
    }
    return Total / static_cast<float>(PartyMembers.Num());
}

void UVEnemyFleeSystem::Shutdown()
{
    PartyMembers.Empty();
    Enemies.Empty();
    FleeAttemptedEnemies.Empty();
    WorldContext.Reset();
}
```
- **MIRROR**: UOBJECT_PER_ENCOUNTER_PATTERN, RETURN_STRUCT_PATTERN, RESULT_ENUM_PATTERN
- **IMPORTS**: VEnemyCharacter.h, VEnemyData.h, VBaseCharacter.h, VGameConstants.h
- **GOTCHA**: `Enemy->EnemyData->EnemyID` — verify the field name on `UVEnemyData`; it may be `EnemyID (FName)` or similar. If EnemyID doesn't exist, use `Enemy->EnemyData->GetFName()` to match the DataAsset name.
- **VALIDATE**: F-tier enemy at 20% HP returns FleeSuccess or FleeFailed; C-tier always returns FleeBlocked

---

### Task 6: VEnvironmentalHazardSystem.h / .cpp
- **ACTION**: CREATE two files
- **IMPLEMENT**:

**VEnvironmentalHazardSystem.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnvironmentalHazardSystem.generated.h"

class AVBaseCharacter;

USTRUCT(BlueprintType)
struct FVHazardEffect
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) EVHazardType HazardType = EVHazardType::LeyWeb;
    UPROPERTY(BlueprintReadOnly) EVStatusEffect AppliedStatus = EVStatusEffect::Stun;
    UPROPERTY(BlueprintReadOnly) bool bEffectApplied = false;
    UPROPERTY(BlueprintReadOnly) FText DescriptionText;
};

/**
 * UVEnvironmentalHazardSystem
 * Tracks which hazard zones are active in the current arena.
 * ApplyHazardOnEntry() is called by VHazardVolume when a character steps in.
 * ApplyHazardOnTurnStart() is called by battle manager for per-turn effects.
 * One instance per encounter, owned by battle manager.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnvironmentalHazardSystem : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="Combat|Hazard")
    void Initialize(UObject* InWorldContext);

    // Register a hazard zone active in this arena.
    UFUNCTION(BlueprintCallable, Category="Combat|Hazard")
    void RegisterHazardZone(EVHazardType Type);

    // Called by VHazardVolume overlap when a character enters a hazard tile.
    UFUNCTION(BlueprintCallable, Category="Combat|Hazard")
    FVHazardEffect ApplyHazardOnEntry(AVBaseCharacter* Character, EVHazardType HazardType);

    // Called at the start of each turn for characters in a hazard zone.
    UFUNCTION(BlueprintCallable, Category="Combat|Hazard")
    FVHazardEffect ApplyHazardOnTurnStart(AVBaseCharacter* Character, EVHazardType HazardType);

    // Query: does this encounter have an active NullLabyrinth hazard?
    UFUNCTION(BlueprintPure, Category="Combat|Hazard")
    bool IsNullLabyrinthActive() const;

    // Query: does this encounter have an active ResonanceChamber?
    UFUNCTION(BlueprintPure, Category="Combat|Hazard")
    bool IsResonanceChamberActive() const;

    // Get the magic damage multiplier from ResonanceChamber (1.0 if not active).
    UFUNCTION(BlueprintPure, Category="Combat|Hazard")
    float GetResonanceDamageMultiplier() const;

    UFUNCTION(BlueprintCallable, Category="Combat|Hazard")
    void Shutdown();

private:
    TSet<EVHazardType> ActiveHazards;
    TWeakObjectPtr<UObject> WorldContext;

    FVHazardEffect ApplyLeyWeb(AVBaseCharacter* Character);
    FVHazardEffect ApplyNullLabyrinthTick(AVBaseCharacter* Character);
    FVHazardEffect ApplyFireTerrain(AVBaseCharacter* Character);
    FVHazardEffect ApplyIceTerrain(AVBaseCharacter* Character);
    FVHazardEffect ApplyNullriftPatchTick(AVBaseCharacter* Character);
    FVHazardEffect ApplyVoidCrackEntry(AVBaseCharacter* Character);
};
```

**VEnvironmentalHazardSystem.cpp:**
```cpp
#include "Combat/VEnvironmentalHazardSystem.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VStatusEffectManager.h"
#include "VGameConstants.h"

void UVEnvironmentalHazardSystem::Initialize(UObject* InWorldContext)
{
    WorldContext = InWorldContext;
    ActiveHazards.Empty();
}

void UVEnvironmentalHazardSystem::RegisterHazardZone(EVHazardType Type)
{
    ActiveHazards.Add(Type);
    UE_LOG(LogTemp, Log, TEXT("VEnvironmentalHazardSystem: Registered hazard zone type %d."), (int32)Type);
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyHazardOnEntry(AVBaseCharacter* Character, EVHazardType HazardType)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning, TEXT("VEnvironmentalHazardSystem: ApplyHazardOnEntry — null character."));
        return FVHazardEffect{};
    }

    switch (HazardType)
    {
    case EVHazardType::LeyWeb:         return ApplyLeyWeb(Character);
    case EVHazardType::FireTerrain:    return ApplyFireTerrain(Character);
    case EVHazardType::IceTerrain:     return ApplyIceTerrain(Character);
    case EVHazardType::VoidCrack:      return ApplyVoidCrackEntry(Character);
    // NullLabyrinth and NullriftPatch are per-turn, not per-entry.
    default: break;
    }
    return FVHazardEffect{};
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyHazardOnTurnStart(AVBaseCharacter* Character, EVHazardType HazardType)
{
    if (!Character) return FVHazardEffect{};

    switch (HazardType)
    {
    case EVHazardType::NullLabyrinth:  return ApplyNullLabyrinthTick(Character);
    case EVHazardType::NullriftPatch:  return ApplyNullriftPatchTick(Character);
    default: break;
    }
    return FVHazardEffect{};
}

bool UVEnvironmentalHazardSystem::IsNullLabyrinthActive() const
{
    return ActiveHazards.Contains(EVHazardType::NullLabyrinth);
}

bool UVEnvironmentalHazardSystem::IsResonanceChamberActive() const
{
    return ActiveHazards.Contains(EVHazardType::ResonanceChamber);
}

float UVEnvironmentalHazardSystem::GetResonanceDamageMultiplier() const
{
    return IsResonanceChamberActive()
        ? 1.0f + ValdruunConstants::HazardResonanceDamageBonus
        : 1.0f;
}

void UVEnvironmentalHazardSystem::Shutdown()
{
    ActiveHazards.Empty();
    WorldContext.Reset();
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyLeyWeb(AVBaseCharacter* Character)
{
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::LeyWeb;
    Effect.AppliedStatus = EVStatusEffect::Stun;

    // 30% chance to Stun on entry.
    if (FMath::FRand() <= ValdruunConstants::HazardLeyWebStunChance)
    {
        UVStatusEffectManager* SEM = Character->FindComponentByClass<UVStatusEffectManager>();
        if (SEM)
        {
            SEM->ApplyStatusEffect(EVStatusEffect::Stun, ValdruunConstants::HazardStunDurationTurns, nullptr);
            Effect.bEffectApplied = true;
            Effect.DescriptionText = NSLOCTEXT("Hazard", "LeyWebStun", "Ensnared by the Ley Web!");
        }
    }
    return Effect;
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyNullLabyrinthTick(AVBaseCharacter* Character)
{
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::NullLabyrinth;
    Effect.AppliedStatus = EVStatusEffect::NullriftStack;

    UVStatusEffectManager* SEM = Character->FindComponentByClass<UVStatusEffectManager>();
    if (SEM)
    {
        SEM->AddNullriftStack();
        Effect.bEffectApplied = true;
        Effect.DescriptionText = NSLOCTEXT("Hazard", "NullLabyrinth", "The Null Labyrinth seeps into your spirit.");
    }
    return Effect;
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyFireTerrain(AVBaseCharacter* Character)
{
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::FireTerrain;
    Effect.AppliedStatus = EVStatusEffect::Burn;

    UVStatusEffectManager* SEM = Character->FindComponentByClass<UVStatusEffectManager>();
    if (SEM)
    {
        SEM->ApplyStatusEffect(EVStatusEffect::Burn, ValdruunConstants::HazardBurnDurationTurns, nullptr);
        Effect.bEffectApplied = true;
        Effect.DescriptionText = NSLOCTEXT("Hazard", "FireTerrain", "Scorched by the fire terrain!");
    }
    return Effect;
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyIceTerrain(AVBaseCharacter* Character)
{
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::IceTerrain;
    Effect.AppliedStatus = EVStatusEffect::Slow;

    UVStatusEffectManager* SEM = Character->FindComponentByClass<UVStatusEffectManager>();
    if (SEM)
    {
        SEM->ApplyStatusEffect(EVStatusEffect::Slow, ValdruunConstants::HazardSlowDurationTurns, nullptr);
        Effect.bEffectApplied = true;
        Effect.DescriptionText = NSLOCTEXT("Hazard", "IceTerrain", "Slowed by the frozen ground!");
    }
    return Effect;
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyNullriftPatchTick(AVBaseCharacter* Character)
{
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::NullriftPatch;
    Effect.AppliedStatus = EVStatusEffect::NullriftStack;

    UVStatusEffectManager* SEM = Character->FindComponentByClass<UVStatusEffectManager>();
    if (SEM)
    {
        SEM->AddNullriftStack();
        Effect.bEffectApplied = true;

        // Additional chance to Stagger.
        if (FMath::FRand() <= ValdruunConstants::HazardNullPatchStackChance)
        {
            SEM->ApplyStatusEffect(EVStatusEffect::Stagger, 1, nullptr);
            Effect.DescriptionText = NSLOCTEXT("Hazard", "NullriftPatchStagger", "The Nullrift Patch staggers you!");
        }
        else
        {
            Effect.DescriptionText = NSLOCTEXT("Hazard", "NullriftPatch", "Nullrift corruption spreads.");
        }
    }
    return Effect;
}

FVHazardEffect UVEnvironmentalHazardSystem::ApplyVoidCrackEntry(AVBaseCharacter* Character)
{
    // VoidCrack applies Null element to the character's next attack.
    // This is tracked as a buff flag in Blueprint — C++ notifies; Blueprint applies.
    FVHazardEffect Effect;
    Effect.HazardType = EVHazardType::VoidCrack;
    Effect.bEffectApplied = true;
    Effect.DescriptionText = NSLOCTEXT("Hazard", "VoidCrack", "Void energy infuses your next strike with Null.");
    // Blueprint listens to VCombatLogWidget's hazard entry and temporarily sets EVElementType::Null on the attacker.
    return Effect;
}
```
- **MIRROR**: UOBJECT_PER_ENCOUNTER_PATTERN, RETURN_STRUCT_PATTERN
- **IMPORTS**: VBaseCharacter.h, VStatusEffectManager.h, VGameConstants.h
- **GOTCHA**: `VStatusEffectManager` may be a UActorComponent on AVBaseCharacter; use `FindComponentByClass<UVStatusEffectManager>()`. If it's accessed via `Character->StatusEffectManager`, use that instead — check VBaseCharacter.h.
- **VALIDATE**: LeyWeb returns `bEffectApplied = true` roughly 30% of the time; NullLabyrinth always returns true

---

### Task 7: VBossArenaSystem.h / .cpp
- **ACTION**: CREATE two files — this system is a `UGameInstanceSubsystem` (not UObject) because it must persist across the entire boss encounter and be queried globally
- **IMPLEMENT**:

**VBossArenaSystem.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VBossArenaSystem.generated.h"

class UVWaystoneSubsystem;

/**
 * UVBossArenaSystem
 * UGameInstanceSubsystem (NOT UObject) — must persist across the full boss session
 * and be query-able from any Blueprint or system.
 * SealArena: locks zone transitions, waystones, and fast travel.
 * UnsealArena: unlocks all three. Called by VEnemyDeathSystem on Archon death.
 */
UCLASS()
class VGAME_API UVBossArenaSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // Called when a boss encounter begins. ArenaID = the zone ID of the boss arena.
    UFUNCTION(BlueprintCallable, Category="Combat|BossArena")
    void SealArena(FName ArenaID, FName BossEnemyID);

    // Called by VEnemyDeathSystem when the boss dies.
    UFUNCTION(BlueprintCallable, Category="Combat|BossArena")
    void UnsealArena();

    UFUNCTION(BlueprintPure, Category="Combat|BossArena")
    bool IsArenaSealedForZone(FName ZoneID) const;

    UFUNCTION(BlueprintPure, Category="Combat|BossArena")
    bool IsAnySealActive() const;

    UFUNCTION(BlueprintPure, Category="Combat|BossArena")
    FName GetSealedArenaID() const { return CurrentArenaID; }

    UFUNCTION(BlueprintPure, Category="Combat|BossArena")
    FName GetCurrentBossID() const { return CurrentBossID; }

private:
    bool bArenaSealed = false;
    FName CurrentArenaID;
    FName CurrentBossID;

    void SetFastTravelLocked(bool bLocked);
};
```

**VBossArenaSystem.cpp:**
```cpp
#include "Combat/VBossArenaSystem.h"
#include "World/VWaystoneSubsystem.h"

void UVBossArenaSystem::SealArena(FName ArenaID, FName BossEnemyID)
{
    if (bArenaSealed)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBossArenaSystem: SealArena called but an arena is already sealed (%s). Overriding."),
            *CurrentArenaID.ToString());
    }

    bArenaSealed   = true;
    CurrentArenaID = ArenaID;
    CurrentBossID  = BossEnemyID;

    // Disable fast travel through the Waystone subsystem.
    SetFastTravelLocked(true);

    UE_LOG(LogTemp, Log, TEXT("VBossArenaSystem: Arena sealed — ZoneID=%s, BossID=%s."),
        *ArenaID.ToString(), *BossEnemyID.ToString());
}

void UVBossArenaSystem::UnsealArena()
{
    if (!bArenaSealed)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBossArenaSystem: UnsealArena called but no arena is sealed."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("VBossArenaSystem: Arena unsealed — ZoneID=%s."), *CurrentArenaID.ToString());

    bArenaSealed   = false;
    CurrentArenaID = NAME_None;
    CurrentBossID  = NAME_None;

    SetFastTravelLocked(false);
}

bool UVBossArenaSystem::IsArenaSealedForZone(FName ZoneID) const
{
    return bArenaSealed && CurrentArenaID == ZoneID;
}

bool UVBossArenaSystem::IsAnySealActive() const
{
    return bArenaSealed;
}

void UVBossArenaSystem::SetFastTravelLocked(bool bLocked)
{
    UGameInstance* GI = GetGameInstance();
    if (!GI) return;

    UVWaystoneSubsystem* Waystone = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (Waystone)
    {
        Waystone->SetFastTravelLocked(bLocked);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VBossArenaSystem: VWaystoneSubsystem not found — fast travel lock not applied."));
    }
}
```
- **MIRROR**: VGAME_INSTANCE_SUBSYSTEM_PATTERN
- **IMPORTS**: VWaystoneSubsystem.h
- **GOTCHA**: Zone transition blocking is NOT handled in C++ — Blueprint's zone transition gate should call `IsAnySealActive()` before allowing `VZoneManager::TransitionToZone()`. C++ only locks the Waystone/fast-travel system.
- **VALIDATE**: `IsAnySealActive()` returns true after SealArena, false after UnsealArena

---

### Task 8: VCombatTextLog.h / .cpp
- **ACTION**: CREATE two files — stateless UObject, auto-generates log entries for all combat events
- **IMPLEMENT**:

**VCombatTextLog.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VCombatTextLog.generated.h"

USTRUCT(BlueprintType)
struct FVLogEntry
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) EVLogEntryType EntryType   = EVLogEntryType::Damage;
    UPROPERTY(BlueprintReadOnly) FText          DisplayText;
    UPROPERTY(BlueprintReadOnly) FLinearColor   TextColor   = FLinearColor::White;
    UPROPERTY(BlueprintReadOnly) float          Timestamp   = 0.0f; // world time seconds
    UPROPERTY(BlueprintReadOnly) FName          SourceID;   // Actor or character name
    UPROPERTY(BlueprintReadOnly) FName          TargetID;
};

/**
 * UVCombatTextLog
 * Stateless UObject per encounter. BuildEntry() generates an FVLogEntry for any
 * combat event. VCombatLogWidget maintains the display ring buffer.
 * All color constants live here so VCombatLogWidget stays presentation-only.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVCombatTextLog : public UObject
{
    GENERATED_BODY()

public:
    // Build a formatted log entry for the given event type.
    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildEntry(EVLogEntryType Type, const FText& RawText,
                          FName SourceID, FName TargetID) const;

    // Color helpers — Blueprint may call these for custom entries.
    UFUNCTION(BlueprintPure, Category="Combat|Log")
    static FLinearColor GetColorForEntryType(EVLogEntryType Type);

    // Pre-built convenience entry builders (all BlueprintCallable):
    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildDamageEntry(FName AttackerID, FName DefenderID, int32 DamageAmount, bool bIsCritical) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildHealEntry(FName HealerID, FName TargetID, int32 HealAmount) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildStatusEntry(FName TargetID, EVStatusEffect Effect, bool bApplied) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildDeathEntry(FName CharacterID, bool bIsEnemy) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildFleeEntry(FName EnemyID, bool bFleeFailed) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildRevivalEntry(FName CharacterID, float ReviveHPPercent) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    FVLogEntry BuildHazardEntry(FName CharacterID, EVHazardType HazardType) const;

    UFUNCTION(BlueprintCallable, Category="Combat|Log")
    void Initialize(UObject* InWorldContext);

private:
    TWeakObjectPtr<UObject> WorldContext;
    float GetWorldTime() const;
};
```

**VCombatTextLog.cpp:**
```cpp
#include "Combat/VCombatTextLog.h"
#include "VTypes.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

void UVCombatTextLog::Initialize(UObject* InWorldContext)
{
    WorldContext = InWorldContext;
}

FVLogEntry UVCombatTextLog::BuildEntry(EVLogEntryType Type, const FText& RawText,
                                        FName SourceID, FName TargetID) const
{
    FVLogEntry Entry;
    Entry.EntryType   = Type;
    Entry.DisplayText = RawText;
    Entry.TextColor   = GetColorForEntryType(Type);
    Entry.Timestamp   = GetWorldTime();
    Entry.SourceID    = SourceID;
    Entry.TargetID    = TargetID;
    return Entry;
}

FLinearColor UVCombatTextLog::GetColorForEntryType(EVLogEntryType Type)
{
    switch (Type)
    {
    case EVLogEntryType::Damage:          return FLinearColor(0.9f, 0.3f, 0.3f); // Red
    case EVLogEntryType::Heal:            return FLinearColor(0.3f, 0.9f, 0.4f); // Green
    case EVLogEntryType::Status:          return FLinearColor(0.7f, 0.4f, 0.9f); // Purple
    case EVLogEntryType::Break:           return FLinearColor(0.9f, 0.7f, 0.2f); // Gold
    case EVLogEntryType::Stagger:         return FLinearColor(1.0f, 0.5f, 0.1f); // Orange
    case EVLogEntryType::Miss:            return FLinearColor(0.6f, 0.6f, 0.6f); // Grey
    case EVLogEntryType::Critical:        return FLinearColor(1.0f, 0.9f, 0.2f); // Bright yellow
    case EVLogEntryType::Flee:            return FLinearColor(0.5f, 0.8f, 1.0f); // Cyan
    case EVLogEntryType::WindUp:          return FLinearColor(0.8f, 0.8f, 0.9f); // Light grey-blue
    case EVLogEntryType::Interrupt:       return FLinearColor(1.0f, 0.4f, 0.8f); // Pink
    case EVLogEntryType::BurstPhase:      return FLinearColor(0.6f, 0.3f, 1.0f); // Violet
    case EVLogEntryType::ChainReaction:   return FLinearColor(0.3f, 0.9f, 0.9f); // Teal
    case EVLogEntryType::PhaseTransition: return FLinearColor(1.0f, 0.6f, 0.2f); // Amber
    case EVLogEntryType::Death:           return FLinearColor(0.3f, 0.3f, 0.3f); // Dark grey
    case EVLogEntryType::Revival:         return FLinearColor(0.9f, 0.9f, 1.0f); // Near-white
    case EVLogEntryType::Banter:          return FLinearColor(0.7f, 0.9f, 0.7f); // Pale green
    case EVLogEntryType::Hazard:          return FLinearColor(0.9f, 0.5f, 0.2f); // Burnt orange
    default:                              return FLinearColor::White;
    }
}

FVLogEntry UVCombatTextLog::BuildDamageEntry(FName AttackerID, FName DefenderID,
                                              int32 DamageAmount, bool bIsCritical) const
{
    EVLogEntryType Type = bIsCritical ? EVLogEntryType::Critical : EVLogEntryType::Damage;
    FText Text = bIsCritical
        ? FText::Format(NSLOCTEXT("CombatLog", "CritDamage", "{0} lands a CRITICAL HIT on {1} for {2} damage!"),
            FText::FromName(AttackerID), FText::FromName(DefenderID), FText::AsNumber(DamageAmount))
        : FText::Format(NSLOCTEXT("CombatLog", "Damage", "{0} deals {1} damage to {2}."),
            FText::FromName(AttackerID), FText::AsNumber(DamageAmount), FText::FromName(DefenderID));
    return BuildEntry(Type, Text, AttackerID, DefenderID);
}

FVLogEntry UVCombatTextLog::BuildHealEntry(FName HealerID, FName TargetID, int32 HealAmount) const
{
    FText Text = FText::Format(NSLOCTEXT("CombatLog", "Heal", "{0} restores {1} HP to {2}."),
        FText::FromName(HealerID), FText::AsNumber(HealAmount), FText::FromName(TargetID));
    return BuildEntry(EVLogEntryType::Heal, Text, HealerID, TargetID);
}

FVLogEntry UVCombatTextLog::BuildStatusEntry(FName TargetID, EVStatusEffect Effect, bool bApplied) const
{
    FText EffectName = FText::FromName(FName(*UEnum::GetValueAsString(Effect)));
    FText Text = bApplied
        ? FText::Format(NSLOCTEXT("CombatLog", "StatusApplied", "{0} is afflicted with {1}!"),
            FText::FromName(TargetID), EffectName)
        : FText::Format(NSLOCTEXT("CombatLog", "StatusCleared", "{0}'s {1} has been cleared."),
            FText::FromName(TargetID), EffectName);
    return BuildEntry(EVLogEntryType::Status, Text, NAME_None, TargetID);
}

FVLogEntry UVCombatTextLog::BuildDeathEntry(FName CharacterID, bool bIsEnemy) const
{
    FText Text = bIsEnemy
        ? FText::Format(NSLOCTEXT("CombatLog", "EnemyDeath", "{0} has been defeated!"), FText::FromName(CharacterID))
        : FText::Format(NSLOCTEXT("CombatLog", "AllyDowned"), "{0} has been downed!"), FText::FromName(CharacterID));
    return BuildEntry(EVLogEntryType::Death, Text, CharacterID, NAME_None);
}

FVLogEntry UVCombatTextLog::BuildFleeEntry(FName EnemyID, bool bFleeFailed) const
{
    FText Text = bFleeFailed
        ? FText::Format(NSLOCTEXT("CombatLog", "FleeFailed", "{0} tried to flee but failed!"), FText::FromName(EnemyID))
        : FText::Format(NSLOCTEXT("CombatLog", "FleeSuccess", "{0} fled from battle!"), FText::FromName(EnemyID));
    return BuildEntry(EVLogEntryType::Flee, Text, EnemyID, NAME_None);
}

FVLogEntry UVCombatTextLog::BuildRevivalEntry(FName CharacterID, float ReviveHPPercent) const
{
    int32 Pct = FMath::RoundToInt(ReviveHPPercent * 100.f);
    FText Text = FText::Format(NSLOCTEXT("CombatLog", "Revival", "{0} has been revived at {1}% HP!"),
        FText::FromName(CharacterID), FText::AsNumber(Pct));
    return BuildEntry(EVLogEntryType::Revival, Text, CharacterID, NAME_None);
}

FVLogEntry UVCombatTextLog::BuildHazardEntry(FName CharacterID, EVHazardType HazardType) const
{
    FText HazardName = FText::FromName(FName(*UEnum::GetValueAsString(HazardType)));
    FText Text = FText::Format(NSLOCTEXT("CombatLog", "Hazard", "{0} is affected by {1}."),
        FText::FromName(CharacterID), HazardName);
    return BuildEntry(EVLogEntryType::Hazard, Text, CharacterID, NAME_None);
}

float UVCombatTextLog::GetWorldTime() const
{
    if (!WorldContext.IsValid()) return 0.0f;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext.Get(), EGetWorldErrorMode::LogAndReturnNull);
    return World ? World->GetTimeSeconds() : 0.0f;
}
```
- **MIRROR**: UOBJECT_PER_ENCOUNTER_PATTERN
- **IMPORTS**: VTypes.h, Engine/World.h
- **GOTCHA**: `BuildDeathEntry` has a syntax error in the pasted code above — the second FText::Format closing paren is misplaced. Actual implementation: `FText::Format(NSLOCTEXT("CombatLog", "AllyDowned", "{0} has been downed!"), FText::FromName(CharacterID))`
- **VALIDATE**: GetColorForEntryType covers all 17 EVLogEntryType values with no fallthrough

---

### Task 9: VEnemyDeathSystem.h / .cpp
- **ACTION**: CREATE two files — death type routing and Archon-specific teardown
- **IMPLEMENT**:

**VEnemyDeathSystem.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VEnemyDeathSystem.generated.h"

class AVEnemyCharacter;

/**
 * UVEnemyDeathSystem
 * Owned by the battle manager per encounter.
 * PlayDeathEffect routes to the correct Blueprint VFX sequence via BIE.
 * Archon deaths additionally unseal the arena and trigger a cutscene.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVEnemyDeathSystem : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="Combat|Death")
    void Initialize(UObject* InWorldContext);

    // Main entry point: determines death type and fires the Blueprint effect.
    UFUNCTION(BlueprintCallable, Category="Combat|Death")
    void PlayDeathEffect(AVEnemyCharacter* Enemy);

    // Convenience: was this enemy an Archon boss?
    UFUNCTION(BlueprintPure, Category="Combat|Death")
    static bool IsArchonEnemy(AVEnemyCharacter* Enemy);

    UFUNCTION(BlueprintCallable, Category="Combat|Death")
    void Shutdown();

    // BlueprintImplementableEvent — Blueprint implements the actual VFX/camera/audio.
    UFUNCTION(BlueprintImplementableEvent, Category="Combat|Death")
    void OnDeathEffectTriggered(AVEnemyCharacter* Enemy, EVEnemyDeathType DeathType);

private:
    TWeakObjectPtr<UObject> WorldContext;

    EVEnemyDeathType ResolveDeathType(AVEnemyCharacter* Enemy) const;
    void HandleArchonDeath(AVEnemyCharacter* Enemy);
};
```

**VEnemyDeathSystem.cpp:**
```cpp
#include "Combat/VEnemyDeathSystem.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "AI/VBossCharacter.h"
#include "Combat/VBossArenaSystem.h"
#include "Cinematics/VCinematicManager.h"
#include "Core/VBlueprintEventLibrary.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

void UVEnemyDeathSystem::Initialize(UObject* InWorldContext)
{
    WorldContext = InWorldContext;
}

void UVEnemyDeathSystem::PlayDeathEffect(AVEnemyCharacter* Enemy)
{
    if (!Enemy)
    {
        UE_LOG(LogTemp, Warning, TEXT("VEnemyDeathSystem: PlayDeathEffect called with null enemy."));
        return;
    }

    EVEnemyDeathType DeathType = ResolveDeathType(Enemy);
    UE_LOG(LogTemp, Log, TEXT("VEnemyDeathSystem: %s death type = %d."), *Enemy->GetName(), (int32)DeathType);

    // Trigger the Blueprint VFX event.
    OnDeathEffectTriggered(Enemy, DeathType);

    // Also notify via VBlueprintEventLibrary so GameEventDispatcher listeners hear it.
    if (WorldContext.IsValid())
    {
        UVBlueprintEventLibrary::TriggerDeathEffect(WorldContext.Get(), DeathType, Enemy);
    }

    // Archon-specific teardown.
    if (DeathType == EVEnemyDeathType::ArchonDestruction)
    {
        HandleArchonDeath(Enemy);
    }
}

EVEnemyDeathType UVEnemyDeathSystem::ResolveDeathType(AVEnemyCharacter* Enemy) const
{
    if (!Enemy || !Enemy->EnemyData) return EVEnemyDeathType::StandardPhysical;

    // DataAsset-specified death type takes precedence.
    if (Enemy->EnemyData->DeathType != EVEnemyDeathType::StandardPhysical)
    {
        return Enemy->EnemyData->DeathType;
    }

    // Auto-detect Archon bosses by cast.
    if (Cast<AVBossCharacter>(Enemy))
    {
        // All boss characters that are Archons use ArchonDestruction.
        // Non-Archon bosses keep their DataAsset-specified type.
        if (IsArchonEnemy(Enemy))
        {
            return EVEnemyDeathType::ArchonDestruction;
        }
    }

    // Auto-detect Riftborn.
    if (Enemy->EnemyData->bIsRiftborn)
    {
        return EVEnemyDeathType::RiftbornDissolve;
    }

    return EVEnemyDeathType::StandardPhysical;
}

bool UVEnemyDeathSystem::IsArchonEnemy(AVEnemyCharacter* Enemy)
{
    if (!Enemy || !Enemy->EnemyData) return false;
    // Archons are identified by their EnemyID prefix "archon_".
    return Enemy->EnemyData->EnemyID.ToString().StartsWith(TEXT("archon_"));
}

void UVEnemyDeathSystem::HandleArchonDeath(AVEnemyCharacter* Enemy)
{
    if (!WorldContext.IsValid()) return;

    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext.Get(), EGetWorldErrorMode::LogAndReturnNull);
    if (!World) return;

    UGameInstance* GI = World->GetGameInstance();
    if (!GI) return;

    // Unseal the boss arena.
    UVBossArenaSystem* ArenaSystem = GI->GetSubsystem<UVBossArenaSystem>();
    if (ArenaSystem)
    {
        ArenaSystem->UnsealArena();
        UE_LOG(LogTemp, Log, TEXT("VEnemyDeathSystem: Arena unsealed after Archon death."));
    }

    // Set the defeat flag in DecisionFlags via VQuestManager — Blueprint handles the cutscene.
    // The cutscene trigger is a BlueprintImplementableEvent on the battle manager.
    // VEnemyDeathSystem fires OnDeathEffectTriggered; battle manager Blueprint detects
    // DeathType == ArchonDestruction and triggers the VCinematicManager cutscene.
}

void UVEnemyDeathSystem::Shutdown()
{
    WorldContext.Reset();
}
```
- **MIRROR**: UOBJECT_PER_ENCOUNTER_PATTERN
- **IMPORTS**: VEnemyCharacter.h, VEnemyData.h, VBossCharacter.h, VBossArenaSystem.h, VBlueprintEventLibrary.h
- **GOTCHA**: `TriggerDeathEffect` must be added to `VBlueprintEventLibrary` (Task 11); don't call it here until that task is done
- **VALIDATE**: Archon death triggers arena unseal; Riftborn gets RiftbornDissolve; standard enemy gets StandardPhysical

---

### Task 10: VCombatLogWidget.h / .cpp
- **ACTION**: CREATE two files — scrollable ring-buffer display widget
- **IMPLEMENT**:

**VCombatLogWidget.h:**
```cpp
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/VCombatTextLog.h"
#include "VCombatLogWidget.generated.h"

/**
 * UVCombatLogWidget
 * Abstract UUserWidget — scrollable ring-buffer combat event log.
 * Toggle with L1/LB or H key (wired in Blueprint input).
 * Shows last CombatLogMaxVisibleEntries (8) entries by default.
 * Stores up to CombatLogMaxStoredEntries (200) in the ring buffer.
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVCombatLogWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // Push a new log entry. Fires OnEntryAdded and trims buffer if needed.
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void AddEntry(const FVLogEntry& Entry);

    // Batch-push multiple entries (e.g. on combat start recap).
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void AddEntries(const TArray<FVLogEntry>& Entries);

    // Toggle visibility — Blueprint wires input to this.
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void ToggleLog();

    // Show/hide explicitly.
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void ShowLog();

    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void HideLog();

    // Scroll controls — Blueprint wires D-pad up/down or mouse scroll.
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void ScrollUp(int32 Lines = 1);

    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void ScrollDown(int32 Lines = 1);

    // Query: get the visible window of entries (newest at index 0).
    UFUNCTION(BlueprintPure, Category="UI|CombatLog")
    TArray<FVLogEntry> GetVisibleEntries() const;

    UFUNCTION(BlueprintPure, Category="UI|CombatLog")
    int32 GetTotalEntryCount() const { return AllEntries.Num(); }

    UFUNCTION(BlueprintPure, Category="UI|CombatLog")
    bool IsLogVisible() const { return bLogVisible; }

    // Clear all entries (e.g. at combat end).
    UFUNCTION(BlueprintCallable, Category="UI|CombatLog")
    void ClearLog();

    // BlueprintImplementableEvents — Blueprint handles all visual work.
    UFUNCTION(BlueprintImplementableEvent, Category="UI|CombatLog")
    void OnEntryAdded(const FVLogEntry& NewEntry, int32 TotalEntries);

    UFUNCTION(BlueprintImplementableEvent, Category="UI|CombatLog")
    void OnLogShown();

    UFUNCTION(BlueprintImplementableEvent, Category="UI|CombatLog")
    void OnLogHidden();

    UFUNCTION(BlueprintImplementableEvent, Category="UI|CombatLog")
    void OnScrollChanged(int32 NewScrollOffset, int32 MaxScroll);

private:
    // Ring buffer of all entries this combat.
    TArray<FVLogEntry> AllEntries;

    // Scroll offset: 0 = show newest entries; increases = scroll back in time.
    int32 ScrollOffset = 0;

    bool bLogVisible = false;

    void TrimBuffer();
};
```

**VCombatLogWidget.cpp:**
```cpp
#include "UI/VCombatLogWidget.h"
#include "VGameConstants.h"

void UVCombatLogWidget::AddEntry(const FVLogEntry& Entry)
{
    AllEntries.Add(Entry);
    TrimBuffer();

    // Auto-scroll to bottom on new entry (unless player has scrolled up).
    if (ScrollOffset == 0)
    {
        OnEntryAdded(Entry, AllEntries.Num());
    }
    else
    {
        // Notify Blueprint that count changed but don't snap scroll.
        OnEntryAdded(Entry, AllEntries.Num());
    }
}

void UVCombatLogWidget::AddEntries(const TArray<FVLogEntry>& Entries)
{
    for (const FVLogEntry& Entry : Entries)
    {
        AllEntries.Add(Entry);
    }
    TrimBuffer();
    if (!Entries.IsEmpty())
    {
        OnEntryAdded(Entries.Last(), AllEntries.Num());
    }
}

void UVCombatLogWidget::ToggleLog()
{
    bLogVisible ? HideLog() : ShowLog();
}

void UVCombatLogWidget::ShowLog()
{
    if (bLogVisible) return;
    bLogVisible = true;
    OnLogShown();
}

void UVCombatLogWidget::HideLog()
{
    if (!bLogVisible) return;
    bLogVisible = false;
    OnLogHidden();
}

void UVCombatLogWidget::ScrollUp(int32 Lines)
{
    int32 MaxScroll = FMath::Max(0, AllEntries.Num() - ValdruunConstants::CombatLogMaxVisibleEntries);
    ScrollOffset = FMath::Clamp(ScrollOffset + Lines, 0, MaxScroll);
    OnScrollChanged(ScrollOffset, MaxScroll);
}

void UVCombatLogWidget::ScrollDown(int32 Lines)
{
    ScrollOffset = FMath::Max(0, ScrollOffset - Lines);
    int32 MaxScroll = FMath::Max(0, AllEntries.Num() - ValdruunConstants::CombatLogMaxVisibleEntries);
    OnScrollChanged(ScrollOffset, MaxScroll);
}

TArray<FVLogEntry> UVCombatLogWidget::GetVisibleEntries() const
{
    TArray<FVLogEntry> Visible;
    int32 Total = AllEntries.Num();
    int32 Start = FMath::Max(0, Total - ValdruunConstants::CombatLogMaxVisibleEntries - ScrollOffset);
    int32 End   = FMath::Max(0, Total - ScrollOffset);

    for (int32 i = Start; i < End; ++i)
    {
        Visible.Add(AllEntries[i]);
    }
    return Visible;
}

void UVCombatLogWidget::ClearLog()
{
    AllEntries.Empty();
    ScrollOffset = 0;
}

void UVCombatLogWidget::TrimBuffer()
{
    while (AllEntries.Num() > ValdruunConstants::CombatLogMaxStoredEntries)
    {
        AllEntries.RemoveAt(0);
        // Adjust scroll offset so the visible window doesn't jump.
        if (ScrollOffset > 0) --ScrollOffset;
    }
}
```
- **MIRROR**: Existing Abstract UUserWidget pattern (VBanterWidget, VAOEPreviewWidget)
- **IMPORTS**: VCombatTextLog.h, VGameConstants.h
- **GOTCHA**: Widget is `UCLASS(Abstract)` — Blueprint must create `BP_VCombatLogWidget` as the concrete child
- **VALIDATE**: GetVisibleEntries() returns at most `CombatLogMaxVisibleEntries` entries; TrimBuffer never exceeds `CombatLogMaxStoredEntries`

---

### Task 11: VBlueprintEventLibrary — Add TriggerDeathEffect
- **ACTION**: Add one static function to existing `VBlueprintEventLibrary.h/.cpp`
- **IMPLEMENT**:

In `VBlueprintEventLibrary.h`, add to the Phase 82 section (Group 3 World):
```cpp
// Phase 82 — enemy death effect notification
UFUNCTION(BlueprintCallable, Category="Events|Combat",
    meta=(WorldContext="WorldContextObject"))
static void TriggerDeathEffect(UObject* WorldContextObject,
                                EVEnemyDeathType DeathType,
                                AVEnemyCharacter* Enemy);
```

In `VBlueprintEventLibrary.cpp`:
```cpp
void UVBlueprintEventLibrary::TriggerDeathEffect(UObject* WorldContextObject,
                                                   EVEnemyDeathType DeathType,
                                                   AVEnemyCharacter* Enemy)
{
    // Notification only — VEnemyDeathSystem already called OnDeathEffectTriggered BIE.
    // This notifies VGameEventDispatcher listeners (achievements, codex unlocks, etc.)
    UVGameEventDispatcher* Dispatcher = UVGameEventDispatcher::Get(WorldContextObject);
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning, TEXT("VBlueprintEventLibrary::TriggerDeathEffect — no dispatcher found."));
        return;
    }
    // Dispatcher broadcasts CharacterDied (enemy); death type is available via the enemy actor.
    FName EnemyID = Enemy ? (Enemy->EnemyData ? Enemy->EnemyData->EnemyID : FName(*Enemy->GetName())) : NAME_None;
    Dispatcher->OnCharacterDied.Broadcast(EnemyID, false /* bIsPartyMember */);
}
```
- **MIRROR**: Existing VBlueprintEventLibrary static function pattern (Phase 59)
- **IMPORTS**: `#include "AI/VEnemyCharacter.h"` — add to VBlueprintEventLibrary.cpp includes
- **GOTCHA**: `UVGameEventDispatcher::Get(WorldContextObject)` — verify the static `Get()` helper exists on VGameEventDispatcher; if not, use `GI->GetSubsystem<UVGameEventDispatcher>()` instead
- **VALIDATE**: TriggerDeathEffect compiles; calling it from Blueprint fires OnCharacterDied on the dispatcher

---

## Testing Strategy

### Unit Tests

| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| DownedStateSystem WovenPath auto-revive | Protagonist at 0 HP, WovenPath difficulty | Revived state, HP = MaxHP×0.20 | No |
| DownedStateSystem second death | Protagonist at 0 HP, already used auto-revive | Dead state | Yes |
| DownedStateSystem non-WovenPath | Protagonist at 0 HP, Nullborn difficulty | Dead state immediately | Yes |
| DownedStateSystem party wipe | All 3 companions Downed | IsWholePartyDowned() = true | No |
| EnemyFleeSystem tier gate | C-tier enemy | FleeBlocked | No |
| EnemyFleeSystem VeilboundCultist | VeilboundCultist at 5% HP | FleeBlocked | Yes |
| EnemyFleeSystem no retry | F-tier fails first attempt | FleeFailed, no second roll | Yes |
| BossArenaSystem seal/unseal | SealArena then UnsealArena | IsAnySealActive() false after unseal | No |
| CombatTextLog ring buffer | Add 201 entries | Buffer trimmed to 200; oldest removed | Yes |
| CombatLogWidget scroll | 20 entries, scroll up 5 | GetVisibleEntries shows entries 7-14 | No |
| EnemyDeathSystem Archon | ArchonDestruction type | HandleArchonDeath called, arena unsealed | Yes |

### Edge Cases Checklist
- [ ] All 3 party members downed simultaneously (not sequentially) — Game Over
- [ ] Protagonist downed on WovenPath, then companions also downed — Game Over (whole party)
- [ ] F-tier enemy at exactly the flee threshold (25.0%) — should check, not flee-blocked
- [ ] Flee attempt when enemy has negative SPD modifier — clamp to 5% minimum
- [ ] VoidCrack hazard + Null element attack — does not double-apply Null damage
- [ ] Boss arena unseal when waystone subsystem is null — graceful log + no crash
- [ ] Combat log with 0 entries + scroll down — no negative scroll offset
- [ ] ResetDownedAtBattleEnd when a party member's TObjectPtr is expired — safe null check

---

## Validation Commands

### Static Analysis
```bash
# Run from project root — UBT type checking
cd Valdruun && Engine/Build/BatchFiles/Build.sh VGameEditor Linux Development -Project="Valdruun.uproject" -WaitMutex -FromMsBuild
```
EXPECT: Zero compile errors in all 7 new files and 3 modified files

### Unit Tests
```bash
# UE5 automated testing (run from editor or CLI)
# No automated test files in this project — manual testing via PIE
```
EXPECT: Manual play-in-editor verification of each edge case above

### Full Test Suite
```bash
# Build only (no automated tests exist in project)
make VGameEditor
```
EXPECT: No regressions in existing combat files

### Manual Validation
- [ ] Create a BP_VDownedStateSystem Blueprint child; attach to battle manager; companion goes Downed at 0 HP and is removed from turn queue
- [ ] Verify protagonist auto-revives once on WovenPath; second death triggers Game Over screen
- [ ] Spawn an F-tier enemy at 20% HP; verify CheckFleeAtTurnStart returns FleeSuccess or FleeFailed (never FleeBlocked)
- [ ] Verify VeilboundCultist always returns FleeBlocked
- [ ] Call SealArena; verify zone transition and fast travel blocked in Blueprint gate; call UnsealArena, verify both re-enabled
- [ ] Toggle combat log with ToggleLog(); verify entries accumulate and visible window is exactly 8
- [ ] Spawn a boss with archon_ EnemyID; call PlayDeathEffect; verify UnsealArena fires
- [ ] Enter a LeyWeb hazard tile; verify 30% Stun chance fires

---

## Acceptance Criteria
- [ ] All 7 files created with no compile errors
- [ ] VTypes.h has Phase 82 tagged block with 4 new enums
- [ ] VGameConstants.h has Phase 82 constants block
- [ ] VEnemyData.h has `DeathType` UPROPERTY with default StandardPhysical
- [ ] VBlueprintEventLibrary has `TriggerDeathEffect` static function
- [ ] Downed state correctly routes protagonist vs companion at 0 HP
- [ ] Flee system blocks all tiers above D and the VeilboundCultist
- [ ] Boss arena system unseals on Archon death
- [ ] Combat log ring buffer never exceeds 200 entries
- [ ] All new files follow V-prefix naming and VEscapeSystem structural pattern

## Completion Checklist
- [ ] All UCLASS/USTRUCT have GENERATED_BODY()
- [ ] All UPROPERTY fields have appropriate specifiers (BlueprintReadOnly minimum)
- [ ] All UFUNCTION on Blueprint-exposed types have BlueprintCallable or BlueprintPure
- [ ] No magic numbers — all values reference ValdruunConstants namespace
- [ ] No silent failures — every null guard logs UE_LOG(Warning) before returning
- [ ] VBossArenaSystem is a UGameInstanceSubsystem, NOT a UObject
- [ ] VCombatLogWidget has UCLASS(Abstract)
- [ ] VDownedStateSystem calls RemoveFromTurnQueue via CombatComponent, not directly

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| TMap<TObjectPtr<...>, EVCharacterCombatState> hash issue | Medium | Medium | Fall back to raw pointer TMap if compiler rejects TObjectPtr as key |
| VStatusEffectManager access method differs from assumed FindComponentByClass | Medium | Low | Read VBaseCharacter.h before implementing Task 6; adjust to actual API |
| VEnemyData::EnemyID field name incorrect | Low | Low | Grep VEnemyData.h for the correct FName identity field |
| VBlueprintEventLibrary::Get() static helper may not exist | Medium | Low | Use GI->GetSubsystem<UVGameEventDispatcher>() fallback |
| UVWaystoneSubsystem::SetFastTravelLocked signature mismatch | Low | Low | Read VWaystoneSubsystem.h before Task 7 (first 60 lines already confirmed) |

## Notes
- **VHazardVolume actor**: The spec mentions a `VHazardVolume` actor that Blueprint calls `HandleCharacterEntered/Exited`. This is a pure-Blueprint actor (Box Collision + overlap events calling `UVEnvironmentalHazardSystem` methods). No C++ class needed.
- **VBossArenaSystem zone transition blocking**: Blocking zone transitions is done in Blueprint by checking `IsAnySealActive()` before calling `VZoneManager::TransitionToZone()`. C++ does not intercept this directly.
- **Archon EnemyID convention**: `IsArchonEnemy()` checks for `"archon_"` prefix. All 7 Archon DataAssets must follow this naming convention (`enemy_archon_1_glacian`, `enemy_archon_2_embral`, etc.).
- **VoidCrack Null element**: The Null element application to the character's next attack is a Blueprint-side buff flag; `ApplyVoidCrackEntry()` signals intent via the log entry — Blueprint intercepts the next attack calculation.
- **Combat log ZOrder**: 32 — sits just above hotbar (30), below quest tracker (35). This differs from the note in the spec which does not assign a ZOrder; 32 was chosen to keep it in the lower HUD layer.
