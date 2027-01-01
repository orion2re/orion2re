#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"

#include "doctest/doctest.h"


namespace {
    void Prepare(game::s_game_state& world, AIDATA::s_state& ai) {
        ai = {};
        world.players = ::player_roster::Make_Roster();
        world.player_count = 1;
        game::Reset_Stars(world);
        test_ships::Rows(world).assign(1, s_ship_data{.id = game::id_ship{0}});
        ship_slots::Resize(world, 1);
        world.next_ship_id = 1;
        world.players[0].ship_speed = 3;
        for (uint32_t star = 0; star < 3; ++star) {
            auto& record = test_stars::Record(star, world);
            record.x = 90 * star;
            record.wormhole_star_id = game::NO_STAR;
            ai.stars[game::id_star{static_cast<uint32_t>(star)}].in_range = game::player_bitmap::From_Byte(1);
            ai.stars[game::id_star{static_cast<uint32_t>(star)}].in_extended_range = game::player_bitmap::From_Byte(1);
        }
        ai.routes.direct.Store(game::id_star{0}, game::id_star{0}, game::id_player{0}, 0);
        ai.routes.direct.Store(game::id_star{0}, game::id_star{1}, game::id_player{0}, 2);
        ai.routes.direct.Store(game::id_star{1}, game::id_star{2}, game::id_player{0}, 2);
        ai.routes.direct.Store(game::id_star{2}, game::id_star{2}, game::id_player{0}, 0);
        ai.routes.direct.Store(game::id_star{0}, game::id_star{2}, game::id_player{0}, 10);
    }
} // namespace

namespace MOX {


} // namespace MOX

namespace GEO {
    int32_t __cdecl Parsecs_Between_Points(int16_t x1, int16_t, int16_t x2, int16_t) {
        return (std::abs(x1 - x2) + 29) / 30;
    }
    bool Black_Hole_Blocks_Points(const game::s_game_state& state, int32_t, int32_t, int32_t, int32_t) {
        return std::ranges::any_of(state.stars, [](const auto& entry) {
            return entry.second.spectral_class == STAR_CLASS_BLACK_HOLE;
        });
    }
} // namespace GEO

namespace HAROLD {
    int16_t __cdecl XY_To_Star_Id(int16_t, int16_t) {
        return 0;
    }
} // namespace HAROLD

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void* bits, uint16_t index) {
        return (static_cast<const uint8_t*>(bits)[index / 8] >> (index % 8)) & 1;
    }
} // namespace struct_

DOCTEST_TEST_CASE("intermediate route computations use the supplied AI workspace") {
    game::s_game_state world;
    AIDATA::s_state first;
    AIDATA::s_state second;
    Prepare(world, first);
    Prepare(world, second);
    second.routes.direct.Store(game::id_star{0}, game::id_star{1}, game::id_player{0}, 7);
    auto first_route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(first.routes, first.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    auto second_route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(second.routes, second.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    DOCTEST_REQUIRE(first_route);
    DOCTEST_REQUIRE(second_route);
    DOCTEST_CHECK(first_route->turns == 4);
    DOCTEST_CHECK(first_route->next_star == game::id_star{1});
    DOCTEST_CHECK(second_route->turns == 9);
    DOCTEST_CHECK(second_route->next_star == game::id_star{1});

    first.routes.direct.Store(game::id_star{0}, game::id_star{1}, game::id_player{0}, 8);
    first_route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(first.routes, first.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    DOCTEST_REQUIRE(first_route);
    DOCTEST_CHECK(first_route->turns == 4);
    DOCTEST_CHECK(first.routes.intermediate.size() == 1);
    DOCTEST_CHECK(second.routes.intermediate.size() == 1);
}

DOCTEST_TEST_CASE("route searches skip an intermediate star without inserting its assessment") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    constexpr game::id_player player{0};
    constexpr game::id_star source{0}, stop{1}, target{2};
    ai.stars.erase(stop);

    const auto route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(
        ai.routes, ai.stars, world, player, source, target, false);
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->next_star == target);
    DOCTEST_CHECK(route->turns == 10);

    constexpr game::id_ship ship{0};
    test_ships::Rows(world)[0].position = {game::e_ship_location::in_flight, target};
    ai.routes.ship_direct.Store(ship, stop, 2);
    DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, ship, target));
    DOCTEST_CHECK_FALSE(ai.stars.contains(stop));
}

