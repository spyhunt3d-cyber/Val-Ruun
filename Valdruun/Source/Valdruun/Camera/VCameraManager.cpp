#include "VCameraManager.h"

// Camera actor types we spawn and blend between.
#include "Camera/VExplorationCamera.h"
#include "Camera/VCombatCamera.h"

// VGameFlowManager  -  we bind to OnFlowStateChanged for automatic transitions.
#include "VGameFlowManager.h"

// VValdruunGameInstance  -  reads bReducedVisualEffects for the shake toggle.
#include "UI/VValdruunGameInstance.h"

// VGameConstants  -  all camera timing, distance, and shake scale values.
#include "VGameConstants.h"

// UCameraShakeBase  -  needed to call StartCameraShake().
#include "Camera/CameraShakeBase.h"

// APlayerController  -  used to get the owning controller for SetViewTarget.
#include "GameFramework/PlayerController.h"

// APawn  -  used to get the protagonist from the player controller in SpawnCameraActors.
#include "GameFramework/Pawn.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVCameraManager::AVCameraManager()
{
    // APlayerCameraManager does not tick by default in UE5.
    // We do not need tick  -  all camera behavior is event-driven via the Notify API.
    // The individual camera actors (AVExplorationCamera, AVCombatCamera) tick for themselves.
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVCameraManager::BeginPlay()
{
    Super::BeginPlay();

    // Spawn the two camera actors and bind the exploration camera to the protagonist.
    SpawnCameraActors();

    // Bind to VGameFlowManager so combat entry/exit automatically switches cameras.
    BindToGameFlowManager();

    // Read the current accessibility settings to initialize bReduceShake.
    RefreshAccessibilitySettings();
}


// =============================================================================
// ACCESSIBILITY
// =============================================================================

void AVCameraManager::RefreshAccessibilitySettings()
{
    // Read bReducedVisualEffects from the current saved settings.
    // When the player enables this, all camera shakes are suppressed.
    const UVValdruunGameInstance* GI = GetWorld()
        ? Cast<UVValdruunGameInstance>(GetWorld()->GetGameInstance())
        : nullptr;

    if (GI)
    {
        bReduceShake = GI->GetCurrentSettings().bReducedVisualEffects;
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::RefreshAccessibilitySettings  -  could not reach VValdruunGameInstance. "
                 "bReduceShake will remain at its current value (%s)."),
            bReduceShake ? TEXT("true") : TEXT("false"));
    }
}


// =============================================================================
// NOTIFY API
// =============================================================================

void AVCameraManager::NotifyCombatStarted(FVector BattleCenter)
{
    if (!CombatCamera)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::NotifyCombatStarted  -  CombatCamera is null. "
                 "Assign CombatCameraClass in BP_VCameraManager."));
        return;
    }

    // Position the combat camera over the battle grid.
    CombatCamera->InitializeForCombat(BattleCenter);

    // Blend the view target from the exploration camera to the combat camera.
    SetViewTargetWithBlend_Internal(CombatCamera, ValdruunConstants::CameraExplorationToCombatBlendTime);
    bCombatCameraActive = true;

    UE_LOG(LogTemp, Log,
        TEXT("AVCameraManager::NotifyCombatStarted  -  blending to combat camera (%.2fs)."),
        ValdruunConstants::CameraExplorationToCombatBlendTime);
}

void AVCameraManager::NotifyCombatEnded()
{
    if (!ExplorationCamera)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::NotifyCombatEnded  -  ExplorationCamera is null. "
                 "Assign ExplorationCameraClass in BP_VCameraManager."));
        return;
    }

    // Restore standard FOV on the combat camera for the next encounter.
    if (CombatCamera)
    {
        CombatCamera->SetBossFightMode(false);
    }

    // Blend back to the exploration camera.
    SetViewTargetWithBlend_Internal(ExplorationCamera, ValdruunConstants::CameraCombatToExplorationBlendTime);
    bCombatCameraActive = false;

    UE_LOG(LogTemp, Log,
        TEXT("AVCameraManager::NotifyCombatEnded  -  blending back to exploration camera (%.2fs)."),
        ValdruunConstants::CameraCombatToExplorationBlendTime);
}

