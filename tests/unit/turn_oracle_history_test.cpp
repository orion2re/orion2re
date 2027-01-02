#include "pch.h"

#include <chrono>

#include "doctest/doctest.h"
#include "game/colony_roster_serialization.h"
#include "game/event_serialization.h"
#include "game/game_origin.h"
#include "game/leader_serialization.h"
#include "game/notice_serialization.h"
#include "game/save_sections.h"
#include "game/savegame.h"
#include "game/settler_serialization.h"
#include "game/ship_serialization.h"
#include "game/ship_slots.h"
#include "game/star_serialization.h"
#include "game/turn_oracle_history.h"
#include "game/history_serialization.h"

namespace {
    struct s_history_fixture {
        std::filesystem::path directory;
        s_history_fixture() {
            directory = std::filesystem::temp_directory_path() / ("orion2re-history-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directory(directory);
        }
        ~s_history_fixture() {
            std::filesystem::remove_all(directory);
        }
    };

    size_t Append_Lua_Extension(std::vector<uint8_t>& save, std::string_view hash, uint32_t ships) {
        constexpr std::string_view lua_version = "5.5.1";
        constexpr std::string_view prototype = "test prototype";
        const std::string lua_sources(64, 'a');
        constexpr std::array<uint8_t, 24> config{'O', 'C', 'F', 'G', 1, 0, 24, 0};
        const uint32_t snapshot_bytes = 14 * sizeof(uint32_t) + lua_version.size() +
            prototype.size() + hash.size() + lua_sources.size() + ships * sizeof(uint64_t);
        const uint32_t payload_bytes = config.size() + snapshot_bytes;
        const size_t start = save.size();
        save.resize(start + SAVEGAME::Extension_Size(payload_bytes, 2));
        SERIAL::Writer_ writer(save.data() + start, save.size() - start, "oracle test extension overflow");
        SAVEGAME::Write_Extension_Header(&writer, payload_bytes, 2);
        SAVEGAME::Write_Section_Header(&writer, SAVEGAME::SECTION_TYPE_CONFIG,
            SAVEGAME::SECTION_FORMAT_VERSION, SAVEGAME::SECTION_FLAG_REQUIRED, config.size());
        writer.Write_Bytes(config.data(), config.size());
        SAVEGAME::Write_Section_Header(&writer, SAVEGAME::SECTION_TYPE_LUA,
            SAVEGAME::SECTION_FORMAT_VERSION, SAVEGAME::SECTION_FLAG_REQUIRED, snapshot_bytes);
        writer.Write_Uint32(snapshot_bytes - sizeof(uint32_t));
        writer.Write_Uint32(0x554c324f); // O2LU
        writer.Write_Uint32(6);
        writer.Write_Uint32(3);
        const auto string = [&](std::string_view value) {
            writer.Write_Uint32(value.size());
            writer.Write_Bytes(value.data(), value.size());
        };
        string(lua_version);
        writer.Write_Uint32(4);
        writer.Write_Uint32(0); // Packages.
        writer.Write_Uint32(0); // Runtime packages.
        string(prototype);
        const auto hash_offset = start + writer.Length() + sizeof(uint32_t);
        string(hash);
        string(lua_sources);
        writer.Write_Uint32(0); // Trait assignments.
        writer.Write_Uint32(ships);
        for (uint32_t i = 0; i < ships; ++i) {
            writer.Write_Uint32(0);
            writer.Write_Uint32(0);
        }
        writer.Write_Uint32(0); // Storage packages.
        DOCTEST_REQUIRE(start + writer.Length() == save.size());
        return hash_offset;
    }

