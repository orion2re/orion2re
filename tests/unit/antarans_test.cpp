#include "pch.h"

#include <memory>

#include "doctest/doctest.h"
#include "game/antarans.h"
#include "../fixtures/game_state.h"

namespace {
    const antarans::s_antaran_fleet_config classic_fleet_config = {
        .growth_delay = {200, 100, 0},
        .resource_growth = {
            .frequency = 25,
            .offensive_multiplier = {100, 150, 200},
            .defensive_multiplier = {100, 150, 200},
        },
        .attack = {
            .roll_range = 200,
            .minimum_offensive_force_shift = 2,
            .impossible_human_weight_multiplier = 3,
            .lucky_victim_weight_divisor = 3,
        },
        .ship_limit = {
            .offensive = {4, 4, 3, 2, 2},
            .defensive = {0, 0, 3, 2, 7},
        },
        .ship_cost = {2, 5, 12, 30, 75},
        .retirement = {
            {100, {100, 150, 200}},
            {199, {100, 150, 200}},
        },
    };

    void Reset_Config_() {
        antarans::fleet_config = classic_fleet_config;
        MOX::settings = {};
    }

    std::unique_ptr<game::s_game_state> Campaign_() {
        Reset_Config_();
        auto world = std::make_unique<game::s_game_state>();
        world->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
        world->rules.starting_civilization_level =
            STARTING_CIVILIZATION_LEVEL_AVERAGE;
        world->stardate = 35000;
        return world;
    }

}

DOCTEST_TEST_CASE("Antaran delay follows configured classic civilization bands") {
    auto world = Campaign_();
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_PREWARP] = 105;
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_AVERAGE] = 80;
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_ADVANCED] = 15;

    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    DOCTEST_CHECK(antarans::Antaran_Delay(*world) == 105);
    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
    DOCTEST_CHECK(antarans::Antaran_Delay(*world) == 80);
    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    DOCTEST_CHECK(antarans::Antaran_Delay(*world) == 15);
    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_POST_WARP;
    DOCTEST_CHECK(antarans::Antaran_Delay(*world) == 80);
}

DOCTEST_TEST_CASE("Antaran delay preserves unsigned word timing semantics") {
    auto world = Campaign_();
    world->rules.starting_civilization_level =
        STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    antarans::fleet_config.growth_delay[
        antarans::ANTARAN_CIVILIZATION_PREWARP] = 65535;
    antarans::fleet_config.resource_growth.frequency = 25;

    DOCTEST_CHECK(antarans::Antaran_Delay(*world) == 65535);

    world->stardate = 35024;
    auto& fleet = world->antarans;
    antarans::Increment_Antaran_Resource_Level(*world);
    DOCTEST_CHECK(fleet.resource_offensive == 0);
    DOCTEST_CHECK(fleet.resource_defensive == 0);

    world->stardate = 35000 + 65535 + 25;
    antarans::Increment_Antaran_Resource_Level(*world);
    DOCTEST_CHECK(fleet.resource_offensive == 1);
    DOCTEST_CHECK(fleet.resource_defensive == 1);

    world->stardate = 35101;
    fleet.resource_defensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::fleet_config.ship_limit.defensive[antarans::ANTARAN_SHIP_RAIDER] = 1;
    antarans::Build_Antaran_Ships(*world, false);
    DOCTEST_CHECK(fleet.defensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 1);
}

DOCTEST_TEST_CASE("Antaran resource growth uses independent configured fleet multipliers") {
    auto delayed = Campaign_();
    auto world = std::make_unique<game::s_game_state>(*delayed);
    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    antarans::fleet_config.resource_growth.frequency = 10;
    antarans::fleet_config.resource_growth.offensive_multiplier[
        antarans::ANTARAN_DIFFICULTY_NORMAL] = 200;
    antarans::fleet_config.resource_growth.defensive_multiplier[
        antarans::ANTARAN_DIFFICULTY_NORMAL] = 100;
    world->stardate = 35010;

    auto& fleet = world->antarans;
    antarans::Increment_Antaran_Resource_Level(*world);

    DOCTEST_CHECK(fleet.resource_offensive == 2);
    DOCTEST_CHECK(fleet.resource_defensive == 1);
    DOCTEST_CHECK(delayed->antarans == game::s_antaran_progression{});
    delayed->stardate = world->stardate;
    antarans::Increment_Antaran_Resource_Level(*delayed);
    DOCTEST_CHECK(delayed->antarans == game::s_antaran_progression{});
    DOCTEST_CHECK(fleet.resource_offensive == 2);
    DOCTEST_CHECK(fleet.resource_defensive == 1);
}

