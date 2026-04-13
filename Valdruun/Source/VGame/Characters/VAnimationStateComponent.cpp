#include "VAnimationStateComponent.h"

// Phase 33 includes
#include "Core/VGameSpeedManager.h"
#include "Engine/GameInstance.h"

// Phase 60 includes — full definitions needed here (forward-declared in .h)
#include "Characters/VBaseCharacter.h"
#include "Characters/VProtagonist.h"
#include "Characters/VHalfRaceComponent.h"
#include "Combat/VBurstSystem.h"
#include "Combat/VStatusEffectManager.h"
#include "Items/VEquipmentComponent.h"
#include "Items/VEquipmentSlot.h"
#include "Items/VWeaponData.h"
#include "Core/VGameEventDispatcher.h"

// Audio dispatch
#include "Kismet/GameplayStatics.h"

// Constants
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVAnimationStateComponent::UVAnimationStateComponent()
{
    // No per-frame work needed  -  speed changes are driven by delegates, not Tick.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVAnimationStateComponent::BeginPlay()
{
    Super::BeginPlay();

    // ── Phase 60: cache the owner as AVBaseCharacter ──────────────────────────
    // All UpdateFromCharacter() reads go through this pointer. Null means this
    // component was attached to a non-VBaseCharacter actor, which is unexpected
    // but handled gracefully (UpdateFromCharacter becomes a no-op).
    CachedOwner = Cast<AVBaseCharacter>(GetOwner());

    if (!CachedOwner)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: BeginPlay  -  owner is not "
                    "AVBaseCharacter. Animation state updates will be skipped."),
               *GetOwner()->GetName());
    }

    // ── Phase 33: bind VGameSpeedManager ─────────────────────────────────────
    // Cache VGameSpeedManager and bind the speed-changed delegate.
    // We need the Overworld speed from the very first frame so characters moving
    // immediately after level load animate at the correct rate.
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent::BeginPlay  -  GetOwner() returned null. "
                    "Game speed binding skipped."));
        return;
    }

    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: BeginPlay  -  no GameInstance. "
                    "Game speed binding skipped. TimeScale defaults to 1.0."),
               *Owner->GetName());
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: BeginPlay  -  VGameSpeedManager not found. "
                    "TimeScale defaults to 1.0."),
               *Owner->GetName());
        return;
    }

    SpeedMgr->OnGameSpeedChanged.AddDynamic(
        this, &UVAnimationStateComponent::HandleGameSpeedChanged);

    // Apply the current overworld speed immediately so the skeleton starts
    // at the correct rate even before any OnGameSpeedChanged event fires.
    ApplyTimeScale(SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Overworld));
}

void UVAnimationStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind to prevent callbacks on a destroyed component.
    AActor* Owner = GetOwner();
    if (Owner)
    {
        UGameInstance* GI = Owner->GetGameInstance();
        if (GI)
        {
            UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
            if (SpeedMgr)
            {
                SpeedMgr->OnGameSpeedChanged.RemoveDynamic(
                    this, &UVAnimationStateComponent::HandleGameSpeedChanged);
            }
        }
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// SPINE COMPONENT REFERENCE  (Phase 33)
// =============================================================================

void UVAnimationStateComponent::SetSpineComponent(UActorComponent* InSpineComponent)
{
    CachedSpineComponent = InSpineComponent;

    if (!InSpineComponent)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VAnimationStateComponent [%s]: SetSpineComponent  -  null passed. "
                    "Spine component disconnected."),
               *GetOwner()->GetName());
        return;
    }

    // Apply the current time scale immediately so the Spine skeleton
    // starts at the right rate on first SetSpineComponent call.
    ApplyTimeScale(CurrentTimeScale);
}


// =============================================================================
// TIME SCALE  (Phase 33)
// =============================================================================

