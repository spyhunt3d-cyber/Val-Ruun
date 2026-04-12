#include "VInnRestSequenceWidget.h"

// Full headers in .cpp — forward declarations are sufficient in the header.
#include "VGameConstants.h"
#include "Economy/VCurrencyManager.h"
#include "World/VTimeSubsystem.h"
#include "World/VWaystoneSubsystem.h"
#include "World/VZoneManager.h"                      // Phase 72 — current zone lookup
#include "Companions/VCampfireSystem.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VTacticalAdvisorSystem.h"       // Phase 72 — advisory step
#include "Characters/VBaseCharacter.h"
#include "UI/VNotificationSystem.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVInnRestSequenceWidget::NativeConstruct()
{
    Super::NativeConstruct();
    CurrentStep = EInnRestStep::Idle;
}


// =============================================================================
// ENTRY POINT
// =============================================================================

void UVInnRestSequenceWidget::BeginInnRest(int32 InCostGold, const FText& InInnDisplayName)
{
    if (CurrentStep != EInnRestStep::Idle)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget::BeginInnRest — sequence already running "
                    "(CurrentStep: %d). Ignoring duplicate call."),
               static_cast<int32>(CurrentStep));
        return;
    }

    // Store parameters for use across steps.
    CostGold        = InCostGold;
    InnDisplayName  = InInnDisplayName;

    bCampfireSceneTriggered = false;
    TriggeredSceneID        = NAME_None;

    // Start from the first step.
    CurrentStep = EInnRestStep::ShowCostConfirmation;
    ExecuteCurrentStep();
}

void UVInnRestSequenceWidget::AbortSequence()
{
    // Unbind the campfire scene delegate if it was bound but not yet consumed.
    if (CampfireSceneDelegateHandle.IsValid())
    {
        UVCampfireSystem* Campfire = GetCampfireSystem();
        if (Campfire)
        {
            Campfire->OnCampfireSceneTriggered.Remove(CampfireSceneDelegateHandle);
        }
        CampfireSceneDelegateHandle.Reset();
    }

    CurrentStep = EInnRestStep::Idle;
    OnSequenceAborted();
}


// =============================================================================
// ASYNC STEP COMPLETION NOTIFICATIONS
// =============================================================================

void UVInnRestSequenceWidget::NotifyCostConfirmed()
{
    if (CurrentStep != EInnRestStep::ShowCostConfirmation)
    {
        return;
    }
    // Player confirmed — advance to gold deduction.
    AdvanceStep();
}

void UVInnRestSequenceWidget::NotifyCostCancelled()
{
    if (CurrentStep != EInnRestStep::ShowCostConfirmation)
    {
        return;
    }
    // Player cancelled — abort cleanly, no gold deducted.
    AbortSequence();
}

void UVInnRestSequenceWidget::NotifyRestAnimationComplete()
{
    if (CurrentStep != EInnRestStep::PlayRestAnimation)
    {
        return;
    }
    AdvanceStep();
}

void UVInnRestSequenceWidget::NotifyCampfireSceneComplete()
{
    if (CurrentStep != EInnRestStep::PlayCampfireScene)
    {
        return;
    }
    AdvanceStep();
}

void UVInnRestSequenceWidget::NotifyCompanionSwapComplete()
{
    if (CurrentStep != EInnRestStep::ShowCompanionSwap)
    {
        return;
    }
    AdvanceStep();
}

void UVInnRestSequenceWidget::NotifyTacticalAdvisoryDismissed()
{
    if (CurrentStep != EInnRestStep::ShowTacticalAdvisory)
    {
        return;
    }
    AdvanceStep();
}

void UVInnRestSequenceWidget::NotifySaveOfferComplete()
{
    if (CurrentStep != EInnRestStep::ShowSaveOffer)
    {
        return;
    }
    AdvanceStep();
}


// =============================================================================
// STATE MACHINE
// =============================================================================

void UVInnRestSequenceWidget::AdvanceStep()
{
    // Increment to the next step in the enum.
    CurrentStep = static_cast<EInnRestStep>(
        static_cast<uint8>(CurrentStep) + 1u);

    ExecuteCurrentStep();
}

