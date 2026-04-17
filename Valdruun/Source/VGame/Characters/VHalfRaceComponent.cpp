#include "VHalfRaceComponent.h"
#include "Characters/VBaseCharacter.h"

// VGameConstants for all racial passive values.
// No magic numbers  -  every coefficient reads from a constant.
#include "VGameConstants.h"

// Phase 98: trigger a full stat recalculation when the secondary passive activates at Lv15.
// Without this, the passive's racial modifier doesn't reflect in live character stats until
// the player opens the stat panel or something else forces a recalc.
#include "Items/VStatRecalculationSystem.h"


UVHalfRaceComponent::UVHalfRaceComponent()
{
    // Racial passives are applied on-demand via ApplyRacialModifiers().
    // No per-frame work is needed  -  disable tick to save CPU.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVHalfRaceComponent::BeginPlay()
{
    Super::BeginPlay();

    // Warn if this component is on an actor that completed character creation
    // before BeginPlay but never called Initialize(). This can happen during
    // development if BeginPlay sequence is out of order.
    if (!bIsInitialized)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVHalfRaceComponent::BeginPlay  -  Component on '%s' is not yet initialized. "
                 "This is expected before character creation completes. "
                 "Call Initialize() from AVProtagonist::CompleteCharacterCreation()."),
            *GetNameSafe(GetOwner()));
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVHalfRaceComponent::Initialize(EVRaceType InPrimaryRace, EVHalfRaceType InSecondaryRace)
{
    // Guard against double initialization  -  character creation cannot happen twice.
    if (bIsInitialized)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRaceComponent::Initialize  -  Called on '%s' but the component is already "
                 "initialized (PrimaryRace: %d, SecondaryRace: %d). Ignoring re-initialization."),
            *GetNameSafe(GetOwner()),
            static_cast<int32>(PrimaryRace),
            static_cast<int32>(SecondaryRace));
        return;
    }

    // Store the chosen races and activate the primary passive.
    PrimaryRace   = InPrimaryRace;
    SecondaryRace = InSecondaryRace;
    bIsInitialized = true;

    // Secondary passive remains dormant until ActivateSecondaryPassive() is called at Lv15.
    bSecondaryPassiveActive = false;

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRaceComponent::Initialize  -  '%s': PrimaryRace=%d, SecondaryRace=%d. "
             "Primary passive now active. Secondary passive dormant until Level 15."),
        *GetNameSafe(GetOwner()),
        static_cast<int32>(PrimaryRace),
        static_cast<int32>(SecondaryRace));
}

void UVHalfRaceComponent::ActivateSecondaryPassive()
{
    // No-op if already active  -  prevents double application at landmark levels.
    if (bSecondaryPassiveActive)
    {
        return;
    }

    // Validate that character creation completed first.
    if (!bIsInitialized)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRaceComponent::ActivateSecondaryPassive  -  Called on '%s' before "
                 "Initialize(). Ignoring. Character creation must complete before passives activate."),
            *GetNameSafe(GetOwner()));
        return;
    }

    bSecondaryPassiveActive = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVHalfRaceComponent::ActivateSecondaryPassive  -  '%s': SecondaryRace %d passive activated permanently."),
        *GetNameSafe(GetOwner()),
        static_cast<int32>(SecondaryRace));

    // Notify Blueprint for the Level 15 visual/audio celebration.
    OnSecondaryPassiveActivated(SecondaryRace);

    // Phase 98: trigger a full stat rebuild so the secondary racial modifiers
    // are immediately reflected in GetStatWithModifiers() and any open stat panels.
    // VStatRecalculationSystem is a UGameInstanceSubsystem — same access pattern
    // used by VEquipmentComponent and VEquipmentEnhancementSystem.
    AVBaseCharacter* Owner = Cast<AVBaseCharacter>(GetOwner());
    if (Owner)
    {
        UGameInstance* GI = Owner->GetGameInstance();
        if (UVStatRecalculationSystem* RecalcSys = GI
            ? GI->GetSubsystem<UVStatRecalculationSystem>()
            : nullptr)
        {
            RecalcSys->RecalculateAll(Owner);
        }
    }
}


// =============================================================================
// STAT MODIFIERS
// =============================================================================

