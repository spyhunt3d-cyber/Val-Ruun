#pragma once

#include "CoreMinimal.h"

/**
 * VDecisionFlag.h
 *
 * Canonical names for every major story decision flag in Valdruun.
 *
 * Decision flags are stored in VQuestManager as TMap<FName, int32>.
 * This file defines the flag NAME constants so no code ever uses raw
 * string literals like FName("KaelBossFight_Path"). Using these constants
 * means a typo is a compile error, not a silent wrong result.
 *
 * HOW FLAGS WORK
 * ───────────────
 * A flag value of 0 always means "not set / default state."
 * Non-zero values represent specific player choices.
 * Flags are written by VQuestManager::SetFlag() and read by GetFlag().
 * They are serialized in VSaveManager and stored in VValdruunSaveGame.
 *
 * TRUE ENDING REQUIREMENT (GDD § 22)
 * ─────────────────────────────────────
 * Three flags must ALL be non-zero for True Ending eligibility:
 *   KaelBossFight_Path   == 2   (Path C chosen)
 *   KaelsEmber_Obtained  == 1   (Key item in inventory)
 *   TrueEnding_Eligible  == 1   (Narrative scene triggered)
 *
 * Additionally (verified separately by other systems):
 *   - Min 2 companion Bond items obtained (VApprovalSystem)
 *   - Noxvael dossier delivered to coalition, not a single government
 *
 * SAVE METADATA FLAGS
 * ──────────────────────
 * bTrueEndingEligible and bKaelsEmberObtained are stored as separate
 * bool fields on VValdruunSaveGame for the slot-select screen, in addition
 * to appearing in the DecisionFlags map. This avoids needing to deserialize
 * the full save just to display a ✓ on the True Ending indicator.
 */

namespace VDecisionFlags
{
    // ── True Ending (GDD § 22, Boss: Kael — Archon of the Ash Prophet) ────────

    /**
     * Which path the player chose during Kael's boss fight dialogue.
     * 0 = said nothing / default
     * 1 = Path B (confrontation)
     * 2 = Path C — True Ending path (specific line about refusing to destroy him)
     * 3 = Path D (mercy offer rejected)
     *
     * IsTrueEndingEligible() in VQuestManager checks for value == 2.
     */
    const FName KaelBossFight_Path     = FName("KaelBossFight_Path");

    /**
     * Whether the player has Kael's Ember key item.
     * Set to 1 by the quest system when "KaelsEmber" is added to inventory.
     * 0 = not obtained. 1 = obtained.
     *
     * Cross-referenced with VInventoryComponent::HasItem("KaelsEmber") at
     * runtime. The flag exists for save metadata display without inventory lookup.
     */
    const FName KaelsEmber_Obtained    = FName("KaelsEmber_Obtained");

    /**
     * Manually set by the story at the precise narrative beat when the
     * True Ending route becomes unlockable. All three True Ending flags
     * must equal their target value simultaneously.
     * 0 = locked. 1 = eligible (set by narrative trigger, never by player).
     */
    const FName TrueEnding_Eligible    = FName("TrueEnding_Eligible");


    // ── Opening Quest Chain (Firstaria) ───────────────────────────────────────

    /**
     * Quest 2: "The Missing Miller" — what happened to Dovvan.
     * 0 = not yet resolved
     * 1 = Dovvan arrested (reported to the garrison)
     * 2 = Dovvan turned informant (secret deal made)
     * 3 = Dovvan escaped (player helped him flee)
     *
     * Affects: Firstaria standing, Voss early approval if party, Ch.5 callback.
     */
    const FName MissingMiller_Choice   = FName("MissingMiller_Choice");

    /**
     * Quest 3: Whether the player accepted Elder Bram's Resonance Disc.
     * 0 = not yet given. 1 = accepted.
     * Gates Quest 4 dungeon entry and character creation trigger.
     */
    const FName BramsDisc_Accepted     = FName("BramsDisc_Accepted");


    // ── The Unveiled Network ──────────────────────────────────────────────────

    /**
     * Whether the player delivered the Noxvael dossier to the full
     * 9-kingdom coalition (True Ending path) or to a single government.
     * 0 = not yet delivered
     * 1 = delivered to coalition (True Ending eligible)
     * 2 = delivered to Selmyra only
     * 3 = delivered to another single kingdom
     *
     * This is the political ending flag — affects which kingdoms survive intact.
     */
    const FName NoxvaelDossier_Delivery = FName("NoxvaelDossier_Delivery");


    // ── Kael — Archon of the Ash Prophet ─────────────────────────────────────

    /**
     * Whether Kael's Phase 3 was cleared using only fire-element attacks.
     * Used by the "Mercy Break" achievement.
     * 0 = not cleared that way. 1 = fire-only Phase 3.
     */
    const FName Kael_MercyBreak        = FName("Kael_MercyBreak");


    // ── Voryn — Archon of the Perfect Dark ───────────────────────────────────

    /**
     * Whether Voryn was defeated while the player simultaneously used
     * both half-race abilities. Voryn's "blind spot" achievement.
     * 0 = not done. 1 = done.
     */
    const FName Voryn_BlindSpot        = FName("Voryn_BlindSpot");


    // ── Sevenfold Motif ───────────────────────────────────────────────────────

    /**
     * Bitmask tracking which notes of the Sevenfold Motif have been heard.
     * Bit 0 (LSB) = Note 1 heard, Bit 6 = Note 7 heard.
     * All 7 bits set (value == 127) = full motif complete — True Ending outro.
     * 0 = no notes heard (opening cinematic plays Notes 1 and 2; bits 0 and 1 set).
     */
    const FName SevenfoldMotif_Bits    = FName("SevenfoldMotif_Bits");


    // ── Cascade Mechanism ─────────────────────────────────────────────────────

    /**
     * Aveth's final choice, passed to the player in the last Memory Stone.
     * 0 = not yet found
     * 1 = mechanism found, player has not yet chosen
     * 2 = player chose to activate the Cascade (destroys all 9 Anchors at once)
     * 3 = player chose not to activate (standard ending route)
     *
     * Only value 2 is compatible with the True Ending sequence.
     */
    const FName CascadeMechanism_Choice = FName("CascadeMechanism_Choice");


    // ── Selmyra Secret Pact (Chapter 6 reveal) ───────────────────────────────

    /**
     * Whether the player exposed the Selmyran Royal Court's secret ceasefire
     * with the Seraphveil. Affects Chapter 8 summit dialogue and ending slides.
     * 0 = not exposed. 1 = exposed publicly. 2 = exposed privately to Davan.
     */
    const FName SelmyraPact_Exposed    = FName("SelmyraPact_Exposed");

} // namespace VDecisionFlags
