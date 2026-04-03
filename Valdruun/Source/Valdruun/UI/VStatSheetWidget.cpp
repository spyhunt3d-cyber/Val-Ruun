#include "VStatSheetWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Characters/VHalfRaceComponent.h"
#include "../Classes/VClassBase.h"
#include "../VGameConstants.h"

// Static array of all 7 stat IDs in display order for VStatSheetWidget.
// HP and MP first (survival stats), then combat stats.
static const EVCharacterStatID StatDisplayOrder[] =
{
    EVCharacterStatID::HP,
    EVCharacterStatID::MP,
    EVCharacterStatID::ATK,
    EVCharacterStatID::DEF,
    EVCharacterStatID::SPD,
    EVCharacterStatID::MAG,
    EVCharacterStatID::RES
};
static constexpr int32 StatDisplayCount = 7;

void UVStatSheetWidget::PopulateForCharacter(AVBaseCharacter* Character, UVClassBase* InClassBase)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VStatSheetWidget::PopulateForCharacter: Character is null. No-op."));
        return;
    }

    CachedCharacter = Character;
    CachedClassBase = InClassBase;

    RefreshStats();  // Does the actual data build and Blueprint event fire.

    // Racial passive section  -  only valid for characters with VHalfRaceComponent.
    UVHalfRaceComponent* RaceComp = Character->FindComponentByClass<UVHalfRaceComponent>();
    if (RaceComp && RaceComp->IsInitialized())
    {
        OnRacialPassiveDataReady(
            RaceComp->GetPrimaryRace(),
            RaceComp->GetSecondaryRace(),
            RaceComp->IsSecondaryPassiveActive(),
            true);
    }
    else
    {
        // No racial component (e.g. a companion)  -  hide the racial passive section.
        OnRacialPassiveDataReady(
            EVRaceType::Rimvael,   // Default values, ignored since bHasHalfRaceComp = false
            EVHalfRaceType::Frostkin,
            false,
            false);
    }
}

void UVStatSheetWidget::RefreshStats()
{
    AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VStatSheetWidget::RefreshStats: CachedCharacter is null. "
                 "Call PopulateForCharacter first."));
        return;
    }

    // Build all 7 stat rows in the fixed display order.
    TArray<FVStatRowData> StatRows;
    StatRows.Reserve(StatDisplayCount);

    for (int32 i = 0; i < StatDisplayCount; ++i)
    {
        StatRows.Add(BuildStatRow(Character, StatDisplayOrder[i], CachedClassBase));
    }

    // Fire Blueprint hook  -  Blueprint creates one row widget per entry.
    OnStatRowsReady(StatRows);
}

void UVStatSheetWidget::HandleStatRowTapped(EVCharacterStatID StatID)
{
    if (StatID == ExpandedStatID)
    {
        // Same stat tapped again  -  collapse the breakdown panel.
        ExpandedStatID = EVCharacterStatID::None;
        OnBreakdownDismissed();
    }
    else
    {
        // Different stat  -  expand the breakdown for it.
        ExpandedStatID = StatID;
        OnBreakdownRequested(StatID);
    }
}

EVCharacterStatID UVStatSheetWidget::GetExpandedStat() const
{
    return ExpandedStatID;
}

// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVStatRowData UVStatSheetWidget::BuildStatRow(AVBaseCharacter* Character,
                                               EVCharacterStatID StatID,
                                               UVClassBase* ClassBase)
{
    FVStatRowData Row;
    Row.StatID = StatID;
    Row.GrowthGrade = GetGrowthGradeForStat(StatID, ClassBase);

    // Static display names  -  match VStatBreakdownWidget::GetStatDisplayName.
    static const EVCharacterStatID IDs[] = {
        EVCharacterStatID::HP,  EVCharacterStatID::MP,
        EVCharacterStatID::ATK, EVCharacterStatID::DEF,
        EVCharacterStatID::SPD, EVCharacterStatID::MAG, EVCharacterStatID::RES
    };
    static const TCHAR* Names[] = { TEXT("HP"), TEXT("MP"),
                                     TEXT("ATK"), TEXT("DEF"),
                                     TEXT("SPD"), TEXT("MAG"), TEXT("RES") };
    for (int32 i = 0; i < UE_ARRAY_COUNT(IDs); ++i)
    {
        if (IDs[i] == StatID) { Row.StatName = FText::FromString(Names[i]); break; }
    }

    // Use the fully-modified value (buffs, equipment, difficulty) as the display number.
    const FVCharacterStats Modified = Character->GetStatWithModifiers();
    switch (StatID)
    {
    case EVCharacterStatID::HP:  Row.FinalValue = Modified.MaxHP;  break;
    case EVCharacterStatID::MP:  Row.FinalValue = Modified.MaxMP;  break;
    case EVCharacterStatID::ATK: Row.FinalValue = Modified.ATK;    break;
    case EVCharacterStatID::DEF: Row.FinalValue = Modified.DEF;    break;
    case EVCharacterStatID::SPD: Row.FinalValue = Modified.SPD;    break;
    case EVCharacterStatID::MAG: Row.FinalValue = Modified.MAG;    break;
    case EVCharacterStatID::RES: Row.FinalValue = Modified.RES;    break;
    default:                     Row.FinalValue = 0.0f;            break;
    }

    // Normalized bar fill: FinalValue / S-tier ceiling at Lv30.
    // Clamped to [0, 1] so over-cap values (e.g. from equipment) fill the bar fully.
    const float Ceiling = GetSGradeCeilingAtCap(StatID);
    Row.BarFillNormalized = (Ceiling > 0.0f)
        ? FMath::Clamp(Row.FinalValue / Ceiling, 0.0f, 1.0f)
        : 0.0f;

    return Row;
}

float UVStatSheetWidget::GetSGradeCeilingAtCap(EVCharacterStatID StatID)
{
    // S-tier ceiling = base starting value + (S-grade per-level growth × standard cap).
    // Base values match the defaults in FVCharacterStats (10.0 for combat stats, 100 HP, 50 MP).
    const int32 LevelCap = ValdruunConstants::LevelCapStandard;

    switch (StatID)
    {
    case EVCharacterStatID::HP:
        // Starting MaxHP = 100.0, S-grade HP growth per level = StatGrowth_HP_S (40)
        return 100.0f + ValdruunConstants::StatGrowth_HP_S * static_cast<float>(LevelCap);
    case EVCharacterStatID::MP:
        // Starting MaxMP = 50.0, S-grade MP growth per level = StatGrowth_MP_S (20)
        return 50.0f + ValdruunConstants::StatGrowth_MP_S * static_cast<float>(LevelCap);
    default:
        // Combat stats (ATK/DEF/SPD/MAG/RES): starting value 10.0, S = 8 per level.
        return 10.0f + ValdruunConstants::StatGrowth_Combat_S * static_cast<float>(LevelCap);
    }
}

EVStatGrowthGrade UVStatSheetWidget::GetGrowthGradeForStat(EVCharacterStatID StatID,
                                                             UVClassBase* ClassBase)
{
    if (!ClassBase)
    {
        // No class data  -  show B (average) as a safe fallback.
        return EVStatGrowthGrade::B;
    }

    const FVStatGrowthProfile& Profile = ClassBase->StatGrowthProfile;
    switch (StatID)
    {
    case EVCharacterStatID::HP:  return Profile.HP;
    case EVCharacterStatID::MP:  return Profile.MP;
    case EVCharacterStatID::ATK: return Profile.ATK;
    case EVCharacterStatID::DEF: return Profile.DEF;
    case EVCharacterStatID::SPD: return Profile.SPD;
    case EVCharacterStatID::MAG: return Profile.MAG;
    case EVCharacterStatID::RES: return Profile.RES;
    default:                     return EVStatGrowthGrade::B;
    }
}