    void Append_Origin_Section(std::vector<uint8_t>& save, size_t extension,
        const game_origin::s_origin& origin) {
        SERIAL::Reader_ reader(save.data() + extension, save.size() - extension, "test extension underflow", true);
        reader.Skip(8);
        const auto payload = reader.Read_Uint32();
        const auto count = reader.Read_Uint32();
        const auto offset = save.size();
        save.resize(offset + SAVEGAME::SECTION_HEADER_SIZE + game_origin::SERIALIZED_SIZE);
        SERIAL::Writer_ header(save.data() + extension, SAVEGAME::EXTENSION_HEADER_SIZE, "test extension overflow");
        SAVEGAME::Write_Extension_Header(&header, payload - count * SAVEGAME::SECTION_HEADER_SIZE + game_origin::SERIALIZED_SIZE, count + 1);
        SERIAL::Writer_ writer(save.data() + offset, save.size() - offset, "test origin overflow");
        SAVEGAME::Write_Section_Header(&writer, SAVEGAME::SECTION_TYPE_ORIGIN,
            SAVEGAME::SECTION_FORMAT_VERSION, SAVEGAME::SECTION_FLAG_REQUIRED, game_origin::SERIALIZED_SIZE);
        game_origin::Write(&writer, &origin);
    }

    constexpr std::string_view CONFIG_HASH = "v2:15950b9d29e49a6033fd1df8cd6c53cafb3462dfbaf9c2350a991e84520d4a0a";
    constexpr size_t V8_PLAYER_BYTES = 0xf0e, V9_PLAYER_BYTES = 0xf66;
    constexpr size_t V8_CONTACT_OFFSET = 0x5e8, V9_CONTACT_OFFSET = 0x635;