void AVCameraManager::NotifyActiveCharacterChanged(AActor* NewActiveCharacter)
{
    // Only the combat camera handles turn focus.
    if (!CombatCamera || !bCombatCameraActive)
    {
        return;
    }

    CombatCamera->FocusOnCharacter(NewActiveCharacter);
}

void AVCameraManager::NotifyBurstPhaseStarted()
{
    // Burst Phase: push in on the active character AND play the heavy shake.
    if (CombatCamera && bCombatCameraActive)
    {
        CombatCamera->StartBurstPushIn();
    }

    // Play the heavy shake  -  most dramatic moment in standard combat.
    if (!bReduceShake && ShakeClass_BurstActivation)
    {
        StartCameraShake(ShakeClass_BurstActivation, ValdruunConstants::CameraShakeHeavyScale);
    }

    UE_LOG(LogTemp, Log, TEXT("AVCameraManager::NotifyBurstPhaseStarted  -  push-in started."));
}

void AVCameraManager::NotifyBurstPhaseEnded()
{
    if (CombatCamera && bCombatCameraActive)
    {
        CombatCamera->StartBurstPullBack();
    }

    UE_LOG(LogTemp, Log, TEXT("AVCameraManager::NotifyBurstPhaseEnded  -  pull-back started."));
}

void AVCameraManager::NotifyBossEncounterStarted()
{
    if (CombatCamera && bCombatCameraActive)
    {
        CombatCamera->SetBossFightMode(true);
    }

    UE_LOG(LogTemp, Log, TEXT("AVCameraManager::NotifyBossEncounterStarted  -  boss FOV applied."));
}

void AVCameraManager::NotifyBossPhaseTransition()
{
    if (!CombatCamera || !bCombatCameraActive)
    {
        return;
    }

    CombatCamera->StartPhaseTransition();

    UE_LOG(LogTemp, Log, TEXT("AVCameraManager::NotifyBossPhaseTransition  -  phase transition beat started."));
}

void AVCameraManager::NotifyHeavyAttackLanded()
{
    // Light shake  -  reinforces impact of heavy attacks without distracting.
    if (!bReduceShake && ShakeClass_HeavyAttack)
    {
        StartCameraShake(ShakeClass_HeavyAttack, ValdruunConstants::CameraShakeLightScale);
    }
}

void AVCameraManager::NotifyStaggerOccurred()
{
    // Medium shake  -  communicates the weight of depleting all Null Shield layers.
    if (!bReduceShake && ShakeClass_Stagger)
    {
        StartCameraShake(ShakeClass_Stagger, ValdruunConstants::CameraShakeMediumScale);
    }

    UE_LOG(LogTemp, Log, TEXT("AVCameraManager::NotifyStaggerOccurred  -  medium shake played."));
}

void AVCameraManager::NotifyEnteredBuilding()
{
    if (ExplorationCamera && !bCombatCameraActive)
    {
        ExplorationCamera->TransitionToInterior();
    }
}

void AVCameraManager::NotifyExitedBuilding()
{
    if (ExplorationCamera && !bCombatCameraActive)
    {
        ExplorationCamera->TransitionToExterior();
    }
}


// =============================================================================
// QUERY
// =============================================================================

