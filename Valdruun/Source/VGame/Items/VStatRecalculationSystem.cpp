#include "Items/VStatRecalculationSystem.h"

// The character we're recalculating. We read BaseStats directly (not GetStatWithModifiers)
// because GetStatWithModifiers already does the modifier pass inline — we start from raw.
#include "Characters/VBaseCharacter.h"

// Stage 2: Equipment bonuses.
#include "Items/VEquipmentComponent.h"
#include "Items/VEquipmentSlot.h"

// Stage 3: Buff/debuff modifiers.
#include "Combat/VBuffStackManager.h"
#include "Combat/VBuffData.h"   // EVStatType

// Stage 4: Racial modifiers — only present on VProtagonist.
// We use FindComponentByClass to avoid a hard dependency on VProtagonist here.
#include "Characters/VHalfRaceComponent.h"

// Stage 5: Difficulty HP scaling.
#include "World/VDifficultySubsystem.h"

// Game constants: difficulty HP multipliers.
#include "VGameConstants.h"

// UE5 logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogStatRecalc, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// PRIMARY ENTRY POINT
// ─────────────────────────────────────────────────────────────────────────────

FVCharacterStats UVStatRecalculationSystem::RecalculateAll(AVBaseCharacter* Character)
{
    // Guard: null character means something upstream broke — don't crash, log.
    if (!Character)
    {
        UE_LOG(LogStatRecalc, Error,
            TEXT("UVStatRecalculationSystem::RecalculateAll: Character is null. "
                 "Returning empty FVCharacterStats."));
        return FVCharacterStats{};
    }

    // ── Stage 1: Start from base stats ────────────────────────────────────
    FVCharacterStats WorkingStats = Stage_GetBaseStats(Character);

    // ── Stage 2: Equipment bonuses (weapon ATK only in Phase 58) ──────────
    Stage_ApplyEquipmentBonuses(Character, WorkingStats);

    // ── Stage 3: Buff/debuff multipliers and flat bonuses ─────────────────
    Stage_ApplyBuffModifiers(Character, WorkingStats);

    // ── Stage 4: Half-race racial passives (protagonist only) ─────────────
    Stage_ApplyRacialModifiers(Character, WorkingStats);

    // ── Stage 5: Difficulty HP scaling (MaxHP only) ───────────────────────
    Stage_ApplyDifficultyHP(Character, WorkingStats);

    UE_LOG(LogStatRecalc, Verbose,
        TEXT("UVStatRecalculationSystem: Recalculated '%s' — "
             "ATK=%.1f DEF=%.1f SPD=%.1f MAG=%.1f RES=%.1f MaxHP=%.1f"),
        *Character->GetName(),
        WorkingStats.ATK, WorkingStats.DEF, WorkingStats.SPD,
        WorkingStats.MAG, WorkingStats.RES, WorkingStats.MaxHP);

    // Notify listeners (VEquipmentWidget, stat sheet, etc.) that stats changed.
    OnStatsRecalculated.Broadcast(Character, WorkingStats);

    return WorkingStats;
}

FVCharacterStats UVStatRecalculationSystem::RecalculateAfterEquipChange(
    AVBaseCharacter* Character)
{
    // Equipment change is a full recalculation — all modifier layers may interact.
    // This alias exists purely to make call sites more readable.
    return RecalculateAll(Character);
}

void UVStatRecalculationSystem::RecalculateDifficulty(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogStatRecalc, Warning,
            TEXT("UVStatRecalculationSystem::RecalculateDifficulty: Character is null."));
        return;
    }

    // Get the current live stats as a starting point.
    // We apply difficulty on top of whatever the character currently has.
    // Note: this is the only stage that reads the current MaxHP directly rather than
    // rebuilding from scratch. For a full rebuild, use RecalculateAll().
    FVCharacterStats WorkingStats = Character->BaseStats;

    // Apply only the difficulty HP scale.
    Stage_ApplyDifficultyHP(Character, WorkingStats);

    UE_LOG(LogStatRecalc, Log,
        TEXT("UVStatRecalculationSystem::RecalculateDifficulty: "
             "MaxHP for '%s' updated to %.1f."),
        *Character->GetName(), WorkingStats.MaxHP);

    OnStatsRecalculated.Broadcast(Character, WorkingStats);
}


// ─────────────────────────────────────────────────────────────────────────────
// PIPELINE STAGES
// ─────────────────────────────────────────────────────────────────────────────

FVCharacterStats UVStatRecalculationSystem::Stage_GetBaseStats(
    AVBaseCharacter* Character) const
{
    // Return a copy of BaseStats — the raw, unmodified numbers.
    // Progression (LevelUp / VExperienceManager) is responsible for keeping
    // BaseStats up-to-date as the character levels. We don't recompute growth
    // curves here — we trust that BaseStats already reflects the current level.
    return Character->BaseStats;
}

void UVStatRecalculationSystem::Stage_ApplyEquipmentBonuses(
    AVBaseCharacter* Character,
    FVCharacterStats& InOutStats) const
{
    // Find VEquipmentComponent on this character.
    UVEquipmentComponent* EquipComp =
        Character->FindComponentByClass<UVEquipmentComponent>();

    if (!EquipComp)
    {
        // No equipment component = no equipment bonuses. This is valid for
        // enemies and characters that haven't had the component added yet.
        return;
    }

    // Get the aggregate bonuses from all four equipment slots.
    const FVEquipmentStatBonuses Bonuses = EquipComp->GetAggregateStatBonuses();

    // Apply each bonus as a flat addition.
    InOutStats.ATK    += Bonuses.ATKBonus;
    InOutStats.DEF    += Bonuses.DEFBonus;   // 0.0 in Phase 58 — future VArmorData
    InOutStats.MAG    += Bonuses.MAGBonus;   // 0.0 in Phase 58
    InOutStats.RES    += Bonuses.RESBonus;   // 0.0 in Phase 58
    InOutStats.SPD    += Bonuses.SPDBonus;   // 0.0 in Phase 58
    InOutStats.MaxHP  += Bonuses.MaxHPBonus; // 0.0 in Phase 58

    // CurrentHP is not scaled by equipment — only MaxHP changes.
    // Clamp CurrentHP to the new MaxHP in case MaxHP was reduced
    // (e.g. a MaxHP accessory was unequipped).
    InOutStats.CurrentHP = FMath::Min(InOutStats.CurrentHP, InOutStats.MaxHP);
}

