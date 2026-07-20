#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "Companions/VCompanionData.h"  // EVApprovalTier
#include "VCompanionAbilityData.generated.h"

/**
 * UVCompanionAbilityData
 * Read-only data asset describing one companion exploration ability.
 * One asset per companion per ability — e.g. DA_CompanionAbility_Cassin_VeilboundSense.
 *
 * Trigger types:
 *   Passive     — fires automatically once per zone entry or per cooldown cycle
 *   OnProximity — fires when the protagonist enters ActivationRange
 *   OnInteract  — fires only when the player explicitly triggers it (e.g. press button near object)
 *
 * ActivationRange is in cm (UE5 default unit). 1 unit = 1 cm.
 * BondActivationRange applies when approval tier == EVApprovalTier::Bond.
 */
UCLASS(BlueprintType)
class VGAME_API UVCompanionAbilityData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // Identity
    // ------------------------------------------------------------------

    /** ID matching VCompanionData::CompanionID — ties this ability to its owner. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Identity")
    FName CompanionID = NAME_None;

    /** Short display name shown in companion ability log entries. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Identity")
    FText AbilityName;

    /** One-sentence description shown in companion roster screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Identity")
    FText AbilityDescription;

    // ------------------------------------------------------------------
    // Trigger & Range
    // ------------------------------------------------------------------

    /** How this ability fires. Drives whether VCompanionExplorationAbility enables its tick. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Trigger")
    EVExplorationTrigger TriggerType = EVExplorationTrigger::OnProximity;

    /** Proximity detection radius in cm (standard approval tier). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Trigger",
        meta = (ClampMin = "100.0", EditCondition = "TriggerType == EVExplorationTrigger::OnProximity"))
    float ActivationRange = 2000.0f;

    /** Proximity detection radius in cm when at Bond approval tier. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Trigger",
        meta = (ClampMin = "100.0", EditCondition = "TriggerType == EVExplorationTrigger::OnProximity"))
    float BondActivationRange = 2000.0f;

    // ------------------------------------------------------------------
    // Cooldown & Gates
    // ------------------------------------------------------------------

    /** Per-ability cooldown in seconds. 0 = uses CompanionAbilityDefaultCooldownSeconds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Cooldown",
        meta = (ClampMin = "0.0"))
    float CooldownSeconds = 0.0f;

    /** Minimum approval tier required for this ability to fire. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Gates")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional quest flag that must be set before this ability fires.
     * NAME_None = no quest gate (fires regardless of quest state).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability|Gates")
    FName RequiredQuestFlag = NAME_None;
};