    // ship_kind: zero is an empty roster, one an unmaterialized row, two a retired record.
    std::vector<uint8_t> Make_Save(bool keyed, int ship_kind = 0, uint16_t ui_lock = 0,
        size_t* first_message = nullptr, bool with_star = false, std::span<const uint8_t> spare_owners = {}) {
        std::vector<uint8_t> bytes(605, 0);
        bytes[0] = 0xe1;
        bytes[46] = keyed ? SERIAL::KEYED_STATE_VERSION : SAVEGAME::GAME_ORIGIN_VERSION;
        const auto zeroes = [&](size_t count) { bytes.insert(bytes.end(), count, 0); };
        const auto empty_freight = [&](size_t count) {
            const size_t source_bytes = keyed ? sizeof(uint32_t) : sizeof(uint16_t);
            const size_t record_bytes = keyed ? SERIAL::SETTLER_BYTES : 8;
            for (size_t i = 0; i < count; ++i) {
                bytes.insert(bytes.end(), source_bytes, 0xff);
                zeroes(record_bytes - source_bytes);
            }
        };
        zeroes(keyed ? 2 + 4 + 2 + 4 : 2); // Colony roster, reservations, queue keys.
        zeroes(keyed ? 6 : 2);             // Planets.
        if (with_star) {
            bytes.insert(bytes.end(), {1, 0}); // One star, in slot 0.
            if (keyed) bytes.insert(bytes.end(), {1, 0, 0, 0, 0, 0, 0, 0}); // Next key, record key.
            constexpr size_t legacy_star_bytes = SERIAL::NARROW_LINK_STAR_BYTES - 10;
            const auto start = bytes.size();
            zeroes(keyed ? SERIAL::STAR_BYTES : legacy_star_bytes);
            const auto orbit_width = keyed ? sizeof(uint32_t) : sizeof(uint16_t);
            const auto orbit_start = start + SERIAL::NARROW_RELOCATION_OFFSET - 20 + (keyed ? 4 : 0);
            std::fill_n(bytes.begin() + orbit_start, 5 * orbit_width, 0xff); // No planets.
        } else {
            zeroes(keyed ? 6 : 2);
        }
        for (uint8_t slot = 0; slot < MAX_LEADERS; ++slot) {
            if (keyed) bytes.insert(bytes.end(), {slot, 0, 0, 0});
            zeroes(SERIAL::LEGACY_LEADER_BYTES);
            if (keyed) bytes.insert(bytes.end(), 4, 0xff);
        }
        zeroes(2);
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            const auto start = bytes.size();
            const size_t before_freight = 0x42 + (keyed ? 2 : 0);
            zeroes(before_freight);
            empty_freight(ORIGINAL_MAX_FREIGHTED_SETTLERS);
            zeroes((keyed ? V9_CONTACT_OFFSET : V8_CONTACT_OFFSET) - (bytes.size() - start));
            if (keyed) {
                bytes.push_back((game::player_bitmap::Only_Slot(i) | game::player_bitmap::Only_Slot(7)).To_Byte());
            } else {
                std::array<uint8_t, 8> contacts{};
                contacts[i] = 1;
                contacts[7] = 0xff; // Nonzero import uses the same truth rule as loading v8.
                bytes.insert(bytes.end(), contacts.begin(), contacts.end());
            }
            bytes.push_back(0x04); // Adjacent just-established-contact bitmap.
            zeroes((keyed ? V9_PLAYER_BYTES : V8_PLAYER_BYTES) - (bytes.size() - start));
        }
        const auto ship_header = bytes.size();
        zeroes(keyed ? 6 : 2);
        if (ship_kind) {
            bytes[ship_header] = 1;
            if (keyed) bytes[ship_header + 2] = 1; // next ID.
            const auto ship = ship_slots::Vacant();
            std::vector<uint8_t> record(SERIAL::KEYED_SHIP_RECORD_BYTES);
            SERIAL::Writer_ writer(record.data(), record.size(), "test ship overflow");
            SERIAL::Write_Ship(writer, ship);
            writer.Write_Uint32(ship_kind == 1 ? game::NO_SHIP.id : 0);
            if (!keyed) {
                record.resize(SERIAL::SHIP_RECORD_BYTES - sizeof(uint32_t)); // No colonization key.
                record.erase(record.begin() + SERIAL::SHIP_LOCATION_OFFSET,
                    record.begin() + SERIAL::SHIP_LOCATION_OFFSET + SERIAL::TYPED_SHIP_LOCATION_BYTES);
                record.insert(record.begin() + SERIAL::SHIP_LOCATION_OFFSET, {0xff, 0xff});
                DOCTEST_REQUIRE(record.size() == SERIAL::LEGACY_SHIP_RECORD_BYTES);
            }
            bytes.insert(bytes.end(), record.begin(), record.end());
        }
        if (!spare_owners.empty()) {
            DOCTEST_REQUIRE(keyed);
            DOCTEST_REQUIRE(spare_owners.size() == MAX_SHIPS - (ship_kind != 0));
            bytes[ship_header + 1] |= SERIAL::SHIP_RESERVATION_TAIL_FLAG >> 8;
            bytes.insert(bytes.end(), spare_owners.begin(), spare_owners.end());
        }
        bytes.insert(bytes.end(), {0, 0, 0xff, 0xff}); // Closed system box.
        zeroes(164 + SERIAL::HISTORY_METADATA_BYTES - 4);
        zeroes(2 + MAX_REPORTS * (keyed ? SERIAL::REPORT_BYTES : SERIAL::LEGACY_REPORT_BYTES) + 1 + MAX_PLAYERS + 128);
        const auto roster = std::make_unique<game::s_game_state>();
        for (int type = 0; type < EVENT_COUNT; ++type) {
            std::array<uint8_t, SERIAL::EVENT_BYTES> record{};
            SERIAL::Writer_ writer(record.data(), record.size(), "test event overflow");
            game::s_event_data event{};
            if (SERIAL::Event_Targets_Star(type) || SERIAL::Event_Targets_Colony(type)) event.target_id = -1;
            if (type == EVENT_UNSTABLE_WORMHOLE) event.amount = -1;
            if (keyed)
                SERIAL::Write_Event(writer, *roster, event, type);
            else
                SERIAL::Write_Legacy_Event(writer, *roster, event, type);
            bytes.insert(bytes.end(), record.begin(), record.begin() + writer.Length());
        }
        if (first_message) *first_message = bytes.size();
        for (int i = 0; i < MAX_MESSAGES; ++i) {
            bytes.push_back(0x7f);
            zeroes((keyed ? SERIAL::MESSAGE_BYTES : SERIAL::LEGACY_MESSAGE_BYTES) - 1);
        }
        constexpr size_t antaran_bytes = 12 + 6 * HULL_CLASS_COUNT;
        zeroes(3 * MAX_PLAYERS + 2 + 4);
        if (!keyed) bytes.insert(bytes.end(), SAVEGAME::LEGACY_UNUSED_ANTARAN_BYTES, 0xa7);
        bytes.push_back(static_cast<uint8_t>(ui_lock));
        bytes.push_back(static_cast<uint8_t>(ui_lock >> 8));
        zeroes(6 + antaran_bytes + 6);
        if (keyed) bytes.insert(bytes.end(), 4, 0xff);
        zeroes(1000 - (keyed ? 4 : 0) + 2);
        empty_freight(MAX_PLAYERS * (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS));
        if (ship_kind) {
            if (keyed)
                bytes.insert(bytes.end(), 4, 0xff);
            else if (ship_kind == 1)
                zeroes(2);
            else
                bytes.insert(bytes.end(), 2, 0xff);
            zeroes(4); // No redirect stardate.
        }
        const auto extension = bytes.size();
        Append_Lua_Extension(bytes, CONFIG_HASH, ship_kind ? 1 : 0);
        game_origin::s_origin origin;
        origin.date = {2026, 11, 30};
        memcpy(origin.player_names, "_test", sizeof("_test"));
        Append_Origin_Section(bytes, extension, origin);
        return bytes;
    }
} // namespace

