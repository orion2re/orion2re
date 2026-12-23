#include "pch.h"
#include "../fixtures/game_state.h"

#include "doctest/doctest.h"

namespace {
    struct s_colony_keys {
        game::id_star star;
        game::id_planet planet;
        game::id_colony colony;
    };

    s_colony_keys Add_Colony_(game::s_game_state& state, game::id_player owner) {
        const auto star = game::Create_Star(state);
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = 1});
        DOCTEST_REQUIRE(colony);
        state.planets.at(*planet).colony_id = *colony;
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        state.stars.at(*star).has_colony.set(owner);
        return {*star, *planet, *colony};
    }

    s_message Colony_Notice_(game::id_planet planet, MSG_COLONY_SUBTYPE subtype) {
        s_MSG msg{};
        msg.msg_type = MSG_TYPE_COLONY;
        msg.u.colony.planet_id = planet;
        msg.u.colony.subtype = subtype;
        return s_message(msg);
    }

    s_message Anomaly_Notice_(game::id_star star) {
        s_MSG msg{};
        msg.msg_type = MSG_TYPE_ANOMALY;
        msg.u.anomaly.destination = {game::e_star_destination::star, star};
        return s_message(msg);
    }
}

DOCTEST_TEST_CASE("ongoing event notices use the supplied world and preserve recipient order") {
    test::s_game_state fixture;
    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 2;
    first->next_star_id = 70000;
    first->next_planet_id = 71000;
    first->next_colony_id = 72000;
    const auto a = Add_Colony_(*first, game::id_player{0});
    const auto b = Add_Colony_(*first, game::id_player{0});
    first->first_message[0] = 3;
    first->first_message[1] = 20;
    first->message_capacity[0] = first->message_capacity[1] = 8;
    auto& events = first->events.records;
    events[EVENT_HYPERSPACE_FLUX].status = 2;
    events[EVENT_COMET] = {.status = 2, .colony_target = a.colony};
    events[EVENT_PLAGUE] = {.status = 6, .colony_target = b.colony};
    events[EVENT_POPULATION_BOOM] = {.status = 4, .colony_target = b.colony};
    events[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = b.star};

    auto second = std::make_unique<game::s_game_state>(*first);
    second->colonies.at(a.colony).owner = game::id_player{1};
    second->stars.at(a.star).has_colony = game::player_bitmap::From_Byte(2);
    second->first_message[1] = 30;
    second->events.records = {};
    second->events.records[EVENT_PLAGUE] = {.status = 2, .colony_target = a.colony};
    second->events.records[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = a.star};
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    auto& live = game::current_state;
    live = *first;
    live.events.records = {};
    const auto live_before = std::make_unique<game::s_game_state>(live);

    auto expected_first = std::make_unique<game::s_game_state>(*first);
    s_MSG flux{};
    flux.msg_type = MSG_TYPE_HYPERSPACE_FLUX;
    expected_first->messages[3] = expected_first->messages[20] = s_message(flux);
    expected_first->messages[4] = Colony_Notice_(a.planet, MSG_COLONY_SUBTYPE_COMET);
    expected_first->messages[5] = Colony_Notice_(b.planet, MSG_COLONY_SUBTYPE_PLAGUE);
    expected_first->messages[6] = Colony_Notice_(b.planet, MSG_COLONY_SUBTYPE_POPULATION_BOOM);
    expected_first->messages[7] = expected_first->messages[21] = Anomaly_Notice_(b.star);
    expected_first->message_count[0] = 5;
    expected_first->message_count[1] = 2;

    MSG_::Add_Ongoing_Event_Msgs(*first);

    DOCTEST_CHECK(*first == *expected_first);
    DOCTEST_CHECK(*second == *second_before);
    DOCTEST_CHECK(live == *live_before);

    auto expected_second = std::make_unique<game::s_game_state>(*second);
    expected_second->messages[30] = Colony_Notice_(a.planet, MSG_COLONY_SUBTYPE_PLAGUE);
    expected_second->messages[3] = expected_second->messages[31] = Anomaly_Notice_(a.star);
    expected_second->message_count[0] = 1;
    expected_second->message_count[1] = 2;

    MSG_::Add_Ongoing_Event_Msgs(*second);

    DOCTEST_CHECK(*second == *expected_second);
    DOCTEST_CHECK(*first == *expected_first);
    DOCTEST_CHECK(live == *live_before);
}
