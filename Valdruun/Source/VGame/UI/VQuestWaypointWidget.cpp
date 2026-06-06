// VQuestWaypointWidget.cpp
//
// See VQuestWaypointWidget.h for full design notes.
//
// Phase 107 — Quest Waypoint System

#include "VQuestWaypointWidget.h"

// Subsystem we query for waypoint data
#include "World/VQuestWaypointSubsystem.h"

// Zone tracking — used to compare protagonist zone vs. waypoint zone
#include "World/VZoneManager.h"

// Constants — WaypointArrowUpdateInterval, WaypointCompassWidgetZOrder
#include "VGameConstants.h"

// Actor iteration to find the protagonist's location for angle computation
#include "Characters/VProtagonist.h"
#include "EngineUtils.h"

// Timer management
#include "TimerManager.h"


// ─────────────────────────────────────────────────────────────────────────────
// CONSTRUCT / DESTRUCT
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the waypoint subsystem so TickCompassUpdate() doesn't traverse
    // the subsystem tree on every tick.
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedWaypointSubsystem = GI->GetSubsystem<UVQuestWaypointSubsystem>();
    }

    if (!CachedWaypointSubsystem)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VQuestWaypointWidget] VQuestWaypointSubsystem not found — "
            "compass will not display objective directions."));
        return;
    }

    // Bind to the subsystem's delegates so we get notified of waypoint changes
    // and proximity events without polling.
    CachedWaypointSubsystem->OnActiveWaypointChanged.AddDynamic(
        this, &UVQuestWaypointWidget::HandleActiveWaypointChanged);

    CachedWaypointSubsystem->OnWaypointProximityReached.AddDynamic(
        this, &UVQuestWaypointWidget::HandleProximityReached);

    // If a waypoint is already active when this widget is constructed
    // (e.g. loaded from save mid-quest), initialize the display immediately.
    if (CachedWaypointSubsystem->HasActiveWaypoint())
    {
        HandleActiveWaypointChanged(
            CachedWaypointSubsystem->GetActiveWaypointID(),
            CachedWaypointSubsystem->GetActiveWaypointZoneID());
    }
    else
    {
        // No active waypoint — hide compass.
        OnWaypointHidden();
    }
}

void UVQuestWaypointWidget::NativeDestruct()
{
    // Stop the update timer and unbind delegates on removal.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(CompassUpdateTimerHandle);
    }

    if (CachedWaypointSubsystem)
    {
        CachedWaypointSubsystem->OnActiveWaypointChanged.RemoveDynamic(
            this, &UVQuestWaypointWidget::HandleActiveWaypointChanged);
        CachedWaypointSubsystem->OnWaypointProximityReached.RemoveDynamic(
            this, &UVQuestWaypointWidget::HandleProximityReached);
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// COMPASS UPDATE TICK
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointWidget::TickCompassUpdate()
{
    if (!CachedWaypointSubsystem || !CachedWaypointSubsystem->HasActiveWaypoint())
    {
        return;
    }

    // Determine current mode: same zone = arrow, different zone = hint text.
    const FName WaypointZone = CachedWaypointSubsystem->GetActiveWaypointZoneID();
    FName CurrentZone = NAME_None;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVZoneManager* ZoneMgr = GI->GetSubsystem<UVZoneManager>())
        {
            CurrentZone = ZoneMgr->GetCurrentZoneID();
        }
    }

    // Zones match (or waypoint has no zone restriction) → arrow mode.
    // WaypointZoneID == NAME_None means "always show the arrow."
    const bool bSameZone = (WaypointZone == NAME_None) || (WaypointZone == CurrentZone);

    if (!bSameZone)
    {
        // Cross-zone: switch to hint mode if not already there.
        if (bIsInArrowMode)
        {
            bIsInArrowMode = false;
            OnHintModeActivated(CachedWaypointSubsystem->GetActiveZoneHintName());
        }
        // No angle computation needed in hint mode.
        return;
    }

    // Same zone: arrow mode.
    if (!bIsInArrowMode)
    {
        bIsInArrowMode = true;
        OnArrowModeActivated();
    }

    // ── Compute compass angle ─────────────────────────────────────────────
    // Find the protagonist's location and forward vector.
    // We use TActorIterator here — it runs only every WaypointArrowUpdateInterval
    // seconds (e.g. 0.1 s), not every frame, so the cost is acceptable.
    FVector ProtagLocation  = FVector::ZeroVector;
    FRotator ProtagRotation = FRotator::ZeroRotator;

    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AVProtagonist> It(World); It; ++It)
        {
            ProtagLocation  = (*It)->GetActorLocation();
            ProtagRotation  = (*It)->GetActorRotation();
            break; // Only one protagonist
        }
    }

    const FVector WaypointLocation = CachedWaypointSubsystem->GetActiveWaypointWorldLocation();
    const FVector ToWaypoint       = WaypointLocation - ProtagLocation;

    // Distance in meters (UE5 world units are centimeters; /100 → meters).
    LastDistanceMeters = ToWaypoint.Size() / 100.0f;

    // Compute the angle between protagonist's forward direction and the
    // direction to the waypoint, projected onto the XY plane (ignore Z).
    const FVector ForwardXY = ProtagRotation.Vector().GetSafeNormal2D();
    const FVector ToWaypointXY = ToWaypoint.GetSafeNormal2D();

    // Signed angle: positive = right of protagonist, negative = left.
    // FMath::Atan2 gives us the angle in radians on the XY plane.
    const float DotProduct  = FVector::DotProduct(ForwardXY, ToWaypointXY);
    const float CrossZ      = ForwardXY.X * ToWaypointXY.Y - ForwardXY.Y * ToWaypointXY.X;
    LastCompassAngle = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, DotProduct));

    // Broadcast to Blueprint — Blueprint rotates the arrow graphic.
    OnCompassArrowUpdated(LastCompassAngle, LastDistanceMeters);
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointWidget::HandleActiveWaypointChanged(
    FName NewWaypointID,
    FName NewZoneID)
{
    if (NewWaypointID == NAME_None)
    {
        // No waypoint — stop the update timer and hide the widget.
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(CompassUpdateTimerHandle);
        }
        bIsInArrowMode = false;
        OnWaypointHidden();
        return;
    }

    // New waypoint set — start or restart the compass update timer.
    // Using a repeating timer avoids per-frame overhead; the interval is
    // short enough (0.1 s) to feel responsive without burning GPU budget.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            CompassUpdateTimerHandle,
            this,
            &UVQuestWaypointWidget::TickCompassUpdate,
            ValdruunConstants::WaypointArrowUpdateInterval,
            true);  // repeating = true
    }

    // Run one immediate update so the compass isn't blank for 0.1 s.
    TickCompassUpdate();
}

void UVQuestWaypointWidget::HandleProximityReached(FName WaypointID)
{
    // The protagonist reached the objective location.
    // Tell Blueprint to play its "destination reached" animation + chime.
    UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointWidget] Proximity reached for waypoint '%s' — "
        "firing OnProximityReached BIE."), *WaypointID.ToString());

    OnProximityReached();
}
