// VUnderwaterMovementComponent.cpp
// Manages underwater movement state, eligibility, speed scaling, and
// dispatcher notification for AVProtagonist and AVCompanion characters.
// GDD reference: Phase 79 — Underwater Movement & Tidestone System

#include "World/VUnderwaterMovementComponent.h"
#include "Characters/VHalfRaceComponent.h"
#include "Items/VEquipmentComponent.h"
#include "Core/VGameEventDispatcher.h"
#include "Characters/VProtagonist.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VGameConstants.h"

UVUnderwaterMovementComponent::UVUnderwaterMovementComponent()
{
    // We do not need per-frame ticking — all state changes are event-driven
    // (OnEnterUnderwater / OnExitUnderwater called by VUnderwaterZoneComponent).
    PrimaryComponentTick.bCanEverTick = false;
}

void UVUnderwaterMovementComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache component references on the owning actor.
    // VHalfRaceComponent is only present on AVProtagonist (not companions or enemies),
    // so this may be null — all callers guard for null.
    CachedHalfRaceComp = GetOwner()->FindComponentByClass<UVHalfRaceComponent>();

    // VEquipmentComponent is present on both AVProtagonist and AVCompanion.
    CachedEquipmentComp = GetOwner()->FindComponentByClass<UVEquipmentComponent>();
}

void UVUnderwaterMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // If the actor is destroyed mid-dive, restore walk speed to avoid polluting
    // the CharacterMovementComponent of any actor that gets re-used.
    if (bIsUnderwater)
    {
        ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
        if (IsValid(OwnerChar) && OwnerChar->GetCharacterMovement()
            && CachedPreWaterWalkSpeed > 0.0f)
        {
            OwnerChar->GetCharacterMovement()->MaxWalkSpeed = CachedPreWaterWalkSpeed;
        }
    }

    Super::EndPlay(EndPlayReason);
}

// ─────────────────────────────────────────────────────────────────────────────
// ELIGIBILITY QUERIES
// ─────────────────────────────────────────────────────────────────────────────

bool UVUnderwaterMovementComponent::CheckUnderwaterEligibility() const
{
    // Seriva Thal (identified by companion actor name) has Fluid Body passive —
    // she always follows without any item or racial requirement.
    // The name-based check is a fallback; BP_VCompanion_SerivaThal can override
    // SerivaThalCompanionID in class defaults.
    if (GetOwner()->GetName().Contains(SerivaThalCompanionID.ToString()))
    {
        return true;
    }

    // bForcedEligible is set on companions when the protagonist has Tidesoul active.
    // The protagonist's VUnderwaterMovementComponent never has this set — it uses
    // IsTidesoulActive() directly (see below).
    if (bForcedEligible)
    {
        return true;
    }

    // Full Maren primary race (no level gate) — aquatic heritage, always eligible.
    if (IsValid(CachedHalfRaceComp) && CachedHalfRaceComp->IsFullMarenRace())
    {
        return true;
    }

    // Tidesoul secondary racial passive — active at Lv15+.
    if (IsValid(CachedHalfRaceComp) && CachedHalfRaceComp->IsTidesoulActive())
    {
        return true;
    }

    // Tidestone Amulet equipped in the Accessory slot (either legacy VItemData
    // or Phase 77 VArmorData path — HasTidestoneEquipped checks both).
    if (IsValid(CachedEquipmentComp) && CachedEquipmentComp->HasTidestoneEquipped())
    {
        return true;
    }

    return false;
}

float UVUnderwaterMovementComponent::GetUnderwaterSpeedMultiplier() const
{
    // Seriva Thal — Fluid Body passive, no movement penalty underwater.
    if (GetOwner()->GetName().Contains(SerivaThalCompanionID.ToString()))
    {
        return 1.0f;
    }

    // Full Maren primary race — 110% swim speed.
    if (IsValid(CachedHalfRaceComp) && CachedHalfRaceComp->IsFullMarenRace())
    {
        return ValdruunConstants::UnderwaterMovementSpeedMaren;
    }

    // Tidesoul secondary passive — 100% (no penalty), active at Lv15+.
    if (IsValid(CachedHalfRaceComp) && CachedHalfRaceComp->IsTidesoulActive())
    {
        return ValdruunConstants::UnderwaterMovementSpeedTidesoul;
    }

    // Tidestone Amulet or bForcedEligible (protagonist's Tidesoul bubble for companions) —
    // 80% of standard walk speed.
    return ValdruunConstants::UnderwaterMovementSpeedMultiplier;
}

