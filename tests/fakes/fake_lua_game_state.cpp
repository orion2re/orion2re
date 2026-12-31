#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "lua/lua_game_ship_identity.h"

namespace {
    s_combat_data combat_ships[4];
} // namespace

namespace TEST_LUA_GAME {

    void Prepare_Names_(MAPGEN::s_map_generation& generation) {
        char star_names[MAPGEN::STAR_NAME_COUNT][15];
        uint16_t star_name_indices[MAPGEN::STAR_NAME_COUNT];
        for (int index = 0; index < MAPGEN::STAR_NAME_COUNT; ++index) {
            snprintf(star_names[index], sizeof(star_names[index]), "Star %d", index);
            star_name_indices[index] = static_cast<uint16_t>(index);
        }
        MAPGEN::Prepare_Generated_Star_Names(generation, star_names, star_name_indices);
    }

    void Reset_(game::s_game_state& world) {
        game::current_combat.combat_data = combat_ships;
        memset(combat_ships, 0, sizeof(combat_ships));
        world = std::move(*std::make_unique<game::s_game_state>());
        auto& players = world.players;
        auto ships = test_ships::Rows(world);
        test_stars::Slots<MAX_STARS> systems{world};
        world.geometry.max_x = 506;
        world.geometry.max_y = 400;
        MOX::game_type = 0;
        world.player_count = 2;
        ship_slots::Resize(world, 2);
        world.next_ship_id = 2;
        ships.Set_Key_At_Row(0, game::id_ship{0});
        ships.Set_Key_At_Row(1, game::id_ship{1});
        test_stars::Resize(2, world);
        test_planets::Resize_Dense(3, world);
        MOX::combat_total_ship_count = 2;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[0].eliminated = 1;
        players[0].traits[TRAIT_CURRENT_GOVERNMENT] =
            GOVERNMENT_DEMOCRACY;
        players[0].home_planet_id = game::id_planet{0};
        players[1].objectives = PLAYER_OBJECTIVE_EXPANSIONIST;
        players[1].traits[TRAIT_CURRENT_GOVERNMENT] =
            GOVERNMENT_UNIFICATION;
        players[1].home_planet_id = game::NO_PLANET;
        for (auto& [id, system] : world.stars) {
            for (int index = 0; index < 5; ++index) {
                system.orbit_planet_ids[index] = game::NO_PLANET;
            }
        }
        for (auto& [id, planet] : world.planets) {
            planet.colony_id = game::NO_COLONY;
        }
        auto& home = test_planets::Record(0, world);
        home.star_id = game::id_star{0};
        home.orbit = 0;
        home.planet_type = PLANET_TYPE_PLANET;
        home.size = PLANET_SIZE_MEDIUM;
        home.gravity_class = PLANET_GRAVITY_NORMAL_G;
        home.climate = PLANET_CLIMATE_TERRAN;
        home.mineral_class = MINERAL_RESOURCE_ABUNDANT;
        home.planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
        auto& giant = test_planets::Record(1, world);
        giant.star_id = game::id_star{1};
        giant.orbit = 3;
        giant.planet_type = PLANET_TYPE_GAS_GIANT;
        giant.size = PLANET_SIZE_LARGE;
        giant.gravity_class = PLANET_GRAVITY_HEAVY_G;
        giant.climate = PLANET_CLIMATE_BARREN;
        giant.mineral_class = MINERAL_RESOURCE_RICH;
        giant.planet_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;
        auto& asteroid = test_planets::Record(2, world);
        asteroid.star_id = game::id_star{0};
        asteroid.orbit = 2;
        asteroid.planet_type = PLANET_TYPE_ASTEROID;
        asteroid.size = PLANET_SIZE_SMALL;
        asteroid.gravity_class = PLANET_GRAVITY_LOW_G;
        asteroid.climate = PLANET_CLIMATE_TOXIC;
        asteroid.mineral_class = MINERAL_RESOURCE_ULTRA_POOR;
        asteroid.planet_special = SYSTEM_SPECIAL_SPACE_DEBRIS;
        systems[0].orbit_planet_ids[0] = game::id_planet{0};
        systems[0].orbit_planet_ids[2] = game::id_planet{2};
        systems[0].x = 10;
        systems[0].y = 20;
        systems[1].orbit_planet_ids[3] = game::id_planet{1};
        systems[1].x = 30;
        systems[1].y = 40;
        for (std::int16_t field_id = 0;
             field_id < TECH_FIELD_COUNT;
             ++field_id) {
            s_tech_field_data& field =
                TECHDATA::technology_fields[field_id];
            field.tech_field_id = field_id;
        }
        for (std::int16_t application_id = 0;
             application_id < TECH_APP_COUNT;
             ++application_id) {
            s_tech_app_data& application =
                TECHDATA::technology_applications[application_id];
            application.tech_app_id = application_id;
        }
        orion2re::lua::game::Restore_Legacy_Ship_Generations(world);
    }

    void Reset_() { Reset_(game::current_state); }

} // namespace TEST_LUA_GAME

namespace MOX {
    int16_t cur_combat_x;
    int16_t first_field_in_group[10] = {
        0, 18, 55, 57, 29, 7, 22, 28, 10, 74};
    uint8_t food_per_farmer_table[PLANET_CLIMATE_COUNT] =
        {0, 0, 0, 2, 2, 4, 4, 2, 4, 6};





    s_settings settings = {};
    void* techname_seg;
    const char* roman_literals[21] = {nullptr, "I"};
} // namespace MOX

namespace config {
    bool Is_Active_String(const char*) {
        return false;
    }
} // namespace config

namespace farload {
    void* __cdecl Far_Reload(const char*, int32_t, void*) {
        return nullptr;
    }
} // namespace farload

namespace LOADER {
    void __cdecl Load_Player_Special_Names() {
    }
} // namespace LOADER

namespace RUSS {
    void Mox_Update(game::s_game&) {
    }
} // namespace RUSS

namespace CONFIG_REFRESH {
    void Tech_Names_Loaded() {
    }
} // namespace CONFIG_REFRESH

namespace COLCALC {
    void Player_Gets_Tech_App(game::s_game&, s_player*, int16_t, const game::s_tech_grant_context&) {
    }

} // namespace COLCALC

namespace newtech {
    s_research_context Installed_Research_Context() { return {}; }
    int16_t Choose_Tech_Application(game::s_game_state&, game::id_player, const s_research_context&) {
        return 1;
    }
} // namespace newtech

namespace INITSHIP {
    int16_t Best_Warp_Drive(game::owner_slot) {
        return 0;
    }
    int16_t Best_Warp_Drive(const game::s_game_state&, game::owner_slot owner) { return Best_Warp_Drive(owner); }

    int16_t __cdecl Calc_Player_FTL_Speed(game::id_player) {
        return 0;
    }
    int16_t Calc_Player_FTL_Speed(const game::s_game_state&, game::id_player player) { return Calc_Player_FTL_Speed(player); }
} // namespace INITSHIP

namespace exitm {

    [[noreturn]] void __cdecl Exit_With_Message(const char*) {
        std::abort();
    }

} // namespace exitm
