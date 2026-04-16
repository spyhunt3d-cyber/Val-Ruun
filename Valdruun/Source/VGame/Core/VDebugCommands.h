#pragma once

// VDebugCommands registers debug console commands for rapid iteration.
// ShouldCreateSubsystem() returns false in shipping builds so the subsystem
// never instantiates — UHT requires UCLASS to be outside any #if block.

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VDebugCommands.generated.h"


/**
 * UVDebugCommands
 *
 * A non-shipping UGameInstanceSubsystem that registers console commands for
 * rapid development iteration. All commands are prefixed with "vd." to avoid
 * collision with engine commands.
 *
 * COMMANDS REGISTERED
 * ────────────────────
 *   vd.setchapter [0-9]               — Force jump to chapter
 *   vd.giveitem [ItemID] [quantity]   — Add items to player inventory
 *   vd.setapproval [CompanionID] [0-100] — Override companion approval
 *   vd.teleport [ZoneID]              — Transition to any registered zone
 *   vd.setweather [WeatherType]       — Force weather in current zone
 *   vd.setnullrift [ZoneID] [0.0-1.0] — Set zone Nullrift corruption level
 *   vd.unlockallbeacons               — Activate all Ley Beacons in the world
 *   vd.setgold [amount]               — Set player gold balance
 *   vd.setstanding [CityID] [0-5]    — Set city standing level
 *   vd.setrank [0-4]                  — Force Unveiled Rank to a specific tier
 *   vd.revealkael                     — Set the True Ending eligible flag
 *   vd.skipphase                      — Complete current active quest objective
 *   vd.listflags                      — Dump all active quest flags to the output log
 *
 * USAGE
 * ──────
 * Open the in-editor console (~) and type any command above.
 * All commands validate their arguments and log human-readable errors on bad input.
 *
 * These commands bypass normal game flow — use with care in automated test scenarios.
 *
 * Non-shipping only. If you need debug tools in a demo build, move them to a
 * separate flag (e.g. WITH_VALDRUUN_DEBUG) rather than enabling full shipping.
 *
 * Phase 56 — Technical Systems
 */
