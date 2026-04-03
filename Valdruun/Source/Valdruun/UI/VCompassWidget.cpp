#include "UI/VCompassWidget.h"
#include "UI/VMinimapWidget.h"
#include "VGameConstants.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Math/UnrealMathUtility.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  UUserWidget Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVCompassWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the protagonist pawn so bearing and yaw calculations can run
    // every tick without querying the world each frame.
    // We obtain the pawn through the owning PlayerController.
    if (APlayerController* PC = GetOwningPlayer())
    {
        CachedProtagonist = PC->GetPawn();
    }

    // Start hidden  -  VGameFlowManager (via Blueprint binding to OnFlowStateChanged)
    // calls SetCompassVisible(true) when Exploring begins.
    bIsVisible = false;
}


void UVCompassWidget::NativeDestruct()
{
    // Clear the protagonist reference so we do not hold a stale pointer
    // after the widget is removed from the viewport.
    CachedProtagonist = nullptr;

    Super::NativeDestruct();
}


void UVCompassWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Skip all work when the compass is hidden  -  avoids wasted bearing calculations
    // during Combat, Cutscenes, and loading screens.
    if (!bIsVisible)
    {
        return;
    }

    // If the protagonist pawn was null (e.g. widget constructed before the pawn
    // was fully spawned), attempt to acquire it on subsequent ticks.
    if (!CachedProtagonist.IsValid())
    {
        if (APlayerController* PC = GetOwningPlayer())
        {
            CachedProtagonist = PC->GetPawn();
        }
    }

    // Fire the Blueprint tick event. Blueprint is responsible for:
    //   • Scrolling the compass bar material UV offset (GetCompassScrollFraction())
    //   • Placing POI icon widgets (GetVisiblePOIs() + BearingToCompassPosition())
    //   • Placing/hiding the quest objective icon+label (GetQuestObjectiveCompassPosition())
    //   • Showing the off-screen chevron when bOutIsOffScreen is true
    OnCompassTick();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  Visibility
// ─────────────────────────────────────────────────────────────────────────────

void UVCompassWidget::SetCompassVisible(bool bVisible)
{
    // Only fire the event if the state actually changes  -  avoids redundant
    // Blueprint animations on repeated calls with the same value.
    if (bIsVisible == bVisible)
    {
        return;
    }

    bIsVisible = bVisible;

    // Let Blueprint animate the compass in/out (slide from the top edge of screen).
    OnCompassVisibilityChanged(bIsVisible);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  Heading Data
// ─────────────────────────────────────────────────────────────────────────────

float UVCompassWidget::GetFacingYaw() const
{
    // The protagonist's facing direction is their actor rotation yaw.
    // In UE, Yaw=0 → facing along +X axis (East in world space).
    // We map this to compass convention: 0=North, 90=East, 180=South, 270=West.
    //
    // UE yaw convention (actor rotation):
    //   0   = +X (East in UE = East on compass) → need 90°
    //   90  = +Y (South in UE)  → need 180°
    //   180 = -X (West in UE)   → need 270°
    //   -90 = -Y (North in UE)  → need 0°
    //
    // Mapping: CompassYaw = FMath::Fmod(UEYaw + 90.0f + 360.0f, 360.0f)
    // BUT: UE X = forward/North for our world, and our VMinimapWidget uses
    // atan2(DeltaY, DeltaX) mapped so that North=+X matches the standard.
    // So the actual UE actor yaw for "facing North (+X)" is 0°.
    // In that case: CompassYaw = FMath::Fmod(UEYaw + 360.0f, 360.0f) (no offset).
    //
    // Reasoning: the minimap's GetBearingToPosition() uses
    //   Fmod(90 - atan2Degrees + 360, 360) where atan2 is taken in UE XY space
    //   and X=North. This means UE actor yaw 0 (facing +X = North) gives compass 0.
    //   UE actor yaw 90 (facing +Y = East) gives compass 90. Consistent with 0=North.

    if (!CachedProtagonist.IsValid())
    {
        return 0.0f;
    }

    const float RawYaw = CachedProtagonist->GetActorRotation().Yaw;

    // Normalize from UE's signed yaw (-180 to 180) to 0–360.
    return FMath::Fmod(RawYaw + 360.0f, 360.0f);
}


float UVCompassWidget::GetCompassScrollFraction() const
{
    // Dividing facing yaw (0–360) by 360 gives a 0–1 UV scroll offset.
    // Multiply by the compass bar material's U-tiling in Blueprint to get the
    // final UV offset that scrolls the texture as the player rotates.
    return GetFacingYaw() / 360.0f;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  Quest Objective
// ─────────────────────────────────────────────────────────────────────────────

bool UVCompassWidget::HasActiveQuestObjective() const
{
    // Delegate to the minimap reference  -  both widgets share the same objective data.
    // If the minimap is null, report no objective so the icon is hidden gracefully.
    if (!MinimapReference)
    {
        return false;
    }

    return MinimapReference->HasActiveQuestObjective();
}


float UVCompassWidget::GetQuestObjectiveBearing() const
{
    // If no minimap reference or no active objective, return North (0°) as a safe default.
    if (!MinimapReference || !MinimapReference->HasActiveQuestObjective())
    {
        return 0.0f;
    }

    const FVector ProtagonistPos = GetProtagonistWorldPosition();
    const FVector ObjectivePos   = MinimapReference->GetActiveQuestObjectivePosition();

    // Delta from protagonist to objective in world space.
    const FVector Delta = ObjectivePos - ProtagonistPos;

    // atan2(DeltaY, DeltaX) gives the angle from +X axis (East on our map), in radians.
    // Convert to degrees, then remap so North=0 and increasing = clockwise:
    //   CompassBearing = 90 - atan2_degrees
    // This matches the same bearing formula used in VMinimapWidget::GetBearingToPosition().
    const float Atan2Degrees = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));

    return FMath::Fmod(90.0f - Atan2Degrees + 360.0f, 360.0f);
}


