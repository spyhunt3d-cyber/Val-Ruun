#include "VChainReactionTracker.h"

// Full headers for types used in this file.
#include "Characters/VBaseCharacter.h"
#include "Combat/VMomentumGauge.h"
#include "Achievements/VAchievementManager.h"
#include "Achievements/VAchievementData.h"  // VAchievementIDs namespace
#include "Engine/GameInstance.h"
#include "VGameConstants.h"

DEFINE_LOG_CATEGORY_STATIC(LogChainTracker, Log, All);


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVChainReactionTracker::UVChainReactionTracker()
{
    // Chain detection is entirely event-driven  -  no need to tick every frame.
    // RecordCharacterAction() is the only entry point that can trigger a chain.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// SETUP
// =============================================================================

void UVChainReactionTracker::RegisterChainData(UVChainReactionData* ChainData)
{
    // Validate: null asset.
    if (!ChainData)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::RegisterChainData  -  Called with null ChainData. Skipping."));
        return;
    }

    // Validate: chain must have a non-empty ID so it can be tracked.
    if (ChainData->ChainID.IsNone())
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::RegisterChainData  -  ChainData asset '%s' has no ChainID set. "
                 "Set ChainID in the DataAsset editor. Skipping."),
            *GetNameSafe(ChainData));
        return;
    }

    // Validate: TriggerElements must have exactly 2 entries.
    // A chain defined with 0 or 1 elements can never fire  -  catch this early.
    if (ChainData->TriggerElements.Num() < 2)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::RegisterChainData  -  Chain '%s' has fewer than 2 TriggerElements "
                 "(%d found). Chains require exactly 2: setup element and trigger element. Skipping."),
            *ChainData->ChainID.ToString(),
            ChainData->TriggerElements.Num());
        return;
    }

    // Guard: no duplicate ChainIDs  -  double registration would fire the chain twice per action.
    for (const TObjectPtr<UVChainReactionData>& Existing : RegisteredChains)
    {
        if (Existing && Existing->ChainID == ChainData->ChainID)
        {
            UE_LOG(LogChainTracker, Warning,
                TEXT("UVChainReactionTracker::RegisterChainData  -  Chain '%s' already registered. "
                     "Duplicate skipped. Check battle manager setup."),
                *ChainData->ChainID.ToString());
            return;
        }
    }

    RegisteredChains.Add(ChainData);

    UE_LOG(LogChainTracker, Verbose,
        TEXT("UVChainReactionTracker::RegisterChainData  -  Registered chain '%s' "
             "(Elements: %d→%d, bIsWeaveReaction: %s, bIsCrossParty: %s)."),
        *ChainData->ChainID.ToString(),
        static_cast<int32>(ChainData->TriggerElements[0]),
        static_cast<int32>(ChainData->TriggerElements[1]),
        ChainData->bIsWeaveReaction ? TEXT("yes") : TEXT("no"),
        ChainData->bIsCrossParty ? TEXT("yes") : TEXT("no"));
}

void UVChainReactionTracker::ResetForNewBattle()
{
    // Clear all chain registrations, character history, and per-battle tracking state.
    // The battle manager must call RegisterChainData() again before the next battle's first turn.
    RegisteredChains.Empty();
    LastActionPerCharacter.Empty();
    FiredWeaveReactionIDs.Empty();
    bTrueWeaveAchievementFired = false;
    CachedMomentumGauge = nullptr;

    UE_LOG(LogChainTracker, Verbose,
        TEXT("UVChainReactionTracker::ResetForNewBattle  -  All state cleared for new battle."));
}

void UVChainReactionTracker::SetMomentumGauge(UVMomentumGauge* Gauge)
{
    // Store a weak reference to the battle manager's shared VMomentumGauge.
    // This is called at the same time as VCombatComponent::SetMomentumGauge.
    if (!Gauge)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::SetMomentumGauge  -  Called with null Gauge. "
                 "Chain reactions will not award momentum."));
    }
    CachedMomentumGauge = Gauge;
}


// =============================================================================
// PER-SKILL RECORDING
// =============================================================================

