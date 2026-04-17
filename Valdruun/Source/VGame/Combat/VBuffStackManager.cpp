#include "VBuffStackManager.h"
#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"   // Used for owner pointer type and log names

// Phase 98: trigger stat recalculation after buff apply/expire so cached modifier
// values (used by stat panel widgets) reflect the current active buff set immediately.
#include "Items/VStatRecalculationSystem.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVBuffStackManager::UVBuffStackManager()
{
    // No per-frame update needed — all processing is turn-driven via TickBuffs().
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVBuffStackManager::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owning character pointer so functions can log with the character's name
    // and access HP data without passing the owner through every function call.
    OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());

    if (!OwnerCharacter.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBuffStackManager [%s]: BeginPlay — owner is not a VBaseCharacter. "
                 "Attach this component only to AVBaseCharacter subclasses."),
            *GetOwner()->GetName());
    }
}


// =============================================================================
// APPLYING BUFFS
// =============================================================================

void UVBuffStackManager::ApplyBuff(const FVBuffData& InBuff)
{
    // Guard: a buff with no ID is a programmer error — it cannot be tracked or refreshed.
    if (InBuff.BuffID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBuffStackManager [%s]: ApplyBuff — InBuff.BuffID is NAME_None. "
                 "Every buff must have a unique BuffID. Call ignored."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"));
        return;
    }

    // Check whether an entry with the SAME BuffID and SAME Source already exists.
    // If so, this is a re-application from the same skill/source → refresh duration only.
    const int32 ExistingIndex = FindBuffIndexByIDAndSource(InBuff.BuffID, InBuff.Source);
    if (ExistingIndex != INDEX_NONE)
    {
        // Refresh the duration. We do NOT increase the stack count.
        // This prevents infinite stacking when a character re-casts the same buff on themselves.
        ActiveBuffs[ExistingIndex].DurationTurns = InBuff.DurationTurns;

        UE_LOG(LogTemp, Verbose,
            TEXT("UVBuffStackManager [%s]: ApplyBuff — Refreshed '%s' (Source: '%s'). "
                 "DurationTurns reset to %d."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
            *InBuff.BuffID.ToString(),
            *InBuff.Source.ToString(),
            InBuff.DurationTurns);
        return;
    }

    // Different source (or first application) — check the stack cap before adding.
    // Debuffs from enemies use a lower cap (MaxDebuffStacks = 3) than regular buffs (MaxBuffStacks = 5).
    const int32 CurrentStacks = GetStackCount(InBuff.BuffID);
    const int32 StackCap = InBuff.bIsDebuff
        ? ValdruunConstants::MaxDebuffStacks
        : ValdruunConstants::MaxBuffStacks;

    if (CurrentStacks >= StackCap)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBuffStackManager [%s]: ApplyBuff — '%s' is already at the stack cap (%d/%d). "
                 "New application from Source '%s' ignored."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
            *InBuff.BuffID.ToString(),
            CurrentStacks,
            StackCap,
            *InBuff.Source.ToString());
        return;
    }

    // Stack cap not reached — add a new entry.
    ActiveBuffs.Add(InBuff);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVBuffStackManager [%s]: ApplyBuff — Added '%s' (Source: '%s', "
             "Modifier: %.2f, Multiplicative: %s, Duration: %d turns). Stack: %d/%d."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        *InBuff.BuffID.ToString(),
        *InBuff.Source.ToString(),
        InBuff.Modifier,
        InBuff.bIsMultiplicative ? TEXT("yes") : TEXT("no"),
        InBuff.DurationTurns,
        CurrentStacks + 1,
        StackCap);

    // Phase 98: rebuild cached stats immediately so stat panels show the new modifier.
    TriggerStatRecalculation();
}


