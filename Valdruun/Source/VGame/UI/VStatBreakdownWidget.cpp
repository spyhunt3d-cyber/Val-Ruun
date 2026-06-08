#include "VStatBreakdownWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Classes/VClassBase.h"         // UVClassBase::MasteryPrimaryStat (Phase 98)
#include "../Combat/VStatusEffectManager.h"
#include "../Combat/VBuffStackManager.h"   // Phase 111 — active buff modifier rows
#include "../Combat/VBuffData.h"            // EVStatType
#include "../Characters/VHalfRaceComponent.h"
#include "../Items/VInventoryComponent.h"
#include "../Items/VWeaponData.h"
#include "../Items/VEquipmentComponent.h"  // Phase 110 — armor/accessory/enchantment bonuses
#include "../World/VDifficultySubsystem.h"
#include "../VGameConstants.h"
#include "Kismet/GameplayStatics.h"

void UVStatBreakdownWidget::PopulateForStat(AVBaseCharacter* Character, EVCharacterStatID StatID)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VStatBreakdownWidget::PopulateForStat: Character is null. No-op."));
        return;
    }

    CurrentStatID = StatID;
    bExpanded = true;

    TArray<FVStatBreakdownLine> Lines;

    // ── 1. Base stat value ────────────────────────────────────────────────────
    // The raw stat before any modifiers  -  class growth at current level.
    const FVCharacterStats& Base = Character->BaseStats;
    const float BaseValue = GetBaseStatValue(Base, StatID);
    AppendLine(Lines,
        NSLOCTEXT("VStatBreakdown", "Base", "Base (class growth)"),
        BaseValue);

    // ── 2. Equipment bonus ────────────────────────────────────────────────────
    // Flat bonus from equipped weapons. Expand when armor slots are added.
    const float EquipBonus = GetEquipmentBonus(Character, StatID);
    if (EquipBonus != 0.0f)
    {
        AppendLine(Lines,
            NSLOCTEXT("VStatBreakdown", "Equipment", "Equipment Bonus"),
            EquipBonus);
    }

    // ── 3. Racial modifier ────────────────────────────────────────────────────
    // From UVHalfRaceComponent (protagonist only  -  returns 0 for companions).
    const float RacialBonus = GetRacialBonus(Character, StatID);
    if (RacialBonus != 0.0f)
    {
        AppendLine(Lines,
            NSLOCTEXT("VStatBreakdown", "Racial", "Racial Passive"),
            RacialBonus);
    }

    // ── 4. Class Mastery (+15% primary stat at Level 20) ──────────────────────
    // ClassMasteryStatBonus applies only at Lv20+ and only to the class's
    // primary stat. GetStatWithModifiers() in VBaseCharacter applies this live.
    // We reconstruct the same condition here: find which stat in StatGrowthProfile
    // matches MasteryPrimaryStat grade, then show the bonus only for that stat.
    if (Base.Level >= ValdruunConstants::LandmarkLevel_ClassMastery)
    {
        if (Character->ClassDataAsset)
        {
            // Mirror the Phase 97 mastery logic: find which stat's growth grade
            // matches MasteryPrimaryStat — that stat gets the +15% label.
            const EVStatGrowthGrade MastGrade = Character->ClassDataAsset->MasteryPrimaryStat;
            const FVStatGrowthProfile& GP = Character->ClassDataAsset->StatGrowthProfile;

            bool bIsMasteryStat = false;
            switch (StatID)
            {
            case EVCharacterStatID::ATK: bIsMasteryStat = (GP.ATK == MastGrade); break;
            case EVCharacterStatID::DEF: bIsMasteryStat = (GP.DEF == MastGrade); break;
            case EVCharacterStatID::SPD: bIsMasteryStat = (GP.SPD == MastGrade); break;
            case EVCharacterStatID::MAG: bIsMasteryStat = (GP.MAG == MastGrade); break;
            case EVCharacterStatID::RES: bIsMasteryStat = (GP.RES == MastGrade); break;
            default: break; // HP/MP are handled by Lv30 SetMasteryStatChoice, not here
            }

            if (bIsMasteryStat)
            {
                AppendLine(Lines,
                    NSLOCTEXT("VStatBreakdown", "ClassMastery", "Class Mastery (Lv20+)"),
                    ValdruunConstants::ClassMasteryStatBonus,
                    true); // bMultiplier = true  -  this is a percentage bonus
            }
        }
        else
        {
            // ClassDataAsset not yet assigned in editor — show unconditional bonus
            // row as a fallback so the player still sees something at Lv20+.
            AppendLine(Lines,
                NSLOCTEXT("VStatBreakdown", "ClassMastery", "Class Mastery (Lv20+)"),
                ValdruunConstants::ClassMasteryStatBonus,
                true);
        }
    }

    // ── 5. Full Mastery (Lv30 chosen stat, retroactive S-tier bonus) ─────────
    // The protagonist may have chosen this stat as their Full Mastery stat.
    if (Base.Level >= ValdruunConstants::LandmarkLevel_FullMastery
        && Base.FullMasteryStat == StatID
        && StatID != EVCharacterStatID::None)
    {
        AppendLine(Lines,
            NSLOCTEXT("VStatBreakdown", "FullMastery", "Full Mastery (Lv30 Choice)"),
            ValdruunConstants::StatGrowth_Combat_S, // S-tier retroactive bonus per level
            false);
    }

    // ── 6. Active buff modifier ───────────────────────────────────────────────
    // Show buff contributions from VBuffStackManager so the player can see how
    // their active combat buffs (Frenzy, potion effects, companion auras, etc.)
    // are affecting this stat right now. Only shown when buffs are present.
    // VActiveBuffPanelWidget (Phase 98) shows the buff list itself; we show the
    // numeric delta here so the breakdown adds up to the displayed final value.
    if (UVBuffStackManager* BuffMgr = Character->FindComponentByClass<UVBuffStackManager>())
    {
        if (BuffMgr->ActiveBuffs.Num() > 0)
        {
            // Map EVCharacterStatID → EVStatType for the BuffStackManager API.
            EVStatType TargetStatType = EVStatType::ATK; // safe default; overridden below
            bool bStatMapped = true;
            switch (StatID)
            {
            case EVCharacterStatID::ATK: TargetStatType = EVStatType::ATK; break;
            case EVCharacterStatID::DEF: TargetStatType = EVStatType::DEF; break;
            case EVCharacterStatID::SPD: TargetStatType = EVStatType::SPD; break;
            case EVCharacterStatID::MAG: TargetStatType = EVStatType::MAG; break;
            case EVCharacterStatID::RES: TargetStatType = EVStatType::RES; break;
            case EVCharacterStatID::HP:  TargetStatType = EVStatType::HP;  break;
            case EVCharacterStatID::MP:  TargetStatType = EVStatType::MP;  break;
            default: bStatMapped = false; break;
            }

            if (bStatMapped)
            {
                // Multiplicative modifier (e.g. Frenzy +25% ATK, potions %).
                // GetTotalStatModifier() returns a signed fractional value
                // (e.g. 0.25 = +25%, -0.10 = -10%) summed across all active buffs.
                const float MultMod = BuffMgr->GetTotalStatModifier(TargetStatType);
                if (!FMath::IsNearlyZero(MultMod))
                {
                    AppendLine(Lines,
                        NSLOCTEXT("VStatBreakdown", "BuffMult", "Active Buff (modifier)"),
                        MultMod,
                        true); // bMultiplier — shown as %
                }

                // Flat additive bonus (e.g. a +10 ATK aura from a companion skill).
                // GetTotalFlatBonus() returns a summed flat value across all active buffs.
                const float FlatBonus = BuffMgr->GetTotalFlatBonus(TargetStatType);
                if (!FMath::IsNearlyZero(FlatBonus))
                {
                    AppendLine(Lines,
                        NSLOCTEXT("VStatBreakdown", "BuffFlat", "Active Buff (flat bonus)"),
                        FlatBonus,
                        false); // additive — shown as a raw number
                }
            }
        }
    }

    // ── 7. Active debuff penalties (from VStatusEffectManager) ───────────────
    // Read debuff modifiers that affect this stat  -  only Slow, Brunt, Frenzy,
    // NullriftStack affect stats directly.
    // We reconstruct the penalty delta by comparing Base vs modified values.
    // Simplified implementation: show Nullrift penalty if stacks > 0.
    const UVStatusEffectManager* SEM = Character->StatusEffectManager.Get();
    if (SEM)
    {
        const int32 NullriftStacks = SEM->GetNullriftStacks();
        if (NullriftStacks > 0)
        {
            // Each stack reduces all stats by NullriftStatPenaltyPerStack (20%).
            // Display as a combined penalty multiplier.
            const float TotalPenalty = 1.0f - FMath::Pow(
                1.0f - ValdruunConstants::NullriftStatPenaltyPerStack,
                static_cast<float>(NullriftStacks));
            AppendLine(Lines,
                FText::Format(
                    NSLOCTEXT("VStatBreakdown", "NullriftFmt", "Nullrift Corruption (\u00d7{0} stacks)"),
                    FText::AsNumber(NullriftStacks)),
                -TotalPenalty,
                true); // bMultiplier  -  shown as a reduction %
        }

        // Brunt debuff: -15% DEF.
        if (StatID == EVCharacterStatID::DEF && SEM->HasEffect(EVStatusEffect::Brunt))
        {
            AppendLine(Lines,
                NSLOCTEXT("VStatBreakdown", "Brunt", "Brunt (debuff)"),
                -ValdruunConstants::BruntDefPenalty,
                true);
        }

        // Slow debuff: -50% SPD.
        if (StatID == EVCharacterStatID::SPD && SEM->HasEffect(EVStatusEffect::Slow))
        {
            AppendLine(Lines,
                NSLOCTEXT("VStatBreakdown", "Slow", "Slow (debuff)"),
                -(1.0f - ValdruunConstants::SlowSPDMultiplier),
                true);
        }
    }

    // ── 8. Difficulty modifier (HP/MP only) ───────────────────────────────────
    // Difficulty scaling applies only to party member MaxHP/MaxMP via VDifficultySubsystem.
    // Only show this line for HP and MP stats.
    if (StatID == EVCharacterStatID::HP || StatID == EVCharacterStatID::MP)
    {
        UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
        UVDifficultySubsystem* DiffSub = GI
            ? GI->GetSubsystem<UVDifficultySubsystem>()
            : nullptr;

        if (DiffSub)
        {
            // GetPartyHPMultiplier(): WovenPath=1.30, Unveiled=1.00, Nullborn=0.80.
            // We display the delta (multiplier - 1.0) so +30% shows green, -20% shows red.
            // Show nothing on Normal (0.0 delta) to avoid a meaningless zero row.
            const float Multiplier = DiffSub->GetPartyHPMultiplier();
            const float Delta = Multiplier - 1.0f;
            if (!FMath::IsNearlyZero(Delta))
            {
                AppendLine(Lines,
                    NSLOCTEXT("VStatBreakdown", "Difficulty", "Difficulty Modifier"),
                    Delta,
                    true); // bMultiplier = true — shown as percentage
            }
        }
    }

    // Compute the fully-modified final value to show at the bottom of the panel.
    // GetStatWithModifiers() is the authoritative source  -  we call it once here
    // rather than re-implementing its full stack.
    const FVCharacterStats Modified = Character->GetStatWithModifiers();
    const float FinalValue = GetBaseStatValue(Modified, StatID);

    // Fire Blueprint hook to render the breakdown rows.
    OnBreakdownReady(GetStatDisplayName(StatID), FinalValue, Lines);
}

