#pragma once

#include "aidata_state.h"

namespace game { struct s_game_state; }

namespace AISTAGE {
    /**
     * Computes and marks the player's strategic stage-point stars.
     * @param player_idx Player index whose stage points are recalculated.
     */
    void Compute_Defensive_Stage_Points(const AIDATA::s_route_cache& routes, AIDATA::t_star_assessments& star_assessments,
        game::s_game_state& world, game::id_player player_idx);
} // namespace AISTAGE
