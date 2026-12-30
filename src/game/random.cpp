#include "pch.h"

namespace game_random {
    uint32_t __cdecl Get_Random_Seed() {
        return game::current_state.random_seed;
    }

    uint32_t __cdecl Set_Random_Seed(uint32_t seed) {
        game::current_state.random_seed = seed;
        return seed;
    }

    uint32_t Randomize(game::s_game_state& world) {
        uint32_t current_time = (uint32_t)time(nullptr);
        world.random_seed = current_time;
        return current_time;
    }

    uint32_t __cdecl Random(uint32_t max_val) {
        return Random_From_Seed(game::current_state.random_seed, max_val);
    }

    uint32_t __cdecl Cosmetic_Random(uint32_t max_val) {
        static uint32_t cosmetic_seed = (uint32_t)time(nullptr);
        return Random_From_Seed(cosmetic_seed, max_val);
    }
} // namespace game_random