void UVStatBreakdownWidget::Collapse()
{
    if (!bExpanded)
    {
        return;
    }

    bExpanded = false;
    CurrentStatID = EVCharacterStatID::None;
    OnBreakdownCollapsed();
}

EVCharacterStatID UVStatBreakdownWidget::GetCurrentStat() const
{
    return CurrentStatID;
}

bool UVStatBreakdownWidget::IsExpanded() const
{
    return bExpanded;
}

// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

float UVStatBreakdownWidget::GetBaseStatValue(const FVCharacterStats& Stats,
                                               EVCharacterStatID StatID)
{
    switch (StatID)
    {
    case EVCharacterStatID::HP:  return Stats.MaxHP;
    case EVCharacterStatID::MP:  return Stats.MaxMP;
    case EVCharacterStatID::ATK: return Stats.ATK;
    case EVCharacterStatID::DEF: return Stats.DEF;
    case EVCharacterStatID::SPD: return Stats.SPD;
    case EVCharacterStatID::MAG: return Stats.MAG;
    case EVCharacterStatID::RES: return Stats.RES;
    default:
        UE_LOG(LogTemp, Warning,
            TEXT("VStatBreakdownWidget::GetBaseStatValue: Unknown StatID."));
        return 0.0f;
    }
}

FText UVStatBreakdownWidget::GetStatDisplayName(EVCharacterStatID StatID)
{
    switch (StatID)
    {
    case EVCharacterStatID::HP:  return NSLOCTEXT("VStatBreakdown", "HP",  "HP");
    case EVCharacterStatID::MP:  return NSLOCTEXT("VStatBreakdown", "MP",  "MP");
    case EVCharacterStatID::ATK: return NSLOCTEXT("VStatBreakdown", "ATK", "ATK");
    case EVCharacterStatID::DEF: return NSLOCTEXT("VStatBreakdown", "DEF", "DEF");
    case EVCharacterStatID::SPD: return NSLOCTEXT("VStatBreakdown", "SPD", "SPD");
    case EVCharacterStatID::MAG: return NSLOCTEXT("VStatBreakdown", "MAG", "MAG");
    case EVCharacterStatID::RES: return NSLOCTEXT("VStatBreakdown", "RES", "RES");
    default:                     return NSLOCTEXT("VStatBreakdown", "Unknown", "???");
    }
}

