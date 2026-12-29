#include "pch.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/colony_pop_serialization.h"
#include "game/settler.h"
#include "game/settler_serialization.h"
#include "game/legacy_ids.h"

namespace TEST_SETTLER {
    void Reset_();
    void Set_Pop_Limit_(int32_t race_idx, int16_t pop_limit);
}

static void Add_Resident_Pops_(s_colony* colony, int32_t race_idx, int32_t pop_count) {
    for (int32_t i = 0; i < pop_count; ++i) {
        colony->pop[static_cast<uint8_t>(colony->n_pops)].group = static_cast<uint8_t>(race_idx);
        colony->n_pops++;
    }
}

static void Add_Inbound_Settler_(s_player* player, int32_t race_idx, int16_t dest_planet, uint8_t eta = 0) {
    player->settlers[player->settlers_freighted] = {
        .destination = game::id_planet{static_cast<uint32_t>(dest_planet)},
        .race = static_cast<uint8_t>(race_idx),
        .eta = eta,
    };
    player->settlers_freighted++;
}

static void Prepare_Interstar_Move_();

DOCTEST_TEST_CASE("enroute messages group only remaining settlers by player, destination and ETA") {
    TEST_SETTLER::Reset_();
    Prepare_Interstar_Move_();
    auto& world = game::current_state;
    world.player_count = 2;
    world.message_capacity[0] = world.message_capacity[1] = 8;
    world.first_message[1] = 8;
    Add_Inbound_Settler_(&world.players[0], 0, 0, 1);
    Add_Inbound_Settler_(&world.players[0], 0, 1, 2);
    Add_Inbound_Settler_(&world.players[0], 0, 0, 3);
    Add_Inbound_Settler_(&world.players[0], 0, 0, 2);
    Add_Inbound_Settler_(&world.players[0], 1, 0, 2);
    Add_Inbound_Settler_(&world.players[1], 1, 0, 2);

    SETTLER::Move_Settlers(game::current_state);
    SETTLER::Add_Enroute_Msgs(world);

    DOCTEST_REQUIRE(int(world.message_count[0]) == 4);
    DOCTEST_REQUIRE(int(world.message_count[1]) == 1);
    const auto arrived = world.messages[0].View();
    DOCTEST_REQUIRE(arrived.msg_type == MSG_TYPE_COLONY);
    DOCTEST_REQUIRE(arrived.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED);
    DOCTEST_CHECK(int(arrived.u.colony.c.settlers.settlers) == 1);
    const int16_t indices[] = {1, 2, 3, 8};
    const int16_t expected_planets[] = {0, 0, 1, 0};
    const uint8_t expected_etas[] = {1, 2, 1, 1};
    const uint16_t expected_counts[] = {2, 1, 1, 1};
    for (int i = 0; i < 4; ++i) {
        const auto msg = world.messages[indices[i]].View();
        DOCTEST_REQUIRE(msg.msg_type == MSG_TYPE_COLONY);
        DOCTEST_REQUIRE(msg.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE);
        DOCTEST_CHECK(msg.u.colony.planet_id.get() == game::id_planet{static_cast<uint32_t>(expected_planets[i])});
        DOCTEST_CHECK((msg.u.colony.c.settlers_enroute.count == expected_counts[i]));
        DOCTEST_CHECK(msg.u.colony.c.settlers_enroute.eta == expected_etas[i]);
    }
}