void UVChainReactionTracker::RecordCharacterAction(AVBaseCharacter* Character,
                                                    FName            SkillID,
                                                    EVElementType    ElementUsed,
                                                    AVBaseCharacter* Target)
{
    // Validate inputs: null characters would crash the pattern scan.
    if (!Character)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::RecordCharacterAction  -  Called with null Character. "
                 "Skipping."));
        return;
    }

    if (!Target)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::RecordCharacterAction  -  Called with null Target for "
                 "character '%s'. Skipping."),
            *Character->GetName());
        return;
    }

    // Clean up any stale (garbage-collected) character records before scanning.
    PruneDeadCharacters();

    // ── Check for a matching chain BEFORE updating this character's record ──────
    // We scan the existing history against the incoming action.
    // Updating first would mean this character's new action could match against itself.
    UVChainReactionData* MatchedChain = FindMatchingChain(Character, SkillID, ElementUsed);

    // ── Update this character's last action record ──────────────────────────────
    // Always update regardless of whether a chain fired  -  the next action may be a setup hit.
    FVLastCharacterAction& ActionRecord = FindOrAddActionRecord(Character);
    ActionRecord.LastElement = ElementUsed;
    ActionRecord.LastSkillID = SkillID;

    // ── Fire the chain if a match was found ─────────────────────────────────────
    if (MatchedChain)
    {
        UE_LOG(LogChainTracker, Log,
            TEXT("UVChainReactionTracker::RecordCharacterAction  -  Chain '%s' triggered! "
                 "Attacker: '%s', Target: '%s'. Elements: %d → %d."),
            *MatchedChain->ChainID.ToString(),
            *Character->GetName(),
            *Target->GetName(),
            static_cast<int32>(MatchedChain->TriggerElements[0]),
            static_cast<int32>(MatchedChain->TriggerElements[1]));

        ExecuteChain(MatchedChain, Character, Target);
    }
}


// =============================================================================
// QUERIES
// =============================================================================

int32 UVChainReactionTracker::GetRegisteredChainCount() const
{
    return RegisteredChains.Num();
}

TArray<FName> UVChainReactionTracker::GetWeaveReactionsThisBattle() const
{
    // Convert the TSet to an array for Blueprint consumption.
    return FiredWeaveReactionIDs.Array();
}

bool UVChainReactionTracker::AreAllWeaveReactionsFired() const
{
    // Compare against the constant total. FiredWeaveReactionIDs only grows
    // (chains are never un-fired), so >= is equivalent to ==.
    return FiredWeaveReactionIDs.Num() >= ValdruunConstants::WeaveReactionCount;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVChainReactionData* UVChainReactionTracker::FindMatchingChain(AVBaseCharacter* Character,
                                                                FName            SkillID,
                                                                EVElementType    ElementUsed) const
{
    // No chains registered means nothing can ever match.
    if (RegisteredChains.Num() == 0)
    {
        return nullptr;
    }

    // No other characters have acted yet  -  nobody can have a "last element" to set up with.
    // We still check even if LastActionPerCharacter has only this character's entry
    // (or no entry at all yet) because FindMatchingChain is called before the record is updated.
    // The actual check below will simply find no other character whose element matches.

    for (const TObjectPtr<UVChainReactionData>& Chain : RegisteredChains)
    {
        // Skip null or invalid assets (defensive check, should not occur after RegisterChainData validation).
        if (!Chain || Chain->ChainID.IsNone() || Chain->TriggerElements.Num() < 2)
        {
            continue;
        }

        // ── Condition 1: Current element must match TriggerElements[1] ──────────
        // TriggerElements[1] is the "trigger" element  -  the one the CURRENT action must use.
        if (ElementUsed != Chain->TriggerElements[1])
        {
            continue;
        }

        // ── Condition 2 (skill-based): Skill ID must match TriggerSkills[1] ─────
        // Only checked if TriggerSkills is non-empty.
        if (Chain->TriggerSkills.Num() >= 2 && SkillID != Chain->TriggerSkills[1])
        {
            continue;
        }

        // ── Condition 3: Find a DIFFERENT character who last used TriggerElements[0] ──
        // Scan all recorded last actions for a character other than the current one
        // whose LastElement matches the "setup" element.
        const EVElementType SetupElement = Chain->TriggerElements[0];
        bool bFoundSetupCharacter = false;

        for (const FVLastCharacterAction& PriorAction : LastActionPerCharacter)
        {
            // Must be a different, still-alive character.
            AVBaseCharacter* PriorCharacter = PriorAction.Character.Get();
            if (!PriorCharacter || PriorCharacter == Character)
            {
                continue;
            }

            // Their last element must be the setup element.
            if (PriorAction.LastElement != SetupElement)
            {
                continue;
            }

            // ── Condition 3b (skill-based): Setup character's last skill must match TriggerSkills[0] ──
            if (Chain->TriggerSkills.Num() >= 2 && PriorAction.LastSkillID != Chain->TriggerSkills[0])
            {
                continue;
            }

            // If bIsCrossParty is false, any source (even same character) is OK  - 
            // but we've already confirmed it's a different character by the Character != check above.
            bFoundSetupCharacter = true;
            break;
        }

        if (!bFoundSetupCharacter)
        {
            continue;
        }

        // All conditions satisfied  -  this chain matches.
        // Return the first match (one chain per action; designers must not create ambiguous overlapping chains).
        return Chain.Get();
    }

    // No chain matched.
    return nullptr;
}

void UVChainReactionTracker::ExecuteChain(UVChainReactionData* ChainData,
                                           AVBaseCharacter*     Attacker,
                                           AVBaseCharacter*     Target)
{
    // ── Step 1: Broadcast the delegate ──────────────────────────────────────────
    // The Battle Manager Blueprint handles:
    //   - Creating and showing VChainReactionWidget.
    //   - Applying bonus damage (BonusDamageMultiplier) and AppliedStatusEffect.
    OnChainReactionFired.Broadcast(ChainData, Attacker, Target);

    // ── Step 2: Award momentum ───────────────────────────────────────────────────
    // This component handles momentum so the battle manager doesn't double-count.
    // VCombatComponent::NotifyChainReaction() awards MomentumOnChain (10.0),
    // but for DataAsset-driven chains we use the asset's custom MomentumBonus value.
    if (CachedMomentumGauge.IsValid())
    {
        CachedMomentumGauge->AddMomentum(ChainData->MomentumBonus);

        UE_LOG(LogChainTracker, Verbose,
            TEXT("UVChainReactionTracker::ExecuteChain  -  Added %.1f momentum for chain '%s'."),
            ChainData->MomentumBonus,
            *ChainData->ChainID.ToString());
    }
    else
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::ExecuteChain  -  No MomentumGauge set. "
                 "Chain '%s' fired but no momentum awarded. Call SetMomentumGauge() at battle start."),
            *ChainData->ChainID.ToString());
    }

    // ── Step 3: Track Weave Reactions for the achievement ────────────────────────
    if (ChainData->bIsWeaveReaction)
    {
        // Add returns false if the element already exists  -  that's fine, we just don't re-count.
        FiredWeaveReactionIDs.Add(ChainData->ChainID);

        UE_LOG(LogChainTracker, Log,
            TEXT("UVChainReactionTracker::ExecuteChain  -  Weave Reaction '%s' fired. "
                 "%d/%d Weave Reactions completed this battle."),
            *ChainData->ChainID.ToString(),
            FiredWeaveReactionIDs.Num(),
            ValdruunConstants::WeaveReactionCount);

        // ── Step 4: Achievement notification  -  "The True Weave" ─────────────────
        // Fire once when all 4 distinct Weave Reactions have been triggered in one battle.
        // bTrueWeaveAchievementFired prevents duplicate notifications if a 5th fire somehow happens.
        if (AreAllWeaveReactionsFired() && !bTrueWeaveAchievementFired)
        {
            bTrueWeaveAchievementFired = true;

            UVAchievementManager* AchMgr = GetAchievementManager();
            if (AchMgr)
            {
                // The achievement's UnlockCondition on DA_Ach_TheTrueWeave is "Notify_TheTrueWeave".
                // VAchievementManager::NotifyCombatConditionMet() matches this string to the asset.
                AchMgr->NotifyCombatConditionMet(FName("Notify_TheTrueWeave"));

                UE_LOG(LogChainTracker, Log,
                    TEXT("UVChainReactionTracker::ExecuteChain  -  All 4 Weave Reactions completed! "
                         "Notified VAchievementManager for 'The True Weave'."));
            }
            else
            {
                UE_LOG(LogChainTracker, Warning,
                    TEXT("UVChainReactionTracker::ExecuteChain  -  All 4 Weave Reactions completed but "
                         "VAchievementManager subsystem not found. Achievement not notified."));
            }
        }
    }
}

