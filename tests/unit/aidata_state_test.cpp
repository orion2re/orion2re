#include "pch.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

#include "doctest/doctest.h"


DOCTEST_TEST_CASE("AI workspaces own independent assessments and operation data") {
    AIDATA::s_state first;
    AIDATA::s_state second;
    AIDATA::Begin_Turn(first, 35010);
    AIDATA::Begin_Turn(second, 35020);

    first.ships[game::id_ship{1000000}].strengths[2] = 42;
    first.players[0].build.transports.additional_wanted = 3;
    first.players[0].refits.push_back({game::id_ship{7}, 100});
    first.players[0].movement.flee_stars[game::id_star{900000}][AIDATA::LAST_FORECAST_TURN] = 1;
    first.combat_ships.push_back(game::id_ship{7});

    DOCTEST_CHECK(second.ships.empty());
    DOCTEST_CHECK(second.players[0].build.transports.additional_wanted == 0);
    DOCTEST_CHECK(second.players[0].refits.empty());
    DOCTEST_CHECK(second.players[0].movement.flee_stars.empty());
    DOCTEST_CHECK(second.combat_ships.empty());
    DOCTEST_CHECK(first.ships.size() == 1);
    DOCTEST_CHECK(first.players[0].movement.flee_stars.size() == 1);

    AIDATA::Complete_Turn(first);
    DOCTEST_CHECK(first.complete);
    DOCTEST_CHECK_FALSE(second.complete);
    DOCTEST_CHECK(first.ships.at(game::id_ship{1000000}).strengths[2] == 42);

    AIDATA::Begin_Turn(first, 35030);
    DOCTEST_CHECK(first.initialized);
    DOCTEST_CHECK_FALSE(first.complete);
    DOCTEST_CHECK(first.ships.empty());
    DOCTEST_CHECK(first.players[0].refits.empty());
    DOCTEST_CHECK(first.players[0].movement.flee_stars.empty());
    DOCTEST_CHECK(first.stardate == 35030);
    DOCTEST_CHECK(second.stardate == 35020);

    AIDATA::Reset(first);
    DOCTEST_CHECK_FALSE(first.initialized);
}

DOCTEST_TEST_CASE("AI forecast tables share the same turn horizon") {
    AIDATA::s_star_assessment star;
    AIDATA::s_movement_workspace movement;
    DOCTEST_CHECK(std::size(star.enroute_ships[0]) == AIDATA::FORECAST_TURN_COUNT);
    DOCTEST_CHECK(std::size(star.enroute_strengths[0][0]) == AIDATA::FORECAST_TURN_COUNT);
    DOCTEST_CHECK(std::size(star.possible_strengths[0][0]) == AIDATA::FORECAST_TURN_COUNT);
    DOCTEST_CHECK(std::size(star.enroute_human_ships) == AIDATA::FORECAST_TURN_COUNT);
    DOCTEST_CHECK(movement.flee_stars[game::id_star{0}].size() == AIDATA::FORECAST_TURN_COUNT);
    AIMOVE::s_interception_target interception{};
    DOCTEST_CHECK(std::size(interception.strengths) == AIDATA::FORECAST_TURN_COUNT);
}

