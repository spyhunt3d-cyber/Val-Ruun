#include "VInnInteractable.h"

// Player controller  -  passed as the Interactor argument; used to reach all subsystems.
#include "Input/VPlayerController.h"

// VInventoryComponent  -  SpendGold / HasGold for the rest cost check.
#include "Items/VInventoryComponent.h"

// VWaystoneSubsystem  -  RestoreCharges on inn rest.
#include "World/VWaystoneSubsystem.h"

// VTimeSubsystem  -  SetTimeOfDay to advance to 8 AM.
#include "World/VTimeSubsystem.h"

// VCampfireSystem  -  TriggerInnRest checks for eligible campfire scenes.
#include "Companions/VCampfireSystem.h"

// VCompanionManager  -  GetAllRecruitedCompanions / GetActiveParty for campfire args.
#include "Companions/VCompanionManager.h"

// VSaveManager  -  triggers the auto-save after rest.
#include "Save/VSaveManager.h"

// VBaseCharacter  -  Heal() for protagonist; BaseStats for CurrentMP restore.
#include "Characters/VBaseCharacter.h"

// VCompanion  -  for iterating active companions and restoring their HP/MP.
#include "Characters/VCompanion.h"

// VDifficultySubsystem  -  GetCampRestorePercent() scales HP/MP on rest.
#include "World/VDifficultySubsystem.h"

// VGameConstants  -  inn rest cost constants, morning time constant.
#include "VGameConstants.h"

// TActorIterator  -  for iterating AVCompanion actors in the world.
#include "EngineUtils.h"

// UGameInstance helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVInnInteractable::AVInnInteractable()
{
    // Inns don't need to tick  -  all logic is event-driven.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// IVInteractable IMPLEMENTATION
// =============================================================================

void AVInnInteractable::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    if (!Interactor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVInnInteractable [%s]: Interact called with null Interactor."),
            *GetName());
        return;
    }

    // Reach the protagonist's inventory to check gold.
    AVBaseCharacter* Protagonist = Cast<AVBaseCharacter>(Interactor->GetPawn());
    UVInventoryComponent* Inventory = Protagonist
        ? Protagonist->FindComponentByClass<UVInventoryComponent>()
        : nullptr;

    if (!Inventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVInnInteractable [%s]: Could not find VInventoryComponent on protagonist. "
                 "Cannot check gold for inn rest."),
            *GetName());
        return;
    }

    const int32 Cost = GetRestCost();

    if (Inventory->HasGold(Cost))
    {
        // Player can afford it  -  show the confirm dialog.
        // Blueprint will call ConfirmRest() if the player says yes.
        OnRestConfirmationRequested(Cost);
    }
    else
    {
        // Not enough gold  -  fire the insufficient-funds event.
        OnCannotAffordRest(Cost, Inventory->GetGold());
    }
}

FText AVInnInteractable::GetInteractPromptText_Implementation() const
{
    return FText::FromString(TEXT("Rest"));
}

bool AVInnInteractable::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // The inn is always interactable  -  the player should always be able to walk up
    // and at least receive the "can't afford" message. Returning false here would
    // silently hide the prompt, which would be confusing.
    return true;
}


// =============================================================================
// REST CONFIRMATION
// =============================================================================

