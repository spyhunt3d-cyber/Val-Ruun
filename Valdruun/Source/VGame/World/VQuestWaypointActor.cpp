// VQuestWaypointActor.cpp
//
// Implementation of the invisible level-placed quest waypoint marker.
// See VQuestWaypointActor.h for full design notes.
//
// Phase 107 — Quest Waypoint System

#include "VQuestWaypointActor.h"

// UE5 component headers
#include "Components/SphereComponent.h"
#include "Components/BillboardComponent.h"

// VGame — protagonist check
#include "Characters/VProtagonist.h"

// VGame — constants
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// CONSTRUCTOR
// ─────────────────────────────────────────────────────────────────────────────

AVQuestWaypointActor::AVQuestWaypointActor()
{
    // This actor is a pure positional marker. No game logic needs to tick.
    PrimaryActorTick.bCanEverTick = false;

    // ─── Billboard (editor-only sprite) ──────────────────────────────────────
    // Gives level designers a visible icon in the UE5 viewport so they can
    // see and select the waypoint while placing it. Hidden automatically at
    // runtime via bHiddenInGame — the GDD calls for zero in-world presence.
    BillboardComp = CreateDefaultSubobject<UBillboardComponent>(TEXT("BillboardComp"));
    SetRootComponent(BillboardComp);
    BillboardComp->bHiddenInGame = true; // invisible at runtime, visible in editor

    // ─── Proximity sphere ────────────────────────────────────────────────────
    // The proximity trigger is disabled by default. VQuestWaypointSubsystem
    // calls ActivateWaypoint() only for the current objective's actor, so
    // inactive waypoints never consume overlap resources.
    ProximitySphere = CreateDefaultSubobject<USphereComponent>(TEXT("ProximitySphere"));
    ProximitySphere->SetupAttachment(BillboardComp);
    ProximitySphere->SetSphereRadius(ProximityRadius); // default 800 cm (8 m)

    // Sphere is purely a trigger — no physics, no collision response.
    ProximitySphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ProximitySphere->SetGenerateOverlapEvents(false); // enabled in ActivateWaypoint()

    // Hide sphere widget in game (it's a debug helper in editor only).
    ProximitySphere->bHiddenInGame = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// BEGIN PLAY
// ─────────────────────────────────────────────────────────────────────────────

void AVQuestWaypointActor::BeginPlay()
{
    Super::BeginPlay();

    // Bind the overlap handler so it fires when the sphere detects a character.
    // We bind here rather than in the constructor so the binding is live only
    // during runtime (editor PIE safety).
    ProximitySphere->OnComponentBeginOverlap.AddDynamic(
        this, &AVQuestWaypointActor::HandleProximityOverlap);
}

// ─────────────────────────────────────────────────────────────────────────────
// ACTIVATION / DEACTIVATION
// ─────────────────────────────────────────────────────────────────────────────

void AVQuestWaypointActor::ActivateWaypoint()
{
    if (bIsActive)
    {
        // Already active — idempotent call, no-op.
        return;
    }

    bIsActive = true;

    // Apply the designer-configured radius now, in case it was changed in the
    // editor after construction. This ensures the sphere matches the UPROPERTY.
    ProximitySphere->SetSphereRadius(ProximityRadius);

    // Enable overlap detection so HandleProximityOverlap can fire.
    ProximitySphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ProximitySphere->SetGenerateOverlapEvents(true);

    UE_LOG(LogTemp, Verbose, TEXT("[VQuestWaypointActor] Activated waypoint '%s' (radius %.0f cm)"),
        *WaypointID.ToString(), ProximityRadius);
}

void AVQuestWaypointActor::DeactivateWaypoint()
{
    if (!bIsActive)
    {
        // Already inactive — idempotent, no-op.
        return;
    }

    bIsActive = false;

    // Disable the sphere so it stops generating overlaps.
    // This prevents stale callbacks if the player walks through the area
    // while the waypoint is no longer the active objective.
    ProximitySphere->SetGenerateOverlapEvents(false);
    ProximitySphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    UE_LOG(LogTemp, Verbose, TEXT("[VQuestWaypointActor] Deactivated waypoint '%s'"),
        *WaypointID.ToString());
}

// ─────────────────────────────────────────────────────────────────────────────
// OVERLAP HANDLER
// ─────────────────────────────────────────────────────────────────────────────

void AVQuestWaypointActor::HandleProximityOverlap(
    UPrimitiveComponent* OverlappedComp,
    AActor*              OtherActor,
    UPrimitiveComponent* OtherComp,
    int32                OtherBodyIndex,
    bool                 bFromSweep,
    const FHitResult&    SweepResult)
{
    // Only the protagonist should trigger the waypoint — NPCs, companions,
    // and enemies moving through the area must be ignored.
    if (!OtherActor || !OtherActor->IsA<AVProtagonist>())
    {
        return;
    }

    // Guard: only fire if we are still active. This covers the edge case where
    // the overlap event queued just before DeactivateWaypoint() was called.
    if (!bIsActive)
    {
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointActor] Proximity reached for waypoint '%s'"),
        *WaypointID.ToString());

    // Broadcast upward — VQuestWaypointSubsystem is bound to this delegate
    // and will re-broadcast OnWaypointProximityReached so Blueprint compass
    // can play its "destination reached" pulse animation.
    OnProximityReached.Broadcast(WaypointID);
}
