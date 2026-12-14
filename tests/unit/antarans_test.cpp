#include "pch.h"

#include <memory>

#include "doctest/doctest.h"
#include "game/antarans.h"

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

    void Reset_() {
        antarans::fleet_config = classic_fleet_config;
        MOX::settings = {};
        game::current_state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
        game::current_state.rules.starting_civilization_level =
            STARTING_CIVILIZATION_LEVEL_AVERAGE;
        game::current_state.stardate = 35000;
        game::current_state.antarans = {};
    }
}

DOCTEST_TEST_CASE("Antaran delay follows configured classic civilization bands") {
    Reset_();
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_PREWARP] = 105;
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_AVERAGE] = 80;
    antarans::fleet_config.growth_delay[antarans::ANTARAN_CIVILIZATION_ADVANCED] = 15;

    game::current_state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    DOCTEST_CHECK(antarans::Antaran_Delay() == 105);
    game::current_state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
    DOCTEST_CHECK(antarans::Antaran_Delay() == 80);
    game::current_state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    DOCTEST_CHECK(antarans::Antaran_Delay() == 15);
    game::current_state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_POST_WARP;
    DOCTEST_CHECK(antarans::Antaran_Delay() == 80);
}

DOCTEST_TEST_CASE("Antaran delay preserves unsigned word timing semantics") {
    Reset_();
    game::current_state.rules.starting_civilization_level =
        STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    antarans::fleet_config.growth_delay[
        antarans::ANTARAN_CIVILIZATION_PREWARP] = 65535;
    antarans::fleet_config.resource_growth.frequency = 25;

    DOCTEST_CHECK(antarans::Antaran_Delay() == 65535);

    game::current_state.stardate = 35024;
    auto& fleet = game::current_state.antarans;
    antarans::Increment_Antaran_Resource_Level(fleet);
    DOCTEST_CHECK(fleet.resource_offensive == 0);
    DOCTEST_CHECK(fleet.resource_defensive == 0);

    game::current_state.stardate = 35000 + 65535 + 25;
    antarans::Increment_Antaran_Resource_Level(fleet);
    DOCTEST_CHECK(fleet.resource_offensive == 1);
    DOCTEST_CHECK(fleet.resource_defensive == 1);

    game::current_state.stardate = 35101;
    fleet.resource_defensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::fleet_config.ship_limit.defensive[antarans::ANTARAN_SHIP_RAIDER] = 1;
    antarans::Build_Antaran_Ships(fleet, false);
    DOCTEST_CHECK(fleet.defensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 1);
}

DOCTEST_TEST_CASE("Antaran resource growth uses independent configured fleet multipliers") {
    Reset_();
    game::current_state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    antarans::fleet_config.resource_growth.frequency = 10;
    antarans::fleet_config.resource_growth.offensive_multiplier[
        antarans::ANTARAN_DIFFICULTY_NORMAL] = 200;
    antarans::fleet_config.resource_growth.defensive_multiplier[
        antarans::ANTARAN_DIFFICULTY_NORMAL] = 100;
    game::current_state.stardate = 35010;

    auto& fleet = game::current_state.antarans;
    antarans::Increment_Antaran_Resource_Level(fleet);

    DOCTEST_CHECK(fleet.resource_offensive == 2);
    DOCTEST_CHECK(fleet.resource_defensive == 1);
}

DOCTEST_TEST_CASE("Antaran retirement uses direct normal limits and independent divisors") {
    Reset_();
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_RAIDER]
        .normal_turn_limit = 80;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_RAIDER]
        .divisor[antarans::ANTARAN_DIFFICULTY_HARD] = 250;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_MARAUDER]
        .normal_turn_limit = 120;
    antarans::fleet_config.retirement[antarans::ANTARAN_RETIREMENT_MARAUDER]
        .divisor[antarans::ANTARAN_DIFFICULTY_IMPOSSIBLE] = 400;

    DOCTEST_CHECK(antarans::No_Small_Ships_After_N_Turns() == 80);
    DOCTEST_CHECK(antarans::No_Medium_Ships_After_N_Turns() == 120);

    game::current_state.rules.game_difficulty = GAME_DIFFICULTY_HARD;
    DOCTEST_CHECK(antarans::No_Small_Ships_After_N_Turns() == 50);
    game::current_state.rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;
    DOCTEST_CHECK(antarans::No_Medium_Ships_After_N_Turns() == 50);
}

