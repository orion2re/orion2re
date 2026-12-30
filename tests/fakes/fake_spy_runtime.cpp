#include "pch.h"

namespace {
    auto& players = game::current_state.players;
    uint32_t random_results[16];
    uint32_t random_bounds[16];
    int random_result_count;
    int random_call_count;
    bool use_seeded_random;
    int16_t level_leaders[MAX_LEADERS];
    int level_call_count;
}

namespace TEST_SPY {
    void Reset_() {
        game::current_state = game::s_game_state{};
        game::current_state.player_count = 3;
        for (int i = 0; i < 3; ++i) {
            game::current_state.first_message[i] = i * 4;
            game::current_state.message_capacity[i] = 4;
        }
        memset(random_results, 0, sizeof(random_results));
        memset(random_bounds, 0, sizeof(random_bounds));
        memset(level_leaders, 0, sizeof(level_leaders));
        random_result_count = 0;
        random_call_count = 0;
        use_seeded_random = false;
        level_call_count = 0;
        for (int index = 0; index < MAX_LEADERS; ++index) {
            game::current_state.leaders.at(index).id = game::id_leader{static_cast<uint32_t>(index)};
            game::current_state.leaders.at(index).employer = game::NO_PLAYER;
        }
        players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_FEUDAL;
        spy::spy_tech_bonus = {10, 0, 5, 10, 10, 10};
    }

    s_player* Player_() {
        return &players[0];
    }

    s_player* Player_(int index) {
        return &players[index];
    }

    s_leader_data* Leader_(int index) {
        return &game::current_state.leaders.at(index);
    }

    void Set_Assassin_Spies_(uint8_t count) {
        players[1].spies[0] = count;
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

    uint8_t Assassin_Spies_() {
        return players[1].spies[0];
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
        return use_seeded_random ? Random_From_Seed(world.random_seed, bound) : Random(bound);
    }

    uint32_t __cdecl Random(uint32_t bound) {
        random_bounds[random_call_count] = bound;
        if (random_call_count >= random_result_count) {
            ++random_call_count;
            return bound;
        }
        return random_results[random_call_count++];
    }
}

namespace BILL {
    int16_t __cdecl Get_Their_Spy_Number(game::id_player player, game::id_player enemy) {
        return Get_Their_Spy_Number(game::current_state, player, enemy);
    }

    int16_t Get_Their_Spy_Number(const game::s_game_state& state, game::id_player player, game::id_player enemy) {
        return state.players[player.id].spies[enemy.id] & spy::MAX_SPIES_PER_TARGET;
    }

    void __cdecl Set_Their_Spy_Number(game::id_player player, game::id_player enemy, int16_t count) {
        Set_Their_Spy_Number(game::current_state, player, enemy, count);
    }

    void Set_Their_Spy_Number(game::s_game_state& state, game::id_player player, game::id_player enemy, int16_t count) {
        auto& entry = state.players[player.id].spies[enemy.id];
        entry = (entry & ~spy::MAX_SPIES_PER_TARGET) | (count & spy::MAX_SPIES_PER_TARGET);
    }
}
