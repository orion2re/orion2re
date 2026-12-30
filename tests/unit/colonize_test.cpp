#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/colonize.h"

// Game records are packed, so their members may be misaligned. Assertions
// on them use double parentheses so doctest compares the values directly
// instead of binding references to the packed members.

namespace TEST_COLONIZE {
    extern s_MSG last_msg;
    extern int16_t last_msg_player;
    extern int msg_count;

    void Reset_();
    extern uint32_t planet_worth;
}

DOCTEST_TEST_CASE("founding in a supplied world links both records without changing the live roster") {
    TEST_COLONIZE::Reset_();
    auto& live = game::current_state;
    const game::id_player owner{0};
    auto& star = test_stars::Record(0);
    auto& planet = test_planets::Record(0);
    star.orbit_planet_ids[0] = planet.id;
    planet.star_id = star.id;
    planet.planet_type = PLANET_TYPE_PLANET;
    planet.colony_id = game::NO_COLONY;
    const auto site = planet.id;
    auto game_owner = std::make_unique<game::s_game>();
    auto* draft = &game_owner->world;
    *draft = live;
    const game::id_colony reserved{70000};
    draft->colony_reservations[owner.id] = {reserved};
    const auto initial = std::make_unique<game::s_game_state>(live);
    DOCTEST_REQUIRE(COLONIZE::Found_Settlement(*game_owner, site, owner, false));
    DOCTEST_CHECK(draft->planets.at(site).colony_id == reserved);
    DOCTEST_REQUIRE(draft->colonies.contains(reserved));
    DOCTEST_CHECK(draft->colonies.at(reserved).planet_id == site);
    DOCTEST_CHECK(draft->colonies.at(reserved).owner == owner);
    DOCTEST_CHECK(live == *initial);
}

DOCTEST_TEST_CASE("AI spends a colony ship even if the legacy save omitted its reservation") {
    TEST_COLONIZE::Reset_();
    auto& state = game::current_state;
    state.colony_reservations[0].clear();
    TEST_COLONIZE::planet_worth = 1;
    auto& star = test_stars::Record(0);
    star.orbit_planet_ids[0] = game::id_planet{0};
    auto& planet = test_planets::Record(0);
    planet.star_id = star.id;
    planet.planet_type = PLANET_TYPE_PLANET;
    planet.colony_id = game::NO_COLONY;
    auto& ship = test_ships::Rows(state)[0];
    ship.owner = game::owner_slot{0};
    ship.d.ship_type = SHIP_TYPE_COLONY;
    ship.position.Set({game::e_ship_location::at_star, star.id});

    COLONIZE::Find_Colonize_Players(game::current_state);
    DOCTEST_REQUIRE(star.colonize_player == game::owner_slot{0});
    COLONIZE::AI_Colonize(game::current_game, game::id_player{0});
    DOCTEST_CHECK(planet.colony_id == game::NO_COLONY);
    DOCTEST_CHECK(ship.status == 5);
    COLONIZE::Find_Colonize_Players(game::current_state);
    DOCTEST_CHECK(star.colonize_player == game::NO_OWNER);
}

DOCTEST_TEST_CASE("scrapping a colony base refunds half its cost and posts the scrapped message") {
    TEST_COLONIZE::Reset_();
    auto& state = game::current_state;
    state.player_count = 2;
    auto& colony = test_colonies::Record(0);
    colony.owner = game::id_player{1};
    colony.planet_id = game::id_planet{70003};
    colony.buildings[BUILDING_COLONY_BASE] = 1;
    state.players[1].bc = 10;
    TECHDATA::buildings[BUILDING_COLONY_BASE].cost = 200;

    COLONIZE::Scrap_Colony_Base(state, colony);

    DOCTEST_CHECK((colony.buildings[BUILDING_COLONY_BASE] == 0));
    DOCTEST_CHECK((state.players[1].bc == 110));
    DOCTEST_CHECK(TEST_COLONIZE::msg_count == 1);
    DOCTEST_CHECK(TEST_COLONIZE::last_msg_player == 1);
    const s_MSG& msg = TEST_COLONIZE::last_msg;
    DOCTEST_CHECK((msg.msg_type == MSG_TYPE_COLONY));
    DOCTEST_CHECK((msg.u.colony.subtype == MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED));
    DOCTEST_CHECK((msg.u.colony.planet_id == colony.planet_id));
    DOCTEST_CHECK((msg.u.colony.c.scrap.building_id == BUILDING_COLONY_BASE));
    DOCTEST_CHECK((msg.u.colony.c.scrap.refund_bc == 100));
}

