// VTurnInterruptSystem.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "Combat/VTurnInterruptSystem.h"
#include "Combat/VCombatComponent.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"

// ── Setup ─────────────────────────────────────────────────────────────────────

void UVTurnInterruptSystem::Initialize(UVCombatComponent* CanonicalComponent)
{
    if (!CanonicalComponent)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::Initialize called with null component."));
        return;
    }
    CachedComponent = CanonicalComponent;
}

void UVTurnInterruptSystem::Shutdown()
{
    CachedComponent = nullptr;
}

// ── Interrupt application ─────────────────────────────────────────────────────

void UVTurnInterruptSystem::ApplyInterrupt(EVInterruptType InterruptType,
                                            AVBaseCharacter* TargetCharacter,
                                            int32 Positions)
{
    if (!CachedComponent)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: not initialized."));
        return;
    }

    if (!TargetCharacter)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: null TargetCharacter."));
        return;
    }

    if (!TargetCharacter->IsAlive())
    {
        UE_LOG(LogTemp, Warning, TEXT("VTurnInterruptSystem::ApplyInterrupt: %s is dead, skipping."),
               *TargetCharacter->GetName());
        return;
    }

    switch (InterruptType)
    {
    case EVInterruptType::Delay:
    {
        const int32 ClampedPositions = FMath::Clamp(Positions, 1, ValdruunConstants::TurnDelayMaxPositions);
        CachedComponent->ShiftTurnQueueEntry(TargetCharacter, ClampedPositions);
        break;
    }
    case EVInterruptType::Advance:
    {
        const int32 ClampedPositions = FMath::Clamp(Positions, 1, ValdruunConstants::TurnAdvanceMaxPositions);
        CachedComponent->ShiftTurnQueueEntry(TargetCharacter, -ClampedPositions);
        break;
    }
    case EVInterruptType::InsertNow:
    {
        CachedComponent->InsertTurnAfterCurrent(TargetCharacter);
        break;
    }
    case EVInterruptType::None:
    default:
        UE_LOG(LogTemp, Log, TEXT("VTurnInterruptSystem::ApplyInterrupt: EVInterruptType::None — no-op."));
        break;
    }
}

// ── Preview text ──────────────────────────────────────────────────────────────

FText UVTurnInterruptSystem::GetInterruptPreviewText(EVInterruptType InterruptType,
                                                      AVBaseCharacter* TargetCharacter,
                                                      int32 Positions)
{
    const FString TargetName = TargetCharacter ? TargetCharacter->GetName() : TEXT("Target");

    switch (InterruptType)
    {
    case EVInterruptType::Delay:
    {
        const int32 Clamped = FMath::Clamp(Positions, 1, ValdruunConstants::TurnDelayMaxPositions);
        return FText::FromString(FString::Printf(
            TEXT("Delays %s by %d turn%s"), *TargetName, Clamped, Clamped == 1 ? TEXT("") : TEXT("s")));
    }
    case EVInterruptType::Advance:
    {
        const int32 Clamped = FMath::Clamp(Positions, 1, ValdruunConstants::TurnAdvanceMaxPositions);
        return FText::FromString(FString::Printf(
            TEXT("Advances %s by %d turn%s"), *TargetName, Clamped, Clamped == 1 ? TEXT("") : TEXT("s")));
    }
    case EVInterruptType::InsertNow:
        return FText::FromString(FString::Printf(TEXT("%s acts next"), *TargetName));
    default:
        return FText::GetEmpty();
    }
}
