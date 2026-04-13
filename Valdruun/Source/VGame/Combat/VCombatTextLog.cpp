#include "Combat/VCombatTextLog.h"
#include "VGameConstants.h"

using namespace ValdruunConstants;

// ─── Lifecycle ─────────────────────────────────────────────────────────────────

void UVCombatTextLog::InitializeLog(int32 StartingTurn)
{
    LogEntries.Empty();
    ScrollOffset = 0;
    CurrentTurn  = StartingTurn;

    UE_LOG(LogTemp, Log, TEXT("[VCombatTextLog] Initialized. Starting turn: %d"), StartingTurn);
}

void UVCombatTextLog::Shutdown()
{
    LogEntries.Empty();
    ScrollOffset = 0;

    UE_LOG(LogTemp, Log, TEXT("[VCombatTextLog] Shutdown."));
}

// ─── Entry Pushing ─────────────────────────────────────────────────────────────

void UVCombatTextLog::PushRawEntry(const FText& Text, EVLogEntryType Type)
{
    AddEntry(FVCombatLogEntry(Text, Type, CurrentTurn));
}

void UVCombatTextLog::PushDamageEntry(FName AttackerID, FName TargetID,
                                       int32 DamageAmount, EVElementType Element,
                                       bool bIsCritical, bool bIsMiss)
{
    FText EntryText;

    if (bIsMiss)
    {
        // "Attacker's attack missed Target."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "Miss", "{0}'s attack missed {1}."),
            FText::FromName(AttackerID),
            FText::FromName(TargetID));

        PushRawEntry(EntryText, EVLogEntryType::Miss);
        return;
    }

    if (bIsCritical)
    {
        // "Attacker landed a critical hit on Target for N [Element] damage!"
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "DamageCrit", "{0} landed a critical hit on {1} for {2} {3} damage!"),
            FText::FromName(AttackerID),
            FText::FromName(TargetID),
            FText::AsNumber(DamageAmount),
            GetElementName(Element));

        PushRawEntry(EntryText, EVLogEntryType::Critical);
    }
    else
    {
        // "Attacker dealt N [Element] damage to Target."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "Damage", "{0} dealt {1} {2} damage to {3}."),
            FText::FromName(AttackerID),
            FText::AsNumber(DamageAmount),
            GetElementName(Element),
            FText::FromName(TargetID));

        PushRawEntry(EntryText, EVLogEntryType::Damage);
    }
}

void UVCombatTextLog::PushHealEntry(FName HealerID, FName TargetID, int32 HealAmount)
{
    // "Healer restored N HP to Target."
    const FText EntryText = FText::Format(
        NSLOCTEXT("VCombatLog", "Heal", "{0} restored {1} HP to {2}."),
        FText::FromName(HealerID),
        FText::AsNumber(HealAmount),
        FText::FromName(TargetID));

    PushRawEntry(EntryText, EVLogEntryType::Heal);
}

void UVCombatTextLog::PushStatusEntry(FName TargetID, EVStatusEffect Status, bool bApplied)
{
    FText EntryText;

    if (bApplied)
    {
        // "Target was afflicted with Status."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "StatusApplied", "{0} was afflicted with {1}."),
            FText::FromName(TargetID),
            GetStatusName(Status));
    }
    else
    {
        // "Status was removed from Target."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "StatusRemoved", "{0} was removed from {1}."),
            GetStatusName(Status),
            FText::FromName(TargetID));
    }

    PushRawEntry(EntryText, EVLogEntryType::Status);
}

void UVCombatTextLog::PushBreakEntry(FName EnemyID, EVElementType BrokenElement, int32 LayersRemaining)
{
    FText EntryText;

    if (LayersRemaining <= 0)
    {
        // "Element shield shattered on EnemyName!"
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "ShieldShattered", "{0} shield shattered on {1}!"),
            GetElementName(BrokenElement),
            FText::FromName(EnemyID));
    }
    else
    {
        // "Element shield broken on EnemyName. (N remaining)"
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "ShieldBroken", "{0} shield broken on {1}. ({2} remaining)"),
            GetElementName(BrokenElement),
            FText::FromName(EnemyID),
            FText::AsNumber(LayersRemaining));
    }

    PushRawEntry(EntryText, EVLogEntryType::Break);
}

void UVCombatTextLog::PushStaggerEntry(FName EnemyID)
{
    // "EnemyName was staggered!"
    const FText EntryText = FText::Format(
        NSLOCTEXT("VCombatLog", "Stagger", "{0} was staggered!"),
        FText::FromName(EnemyID));

    PushRawEntry(EntryText, EVLogEntryType::Stagger);
}

