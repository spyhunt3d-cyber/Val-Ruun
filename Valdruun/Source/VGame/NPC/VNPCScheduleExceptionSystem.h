// VNPCScheduleExceptionSystem.h
// Manages temporary schedule overrides for scripted world events:
// court tribunals, crisis scenarios, post-boss celebrations, summit gatherings.
// Layered on top of VNPCScheduleExecutor — exceptions take precedence over
// the normal day/night schedule slot for affected NPCs.
// Phase 83 — NPC Schedule Exceptions

#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"  // EVScheduleExceptionType
#include "VNPCScheduleExceptionSystem.generated.h"


// =============================================================================
// DATA STRUCTURES
// =============================================================================

/**
 * FVScheduleException
 *
 * Describes a single NPC schedule override for a scripted world event.
 * Group related exceptions together in one exception set (e.g. all NPCs
 * who need to be at the Fraternal Tribunal share one ExceptionSetID).
 */
USTRUCT(BlueprintType)
struct FVScheduleException
{
    GENERATED_BODY()

    /**
     * NPC ID matching UVNPCData::NPCID (e.g. "npc_lord_caerus").
     * Must match exactly — case-sensitive FName comparison.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Exception")
    FName NPCID;

    /** What kind of schedule override to apply. */
    UPROPERTY(BlueprintReadWrite, Category = "Exception")
    EVScheduleExceptionType ExceptionType = EVScheduleExceptionType::HideNPC;

    /**
     * World-space location for ForceLocation and AddNPC exception types.
     * Ignored for HideNPC and ForceDialogue types.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Exception")
    FVector ForcedPosition = FVector::ZeroVector;

    /**
     * Dialogue asset FName for ForceDialogue type.
     * The NPC will load this dialogue DataAsset instead of their default.
     * Ignored for all other exception types.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Exception")
    FName ForcedDialogueID = NAME_None;

    /**
     * How long the exception remains active in seconds.
     * 0 = manual removal only (used for story-driven exceptions that last
     * until a quest flag resolves — the calling system must call ClearExceptionSet).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Exception",
        meta = (ClampMin = "0.0"))
    float DurationSeconds = 0.0f;
};


// =============================================================================
// DELEGATES
// =============================================================================

// Fires when a named exception set is applied to a zone.
// ExceptionSetID: the designer-assigned name (e.g. "FraternaTribunal").
// ZoneID: the city/zone where the exception applies.
// Declared BEFORE the UCLASS block — UHT requires forward-order declaration.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnScheduleExceptionApplied,
    FName, ExceptionSetID,
    FName, ZoneID);

// Fires when an exception set expires or is manually cleared.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnScheduleExceptionCleared,
    FName, ExceptionSetID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVNPCScheduleExceptionSystem
 *
 * UGameInstanceSubsystem that layers temporary schedule exceptions on top of
 * the normal VNPCScheduleExecutor day/night dispatch. Exceptions take priority.
 *
 * HOW IT WORKS
 * ─────────────
 * Blueprint calls ApplyExceptionSet("FraternaTribunal", "selmyra", exceptions).
 * VNPCScheduleExecutor::DispatchScheduleToNPC() checks IsNPCHidden() BEFORE
 * dispatching normal schedule. If an exception applies, the NPC is hidden or
 * redirected rather than being sent to its scheduled slot.
 *
 * SUPPORTED EXCEPTION TYPES
 * ──────────────────────────
 * HideNPC:       C++ handles this — NPC hidden + collision disabled.
 * ForceLocation: Blueprint handles via OnExceptionApplied — navigates NPC to ForcedPosition.
 * ForceDialogue: Blueprint handles via OnExceptionApplied — loads ForcedDialogueID asset.
 * AddNPC:        Blueprint handles via OnExceptionApplied — spawns new NPC actor.
 *
 * C++ only processes HideNPC automatically. All other types are Blueprint-driven
 * because they require actor references (navigation component, dialogue manager)
 * that C++ cannot safely hold across zone transitions.
 *
 * SAVE PERSISTENCE
 * ─────────────────
 * Exception state is NOT saved. Exception sets are re-applied by the systems
 * that triggered them (VPostBossWorldState, quest systems) when the game loads.
 * This keeps the subsystem stateless and avoids save-version complexity.
 *
 * GDD reference: § 7 — NPC System, scripted world events
 * Phase 83 — NPC Schedule Exceptions
 */
UCLASS()
class VGAME_API UVNPCScheduleExceptionSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // =========================================================================
    // DELEGATES (Blueprint-assignable)
    // =========================================================================

    /** Fires when an exception set is applied. VNPCScheduleExecutor and Blueprint bind to this. */
    UPROPERTY(BlueprintAssignable, Category = "Schedule Exception")
    FVOnScheduleExceptionApplied OnExceptionApplied;

    /** Fires when an exception set expires or is manually cleared. */
    UPROPERTY(BlueprintAssignable, Category = "Schedule Exception")
    FVOnScheduleExceptionCleared OnExceptionCleared;


    // =========================================================================
    // MUTATION
    // =========================================================================

    /**
     * Applies a named exception set to the given zone.
     * If an exception set with the same ID already exists, it is overwritten.
     * Broadcasts OnExceptionApplied so VNPCScheduleExecutor can re-dispatch immediately.
     *
     * @param ExceptionSetID  Designer-assigned name (e.g. "FraternaTribunal", "ArchonCelebration_Selmyra").
     * @param ZoneID          The city/zone where the exception applies (for logging and Blueprint routing).
     * @param Exceptions      List of individual NPC overrides in this set.
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule Exception")
    void ApplyExceptionSet(FName ExceptionSetID, FName ZoneID,
        const TArray<FVScheduleException>& Exceptions);

    /**
     * Manually removes a named exception set.
     * NPCs return to their normal schedule on the next timezone event or on
     * the next VNPCScheduleExecutor::RefreshAllNPCs() call.
     * No-op with a Warning log if the exception set is not currently active.
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule Exception")
    void ClearExceptionSet(FName ExceptionSetID);


    // =========================================================================
    // QUERIES
    // =========================================================================

    /**
     * Returns true if a named exception set is currently active.
     * VNPCScheduleExecutor does NOT call this directly — it calls IsNPCHidden()
     * per NPC for efficiency. This is for Blueprint UI and quest flag checks.
     */
    UFUNCTION(BlueprintPure, Category = "Schedule Exception")
    bool IsExceptionSetActive(FName ExceptionSetID) const;

    /**
     * Returns all exceptions for a given NPC ID across all active exception sets.
     * Iterates all active sets and collects matching entries.
     * Returns an empty array if no active exception applies to this NPC.
     *
     * VNPCScheduleExecutor calls this to check if an NPC should be overridden.
     */
    UFUNCTION(BlueprintPure, Category = "Schedule Exception")
    TArray<FVScheduleException> GetExceptionsForNPC(FName NPCID) const;

    /**
     * Returns true if any active exception hides the specified NPC.
     * Convenience wrapper for the HideNPC exception type check.
     * VNPCScheduleExecutor calls this before the navigation dispatch step.
     */
    UFUNCTION(BlueprintPure, Category = "Schedule Exception")
    bool IsNPCHidden(FName NPCID) const;


private:

    /**
     * Active exception sets keyed by ExceptionSetID.
     * TMap value is the full exception list for that set.
     * A set remains active until ClearExceptionSet() is called.
     */
    TMap<FName, TArray<FVScheduleException>> ActiveExceptions;
};