DOCTEST_TEST_CASE("route cache keys preserve full object IDs and lookup does not insert") {
    AIDATA::s_route_cache routes;
    const uint32_t source = 0xf0000000u;
    const uint32_t destination = 0xe0000000u;
    DOCTEST_CHECK_FALSE(AIDATA::N_Turns_From_To(&routes, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, game::id_player{3}));
    DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To(&routes, game::id_ship{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}));
    DOCTEST_CHECK(routes.direct.rows.empty());
    DOCTEST_CHECK(routes.ship_direct.rows.empty());

    routes.direct.Store(game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, game::id_player{3}, 9);
    routes.direct.Store(game::id_star{static_cast<uint32_t>(destination)}, game::id_star{static_cast<uint32_t>(source)}, game::id_player{3}, UINT8_MAX);
    routes.ship_direct.Store(game::id_ship{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, 6);
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&routes, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, game::id_player{3}) == 9);
    DOCTEST_CHECK_FALSE(AIDATA::N_Turns_From_To(&routes, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, game::id_player{2}));
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&routes, game::id_star{static_cast<uint32_t>(destination)}, game::id_star{static_cast<uint32_t>(source)}, game::id_player{3}) == UINT8_MAX);
    DOCTEST_CHECK(AIDATA::Ship_N_Turns_To(&routes, game::id_ship{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}) == 6);
    DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To(&routes, game::id_ship{static_cast<uint32_t>(destination)}, game::id_star{static_cast<uint32_t>(source)}));
    DOCTEST_CHECK(routes.direct.rows.size() == 2);
    DOCTEST_CHECK(routes.direct.destinations.size() == 2);
    DOCTEST_CHECK(routes.ship_direct.rows.size() == 1);
    DOCTEST_CHECK(routes.ship_direct.destinations.size() == 1);

    DOCTEST_CHECK(routes.intermediate.empty());
    routes.intermediate.emplace(AIDATA::s_route_key{game::id_player{3}, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}}, AIDATA::s_route_choices{});
    DOCTEST_REQUIRE(routes.intermediate.size() == 1);
    auto& intermediate = routes.intermediate.begin()->second;
    DOCTEST_CHECK_FALSE(intermediate.normal);
    DOCTEST_CHECK_FALSE(intermediate.extended);
    intermediate.normal = AIDATA::s_route{game::id_star{static_cast<uint32_t>(destination)}, 6};
    DOCTEST_CHECK(intermediate.normal->next_star == game::id_star{static_cast<uint32_t>(destination)});

    routes.Clear();
    DOCTEST_CHECK(routes.direct.rows.empty());
    DOCTEST_CHECK(routes.intermediate.empty());
    DOCTEST_CHECK(routes.ship_direct.rows.empty());
}

DOCTEST_TEST_CASE("AI entity lookup does not alias deleted IDs or grow with ID high water") {
    AIDATA::s_state ai;
    ai.ships[game::id_ship{1}].refit_desirability = 50;
    ai.ships.erase(game::id_ship{1});
    ai.ships[game::id_ship{2000000000}].refit_desirability = 70;
    DOCTEST_CHECK(ai.ships.find(game::id_ship{1}) == ai.ships.end());
    DOCTEST_CHECK(ai.ships.size() == 1);
    DOCTEST_CHECK(ai.ships.at(game::id_ship{2000000000}).refit_desirability == 70);
    ai.combat_ships.push_back(game::id_ship{2000000000});
    ai.players[0].refits.push_back({game::id_ship{2000000000}, 70});
    DOCTEST_CHECK(ai.combat_ships[0] == game::id_ship{2000000000});
    DOCTEST_CHECK(ai.players[0].refits[0].ship_id == game::id_ship{2000000000});

    DOCTEST_CHECK(ai.players[0].Find_Combat_Ships(game::id_star{2000000000}) == nullptr);
    DOCTEST_CHECK(ai.players[0].combat_ship_groups.empty());
    ai.players[0].combat_ship_groups.emplace(game::id_star{2000000000}, AIDATA::s_combat_ship_group{4, 5});
    DOCTEST_REQUIRE(ai.players[0].Find_Combat_Ships(game::id_star{2000000000}));
    DOCTEST_CHECK(ai.players[0].Find_Combat_Ships(game::id_star{2000000000})->next == 4);
    DOCTEST_CHECK(ai.players[0].combat_ship_groups.size() == 1);
}

