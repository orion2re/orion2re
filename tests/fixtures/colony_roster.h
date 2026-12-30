#pragma once

#include "game/game_state.h"

namespace test_colonies {
    inline s_colony& Record(uint32_t key, game::s_game_state& state = game::current_state) {
        state.next_colony_id = std::max(state.next_colony_id, key + 1);
        const game::id_colony id{key};
        return state.colonies.try_emplace(id, s_colony{.id = id}).first->second;
    }

    inline s_colony& Set(uint32_t key, s_colony colony, game::s_game_state& state = game::current_state) {
        colony.id = game::id_colony{key};
        return Record(key, state) = colony;
    }

    inline void Reset(game::s_game_state& state, uint32_t count = 0) {
        game::Reset_Colonies(state);
        for (uint32_t i = 0; i < count; ++i) Record(i, state);
    }

    inline void Reset(uint32_t count = 0) { Reset(game::current_state, count); }

    template <size_t N>
    struct Slots {
        game::s_game_state& state = game::current_state;
        s_colony& operator[](uint32_t key) const { return Record(key, state); }
        constexpr size_t size() const { return N; }
        void Reset() const { test_colonies::Reset(state, N < MAX_COLONIES ? N : 0); }
    };
}
