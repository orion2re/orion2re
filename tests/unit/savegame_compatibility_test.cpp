#include "pch.h"

#include "doctest/doctest.h"

#include "config/config_loader.h"
#include "game/colony_roster_serialization.h"
#include "game/savegame.h"
#include "game/save_sections.h"
#include "game/game_origin.h"
#include "game/ship_serialization.h"
#include "game/leader_serialization.h"
#include "game/star_serialization.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_registry.h"
#include "../fixtures/game_state.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace {
    namespace fs = std::filesystem;

    struct Config_Scope_ {
        game::s_game& owner;
        fs::path temp_path;

        ~Config_Scope_() {
            orion2re::lua::Shutdown_Lua(owner);
            config::Shutdown_Config_Loader(owner);
            vfs::Shutdown();
            if (!temp_path.empty()) {
                std::error_code error;
                fs::remove_all(temp_path, error);
            }
        }
    };
} // namespace

DOCTEST_TEST_CASE("every released savegame version loads through the game runtime") {
    auto storage = std::make_unique<game::s_game>();
    auto& owner = *storage;
    auto& game_state = owner.world;
    Config_Scope_ config_scope{owner, {}};
    test::s_saved_value saved_origin(game_origin::state);
    // The v0 Doom Star design migration normally gets this name from the game assets.
    char doom_star_name[] = "Doom Star";
    test::s_saved_value hull_name(TECHDATA::hull_data[HULL_DOOM_STAR].name);
    TECHDATA::hull_data[HULL_DOOM_STAR].name = doom_star_name;
    DOCTEST_REQUIRE(vfs::Init(SAVEGAME_TEST_DATA_DIR));
    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    DOCTEST_INFO(diagnostic.message);
    DOCTEST_REQUIRE(config::Load_Startup_Config(owner,
        "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic));

    constexpr uint16_t last_fixture_version = 8;
    for (uint16_t version = 0; version <= last_fixture_version; ++version) {
        const std::string name = "savegame_v" + std::to_string(version) + ".sav";
        DOCTEST_INFO(name);
        std::ifstream file(SAVEGAME_TEST_DATA_DIR "/" + name, std::ios::binary | std::ios::ate);
        DOCTEST_REQUIRE(file.is_open());
        const std::streamoff size = file.tellg();
        DOCTEST_REQUIRE(size > 0);
        DOCTEST_REQUIRE(size <= SAVEGAME::BUFFER_CAPACITY);
        std::vector<uint8_t> bytes(static_cast<size_t>(size));
        file.seekg(0);
        DOCTEST_REQUIRE(file.read(reinterpret_cast<char*>(bytes.data()), size));

        s_current_design design{};
        test::s_saved_value saved_design{MOX::design};
        test::s_saved_value saved_settings{MOX::settings};
        test::s_saved_value saved_player{MOX::local_player};
        MOX::design = &design;
        MOX::settings = {};
        MOX::local_player = game::id_player{0};
        game_state = std::move(*std::make_unique<game::s_game_state>());
        game_state.stardate = 35000;
        for (auto& leader : game_state.leaders) {
            leader.employer = game::NO_PLAYER;
            leader.status = -1;
        }

        SERIAL::Reader_ reader(bytes.data(), static_cast<uint32_t>(size), "invalid save fixture", true);
        SAVEGAME::s_metadata metadata = {};
        s_settings settings = {};
        uint32_t seed = 0;
        std::string error;
        DOCTEST_INFO(error);
        DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed, &error));
        DOCTEST_CHECK_FALSE(reader.Failed());
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK((metadata.header ==
            (version == 0 ? SAVEGAME::LEGACY_HEADER : SAVEGAME::VERSIONED_HEADER)));
        DOCTEST_CHECK((metadata.version == version));
        // The unchanged classic and released-format fixtures have patterned nonzero contact bytes.
        DOCTEST_CHECK(game_state.players[0].contact == game::player_bitmap::All());
        DOCTEST_CHECK(game_origin::Valid_Date(game_origin::state.date));
        if (version >= 8) {
            DOCTEST_CHECK(game_origin::state.date.year == 2026);
            DOCTEST_CHECK(game_origin::state.date.month == 11);
            DOCTEST_CHECK(game_origin::state.date.day == 29);
            DOCTEST_CHECK(std::string(game_origin::state.player_names) == "_ir_tom");
            DOCTEST_CHECK_FALSE(metadata.has_ship_slot_reservations);
            const auto extent = game_state.ship_slots.size();
            const auto tail = MAX_SHIPS - extent;
            DOCTEST_REQUIRE(tail >= 3);
            const uint8_t magic[]{'O', '2', 'E', 'X'};
            const auto extension = std::find_end(bytes.begin(), bytes.end(), std::begin(magic), std::end(magic));
            DOCTEST_REQUIRE(extension != bytes.end());
            const auto offset = extension - bytes.begin();
            SERIAL::Reader_ old_header(bytes.data() + offset, bytes.size() - offset, "legacy extension underflow");
            old_header.Skip(8);
            const auto old_size = old_header.Read_Uint32();
            const auto old_count = old_header.Read_Uint32();
            DOCTEST_REQUIRE(offset + SAVEGAME::EXTENSION_HEADER_SIZE + old_size == bytes.size());
            auto with_reservations = bytes;
            with_reservations.resize(bytes.size() + SAVEGAME::SECTION_HEADER_SIZE + tail, 0xff);
            SERIAL::Writer_ header(with_reservations.data() + offset, SAVEGAME::EXTENSION_HEADER_SIZE, "extension header overflow");
            SAVEGAME::Write_Extension_Header(&header, old_size - old_count * SAVEGAME::SECTION_HEADER_SIZE + tail, old_count + 1);
            SERIAL::Writer_ reserves(with_reservations.data() + bytes.size(), SAVEGAME::SECTION_HEADER_SIZE + tail, "reservations overflow");
            SAVEGAME::Write_Section_Header(&reserves, SAVEGAME::SECTION_TYPE_LEGACY_SHIP_RESERVATIONS, 1, 0, tail);
            reserves.Write_Int8(1);
            reserves.Write_Int8(NONPLAYER_SHIP_TYPE_ANTARAN);
            SERIAL::Reader_ with_tail(with_reservations.data(), with_reservations.size(), "SSRV fixture underflow", true);
            DOCTEST_REQUIRE_MESSAGE(FILEDEF::Read_Game_For_Play(owner, &with_tail, &metadata, &settings, &seed, &error), error);
            DOCTEST_CHECK(metadata.has_ship_slot_reservations);
            DOCTEST_CHECK(ship_slots::Owner(game_state, extent) == game::owner_slot{1});
            DOCTEST_CHECK(ship_slots::Owner(game_state, extent + 1) == game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
            DOCTEST_CHECK(ship_slots::Owner(game_state, extent + 2) == game::NO_OWNER);
            const auto imported_owners = game_state.spare_ship_owners;
            std::vector<uint8_t> keyed_bytes(SAVEGAME::BUFFER_CAPACITY);
            SERIAL::Writer_ keyed_writer(keyed_bytes.data(), keyed_bytes.size(), "keyed reservation save overflow");
            DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Write_Game(owner, game::current_session, settings,
                game_origin::state, &keyed_writer, metadata.description, seed, &error), error);
            game_state.spare_ship_owners.fill(game::NO_OWNER);
            SERIAL::Reader_ keyed_reader(keyed_bytes.data(), keyed_writer.Length(), "keyed reservation save underflow", true);
            DOCTEST_REQUIRE_MESSAGE(FILEDEF::Read_Game_For_Play(owner, &keyed_reader, &metadata, &settings, &seed, &error), error);
            DOCTEST_CHECK(keyed_reader.Remaining() == 0);
            DOCTEST_CHECK(metadata.version == SAVEGAME::CURRENT_VERSION);
            DOCTEST_CHECK(metadata.has_ship_slot_reservations);
            DOCTEST_CHECK(game_state.ship_slots.size() == extent);
            DOCTEST_CHECK(game_state.spare_ship_owners == imported_owners);
            SERIAL::Reader_ without_tail(bytes.data(), bytes.size(), "v8 fixture underflow", true);
            DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Read_Game(owner, &without_tail, &metadata, &settings, &seed, &error), error);
        }
        constexpr char description[sizeof(metadata.description)] = "Exhaustive save state";
        DOCTEST_CHECK(memcmp(metadata.description, description, sizeof(description)) == 0);
        DOCTEST_CHECK((metadata.stardate == 35123));
        DOCTEST_CHECK(seed == 0xCAFEBABE);
        DOCTEST_CHECK(game_state.next_colony_id == 249);
        DOCTEST_CHECK(game_state.planets.size() == 359);
        DOCTEST_REQUIRE(game_state.planet_order.size() == 359);
        DOCTEST_CHECK(game_state.planet_order.front() == game::id_planet{0});
        DOCTEST_CHECK(game_state.planet_order.back() == game::id_planet{358});
        DOCTEST_CHECK(game_state.next_planet_id == 359);
        DOCTEST_CHECK(std::ssize(game_state.stars) == 71);
        DOCTEST_CHECK(game_state.ship_slots.size() == 499);
        DOCTEST_CHECK(MOX::cur_map_x == -144);

        // Assert the migrated values, not just successful parsing. Copy packed fields
        // by value rather than having doctest bind a potentially misaligned reference.
        DOCTEST_REQUIRE(game_state.planets.contains(game::id_planet{0}));
        DOCTEST_CHECK(game_state.planets.at(game::id_planet{0}).food_per_farmer == 54);
        DOCTEST_CHECK((game_state.antarans.offensive_titan_built == (version >= 3 ? 1 : 0)));
        DOCTEST_CHECK((game_state.antarans.offensive_limit_exhausted_mask == (version >= 3 ? 4 : 0)));
        const auto& settler = game_state.players[0].settlers[ORIGINAL_MAX_FREIGHTED_SETTLERS];
        DOCTEST_CHECK(settler.source_colony == game::id_colony{version >= 3 ? 4u : 0u});
        DOCTEST_CHECK(settler.destination == game::id_planet{version >= 3 ? 3u : 0u});
        DOCTEST_CHECK(settler.race == (version >= 3 ? 2 : 0));
        DOCTEST_CHECK(settler.eta == 0);
        DOCTEST_CHECK(settler.profession == 0);
        const auto& first_ship = ship_slots::At(game_state, 0);
        DOCTEST_CHECK(first_ship.prior_jump_gate_destination == (version >= 4 ? game::id_star{3} : game::NO_STAR));
        DOCTEST_CHECK((first_ship.prior_jump_gate_stardate == (version >= 4 ? 35122 : 0)));
        DOCTEST_CHECK_FALSE(game_state.colonies.contains(game::id_colony{0}));
        // The synthetic legacy records contain dangling and out-of-range links.
        DOCTEST_CHECK_FALSE(game_state.colonies.contains(game::id_colony{3}));
        DOCTEST_CHECK(game_state.colonies.at(game::id_colony{60}).buildings_scrapped_this_turn == 1);
        DOCTEST_CHECK(game_state.planets.at(game::id_planet{292}).colony_id == game::id_colony{60});
        DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner) ==
            (version >= 3 ? "Loaded config: base_game" : ""));
        if (version == 8) {
            const std::vector<uint8_t>* identity = nullptr;
            DOCTEST_REQUIRE(config::Get_Canonical_Active_Config_Identity(owner, &identity, &diagnostic));
            auto registry = *orion2re::lua::Get_Active_Registry(owner);
            DOCTEST_REQUIRE(orion2re::lua::Finalize_Registry_Fingerprint_With_Config_Identity(
                &registry, identity, &error));
            const auto& hash = registry.synchronized_config_hash;
            DOCTEST_REQUIRE(hash.starts_with("v3:"));
            DOCTEST_CHECK(std::search(bytes.begin(), bytes.end(), hash.begin(), hash.end()) == bytes.end());

            std::vector<uint8_t> resaved(SAVEGAME::BUFFER_CAPACITY);
            SERIAL::Writer_ writer(resaved.data(), static_cast<uint32_t>(resaved.size()), "v8 resave overflow");
            auto session = game::current_session;
            session.game_type = metadata.game_type;
            DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Write_Game(owner, session, settings,
                game_origin::state, &writer, description, seed, &error), error);
            resaved.resize(writer.Length());
            DOCTEST_CHECK(std::search(resaved.begin(), resaved.end(), hash.begin(), hash.end()) != resaved.end());
            SERIAL::Reader_ resaved_reader(resaved.data(), writer.Length(), "invalid v8 resave", true);
            DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &resaved_reader, &metadata, &settings, &seed, &error));
            DOCTEST_CHECK(metadata.version == SAVEGAME::CURRENT_VERSION);
            DOCTEST_CHECK(seed == 0xCAFEBABE);
            DOCTEST_CHECK(resaved_reader.Remaining() == 0);
        }

        if (version == 8) {
            const auto expected = std::make_unique<game::s_game_state>(game_state);
            const auto origin = game_origin::state;
            std::vector<uint8_t> current(SAVEGAME::BUFFER_CAPACITY);
            SERIAL::Writer_ writer(current.data(), current.size(), "v9 conversion overflow");
            auto session = game::current_session;
            session.game_type = metadata.game_type;
            DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Write_Game(owner, session, settings,
                game_origin::state, &writer, description, seed, &error), error);
            SERIAL::Reader_ converted(current.data(), writer.Length(), "v9 conversion underflow", true);
            DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &converted, &metadata, &settings, &seed, &error));
            DOCTEST_CHECK(metadata.version == 9);
            DOCTEST_CHECK(converted.Remaining() == 0);
            DOCTEST_CHECK(seed == 0xCAFEBABE);
            DOCTEST_CHECK(game_state.players == expected->players);
            DOCTEST_CHECK(game_state.leaders == expected->leaders);
            DOCTEST_CHECK(game_state.stars == expected->stars);
            DOCTEST_CHECK(game_state.planets == expected->planets);
            DOCTEST_CHECK(game_state.colonies == expected->colonies);
            DOCTEST_CHECK(game_state.ships == expected->ships);
            DOCTEST_CHECK(game_origin::state.date.year == origin.date.year);
            DOCTEST_CHECK(game_origin::state.date.month == origin.date.month);
            DOCTEST_CHECK(game_origin::state.date.day == origin.date.day);
            DOCTEST_CHECK(std::string(game_origin::state.player_names) == origin.player_names);
        }

        const auto saved_extent = version == 0 ? size_t{ORIGINAL_MAX_SHIPS} : game_state.ship_slots.size();
        const game::owner_slot antaran{NONPLAYER_SHIP_TYPE_ANTARAN};
        int quota = 0;
        for (const auto& count : game_state.antarans.offensive_ships) quota += count;
        quota = quota > 20 ? 20 : std::max(quota, 0) + 2;
        size_t first = MAX_SHIPS;
        int saved_reservations = 0;
        int total_reservations = 0;
        for (size_t slot = 0; slot < MAX_SHIPS; ++slot) {
            if (ship_slots::Available(game_state, slot) && ship_slots::Owner(game_state, slot) == antaran) {
                first = std::min(first, slot);
                ++total_reservations;
                if (slot < saved_extent) ++saved_reservations;
            }
        }
        if (game_state.creation_budget.enabled) {
            DOCTEST_CHECK(game_state.creation_budget.nonplayer_ships == quota);
            first = ship_slots::First_Available_Reservation(game_state, antaran);
            DOCTEST_CHECK(entity_allocation::Valid(game_state, game_state.creation_budget));
        } else {
            DOCTEST_REQUIRE(total_reservations == std::max(quota, saved_reservations));
            if (saved_reservations < quota) DOCTEST_CHECK(ship_slots::Owner(game_state, saved_extent) == antaran);
        }
        DOCTEST_REQUIRE(first < MAX_SHIPS);
        const auto& star = game_state.stars.at(game_state.star_order.front());
        const auto spawned = SHIPMOVE::Create_Nonplayer_Ship(game_state, antaran, nullptr, star.x, star.y,
            MOX::game_type == 2 || MOX::game_type == 3 ? std::optional{MOX::local_player} : std::nullopt);
        DOCTEST_REQUIRE(spawned != game::NO_SHIP);
        DOCTEST_CHECK(game_state.ships.at(spawned).owner == antaran);
        DOCTEST_CHECK(game_state.ship_slots[first] == spawned);

        if (version == 7 || version == 8) {
            // Exercise the old single-player reservation policy separately from
            // the online fixture's conversion to allowance pools.
            bytes[45] = 0; // game_type in the frozen versioned header.
            constexpr size_t colony_count_offset = sizeof(uint32_t) + sizeof(metadata.description) +
                sizeof(int32_t) + sizeof(int8_t) + sizeof(uint16_t) + sizeof(s_settings) + sizeof(uint32_t);
            SERIAL::Reader_ layout(bytes.data(), bytes.size(), "invalid v7 colony fixture", true);
            layout.Skip(colony_count_offset);
            const auto colony_count = layout.Read_Uint16();
            const auto colony_records = layout.Length();
            layout.Skip(colony_count * SERIAL::LEGACY_COLONY_BYTES);
            const auto planet_count = layout.Read_Uint16();
            layout.Skip(planet_count * SERIAL::NARROW_COLONY_PLANET_BYTES);
            const auto star_count = layout.Read_Uint16();
            const auto star_records = layout.Length();
            constexpr size_t star_bytes = SERIAL::NARROW_LINK_STAR_BYTES - 10;
            constexpr size_t priority_offset = SERIAL::NARROW_WFI_OFFSET - 3;
            DOCTEST_REQUIRE(layout.Require(star_count * star_bytes));
            DOCTEST_REQUIRE(colony_count == 249);
            DOCTEST_REQUIRE(game_state.player_count >= 2);

            // Released v7/v8 share positional sections; player records are 0xf0e bytes.
            layout.Skip(star_count * star_bytes + MAX_LEADERS * SERIAL::LEGACY_LEADER_BYTES);
            DOCTEST_REQUIRE(layout.Read_Uint16() == game_state.player_count);
            layout.Skip(MAX_PLAYERS * 0xf0e);
            const auto ship_count = layout.Read_Uint16();
            const auto ship_records = layout.Length();
            DOCTEST_REQUIRE(ship_count == 499);
            DOCTEST_REQUIRE(layout.Require(ship_count * SERIAL::LEGACY_SHIP_RECORD_BYTES));
            for (const auto [status, location] : {
                std::pair{0, static_cast<int>(star_count + 1)},
                std::pair{0, 0},
                std::pair{0, static_cast<int>(star_count)},
                std::pair{5, static_cast<int>(star_count + 1)}}) {
                DOCTEST_CAPTURE(status);
                DOCTEST_CAPTURE(location);
                auto candidate = bytes;
                constexpr size_t hull_slot = 63;
                const auto record = ship_records + hull_slot * SERIAL::LEGACY_SHIP_RECORD_BYTES;
                candidate[record + SERIAL::SHIP_LOCATION_OFFSET - 1] = static_cast<uint8_t>(status);
                candidate[record + SERIAL::SHIP_LOCATION_OFFSET] = static_cast<uint8_t>(location);
                candidate[record + SERIAL::SHIP_LOCATION_OFFSET + 1] = static_cast<uint8_t>(location >> 8);
                SERIAL::Reader_ import(candidate.data(), static_cast<uint32_t>(candidate.size()), "v7 ship destination underflow", true);
                DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &import, &metadata, &settings, &seed, &error));
                const auto& ship = game_state.ships.at(game::id_ship{hull_slot});
                DOCTEST_CHECK(ship.status == (location > star_count ? 5 : status));
                if (status != 5 && location > star_count) DOCTEST_CHECK(ship.position == game::NO_SHIP_LOCATION);
                DOCTEST_CHECK(SERIAL::Ship_Star_References_Are_Valid(ship, game_state));
                if (location == star_count) DOCTEST_CHECK(ship.position.target == game::e_ship_target::antares);
                std::vector<uint8_t> current(SAVEGAME::BUFFER_CAPACITY);
                SERIAL::Writer_ save(current.data(), static_cast<uint32_t>(current.size()), "v9 imported ship overflow");
                DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
                    game_origin::state, &save, description, seed, &error));
                SERIAL::Reader_ reload(current.data(), save.Length(), "v9 imported ship underflow", true);
                DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reload, &metadata, &settings, &seed, &error));
            }

            // Restore the unmodified v7 world before testing reservation repair.
            SERIAL::Reader_ original(bytes.data(), static_cast<uint32_t>(bytes.size()), "v7 fixture underflow", true);
            DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &original, &metadata, &settings, &seed, &error));

            // Preserve one claim inside the saved extent, for a different player.
            for (size_t i = 0; i < colony_count; ++i) bytes[colony_records + i * SERIAL::LEGACY_COLONY_BYTES + 1] = 0xff;
            bytes[colony_records] = 0xff; // no owner
            bytes[colony_records + 1] = 1; // allocated to player 1
            bytes[colony_records + 2] = bytes[colony_records + 3] = 0xff; // no planet
            for (size_t i = 0; i < star_count; ++i) bytes[star_records + i * star_bytes + priority_offset] = 0xff;

            game::id_planet target = game::NO_PLANET;
            size_t demand = 0;
            for (const auto& [key, system] : game_state.stars) {
                for (const auto& link : system.orbit_planet_ids) {
                    const auto site = game_state.planets.find(link);
                    if (site != game_state.planets.end() && site->second.colony_id == game::NO_COLONY) {
                        ++demand;
                        if (site->second.star_id == key) target = link;
                    }
                }
                if (target != game::NO_PLANET) {
                    DOCTEST_REQUIRE(key.id < star_count);
                    bytes[star_records + key.id * star_bytes + priority_offset] = 0;
                    break;
                }
                demand = 0;
            }
            DOCTEST_REQUIRE(target != game::NO_PLANET);

            SERIAL::Reader_ modified(bytes.data(), bytes.size(), "invalid v7 reservation fixture", true);
            DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &modified, &metadata, &settings, &seed, &error));
            DOCTEST_CHECK(game_state.colony_reservations[0].empty());
            DOCTEST_CHECK(game_state.colony_reservations[1] == std::vector{game::id_colony{249}});

            SERIAL::Reader_ for_play(bytes.data(), bytes.size(), "invalid v7 reservation fixture", true);
            DOCTEST_REQUIRE(FILEDEF::Read_Game_For_Play(owner, &for_play, &metadata, &settings, &seed, &error));
            DOCTEST_CHECK(game_state.next_colony_id == colony_count);
            DOCTEST_CHECK(game_state.colony_reservations[1] == std::vector{game::id_colony{249}});
            DOCTEST_REQUIRE(game_state.colony_reservations[0].size() == demand);
            const auto first_claim = game_state.colony_reservations[0].front();
            DOCTEST_CHECK(first_claim == game::id_colony{250});
            DOCTEST_REQUIRE(COLONIZE::Found_Settlement(owner, target, game::id_player{0}, true));
            DOCTEST_CHECK(game_state.planets.at(target).colony_id == first_claim);
            DOCTEST_CHECK(game_state.colony_reservations[0].size() == demand - 1);
        }
    }
}

