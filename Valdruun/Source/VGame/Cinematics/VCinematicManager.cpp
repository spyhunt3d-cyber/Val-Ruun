#include "VCinematicManager.h"

// TypeB widget  -  created by this manager for illustrated-panel cinematics.
#include "VCutsceneWidget.h"

// DataAsset panels carry EVMotifScene and bTriggerSevenfoldMotif.
// VCinematicData.h is already included via VCinematicManager.h.

// Quest flag persistence  -  used for per-beat flags and the completion flag.
#include "Quests/VQuestManager.h"

// Sevenfold Motif tracker  -  triggered when a panel's bTriggerSevenfoldMotif is true.
#include "Audio/VSevenfoldTracker.h"

// Player controller  -  for input context switching and skip delegate binding.
#include "Input/VPlayerController.h"

// CreateWidget requires a world context. Blueprint.h gives us CreateWidget<>.
#include "Blueprint/UserWidget.h"

// Constants (CinematicPanelFadeSeconds, OpeningCinematicBeatCount).
#include "VGameConstants.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogCinematic, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCinematicManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // All state defaults are initialized in-class (header). Nothing to do here.
    // Subsystem binding happens at PlayCinematic() time when the world is ready.

    UE_LOG(LogCinematic, Log, TEXT("VCinematicManager initialized."));
}

void UVCinematicManager::Deinitialize()
{
    // If a cinematic is playing when the game session tears down
    // (level unload, application quit), end it cleanly to unbind delegates
    // and avoid dangling references.
    if (bIsPlayingCinematic)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::Deinitialize: Cinematic '%s' was still playing during shutdown. Force-ending."),
            *CurrentCinematicData->CinematicID.ToString());

        // Pass false  -  this is not a player skip; it's a forced teardown.
        EndCinematic(false);
    }

    Super::Deinitialize();
}


// ─────────────────────────────────────────────────────────────────────────────
// PUBLIC API
// ─────────────────────────────────────────────────────────────────────────────

void UVCinematicManager::PlaySceneByID(FName SceneID)
{
    // Find the registered scene with this ID and delegate to PlayCinematic.
    for (UVCinematicData* Scene : RegisteredGalleryScenes)
    {
        if (Scene && Scene->CinematicID == SceneID)
        {
            PlayCinematic(Scene);
            return;
        }
    }

    UE_LOG(LogCinematic, Warning,
        TEXT("VCinematicManager::PlaySceneByID: No registered scene found with ID '%s'. "
             "Add it to RegisteredGalleryScenes in BP_CinematicManager."),
        *SceneID.ToString());
}

void UVCinematicManager::PlayCinematic(UVCinematicData* CinematicData)
{
    // Validate the data asset before doing anything.
    if (!CinematicData)
    {
        UE_LOG(LogCinematic, Error,
            TEXT("VCinematicManager::PlayCinematic: CinematicData is null. Aborting."));
        return;
    }

    if (CinematicData->CinematicID == NAME_None)
    {
        UE_LOG(LogCinematic, Error,
            TEXT("VCinematicManager::PlayCinematic: CinematicData has no CinematicID set. Aborting."));
        return;
    }

    // Prevent re-entrant calls. Only one cinematic plays at a time.
    if (bIsPlayingCinematic)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::PlayCinematic: '%s' requested but '%s' is already playing. Ignoring."),
            *CinematicData->CinematicID.ToString(),
            *CurrentCinematicData->CinematicID.ToString());
        return;
    }

    // Shared setup: input context, skip binding, state flags, delegate broadcast.
    BeginCinematic(CinematicData);

    // Dispatch based on type.
    if (CinematicData->CinematicType == EVCinematicType::TypeB)
    {
        // TypeB: create the illustrated-panel widget and start panel playback.
        if (!CutsceneWidgetClass)
        {
            UE_LOG(LogCinematic, Error,
                TEXT("VCinematicManager::PlayCinematic: CutsceneWidgetClass is not set on the "
                     "Blueprint subclass of VCinematicManager. TypeB cinematic '%s' cannot play. "
                     "Set CutsceneWidgetClass in the editor to fix this."),
                *CinematicData->CinematicID.ToString());

            // Clean up the begun state so the subsystem isn't left half-initialized.
            EndCinematic(false);
            return;
        }

        UWorld* World = GetGameInstance()->GetWorld();
        if (!World)
        {
            UE_LOG(LogCinematic, Error,
                TEXT("VCinematicManager::PlayCinematic: No valid UWorld available for CreateWidget. Aborting."));
            EndCinematic(false);
            return;
        }

        // Create the widget and add it to the viewport at a high Z-order so it
        // draws on top of everything else (HUD, dialogue, etc.).
        CurrentTypeBWidget = CreateWidget<UVCutsceneWidget>(World, CutsceneWidgetClass);
        if (!CurrentTypeBWidget)
        {
            UE_LOG(LogCinematic, Error,
                TEXT("VCinematicManager::PlayCinematic: CreateWidget failed for '%s'. Aborting."),
                *CinematicData->CinematicID.ToString());
            EndCinematic(false);
            return;
        }

        // Bind to widget delegates so we know when panels advance and when
        // all panels are complete.
        CurrentTypeBWidget->OnPanelAdvanced.AddDynamic(
            this, &UVCinematicManager::HandlePanelAdvanced);
        CurrentTypeBWidget->OnPanelSequenceComplete.AddDynamic(
            this, &UVCinematicManager::HandleTypeBComplete);

        // Z-order 200 puts it above normal HUD (100) but below debug UI.
        CurrentTypeBWidget->AddToViewport(200);

        // Tell the widget to begin panel playback.
        CurrentTypeBWidget->PlayPanels(CinematicData);

        UE_LOG(LogCinematic, Log,
            TEXT("VCinematicManager: TypeB cinematic '%s' started (%d panels)."),
            *CinematicData->CinematicID.ToString(),
            CinematicData->Panels.Num());
    }
    else
    {
        // TypeA: broadcast so Blueprint level actors can play the LevelSequence.
        // The Blueprint is responsible for camera, character animation, and timing.
        // When the sequence finishes, it calls NotifyTypeASequenceComplete().
        if (!CinematicData->SequenceAsset)
        {
            UE_LOG(LogCinematic, Warning,
                TEXT("VCinematicManager::PlayCinematic: TypeA cinematic '%s' has no SequenceAsset assigned. "
                     "Blueprint will receive OnTypeACinematicRequested with a null sequence."),
                *CinematicData->CinematicID.ToString());
        }

        OnTypeACinematicRequested.Broadcast(CinematicData);

        UE_LOG(LogCinematic, Log,
            TEXT("VCinematicManager: TypeA cinematic '%s' requested. Waiting for Blueprint to complete it."),
            *CinematicData->CinematicID.ToString());
    }
}

