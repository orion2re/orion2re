#include "pch.h"

namespace game_random {
    uint32_t Randomize(game::s_game_state& world) {
        uint32_t current_time = (uint32_t)time(nullptr);
        world.random_seed = current_time;
        return current_time;
    }

    uint32_t __cdecl Cosmetic_Random(uint32_t max_val) {
        static uint32_t cosmetic_seed = (uint32_t)time(nullptr);
        return Random_From_Seed(cosmetic_seed, max_val);
    }
} // namespace game_random