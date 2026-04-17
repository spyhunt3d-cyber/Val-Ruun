#include "Combat/VEnvironmentalHazardSystem.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VStatusEffectManager.h"
#include "VGameConstants.h"
#include "Math/UnrealMathUtility.h"

using namespace ValdruunConstants;

// Percentage of MaxHP dealt as Null damage by VoidCrack hazards each turn.
static constexpr float VoidCrackDamagePct = 0.05f;

// ─── Lifecycle ─────────────────────────────────────────────────────────────────

void UVEnvironmentalHazardSystem::InitializeHazards(
    const TArray<FVHazardZone>& Zones,
    UObject* WorldContext)
{
    HazardZones = Zones;
    CachedWorldContext = WorldContext;

    UE_LOG(LogTemp, Log, TEXT("[VEnvironmentalHazardSystem] Initialized with %d hazard zones."),
           Zones.Num());
}

void UVEnvironmentalHazardSystem::Shutdown()
{
    HazardZones.Empty();
    CachedWorldContext.Reset();

    UE_LOG(LogTemp, Log, TEXT("[VEnvironmentalHazardSystem] Shutdown."));
}

// ─── Turn Integration ──────────────────────────────────────────────────────────

void UVEnvironmentalHazardSystem::NotifyTurnStarted(
    AVBaseCharacter* Character,
    UVStatusEffectManager* StatusManager)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnvironmentalHazardSystem] NotifyTurnStarted: null character."));
        return;
    }

    // Iterate all active zones and apply their effect if the character is inside.
    for (const FVHazardZone& Zone : HazardZones)
    {
        if (!Zone.bIsActive) { continue; }
        if (!IsCharacterInZone(Character, Zone)) { continue; }

        const bool bApplied = ApplyHazardEffect(Character, Zone, StatusManager);

        UE_LOG(LogTemp, Log,
               TEXT("[VEnvironmentalHazardSystem] %s in zone %s (%s). Effect applied: %s"),
               *Character->GetName(),
               *Zone.ZoneID.ToString(),
               *UEnum::GetValueAsString(Zone.HazardType),
               bApplied ? TEXT("Yes") : TEXT("No"));

        OnHazardTriggered.Broadcast(Character, Zone.HazardType, bApplied);
    }
}

// ─── Zone Management ───────────────────────────────────────────────────────────

void UVEnvironmentalHazardSystem::RegisterHazardZone(const FVHazardZone& Zone)
{
    // Replace an existing zone with the same ID, or append a new one.
    const int32 ExistingIdx = HazardZones.IndexOfByPredicate([&Zone](const FVHazardZone& Z)
    {
        return Z.ZoneID == Zone.ZoneID;
    });

    if (ExistingIdx != INDEX_NONE)
    {
        HazardZones[ExistingIdx] = Zone;
    }
    else
    {
        HazardZones.Add(Zone);
    }

    UE_LOG(LogTemp, Log, TEXT("[VEnvironmentalHazardSystem] Registered hazard zone: %s"),
           *Zone.ZoneID.ToString());
}

void UVEnvironmentalHazardSystem::DeactivateHazardZone(FName ZoneID)
{
    for (FVHazardZone& Zone : HazardZones)
    {
        if (Zone.ZoneID == ZoneID)
        {
            Zone.bIsActive = false;
            UE_LOG(LogTemp, Log, TEXT("[VEnvironmentalHazardSystem] Deactivated zone: %s"),
                   *ZoneID.ToString());
            return;
        }
    }
    UE_LOG(LogTemp, Warning, TEXT("[VEnvironmentalHazardSystem] Zone not found to deactivate: %s"),
           *ZoneID.ToString());
}

void UVEnvironmentalHazardSystem::UpdateHazardZonePosition(FName ZoneID, const FVector& NewCenter)
{
    for (FVHazardZone& Zone : HazardZones)
    {
        if (Zone.ZoneID == ZoneID)
        {
            Zone.Center = NewCenter;
            return;
        }
    }
}

// ─── Queries ───────────────────────────────────────────────────────────────────

bool UVEnvironmentalHazardSystem::IsCharacterInHazard(AVBaseCharacter* Character) const
{
    if (!Character) { return false; }

    for (const FVHazardZone& Zone : HazardZones)
    {
        if (Zone.bIsActive && IsCharacterInZone(Character, Zone)) { return true; }
    }
    return false;
}

