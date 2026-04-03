#include "VHalfRacePassiveManager.h"
#include "VGameConstants.h"
#include "VProtagonist.h"
#include "Combat/VBuffStackManager.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VBuffData.h"
#include "World/VVeilboundDetectionSystem.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVHalfRacePassiveManager::UVHalfRacePassiveManager()
{
    // No per-frame update needed — all processing is turn-driven or event-driven.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVHalfRacePassiveManager::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owning protagonist for HP/MP access and log output.
    OwnerProtagonist = Cast<AVProtagonist>(GetOwner());
    if (!OwnerProtagonist.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVHalfRacePassiveManager [%s]: BeginPlay — owner is not an AVProtagonist. "
                 "Attach this component to AVProtagonist only."),
            *GetOwner()->GetName());
        return;
    }

    // Cache sibling component references from the same actor.
    // We only need the pointer types here — these components are always created
    // in AVBaseCharacter's constructor, so they should never be null.
    BuffStackManager  = OwnerProtagonist->BuffStackManager.Get();
    StatusEffectManager = OwnerProtagonist->StatusEffectManager.Get();

    if (!BuffStackManager.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVHalfRacePassiveManager [%s]: BeginPlay — could not find BuffStackManager on owner. "
                 "Phase 51 must be compiled before Phase 52."),
            *OwnerProtagonist->GetName());
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVHalfRacePassiveManager::InitializePassives(EVHalfRaceType InHalfRace)
{
    // Guard: do not initialize twice.
    if (bPhase1Active)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRacePassiveManager [%s]: InitializePassives called while Phase 1 is already active. "
                 "Ignoring duplicate call."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
        return;
    }

    HalfRaceType = InHalfRace;
    bPhase1Active = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRacePassiveManager [%s]: Phase 1 active — %s passive initialized."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
        *UEnum::GetValueAsString(HalfRaceType));

    // Apply permanent Phase 1 effects that require upfront setup.
    switch (HalfRaceType)
    {
    case EVHalfRaceType::Stonemarked:
        // Stonemarked Phase 1: apply a permanent flat DEF bonus of StonemarkedDefenseBonus (18).
        // This is a permanent additive buff — DurationTurns = 0 (never expires naturally).
        if (BuffStackManager.IsValid())
        {
            FVBuffData StonemarkedBuff;
            StonemarkedBuff.BuffID           = FName(TEXT("Stonemarked_DEF"));
            StonemarkedBuff.AffectedStat     = EVStatType::DEF;
            StonemarkedBuff.Modifier         = ValdruunConstants::StonemarkedDefenseBonus; // +18 flat DEF
            StonemarkedBuff.bIsMultiplicative = false;  // Flat additive — not a percentage
            StonemarkedBuff.DurationTurns    = 0;        // Permanent — never ticked down
            StonemarkedBuff.Source           = FName(TEXT("Stonemarked"));
            StonemarkedBuff.bIsDebuff        = false;

            BuffStackManager->ApplyBuff(StonemarkedBuff);

            UE_LOG(LogTemp, Log,
                TEXT("UVHalfRacePassiveManager [%s]: Stonemarked Phase 1 — Applied permanent DEF +%.0f."),
                OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
                ValdruunConstants::StonemarkedDefenseBonus);
        }
        break;

    case EVHalfRaceType::Glimmerborn:
        // Glimmerborn Phase 1: notify VVeilboundDetectionSystem that passive detection is active.
        // This allows the system to mark Veilbound entities as detectable to the protagonist.
        {
            UGameInstance* GI = OwnerProtagonist.IsValid() ? OwnerProtagonist->GetGameInstance() : nullptr;
            if (GI)
            {
                if (UVVeilboundDetectionSystem* DetectionSystem =
                        GI->GetSubsystem<UVVeilboundDetectionSystem>())
                {
                    DetectionSystem->EnablePassiveDetection();

                    UE_LOG(LogTemp, Log,
                        TEXT("UVHalfRacePassiveManager [%s]: Glimmerborn Phase 1 — "
                             "Passive detection enabled in VVeilboundDetectionSystem."),
                        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
                }
            }
        }
        break;

    default:
        // All other half-races have no permanent upfront Phase 1 effects.
        // Their passives are checked on-demand via query functions.
        break;
    }
}