DOCTEST_TEST_CASE("intermediate routes and wormhole departures use the supplied sparse roster") {
    AIDATA::s_state ai{};
    game::s_game_state state;
    state.next_star_id = 90000;
    const auto source = *game::Create_Star(state, {.x = 120});
    const auto stop = *game::Create_Star(state, {.x = 180});
    const auto target = *game::Create_Star(state, {.x = 240});
    std::ranges::reverse(state.star_order);
    state.star_order_sorted = false;
    auto& world = state;
    test_ships::Rows(state).assign(1, s_ship_data{.id = game::id_ship{0}});
    test_ships::Rows(state).resize(2);
    ship_slots::Resize(state, 2);
    const game::id_ship routed_ship{120000};
    state.next_ship_id = routed_ship.id + 1;
    test_ships::Rows(state).Set_Key_At_Row(0, routed_ship);
    test_ships::Rows(state).Swap_Rows(0, 1);
    auto& routed_record = test_ships::Rows(state)[1];
    routed_record.x = 120;
    DOCTEST_CHECK(game::Ship_Key_At_Slot(world, 0) == game::NO_SHIP);
    DOCTEST_CHECK([&] { const auto entry = world.ships.find(game::id_ship{0}); return entry == world.ships.end() ? nullptr : &entry->second; }() == nullptr);
    for (const auto key : {source, stop, target}) {
        ai.stars[key].in_range = ai.stars[key].in_extended_range = game::player_bitmap::From_Byte(1);
    }
    ai.routes.direct.Store(source, stop, game::id_player{0}, 2);
    ai.routes.direct.Store(stop, target, game::id_player{0}, 2);
    ai.routes.direct.Store(source, target, game::id_player{0}, 10);
    DOCTEST_SUBCASE("colony fleet") {
        const auto route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, source, target, false);
        DOCTEST_REQUIRE(route);
        DOCTEST_CHECK(route->next_star == stop);
        DOCTEST_CHECK(route->turns == 4);
    }
    DOCTEST_SUBCASE("recent wormhole departure") {
        routed_record.position = {game::e_ship_location::in_wormhole, target};
        const auto route = AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, routed_ship, target);
        DOCTEST_REQUIRE(route);
        DOCTEST_CHECK(route->next_star == stop);
        DOCTEST_CHECK(route->turns == 4);
        test_ships::Rows(state).Set_Key_At_Row(1, game::id_ship{120001});
        DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, routed_ship, target));
    }
    DOCTEST_SUBCASE("black holes on an in-flight route come from the supplied roster") {
        routed_record.position = {game::e_ship_location::in_flight, target};
        ai.routes.ship_direct.Store(routed_ship, stop, 2);
        auto blocked_world = std::make_unique<game::s_game_state>(world);
        blocked_world->stars.at(source).spectral_class = STAR_CLASS_BLACK_HOLE;
        auto blocked_ai = ai;
        DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(blocked_ai.routes, blocked_ai.stars, *blocked_world, routed_ship, target));
        auto route = AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, routed_ship, target);
        DOCTEST_REQUIRE(route);
        DOCTEST_CHECK(route->next_star == stop);
        state.stars.at(source).spectral_class = STAR_CLASS_BLACK_HOLE;
        ai.routes.ship_intermediate.clear();
        DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, routed_ship, target));
    }
}

