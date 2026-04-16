#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Dialogue/VAmbientDialogueBank.h"
#include "VAmbientDialogueBankComponent.generated.h"


// =============================================================================
// UVAmbientDialogueBankComponent
// =============================================================================

/**
 * UVAmbientDialogueBankComponent
 *
 * An ActorComponent attached to NPC actors that use ambient dialogue banks.
 * It holds the per-instance cooldown state so that two different guards
 * sharing the same DA_AmbientBank asset each track their own "I just said
 * that" history independently.
 *
 * LIFECYCLE
 * ──────────
 * Created by AVNPCCharacter::BeginPlay() or AVNPCInteractable::BeginPlay()
 * when the NPC data asset has a non-null AmbientDialogueBank.
 *
 * USAGE (from VNPCInteractable or VNPCCharacter)
 * ─────────────────────────────────────────────
 *   FText OutLine;
 *   FName OutVoiceID;
 *   if (AmbientComp->TryGetLine(OutLine, OutVoiceID))
 *   {
 *       // build FVBanterLine and broadcast via VBanterManager
 *   }
 *
 * COOLDOWN
 * ─────────
 * Uses UWorld::GetTimeSeconds() (game time, not real time).
 * Cooldown pauses when the game pauses — correct behavior for a game
 * with a pause menu. Cooldown state is NOT serialized to save data.
 *
 * GDD reference: § 7 — NPC ambient dialogue
 * Phase 89
 */
UCLASS(ClassGroup = "NPC", meta = (BlueprintSpawnableComponent))
class VGAME_API UVAmbientDialogueBankComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVAmbientDialogueBankComponent();

    /**
     * The ambient dialogue bank asset to draw lines from.
     * Set by the owning NPC actor in BeginPlay (from VNPCData or directly).
     * If null, TryGetLine() always returns false.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<UVAmbientDialogueBank> BankAsset;

    /**
     * SpeakerID used when constructing the FVBanterLine for broadcast.
     * Should match the NPC's VNPCData::NPCID (e.g. "GuardSelmyra_01").
     * Used in the banter widget's speaker label. Set during BeginPlay.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName SpeakerID = NAME_None;

    /**
     * Attempts to pick an eligible ambient line from the bank.
     *
     * Eligibility checks (in order):
     *   1. BankAsset is non-null and has at least one line.
     *   2. Quest flags on each line are satisfied (via VQuestManager).
     *   3. The line has not been played within its cooldown window.
     *   4. Weighted random pick among all eligible lines.
     *
     * Returns true and fills OutLineText + OutVoiceLineID if a line was
     * found. Returns false if no eligible line exists (caller should
     * fall back to the full VDialogueManager tree or stay silent).
     *
     * Calling this automatically marks the picked line as played.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    bool TryGetLine(FText& OutLineText, FName& OutVoiceLineID);


private:

    /**
     * Cooldown tracking: maps line index → world time when it was last played.
     * Not serialized — resets each play session (cooldowns don't persist across
     * save loads, which is intentional: a freshly loaded world should feel alive).
     */
    TMap<int32, float> LineLastPlayedTime;

    /**
     * Checks whether line at Index is eligible given current quest flags
     * and the per-line cooldown. Uses VQuestManager subsystem for flag checks.
     * Returns false if the world/subsystem is unreachable.
     */
    bool IsLineEligible(int32 LineIndex, float CurrentTime) const;

    /**
     * Records that the line at Index was played at CurrentTime.
     * Called automatically by TryGetLine() after a successful pick.
     */
    void MarkLinePlayed(int32 LineIndex, float CurrentTime);
};