DOCTEST_TEST_CASE("a save loads a renamed mod and resaves with its canonical ID") {
    test::s_local_game state;
    auto& owner = state.owner;
    Config_Scope_ config_scope{owner, {}};
    test::s_saved_value saved_origin(game_origin::state);
    DOCTEST_REQUIRE(vfs::Init(SAVEGAME_TEST_DATA_DIR));

    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    DOCTEST_INFO(diagnostic.message);
    DOCTEST_REQUIRE(config::Load_Startup_Config(owner,
        "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic));
    std::ifstream fixture(SAVEGAME_TEST_DATA_DIR "/savegame_v8.sav", std::ios::binary);
    DOCTEST_REQUIRE(fixture.is_open());
    const std::vector<uint8_t> fixture_bytes((std::istreambuf_iterator<char>(fixture)), {});
    SAVEGAME::s_metadata metadata{};
    s_settings settings{};
    uint32_t seed = 0;
    std::string error;
    DOCTEST_INFO(error);
    const auto read_game = [&](const std::vector<uint8_t>& bytes) {
        SERIAL::Reader_ reader(bytes.data(), static_cast<uint32_t>(bytes.size()), "invalid save fixture", true);
        return SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed, &error);
    };
    const auto write_game = [&]() {
        std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
        SERIAL::Writer_ writer(bytes.data(), static_cast<uint32_t>(bytes.size()), "test save overflow");
        constexpr char description[sizeof(metadata.description)] = "Mod alias round trip";
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
            game_origin::state, &writer, description, seed));
        bytes.resize(writer.Length());
        return bytes;
    };
    DOCTEST_REQUIRE(read_game(fixture_bytes));

    config_scope.temp_path = fs::temp_directory_path() / ("orion2re-save-alias-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto mods = config_scope.temp_path / "mods";
    const auto write = [](const fs::path& path, const std::string& contents) {
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file << contents;
        file.close();
        DOCTEST_REQUIRE(file.good());
    };
    const auto manifest = [](const std::string& id, const std::string& name, const std::string& extra = {}) {
        return "{ id: '" + id + "', name: '" + name + "', version: '1.0.0',"
            " requires: { engine: '>=2.0.0 <3.0.0' }, config: 'main.cfg', " + extra + " }";
    };
    const std::string improved_manifest_fields = "lua: { api: 1, storage_version: 1 },"
        " dependencies: [{ id: 'v150', version: '1.0.0' }],";
    write(config_scope.temp_path / "user.cfg", "enable v150i;\n");
    write(mods / "v150/mod.json5", manifest("v150", "Basic"));
    write(mods / "v150/main.cfg", "");
    write(mods / "v150i/mod.json5", manifest("v150i", "Improved", improved_manifest_fields));
    write(mods / "v150i/main.cfg", "");
    write(mods / "v150i/main.lua", "local saved_value = 5\n");
    DOCTEST_REQUIRE(vfs::Set_User_Config_Path(config_scope.temp_path.string().c_str()));
    DOCTEST_REQUIRE(vfs::Set_User_Mods_Path(mods.string().c_str()));
    DOCTEST_REQUIRE(config::Load_Startup_Config(owner,
        "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic));
    const std::vector<config::s_mod_requirement> original = {{"v150i", "1.0.0"}, {"v150", "1.0.0"}};
    DOCTEST_REQUIRE(config::Get_Active_Config(owner)->required_mods == original);
    const auto original_save = write_game();
    DOCTEST_REQUIRE(read_game(original_save));
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner) == "Loaded config: Improved, Basic");

    fs::rename(mods / "v150i", mods / "improved");
    write(mods / "improved/mod.json5", manifest("improved", "Improved", improved_manifest_fields + " aliases: ['v150i'],"));
    DOCTEST_REQUIRE(read_game(original_save));
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner) == "Loaded config: Improved, Basic");
    const std::vector<config::s_mod_requirement> canonical = {{"improved", "1.0.0"}, {"v150", "1.0.0"}};
    DOCTEST_CHECK(config::Get_Active_Config(owner)->required_mods == canonical);
    const auto& runtimes = orion2re::lua::Get_Active_Registry(owner)->runtime_packages;
    DOCTEST_REQUIRE(runtimes.size() == 1);
    DOCTEST_CHECK(runtimes.front().package_id == "improved");
    const auto new_save = write_game();

    write(mods / "improved/mod.json5", manifest("improved", "Improved", improved_manifest_fields));
    DOCTEST_CHECK_FALSE(read_game(original_save));
    DOCTEST_CHECK(error.find("Required mod 'v150i' was not found") != std::string::npos);
    DOCTEST_REQUIRE(read_game(new_save));
    DOCTEST_CHECK(config::Get_Active_Config(owner)->required_mods == canonical);
}
