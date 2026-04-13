/**
 * VBlueprintEventLibrary.cpp
 *
 * Static Blueprint-callable event trigger functions.
 * Each function calls into the appropriate C++ subsystem/actor, then
 * broadcasts through UVGameEventDispatcher so Blueprint listeners are notified.
 *
 * Phase 59 — Blueprint Event Hook Library
 */

#include "VBlueprintEventLibrary.h"
#include "VGameEventDispatcher.h"

// Subsystems we call into.
#include "Economy/VCurrencyManager.h"
#include "Quests/VQuestManager.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "World/VNullAnchorManager.h"
#include "World/VNullAnchorData.h"
#include "World/VZoneManager.h"
#include "Audio/VSevenfoldTracker.h"

// Characters we call into.
#include "Characters/VProtagonist.h"

#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// HELPER — get the GameEventDispatcher
// =============================================================================

/**
 * Returns the VGameEventDispatcher subsystem, or nullptr if not available.
 * All trigger functions use this to reach the dispatcher after performing their action.
 * The WorldContextObject is the caller's outer — UE5 passes it automatically from Blueprint.
 */
static UVGameEventDispatcher* GetDispatcher(const UObject* WorldContextObject)
{
    if (!WorldContextObject)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBlueprintEventLibrary — WorldContextObject is null. "
                 "Cannot reach VGameEventDispatcher."));
        return nullptr;
    }

    UWorld* World = WorldContextObject->GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBlueprintEventLibrary — GetWorld() returned null. "
                 "Cannot reach VGameEventDispatcher."));
        return nullptr;
    }

    UGameInstance* GI = World->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBlueprintEventLibrary — GetGameInstance() returned null."));
        return nullptr;
    }

    return GI->GetSubsystem<UVGameEventDispatcher>();
}


// =============================================================================
// GROUP 1 — COMBAT
// =============================================================================

void UVBlueprintEventLibrary::TriggerCombatStarted(const UObject* WorldContextObject,
                                                    FName FirstEnemyName,
                                                    bool bIsBossEncounter)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        // BroadcastCombatStarted also clears traversal state (party stopped moving).
        Disp->BroadcastCombatStarted(FirstEnemyName, bIsBossEncounter);
    }
}

void UVBlueprintEventLibrary::TriggerCombatEnded(const UObject* WorldContextObject,
                                                  bool bVictory,
                                                  int32 GoldEarned,
                                                  int32 XPEarned)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastCombatEnded(bVictory, GoldEarned, XPEarned);
    }
}

void UVBlueprintEventLibrary::TriggerTurnBegan(const UObject* WorldContextObject,
                                                FName CharacterName,
                                                bool bIsPlayerControlled)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastTurnBegan(CharacterName, bIsPlayerControlled);
    }
}

void UVBlueprintEventLibrary::TriggerBurstPhaseStarted(const UObject* WorldContextObject,
                                                        FName CharacterName)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastBurstPhaseStarted(CharacterName);
    }
}

void UVBlueprintEventLibrary::TriggerBurstPhaseEnded(const UObject* WorldContextObject,
                                                      FName CharacterName)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastBurstPhaseEnded(CharacterName);
    }
}

void UVBlueprintEventLibrary::TriggerCharacterDied(const UObject* WorldContextObject,
                                                    FName CharacterName,
                                                    bool bIsPartyMember)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastCharacterDied(CharacterName, bIsPartyMember);
    }
}


// =============================================================================
// GROUP 2 — PROGRESSION
// =============================================================================

void UVBlueprintEventLibrary::TriggerLevelUp(const UObject* WorldContextObject,
                                              FName CharacterName,
                                              int32 NewLevel)
{
    // VExperienceManager handles the actual level-up math. This just notifies listeners.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastLevelUp(CharacterName, NewLevel);
    }
}

void UVBlueprintEventLibrary::TriggerSkillUnlocked(const UObject* WorldContextObject,
                                                    FName CharacterName,
                                                    FName NodeID)
{
    // VSkillTree::TryUnlockNode does the SP deduction. This fires after it succeeds.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastSkillUnlocked(CharacterName, NodeID);
    }
}

