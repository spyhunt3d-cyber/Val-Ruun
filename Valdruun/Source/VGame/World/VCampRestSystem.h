// VCampRestSystem.h
//
// Field rest system — the player can make camp anywhere in the overworld
// to partially restore HP/MP without visiting an inn.
//
// DESIGN (GDD §7.4 — Inn Rest System)
// ─────────────────────────────────────
// Inn rest:   full HP/MP, Waystone refill, campfire scenes, gold cost.
// Camp rest:  60% HP/MP (40% on Hard), no Waystones, no campfire scenes,
//             no gold cost, 20% chance of a dawn encounter.
//
// This subsystem is the C++ owner of camp rest logic. The interactable
// trigger in the world (a campfire trigger volume placed by the level
// designer) calls BeginCampRest(). Blueprint overlays handle the
// fade-to-night / fade-to-dawn cinematic transitions.
//
// DAWN ENCOUNTER
// ──────────────
// After the rest fade-back, there is a CampRestDawnEncounterChance (20%)
// roll. On success the subsystem picks a random encounter appropriate for
// the current zone and calls VEncounterManager::InitiateEncounter(). On
// failure the player wakes up peacefully. Either way, the dawn transition
// plays first.
//
// The encounter is marked as an "ambush" with full AmbushChance so the
// enemies act before the party (simulating a surprise dawn attack). On Hard
// the chance rises to CampRestNullbornDawnEncounterChance (35%).
//
// CANNOT CAMP
// ────────────
// CanRest() returns false when:
//   • Currently in an active battle (EVBattleState != Idle)
//   • Inside a city/safe zone where inns are available (use the inn)
//   • Inside a dungeon that has bForbidCampRest set on VDungeonZone
//
// SAVE STATE
// ──────────
// Camp rest is transient — it doesn't persist any additional save state.
// The resulting HP/MP changes write through the protagonist's BaseStats and
// companion actors, which VSaveManager already captures.
//
// Phase 108 — Camp Rest System

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCampRestSystem.generated.h"

// Forward declarations
class UVDifficultySubsystem;
class UVZoneManager;
class UVEncounterManager;
class UVCurrencyManager;
class UVBattleManager;


// Fires when the camp rest sequence is complete (after dawn transition).
// bHadDawnEncounter: if true the encounter has already been initiated by the
// subsystem and is in progress.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnCampRestComplete,
    bool, bHadDawnEncounter,
    int32, GoldFound);   // gold found at the camp site (0 if no encounter)

// Fires when the camp rest begins (before the night-transition fade).
// Blueprint can play a campfire ambience sound and night-sky overlay.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnCampRestBegun);


/**
 * UVCampRestSystem
 *
 * UGameInstanceSubsystem that manages the field rest mechanic.
 * Triggered by campfire interactable actors placed in the world
 * (or from the pause-menu "Make Camp" option if the player is in
 * an overworld zone that permits camping).
 *
 * Call BeginCampRest() from the interactable actor or menu widget.
 * Listen to OnCampRestComplete for the dawn encounter outcome.
 *
 * Blueprint access: GetGameInstance() → GetSubsystem<UVCampRestSystem>()
 *
 * Phase 108 — Camp Rest System
 */