void UVHalfRacePassiveManager::ActivatePhase2()
{
    // Guard: warn if Phase 1 was never set up (incorrect call order).
    if (!bPhase1Active)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRacePassiveManager [%s]: ActivatePhase2 called before Phase 1 was initialized. "
                 "Call InitializePassives() first (via CompleteCharacterCreation)."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
        return;
    }

    // Guard: do not activate twice.
    if (bPhase2Active)
    {
        return;
    }

    bPhase2Active = true;

    // Both phases are now simultaneously active — set the Voryn interaction flag.
    // VorynAI will read this flag when it tries to copy the protagonist's passives.
    // When bHalfRaceDualActive is true, Voryn's copy mechanic fails entirely.
    bHalfRaceDualActive = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRacePassiveManager [%s]: Phase 2 active — %s full passive unlocked. "
             "bHalfRaceDualActive = true (Voryn cannot copy this combination)."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
        *UEnum::GetValueAsString(HalfRaceType));
}


void UVHalfRacePassiveManager::ResetBattleState()
{
    // Reset all per-battle state flags. Called at the start of each new battle.

    // Veilborn: Shadow Step is available once per battle — restore it.
    bShadowStepUsedThisBattle = false;

    // Wildheart: Primal Surge must re-evaluate each battle. Clear the active flag
    // and the turn counter so it can trigger again if the HP condition is met.
    bPrimalSurgeActiveThisBattle  = false;
    PrimalSurgeTurnsRemaining     = 0;

    // Stonemarked: DEF double should only hold while HP is below threshold.
    // Clear it here so TickStonemarkedLowHP() can re-evaluate from a clean state.
    // Note: the buff itself may also still be in BuffStackManager — it will be
    // re-evaluated and removed if HP is above threshold on the first tick.
    bStonemarkedDoubleDefActive = false;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVHalfRacePassiveManager [%s]: ResetBattleState — per-battle flags cleared."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
}


// =============================================================================
// PHASE STATUS QUERIES
// =============================================================================

bool UVHalfRacePassiveManager::IsPhase1Active() const
{
    return bPhase1Active;
}

bool UVHalfRacePassiveManager::IsPhase2Active() const
{
    return bPhase2Active;
}

EVHalfRaceType UVHalfRacePassiveManager::GetHalfRaceType() const
{
    return HalfRaceType;
}


// =============================================================================
// PASSIVE LOGIC — FROSTKIN — Cold Clarity
// =============================================================================

bool UVHalfRacePassiveManager::IsImmuneToEffect(EVStatusEffect Effect) const
{
    // Only applies to Frostkin characters with Phase 1 active.
    if (!bPhase1Active || HalfRaceType != EVHalfRaceType::Frostkin)
    {
        return false;
    }

    // Phase 1 grants immunity to Confusion and Charm.
    // These are the two mind-control effects that could cause the protagonist
    // to act against their party (Paranoia already has its own handling).
    // Note: Confusion and Charm are not in the current EVStatusEffect enum —
    // they are future status effects. This switch will need updating when added.
    // For now, no effects are blocked (returns false safely).
    switch (Effect)
    {
    // TODO: Add EVStatusEffect::Confusion and EVStatusEffect::Charm when those
    // are added to the status effect registry in a future phase.
    // case EVStatusEffect::Confusion: return true;
    // case EVStatusEffect::Charm:     return true;
    default:
        return false;
    }
}


float UVHalfRacePassiveManager::GetSpellMPCostMultiplier(bool bIsInIceZone) const
{
    // Frostkin Phase 2: in ice zones, all spell costs -20% MP.
    // Returns 0.80 (the cost multiplier) so callers can write: Cost *= GetSpellMPCostMultiplier().
    if (bPhase2Active && HalfRaceType == EVHalfRaceType::Frostkin && bIsInIceZone)
    {
        return ValdruunConstants::FrostkinIceZoneSpellCostMultiplier; // 0.80
    }

    // Not Frostkin Phase 2 in an ice zone — no cost reduction.
    return 1.0f;
}


// =============================================================================
// PASSIVE LOGIC — GALEBORN — Drift Step
// =============================================================================

bool UVHalfRacePassiveManager::ConsumeFirstActionFree()
{
    // Galeborn Phase 1: the very first action each turn costs 0 resources.
    // This flag is reset each turn by ResetPerTurnState().
    if (!bPhase1Active || HalfRaceType != EVHalfRaceType::Galeborn)
    {
        return false;
    }

    // Already used this turn — subsequent actions cost normally.
    if (bFirstActionFreeUsedThisTurn)
    {
        return false;
    }

    // Mark the free action as consumed for this turn.
    bFirstActionFreeUsedThisTurn = true;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVHalfRacePassiveManager [%s]: Galeborn Drift Step — first action this turn is free."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));

    return true;
}


