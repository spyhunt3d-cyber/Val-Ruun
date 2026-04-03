#include "VValdruunGameMode.h"

// Full headers required for ::StaticClass() calls in the constructor.
// The .h only forward-declared UVGameFlowManager  -  we need the full definition here.
#include "VGameFlowManager.h"
#include "VValdruunGameState.h"
#include "UI/VHUD.h"
#include "Input/VPlayerController.h"
#include "Characters/VProtagonist.h"

// UE5 helper for accessing the game instance from a world context object.
#include "Kismet/GameplayStatics.h"


AVValdruunGameMode::AVValdruunGameMode()
{
    // ── Set default spawned classes (ARCHITECTURE.md § 1) ─────────────────
    //
    // These are the C++ classes. Blueprint subclasses (BP_ prefix) can extend
    // them later  -  Blueprint subclass assignments in the editor take priority
    // over these, but having C++ defaults means the game runs even without
    // any Blueprints set up.

    /**
     * The player controller (Phase 10).
     * Handles Enhanced Input, broadcasts action delegates to combat and UI.
     * All input logic for Valdruun lives here.
     */
    PlayerControllerClass = AVValdruunPlayerController::StaticClass();

    /**
     * The player pawn (Phase 2).
     * AVProtagonist starts as the Shadow figure (#0A0C14 silhouette)
     * and resolves to the player's chosen character at the end of Quest 3.
     */
    DefaultPawnClass = AVProtagonist::StaticClass();

    /**
     * The game state (Phase 11  -  this phase).
     * AVValdruunGameState mirrors UVGameFlowManager's state into the level
     * so in-level actors can query flow state and chapter without reaching
     * up to the game instance.
     */
    GameStateClass = AVValdruunGameState::StaticClass();

    /**
     * The HUD (Phase 9).
     * AVHUD owns all combat and exploration UI  -  ATB+ turn queue, HP bars,
     * momentum gauge. All UI rendering hooks are BlueprintImplementableEvents.
     */
    HUDClass = AVHUD::StaticClass();
}

void AVValdruunGameMode::BeginPlay()
{
    // Always call Super::BeginPlay() first so UE5's internal initialization
    // completes before we add Valdruun-specific logic on top of it.
    Super::BeginPlay();

    // Notify VGameFlowManager that this level has fully loaded and all actors
    // have run their BeginPlay. The flow manager will:
    //   • Identify which level this is from the map name
    //   • Transition to the correct flow state (MainMenu, OpeningCinematic, Exploring)
    //   • Sync CurrentChapter and CurrentFlowState into AVValdruunGameState
    //   • Resume day/night timer and weather if entering an exploration level

    UVGameFlowManager* FlowManager = GetFlowManager();
    if (FlowManager)
    {
        FlowManager->OnLevelLoaded();
    }
    else
    {
        // This is a setup error  -  the game instance class is wrong.
        // Log a clear message so Brenden knows what to fix.
        UE_LOG(LogTemp, Warning,
            TEXT("AVValdruunGameMode::BeginPlay  -  UVGameFlowManager subsystem not found. "
                 "Game flow state will NOT be updated for this level. "
                 "Fix: Project Settings → Maps & Modes → Game Instance Class → UVValdruunGameInstance."));
    }
}

UVGameFlowManager* AVValdruunGameMode::GetFlowManager() const
{
    // GetGameInstance() is available on every AActor subclass via the World context.
    // We use UGameplayStatics version for clarity and to ensure we get the current
    // world's game instance (not a stale pointer).
    UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVValdruunGameMode::GetFlowManager  -  GetGameInstance() returned null. "
                 "This should never happen during normal gameplay."));
        return nullptr;
    }

    // GetSubsystem<> returns the subsystem if it exists, or nullptr if the
    // game instance class hasn't been set to UVValdruunGameInstance in Project Settings.
    return GI->GetSubsystem<UVGameFlowManager>();
}
