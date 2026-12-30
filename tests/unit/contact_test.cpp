#include "pch.h"
#include "../fixtures/game_state.h"

#include "doctest/doctest.h"

namespace {
    game::id_star Add_Colony_(game::s_game_state& world, game::id_player owner, int16_t x) {
        const auto star = game::Create_Star(world, {.x = x});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(world, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(world, {.owner = owner, .planet_id = *planet, .n_pops = 1});
        DOCTEST_REQUIRE(colony);
        world.planets.at(*planet).colony_id = *colony;
        world.stars.at(*star).orbit_planet_ids[0] = *planet;
        world.stars.at(*star).has_colony.set(owner);
        return *star;
    }
}

DOCTEST_TEST_CASE("contact recomputation uses its own geometry and recalls only its own spies") {
    constexpr game::id_player a{0};
    constexpr game::id_player b{1};
    auto near = std::make_unique<game::s_game_state>();
    near->player_count = 2;
    near->next_star_id = 70000;
    Add_Colony_(*near, a, 100);
    const auto second_star = Add_Colony_(*near, b, 220);
    near->players[0].ship_range = 3;
    near->players[1].ship_range = 2;
    for (const auto player : {a, b}) {
        near->players[player.id].contact[player.id] = 1;
        near->players[player.id].within_range[player.id] = 1;
    }

    auto far = std::make_unique<game::s_game_state>(*near);
    far->stars.at(second_star).x = 400;
    for (const auto player : {a, b}) {
        const auto other = player == a ? b : a;
        auto& record = far->players[player.id];
        record.contact[other.id] = 1;
        record.within_range[other.id] = 1;
        record.trade_treaty[other.id] = 1;
        record.research_treaty[other.id] = 1;
    }
    constexpr uint8_t mission = 1u << spy::SPY_COUNT_BITS;
    far->players[0].spies[1] = mission;
    BILL::Set_Their_Spy_Number(*far, a, a, spy::MAX_SPIES_PER_TARGET - 1);
    BILL::Set_Their_Spy_Number(*far, a, b, 4);
    BILL::Set_Their_Spy_Number(*far, b, b, 2);
    BILL::Set_Their_Spy_Number(*far, b, a, 3);
    const auto far_before = std::make_unique<game::s_game_state>(*far);

    auto live_holder = std::make_unique<game::s_game_state>(*far);
    auto& live = *live_holder;
    live.stars.at(second_star).x = 100;
    const auto live_before = std::make_unique<game::s_game_state>(live);

    CONTACT::Compute_Contacts(*near);

    // A's extended range reaches B at four parsecs; neither normal range does.
    for (const auto player : {a, b}) {
        const auto other = player == a ? b : a;
        const auto& record = near->players[player.id];
        DOCTEST_CHECK(int(record.contact[other.id]) == 1);
        DOCTEST_CHECK(int(record.within_range[other.id]) == 0);
        DOCTEST_CHECK(record.just_established_contact.test(other));
        DOCTEST_CHECK(int(record.n_times_established_contact[other.id]) == 1);
        DOCTEST_CHECK(int(near->report_progress.something_interesting_happened[player.id]) == 1);
    }
    DOCTEST_CHECK(*far == *far_before);
    DOCTEST_CHECK(live == *live_before);

    near->players[0].ship_range = 4;
    CONTACT::Compute_Contacts(*near);
    DOCTEST_CHECK(int(near->players[0].within_range[1]) == 1);
    DOCTEST_CHECK(int(near->players[1].within_range[0]) == 0);
    DOCTEST_CHECK_FALSE(near->players[0].just_established_contact.test(b));
    DOCTEST_CHECK(int(near->players[0].n_times_established_contact[1]) == 1);
    const auto near_before = std::make_unique<game::s_game_state>(*near);

    CONTACT::Compute_Contacts(*far);

    for (const auto player : {a, b}) {
        const auto other = player == a ? b : a;
        const auto& record = far->players[player.id];
        DOCTEST_CHECK(int(record.contact[other.id]) == 0);
        DOCTEST_CHECK(int(record.within_range[other.id]) == 0);
        DOCTEST_CHECK(int(record.trade_treaty[other.id]) == 0);
        DOCTEST_CHECK(int(record.research_treaty[other.id]) == 0);
        DOCTEST_CHECK_FALSE(record.just_established_contact.test(other));
        DOCTEST_CHECK(int(far->report_progress.something_interesting_happened[player.id]) == 1);
        DOCTEST_CHECK(BILL::Get_Their_Spy_Number(*far, player, other) == 0);
    }
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(*far, a, a) == spy::MAX_SPIES_PER_TARGET);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(*far, b, b) == 5);
    DOCTEST_CHECK(int(far->players[0].spies[1]) == int(mission));
    DOCTEST_CHECK(*near == *near_before);
    DOCTEST_CHECK(live == *live_before);
}
