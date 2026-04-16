// VBattleManagerData.h
// Supporting data types for UVBattleManager (Phase 86).
// Separate header so other systems can include just the data without pulling in
// the full subsystem declaration.
//
// Phase 86 — VBattleManager: ATB Combat Orchestrator

#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"      // EVBattleState
#include "VBattleManagerData.generated.h"

class UVEncounterData;

/**
 * FVCombatInitParams
 *
 * Passed from UVEncounterManager::OnEncounterInitiated to UVBattleManager::InitiateCombat().
 * Contains everything the battle manager needs to set up a new encounter.
 *
 * This is a copy of the relevant encounter fields rather than a direct UVEncounterData*
 * reference so the battle manager does not depend on UVEncounterData's full header.
 */
USTRUCT(BlueprintType)
struct FVCombatInitParams
{
    GENERATED_BODY()

    /**
     * The full encounter data asset. Passed through for Blueprint post-init hooks
     * and for reading enemy groups. UVEncounterManager already validated it non-null.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Init")
    TObjectPtr<UVEncounterData> EncounterData = nullptr;

    /**
     * World position to anchor the combat camera on.
     * Passed from AVSpawnVolume::HandleEnemyContact() through VEncounterManager.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Init")
    FVector BattleCenter = FVector::ZeroVector;

    /**
     * Effective ambush probability [0.0–1.0] already computed by VEncounterManager.
     * A random roll > AmbushChance means the party goes first; <= means enemy ambush.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Init")
    float AmbushChance = 0.0f;

    /**
     * True if this is a boss encounter (VEncounterData->bIsBossEncounter).
     * Battle manager skips standard loot/XP reward screen for boss encounters —
     * that is handled by VGameFlowManager's BossReward state.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Init")
    bool bIsBossEncounter = false;
};