void UVAnimationStateComponent::SetTimeScaleOverride(float NewTimeScale)
{
    // Clamp to a sane range  -  Spine does not handle negative time scales.
    const float Clamped = FMath::Clamp(NewTimeScale, 0.0f, 10.0f);
    ApplyTimeScale(Clamped);
}

void UVAnimationStateComponent::ApplySpeedManagerTimeScale()
{
    // Re-read the current Overworld effective multiplier and apply it.
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        return;
    }

    ApplyTimeScale(SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Overworld));
}


// =============================================================================
// ANIMATION STATE UPDATE  (Phase 60)
// =============================================================================

void UVAnimationStateComponent::UpdateFromCharacter()
{
    // Guard: cannot update without a valid owner character.
    if (!CachedOwner)
    {
        return;
    }

    // ── 1. Update bIsDead ─────────────────────────────────────────────────────
    // IsAlive() reads CurrentHP and bIsDead on VBaseCharacter.
    // We set bIsDead here so DetermineCurrentState() can check it.
    bIsDead = !CachedOwner->IsAlive();

    // ── 2. Update HP percent ──────────────────────────────────────────────────
    // Blueprint reads HPPercent for low-HP portrait effects and hurt overlays.
    const float MaxHP = CachedOwner->BaseStats.MaxHP;
    if (MaxHP > 0.0f)
    {
        HPPercent = FMath::Clamp(CachedOwner->BaseStats.CurrentHP / MaxHP, 0.0f, 1.0f);
    }
    else
    {
        HPPercent = 0.0f;
    }

    // ── 3. Update burst state ─────────────────────────────────────────────────
    // BurstSystem is a component on AVBaseCharacter — always valid.
    if (CachedOwner->BurstSystem)
    {
        bIsBursting = CachedOwner->BurstSystem->bIsBurstPhaseActive;
    }
    else
    {
        bIsBursting = false;
    }

    // ── 4. Update status effect state ─────────────────────────────────────────
    // Scan the active effects for Stagger. Also record the most recently applied
    // non-Stagger status for Blueprint to use when choosing a Track 2 overlay.
    bIsStaggered   = false;
    MostRecentStatus = EVStatusEffect::None;

    if (CachedOwner->StatusEffectManager)
    {
        const TArray<FVStatusEffectInstance>& ActiveEffects =
            CachedOwner->StatusEffectManager->ActiveEffects;

        for (const FVStatusEffectInstance& Effect : ActiveEffects)
        {
            if (Effect.Type == EVStatusEffect::Stagger)
            {
                bIsStaggered = true;
            }
            else if (Effect.Type != EVStatusEffect::None)
            {
                // Record the last non-Stagger effect as the "most recent" status.
                // Blueprint uses this for the Track 2 overlay animation name.
                MostRecentStatus = Effect.Type;
            }
        }
    }

    // ── 5. Update shadow state ────────────────────────────────────────────────
    // Only AVProtagonist can be a shadow. Companions and enemies are always false.
    if (AVProtagonist* Proto = Cast<AVProtagonist>(CachedOwner))
    {
        bIsShadow = Proto->bIsShadow;
    }
    else
    {
        bIsShadow = false;
    }

    // ── 6. Update equipped weapon type ────────────────────────────────────────
    // Read the primary weapon from VEquipmentComponent. If no weapon is equipped,
    // EquippedWeaponType stays EVWeaponType::None — GetWeaponTypeSuffix() handles
    // that by returning "unarmed".
    if (UVEquipmentComponent* EquipComp =
            CachedOwner->FindComponentByClass<UVEquipmentComponent>())
    {
        if (UVWeaponData* PrimaryWeapon = EquipComp->GetEquippedWeapon(EVEquipmentSlot::PrimaryWeapon))
        {
            EquippedWeaponType = PrimaryWeapon->WeaponType;
        }
        else
        {
            EquippedWeaponType = EVWeaponType::None;
        }
    }

    // ── 7. Update traversal state from VGameEventDispatcher ───────────────────
    // VGameEventDispatcher owns bIsTraversing, bIsUnderwater, and CurrentTraversalType
    // because no individual subsystem previously tracked overworld traversal state.
    if (UGameInstance* GI = CachedOwner->GetGameInstance())
    {
        if (UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>())
        {
            bIsTraversing       = Dispatcher->bIsTraversing;
            bIsUnderwater       = Dispatcher->bIsUnderwater;
            CurrentTraversalType = Dispatcher->CurrentTraversalType;
        }
    }

    // ── 8. Resolve the new state and broadcast if changed ────────────────────
    // DetermineCurrentState() uses the fields we just updated above.
    PreviousState = CurrentState;
    const EVAnimationState NewState = DetermineCurrentState();

    if (NewState != PreviousState)
    {
        CurrentState = NewState;

        // Notify Blueprint of the transition — Blueprint may animate UI or switch
        // portrait border effects.
        OnAnimationStateChanged(CurrentState, PreviousState);

        // Request the looping body animation for the new state on Track 0.
        // Attack, TakeDamage, and other one-shot states are driven directly by
        // Blueprint calling SetAnimation() at the moment of the event — they are
        // NOT resolved here to avoid overwriting a one-shot before it finishes.
        const FString AnimName = GetAnimationNameForState(CurrentState);
        SetAnimation(0, AnimName, /*bLoop=*/true);
    }
}