// ─────────────────────────────────────────────────────────────────────────────
// STATE TRANSITIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVUnderwaterMovementComponent::OnEnterUnderwater()
{
    // Redundancy guard — VUnderwaterZoneComponent should check eligibility before
    // calling this, but we guard anyway to prevent double-enter state corruption.
    if (bIsUnderwater)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[VUnderwaterMovementComponent] OnEnterUnderwater called but already underwater on %s — ignoring."),
            *GetOwner()->GetName());
        return;
    }

    bIsUnderwater = true;

    // Scale MaxWalkSpeed by the tier-appropriate multiplier.
    // We cache the pre-water value so we can restore it exactly on exit —
    // avoid multiplying back because floating-point drift would accumulate.
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (IsValid(OwnerChar) && IsValid(OwnerChar->GetCharacterMovement()))
    {
        CachedPreWaterWalkSpeed = OwnerChar->GetCharacterMovement()->MaxWalkSpeed;
        OwnerChar->GetCharacterMovement()->MaxWalkSpeed *= GetUnderwaterSpeedMultiplier();
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[VUnderwaterMovementComponent] OnEnterUnderwater: could not get CharacterMovement on %s — speed not scaled."),
            *GetOwner()->GetName());
    }

    // Notify the global event dispatcher. Only the protagonist sets the flag —
    // the animation state system reads bIsUnderwater from the dispatcher to know
    // whether to play swim animations, and it should be driven by the protagonist.
    if (Cast<AVProtagonist>(GetOwner()))
    {
        UGameInstance* GI = GetWorld()->GetGameInstance();
        if (IsValid(GI))
        {
            if (UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>())
            {
                Dispatcher->bIsUnderwater = true;
            }
        }
    }

    // Blueprint binds to this for post-process and one-shot Spine animations.
    OnUnderwaterStateChanged.Broadcast(true);

    UE_LOG(LogTemp, Log, TEXT("[VUnderwaterMovementComponent] %s entered underwater state. SpeedMultiplier=%.2f"),
        *GetOwner()->GetName(), GetUnderwaterSpeedMultiplier());
}

void UVUnderwaterMovementComponent::OnExitUnderwater()
{
    // Redundancy guard — prevents double-exit which would corrupt CachedPreWaterWalkSpeed.
    if (!bIsUnderwater)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[VUnderwaterMovementComponent] OnExitUnderwater called but not underwater on %s — ignoring."),
            *GetOwner()->GetName());
        return;
    }

    bIsUnderwater = false;

    // Restore the pre-water MaxWalkSpeed exactly.
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (IsValid(OwnerChar) && IsValid(OwnerChar->GetCharacterMovement())
        && CachedPreWaterWalkSpeed > 0.0f)
    {
        OwnerChar->GetCharacterMovement()->MaxWalkSpeed = CachedPreWaterWalkSpeed;
        CachedPreWaterWalkSpeed = 0.0f;
    }

    // Only the protagonist clears the global dispatcher flag — companions do not
    // own the global state. If a companion exits water while the protagonist is
    // still submerged, the flag must stay true.
    if (Cast<AVProtagonist>(GetOwner()))
    {
        UGameInstance* GI = GetWorld()->GetGameInstance();
        if (IsValid(GI))
        {
            if (UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>())
            {
                Dispatcher->bIsUnderwater = false;
            }
        }
    }

    OnUnderwaterStateChanged.Broadcast(false);

    UE_LOG(LogTemp, Log, TEXT("[VUnderwaterMovementComponent] %s exited underwater state."),
        *GetOwner()->GetName());
}

// ─────────────────────────────────────────────────────────────────────────────
// UNDERWATER COMBAT QUERY
// ─────────────────────────────────────────────────────────────────────────────

float UVUnderwaterMovementComponent::GetUnderwaterElementModifier(EVElementType Element) const
{
    // If the character is not currently underwater, no modifiers apply.
    // Blueprint battle manager only calls this when bIsUnderwater is true,
    // but we guard here so the function is safe to call unconditionally.
    if (!bIsUnderwater)
    {
        return 0.0f;
    }

    // Additive modifiers applied to (BaseDamage × ElementMultiplier) before
    // the weather modifier is added. See VDamageCalculator for the full formula.
    switch (Element)
    {
        case EVElementType::Fire:
            // Water douses flames — significant penalty.
            return ValdruunConstants::UnderwaterFireDamageModifier;    // -0.40

        case EVElementType::Water:
            // Water magic is empowered in its native medium.
            return ValdruunConstants::UnderwaterWaterDamageModifier;   // +0.30

        case EVElementType::Ice:
            // Ice partially dampened — less effective than open air.
            return ValdruunConstants::UnderwaterIceDamageModifier;     // -0.20

        case EVElementType::Air:
            // Compressed air underwater causes pressure-wave bonus damage.
            return ValdruunConstants::UnderwaterAirDamageModifier;     // +0.20

        default:
            // Earth, Light, Shadow, Null — unaffected by being underwater.
            return 0.0f;
    }
}