float UVCompassWidget::GetQuestObjectiveDistanceCm() const
{
    if (!MinimapReference || !MinimapReference->HasActiveQuestObjective())
    {
        return 0.0f;
    }

    const FVector ProtagonistPos = GetProtagonistWorldPosition();
    const FVector ObjectivePos   = MinimapReference->GetActiveQuestObjectivePosition();

    // 2D distance only (ignore height difference between protagonist and objective).
    // The compass is a horizontal navigation aid; vertical distance is irrelevant.
    const FVector2D ProtagFlat(ProtagonistPos.X, ProtagonistPos.Y);
    const FVector2D ObjectiveFlat(ObjectivePos.X, ObjectivePos.Y);

    return FVector2D::Distance(ProtagFlat, ObjectiveFlat);
}


FText UVCompassWidget::GetQuestObjectiveDistanceText() const
{
    if (!MinimapReference || !MinimapReference->HasActiveQuestObjective())
    {
        // No active objective  -  Blueprint should hide the distance label entirely.
        return FText::GetEmpty();
    }

    // Convert centimeters (UE internal unit) to meters, then to kilometers if large.
    // cm → m: divide by 100. m → km: divide by 1000.
    const float DistanceCm = GetQuestObjectiveDistanceCm();
    const float DistanceMeters = DistanceCm / 100.0f;

    if (DistanceMeters >= 1000.0f)
    {
        // Show in kilometers with one decimal place for distances >= 1km.
        // e.g. 1432m → "1.4km"
        const float DistanceKm = DistanceMeters / 1000.0f;
        return FText::FromString(FString::Printf(TEXT("%.1fkm"), DistanceKm));
    }
    else
    {
        // Show rounded meters for distances < 1km. e.g. 142.7m → "142m"
        const int32 RoundedMeters = FMath::RoundToInt(DistanceMeters);
        return FText::FromString(FString::Printf(TEXT("%dm"), RoundedMeters));
    }
}


