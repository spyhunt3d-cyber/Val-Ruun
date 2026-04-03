#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VGuildContactComponent.generated.h"

// Forward declarations — full includes in .cpp.
class UVGuildPost;
class UVQuestData;


// =============================================================================
// GUILD CONTACT COMPONENT
// =============================================================================

/**
 * UVGuildContactComponent
 *
 * An ActorComponent attached to NPCs who act as a local representative
 * of The Unveiled guild network. Calling OpenGuildBoard() replaces the
 * VGuildPost commission board with the commissions for this city,
 * then the VGuildPostWidget reads the accessible commissions directly
 * from VGuildPost.
 *
 * ROLE IN THE GAME
 * ─────────────────
 * Every city with a Guild Post has one NPC with this component
 * (e.g. Pelrath in Fraterna, Mira in Firstaria). The contact is
 * the player's gateway to accepting Unveiled commissions in that city.
 *
 * The component does NOT track commissions itself — all commission
 * state lives in VGuildPost. This component is a thin activation layer:
 * it loads the correct commission set for the current city + chapter
 * and then delegates everything else to VGuildPost.
 *
 * COMMISSION LOADING
 * ───────────────────
 * AvailableCommissions is assigned by designers in the editor (or by
 * level streaming events) for each combination of city × chapter.
 * RefreshCommissions() is called by VNPCManager::HandleChapterTransition()
 * and by AVInnInteractable::ConfirmRest() (board refreshes after rest).
 *
 * GDD reference: § 8.1 — The Unveiled, commission board
 * Phase 26 — NPC System
 */
UCLASS(ClassGroup = (NPC), meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVGuildContactComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVGuildContactComponent();

    virtual void BeginPlay() override;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The city this guild contact operates in.
     * Used for achievement and standing checks: NotifyGuildRankChanged
     * fires VAchievementManager::NotifyCityStandingChanged(ContactCity, Rank).
     * Copied from NPCDataAsset->HomeCity in BeginPlay, but can be
     * overridden in the editor.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guild")
    FName ContactCity;

    /**
     * The commissions available from this contact's board.
     * Assign in the editor (per-city level assets) or update via
     * RefreshCommissions() when the chapter transitions.
     * These are passed to VGuildPost::SetAvailableCommissions() when
     * the player opens the board.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guild")
    TArray<TObjectPtr<UVQuestData>> AvailableCommissions;


    // ─────────────────────────────────────────────────────────────────────
    // BOARD ACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the guild commission board for the player.
     * Steps:
     *   1. Checks VCityStanding — Exiled players are refused.
     *   2. Calls VGuildPost::SetAvailableCommissions(AvailableCommissions).
     *   3. Fires OnGuildBoardOpened() BlueprintImplementableEvent —
     *      Blueprint opens the VGuildPostWidget.
     *
     * This is the entry point called from AVNPCCharacter::Interact().
     *
     * @param Interactor  The player actor opening the board.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void OpenGuildBoard(AActor* Interactor);

    /**
     * Replace the commission list with a new set.
     * Called by VNPCManager on chapter transition and after inn rest.
     * Does NOT broadcast — the board widget will re-query on open.
     *
     * @param NewCommissions  The new set of commissions to display.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void RefreshCommissions(const TArray<UVQuestData*>& NewCommissions);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the player's current Unveiled Rank formatted for display.
     * Does NOT return the raw integer — that is internal to VGuildPost.
     * Returns "Outsider", "Iron", "Bronze", "Silver", "Gold", or "Black Mark".
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    FText GetPlayerRankDisplayName() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when OpenGuildBoard() succeeds. Blueprint opens the guild board widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Guild")
    void OnGuildBoardOpened();

    /**
     * Fired when the player is Exiled and cannot use the board.
     * Blueprint shows the refusal dialogue or a prompt.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Guild")
    void OnGuildBoardRefused();


private:

    /**
     * Cached VGuildPost subsystem.
     * Set in BeginPlay. All commission operations route through it.
     */
    UPROPERTY()
    TObjectPtr<UVGuildPost> CachedGuildPost = nullptr;
};