TArray<FVHazardZone> UVEnvironmentalHazardSystem::GetHazardsContaining(
    AVBaseCharacter* Character) const
{
    TArray<FVHazardZone> Result;
    if (!Character) { return Result; }

    for (const FVHazardZone& Zone : HazardZones)
    {
        if (Zone.bIsActive && IsCharacterInZone(Character, Zone))
        {
            Result.Add(Zone);
        }
    }
    return Result;
}

bool UVEnvironmentalHazardSystem::IsCharacterInResonanceChamber(AVBaseCharacter* Character) const
{
    if (!Character) { return false; }

    for (const FVHazardZone& Zone : HazardZones)
    {
        if (Zone.bIsActive
            && Zone.HazardType == EVHazardType::ResonanceChamber
            && IsCharacterInZone(Character, Zone))
        {
            return true;
        }
    }
    return false;
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

bool UVEnvironmentalHazardSystem::IsCharacterInZone(
    AVBaseCharacter* Character,
    const FVHazardZone& Zone) const
{
    if (!Character) { return false; }

    // Flat XY distance check — same approach as VNPCNavigationComponent arrival detection.
    const FVector CharLoc = Character->GetActorLocation();
    const float DistSq2D  = FVector::DistSquaredXY(CharLoc, Zone.Center);
    return DistSq2D <= FMath::Square(Zone.Radius);
}

bool UVEnvironmentalHazardSystem::ApplyHazardEffect(
    AVBaseCharacter* Character,
    const FVHazardZone& Zone,
    UVStatusEffectManager* StatusManager)
{
    if (!Character) { return false; }

    switch (Zone.HazardType)
    {
        case EVHazardType::LeyWeb:
        {
            // 30% chance to Stun for 1 turn.
            if (FMath::FRand() <= HazardLeyWebStunChance)
            {
                if (StatusManager)
                {
                    StatusManager->ApplyEffect(EVStatusEffect::Stun, nullptr);   // Environmental — no instigator
                }
                return true;
            }
            return false;
        }

        case EVHazardType::NullLabyrinth:
        {
            // Always add 1 NullriftStack.
            if (StatusManager)
            {
                StatusManager->ApplyEffect(EVStatusEffect::NullriftStack, nullptr);   // Environmental
            }
            return true;
        }

        case EVHazardType::ResonanceChamber:
        {
            // No status effect — damage bonus is read by VDamageCalculator via
            // IsCharacterInResonanceChamber(). We still return true to log the trigger.
            return true;
        }

        case EVHazardType::FireTerrain:
        {
            if (StatusManager)
            {
                StatusManager->ApplyEffect(EVStatusEffect::Burn, nullptr);   // Environmental
            }
            return true;
        }

        case EVHazardType::IceTerrain:
        {
            if (StatusManager)
            {
                StatusManager->ApplyEffect(EVStatusEffect::Slow, nullptr);   // Environmental
            }
            return true;
        }

        case EVHazardType::NullriftPatch:
        {
            // 50% chance to add 1 NullriftStack.
            if (FMath::FRand() <= HazardNullPatchStackChance)
            {
                if (StatusManager)
                {
                    StatusManager->ApplyEffect(EVStatusEffect::NullriftStack, nullptr);   // Environmental
                }
                return true;
            }
            return false;
        }

        case EVHazardType::VoidCrack:
        {
            // Deals 5% of MaxHP as Null damage directly.
            ApplyVoidCrackDamage(Character);
            return true;
        }

        default:
        {
            UE_LOG(LogTemp, Warning, TEXT("[VEnvironmentalHazardSystem] Unknown hazard type: %d"),
                   static_cast<int32>(Zone.HazardType));
            return false;
        }
    }
}

void UVEnvironmentalHazardSystem::ApplyVoidCrackDamage(AVBaseCharacter* Character)
{
    if (!Character) { return; }

    const float Damage = FMath::Max(1.0f, Character->BaseStats.MaxHP * VoidCrackDamagePct);
    Character->BaseStats.CurrentHP = FMath::Max(0.0f, Character->BaseStats.CurrentHP - Damage);

    UE_LOG(LogTemp, Log,
           TEXT("[VEnvironmentalHazardSystem] VoidCrack dealt %.0f Null damage to %s."),
           Damage, *Character->GetName());
}
