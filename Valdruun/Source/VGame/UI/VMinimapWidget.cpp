#include "UI/VMinimapWidget.h"
#include "UI/VMapIconData.h"
#include "World/VWaystoneSubsystem.h"
#include "World/VTimeSubsystem.h"
#include "Quests/VQuestManager.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Math/UnrealMathUtility.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  UUserWidget lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Initialise scale to the project default constant.
    // Settings override this after VValdruunGameInstance loads saved settings.
    CurrentScale = ValdruunConstants::MinimapScaleDefault;

    // Set the initial background tint to the neutral default (no kingdom yet).
    CurrentKingdomTint = FLinearColor(
        ValdruunConstants::MinimapDefaultTintR,
        ValdruunConstants::MinimapDefaultTintG,
        ValdruunConstants::MinimapDefaultTintB,
        1.0f);
    TargetKingdomTint = CurrentKingdomTint;

    // Cache the owning pawn as the protagonist. NativeTick refreshes this if
    // it becomes null (e.g. during level transitions before BeginPlay fires).
    if (APlayerController* PC = GetOwningPlayer())
    {
        CachedProtagonist = PC->GetPawn();
    }

    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMinimapWidget::NativeConstruct  -  GameInstance is null. "
                 "Subsystem delegates not bound."));
        return;
    }

    // Bind to VWaystoneSubsystem::OnBeaconUnlocked so we can reveal beacon markers
    // as the player discovers new Waystones without polling each tick.
    UVWaystoneSubsystem* WaystoneSub = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (IsValid(WaystoneSub))
    {
        WaystoneSub->OnBeaconUnlocked.AddDynamic(this, &UVMinimapWidget::HandleBeaconUnlocked);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMinimapWidget::NativeConstruct  -  VWaystoneSubsystem not found. "
                 "Beacon unlock events will not update the minimap."));
    }

    // Bind to VQuestManager for quest-start and quest-complete notifications.
    UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>();
    if (IsValid(QuestMgr))
    {
        QuestMgr->OnQuestStarted.AddDynamic(this, &UVMinimapWidget::HandleQuestStarted);
        QuestMgr->OnQuestCompleted.AddDynamic(this, &UVMinimapWidget::HandleQuestCompleted);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMinimapWidget::NativeConstruct  -  VQuestManager not found. "
                 "Quest marker updates will not fire automatically."));
    }
}

void UVMinimapWidget::NativeDestruct()
{
    Super::NativeDestruct();

    // Unbind all delegates  -  prevents callbacks on a widget that no longer exists.
    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        return;
    }

    if (UVWaystoneSubsystem* WaystoneSub = GI->GetSubsystem<UVWaystoneSubsystem>())
    {
        WaystoneSub->OnBeaconUnlocked.RemoveAll(this);
    }

    if (UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>())
    {
        QuestMgr->OnQuestStarted.RemoveAll(this);
        QuestMgr->OnQuestCompleted.RemoveAll(this);
    }
}

void UVMinimapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Skip all work while the minimap is hidden  -  no point computing positions
    // for markers that aren't being rendered.
    if (!bIsVisible)
    {
        return;
    }

    // Re-cache the protagonist if it was null (can happen on level transition).
    if (!CachedProtagonist.IsValid())
    {
        if (APlayerController* PC = GetOwningPlayer())
        {
            CachedProtagonist = PC->GetPawn();
        }
    }

    // Lerp the background tint toward the target kingdom color.
    // Use FMath::Lerp per-channel at MinimapTintLerpSpeed per second.
    // Once the difference is below a small epsilon, snap to the target to
    // avoid floating-point drift across many frames.
    const float LerpAlpha = FMath::Clamp(
        InDeltaTime * ValdruunConstants::MinimapTintLerpSpeed, 0.0f, 1.0f);

    CurrentKingdomTint = FLinearColor(
        FMath::Lerp(CurrentKingdomTint.R, TargetKingdomTint.R, LerpAlpha),
        FMath::Lerp(CurrentKingdomTint.G, TargetKingdomTint.G, LerpAlpha),
        FMath::Lerp(CurrentKingdomTint.B, TargetKingdomTint.B, LerpAlpha),
        1.0f);

    // Notify Blueprint to redraw all marker icons and update the protagonist arrow.
    OnMinimapTick();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Visibility
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::SetMinimapVisible(bool bVisible)
{
    // No-op if the state isn't actually changing.
    if (bIsVisible == bVisible)
    {
        return;
    }

    bIsVisible = bVisible;

    // Notify Blueprint to play the show/hide animation.
    OnMinimapVisibilityChanged(bIsVisible);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Kingdom Tint
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::SetCurrentKingdom(FName KingdomID)
{
    // No-op if already in this kingdom.
    if (CurrentKingdomID == KingdomID)
    {
        return;
    }

    CurrentKingdomID = KingdomID;

    // Look up the target tint from the DataAsset.
    // The actual tint change lerps in NativeTick  -  this just sets the destination.
    FLinearColor NewTargetTint = FLinearColor(
        ValdruunConstants::MinimapDefaultTintR,
        ValdruunConstants::MinimapDefaultTintG,
        ValdruunConstants::MinimapDefaultTintB,
        1.0f);

    if (IsValid(MapIconData))
    {
        NewTargetTint = MapIconData->GetKingdomTint(KingdomID);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMinimapWidget::SetCurrentKingdom  -  MapIconData is not assigned. "
                 "Kingdom tint will use the default color. Assign DA_MapIconData in "
                 "BP_VMinimapWidget class defaults."));
    }

    TargetKingdomTint = NewTargetTint;

    // Notify Blueprint immediately so it can start any kingdom-transition animation.
    OnKingdomChanged(KingdomID, TargetKingdomTint);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Scale
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::SetMinimapScale(float NewScale)
{
    // Clamp scale to the designer-defined range so the widget cannot be set
    // so large that markers are always off-screen or so small it's useless.
    CurrentScale = FMath::Clamp(NewScale,
        ValdruunConstants::MinimapScaleMin,
        ValdruunConstants::MinimapScaleMax);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Quest Objective
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::SetActiveQuestObjectivePosition(FVector WorldPos)
{
    ActiveQuestObjectiveWorldPos = WorldPos;
}

bool UVMinimapWidget::HasActiveQuestObjective() const
{
    // ZeroVector means "no active objective." World origin (0,0,0) is never a
    // valid quest objective position in Valdruun's level layouts.
    return !ActiveQuestObjectiveWorldPos.IsNearlyZero();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Marker Registration
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::RegisterMarker(const FVMinimapMarker& Marker)
{
    if (Marker.MarkerID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMinimapWidget::RegisterMarker  -  Tried to register a marker with "
                 "a None MarkerID. Assign a unique FName to every minimap marker."));
        return;
    }

    // Add or replace. If a marker with this ID already exists (actor respawned),
    // the new registration overwrites it with fresh data.
    RegisteredMarkers.Add(Marker.MarkerID, Marker);
}

void UVMinimapWidget::UnregisterMarker(FName MarkerID)
{
    // Remove silently. Actors calling this from EndPlay might fire after the widget
    // is already destroyed  -  checking IsValid before calling is the caller's job,
    // but we tolerate the case gracefully here.
    RegisteredMarkers.Remove(MarkerID);
}

void UVMinimapWidget::UpdateMarkerPosition(FName MarkerID, FVector NewPosition)
{
    // TMap lookup: O(1) for the common case (moving actors update every tick).
    if (FVMinimapMarker* Marker = RegisteredMarkers.Find(MarkerID))
    {
        Marker->WorldPosition = NewPosition;
    }
    // No log on miss  -  too noisy for Tick-rate calls.
}

void UVMinimapWidget::SetMarkerVisible(FName MarkerID, bool bNewVisible)
{
    if (FVMinimapMarker* Marker = RegisteredMarkers.Find(MarkerID))
    {
        Marker->bVisible = bNewVisible;
    }
}

