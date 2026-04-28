#include "VDialogueWidget.h"

// Our dialogue manager
#include "VDialogueManager.h"

// VProtagonist is checked for bIsShadow
#include "Characters/VProtagonist.h"

// UE5 audio
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

// Game instance (reads settings for auto-advance)
#include "UI/VValdruunGameInstance.h"

// Speed manager (Phase 33 Patch B  -  dialogue speed multiplier)
#include "Core/VGameSpeedManager.h"

// Logging
#include "Logging/LogMacros.h"

// VGameConstants holds the crossfade duration
#include "VGameConstants.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogueWidget, Log, All);

// Expression name constant  -  every speaker must have this fallback.
static const FName ExpressionNeutral = FName("neutral");

// The text shown instead of choice text before character creation (GDD § 2.2).
static const FText ShadowChoiceText = NSLOCTEXT("VDialogue", "ShadowChoice", "[Action]");


// ─────────────────────────────────────────────────────────────────────────────
// WIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Retrieve VDialogueManager from the game instance.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogDialogueWidget, Error, TEXT("VDialogueWidget: No GameInstance found on NativeConstruct."));
        return;
    }

    UVDialogueManager* DM = GI->GetSubsystem<UVDialogueManager>();
    if (!DM)
    {
        UE_LOG(LogDialogueWidget, Error, TEXT("VDialogueWidget: VDialogueManager subsystem not found."));
        return;
    }

    DialogueManagerRef = DM;

    // Bind to dialogue events so we know when to update.
    DM->OnDialogueStarted.AddDynamic(this, &UVDialogueWidget::HandleOnDialogueStarted);
    DM->OnNodeDisplayed.AddDynamic(this, &UVDialogueWidget::HandleOnNodeDisplayed);
    DM->OnDialogueEnded.AddDynamic(this, &UVDialogueWidget::HandleOnDialogueEnded);

    // Create the audio component that will play voice-over audio.
    // AttachToComponent is not needed  -  it's a non-spatial 2D audio component.
    VoiceAudioComponent = UGameplayStatics::CreateSound2D(this, nullptr);
    if (VoiceAudioComponent)
    {
        // Bind to the audio finished event so we know when to allow auto-advance.
        VoiceAudioComponent->OnAudioFinishedNative.AddUObject(this, &UVDialogueWidget::HandleVoiceAudioFinished);
    }
    else
    {
        UE_LOG(LogDialogueWidget, Warning,
            TEXT("VDialogueWidget: Failed to create VoiceAudioComponent. Voice-over will not play."));
    }

    // Read auto-advance and crossfade settings from the game instance.
    UVValdruunGameInstance* VGI = Cast<UVValdruunGameInstance>(GI);
    if (VGI)
    {
        // Auto-advance state is stored in settings. Read it now; listen to OnSettingsChanged for updates.
        const FVSettingsSaveData& Settings = VGI->GetCurrentSettings();
        bAutoAdvanceEnabled = Settings.bDialogueAutoAdvance;
        AutoAdvanceSeconds  = Settings.DialogueAutoAdvanceSeconds;
    }
    else
    {
        // If game instance isn't cast-able yet (e.g. in editor preview), use safe defaults.
        bAutoAdvanceEnabled = false;
        AutoAdvanceSeconds  = ValdruunConstants::DialogueAutoAdvanceSeconds;
    }

    // Read the crossfade duration from constants  -  never hardcoded.
    PortraitCrossfadeSeconds = ValdruunConstants::DialoguePortraitCrossfadeSeconds;

    UE_LOG(LogDialogueWidget, Log, TEXT("VDialogueWidget constructed. AutoAdvance=%s (%.1fs)."),
        bAutoAdvanceEnabled ? TEXT("On") : TEXT("Off"), AutoAdvanceSeconds);
}

void UVDialogueWidget::NativeDestruct()
{
    // Unbind from dialogue manager to prevent callbacks on a destroyed widget.
    if (DialogueManagerRef.IsValid())
    {
        UVDialogueManager* DM = DialogueManagerRef.Get();
        DM->OnDialogueStarted.RemoveDynamic(this, &UVDialogueWidget::HandleOnDialogueStarted);
        DM->OnNodeDisplayed.RemoveDynamic(this, &UVDialogueWidget::HandleOnNodeDisplayed);
        DM->OnDialogueEnded.RemoveDynamic(this, &UVDialogueWidget::HandleOnDialogueEnded);
    }

    // Stop any playing voice audio cleanly.
    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
    }

    Super::NativeDestruct();
}

void UVDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Only tick the auto-advance countdown when:
    //   - Auto-advance is enabled.
    //   - A countdown is active.
    //   - Voice audio is NOT currently playing (we wait for it to finish or be skipped).
    if (!bAutoAdvanceEnabled || !bAutoAdvanceCountingDown || bVoiceAudioPlaying)
    {
        return;
    }

    // Phase 33 Patch B  -  read the current dialogue speed multiplier.
    // 0.0 = Instant (fire immediately), >1.0 = faster countdown.
    const float SpeedMultiplier = GetDialogueSpeedMultiplier();

    // Instant mode: advance on the very first tick after the node is displayed,
    // as long as voice audio is not blocking (checked above).
    if (FMath::IsNearlyZero(SpeedMultiplier))
    {
        bAutoAdvanceCountingDown = false;
        if (DialogueManagerRef.IsValid())
        {
            DialogueManagerRef->AdvanceLinear();
        }
        return;
    }

    // Scale the countdown rate by the speed multiplier.
    // At 1×: normal rate. At 2×: timer drains twice as fast.
    AutoAdvanceTimer -= InDeltaTime * SpeedMultiplier;

    if (AutoAdvanceTimer <= 0.0f)
    {
        // Timer expired  -  advance the linear node.
        bAutoAdvanceCountingDown = false;

        if (DialogueManagerRef.IsValid())
        {
            DialogueManagerRef->AdvanceLinear();
        }
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// PLAYER-CALLABLE ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueWidget::TrySkipVoiceLine()
{
    // Stop audio if it is playing. The OnAudioFinishedNative callback will NOT fire
    // when we call Stop() directly  -  we clear bVoiceAudioPlaying manually here.
    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
        bVoiceAudioPlaying = false;

        // Now that voice is stopped, allow the auto-advance countdown to tick.
        // (It was paused while voice was playing.)
        // If auto-advance is on, the countdown was already started  -  it just wasn't ticking.
    }
    // No-op if voice is already finished or was never played.
}

void UVDialogueWidget::HandleConfirmPressed()
{
    // On confirm, try to advance a linear node.
    // If the current node has choices, the player must press a choice button instead.
    if (DialogueManagerRef.IsValid())
    {
        DialogueManagerRef->AdvanceLinear();
    }
}