UCLASS()
class VGAME_API UVDebugCommands : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Registers all vd.* console commands.
     * Commands use FAutoConsoleCommandWithWorldAndArgs so they capture a live
     * UWorld pointer — queries to subsystems work correctly during PIE and
     * standalone play.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unregisters console commands and releases IConsoleCommand handles.
     * Called when the game instance shuts down.
     */
    virtual void Deinitialize() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // CONSOLE COMMAND HANDLES
    // IConsoleCommand* must be stored so Deinitialize() can unregister them.
    // Unregistering prevents dangling callbacks after the subsystem is destroyed.
    // ─────────────────────────────────────────────────────────────────────

    /** Handle for vd.setchapter */
    IConsoleCommand* CmdSetChapter = nullptr;

    /** Handle for vd.giveitem */
    IConsoleCommand* CmdGiveItem = nullptr;

    /** Handle for vd.setapproval */
    IConsoleCommand* CmdSetApproval = nullptr;

    /** Handle for vd.teleport */
    IConsoleCommand* CmdTeleport = nullptr;

    /** Handle for vd.setweather */
    IConsoleCommand* CmdSetWeather = nullptr;

    /** Handle for vd.setnullrift */
    IConsoleCommand* CmdSetNullrift = nullptr;

    /** Handle for vd.unlockallbeacons */
    IConsoleCommand* CmdUnlockAllBeacons = nullptr;

    /** Handle for vd.setgold */
    IConsoleCommand* CmdSetGold = nullptr;

    /** Handle for vd.setstanding */
    IConsoleCommand* CmdSetStanding = nullptr;

    /** Handle for vd.setrank */
    IConsoleCommand* CmdSetRank = nullptr;

    /** Handle for vd.revealkael */
    IConsoleCommand* CmdRevealKael = nullptr;

    /** Handle for vd.skipphase */
    IConsoleCommand* CmdSkipPhase = nullptr;

    /** Handle for vd.listflags */
    IConsoleCommand* CmdListFlags = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // COMMAND HANDLERS
    // Each handler is a UFUNCTION bound as a lambda in Initialize().
    // Broken out as named helpers so the Initialize() body stays readable.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Handler for vd.setchapter [0-9].
     * Calls VGameFlowManager::BeginChapterTransition(Chapter, NAME_None).
     * NAME_None skips the level-load step — use only in editor/PIE.
     *
     * @param Args   Args[0] = chapter index string.
     * @param World  The current game world.
     */
    void Exec_SetChapter(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.giveitem [ItemID] [quantity].
     * Finds the protagonist's VInventoryComponent and calls AddItem().
     *
     * @param Args   Args[0] = ItemID (FName string), Args[1] = quantity (int).
     * @param World  The current game world.
     */
    void Exec_GiveItem(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setapproval [CompanionID] [0-100].
     * Calls VApprovalSystem::SetApproval() — uses the save-load restore path
     * which does NOT broadcast a tier-change event (avoids unintended cutscene triggers).
     *
     * @param Args   Args[0] = CompanionID, Args[1] = approval value.
     * @param World  The current game world.
     */
    void Exec_SetApproval(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.teleport [ZoneID].
     * Calls VZoneManager::TransitionToZone(ZoneID).
     *
     * @param Args   Args[0] = ZoneID (FName string).
     * @param World  The current game world.
     */
    void Exec_Teleport(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setweather [WeatherType].
     * Calls VWeatherSystem::SetZoneWeather(CurrentZoneID, ParsedType).
     * Valid type strings: Clear, Cloudy, Rain, Storm, Snow.
     *
     * @param Args   Args[0] = weather type string.
     * @param World  The current game world.
     */
    void Exec_SetWeather(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setnullrift [ZoneID] [0.0-1.0].
     * Calls VLeyLineSubsystem::SetZoneNullriftLevel().
     * Level is clamped to [0.0, 1.0] automatically.
     *
     * @param Args   Args[0] = ZoneID, Args[1] = Nullrift level float.
     * @param World  The current game world.
     */
    void Exec_SetNullrift(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.unlockallbeacons.
     * Iterates all AVLeyBeaconInteractable actors in the current level and calls
     * VWaystoneSubsystem::UnlockBeacon() for each.
     *
     * @param Args   Unused.
     * @param World  The current game world.
     */
    void Exec_UnlockAllBeacons(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setgold [amount].
     * Sets the gold balance to the specified amount via VCurrencyManager.
     * Spends current gold to zero then adds the target amount — avoids
     * calling the private save-restore path.
     *
     * @param Args   Args[0] = gold amount (int).
     * @param World  The current game world.
     */
    void Exec_SetGold(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setstanding [CityID] [0-5].
     * Calls VCityStanding::SetStanding(CityID, Level).
     * 0=Hostile, 1=Unwelcome, 2=Neutral, 3=Friendly, 4=Honored, 5=Exalted.
     *
     * @param Args   Args[0] = CityID, Args[1] = standing level int.
     * @param World  The current game world.
     */
    void Exec_SetStanding(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.setrank [0-4].
     * Calls VUnveiledRankManager::ForceAdvanceToRank() for ranks above current,
     * or logs a warning if trying to go backwards (demotion not supported).
     * 0=Outsider, 1=Iron, 2=Bronze, 3=Silver, 4=Gold.
     *
     * @param Args   Args[0] = rank int.
     * @param World  The current game world.
     */
    void Exec_SetRank(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.revealkael.
     * Sets the "TrueEndingEligible" quest flag in VQuestManager.
     * This flag is checked by VGameFlowManager::CheckTrueEndingCondition()
     * at the end of Chapter 8.
     *
     * @param Args   Unused.
     * @param World  The current game world.
     */
    void Exec_RevealKael(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.skipphase.
     * Reads the current active quest objective flag from VQuestManager
     * and sets it to 1 (complete). Works on simple flag objectives;
     * multi-condition objectives may need multiple calls.
     *
     * @param Args   Unused.
     * @param World  The current game world.
     */
    void Exec_SkipPhase(const TArray<FString>& Args, UWorld* World);

    /**
     * Handler for vd.listflags.
     * Dumps the full VQuestManager flag map (FName → int32) to the output log.
     * Each flag is printed on its own line for easy grep.
     *
     * @param Args   Unused.
     * @param World  The current game world.
     */
    void Exec_ListFlags(const TArray<FString>& Args, UWorld* World);

public:

    /**
     * Prevents this subsystem from instantiating in shipping builds.
     * UHT requires UCLASS outside any #if block, so we gate at runtime instead.
     */
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override
    {
#if UE_BUILD_SHIPPING
        return false;
#else
        return Super::ShouldCreateSubsystem(Outer);
#endif
    }
};
