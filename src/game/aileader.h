#pragma once

#include <cstdint>
#include "aidata_state.h"
#include "tech_grant_context.h"

struct s_leader_data;

namespace aileader {
    /** Updates AI leader hiring, marooned-hero checks, and automatic leader assignment for non-human players. */
    void Do_AI_Leaders(AIDATA::t_colony_assessments& colony_assessments, AIDATA::t_star_assessments& star_assessments,
        game::s_game& owner, const game::s_tech_grant_context& context, bool publish_deassignment);

    /**
     * Assigns an unassigned fleet officer to the best eligible ship for a player.
     * @param player_index Owning player index.
     * @param leader_index Leader index in the global leader table.
     */
    void Assign_Fleet_Officer(game::s_game_state& world, game::id_player player_index, game::id_leader leader);

    /**
     * Assigns an unassigned star officer to the best eligible colony system for a player.
     * @param player_index Owning player index.
     * @param leader_index Leader index in the global leader table.
     */
    void Assign_Star_Officer(game::s_game_state& world, AIDATA::t_colony_assessments& colony_assessments,
        AIDATA::t_star_assessments& star_assessments, game::id_player player_index, game::id_leader leader);

    /**
     * Reassigns a fleet officer to a better ship at the same location, or any eligible ship when the current assignment is being scrapped.
     * @param player_index Owning player index.
     * @param leader_index Leader index in the global leader table.
     */
    void Reassign_Fleet_Officer(game::s_game_state& world, game::id_player player_index, game::id_leader leader);

    /**
     * Assigns or reassigns any currently owned leaders that are still available for AI use.
     * @param player_idx Owning player index.
     */
    void Assign_Unassigned_Leaders(AIDATA::t_colony_assessments& colony_assessments, AIDATA::t_star_assessments& star_assessments,
        game::s_game_state& world, game::id_player player_idx);
} // namespace aileader
