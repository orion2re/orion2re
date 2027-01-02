#include "pch.h"

#include <ostream>
#include <string_view>

#include "doctest/doctest.h"
#include "../fixtures/game_state.h"
#include "game/notice_serialization.h"

DOCTEST_TEST_CASE("historical scrap notices cannot name a replacement ship") {
    game::s_game owner;
    auto& world = owner.world;
    auto ships = test_ships::Rows(world);
    ships.resize(1);
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_SCRAP_SHIP;
    notice.u.scrap_ship.ship_idx = 0;
    std::array<uint8_t, SERIAL::LEGACY_MESSAGE_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "legacy scrap notice overflow");
    SERIAL::Write_Legacy_Message(&writer, &notice, &world);
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "legacy scrap notice underflow");
    SERIAL::Read_Message(&reader, &notice, 8, &world);
    s_ship_data replacement{.id = game::id_ship{90001}};
    strlcpy(replacement.d.name, "Replacement", sizeof(replacement.d.name));
    ships.Replace_Row(0, replacement);
    char text[128]{};
    MSG_::sprintf_msg(owner, text, sizeof(text), &notice);
    DOCTEST_CHECK(std::string_view{text} == "Scrapped ship (record unavailable).");

    // Old production notices still describe a completed ship order, but carry no key.
    DOCTEST_CHECK(game::Find_Production_Notice_Ship(world, COLONY_PRODUCTION_QUEUED_SHIP_BASE, game::NO_SHIP) == nullptr);
}

DOCTEST_TEST_CASE("historical production notices only resolve a saved ship slot once") {
    game::s_game owner;
    auto& world = owner.world;
    auto ships = test_ships::Rows(world);
    ships.resize(2);
    constexpr game::id_ship original{90000}, replacement{90001};
    char built_format[] = "%s completed %s";
    test::s_saved_value saved_format{MSG_::msg_colony_built_ship_fmt};
    MSG_::msg_colony_built_ship_fmt = built_format;
    bool present = false;
    bool blocked = false;
    DOCTEST_SUBCASE("saved slot contains the original hull") {
        s_ship_data ship{.id = original};
        strlcpy(ship.d.name, "Original Hull", sizeof(ship.d.name));
        ships.Replace_Row(0, ship);
        present = true;
    }
    DOCTEST_SUBCASE("saved slot is vacant") {}
    DOCTEST_SUBCASE("saved extension bytes prevent binding an occupied row") {
        ships.Replace_Row(0, s_ship_data{.id = original});
        blocked = true;
    }
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_COLONY;
    notice.u.colony.subtype = MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED;
    notice.u.colony.planet_id = game::NO_PLANET;
    auto& build = notice.u.colony.c.build;
    build.completed_product = COLONY_PRODUCTION_QUEUED_SHIP_BASE;
    build.next_product = COLONY_PRODUCTION_NONE;
    std::array<uint8_t, SERIAL::LEGACY_MESSAGE_BYTES> legacy_bytes{};
    SERIAL::Writer_ legacy_writer(legacy_bytes.data(), legacy_bytes.size(), "legacy production notice overflow");
    SERIAL::Write_Legacy_Message(&legacy_writer, &notice, &world);
    legacy_bytes[legacy_bytes.size() - SERIAL::MESSAGE_SHIP_KEY_BYTES + (blocked ? 0 : sizeof(uint32_t))] = 77;
    SERIAL::Reader_ legacy_reader(legacy_bytes.data(), legacy_writer.Length(), "legacy production notice underflow");
    SERIAL::Read_Message(&legacy_reader, &notice, 8, &world);
    DOCTEST_CHECK(build.built_ship.get() == (present ? original : game::NO_SHIP));
    DOCTEST_CHECK(game::Is_Keyed_Ship_Notice(build.completed_product));

    char text[128]{};
    MSG_::sprintf_msg(owner, text, sizeof(text), &notice);
    DOCTEST_CHECK(std::string_view{text}.find(present ? "Original Hull" : "record unavailable") != std::string_view::npos);
    s_ship_data ship{.id = replacement};
    strlcpy(ship.d.name, "Replacement Hull", sizeof(ship.d.name));
    ships.Replace_Row(0, ship);
    std::array<uint8_t, SERIAL::MESSAGE_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "production notice overflow");
    SERIAL::Write_Message(&writer, &notice);
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "production notice underflow");
    SERIAL::Read_Message(&reader, &notice, SAVEGAME::CURRENT_VERSION, &world);
    DOCTEST_CHECK(notice.u.colony.c.build.built_ship.get() == (present ? original : game::NO_SHIP));
    DOCTEST_CHECK(std::all_of(bytes.end() - sizeof(uint32_t), bytes.end(), [](uint8_t byte) { return byte == 0; }));
    MSG_::sprintf_msg(owner, text, sizeof(text), &notice);
    DOCTEST_CHECK(std::string_view{text}.find("record unavailable") != std::string_view::npos);
    DOCTEST_CHECK(std::string_view{text}.find("Replacement Hull") == std::string_view::npos);
}

DOCTEST_TEST_CASE("colony queue compaction preserves survivors and removes every hole") {
    s_colony colony{};
    const int16_t none = COLONY_PRODUCTION_NONE;
    const int16_t factory = BUILDING_AUTOMATED_FACTORY;
    const int16_t trade = COLONY_PRODUCTION_TRADE_GOODS;
    const std::array<int16_t, 7> inputs[] = {
        {none, none, factory, none, trade, none, none},
        {none, none, none, none, none, none, none},
        {factory, trade, factory, trade, factory, trade, factory},
    };
    const std::array<int16_t, 7> expected[] = {
        {factory, trade, none, none, none, none, none},
        inputs[1],
        inputs[2],
    };
    for (size_t i = 0; i < std::size(inputs); ++i) {
        for (size_t j = 0; j < 7; ++j) colony.producing[j] = inputs[i][j];
        COLONY::Fix_Colony_Queue(colony);
        for (size_t j = 0; j < 7; ++j) DOCTEST_CHECK((colony.producing[j] == expected[i][j]));
    }
}
