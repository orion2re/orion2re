#pragma once
#include "ship_rows.h"

#include "pch.h"

#include <memory>
#include "../fixtures/planet_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/star_roster.h"
#include "game/legacy_ids.h"
#include "game/ship_ids.h"
#include "lua/lua_game_ship_identity.h"

namespace test {
    template<typename T>
    struct s_saved_value {
        T& target;
        T saved;

        explicit s_saved_value(T& value) : target(value), saved(value) {}
        ~s_saved_value() { target = saved; }
        s_saved_value(const s_saved_value&) = delete;
        s_saved_value& operator=(const s_saved_value&) = delete;
    };

    template<typename T, size_t N>
    struct s_saved_array {
        T (&target)[N];
        std::vector<T> saved;

        explicit s_saved_array(T (&value)[N]) : target(value), saved(value, value + N) {}
        ~s_saved_array() { std::copy(saved.begin(), saved.end(), target); }
        s_saved_array(const s_saved_array&) = delete;
        s_saved_array& operator=(const s_saved_array&) = delete;
    };

    struct s_local_game {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& world = owner.world;
        std::array<s_player, MAX_PLAYERS>& players = world.players;
        test_ships::s_rows ships{world};
        test_stars::Slots<MAX_STARS + 1> stars{world};
        test_colonies::Slots<MAX_COLONIES> colonies{world};
        s_current_design design = {};

        s_current_design* old_design = MOX::design;
        s_settings old_settings = MOX::settings;
        const game::id_player old_player_num = MOX::local_player;

        s_local_game() {
            MOX::design = &design;
            MOX::settings = {};
            MOX::local_player = game::id_player{0};
            ship_slots::Resize(world, 0);
            test_stars::Resize(0, world);
            world.stardate = 35000;
            for (auto& leader : world.leaders) {
                leader.employer = game::NO_PLAYER;
                leader.status = -1;
            }
        }

        ~s_local_game() {
            MOX::design = old_design;
            MOX::settings = old_settings;
            MOX::local_player = old_player_num;
        }

        s_local_game(const s_local_game&) = delete;
        s_local_game& operator=(const s_local_game&) = delete;
    };

} // namespace test