void UVCombatTextLog::PushFleeEntry(FName EnemyID, bool bSuccess)
{
    FText EntryText;

    if (bSuccess)
    {
        // "EnemyName fled the battle."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "FledSuccess", "{0} fled the battle."),
            FText::FromName(EnemyID));
    }
    else
    {
        // "EnemyName tried to flee but failed!"
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "FledFailed", "{0} tried to flee but failed!"),
            FText::FromName(EnemyID));
    }

    PushRawEntry(EntryText, EVLogEntryType::Flee);
}

void UVCombatTextLog::PushDeathEntry(FName CharacterID, bool bIsPartyMember, bool bIsDowned)
{
    FText EntryText;

    if (bIsPartyMember && bIsDowned)
    {
        // "CharacterName was downed!"
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "Downed", "{0} was downed!"),
            FText::FromName(CharacterID));
    }
    else
    {
        // "CharacterName was defeated."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "Defeated", "{0} was defeated."),
            FText::FromName(CharacterID));
    }

    PushRawEntry(EntryText, EVLogEntryType::Death);
}

void UVCombatTextLog::PushRevivalEntry(FName ReviverID, FName TargetID)
{
    // "Reviver revived Target."
    const FText EntryText = FText::Format(
        NSLOCTEXT("VCombatLog", "Revived", "{0} revived {1}."),
        FText::FromName(ReviverID),
        FText::FromName(TargetID));

    PushRawEntry(EntryText, EVLogEntryType::Revival);
}

void UVCombatTextLog::PushBurstEntry(FName CharacterID)
{
    // "CharacterName activated Burst Phase!"
    const FText EntryText = FText::Format(
        NSLOCTEXT("VCombatLog", "Burst", "{0} activated Burst Phase!"),
        FText::FromName(CharacterID));

    PushRawEntry(EntryText, EVLogEntryType::BurstPhase);
}

void UVCombatTextLog::PushHazardEntry(FName CharacterID, EVHazardType HazardType, bool bEffectApplied)
{
    FText EntryText;

    if (bEffectApplied)
    {
        // "CharacterName was struck by HazardType."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "HazardApplied", "{0} was struck by {1}."),
            FText::FromName(CharacterID),
            GetHazardName(HazardType));
    }
    else
    {
        // "CharacterName resisted HazardType."
        EntryText = FText::Format(
            NSLOCTEXT("VCombatLog", "HazardResisted", "{0} resisted {1}."),
            FText::FromName(CharacterID),
            GetHazardName(HazardType));
    }

    PushRawEntry(EntryText, EVLogEntryType::Hazard);
}

void UVCombatTextLog::PushPhaseTransitionEntry(FName BossID, int32 NewPhaseIndex)
{
    // "BossName entered Phase N."
    const FText EntryText = FText::Format(
        NSLOCTEXT("VCombatLog", "PhaseTransition", "{0} entered Phase {1}."),
        FText::FromName(BossID),
        FText::AsNumber(NewPhaseIndex));

    PushRawEntry(EntryText, EVLogEntryType::PhaseTransition);
}

// ─── Scroll API ────────────────────────────────────────────────────────────────

TArray<FVCombatLogEntry> UVCombatTextLog::GetVisibleEntries() const
{
    TArray<FVCombatLogEntry> Result;

    const int32 TotalEntries = LogEntries.Num();
    if (TotalEntries == 0)
    {
        return Result;
    }

    // Clamp start index — ScrollOffset may be stale if entries were trimmed.
    const int32 StartIndex = FMath::Clamp(ScrollOffset, 0, TotalEntries - 1);
    const int32 EndIndex   = FMath::Min(StartIndex + CombatLogMaxVisibleEntries, TotalEntries);

    for (int32 i = StartIndex; i < EndIndex; ++i)
    {
        Result.Add(LogEntries[i]);
    }

    return Result;
}

void UVCombatTextLog::ScrollUp()
{
    if (CanScrollUp())
    {
        ++ScrollOffset;
    }
}

void UVCombatTextLog::ScrollDown()
{
    if (CanScrollDown())
    {
        --ScrollOffset;
    }
}

void UVCombatTextLog::ScrollToNewest()
{
    ScrollOffset = 0;
}