void UVBlueprintEventLibrary::TriggerQuestCompleted(const UObject* WorldContextObject,
                                                     FName QuestID)
{
    // VQuestManager::CompleteQuest already fires its own OnQuestCompleted delegate,
    // which the dispatcher re-broadcasts automatically. This function is provided
    // for Blueprint scripts that complete quests outside the normal quest flow.
    // Call VQuestManager::CompleteQuest BEFORE calling this so rewards are applied first.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        // Verify the quest is actually completed before broadcasting (sanity check).
        UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
        if (UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr)
        {
            if (!QM->IsQuestComplete(QuestID))
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("TriggerQuestCompleted — QuestID '%s' is not marked complete "
                         "in VQuestManager. Call VQuestManager::CompleteQuest first."),
                    *QuestID.ToString());
                // Still broadcast so Blueprint listeners aren't silently skipped.
            }
        }
        // Quest completion is already re-broadcast by the dispatcher's subsystem binding —
        // this is a no-op for the common path. Only reaches here for out-of-band completions.
        Disp->OnQuestCompleted.Broadcast(QuestID);
    }
}

void UVBlueprintEventLibrary::TriggerCompanionRecruited(const UObject* WorldContextObject,
                                                         FName CompanionID)
{
    if (!WorldContextObject) { return; }

    // Call the actual recruitment system. VCompanionManager will fire its own
    // OnCompanionRecruited delegate, which the dispatcher handles automatically.
    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVCompanionManager* CM = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr)
    {
        CM->RecruitCompanion(CompanionID);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerCompanionRecruited — VCompanionManager not found. "
                 "CompanionID '%s' was NOT recruited."), *CompanionID.ToString());
    }
}

void UVBlueprintEventLibrary::TriggerApprovalChanged(const UObject* WorldContextObject,
                                                      FName CompanionID,
                                                      int32 Delta)
{
    if (!WorldContextObject) { return; }

    // VApprovalSystem::ModifyApproval does the clamping and fires OnApprovalTierChanged
    // if the tier changes. The dispatcher re-broadcasts that as OnApprovalChanged.
    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVApprovalSystem* AS = GI ? GI->GetSubsystem<UVApprovalSystem>() : nullptr)
    {
        AS->ModifyApproval(CompanionID, Delta);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerApprovalChanged — VApprovalSystem not found. "
                 "Approval delta for '%s' was NOT applied."), *CompanionID.ToString());
    }
}

void UVBlueprintEventLibrary::TriggerShadowResolved(const UObject* WorldContextObject,
                                                     FName ChosenCharacterName)
{
    if (!WorldContextObject) { return; }

    // Find the protagonist pawn and call ResolveFromShadow().
    // AVProtagonist::ResolveFromShadow() is no-op if already resolved (bIsShadow == false).
    APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
    if (AVProtagonist* Protagonist = Cast<AVProtagonist>(PlayerPawn))
    {
        Protagonist->ResolveFromShadow();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("TriggerShadowResolved — Player pawn is not an AVProtagonist. "
                 "ResolveFromShadow() was NOT called. Dispatcher will still broadcast."));
    }

    // Always broadcast through the dispatcher even if the pawn cast failed —
    // UI listeners shouldn't be blocked by a missing pawn reference.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastShadowResolved(ChosenCharacterName);
    }
}


// =============================================================================
// GROUP 3 — WORLD
// =============================================================================

void UVBlueprintEventLibrary::TriggerZoneTransitioned(const UObject* WorldContextObject,
                                                       FName NewZoneID)
{
    if (!WorldContextObject) { return; }

    // VZoneManager::TransitionToZone fires OnZoneTransitioned, which the dispatcher
    // re-broadcasts as its own OnZoneTransitioned. No manual dispatcher call needed here.
    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVZoneManager* ZM = GI ? GI->GetSubsystem<UVZoneManager>() : nullptr)
    {
        ZM->TransitionToZone(NewZoneID);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerZoneTransitioned — VZoneManager not found. "
                 "Transition to '%s' was NOT triggered."), *NewZoneID.ToString());
    }
}

void UVBlueprintEventLibrary::TriggerChapterAnnounced(const UObject* WorldContextObject,
                                                       int32 ChapterIndex)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastChapterAnnounced(ChapterIndex);
    }
}

void UVBlueprintEventLibrary::TriggerAnchorDestroyed(const UObject* WorldContextObject,
                                                      FName AnchorID)
{
    if (!WorldContextObject) { return; }

    // VNullAnchorManager::SetAnchorState fires OnAnchorStateChanged, which the dispatcher
    // handles in HandleAnchorStateChanged to re-broadcast as OnAnchorDestroyed.
    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVNullAnchorManager* NAM = GI ? GI->GetSubsystem<UVNullAnchorManager>() : nullptr)
    {
        NAM->SetAnchorState(AnchorID, EVAnchorState::Destroyed);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerAnchorDestroyed — VNullAnchorManager not found. "
                 "Anchor '%s' state was NOT changed."), *AnchorID.ToString());
    }
}