void UVInnRestSequenceWidget::ExecuteCurrentStep()
{
    switch (CurrentStep)
    {
        case EInnRestStep::ShowCostConfirmation:
            StepShowCostConfirmation();
            break;

        case EInnRestStep::DeductGold:
            StepDeductGold();
            break;

        case EInnRestStep::PlayRestAnimation:
            StepPlayRestAnimation();
            break;

        case EInnRestStep::RestorePartyHPMP:
            StepRestorePartyHPMP();
            break;

        case EInnRestStep::RestoreWaystoneCharges:
            StepRestoreWaystoneCharges();
            break;

        case EInnRestStep::AdvanceTimeMorning:
            StepAdvanceTimeMorning();
            break;

        case EInnRestStep::CheckCampfireScene:
            StepCheckCampfireScene();
            break;

        case EInnRestStep::PlayCampfireScene:
            StepPlayCampfireScene();
            break;

        case EInnRestStep::UpdateQuestBoards:
            StepUpdateQuestBoards();
            break;

        case EInnRestStep::ShowCompanionSwap:
            StepShowCompanionSwap();
            break;

        case EInnRestStep::ShowTacticalAdvisory:   // Phase 72
            StepShowTacticalAdvisory();
            break;

        case EInnRestStep::ShowSaveOffer:
            StepShowSaveOffer();
            break;

        case EInnRestStep::Complete:
            CurrentStep = EInnRestStep::Idle;
            OnSequenceComplete();
            break;

        default:
            UE_LOG(LogTemp, Error,
                   TEXT("VInnRestSequenceWidget::ExecuteCurrentStep — unexpected step "
                        "enum value %d. Aborting sequence."),
                   static_cast<int32>(CurrentStep));
            AbortSequence();
            break;
    }
}


// =============================================================================
// STEP IMPLEMENTATIONS
// =============================================================================

void UVInnRestSequenceWidget::StepShowCostConfirmation()
{
    // This step is async — Blueprint's VConfirmationDialogWidget calls
    // NotifyCostConfirmed() or NotifyCostCancelled() when the player responds.
    // VInnRestSequenceWidget does not hold a direct reference to the dialog;
    // Blueprint wires the delegates after ShowDialog() is called.

    // Blueprint reads GetInnCostGold() and InnDisplayName to populate the dialog.
    // Nothing to do in C++ — the async work is Blueprint's responsibility.
    // (This function exists as a clear documentation anchor in the state machine.)

    UE_LOG(LogTemp, Log,
           TEXT("VInnRestSequenceWidget: Step 1 — waiting for cost confirmation dialog."));
}

void UVInnRestSequenceWidget::StepDeductGold()
{
    // Deduct gold. If this fails (shouldn't happen after cost confirmation),
    // abort and log a clear error.
    UVCurrencyManager* Currency = GetCurrencyManager();
    if (!Currency)
    {
        AbortSequence();
        return;
    }

    if (!Currency->SpendGold(CostGold))
    {
        UE_LOG(LogTemp, Error,
               TEXT("VInnRestSequenceWidget::StepDeductGold — SpendGold(%d) failed "
                    "after cost was confirmed. Aborting inn rest."), CostGold);
        AbortSequence();
        return;
    }

    // Gold deducted — synchronous, advance immediately.
    AdvanceStep();
}

void UVInnRestSequenceWidget::StepPlayRestAnimation()
{
    // Fire the Blueprint event — async, waits for NotifyRestAnimationComplete().
    OnPlayRestAnimation();
}

void UVInnRestSequenceWidget::StepRestorePartyHPMP()
{
    // Get all party actors and restore HP/MP to their max values.
    UVCompanionManager* Companions = GetCompanionManager();
    if (!Companions)
    {
        // Non-fatal — skip restore and continue.
        AdvanceStep();
        return;
    }

    // GetPartyActors() returns the protagonist + active companions as actor pointers.
    TArray<AVBaseCharacter*> PartyActors = Companions->GetPartyActors();
    for (AVBaseCharacter* Member : PartyActors)
    {
        if (Member)
        {
            // FullRestore sets CurrentHP = MaxHP and CurrentMP = MaxHP using the
            // character's current stat block (buffs do not inflate the rest cap).
            Member->FullRestore();
        }
    }

    // Queue a notification informing the player their party is fully rested.
    UVNotificationSystem* Notif = GetNotificationSystem();
    if (Notif)
    {
        Notif->QueueNotificationString(
            EVNotificationType::ItemReceived,
            TEXT("Party fully rested — HP and MP restored."));
    }

    // Synchronous step — advance immediately.
    AdvanceStep();
}