void UVDialogueWidget::HandleChoiceSelected(int32 FilteredChoiceIndex)
{
    // Stop the countdown timer  -  choice was made.
    bAutoAdvanceCountingDown = false;

    // Delegate to the manager, which will apply effects and advance the tree.
    if (DialogueManagerRef.IsValid())
    {
        DialogueManagerRef->SelectChoice(FilteredChoiceIndex);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// DISPLAY QUERIES
// ─────────────────────────────────────────────────────────────────────────────

FText UVDialogueWidget::GetDisplayChoiceText(int32 FilteredChoiceIndex) const
{
    // Validate index.
    if (!CachedFilteredChoices.IsValidIndex(FilteredChoiceIndex))
    {
        return FText::GetEmpty();
    }

    // Shadow protagonist rule: before character creation, all choice text is "[Action]".
    if (DialogueManagerRef.IsValid() && DialogueManagerRef->IsProtagonistShadow())
    {
        return ShadowChoiceText;
    }

    return CachedFilteredChoices[FilteredChoiceIndex].ChoiceText;
}

int32 UVDialogueWidget::GetFilteredChoiceCount() const
{
    return CachedFilteredChoices.Num();
}

EVDialogueTone UVDialogueWidget::GetChoiceTone(int32 FilteredChoiceIndex) const
{
    if (!CachedFilteredChoices.IsValidIndex(FilteredChoiceIndex))
    {
        return EVDialogueTone::Straightforward;
    }
    return CachedFilteredChoices[FilteredChoiceIndex].Tone;
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueWidget::HandleOnDialogueStarted(FName DialogueID)
{
    // Fire the BIE so Blueprint can animate the panel in and set input mode
    // before the very first node appears.
    OnDialogueOpened(DialogueID);

    UE_LOG(LogDialogueWidget, Log,
        TEXT("VDialogueWidget: Dialogue '%s' opened."), *DialogueID.ToString());
}

void UVDialogueWidget::HandleOnNodeDisplayed(FName NodeID)
{
    // VDialogueManager has already applied on-display effects.
    // Our job here is purely visual: update text, portrait, choices, timers.

    if (!DialogueManagerRef.IsValid())
    {
        UE_LOG(LogDialogueWidget, Error,
            TEXT("VDialogueWidget::HandleOnNodeDisplayed: DialogueManagerRef is no longer valid."));
        return;
    }

    UVDialogueManager* DM = DialogueManagerRef.Get();

    // Get the current node to read its content.
    const FVDialogueNode* Node = DM->GetCurrentNode();
    if (!Node)
    {
        UE_LOG(LogDialogueWidget, Error,
            TEXT("VDialogueWidget: GetCurrentNode() returned null for NodeID '%s'."),
            *NodeID.ToString());
        return;
    }

    // Cache the filtered choices for this node (used by GetDisplayChoiceText, etc.).
    CachedFilteredChoices = DM->GetFilteredChoices();

    // Determine speaker display name.
    // Shadow protagonist: suppress the name entirely.
    FText SpeakerNameDisplay = FText::GetEmpty();

    UVSpeakerDisplayData* SpeakerData = DM->GetSpeakerData(Node->SpeakerID);
    if (SpeakerData)
    {
        const bool bIsShadowProtagonist = SpeakerData->bIsProtagonist && DM->IsProtagonistShadow();
        if (!bIsShadowProtagonist)
        {
            SpeakerNameDisplay = SpeakerData->DisplayName;
        }
    }

    const bool bHasChoices = CachedFilteredChoices.Num() > 0;

    // Fire the Blueprint event to update text and speaker label.
    OnNodeDisplayed(Node->DialogueText, SpeakerNameDisplay, bHasChoices);

    // Fire the portrait refresh event.
    const bool bShowShadow = SpeakerData && SpeakerData->bIsProtagonist && DM->IsProtagonistShadow();
    RefreshPortrait(SpeakerData, Node->Expression, bShowShadow);

    // Rebuild choice buttons if this is a choice node.
    if (bHasChoices)
    {
        RebuildChoiceButtons();
    }

    // Play voice audio if the node has a voice asset.
    PlayVoiceAudio(*Node);

    // Reset and start the auto-advance countdown (choice nodes never auto-advance).
    bAutoAdvanceCountingDown = false;

    if (bAutoAdvanceEnabled && !bHasChoices)
    {
        AutoAdvanceTimer = AutoAdvanceSeconds;
        bAutoAdvanceCountingDown = true;

        // Show the countdown bar in Blueprint.
        SetAutoAdvanceBarVisible(true, AutoAdvanceSeconds);
    }
    else
    {
        SetAutoAdvanceBarVisible(false, AutoAdvanceSeconds);
    }
}

void UVDialogueWidget::HandleOnDialogueEnded(FName DialogueID)
{
    // Stop voice audio if it is still playing.
    if (VoiceAudioComponent && VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
    }

    // Clear state.
    bVoiceAudioPlaying = false;
    bAutoAdvanceCountingDown = false;
    CachedFilteredChoices.Empty();

    // Hide the countdown bar.
    SetAutoAdvanceBarVisible(false, AutoAdvanceSeconds);

    // Tell Blueprint to hide/animate out the dialogue panel.
    OnDialogueEnded();

    UE_LOG(LogDialogueWidget, Log,
        TEXT("VDialogueWidget: Dialogue '%s' ended. Widget hiding."),
        *DialogueID.ToString());
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueWidget::PlayVoiceAudio(const FVDialogueNode& Node)
{
    // No voice asset on this node  -  mark as not playing and return.
    if (!Node.VoiceAsset)
    {
        bVoiceAudioPlaying = false;
        return;
    }

    if (!VoiceAudioComponent)
    {
        UE_LOG(LogDialogueWidget, Warning,
            TEXT("VDialogueWidget: VoiceAudioComponent is null. Cannot play voice for node '%s'."),
            *Node.NodeID.ToString());
        bVoiceAudioPlaying = false;
        return;
    }

    // Stop previous audio cleanly before starting the next line.
    if (VoiceAudioComponent->IsPlaying())
    {
        VoiceAudioComponent->Stop();
    }

    // Assign and play the new voice asset.
    VoiceAudioComponent->SetSound(Node.VoiceAsset);
    VoiceAudioComponent->Play();
    bVoiceAudioPlaying = true;

    // The auto-advance countdown is paused while bVoiceAudioPlaying is true.
    // HandleVoiceAudioFinished() will clear it when audio completes naturally.
    // TrySkipVoiceLine() clears it early if the player skips.
}

void UVDialogueWidget::HandleVoiceAudioFinished(UAudioComponent* AudioComp)
{
    // Audio finished naturally  -  allow auto-advance to tick again.
    bVoiceAudioPlaying = false;

    UE_LOG(LogDialogueWidget, Verbose,
        TEXT("VDialogueWidget: Voice audio finished naturally."));
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS (Phase 33 Patch B)
// ─────────────────────────────────────────────────────────────────────────────

float UVDialogueWidget::GetDialogueSpeedMultiplier() const
{
    // Read the live effective multiplier from VGameSpeedManager.
    // "Effective" means the multiplier already accounts for locked moments  - 
    // during Burst Phase or True Ending, it returns 1.0 regardless of the setting.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return 1.0f;   // Fail-open to normal speed.
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        return 1.0f;   // Subsystem absent  -  normal speed.
    }

    return SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Dialogue);
}