void UVCinematicManager::SkipCurrentCinematic()
{
    // Only skip if a cinematic is actually playing.
    if (!bIsPlayingCinematic)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::SkipCurrentCinematic called but no cinematic is playing."));
        return;
    }

    // Respect the bCanSkip flag. If the current cinematic cannot be skipped,
    // silently ignore the request (the PlayerController hold timer already fires
    // without checking this flag, so we check here).
    if (!CurrentCinematicData->bCanSkip)
    {
        UE_LOG(LogCinematic, Log,
            TEXT("VCinematicManager::SkipCurrentCinematic: Cinematic '%s' has bCanSkip = false. Ignoring skip."),
            *CurrentCinematicData->CinematicID.ToString());
        return;
    }

    UE_LOG(LogCinematic, Log,
        TEXT("VCinematicManager: Cinematic '%s' skipped by player."),
        *CurrentCinematicData->CinematicID.ToString());

    // For TypeB: tell the widget to jump to the end immediately (skips remaining panels).
    if (CurrentCinematicData->CinematicType == EVCinematicType::TypeB
        && CurrentTypeBWidget)
    {
        // SkipToEnd() stops panel timers and voice audio without advancing normally.
        // HandleTypeBComplete() will be called after this, but we're about to call
        // EndCinematic(true) directly, so unbind first to avoid double-ending.
        CurrentTypeBWidget->OnPanelSequenceComplete.RemoveDynamic(
            this, &UVCinematicManager::HandleTypeBComplete);
        CurrentTypeBWidget->SkipToEnd();
    }

    // For TypeA: Blueprint handles cleanup (stops the sequence) via the
    // bWasSkipped result of OnCinematicEnded.

    // End the cinematic with bWasSkipped = true.
    EndCinematic(true);
}

bool UVCinematicManager::IsPlayingCinematic() const
{
    return bIsPlayingCinematic;
}

FName UVCinematicManager::GetCurrentCinematicID() const
{
    if (CurrentCinematicData)
    {
        return CurrentCinematicData->CinematicID;
    }
    return NAME_None;
}

void UVCinematicManager::NotifyTypeASequenceComplete()
{
    // Validate state: only meaningful during a TypeA cinematic.
    if (!bIsPlayingCinematic)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::NotifyTypeASequenceComplete called but no cinematic is playing."));
        return;
    }

    if (CurrentCinematicData->CinematicType != EVCinematicType::TypeA)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::NotifyTypeASequenceComplete called during a TypeB cinematic '%s'. Ignored."),
            *CurrentCinematicData->CinematicID.ToString());
        return;
    }

    UE_LOG(LogCinematic, Log,
        TEXT("VCinematicManager: TypeA cinematic '%s' complete (Blueprint notification received)."),
        *CurrentCinematicData->CinematicID.ToString());

    // Natural completion  -  player did not skip.
    EndCinematic(false);
}