void UVInnRestSequenceWidget::StepRestoreWaystoneCharges()
{
    // Restore all Waystone charges to MaxCharges.
    UVWaystoneSubsystem* Waystones = GetWaystoneSubsystem();
    if (Waystones)
    {
        Waystones->RestoreCharges();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget::StepRestoreWaystoneCharges — "
                    "VWaystoneSubsystem not found. Waystone charges not restored."));
    }

    // Synchronous step.
    AdvanceStep();
}

void UVInnRestSequenceWidget::StepAdvanceTimeMorning()
{
    // Set time to 8 AM so the player wakes in daylight.
    UVTimeSubsystem* Time = GetTimeSubsystem();
    if (Time)
    {
        Time->SetTimeOfDay(ValdruunConstants::InnRestMorningTime);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget::StepAdvanceTimeMorning — "
                    "VTimeSubsystem not found. Time not advanced."));
    }

    // Synchronous step.
    AdvanceStep();
}

void UVInnRestSequenceWidget::StepCheckCampfireScene()
{
    UVCampfireSystem* Campfire = GetCampfireSystem();
    UVCompanionManager* Companions = GetCompanionManager();

    if (!Campfire || !Companions)
    {
        // Cannot check — skip the campfire step.
        bCampfireSceneTriggered = false;
        AdvanceStep();
        return;
    }

    // Bind a one-shot delegate to capture the scene ID before TriggerInnRest fires it.
    // We remove the binding immediately after capturing so it does not persist.
    CampfireSceneDelegateHandle = Campfire->OnCampfireSceneTriggered.AddLambda(
        [this](FName SceneID)
        {
            TriggeredSceneID = SceneID;
        });

    // TriggerInnRest evaluates eligibility and broadcasts OnCampfireSceneTriggered if a
    // scene qualifies. The lambda above captures the scene ID synchronously.
    const TArray<FName> Recruited = Companions->GetAllRecruitedCompanions();
    const TArray<FName> Active    = Companions->GetActiveParty();

    bCampfireSceneTriggered = Campfire->TriggerInnRest(Recruited, Active);

    // Unbind immediately — we only needed the ID once.
    Campfire->OnCampfireSceneTriggered.Remove(CampfireSceneDelegateHandle);
    CampfireSceneDelegateHandle.Reset();

    if (!bCampfireSceneTriggered)
    {
        // No scene eligible — skip Step 8 by advancing twice.
        // We are at CheckCampfireScene; AdvanceStep moves to PlayCampfireScene.
        // We skip that and call AdvanceStep again to reach UpdateQuestBoards.
        AdvanceStep();  // → PlayCampfireScene
        AdvanceStep();  // → UpdateQuestBoards (skip the async step)
    }
    else
    {
        // Scene selected — advance normally into the async PlayCampfireScene step.
        AdvanceStep();
    }
}

void UVInnRestSequenceWidget::StepPlayCampfireScene()
{
    // Fire the Blueprint event — async, waits for NotifyCampfireSceneComplete().
    OnPlayCampfireScene(TriggeredSceneID);
}

void UVInnRestSequenceWidget::StepUpdateQuestBoards()
{
    // VRumorBoard rotates boards automatically on OnChapterChanged (event-driven).
    // There is no per-inn-rest board update required — the chapter transition delegate
    // handles all rotation. This step is a deliberate placeholder so future systems
    // (e.g., a per-day board refresh) have a clean hook point without restructuring
    // the sequence enum.
    //
    // If per-rest board logic is needed in the future, add it here via
    // GetGameInstance()->GetSubsystem<UVRumorBoard>().

    // Synchronous step — advance immediately.
    AdvanceStep();
}

void UVInnRestSequenceWidget::StepShowCompanionSwap()
{
    // Fire the Blueprint event — async, waits for NotifyCompanionSwapComplete().
    OnShowCompanionSwap();
}