DOCTEST_TEST_CASE("a colony base with no planet left at its star is scrapped with a message") {
    TEST_COLONIZE::Reset_();
    auto& state = game::current_state;
    ship_slots::Resize(state, 0);
    auto& star = test_stars::Record(0);
    auto& planet = test_planets::Record(0);
    auto& colony = test_colonies::Record(0);
    star.orbit_planet_ids[0] = planet.id;
    planet.star_id = star.id;
    planet.planet_type = PLANET_TYPE_PLANET;
    planet.colony_id = colony.id;
    colony.owner = game::id_player{0};
    colony.planet_id = planet.id;
    colony.buildings[BUILDING_COLONY_BASE] = 1;
    TECHDATA::buildings[BUILDING_COLONY_BASE].cost = 100;

    COLONIZE::Find_Colonize_Players(game::current_state);

    DOCTEST_CHECK((colony.buildings[BUILDING_COLONY_BASE] == 0));
    DOCTEST_CHECK((state.players[0].bc == 50));
    DOCTEST_CHECK(TEST_COLONIZE::msg_count == 1);
}

DOCTEST_TEST_CASE("same-owner outpost ship does not suppress colony ship priority") {
    TEST_COLONIZE::Reset_();

    test_stars::Record(0).orbit_planet_ids[0] = game::id_planet{0};
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(0).colony_id = game::id_colony{0};
    test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Record(0).planet_id = game::id_planet{0};
    test_colonies::Record(0).outpost_flag = 1;

    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[0].position.Set(legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, -1));
    test_ships::Rows(game::current_state)[0].d.ship_type = SHIP_TYPE_OUTPOST;
    test_ships::Rows(game::current_state)[1].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[1].position.Set(legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, -1));
    test_ships::Rows(game::current_state)[1].d.ship_type = SHIP_TYPE_COLONY;

    COLONIZE::Find_Colonize_Players(game::current_state);

    DOCTEST_CHECK((factions::Legacy_Code(test_stars::Record(0).colonize_player) == 0));
}

DOCTEST_TEST_CASE("same-owner outpost ship does not suppress colony base priority") {
    TEST_COLONIZE::Reset_();

    ship_slots::Resize(game::current_state, 1);

    test_stars::Record(0).orbit_planet_ids[0] = game::id_planet{0};
    test_stars::Record(0).orbit_planet_ids[1] = game::id_planet{1};

    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(0).colony_id = game::id_colony{0};
    test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Record(0).planet_id = game::id_planet{0};
    test_colonies::Record(0).buildings[BUILDING_COLONY_BASE] = 1;

    test_planets::Record(1).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(1).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(1).colony_id = game::id_colony{1};
    test_colonies::Record(1).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Record(1).planet_id = game::id_planet{1};
    test_colonies::Record(1).outpost_flag = 1;

    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[0].position.Set(legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, -1));
    test_ships::Rows(game::current_state)[0].d.ship_type = SHIP_TYPE_OUTPOST;

    TECHDATA::buildings[BUILDING_COLONY_BASE].cost = 100;

    COLONIZE::Find_Colonize_Players(game::current_state);

    DOCTEST_CHECK((factions::Legacy_Code(test_stars::Record(0).colonize_player) == 0));
    DOCTEST_CHECK((test_colonies::Record(0).buildings[BUILDING_COLONY_BASE] == 1));
    DOCTEST_CHECK((game::current_state.players[0].bc == 0));
}

DOCTEST_TEST_CASE("outpost on non-planet body uses barren climate") {
    TEST_COLONIZE::Reset_();

    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).planet_type = PLANET_TYPE_ASTEROID;
    test_planets::Record(0).climate = PLANET_CLIMATE_GAIA;

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, true);

    DOCTEST_CHECK((test_colonies::Record(0).climate == PLANET_CLIMATE_BARREN));
}

DOCTEST_TEST_CASE("outpost on planet preserves planet climate") {
    TEST_COLONIZE::Reset_();

    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(0).climate = PLANET_CLIMATE_OCEAN;

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, true);

    DOCTEST_CHECK((test_colonies::Record(0).climate == PLANET_CLIMATE_OCEAN));
}

DOCTEST_TEST_CASE("outpost founding consumes a reserved key below the high-water mark") {
    TEST_COLONIZE::Reset_();
    auto& state = game::current_state;
    constexpr game::id_planet site{0};
    constexpr game::id_colony reserved{79998};
    test_planets::Record(site.id).star_id = game::id_star{static_cast<uint32_t>(0)};
    state.next_colony_id = 80001;
    state.colony_reservations[0] = {reserved, game::id_colony{80002}};

    DOCTEST_REQUIRE(COLONIZE::Found_Settlement(game::current_game, site, game::id_player{0}, true));
    DOCTEST_CHECK(state.planets.at(site).colony_id == reserved);
    DOCTEST_CHECK(state.colonies.at(reserved).outpost_flag == 1);
    DOCTEST_CHECK(state.next_colony_id == 80001);
    DOCTEST_REQUIRE(state.colony_reservations[0].size() == 1);
    DOCTEST_CHECK(state.colony_reservations[0].front() == game::id_colony{80002});
}