DOCTEST_TEST_CASE("one route entry retains distinct normal and extended results") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    ai.stars[game::id_star{1}].in_range.reset();
    auto extended = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, true);
    auto normal = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    DOCTEST_REQUIRE(extended);
    DOCTEST_REQUIRE(normal);
    DOCTEST_CHECK(extended->turns == 4);
    DOCTEST_CHECK(extended->next_star == game::id_star{1});
    DOCTEST_CHECK(normal->turns == 10);
    DOCTEST_CHECK(normal->next_star == game::id_star{2});
    DOCTEST_CHECK(ai.routes.intermediate.size() == 1);
}

DOCTEST_TEST_CASE("unreachable intermediate routes are cached rather than left uncomputed") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    ai.routes.direct.Clear();
    DOCTEST_CHECK_FALSE(AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false));
    DOCTEST_REQUIRE(ai.routes.intermediate.size() == 1);
    DOCTEST_CHECK_FALSE(ai.routes.intermediate.begin()->second.normal);
    DOCTEST_CHECK_FALSE(ai.routes.intermediate.begin()->second.extended);
}

DOCTEST_TEST_CASE("ship intermediate routes reuse the same explicit route workspace") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    auto route = AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_ship{0}, game::id_star{2});
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 4);
    DOCTEST_CHECK(route->next_star == game::id_star{1});
    route = AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_ship{0}, game::id_star{2});
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 4);
    DOCTEST_CHECK(ai.routes.ship_intermediate.size() == 1);
}

DOCTEST_TEST_CASE("direct routes preserve a zero-turn route and absent normal range") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    auto same_star = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{0}, false);
    DOCTEST_REQUIRE(same_star);
    DOCTEST_CHECK(same_star->next_star == game::id_star{0});
    DOCTEST_CHECK(same_star->turns == 0);

    ai.routes.direct.Store(game::id_star{0}, game::id_star{2}, game::id_player{0}, 2);
    ai.stars[game::id_star{2}].in_range.reset();
    auto extended = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, true);
    DOCTEST_REQUIRE(extended);
    DOCTEST_CHECK(extended->next_star == game::id_star{2});
    DOCTEST_CHECK(extended->turns == 2);
    DOCTEST_CHECK_FALSE(AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false));
}

DOCTEST_TEST_CASE("moving ship routes retain computed-unreachable cache entries") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    test_ships::Rows(world)[0].position = {game::e_ship_location::in_flight, game::id_star{0}};
    DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_ship{0}, game::id_star{2}));
    DOCTEST_REQUIRE(ai.routes.ship_intermediate.size() == 1);
    DOCTEST_CHECK_FALSE(ai.routes.ship_intermediate.begin()->second);

    ai.routes.ship_direct.Store(game::id_ship{0}, game::id_star{1}, 2);
    DOCTEST_CHECK_FALSE(AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_ship{0}, game::id_star{2}));
    ai.routes.ship_intermediate.clear();
    auto route = AIDATA::Ship_N_Turns_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_ship{0}, game::id_star{2});
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->next_star == game::id_star{1});
    DOCTEST_CHECK(route->turns == 4);
}

DOCTEST_TEST_CASE("prepared and ID-based route searches agree for both range modes") {
    game::s_game_state world;
    AIDATA::s_state regular;
    Prepare(world, regular);
    regular.stars[game::id_star{1}].in_range.reset();
    AIDATA::s_state prepared = regular;
    prepared.routes.direct.Prepare_Live_Indices(std::ssize(world.stars), world.player_count);
    DOCTEST_REQUIRE(prepared.routes.direct.live_rows.size() == 1);
    DOCTEST_CHECK(prepared.routes.direct.live_rows[0].size() == 3);
    for (uint32_t source = 0; source < 3; ++source) {
        for (uint32_t destination = 0; destination < 3; ++destination) {
            for (bool extended : {false, true}) {
                const auto expected = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(
                    regular.routes, regular.stars, world, game::id_player{0}, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, extended);
                const auto actual = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(
                    prepared.routes, prepared.stars, world, game::id_player{0}, game::id_star{static_cast<uint32_t>(source)}, game::id_star{static_cast<uint32_t>(destination)}, extended);
                DOCTEST_REQUIRE(actual.has_value() == expected.has_value());
                if (expected) {
                    DOCTEST_CHECK(actual->next_star == expected->next_star);
                    DOCTEST_CHECK(actual->turns == expected->turns);
                }
            }
        }
    }
    DOCTEST_CHECK(prepared.routes.intermediate.size() == regular.routes.intermediate.size());
}