void UVCinematicManager::NotifyBeatCompleted(int32 BeatIndex)
{
    // Must be in an active cinematic to process beats.
    if (!bIsPlayingCinematic || !CurrentCinematicData)
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::NotifyBeatCompleted(%d) called outside of an active cinematic. Ignored."),
            BeatIndex);
        return;
    }

    // Validate beat index. For TypeB this is the panel index; for TypeA it is
    // a caller-provided beat number. Both must be >= 0.
    if (BeatIndex < 0)
    {
        UE_LOG(LogCinematic, Error,
            TEXT("VCinematicManager::NotifyBeatCompleted: BeatIndex %d is negative. Ignored."),
            BeatIndex);
        return;
    }

    // For TypeB cinematics, get beat data from the Panels array.
    // TypeA cinematics may or may not have matching Panels entries  -  we only
    // read panel data if the index is in range.
    const bool bHasPanelData =
        CurrentCinematicData->CinematicType == EVCinematicType::TypeB
        && CurrentCinematicData->Panels.IsValidIndex(BeatIndex);

    // ── Step 1: Set the per-beat quest flag ──────────────────────────────────
    if (bHasPanelData)
    {
        const FCinematicPanel& Panel = CurrentCinematicData->Panels[BeatIndex];

        if (Panel.BeatFlagName != NAME_None)
        {
            UVQuestManager* QM = GetGameInstance()->GetSubsystem<UVQuestManager>();
            if (QM)
            {
                // Record that this beat has been seen. Value 1 = seen.
                QM->SetFlag(Panel.BeatFlagName, 1);

                UE_LOG(LogCinematic, Log,
                    TEXT("VCinematicManager: Beat %d flag '%s' = 1."),
                    BeatIndex, *Panel.BeatFlagName.ToString());
            }
            else
            {
                UE_LOG(LogCinematic, Error,
                    TEXT("VCinematicManager::NotifyBeatCompleted: VQuestManager not found. Beat flag not persisted."));
            }
        }

        // ── Step 2: Trigger Sevenfold Motif if this panel calls for it ──────
        if (Panel.bTriggerSevenfoldMotif)
        {
            UVSevenfoldTracker* Tracker = GetGameInstance()->GetSubsystem<UVSevenfoldTracker>();
            if (Tracker)
            {
                Tracker->NotifyMotifAppearance(Panel.MotifScene);

                UE_LOG(LogCinematic, Log,
                    TEXT("VCinematicManager: Beat %d triggered Sevenfold Motif scene '%s'."),
                    BeatIndex,
                    *UEnum::GetValueAsString(Panel.MotifScene));
            }
            else
            {
                UE_LOG(LogCinematic, Error,
                    TEXT("VCinematicManager::NotifyBeatCompleted: VSevenfoldTracker not found. Motif not triggered."));
            }
        }
    }

    // ── Step 3: Broadcast beat completed delegate ────────────────────────────
    OnCinematicBeatCompleted.Broadcast(CurrentCinematicData->CinematicID, BeatIndex);

    UE_LOG(LogCinematic, Log,
        TEXT("VCinematicManager: Beat %d of cinematic '%s' complete."),
        BeatIndex, *CurrentCinematicData->CinematicID.ToString());
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCinematicManager::BeginCinematic(UVCinematicData* CinematicData)
{
    // Store the current cinematic and flip the active flag.
    CurrentCinematicData = CinematicData;
    bIsPlayingCinematic  = true;
    bCurrentWasSkipped   = false;

    // Switch to Cutscene input context  -  blocks all input except Skip hold.
    AVValdruunPlayerController* PC = GetVPlayerController();
    if (PC)
    {
        PC->SetInputContextCutscene();

        // Bind skip delegate only if the cinematic allows skipping.
        // This prevents the skip confirm event from firing even if the player holds.
        if (CinematicData->bCanSkip)
        {
            PC->OnSkipCutsceneConfirmed.AddDynamic(
                this, &UVCinematicManager::HandleSkipConfirmed);
        }
    }
    else
    {
        UE_LOG(LogCinematic, Warning,
            TEXT("VCinematicManager::BeginCinematic: Could not get VPlayerController. "
                 "Input context NOT switched to Cutscene."));
    }

    // Announce that the cinematic has started. VGameFlowManager listens here
    // to transition flow state → Cutscene.
    OnCinematicStarted.Broadcast(CinematicData->CinematicID);

    UE_LOG(LogCinematic, Log,
        TEXT("VCinematicManager: BeginCinematic '%s' (Type: %s, CanSkip: %s)."),
        *CinematicData->CinematicID.ToString(),
        *UEnum::GetValueAsString(CinematicData->CinematicType),
        CinematicData->bCanSkip ? TEXT("true") : TEXT("false"));
}

