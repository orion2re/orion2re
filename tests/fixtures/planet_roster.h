#pragma once

#include "game/game_state.h"

namespace test_planets {
    inline s_planet_data& Record(uint32_t key, game::s_game_state& state = game::current_state) {
        const game::id_planet id{key};
        auto [it, inserted] = state.planets.try_emplace(id);
        if (inserted) {
            it->second.id = id;
            it->second.star_id = game::id_star{0};
            state.planet_order.push_back(id);
            state.next_planet_id = std::max(state.next_planet_id, key + 1);
        }
        return it->second;
    }

    inline s_planet_data& Set(uint32_t key, s_planet_data planet, game::s_game_state& state = game::current_state) {
        planet.id = game::id_planet{key};
        return Record(key, state) = planet;
    }

    inline void Resize_Dense(uint32_t count, game::s_game_state& state = game::current_state) {
        std::erase_if(state.planets, [count](const auto& entry) { return entry.first.id >= count; });
        std::erase_if(state.planet_order, [count](auto id) { return id.id >= count; });
        for (uint32_t i = 0; i < count; ++i) Record(i, state);
    }

    inline void Reset(game::s_game_state& world, uint32_t count = 0) {
        game::Reset_Planets(world);
        Resize_Dense(count, world);
    }

    inline void Reset(uint32_t count = 0) {
        Reset(game::current_state, count);
    }
}