DOCTEST_TEST_CASE("settler turn processing keeps freight, arrivals, and notices in the supplied world") {
    TEST_SETTLER::Reset_();
    Prepare_Interstar_Move_();
    auto& live = game::current_state;
    const auto destination = game::id_planet{0};
    const auto colony_id = game::id_colony{0};
    auto& planet = live.planets.at(destination);
    planet.colony_id = colony_id;
    planet.max_population = 2; // The live colony has no room, despite the matching key.
    auto& player = live.players[0];
    Add_Inbound_Settler_(&player, 0, 0, 1);
    Add_Inbound_Settler_(&player, 0, 0, 2);
    player.settlers[1].source_colony = game::id_colony{1};
    live.first_message[0] = 2;
    live.message_capacity[0] = 4;
    auto open = std::make_unique<game::s_game_state>(live);
    auto blocked = std::make_unique<game::s_game_state>(live);
    open->planets.at(destination).max_population = 5;
    blocked->planets.at(destination).max_population = 5;
    blocked->stars.at(planet.star_id).blockaded.set_slot(0);
    blocked->first_message[0] = 10;
    const auto live_before = std::make_unique<game::s_game_state>(live);
    const auto blocked_before = std::make_unique<game::s_game_state>(*blocked);

    const auto advance = [&](game::s_game_state& state, bool blockaded, size_t first) {
        SETTLER::Move_Settlers(state);
        const auto& freight = state.players[0];
        DOCTEST_REQUIRE(freight.settlers_freighted == 1);
        DOCTEST_CHECK(int(freight.settlers[0].eta) == 1);
        DOCTEST_CHECK(freight.settlers[0].source_colony == game::NO_COLONY);
        DOCTEST_CHECK(int(state.colonies.at(colony_id).n_pops) == (blockaded ? 2 : 3));
        DOCTEST_REQUIRE(int(state.message_count[0]) == 1);
        const auto arrival = state.messages[first].View();
        DOCTEST_REQUIRE(arrival.msg_type == MSG_TYPE_COLONY);
        DOCTEST_REQUIRE(arrival.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED);
        DOCTEST_CHECK(arrival.u.colony.planet_id.get() == destination);
        DOCTEST_CHECK(int(arrival.u.colony.c.settlers.settlers) == 1);
        DOCTEST_CHECK(int(arrival.u.colony.c.settlers.over_limit) == 0);
        DOCTEST_CHECK(bool(arrival.u.colony.c.settlers.blockaded) == blockaded);

        SETTLER::Add_Enroute_Msgs(state);
        DOCTEST_REQUIRE(int(state.message_count[0]) == 2);
        const auto enroute = state.messages[first + 1].View();
        DOCTEST_REQUIRE(enroute.msg_type == MSG_TYPE_COLONY);
        DOCTEST_REQUIRE(enroute.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE);
        DOCTEST_CHECK(enroute.u.colony.planet_id.get() == destination);
        DOCTEST_CHECK(int(enroute.u.colony.c.settlers_enroute.count) == 1);
        DOCTEST_CHECK(int(enroute.u.colony.c.settlers_enroute.eta) == 1);
    };

    advance(*open, false, 2);
    DOCTEST_CHECK(*blocked == *blocked_before);
    DOCTEST_CHECK(live == *live_before);
    const auto open_after = std::make_unique<game::s_game_state>(*open);
    advance(*blocked, true, 10);
    DOCTEST_CHECK(*open == *open_after);
    DOCTEST_CHECK(live == *live_before);
}

static void Prepare_Interstar_Move_() {
    TEST_SETTLER::Set_Pop_Limit_(0, 42);

    test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Record(0).planet_id = game::id_planet{0};
    test_colonies::Record(0).n_pops = 2;
    test_colonies::Record(1).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Record(1).planet_id = game::id_planet{1};
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(1).star_id = game::id_star{static_cast<uint32_t>(1)};
    game::current_state.players[0].n_freighters = 10000;
}

DOCTEST_TEST_SUITE("settler population limits") {

DOCTEST_TEST_CASE("inbound settlers count only when scheduling another settler") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 5);

    s_colony* colony = &test_colonies::Record(0);
    colony->owner = legacy_world::Decode_Player_Slot(0);
    colony->planet_id = game::id_planet{0};
    Add_Resident_Pops_(colony, 0, 4);
    Add_Inbound_Settler_(&game::current_state.players[0], 0, SERIAL::Encode_Legacy_Planet_Reference(colony->planet_id));

    DOCTEST_CHECK(SETTLER::Room_For_Another(game::current_state, colony, 0, 0));
    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, colony, 0, 1));
}