DOCTEST_TEST_CASE("Antaran force values derive Titan discounts from configured base costs") {
    Reset_();
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER] = 10;
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER] = 30;
    auto& live = game::current_state.antarans;
    live.defensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 2;
    live.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 3;
    const auto detached = std::make_unique<game::s_game_state>(game::current_state);
    detached->antarans.offensive_titan_built = 1;

    DOCTEST_CHECK(antarans::Antaran_Defensive_Force(live) == 20);
    DOCTEST_CHECK(antarans::Antaran_Offensive_Force(live) == 90);
    DOCTEST_CHECK(antarans::Antaran_Defensive_Force(detached->antarans) == 18);
    DOCTEST_CHECK(antarans::Antaran_Offensive_Force(detached->antarans) == 81);
}

DOCTEST_TEST_CASE("Antaran exhausted offensive limits remain disabled after losses") {
    Reset_();
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_RAIDER] = 1;
    auto detached = std::make_unique<game::s_game_state>();
    auto& fleet = detached->antarans;
    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::Build_Antaran_Ships(fleet, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 1);
    DOCTEST_CHECK(
        (fleet.offensive_limit_exhausted_mask &
         (1u << antarans::ANTARAN_SHIP_RAIDER)) != 0);

    fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 0;
    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER];
    antarans::Build_Antaran_Ships(fleet, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] == 0);
    DOCTEST_CHECK(game::current_state.antarans == game::s_antaran_progression{});
}

DOCTEST_TEST_CASE("Defensive Antaran construction can exhaust offensive limits") {
    Reset_();
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_RAIDER] = 0;
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_MARAUDER] = 0;
    antarans::fleet_config.ship_limit.offensive[antarans::ANTARAN_SHIP_INTRUDER] = 3;
    antarans::fleet_config.ship_limit.defensive[antarans::ANTARAN_SHIP_INTRUDER] = 3;

    auto& fleet = game::current_state.antarans;
    fleet.resource_defensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER];
    fleet.defensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 2;
    antarans::Build_Antaran_Ships(fleet, false);

    DOCTEST_CHECK(fleet.defensive_ships[antarans::ANTARAN_SHIP_INTRUDER] == 3);
    DOCTEST_CHECK(
        (fleet.offensive_limit_exhausted_mask &
         (1u << antarans::ANTARAN_SHIP_INTRUDER)) != 0);

    fleet.resource_offensive = antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_INTRUDER];
    fleet.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] = 2;
    antarans::Build_Antaran_Ships(fleet, true);

    DOCTEST_CHECK(fleet.offensive_ships[antarans::ANTARAN_SHIP_INTRUDER] == 2);
}

DOCTEST_TEST_CASE("Antaran attack eligibility uses the configured offensive force shift") {
    Reset_();
    antarans::fleet_config.attack.roll_range = 1;
    antarans::fleet_config.ship_cost[antarans::ANTARAN_SHIP_RAIDER] = 10;
    auto& fleet = game::current_state.antarans;
    fleet.offensive_ships[antarans::ANTARAN_SHIP_RAIDER] = 1;
    fleet.resource_defensive = 1;

    antarans::fleet_config.attack.minimum_offensive_force_shift = 0;
    DOCTEST_CHECK_FALSE(antarans::Antarans_Should_Attack(fleet));

    antarans::fleet_config.attack.minimum_offensive_force_shift = 1;
    DOCTEST_CHECK(antarans::Antarans_Should_Attack(fleet));
}