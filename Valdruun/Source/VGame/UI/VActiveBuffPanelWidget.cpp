#include "VActiveBuffPanelWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Combat/VStatusEffectManager.h"
#include "../Combat/VBuffStackManager.h"   // FVBuffData, ActiveBuffs (Phase 98)
#include "../Combat/VBuffData.h"           // EVStatType (Phase 98)
#include "../VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// SETUP
// ─────────────────────────────────────────────────────────────────────────────

void UVActiveBuffPanelWidget::PopulateForCharacter(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VActiveBuffPanelWidget::PopulateForCharacter: Character is null. No-op."));
        return;
    }

    CachedCharacter = Character;
    RefreshFromCharacter();
}

void UVActiveBuffPanelWidget::RefreshFromCharacter()
{
    AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VActiveBuffPanelWidget::RefreshFromCharacter: "
                 "CachedCharacter is null. Call PopulateForCharacter first."));
        return;
    }

    // ── Active Buffs (VBuffStackManager — Phase 51, wired in Phase 98) ────────
    // VBuffStackManager holds all active stat-modifying buffs and debuffs on the
    // character as FVBuffData entries. We filter to positive entries (bIsDebuff=false)
    // and convert each to an FVActiveBuffEntry for the Blueprint row widgets.
    TArray<FVActiveBuffEntry> Buffs;

    UVBuffStackManager* BuffMgr = Character->FindComponentByClass<UVBuffStackManager>();
    if (BuffMgr)
    {
        for (const FVBuffData& Buff : BuffMgr->ActiveBuffs)
        {
            // Only show positive buffs in the top section.
            // Debuffs (stat penalties) are shown in the debuff section via VStatusEffectManager.
            if (Buff.bIsDebuff)
            {
                continue;
            }

            FVActiveBuffEntry Entry;
            Entry.BuffName       = FText::FromName(Buff.BuffID);
            Entry.TurnsRemaining = Buff.DurationTurns; // 0 = permanent (Frenzy, racial)
            Entry.SourceName     = FText::FromName(Buff.Source);
            Entry.RowColor       = FLinearColor(0.4f, 0.9f, 0.5f, 1.0f); // green

            Buffs.Add(Entry);
        }
    }

    // ── Active Debuffs (from VStatusEffectManager) ───────────────────────────
    TArray<FVStatusEffectDisplayEntry> Debuffs;

    const UVStatusEffectManager* SEM = Character->StatusEffectManager.Get();
    if (SEM)
    {
        Debuffs = BuildDebuffEntries(SEM);

        // Fire the dedicated Nullrift data event so Blueprint can update
        // the Nullrift fill bar independently from the main list rebuild.
        const int32 NullriftStacks = SEM->GetNullriftStacks();
        const int32 MaxStacks      = GetMaxNullriftStacks();
        OnNullriftDataReady(
            NullriftStacks,
            MaxStacks,
            NullriftStacks >= 3,      // bIsWarning
            NullriftStacks >= MaxStacks);  // bIsFullyCorrupted
    }

    // Fire Blueprint hook to build all row widgets.
    OnBuffPanelDataReady(Buffs, Debuffs);
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

bool UVActiveBuffPanelWidget::HasAnyActiveEffects() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return false;
    }

    const UVStatusEffectManager* SEM = Character->StatusEffectManager.Get();
    return SEM && SEM->ActiveEffects.Num() > 0;
}

int32 UVActiveBuffPanelWidget::GetNullriftStacks() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return 0;
    }

    const UVStatusEffectManager* SEM = Character->StatusEffectManager.Get();
    return SEM ? SEM->GetNullriftStacks() : 0;
}