void UVCinematicManager::EndCinematic(bool bWasSkipped)
{
    // Guard: don't run teardown if we're not in an active cinematic.
    // (Can happen if Deinitialize() is called when nothing is playing.)
    if (!bIsPlayingCinematic || !CurrentCinematicData)
    {
        return;
    }

    const FName EndingCinematicID = CurrentCinematicData->CinematicID;

    // ── Step 1: Unbind skip delegate ─────────────────────────────────────────
    AVValdruunPlayerController* PC = GetVPlayerController();
    if (PC && CurrentCinematicData->bCanSkip)
    {
        // Only unbind if we actually bound (bCanSkip was true at begin time).
        PC->OnSkipCutsceneConfirmed.RemoveDynamic(
            this, &UVCinematicManager::HandleSkipConfirmed);
    }

    // ── Step 2: Restore Exploration input context ─────────────────────────────
    if (PC)
    {
        // Exploration is the correct default after any cinematic  - 
        // cinematic → Exploring is the only post-cutscene state (GDD § 6).
        // VGameFlowManager will also receive OnCinematicEnded and can confirm the state.
        PC->SetInputContextExploration();
    }

    // ── Step 3: Set completion quest flag ────────────────────────────────────
    // The completion flag is always set, whether the cinematic was skipped or not.
    // This ensures "OpeningCinematic_Seen" = 1 even if the player skips on NG+.
    if (CurrentCinematicData->OnCompleteFlagName != NAME_None)
    {
        UVQuestManager* QM = GetGameInstance()->GetSubsystem<UVQuestManager>();
        if (QM)
        {
            QM->SetFlag(CurrentCinematicData->OnCompleteFlagName,
                        CurrentCinematicData->OnCompleteFlagValue);

            UE_LOG(LogCinematic, Log,
                TEXT("VCinematicManager: Completion flag '%s' = %d set."),
                *CurrentCinematicData->OnCompleteFlagName.ToString(),
                CurrentCinematicData->OnCompleteFlagValue);
        }
        else
        {
            UE_LOG(LogCinematic, Error,
                TEXT("VCinematicManager::EndCinematic: VQuestManager not found. Completion flag not set."));
        }
    }

    // ── Step 4: Clean up TypeB widget ────────────────────────────────────────
    if (CurrentTypeBWidget)
    {
        // Unbind delegates before removing the widget to prevent callbacks
        // from firing during removal.
        CurrentTypeBWidget->OnPanelAdvanced.RemoveDynamic(
            this, &UVCinematicManager::HandlePanelAdvanced);
        CurrentTypeBWidget->OnPanelSequenceComplete.RemoveDynamic(
            this, &UVCinematicManager::HandleTypeBComplete);

        CurrentTypeBWidget->RemoveFromParent();
        CurrentTypeBWidget = nullptr;
    }

    // ── Step 5: Broadcast end delegate ───────────────────────────────────────
    // Broadcast before clearing state so listeners can read GetCurrentCinematicID()
    // in their handler if they need it.
    OnCinematicEnded.Broadcast(EndingCinematicID, bWasSkipped);

    // ── Step 6: Clear state ───────────────────────────────────────────────────
    CurrentCinematicData = nullptr;
    bIsPlayingCinematic  = false;
    bCurrentWasSkipped   = false;

    UE_LOG(LogCinematic, Log,
        TEXT("VCinematicManager: Cinematic '%s' ended (skipped: %s)."),
        *EndingCinematicID.ToString(),
        bWasSkipped ? TEXT("true") : TEXT("false"));
}

AVValdruunPlayerController* UVCinematicManager::GetVPlayerController() const
{
    // Traverse: GameInstance → World → first local PlayerController → cast.
    UGameInstance* GI = GetGameInstance();
    if (!GI) return nullptr;

    UWorld* World = GI->GetWorld();
    if (!World) return nullptr;

    return Cast<AVValdruunPlayerController>(World->GetFirstPlayerController());
}

void UVCinematicManager::HandleSkipConfirmed()
{
    // Delegate fires when the player holds Skip for the full hold duration.
    // Delegate to SkipCurrentCinematic() which respects bCanSkip.
    SkipCurrentCinematic();
}

void UVCinematicManager::HandlePanelAdvanced(int32 PanelIndex)
{
    // Panel at PanelIndex just finished displaying  -  record the beat.
    NotifyBeatCompleted(PanelIndex);
}

void UVCinematicManager::HandleTypeBComplete()
{
    // All TypeB panels have finished. End the cinematic naturally.
    EndCinematic(false);
}
