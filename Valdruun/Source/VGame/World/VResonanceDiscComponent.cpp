#include "World/VResonanceDiscComponent.h"
#include "World/VNullAnchorManager.h"
#include "World/VNullAnchorActor.h"
#include "World/VLeyLineSubsystem.h"
#include "Items/VInventoryComponent.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVResonanceDiscComponent::UVResonanceDiscComponent()
{
    // Tick is disabled — all per-frame work is handled by timers (ProximityCheckTimer
    // and PulseBeepTimer). This avoids per-frame overhead for a component that only
    // needs to update 4× per second at most.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// ACTOR COMPONENT LIFECYCLE
// =============================================================================

void UVResonanceDiscComponent::BeginPlay()
{
    Super::BeginPlay();

    // Attempt to auto-bind to the owning protagonist's inventory component.
    // If the inventory is present and has discs at start, begin proximity checking.
    // Blueprint should also call RefreshDiscCount() after load to ensure sync
    // with any save-restored disc count.
    UVInventoryComponent* Inventory = GetOwner()
        ? GetOwner()->FindComponentByClass<UVInventoryComponent>()
        : nullptr;

    if (Inventory)
    {
        RefreshDiscCount(Inventory);
    }
}

void UVResonanceDiscComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Always clear timers on destroy — prevents callbacks into a dead component.
    StopAllTimers();
    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// DISC INVENTORY TRACKING
// =============================================================================

void UVResonanceDiscComponent::RefreshDiscCount(UVInventoryComponent* OwnerInventory)
{
    if (!OwnerInventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceDiscComponent::RefreshDiscCount — null inventory passed."));
        return;
    }

    const int32 NewCount = OwnerInventory->GetItemCount(
        ValdruunConstants::ResonanceDiscItemID);

    // Only fire the BIE and adjust timers if the count actually changed.
    if (NewCount == CachedDiscCount)
    {
        return;
    }

    const int32 OldCount = CachedDiscCount;
    CachedDiscCount = NewCount;

    // Notify Blueprint of the disc count change for HUD updates.
    OnDiscCountChanged(CachedDiscCount);

    // Manage proximity timer lifecycle as disc count crosses the zero boundary.
    if (OldCount == 0 && CachedDiscCount > 0)
    {
        // First disc acquired — start proximity scanning and pulse.
        StartProximityTimer();

        // Immediately re-evaluate ley line glow for the current zone.
        // (Zone may already be corrupted; the player just picked up a disc.)
        if (CurrentZoneNullriftLevel > ValdruunConstants::ResonanceDiscLeyLineGlowThreshold)
        {
            OnLeyLineGlowChanged(true, CurrentZoneNullriftLevel);
        }
    }
    else if (OldCount > 0 && CachedDiscCount == 0)
    {
        // Last disc lost — stop all sensory feedback immediately.
        StopAllTimers();
        CurrentPulseIntensity = 0.0f;
        NearestAnchorID       = NAME_None;
        bCurrentlyRevealing   = false;
        bNearVeilGate         = false;

        // Deactivate ley line glow (no disc = no resonance sensitivity).
        OnLeyLineGlowChanged(false, 0.0f);
    }
}


// =============================================================================
// ZONE STATE
// =============================================================================

void UVResonanceDiscComponent::SetNearVeilGate(bool bNear)
{
    // No-op if no disc — component is silent without a disc.
    if (CachedDiscCount == 0)
    {
        bNearVeilGate = false;
        return;
    }

    const bool bWasNear = bNearVeilGate;
    bNearVeilGate = bNear;

    if (bNear && !bWasNear)
    {
        // Entering a Veil Gate zone: fire an immediate pulse and set the timer
        // to the fastest interval. The urgency is intentional — a Veil Gate is
        // an existential threat, more so than a mere Null Anchor.
        OnVeilGatePulse();
        SetPulseInterval(ValdruunConstants::ResonanceDiscPulseIntervalClose);
    }
    else if (!bNear && bWasNear)
    {
        // Leaving the Veil Gate zone: restore normal proximity-based pulsing.
        // If there's an anchor in range, resume its interval; otherwise stop.
        if (CurrentPulseIntensity > 0.0f)
        {
            SetPulseInterval(ComputePulseInterval(CurrentPulseIntensity));
        }
        else
        {
            // No anchor in range — let CheckProximity manage the timer state.
            SetPulseInterval(0.0f);
        }
    }
}

void UVResonanceDiscComponent::OnZoneChanged(FName NewZoneID)
{
    // Look up the zone's Nullrift level and update ley line glow state.
    // Ley line glow does not require a specific actor to be nearby — it responds
    // to the zone-wide corruption level that the disc can sense through the network.
    UVLeyLineSubsystem* LeyLine = GetLeyLineSubsystem();

    float NewNullriftLevel = 0.0f;
    if (LeyLine)
    {
        NewNullriftLevel = LeyLine->GetZoneNullriftLevel(NewZoneID);
    }

    const float OldLevel = CurrentZoneNullriftLevel;
    CurrentZoneNullriftLevel = NewNullriftLevel;

    if (CachedDiscCount == 0)
    {
        // No disc — glow is always off regardless of zone corruption.
        return;
    }

    const bool bWasGlowing = OldLevel > ValdruunConstants::ResonanceDiscLeyLineGlowThreshold;
    const bool bNowGlowing = NewNullriftLevel > ValdruunConstants::ResonanceDiscLeyLineGlowThreshold;

    if (bNowGlowing != bWasGlowing)
    {
        // State changed — fire the BIE so Blueprint transitions the glow effect.
        OnLeyLineGlowChanged(bNowGlowing, bNowGlowing ? NewNullriftLevel : 0.0f);
    }
    else if (bNowGlowing)
    {
        // Still glowing but intensity changed (e.g. moved from Stage 1 to Stage 2 zone).
        OnLeyLineGlowChanged(true, NewNullriftLevel);
    }
}


// =============================================================================
// TIMER CALLBACKS
// =============================================================================

void UVResonanceDiscComponent::CheckProximity()
{
    // No disc → nothing to sense. Timer should not be running but guard anyway.
    if (CachedDiscCount == 0)
    {
        StopAllTimers();
        return;
    }

    // ── Find the nearest Null Anchor in the world ────────────────────────────
    AVNullAnchorActor* NearestActor = nullptr;
    float Distance = MAX_flt;
    FindNearestAnchor(NearestActor, Distance);

    // ── Compute pulse intensity from distance ─────────────────────────────────
    float NewIntensity = 0.0f;
    FName NewAnchorID  = NAME_None;

    if (NearestActor && Distance < ValdruunConstants::ResonanceDiscAnchorPulseRadius)
    {
        // Intensity scales linearly: 1.0 at the anchor, 0.0 at the pulse radius edge.
        NewIntensity = 1.0f
            - (Distance / ValdruunConstants::ResonanceDiscAnchorPulseRadius);
        NewIntensity = FMath::Clamp(NewIntensity, 0.0f, 1.0f);
        NewAnchorID  = NearestActor->AnchorID;
    }

    // ── Check minimap reveal radius ───────────────────────────────────────────
    // If we are inside the reveal radius, fire OnAnchorMinimapReveal so Blueprint
    // can add the pin. Blueprint is responsible for deduplication.
    const bool bNowRevealing = NearestActor
        && Distance < ValdruunConstants::ResonanceDiscMinimapRevealRadius;

    if (bNowRevealing)
    {
        OnAnchorMinimapReveal(NewAnchorID);
    }
    bCurrentlyRevealing = bNowRevealing;

    // ── Update state and adjust pulse timer ───────────────────────────────────
    NearestAnchorID     = NewAnchorID;
    CurrentPulseIntensity = NewIntensity;

    // Veil Gate overrides anchor-based pulsing — do not change the interval
    // while inside a Veil Gate zone; SetNearVeilGate manages that.
    if (!bNearVeilGate)
    {
        if (NewIntensity > 0.0f)
        {
            SetPulseInterval(ComputePulseInterval(NewIntensity));
        }
        else
        {
            // No anchor in range — stop the pulse beat timer.
            SetPulseInterval(0.0f);
        }
    }
}

void UVResonanceDiscComponent::FirePulseBeat()
{
    // This timer fires even if intensity drops to zero between proximity checks.
    // Guard to prevent a stale beat from firing after the anchor leaves range.
    if (CachedDiscCount == 0)
    {
        return;
    }

    // Fire the main disc pulse — Blueprint drives sprite + audio.
    if (CurrentPulseIntensity > 0.0f)
    {
        OnDiscPulse(CurrentPulseIntensity);
    }

    // If inside a Veil Gate zone, also fire the gate-specific pulse.
    // Veil Gate pulse co-fires with the main beat — one event, two responses.
    if (bNearVeilGate)
    {
        OnVeilGatePulse();
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVResonanceDiscComponent::FindNearestAnchor(AVNullAnchorActor*& OutNearestActor,
                                                  float& OutDistance) const
{
    OutNearestActor = nullptr;
    OutDistance     = MAX_flt;

    const UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Collect all placed AVNullAnchorActors in the current level.
    // This is an O(n) scan where n = number of anchor actors (max 9 in the game).
    // At 4 calls per second the cost is negligible.
    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsOfClass(World, AVNullAnchorActor::StaticClass(), FoundActors);

    const FVector OwnerLocation = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;

    for (AActor* Actor : FoundActors)
    {
        AVNullAnchorActor* AnchorActor = Cast<AVNullAnchorActor>(Actor);
        if (!AnchorActor)
        {
            continue;
        }

        const float Dist = FVector::Dist(OwnerLocation, AnchorActor->GetActorLocation());
        if (Dist < OutDistance)
        {
            OutDistance     = Dist;
            OutNearestActor = AnchorActor;
        }
    }
}

void UVResonanceDiscComponent::SetPulseInterval(float Interval)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (Interval <= 0.0f || CachedDiscCount == 0)
    {
        // Stop the pulse beat timer — nothing to pulse.
        World->GetTimerManager().ClearTimer(PulseBeepTimer);
        return;
    }

    // SetTimer with bLoop=true at the new interval. If the handle is already
    // set, this replaces the existing timer seamlessly. Using looping timers
    // avoids manual re-scheduling inside FirePulseBeat.
    World->GetTimerManager().SetTimer(
        PulseBeepTimer,
        this,
        &UVResonanceDiscComponent::FirePulseBeat,
        Interval,
        /*bLoop=*/ true,
        /*FirstDelay=*/ Interval);
}

float UVResonanceDiscComponent::ComputePulseInterval(float Intensity) const
{
    // Intensity = 0.0 → far interval (slow, subtle background cue).
    // Intensity = 1.0 → close interval (fast, urgent "you are on the anchor" signal).
    // Linear lerp between the two constants from VGameConstants.
    if (Intensity <= 0.0f)
    {
        return 0.0f;  // Caller should stop the timer.
    }
    return FMath::Lerp(ValdruunConstants::ResonanceDiscPulseIntervalFar,
                       ValdruunConstants::ResonanceDiscPulseIntervalClose,
                       Intensity);
}

void UVResonanceDiscComponent::StartProximityTimer()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Repeating timer at 4Hz — frequent enough to feel responsive as the player
    // walks toward an anchor, cheap enough not to impact frame time.
    World->GetTimerManager().SetTimer(
        ProximityCheckTimer,
        this,
        &UVResonanceDiscComponent::CheckProximity,
        ValdruunConstants::ResonanceDiscProximityCheckInterval,
        /*bLoop=*/ true,
        /*FirstDelay=*/ ValdruunConstants::ResonanceDiscProximityCheckInterval);
}

void UVResonanceDiscComponent::StopAllTimers()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    World->GetTimerManager().ClearTimer(ProximityCheckTimer);
    World->GetTimerManager().ClearTimer(PulseBeepTimer);
}

UVNullAnchorManager* UVResonanceDiscComponent::GetNullAnchorManager() const
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    UGameInstance* GI = World->GetGameInstance();
    if (!GI)
    {
        return nullptr;
    }

    return GI->GetSubsystem<UVNullAnchorManager>();
}

UVLeyLineSubsystem* UVResonanceDiscComponent::GetLeyLineSubsystem() const
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    UGameInstance* GI = World->GetGameInstance();
    if (!GI)
    {
        return nullptr;
    }

    return GI->GetSubsystem<UVLeyLineSubsystem>();
}
