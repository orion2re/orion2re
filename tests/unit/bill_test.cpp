#include "pch.h"

#include "doctest/doctest.h"
#include "game/bill.h"
#include "game/history_serialization.h"

DOCTEST_TEST_CASE("population history includes freighted population") {
    auto state = std::make_unique<game::s_game_state>();
    state->player_count = 1;
    state->history_metadata.next_sample = 7;
    state->players[0].total_pop = 12;
    state->players[0].settlers_freighted = 3;

    BILL::Record_History(*state);

    DOCTEST_CHECK(state->players[0].population_history[7] == 15);
    DOCTEST_CHECK(state->history_metadata.next_sample == 8);
    DOCTEST_CHECK(state->history_metadata.population_scale == 1);
}

DOCTEST_TEST_CASE("history recording rescales and wraps the supplied world only") {
    auto world = std::make_unique<game::s_game_state>();
    const auto sentinel = std::make_unique<game::s_game_state>();
    const auto live_before = std::make_unique<game::s_game_state>(*sentinel);
    BILL::Bill_Init(*world);
    world->player_count = 2;
    const auto last = game::HISTORY_SAMPLE_CAPACITY - 1;
    world->history_metadata.next_sample = last;
    world->history_metadata.legacy_word = 19;
    world->players[0].total_pop = 400;
    world->players[1].total_pop = 10;
    world->players[0].population_history[0] = 100;
    world->players[1].population_history[0] = 60;

    s_colony colony{};
    colony.owner = game::id_player{1};
    colony.buildings[BUILDING_AUTOMATED_FACTORY] = 1;
    world->colonies.emplace(game::id_colony{0}, colony);
    auto& building = TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY];
    const auto saved_cost = building.cost;
    building.cost = 100;

    BILL::Record_History(*world);
    building.cost = saved_cost;

    DOCTEST_CHECK(world->history_metadata.legacy_word == 19);
    DOCTEST_CHECK(world->history_metadata.next_sample == 0);
    DOCTEST_CHECK(world->history_metadata.population_scale == 2);
    DOCTEST_CHECK(world->players[0].population_history[0] == 50);
    DOCTEST_CHECK(world->players[1].population_history[0] == 30);
    DOCTEST_CHECK(static_cast<uint8_t>(world->players[0].population_history[last]) == 200);
    DOCTEST_CHECK(world->players[1].population_history[last] == 5);
    DOCTEST_CHECK(world->players[1].production_history[last] == 100);
    DOCTEST_CHECK(*sentinel == *live_before);
}

DOCTEST_TEST_CASE("history metadata preserves the legacy six-word byte order") {
    const game::s_history_metadata history{-2, 0x0123, 0x0234, 0x0345, 0x0456, 0x0567};
    const std::array<uint8_t, SERIAL::HISTORY_METADATA_BYTES> expected{
        0xfe, 0xff, 0x23, 0x01, 0x34, 0x02, 0x45, 0x03, 0x56, 0x04, 0x67, 0x05,
    };
    std::array<uint8_t, SERIAL::HISTORY_METADATA_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "history test overflow");
    SERIAL::Write_History_Metadata(writer, history);
    DOCTEST_REQUIRE(writer.Length() == expected.size());
    DOCTEST_CHECK(bytes == expected);

    game::s_history_metadata decoded;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "history test underflow", true);
    DOCTEST_REQUIRE(SERIAL::Read_History_Metadata(reader, decoded));
    DOCTEST_CHECK(decoded == history);
    DOCTEST_CHECK(reader.Remaining() == 0);

    SERIAL::Reader_ truncated(bytes.data(), bytes.size() - 1, "history test underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_History_Metadata(truncated, decoded));
    DOCTEST_CHECK(decoded == history);
}