DOCTEST_TEST_CASE("oracle compares binary saves and reports first differing offset and paths") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    DOCTEST_CHECK(canonical.filename() == "turn-000000.GAM");
    std::string error;
    DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, {0, 10, 255, 3}, &error));
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, {0, 10, 255, 3}, &error));
    DOCTEST_CHECK(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_CHECK(error.empty());
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, {0, 10, 254, 4}, &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_CHECK(error.find("byte 2 (0x2)") != std::string::npos);
    DOCTEST_CHECK(error.find("canonical=0xFF actual=0xFE") != std::string::npos);
    DOCTEST_CHECK(error.find(canonical.string()) != std::string::npos);
    DOCTEST_CHECK(error.find(actual.string()) != std::string::npos);
}

DOCTEST_TEST_CASE("oracle detects truncated or longer saves and missing history") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    std::string error;
    DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, {1, 2, 3}, &error));
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, {1, 2}, &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_CHECK(error.find("canonical=0x03 actual=EOF") != std::string::npos);
    DOCTEST_CHECK(error.find("sizes: canonical=3 actual=2") != std::string::npos);
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(actual, canonical, &error));
    DOCTEST_CHECK(error.find("canonical=EOF actual=0x03") != std::string::npos);
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, {}, &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    std::filesystem::remove(canonical);
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_CHECK(error.find("cannot read save") != std::string::npos);
    DOCTEST_CHECK_FALSE(turn_oracle::Write_File(fixture.directory / "missing" / "save.GAM", {1}, &error));
}