bool UVHalfRacePassiveManager::IsRowMovementFree() const
{
    // Galeborn Phase 2: can attack from any row without paying a movement cost.
    return bPhase2Active && HalfRaceType == EVHalfRaceType::Galeborn;
}


void UVHalfRacePassiveManager::ResetPerTurnState()
{
    // Called by VCombatComponent::BeginTurn() at the start of the protagonist's turn.
    // Resets any per-turn consumed flags.
    bFirstActionFreeUsedThisTurn = false;
}


// =============================================================================
// PASSIVE LOGIC — TIDESOUL — Fluid Body
// =============================================================================

bool UVHalfRacePassiveManager::RollPhaseDodge() const
{
    // Only applies to Tidesoul characters with Phase 1 active.
    if (!bPhase1Active || HalfRaceType != EVHalfRaceType::Tidesoul)
    {
        return false;
    }

    // Phase 2 increases the dodge chance from 15% to 25%.
    // Read the appropriate constant from VGameConstants based on which phase is active.
    const float DodgeChance = bPhase2Active
        ? ValdruunConstants::TidesoulPhaseDodgeChancePhase2  // 0.25
        : ValdruunConstants::TidesoulPhaseDodgeChance;        // 0.15

    // Roll a random number in [0.0, 1.0). If it falls below DodgeChance, the attack is dodged.
    const float RollResult = FMath::FRand();
    const bool bDodged = RollResult < DodgeChance;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVHalfRacePassiveManager [%s]: Tidesoul phase-dodge roll: %.2f < %.2f → %s."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
        RollResult,
        DodgeChance,
        bDodged ? TEXT("DODGED") : TEXT("hit landed"));

    return bDodged;
}


// =============================================================================
// PASSIVE LOGIC — ASHBLOOD — Ember Core
// =============================================================================

float UVHalfRacePassiveManager::GetFireDamageBonus() const
{
    // Ashblood Phase 1: outgoing fire skill damage +12%.
    // Returns the fractional bonus — caller applies: FireDamage *= (1.0f + GetFireDamageBonus()).
    if (bPhase1Active && HalfRaceType == EVHalfRaceType::Ashblood)
    {
        return ValdruunConstants::AshbloodFireDamageBonus; // 0.12
    }
    return 0.0f;
}


float UVHalfRacePassiveManager::GetFireDamageResistance() const
{
    // Ashblood Phase 1: incoming fire damage reduced by 20%.
    // Returns the reduction fraction — caller applies: FireDamage *= (1.0f - GetFireDamageResistance()).
    if (bPhase1Active && HalfRaceType == EVHalfRaceType::Ashblood)
    {
        return ValdruunConstants::AshbloodFireResistance; // 0.20
    }
    return 0.0f;
}


void UVHalfRacePassiveManager::OnFireKill(AVProtagonist* KillerCharacter)
{
    // Ashblood Phase 2: on kill with a fire skill, restore 10% of MaxMP.
    if (!bPhase2Active || HalfRaceType != EVHalfRaceType::Ashblood)
    {
        return;
    }

    if (!KillerCharacter)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRacePassiveManager: OnFireKill — KillerCharacter is null. Ignored."));
        return;
    }

    // Calculate 10% of MaxMP and restore it.
    // UseMP cannot be used here (it deducts) — we directly modify CurrentMP via Heal-equivalent.
    // AVBaseCharacter does not expose a RestoreMP function, so we clamp manually here
    // with a direct write. This is acceptable since it's an internal game system, not user input.
    const float MPRestore = KillerCharacter->BaseStats.MaxMP
        * ValdruunConstants::AshbloodFireKillMPRestorePercent; // 10% of MaxMP

    KillerCharacter->BaseStats.CurrentMP = FMath::Min(
        KillerCharacter->BaseStats.MaxMP,
        KillerCharacter->BaseStats.CurrentMP + MPRestore);

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRacePassiveManager [%s]: Ashblood Ember Core — fire kill restored %.1f MP "
             "(%.0f%% of MaxMP %.1f). MP: %.1f / %.1f"),
        *KillerCharacter->GetName(),
        MPRestore,
        ValdruunConstants::AshbloodFireKillMPRestorePercent * 100.0f,
        KillerCharacter->BaseStats.MaxMP,
        KillerCharacter->BaseStats.CurrentMP,
        KillerCharacter->BaseStats.MaxMP);
}


