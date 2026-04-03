#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCompanionData.h"
#include "VCompanionManager.generated.h"

// Forward declaration — full header in .cpp only to keep build times short.
class UVCompanionDisplayData;

// Broadcast when a companion is newly recruited to the roster.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCompanionRecruited, FName, CompanionID);

// Broadcast whenever the active party composition changes (add or remove).
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPartyChanged);

// Broadcast once per companion when GrantXPToAll() distributes XP.
// CompanionID: which companion receives XP. XPAmount: already multiplied for bench.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCompanionXPGranted, FName, CompanionID, float, XPAmount);

/**
 * UVCompanionManager
 *
 * A UGameInstanceSubsystem that manages the companion roster, active party
 * composition, and XP distribution between active and benched companions.
 *
 * PARTY STRUCTURE (GDD § 12)
 * ───────────────────────────
 * The active party is: protagonist + max 2 companions (3 total in combat).
 * This system manages only the 2 companion slots — the protagonist is handled
 * by VProtagonist and is always in the party.
 *
 * ROSTER
 * ───────
 * 8 total recruitable companions (see VCompanionIDs namespace in VTypes.h).
 * Companions start as unrecruited. RecruitCompanion() moves them to the roster.
 * From the roster they can be placed in the active party or left on the bench.
 *
 * BENCH XP (GDD § 5.1)
 * ──────────────────────
 * Benched companions receive BenchXPMultiplier (0.5) of the base XP earned.
 * This prevents irrecoverable level gaps from companions the player doesn't use.
 * GrantXPToAll() handles distribution — callers pass the base XP amount,
 * and this system applies the 0.5 multiplier to benched companions automatically.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores RecruitedCompanions and ActiveParty FName lists.
 *
 * GDD reference:       § 12 — Companion Roster
 * ARCHITECTURE.md ref: § 7 — VCompanionManager
 */