DOCTEST_TEST_CASE("oracle compares released positional v8 with keyed v9 after discarding obsolete words") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    auto positional = Make_Save(false);
    auto keyed = Make_Save(true);
    std::string error;
    const auto compare = [&]() {
        DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, positional, &error));
        DOCTEST_REQUIRE(turn_oracle::Write_File(actual, keyed, &error));
        return turn_oracle::Compare_Files(canonical, actual, &error);
    };
    DOCTEST_REQUIRE_MESSAGE(compare(), error);
    DOCTEST_REQUIRE_MESSAGE(turn_oracle::Compare_Files(actual, canonical, &error), error);
    DOCTEST_SUBCASE("valid origin dates are compared, not stripped") {
        keyed[keyed.size() - game_origin::SERIALIZED_SIZE + 3] = 29;
    }
    DOCTEST_SUBCASE("original player names are compared") {
        keyed[keyed.size() - game_origin::SERIALIZED_SIZE + 5] ^= 1;
    }
    DOCTEST_SUBCASE("RNG seeds are compared") {
        keyed[601] ^= 1;
    }
    DOCTEST_SUBCASE("stardates are compared") {
        keyed[42] ^= 1;
    }
    DOCTEST_SUBCASE("the adjacent Save/Load UI lock is compared") {
        keyed = Make_Save(true, 0, 0xbeef);
    }
    DOCTEST_SUBCASE("a changed packed contact is compared") {
        constexpr size_t first_player = 605 + 12 + 6 + 6 + SERIAL::LEADER_STATE_BYTES + 2;
        keyed[first_player + 7 * V9_PLAYER_BYTES + V9_CONTACT_OFFSET] = 0;
    }
    DOCTEST_SUBCASE("invalid calendar metadata is rejected even when identical") {
        positional[positional.size() - game_origin::SERIALIZED_SIZE + 2] = 13;
        keyed[keyed.size() - game_origin::SERIALIZED_SIZE + 2] = 13;
    }
    DOCTEST_SUBCASE("configuration hashes have no approved historical substitutions") {
        constexpr std::string_view old_hash = "v2:749ecf84cbd3e18efd2463e5a4a38ebaa92803fe0ec8d725f7992280809fd410";
        const auto hash = std::search(positional.begin(), positional.end(), CONFIG_HASH.begin(), CONFIG_HASH.end());
        DOCTEST_REQUIRE(hash != positional.end());
        std::copy(old_hash.begin(), old_hash.end(), hash);
    }
    DOCTEST_SUBCASE("Lua source fingerprints are compared") {
        const std::string source_hash(64, 'a');
        const auto hash = std::search(keyed.begin(), keyed.end(), source_hash.begin(), source_hash.end());
        DOCTEST_REQUIRE(hash != keyed.end());
        *hash = 'b';
    }
    DOCTEST_SUBCASE("duplicate origin metadata is rejected") {
        const auto magic = std::array<uint8_t, 4>{'O', '2', 'E', 'X'};
        const auto extension = std::search(keyed.begin(), keyed.end(), magic.begin(), magic.end());
        DOCTEST_REQUIRE(extension != keyed.end());
        game_origin::s_origin origin;
        origin.date = {2026, 11, 30};
        Append_Origin_Section(keyed, extension - keyed.begin(), origin);
    }
    DOCTEST_SUBCASE("identical truncated extensions are rejected") {
        positional.pop_back();
        keyed.pop_back();
    }
    DOCTEST_SUBCASE("v7 is not promoted to the keyed oracle format") {
        positional[46] = 7;
    }
    DOCTEST_CHECK_FALSE(compare());
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(actual, canonical, &error));
}