DOCTEST_TEST_CASE("founding consumes the chosen ship key but not its row replacement") {
    for (const bool outpost : {false, true}) {
        TEST_COLONIZE::Reset_();
        auto& state = game::current_state;
        constexpr game::id_ship chosen{90000}, other{90001}, replacement{90002};
        constexpr game::id_star source{0};
        constexpr game::id_planet site{0};
        constexpr game::id_colony reserved{70000};
        state.next_ship_id = 90003;
        state.next_colony_id = 70001;
        state.colony_reservations[0] = {reserved};
        test_planets::Record(site.id).star_id = source;
        test_planets::Record(site.id).planet_type = PLANET_TYPE_PLANET;
        test_planets::Record(site.id).colony_id = game::NO_COLONY;

        s_ship_data ship{};
        ship.id = other;
        ship.position.Set({game::e_ship_location::at_star, source});
        ship.d.ship_type = outpost ? SHIP_TYPE_OUTPOST : SHIP_TYPE_COLONY;
        test_ships::Rows(state).Replace_Row(1, ship);
        ship.id = replacement;
        test_ships::Rows(state).Replace_Row(0, ship);

        DOCTEST_CHECK_FALSE(COLONIZE::Found_From_Ship(game::current_game, chosen, source, site, game::id_player{0}, outpost));
        DOCTEST_CHECK(state.planets.at(site).colony_id == game::NO_COLONY);
        DOCTEST_CHECK(state.colony_reservations[0] == std::vector{reserved});
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 0));

        test_ships::Rows(state).Set_Key_At_Row(0, chosen);
        test_ships::Rows(state).Swap_Rows(0, 1);
        DOCTEST_REQUIRE(COLONIZE::Found_From_Ship(game::current_game, chosen, source, site, game::id_player{0}, outpost));
        DOCTEST_CHECK(state.planets.at(site).colony_id == reserved);
        DOCTEST_CHECK((state.colonies.at(reserved).outpost_flag == outpost));
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 0));
        DOCTEST_CHECK((test_ships::Rows(state)[1].status == 5));
    }
}

DOCTEST_TEST_CASE("first colony after losing the homeworld becomes the new home") {
    TEST_COLONIZE::Reset_();
    game::current_state.players[0].home_planet_id = game::NO_PLANET;
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, false);

    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::id_planet{0});
}

DOCTEST_TEST_CASE("new outpost does not become the homeworld") {
    TEST_COLONIZE::Reset_();
    game::current_state.players[0].home_planet_id = game::NO_PLANET;
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, true);

    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::NO_PLANET);
}

DOCTEST_TEST_CASE("orbit queries and colony creation use a wide planet ID") {
    TEST_COLONIZE::Reset_();
    constexpr game::id_planet id{70000};
    test_planets::Set(id.id, {.colony_id = game::NO_COLONY, .star_id = game::id_star{static_cast<uint32_t>(0)}, .planet_type = PLANET_TYPE_PLANET});
    auto& star = test_stars::Record(0);
    star.orbit_planet_ids[0] = id;
    game::current_state.players[0].home_planet_id = game::NO_PLANET;

    DOCTEST_CHECK(COLONIZE::Star_N_Colonizable_Planets_For_Player(game::current_state, star, game::id_player{0}) == 1);
    DOCTEST_CHECK(COLONIZE::Star_N_Uncolonized_Planets(game::current_state, star) == 1);
    COLONIZE::Found_Settlement(game::current_game, id, game::id_player{0}, false);
    DOCTEST_CHECK(test_colonies::Record(0).planet_id == id);
    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == id);
    DOCTEST_CHECK(COLONIZE::Star_N_Uncolonized_Planets(game::current_state, star) == 0);
}

DOCTEST_TEST_CASE("first colony population uses the configured worker rule") {
    TEST_COLONIZE::Reset_();

    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).food_per_farmer = 2;

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, false);

    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_FARMER);

    TEST_COLONIZE::Reset_();
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).food_per_farmer = 2;
    COLONIZE::first_pop_to_production = 1;

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, game::id_player{0}, false);

    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_WORKER);
}