void UVInnRestSequenceWidget::StepShowTacticalAdvisory()
{
    // Phase 72 — show tactical advisory for the zone the player is resting in.
    // If the zone has no ThreatData (city / safe zone), skip this step immediately.

    UGameInstance* GI = GetGameInstance();
    UVTacticalAdvisorSystem* Advisor = GI ? GI->GetSubsystem<UVTacticalAdvisorSystem>() : nullptr;
    UVZoneManager*           Zones   = GI ? GI->GetSubsystem<UVZoneManager>()           : nullptr;

    if (!Advisor || !Zones)
    {
        // Subsystems not available — skip the advisory step silently.
        AdvanceStep();
        return;
    }

    const FName CurrentZoneID = Zones->GetCurrentZoneID();
    if (CurrentZoneID.IsNone())
    {
        AdvanceStep();
        return;
    }

    // Check whether this zone has a ThreatData asset. Cities and safe zones
    // return null — skip the advisory for those automatically so the inn rest
    // flow doesn't awkwardly show "Low threat / no enemies" for Firstaria.
    const UVZoneThreatData* ThreatData = Advisor->GetZoneThreatData(CurrentZoneID);
    if (!ThreatData)
    {
        UE_LOG(LogTemp, Log,
               TEXT("VInnRestSequenceWidget::StepShowTacticalAdvisory — zone '%s' "
                    "has no ThreatData. Skipping advisory step."),
               *CurrentZoneID.ToString());
        AdvanceStep();
        return;
    }

    // Zone has threat data — show the advisory. Async: waits for
    // NotifyTacticalAdvisoryDismissed() when the player closes the panel.
    UE_LOG(LogTemp, Log,
           TEXT("VInnRestSequenceWidget::StepShowTacticalAdvisory — showing advisory for '%s'."),
           *CurrentZoneID.ToString());

    OnShowTacticalAdvisory(CurrentZoneID);
}

void UVInnRestSequenceWidget::StepShowSaveOffer()
{
    // Fire the Blueprint event — async, waits for NotifySaveOfferComplete().
    OnShowSaveOffer();
}


// =============================================================================
// SUBSYSTEM ACCESSORS
// =============================================================================

UVCurrencyManager* UVInnRestSequenceWidget::GetCurrencyManager() const
{
    UGameInstance* GI = GetGameInstance();
    UVCurrencyManager* Manager = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;
    if (!Manager)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VInnRestSequenceWidget — VCurrencyManager not available."));
    }
    return Manager;
}

UVTimeSubsystem* UVInnRestSequenceWidget::GetTimeSubsystem() const
{
    UGameInstance* GI = GetGameInstance();
    UVTimeSubsystem* Sub = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr;
    if (!Sub)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget — VTimeSubsystem not available."));
    }
    return Sub;
}

UVCampfireSystem* UVInnRestSequenceWidget::GetCampfireSystem() const
{
    UGameInstance* GI = GetGameInstance();
    UVCampfireSystem* Sys = GI ? GI->GetSubsystem<UVCampfireSystem>() : nullptr;
    if (!Sys)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget — VCampfireSystem not available."));
    }
    return Sys;
}

UVWaystoneSubsystem* UVInnRestSequenceWidget::GetWaystoneSubsystem() const
{
    UGameInstance* GI = GetGameInstance();
    UVWaystoneSubsystem* Sub = GI ? GI->GetSubsystem<UVWaystoneSubsystem>() : nullptr;
    if (!Sub)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget — VWaystoneSubsystem not available."));
    }
    return Sub;
}

UVNotificationSystem* UVInnRestSequenceWidget::GetNotificationSystem() const
{
    UGameInstance* GI = GetGameInstance();
    return GI ? GI->GetSubsystem<UVNotificationSystem>() : nullptr;
}

UVCompanionManager* UVInnRestSequenceWidget::GetCompanionManager() const
{
    UGameInstance* GI = GetGameInstance();
    UVCompanionManager* Mgr = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr;
    if (!Mgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInnRestSequenceWidget — VCompanionManager not available."));
    }
    return Mgr;
}