DOCTEST_TEST_CASE("dense route rows use compact offsets for sparse IDs") {
    AIDATA::s_route_cache routes;
    for (uint32_t source = 0; source < 32; ++source) {
        for (uint32_t destination = 0; destination < 32; ++destination) {
            routes.direct.Store(game::id_star{static_cast<uint32_t>(1000000000u + source * 1000)},
                game::id_star{static_cast<uint32_t>(2000000000u + destination * 1000)},
                game::id_player{7},
                (uint8_t)destination);
        }
    }
    DOCTEST_CHECK(routes.direct.rows.size() == 32);
    DOCTEST_CHECK(routes.direct.destinations.size() == 32);
    uint32_t cells = 0;
    for (const auto& row : routes.direct.rows) cells += (uint32_t)row.turns.size();
    DOCTEST_CHECK(cells == 32 * 32);
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&routes, game::id_star{1000001000u}, game::id_star{2000031000u}, game::id_player{7}) == 31);
    DOCTEST_CHECK_FALSE(AIDATA::N_Turns_From_To(&routes, game::id_star{1000001000u}, game::id_star{2000031000u}, game::id_player{6}));
}

DOCTEST_TEST_CASE("route availability does not reserve a duration or object ID") {
    AIDATA::s_route_cache routes;
    routes.direct.Store(game::id_star{0}, game::id_star{UINT32_MAX}, game::id_player{0}, UINT8_MAX);
    routes.direct.Store(game::id_star{UINT32_MAX}, game::id_star{0}, game::id_player{0}, 0);
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&routes, game::id_star{0}, game::id_star{UINT32_MAX}, game::id_player{0}) == UINT8_MAX);
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&routes, game::id_star{UINT32_MAX}, game::id_star{0}, game::id_player{0}) == 0);
    DOCTEST_CHECK_FALSE(AIDATA::N_Turns_From_To(&routes, game::id_star{0}, game::id_star{0}, game::id_player{0}));
}

DOCTEST_TEST_CASE("legacy boundary conversions handle absence and narrowing explicitly") {
    DOCTEST_CHECK(AIDATA::Cache_Travel_Turns(0) == 0);
    DOCTEST_CHECK(AIDATA::Cache_Travel_Turns(254) == 254);
    DOCTEST_CHECK_FALSE(AIDATA::Cache_Travel_Turns(-1));
    DOCTEST_CHECK_FALSE(AIDATA::Cache_Travel_Turns(UINT8_MAX));
    DOCTEST_CHECK(AIDATA::Cache_Travel_Turns(256) == 0);
    DOCTEST_CHECK_FALSE(AIDATA::Cache_Travel_Turns(511));
}

DOCTEST_TEST_CASE("optional attack targets preserve entity ID zero") {
    AIMOVE::s_attack_info info{};
    DOCTEST_CHECK_FALSE(info.target_planet);
    info.target_planet = game::id_planet{0};
    DOCTEST_REQUIRE(info.target_planet);
    DOCTEST_CHECK(*info.target_planet == game::id_planet{0});
}

DOCTEST_TEST_CASE("direct route row availability survives growth across bitmap words") {
    AIDATA::s_direct_route_table<game::id_star> routes;
    routes.Store(game::id_star{0}, game::id_star{0}, game::id_player{0}, 1);
    for (uint32_t destination = 1; destination <= 128; ++destination) {
        routes.Store(game::id_star{1}, game::id_star{static_cast<uint32_t>(destination)}, game::id_player{0}, 2);
    }
    routes.Store(game::id_star{0}, game::id_star{128}, game::id_player{0}, 3);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 1);
    DOCTEST_CHECK_FALSE(routes.Find(game::id_star{0}, game::id_star{64}, game::id_player{0}));
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{128}, game::id_player{0}) == 3);
}