DOCTEST_TEST_CASE("oracle equates only legacy transit scrap destinations with keyed no destination") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    size_t legacy_offset = 0, keyed_offset = 0;
    auto legacy = Make_Save(false, 0, 0, &legacy_offset, true);
    auto keyed = Make_Save(true, 0, 0, &keyed_offset, true);
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_SCRAP_SHIP;
    notice.priority = 2;
    notice.u.scrap_ship.refund_bc = 17;
    notice.u.scrap_ship.ship_idx = 3;
    const auto write_legacy = [&](int16_t location) {
        SERIAL::Writer_ writer(legacy.data() + legacy_offset, SERIAL::LEGACY_MESSAGE_BYTES, "test legacy notice overflow");
        SERIAL::Write_Legacy_Message(&writer, &notice);
        // The positional payload puts the packed location immediately after type and priority.
        SERIAL::Writer_ location_writer(legacy.data() + legacy_offset + 2, sizeof(int16_t), "test location overflow");
        location_writer.Write_Int16(location);
    };
    const auto write_keyed = [&](const s_MSG& draft) {
        SERIAL::Writer_ writer(keyed.data() + keyed_offset, SERIAL::MESSAGE_BYTES, "test keyed notice overflow");
        SERIAL::Write_Message(&writer, &draft);
    };
    std::string error;
    const auto compare = [&]() {
        DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, legacy, &error));
        DOCTEST_REQUIRE(turn_oracle::Write_File(actual, keyed, &error));
        return turn_oracle::Compare_Files(canonical, actual, &error);
    };
    write_keyed(notice);
    for (const int location : {SHIP_LOCATION_MOVING_OFFSET, SHIP_LOCATION_WORMHOLE_OFFSET, SHIP_LOCATION_MOVING_OFFSET + 1}) {
        write_legacy(location);
        DOCTEST_CHECK_MESSAGE(compare(), error);
        DOCTEST_CHECK_MESSAGE(turn_oracle::Compare_Files(actual, canonical, &error), error);
    }
    write_legacy(SHIP_LOCATION_MOVING_OFFSET + 2);
    DOCTEST_CHECK_FALSE(compare()); // Neither a star slot nor Antares.
    write_legacy(0);
    DOCTEST_CHECK_FALSE(compare()); // A ship scrapped at a star must retain its location.

    auto changed = notice;
    changed.u.scrap_ship.destination = {game::e_star_destination::star, game::id_star{0}};
    write_keyed(changed);
    DOCTEST_CHECK_MESSAGE(compare(), error);
    write_legacy(SHIP_LOCATION_MOVING_OFFSET);
    DOCTEST_CHECK_FALSE(compare()); // Keyed destinations are not ignored.

    changed = notice;
    ++changed.u.scrap_ship.refund_bc;
    write_keyed(changed);
    DOCTEST_CHECK_FALSE(compare());
    changed = notice;
    ++changed.u.scrap_ship.ship_idx;
    write_keyed(changed);
    DOCTEST_CHECK_FALSE(compare());
    changed = notice;
    ++changed.priority;
    write_keyed(changed);
    DOCTEST_CHECK_FALSE(compare());
}