void AVInnInteractable::ConfirmRest(AVValdruunPlayerController* Interactor)
{
    if (!Interactor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVInnInteractable [%s]: ConfirmRest called with null Interactor."),
            *GetName());
        return;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVInnInteractable [%s]: ConfirmRest  -  GetGameInstance() returned null."),
            *GetName());
        return;
    }

    // ── Step 1: Deduct gold ───────────────────────────────────────────────
    AVBaseCharacter* Protagonist = Cast<AVBaseCharacter>(Interactor->GetPawn());
    UVInventoryComponent* Inventory = Protagonist
        ? Protagonist->FindComponentByClass<UVInventoryComponent>()
        : nullptr;

    const int32 Cost = GetRestCost();

    if (Inventory)
    {
        const bool bSpent = Inventory->SpendGold(Cost);
        if (!bSpent)
        {
            // Race condition guard  -  player somehow lost gold between Interact and Confirm.
            UE_LOG(LogTemp, Warning,
                TEXT("AVInnInteractable [%s]: ConfirmRest  -  SpendGold(%d) failed. "
                     "Player may have spent gold between dialog open and confirm. Aborting rest."),
                *GetName(), Cost);
            return;
        }
    }

    // ── Step 2: Restore HP/MP for the protagonist (difficulty-scaled) ───
    // GetCampRestorePercent() returns 1.0 on Normal and Easy (full restore),
    // and a reduced fraction on Hard (Nullborn). We multiply MaxHP/MaxMP by
    // that percentage and clamp so we never exceed the maximum.
    UVDifficultySubsystem* DiffSub = GI->GetSubsystem<UVDifficultySubsystem>();
    const float RestorePercent = DiffSub ? DiffSub->GetCampRestorePercent() : 1.0f;

    if (Protagonist)
    {
        // Heal() takes a damage amount and clamps internally — pass scaled amount.
        const int32 HPToRestore = FMath::CeilToInt(
            Protagonist->BaseStats.MaxHP * RestorePercent);
        Protagonist->Heal(HPToRestore);

        // VBaseCharacter has no RestoreMP, so we write CurrentMP directly.
        Protagonist->BaseStats.CurrentMP = FMath::Clamp(
            FMath::CeilToInt(Protagonist->BaseStats.MaxMP * RestorePercent),
            0,
            Protagonist->BaseStats.MaxMP);
    }

    // ── Step 3: Restore HP/MP for all active companions (difficulty-scaled)
    // Same RestorePercent as the protagonist — difficulty applies party-wide.
    UVCompanionManager* CompMgr = GI->GetSubsystem<UVCompanionManager>();
    if (CompMgr)
    {
        for (TActorIterator<AVCompanion> It(GetWorld()); It; ++It)
        {
            AVCompanion* Companion = *It;
            if (Companion && CompMgr->IsInParty(Companion->CompanionID))
            {
                const int32 CompHPToRestore = FMath::CeilToInt(
                    Companion->BaseStats.MaxHP * RestorePercent);
                Companion->Heal(CompHPToRestore);

                Companion->BaseStats.CurrentMP = FMath::Clamp(
                    FMath::CeilToInt(Companion->BaseStats.MaxMP * RestorePercent),
                    0,
                    Companion->BaseStats.MaxMP);
            }
        }
    }

    // ── Step 4: Restore all Waystone charges ─────────────────────────────
    if (UVWaystoneSubsystem* WaySub = GI->GetSubsystem<UVWaystoneSubsystem>())
    {
        WaySub->RestoreCharges();
    }

    // ── Step 5: Advance time to morning (8 AM) ────────────────────────────
    // VTimeSubsystem::InnRestMorningTime (0.333) ≈ 8 AM  -  start of the "Day" period.
    if (UVTimeSubsystem* TimeSub = GI->GetSubsystem<UVTimeSubsystem>())
    {
        TimeSub->SetTimeOfDay(ValdruunConstants::InnRestMorningTime);
    }

    // ── Step 6: Check for campfire scenes ────────────────────────────────
    // VCampfireSystem evaluates registered scenes and triggers the first eligible one.
    bool bCampfireTriggered = false;
    if (UVCampfireSystem* CampSys = GI->GetSubsystem<UVCampfireSystem>())
    {
        if (CompMgr)
        {
            bCampfireTriggered = CampSys->TriggerInnRest(
                CompMgr->GetAllRecruitedCompanions(),
                CompMgr->GetActiveParty());
        }
    }

    // ── Step 7: Trigger an auto-save ─────────────────────────────────────
    // Inn rest is one of the designated auto-save triggers (GDD § 8  -  Save System).
    // SlotIndex 3 = auto-save slot (VSaveSlots::AutoSave).
    if (UVSaveManager* SaveMgr = GI->GetSubsystem<UVSaveManager>())
    {
        SaveMgr->SaveToSlot(3); // 3 = auto-save slot
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVInnInteractable [%s]: Rest complete. Cost=%dg, CampfireTriggered=%s."),
        *GetName(), Cost, bCampfireTriggered ? TEXT("Yes") : TEXT("No"));

    // ── Step 8: Notify Blueprint ──────────────────────────────────────────
    // Blueprint handles:
    //   - "Waking up" transition animation / fade to morning
    //   - Optional manual save dialog
    //   - Opening the companion swap screen
    //   - Playing the campfire scene if bCampfireTriggered is true
    OnRestComplete(bCampfireTriggered);
}

int32 AVInnInteractable::GetRestCost() const
{
    // Return the appropriate constant based on inn type.
    return (InnType == EVInnType::Hamlet)
        ? ValdruunConstants::InnRestCostHamlet
        : ValdruunConstants::InnRestCostCapital;
}