float UVStatBreakdownWidget::GetEquipmentBonus(AVBaseCharacter* Character,
                                                EVCharacterStatID StatID)
{
    if (!Character)
    {
        return 0.0f;
    }

    // Find the VInventoryComponent on the character.
    UVInventoryComponent* Inv = Character->FindComponentByClass<UVInventoryComponent>();
    if (!Inv)
    {
        return 0.0f;  // This character doesn't carry inventory (e.g. enemies).
    }

    float TotalBonus = 0.0f;

    // Check both weapon slots (Slot 0 always exists; Slot 1 unlocks at Lv5).
    for (int32 SlotIndex = 0; SlotIndex < ValdruunConstants::MaxWeaponSlots; ++SlotIndex)
    {
        const UVWeaponData* Weapon = Inv->GetEquippedWeapon(SlotIndex);
        if (!Weapon)
        {
            continue;
        }

        // Weapons contribute ATKBonus to ATK only.
        if (StatID == EVCharacterStatID::ATK)
        {
            TotalBonus += Weapon->ATKBonus;
        }
    }

    // Phase 110: add armor/accessory bonuses via VEquipmentComponent aggregate.
    // GetAggregateStatBonuses() already sums weapon + armor + accessory + enchantments,
    // so we subtract the weapon ATK we already counted above to avoid double-adding.
    if (UVEquipmentComponent* EquipComp = Character->FindComponentByClass<UVEquipmentComponent>())
    {
        const FVEquipmentStatBonuses Bonuses = EquipComp->GetAggregateStatBonuses();

        // Weapon ATK is already in TotalBonus from the loop above — skip it here.
        // All other stats come exclusively from armor/accessories/enchantments.
        switch (StatID)
        {
        case EVCharacterStatID::DEF:   TotalBonus += Bonuses.DEFBonus;   break;
        case EVCharacterStatID::RES:   TotalBonus += Bonuses.RESBonus;   break;
        case EVCharacterStatID::SPD:   TotalBonus += Bonuses.SPDBonus;   break;
        case EVCharacterStatID::MAG:   TotalBonus += Bonuses.MAGBonus;   break;
        case EVCharacterStatID::HP:    TotalBonus += Bonuses.MaxHPBonus; break;
        case EVCharacterStatID::MP:    TotalBonus += Bonuses.MaxMPBonus; break;
        default: break; // ATK already handled by weapon loop; None is a no-op
        }
    }

    return TotalBonus;
}

