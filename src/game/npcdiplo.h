#pragma once

#include <cstdint>
#include "object_ids.h"

namespace newtech { struct s_competition_scores; }
namespace game { struct s_tech_grant_context; }

namespace npcdiplo {
    int32_t Tech_Trade_Value(game::id_player player, game::id_player other, int16_t tech_app_idx,
        const newtech::s_competition_scores& scores);
    extern uint16_t ai_surrender_delay;

    int16_t Existing_Agreement_Score(bool has_trade, bool has_research);

    /// Computes the reaction score for a proposed technology exchange.
    /// @param player_idx Player evaluating the exchange.
    /// @param target_idx Other player involved in the exchange.
    /// @param reaction_bonus_flag Non-zero to use the fixed proposal-bonus path.
    int16_t __cdecl Get_Tech_Exchange_Reaction(game::id_player player, game::id_player target, int16_t reaction_bonus_flag);

    /// Compares technology entries by ascending value for qsort.
    int __cdecl compare_tech(const void* a, const void* b);

    /// Computes the expected value threshold for a technology exchange.
    /// @param player_idx Player evaluating the incoming offer.
    /// @param target_idx Other player involved in the exchange.
    int32_t __cdecl Get_Tech_Exchange_Expectation(game::id_player player, game::id_player target);

    /// Compares technology entries by descending value for qsort.
    int __cdecl reverse_compare_tech(const void* a, const void* b);

    /// Clears the cached last-proposal turn for both players in a diplomacy pair.
    /// @param player_id_1 First player in the pair.
    /// @param player_id_2 Second player in the pair.
    void __cdecl Clear_Last_Proposal_Turn(game::id_player player_id_1, game::id_player player_id_2);
    void Clear_Last_Proposal_Turn(game::s_game_state& state, game::id_player player_id_1, game::id_player player_id_2);

    /// Updates the shared proposal-rejection state after a proposal is accepted or rejected.
    /// @param player_idx Player whose personality drives the adjustment.
    /// @param other_player_idx Other player in the proposal pair.
    /// @param accepted Non-zero when the proposal was accepted.
    void __cdecl NPC_Proposal_Rejection_Accept(game::id_player player, game::id_player other, int8_t accepted);

    /// Checks whether an NPC should send a diplomatic proposal to another player.
    /// @param npc_idx NPC evaluating the proposal chance.
    /// @param player_idx Other player being evaluated.
    bool __cdecl NPC_Good_Proposal_Check(game::id_player npc, game::id_player player);
    bool NPC_Good_Proposal_Check(game::s_game_state& state, game::id_player npc, game::id_player player);

    /// Prepares a technology-exchange proposal when the target has suitable trade candidates.
    /// @param player_idx Proposing player.
    /// @param target_player_idx Target player for the exchange.
    void __cdecl NPC_Tech_Exchange_Check(game::id_player player, game::id_player target);
    void NPC_Tech_Exchange_Check(game::s_game_state& state, game::id_player player, game::id_player target);

    /// Runs the main NPC diplomacy turn pipeline.
    void NPC_Diplomacy(game::s_game_state& state, const game::s_tech_grant_context& tech_grant);

    /// Checks whether an NPC should surrender and selects a surrender target when possible.
    /// @param player_idx Player being evaluated for surrender.
    game::id_player __cdecl NPC_Surrender_Check(game::id_player player);
    game::id_player NPC_Surrender_Check(game::s_game_state& state, game::id_player player);

    /// Builds the list of acceptable technology exchange pairs for two players.
    /// @param player_a Player offering technologies.
    /// @param player_b Player receiving technologies.
    /// @param out_count Receives the number of generated exchange entries.
    /// @param out_tech_index Receives candidate target technology indices.
    /// @param out_human_tech_index Receives matching offered technology indices.
    void __cdecl Get_Exchange_Tech_List(game::id_player offerer, game::id_player recipient, int16_t* out_count, uint8_t* out_tech_index, uint8_t* out_human_tech_index);

    /// Applies treaty jealousy penalties using the supplied state's difficulty and RNG.
    void NPC_Treaty_Hatred(game::s_game_state& state);

    /// Builds a filtered list of technologies one player can gain from another.
    /// @param player_idx Player evaluating the technology values.
    /// @param other_player_idx Player who currently owns the technologies.
    /// @param min_tech_value Minimum accepted technology value.
    /// @param max_tech_value Maximum accepted technology value.
    /// @param tech_list_indices Receives matching technology IDs.
    /// @param tech_list_values Receives matching technology values.
    /// @param tech_count Receives the number of matching entries.
    /// @param sort_flag Non-zero to sort the result by descending value.
    void __cdecl Get_Differential_Tech_List(
        game::id_player player,
        game::id_player other,
        uint32_t min_tech_value,
        uint32_t max_tech_value,
        uint8_t* tech_list_indices,
        int32_t* tech_list_values,
        int16_t* tech_count,
        int16_t sort_flag,
        newtech::s_competition_scores* prepared_scores = nullptr);
    void Get_Differential_Tech_List(const game::s_game_state& state, game::id_player player, game::id_player other,
        uint32_t min_tech_value, uint32_t max_tech_value, uint8_t* tech_list_indices, int32_t* tech_list_values,
        int16_t* tech_count, int16_t sort_flag, newtech::s_competition_scores* prepared_scores = nullptr);

    /// Rewrites a diplomacy message into a rejection when proposal fatigue is too high.
    /// @param player_idx Player evaluating the proposal.
    /// @param target_idx Other player in the exchange.
    /// @param msg_type Message type to inspect and overwrite when rejected.
    void __cdecl NPC_Message_Rejection_Check(game::id_player player, game::id_player target, int16_t* msg_type);
} // namespace npcdiplo