// =============================================================================
// ANIMATION DISPATCH  (Phase 60)
// =============================================================================

void UVAnimationStateComponent::SetAnimation(int32 Track, const FString& AnimName, bool bLoop)
{
    // Delegate to Blueprint — C++ cannot call Spine methods directly without
    // taking a hard dependency on the Spine plugin module.
    OnSetAnimation(Track, AnimName, bLoop);
}

FString UVAnimationStateComponent::GetAnimationNameForState(EVAnimationState State) const
{
    switch (State)
    {
        // ── Ground states ────────────────────────────────────────────────────

        case EVAnimationState::Idle:
            // Shadow protagonist uses a separate idle animation — a slow, dark drift.
            return bIsShadow ? TEXT("shadow_idle") : TEXT("idle");

        case EVAnimationState::Walk:
            return bIsShadow ? TEXT("shadow_walk") : TEXT("walk");

        case EVAnimationState::Run:
            return TEXT("run");

        case EVAnimationState::CombatStance:
            return TEXT("combat_stance");

        case EVAnimationState::Attack:
            // Animation names embed the weapon type so the Spine rig can play
            // the correct swing motion. Suffix comes from GetWeaponTypeSuffix().
            return TEXT("attack_") + GetWeaponTypeSuffix(EquippedWeaponType);

        case EVAnimationState::CastSpell:
            return TEXT("cast_spell");

        case EVAnimationState::TakeDamage:
            return TEXT("hit_react");

        case EVAnimationState::Stagger:
            return TEXT("stagger");

        case EVAnimationState::Guard:
            return TEXT("guard");

        case EVAnimationState::Death:
            return TEXT("death");

        case EVAnimationState::Victory:
            return TEXT("victory");

        case EVAnimationState::Interact:
            return TEXT("interact");

        case EVAnimationState::Sleep:
            return TEXT("sleep");

        // ── Burst Phase states ───────────────────────────────────────────────

        case EVAnimationState::BurstPhaseEntry:
            return TEXT("burst_start");

        case EVAnimationState::BurstPhaseActive:
            return TEXT("burst_loop");

        case EVAnimationState::BurstPhaseExit:
            return TEXT("burst_end");

        // ── Underwater states ────────────────────────────────────────────────

        case EVAnimationState::SwimIdle:
            return TEXT("swim_idle");

        case EVAnimationState::SwimMove:
            return TEXT("swim_move");

        case EVAnimationState::SwimCombat:
            return TEXT("swim_combat");

        case EVAnimationState::SwimAttack:
            return TEXT("swim_attack_") + GetWeaponTypeSuffix(EquippedWeaponType);

        case EVAnimationState::SwimCast:
            return TEXT("swim_cast");

        case EVAnimationState::SwimHit:
            return TEXT("swim_hit");

        case EVAnimationState::WaterEntry:
            return TEXT("water_entry");

        case EVAnimationState::WaterExit:
            return TEXT("water_exit");

        // ── Traversal states ─────────────────────────────────────────────────

        case EVAnimationState::ClimbUp:
            return TEXT("climb_up");

        case EVAnimationState::ClimbDown:
            return TEXT("climb_down");

        case EVAnimationState::RopeCross:
            return TEXT("rope_cross");

        case EVAnimationState::WindFloat:
            // Galeborn half-race secondary passive plays a faster wind float variant
            // — their Gale Step passive is expressed through animation as well as stats.
            return IsOwnerGaleborn() ? TEXT("wind_float_fast") : TEXT("wind_float");

        case EVAnimationState::LiftRide:
            return TEXT("lift_ride");

        case EVAnimationState::RootClimb:
            return TEXT("root_climb");

        case EVAnimationState::IceLedge:
            return TEXT("ice_ledge");

        case EVAnimationState::ShadowDescend:
            return TEXT("shadow_descend");

        case EVAnimationState::TraversalIdle:
            return TEXT("traversal_idle");

        default:
            UE_LOG(LogTemp, Warning,
                   TEXT("VAnimationStateComponent::GetAnimationNameForState  -  "
                        "unhandled state %d. Falling back to 'idle'."),
                   static_cast<int32>(State));
            return TEXT("idle");
    }
}

