// VBanterData.h
// Data asset defining a single companion banter line.
//
// One DataAsset = one spoken line. Designers create as many as needed per
// companion per trigger event. VBanterManager loads all registered assets into
// a TMap<EVBanterTrigger, TArray<UVBanterData*>> at startup.
//
// Phase 74 — Combat Banter & World Reactivity

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // EVBanterTrigger
#include "Companions/VCompanionData.h"  // EVApprovalTier
#include "VBanterData.generated.h"

/**
 * UVBanterData — one companion banter line entry.
 *
 * Create one asset per line: DA_Banter_<CompanionID>_<Trigger>_<N>
 * e.g. DA_Banter_Keth_EnemyKilled_01, DA_Banter_Seriva_ZoneEntered_01
 *
 * Fields:
 *   SpeakerID        — must match a VCompanionIDs namespace name (e.g. "Keth")
 *   TriggerEvent     — which gameplay event can fire this line
 *   BanterText       — the localised subtitle / caption text shown in the widget
 *   VoiceLineID      — passed to Blueprint → VAudioManager for audio playback
 *   MinApprovalTier  — companion must be at this tier or higher to say this line
 *   ContextFilter    — optional FName that must match the event's context ID;
 *                      NAME_None means the line fires regardless of context
 *                      (e.g. a specific ZoneID, AnchorID, or "Chapter_8")
 *   RequiredQuestFlag — optional quest flag FName; line suppressed unless the flag
 *                      is set (VQuestManager::GetFlag(FName) != 0); NAME_None = no gate
 *   LineCooldownSeconds — override the default BanterLineCooldownSeconds for this
 *                         specific line; 0.0 means use the global default
 */
UCLASS(BlueprintType)
class VGAME_API UVBanterData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // ── Who speaks ────────────────────────────────────────────────────────────

    /**
     * Companion identifier — must match a VCompanionIDs key (e.g. "Keth").
     * VBanterManager uses this to check active party membership and per-companion
     * cooldown tracking.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Identity")
    FName SpeakerID = NAME_None;

    // ── When it fires ─────────────────────────────────────────────────────────

    /**
     * The gameplay event that can trigger this line.
     * Only lines matching the incoming trigger event are considered.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Trigger")
    EVBanterTrigger TriggerEvent = EVBanterTrigger::None;

    /**
     * Optional context narrowing. NAME_None = fires on any context for this trigger.
     *
     * Examples by trigger:
     *   ZoneEntered      → a specific zone ID like "Zone_Ashenveil"
     *   AnchorDestroyed  → a specific anchor ID like "Anchor_Grimvast"
     *   ChapterAnnounced → "Chapter_8" (Finale)
     *   EnemyKilled      → NAME_None (no useful context to narrow on)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Trigger")
    FName ContextFilter = NAME_None;

    // ── Eligibility gates ─────────────────────────────────────────────────────

    /**
     * Minimum approval tier required for this line to be eligible.
     * e.g. EVApprovalTier::Trusted allows only Trusted and Bond tier companions.
     * Defaults to Guarded (0) so basic lines are available from the start.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Eligibility")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional quest flag gate. NAME_None = no flag required.
     * If set, VBanterManager calls VQuestManager::GetFlag(RequiredQuestFlag)
     * and suppresses this line unless the flag is non-zero.
     * Useful for post-quest banter that references story events.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Eligibility")
    FName RequiredQuestFlag = NAME_None;

    // ── Content ───────────────────────────────────────────────────────────────

    /**
     * The subtitle / caption text shown in the speech bubble widget.
     * Keep under 80 characters so the widget renders cleanly at all font sizes.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Content")
    FText BanterText;

    /**
     * Voice line asset identifier passed to Blueprint's OnVoiceLineRequested BIE.
     * Blueprint routes this to VAudioManager for actual audio playback.
     * NAME_None = text-only banter (no audio; still shows speech bubble).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Content")
    FName VoiceLineID = NAME_None;

    // ── Cooldown override ─────────────────────────────────────────────────────

    /**
     * Per-line cooldown in seconds. 0.0 = use ValdruunConstants::BanterLineCooldownSeconds.
     * Set a higher value for rare/important lines you don't want repeated often.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Cooldown",
              meta = (ClampMin = "0.0"))
    float LineCooldownSeconds = 0.0f;
};