DOCTEST_TEST_CASE("oracle permits a fresh colony key in a reused slot but rejects permuted slots") {
    constexpr size_t offset = 605;
    auto positional = Make_Save(false);
    auto keyed = Make_Save(true);
    auto world = std::make_unique<game::s_game_state>();
    constexpr game::id_colony first{11}, second{10};
    world->next_colony_id = 12;
    world->colonies.emplace(first, s_colony{.owner = 0, .planet_id = game::id_planet{29}, .id = first});
    world->colonies.emplace(second, s_colony{.owner = 0, .planet_id = game::id_planet{25}, .id = second});
    world->colony_slots = {first, second};

    positional[offset] = 2;
    size_t position = offset + 2;
    for (const auto key : world->colony_slots) {
        std::array<uint8_t, SERIAL::COLONY_FIELDS_BYTES> fields{};
        SERIAL::Writer_ writer(fields.data(), fields.size(), "test colony overflow");
        SERIAL::Write_Colony_Fields(writer, world->colonies.at(key));
        // The released record uses a two-byte planet slot at offset 2.
        positional.insert(positional.begin() + position, fields.begin(), fields.begin() + 4);
        positional.insert(positional.begin() + position + 4, fields.begin() + 6, fields.end());
        position += SERIAL::LEGACY_COLONY_BYTES;
    }

    const auto write_keyed = [&](const std::filesystem::path& path, std::string* error) {
        std::array<uint8_t, 1024> block{};
        SERIAL::Writer_ writer(block.data(), block.size(), "test colony overflow");
        SERIAL::Write_Keyed_Colony_Block(*world, writer);
        auto save = keyed;
        save.erase(save.begin() + offset, save.begin() + offset + 12);
        save.insert(save.begin() + offset, block.begin(), block.begin() + writer.Length());
        return turn_oracle::Write_File(path, save, error);
    };
    s_history_fixture fixture;
    const auto expected = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    std::string error;
    DOCTEST_REQUIRE(turn_oracle::Write_File(expected, positional, &error));
    DOCTEST_REQUIRE(write_keyed(actual, &error));
    DOCTEST_CHECK_MESSAGE(turn_oracle::Compare_Files(expected, actual, &error), error);
    std::swap(world->colony_slots[0], world->colony_slots[1]);
    DOCTEST_REQUIRE(write_keyed(actual, &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(expected, actual, &error));
}

DOCTEST_TEST_CASE("oracle compares the v8 reservation section with the v9 ship-slot tail") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    auto positional = Make_Save(false, 1);
    constexpr std::array<uint8_t, 4> magic{'O', '2', 'E', 'X'};
    const auto found = std::search(positional.begin(), positional.end(), magic.begin(), magic.end());
    DOCTEST_REQUIRE(found != positional.end());
    const auto extension = found - positional.begin();
    SERIAL::Reader_ reader(positional.data() + extension, positional.size() - extension, "test extension underflow", true);
    reader.Skip(8);
    const auto payload = reader.Read_Uint32();
    const auto count = reader.Read_Uint32();
    constexpr uint32_t spare_count = MAX_SHIPS - 1;
    const auto section = positional.size();
    positional.resize(section + SAVEGAME::SECTION_HEADER_SIZE + spare_count);
    SERIAL::Writer_ header(positional.data() + extension, SAVEGAME::EXTENSION_HEADER_SIZE, "test extension overflow");
    SAVEGAME::Write_Extension_Header(&header, payload - count * SAVEGAME::SECTION_HEADER_SIZE + spare_count, count + 1);
    SERIAL::Writer_ tail(positional.data() + section, positional.size() - section, "test reservation overflow");
    SAVEGAME::Write_Section_Header(&tail, SAVEGAME::SECTION_TYPE_LEGACY_SHIP_RESERVATIONS,
        SAVEGAME::SECTION_FORMAT_VERSION, 0, spare_count);
    std::vector<uint8_t> owners(spare_count, 0);
    owners[0] = 0xff;
    owners[1] = NONPLAYER_SHIP_TYPE_ANTARAN;
    tail.Write_Int8(-1);
    tail.Write_Int8(MAX_PLAYERS);

    std::string error;
    DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, positional, &error));
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, Make_Save(true, 1), &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, Make_Save(true, 1, 0, nullptr, false, owners), &error));
    DOCTEST_CHECK_MESSAGE(turn_oracle::Compare_Files(canonical, actual, &error), error);
    DOCTEST_CHECK_MESSAGE(turn_oracle::Compare_Files(actual, canonical, &error), error);
    owners[0] = 1;
    DOCTEST_REQUIRE(turn_oracle::Write_File(actual, Make_Save(true, 1, 0, nullptr, false, owners), &error));
    DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(canonical, actual, &error));
    DOCTEST_CHECK(error.find("reservation mismatch at row 1") != std::string::npos);
}

DOCTEST_TEST_CASE("oracle projects only an absent ship's empty redirect metadata") {
    s_history_fixture fixture;
    const auto canonical = turn_oracle::Turn_Path(fixture.directory, 0);
    const auto actual = turn_oracle::Turn_Path(fixture.directory, 1);
    for (const int kind : {1, 2}) {
        auto positional = Make_Save(false, kind);
        auto keyed = Make_Save(true, kind);
        std::string error;
        const auto compare = [&]() {
            DOCTEST_REQUIRE(turn_oracle::Write_File(canonical, positional, &error));
            DOCTEST_REQUIRE(turn_oracle::Write_File(actual, keyed, &error));
            return turn_oracle::Compare_Files(canonical, actual, &error);
        };
        DOCTEST_REQUIRE_MESSAGE(compare(), error);
        DOCTEST_REQUIRE_MESSAGE(turn_oracle::Compare_Files(actual, canonical, &error), error);
        const auto magic = std::array<uint8_t, 4>{'O', '2', 'E', 'X'};
        const auto extension = std::search(keyed.begin(), keyed.end(), magic.begin(), magic.end());
        DOCTEST_REQUIRE(extension != keyed.end());
        *(extension - sizeof(uint32_t)) = 1; // Redirect stardate, including for a vacant row.
        DOCTEST_CHECK_FALSE(compare());
        DOCTEST_CHECK_FALSE(turn_oracle::Compare_Files(actual, canonical, &error));
    }
}