bool UVCombatTextLog::CanScrollUp() const
{
    // There are older entries above the current visible window.
    return (ScrollOffset + CombatLogMaxVisibleEntries) < LogEntries.Num();
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

void UVCombatTextLog::AddEntry(FVCombatLogEntry Entry)
{
    // Prepend so index 0 is always the most recent entry.
    LogEntries.Insert(Entry, 0);

    // Trim the oldest entry if the buffer is full.
    if (LogEntries.Num() > CombatLogMaxStoredEntries)
    {
        LogEntries.RemoveAt(LogEntries.Num() - 1);
    }

    // Always snap to newest on a new push so the player sees the latest event.
    ScrollOffset = 0;

    OnCombatLogUpdated.Broadcast();
}

FText UVCombatTextLog::GetElementName(EVElementType Element)
{
    switch (Element)
    {
        case EVElementType::Ice:    return NSLOCTEXT("VCombatLog", "Elem_Ice",    "Ice");
        case EVElementType::Fire:   return NSLOCTEXT("VCombatLog", "Elem_Fire",   "Fire");
        case EVElementType::Water:  return NSLOCTEXT("VCombatLog", "Elem_Water",  "Water");
        case EVElementType::Earth:  return NSLOCTEXT("VCombatLog", "Elem_Earth",  "Earth");
        case EVElementType::Air:    return NSLOCTEXT("VCombatLog", "Elem_Air",    "Air");
        case EVElementType::Light:  return NSLOCTEXT("VCombatLog", "Elem_Light",  "Light");
        case EVElementType::Shadow: return NSLOCTEXT("VCombatLog", "Elem_Shadow", "Shadow");
        case EVElementType::Null:   return NSLOCTEXT("VCombatLog", "Elem_Null",   "Null");
        default:                    return NSLOCTEXT("VCombatLog", "Elem_None",   "");
    }
}

FText UVCombatTextLog::GetStatusName(EVStatusEffect Status)
{
    switch (Status)
    {
        case EVStatusEffect::Bleed:        return NSLOCTEXT("VCombatLog", "Status_Bleed",        "Bleed");
        case EVStatusEffect::Poison:       return NSLOCTEXT("VCombatLog", "Status_Poison",       "Poison");
        case EVStatusEffect::Burn:         return NSLOCTEXT("VCombatLog", "Status_Burn",         "Burn");
        case EVStatusEffect::Stun:         return NSLOCTEXT("VCombatLog", "Status_Stun",         "Stun");
        case EVStatusEffect::Dizzy:        return NSLOCTEXT("VCombatLog", "Status_Dizzy",        "Dizzy");
        case EVStatusEffect::Frozen:       return NSLOCTEXT("VCombatLog", "Status_Frozen",       "Frozen");
        case EVStatusEffect::Blind:        return NSLOCTEXT("VCombatLog", "Status_Blind",        "Blind");
        case EVStatusEffect::Slow:         return NSLOCTEXT("VCombatLog", "Status_Slow",         "Slow");
        case EVStatusEffect::Paranoia:     return NSLOCTEXT("VCombatLog", "Status_Paranoia",     "Paranoia");
        case EVStatusEffect::NullriftStack:return NSLOCTEXT("VCombatLog", "Status_Nullrift",     "Nullrift");
        case EVStatusEffect::Stagger:      return NSLOCTEXT("VCombatLog", "Status_Stagger",      "Stagger");
        case EVStatusEffect::Frenzy:       return NSLOCTEXT("VCombatLog", "Status_Frenzy",       "Frenzy");
        case EVStatusEffect::Brunt:        return NSLOCTEXT("VCombatLog", "Status_Brunt",        "Brunt");
        case EVStatusEffect::Echo:         return NSLOCTEXT("VCombatLog", "Status_Echo",         "Echo");
        default:                           return NSLOCTEXT("VCombatLog", "Status_Unknown",      "Unknown");
    }
}

FText UVCombatTextLog::GetHazardName(EVHazardType Hazard)
{
    switch (Hazard)
    {
        case EVHazardType::LeyWeb:           return NSLOCTEXT("VCombatLog", "Hazard_LeyWeb",    "Ley Web");
        case EVHazardType::NullLabyrinth:    return NSLOCTEXT("VCombatLog", "Hazard_NullLab",   "Null Labyrinth");
        case EVHazardType::ResonanceChamber: return NSLOCTEXT("VCombatLog", "Hazard_Resonance", "Resonance Chamber");
        case EVHazardType::FireTerrain:      return NSLOCTEXT("VCombatLog", "Hazard_Fire",      "Fire Terrain");
        case EVHazardType::IceTerrain:       return NSLOCTEXT("VCombatLog", "Hazard_Ice",       "Ice Terrain");
        case EVHazardType::NullriftPatch:    return NSLOCTEXT("VCombatLog", "Hazard_NullPatch", "Nullrift Patch");
        case EVHazardType::VoidCrack:        return NSLOCTEXT("VCombatLog", "Hazard_Void",      "Void Crack");
        default:                             return NSLOCTEXT("VCombatLog", "Hazard_Unknown",   "Unknown Hazard");
    }
}