DOCTEST_TEST_CASE("resolved route rows retain availability and full-width sparse IDs") {
    AIDATA::s_direct_route_table<game::id_star> routes;
    routes.Store(game::id_star{UINT32_MAX}, game::id_star{0}, game::id_player{7}, 0);
    routes.Store(game::id_star{UINT32_MAX}, game::id_star{UINT32_MAX}, game::id_player{7}, UINT8_MAX);
    const auto row = routes.Find_Row_Index(game::id_star{UINT32_MAX}, game::id_player{7});
    DOCTEST_REQUIRE(row);
    DOCTEST_CHECK(routes.Find_Cell(row, routes.Find_Destination(game::id_star{0})) == 0);
    DOCTEST_CHECK(routes.Find_Cell(row, routes.Find_Destination(game::id_star{UINT32_MAX})) == UINT8_MAX);
    DOCTEST_CHECK_FALSE(routes.Find_Cell(row, routes.Find_Destination(game::id_star{1234})));
    DOCTEST_CHECK_FALSE(routes.Find_Row_Index(game::id_star{UINT32_MAX}, game::id_player{6}));

    for (uint32_t id = 1; id <= 128; ++id) routes.Store(game::id_star{static_cast<uint32_t>(id)}, game::id_star{static_cast<uint32_t>(id)}, game::id_player{7}, 2);
    routes.Store(game::id_star{UINT32_MAX}, game::id_star{128}, game::id_player{7}, 3);
    DOCTEST_CHECK(routes.Find_Cell(row, routes.Find_Destination(game::id_star{0})) == 0);
    DOCTEST_CHECK(routes.Find_Cell(row, routes.Find_Destination(game::id_star{UINT32_MAX})) == UINT8_MAX);
    DOCTEST_CHECK_FALSE(routes.Find_Cell(row, routes.Find_Destination(game::id_star{64})));
    DOCTEST_CHECK(routes.Find_Cell(row, routes.Find_Destination(game::id_star{128})) == 3);
}

DOCTEST_TEST_CASE("owned route indices stay bounded and follow growth, copying and clearing") {
    AIDATA::s_direct_route_table<game::id_star> routes;
    routes.Store(game::id_star{0}, game::id_star{0}, game::id_player{0}, 0);
    routes.Store(game::id_star{UINT32_MAX}, game::id_star{UINT32_MAX}, game::id_player{7}, UINT8_MAX);
    routes.Prepare_Live_Indices(3, 1);
    DOCTEST_CHECK(routes.live_destinations.size() == 3);
    DOCTEST_REQUIRE(routes.live_rows.size() == 1);
    DOCTEST_CHECK(routes.live_rows[0].size() == 3);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 0);
    DOCTEST_CHECK(routes.Find(game::id_star{UINT32_MAX}, game::id_star{UINT32_MAX}, game::id_player{7}) == UINT8_MAX);
    DOCTEST_CHECK_FALSE(routes.Find_Row_Index(game::id_star{1}, game::id_player{0}));
    DOCTEST_CHECK_FALSE(routes.Find_Destination(game::id_star{1}));
    DOCTEST_CHECK(routes.rows.size() == 2);
    DOCTEST_CHECK(routes.destinations.size() == 2);

    auto copy = routes;
    copy.Store(game::id_star{0}, game::id_star{0}, game::id_player{0}, 9);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 0);
    DOCTEST_CHECK(copy.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 9);
    routes.Store(game::id_star{0}, game::id_star{1}, game::id_player{0}, 2);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{1}, game::id_player{0}) == 2);
    DOCTEST_CHECK(copy.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 9);
    for (uint32_t id = 3; id < 128; ++id) routes.Store(game::id_star{static_cast<uint32_t>(id)}, game::id_star{static_cast<uint32_t>(id)}, game::id_player{0}, 4);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 0);
    DOCTEST_CHECK(routes.Find(game::id_star{0}, game::id_star{1}, game::id_player{0}) == 2);
    auto moved = std::move(copy);
    DOCTEST_CHECK(moved.Find(game::id_star{0}, game::id_star{0}, game::id_player{0}) == 9);
    DOCTEST_CHECK(moved.Find(game::id_star{UINT32_MAX}, game::id_star{UINT32_MAX}, game::id_player{7}) == UINT8_MAX);

    routes.Clear();
    routes.Store(game::id_star{2}, game::id_star{2}, game::id_player{0}, 3);
    routes.Prepare_Live_Indices(3, 1);
    DOCTEST_CHECK_FALSE(routes.Find_Row_Index(game::id_star{0}, game::id_player{0}));
    DOCTEST_CHECK_FALSE(routes.Find_Destination(game::id_star{0}));
    DOCTEST_CHECK(routes.Find(game::id_star{2}, game::id_star{2}, game::id_player{0}) == 3);
}