void UVBuffStackManager::ApplyFrenzyBuff()
{
    // Frenzy is a paired buff: ATK +50% (positive) and DEF -30% (negative).
    // Both are permanent (DurationTurns = 0) and sourced from "Frenzy".
    // Modifier values come from VGameConstants.h to avoid magic numbers.

    FVBuffData FrenzyATK;
    FrenzyATK.BuffID           = FName(TEXT("Frenzy_ATK"));
    FrenzyATK.AffectedStat     = EVStatType::ATK;
    FrenzyATK.Modifier         = ValdruunConstants::FrenzyATKBonus;   // +0.50
    FrenzyATK.bIsMultiplicative = true;
    FrenzyATK.DurationTurns    = 0;     // Permanent until explicitly cleared
    FrenzyATK.Source           = FName(TEXT("Frenzy"));
    FrenzyATK.bIsDebuff        = false; // ATK boost is a positive effect

    FVBuffData FrenzyDEF;
    FrenzyDEF.BuffID           = FName(TEXT("Frenzy_DEF"));
    FrenzyDEF.AffectedStat     = EVStatType::DEF;
    FrenzyDEF.Modifier         = -ValdruunConstants::FrenzyDEFPenalty; // -0.30
    FrenzyDEF.bIsMultiplicative = true;
    FrenzyDEF.DurationTurns    = 0;     // Permanent until explicitly cleared
    FrenzyDEF.Source           = FName(TEXT("Frenzy"));
    FrenzyDEF.bIsDebuff        = true;  // DEF penalty is a negative effect

    // ApplyBuff handles both the "already active → refresh" and "new → add" cases.
    // Since both share Source = "Frenzy", re-applying Frenzy refreshes both without double-stacking.
    ApplyBuff(FrenzyATK);
    ApplyBuff(FrenzyDEF);

    UE_LOG(LogTemp, Log,
        TEXT("UVBuffStackManager [%s]: ApplyFrenzyBuff — Frenzy applied "
             "(ATK +%.0f%%, DEF -%.0f%%)."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        ValdruunConstants::FrenzyATKBonus * 100.0f,
        ValdruunConstants::FrenzyDEFPenalty * 100.0f);
}


void UVBuffStackManager::RemoveFrenzyBuff()
{
    // Check first so we can log an accurate warning if Frenzy wasn't active.
    if (!IsFrenzyBuffActive())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBuffStackManager [%s]: RemoveFrenzyBuff — Frenzy was not active. "
                 "Check the call site — this may indicate a logic error."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"));
        return;
    }

    // Remove both halves of the Frenzy pair.
    RemoveAllStacksOf(FName(TEXT("Frenzy_ATK")));
    RemoveAllStacksOf(FName(TEXT("Frenzy_DEF")));

    UE_LOG(LogTemp, Log,
        TEXT("UVBuffStackManager [%s]: RemoveFrenzyBuff — Frenzy cleared."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"));
}


// =============================================================================
// REMOVING BUFFS
// =============================================================================

void UVBuffStackManager::RemoveAllStacksOf(FName BuffID)
{
    // Count how many entries we removed to decide whether to log a warning.
    int32 RemovedCount = 0;

    // Iterate in reverse so we can safely call RemoveAt() without skipping elements.
    for (int32 i = ActiveBuffs.Num() - 1; i >= 0; --i)
    {
        if (ActiveBuffs[i].BuffID == BuffID)
        {
            ActiveBuffs.RemoveAt(i);
            ++RemovedCount;
        }
    }

    if (RemovedCount == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBuffStackManager [%s]: RemoveAllStacksOf — '%s' was not active. "
                 "Check the call site for a logic error."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
            *BuffID.ToString());
        return;
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("UVBuffStackManager [%s]: RemoveAllStacksOf — Removed %d stack(s) of '%s'."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        RemovedCount,
        *BuffID.ToString());
}


void UVBuffStackManager::RemoveStackBySource(FName BuffID, FName Source)
{
    const int32 Index = FindBuffIndexByIDAndSource(BuffID, Source);
    if (Index == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBuffStackManager [%s]: RemoveStackBySource — No entry found for "
                 "BuffID '%s' from Source '%s'. Check the call site for a logic error."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
            *BuffID.ToString(),
            *Source.ToString());
        return;
    }

    ActiveBuffs.RemoveAt(Index);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVBuffStackManager [%s]: RemoveStackBySource — Removed '%s' from Source '%s'."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        *BuffID.ToString(),
        *Source.ToString());
}


void UVBuffStackManager::ClearAllBuffs()
{
    const int32 Count = ActiveBuffs.Num();
    ActiveBuffs.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVBuffStackManager [%s]: ClearAllBuffs — Cleared %d buff/debuff entries."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        Count);
}


// =============================================================================
// ARCHON PHASE 3 — INVERSION
// =============================================================================

void UVBuffStackManager::InvertAllBuffs()
{
    // Count inversions for the log — also early-out cleanly if nothing to invert.
    int32 InversionCount = 0;

    for (FVBuffData& Buff : ActiveBuffs)
    {
        // Only invert entries that are currently POSITIVE buffs (bIsDebuff == false).
        // Debuffs stay as they are — we're turning good things bad, not bad things good.
        if (!Buff.bIsDebuff)
        {
            Buff.bIsDebuff = true;       // Now classified as a debuff for UI and stack logic
            Buff.Modifier  = -Buff.Modifier; // Invert the modifier: +0.25 ATK → -0.25 ATK

            // DurationTurns is intentionally NOT changed — the inversion does not reset
            // or extend the remaining duration. The buff clock keeps running.

            ++InversionCount;

            UE_LOG(LogTemp, Verbose,
                TEXT("UVBuffStackManager [%s]: InvertAllBuffs — Inverted '%s' "
                     "(Source: '%s', Modifier now: %.2f)."),
                OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
                *Buff.BuffID.ToString(),
                *Buff.Source.ToString(),
                Buff.Modifier);
        }
    }

    if (InversionCount == 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVBuffStackManager [%s]: InvertAllBuffs — No positive buffs to invert."),
            OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVBuffStackManager [%s]: InvertAllBuffs — Inverted %d positive buff(s) into debuffs."),
        OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
        InversionCount);
}


// =============================================================================
// TURN TICKING
// =============================================================================