FVLastCharacterAction& UVChainReactionTracker::FindOrAddActionRecord(AVBaseCharacter* Character)
{
    // Search for an existing record for this character.
    for (FVLastCharacterAction& Record : LastActionPerCharacter)
    {
        if (Record.Character.Get() == Character)
        {
            return Record;
        }
    }

    // No existing record  -  create a new one for this character.
    FVLastCharacterAction& NewRecord = LastActionPerCharacter.AddDefaulted_GetRef();
    NewRecord.Character = Character;
    return NewRecord;
}

void UVChainReactionTracker::PruneDeadCharacters()
{
    // Remove records whose Character pointer has been garbage collected.
    // This keeps LastActionPerCharacter clean throughout a long battle without
    // needing explicit removal when a character dies.
    for (int32 i = LastActionPerCharacter.Num() - 1; i >= 0; --i)
    {
        if (!LastActionPerCharacter[i].Character.IsValid())
        {
            LastActionPerCharacter.RemoveAt(i);
        }
    }
}

UVAchievementManager* UVChainReactionTracker::GetAchievementManager() const
{
    // Retrieve VAAchievementManager through the game instance subsystem.
    // Returns null (with a warning) if the game instance or subsystem is absent.
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return nullptr;
    }

    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::GetAchievementManager  -  No GameInstance found."));
        return nullptr;
    }

    UVAchievementManager* AchMgr = GI->GetSubsystem<UVAchievementManager>();
    if (!AchMgr)
    {
        UE_LOG(LogChainTracker, Warning,
            TEXT("UVChainReactionTracker::GetAchievementManager  -  VAchievementManager subsystem "
                 "not found. Check that BP_VAchievementManager is assigned in Project Settings."));
    }

    return AchMgr;
}