DOCTEST_TEST_CASE("settlers heading elsewhere do not consume destination capacity") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 5);

    s_colony* colony = &test_colonies::Record(0);
    colony->owner = legacy_world::Decode_Player_Slot(0);
    colony->planet_id = game::id_planet{0};
    Add_Resident_Pops_(colony, 0, 4);
    Add_Inbound_Settler_(&game::current_state.players[0], 0, 1);

    DOCTEST_CHECK(SETTLER::Room_For_Another(game::current_state, colony, 0, 1));
}

DOCTEST_TEST_CASE("arrivals resolve existing planets and discard missing destinations") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 5);
    auto& player = game::current_state.players[0];
    test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
    test_planets::Record(0).colony_id = game::id_colony{0};
    Add_Inbound_Settler_(&player, 0, static_cast<int16_t>(game::current_state.planets.size()));
    Add_Inbound_Settler_(&player, 0, 0);
    player.settlers[0].eta = 1;
    player.settlers[1].eta = 1;

    SETTLER::Move_Settlers(game::current_state);

    DOCTEST_CHECK(player.settlers_freighted == 0);
    DOCTEST_CHECK(test_colonies::Record(0).n_pops == 1);
}

DOCTEST_TEST_CASE("actual freight arrival preserves the legacy population word") {
    TEST_SETTLER::Reset_();
    auto& colony = test_colonies::Record(0);
    colony.owner = game::id_player{2};
    for (int group : {7, 8, 9}) TEST_SETTLER::Set_Pop_Limit_(group, 42);

    // Classic settler words and the corresponding packed resident words.
    const uint32_t classic_freight[]{0x02070000, 0x01080000, 0x01090000};
    const uint32_t expected_resident[]{0x377, 0x288, 0x299};
    for (size_t i = 0; i < std::size(classic_freight); ++i) {
        colony.pop[i].conquered = true; // A reused entry must clear this flag.
        DOCTEST_REQUIRE(SETTLER::Add_Settler_To_Colony(game::current_state, SERIAL::Decode_Classic_Settler(classic_freight[i]), &colony));
        DOCTEST_CHECK(SERIAL::Encode_Colony_Pop(colony.pop[i]) == expected_resident[i]);
    }
}

DOCTEST_TEST_CASE("zero freight ETA still wraps to fifteen and a positive ETA counts down") {
    TEST_SETTLER::Reset_();
    auto& player = game::current_state.players[0];
    Add_Inbound_Settler_(&player, 0, 0);
    Add_Inbound_Settler_(&player, 0, 0);
    player.settlers[1].eta = 2;

    SETTLER::Move_Settlers(game::current_state);

    DOCTEST_REQUIRE(player.settlers_freighted == 2);
    DOCTEST_CHECK(player.settlers[0].eta == 15);
    DOCTEST_CHECK(player.settlers[1].eta == 1);
}

DOCTEST_TEST_CASE("freight capacity rejects nonresident group codes before indexing population tables") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 42);
    auto& colony = test_colonies::Record(0);
    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, &colony, -1, 0));
    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, &colony, 14, 0));
    Add_Resident_Pops_(&colony, 14, 1);
    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, &colony, 0, 0));
    DOCTEST_CHECK(colony.pop[0].group == 14);
}

DOCTEST_TEST_CASE("actual interstellar transfer copies population group and profession to freight") {
    TEST_SETTLER::Reset_();
    Prepare_Interstar_Move_();
    auto& source = test_colonies::Record(0);
    source.pop[0] = SERIAL::Decode_Colony_Pop(0x333);
    source.pop[1] = SERIAL::Decode_Colony_Pop(0x289);

    SETTLER::Settle_Pop(game::current_state, game::id_colony{0}, 0, game::id_colony{1});

    const auto& player = game::current_state.players[0];
    DOCTEST_REQUIRE(player.settlers_freighted == 1);
    DOCTEST_CHECK(player.settlers[0].race == 3);
    DOCTEST_CHECK(player.settlers[0].profession == POP::PROF_SCIENTIST);
    DOCTEST_REQUIRE(source.n_pops == 1);
    DOCTEST_CHECK(SERIAL::Encode_Colony_Pop(source.pop[0]) == 0x289);
}

