#include "VChainReactionSystem.h"

// Full headers for types used in this file.
#include "Characters/VBaseCharacter.h"
#include "Combat/VStatusEffectManager.h"


UVChainReactionSystem::UVChainReactionSystem()
{
    // Chain detection is event-driven, not frame-driven.
    // Disabling tick saves CPU  -  we only act when RecordSkillEvent() is called.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// SETUP
// =============================================================================

void UVChainReactionSystem::RegisterPattern(const FVChainPattern& Pattern)
{
    // Validate the pattern has a non-empty ChainID.
    if (Pattern.ChainID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVChainReactionSystem::RegisterPattern  -  Attempted to register a pattern "
                 "with an empty ChainID. Skipping."));
        return;
    }

    // Check for duplicate registration  -  log a warning but allow it.
    // Duplicate patterns cause double-fires, which would double the momentum gain.
    for (const FVChainPattern& Existing : RegisteredPatterns)
    {
        if (Existing.ChainID == Pattern.ChainID)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVChainReactionSystem::RegisterPattern  -  Pattern '%s' is already registered. "
                     "Duplicate registration skipped. Check battle manager setup."),
                *Pattern.ChainID.ToString());
            return;
        }
    }

    RegisteredPatterns.Add(Pattern);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVChainReactionSystem::RegisterPattern  -  Registered chain '%s' "
             "(RequiredStatus: %d, TriggerElement: %d, DifferentAttacker: %s)."),
        *Pattern.ChainID.ToString(),
        static_cast<int32>(Pattern.RequiredStatus),
        static_cast<int32>(Pattern.TriggerElement),
        Pattern.bRequireDifferentAttacker ? TEXT("yes") : TEXT("no"));
}

void UVChainReactionSystem::ClearAllPatterns()
{
    // Reset both the pattern registry and the event history for the next encounter.
    RegisteredPatterns.Empty();
    RecentEvents.Empty();

    UE_LOG(LogTemp, Verbose,
        TEXT("UVChainReactionSystem::ClearAllPatterns  -  All patterns and event history cleared."));
}


// =============================================================================
// PER-SKILL RECORDING
// =============================================================================

void UVChainReactionSystem::RecordSkillEvent(EVElementType    ElementUsed,
                                              EVStatusEffect   StatusApplied,
                                              AVBaseCharacter* Attacker,
                                              AVBaseCharacter* Target)
{
    // Validate inputs  -  null characters would crash the pattern scan.
    if (!Attacker || !Target)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVChainReactionSystem::RecordSkillEvent  -  Called with null Attacker or Target. "
                 "Skipping this event."));
        return;
    }

    // ── Build the event ───────────────────────────────────────────────────
    FVChainEvent NewEvent;
    NewEvent.ElementUsed   = ElementUsed;
    NewEvent.StatusApplied = StatusApplied;
    NewEvent.Attacker      = Attacker;
    NewEvent.Target        = Target;

    // ── Check for a chain BEFORE adding the event ─────────────────────────
    // We scan existing history against the new event.
    // (Adding first and then scanning would require skipping the last entry.)
    FName MatchedChainID = FindMatchingPattern(NewEvent);

    // ── Append to history ─────────────────────────────────────────────────
    // Cap the history to MaxChainHistoryDepth entries.
    // If we've hit the cap, drop the oldest event (index 0) to make room.
    if (RecentEvents.Num() >= MaxChainHistoryDepth)
    {
        RecentEvents.RemoveAt(0);
    }
    RecentEvents.Add(NewEvent);

    // ── Broadcast if a chain was found ────────────────────────────────────
    if (!MatchedChainID.IsNone())
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVChainReactionSystem::RecordSkillEvent  -  Chain '%s' detected! "
                 "Attacker: '%s', Target: '%s'."),
            *MatchedChainID.ToString(),
            *GetNameSafe(Attacker),
            *GetNameSafe(Target));

        // Broadcast to the battle manager. The battle manager is responsible for:
        //   1. Applying the chain's bonus effect (look up ChainID in DataTable).
        //   2. Calling VCombatComponent::NotifyChainReaction() on the attacker
        //      to award ValdruunConstants::MomentumOnChain (10.0) to the team.
        //   3. Displaying the chain banner (Blueprint event).
        OnChainReactionDetected.Broadcast(MatchedChainID, Attacker, Target);
    }
}

void UVChainReactionSystem::ClearEventHistory()
{
    // Called at the start of each new combat round.
    // Prevents prior-round setup hits from triggering chains mid-next-round.
    RecentEvents.Empty();
}


// =============================================================================
// QUERIES
// =============================================================================

int32 UVChainReactionSystem::GetRegisteredPatternCount() const
{
    return RegisteredPatterns.Num();
}

int32 UVChainReactionSystem::GetEventHistoryCount() const
{
    return RecentEvents.Num();
}


// =============================================================================
// PATTERN MATCHING
// =============================================================================

FName UVChainReactionSystem::FindMatchingPattern(const FVChainEvent& NewEvent) const
{
    // Guard: no patterns registered means nothing can match.
    if (RegisteredPatterns.Num() == 0 || RecentEvents.Num() == 0)
    {
        return NAME_None;
    }

    // For each registered pattern, check if the new event completes a chain.
    for (const FVChainPattern& Pattern : RegisteredPatterns)
    {
        // ── Condition 1: Element must match ──────────────────────────────
        // If the pattern has a specific trigger element, the new hit must use it.
        // EVElementType::None on the pattern means any element can trigger.
        bool bElementMatches = (Pattern.TriggerElement == EVElementType::None)
                             || (NewEvent.ElementUsed == Pattern.TriggerElement);

        if (!bElementMatches)
        {
            continue;
        }

        // ── Condition 2: Target must have the required status ─────────────
        // Check the target's StatusEffectManager for the required status.
        AVBaseCharacter* Target = NewEvent.Target.Get();
        if (!Target || !Target->StatusEffectManager)
        {
            continue;
        }

        if (!Target->StatusEffectManager->HasEffect(Pattern.RequiredStatus))
        {
            continue;
        }

        // ── Condition 3: Scan history for the setup hit ───────────────────
        // If bRequireDifferentAttacker, find a prior event where a DIFFERENT
        // character applied Pattern.RequiredStatus to this same Target.
        // If NOT required, any prior status on the target is sufficient  - 
        // the status check in Condition 2 already confirmed it exists.
        if (!Pattern.bRequireDifferentAttacker)
        {
            // Status is present and element matched  -  chain fires regardless of who applied it.
            return Pattern.ChainID;
        }

        // Look backward through history to find who applied the required status.
        bool bFoundDifferentAttacker = false;
        for (int32 EventIndex = RecentEvents.Num() - 1; EventIndex >= 0; --EventIndex)
        {
            const FVChainEvent& PriorEvent = RecentEvents[EventIndex];

            // Only care about events targeting the same character.
            if (PriorEvent.Target.Get() != Target)
            {
                continue;
            }

            // This prior event must have applied the status that's still active.
            if (PriorEvent.StatusApplied != Pattern.RequiredStatus)
            {
                continue;
            }

            // The setup attacker must be different from the current attacker.
            // Cast<> to compare pointers  -  no name comparison needed.
            if (PriorEvent.Attacker.Get() != NewEvent.Attacker.Get())
            {
                bFoundDifferentAttacker = true;
                break;
            }
        }

        if (bFoundDifferentAttacker)
        {
            // All conditions met  -  this pattern matches.
            return Pattern.ChainID;
        }
    }

    // No pattern matched.
    return NAME_None;
}