void UVHalfRaceComponent::ApplyRacialModifiers(FVCharacterStats& InOutStats) const
{
    // No passives active before character creation completes.
    if (!bIsInitialized)
    {
        return;
    }

    // ── PRIMARY RACE PASSIVES ─────────────────────────────────────────────
    // These are always active after Initialize() is called.
    // Values from VGameConstants.h  -  no inline numbers.
    switch (PrimaryRace)
    {
    case EVRaceType::Rimvael:
        // Ice resistance: flat RES bonus effective against Ice-element damage.
        // The damage formula applies this as a flat RES bonus on all incoming hits.
        // Full elemental resistance routing will be implemented in the damage formula (Phase 13+).
        InOutStats.RES += 8.0f;
        break;

    case EVRaceType::Aethori:
        // Wind stride: flat SPD bonus  -  Aethori act earlier in the ATB queue.
        InOutStats.SPD += 5.0f;
        break;

    case EVRaceType::Maren:
        // Tidal grace: minor resistance bonus (Water resistance + general RES).
        InOutStats.RES += 5.0f;
        break;

    case EVRaceType::Embral:
        // Ashblood base: partial fire damage bonus + partial fire resistance.
        // Full value comes at Ashblood secondary. This is the primary half.
        InOutStats.ATK += InOutStats.ATK * (ValdruunConstants::AshbloodFireDamageBonus * 0.5f);
        break;

    case EVRaceType::Dwarf:
        // Stonemarked base: partial DEF bonus  -  full value comes at half-race secondary.
        InOutStats.DEF += ValdruunConstants::StonemarkedDefenseBonus * 0.5f;
        break;

    case EVRaceType::LuminaeFae:
        // Auric glow: Light resistance (flat RES) + minor max HP bonus.
        InOutStats.RES += 6.0f;
        InOutStats.MaxHP += 20.0f;
        break;

    case EVRaceType::Umbrel:
        // Shadow veil: Shadow resistance (flat RES) + minor evasion (handled in query).
        InOutStats.RES += 7.0f;
        break;

    case EVRaceType::Ferali:
        // Beastkin vigor: flat ATK bonus + minor HP bonus.
        InOutStats.ATK += 6.0f;
        InOutStats.MaxHP += 15.0f;
        break;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRaceComponent::ApplyRacialModifiers  -  Unhandled PrimaryRace %d on '%s'. "
                 "No primary passive applied."),
            static_cast<int32>(PrimaryRace),
            *GetNameSafe(GetOwner()));
        break;
    }

    // ── SECONDARY (HALF-RACE) PASSIVES ────────────────────────────────────
    // Only apply if ActivateSecondaryPassive() has been called (Level 15+).
    if (!bSecondaryPassiveActive)
    {
        return;
    }

    switch (SecondaryRace)
    {
    case EVHalfRaceType::Frostkin:
        // Full Ice immunity  -  adds heavy RES bonus effective against Ice.
        // Replaces the smaller primary Rimvael bonus (additive, so effectively total is higher).
        InOutStats.RES += 20.0f;
        break;

    case EVHalfRaceType::Galeborn:
        // Gale step: full SPD enhancement + first-turn initiative bonus.
        // The extra SPD bonus stacks with the primary Aethori SPD bonus.
        InOutStats.SPD += 8.0f;
        break;

    case EVHalfRaceType::Tidesoul:
        // Phase dodge: physical dodge chance (read via GetDodgeChanceBonus()).
        // No stat modification here  -  handled by the combat resolver's dodge check.
        break;

    case EVHalfRaceType::Ashblood:
        // Full Ashblood: complete fire damage bonus and fire taken reduction.
        // Stacks additively with the primary Embral half-value above.
        InOutStats.ATK += InOutStats.ATK * ValdruunConstants::AshbloodFireDamageBonus;
        // Fire resistance (damage taken reduction) is handled in the damage formula.
        // The -20% received is applied at damage calculation time, not via stats struct.
        break;

    case EVHalfRaceType::Stonemarked:
        // Full Stonemarked: heavy flat DEF bonus.
        // Stacks additively with the primary Dwarf half-value above.
        InOutStats.DEF += ValdruunConstants::StonemarkedDefenseBonus;
        break;

    case EVHalfRaceType::Glimmerborn:
        // Bonus action at full HP  -  handled by HasBonusActionAtFullHP() query.
        // No stat modification here; VCombatComponent reads the query at BeginTurn().
        break;

    case EVHalfRaceType::Veilborn:
        // Shadow step: enhanced Shadow resistance + evasion bonus.
        InOutStats.RES += 14.0f;
        break;

    case EVHalfRaceType::Wildheart:
        // Primal Surge: ATK+25% DEF+25% when HP < 30%.
        // Whether Surge is active depends on current HP, so we check at call time.
        // The calling code must pass current HP percent and check IsPrimalSurgeActive().
        // ApplyRacialModifiers is called from GetStatWithModifiers, which has access to CurrentHP.
        // We apply the bonus here only if the HP condition is met.
        if (GetOwner())
        {
            // Read HP from the owner  -  GetOwner() is AVProtagonist, which has BaseStats.
            // We do a safe cast rather than a hard dependency. If the cast fails, skip.
            if (const AVBaseCharacter* OwnerChar = Cast<AVBaseCharacter>(GetOwner()))
            {
                const float HPPercent = (OwnerChar->BaseStats.MaxHP > 0.0f)
                    ? FMath::Clamp(OwnerChar->BaseStats.CurrentHP / OwnerChar->BaseStats.MaxHP, 0.0f, 1.0f)
                    : 0.0f;

                if (HPPercent < ValdruunConstants::PrimalSurgeTriggerHPPercent)
                {
                    InOutStats.ATK += InOutStats.ATK * ValdruunConstants::PrimalSurgeStatBonus;
                    InOutStats.DEF += InOutStats.DEF * ValdruunConstants::PrimalSurgeStatBonus;
                }
            }
        }
        break;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVHalfRaceComponent::ApplyRacialModifiers  -  Unhandled SecondaryRace %d on '%s'. "
                 "No secondary passive applied."),
            static_cast<int32>(SecondaryRace),
            *GetNameSafe(GetOwner()));
        break;
    }
}