DOCTEST_TEST_CASE("higher mixed-race limit blocks an additional lower-limit settler") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 5);
    TEST_SETTLER::Set_Pop_Limit_(1, 10);

    s_colony* colony = &test_colonies::Record(0);
    colony->owner = legacy_world::Decode_Player_Slot(0);
    colony->planet_id = game::id_planet{0};
    Add_Resident_Pops_(colony, 0, 4);
    Add_Resident_Pops_(colony, 1, 6);

    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, colony, 0, 1));
}

DOCTEST_TEST_CASE("absolute colony population limit remains 42") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 50);

    s_colony* colony = &test_colonies::Record(0);
    colony->owner = legacy_world::Decode_Player_Slot(0);
    colony->planet_id = game::id_planet{0};
    Add_Resident_Pops_(colony, 0, 42);

    DOCTEST_CHECK_FALSE(SETTLER::Room_For_Another(game::current_state, colony, 0, 0));
}

DOCTEST_TEST_CASE("configured freight capacity may exceed the classic limit") {
    TEST_SETTLER::Reset_();
    Prepare_Interstar_Move_();
    SETTLER::max_pop_freighted = 26;
    game::current_state.players[0].settlers_freighted = 25;

    s_settler_settle_result result = {};
    SETTLER::Pop_Tries_To_Settle(
            game::current_state, game::id_colony{0}, 0, game::id_colony{1}, &result);

    DOCTEST_CHECK(result.can_settle == 1);
    DOCTEST_CHECK(result.max_settlers_in_transit == 0);
}

DOCTEST_TEST_CASE("freight limit rejects counts at or above the configured maximum") {
    const uint16_t limits[] = {0, 2, 2};
    const int16_t counts[] = {0, 2, 3};

    for (int i = 0; i < 3; ++i) {
        TEST_SETTLER::Reset_();
        Prepare_Interstar_Move_();
        SETTLER::max_pop_freighted = limits[i];
        game::current_state.players[0].settlers_freighted = counts[i];

        s_settler_settle_result result = {};
        SETTLER::Pop_Tries_To_Settle(
                game::current_state, game::id_colony{0}, 0, game::id_colony{1}, &result);

        DOCTEST_CHECK(result.can_settle == 0);
        DOCTEST_CHECK(result.max_settlers_in_transit == 1);
    }
}

DOCTEST_TEST_CASE("last population transfer follows the configured policy") {
    TEST_SETTLER::Reset_();
    TEST_SETTLER::Set_Pop_Limit_(0, 42);

    s_colony* source = &test_colonies::Record(0);
    source->owner = legacy_world::Decode_Player_Slot(0);
    source->planet_id = game::id_planet{0};
    source->n_pops = 1;
    source->pop[0].group = 0;
    s_colony* destination = &test_colonies::Record(1);
    destination->owner = legacy_world::Decode_Player_Slot(0);
    destination->planet_id = game::id_planet{1};
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(1).star_id = game::id_star{static_cast<uint32_t>(0)};

    s_settler_settle_result result = {};
    SETTLER::Pop_Tries_To_Settle(game::current_state, game::id_colony{0}, 0, game::id_colony{1}, &result);
    DOCTEST_CHECK(result.only_one_pop_left == 1);
    DOCTEST_CHECK(result.can_settle == 0);

    SETTLER::allow_last_population_transfer = true;
    SETTLER::Pop_Tries_To_Settle(game::current_state, game::id_colony{0}, 0, game::id_colony{1}, &result);
    DOCTEST_REQUIRE(result.can_settle == 1);
    DOCTEST_CHECK(result.only_one_pop_left == 0);

    SETTLER::Settle_Pop(game::current_state, game::id_colony{0}, 0, game::id_colony{1});
    DOCTEST_CHECK(source->n_pops == 0);
    DOCTEST_CHECK(destination->n_pops == 1);

    SETTLER::allow_last_population_transfer = false;
}

}