FString UVAnimationStateComponent::GetWeaponTypeSuffix(EVWeaponType WeaponType)
{
    // Returns the lowercase suffix appended to attack animation names.
    // Example: EVWeaponType::Longsword → "longsword"
    // These strings must match the Spine animation names exactly as authored.
    switch (WeaponType)
    {
        // Blades
        case EVWeaponType::Longsword:       return TEXT("longsword");
        case EVWeaponType::Greatsword:      return TEXT("greatsword");
        case EVWeaponType::DualBlades:      return TEXT("dual_blades");
        case EVWeaponType::Runesword:       return TEXT("runesword");

        // Ranged
        case EVWeaponType::Shortbow:        return TEXT("shortbow");
        case EVWeaponType::SpiritRifle:     return TEXT("spirit_rifle");
        case EVWeaponType::ThrowingKnives:  return TEXT("throwing_knives");

        // Impact
        case EVWeaponType::WarHammer:       return TEXT("war_hammer");
        case EVWeaponType::BattleAxe:       return TEXT("battle_axe");
        case EVWeaponType::Gauntlets:       return TEXT("gauntlets");

        // Polearms & Staves
        case EVWeaponType::Spear:           return TEXT("spear");
        case EVWeaponType::BattleStaff:     return TEXT("battle_staff");
        case EVWeaponType::OracleStaff:     return TEXT("oracle_staff");

        // Special (mid-game discoverable)
        case EVWeaponType::VoidBlade:       return TEXT("void_blade");
        case EVWeaponType::BoneLance:       return TEXT("bone_lance");

        // No weapon equipped — plays a barehanded animation.
        case EVWeaponType::None:
        default:
            return TEXT("unarmed");
    }
}


// =============================================================================
// SPINE AUDIO EVENT DISPATCH  (Phase 60)
// =============================================================================