float UVCompassWidget::GetQuestObjectiveCompassPosition(bool& bOutIsOffScreen) const
{
    // Default to center and not off-screen as a safe return value.
    bOutIsOffScreen = false;

    if (!MinimapReference || !MinimapReference->HasActiveQuestObjective())
    {
        return 0.5f;
    }

    // Get the raw normalized position for the quest objective's bearing.
    const float RawPosition = BearingToCompassPosition(GetQuestObjectiveBearing());

    if (RawPosition < 0.0f || RawPosition > 1.0f)
    {
        // Objective is behind the player  -  pin to the nearest compass edge.
        // Blueprint shows a small off-screen chevron arrow at the edge.
        bOutIsOffScreen = true;
        return FMath::Clamp(RawPosition, 0.0f, 1.0f);
    }

    return RawPosition;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  Nearby POI List
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVCompassPOI> UVCompassWidget::GetVisiblePOIs() const
{
    TArray<FVCompassPOI> VisiblePOIs;

    // Without a minimap reference or a protagonist position, there is nothing to show.
    if (!MinimapReference || !CachedProtagonist.IsValid())
    {
        return VisiblePOIs;
    }

    const FVector ProtagonistPos = GetProtagonistWorldPosition();
    const float FacingYaw        = GetFacingYaw();

    // Half the reveal angle  -  a POI is visible when its angular offset from the
    // player's facing direction is within this range on either side.
    const float HalfRevealAngle = ValdruunConstants::CompassPOIRevealAngle * 0.5f;

    // Iterate all registered markers from the minimap.
    const TArray<FVMinimapMarker> AllMarkers = MinimapReference->GetAllMarkers();

    for (const FVMinimapMarker& Marker : AllMarkers)
    {
        // Skip hidden markers  -  these are things like opened chests or despawned NPCs.
        if (!Marker.bVisible)
        {
            continue;
        }

        // Quest objective has its own dedicated display track on the compass  - 
        // it is always visible regardless of angle. Exclude it from the POI list.
        if (Marker.IconType == EVMapIconType::QuestObjective)
        {
            continue;
        }

        // Skip the protagonist's own marker (always at center, irrelevant for compass).
        if (Marker.IconType == EVMapIconType::Protagonist)
        {
            continue;
        }

        // Compute 2D distance from the protagonist to this marker (ignoring height).
        const FVector2D ProtagFlat(ProtagonistPos.X, ProtagonistPos.Y);
        const FVector2D MarkerFlat(Marker.WorldPosition.X, Marker.WorldPosition.Y);
        const float DistanceCm = FVector2D::Distance(ProtagFlat, MarkerFlat);

        // Distance gate  -  only show POIs within CompassPOIMaxDistance centimeters.
        if (DistanceCm > ValdruunConstants::CompassPOIMaxDistance)
        {
            continue;
        }

        // Compute bearing from protagonist to this marker (0=North, clockwise 0–360).
        const FVector Delta = Marker.WorldPosition - ProtagonistPos;
        const float Atan2Degrees = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
        const float BearingDegrees = FMath::Fmod(90.0f - Atan2Degrees + 360.0f, 360.0f);

        // Angular gate  -  only show POIs within ±HalfRevealAngle of the facing direction.
        // ShortestAngleDelta gives the signed angular difference (positive = clockwise).
        const float AngularOffset = FMath::Abs(ShortestAngleDelta(FacingYaw, BearingDegrees));
        if (AngularOffset > HalfRevealAngle)
        {
            continue;
        }

        // This marker passes all filters  -  build the compass POI entry.
        FVCompassPOI POI;
        POI.MarkerID       = Marker.MarkerID;
        POI.IconType       = Marker.IconType;
        POI.BearingDegrees = BearingDegrees;
        POI.DistanceCm     = DistanceCm;
        POI.Label          = Marker.Label;

        VisiblePOIs.Add(POI);
    }

    // Sort by distance ascending  -  closest POIs are shown first and preferentially
    // kept when the list is truncated to CompassMaxVisiblePOIs.
    VisiblePOIs.Sort([](const FVCompassPOI& A, const FVCompassPOI& B)
    {
        return A.DistanceCm < B.DistanceCm;
    });

    // Truncate to the maximum number of compass icon slots. Sorting first ensures
    // the closest POIs are kept, not an arbitrary subset.
    if (VisiblePOIs.Num() > ValdruunConstants::CompassMaxVisiblePOIs)
    {
        VisiblePOIs.SetNum(ValdruunConstants::CompassMaxVisiblePOIs);
    }

    return VisiblePOIs;
}


float UVCompassWidget::BearingToCompassPosition(float BearingDegrees) const
{
    // The compass bar shows CompassDisplayFOV degrees of direction at a time,
    // centered on the protagonist's current facing direction.
    //
    // We compute the signed angular delta from the player's facing to the target bearing:
    //   Negative delta = target is to the left of center.
    //   Positive delta = target is to the right of center.
    //
    // Then we map [-FOV/2, +FOV/2] to [0.0, 1.0]:
    //   Position = 0.5 + (delta / CompassDisplayFOV)
    //
    // Values outside [0, 1] mean the target is off-screen (behind the player or
    // beyond the compass bar edges). BearingToCompassPosition intentionally returns
    // these raw values  -  callers clamp if needed.

    const float FacingYaw = GetFacingYaw();
    const float Delta = ShortestAngleDelta(FacingYaw, BearingDegrees);

    return 0.5f + (Delta / ValdruunConstants::CompassDisplayFOV);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompassWidget  -  Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

FVector UVCompassWidget::GetProtagonistWorldPosition() const
{
    if (CachedProtagonist.IsValid())
    {
        return CachedProtagonist->GetActorLocation();
    }

    // Return ZeroVector as a safe fallback. All callers that depend on this value
    // first guard with HasActiveQuestObjective() or a MinimapReference null check,
    // so a ZeroVector return will not cause incorrect bearing calculations.
    UE_LOG(LogTemp, VeryVerbose,
        TEXT("UVCompassWidget::GetProtagonistWorldPosition  -  CachedProtagonist is invalid. "
             "Returning ZeroVector. This is expected briefly on widget construction."));

    return FVector::ZeroVector;
}


float UVCompassWidget::ShortestAngleDelta(float BearingA, float BearingB)
{
    // Compute the raw difference from A to B.
    float Delta = BearingB - BearingA;

    // Wrap into the range (-180, 180] using Fmod and a correction for negative halves.
    // This gives the shortest angular path: negative = counterclockwise, positive = clockwise.
    Delta = FMath::Fmod(Delta + 540.0f, 360.0f) - 180.0f;

    return Delta;
}