DOCTEST_TEST_CASE("Antaran retirement uses direct normal limits and independent divisors") {
    Reset_Config_();
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_RAIDER]
        .normal_turn_limit = 80;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_RAIDER]
        .divisor[antarans::ANTARAN_DIFFICULTY_HARD] = 250;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_MARAUDER]
        .normal_turn_limit = 120;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_MARAUDER]
        .divisor[antarans::ANTARAN_DIFFICULTY_IMPOSSIBLE] = 400;

    DOCTEST_CHECK(antarans::No_Small_Ships_After_N_Turns(GAME_DIFFICULTY_AVERAGE) == 80);
    DOCTEST_CHECK(antarans::No_Medium_Ships_After_N_Turns(GAME_DIFFICULTY_AVERAGE) == 120);

    DOCTEST_CHECK(antarans::No_Small_Ships_After_N_Turns(GAME_DIFFICULTY_HARD) == 50);
    DOCTEST_CHECK(antarans::No_Medium_Ships_After_N_Turns(GAME_DIFFICULTY_IMPOSSIBLE) == 50);
}

DOCTEST_TEST_CASE("Antaran force values derive Titan discounts from configured base costs") {
    const auto base = Campaign_();
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER] = 10;
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER] = 30;
    auto& live = base->antarans;
    live.defensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 2;
    live.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 3;
    const auto detached = std::make_unique<game::s_game_state>(*base);
    detached->antarans.offensive_titan_built = 1;

    DOCTEST_CHECK(antarans::Antaran_Defensive_Force(live) == 20);
    DOCTEST_CHECK(antarans::Antaran_Offensive_Force(live) == 90);
    DOCTEST_CHECK(antarans::Antaran_Defensive_Force(detached->antarans) == 18);
    DOCTEST_CHECK(antarans::Antaran_Offensive_Force(detached->antarans) == 81);
}

DOCTEST_TEST_CASE("Antaran exhausted offensive limits remain disabled after losses") {
    auto fresh = Campaign_();
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_RAIDER] = 1;
    auto detached = std::make_unique<game::s_game_state>(*fresh);
    auto& fleet = detached->antarans;
    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::Build_Antaran_Ships(*detached, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 1);
    DOCTEST_CHECK(
        (fleet.offensive_limit_exhausted_mask &
         (1u << antarans::ANTARAN_SHIP_RAIDER)) != 0);

    fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 0;
    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::Build_Antaran_Ships(*detached, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 0);
    DOCTEST_CHECK(fresh->antarans == game::s_antaran_progression{});
    fresh->antarans.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::Build_Antaran_Ships(*fresh, true);
    DOCTEST_CHECK(fresh->antarans.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 1);
    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 0);
}

DOCTEST_TEST_CASE("Defensive Antaran construction can exhaust offensive limits") {
    auto world = Campaign_();
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_RAIDER] = 0;
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_MARAUDER] = 0;
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_INTRUDER] = 3;
    antarans::fleet_config.ship_limit.defensive[antarans::ANTARAN_SHIP_INTRUDER] = 3;

    auto& fleet = world->antarans;
    fleet.resource_defensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER];
    fleet.defensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 2;
    antarans::Build_Antaran_Ships(*world, false);

    DOCTEST_CHECK(fleet.defensive_ships[antarans::ANTARAN_SHIP_INTRUDER] == 3);
    DOCTEST_CHECK(
        (fleet.offensive_limit_exhausted_mask &
         (1u << antarans::ANTARAN_SHIP_INTRUDER)) != 0);

    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER];
    fleet.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 2;
    antarans::Build_Antaran_Ships(*world, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] == 2);
}