void UVStatRecalculationSystem::Stage_ApplyBuffModifiers(
    AVBaseCharacter* Character,
    FVCharacterStats& InOutStats) const
{
    UVBuffStackManager* BuffManager =
        Character->FindComponentByClass<UVBuffStackManager>();

    if (!BuffManager)
    {
        // No buff manager means no active buffs/debuffs — skip this stage.
        return;
    }

    // Apply each stat in the order: multiplicative modifier first, then flat bonus.
    // This matches the formula documented in VBuffStackManager.h:
    //   EffectiveStat = BaseStat * (1.0 + GetTotalStatModifier(Stat)) + GetTotalFlatBonus(Stat)

    // ATK
    InOutStats.ATK *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::ATK));
    InOutStats.ATK += BuffManager->GetTotalFlatBonus(EVStatType::ATK);
    InOutStats.ATK  = FMath::Max(0.0f, InOutStats.ATK); // never negative

    // DEF
    InOutStats.DEF *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::DEF));
    InOutStats.DEF += BuffManager->GetTotalFlatBonus(EVStatType::DEF);
    InOutStats.DEF  = FMath::Max(0.0f, InOutStats.DEF);

    // SPD
    InOutStats.SPD *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::SPD));
    InOutStats.SPD += BuffManager->GetTotalFlatBonus(EVStatType::SPD);
    InOutStats.SPD  = FMath::Max(0.0f, InOutStats.SPD);

    // MAG
    InOutStats.MAG *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::MAG));
    InOutStats.MAG += BuffManager->GetTotalFlatBonus(EVStatType::MAG);
    InOutStats.MAG  = FMath::Max(0.0f, InOutStats.MAG);

    // RES
    InOutStats.RES *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::RES));
    InOutStats.RES += BuffManager->GetTotalFlatBonus(EVStatType::RES);
    InOutStats.RES  = FMath::Max(0.0f, InOutStats.RES);

    // HP buffs (rare — from accessories or special skills).
    InOutStats.MaxHP *= (1.0f + BuffManager->GetTotalStatModifier(EVStatType::HP));
    InOutStats.MaxHP += BuffManager->GetTotalFlatBonus(EVStatType::HP);
    InOutStats.MaxHP  = FMath::Max(1.0f, InOutStats.MaxHP); // MaxHP must be >= 1

    // CurrentHP is clamped but not scaled — buffs don't heal.
    InOutStats.CurrentHP = FMath::Min(InOutStats.CurrentHP, InOutStats.MaxHP);
}

void UVStatRecalculationSystem::Stage_ApplyRacialModifiers(
    AVBaseCharacter* Character,
    FVCharacterStats& InOutStats) const
{
    // VHalfRaceComponent only exists on VProtagonist.
    // FindComponentByClass returns null for companions and enemies — no-op.
    UVHalfRaceComponent* RaceComp =
        Character->FindComponentByClass<UVHalfRaceComponent>();

    if (!RaceComp)
    {
        return;
    }

    // ApplyRacialModifiers modifies the stats struct in-place.
    // It reads the primary race passive (always active after Initialize())
    // and the secondary passive (active only after ActivateSecondaryPassive() at Lv15).
    RaceComp->ApplyRacialModifiers(InOutStats);
}

void UVStatRecalculationSystem::Stage_ApplyDifficultyHP(
    AVBaseCharacter* Character,
    FVCharacterStats& InOutStats) const
{
    // Find VDifficultySubsystem through the game instance.
    UGameInstance* GI = Character->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogStatRecalc, Warning,
            TEXT("UVStatRecalculationSystem::Stage_ApplyDifficultyHP: "
                 "No GameInstance on '%s'. Difficulty HP scaling skipped."),
            *Character->GetName());
        return;
    }

    UVDifficultySubsystem* DifficultySystem =
        GI->GetSubsystem<UVDifficultySubsystem>();

    if (!DifficultySystem)
    {
        UE_LOG(LogStatRecalc, Warning,
            TEXT("UVStatRecalculationSystem::Stage_ApplyDifficultyHP: "
                 "VDifficultySubsystem not found. Difficulty HP scaling skipped."));
        return;
    }

    // GetPartyHPMultiplier() returns:
    //   WovenPath (Easy)  → EasyPartyHPMultiplier   (1.30)
    //   Unveiled (Normal) → NormalPartyHPMultiplier  (1.00)
    //   Nullborn (Hard)   → HardPartyHPMultiplier    (0.80)
    // Scale MaxHP only. ATK/DEF/SPD/MAG/RES difficulty scaling is on enemy stats,
    // not on party stats — party HP is the only party-side difficulty knob.
    const float HPMultiplier = DifficultySystem->GetPartyHPMultiplier();
    InOutStats.MaxHP *= HPMultiplier;
    InOutStats.MaxHP  = FMath::Max(1.0f, InOutStats.MaxHP); // never below 1

    // Clamp CurrentHP to the new MaxHP to prevent impossible HP values.
    InOutStats.CurrentHP = FMath::Min(InOutStats.CurrentHP, InOutStats.MaxHP);
}