// =============================================================================
// PASSIVE QUERIES
// =============================================================================

float UVHalfRaceComponent::GetDodgeChanceBonus() const
{
    // Tidesoul (Half-Maren) secondary passive: physical dodge chance.
    // Only active if the secondary passive has been activated (Level 15+).
    if (bSecondaryPassiveActive && SecondaryRace == EVHalfRaceType::Tidesoul)
    {
        return ValdruunConstants::TidesoulPhaseDodgeChance;
    }

    // All other races: no dodge bonus.
    return 0.0f;
}

bool UVHalfRaceComponent::HasBonusActionAtFullHP() const
{
    // Glimmerborn (Half-Fae) secondary passive: bonus Quick Action at full HP.
    // VCombatComponent reads this in BeginTurn() to add the extra action slot.
    // The HP-full check is done in VCombatComponent  -  we just report whether
    // the passive is capable of granting the bonus.
    return bSecondaryPassiveActive && SecondaryRace == EVHalfRaceType::Glimmerborn;
}

bool UVHalfRaceComponent::IsPrimalSurgeActive(float CurrentHPPercent) const
{
    // Wildheart (Half-Ferali) secondary passive: Primal Surge.
    // Fires when HP drops below PrimalSurgeTriggerHPPercent (30%).
    if (!bSecondaryPassiveActive || SecondaryRace != EVHalfRaceType::Wildheart)
    {
        return false;
    }

    // Compare against the constant  -  no inline numbers.
    return CurrentHPPercent < ValdruunConstants::PrimalSurgeTriggerHPPercent;
}

EVRaceType UVHalfRaceComponent::GetPrimaryRace() const
{
    return PrimaryRace;
}

EVHalfRaceType UVHalfRaceComponent::GetSecondaryRace() const
{
    return SecondaryRace;
}


// =============================================================================
// QUERY HELPERS
// =============================================================================

bool UVHalfRaceComponent::IsInitialized() const
{
    return bIsInitialized;
}

bool UVHalfRaceComponent::IsSecondaryPassiveActive() const
{
    return bSecondaryPassiveActive;
}

// Phase 79 — Underwater Movement & Tidestone System

bool UVHalfRaceComponent::IsTidesoulActive() const
{
    // Secondary passive must be active (requires Level 15 + ActivateSecondaryPassive())
    // AND the chosen half-race must be Tidesoul.
    return IsSecondaryPassiveActive() && (SecondaryRace == EVHalfRaceType::Tidesoul);
}

bool UVHalfRaceComponent::IsFullMarenRace() const
{
    // Primary race check only — no level gate required.
    // Full Maren protagonists can swim without a Tidestone Amulet.
    return IsInitialized() && (PrimaryRace == EVRaceType::Maren);
}

// Phase 80 — Guided Traversal System

bool UVHalfRaceComponent::IsGalebornActive() const
{
    // Mirrors IsTidesoulActive() exactly — secondary passive must be unlocked
    // (Level 15 + ActivateSecondaryPassive()) AND the half-race must be Galeborn.
    // Used by VTraversalManager::ResolveEffectiveDuration() to apply +30% wind speed.
    return IsSecondaryPassiveActive() && (SecondaryRace == EVHalfRaceType::Galeborn);
}