DOCTEST_TEST_CASE("route searches read canonical star assessments after rehash") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    ai.routes.direct.Prepare_Live_Indices(std::ssize(world.stars), world.player_count);
    ai.stars.reserve(512);
    ai.stars[game::id_star{1}].in_range.reset();
    const auto normal = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    const auto extended = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, true);
    DOCTEST_REQUIRE(normal);
    DOCTEST_REQUIRE(extended);
    DOCTEST_CHECK(normal->turns == 10);
    DOCTEST_CHECK(extended->turns == 4);
}

DOCTEST_TEST_CASE("owned route indices follow their table across copying and replacement") {
    game::s_game_state world;
    AIDATA::s_state first;
    Prepare(world, first);
    first.routes.direct.Prepare_Live_Indices(std::ssize(world.stars), world.player_count);
    AIDATA::s_state second = first;
    second.routes.direct.Store(game::id_star{0}, game::id_star{1}, game::id_player{0}, 7);
    auto route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(second.routes, second.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 9);

    first.routes.direct.Clear();
    DOCTEST_CHECK_FALSE(AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(first.routes, first.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false));
    first.routes.direct.Prepare_Live_Indices(std::ssize(world.stars), world.player_count);
    first.routes.intermediate.clear();
    first.routes.direct.Store(game::id_star{0}, game::id_star{2}, game::id_player{0}, 2);
    route = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(first.routes, first.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false);
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 2);
}

DOCTEST_TEST_CASE("equal-turn routes retain descending-star tie breaks in both lookup paths") {
    for (bool prepared : {false, true}) {
        game::s_game_state world;
        AIDATA::s_state ai;
        Prepare(world, ai);
        world.players[0].ship_speed = 0;
        ai.stars[game::id_star{2}].in_range.reset();
        ai.routes.direct.Store(game::id_star{0}, game::id_star{2}, game::id_player{0}, 4);
        if (prepared) ai.routes.direct.Prepare_Live_Indices(std::ssize(world.stars), world.player_count);
        AIDATA::s_intermediate_search search;
        const auto extended = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(
            ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, true, prepared ? &search : nullptr);
        const auto normal = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(
            ai.routes, ai.stars, world, game::id_player{0}, game::id_star{0}, game::id_star{2}, false, prepared ? &search : nullptr);
        DOCTEST_REQUIRE(extended);
        DOCTEST_REQUIRE(normal);
        DOCTEST_CHECK(extended->turns == 4);
        DOCTEST_CHECK(extended->next_star == game::id_star{2});
        DOCTEST_CHECK(normal->turns == 4);
        DOCTEST_CHECK(normal->next_star == game::id_star{1});
    }
}

DOCTEST_TEST_CASE("prepared routes allow an otherwise forbidden stop only when it is the destination") {
    game::s_game_state world;
    AIDATA::s_state ai;
    Prepare(world, ai);
    constexpr game::id_player player{0};
    constexpr game::id_star start{0}, stop{1}, end{2};
    world.players[0].ship_speed = 0;
    world.stars.at(stop).system_special = SYSTEM_SPECIAL_SPACE_MONSTER;
    ai.routes.direct.Store(stop, stop, player, 0);
    AIDATA::s_intermediate_search search;
    const auto direct = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, player, start, stop, false, &search);
    const auto onward = AIDATA::Player_N_Turns_From_Star_To_Star_With_Intermediate(ai.routes, ai.stars, world, player, start, end, false, &search);
    DOCTEST_REQUIRE(direct);
    DOCTEST_CHECK(direct->turns == 2);
    DOCTEST_REQUIRE(onward);
    DOCTEST_CHECK(onward->turns == 10);
    DOCTEST_CHECK(search.stops_by_origin.size() == 1);
}
