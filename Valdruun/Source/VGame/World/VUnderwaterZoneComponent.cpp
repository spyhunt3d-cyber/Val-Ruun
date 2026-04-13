// VUnderwaterZoneComponent.cpp
// Water-arch zone entry/exit handler. Placed on level actors at the entrance
// to every underwater zone. Checks eligibility and routes state transitions to
// VUnderwaterMovementComponent on the protagonist and active companions.
// GDD reference: Phase 79 — Underwater Movement & Tidestone System

#include "World/VUnderwaterZoneComponent.h"
#include "World/VUnderwaterMovementComponent.h"
#include "Characters/VProtagonist.h"
#include "Characters/VCompanion.h"
#include "Companions/VCompanionManager.h"
#include "EngineUtils.h"  // TActorIterator

UVUnderwaterZoneComponent::UVUnderwaterZoneComponent()
{
    // No per-frame work needed — all logic is event-driven.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVUnderwaterZoneComponent::HandleCharacterEntered(AActor* EnteredActor)
{
    if (!IsValid(EnteredActor))
    {
        return;
    }

    // We only care about protagonist entry — companions follow automatically below.
    AVProtagonist* Protagonist = Cast<AVProtagonist>(EnteredActor);
    if (!IsValid(Protagonist))
    {
        return;
    }

    // Get the protagonist's underwater movement component.
    UVUnderwaterMovementComponent* ProtagComp =
        Protagonist->FindComponentByClass<UVUnderwaterMovementComponent>();
    if (!IsValid(ProtagComp))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VUnderwaterZoneComponent] Protagonist has no VUnderwaterMovementComponent — cannot enter underwater zone."));
        return;
    }

    // Eligibility gate — check before calling OnEnterUnderwater.
    if (!ProtagComp->CheckUnderwaterEligibility())
    {
        // Fire the one-time hint so Blueprint can show "Tidestone required".
        if (!bHintFiredThisSession)
        {
            bHintFiredThisSession = true;
            OnEligibilityDenied(Protagonist);
        }
        return;
    }

    // ── Protagonist enters water ──────────────────────────────────────────
    ProtagComp->OnEnterUnderwater();

    // ── Companion eligibility dispatch ────────────────────────────────────
    // Ask the protagonist to set bForcedEligible on all active companions
    // when its own Tidesoul passive is active (the "bubble" rule: Tidesoul
    // protagonists extend underwater protection to party members).
    Protagonist->UpdateCompanionUnderwaterEligibility();

    // Iterate world companions and enter underwater for eligible ones.
    // We use TActorIterator (same pattern as VOverworldFollowSubsystem) because
    // VCompanionManager::GetActiveParty() returns FNames, not actor pointers.
    UVCompanionManager* CompanionMgr =
        GetWorld()->GetGameInstance()->GetSubsystem<UVCompanionManager>();

    for (TActorIterator<AVCompanion> It(GetWorld()); It; ++It)
    {
        AVCompanion* Companion = *It;
        if (!IsValid(Companion))
        {
            continue;
        }

        // Only process companions that are in the active party (not benched).
        if (IsValid(CompanionMgr)
            && !CompanionMgr->GetActiveParty().Contains(Companion->GetCompanionID()))
        {
            continue;
        }

        UVUnderwaterMovementComponent* CompComp =
            Companion->FindComponentByClass<UVUnderwaterMovementComponent>();
        if (!IsValid(CompComp))
        {
            continue;
        }

        // Only enter if eligible (bForcedEligible was just set by UpdateCompanionUnderwaterEligibility
        // for Tidesoul protagonists, or the companion has its own race/item eligibility).
        if (CompComp->CheckUnderwaterEligibility())
        {
            CompComp->OnEnterUnderwater();
        }
        else
        {
            UE_LOG(LogTemp, Log,
                TEXT("[VUnderwaterZoneComponent] Companion %s is not eligible for underwater — will not follow."),
                *Companion->GetName());
        }
    }
}

void UVUnderwaterZoneComponent::HandleCharacterExited(AActor* ExitedActor)
{
    if (!IsValid(ExitedActor))
    {
        return;
    }

    // Only the protagonist crossing the surface triggers global exit.
    AVProtagonist* Protagonist = Cast<AVProtagonist>(ExitedActor);
    if (!IsValid(Protagonist))
    {
        return;
    }

    // Exit underwater state on the protagonist.
    UVUnderwaterMovementComponent* ProtagComp =
        Protagonist->FindComponentByClass<UVUnderwaterMovementComponent>();
    if (IsValid(ProtagComp) && ProtagComp->bIsUnderwater)
    {
        ProtagComp->OnExitUnderwater();
    }

    // Exit underwater state on all currently-submerged active companions.
    UVCompanionManager* CompanionMgr =
        GetWorld()->GetGameInstance()->GetSubsystem<UVCompanionManager>();

    for (TActorIterator<AVCompanion> It(GetWorld()); It; ++It)
    {
        AVCompanion* Companion = *It;
        if (!IsValid(Companion))
        {
            continue;
        }

        if (IsValid(CompanionMgr)
            && !CompanionMgr->GetActiveParty().Contains(Companion->GetCompanionID()))
        {
            continue;
        }

        UVUnderwaterMovementComponent* CompComp =
            Companion->FindComponentByClass<UVUnderwaterMovementComponent>();
        if (IsValid(CompComp) && CompComp->bIsUnderwater)
        {
            // Clear the forced eligibility flag so it does not linger between
            // underwater zone visits if the Tidesoul state changes.
            CompComp->bForcedEligible = false;
            CompComp->OnExitUnderwater();
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("[VUnderwaterZoneComponent] Protagonist exited underwater zone."));
}