bool AVCameraManager::IsInCombatCamera() const
{
    return bCombatCameraActive;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void AVCameraManager::SpawnCameraActors()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVCameraManager::SpawnCameraActors  -  GetWorld() returned null. "
                 "Camera actors cannot be spawned."));
        return;
    }

    // ── Spawn exploration camera ──────────────────────────────────────────
    if (ExplorationCameraClass)
    {
        ExplorationCamera = World->SpawnActor<AVExplorationCamera>(
            ExplorationCameraClass,
            FVector::ZeroVector,
            FRotator::ZeroRotator);

        if (ExplorationCamera)
        {
            // Bind it to the protagonist pawn immediately so it starts following.
            APlayerController* PC = GetOwningPlayerController();
            if (PC && PC->GetPawn())
            {
                ExplorationCamera->Initialize(PC->GetPawn());
            }
            else
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("AVCameraManager::SpawnCameraActors  -  PlayerController has no pawn yet. "
                         "Call ExplorationCamera->Initialize(Pawn) manually after the protagonist spawns."));
            }

            // Start with the exploration camera as the view target (default overworld state).
            SetViewTargetWithBlend_Internal(ExplorationCamera, 0.0f);
        }
        else
        {
            UE_LOG(LogTemp, Error,
                TEXT("AVCameraManager::SpawnCameraActors  -  failed to spawn ExplorationCamera. "
                     "Check that ExplorationCameraClass is a valid spawnable actor."));
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::SpawnCameraActors  -  ExplorationCameraClass is not assigned. "
                 "Set it in BP_VCameraManager's Class Defaults."));
    }

    // ── Spawn combat camera ───────────────────────────────────────────────
    if (CombatCameraClass)
    {
        CombatCamera = World->SpawnActor<AVCombatCamera>(
            CombatCameraClass,
            FVector::ZeroVector,
            FRotator::ZeroRotator);

        if (!CombatCamera)
        {
            UE_LOG(LogTemp, Error,
                TEXT("AVCameraManager::SpawnCameraActors  -  failed to spawn CombatCamera. "
                     "Check that CombatCameraClass is a valid spawnable actor."));
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::SpawnCameraActors  -  CombatCameraClass is not assigned. "
                 "Set it in BP_VCameraManager's Class Defaults."));
    }
}

void AVCameraManager::BindToGameFlowManager()
{
    // VGameFlowManager is a UGameInstanceSubsystem  -  always available via GetGameInstance().
    UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;

    if (FlowMgr)
    {
        // Bind HandleFlowStateChanged so camera transitions happen automatically
        // when VGameFlowManager calls TransitionToState().
        FlowMgr->OnFlowStateChanged.AddDynamic(this, &AVCameraManager::HandleFlowStateChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::BindToGameFlowManager  -  VGameFlowManager not found. "
                 "Camera will not automatically transition on state changes. "
                 "Call NotifyCombatStarted/Ended manually from the BattleManager."));
    }
}

void AVCameraManager::HandleFlowStateChanged(EVGameFlowState OldState, EVGameFlowState NewState)
{
    // We only care about transitions into and out of Combat.
    // All other state changes (Cutscene, ChapterTransition, etc.) are handled
    // by VCinematicManager and other systems  -  this camera manager stays out of their way.

    if (NewState == EVGameFlowState::Combat && OldState == EVGameFlowState::Exploring)
    {
        // Entering combat from exploration.
        // The BattleManager must call NotifyCombatStarted(BattleCenter) separately
        // because we don't know the battle center here  -  it comes from the encounter.
        // This handler only logs the state change so there is no silent failure.
        UE_LOG(LogTemp, Log,
            TEXT("AVCameraManager::HandleFlowStateChanged  -  Combat entered. "
                 "Waiting for BattleManager to call NotifyCombatStarted(BattleCenter)."));
    }
    else if (NewState == EVGameFlowState::Exploring && OldState == EVGameFlowState::Combat)
    {
        // Returning from combat to exploration  -  transition back immediately.
        NotifyCombatEnded();
    }
}

void AVCameraManager::SetViewTargetWithBlend_Internal(
    AActor*                  NewTarget,
    float                    BlendTime,
    EViewTargetBlendFunction BlendFunction)
{
    if (!NewTarget)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::SetViewTargetWithBlend_Internal  -  NewTarget is null. Skipping."));
        return;
    }

    APlayerController* PC = GetOwningPlayerController();
    if (!PC)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCameraManager::SetViewTargetWithBlend_Internal  -  no owning PlayerController. "
                 "Cannot set view target."));
        return;
    }

    // Build the transition parameters.
    FViewTargetTransitionParams Params;
    Params.BlendTime     = BlendTime;
    Params.BlendFunction = BlendFunction;

    // SetViewTarget on the PlayerController blends to the new view target.
    PC->SetViewTarget(NewTarget, Params);
}
