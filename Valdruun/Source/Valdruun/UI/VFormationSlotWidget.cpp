#include "VFormationSlotWidget.h"

#include "VGameConstants.h"


// =============================================================================
// SLOT IDENTITY
// =============================================================================

void UVFormationSlotWidget::InitializeSlot(EVBattleRow InRow, int32 InColumn)
{
    // Guard against double-initialization  -  each slot should be set up exactly once
    // during VFormationWidget::OnFormationScreenOpened.
    if (bInitialized)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationSlotWidget::InitializeSlot  -  already initialized "
                    "(Row=%d, Col=%d). Ignoring duplicate call."),
               static_cast<int32>(InRow), InColumn);
        return;
    }

    SlotRow    = InRow;
    SlotColumn = InColumn;
    bInitialized = true;

    // Fire the Blueprint event so it can label the row header and clear any
    // placeholder content. Slot starts empty  -  no occupant yet.
    OnSlotDataReady(
        /*bIsOccupied*/        false,
        /*CharacterID*/        NAME_None,
        /*DisplayName*/        FText::GetEmpty(),
        /*Portrait*/           nullptr,
        /*bShowRecommendedBadge*/ false);
}


// =============================================================================
// OCCUPANT MANAGEMENT
// =============================================================================

void UVFormationSlotWidget::SetOccupant(const FVFormationEntry& Entry)
{
    // Store the occupant data so queries like GetOccupantID() stay accurate.
    CurrentOccupant = Entry;
    bIsOccupied     = true;

    // VFormationWidget computes whether this character is in their recommended
    // row and passes the result here, so the slot doesn't need to know the logic.
    // Blueprint uses bShowRecommendedBadge to show or hide the badge.
    const bool bRecommendedBadge = (Entry.AssignedRow ==
        UVFormationSlotWidget::GetRecommendedRowForClass(Entry.CharacterClass));

    // Notify Blueprint: portrait, name label, and badge visibility.
    OnSlotDataReady(
        /*bIsOccupied*/           true,
        /*CharacterID*/           Entry.CharacterID,
        /*DisplayName*/           Entry.DisplayName,
        /*Portrait*/              Entry.PortraitTexture.Get(),
        /*bShowRecommendedBadge*/ bRecommendedBadge);
}

void UVFormationSlotWidget::ClearOccupant()
{
    // Reset to the empty state  -  default-constructing the entry clears all fields.
    CurrentOccupant = FVFormationEntry{};
    bIsOccupied     = false;

    // Blueprint hides the portrait card and shows the empty placeholder instead.
    OnSlotDataReady(
        /*bIsOccupied*/        false,
        /*CharacterID*/        NAME_None,
        /*DisplayName*/        FText::GetEmpty(),
        /*Portrait*/           nullptr,
        /*bShowRecommendedBadge*/ false);
}

FName UVFormationSlotWidget::GetOccupantID() const
{
    // Return the character's ID if occupied; NAME_None signals an empty slot
    // to VFormationWidget's swap logic.
    return bIsOccupied ? CurrentOccupant.CharacterID : NAME_None;
}


// =============================================================================
// VISUAL STATE
// =============================================================================

void UVFormationSlotWidget::SetSelected(bool bSelected)
{
    // No-op guard prevents redundant Blueprint animation calls.
    if (bIsSelected == bSelected)
    {
        return;
    }

    bIsSelected = bSelected;

    // Blueprint plays the highlight-in or highlight-out animation.
    OnSelectionChanged(bSelected);
}

void UVFormationSlotWidget::SetDragTarget(bool bTarget)
{
    // No-op guard prevents redundant Blueprint calls during fast drag moves.
    if (bIsDragTarget == bTarget)
    {
        return;
    }

    bIsDragTarget = bTarget;

    // Blueprint shows or hides the drop-target border ring.
    OnDragTargetStateChanged(bTarget);
}


// =============================================================================
// TOOLTIP HELPERS
// =============================================================================

FText UVFormationSlotWidget::GetRowTooltipText(EVBattleRow Row)
{
    // All multiplier values come from VGameConstants  -  no magic numbers here.
    // The format mirrors GDD § 3.3: "Melee X% | Magic Y% | DEF text"
    // These strings are intentionally not localized (they are stat readouts,
    // not narrative text), so FText::FromString is appropriate.

    switch (Row)
    {
        case EVBattleRow::Vanguard:
            // Melee 100%, Magic 80%, standard defense (no bonus).
            return FText::Format(
                NSLOCTEXT("Formation", "TooltipVanguard",
                    "Melee {0}% | Magic {1}% | DEF standard"),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::MeleeDamageVanguard * 100.0f)),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::MagicDamageVanguard * 100.0f)));

        case EVBattleRow::Mid:
            // Melee 60%, Magic 100%, DEF +5%.
            return FText::Format(
                NSLOCTEXT("Formation", "TooltipMid",
                    "Melee {0}% | Magic {1}% | DEF +{2}%"),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::MeleeDamageMid * 100.0f)),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::MagicDamageMidRear * 100.0f)),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::DefenseBonusMid * 100.0f)));

        case EVBattleRow::Rearguard:
            // Melee 30%, Ranged 100%, DEF +10%.
            return FText::Format(
                NSLOCTEXT("Formation", "TooltipRearguard",
                    "Melee {0}% | Ranged {1}% | DEF +{2}%"),
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::MeleeDamageRearguard * 100.0f)),
                FText::AsNumber(100),   // Ranged damage is full (1.0) in Rearguard per GDD § 3.3
                FText::AsNumber(FMath::RoundToInt(ValdruunConstants::DefenseBonusRearguard * 100.0f)));

        default:
            UE_LOG(LogTemp, Warning,
                   TEXT("VFormationSlotWidget::GetRowTooltipText  -  unhandled EVBattleRow %d"),
                   static_cast<int32>(Row));
            return FText::GetEmpty();
    }
}

