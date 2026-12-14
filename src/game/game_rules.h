#pragma once

#include <cstdint>

namespace game {
    struct s_game_rules {
        uint8_t random_events = 0;
        uint8_t xenons_exist = 0;
        int8_t game_difficulty = 0;
        uint8_t strategic_combat_flag = 0;
        int8_t galaxy_size = 0;
        int8_t galaxy_age = 0;
        int8_t starting_civilization_level = 0;
        int8_t number_of_players = 0; // Setup choice, not the roster count.
        uint32_t start_of_game_seed = 0;

        bool operator==(const s_game_rules&) const = default;
    };
}