DOCTEST_TEST_CASE("Antaran attack eligibility uses the configured offensive force shift") {
    auto world = Campaign_();
    antarans::fleet_config.attack.roll_range = 1;
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER] = 10;
    auto& fleet = world->antarans;
    fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 1;
    fleet.resource_defensive = 1;

    antarans::fleet_config.attack.minimum_offensive_force_shift = 0;
    DOCTEST_CHECK_FALSE(antarans::Antarans_Should_Attack(*world));

    antarans::fleet_config.attack.minimum_offensive_force_shift = 1;
    DOCTEST_CHECK(antarans::Antarans_Should_Attack(*world));
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "Antaran raid buildup, targeting, and deployment use only the supplied campaign") {
    test::s_saved_value saved_config{antarans::fleet_config};
    test::s_saved_value saved_crew{antarans::offensive_crew};
    antarans::fleet_config = classic_fleet_config;
    antarans::fleet_config.attack.roll_range = 1;
    antarans::offensive_crew = antarans::e_offensive_crew::elite;

    constexpr game::id_player victim{1};
    auto raid = std::make_unique<game::s_game_state>();
    raid->stardate = 35025;
    raid->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    raid->rules.game_difficulty = GAME_DIFFICULTY_HARD;
    raid->player_count = 2;
    raid->players[0].total_pop = 10;
    raid->players[1].total_pop = 40;
    raid->antarans.resource_offensive = 8;
    raid->antarans.resource_defensive = 10;
    raid->next_star_id = 70000;
    for (int16_t x : {150, 210, 270}) {
        const auto star = game::Create_Star(*raid, {.x = x, .y = 30});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(*raid, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(*raid, {.owner = victim, .planet_id = *planet,
            .outpost_flag = static_cast<uint8_t>(x == 270)});
        DOCTEST_REQUIRE(colony);
        raid->planets.at(*planet).colony_id = *colony;
        raid->stars.at(*star).orbit_planet_ids[0] = *planet;
    }
    std::ranges::reverse(raid->star_order);
    raid->star_order_sorted = false;
    const auto target = raid->star_order[1]; // First full colony in historical slot order.
    raid->next_ship_id = 90000;
    raid->geometry.max_x = 1518;
    raid->geometry.max_y = 1200;
    raid->antares_destination.x = -1;
    raid->antares_destination.y = -1;
    ship_slots::Resize(*raid, 2);
    for (int slot : {0, 1}) {
        ship_slots::Put(*raid, slot, ship_slots::Vacant(game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN}));
    }

    auto delayed = std::make_unique<game::s_game_state>(*raid);
    delayed->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    delayed->rules.game_difficulty = GAME_DIFFICULTY_EASY;
    delayed->antarans = {};
    delayed->random_seed = 42;
    const auto delayed_before = std::make_unique<game::s_game_state>(*delayed);

    const SHIPS::s_nonplayer_placement placement{10, 10, 10};

    DOCTEST_SUBCASE("a ready campaign launches the ships it just built") {
        antarans::Antaran_Invasion_Check(*raid, placement);
        const auto& fleet = raid->antarans;
        DOCTEST_CHECK(fleet.resource_offensive == 0);
        DOCTEST_CHECK(fleet.resource_defensive == 0);
        DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_MARAUDER] == 2);
        DOCTEST_CHECK(fleet.defensive_ships[antarans::ANTARAN_SHIP_INTRUDER] == 1);
        DOCTEST_CHECK(fleet.offensive_deployed[antarans::ANTARAN_SHIP_MARAUDER] == 2);
        DOCTEST_CHECK(fleet.attack_pressure == 0);
        DOCTEST_CHECK(fleet.invasion_stardate == raid->stardate);
        DOCTEST_REQUIRE(raid->ship_slots.size() == 2);
        const auto& lead = raid->ships.at(raid->ship_slots[0]);
        for (const auto key : raid->ship_slots) {
            const auto& ship = raid->ships.at(key);
            DOCTEST_CHECK((ship.position.Get() == game::s_ship_location{game::e_ship_location::in_flight, target}));
            DOCTEST_CHECK(int(ship.status) == 1);
            DOCTEST_CHECK(int(ship.d.size) == antarans::ANTARAN_SHIP_MARAUDER);
            DOCTEST_CHECK(int(ship.crew_quality) == CREW_QUALITY_ELITE);
            DOCTEST_CHECK(int(ship.turns_left) > 0);
            DOCTEST_CHECK((ship.x == lead.x && ship.y == lead.y));
        }
    }
    DOCTEST_SUBCASE("a failed lead allocation does not deploy a ship or record a launch") {
        // Exhaust the key allocator, not a test-controlled spawn function.
        raid->next_ship_id = game::NO_SHIP.id;
        antarans::Antaran_Invasion_Check(*raid, placement);
        DOCTEST_CHECK(raid->antarans.offensive_ships[antarans::ANTARAN_SHIP_MARAUDER] == 2);
        DOCTEST_CHECK(raid->antarans.offensive_deployed[antarans::ANTARAN_SHIP_MARAUDER] == 0);
        DOCTEST_CHECK(raid->antarans.attack_pressure == 0);
        DOCTEST_CHECK(raid->antarans.invasion_stardate == 0);
        DOCTEST_CHECK(raid->ships.empty());
    }

    const auto raid_after = std::make_unique<game::s_game_state>(*raid);
    DOCTEST_CHECK(*delayed == *delayed_before);
    antarans::Antaran_Invasion_Check(*delayed, placement);
    DOCTEST_CHECK(*delayed == *delayed_before);
    DOCTEST_CHECK(*raid == *raid_after);
}