FText UVFormationSlotWidget::GetRowDisplayName(EVBattleRow Row)
{
    // Short localized names used for row header labels above each grid column
    // (Blueprint populates them from these values so they're consistent everywhere).
    switch (Row)
    {
        case EVBattleRow::Vanguard:
            return NSLOCTEXT("Formation", "RowVanguard",  "Vanguard");
        case EVBattleRow::Mid:
            return NSLOCTEXT("Formation", "RowMid",       "Mid");
        case EVBattleRow::Rearguard:
            return NSLOCTEXT("Formation", "RowRearguard", "Rearguard");
        default:
            return FText::GetEmpty();
    }
}


// =============================================================================
// INTERACTION
// =============================================================================

void UVFormationSlotWidget::NativeOnSlotClicked()
{
    // Broadcast so VFormationWidget can decide what to do (select, swap, or
    // move-to-empty). Passes CharacterID = NAME_None when the slot is empty,
    // so VFormationWidget can handle "click empty slot" as a move destination.
    OnSlotClicked.Broadcast(SlotRow, SlotColumn, GetOccupantID());
}


// =============================================================================
// STATIC  -  CLASS RECOMMENDATION LOOKUP
// =============================================================================

EVBattleRow UVFormationSlotWidget::GetRecommendedRowForClass(EVClassType ClassType)
{
    // Maps each class to its GDD-specified recommended battlefield row.
    // Vanguard: front-line fighters who benefit from full melee multiplier.
    // Mid: hybrid classes who split melee and magic usage.
    // Rearguard: casters and healers who rely on magic/ranged from safety.
    // GDD reference: § 3.3  -  Positioning System, § 4  -  Class Descriptions.

    switch (ClassType)
    {
        // ── VANGUARD  -  Melee-primary classes ──────────────────────────────
        case EVClassType::Gravewarden:
            // Heavy tank; uses Vanguard's full melee multiplier and absorbs hits.
            return EVBattleRow::Vanguard;

        case EVClassType::Ruinedge:
            // Pure melee attacker; loses most of their damage output in other rows.
            return EVBattleRow::Vanguard;

        case EVClassType::Mirrorclad:
            // Reflect mechanic requires taking melee damage at full rate; needs Vanguard.
            return EVBattleRow::Vanguard;

        // ── MID  -  Hybrid classes ───────────────────────────────────────────
        case EVClassType::Nullhunter:
            // Mix of physical attacks and Null element skills; Mid balances both.
            return EVBattleRow::Mid;

        case EVClassType::Voidtracker:
            // Ranged and trap skills work across rows; Mid gives survivability.
            return EVBattleRow::Mid;

        case EVClassType::ResonanceBlade:
            // Melee skills enhanced by Resonance magic; Mid suits the hybrid kit.
            return EVBattleRow::Mid;

        case EVClassType::Stormcaller:
            // Air element spells plus some physical attacks; Mid captures both.
            return EVBattleRow::Mid;

        // ── REARGUARD  -  Magic/healing classes ─────────────────────────────
        case EVClassType::Loomcaster:
            // Pure elemental caster; Rearguard's full magic multiplier and DEF bonus.
            return EVBattleRow::Rearguard;

        case EVClassType::Spiritcaller:
            // Summoner / support caster; fragile and needs Rearguard safety.
            return EVBattleRow::Rearguard;

        case EVClassType::Veilthread:
            // Shadow-weave caster; low HP pool, relies on Rearguard defense bonus.
            return EVBattleRow::Rearguard;

        case EVClassType::BloodriteHealer:
            // Primary healer; must stay safe in Rearguard to support the party.
            return EVBattleRow::Rearguard;

        default:
            UE_LOG(LogTemp, Warning,
                   TEXT("VFormationSlotWidget::GetRecommendedRowForClass  -  "
                        "unhandled EVClassType %d; defaulting to Vanguard."),
                   static_cast<int32>(ClassType));
            return EVBattleRow::Vanguard;
    }
}
