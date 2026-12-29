#pragma once

#include "game/random.h"

namespace invasion {
    struct s_ground_combat_roll_caps {
        uint8_t attacker;
        uint8_t defender;
    };

    inline constexpr s_ground_combat_roll_caps classic_ground_combat_roll_caps{100, 100};

    inline int16_t Roll_Ground_Combat_Bonus(game::s_game_state& state, uint8_t cap) {
        return cap == 0 ? 0 : (int16_t)game_random::Random(state, cap);
    }
} // namespace invasion
