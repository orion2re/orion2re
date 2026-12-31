#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/colony_roster.h"

namespace TEST_COLONY_REPLICATORS {
    void Reset_(game::s_game_state& world) {
        test_colonies::Reset(world);
        memset(TECHDATA::buildings, 0, sizeof(TECHDATA::buildings));
        TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY].maintenance = 2;
        COLCALC::replicator_food_pp = 2;
        COLCALC::replicator_food_bc = 1;
        COLCALC::trade_goods_ratio = {50, 100};
        COLCALC::planet_bc_bonus = {5, 10};
        const int8_t maintenance[PLANET_CLIMATE_COUNT] = {
            50, 25, 0, 25, 0, 0, 0, 0, 0, 0,
        };
        memcpy(COLCALC::climate_maintenance_modifiers, maintenance,
               sizeof(maintenance));
    }
}

namespace TEST_GOVERNMENT_BONUS {
    void Reset_(game::s_game_state& world) {
        s_player* players = world.players.data();
        test_stars::Slots<1> stars{world};
        memset(players, 0, sizeof(s_player) * MAX_PLAYERS);
        test_colonies::Reset(world, 1);
        test_planets::Reset(world, 1);
        stars.Reset();
        for (int player = 0; player < MAX_PLAYERS; ++player) {
            stars[0].officer_id[player] = game::NO_LEADER;
        }
        auto& colony = test_colonies::Record(0, world);
        colony.owner = legacy_world::Decode_Player_Slot(0);
        colony.planet_id = game::id_planet{0};
        auto& planet = test_planets::Record(0, world);
        planet.star_id = game::id_star{static_cast<uint32_t>(0)};
        planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
        planet.food_per_farmer = 2;
        planet.mineral_class = 0;
        COLCALC::minerals_per_mine[0] = 1;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        COLCALC::android_morale = COLCALC::ANDROID_MORALE_WORKERS_ONLY;
        COLCALC::research_colony_bonus = {5, 10, 15, 30};
        COLCALC::research_scientist_bonus = {3, 2, 5, 1, 2, 3, 1, 3, 1};
        COLCALC::planet_bc_bonus = {5, 10};
        const int8_t maintenance[PLANET_CLIMATE_COUNT] = {
            50, 25, 0, 25, 0, 0, 0, 0, 0, 0,
        };
        memcpy(COLCALC::climate_maintenance_modifiers, maintenance,
               sizeof(maintenance));
        world.player_count = 1;
    }

}

namespace TEST_PLAYER_STATS {
    void Reset_(game::s_game_state& world) {
        world = std::move(*std::make_unique<game::s_game_state>());
        test_planets::Reset(world);
        test_stars::Reset(world);
        memset(&MOX::settings, 0, sizeof(MOX::settings));
        for (auto& leader : world.leaders) {
            leader.status = -1;
            leader.employer = game::NO_PLAYER;
        }
        world.player_count = 1;
        ship_slots::Resize(world, 1);
        const uint8_t defaults[SHIP_SIZE_COUNT] = {1, 2, 4, 8, 16, 32};
        memcpy(COLCALC::scout_lab_research_bonus, defaults, sizeof(defaults));
        COLCALC::command_points = {5, 1, 2, 3, 1, 2, 3, 2};
        const uint8_t command_usage[SHIP_SIZE_COUNT] = {1, 2, 3, 4, 5, 6};
        memcpy(COLCALC::ship_command_points_usage, command_usage,
               sizeof(command_usage));
    }
}