// =============================================================================
// PASSIVE LOGIC — STONEMARKED — Ironhide
// =============================================================================

bool UVHalfRacePassiveManager::IsImmuneToKnockback() const
{
    // Stonemarked Phase 1: immune to all knockback effects.
    return bPhase1Active && HalfRaceType == EVHalfRaceType::Stonemarked;
}


void UVHalfRacePassiveManager::TickStonemarkedLowHP(float CurrentHPPercent, float BaseDefense)
{
    // Stonemarked Phase 2: when HP drops below 25%, DEF doubles temporarily.
    if (!bPhase2Active || HalfRaceType != EVHalfRaceType::Stonemarked)
    {
        return;
    }

    const bool bBelowThreshold =
        CurrentHPPercent < ValdruunConstants::StonemarkedLowHPThreshold; // 0.25

    if (bBelowThreshold && !bStonemarkedDoubleDefActive)
    {
        // HP crossed below the threshold — apply the DEF-double buff.
        // The buff adds a FLAT bonus equal to BaseDefense (doubling the base).
        // We use the base DEF value (before modifiers) so the doubling doesn't
        // compound multiplicatively with equipment or other buff modifiers.
        if (BuffStackManager.IsValid())
        {
            FVBuffData DoubleDEF;
            DoubleDEF.BuffID           = FName(TEXT("Stonemarked_DEFDouble"));
            DoubleDEF.AffectedStat     = EVStatType::DEF;
            DoubleDEF.Modifier         = BaseDefense;   // Flat bonus = base DEF → effectively doubles it
            DoubleDEF.bIsMultiplicative = false;         // Flat additive
            DoubleDEF.DurationTurns    = 0;              // Permanent — manually cleared when HP recovers
            DoubleDEF.Source           = FName(TEXT("Stonemarked_Phase2"));
            DoubleDEF.bIsDebuff        = false;

            BuffStackManager->ApplyBuff(DoubleDEF);
        }

        bStonemarkedDoubleDefActive = true;

        UE_LOG(LogTemp, Log,
            TEXT("UVHalfRacePassiveManager [%s]: Stonemarked Phase 2 — HP %.0f%% below threshold. "
                 "DEF doubled (+%.0f flat)."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
            CurrentHPPercent * 100.0f,
            BaseDefense);
    }
    else if (!bBelowThreshold && bStonemarkedDoubleDefActive)
    {
        // HP recovered above the threshold — remove the DEF-double buff.
        if (BuffStackManager.IsValid())
        {
            BuffStackManager->RemoveStackBySource(
                FName(TEXT("Stonemarked_DEFDouble")),
                FName(TEXT("Stonemarked_Phase2")));
        }

        bStonemarkedDoubleDefActive = false;

        UE_LOG(LogTemp, Log,
            TEXT("UVHalfRacePassiveManager [%s]: Stonemarked Phase 2 — HP %.0f%% above threshold. "
                 "DEF double removed."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
            CurrentHPPercent * 100.0f);
    }
    // If neither condition changed (bBelowThreshold matches bStonemarkedDoubleDefActive),
    // do nothing — state is already correct.
}


// =============================================================================
// PASSIVE LOGIC — GLIMMERBORN — Faelight
// =============================================================================

int32 UVHalfRacePassiveManager::GetBonusActionsAtFullHP(float CurrentHP, float MaxHP) const
{
    // Glimmerborn Phase 2: +1 bonus Quick Action slot per turn when at full HP.
    if (!bPhase2Active || HalfRaceType != EVHalfRaceType::Glimmerborn)
    {
        return 0;
    }

    // Only grant the bonus when HP is exactly at maximum.
    // Use a small tolerance to handle floating-point comparison safely.
    const bool bIsAtFullHP = FMath::IsNearlyEqual(CurrentHP, MaxHP, 0.01f);

    if (bIsAtFullHP)
    {
        return ValdruunConstants::GlimbornFullHPBonusActions; // 1
    }

    return 0;
}


// =============================================================================
// PASSIVE LOGIC — VEILBORN — Shadow Step
// =============================================================================

bool UVHalfRacePassiveManager::CanUseShadowStep() const
{
    // Veilborn Phase 1: Shadow Step is available once per battle.
    if (!bPhase1Active || HalfRaceType != EVHalfRaceType::Veilborn)
    {
        return false;
    }

    // If already used this battle, return false — one use per battle.
    return !bShadowStepUsedThisBattle;
}


void UVHalfRacePassiveManager::ConsumeShadowStep()
{
    // Guard against double-consuming (indicates a logic error in the action resolver).
    if (bShadowStepUsedThisBattle)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRacePassiveManager [%s]: ConsumeShadowStep — Shadow Step was already used "
                 "this battle. Check the action resolver for a duplicate consume call."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
        return;
    }

    bShadowStepUsedThisBattle = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRacePassiveManager [%s]: Veilborn Shadow Step consumed for this battle."),
        OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
}


bool UVHalfRacePassiveManager::IsShadowStepFree() const
{
    // Veilborn Phase 2: Shadow Step no longer costs an action slot.
    return bPhase2Active && HalfRaceType == EVHalfRaceType::Veilborn;
}


// =============================================================================
// PASSIVE LOGIC — WILDHEART — Primal Surge
// =============================================================================

void UVHalfRacePassiveManager::TickWildheartHPCheck(float CurrentHPPercent)
{
    // Wildheart Phase 1: when HP < 30%, all stats +25% for 2 turns.
    if (!bPhase1Active || HalfRaceType != EVHalfRaceType::Wildheart)
    {
        return;
    }

    const bool bBelowTrigger =
        CurrentHPPercent < ValdruunConstants::PrimalSurgeTriggerHPPercent; // 0.30

    if (bBelowTrigger && !bPrimalSurgeActiveThisBattle)
    {
        // HP just dropped below the trigger threshold — activate Primal Surge.
        if (BuffStackManager.IsValid())
        {
            FVBuffData SurgeBuff;
            SurgeBuff.BuffID           = FName(TEXT("PrimalSurge_All"));
            SurgeBuff.AffectedStat     = EVStatType::All;  // Applies to every stat
            SurgeBuff.Modifier         = ValdruunConstants::PrimalSurgeStatBonus; // +0.25 → +25% all stats
            SurgeBuff.bIsMultiplicative = true;
            SurgeBuff.DurationTurns    = ValdruunConstants::PrimalSurgeDuration; // 2 turns
            SurgeBuff.Source           = FName(TEXT("PrimalSurge"));
            SurgeBuff.bIsDebuff        = false;

            BuffStackManager->ApplyBuff(SurgeBuff);
        }

        bPrimalSurgeActiveThisBattle  = true;
        PrimalSurgeTurnsRemaining     = ValdruunConstants::PrimalSurgeDuration; // 2

        UE_LOG(LogTemp, Log,
            TEXT("UVHalfRacePassiveManager [%s]: Wildheart Primal Surge triggered! "
                 "HP %.0f%% < trigger %.0f%%. All stats +%.0f%% for %d turns."),
            OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"),
            CurrentHPPercent * 100.0f,
            ValdruunConstants::PrimalSurgeTriggerHPPercent * 100.0f,
            ValdruunConstants::PrimalSurgeStatBonus * 100.0f,
            ValdruunConstants::PrimalSurgeDuration);
    }
    else if (bPrimalSurgeActiveThisBattle)
    {
        // Surge is running — track the remaining turns for the status-immunity query.
        // The buff itself is ticked by BuffStackManager::TickBuffs() automatically.
        PrimalSurgeTurnsRemaining = FMath::Max(0, PrimalSurgeTurnsRemaining - 1);

        if (PrimalSurgeTurnsRemaining <= 0)
        {
            // Surge has expired. The buff was removed by BuffStackManager::TickBuffs().
            // Clear our tracking flag so Surge can trigger again next time HP drops.
            bPrimalSurgeActiveThisBattle = false;

            UE_LOG(LogTemp, Log,
                TEXT("UVHalfRacePassiveManager [%s]: Wildheart Primal Surge expired."),
                OwnerProtagonist.IsValid() ? *OwnerProtagonist->GetName() : TEXT("Unknown"));
        }
    }
}


bool UVHalfRacePassiveManager::IsPrimalSurgeStatusImmune() const
{
    // Wildheart Phase 2: during Primal Surge, all incoming status effects are blocked.
    // This immunity only applies while Surge is actively running (PrimalSurgeTurnsRemaining > 0).
    if (!bPhase2Active || HalfRaceType != EVHalfRaceType::Wildheart)
    {
        return false;
    }

    return bPrimalSurgeActiveThisBattle && PrimalSurgeTurnsRemaining > 0;
}
