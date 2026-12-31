#include "pch.h"

namespace {
    uint32_t random_results[16];
    uint32_t random_bounds[16];
    int random_result_count;
    int random_call_count;
    bool use_seeded_random;
    int16_t level_leaders[MAX_LEADERS];
    int level_call_count;
}

namespace TEST_SPY {
    void Reset_(game::s_game_state& world) {
        world.player_count = 3;
        for (int i = 0; i < 3; ++i) {
            world.first_message[i] = i * 4;
            world.message_capacity[i] = 4;
        }
        memset(random_results, 0, sizeof(random_results));
        memset(random_bounds, 0, sizeof(random_bounds));
        memset(level_leaders, 0, sizeof(level_leaders));
        random_result_count = 0;
        random_call_count = 0;
        use_seeded_random = false;
        level_call_count = 0;
        for (int index = 0; index < MAX_LEADERS; ++index) {
            world.leaders.at(index).id = game::id_leader{static_cast<uint32_t>(index)};
            world.leaders.at(index).employer = game::NO_PLAYER;
        }
        world.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_FEUDAL;
        spy::spy_tech_bonus = {10, 0, 5, 10, 10, 10};
    }

    void Set_Random_Results_(const uint32_t* values, int count) {
        memcpy(random_results, values, count * sizeof(values[0]));
        random_result_count = count;
    }

    int Random_Call_Count_() {
        return random_call_count;
    }

    void Use_Seeded_Random_() { use_seeded_random = true; }

    uint32_t Random_Bound_(int index) {
        return random_bounds[index];
    }

    int Level_Call_Count_() {
        return level_call_count;
    }

    int16_t Level_Leader_(int index) {
        return level_leaders[index];
    }

}

namespace MOX {

}

namespace COLCALC {
    uint8_t Leader_At_Anomaly(const game::s_game_state&, const s_leader_data*) {
        return 0;
    }
}

namespace OFFICER {
    int16_t Owned_Officer_Level(const game::s_game_state&, game::id_leader leader) {
        level_leaders[level_call_count++] = leader_slots::Encode(leader);
        return 0;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state& world, uint32_t bound) {
        if (use_seeded_random) return Random_From_Seed(world.random_seed, bound);
        random_bounds[random_call_count] = bound;
        if (random_call_count >= random_result_count) {
            ++random_call_count;
            return bound;
        }
        return random_results[random_call_count++];
    }
}

namespace BILL {
    int16_t Get_Their_Spy_Number(const game::s_game_state& state, game::id_player player, game::id_player enemy) {
        return state.players[player.id].spies[enemy.id] & spy::MAX_SPIES_PER_TARGET;
    }

    void Set_Their_Spy_Number(game::s_game_state& state, game::id_player player, game::id_player enemy, int16_t count) {
        auto& entry = state.players[player.id].spies[enemy.id];
        entry = (entry & ~spy::MAX_SPIES_PER_TARGET) | (count & spy::MAX_SPIES_PER_TARGET);
    }
}