void UVAnimationStateComponent::NotifySpineEvent(FName EventName, FName SurfaceName)
{
    // Guard: the sound map must be assigned in the Blueprint defaults.
    // Characters without a sound map simply don't play any SFX — no crash.
    if (!SpineEventSoundMap)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: NotifySpineEvent('%s')  -  "
                    "SpineEventSoundMap is null. Assign a sound map DataAsset in "
                    "the Blueprint defaults."),
               *GetOwner()->GetName(), *EventName.ToString());
        return;
    }

    // Look up the event in the sound map (linear search — maps are kept small, ~10–15 entries).
    const FVSpineEventSoundEntry* Entry =
        SpineEventSoundMap->FindEntry(EventName.ToString());

    if (!Entry)
    {
        // Not every Spine event needs audio — some are used for gameplay triggers.
        // Log at Verbose so it doesn't spam in normal gameplay.
        UE_LOG(LogTemp, Verbose,
               TEXT("VAnimationStateComponent [%s]: NotifySpineEvent('%s')  -  "
                    "no sound entry found for this event. "
                    "This is normal if the event is a gameplay-only signal."),
               *GetOwner()->GetName(), *EventName.ToString());
        return;
    }

    // Choose the sound: prefer surface-specific variants (footsteps) over the
    // default sound pool. Falls back to a random pick if the surface isn't in
    // the surface variant map.
    USoundBase* SoundToPlay = (SurfaceName != NAME_None)
        ? UVSpineEventSoundMap::PickSoundForSurface(*Entry, SurfaceName)
        : UVSpineEventSoundMap::PickRandomSound(*Entry);

    if (!SoundToPlay)
    {
        // All entries in the pool were null — designer has not yet assigned sounds.
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: NotifySpineEvent('%s')  -  "
                    "entry found but all SoundAssets are null. "
                    "Assign sound assets to the map entry in the DataAsset."),
               *GetOwner()->GetName(), *EventName.ToString());
        return;
    }

    // Randomize pitch so rapid repeated events (footsteps, hits) don't feel mechanical.
    const float Pitch = UVSpineEventSoundMap::GetRandomizedPitch(*Entry);

    // Spawn the sound at the character's world location.
    // SpawnSoundAtLocation handles 3D attenuation via AttenuationAsset (null = 2D).
    UGameplayStatics::SpawnSoundAtLocation(
        GetOwner(),
        SoundToPlay,
        GetOwner()->GetActorLocation(),
        FRotator::ZeroRotator,
        Entry->VolumeMultiplier,
        Pitch,
        0.0f,               // StartTime
        Entry->AttenuationAsset
    );
}


// =============================================================================
// PRIVATE HELPERS  (Phase 33)
// =============================================================================

void UVAnimationStateComponent::HandleGameSpeedChanged(
    EVGameSpeedContext Context, float NewMultiplier)
{
    // Only the Overworld context drives animation rate.
    // Combat animations are always 1×  -  turn timing is controlled by
    // VGameSpeedManager::GetTurnTransitionDelay() / GetEnemyActionDelay().
    if (Context != EVGameSpeedContext::Overworld)
    {
        return;
    }

    ApplyTimeScale(NewMultiplier);
}

void UVAnimationStateComponent::ApplyTimeScale(float NewTimeScale)
{
    // Cache the new scale regardless of whether the Spine component is set  -
    // SetSpineComponent() reads CurrentTimeScale on assignment.
    CurrentTimeScale = NewTimeScale;

    // Fire the Blueprint implementable event so the Blueprint subclass can call
    // USpineSkeletonComponent::SetTimeScale(NewTimeScale) on its Spine component.
    // C++ cannot call Spine methods directly without a plugin dependency.
    OnTimeScaleChanged(NewTimeScale);
}


// =============================================================================
// PRIVATE HELPERS  (Phase 60)
// =============================================================================

