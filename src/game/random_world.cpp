#include "pch.h"

namespace game_random {
    uint32_t Random(game::s_game_state& world, uint32_t max_val) {
        return Random_From_Seed(world.random_seed, max_val);
    }
} // namespace game_random