DOCTEST_TEST_CASE("founding rejects a player ID whose low bits name an existing player") {
    TEST_COLONIZE::Reset_();
    constexpr game::id_planet planet{0};
    auto& state = game::current_state;
    test_planets::Record(planet.id).star_id = game::id_star{0};
    const auto previous_colony = state.planets.at(planet).colony_id;
    const auto previous_reservations = state.colony_reservations[0];
    DOCTEST_CHECK_FALSE(COLONIZE::Found_Settlement(game::current_game, planet, game::id_player{65536}, false));
    DOCTEST_CHECK_FALSE(COLONIZE::Found_Settlement(game::current_game, planet, game::id_player{65536}, true));
    DOCTEST_CHECK(state.planets.at(planet).colony_id == previous_colony);
    DOCTEST_CHECK(state.colony_reservations[0] == previous_reservations);
}

DOCTEST_TEST_CASE("online founding uses a creation allowance rather than a reserved colony ID") {
    TEST_COLONIZE::Reset_();
    auto& state = game::current_state;
    state.player_count = 2;
    constexpr game::id_ship hull{90001};
    constexpr game::id_star star{0};
    constexpr game::id_planet site{0};
    test_planets::Record(site.id).star_id = star;
    test_planets::Record(site.id).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(site.id).colony_id = game::NO_COLONY;
    test_stars::Record(star.id).colonize_player = game::owner_slot{1};
    s_ship_data ship{};
    ship.id = hull;
    ship.owner = game::owner_slot{1};
    ship.d.ship_type = SHIP_TYPE_OUTPOST;
    ship.position.Set({game::e_ship_location::at_star, star});
    test_ships::Rows(state).Replace_Row(0, ship);
    state.next_ship_id = hull.id + 1;
    state.next_colony_id = 70000;
    state.creation_budget.enabled = true;
    state.creation_budget.peer = game::id_player{1};
    state.creation_budget.colony_id_floor = state.next_colony_id;
    state.creation_budget.colonies[1] = 1;
    for (auto& queue : state.colony_reservations) queue.clear();
    bool valid = true;
    DOCTEST_SUBCASE("successful founding consumes the colony grant and releases the hull's capacity") {}
    DOCTEST_SUBCASE("exhaustion does not consume the colony ship") {
        state.creation_budget.colonies[1] = 0;
        valid = false;
    }
    DOCTEST_SUBCASE("a grant does not override another empire's colonization priority") {
        test_stars::Record(star.id).colonize_player = game::owner_slot{0};
        valid = false;
    }
    const auto before = std::make_unique<game::s_game_state>(state);
    DOCTEST_CHECK(COLONIZE::Found_From_Ship(game::current_game, hull, star, site, game::id_player{1}, true) == valid);
    if (!valid) {
        DOCTEST_CHECK(state == *before);
        return;
    }
    DOCTEST_CHECK(state.planets.at(site).colony_id == game::id_colony{70001});
    DOCTEST_CHECK(state.creation_budget.colonies[1] == 0);
    DOCTEST_CHECK(state.creation_budget.ships[1] == 1);
    DOCTEST_CHECK(state.ships.at(hull).status == 5);
    DOCTEST_CHECK(state.colony_reservations[1].empty());
    DOCTEST_CHECK_FALSE(COLONIZE::Found_From_Ship(game::current_game, hull, star, site, game::id_player{1}, true));
    DOCTEST_CHECK(state.creation_budget.ships[1] == 1);
}

DOCTEST_TEST_CASE("new colony populations use semantic identity and assignment fields") {
    TEST_COLONIZE::Reset_();
    constexpr game::id_player player{3};
    test_colonies::Record(0).allocated_to = player;
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).food_per_farmer = 2;
    test_planets::Record(0).planet_special = SYSTEM_SPECIAL_NATIVES;

    COLONIZE::Found_Settlement(game::current_game, game::id_planet{0}, player, false);

    DOCTEST_CHECK(POP::Group_Player(test_colonies::Record(0).pop[0]) == player);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].original_owner == player);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].assigned);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_FARMER);
    for (int index = 1; index < 4; ++index) {
        DOCTEST_CHECK(test_colonies::Record(0).pop[index].group == POP::RACE_NATIVE);
        DOCTEST_CHECK(POP::Group_Player(test_colonies::Record(0).pop[index]) == game::NO_PLAYER);
        DOCTEST_CHECK(test_colonies::Record(0).pop[index].original_owner == player);
        DOCTEST_CHECK(test_colonies::Record(0).pop[index].assigned);
        DOCTEST_CHECK(test_colonies::Record(0).pop[index].profession == POP::PROF_FARMER);
    }
}