UCLASS()
class VGAME_API UVCampRestSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // CORE API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player can currently make camp.
     * False during active battles, inside cities, inside dungeon zones
     * that forbid camping.
     *
     * Call this before showing the "Make Camp" option in any UI so invalid
     * options are hidden rather than rejected after the player clicks.
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    bool CanRest() const;

    /**
     * Begins the camp rest sequence:
     *   1. Broadcasts OnCampRestBegun (Blueprint fades to night).
     *   2. Restores HP/MP to all party members by GetCampRestorePercent().
     *   3. Rolls the dawn encounter (20% normal / 35% Nullborn).
     *   4. Broadcasts OnCampRestComplete with encounter outcome + gold found.
     *
     * Call CanRest() first. This function asserts in development builds if
     * called when CanRest() returns false.
     *
     * @param ZoneEncounterGroupID  FName of the encounter group to draw from
     *        for a dawn encounter (e.g. VZoneIDs::Firstaria). Pass NAME_None
     *        to use GetCurrentZoneID() automatically (preferred).
     */
    UFUNCTION(BlueprintCallable, Category = "Camp Rest")
    void BeginCampRest(FName ZoneEncounterGroupID = NAME_None);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns whether a camp rest is currently in progress.
     * Use to block UI interactions during the rest transition.
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    bool IsResting() const { return bIsResting; }

    /**
     * Returns the HP/MP restore fraction for the current difficulty.
     * Forwards to VDifficultySubsystem::GetCampRestorePercent().
     * Normal/Easy = 0.60, Hard = 0.40.
     * Useful for displaying "Restores 60% HP/MP" in the UI before confirming.
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    float GetCurrentRestorePercent() const;

    /**
     * Returns the dawn encounter chance for the current difficulty.
     * Normal/Easy = 0.20 (20%), Hard = 0.35 (35%).
     * Display this in the confirmation UI ("20% dawn encounter chance").
     */
    UFUNCTION(BlueprintPure, Category = "Camp Rest")
    float GetCurrentDawnEncounterChance() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the rest begins (night transition starts).
     * Blueprint plays campfire ambient loop and triggers night sky overlay.
     */
    UPROPERTY(BlueprintAssignable, Category = "Camp Rest")
    FVOnCampRestBegun OnCampRestBegun;

    /**
     * Fires when the rest is complete (dawn transition done).
     * bHadDawnEncounter = true → encounter is already in progress via VEncounterManager.
     * GoldFound = gold reward from any dawn encounter (0 if no encounter).
     */
    UPROPERTY(BlueprintAssignable, Category = "Camp Rest")
    FVOnCampRestComplete OnCampRestComplete;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** True while the rest sequence is in progress (blocks re-entry). */
    bool bIsResting = false;

    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM POINTERS
    // ─────────────────────────────────────────────────────────────────────
    // Cached once in Initialize() — all are UGameInstanceSubsystem and outlive
    // this subsystem. Each is null-checked before use; a missing subsystem
    // causes the relevant function to fall back to a safe default.

    /** Provides GetCampRestorePercent() and GetCurrentDifficulty(). */
    UPROPERTY()
    TObjectPtr<UVDifficultySubsystem> CachedDifficultySubsystem;

    /** Provides IsCurrentZoneSafe() and GetCurrentZoneID(). */
    UPROPERTY()
    TObjectPtr<UVZoneManager> CachedZoneManager;

    /** Provides InitiateEncounter() and GetRandomEncounterForZone(). */
    UPROPERTY()
    TObjectPtr<UVEncounterManager> CachedEncounterManager;

    /** Provides AddGold() for the dawn encounter camp reward. */
    UPROPERTY()
    TObjectPtr<UVCurrencyManager> CachedCurrencyManager;

    /** Provides IsBattleActive() to gate CanRest() during combat. */
    UPROPERTY()
    TObjectPtr<UVBattleManager> CachedBattleManager;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restores HP and MP to all active party members (protagonist + companions)
     * by RestorePercent (clamped to max). Uses FMath::CeilToInt so fractional
     * values never leave a character at 0 HP.
     */
    void RestorePartyHPMP(float RestorePercent);

    /**
     * Rolls the dawn encounter dice and, on success, selects a random encounter
     * data asset appropriate for the current zone, then calls
     * VEncounterManager::InitiateEncounter().
     *
     * Returns true if an encounter was triggered (sets GoldOutcome to the
     * modest dawn gold reward range), false for a peaceful wakeup.
     *
     * @param ZoneID   Zone to use for encounter selection.
     * @param GoldOut  [out] Gold to award the player (0 if no encounter).
     */
    bool RollAndTriggerDawnEncounter(FName ZoneID, int32& GoldOut);
};