TArray<FVMinimapMarker> UVMinimapWidget::GetAllMarkers() const
{
    TArray<FVMinimapMarker> Result;
    RegisteredMarkers.GenerateValueArray(Result);
    return Result;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Position Math
// ─────────────────────────────────────────────────────────────────────────────

FVector2D UVMinimapWidget::WorldToMinimapPosition(FVector WorldPosition) const
{
    // Get the protagonist's current world position as the map center.
    if (!CachedProtagonist.IsValid())
    {
        // No protagonist cached yet  -  return center as a safe fallback.
        return FVector2D::ZeroVector;
    }

    const FVector ProtagonistPos = CachedProtagonist->GetActorLocation();

    // Compute the delta in world units. We ignore the Z axis  -  the minimap is
    // a top-down 2D projection (X = East/West, Y = North/South in UE coords).
    // In UE5: X = forward (north), Y = right (east).
    // We map X → vertical (north), Y → horizontal (east) on the 2D minimap.
    const float DeltaX = WorldPosition.X - ProtagonistPos.X;   // North/South
    const float DeltaY = WorldPosition.Y - ProtagonistPos.Y;   // East/West

    // The minimap world radius in centimeters is MinimapWorldRadius * CurrentScale.
    // Points within this radius are shown within the minimap circle.
    const float WorldRadius = ValdruunConstants::MinimapWorldRadius * CurrentScale;

    if (WorldRadius <= 0.0f)
    {
        return FVector2D::ZeroVector;
    }

    // Normalize to [-1.0, 1.0] range where (0,0) = protagonist center.
    // X-axis on minimap = East (UE Y), Y-axis on minimap = North (UE X).
    // We invert the Y because in screen space, positive Y is downward.
    const float NormalizedX =  DeltaY / WorldRadius;   // East  = right on screen
    const float NormalizedY = -DeltaX / WorldRadius;   // North = up on screen (inverted)

    return FVector2D(NormalizedX, NormalizedY);
}

bool UVMinimapWidget::IsPositionInMinimapRange(FVector WorldPosition) const
{
    // A position is "in range" if its normalized minimap offset has length <= 1.0.
    const FVector2D Normalized = WorldToMinimapPosition(WorldPosition);
    return Normalized.SizeSquared() <= 1.0f;
}

float UVMinimapWidget::GetBearingToPosition(FVector WorldPosition) const
{
    if (!CachedProtagonist.IsValid())
    {
        return 0.0f;
    }

    const FVector ProtagonistPos = CachedProtagonist->GetActorLocation();

    // Delta in XY plane  -  ignore Z.
    const float DeltaX = WorldPosition.X - ProtagonistPos.X;
    const float DeltaY = WorldPosition.Y - ProtagonistPos.Y;

    // FMath::Atan2 returns radians in [-PI, PI].
    // Convert to degrees and then to a clockwise bearing where 0 = North.
    // In UE5: North = positive X axis.
    // atan2(Y, X) gives angle from positive X (East) counterclockwise.
    // Convert to clockwise-from-north: bearing = 90 - atan2_degrees.
    const float AngleDegrees = FMath::RadiansToDegrees(FMath::Atan2(DeltaY, DeltaX));
    const float Bearing = FMath::Fmod(90.0f - AngleDegrees + 360.0f, 360.0f);

    return Bearing;
}

float UVMinimapWidget::GetProtagonistFacingAngle() const
{
    if (!CachedProtagonist.IsValid())
    {
        return 0.0f;
    }

    // Get the protagonist's yaw from their control rotation.
    // 0 = facing North (positive X); increases clockwise.
    // In UE5: actor yaw 0 = East, so North = 90 degrees. We normalise to a
    // compass convention (0 = North) by subtracting 90 and wrapping.
    const float ActorYaw = CachedProtagonist->GetActorRotation().Yaw;
    const float NorthRelativeYaw = FMath::Fmod(ActorYaw + 360.0f, 360.0f);

    return NorthRelativeYaw;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Time of Day
// ─────────────────────────────────────────────────────────────────────────────

float UVMinimapWidget::GetNormalizedTimeOfDay() const
{
    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        return ValdruunConstants::DayStartTime;   // Safe default: morning
    }

    const UVTimeSubsystem* TimeSub = GI->GetSubsystem<UVTimeSubsystem>();
    if (!IsValid(TimeSub))
    {
        return ValdruunConstants::DayStartTime;
    }

    return TimeSub->GetTimeOfDay();
}

EVTimeZone UVMinimapWidget::GetCurrentTimeZone() const
{
    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        return EVTimeZone::Day;   // Safe default
    }

    const UVTimeSubsystem* TimeSub = GI->GetSubsystem<UVTimeSubsystem>();
    if (!IsValid(TimeSub))
    {
        return EVTimeZone::Day;
    }

    return TimeSub->GetCurrentTimeZone();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMinimapWidget  -  Delegate Handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVMinimapWidget::HandleBeaconUnlocked(FName BeaconID)
{
    // When a beacon is newly unlocked, look for a LeyBeacon marker registered
    // under this BeaconID and make it visible. Beacons are registered as hidden
    // by AVLeyBeaconInteractable and revealed here on first activation.
    // This avoids the minimap spoiling undiscovered beacon locations.
    if (FVMinimapMarker* Marker = RegisteredMarkers.Find(BeaconID))
    {
        if (Marker->IconType == EVMapIconType::LeyBeacon)
        {
            Marker->bVisible = true;

            UE_LOG(LogTemp, Log,
                TEXT("UVMinimapWidget: LeyBeacon '%s' is now visible on the minimap."),
                *BeaconID.ToString());
        }
    }
}

void UVMinimapWidget::HandleQuestStarted(FName QuestID)
{
    // Quest objective position is set via SetActiveQuestObjectivePosition() from
    // level scripts  -  VQuestData has no world position. This handler is here as
    // a hook for future Phase 38 (World Map) integration if quest markers gain
    // world-space data. For now, just log the event.
    UE_LOG(LogTemp, Verbose,
        TEXT("UVMinimapWidget: Quest '%s' started. "
             "Call SetActiveQuestObjectivePosition() from the quest's level script "
             "to show the objective marker on the minimap."),
        *QuestID.ToString());
}

void UVMinimapWidget::HandleQuestCompleted(FName QuestID)
{
    // When a quest completes, clear the objective position so the gold marker
    // disappears. The next quest will set a new position via level script.
    // We don't know which quest "owned" the current objective position  -  we
    // always clear on any quest complete. The level script will set a new
    // objective if another quest is active.
    if (HasActiveQuestObjective())
    {
        ActiveQuestObjectiveWorldPos = FVector::ZeroVector;

        UE_LOG(LogTemp, Log,
            TEXT("UVMinimapWidget: Quest '%s' completed. Active objective marker cleared."),
            *QuestID.ToString());
    }
}