float UVStatBreakdownWidget::GetRacialBonus(AVBaseCharacter* Character,
                                             EVCharacterStatID StatID)
{
    if (!Character)
    {
        return 0.0f;
    }

    // VHalfRaceComponent only exists on AVProtagonist.
    UVHalfRaceComponent* RaceComp = Character->FindComponentByClass<UVHalfRaceComponent>();
    if (!RaceComp || !RaceComp->IsInitialized())
    {
        return 0.0f;
    }

    // Run the racial modifier pass on a zeroed stats struct and read the delta
    // for the requested stat. This mirrors how GetStatWithModifiers() works.
    FVCharacterStats ZeroStats;  // All stats default to 10.0f  -  we read the delta.
    const float Before = GetBaseStatValue(ZeroStats, StatID);

    RaceComp->ApplyRacialModifiers(ZeroStats);
    const float After = GetBaseStatValue(ZeroStats, StatID);

    return After - Before;
}

void UVStatBreakdownWidget::AppendLine(TArray<FVStatBreakdownLine>& OutLines,
                                       const FText& Label, float Value, bool bMultiplier)
{
    FVStatBreakdownLine Line;
    Line.Label        = Label;
    Line.Value        = Value;
    Line.bIsMultiplier = bMultiplier;

    // Assign the color according to the convention:
    //   White  = base value (bMultiplier=false, Value is base)
    //   Green  = positive additive bonus
    //   Red    = negative value (penalty)
    //   Amber  = multiplier/percentage modifier (positive)
    if (bMultiplier)
    {
        // Multipliers ≥ 0 = beneficial (amber). < 0 = penalty (red).
        Line.RowColor = (Value >= 0.0f)
            ? FLinearColor(1.0f, 0.75f, 0.1f, 1.0f)   // amber
            : FLinearColor(1.0f, 0.3f,  0.2f, 1.0f);  // red
    }
    else if (Value < 0.0f)
    {
        Line.RowColor = FLinearColor(1.0f, 0.3f, 0.2f, 1.0f);   // red
    }
    else if (Value > 0.0f)
    {
        Line.RowColor = FLinearColor(0.4f, 0.9f, 0.5f, 1.0f);   // green
    }
    else
    {
        Line.RowColor = FLinearColor::White;  // base / zero
    }

    OutLines.Add(Line);
}