int32 UVActiveBuffPanelWidget::GetNullriftMaxStacks() const
{
    return GetMaxNullriftStacks();
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVStatusEffectDisplayEntry> UVActiveBuffPanelWidget::BuildDebuffEntries(
    const UVStatusEffectManager* SEM) const
{
    TArray<FVStatusEffectDisplayEntry> Entries;

    if (!SEM)
    {
        return Entries;
    }

    for (const FVStatusEffectInstance& Instance : SEM->ActiveEffects)
    {
        if (Instance.Type == EVStatusEffect::None)
        {
            continue;  // Skip empty/invalid slots.
        }

        FVStatusEffectDisplayEntry Entry;
        Entry.EffectType     = Instance.Type;
        Entry.EffectName     = GetEffectDisplayName(Instance.Type);
        Entry.TurnsRemaining = Instance.TurnsRemaining;
        Entry.ClearingItemName = GetClearingItemName(Instance.Type);

        if (Instance.Type == EVStatusEffect::NullriftStack)
        {
            // NullriftStack is displayed as a fill bar, not a timer.
            const int32 MaxStacks    = GetMaxNullriftStacks();
            Entry.StackCount         = Instance.Stacks;
            Entry.bIsNullriftStack   = true;
            Entry.bIsWarning         = (Instance.Stacks >= 3);
            Entry.bIsFullyCorrupted  = (Instance.Stacks >= MaxStacks);
            Entry.TurnsRemaining     = 0;  // No timer for stacking corruption.
        }

        Entry.RowColor = GetEffectRowColor(Instance.Type, Instance.Stacks);
        Entries.Add(Entry);
    }

    return Entries;
}

FText UVActiveBuffPanelWidget::GetEffectDisplayName(EVStatusEffect Effect)
{
    // One localized name per effect type (GDD § 3.6).
    switch (Effect)
    {
    case EVStatusEffect::Bleed:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Bleed",        "Bleed");
    case EVStatusEffect::Poison:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Poison",       "Poison");
    case EVStatusEffect::Burn:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Burn",         "Burn");
    case EVStatusEffect::Stun:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Stun",         "Stun");
    case EVStatusEffect::Dizzy:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Dizzy",        "Dizzy");
    case EVStatusEffect::Frozen:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Frozen",       "Frozen");
    case EVStatusEffect::Blind:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Blind",        "Blind");
    case EVStatusEffect::Slow:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Slow",         "Slow");
    case EVStatusEffect::Paranoia:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Paranoia",     "Paranoia");
    case EVStatusEffect::NullriftStack:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Nullrift",     "Nullrift Corruption");
    case EVStatusEffect::Stagger:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Stagger",      "Stagger");
    case EVStatusEffect::Frenzy:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Frenzy",       "Frenzy");
    case EVStatusEffect::Brunt:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Brunt",        "Brunt");
    case EVStatusEffect::Echo:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Echo",         "Echo");
    default:
        return NSLOCTEXT("VActiveBuffPanel", "Effect_Unknown",      "Unknown Effect");
    }
}

FText UVActiveBuffPanelWidget::GetClearingItemName(EVStatusEffect Effect)
{
    // Only effects that can be cleared by a consumable item show a clearing item
    // (GDD § 3.6  -  Clearing Items). Effects without a manual clear return empty.
    switch (Effect)
    {
    case EVStatusEffect::NullriftStack:
        return NSLOCTEXT("VActiveBuffPanel", "Clear_Nullrift", "Nullward Tonic");
    case EVStatusEffect::Bleed:
        return NSLOCTEXT("VActiveBuffPanel", "Clear_Bleed",    "Wound Serum");
    case EVStatusEffect::Poison:
        return NSLOCTEXT("VActiveBuffPanel", "Clear_Poison",   "Antidote Vial");
    case EVStatusEffect::Burn:
        return NSLOCTEXT("VActiveBuffPanel", "Clear_Burn",     "Aqua Compress");
    case EVStatusEffect::Frozen:
        return NSLOCTEXT("VActiveBuffPanel", "Clear_Frozen",   "Ember Salve");
    default:
        // This effect expires naturally  -  no item clears it.
        return FText::GetEmpty();
    }
}

FLinearColor UVActiveBuffPanelWidget::GetEffectRowColor(EVStatusEffect Effect, int32 StackCount)
{
    if (Effect == EVStatusEffect::NullriftStack)
    {
        // NullriftStack color interpolates from amber (low stacks) → crimson (full corruption).
        // Stack 1: amber (#D4A017), Stack 5: crimson (#8B0000).
        const int32 MaxStacks = GetMaxNullriftStacks();
        const float Alpha     = (MaxStacks > 1)
            ? FMath::Clamp(static_cast<float>(StackCount - 1) / static_cast<float>(MaxStacks - 1), 0.0f, 1.0f)
            : 1.0f;

        // Lerp from amber (0.83, 0.63, 0.09) to crimson (0.55, 0.0, 0.0).
        const FLinearColor Amber  (0.831f, 0.627f, 0.090f, 1.0f);
        const FLinearColor Crimson(0.545f, 0.000f, 0.000f, 1.0f);
        return FLinearColor::LerpUsingHSV(Amber, Crimson, Alpha);
    }

    // Color by damage category (GDD § 3.6 visual spec).
    switch (Effect)
    {
    // Physical damage / bleed effects  -  deep red.
    case EVStatusEffect::Bleed:
    case EVStatusEffect::Brunt:
    case EVStatusEffect::Stagger:
        return FLinearColor(0.8f, 0.1f, 0.1f, 1.0f);

    // Poison / nature  -  sickly green.
    case EVStatusEffect::Poison:
        return FLinearColor(0.2f, 0.7f, 0.1f, 1.0f);

    // Fire / burn  -  orange.
    case EVStatusEffect::Burn:
    case EVStatusEffect::Frenzy:
        return FLinearColor(1.0f, 0.5f, 0.0f, 1.0f);

    // Ice / slow effects  -  pale blue.
    case EVStatusEffect::Frozen:
    case EVStatusEffect::Slow:
        return FLinearColor(0.4f, 0.7f, 1.0f, 1.0f);

    // Mental / shadow effects  -  muted purple.
    case EVStatusEffect::Stun:
    case EVStatusEffect::Dizzy:
    case EVStatusEffect::Blind:
    case EVStatusEffect::Paranoia:
    case EVStatusEffect::Echo:
        return FLinearColor(0.6f, 0.3f, 0.8f, 1.0f);

    default:
        return FLinearColor(1.0f, 0.3f, 0.2f, 1.0f);  // Default red.
    }
}

int32 UVActiveBuffPanelWidget::GetMaxNullriftStacks()
{
    return ValdruunConstants::NullriftMaxStacks;
}