void UVBlueprintEventLibrary::TriggerNullriftLevelChanged(const UObject* WorldContextObject,
                                                           FName ZoneID,
                                                           float NewLevel)
{
    // VLeyLineSubsystem fires its own delegate when levels change normally.
    // This function exists for Blueprint scripts that need to set levels directly.
    // It broadcasts through the dispatcher directly without calling VLeyLineSubsystem.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->OnNullriftLevelChanged.Broadcast(ZoneID, NewLevel);
    }
}

void UVBlueprintEventLibrary::TriggerTraversalStarted(const UObject* WorldContextObject,
                                                       FName ZoneID,
                                                       EVTraversalPathType PathType)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->SetTraversalActive(ZoneID, PathType);
    }
}

void UVBlueprintEventLibrary::TriggerTraversalCompleted(const UObject* WorldContextObject,
                                                         FName ZoneID)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->ClearTraversal(ZoneID);
    }
}


// =============================================================================
// GROUP 4 — ECONOMY
// =============================================================================

void UVBlueprintEventLibrary::TriggerGoldGained(const UObject* WorldContextObject, int32 Amount)
{
    if (!WorldContextObject) { return; }

    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr)
    {
        // VCurrencyManager::AddGold fires OnGoldChanged, which the dispatcher re-broadcasts.
        CM->AddGold(Amount);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerGoldGained — VCurrencyManager not found. "
                 "%d gold was NOT added."), Amount);
    }
}

void UVBlueprintEventLibrary::TriggerUnveiledMarksGained(const UObject* WorldContextObject,
                                                          int32 Amount)
{
    if (!WorldContextObject) { return; }

    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr)
    {
        // VCurrencyManager::AddUnveiledMarks fires OnUnveiledMarksChanged.
        CM->AddUnveiledMarks(Amount);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("TriggerUnveiledMarksGained — VCurrencyManager not found. "
                 "%d Unveiled Marks were NOT added."), Amount);
    }
}

void UVBlueprintEventLibrary::TriggerItemPickedUp(const UObject* WorldContextObject,
                                                   FName ItemID,
                                                   int32 Quantity)
{
    // This function only fires the notification event — it does NOT add the item
    // to inventory. The caller must call VInventoryComponent::AddItem separately.
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastItemPickedUp(ItemID, Quantity);
    }
}


// =============================================================================
// GROUP 5 — MISCELLANEOUS
// =============================================================================

void UVBlueprintEventLibrary::TriggerSevenfoldNote(const UObject* WorldContextObject,
                                                    EVMotifScene MotifScene)
{
    if (!WorldContextObject) { return; }

    // First, notify VSevenfoldTracker so the save flag and note tracking are updated.
    UGameInstance* GI = WorldContextObject->GetWorld()->GetGameInstance();
    if (UVSevenfoldTracker* ST = GI ? GI->GetSubsystem<UVSevenfoldTracker>() : nullptr)
    {
        const TArray<int32>& Notes = ST->GetNotesForScene(MotifScene);
        ST->NotifyMotifAppearance(MotifScene);

        // Broadcast each note index through the dispatcher.
        if (UVGameEventDispatcher* Disp = GI->GetSubsystem<UVGameEventDispatcher>())
        {
            for (int32 NoteIdx : Notes)
            {
                Disp->BroadcastSevenfoldNote(NoteIdx);
            }
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("TriggerSevenfoldNote — VSevenfoldTracker not found. "
                 "Motif scene %d was NOT recorded."), static_cast<int32>(MotifScene));
    }
}

void UVBlueprintEventLibrary::TriggerDayChanged(const UObject* WorldContextObject, int32 NewDayNumber)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        Disp->BroadcastDayChanged(NewDayNumber);
    }
}

void UVBlueprintEventLibrary::TriggerUnderwaterEntered(const UObject* WorldContextObject,
                                                        FName ZoneID)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        // Entering underwater implies traversal is also active.
        Disp->SetTraversalActive(ZoneID, EVTraversalPathType::Underwater);
    }
}

void UVBlueprintEventLibrary::TriggerUnderwaterExited(const UObject* WorldContextObject)
{
    if (UVGameEventDispatcher* Disp = GetDispatcher(WorldContextObject))
    {
        // Only clear the underwater flag — traversal may still be active
        // (the party might still be traversing underwater-adjacent terrain).
        Disp->bIsUnderwater = false;

        UE_LOG(LogTemp, Log,
            TEXT("VBlueprintEventLibrary::TriggerUnderwaterExited — "
                 "bIsUnderwater cleared; bIsTraversing remains %s."),
            Disp->bIsTraversing ? TEXT("true") : TEXT("false"));
    }
}