void UVBuffStackManager::TickBuffs()
{
    // Iterate in reverse so RemoveAt() doesn't skip elements after a removal.
    for (int32 i = ActiveBuffs.Num() - 1; i >= 0; --i)
    {
        FVBuffData& Buff = ActiveBuffs[i];

        // DurationTurns == 0 means permanent — skip it entirely.
        // These entries stay until explicitly removed (Frenzy, racial passives, etc.).
        if (Buff.DurationTurns == 0)
        {
            continue;
        }

        // Decrement the remaining turn count.
        Buff.DurationTurns -= 1;

        if (Buff.DurationTurns <= 0)
        {
            // The buff has expired — remove it from the array.
            UE_LOG(LogTemp, Verbose,
                TEXT("UVBuffStackManager [%s]: TickBuffs — '%s' (Source: '%s') expired and was removed."),
                OwnerCharacter.IsValid() ? *OwnerCharacter->GetName() : TEXT("Unknown"),
                *Buff.BuffID.ToString(),
                *Buff.Source.ToString());

            ActiveBuffs.RemoveAt(i);

            // Phase 98: rebuild cached stats immediately so stat panels reflect the expiry.
            // Called inside the loop because each expiry is an independent modifier change.
            TriggerStatRecalculation();
        }
    }
}


// =============================================================================
// QUERIES
// =============================================================================

float UVBuffStackManager::GetTotalStatModifier(EVStatType StatType) const
{
    // Sum all MULTIPLICATIVE modifiers that apply to this stat.
    // Each matching entry contributes its Modifier fraction.
    // Final result is the combined fraction: apply as Stat *= (1.0f + result).
    float TotalMultMod = 0.0f;

    for (const FVBuffData& Buff : ActiveBuffs)
    {
        // Only count multiplicative entries (bIsMultiplicative == true).
        // Flat bonuses are handled separately by GetTotalFlatBonus().
        if (!Buff.bIsMultiplicative)
        {
            continue;
        }

        // StatMatches returns true for an exact stat match OR if AffectedStat == All.
        if (StatMatches(Buff, StatType))
        {
            TotalMultMod += Buff.Modifier;
        }
    }

    return TotalMultMod;
}


float UVBuffStackManager::GetTotalFlatBonus(EVStatType StatType) const
{
    // Sum all FLAT (additive) bonuses that apply to this stat.
    // Apply after the multiplicative modifier: Stat = Stat * (1 + MultMod) + FlatBonus.
    float TotalFlatBonus = 0.0f;

    for (const FVBuffData& Buff : ActiveBuffs)
    {
        // Only count non-multiplicative entries (bIsMultiplicative == false).
        if (Buff.bIsMultiplicative)
        {
            continue;
        }

        if (StatMatches(Buff, StatType))
        {
            TotalFlatBonus += Buff.Modifier;
        }
    }

    return TotalFlatBonus;
}


bool UVBuffStackManager::IsFrenzyBuffActive() const
{
    // The Frenzy pair is always applied together, so checking one entry is sufficient.
    // We check Frenzy_ATK as the canonical indicator.
    for (const FVBuffData& Buff : ActiveBuffs)
    {
        if (Buff.BuffID == FName(TEXT("Frenzy_ATK")))
        {
            return true;
        }
    }
    return false;
}


int32 UVBuffStackManager::GetStackCount(FName BuffID) const
{
    // Count every entry with the given BuffID, regardless of source.
    // Each entry represents one stack from one source.
    int32 Count = 0;

    for (const FVBuffData& Buff : ActiveBuffs)
    {
        if (Buff.BuffID == BuffID)
        {
            ++Count;
        }
    }

    return Count;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

int32 UVBuffStackManager::FindBuffIndexByIDAndSource(FName BuffID, FName Source) const
{
    // Search for the first entry that matches BOTH the buff type and the source.
    // Same type from a different source is a different stack — do not match it.
    for (int32 i = 0; i < ActiveBuffs.Num(); ++i)
    {
        if (ActiveBuffs[i].BuffID == BuffID && ActiveBuffs[i].Source == Source)
        {
            return i;
        }
    }
    return INDEX_NONE;
}


bool UVBuffStackManager::StatMatches(const FVBuffData& BuffEntry, EVStatType QueryStat)
{
    // An entry matches if its AffectedStat is exactly the queried stat,
    // OR if it targets All stats (applies to every stat simultaneously).
    return BuffEntry.AffectedStat == QueryStat
        || BuffEntry.AffectedStat == EVStatType::All;
}


void UVBuffStackManager::TriggerStatRecalculation()
{
    // Resolve the owner character — OwnerCharacter is a TWeakObjectPtr so it may
    // become invalid if the actor is destroyed mid-combat.
    AVBaseCharacter* Owner = OwnerCharacter.Get();
    if (!Owner)
    {
        return;
    }

    // VStatRecalculationSystem is a UGameInstanceSubsystem — consistent with
    // the access pattern in VEquipmentComponent and VEquipmentEnhancementSystem.
    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVStatRecalculationSystem* RecalcSys = GI->GetSubsystem<UVStatRecalculationSystem>();
    if (RecalcSys)
    {
        RecalcSys->RecalculateAll(Owner);
    }
}