EVAnimationState UVAnimationStateComponent::DetermineCurrentState() const
{
    // Apply the priority rules documented in EVAnimationState's header comment:
    //
    // 1. Death    — overrides everything
    // 2. Burst    — active burst window (looping state only; Entry/Exit are
    //               one-shots triggered by Blueprint on transitions)
    // 3. Swim/Water — bIsUnderwater == true (non-burst, non-dead)
    // 4. Traversal — bIsTraversing == true (non-underwater)
    // 5. Stagger
    // 6. Guard
    // 7. Walk / Run / Idle — by MovementSpeed threshold

    // ── Priority 1: Death ─────────────────────────────────────────────────────
    if (bIsDead)
    {
        return EVAnimationState::Death;
    }

    // ── Priority 2: Burst Phase ───────────────────────────────────────────────
    if (bIsBursting)
    {
        return EVAnimationState::BurstPhaseActive;
    }

    // ── Priority 3: Underwater ────────────────────────────────────────────────
    if (bIsUnderwater)
    {
        // Distinguish swim move from swim idle by movement speed.
        // The same WalkSpeedThreshold is used — any movement means SwimMove.
        if (MovementSpeed > ValdruunConstants::WalkSpeedThreshold)
        {
            return EVAnimationState::SwimMove;
        }
        return EVAnimationState::SwimIdle;
    }

    // ── Priority 4: Traversal ─────────────────────────────────────────────────
    // Phase 80 expanded this from a 3-case stub to a full switch covering
    // all 8 specific traversal types plus the 4 Phase-59 generic backward-compat
    // values. Every EVTraversalPathType maps to exactly one EVAnimationState.
    if (bIsTraversing)
    {
        switch (CurrentTraversalType)
        {
            // Phase 80 specific path types — each maps to its own animation state.
            case EVTraversalPathType::Climb:         return EVAnimationState::ClimbUp;
            case EVTraversalPathType::Descend:       return EVAnimationState::ClimbDown;
            case EVTraversalPathType::RopeBridge:    return EVAnimationState::RopeCross;
            case EVTraversalPathType::WindCurrent:   return EVAnimationState::WindFloat;
            case EVTraversalPathType::MineLift:      return EVAnimationState::LiftRide;
            case EVTraversalPathType::RootClimb:     return EVAnimationState::RootClimb;
            case EVTraversalPathType::IceLedge:      return EVAnimationState::IceLedge;
            case EVTraversalPathType::ShadowDescend: return EVAnimationState::ShadowDescend;

            // Phase 59 backward-compat generic values — map to closest equivalent.
            case EVTraversalPathType::Climbing:      return EVAnimationState::ClimbUp;
            case EVTraversalPathType::Aerial:        return EVAnimationState::WindFloat;

            case EVTraversalPathType::Standard:
            default:                                 return EVAnimationState::TraversalIdle;
        }
    }

    // ── Priority 5: Stagger ───────────────────────────────────────────────────
    if (bIsStaggered)
    {
        return EVAnimationState::Stagger;
    }

    // ── Priority 6: Guard ─────────────────────────────────────────────────────
    if (bIsGuarding)
    {
        return EVAnimationState::Guard;
    }

    // ── Priority 7: Movement-based ground states ──────────────────────────────
    // Run and Walk share animation names with a speed threshold gate.
    // Idle is the default when standing still (MovementSpeed near zero).
    if (MovementSpeed > ValdruunConstants::RunSpeedThreshold)
    {
        return EVAnimationState::Run;
    }
    if (MovementSpeed > ValdruunConstants::WalkSpeedThreshold)
    {
        return EVAnimationState::Walk;
    }

    return EVAnimationState::Idle;
}

bool UVAnimationStateComponent::IsOwnerGaleborn() const
{
    // Only AVProtagonist has a VHalfRaceComponent — companions and enemies always
    // return false. The WindFloat Galeborn variant is a protagonist-only feature.
    if (!CachedOwner)
    {
        return false;
    }

    const AVProtagonist* Proto = Cast<AVProtagonist>(CachedOwner);
    if (!Proto)
    {
        return false;
    }

    const UVHalfRaceComponent* HalfRace =
        Proto->FindComponentByClass<UVHalfRaceComponent>();
    if (!HalfRace || !HalfRace->IsInitialized())
    {
        return false;
    }

    // Galeborn secondary passive must be active (unlocks at Level 15).
    // Before Lv15, even a Galeborn-lineage character uses the standard wind_float.
    return HalfRace->GetSecondaryRace() == EVHalfRaceType::Galeborn
        && HalfRace->IsSecondaryPassiveActive();
}