UCLASS()
class VGAME_API UVCompanionManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Clears roster and party. VSaveManager restores saved state on load.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // RECRUITMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add a companion to the player's roster.
     * No-op if the companion is already recruited.
     * Does NOT automatically add them to the active party.
     * The game's quest scripts call AddToParty() separately after a narrative beat.
     * Broadcasts OnCompanionRecruited on first recruitment.
     *
     * @param CompanionID  The companion to recruit (from VCompanionIDs namespace).
     * @return             True if this was a new recruitment.
     */
    UFUNCTION(BlueprintCallable, Category = "Companions")
    bool RecruitCompanion(FName CompanionID);

    /**
     * Returns true if the companion has been recruited to the roster.
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    bool IsRecruited(FName CompanionID) const;

    /**
     * Returns all recruited companion IDs (active + benched).
     * Used by party management UI to populate the roster list.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    TArray<FName> GetAllRecruitedCompanions() const;


    // ─────────────────────────────────────────────────────────────────────
    // PARTY MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add a companion to the active party (max 2 companions, not counting protagonist).
     * Companion must already be recruited. No-op if already in party.
     * Fails if the party is full (2 companions already active).
     * Broadcasts OnPartyChanged on success.
     *
     * @param CompanionID  The companion to add to the active party.
     * @return             True if the companion was added.
     */
    UFUNCTION(BlueprintCallable, Category = "Companions")
    bool AddToParty(FName CompanionID);

    /**
     * Remove a companion from the active party. They return to the bench.
     * No-op if the companion is not in the active party.
     * Broadcasts OnPartyChanged on success.
     *
     * @param CompanionID  The companion to remove from the active party.
     */
    UFUNCTION(BlueprintCallable, Category = "Companions")
    void RemoveFromParty(FName CompanionID);

    /**
     * Returns true if the companion is currently in the active party.
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    bool IsInParty(FName CompanionID) const;

    /**
     * Returns true if the companion is recruited but NOT in the active party.
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    bool IsOnBench(FName CompanionID) const;

    /**
     * Returns the active party companion IDs (max 2 entries).
     * Does NOT include the protagonist — VProtagonist is always party lead.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    TArray<FName> GetActiveParty() const;

    /**
     * Returns all recruited companions NOT in the active party.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    TArray<FName> GetBenchedCompanions() const;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY DATA (Phase 19 — Party Swap Screen)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the UVCompanionDisplayData asset for the given companion ID, or nullptr
     * if none has been registered.
     *
     * Called by VCompanionCardWidget (Phase 19) to retrieve visual assets for the
     * party swap screen (portraits, card backgrounds, tier icons, bios).
     *
     * Display assets are registered at game start by a Blueprint subclass that
     * populates CompanionDisplayDataAssets in its class defaults — identical to
     * how VExperienceManager::LevelUpDataAssets is set up.
     *
     * @param CompanionID  The companion to look up. Must match VCompanionIDs namespace.
     * @return             The display asset, or nullptr if not registered.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    UVCompanionDisplayData* GetCompanionDisplayData(FName CompanionID) const;

    /**
     * Returns true if the active party is at max capacity (2 companions).
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    bool IsPartyFull() const;

    /**
     * Returns how many companions are currently in the active party (0, 1, or 2).
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    int32 GetActivePartyCount() const;

    /**
     * Returns true if the companion is currently in the active party.
     * Semantically identical to IsInParty() — exists as a clearly named accessor
     * for external systems (e.g. VPetFollowerSubsystem) that need to check whether
     * a companion is available to speak (must be active to deliver a reaction line).
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    bool IsCompanionActive(FName CompanionID) const;

    /**
     * Returns the fixed class type for the given companion.
     * Looks up CompanionClassMap (set in BP_VCompanionManager class defaults).
     * Returns EVClassType::Ruinedge as fallback if the companion is not mapped.
     *
     * @param CompanionID  The companion to query.
     */
    UFUNCTION(BlueprintPure, Category = "Companions")
    EVClassType GetCompanionClass(FName CompanionID) const;


    // ─────────────────────────────────────────────────────────────────────
    // XP DISTRIBUTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Distribute XP to all recruited companions after combat or a quest reward.
     *
     * Active companions receive BaseXP (100% share).
     * Benched companions receive BaseXP * BenchXPMultiplier (50%).
     * This prevents irrecoverable level gaps when companions are rotated.
     *
     * Callers (VCombatComponent for combat XP, VQuestManager for quest XP) pass
     * the base amount. This system handles the split. Actual stat application is
     * handled by each companion's VCharacterStats component — this function
     * broadcasts the amounts so those components can respond.
     *
     * @param BaseXP  The full XP amount active companions receive.
     */
    UFUNCTION(BlueprintCallable, Category = "Companions")
    void GrantXPToAll(float BaseXP);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore companion roster and party state from a save file.
     * Called by VSaveManager when loading a game.
     *
     * @param SavedRecruited   All recruited companion IDs at save time.
     * @param SavedActiveParty Companion IDs that were in the active party.
     */
    UFUNCTION(BlueprintCallable, Category = "Companions")
    void RestoreFromSaveData(const TArray<FName>& SavedRecruited,
                             const TArray<FName>& SavedActiveParty);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a companion is first recruited.
     * UI uses this to show "Companion Joined" notification.
     */
    UPROPERTY(BlueprintAssignable, Category = "Companions")
    FOnCompanionRecruited OnCompanionRecruited;

    /**
     * Broadcast whenever the active party composition changes.
     * Party HUD listens to refresh portrait slots.
     */
    UPROPERTY(BlueprintAssignable, Category = "Companions")
    FOnPartyChanged OnPartyChanged;


    // ─────────────────────────────────────────────────────────────────────
    // COMPANION XP GRANT DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast once per companion when GrantXPToAll() distributes XP.
     * VCharacterStats (or equivalent) listens to apply the actual level-up logic.
     *
     * @param CompanionID  Which companion receives XP.
     * @param XPAmount     Actual XP to apply (already multiplied for bench).
     */
    UPROPERTY(BlueprintAssignable, Category = "Companions")
    FOnCompanionXPGranted OnCompanionXPGranted;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR SETUP — Display Data Assets (Phase 19)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Maps each companion ID to their fixed class type (companions never change class — GDD § 12).
     * Key = CompanionID FName (must match VCompanionIDs namespace).
     * Value = EVClassType for that companion.
     * Populated in Initialize() - no editor setup required.
     */
    TMap<FName, EVClassType> CompanionClassMap;

    /**
     * One UVCompanionDisplayData DataAsset per companion (8 total).
     * Set this in the Blueprint subclass (BP_VCompanionManager) class defaults.
     * Key   = CompanionID FName (must match VCompanionIDs namespace).
     * Value = UVCompanionDisplayData asset for that companion.
     *
     * VCompanionCardWidget calls GetCompanionDisplayData() which looks up this map.
     * Missing entries log an error but do not crash — the card shows an empty state.
     *
     * Setup pattern mirrors VExperienceManager::LevelUpDataAssets.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup",
              meta = (AllowPrivateAccess = "true"))
    TMap<FName, TObjectPtr<UVCompanionDisplayData>> CompanionDisplayDataAssets;


private:

    /**
     * All companions the player has recruited (active + benched).
     * TSet for O(1) IsRecruited() lookups.
     */
    UPROPERTY()
    TSet<FName> RecruitedCompanions;

    /**
     * Companions currently in the active party (max MaxActiveCompanions = 2).
     * Order matters for portrait display — index 0 is the "primary" companion slot.
     * Does NOT contain the protagonist — they are always implicitly party lead.
     */
    UPROPERTY()
    TArray<FName> ActiveParty;
};