void UVBlueprintEventLibrary::TriggerCutsceneStarted(const UObject* WorldContextObject,
                                                      FName CutsceneID)
{
    // Cutscene events are purely notification — no subsystem action needed.
    // Blueprint listeners (chapter widget, HUD) bind to the dispatcher.
    UE_LOG(LogTemp, Log,
        TEXT("VBlueprintEventLibrary::TriggerCutsceneStarted — CutsceneID: %s"),
        *CutsceneID.ToString());
    // Note: VGameEventDispatcher does not currently have an OnCutsceneStarted delegate
    // because cutscenes are managed entirely by VCinematicManager. Blueprint that needs
    // this event should bind to VCinematicManager::OnCinematicStarted directly.
}

void UVBlueprintEventLibrary::TriggerCutsceneEnded(const UObject* WorldContextObject,
                                                    FName CutsceneID)
{
    UE_LOG(LogTemp, Log,
        TEXT("VBlueprintEventLibrary::TriggerCutsceneEnded — CutsceneID: %s"),
        *CutsceneID.ToString());
    // See note in TriggerCutsceneStarted — VCinematicManager handles cutscene events.
}


// =============================================================================
// Phase 80 — Guided Traversal System
// =============================================================================

void UVBlueprintEventLibrary::TriggerLiftStart(const UObject* WorldContextObject,
                                               FName LiftActorName, bool bAscending, float Duration)
{
    // Notification only — AVLiftActor drives all movement logic itself.
    // Blueprint listeners (VAmbientAudioManager, VBanterManager) bind to the
    // dispatcher to react (motor SFX, banter suppression during ride).
    UE_LOG(LogTemp, Log,
        TEXT("VBlueprintEventLibrary::TriggerLiftStart — Lift: %s, %s, Duration: %.2f"),
        *LiftActorName.ToString(),
        bAscending ? TEXT("Ascending") : TEXT("Descending"),
        Duration);

    // No dispatcher delegate yet for lift events — Blueprint that needs this
    // should bind directly to AVLiftActor::OnLiftMovementStarted. This function
    // exists as a Blueprint-callable entry point for any future dispatcher expansion.
}

void UVBlueprintEventLibrary::TriggerLiftComplete(const UObject* WorldContextObject,
                                                  FName LiftActorName, bool bAtTop)
{
    // Notification only — arrival state is managed by AVLiftActor::OnArrivalComplete.
    UE_LOG(LogTemp, Log,
        TEXT("VBlueprintEventLibrary::TriggerLiftComplete — Lift: %s, arrived at %s"),
        *LiftActorName.ToString(),
        bAtTop ? TEXT("Top") : TEXT("Bottom"));

    // Same as TriggerLiftStart — Blueprint binds to AVLiftActor::OnLiftArrived
    // directly for the clank SFX and camera settle; this is a convenience wrapper.
}


// =============================================================================
// Phase 82 — Combat Systems Completion
// =============================================================================

void UVBlueprintEventLibrary::TriggerDeathEffect(const UObject* WorldContextObject,
                                                  FName DeadEnemyName,
                                                  EVEnemyDeathType DeathType)
{
    // This is a notification-only wrapper. VEnemyDeathSystem already called
    // OnEnemyDied.Broadcast() with the full AVBaseCharacter* reference — that
    // is the primary binding target for Blueprint VFX spawning logic.
    //
    // TriggerDeathEffect exists as a Blueprint-callable entry point that works
    // without holding a direct actor reference (e.g. from an animation notify
    // fired partway through a death animation, where the actor may be pending
    // destroy). Blueprint callers pass the EnemyName and DeathType explicitly.
    //
    // Blueprint listeners should:
    //   - ArchonDestruction  → trigger full-screen boss cinematic + music
    //   - VeilboundCollapse  → fire void-static particle system
    //   - RiftbornDissolve   → unravel/rift-energy shader effect
    //   - SeraphveilShatter  → crystal fragment burst + light bloom
    //   - RiftbornAbsorb     → enemy pulled back into rift portal VFX
    //   - StandardPhysical   → default hit-flash and collapse animation

    UE_LOG(LogTemp, Log,
        TEXT("VBlueprintEventLibrary::TriggerDeathEffect — Enemy: %s, DeathType: %s"),
        *DeadEnemyName.ToString(),
        *UEnum::GetValueAsString(DeathType));

    // No dispatcher delegate for death effects — VEnemyDeathSystem::OnEnemyDied
    // is the authoritative broadcast. This function serves as a named, typed
    // Blueprint entry point for late-stage death handling (animation notify path).
}
