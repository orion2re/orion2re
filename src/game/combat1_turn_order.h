#pragma once

#include "combat_context.h"

namespace game { struct s_combat_ship_order; struct s_game_state; }

namespace COMBAT1 {
    inline auto& strict_wait_stage = game::current_combat.strict_wait_stage;
    extern int16_t side_wait_button;
    void Reset_Strict_Combat_Sequence(game::s_combat_context& combat);

    int Compare_Combat_Ships(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t first, int16_t second, const game::s_combat_ship_order* order = nullptr);
    void Sort_Combat_Initiative(const game::s_game_state& world, int16_t count);
    int16_t Collect_Combat_Turn_Order(game::s_combat_context& combat, game::owner_slot active_owner,
        bool initiative, bool time_warp_only);

    struct s_combat_outcome {
        int16_t attackers;
        int16_t defenders;
        int16_t winner;
    };

    s_combat_outcome Evaluate_Combat_Outcome(const game::s_combat_context& combat,
        bool planet_has_defenses, int16_t round_limit);
}
