#include "pch.h"
#include "game/battle_results_serialization.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "game/colony_pop_serialization.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/colony_roster.h"

#include "doctest/doctest.h"

#include "config/config_loader.h"
#include "config/config_snapshot.h"
#include "game/savegame.h"
#include "game/leader_serialization.h"
#include "game/planet_serialization.h"
#include "game/player_contact_serialization.h"
#include "game/star_serialization.h"
#include "game/colony_serialization.h"
#include "game/colony_roster_serialization.h"
#include "game/ship_serialization.h"
#include "game/notice_serialization.h"
#include "game/event_serialization.h"
#include "game/settler_serialization.h"
#include "game/save_sections.h"
#include "game/game_origin.h"
#include "game/game_runtime.h"
#include "../fixtures/game_state.h"
#include "game/creation_serialization.h"
#include "game/history_serialization.h"
#include "game/antaran_serialization.h"
#include "game/council_queries.h"
#include "game/council_serialization.h"
#include "game/nebula_serialization.h"
#include "lua/lua_game_ship_identity.h"

#include <cstdio>
#include <cstring>
#include <vector>

// Some legacy game records are packed, so their members may be misaligned. Assertions
// on them use double parentheses so doctest compares the values directly
// instead of binding references to the packed members.

namespace TEST_CONFIG_SNAPSHOT {
    extern int commit_count;
    extern config::s_config_state committed_state;
    extern std::vector<config::s_mod_requirement> required_mods;
    extern bool reapply_succeeds;
    extern std::string reapply_error;
} // namespace TEST_CONFIG_SNAPSHOT

namespace TEST_LUA_SAVE {
    extern int finalize_fingerprint_count;
} // namespace TEST_LUA_SAVE

namespace {
    constexpr size_t LEGACY_PLANET_SIZE = SERIAL::LEGACY_PLANET_BYTES;
    constexpr size_t LEGACY_STAR_SIZE = 0x71;

    config::t_variable_id Variable_(const char* path) {
        config::t_variable_id variable_id = config::CONFIG_NO_VARIABLE;
        config::Find_Variable(path, std::strlen(path), &variable_id);
        return variable_id;
    }

    struct State_ {
        s_colony colonies[MAX_COLONIES] = {};
        s_planet_data planets[MAX_PLANETS] = {};
        s_star_data stars[MAX_STARS] = {};
        s_player players[MAX_PLAYERS] = {};
        s_ship_data ships[MAX_SHIPS] = {};
        s_nebula nebulas[MAX_NEBULAS] = {};
    };

    struct s_save_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& world = owner.world;
        test_ships::s_rows rows{world};
    };

    void Fill_Bytes_(void* data, size_t size, uint32_t seed) {
        uint8_t* bytes = static_cast<uint8_t*>(data);
        uint32_t value = seed;
        for (size_t i = 0; i < size; ++i) {
            value = value * 1664525u + 1013904223u;
            bytes[i] = static_cast<uint8_t>(value >> 24);
        }
    }

    std::unique_ptr<game::s_game_state> Legacy_Leaders_() {
        std::array<uint8_t, MAX_LEADERS * SERIAL::LEGACY_LEADER_BYTES> bytes;
        Fill_Bytes_(bytes.data(), bytes.size(), 4);
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "test leader underflow");
        auto state = std::make_unique<game::s_game_state>();
        DOCTEST_REQUIRE(SERIAL::Read_Leader_State(*state, reader, 7));
        return state;
    }

    constexpr uint32_t LEADER_IDS_BYTES = MAX_LEADERS * (SERIAL::LEADER_BYTES - SERIAL::LEGACY_LEADER_BYTES);
    constexpr size_t COLONY_RECORDS_OFFSET = sizeof(uint32_t) +
        sizeof(SAVEGAME::s_metadata::description) + sizeof(int32_t) +
        sizeof(int8_t) + sizeof(uint16_t) + sizeof(s_settings) + sizeof(uint32_t) + sizeof(uint16_t);

    uint32_t Pack_Freight_For_Older_Save_(const game::s_game_state& world, uint8_t* data, uint32_t size) {
        const size_t start = COLONY_RECORDS_OFFSET + 4 + world.colonies.size() * SERIAL::COLONY_BYTES;
        DOCTEST_REQUIRE(start + 2 <= size);
        SERIAL::Reader_ lists(data + start, size - start, "test colony list underflow");
        const auto reservations = lists.Read_Uint16();
        lists.Skip(reservations * SERIAL::COLONY_RESERVATION_BYTES);
        const auto keys = lists.Read_Uint32();
        lists.Skip(keys * SERIAL::COLONY_QUEUE_KEY_BYTES);
        const auto length = lists.Length();
        memmove(data + start, data + start + length, size - start - length);
        size -= length;
        const size_t player_count_offset = COLONY_RECORDS_OFFSET + 4 + world.colonies.size() * SERIAL::COLONY_BYTES +
            2 + 4 + static_cast<int16_t>(world.planets.size()) * SERIAL::PLANET_BYTES +
            2 + 4 + std::ssize(world.stars) * SERIAL::KEYED_STAR_BYTES + SERIAL::LEADER_STATE_BYTES;
        constexpr size_t contact_offset = 0x5e8;
        constexpr size_t sneak_offset = 0x82c;
        constexpr size_t opportunity_offset = 0x89c;
        const size_t player_size = 0xf0e + 2 + ORIGINAL_MAX_FREIGHTED_SETTLERS * (SERIAL::SETTLER_BYTES - 8)
            + 2 * (1 + MAX_PLAYERS) - (SERIAL::LEGACY_PLAYER_CONTACT_BYTES - 1);
        const size_t ships = player_count_offset + 2 + MAX_PLAYERS * player_size;
        const size_t reservation_bytes = MAX_SHIPS - world.ship_slots.size();
        const size_t report_count = ships + sizeof(uint16_t) + sizeof(uint32_t) +
            world.ship_slots.size() * SERIAL::KEYED_SHIP_RECORD_BYTES + reservation_bytes + 164 +
            world.geometry.nebula_count * SERIAL::NEBULA_BYTES + SERIAL::HISTORY_METADATA_BYTES;
        constexpr size_t antaran_bytes = 12 + 6 * HULL_CLASS_COUNT;
        const size_t tail = report_count + 2 + MAX_REPORTS * SERIAL::REPORT_BYTES + 1 + MAX_PLAYERS + BITMAP(MAX_STARS) +
            EVENT_COUNT * SERIAL::EVENT_BYTES + MAX_MESSAGES * SERIAL::MESSAGE_BYTES +
            3 * MAX_PLAYERS + 2 + 4 + sizeof(uint16_t) + 6 + antaran_bytes + 6 + 1000 + 2;
        constexpr size_t tail_records = MAX_PLAYERS * (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS);
        DOCTEST_REQUIRE(tail + tail_records * SERIAL::SETTLER_BYTES <= size);
        size_t read = player_count_offset + 2, write = read;
        const auto copy = [&](size_t length) {
            memmove(data + write, data + read, length);
            read += length;
            write += length;
        };
        const auto record = [&]() {
            SERIAL::Reader_ reader(data + read, SERIAL::SETTLER_BYTES, "test freight underflow");
            const auto settler = SERIAL::Read_Settler(reader);
            const uint64_t word = static_cast<uint16_t>(settler.source_colony.id) |
                (static_cast<uint64_t>(static_cast<uint16_t>(settler.destination.id)) << 16) |
                (static_cast<uint64_t>(settler.race & 15) << 32) |
                (static_cast<uint64_t>(settler.eta & 15) << 36) |
                (static_cast<uint64_t>(settler.profession & 3) << 40);
            SERIAL::Writer_ writer(data + write, 8, "test freight overflow");
            writer.Write_Uint64(word);
            read += SERIAL::SETTLER_BYTES;
            write += 8;
        };
        for (int player = 0; player < MAX_PLAYERS; ++player) {
            copy(41);
            // Legacy saved the low 16 bits of this reference; skip its high bytes.
            copy(2);
            read += 2;
            copy(0x42 - 43);
            for (int i = 0; i < ORIGINAL_MAX_FREIGHTED_SETTLERS; ++i) record();
            copy(contact_offset - 0x42 - ORIGINAL_MAX_FREIGHTED_SETTLERS * 8);
            const auto contact = game::player_bitmap::From_Byte(data[read++]);
            SERIAL::Writer_ contact_writer(data + write, SERIAL::LEGACY_PLAYER_CONTACT_BYTES, "test contact overflow");
            SERIAL::Write_Legacy_Player_Contact(contact_writer, contact);
            write += contact_writer.Length();
            copy(sneak_offset - contact_offset - SERIAL::LEGACY_PLAYER_CONTACT_BYTES);
            copy(2);
            read += 2;
            copy(opportunity_offset - sneak_offset - 2);
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                copy(2);
                read += 2;
            }
            copy(0xf0e - opportunity_offset - 2 * MAX_PLAYERS);
        }
        DOCTEST_REQUIRE(read == ships);
        copy(2);
        data[write - 1] &= ~(SERIAL::SHIP_RESERVATION_TAIL_FLAG >> 8);
        read += sizeof(uint32_t);
        for (int i = 0; i < static_cast<int16_t>(world.ship_slots.size()); ++i) {
            copy(SERIAL::SHIP_LOCATION_OFFSET);
            SERIAL::Reader_ location_reader(data + read, SERIAL::TYPED_SHIP_LOCATION_BYTES, "test location underflow");
            game::s_ship_location location;
            DOCTEST_REQUIRE(SERIAL::Read_Ship_Location(location_reader, location));
            const auto index = location.target == game::e_ship_target::antares ? std::ssize(world.stars) : location.star_id.id;
            const auto encoded = location.target == game::e_ship_target::none ? -1
                : static_cast<int16_t>(index + static_cast<uint8_t>(location.kind) * SHIP_LOCATION_STEP);
            SERIAL::Writer_ location_writer(data + write, sizeof(int16_t), "test location overflow");
            location_writer.Write_Int16(encoded);
            read += SERIAL::TYPED_SHIP_LOCATION_BYTES;
            write += sizeof(int16_t);
            copy(SERIAL::LEGACY_SHIP_RECORD_BYTES - SERIAL::SHIP_LOCATION_OFFSET - sizeof(int16_t));
            read += 2 * sizeof(uint32_t);
        }
        read += reservation_bytes;
        copy(report_count - read);
        copy(2);
        for (int i = 0; i < MAX_REPORTS; ++i) {
            s_report report{};
            SERIAL::Reader_ reader(data + read, SERIAL::REPORT_BYTES, "test report underflow");
            SERIAL::Read_Report(&reader, &report);
            SERIAL::Writer_ writer(data + write, SERIAL::LEGACY_REPORT_BYTES, "test report overflow");
            SERIAL::Write_Legacy_Report(&writer, &report);
            read += SERIAL::REPORT_BYTES;
            write += SERIAL::LEGACY_REPORT_BYTES;
        }
        copy(1 + MAX_PLAYERS + BITMAP(MAX_STARS));
        for (int i = 0; i < EVENT_COUNT; ++i) {
            game::s_event_data event{};
            SERIAL::Reader_ reader(data + read, SERIAL::EVENT_BYTES, "test event underflow");
            SERIAL::Read_Event(reader, world, event, i);
            SERIAL::Writer_ writer(data + write, SERIAL::LEGACY_EVENT_BYTES, "test event overflow");
            SERIAL::Write_Legacy_Event(writer, world, event, i);
            read += SERIAL::EVENT_BYTES;
            write += SERIAL::LEGACY_EVENT_BYTES;
        }
        for (int i = 0; i < MAX_MESSAGES; ++i) {
            s_MSG msg{};
            SERIAL::Reader_ reader(data + read, SERIAL::MESSAGE_BYTES, "test message underflow");
            SERIAL::Read_Message(&reader, &msg);
            SERIAL::Writer_ writer(data + write, SERIAL::LEGACY_MESSAGE_BYTES, "test message overflow");
            SERIAL::Write_Legacy_Message(&writer, &msg, &world);
            read += SERIAL::MESSAGE_BYTES;
            write += SERIAL::LEGACY_MESSAGE_BYTES;
        }
        copy(3 * MAX_PLAYERS + 2 + 4); // Queue partitions, display masks, council.
        // Released saves still have these two words ahead of the UI lock.
        std::fill_n(data + write, SAVEGAME::LEGACY_UNUSED_ANTARAN_BYTES, 0xa7);
        write += SAVEGAME::LEGACY_UNUSED_ANTARAN_BYTES;
        copy(tail - read);
        for (size_t i = 0; i < tail_records; ++i) record();
        for (size_t i = 0; i < world.ship_slots.size(); ++i) {
            SERIAL::Reader_ reader(data + read, sizeof(uint32_t), "test redirect underflow");
            const game::id_star key{reader.Read_Uint32()};
            SERIAL::Writer_ writer(data + write, sizeof(int16_t), "test redirect overflow");
            writer.Write_Int16(game::Star_Slot(world, key));
            read += sizeof(uint32_t);
            write += sizeof(int16_t);
            copy(sizeof(int32_t));
        }
        copy(size - read);
        return static_cast<uint32_t>(write);
    }

    uint32_t Strip_Planet_Ids_(uint8_t* data, uint32_t size, size_t colony_bytes = SERIAL::COLONY_FIELDS_BYTES) {
        auto* count_field = data + COLONY_RECORDS_OFFSET - 2;
        const uint16_t colony_records = count_field[0] | (count_field[1] << 8);
        if (colony_bytes == SERIAL::COLONY_FIELDS_BYTES) {
            auto* output = count_field + 2;
            auto* record = output + sizeof(uint32_t);
            for (int i = 0; i < colony_records; ++i) {
                record += sizeof(uint32_t);
                memmove(output, record, 4);
                memmove(output + 4, record + 6, colony_bytes - 6);
                output += colony_bytes - 2;
                record += colony_bytes;
            }
            memmove(output, record, data + size - record);
            size -= static_cast<uint32_t>(record - output);
            colony_bytes -= 2;
        }
        auto* count = data + COLONY_RECORDS_OFFSET + colony_records * colony_bytes;
        DOCTEST_REQUIRE(count + sizeof(uint16_t) + sizeof(uint32_t) <= data + size);
        const uint16_t slots = count[0] | (count[1] << 8);
        auto* write = count + sizeof(uint16_t);
        auto* read = write + sizeof(uint32_t);
        DOCTEST_REQUIRE(read + slots * SERIAL::PLANET_BYTES <= data + size);
        for (uint16_t slot = 0; slot < slots; ++slot) {
            read += sizeof(uint32_t);
            memmove(write, read, sizeof(uint16_t));
            memmove(write + 2, read + 4, sizeof(uint16_t));
            memmove(write + 4, read + 8, SERIAL::NARROW_COLONY_PLANET_BYTES - 4);
            read += SERIAL::PLANET_FIELDS_BYTES;
            write += SERIAL::NARROW_COLONY_PLANET_BYTES;
        }
        memmove(write, read, data + size - read);
        size -= static_cast<uint32_t>(read - write);

        // Historical fixtures also use the unflagged star count and narrow orbit links.
        auto* star_count = write;
        DOCTEST_REQUIRE(star_count + 2 <= data + size);
        const auto stars = star_count[0] | (star_count[1] << 8);
        write = star_count + 2;
        read = write + sizeof(uint32_t);
        DOCTEST_REQUIRE(read + stars * SERIAL::KEYED_STAR_BYTES <= data + size);
        constexpr size_t orbit_offset = SERIAL::NARROW_RELOCATION_OFFSET - 20;
        const auto copy = [&](size_t count) {
            memmove(write, read, count);
            write += count;
            read += count;
        };
        for (int i = 0; i < stars; ++i) {
            read += sizeof(uint32_t);
            copy(SERIAL::NARROW_WORMHOLE_OFFSET + 2);
            read += 2;
            copy(SERIAL::NARROW_WFI_OFFSET - SERIAL::NARROW_WORMHOLE_OFFSET);
            read += 2;
            copy(orbit_offset - SERIAL::NARROW_WFI_OFFSET - 2);
            for (int orbit = 0; orbit < 5; ++orbit) {
                copy(2);
                read += 2;
            }
            for (int player = 0; player < MAX_PLAYERS; ++player) {
                copy(2);
                read += 2;
            }
            copy(SERIAL::NARROW_LINK_STAR_BYTES - SERIAL::NARROW_RELOCATION_OFFSET - 2 * MAX_PLAYERS);
        }
        memmove(write, read, data + size - read);
        return size - static_cast<uint32_t>(read - write);
    }

    uint32_t Strip_Leader_Ids_(const game::s_game_state& world, uint8_t* data, uint32_t size) {
        std::array<uint8_t, SERIAL::LEADER_STATE_BYTES> roster;
        SERIAL::Writer_ writer(roster.data(), roster.size(), "test leader overflow");
        SERIAL::Write_Leader_State(world, writer);
        uint8_t* start = std::search(data, data + size, roster.begin(), roster.end());
        DOCTEST_REQUIRE(start != data + size);
        auto* read = start;
        auto* write = start;
        for (int slot = 0; slot < MAX_LEADERS; ++slot) {
            read += sizeof(uint32_t);
            memmove(write, read, SERIAL::LEGACY_LEADER_BYTES);
            const auto key = world.leaders[slot].star_location;
            if (key != game::NO_STAR) {
                const auto position = static_cast<uint16_t>(game::Star_Slot(world, key));
                write[SERIAL::LEGACY_LEADER_LOCATION_OFFSET] = static_cast<uint8_t>(position);
                write[SERIAL::LEGACY_LEADER_LOCATION_OFFSET + 1] = static_cast<uint8_t>(position >> 8);
            }
            read += SERIAL::LEGACY_LEADER_BYTES + sizeof(uint32_t);
            write += SERIAL::LEGACY_LEADER_BYTES;
        }
        memmove(write, read, data + size - read);
        return size - LEADER_IDS_BYTES;
    }

    void Fill_Ships_(s_ship_data* ships, uint32_t seed, bool classic = false) {
        uint32_t value = seed;
        for (int ship_idx = 0; ship_idx < (classic ? ORIGINAL_MAX_SHIPS : MAX_SHIPS); ++ship_idx) {
            uint8_t bytes[SERIAL::LEGACY_SHIP_RECORD_BYTES];
            for (auto& byte : bytes) {
                value = value * 1664525u + 1013904223u;
                byte = static_cast<uint8_t>(value >> 24);
            }
            SERIAL::Reader_ reader(bytes, sizeof(bytes), "test ship extent");
            DOCTEST_REQUIRE(SERIAL::Read_Ship_Record(&reader, &ships[ship_idx], classic ? 0 : 7, classic ? 71 : -1));
        }
    }

    void Bind_State_(game::s_game_state& world, const State_& state) {
        world.creation_budget = {};
        for (uint32_t i = 0; i < MAX_PLAYERS; ++i) {
            world.players[i] = state.players[i];
            world.players[i].id = game::id_player{i};
        }
        const auto extent = std::min(world.ship_slots.size(), std::size(state.ships));
        test_ships::Rows(world).assign(state.ships, state.ships + extent);
    }

    bool Is_Unused_Planet_(const s_planet_data& planet) {
        s_planet_data expected = {};
        expected.colony_id = game::NO_COLONY;
        expected.star_id = game::id_star{static_cast<uint32_t>(-1)};
        return memcmp(&planet, &expected, sizeof(planet)) == 0;
    }

    bool Is_Unused_Star_(const s_star_data& star) {
        s_star_data expected = {};
        expected.owner = game::NO_OWNER;
        expected.colonize_player = game::NO_OWNER;
        expected.wormhole_star_id = game::NO_STAR;
        expected.next_wfi_in_list = game::NO_STAR;
        std::ranges::fill(expected.officer_id, game::NO_LEADER);
        for (auto& link : expected.orbit_planet_ids) link = game::NO_PLANET;
        memset(expected.relocate_ship_to, 0xFF, sizeof(expected.relocate_ship_to));
        std::ranges::fill(expected.surrender_to, game::star_surrender_order::None());
        return star == expected;
    }

    void Fill_Messages_(game::s_game_state& world) {
        constexpr int legacy_colony_subtype_count = MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC + 1;
        for (int i = 0; i < MAX_MESSAGES; ++i) {
            s_MSG message{};
            message.msg_type = static_cast<int8_t>(
                i < MSG_TYPE_SCRAP_LEADER + 1 ? i
                    : i < MSG_TYPE_SCRAP_LEADER + legacy_colony_subtype_count + 1
                    ? MSG_TYPE_COLONY
                    : i % (MSG_TYPE_SCRAP_LEADER + 1));
            message.priority = static_cast<uint8_t>(i * 3);
            switch (message.msg_type) {
                case MSG_TYPE_COLONY:
                    message.u.colony.planet_id = SERIAL::Decode_Legacy_Planet_Reference(static_cast<uint8_t>(i));
                    message.u.colony.subtype = static_cast<MSG_COLONY_SUBTYPE>(
                        i >= MSG_TYPE_SCRAP_LEADER + 1 &&
                                i < MSG_TYPE_SCRAP_LEADER + legacy_colony_subtype_count + 1
                            ? i - (MSG_TYPE_SCRAP_LEADER + 1)
                            : i % legacy_colony_subtype_count);
                    switch (message.u.colony.subtype) {
                        case MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED:
                            message.u.colony.c.scrap.building_id = static_cast<int16_t>(100 + i);
                            message.u.colony.c.scrap.refund_bc = static_cast<int16_t>(200 + i);
                            break;
                        case MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED:
                            message.u.colony.c.build.completed_product = static_cast<int16_t>(100 + i);
                            message.u.colony.c.build.next_product = static_cast<int16_t>(200 + i);
                            message.u.colony.c.build.is_refit = (i & 1) != 0;
                            message.u.colony.c.build.auto_build_wording = static_cast<int8_t>(i);
                            break;
                        case MSG_COLONY_SUBTYPE_GENOCIDE:
                        case MSG_COLONY_SUBTYPE_ASSIMILATION:
                            message.u.colony.c.assimilation.population_group = static_cast<uint8_t>(i);
                            break;
                        case MSG_COLONY_SUBTYPE_STARVATION:
                            message.u.colony.c.starvation.food_shortfall = static_cast<int8_t>(i);
                            message.u.colony.c.starvation.industry_shortfall = static_cast<int8_t>(i + 1);
                            break;
                        case MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED:
                            message.u.colony.c.settlers.settlers = static_cast<int8_t>(i);
                            message.u.colony.c.settlers.over_limit = static_cast<int8_t>(i + 1);
                            message.u.colony.c.settlers.blockaded = (i & 1) != 0;
                            break;
                        case MSG_COLONY_SUBTYPE_REBELLION:
                            message.u.colony.c.rebels.owner_player = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
                            message.u.colony.c.rebels.rebels = static_cast<int8_t>(i);
                            message.u.colony.c.rebels.lost = static_cast<int8_t>(i / 2);
                            break;
                        case MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC:
                            message.u.colony.c.android_killed.race_idx = static_cast<int8_t>(i % MAX_PLAYERS);
                            break;
                        default:
                            break;
                    }
                    break;
                case MSG_TYPE_DECLARE_ALLIANCE:
                case MSG_TYPE_DECLARE_WAR:
                    message.u.players.player_a = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
                    message.u.players.player_b = game::id_player{static_cast<uint32_t>((i + 1) % MAX_PLAYERS)};
                    break;
                case MSG_TYPE_FINANCIAL:
                    message.u.financial.treasury_bc = static_cast<int16_t>(i * 2);
                    message.u.financial.surplus_bc = static_cast<int16_t>(i * 3);
                    break;
                case MSG_TYPE_LOST_SHIP:
                    message.u.lost_ship.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % MAX_STARS)}};
                    message.u.lost_ship.ship_idx = static_cast<int16_t>(i);
                    message.u.lost_ship.leader_idx = static_cast<int8_t>(i % MAX_LEADERS);
                    message.u.lost_ship.fate = static_cast<int8_t>(i % 4);
                    break;
                case MSG_TYPE_SCRAP_SHIP:
                    message.u.scrap_ship.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % MAX_STARS)}};
                    message.u.scrap_ship.refund_bc = static_cast<int16_t>(i * 5);
                    message.u.scrap_ship.ship_idx = static_cast<int16_t>(i);
                    break;
                case MSG_TYPE_LOST_COLONY:
                    message.u.lost_colony.planet_id = SERIAL::Decode_Legacy_Planet_Reference(static_cast<int16_t>(i));
                    message.u.lost_colony.reason = static_cast<int16_t>(i % 4);
                    message.u.lost_colony.leader_idx = static_cast<int16_t>(i % MAX_LEADERS);
                    message.u.lost_colony.colony_or_outpost = static_cast<int8_t>(i & 1);
                    break;
                case MSG_TYPE_HYPERSPACE_BEAST:
                    message.u.hyperspace_beast.ship_idx = static_cast<int16_t>(i);
                    message.u.hyperspace_beast.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    message.u.hyperspace_beast.officer_idx = static_cast<int8_t>(i % MAX_LEADERS);
                    message.u.hyperspace_beast.leader_status = static_cast<int8_t>(i % 6);
                    message.u.hyperspace_beast.victim_is_recipient = static_cast<int8_t>(i % 4);
                    break;
                case MSG_TYPE_LOST_ATTACKING_SPY:
                    message.u.lost_attacking_spy.player = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
                    break;
                case MSG_TYPE_LOST_DEFENDING_SPY:
                    message.u.lost_defending_spy.count = static_cast<int16_t>(i);
                    break;
                case MSG_TYPE_ARTEMIS:
                    message.u.artemis.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % MAX_STARS)}};
                    break;
                case MSG_TYPE_ARTEMIS_LEADER:
                    message.u.artemis_leader.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    message.u.artemis_leader.leader_idx = static_cast<int8_t>(i % MAX_LEADERS);
                    message.u.artemis_leader.fate = static_cast<int8_t>(i % 4);
                    break;
                case MSG_TYPE_FAILED_RETREAT:
                    message.u.retreat.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    message.u.retreat.reason = static_cast<int8_t>(i % 4);
                    message.u.retreat.ships_lost = static_cast<int16_t>(i);
                    message.u.retreat.leader_count = static_cast<int8_t>(i % 5);
                    break;
                case MSG_TYPE_SPY_ASSASSINATION:
                    message.u.spy_assassination.attacker = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
                    message.u.spy_assassination.defender = game::id_player{static_cast<uint32_t>((i + 1) % MAX_PLAYERS)};
                    message.u.spy_assassination.leader_slot = static_cast<int8_t>(i % MAX_LEADERS);
                    message.u.spy_assassination.leader_owner = game::id_player{static_cast<uint32_t>((i + 2) % MAX_PLAYERS)};
                    break;
                case MSG_TYPE_ANOMALY:
                    message.u.anomaly.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    break;
                case MSG_TYPE_DIPLOMACY:
                    message.u.diplomacy.message_kind = static_cast<int8_t>(i % 6);
                    message.u.diplomacy.first_player = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
                    message.u.diplomacy.second_player = game::id_player{static_cast<uint32_t>((i + 1) % MAX_PLAYERS)};
                    break;
                case MSG_TYPE_EEL_SPAWNED:
                case MSG_TYPE_EEL_VANISHED:
                    message.u.eel.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    break;
                case MSG_TYPE_ARTIFACTS:
                    message.u.artifacts.destination = {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(i % ORIGINAL_MAX_STARS)}};
                    message.u.artifacts.discovered_tech_apps[0] = static_cast<uint8_t>(i);
                    message.u.artifacts.discovered_tech_apps[1] = static_cast<uint8_t>(i + 1);
                    break;
                case MSG_TYPE_SCRAP_LEADER:
                    message.u.scrap_leader.leader_idx = static_cast<int8_t>(i % MAX_LEADERS);
                    break;
                default:
                    break;
            }
            world.messages[i] = s_message(message);
        }
    }

    void Fill_Reports_(game::s_game_state& world) {
        for (int i = 0; i < MAX_REPORTS; ++i) {
            auto& report = world.reports[i];
            const auto recipient = game::id_player{static_cast<uint32_t>(i % MAX_PLAYERS)};
            const game::id_player other{static_cast<uint32_t>((i + 1) % MAX_PLAYERS)};
            const auto id = game::id_planet{static_cast<uint32_t>(i)};
            switch (i % 4) {
                case 0: report = Make_Report(recipient, s_report_steal{game::NO_PLAYER, other, static_cast<int16_t>(i)}); break;
                case 1: report = Make_Report(recipient, s_report_enemy_steal{other, static_cast<int16_t>(i)}); break;
                case 2: report = Make_Report(recipient, s_report_sabotage{other, other, id, static_cast<uint8_t>(i)}); break;
                case 3: report = Make_Report(recipient, s_report_enemy_sabotage{other, id, static_cast<uint8_t>(i)}); break;
            }
        }
    }

    void Fill_State_(game::s_game_state& world, State_& state) {
        Fill_Bytes_(state.colonies, sizeof(state.colonies), 1);
        // Use representable links in fixtures also down-converted to old saves.
        for (uint32_t i = 0; i < MAX_COLONIES; ++i) {
            auto& colony = state.colonies[i];
            for (size_t j = 0; j < std::size(colony.pop); ++j) {
                colony.pop[j] = SERIAL::Decode_Colony_Pop(0xA5A50000u + i * 42 + j);
            }
            colony.owner = game::id_player{i % MAX_PLAYERS};
            colony.allocated_to = i % 2 ? game::NO_PLAYER : game::id_player{i % MAX_PLAYERS};
            std::array<int16_t, std::size(s_colony{}.producing) + 1> codes{};
            Fill_Bytes_(codes.data(), sizeof(codes), i + 1);
            for (size_t j = 0; j < std::size(colony.producing); ++j) colony.producing[j] = codes[j];
            colony.just_produced = codes.back();
            colony.planet_id = game::id_planet{i};
        }
        Fill_Bytes_(state.planets, sizeof(state.planets), 2);
        Fill_Bytes_(state.stars, sizeof(state.stars), 3);
        for (auto& star : state.stars) {
            std::ranges::fill(star.officer_id, game::NO_LEADER);
            star.officer_id[0] = game::id_leader{0};
            star.owner = game::owner_slot{static_cast<int8_t>(star.owner.code)};
            star.colonize_player = game::owner_slot{static_cast<int8_t>(star.colonize_player.code)};
            std::array<int8_t, MAX_PLAYERS> surrender_bytes{};
            std::memcpy(surrender_bytes.data(), star.surrender_to, surrender_bytes.size());
            for (size_t i = 0; i < surrender_bytes.size(); ++i) {
                star.surrender_to[i] = SERIAL::Decode_Star_Surrender(surrender_bytes[i]);
            }
        }
        world = std::move(*Legacy_Leaders_());
        Fill_Bytes_(state.players, sizeof(state.players), 5);
        const auto signed_byte_ref = [](auto& field) {
            field = game::id_player{static_cast<uint32_t>(static_cast<int8_t>(field.id))};
        };
        for (uint32_t i = 0; i < MAX_PLAYERS; ++i) {
            auto& player = state.players[i];
            player.id = game::id_player{i};
            player.contact = game::player_bitmap::Only_Slot(i) | game::player_bitmap::Only_Slot(MAX_PLAYERS - 1);
            player.offensive_stagepoint = game::NO_STAR;
            std::ranges::fill(player.diplomacy_system, game::NO_STAR);
            std::ranges::fill(player.diplomacy_proposal_system_bribe, game::NO_STAR);
            player.officer_for_hire = i == 0 ? game::id_leader{0} : game::NO_LEADER;
            player.last_attacker = game::owner_slot{static_cast<int8_t>(player.last_attacker.code)};
            signed_byte_ref(player.sneak_attack_player);
            signed_byte_ref(player.council_threat);
            signed_byte_ref(player.council_voted_for);
            signed_byte_ref(player.surrender_to);
            for (auto& target : player.diplomacy_proposal_war_player) signed_byte_ref(target);
            for (auto& target : player.reward_attack_player) signed_byte_ref(target);
            for (auto& target : player.trust_breaker_player) signed_byte_ref(target);
            for (auto& design : player.ship_designs) {
                design.previous_owner = game::owner_slot{static_cast<uint8_t>(design.previous_owner.code)};
            }
            world.players[i] = player;
        }
        Fill_Ships_(state.ships, 6);
        for (int i = 0; i < MAX_NEBULAS; ++i) {
            state.nebulas[i] = {static_cast<int16_t>(-300 + i), static_cast<int16_t>(500 + i), static_cast<int8_t>(i % 12)};
        }
        std::ranges::copy(state.nebulas, world.geometry.nebulas.begin());
        for (int i = 0; i < MAX_SHIPS; ++i) {
            state.ships[i].id = game::id_ship{static_cast<uint32_t>(i)};
            state.ships[i].position = {static_cast<game::e_ship_location>(i % 3), game::id_star{static_cast<uint32_t>(i % 512)}};
            state.ships[i].prior_jump_gate_destination = game::id_star{static_cast<uint32_t>(i % 512)};
            state.ships[i].prior_jump_gate_stardate = 35123;
        }
        Fill_Bytes_(&MOX::settings, sizeof(MOX::settings), 8);
        world.rules = MOX::Read_Rules(MOX::settings);
        std::array<uint8_t, SERIAL::ANTARAN_BASE_BYTES> antaran_bytes{};
        Fill_Bytes_(antaran_bytes.data(), antaran_bytes.size(), 9);
        SERIAL::Reader_ antaran_reader(antaran_bytes.data(), antaran_bytes.size(), "classic Antaran underflow");
        auto& antaran = world.antarans;
        DOCTEST_REQUIRE(SERIAL::Read_Antaran_Base(antaran_reader, antaran));
        antaran.offensive_titan_built = 1;
        antaran.offensive_limit_exhausted_mask = 0x05;
        constexpr size_t legacy_box_bytes = 14 * sizeof(int16_t);
        std::array<uint8_t, 5 * legacy_box_bytes> boxes{};
        Fill_Bytes_(boxes.data(), boxes.size(), 10);
        for (size_t i = 0; i < 5; ++i) {
            memcpy(&MOX::moveable_box[i], boxes.data() + i * legacy_box_bytes, legacy_box_bytes);
            MOX::moveable_box[i].star_id = game::NO_STAR;
        }
        MOX::moveable_box[0].id = 0;
        MOX::moveable_box[0].star_id = game::id_star{0};
        Fill_Bytes_(MOX::moveable_box_order, sizeof(MOX::moveable_box_order), 11);
        world.history_metadata = {12, 7, 21, 24, 27, 30};
        auto& progress = world.report_progress;
        Fill_Bytes_(progress.something_interesting_happened, sizeof(progress.something_interesting_happened), 13);
        Fill_Bytes_(progress.done_colonize_check, sizeof(progress.done_colonize_check), 14);
        std::array<uint8_t, EVENT_COUNT * SERIAL::LEGACY_EVENT_BYTES> events{};
        Fill_Bytes_(events.data(), events.size(), 15);
        for (int i = 0; i < EVENT_COUNT; ++i) {
            auto* bytes = events.data() + i * SERIAL::LEGACY_EVENT_BYTES;
            bytes[1] = 0;
            SERIAL::Reader_ reader(bytes, SERIAL::LEGACY_EVENT_BYTES, "test event underflow");
            SERIAL::Read_Event(reader, world, world.events.records[i], i, 7);
        }
        std::ranges::fill(world.first_message, 0);
        std::ranges::fill(world.message_capacity, 0);
        std::ranges::fill(world.message_count, 0);
        Fill_Reports_(world);
        Fill_Messages_(world);

        world.next_colony_id = 700;
        test_planets::Resize_Dense(900, world);
        test_stars::Resize(512, world);
        for (int i = 0; i < static_cast<int16_t>(world.planets.size()); ++i) {
            state.planets[i].star_id = game::id_star{static_cast<uint32_t>(i % std::ssize(world.stars))};
            state.planets[i].orbit = i % 5;
            state.planets[i].colony_id = game::NO_COLONY;
            state.planets[i].id = game::id_planet{static_cast<uint32_t>(i)};
            test_planets::Set(i, state.planets[i], world);
        }
        for (int i = 0; i < std::ssize(world.stars); ++i) {
            for (int j = 0; j < 5; ++j) state.stars[i].orbit_planet_ids[j] = game::id_planet{static_cast<uint32_t>((i * 5 + j) % static_cast<int16_t>(world.planets.size()))};
        }
        for (uint32_t i = 0; i < std::ssize(world.stars); ++i) {
            state.stars[i].id = game::id_star{i};
            test_stars::Set(i, state.stars[i], world);
        }
        world.player_count = 8;
        test_ships::Rows(world).assign(state.ships, state.ships + 1000);
        world.next_ship_id = 1000;
        MOX::local_player = game::id_player{7};
        MOX::max_map_scale = 31;
        MOX::max_zoom_count = 19;
        MOX::star_bg_index = 6;
        world.geometry.max_x = 311;
        world.geometry.max_y = 177;
        MOX::fleet_icon_button_count = 421;
        world.geometry.nebula_count = MAX_NEBULAS;
        world.report_count = MAX_REPORTS;
        progress.done_player_reports = game::player_bitmap::From_Byte(0xA5);
        progress.displayed_msgs = game::player_bitmap::From_Byte(0x5A);
        progress.displayed_gnn = game::player_bitmap::From_Byte(0xC3);
        world.council = {game::e_council_phase::other_nominee_won, 1777};
        game::current_session.save_load_ui_lock_code = 0xBEEF;
        world.events.last_event_stardate = 0x12345678;
        world.events.delay_count = -123;
        MOX::cur_map_scale = 23;
        MOX::cur_map_x = -144;
        MOX::cur_map_y = 155;
        world.stardate = 35123;
        MOX::game_type = 2;
    }

    void Clear_State_(game::s_game_state& world, State_& state) {
        memset(&state, 0, sizeof(state));
        std::ranges::fill(state.ships, s_ship_data{});
        world = std::move(*std::make_unique<game::s_game_state>());
        memset(&MOX::settings, 0, sizeof(MOX::settings));
        std::ranges::fill(MOX::moveable_box, s_movable_box{});
        memset(MOX::moveable_box_order, 0, sizeof(MOX::moveable_box_order));
        world.history_metadata = {};
        std::ranges::fill(world.report_progress.something_interesting_happened, 0);
        std::ranges::fill(world.report_progress.done_colonize_check, 0);
        std::ranges::fill(world.messages, s_message{});
        std::ranges::fill(world.first_message, 0);
        std::ranges::fill(world.message_capacity, 0);
        std::ranges::fill(world.message_count, 0);
        world.next_colony_id = 0;
        test_planets::Resize_Dense(0, world);
        test_stars::Resize(0, world);
        world.player_count = 0;
        ship_slots::Resize(world, 0);
        MOX::local_player = game::id_player{0};
        MOX::max_map_scale = 0;
        MOX::max_zoom_count = 0;
        MOX::star_bg_index = 0;
        MOX::fleet_icon_button_count = 0;
        world.geometry = {};
        world.report_progress.done_player_reports.reset();
        world.report_progress.displayed_msgs.reset();
        world.report_progress.displayed_gnn.reset();
        game::current_session.save_load_ui_lock_code = 0;
        MOX::cur_map_scale = 0;
        MOX::cur_map_x = 0;
        MOX::cur_map_y = 0;
    }

    bool Is_Zero_(const void* data, size_t size) {
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < size; ++i) {
            if (bytes[i] != 0) return false;
        }
        return true;
    }

    void Expand_Legacy_Planets_(s_planet_data* planets) {
        uint8_t legacy[ORIGINAL_MAX_PLANETS * LEGACY_PLANET_SIZE];
        Fill_Bytes_(legacy, sizeof(legacy), 2);
        for (size_t i = 0; i < ORIGINAL_MAX_PLANETS; ++i) {
            const uint8_t* source = legacy + i * LEGACY_PLANET_SIZE;
            SERIAL::Reader_ reader(source, LEGACY_PLANET_SIZE, "historical planet underflow");
            SERIAL::Read_Legacy_Planet(reader, planets[i], game::id_planet{static_cast<uint32_t>(i)}, 0);
            planets[i].star_id = game::id_star{static_cast<uint32_t>(i % (ORIGINAL_MAX_STARS - 1))};
            planets[i].orbit = i % 5;
        }
    }

    void Expand_Legacy_Stars_(s_star_data* stars) {
        uint8_t legacy[ORIGINAL_MAX_STARS * LEGACY_STAR_SIZE];
        Fill_Bytes_(legacy, sizeof(legacy), 3);
        SERIAL::Reader_ reader(legacy, sizeof(legacy), "legacy star underflow");
        for (uint32_t i = 0; i < ORIGINAL_MAX_STARS; ++i) {
            SERIAL::Read_Star_Payload(reader, stars[i], 0);
            stars[i].id = game::id_star{i};
            for (int j = 0; j < 5; ++j) stars[i].orbit_planet_ids[j] = game::id_planet{(i * 5 + j) % (ORIGINAL_MAX_PLANETS - 1)};
        }
    }

    void Check_Versioned_State_(game::s_game_state& world, const State_& expected) {
        auto projected = std::make_unique<game::s_game_state>(world);
        auto rows = test_ships::Rows(world);
        std::ranges::copy(expected.players, projected->players.begin());
        for (int i = 0; i < world.next_colony_id; ++i) {
            DOCTEST_CAPTURE(i);
            auto colony = expected.colonies[i];
            game::Import_Colony_Queue(*projected, colony, false);
            DOCTEST_CHECK(colony == world.colonies.at(game::id_colony{static_cast<uint32_t>(i)}));
        }
        for (const auto& [id, planet] : world.planets) {
            DOCTEST_CHECK(planet == expected.planets[id.id]);
        }
        for (const auto& [id, star] : world.stars) DOCTEST_CHECK(star == expected.stars[id.id]);
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            const auto& left = projected->players[i];
            const auto& right = world.players[i];
            DOCTEST_CHECK(right.id == game::id_player{static_cast<uint32_t>(i)});
            DOCTEST_CHECK(left == right);
        }
        for (int row = 0; row < static_cast<int16_t>(world.ship_slots.size()); ++row) {
            auto ship = expected.ships[row];
            if (ship.id == game::NO_SHIP) ship.id = game::id_ship{static_cast<uint32_t>(row)};
            DOCTEST_CHECK(ship == rows[row]);
        }
        DOCTEST_CHECK(std::ssize(rows) == static_cast<int16_t>(world.ship_slots.size()));
        DOCTEST_CHECK(std::ranges::equal(expected.nebulas, world.geometry.nebulas));
    }

    void Check_Legacy_State_Except_Players_(game::s_game_state& world, const State_& expected) {
        auto rows = test_ships::Rows(world);
        auto legacy_ships = std::make_unique<s_ship_data[]>(MAX_SHIPS);
        Fill_Ships_(legacy_ships.get(), 6, true);
        // Keep roster-sized comparison buffers off the sanitizer build's stack.
        std::vector<s_colony> expected_colonies(ORIGINAL_MAX_COLONIES);
        std::vector<s_planet_data> expected_planets(MAX_PLANETS);
        std::vector<s_star_data> expected_stars(MAX_STARS);
        const s_nebula expected_nebulas[ORIGINAL_MAX_NEBULAS] = {
            {-5827, -4708, 12}, {23771, 4365, -5}, {-30471, -29581, -102}, {-14393, 31083, -38},
        };
        constexpr size_t legacy_colony_size = 0x169;
        std::vector<uint8_t> legacy_colonies(ORIGINAL_MAX_COLONIES * legacy_colony_size);
        Fill_Bytes_(legacy_colonies.data(), legacy_colonies.size(), 1);
        for (int i = 0; i < ORIGINAL_MAX_COLONIES; ++i) {
            const auto* record = legacy_colonies.data() + i * legacy_colony_size;
            SERIAL::Reader_ reader(record, legacy_colony_size, "classic colony underflow");
            SERIAL::Read_Colony_With_Id(reader, expected_colonies[i], game::id_colony{static_cast<uint32_t>(i)}, 0);
            DOCTEST_CHECK(reader.Remaining() == 0);
        }
        Expand_Legacy_Planets_(expected_planets.data());
        // This fixture has no reciprocal colony links. Only the six records
        // pointing to real planets survive the import, with rebuilt backlinks.
        const std::map<uint32_t, uint32_t> surviving{{60, 292}, {128, 243}, {130, 78}, {135, 188}, {139, 212}, {157, 192}};
        for (auto& planet : expected_planets) planet.colony_id = game::NO_COLONY;
        for (const auto& [colony, planet] : surviving) expected_planets[planet].colony_id = game::id_colony{colony};
        Expand_Legacy_Stars_(expected_stars.data());
        auto projected = std::make_unique<game::s_game_state>(world);
        for (int i = 0; i < world.next_colony_id; ++i) {
            DOCTEST_CAPTURE(i);
            const auto live = world.colonies.find(game::id_colony{static_cast<uint32_t>(i)});
            if (!surviving.contains(i)) {
                DOCTEST_CHECK(live == world.colonies.end());
            } else {
                DOCTEST_REQUIRE(live != world.colonies.end());
                game::Import_Colony_Queue(*projected, expected_colonies[i]);
                DOCTEST_CHECK(live->second == expected_colonies[i]);
            }
        }
        for (const auto& [id, planet] : world.planets) {
            DOCTEST_CHECK(planet == expected_planets[id.id]);
        }
        for (const auto& [id, star] : world.stars) DOCTEST_CHECK(star == expected_stars[id.id]);
        DOCTEST_CHECK(world.leaders == Legacy_Leaders_()->leaders);
        int converted_locations = 0;
        for (int i = 0; i < static_cast<int16_t>(world.ship_slots.size()); ++i) {
            s_ship_data expected_ship = expected.ships[i];
            expected_ship.position = legacy_ships[i].position;
            expected_ship.prior_jump_gate_destination = game::NO_STAR;
            expected_ship.prior_jump_gate_stardate = 0;
            expected_ship.id = game::id_ship{static_cast<uint32_t>(i)};
            if (!SERIAL::Ship_Star_References_Are_Valid(expected_ship, world)) {
                expected_ship.status = 5;
                expected_ship.position = game::NO_SHIP_LOCATION;
                expected_ship.officer_id = game::NO_LEADER;
            }
            converted_locations += expected_ship.position.kind != game::e_ship_location::at_star;
            DOCTEST_CHECK(expected_ship == rows[i]);
        }
        DOCTEST_CHECK(std::ssize(rows) == static_cast<int16_t>(world.ship_slots.size()));
        for (int i = static_cast<int16_t>(world.ship_slots.size()); i < ORIGINAL_MAX_SHIPS; ++i) {
            DOCTEST_CHECK(world.spare_ship_owners[i] == expected.ships[i].owner);
        }
        DOCTEST_CHECK(converted_locations > 0);
        const auto& nebulas = world.geometry.nebulas;
        DOCTEST_CHECK(std::ranges::equal(expected_nebulas, std::span(nebulas).first(ORIGINAL_MAX_NEBULAS)));
        for (const auto& nebula : std::span(nebulas).subspan(ORIGINAL_MAX_NEBULAS)) {
            DOCTEST_CHECK(nebula == s_nebula{});
        }
    }

} // namespace

DOCTEST_TEST_CASE("planet deletion preserves survivor order and creation appends a fresh ID") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto first = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(1)}});
    const auto second = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(2)}});
    const auto third = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(3)}});
    DOCTEST_REQUIRE((first && second && third));
    DOCTEST_REQUIRE(game::Erase_Planet(state, *second));
    DOCTEST_CHECK_FALSE(game::Erase_Planet(state, *second));
    const auto fourth = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(4)}});
    DOCTEST_REQUIRE(fourth.has_value());
    DOCTEST_CHECK(*third < *fourth);
    DOCTEST_CHECK((state.planet_order == std::vector{*first, *third, *fourth}));
    DOCTEST_CHECK_FALSE(state.planets.contains(*second));
    DOCTEST_CHECK(state.planets.at(*first).star_id.id == 1);
    DOCTEST_CHECK(state.planets.at(*third).star_id.id == 3);
}

DOCTEST_TEST_CASE("council codec preserves the phase and signed meeting turn") {
    constexpr game::s_council_progression council{game::e_council_phase::other_nominee_won, -2};
    constexpr std::array<uint8_t, 4> expected{3, 0, 0xfe, 0xff};
    std::array<uint8_t, SERIAL::COUNCIL_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "council test overflow");
    SERIAL::Write_Council(writer, council);
    DOCTEST_CHECK(writer.Length() == expected.size());
    DOCTEST_CHECK(std::ranges::equal(bytes, expected));

    game::s_council_progression decoded;
    SERIAL::Reader_ reader(expected.data(), expected.size(), "council test underflow", true);
    DOCTEST_REQUIRE(SERIAL::Read_Council(reader, decoded));
    DOCTEST_CHECK(decoded == council);
    DOCTEST_CHECK(reader.Remaining() == 0);

    SERIAL::Reader_ truncated(expected.data(), expected.size() - 1, "council test underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Council(truncated, decoded));
    DOCTEST_CHECK(decoded == council);
}

DOCTEST_TEST_CASE("Antaran codec preserves the packed snapshot layout") {
    game::s_antaran_progression fleet{};
    fleet.attack_pressure = -2;
    fleet.resource_offensive = 0x1234;
    fleet.resource_defensive = 0x5678;
    fleet.defensive_ships[0] = 1;
    fleet.offensive_ships[0] = 2;
    fleet.offensive_deployed[0] = 3;
    fleet.invasion_check_suppressed = 0xa7;
    fleet.invasion_stardate = 0x12345678;
    fleet.attack_notified_mask = game::player_bitmap::From_Byte(0x92);
    fleet.offensive_titan_built = 1;
    fleet.offensive_limit_exhausted_mask = 0x15;

    constexpr std::array<uint8_t, 68> expected{
        0xfe, 0xff, 0x34, 0x12, 0x78, 0x56,
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0xa7, 0x78, 0x56, 0x34, 0x12, 0x92, 1, 0x15,
    };
    std::array<uint8_t, SERIAL::ANTARAN_SNAPSHOT_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "Antaran test overflow");
    SERIAL::Write_Antaran_Base(writer, fleet);
    DOCTEST_CHECK(writer.Length() == 66);
    SERIAL::Write_Antaran_History(writer, fleet);
    DOCTEST_CHECK(writer.Length() == expected.size());
    DOCTEST_CHECK(std::ranges::equal(bytes, expected));

    game::s_antaran_progression decoded{};
    SERIAL::Reader_ reader(expected.data(), expected.size(), "Antaran test underflow", true);
    DOCTEST_REQUIRE(SERIAL::Read_Antaran_Base(reader, decoded));
    DOCTEST_REQUIRE(SERIAL::Read_Antaran_History(reader, decoded));
    DOCTEST_CHECK(decoded == fleet);
    DOCTEST_CHECK(reader.Remaining() == 0);

    SERIAL::Reader_ truncated(expected.data(), 65, "Antaran test underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Antaran_Base(truncated, decoded));
    DOCTEST_CHECK(decoded == fleet);
}

DOCTEST_TEST_CASE("nebula codec preserves the five-byte record independently of native layout") {
    const s_nebula expected{-2, 0x1234, -3};
    constexpr std::array<uint8_t, 5> encoded{0xfe, 0xff, 0x34, 0x12, 0xfd};
    std::array<uint8_t, SERIAL::NEBULA_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "nebula test overflow");
    SERIAL::Write_Nebula(writer, expected);
    DOCTEST_REQUIRE(writer.Length() == encoded.size());
    DOCTEST_CHECK(std::ranges::equal(bytes, encoded));

    s_nebula decoded{};
    SERIAL::Reader_ reader(encoded.data(), encoded.size(), "nebula test underflow", true);
    DOCTEST_REQUIRE(SERIAL::Read_Nebula(reader, decoded));
    DOCTEST_CHECK(decoded == expected);
    DOCTEST_CHECK(reader.Remaining() == 0);

    SERIAL::Reader_ truncated(encoded.data(), encoded.size() - 1, "nebula test underflow", true);
    decoded = {};
    DOCTEST_CHECK_FALSE(SERIAL::Read_Nebula(truncated, decoded));
    DOCTEST_CHECK(decoded == s_nebula{});
}

DOCTEST_TEST_CASE("planet codec preserves wire size and historical fields") {
    const s_planet_data planet{.colony_id = game::id_colony{70000}, .star_id = game::id_star{static_cast<uint32_t>(73)},
        .orbit = 4, .food_per_farmer = 6, .environmental_alterations = -2, .id = game::id_planet{90000}};
    std::array<uint8_t, SERIAL::PLANET_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "planet codec overflow");
    SERIAL::Write_Planet(writer, planet);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());

    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "planet codec underflow");
    s_planet_data restored{};
    SERIAL::Read_Planet(reader, restored);
    DOCTEST_CHECK(restored == planet);

    std::array<uint8_t, SERIAL::LEGACY_PLANET_BYTES> legacy{};
    legacy[0] = legacy[1] = 0xff;
    legacy[2] = bytes[8];
    std::copy(bytes.begin() + 12, bytes.end(), legacy.begin() + 3);
    SERIAL::Reader_ legacy_reader(legacy.data(), legacy.size(), "legacy planet codec underflow");
    SERIAL::Read_Legacy_Planet(legacy_reader, restored, game::id_planet{3}, 0);
    DOCTEST_CHECK(restored.id == game::id_planet{3});
    DOCTEST_CHECK(legacy_reader.Remaining() == 0);
    DOCTEST_CHECK(restored.star_id.id == 73);
    DOCTEST_CHECK(restored.colony_id == game::NO_COLONY);
    DOCTEST_CHECK(restored.food_per_farmer == 12);
    DOCTEST_CHECK(restored.environmental_alterations == -2);
}

DOCTEST_TEST_CASE("creating a live copy assigns a fresh identity without changing the source") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto planet = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(12)}});
    const auto colony = game::Create_Colony(state, {.owner = 2});
    DOCTEST_REQUIRE((planet && colony));
    const auto planet_copy = game::Create_Planet(state, state.planets.at(*planet));
    const auto colony_copy = game::Create_Colony(state, state.colonies.at(*colony));
    DOCTEST_REQUIRE((planet_copy && colony_copy));
    DOCTEST_CHECK(*planet_copy != *planet);
    DOCTEST_CHECK(*colony_copy != *colony);
    DOCTEST_CHECK(state.planets.at(*planet).id == *planet);
    DOCTEST_CHECK(state.planets.at(*planet_copy).id == *planet_copy);
    DOCTEST_CHECK(state.planets.at(*planet_copy).star_id.id == 12);
    DOCTEST_CHECK(state.colonies.at(*colony).id == *colony);
    DOCTEST_CHECK(state.colonies.at(*colony_copy).id == *colony_copy);
    DOCTEST_CHECK(legacy_world::Encode_Player_Slot(state.colonies.at(*colony_copy).owner) == 2);
}

DOCTEST_TEST_CASE("keyed planet records preserve gaps, order, and the next ID") {
    auto original_storage = std::make_unique<game::s_game_state>();
    auto& original = *original_storage;
    original.next_planet_id = 70000;
    const auto first = game::Create_Planet(original, { .star_id = game::id_star{static_cast<uint32_t>(1)}});
    const auto second = game::Create_Planet(original, { .star_id = game::id_star{static_cast<uint32_t>(2)}});
    const auto third = game::Create_Planet(original, { .star_id = game::id_star{static_cast<uint32_t>(3)}});
    const auto last = game::Create_Planet(original, { .star_id = game::id_star{static_cast<uint32_t>(4)}});
    DOCTEST_REQUIRE((first && second && third && last));
    DOCTEST_REQUIRE(game::Erase_Planet(original, *second));
    DOCTEST_REQUIRE(game::Erase_Planet(original, *last));
    // A loaded or deliberately reordered roster need not be in ID order.
    std::reverse(original.planet_order.begin(), original.planet_order.end());

    constexpr size_t header_bytes = sizeof(uint16_t) + sizeof(uint32_t);
    std::array<uint8_t, header_bytes + 2 * SERIAL::PLANET_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "planet roster overflow");
    SERIAL::Write_Planet_Block(original, writer);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "planet roster underflow");
    auto restored_storage = std::make_unique<game::s_game_state>();
    auto& restored = *restored_storage;
    DOCTEST_REQUIRE(SERIAL::Read_Planet_Block(restored, reader, SERIAL::KEYED_STATE_VERSION));
    DOCTEST_CHECK(restored == original);
    DOCTEST_CHECK((restored.planet_order == std::vector{*third, *first}));
    const auto created = game::Create_Planet(restored, {});
    DOCTEST_REQUIRE(created.has_value());
    DOCTEST_CHECK(*last < *created);
    DOCTEST_CHECK((restored.planet_order == std::vector{*third, *first, *created}));

    // A duplicate ID must not replace live state, even if earlier records decoded successfully.
    std::copy_n(bytes.begin() + header_bytes, sizeof(uint32_t), bytes.begin() + header_bytes + SERIAL::PLANET_BYTES);
    SERIAL::Reader_ duplicate(bytes.data(), bytes.size(), "planet roster underflow", true);
    const auto before = restored;
    DOCTEST_CHECK_FALSE(SERIAL::Read_Planet_Block(restored, duplicate, SERIAL::KEYED_STATE_VERSION));
    DOCTEST_CHECK(restored == before);
}

DOCTEST_TEST_CASE("pre-v9 planet blocks import their implicit IDs in record order") {
    const s_planet_data planet{.colony_id = game::NO_COLONY, .star_id = game::id_star{static_cast<uint32_t>(3)}, .orbit = 2, .id = game::id_planet{0}};
    std::array<uint8_t, sizeof(uint16_t) + sizeof(uint32_t) + SERIAL::PLANET_BYTES> bytes{};
    SERIAL::Writer_ untagged(bytes.data(), bytes.size(), "planet block overflow");
    untagged.Write_Uint16(1);
    std::array<uint8_t, SERIAL::PLANET_BYTES> record{};
    SERIAL::Writer_ full(record.data(), record.size(), "planet record overflow");
    SERIAL::Write_Planet(full, planet);
    untagged.Write_Int16(-1);
    untagged.Write_Bytes(record.data() + 8, 2);
    untagged.Write_Bytes(record.data() + 12, SERIAL::NARROW_COLONY_PLANET_BYTES - 4);

    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    SERIAL::Reader_ old_reader(bytes.data(), untagged.Length(), "planet block underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Planet_Block(state, old_reader, 7));
    DOCTEST_CHECK(state.planets.size() == 1);
    DOCTEST_CHECK(state.next_planet_id == 1);
    DOCTEST_CHECK(state.planets.at(game::id_planet{0}) == planet);
    DOCTEST_CHECK(state.planet_order == std::vector{game::id_planet{0}});

    SERIAL::Writer_ current(bytes.data(), bytes.size(), "planet block overflow");
    SERIAL::Write_Planet_Block(state, current);
    SERIAL::Reader_ new_reader(bytes.data(), current.Length(), "planet block underflow");
    DOCTEST_CHECK(new_reader.Read_Uint16() == 1);
    DOCTEST_CHECK(new_reader.Read_Uint32() == 1);
    DOCTEST_CHECK(new_reader.Read_Uint32() == 0);

}

DOCTEST_TEST_CASE("star surrender bytes preserve orders, proposals, and unknown values") {
    using order = game::star_surrender_order;
    for (int value = INT8_MIN; value <= INT8_MAX; ++value) {
        const auto byte = static_cast<int8_t>(value);
        DOCTEST_CHECK(SERIAL::Encode_Star_Surrender(SERIAL::Decode_Star_Surrender(byte)) == byte);
    }
    DOCTEST_CHECK(SERIAL::Decode_Star_Surrender(-1).Is_None());
    DOCTEST_CHECK(SERIAL::Decode_Star_Surrender(0) == order::To(game::id_player{0}));
    DOCTEST_CHECK(SERIAL::Decode_Star_Surrender(8) == order::Proposal(game::id_player{0}));
    DOCTEST_CHECK(SERIAL::Decode_Star_Surrender(8).Ordered_Recipient() == game::NO_PLAYER);
    DOCTEST_CHECK(SERIAL::Decode_Star_Surrender(16).Proposed_Recipient() == game::NO_PLAYER);
    static_assert(factions::Player(game::owner_slot{7}) == game::id_player{7});
    static_assert(factions::Player(game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN}) == game::NO_PLAYER);
}

DOCTEST_TEST_CASE("ship codec moves legacy colony targets out of weapon fields") {
    s_ship_data ship{};
    ship.d.ship_type = SHIP_TYPE_COLONY;
    ship.d.ship_weapon[0].type = 42;
    ship.d.ship_weapon[1].type = 1;
    std::array<uint8_t, SERIAL::SHIP_RECORD_BYTES> bytes{};
    std::array<uint8_t, SERIAL::LEGACY_SHIP_RECORD_BYTES> legacy{};
    SERIAL::Writer_ design_writer(legacy.data(), legacy.size(), "ship overflow");
    SERIAL::Write_Ship_Design(&design_writer, &ship.d);
    SERIAL::Reader_ legacy_reader(legacy.data(), legacy.size(), "ship underflow");
    s_ship_data decoded{};
    DOCTEST_REQUIRE(SERIAL::Read_Ship(legacy_reader, decoded, 7));
    DOCTEST_CHECK(legacy_reader.Remaining() == 0);
    DOCTEST_CHECK(decoded.colonization_target == game::id_planet{42});
    DOCTEST_CHECK((decoded.d.ship_weapon[0].type == -1));
    DOCTEST_CHECK((decoded.d.ship_weapon[1].type == 0));

    decoded.colonization_target = game::id_planet{70000};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "ship overflow");
    SERIAL::Write_Ship(writer, decoded);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "ship underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Ship(reader, ship));
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(ship.colonization_target == game::id_planet{70000});
}

DOCTEST_TEST_CASE("new ship locations encode state and target separately") {
    using game::e_ship_location;
    using game::e_ship_target;
    for (const auto& location : std::array{
        game::s_ship_location{e_ship_location::at_star, game::id_star{0}},
        game::s_ship_location{e_ship_location::in_flight, game::id_star{70000}},
        game::s_ship_location{e_ship_location::in_wormhole, game::NO_STAR, e_ship_target::antares},
        game::NO_SHIP_LOCATION,
    }) {
        std::array<uint8_t, SERIAL::TYPED_SHIP_LOCATION_BYTES> bytes{};
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test location overflow");
        SERIAL::Write_Ship_Location(writer, location);
        DOCTEST_REQUIRE(writer.Length() == bytes.size());
        game::s_ship_location loaded{};
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "test location underflow", true);
        DOCTEST_REQUIRE(SERIAL::Read_Ship_Location(reader, loaded));
        DOCTEST_CHECK(loaded == location);
        bytes[1] = 0xff;
        SERIAL::Reader_ bad(bytes.data(), bytes.size(), "test location underflow", true);
        DOCTEST_CHECK_FALSE(SERIAL::Read_Ship_Location(bad, loaded));
    }
}

DOCTEST_TEST_CASE("v7 and v8 colony records restore explicit scrap counts, not the older fallback") {
    std::array<uint8_t, SERIAL::LEGACY_COLONY_BYTES> record{};
    for (const uint16_t version : {7, 8}) {
        record.back() = static_cast<uint8_t>(version - 4);
        SERIAL::Reader_ reader(record.data(), record.size(), "legacy colony underflow", true);
        s_colony colony{};
        SERIAL::Read_Colony_With_Id(reader, colony, game::id_colony{0}, version);
        DOCTEST_REQUIRE_FALSE(reader.Failed());
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK(colony.buildings_scrapped_this_turn == version - 4);
    }
}

DOCTEST_TEST_CASE("colony codec preserves wide keys and decodes historical planet links") {
    constexpr game::id_planet wide_id{70000};
    s_colony colony{};
    colony.id = game::id_colony{80000};
    colony.legacy_officer_slot = 25;
    for (uint32_t i = 0; i < std::size(colony.pop); ++i) {
        colony.pop[i] = SERIAL::Decode_Colony_Pop(0x12345678u + i * 37);
    }
    colony.buildings_scrapped_this_turn = 2;
    std::array<uint8_t, SERIAL::COLONY_BYTES> bytes{};
    for (const auto id : {wide_id, game::id_planet{0}, game::NO_PLANET}) {
        colony.planet_id = id;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "colony overflow");
        SERIAL::Write_Colony(writer, colony);
        DOCTEST_REQUIRE(writer.Length() == bytes.size());
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "colony underflow");
        s_colony decoded{};
        SERIAL::Read_Colony(reader, decoded);
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK(decoded.planet_id == id);
        DOCTEST_CHECK(decoded.id == colony.id);
        DOCTEST_CHECK((decoded.legacy_officer_slot == 25));
        DOCTEST_CHECK(std::ranges::equal(decoded.pop, colony.pop));
        DOCTEST_CHECK(decoded.buildings_scrapped_this_turn == 2);
    }

    // Historical records store a signed 16-bit key at byte 2.
    constexpr size_t old_colony_bytes = 0x16a;
    std::array<uint8_t, old_colony_bytes> old{};
    old[2] = 42;
    old[4] = 25;
    // The first resident follows the 12-byte historical colony prefix.
    old[12] = 0x79;
    old[13] = 0xA7;
    old[14] = 0x5A;
    old[15] = 0xDE;
    SERIAL::Reader_ reader(old.data(), old.size(), "legacy colony underflow");
    SERIAL::Read_Colony_With_Id(reader, colony, game::id_colony{25}, 7);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(colony.planet_id == game::id_planet{42});
    DOCTEST_CHECK((colony.legacy_officer_slot == 25));
    DOCTEST_CHECK(colony.pop[0] == SERIAL::Decode_Colony_Pop(0xDE5AA779));
    old[2] = old[3] = 0xff;
    SERIAL::Reader_ absent(old.data(), old.size(), "legacy colony underflow");
    SERIAL::Read_Colony_With_Id(absent, colony, game::id_colony{25}, 7);
    DOCTEST_CHECK(colony.planet_id == game::NO_PLANET);
}

DOCTEST_TEST_CASE("keyed colony records preserve sparse keys and never reuse deleted IDs") {
    auto original_storage = std::make_unique<game::s_game_state>();
    auto& original = *original_storage;
    const auto zero = game::Create_Colony(original, {.planet_id = game::id_planet{0}});
    original.next_colony_id = 70000;
    const auto wide = game::Create_Colony(original, {.owner = 1, .planet_id = game::id_planet{90000}});
    const auto removed = game::Create_Colony(original, {.planet_id = game::id_planet{90001}});
    DOCTEST_REQUIRE((zero && wide && removed));
    DOCTEST_CHECK(*zero == game::id_colony{0});
    DOCTEST_CHECK(*wide == game::id_colony{70000});
    DOCTEST_REQUIRE(entity_allocation::Erase_Colony(original, *removed));

    constexpr size_t header_bytes = sizeof(uint16_t) + sizeof(uint32_t);
    original.colony_reservations[0] = {game::id_colony{69999}, game::id_colony{70003}};
    original.colony_reservations[1] = {game::id_colony{70004}};
    constexpr size_t layout_bytes = 2 + 3 * sizeof(uint32_t) + 3 * sizeof(uint16_t);
    std::array<uint8_t, header_bytes + 2 * SERIAL::COLONY_BYTES + 2 + 3 * SERIAL::COLONY_RESERVATION_BYTES + layout_bytes + 4> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "colony roster overflow");
    SERIAL::Write_Keyed_Colony_Block(original, writer);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    DOCTEST_CHECK(bytes[0] == 2);
    DOCTEST_CHECK(bytes[1] == 0);

    auto restored_storage = std::make_unique<game::s_game_state>();
    auto& restored = *restored_storage;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "colony roster underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Keyed_Colony_Block(restored, reader));
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(restored == original);
    DOCTEST_CHECK(game::Create_Colony(restored, {}) == game::id_colony{70002});

    const auto before = restored;
    SERIAL::Reader_ truncated(bytes.data(), bytes.size() - 1, "colony roster underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Keyed_Colony_Block(restored, truncated));
    DOCTEST_CHECK(restored == before);

    std::copy_n(bytes.begin() + header_bytes, sizeof(uint32_t), bytes.begin() + header_bytes + SERIAL::COLONY_BYTES);
    SERIAL::Reader_ duplicate(bytes.data(), bytes.size(), "colony roster underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Keyed_Colony_Block(restored, duplicate));
    DOCTEST_CHECK(restored == before);

    restored.next_colony_id = game::NO_COLONY.id - 1;
    DOCTEST_CHECK(game::Create_Colony(restored, {}) == game::id_colony{game::NO_COLONY.id - 1});
    DOCTEST_CHECK_FALSE(game::Create_Colony(restored, {}));
    DOCTEST_CHECK_FALSE(restored.colonies.contains(game::NO_COLONY));
}

DOCTEST_TEST_CASE("colony reservations reuse slots without reusing IDs or moving other colonies") {
    auto state = std::make_unique<game::s_game_state>();
    const auto first = game::Create_Colony(*state, {.owner = 0, .planet_id = game::id_planet{0}});
    const auto second = game::Create_Colony(*state, {.owner = 0, .planet_id = game::id_planet{1}});
    DOCTEST_REQUIRE(first);
    DOCTEST_REQUIRE(second);
    DOCTEST_REQUIRE(entity_allocation::Erase_Colony(*state, *first));
    const game::id_colony replacement{state->next_colony_id};
    state->reserved_colony_slots.emplace(replacement, 0);
    DOCTEST_REQUIRE(game::Create_Colony(*state, {.owner = 0, .planet_id = game::id_planet{2}}) == replacement);
    DOCTEST_CHECK_FALSE(state->colonies.contains(*first));
    for (const auto layout : {SERIAL::e_colony_block_layout::save, SERIAL::e_colony_block_layout::packet}) {
        std::array<uint8_t, 1024> bytes{};
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "colony slots overflow");
        SERIAL::Write_Keyed_Colony_Block(*state, writer, layout);
        auto restored = std::make_unique<game::s_game_state>();
        SERIAL::Reader_ reader(bytes.data(), writer.Length(), "colony slots underflow", true);
        DOCTEST_REQUIRE(SERIAL::Read_Keyed_Colony_Block(*restored, reader, reader.Read_Uint16(), nullptr, layout));
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK_FALSE(restored->colonies.contains(*first));
        restored->creation_budget.enabled = true;
        std::vector<game::id_colony> order;
        for (const auto& [id, colony] : game::Colonies_In_Slot_Order(*restored)) order.push_back(id);
        const std::vector<game::id_colony> expected{replacement, *second};
        DOCTEST_CHECK(order == expected);
    }
}

DOCTEST_TEST_CASE("legacy scrap transit notices do not publish a destination key") {
    auto world = std::make_unique<game::s_game_state>();
    world->next_star_id = 70000;
    const auto dock = game::Create_Star(*world);
    DOCTEST_REQUIRE(dock);
    for (const uint16_t version : {0, 8}) {
        for (const bool transit : {false, true}) {
            const int16_t location = !transit ? 0 : version == 0 ? ORIGINAL_MAX_SHIPS : SHIP_LOCATION_MOVING_OFFSET;
            const uint8_t legacy[19]{MSG_TYPE_SCRAP_SHIP, 0, uint8_t(location), uint8_t(location >> 8), 25, 0, 0xff, 0xff};
            SERIAL::Reader_ reader(legacy, version == 0 ? 18 : 19, "legacy scrap fixture underflow", true);
            s_MSG msg{};
            SERIAL::Read_Message(&reader, &msg, version, world.get());
            DOCTEST_CHECK_FALSE(reader.Failed());
            const game::s_star_destination expected = transit ? game::s_star_destination{} :
                game::s_star_destination{game::e_star_destination::star, *dock};
            DOCTEST_CHECK(msg.u.scrap_ship.destination == expected);
            DOCTEST_CHECK((msg.u.scrap_ship.refund_bc == 25));
            std::array<uint8_t, SERIAL::MESSAGE_BYTES> bytes{};
            SERIAL::Writer_ writer(bytes.data(), bytes.size(), "keyed scrap overrun");
            SERIAL::Write_Message(&writer, &msg);
            SERIAL::Reader_ keyed(bytes.data(), writer.Length(), "keyed scrap underflow", true);
            SERIAL::Read_Message(&keyed, &msg);
            DOCTEST_CHECK_FALSE(keyed.Failed());
            DOCTEST_CHECK(msg.u.scrap_ship.destination == expected);
        }
    }
}

DOCTEST_TEST_CASE("colony slot recovery keeps the first occurrence and restores omitted keys") {
    auto world = std::make_unique<game::s_game_state>();
    const game::id_colony a{10}, b{20};
    world->colonies.emplace(a, s_colony{.id = a});
    world->colonies.emplace(b, s_colony{.id = b});
    world->colony_slots = {a, a};
    DOCTEST_CHECK((game::Colony_Slots(*world) == std::vector{a, game::NO_COLONY, b}));

    world->colony_slots.resize(MAX_COLONIES, game::NO_COLONY);
    const auto recovered = game::Colony_Slots(*world);
    DOCTEST_CHECK(recovered.size() == MAX_COLONIES);
    DOCTEST_CHECK(recovered[0] == a);
    DOCTEST_CHECK(recovered[1] == b);
    DOCTEST_CHECK(std::ranges::count(recovered, a) == 1);
    DOCTEST_CHECK(std::ranges::count(recovered, b) == 1);
}

DOCTEST_TEST_CASE("colony capacity counts live records, not the allocated ID range") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_colony_id = 100000;
    for (uint32_t i = 0; i < MAX_COLONIES; ++i) {
        DOCTEST_REQUIRE(game::Create_Colony(state, {}) == game::id_colony{100000 + i});
    }
    const auto next = state.next_colony_id;
    DOCTEST_CHECK_FALSE(game::Create_Colony(state, {}));
    DOCTEST_CHECK(state.next_colony_id == next);
    DOCTEST_REQUIRE(state.colonies.erase(game::id_colony{100000}) == 1);
    DOCTEST_CHECK(game::Create_Colony(state, {}) == game::id_colony{next});
    DOCTEST_CHECK_FALSE(state.colonies.contains(game::id_colony{100000}));
}

DOCTEST_TEST_CASE("historical colony blocks preserve occupied slots and skip holes and padding") {
    for (const uint16_t version : {0, 7}) {
        DOCTEST_CAPTURE(version);
        const auto record_bytes = SERIAL::LEGACY_COLONY_BYTES - (version == 0);
        constexpr uint16_t slots = 4;
        const auto records = version == 0 ? ORIGINAL_MAX_COLONIES : slots;
        std::vector<uint8_t> bytes(sizeof(uint16_t) + records * record_bytes);
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "historical colony overflow");
        writer.Write_Uint16(slots);

        for (int i = 0; i < records; ++i) {
            if (i == 1 || i == 3) {
                std::array<uint8_t, SERIAL::LEGACY_COLONY_BYTES> record{};
                if (i == 1) record[1] = 5; // Literal legacy reservation.
                writer.Write_Bytes(record.data(), record_bytes);
                continue;
            }
            s_colony colony{.planet_id = game::id_planet{0}};
            colony.planet_id = game::id_planet{i == 0 ? 0u : 12u};
            colony.legacy_officer_slot = 0;
            colony.n_pops = 1;
            std::array<uint8_t, SERIAL::COLONY_FIELDS_BYTES> record{};
            SERIAL::Writer_ record_writer(record.data(), record.size(), "colony record overflow");
            SERIAL::Write_Colony_Fields(record_writer, colony);
            writer.Write_Bytes(record.data(), 2);
            writer.Write_Uint16(colony.planet_id.id);
            writer.Write_Bytes(record.data() + 6, record_bytes - 4);
        }
        DOCTEST_REQUIRE(writer.Length() == bytes.size());

        auto state_storage = std::make_unique<game::s_game_state>();
        auto& state = *state_storage;
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "historical colony underflow");
        DOCTEST_REQUIRE(SERIAL::Read_Legacy_Colony_Block(state, reader, version));
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_REQUIRE(state.colonies.size() == 2);
        DOCTEST_CHECK(state.colonies.at(game::id_colony{0}).planet_id == game::id_planet{0});
        DOCTEST_CHECK_FALSE(state.colonies.contains(game::id_colony{1}));
        DOCTEST_CHECK_FALSE(state.colonies.contains(game::id_colony{3}));
        DOCTEST_REQUIRE(state.colony_reservations[5].size() == 1);
        DOCTEST_CHECK(state.colony_reservations[5].front() == game::id_colony{4});
        DOCTEST_CHECK(state.colonies.at(game::id_colony{2}).planet_id == game::id_planet{12});
        DOCTEST_CHECK(game::Create_Colony(state, {}) == game::id_colony{4});
    }
}

DOCTEST_TEST_CASE("star codec preserves wide orbit IDs and empty orbits") {
    s_star_data star{};
    star.orbit_planet_ids[1] = game::id_planet{70000};
    star.orbit_planet_ids[4] = game::id_planet{42};
    star.wormhole_star_id = game::id_star{static_cast<uint32_t>(7)};
    star.relocate_ship_to[0] = game::id_star{static_cast<uint32_t>(300)};
    star.id = game::id_star{70001};
    std::array<uint8_t, SERIAL::KEYED_STAR_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "star overflow");
    SERIAL::Write_Star(writer, star);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    s_star_data decoded{};
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "star underflow");
    SERIAL::Read_Star(reader, decoded);
    DOCTEST_CHECK(decoded.id == star.id);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(decoded.orbit_planet_ids[0] == game::NO_PLANET);
    DOCTEST_CHECK(decoded.orbit_planet_ids[1] == game::id_planet{70000});
    DOCTEST_CHECK(decoded.orbit_planet_ids[4] == game::id_planet{42});
    DOCTEST_CHECK((static_cast<int32_t>(decoded.wormhole_star_id.id) == 7));
    DOCTEST_CHECK((static_cast<int32_t>(decoded.relocate_ship_to[0].id) == 300));
}

DOCTEST_TEST_CASE("legacy event star slots resolve through the supplied roster") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    for (const auto type : {EVENT_UNSTABLE_WORMHOLE, EVENT_SUPERNOVA}) {
        for (const auto key : {*star, game::NO_STAR}) {
            game::s_event_data event{};
            event.star_target = key;
            std::array<uint8_t, SERIAL::LEGACY_EVENT_BYTES> bytes{};
            SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test event overflow");
            SERIAL::Write_Legacy_Event(writer, state, event, type);
            DOCTEST_REQUIRE(writer.Length() == bytes.size());
            SERIAL::Reader_ reader(bytes.data(), bytes.size(), "test event underflow");
            game::s_event_data decoded{};
            SERIAL::Read_Event(reader, state, decoded, type, 7);
            DOCTEST_CHECK(decoded.star_target == key);
        }
    }
}

DOCTEST_TEST_CASE("hyperspace beast notices ignore their unused wire byte without shifting the payload") {
    constexpr size_t legacy_byte_offset = 12;
    const s_message notice(s_MSG{.msg_type = MSG_TYPE_HYPERSPACE_BEAST});
    std::array<uint8_t, SERIAL::MESSAGE_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test notice overflow");
    SERIAL::Write_Message(&writer, &notice);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    DOCTEST_CHECK(bytes[legacy_byte_offset] == 0);

    bytes[legacy_byte_offset] = 0xa7;
    s_message decoded;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "test notice underflow", true);
    SERIAL::Read_Message(&reader, &decoded);
    DOCTEST_REQUIRE_FALSE(reader.Failed());
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(decoded.View().u.hyperspace_beast.victim_is_recipient == 0);

    std::array<uint8_t, SERIAL::MESSAGE_BYTES> encoded{};
    SERIAL::Writer_ roundtrip(encoded.data(), encoded.size(), "test notice overflow");
    SERIAL::Write_Message(&roundtrip, &decoded);
    bytes[legacy_byte_offset] = 0;
    DOCTEST_CHECK(encoded == bytes);
}

DOCTEST_TEST_CASE("known artifact reports ignore unused wire data without losing the discovery") {
    const auto report = Make_Report(game::id_player{1}, s_report_artifacts{game::id_planet{70000}, 42});
    std::array<uint8_t, SERIAL::REPORT_BYTES> canonical{};
    SERIAL::Writer_ writer(canonical.data(), canonical.size(), "test report overflow");
    SERIAL::Write_Report(&writer, &report);
    DOCTEST_REQUIRE(writer.Length() == canonical.size());

    auto historical = canonical;
    historical[3] = 9;  // Unused action for an artifact report.
    historical[10] = 17; // Byte after the technology application.
    historical.back() = 42;
    s_report decoded;
    SERIAL::Reader_ reader(historical.data(), historical.size(), "test report underflow", true);
    SERIAL::Read_Report(&reader, &decoded);
    DOCTEST_REQUIRE_FALSE(reader.Failed());
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(decoded == report);

    std::array<uint8_t, SERIAL::REPORT_BYTES> encoded{};
    SERIAL::Writer_ roundtrip(encoded.data(), encoded.size(), "test report overflow");
    SERIAL::Write_Report(&roundtrip, &decoded);
    DOCTEST_CHECK(encoded == canonical);
}

DOCTEST_TEST_CASE("ship notices preserve wide keys without resolving a reused row") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    test_ships::Rows(state).resize(1);
    ship_slots::Resize(state, 1);
    const auto key = game::id_ship{90000};
    test_ships::Rows(state).Set_Key_At_Row(0, key);
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_SCRAP_SHIP;
    notice.u.scrap_ship.destination = {};
    game::Set_Ship_Notice(notice.u.scrap_ship, 0, key);
    std::array<uint8_t, SERIAL::MESSAGE_BYTES> data{};
    SERIAL::Writer_ writer(data.data(), data.size(), "test notice overflow");
    SERIAL::Write_Message(&writer, &notice);
    DOCTEST_REQUIRE(writer.Length() == data.size());
    SERIAL::Reader_ reader(data.data(), data.size(), "test notice underflow");
    s_MSG decoded{};
    SERIAL::Read_Message(&reader, &decoded);
    DOCTEST_CHECK(decoded.u.scrap_ship.ship_id.get() == key);
    DOCTEST_CHECK(game::Find_Ship_For_Notice(state, decoded.u.scrap_ship) == &test_ships::Rows(state)[0]);
    test_ships::Rows(state).Set_Key_At_Row(0, game::id_ship{90001});
    DOCTEST_CHECK(game::Find_Ship_For_Notice(state, decoded.u.scrap_ship) == nullptr);
}

DOCTEST_TEST_CASE("production notices keep completed and next ship keys separate") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    ship_slots::Resize(state, 2);
    test_ships::Rows(state).resize(2);
    const game::id_ship completed{90000}, next{90001}, replacement{90002};
    test_ships::Rows(state).Replace_Row(0, s_ship_data{.id = completed});
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.id = next});
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_COLONY;
    notice.u.colony.planet_id = game::id_planet{0};
    notice.u.colony.subtype = MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED;
    auto& build = notice.u.colony.c.build;
    build.completed_product = game::Production_Notice_Code(state, game::Queued_Ship_Product(completed));
    build.next_product = game::Production_Notice_Code(state, game::Queued_Ship_Product(next));
    build.built_ship = completed;
    build.next_ship = next;

    std::array<uint8_t, SERIAL::MESSAGE_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "production notice overflow");
    SERIAL::Write_Message(&writer, &notice);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "production notice underflow", true);
    s_MSG decoded{};
    SERIAL::Read_Message(&reader, &decoded);
    DOCTEST_REQUIRE(reader.Remaining() == 0);
    const auto& loaded = decoded.u.colony.c.build;
    DOCTEST_CHECK(loaded.built_ship.get() == completed);
    DOCTEST_CHECK(loaded.next_ship.get() == next);
    test_ships::Rows(state).Swap_Rows(0, 1);
    DOCTEST_CHECK(game::Find_Production_Notice_Ship(state, loaded.completed_product, loaded.built_ship.get()) == &test_ships::Rows(state)[1]);
    test_ships::Rows(state).Set_Key_At_Row(1, replacement);
    DOCTEST_CHECK(game::Find_Production_Notice_Ship(state, loaded.completed_product, loaded.built_ship.get()) == nullptr);
    DOCTEST_CHECK(game::Find_Production_Notice_Ship(state, loaded.next_product, loaded.next_ship.get()) == &test_ships::Rows(state)[0]);

    SERIAL::Writer_ legacy(bytes.data(), bytes.size(), "legacy production notice overflow");
    SERIAL::Write_Legacy_Message(&legacy, &notice);
    DOCTEST_REQUIRE(legacy.Length() == SERIAL::LEGACY_MESSAGE_BYTES);
    SERIAL::Reader_ old_reader(bytes.data(), legacy.Length(), "legacy production notice underflow", true);
    SERIAL::Read_Message(&old_reader, &decoded, 7);
    DOCTEST_CHECK((decoded.u.colony.c.build.completed_product == COLONY_PRODUCTION_QUEUED_SHIP_BASE));
    DOCTEST_CHECK((decoded.u.colony.c.build.next_product == COLONY_PRODUCTION_QUEUED_SHIP_BASE - 1));
}

DOCTEST_TEST_CASE("narrow star notices encode roster rows rather than star keys") {
    auto state = std::make_unique<game::s_game_state>();
    state->next_star_id = 70000;
    const auto star = game::Create_Star(*state);
    DOCTEST_REQUIRE(star == game::id_star{70000});
    s_MSG notice{};
    notice.msg_type = MSG_TYPE_ARTEMIS;
    notice.u.artemis.destination = {game::e_star_destination::star, *star};
    std::array<uint8_t, SERIAL::LEGACY_MESSAGE_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "notice overflow");
    SERIAL::Write_Legacy_Message(&writer, &notice, state.get());
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "notice underflow");
    s_MSG decoded{};
    SERIAL::Read_Message(&reader, &decoded, 7, state.get());
    DOCTEST_CHECK(decoded.u.artemis.destination == notice.u.artemis.destination);
}

DOCTEST_TEST_CASE("version 9 leader records use fixed slot IDs") {
    constexpr size_t record_size = SERIAL::LEADER_BYTES;
    std::array<uint8_t, MAX_LEADERS * record_size> bytes{};
    auto original_storage = std::make_unique<game::s_game_state>();
    auto& original = *original_storage;
    for (uint32_t slot = 0; slot < original.leaders.size(); ++slot) {
        original.leaders[slot].id = game::id_leader{slot};
    }
    original.leaders.front().xp = 21;
    original.leaders.front().Set_Star_Location(game::id_star{90000});
    original.leaders.back().status = -2;
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test leader overflow");
    SERIAL::Write_Leader_State(original, writer);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());

    SERIAL::Reader_ ids(bytes.data(), bytes.size(), "test leader underflow");
    for (uint32_t slot = 0; slot < MAX_LEADERS; ++slot) {
        DOCTEST_CHECK(ids.Read_Uint32() == slot);
        ids.Skip(SERIAL::LEGACY_LEADER_BYTES + sizeof(uint32_t));
    }

    auto loaded_storage = std::make_unique<game::s_game_state>();
    auto& loaded = *loaded_storage;
    SERIAL::Reader_ valid(bytes.data(), bytes.size(), "test leader underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Leader_State(loaded, valid));
    DOCTEST_CHECK(loaded == original);

    // Reject noncanonical IDs without publishing any of the decoded records.
    auto prior_storage = std::make_unique<game::s_game_state>();
    const auto& prior = *prior_storage;
    loaded = prior;
    bytes[record_size] = 0; // Duplicate slot 0.
    SERIAL::Reader_ duplicate(bytes.data(), bytes.size(), "test leader underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Leader_State(loaded, duplicate));
    DOCTEST_CHECK(loaded == prior);

    bytes[0] = 1; // Slots 0 and 1 are now reversed.
    SERIAL::Reader_ reordered(bytes.data(), bytes.size(), "test leader underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Leader_State(loaded, reordered));
    DOCTEST_CHECK(loaded == prior);

    bytes[0] = 0;
    bytes[record_size] = MAX_LEADERS;
    SERIAL::Reader_ out_of_range(bytes.data(), bytes.size(), "test leader underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Leader_State(loaded, out_of_range));
    DOCTEST_CHECK(loaded == prior);
}

DOCTEST_TEST_CASE("keyed star records rebuild the index from their stored IDs") {
    auto original_storage = std::make_unique<game::s_game_state>();
    auto& original = *original_storage;
    original.next_star_id = 70000;
    const auto first = game::Create_Star(original, {.x = 12});
    const auto removed = game::Create_Star(original);
    DOCTEST_REQUIRE((first && removed));
    original.stars.erase(*removed);
    game::Rebuild_Star_Order(original);
    const auto last = game::Create_Star(original, original.stars.at(*first));
    DOCTEST_REQUIRE(last == game::id_star{70002});
    DOCTEST_CHECK(original.stars.at(*first).id == *first);
    DOCTEST_CHECK(original.stars.at(*last).id == *last);

    constexpr size_t header = sizeof(uint16_t) + sizeof(uint32_t);
    std::array<uint8_t, header + 2 * SERIAL::KEYED_STAR_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "star roster overflow");
    SERIAL::Write_Star_Block(original, writer);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    DOCTEST_CHECK(bytes[0] == 2);
    DOCTEST_CHECK(bytes[1] == 0);
    auto loaded_storage = std::make_unique<game::s_game_state>();
    auto& loaded = *loaded_storage;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "star roster underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Star_Block(loaded, reader, SERIAL::KEYED_STATE_VERSION));
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(loaded.stars == original.stars);
    DOCTEST_CHECK(loaded.next_star_id == 70003);

    std::copy_n(bytes.begin() + header, sizeof(uint32_t), bytes.begin() + header + SERIAL::KEYED_STAR_BYTES);
    SERIAL::Reader_ duplicate(bytes.data(), bytes.size(), "duplicate stars", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Star_Block(loaded, duplicate, SERIAL::KEYED_STATE_VERSION));
    DOCTEST_CHECK(loaded.stars == original.stars);
}

DOCTEST_TEST_CASE("version 0 ship locations migrate to configured ranges") {
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(-1) == -1);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(71) == 71);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(499) == 499);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(500) == SHIP_LOCATION_MOVING_OFFSET);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(571) == SHIP_LOCATION_MOVING_OFFSET + 71);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(999) == SHIP_LOCATION_MOVING_OFFSET + 499);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(1000) == SHIP_LOCATION_WORMHOLE_OFFSET);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(1071) == SHIP_LOCATION_WORMHOLE_OFFSET + 71);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(1499) == SHIP_LOCATION_WORMHOLE_OFFSET + 499);
    DOCTEST_CHECK(SAVEGAME::Convert_Legacy_Ship_Location(1500) == 1500);
}

DOCTEST_TEST_CASE("explicit save capture refuses to borrow another game's ruleset") {
    auto detached = std::make_unique<game::s_game>();
    std::array<uint8_t, 100> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test save overflow");
    const char description[37] = "Unbound world";
    std::string error;
    const game::s_session_state session{};
    const s_settings settings{};
    const game_origin::s_origin origin{};
    DOCTEST_CHECK_FALSE(SAVEGAME::Write_Game(*detached, session, settings, origin, &writer, description, 123, &error));
    DOCTEST_CHECK(writer.Length() == 0);
    DOCTEST_CHECK(error == "unable to save game configuration");
}

DOCTEST_TEST_CASE("detached save captures its owner and a late load failure restores the live world") {
    auto owner = std::make_unique<game::s_game>();
    test::s_saved_value saved_session{game::current_session};
    test::s_saved_value saved_origin{game_origin::state};
    test::s_saved_value saved_settings{MOX::settings};
    test::s_saved_value saved_config_prompt{SAVEGAME::loaded_config_prompt};
    MOX::settings = {};
    SAVEGAME::loaded_config_prompt = false;
    test::s_saved_value saved_commit_count{TEST_CONFIG_SNAPSHOT::commit_count};
    test::s_saved_value saved_committed_config{TEST_CONFIG_SNAPSHOT::committed_state};
    test::s_saved_value saved_required_mods{TEST_CONFIG_SNAPSHOT::required_mods};
    test::s_saved_value saved_reapply{TEST_CONFIG_SNAPSHOT::reapply_succeeds};
    test::s_saved_value saved_reapply_error{TEST_CONFIG_SNAPSHOT::reapply_error};
    test::s_saved_value saved_fingerprint_count{TEST_LUA_SAVE::finalize_fingerprint_count};

    auto detached = std::make_unique<game::s_game>();
    auto& live = owner->world;
    auto& source = detached->world;
    const auto populate = [](game::s_game_state& world, int16_t tag) {
        world.player_count = 2;
        world.next_star_id = 100 + tag;
        world.next_planet_id = 200 + tag;
        const auto star = game::Create_Star(world, {.x = tag});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(world, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        world.stars.at(*star).orbit_planet_ids[0] = *planet;
        world.players[0].home_planet_id = *planet;
        for (uint32_t i = 0; i < MAX_LEADERS; ++i) world.leaders[i].id = game::id_leader{i};
        world.stardate = 35000 + tag;
        world.random_seed = 41000 + tag;
        world.rules.start_of_game_seed = 51000 + tag;
        world.geometry.max_x = 600 + tag;
        world.geometry.max_y = 400 + tag;
        world.geometry.nebula_count = 1;
        world.geometry.nebulas[0] = {tag, tag, 2};
        world.events.last_event_stardate = world.stardate - 1;
        world.events.delay_count = tag;
        world.events.records[EVENT_SUPERNOVA] = {.status = 1, .turn_count = 4, .star_target = *star};
        world.antarans.attack_pressure = tag;
        world.antarans.offensive_titan_built = tag > 20;
        world.council.next_meeting_turn = tag;
        world.history_metadata.next_sample = tag;
        world.players[0].population_history[0] = static_cast<int8_t>(tag);
        s_MSG notice{};
        notice.msg_type = MSG_TYPE_COLONY;
        notice.u.colony.planet_id = *planet;
        notice.u.colony.subtype = MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE;
        notice.u.colony.c.settlers_enroute = {static_cast<uint16_t>(300 + tag), 7};
        world.messages[0] = s_message(notice);
        world.message_count[0] = world.message_capacity[0] = 1;
        std::ranges::fill(world.report_progress.something_interesting_happened, static_cast<uint8_t>(tag));
        std::ranges::fill(world.report_progress.done_colonize_check, static_cast<uint8_t>(tag + 1));
    };
    populate(live, 17);
    populate(source, 31);
    source.council.phase = game::e_council_phase::convened;

    game::s_session_state live_session{};
    live_session.map.cur_map_scale = 10;
    live_session.map.max_map_scale = 30;
    live_session.map.moveable_box[0].id = -1;
    game::current_session = live_session;
    auto source_session = live_session;
    source_session.game_type = 1;
    source_session.local_player = game::id_player{1};
    source_session.map.cur_map_x = 75;
    source_session.save_load_ui_lock_code = 0xBEEF;
    game_origin::state = {{2026, 11, 28}, "_live"};
    const game_origin::s_origin origin{{2026, 11, 29}, "_detached"};
    s_settings preferences{};
    preferences.animations_on = 1;

    auto& live_config = game::Ensure_Game_Runtime(*owner).ruleset.config;
    live_config.required_mods.clear();
    DOCTEST_REQUIRE(config::Initialize_Defaults(&live_config.baseline.effective.state));
    auto& ruleset = game::Ensure_Game_Runtime(*detached).ruleset;
    ruleset.config = live_config;
    ruleset.ready = true;
    const auto variable = Variable_("leaders.leader_warlord_bonus");
    DOCTEST_REQUIRE(variable != config::CONFIG_NO_VARIABLE);
    auto& source_config = ruleset.config.baseline.effective.state;
    auto value = source_config.values.Read(variable);
    value.bool_value = !value.bool_value;
    DOCTEST_REQUIRE(config::Set_State_Value(&source_config, variable, value));

    const char description[37] = "Ownership test";
    const auto capture_live = [&] {
        std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test save overflow");
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(*owner, game::current_session, MOX::settings,
            game_origin::state, &writer, description, live.random_seed));
        bytes.resize(writer.Length());
        return bytes;
    };
    const auto before = capture_live();
    constexpr game::id_colony pending_capture{42};
    owner->combat_progress.satellite_capture = {pending_capture, BUILDING_STAR_BASE};
    owner->combat_progress.artemis_random_seed = 12345u;
    DOCTEST_CHECK(capture_live() == before);
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test save overflow");
    std::string error;
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(*detached, source_session, preferences, origin,
        &writer, description, source.random_seed, &error));
    DOCTEST_CHECK(capture_live() == before);

    const auto load = [&] {
        SERIAL::Reader_ reader(bytes.data(), writer.Length(), "test save underflow", true);
        SAVEGAME::s_metadata metadata{};
        s_settings settings{};
        uint32_t seed = 0;
        if (!SAVEGAME::Read_Game(*owner, &reader, &metadata, &settings, &seed, &error)) return false;
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK(metadata.game_type == source_session.game_type);
        DOCTEST_CHECK((settings.animations_on == preferences.animations_on));
        DOCTEST_CHECK(seed == source.random_seed);
        return true;
    };
    TEST_CONFIG_SNAPSHOT::reapply_succeeds = false;
    TEST_CONFIG_SNAPSHOT::reapply_error = "Forced configuration restore failure";
    DOCTEST_CHECK_FALSE(load());
    DOCTEST_CHECK_MESSAGE(error.find(TEST_CONFIG_SNAPSHOT::reapply_error) != std::string::npos, error);
    DOCTEST_CHECK(game::current_session == live_session);
    DOCTEST_CHECK(capture_live() == before);
    DOCTEST_CHECK(owner->combat_progress.satellite_capture.colony_idx == pending_capture);
    DOCTEST_CHECK(owner->combat_progress.artemis_random_seed == 12345u);

    TEST_CONFIG_SNAPSHOT::reapply_succeeds = true;
    const bool loaded = load();
    DOCTEST_REQUIRE_MESSAGE(loaded, error);
    DOCTEST_CHECK(owner->combat_progress.satellite_capture.colony_idx == game::NO_COLONY);
    DOCTEST_CHECK_FALSE(owner->combat_progress.artemis_random_seed.has_value());
    DOCTEST_CHECK(live.stars == source.stars);
    DOCTEST_CHECK(live.planets == source.planets);
    DOCTEST_CHECK(live.stardate == source.stardate);
    DOCTEST_CHECK(live.random_seed == source.random_seed);
    DOCTEST_CHECK(live.rules == source.rules);
    DOCTEST_CHECK(live.geometry == source.geometry);
    DOCTEST_CHECK(live.events == source.events);
    DOCTEST_CHECK(live.antarans == source.antarans);
    DOCTEST_CHECK(live.council == source.council);
    DOCTEST_CHECK(live.history_metadata == source.history_metadata);
    DOCTEST_CHECK((live.players[0].population_history[0] == source.players[0].population_history[0]));
    DOCTEST_CHECK(live.messages[0] == source.messages[0]);
    DOCTEST_CHECK(live.message_count[0] == source.message_count[0]);
    DOCTEST_CHECK(live.report_progress == source.report_progress);
    DOCTEST_CHECK(game::current_session.game_type == live_session.game_type);
    DOCTEST_CHECK(game::current_session.local_player == source_session.local_player);
    DOCTEST_CHECK(game::current_session.map == source_session.map);
    DOCTEST_CHECK(game::current_session.save_load_ui_lock_code == source_session.save_load_ui_lock_code);
    DOCTEST_CHECK(std::string(game_origin::state.player_names) == origin.player_names);
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::committed_state.values.Read(variable).bool_value == value.bool_value);
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "version 9 preserves game origin and rolls back world metadata on a failed load") {
    auto state = std::make_unique<State_>();
    Bind_State_(world, *state);
    Fill_State_(world, *state);
    for (auto& player : world.players) player.won_council_vote = 0;
    world.players[1].won_council_vote = 1;
    config::s_config_state default_config;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&default_config));
    DOCTEST_REQUIRE(config::Commit_State(&default_config));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = default_config;
    active_config.required_mods.clear();
    game_origin::state = {};
    game_origin::state.date = {2026, 11, 29};
    strlcpy(game_origin::state.player_names, "_ir_tom", sizeof(game_origin::state.player_names));
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test save overflow");
    const char description[37] = "Origin round trip";
    const auto saved_session = game::current_session;
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &writer, description, 123));
    bytes.resize(writer.Length());
    const size_t origin_offset = bytes.size() - game_origin::SERIALIZED_SIZE;
    game_origin::state.date = {2027, 1, 2};
    strlcpy(game_origin::state.player_names, "_different", sizeof(game_origin::state.player_names));
    world.council = {};
    world.players[1].won_council_vote = 0;
    world.stardate = 35900;
    world.random_seed = 456;
    world.rules = {};
    auto& ai = game::Ensure_Game_Runtime(owner).ai;
    ai.initialized = true;
    ai.stardate = world.stardate;
    game::s_session_state hotseat_session{};
    hotseat_session.local_player = game::id_player{1};
    hotseat_session.game_type = 1;
    game::current_session = hotseat_session;
    SAVEGAME::s_metadata metadata = {};
    s_settings settings = {};
    uint32_t seed = 0;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "test save underflow", true);
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed));
    DOCTEST_CHECK_FALSE(game::Ensure_Game_Runtime(owner).ai.initialized);
    DOCTEST_CHECK(metadata.version == 9);
    DOCTEST_CHECK(metadata.game_type == saved_session.game_type);
    DOCTEST_CHECK(game::current_session.game_type == 1);
    DOCTEST_CHECK(game::current_session.local_player == saved_session.local_player);
    DOCTEST_CHECK(game::current_session.map == saved_session.map);
    DOCTEST_CHECK(game::current_session.save_load_ui_lock_code == 0xBEEF);
    DOCTEST_CHECK(game::current_session.Save_Load_UI_Locked());
    DOCTEST_CHECK(world.stardate == 35123);
    DOCTEST_CHECK(world.stardate == metadata.stardate);
    DOCTEST_CHECK(world.random_seed == 123);
    DOCTEST_CHECK(world.rules == MOX::Read_Rules(settings));
    DOCTEST_CHECK(world.council.next_meeting_turn == 1777);
    DOCTEST_CHECK(council::Accepted_Winner(world) == game::id_player{1});
    DOCTEST_CHECK(game_origin::state.date.year == 2026);
    DOCTEST_CHECK(game_origin::state.date.month == 11);
    DOCTEST_CHECK(game_origin::state.date.day == 29);
    DOCTEST_CHECK(std::string(game_origin::state.player_names) == "_ir_tom");

    for (bool missing : {false, true}) {
        auto changed = bytes;
        if (missing) {
            SERIAL::Writer_ header(changed.data() + origin_offset - SAVEGAME::SECTION_HEADER_SIZE,
                SAVEGAME::SECTION_HEADER_SIZE,
                "test section overflow");
            SAVEGAME::Write_Section_Header(&header, 0, SAVEGAME::SECTION_FORMAT_VERSION,
                0, game_origin::SERIALIZED_SIZE);
        } else {
            changed[origin_offset + 2] = 13;
        }
        game_origin::state.date = {2027, 1, 2};
        const game::s_history_metadata prior_history{19, 345, 12, 23, 34, 45};
        world.history_metadata = prior_history;
        game::s_galaxy_geometry prior_geometry{.max_x = 900, .max_y = 800, .nebula_count = 1};
        prior_geometry.nebulas[0] = {80, 90, 4};
        world.geometry = prior_geometry;
        constexpr game::s_council_progression prior_council{game::e_council_phase::convened, 32};
        world.council = prior_council;
        world.players[1].won_council_vote = 0;
        world.stardate = 35901;
        world.random_seed = 789;
        game::Ensure_Game_Runtime(owner).ai.initialized = true;
        game::Ensure_Game_Runtime(owner).ai.stardate = world.stardate;
        const game::s_game_rules prior_rules{.game_difficulty = 3, .start_of_game_seed = 987};
        world.rules = prior_rules;
        auto prior_session = game::current_session;
        prior_session.local_player = game::id_player{1};
        prior_session.save_load_ui_lock_code = 0;
        prior_session.map.cur_map_x = 123;
        prior_session.map.cur_map_y = -234;
        prior_session.map.cur_map_scale = 24;
        prior_session.map.moveable_box[2].star_id = game::id_star{1};
        game::current_session = prior_session;
        SERIAL::Reader_ invalid(changed.data(), changed.size(), "test save underflow", true);
        std::string error;
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &invalid, &metadata, &settings, &seed, &error));
        DOCTEST_CHECK(game::Ensure_Game_Runtime(owner).ai.initialized);
        DOCTEST_CHECK(game::Ensure_Game_Runtime(owner).ai.stardate == 35901);
        DOCTEST_CHECK(error.find("game origin") != std::string::npos);
        DOCTEST_CHECK(world.history_metadata == prior_history);
        DOCTEST_CHECK(world.geometry == prior_geometry);
        DOCTEST_CHECK(world.council == prior_council);
        DOCTEST_CHECK(world.stardate == 35901);
        DOCTEST_CHECK(world.random_seed == 789);
        DOCTEST_CHECK(world.rules == prior_rules);
        DOCTEST_CHECK(game::current_session == prior_session);
        DOCTEST_CHECK(world.players[1].won_council_vote == 0);
        DOCTEST_CHECK(game_origin::state.date.year == 2027);
        DOCTEST_CHECK(game_origin::state.date.month == 1);
        DOCTEST_CHECK(game_origin::state.date.day == 2);
        DOCTEST_CHECK(std::string(game_origin::state.player_names) == "_ir_tom");
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "v9 stores contact as one byte at the packed player record stride") {
    test::s_saved_value saved_origin(game_origin::state);
    test::s_saved_value saved_session(game::current_session);
    config::s_config_state defaults;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&defaults));
    DOCTEST_REQUIRE(config::Commit_State(&defaults));
    game::Ensure_Game_Runtime(owner).ruleset.config.baseline.effective.state = defaults;
    for (uint32_t slot = 0; slot < world.leaders.size(); ++slot) world.leaders[slot].id = game::id_leader{slot};

    constexpr int last = MAX_PLAYERS - 1;
    world.player_count = MAX_PLAYERS;
    world.players[0].contact = game::player_bitmap::Only_Slot(2) | game::player_bitmap::Only_Slot(7);
    world.players[0].just_established_contact = game::player_bitmap::Only_Slot(3);
    world.players[0].n_times_established_contact[0] = 7;
    world.players[last].contact = game::player_bitmap::Only_Slot(1);

    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "contact save overflow");
    const char description[37] = "Packed player contact";
    game::s_session_state session{};
    session.map.cur_map_scale = session.map.max_map_scale = 1;
    const game_origin::s_origin origin{{2026, 11, 29}, "_test"};
    std::string error;
    DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Write_Game(owner, session, s_settings{}, origin, &writer, description, 123, &error), error);
    constexpr size_t first_player = COLONY_RECORDS_OFFSET + 4 + 2 + 4 + 6 + 6 + SERIAL::LEADER_STATE_BYTES + 2;
    constexpr size_t contact = 0x635;
    constexpr size_t stride = 0xf66;
    DOCTEST_REQUIRE(writer.Length() > first_player + MAX_PLAYERS * stride + 1);
    DOCTEST_CHECK(bytes[first_player + contact] == 0x84);
    DOCTEST_CHECK(bytes[first_player + contact + 1] == 0x08);
    DOCTEST_CHECK(bytes[first_player + contact + 2] == 7);
    DOCTEST_CHECK(bytes[first_player + last * stride + contact] == 0x02);
    DOCTEST_CHECK(bytes[first_player + MAX_PLAYERS * stride + 1] == (SERIAL::SHIP_RESERVATION_TAIL_FLAG >> 8));

    world.players[0].contact.reset();
    world.players[last].contact.reset();
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "contact save underflow", true);
    SAVEGAME::s_metadata metadata{};
    s_settings settings{};
    uint32_t seed = 0;
    DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed, &error), error);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(metadata.version == 9);
    DOCTEST_CHECK(world.players[0].contact.To_Byte() == 0x84);
    DOCTEST_CHECK(world.players[0].just_established_contact.To_Byte() == 0x08);
    DOCTEST_CHECK(world.players[0].n_times_established_contact[0] == 7);
    DOCTEST_CHECK(world.players[last].contact.To_Byte() == 0x02);
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "v9 preserves exact spare ship owners without growing the roster") {
    auto storage = std::make_unique<State_>();
    Bind_State_(world, *storage);
    Fill_State_(world, *storage);
    config::s_config_state defaults;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&defaults));
    DOCTEST_REQUIRE(config::Commit_State(&defaults));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = defaults;
    active_config.required_mods.clear();
    game::current_session.game_type = 0;
    world.creation_budget = {};
    const auto extent = world.ship_slots.size();
    DOCTEST_REQUIRE(extent + 5 < MAX_SHIPS);
    constexpr std::array<int8_t, 5> marker{7, -1, 6, NONPLAYER_SHIP_TYPE_ANTARAN, -1};
    for (size_t i = 0; i < marker.size(); ++i) {
        ship_slots::Reserve(world, extent + i, game::owner_slot{static_cast<int>(marker[i])});
    }
    ship_slots::Reserve(world, MAX_SHIPS - 1, game::owner_slot{3});
    const auto slots = world.ship_slots;
    const auto owners = world.spare_ship_owners;
    const auto next_id = world.next_ship_id;
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "reservation save overflow");
    const char description[37] = "Spare ship owners";
    std::string error;
    DOCTEST_REQUIRE_MESSAGE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &writer, description, 123, &error), error);
    bytes.resize(writer.Length());
    std::vector<uint8_t> expected_tail;
    for (size_t row = extent; row < MAX_SHIPS; ++row) {
        expected_tail.push_back(static_cast<uint8_t>(owners[row].code));
    }
    const auto tail = std::search(bytes.begin(), bytes.end(), expected_tail.begin(), expected_tail.end());
    DOCTEST_REQUIRE(tail != bytes.end());
    const auto tail_offset = tail - bytes.begin();
    const auto ship_header = tail_offset - sizeof(uint16_t) - sizeof(uint32_t) - extent * SERIAL::KEYED_SHIP_RECORD_BYTES;
    DOCTEST_CHECK((bytes[ship_header] | (bytes[ship_header + 1] << 8)) == (extent | SERIAL::SHIP_RESERVATION_TAIL_FLAG));
    const auto load = [&](std::span<const uint8_t> input, SAVEGAME::s_metadata& metadata) {
        SERIAL::Reader_ reader(input.data(), input.size(), "reservation save underflow", true);
        s_settings settings{};
        uint32_t seed = 0;
        return SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed, &error) && reader.Remaining() == 0;
    };

    world.spare_ship_owners.fill(game::NO_OWNER);
    const auto before = world.spare_ship_owners;
    auto corrupted = bytes;
    corrupted[tail_offset] = MAX_PLAYERS + 1;
    SAVEGAME::s_metadata metadata{};
    DOCTEST_CHECK_FALSE(load(corrupted, metadata));
    DOCTEST_CHECK_FALSE(load(std::span(bytes).first(tail_offset + expected_tail.size() - 1), metadata));
    DOCTEST_CHECK(world.spare_ship_owners == before);

    DOCTEST_REQUIRE_MESSAGE(load(bytes, metadata), error);
    DOCTEST_CHECK(metadata.has_ship_slot_reservations);
    DOCTEST_CHECK(world.spare_ship_owners == owners);
    DOCTEST_CHECK(world.ship_slots == slots);
    DOCTEST_CHECK(world.next_ship_id == next_id);
    DOCTEST_CHECK_FALSE(world.creation_budget.enabled);

    bytes[ship_header + 1] &= ~(SERIAL::SHIP_RESERVATION_TAIL_FLAG >> 8);
    bytes.erase(bytes.begin() + tail_offset, bytes.begin() + tail_offset + expected_tail.size());
    DOCTEST_REQUIRE_MESSAGE(load(bytes, metadata), error);
    DOCTEST_CHECK_FALSE(metadata.has_ship_slot_reservations);
    DOCTEST_CHECK(world.spare_ship_owners != owners);
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "multiplayer saves preserve remaining creation allowances and failed loads restore them") {
    auto storage = std::make_unique<State_>();
    Bind_State_(world, *storage);
    Fill_State_(world, *storage);
    config::s_config_state defaults;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&defaults));
    DOCTEST_REQUIRE(config::Commit_State(&defaults));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = defaults;
    active_config.required_mods.clear();
    auto& state = world;
    for (auto& queue : state.colony_reservations) queue.clear();
    state.creation_budget.enabled = true;
    state.creation_budget.peer = MOX::local_player;
    state.creation_budget.ship_id_floor = state.next_ship_id;
    state.creation_budget.colony_id_floor = state.next_colony_id;
    state.creation_budget.ships[1] = 3;
    state.creation_budget.nonplayer_ships = 2;
    state.creation_budget.colonies[1] = 4;
    state.spare_ship_owners.back() = game::owner_slot{4};
    const auto expected = state.creation_budget;
    const char description[37] = "Online allowances";
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "allowance save overflow");
    std::string error;
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &writer, description, 123, &error));
    bytes.resize(writer.Length());
    SAVEGAME::s_metadata metadata{};
    s_settings settings{};
    uint32_t seed = 0;
    state.creation_budget.ships[1] = 1;
    state.spare_ship_owners.back() = game::NO_OWNER;
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "allowance save underflow", true);
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed, &error));
    DOCTEST_CHECK(state.creation_budget == expected);
    DOCTEST_CHECK(state.spare_ship_owners.back() == game::owner_slot{4});
    DOCTEST_CHECK(metadata.has_ship_slot_reservations);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(seed == 123);
    const auto allocation = bytes.size() - SAVEGAME::SECTION_HEADER_SIZE - game_origin::SERIALIZED_SIZE -
        SERIAL::CREATION_ALLOWANCES_BYTES;
    for (int mode : {0, 1, 2}) {
        auto invalid = bytes;
        if (mode == 0) {
            invalid[allocation + 1 + 2 * sizeof(uint32_t)] = 0xff;
            invalid[allocation + 2 + 2 * sizeof(uint32_t)] = 0xff;
        } else if (mode == 1) {
            std::fill_n(invalid.begin() + allocation + 1, sizeof(uint32_t), 0xff);
        } else {
            invalid[allocation] = 2;
        }
        state.creation_budget.ships[1] = 1;
        const auto before = state.creation_budget;
        SERIAL::Reader_ bad(invalid.data(), invalid.size(), "allowance save underflow", true);
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &bad, &metadata, &settings, &seed, &error));
        DOCTEST_CHECK(state.creation_budget == before);
        DOCTEST_CHECK(error.find("creation allowances") != std::string::npos);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "save versions 5 and 6 preserve ship limits and fixed location ranges") {
    auto expected = std::make_unique<State_>();
    auto actual = std::make_unique<State_>();
    Bind_State_(world, *expected);
    Fill_State_(world, *expected);
    config::s_config_state default_config;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&default_config));
    DOCTEST_REQUIRE(config::Commit_State(&default_config));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = default_config;
    active_config.required_mods.clear();

    ship_slots::Resize(world, MAX_SHIPS);
    expected->ships[0].position = {game::e_ship_location::in_flight, game::id_star{0}};
    expected->ships[8999].position = {game::e_ship_location::in_wormhole, game::id_star{1}};
    expected->ships[MAX_SHIPS - 1].position = {game::e_ship_location::in_flight, game::id_star{511}};
    expected->ships[MAX_SHIPS - 1].prior_jump_gate_destination = game::id_star{511};
    rows.assign(expected->ships, expected->ships + MAX_SHIPS);
    world.next_ship_id = MAX_SHIPS;

    auto bytes = std::make_unique<uint8_t[]>(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.get(), SAVEGAME::BUFFER_CAPACITY, "test save overflow");
    const char description[37] = "Ship capacity boundary";
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &writer, description, 0x12345678));
    DOCTEST_CHECK((writer.Length() <= SAVEGAME::BUFFER_CAPACITY));

    Bind_State_(world, *actual);
    Clear_State_(world, *actual);
    SERIAL::Reader_ reader(bytes.get(), writer.Length(), "test save underflow");
    SAVEGAME::s_metadata metadata = {};
    s_settings settings = {};
    uint32_t seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed));
    DOCTEST_CHECK((reader.Remaining() == 0));
    DOCTEST_CHECK((metadata.version == SAVEGAME::CURRENT_VERSION));
    DOCTEST_CHECK(world.ship_slots.size() == MAX_SHIPS);
    DOCTEST_CHECK(rows[0].position == expected->ships[0].position);
    DOCTEST_CHECK(rows[8999].position == expected->ships[8999].position);
    DOCTEST_CHECK(rows[MAX_SHIPS - 1].position == expected->ships[MAX_SHIPS - 1].position);
    DOCTEST_CHECK(rows[MAX_SHIPS - 1].prior_jump_gate_destination == game::id_star{511});
    DOCTEST_CHECK((rows[MAX_SHIPS - 1].prior_jump_gate_stardate == 35123));
    DOCTEST_CHECK(seed == 0x12345678);

    constexpr size_t version_offset = sizeof(uint32_t) +
        sizeof(SAVEGAME::s_metadata::description) + sizeof(int32_t) + sizeof(int8_t);
    const uint16_t old_version = 5;
    const uint32_t invalid_old_size = Strip_Leader_Ids_(world, bytes.get(), Strip_Planet_Ids_(bytes.get(),
        Pack_Freight_For_Older_Save_(world, bytes.get(), writer.Length())));
    SERIAL::Reader_ wrong_v9_layout(bytes.get(), invalid_old_size, "test save underflow");
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &wrong_v9_layout, &metadata, &settings, &seed));
    memcpy(bytes.get() + version_offset, &old_version, sizeof(old_version));
    SERIAL::Reader_ invalid_old_reader(bytes.get(), invalid_old_size, "test save underflow");
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(
        owner, &invalid_old_reader, &metadata, &settings, &seed));

    Bind_State_(world, *expected);
    world.leaders = Legacy_Leaders_()->leaders;
    ship_slots::Resize(world, 9000);
    world.next_colony_id = 0;
    SERIAL::Writer_ old_writer(bytes.get(), SAVEGAME::BUFFER_CAPACITY, "test save overflow");
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &old_writer, description, 0x12345678));
    const uint32_t old_size = Strip_Leader_Ids_(world, bytes.get(), Strip_Planet_Ids_(bytes.get(), Pack_Freight_For_Older_Save_(world, bytes.get(), old_writer.Length())));
    memcpy(bytes.get() + version_offset, &old_version, sizeof(old_version));

    Bind_State_(world, *actual);
    Clear_State_(world, *actual);
    SERIAL::Reader_ old_reader(bytes.get(), old_size, "test save underflow");
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &old_reader, &metadata, &settings, &seed));
    DOCTEST_CHECK((old_reader.Remaining() == 0));
    DOCTEST_CHECK((metadata.version == old_version));
    DOCTEST_CHECK(world.players[0].contact == expected->players[0].contact);
    DOCTEST_CHECK(world.next_colony_id == 0);
    DOCTEST_CHECK(world.ship_slots.size() == 9000);
    DOCTEST_CHECK((rows[0].position == game::s_ship_location{game::e_ship_location::in_flight, game::id_star{0}}));
    DOCTEST_CHECK((rows[8999].position == game::s_ship_location{game::e_ship_location::in_wormhole, game::id_star{1}}));
    DOCTEST_CHECK(rows.size() == 9000);

    Bind_State_(world, *expected);
    std::string error;
    for (int invalid_count : {MAX_SHIPS + 1}) {
        ship_slots::Resize(world, invalid_count);
        SERIAL::Writer_ invalid_writer(bytes.get(), SAVEGAME::BUFFER_CAPACITY, "test save overflow");
        DOCTEST_CHECK_FALSE(SAVEGAME::Write_Game(
            owner, game::current_session, MOX::settings, game_origin::state,
            &invalid_writer, description, 0x12345678, &error));
        DOCTEST_CHECK(error == "invalid ship count");
        DOCTEST_CHECK((invalid_writer.Length() == 0));
    }
    DOCTEST_REQUIRE(config::Commit_State(&default_config));
}

DOCTEST_TEST_CASE("version 5 save extension sections are independently framed") {
    constexpr uint8_t config_payload[] = {1, 2, 3};
    constexpr uint8_t lua_payload[] = {4, 5};
    const uint32_t extension_size = SAVEGAME::Extension_Size(
        sizeof(config_payload) + sizeof(lua_payload), 2);
    DOCTEST_REQUIRE(extension_size != 0);
    uint8_t bytes[64] = {};
    DOCTEST_REQUIRE(extension_size <= sizeof(bytes));
    SERIAL::Writer_ writer(bytes, extension_size, "test extension overflow");
    SAVEGAME::Write_Extension_Header(&writer,
        sizeof(config_payload) + sizeof(lua_payload),
        2);
    SAVEGAME::Write_Section_Header(&writer,
        SAVEGAME::SECTION_TYPE_LUA,
        SAVEGAME::SECTION_FORMAT_VERSION,
        SAVEGAME::SECTION_FLAG_REQUIRED,
        sizeof(lua_payload));
    writer.Write_Bytes(lua_payload, sizeof(lua_payload));
    SAVEGAME::Write_Section_Header(&writer,
        SAVEGAME::SECTION_TYPE_CONFIG,
        SAVEGAME::SECTION_FORMAT_VERSION,
        SAVEGAME::SECTION_FLAG_REQUIRED,
        sizeof(config_payload));
    writer.Write_Bytes(config_payload, sizeof(config_payload));
    DOCTEST_CHECK((writer.Length() == extension_size));

    SERIAL::Reader_ reader(bytes, extension_size, "test extension underflow");
    SAVEGAME::s_section_view sections[SAVEGAME::MAX_EXTENSION_SECTIONS];
    uint32_t section_count = 0;
    std::string diagnostic;
    DOCTEST_REQUIRE(SAVEGAME::Read_Extension(
        &reader,
        sections,
        SAVEGAME::MAX_EXTENSION_SECTIONS,
        &section_count,
        &diagnostic));
    DOCTEST_REQUIRE(section_count == 2);
    DOCTEST_CHECK((sections[0].type == SAVEGAME::SECTION_TYPE_LUA));
    DOCTEST_CHECK((sections[0].size == sizeof(lua_payload)));
    DOCTEST_CHECK((memcmp(
                      sections[0].data, lua_payload, sizeof(lua_payload)) == 0));
    DOCTEST_CHECK((sections[1].type == SAVEGAME::SECTION_TYPE_CONFIG));
    DOCTEST_CHECK((sections[1].size == sizeof(config_payload)));
    DOCTEST_CHECK((memcmp(
                      sections[1].data, config_payload, sizeof(config_payload)) == 0));

    const uint32_t invalid_size = UINT32_MAX;
    memcpy(bytes + SAVEGAME::EXTENSION_HEADER_SIZE + 8,
        &invalid_size,
        sizeof(invalid_size));
    SERIAL::Reader_ invalid_reader(
        bytes, extension_size, "test extension underflow");
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Extension(
        &invalid_reader,
        sections,
        SAVEGAME::MAX_EXTENSION_SECTIONS,
        &section_count,
        &diagnostic));
    DOCTEST_CHECK(diagnostic == "invalid save extension section");
}

DOCTEST_TEST_CASE("ship design editors reject previous owners outside the codec's faction domain") {
    DOCTEST_CHECK_FALSE(factions::Valid_Design_Owner(game::NO_OWNER));
    DOCTEST_CHECK(factions::Valid_Design_Owner(game::owner_slot{0}));
    DOCTEST_CHECK(factions::Valid_Design_Owner(game::owner_slot{NONPLAYER_SHIP_TYPE_HYDRA}));
    DOCTEST_CHECK_FALSE(factions::Valid_Design_Owner(game::owner_slot{NONPLAYER_SHIP_TYPE_HYDRA + 1}));
}

DOCTEST_TEST_CASE("invasion bonus codec distinguishes catalog slot zero from no officer") {
    for (const auto officer : {game::NO_LEADER, game::id_leader{0}}) {
        s_invasion_player_bonuses bonuses{};
        bonuses.officer_id = officer;
        bonuses.officer_bonus = officer == game::NO_LEADER ? 0 : 4;
        std::array<uint8_t, SERIAL::INVASION_BONUSES_BYTES> bytes{};
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "invasion bonus overflow");
        SERIAL::Write_Invasion_Bonuses(writer, bonuses);
        DOCTEST_CHECK(writer.Length() == bytes.size());
        DOCTEST_CHECK(bytes.back() == 0);

        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "invasion bonus underflow", true);
        s_invasion_player_bonuses decoded{};
        SERIAL::Read_Invasion_Bonuses(reader, decoded);
        DOCTEST_CHECK_FALSE(reader.Failed());
        DOCTEST_CHECK(reader.Remaining() == 0);
        DOCTEST_CHECK(decoded.officer_id.get() == officer);
        DOCTEST_CHECK(decoded.officer_bonus == bonuses.officer_bonus);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "latest and version 0 save streams restore the complete persisted state") {
    // Each State_ is over a megabyte, too large for the stack.
    auto expected_state = std::make_unique<State_>();
    auto actual_state = std::make_unique<State_>();
    State_& expected = *expected_state;
    State_& actual = *actual_state;
    Bind_State_(world, expected);
    Fill_State_(world, expected);
    const auto expected_leaders = world.leaders;
    config::s_config_state default_config;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&default_config));
    DOCTEST_REQUIRE(config::Commit_State(&default_config));
    const config::t_variable_id saved_variable =
        Variable_("race.picks.starting");
    DOCTEST_REQUIRE(saved_variable != config::CONFIG_NO_VARIABLE);
    config::s_typed_value saved_value = default_config.values[saved_variable];
    saved_value.integer_value = 12;
    config::generated::Set_Value(saved_variable, &saved_value, nullptr);
    const config::t_variable_id saved_maintenance =
        Variable_("colony.planet_maintenance.0");
    const config::t_variable_id saved_worker_base =
        Variable_("colony.production_worker_base.0");
    const config::t_variable_id saved_format =
        Variable_("interface.format.2.template");
    const config::t_variable_id saved_info_layout =
        Variable_("interface.info_menu_layout");
    DOCTEST_REQUIRE(saved_maintenance != config::CONFIG_NO_VARIABLE);
    DOCTEST_REQUIRE(saved_worker_base != config::CONFIG_NO_VARIABLE);
    DOCTEST_REQUIRE(saved_format != config::CONFIG_NO_VARIABLE);
    DOCTEST_REQUIRE(saved_info_layout != config::CONFIG_NO_VARIABLE);
    config::s_typed_value maintenance_value =
        default_config.values[saved_maintenance];
    config::s_typed_value worker_base_value =
        default_config.values[saved_worker_base];
    maintenance_value.integer_value = 255;
    worker_base_value.integer_value = 255;
    config::generated::Set_Value(
        saved_maintenance, &maintenance_value, nullptr);
    config::generated::Set_Value(
        saved_worker_base, &worker_base_value, nullptr);
    config::s_config_state saved_interface_config;
    DOCTEST_REQUIRE(config::Read_Current_State(&saved_interface_config));
    saved_interface_config.values[saved_format].string_value =
        "$TURNS$ saved cycles";
    saved_interface_config.values[saved_info_layout].integer_value =
        INFO::INFO_MENU_LAYOUT_ICE;
    DOCTEST_REQUIRE(config::Commit_State(&saved_interface_config));
    DOCTEST_REQUIRE(config::Track_State_Non_Default_Values(
        &saved_interface_config));
    DOCTEST_REQUIRE(config::Validate_State(&saved_interface_config));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = saved_interface_config;
    active_config.required_mods = {
        {"saved-balance", "1.2.0"},
        {"saved-assets", "3.4.5"},
    };
    expected.colonies[0].food2_per_farmer = 7;
    expected.colonies[0].industry_per_worker = 0;
    expected.colonies[1].industry_per_worker = 127;
    expected.colonies[2].industry_per_worker = 128;
    expected.colonies[3].industry_per_worker = 255;
    expected.planets[0].food_per_farmer = 3;
    test_planets::Record(0, world).food_per_farmer = 3;
    expected.players[0].tech_applications[TECH_APP_ION_DRIVE] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    expected.players[0].tech_applications[TECH_APP_ION_PULSE_CANNON] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    expected.players[0].tech_applications[TECH_APP_PHASOR] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    expected.players[0].tech_applications[TECH_APP_PHASOR_RIFLE] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    expected.players[0].tech_applications[TECH_APP_CLOAKING_DEVICE] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    expected.players[0].tech_applications[TECH_APP_STASIS_FIELD] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;

    s_settings expected_settings = MOX::settings;
    const auto expected_antarans = world.antarans;
    s_movable_box expected_boxes[5] = {};
    int16_t expected_box_order[5] = {};
    s_MSG expected_messages[MAX_MESSAGES] = {};
    s_MSG expected_legacy_messages[MAX_MESSAGES] = {};
    uint8_t expected_interesting[MAX_PLAYERS] = {};
    uint8_t expected_colonize_check[BITMAP(MAX_STARS)] = {};
    uint8_t expected_first_msg[MAX_PLAYERS] = {};
    uint8_t expected_max_msgs[MAX_PLAYERS] = {};
    uint8_t expected_n_msgs[MAX_PLAYERS] = {};
    expected.players[0].home_planet_id = game::id_planet{70000};
    expected.players[1].home_planet_id = game::NO_PLANET;
    expected.players[0].sneak_attack_planet = game::id_planet{73000};
    expected.players[0].opportunity_planet_id[MAX_PLAYERS - 1] = game::id_planet{80000};
    expected.players[1].sneak_attack_planet = game::NO_PLANET;
    expected.players[1].opportunity_planet_id[0] = game::NO_PLANET;
    expected.players[0].settlers[0] = {
        .source_colony = game::id_colony{699}, .destination = game::id_planet{70000}, .race = 7, .eta = 12,
        .profession = POP::PROF_SCIENTIST,
    };
    expected.players[0].settlers[MAX_FREIGHTED_SETTLERS - 1] = SERIAL::Decode_Packed_Settler(0x123456789ABCDEF0ull);
    const uint16_t legacy_crew_experience = expected.ships[0].crew_experience;
    expected.ships[0].crew_experience = UINT16_MAX;
    rows[0].crew_experience = UINT16_MAX;
    auto expected_legacy_reports = world.reports;
    std::ranges::transform(world.messages, expected_legacy_messages, &s_message::View);
    for (s_MSG& message : expected_legacy_messages) {
        switch (message.msg_type) {
            case MSG_TYPE_LOST_SHIP:
                message.u.lost_ship.destination.star_id = game::id_star{message.u.lost_ship.destination.star_id.get().id % ORIGINAL_MAX_STARS};
                break;
            case MSG_TYPE_SCRAP_SHIP:
                message.u.scrap_ship.destination.star_id = game::id_star{message.u.scrap_ship.destination.star_id.get().id % ORIGINAL_MAX_STARS};
                break;
            case MSG_TYPE_ARTEMIS:
                message.u.artemis.destination.star_id = game::id_star{message.u.artemis.destination.star_id.get().id % ORIGINAL_MAX_STARS};
                break;
            default:
                break;
        }
    }
    for (uint32_t i = 0; i < MAX_REPORTS; ++i) {
        auto& report = expected_legacy_reports[i];
        // The checked-in classic fixture was filled using the old payload layout.
        uint8_t bytes[4];
        Fill_Bytes_(bytes, sizeof(bytes), 0x56780000u + i);
        const auto load_short = [&](int offset) {
            return static_cast<int16_t>(bytes[offset] | (uint16_t{bytes[offset + 1]} << 8));
        };
        const game::id_player framed{static_cast<uint32_t>(static_cast<int8_t>(bytes[0]))};
        const game::id_player victim{bytes[1]};
        const game::id_player enemy{static_cast<uint32_t>(load_short(0))};
        switch (report.type) {
            case e_report_type::own_spy_theft: report.payload = s_report_steal{framed, victim, load_short(2)}; break;
            case e_report_type::own_spy_sabotage: report.payload = s_report_sabotage{framed, victim, game::id_planet{bytes[2]}, bytes[3]}; break;
            case e_report_type::enemy_spy_theft: report.payload = s_report_enemy_steal{enemy, load_short(2)}; break;
            case e_report_type::enemy_spy_sabotage: report.payload = s_report_enemy_sabotage{enemy, game::id_planet{bytes[2]}, bytes[3]}; break;
            default: break;
        }
    }

    expected.planets[358].star_id = game::id_star{static_cast<uint32_t>(511)};
    test_planets::Record(358, world).star_id = game::id_star{511};
    expected.stars[70].wormhole_star_id = game::id_star{static_cast<uint32_t>(510)};
    expected.stars[70].next_wfi_in_list = game::id_star{static_cast<uint32_t>(509)};
    test_stars::Set(70, expected.stars[70], world);
    expected.players[0].offensive_stagepoint = game::id_star{508};
    expected.players[0].diplomacy_system[1] = game::id_star{509};
    expected.players[0].diplomacy_proposal_system_bribe[1] = game::id_star{510};
    std::get<s_report_sabotage>(world.reports[2].payload).planet_id = game::id_planet{359};
    std::get<s_report_enemy_sabotage>(world.reports[3].payload).planet_id = game::id_planet{358};
    for (auto& entry : world.messages) {
        auto message = entry.View();
        switch (message.msg_type) {
            case MSG_TYPE_COLONY:
                message.u.colony.planet_id = game::id_planet{359};
                break;
            case MSG_TYPE_LOST_SHIP:
                message.u.lost_ship.destination = {game::e_star_destination::star, game::id_star{511}};
                message.u.lost_ship.ship_idx = 999;
                break;
            case MSG_TYPE_SCRAP_SHIP:
                message.u.scrap_ship.destination = {game::e_star_destination::star, game::id_star{510}};
                message.u.scrap_ship.ship_idx = 998;
                break;
            case MSG_TYPE_LOST_COLONY:
                message.u.lost_colony.planet_id = game::id_planet{899};
                break;
            case MSG_TYPE_HYPERSPACE_BEAST:
                message.u.hyperspace_beast.destination = {game::e_star_destination::star, game::id_star{511}};
                break;
            case MSG_TYPE_ARTEMIS:
                message.u.artemis.destination = {game::e_star_destination::star, game::id_star{511}};
                break;
            case MSG_TYPE_ARTEMIS_LEADER:
                message.u.artemis_leader.destination = {game::e_star_destination::star, game::id_star{510}};
                break;
            case MSG_TYPE_FAILED_RETREAT:
                message.u.retreat.destination = {game::e_star_destination::star, game::id_star{509}};
                break;
            case MSG_TYPE_ANOMALY:
                message.u.anomaly.destination = {game::e_star_destination::star, game::id_star{508}};
                break;
            case MSG_TYPE_EEL_SPAWNED:
            case MSG_TYPE_EEL_VANISHED:
                message.u.eel.destination = {game::e_star_destination::star, game::id_star{507}};
                break;
            case MSG_TYPE_ARTIFACTS:
                message.u.artifacts.destination = {game::e_star_destination::star, game::id_star{506}};
                break;
            default:
                break;
        }
        entry = s_message(message);
    }
    s_MSG enroute_msg = {};
    enroute_msg.msg_type = MSG_TYPE_COLONY;
    enroute_msg.u.colony.planet_id = game::id_planet{359};
    enroute_msg.u.colony.subtype = MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE;
    enroute_msg.u.colony.c.settlers_enroute = {300, 7};
    world.messages[MAX_MESSAGES - 1] = s_message(enroute_msg);

    memcpy(expected_boxes, MOX::moveable_box, sizeof(MOX::moveable_box));
    memcpy(expected_box_order, MOX::moveable_box_order, sizeof(MOX::moveable_box_order));
    const auto expected_history = world.history_metadata;
    const auto expected_reports = world.reports;
    const auto expected_events = world.events.records;
    std::ranges::transform(world.messages, expected_messages, &s_message::View);
    std::ranges::copy(world.report_progress.something_interesting_happened, expected_interesting);
    std::ranges::copy(world.report_progress.done_colonize_check, expected_colonize_check);
    std::ranges::copy(world.first_message, expected_first_msg);
    std::ranges::copy(world.message_capacity, expected_max_msgs);
    std::ranges::copy(world.message_count, expected_n_msgs);

    uint8_t* versioned = static_cast<uint8_t*>(malloc(SAVEGAME::BUFFER_CAPACITY));
    DOCTEST_REQUIRE(versioned != nullptr);
    SERIAL::Writer_ writer(versioned, SAVEGAME::BUFFER_CAPACITY, "test save overflow");
    char description[37] = "Exhaustive save state";
    constexpr uint32_t random_seed = 0xCAFEBABE;
    for (uint32_t i = 0; i < world.next_colony_id; ++i) {
        expected.colonies[i].id = game::id_colony{i};
        test_colonies::Set(i, expected.colonies[i], world);
        expected.planets[i].colony_id = game::id_colony{i};
        test_planets::Record(i, world).colony_id = game::id_colony{i};
    }
    std::copy(std::begin(expected.players), std::end(expected.players), world.players.begin());
    TEST_LUA_SAVE::finalize_fingerprint_count = 0;
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(
        owner, game::current_session, MOX::settings, game_origin::state,
        &writer, description, random_seed));
    DOCTEST_CHECK(TEST_LUA_SAVE::finalize_fingerprint_count == 1);
    DOCTEST_CHECK((writer.Length() < SAVEGAME::BUFFER_CAPACITY));

    config::s_config_state saved_config;
    DOCTEST_REQUIRE(config::Read_Current_State(&saved_config));
    const uint32_t saved_config_size = config::Config_Snapshot_Size(
        &config::saved_config_snapshot, &saved_config, &active_config.required_mods);
    DOCTEST_REQUIRE(saved_config_size != 0);
    DOCTEST_REQUIRE((writer.Length() > saved_config_size));

    constexpr uint32_t versioned_game_header_size =
        sizeof(uint32_t) + sizeof(SAVEGAME::s_metadata::description) +
        sizeof(int32_t) + sizeof(int8_t) + sizeof(uint16_t);
    constexpr uint32_t fake_lua_snapshot_size = sizeof(uint32_t);
    const uint32_t extension_size = SAVEGAME::Extension_Size(
        saved_config_size + fake_lua_snapshot_size + game_origin::SERIALIZED_SIZE, 3);
    DOCTEST_REQUIRE(extension_size != 0);
    const uint32_t extension_offset = writer.Length() - extension_size;
    constexpr uint32_t colonies_offset = versioned_game_header_size +
        sizeof(s_settings) + sizeof(uint32_t) + sizeof(int16_t);
    constexpr size_t old_colony_size = 0x169;
    auto packed = std::vector<uint8_t>(versioned, versioned + writer.Length());
    const auto packed_size = Pack_Freight_For_Older_Save_(world, packed.data(), packed.size());
    uint32_t previous_colony_format_size = packed_size - 4 - 7 * world.next_colony_id;
    uint8_t* previous_colony_format = static_cast<uint8_t*>(malloc(previous_colony_format_size));
    DOCTEST_REQUIRE(previous_colony_format != nullptr);
    memcpy(previous_colony_format, packed.data(), colonies_offset);
    for (int i = 0; i < world.next_colony_id; ++i) {
        auto* output = previous_colony_format + colonies_offset + i * old_colony_size;
        const auto* input = packed.data() + colonies_offset + 4 + i * SERIAL::COLONY_BYTES + 4;
        memcpy(output, input, 4);
        memcpy(output + 4, input + 6, old_colony_size - 4);
    }
    memcpy(previous_colony_format + colonies_offset + world.next_colony_id * old_colony_size,
        packed.data() + colonies_offset + 4 + world.next_colony_id * SERIAL::COLONY_BYTES,
        packed_size - colonies_offset - 4 - world.next_colony_id * SERIAL::COLONY_BYTES);
    previous_colony_format_size = Strip_Planet_Ids_(previous_colony_format, previous_colony_format_size, old_colony_size);
    previous_colony_format_size = Strip_Leader_Ids_(world, previous_colony_format, previous_colony_format_size);
    SERIAL::Reader_ extension_reader(versioned + extension_offset,
        extension_size,
        "test extension underflow");
    SAVEGAME::s_section_view sections[SAVEGAME::MAX_EXTENSION_SECTIONS];
    uint32_t section_count = 0;
    std::string extension_diagnostic;
    DOCTEST_REQUIRE(SAVEGAME::Read_Extension(
        &extension_reader,
        sections,
        SAVEGAME::MAX_EXTENSION_SECTIONS,
        &section_count,
        &extension_diagnostic));
    DOCTEST_CHECK((extension_reader.Remaining() == 0));
    DOCTEST_REQUIRE(section_count == 3);
    DOCTEST_CHECK((sections[0].type == SAVEGAME::SECTION_TYPE_CONFIG));
    DOCTEST_CHECK((sections[0].version == SAVEGAME::SECTION_FORMAT_VERSION));
    DOCTEST_CHECK((sections[0].flags == SAVEGAME::SECTION_FLAG_REQUIRED));
    DOCTEST_CHECK((sections[0].size == saved_config_size));
    DOCTEST_CHECK((sections[1].type == SAVEGAME::SECTION_TYPE_LUA));
    DOCTEST_CHECK((sections[1].version == SAVEGAME::SECTION_FORMAT_VERSION));
    DOCTEST_CHECK((sections[1].flags == SAVEGAME::SECTION_FLAG_REQUIRED));
    DOCTEST_CHECK((sections[1].size == fake_lua_snapshot_size));
    DOCTEST_CHECK(sections[2].type == SAVEGAME::SECTION_TYPE_ORIGIN);
    DOCTEST_CHECK(sections[2].size == game_origin::SERIALIZED_SIZE);
    DOCTEST_CHECK(extension_offset > versioned_game_header_size);

    constexpr uint32_t antaran_runtime_state_size =
        SERIAL::ANTARAN_HISTORY_BYTES;
    constexpr uint32_t freight_capacity_state_size =
        MAX_PLAYERS *
        (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS) *
        sizeof(uint64_t);
    const uint32_t jump_gate_redirect_state_size =
        static_cast<int16_t>(world.ship_slots.size()) * (sizeof(int16_t) + sizeof(int32_t));
    const uint32_t version_one_size = previous_colony_format_size -
        jump_gate_redirect_state_size - freight_capacity_state_size -
        antaran_runtime_state_size - extension_size;
    uint8_t* version_one = static_cast<uint8_t*>(malloc(version_one_size));
    DOCTEST_REQUIRE(version_one != nullptr);
    memcpy(version_one, previous_colony_format, version_one_size);
    constexpr uint32_t version_offset =
        sizeof(uint32_t) + sizeof(SAVEGAME::s_metadata::description) +
        sizeof(int32_t) + sizeof(int8_t);
    const uint16_t version_one_number = 1;
    memcpy(version_one + version_offset, &version_one_number, sizeof(version_one_number));

    uint8_t* short_nebula_save = static_cast<uint8_t*>(malloc(SAVEGAME::BUFFER_CAPACITY));
    DOCTEST_REQUIRE(short_nebula_save != nullptr);
    SERIAL::Writer_ short_nebula_writer(short_nebula_save, SAVEGAME::BUFFER_CAPACITY, "test save overflow");
    world.geometry.nebula_count = ORIGINAL_MAX_NEBULAS;
    SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
        game_origin::state, &short_nebula_writer, description, random_seed);
    world.geometry.nebula_count = MAX_NEBULAS;
    DOCTEST_CHECK((writer.Length() - short_nebula_writer.Length() ==
        (MAX_NEBULAS - ORIGINAL_MAX_NEBULAS) * SERIAL::NEBULA_BYTES));
    free(short_nebula_save);

    config::s_config_state changed_interface_config = saved_config;
    changed_interface_config.values[saved_format].string_value =
        "$TURNS$ changed cycles";
    changed_interface_config.values[saved_info_layout].integer_value =
        INFO::INFO_MENU_LAYOUT_CLASSIC;
    DOCTEST_REQUIRE(config::Commit_State(&changed_interface_config));

    FILE* legacy_file = fopen(SAVEGAME_TEST_DATA_DIR "/savegame_v0.sav", "rb");
    DOCTEST_REQUIRE(legacy_file != nullptr);
    DOCTEST_REQUIRE(fseek(legacy_file, 0, SEEK_END) == 0);
    long legacy_size_long = ftell(legacy_file);
    DOCTEST_REQUIRE(legacy_size_long == 208000);
    DOCTEST_REQUIRE(fseek(legacy_file, 0, SEEK_SET) == 0);
    uint32_t legacy_size = static_cast<uint32_t>(legacy_size_long);
    uint8_t* legacy = static_cast<uint8_t*>(malloc(SAVEGAME::BUFFER_CAPACITY));
    DOCTEST_REQUIRE(legacy != nullptr);
    DOCTEST_REQUIRE(fread(legacy, 1, legacy_size, legacy_file) == legacy_size);
    fclose(legacy_file);

    const uint32_t first_legacy_settler = 0x7C17F2EAu;
    uint8_t* first_legacy_settler_ptr = nullptr;
    for (uint32_t offset = 0;
         offset + sizeof(first_legacy_settler) <= legacy_size;
         ++offset) {
        if (memcmp(legacy + offset, &first_legacy_settler, sizeof(first_legacy_settler)) == 0) {
            DOCTEST_REQUIRE(first_legacy_settler_ptr == nullptr);
            first_legacy_settler_ptr = legacy + offset;
        }
    }
    DOCTEST_REQUIRE(first_legacy_settler_ptr != nullptr);
    *first_legacy_settler_ptr = 0xfa;

    uint8_t* version_zero = static_cast<uint8_t*>(malloc(SAVEGAME::BUFFER_CAPACITY));
    DOCTEST_REQUIRE(version_zero != nullptr);
    memcpy(version_zero, legacy, version_offset);
    const uint32_t versioned_header = SAVEGAME::VERSIONED_HEADER;
    const uint16_t legacy_version = 0;
    memcpy(version_zero, &versioned_header, sizeof(versioned_header));
    memcpy(version_zero + version_offset, &legacy_version, sizeof(legacy_version));
    memcpy(version_zero + version_offset + sizeof(legacy_version),
        legacy + version_offset,
        legacy_size - version_offset);
    const uint32_t version_zero_size = legacy_size + sizeof(legacy_version);
    // The frozen v0 fixture uses patterned metadata, unlike the v9 test world.
    const game::s_history_metadata expected_legacy_history{23869, 7177, -26527, -23932, 17820, -3011};

    TEST_CONFIG_SNAPSHOT::commit_count = 0;
    for (int format = 0; format < 3; ++format) {
        Bind_State_(world, actual);
        Clear_State_(world, actual);
        orion2re::lua::game::Reset_Ship_Generations(world);
        DOCTEST_REQUIRE(orion2re::lua::game::Advance_Ship_Generation(world, 0));
        DOCTEST_REQUIRE(orion2re::lua::game::Advance_Ship_Generation(world, 0));
        const uint8_t* data = format == 0 ? versioned : format == 1 ? legacy
                                                                    : version_zero;
        uint32_t size = format == 0 ? writer.Length() : format == 1 ? legacy_size
                                                                     : version_zero_size;
        SERIAL::Reader_ reader(data, size, "test save underflow");
        SAVEGAME::s_metadata metadata = {};
        s_settings loaded_settings = {};
        uint32_t loaded_seed = 0;

        DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &reader, &metadata, &loaded_settings, &loaded_seed));
        if (format == 0 && !world.creation_budget.enabled) {
            const auto& loaded = world;
            DOCTEST_REQUIRE(loaded.ship_slots.size() < MAX_SHIPS);
            constexpr game::owner_slot antaran{NONPLAYER_SHIP_TYPE_ANTARAN};
            int quota = 0;
            for (const auto& count : loaded.antarans.offensive_ships) quota += count;
            quota = quota > 20 ? 20 : std::max(quota, 0) + 2;
            int saved_reservations = 0;
            int tail_reservations = 0;
            for (size_t slot = 0; slot < MAX_SHIPS; ++slot) {
                if (!ship_slots::Available(loaded, slot) || ship_slots::Owner(loaded, slot) != antaran) continue;
                if (slot < loaded.ship_slots.size()) ++saved_reservations;
                else ++tail_reservations;
            }
            DOCTEST_CHECK(tail_reservations == std::max(0, quota - saved_reservations));
            if (tail_reservations > 0) DOCTEST_CHECK(ship_slots::Owner(loaded, loaded.ship_slots.size()) == antaran);
            const auto first_spawn = ship_slots::First_Available_Reservation(loaded, antaran);
            DOCTEST_REQUIRE(first_spawn >= 0);
            DOCTEST_CHECK(ship_slots::Owner(loaded, first_spawn) == antaran);
            if (saved_reservations == 0) DOCTEST_CHECK(first_spawn == loaded.ship_slots.size());
        } else if (format == 0) {
            const auto& loaded = world;
            DOCTEST_CHECK(loaded.creation_budget.enabled);
            DOCTEST_CHECK(loaded.creation_budget.nonplayer_ships > 0);
            DOCTEST_CHECK(entity_allocation::Valid(loaded, loaded.creation_budget));
            const auto row = ship_slots::First_Available_Reservation(loaded, game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
            DOCTEST_REQUIRE(row >= 0);
            DOCTEST_CHECK(ship_slots::Available(loaded, row));
        }
        const std::string loaded_config_message =
            SAVEGAME::Consume_Loaded_Config_Message(owner);
        if (format == 0) {
            DOCTEST_CHECK(
                loaded_config_message ==
                "Loaded config: saved-balance, saved-assets");
            DOCTEST_CHECK(
                SAVEGAME::Consume_Loaded_Config_Message(owner).empty());
        } else {
            DOCTEST_CHECK((loaded_config_message.empty()));
        }
        DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == format + 1);
        DOCTEST_REQUIRE((TEST_CONFIG_SNAPSHOT::committed_state.values.size() ==
            config::variable_count));
        if (format == 0) {
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::required_mods ==
                active_config.required_mods));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_variable].integer_value == saved_value.integer_value));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_maintenance].integer_value == maintenance_value.integer_value));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_worker_base].integer_value == worker_base_value.integer_value));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_format].string_value == "$TURNS$ saved cycles"));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_info_layout].integer_value == INFO::INFO_MENU_LAYOUT_ICE));
        } else {
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::required_mods.empty()));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_variable].integer_value == default_config.values[saved_variable].integer_value));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_maintenance].integer_value == default_config.values[saved_maintenance].integer_value));
            DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::committed_state.values[saved_worker_base].integer_value == default_config.values[saved_worker_base].integer_value));
        }
        DOCTEST_CHECK((reader.Length() == size));
        DOCTEST_CHECK((metadata.header == (format == 1 ? SAVEGAME::LEGACY_HEADER : SAVEGAME::VERSIONED_HEADER)));
        DOCTEST_CHECK((metadata.version == (format == 0 ? SAVEGAME::CURRENT_VERSION : 0)));
        DOCTEST_CHECK((memcmp(metadata.description, description, sizeof(description)) == 0));
        DOCTEST_CHECK((metadata.stardate == 35123));
        DOCTEST_CHECK(world.stardate == metadata.stardate);
        DOCTEST_CHECK((metadata.game_type == 2));
        DOCTEST_CHECK(loaded_seed == random_seed);
        DOCTEST_CHECK(memcmp(&loaded_settings, &expected_settings, sizeof(expected_settings)) == 0);
        if (format == 0) {
            Check_Versioned_State_(world, expected);
            DOCTEST_CHECK(world.leaders == expected_leaders);
            DOCTEST_CHECK((world.colonies.at(game::id_colony{0}).industry_per_worker == 0));
            DOCTEST_CHECK((world.colonies.at(game::id_colony{1}).industry_per_worker == 127));
            DOCTEST_CHECK((world.colonies.at(game::id_colony{2}).industry_per_worker == 128));
            DOCTEST_CHECK((world.colonies.at(game::id_colony{3}).industry_per_worker == 255));
            DOCTEST_CHECK(rows[511].prior_jump_gate_destination == game::id_star{511});
            DOCTEST_CHECK((rows[511].prior_jump_gate_stardate == 35123));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_ION_DRIVE] ==
                TECH_RESEARCH_STATUS_AVAILABLE));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_ION_PULSE_CANNON] ==
                TECH_RESEARCH_STATUS_UNAVAILABLE));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_PHASOR] ==
                TECH_RESEARCH_STATUS_UNAVAILABLE));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_PHASOR_RIFLE] ==
                TECH_RESEARCH_STATUS_AVAILABLE));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_CLOAKING_DEVICE] ==
                TECH_RESEARCH_STATUS_AVAILABLE));
            DOCTEST_CHECK((world.players[0]
                              .tech_applications[TECH_APP_STASIS_FIELD] ==
                TECH_RESEARCH_STATUS_UNAVAILABLE));
            DOCTEST_CHECK(world.players[0].home_planet_id == game::id_planet{70000});
            DOCTEST_CHECK(world.players[1].home_planet_id == game::NO_PLANET);
            DOCTEST_CHECK(world.players[0].sneak_attack_planet == game::id_planet{73000});
            DOCTEST_CHECK(world.players[0].opportunity_planet_id[MAX_PLAYERS - 1] == game::id_planet{80000});
            DOCTEST_CHECK(world.players[1].sneak_attack_planet == game::NO_PLANET);
            DOCTEST_CHECK(world.players[1].opportunity_planet_id[0] == game::NO_PLANET);
            DOCTEST_CHECK(world.players[0].settlers[0].source_colony == game::id_colony{699});
            DOCTEST_CHECK(world.players[0].settlers[0].destination == game::id_planet{70000});
        } else {
            DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(world, 0) == 1);
            DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(
                world,
                              static_cast<int16_t>(world.ship_slots.size()) - 1) == 1);
            expected.ships[0].crew_experience = legacy_crew_experience;
            Check_Legacy_State_Except_Players_(world, expected);
            expected.ships[0].crew_experience = UINT16_MAX;
            for (int player_idx = 0; player_idx < MAX_PLAYERS; ++player_idx) {
                const s_ship_design& sixth_design =
                    world.players[player_idx].ship_designs[SHIP_SIZE_DOOM_STAR];
                DOCTEST_CHECK((sixth_design.ship_type == SHIP_TYPE_COMBAT));
                DOCTEST_CHECK((sixth_design.size == SHIP_SIZE_DOOM_STAR));
                DOCTEST_CHECK(sixth_design.previous_owner == game::owner_slot{player_idx});
                DOCTEST_CHECK((sixth_design.picture_num ==
                    (loaded_settings.strategic_combat_flag != 0
                            ? 0x2B
                            : 0)));
            }
            DOCTEST_CHECK(world.players[0].settlers[0] == SERIAL::Decode_Packed_Settler(0x00007C1700F2FFFFull));
            DOCTEST_CHECK(world.players[0].settlers[0].source_colony == game::NO_COLONY);
            DOCTEST_CHECK(world.players[0].settlers[1] == SERIAL::Decode_Packed_Settler(0x0000A01400730027ull));
            DOCTEST_CHECK(world.players[0].settlers[24] == SERIAL::Decode_Packed_Settler(0x0000A58E00130067ull));
            DOCTEST_CHECK(world.players[7].settlers[0] == SERIAL::Decode_Packed_Settler(0x0000478B00CD000Aull));
            DOCTEST_CHECK(world.players[7].settlers[24] == SERIAL::Decode_Packed_Settler(0x0000D81700EE00D1ull));
            DOCTEST_CHECK((Is_Zero_(
                &world.players[0].settlers[ORIGINAL_MAX_FREIGHTED_SETTLERS],
                (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS) *
                    sizeof(world.players[0].settlers[0]))));
        }
        auto expected_loaded_antarans = expected_antarans;
        if (format != 0) {
            expected_loaded_antarans.offensive_titan_built = 0;
            expected_loaded_antarans.offensive_limit_exhausted_mask = 0;
        }
        DOCTEST_CHECK(world.antarans == expected_loaded_antarans);
        auto expected_system_box = expected_boxes[0];
        if (format != 0) {
            // The classic fixture's patterned box slot does not name a live star.
            expected_system_box.id = -1;
            expected_system_box.star_id = game::NO_STAR;
        }
        DOCTEST_CHECK(memcmp(&MOX::moveable_box[0], &expected_system_box, sizeof(expected_system_box)) == 0);
        DOCTEST_CHECK(memcmp(MOX::moveable_box + 1, expected_boxes + 1, 4 * sizeof(s_movable_box)) == 0);
        DOCTEST_CHECK(memcmp(MOX::moveable_box_order, expected_box_order, sizeof(MOX::moveable_box_order)) == 0);
        DOCTEST_CHECK(world.history_metadata == (format == 0 ? expected_history : expected_legacy_history));
        DOCTEST_CHECK(world.reports == (format == 0 ? expected_reports : expected_legacy_reports));
        for (int type = 0; type < EVENT_COUNT; ++type) {
            DOCTEST_CAPTURE(type);
            auto event = expected_events[type];
            SERIAL::Import_Event_Ship_Target(world, event, type);
            DOCTEST_CHECK(world.events.records[type] == event);
        }
        for (int i = 0; i < MAX_MESSAGES; ++i) {
            DOCTEST_CAPTURE(i);
            auto message = format == 0 ? expected_messages[i] : expected_legacy_messages[i];
            if (format != 0) SERIAL::Import_Legacy_Notice_Ships(world, message, 0, 0);
            const auto expected_message = s_message(message);
            const auto& loaded_message = world.messages[i];
            DOCTEST_CAPTURE(format);
            DOCTEST_CAPTURE(int(loaded_message.View().msg_type));
            DOCTEST_CAPTURE(int(message.msg_type));
            DOCTEST_CHECK(int(loaded_message.priority) == int(message.priority));
            DOCTEST_CHECK(loaded_message == expected_message);
        }
        const auto& progress = world.report_progress;
        for (size_t byte = 0; byte < std::size(expected_interesting); ++byte) {
            DOCTEST_CAPTURE(format);
            DOCTEST_CAPTURE(byte);
            DOCTEST_CHECK(int(progress.something_interesting_happened[byte]) == int(expected_interesting[byte]));
        }
        const size_t colonize_check_size = format == 0 ? sizeof(expected_colonize_check) : BITMAP(ORIGINAL_MAX_STARS);
        for (size_t byte = 0; byte < std::size(expected_colonize_check); ++byte) {
            DOCTEST_CAPTURE(format);
            DOCTEST_CAPTURE(byte);
            const int expected_byte = byte < colonize_check_size ? expected_colonize_check[byte] : 0;
            DOCTEST_CHECK(int(progress.done_colonize_check[byte]) == expected_byte);
        }
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            DOCTEST_CAPTURE(format);
            DOCTEST_CAPTURE(i);
            DOCTEST_CHECK(int(world.first_message[i]) == int(expected_first_msg[i]));
            DOCTEST_CHECK(int(world.message_capacity[i]) == int(expected_max_msgs[i]));
            DOCTEST_CHECK(int(world.message_count[i]) == int(expected_n_msgs[i]));
        }
        DOCTEST_CHECK(world.next_colony_id == (format == 0 ? 700 : 249));
        DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == (format == 0 ? 900 : 359));
        DOCTEST_CHECK(std::ssize(world.stars) == (format == 0 ? 512 : 71));
        DOCTEST_CHECK(world.player_count == 8);
        DOCTEST_CHECK(world.ship_slots.size() == (format == 0 ? 1000 : 499));
        DOCTEST_CHECK(legacy_world::Encode_Player_Slot(MOX::local_player) == 7);
        DOCTEST_CHECK(MOX::max_map_scale == 31);
        DOCTEST_CHECK(MOX::max_zoom_count == 19);
        DOCTEST_CHECK(MOX::star_bg_index == 6);
        DOCTEST_CHECK(world.geometry.max_x == 311);
        DOCTEST_CHECK(world.geometry.max_y == 177);
        DOCTEST_CHECK(MOX::fleet_icon_button_count == 421);
        DOCTEST_CHECK(world.geometry.nebula_count == (format == 0 ? MAX_NEBULAS : ORIGINAL_MAX_NEBULAS));
        DOCTEST_CHECK(world.report_count == MAX_REPORTS);
        DOCTEST_CHECK(progress.done_player_reports.To_Byte() == 0xA5);
        DOCTEST_CHECK(progress.displayed_msgs.To_Byte() == 0x5A);
        DOCTEST_CHECK(progress.displayed_gnn.To_Byte() == 0xC3);
        DOCTEST_CHECK(world.council.phase == game::e_council_phase::other_nominee_won);
        DOCTEST_CHECK(world.council.next_meeting_turn == 1777);
        DOCTEST_CHECK(game::current_session.save_load_ui_lock_code == 0xBEEF);
        DOCTEST_CHECK(world.events.last_event_stardate == 0x12345678);
        DOCTEST_CHECK(world.events.delay_count == -123);
        DOCTEST_CHECK(MOX::cur_map_scale == 23);
        DOCTEST_CHECK(MOX::cur_map_x == -144);
        DOCTEST_CHECK(MOX::cur_map_y == 155);
    }
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 3);
    const uint16_t version_six_number = 6;
    memcpy(previous_colony_format + version_offset, &version_six_number, sizeof(version_six_number));
    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SERIAL::Reader_ version_six_reader(previous_colony_format,
        previous_colony_format_size,
        "test save underflow");
    SAVEGAME::s_metadata version_six_metadata = {};
    s_settings version_six_settings = {};
    uint32_t version_six_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(owner, &version_six_reader,
        &version_six_metadata,
        &version_six_settings,
        &version_six_seed));
    DOCTEST_CHECK((version_six_reader.Remaining() == 0));
    DOCTEST_CHECK((version_six_metadata.version == 6));
    DOCTEST_CHECK((world.colonies.at(game::id_colony{0}).buildings_scrapped_this_turn ==
        (world.colonies.at(game::id_colony{0}).last_turn_building_destroyed != 0 ? 1 : 0)));
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 4);
    TEST_CONFIG_SNAPSHOT::commit_count = 1;

    Bind_State_(world, actual);
    Clear_State_(world, actual);
    TEST_CONFIG_SNAPSHOT::reapply_succeeds = false;
    TEST_CONFIG_SNAPSHOT::reapply_error =
        "Required mod 'saved-balance' was not found.";
    SERIAL::Reader_ unavailable_package_reader(
        versioned, writer.Length(), "test save underflow");
    SAVEGAME::s_metadata unavailable_package_metadata = {};
    s_settings unavailable_package_settings = {};
    uint32_t unavailable_package_seed = 0;
    std::string unavailable_package_error;
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(
        owner, &unavailable_package_reader, &unavailable_package_metadata, &unavailable_package_settings, &unavailable_package_seed, &unavailable_package_error));
    DOCTEST_CHECK(
        unavailable_package_error ==
        "Cannot load this save: its game configuration could not be restored.\nRequired mod 'saved-balance' was not found.");
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner).empty());
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);
    test_planets::Resize_Dense(1, world);
    test_planets::Record(0, world).food_per_farmer = 77;
    MOX::cur_map_x = 321;
    SERIAL::Reader_ legacy_config_failure_reader(
        legacy, legacy_size, "test save underflow");
    TEST_CONFIG_SNAPSHOT::reapply_error = "unable to activate vanilla config";
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(
        owner, &legacy_config_failure_reader, &unavailable_package_metadata, &unavailable_package_settings, &unavailable_package_seed, &unavailable_package_error));
    DOCTEST_CHECK(unavailable_package_error ==
        "Cannot load this save: its game configuration could not be restored.\nunable to activate vanilla config");
    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 1);
    DOCTEST_CHECK((world.planets.at(game::id_planet{0}).food_per_farmer == 77));
    DOCTEST_CHECK(MOX::cur_map_x == 321);
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);
    TEST_CONFIG_SNAPSHOT::reapply_succeeds = true;
    TEST_CONFIG_SNAPSHOT::reapply_error.clear();

    struct s_section_error_case {
        uint32_t index;
        uint32_t type;
        uint16_t version;
        uint16_t flags;
        const char* message;
    };
    const s_section_error_case section_errors[] = {
        {0, SAVEGAME::SECTION_TYPE_CONFIG, SAVEGAME::SECTION_FORMAT_VERSION + 1, SAVEGAME::SECTION_FLAG_REQUIRED, "Cannot load this save: its 'game configuration' section uses an unsupported format.\nSaved format: 2.\nSupported format: 1."},
        {1, SAVEGAME::SECTION_TYPE_LUA, SAVEGAME::SECTION_FORMAT_VERSION + 1, SAVEGAME::SECTION_FLAG_REQUIRED, "Cannot load this save: its 'mod data' section uses an unsupported format.\nSaved format: 2.\nSupported format: 1."},
        {1, SAVEGAME::SECTION_TYPE_CONFIG, SAVEGAME::SECTION_FORMAT_VERSION, SAVEGAME::SECTION_FLAG_REQUIRED, "Cannot load this save: it contains duplicate game configuration data."},
        {0, 0, SAVEGAME::SECTION_FORMAT_VERSION, 0, "Cannot load this save: required data is missing.\nMissing: game configuration."},
        {1, 0, SAVEGAME::SECTION_FORMAT_VERSION, 0, "Cannot load this save: required data is missing.\nMissing: mod data."},
        {0, 0, SAVEGAME::SECTION_FORMAT_VERSION, SAVEGAME::SECTION_FLAG_REQUIRED, "Cannot load this save: it contains required data this game does not recognize. Use a compatible game version."},
    };
    for (const auto& failure : section_errors) {
        DOCTEST_CAPTURE(failure.message);
        std::vector<uint8_t> changed(versioned, versioned + writer.Length());
        const uint32_t header_offset = extension_offset + SAVEGAME::EXTENSION_HEADER_SIZE +
            (failure.index == 0 ? 0 : SAVEGAME::SECTION_HEADER_SIZE + sections[0].size);
        SERIAL::Writer_ section_writer(changed.data() + header_offset, SAVEGAME::SECTION_HEADER_SIZE, "test section overflow");
        SAVEGAME::Write_Section_Header(&section_writer, failure.type, failure.version, failure.flags, sections[failure.index].size);
        SERIAL::Reader_ changed_reader(changed.data(), changed.size(), "test section underflow");
        std::string error;
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &changed_reader, &unavailable_package_metadata, &unavailable_package_settings, &unavailable_package_seed, &error));
        DOCTEST_CHECK(error == failure.message);
        DOCTEST_CHECK(world.planets.size() == 1);
        DOCTEST_CHECK((world.planets.at(game::id_planet{0}).food_per_farmer == 77));
        DOCTEST_CHECK(MOX::cur_map_x == 321);
        DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);
    }

    {
        std::vector<uint8_t> changed(versioned, versioned + writer.Length());
        const size_t format_offset = static_cast<size_t>(sections[0].data - versioned) + sizeof(uint32_t);
        const uint16_t format = changed[format_offset] | static_cast<uint16_t>(changed[format_offset + 1]) << 8;
        ++changed[format_offset];
        SERIAL::Reader_ changed_reader(changed.data(), changed.size(), "test configuration underflow");
        std::string error;
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &changed_reader, &unavailable_package_metadata, &unavailable_package_settings, &unavailable_package_seed, &error));
        DOCTEST_CHECK(error == "Cannot load this save: The recorded game configuration uses an unsupported format.\nRecorded format: " + std::to_string(format + 1) + ".\nSupported format: " + std::to_string(format) + ".");
        DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);
    }

    Bind_State_(world, actual);
    Clear_State_(world, actual);
    test_planets::Resize_Dense(1, world);
    test_planets::Record(0, world).food_per_farmer = 77;
    MOX::cur_map_x = 321;
    SERIAL::Reader_ missing_extension_reader(
        versioned, extension_offset, "test save underflow");
    SAVEGAME::s_metadata missing_extension_metadata = {};
    s_settings missing_extension_settings = {};
    uint32_t missing_extension_seed = 0;
    std::string missing_extension_error;
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &missing_extension_reader,
        &missing_extension_metadata,
        &missing_extension_settings,
        &missing_extension_seed,
        &missing_extension_error));
    DOCTEST_CHECK((missing_extension_error.find("save extensions") !=
        std::string::npos));
    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 1);
    DOCTEST_CHECK((world.planets.at(game::id_planet{0}).food_per_farmer == 77));
    DOCTEST_CHECK(MOX::cur_map_x == 321);
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);

    Bind_State_(world, actual);
    Clear_State_(world, actual);
    versioned[writer.Length()] = 0xA5;
    SERIAL::Reader_ malformed_snapshot_reader(
        versioned, writer.Length() + 1, "test save underflow");
    SAVEGAME::s_metadata malformed_snapshot_metadata = {};
    s_settings malformed_snapshot_settings = {};
    uint32_t malformed_snapshot_seed = 0;
    std::string malformed_snapshot_error = "stale error";
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(
        owner, &malformed_snapshot_reader, &malformed_snapshot_metadata, &malformed_snapshot_settings, &malformed_snapshot_seed, &malformed_snapshot_error));
    DOCTEST_CHECK((malformed_snapshot_error.find("save extensions") !=
        std::string::npos));
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner).empty());
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 1);

    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SAVEGAME::loaded_config_prompt = false;
    SERIAL::Reader_ disabled_prompt_reader(
        versioned, writer.Length(), "test save underflow");
    SAVEGAME::s_metadata disabled_prompt_metadata = {};
    s_settings disabled_prompt_settings = {};
    uint32_t disabled_prompt_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(
        owner, &disabled_prompt_reader, &disabled_prompt_metadata, &disabled_prompt_settings, &disabled_prompt_seed));
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner).empty());
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 2);
    SAVEGAME::loaded_config_prompt = true;

    const uint32_t previous_version_three_size =
        previous_colony_format_size - jump_gate_redirect_state_size - extension_size;
    uint8_t* version_three = static_cast<uint8_t*>(malloc(previous_version_three_size));
    DOCTEST_REQUIRE(version_three != nullptr);
    memcpy(version_three, previous_colony_format, previous_version_three_size);
    const uint16_t version_three_number = 3;
    memcpy(version_three + version_offset, &version_three_number, sizeof(version_three_number));
    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SERIAL::Reader_ previous_version_three_reader(
        version_three, previous_version_three_size, "test save underflow");
    SAVEGAME::s_metadata previous_version_three_metadata = {};
    s_settings previous_version_three_settings = {};
    uint32_t previous_version_three_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(
        owner, &previous_version_three_reader, &previous_version_three_metadata, &previous_version_three_settings, &previous_version_three_seed));
    DOCTEST_CHECK(SAVEGAME::Consume_Loaded_Config_Message(owner).empty());
    DOCTEST_CHECK((previous_version_three_metadata.version == 3));
    DOCTEST_CHECK((previous_version_three_reader.Length() ==
        previous_version_three_size));
    DOCTEST_CHECK(rows[511].prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK((rows[511].prior_jump_gate_stardate == 0));
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 3);
    DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::required_mods.empty()));
    TEST_CONFIG_SNAPSHOT::commit_count = 2;

    const uint32_t version_three_with_snapshot_size =
        previous_version_three_size + saved_config_size;
    uint8_t* version_three_with_snapshot =
        static_cast<uint8_t*>(malloc(version_three_with_snapshot_size));
    DOCTEST_REQUIRE(version_three_with_snapshot != nullptr);
    memcpy(version_three_with_snapshot, previous_colony_format, previous_version_three_size);
    memcpy(version_three_with_snapshot + previous_version_three_size,
        sections[0].data,
        saved_config_size);
    memcpy(version_three_with_snapshot + version_offset,
        &version_three_number,
        sizeof(version_three_number));
    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SERIAL::Reader_ version_three_snapshot_reader(
        version_three_with_snapshot, version_three_with_snapshot_size, "test save underflow");
    SAVEGAME::s_metadata version_three_snapshot_metadata = {};
    s_settings version_three_snapshot_settings = {};
    uint32_t version_three_snapshot_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(
        owner, &version_three_snapshot_reader, &version_three_snapshot_metadata, &version_three_snapshot_settings, &version_three_snapshot_seed));
    DOCTEST_CHECK((version_three_snapshot_metadata.version == 3));
    DOCTEST_CHECK((version_three_snapshot_reader.Length() ==
        version_three_with_snapshot_size));
    DOCTEST_CHECK(
        SAVEGAME::Consume_Loaded_Config_Message(owner) ==
        "Loaded config: saved-balance, saved-assets");
    DOCTEST_CHECK(rows[511].prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK((rows[511].prior_jump_gate_stardate == 0));
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 3);

    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SERIAL::Reader_ version_one_reader(
        version_one, version_one_size, "test save underflow");
    SAVEGAME::s_metadata version_one_metadata = {};
    s_settings version_one_settings = {};
    uint32_t version_one_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(
        owner, &version_one_reader, &version_one_metadata, &version_one_settings, &version_one_seed));
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 4);
    DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::required_mods.empty()));
    DOCTEST_CHECK((version_one_metadata.version == 1));
    DOCTEST_CHECK((world.planets.at(game::id_planet{0}).food_per_farmer == 6));
    DOCTEST_CHECK((world.colonies.at(game::id_colony{0}).food2_per_farmer == 7));
    DOCTEST_CHECK(world.antarans.offensive_titan_built == 0);
    DOCTEST_CHECK(world.antarans.offensive_limit_exhausted_mask == 0);
    DOCTEST_CHECK((Is_Zero_(
        &world.players[0].settlers[ORIGINAL_MAX_FREIGHTED_SETTLERS],
        (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS) *
            sizeof(world.players[0].settlers[0]))));

    const uint16_t version_two_number = 2;
    memcpy(version_one + version_offset, &version_two_number, sizeof(version_two_number));
    Bind_State_(world, actual);
    Clear_State_(world, actual);
    SERIAL::Reader_ version_two_reader(
        version_one, version_one_size, "test save underflow");
    SAVEGAME::s_metadata version_two_metadata = {};
    s_settings version_two_settings = {};
    uint32_t version_two_seed = 0;
    DOCTEST_REQUIRE(SAVEGAME::Read_Game(
        owner, &version_two_reader, &version_two_metadata, &version_two_settings, &version_two_seed));
    DOCTEST_CHECK(TEST_CONFIG_SNAPSHOT::commit_count == 5);
    DOCTEST_CHECK((TEST_CONFIG_SNAPSHOT::required_mods.empty()));
    DOCTEST_CHECK((version_two_metadata.version == 2));
    DOCTEST_CHECK((world.planets.at(game::id_planet{0}).food_per_farmer == 3));
    DOCTEST_CHECK(world.antarans.offensive_titan_built == 0);
    DOCTEST_CHECK(world.antarans.offensive_limit_exhausted_mask == 0);
    DOCTEST_CHECK((Is_Zero_(
        &world.players[0].settlers[ORIGINAL_MAX_FREIGHTED_SETTLERS],
        (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS) *
            sizeof(world.players[0].settlers[0]))));
    DOCTEST_REQUIRE(config::Commit_State(&default_config));
    free(version_three_with_snapshot);
    free(version_three);
    free(version_one);
    free(previous_colony_format);
    free(version_zero);
    free(legacy);
    free(versioned);
}

DOCTEST_TEST_CASE("recoverable readers report sticky failure without advancing or exposing uninitialized bytes") {
    const uint8_t bytes[] = {1, 2, 3};
    SERIAL::Reader_ reader(bytes, sizeof(bytes), "reader underflow", true);
    reader.Read_Uint16();
    DOCTEST_CHECK_FALSE(reader.Failed());
    DOCTEST_CHECK(reader.Read_Uint32() == 0);
    DOCTEST_CHECK(reader.Failed());
    DOCTEST_CHECK(reader.Remaining() == 1);
    DOCTEST_CHECK(reader.Read_Uint8() == 0);
    uint8_t output[] = {9, 9};
    reader.Read_Bytes(output, sizeof(output));
    reader.Skip(1);
    DOCTEST_CHECK(output[0] == 0);
    DOCTEST_CHECK(output[1] == 0);
    DOCTEST_CHECK(reader.Length() == 2);
    SERIAL::Reader_ empty(nullptr, 0, "null reader", true);
    DOCTEST_CHECK(empty.Failed());
    DOCTEST_CHECK(empty.Remaining() == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "save validation rejects corrupt input and restores the prior events exactly") {
    auto state = std::make_unique<State_>();
    Bind_State_(world, *state);
    config::s_config_state defaults;
    DOCTEST_REQUIRE(config::Initialize_Defaults(&defaults));
    DOCTEST_REQUIRE(config::Commit_State(&defaults));
    auto& active_config = game::Ensure_Game_Runtime(owner).ruleset.config;
    active_config.baseline.effective.state = defaults;
    active_config.required_mods.clear();
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    const char description[37] = "boundary validation";

    const auto setup = [&]() {
        Clear_State_(world, *state);
        world.player_count = 2;
        for (uint32_t slot = 0; slot < world.leaders.size(); ++slot) {
            world.leaders[slot].id = game::id_leader{slot};
        }
        test_planets::Resize_Dense(1, world);
        test_stars::Resize(1, world);
        ship_slots::Resize(world, 1);
        test_colonies::Record(0, world).planet_id = game::id_planet{0};
        test_planets::Record(0, world).colony_id = game::id_colony{0};
        MOX::max_map_scale = MOX::cur_map_scale = 10;
        for (int j = 1; j < 5; ++j) test_stars::Record(0, world).orbit_planet_ids[j] = game::NO_PLANET;
    };
    const auto load = [&](uint32_t size) {
        SERIAL::Reader_ reader(bytes.data(), size, "save underflow", true);
        SAVEGAME::s_metadata metadata = {};
        s_settings settings = {};
        uint32_t seed = 0;
        return SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &seed);
    };
    const auto write = [&]() {
        SERIAL::Writer_ writer(bytes.data(), static_cast<uint32_t>(bytes.size()), "save overflow");
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(owner, game::current_session, MOX::settings,
            game_origin::state, &writer, description, 123));
        return writer.Length();
    };
    setup();
    const game::id_planet remote_planet{90000};
    const game::id_colony remote_colony{70000};
    test_colonies::Record(remote_colony.id, world).planet_id = remote_planet;
    test_planets::Set(remote_planet.id, {.colony_id = remote_colony, .star_id = game::id_star{0}, .orbit = 1}, world);
    test_stars::Record(0, world).orbit_planet_ids[1] = remote_planet;
    const game::id_planet open_planet{90001};
    test_planets::Set(open_planet.id, {.star_id = game::id_star{0}, .orbit = 2}, world);
    test_stars::Record(0, world).orbit_planet_ids[2] = open_planet;
    test_stars::Record(0, world).colonize_player = game::owner_slot{0};
    for (int i = 0; i < EVENT_COUNT; ++i) {
        auto& event = world.events.records[i];
        event = {game::id_player{0}, 2, 0, 0, 0, 1};
        if (SERIAL::Event_Targets_Colony(i)) event.colony_target = game::id_colony{0};
        if (SERIAL::Event_Targets_Star(i) || i == EVENT_UNSTABLE_WORMHOLE) {
            event.star_target = game::id_star{0};
        }
        if (SERIAL::Legacy_Event_Targets_Planet(i, 2, 1)) event.planet_target = game::id_planet{0};
    }
    world.events.records[EVENT_PLAGUE].colony_target = remote_colony;
    world.colony_reservations[1] = {game::id_colony{70010}, game::id_colony{70011}};
    // This case exercises legacy reservation persistence; online games use allowances.
    MOX::game_type = 0;
    world.creation_budget = {};
    const auto queues = world.colony_reservations;
    const auto valid_size = write();
    Clear_State_(world, *state);
    const auto blank_catalog = world.leaders;
    DOCTEST_REQUIRE_FALSE(load(valid_size - 1));
    DOCTEST_CHECK(world.leaders == blank_catalog);
    DOCTEST_REQUIRE(load(valid_size));
    DOCTEST_CHECK(world.colony_reservations == queues);
    for (int i = 0; i < EVENT_COUNT; ++i) {
        DOCTEST_CHECK(world.events.records[i].status == (SERIAL::Event_Targets_Ship(i) ? 3 : 2));
    }
    DOCTEST_CHECK(world.events.records[EVENT_COMET].colony_target == game::id_colony{0});
    DOCTEST_CHECK(world.events.records[EVENT_PLAGUE].colony_target == remote_colony);

    setup();
    auto& roster = world;
    ship_slots::Resize(roster, 2);
    roster.next_ship_id = 90002;
    rows.Set_Key_At_Row(0, game::id_ship{90000});
    rows.Set_Key_At_Row(1, game::id_ship{90001});
    roster.colonies.at(game::id_colony{0}).producing[0] = game::Queued_Ship_Product(game::id_ship{90000});
    auto& officer = roster.leaders[1];
    officer.type = LEADER_TYPE_SHIP;
    officer.status = 1;
    officer.employer = game::id_player{0};
    rows[0].officer_id = game::id_leader{1};
    game::Set_Leader_Ship(officer, rows[0], 0);
    auto& legacy_officer = roster.leaders[2];
    legacy_officer.type = LEADER_TYPE_SHIP;
    legacy_officer.status = 1;
    legacy_officer.employer = game::id_player{0};
    legacy_officer.location = 1;
    test_ships::Rows(roster)[1].owner = game::owner_slot{0};
    test_ships::Rows(roster)[1].status = 4; // The imported sidecar below points at this refit.
    test_ships::Rows(roster)[1].officer_id = game::id_leader{2};
    roster.next_star_id = 90000;
    const auto high_star = game::Replace_Draft_Star(roster, 0);
    DOCTEST_REQUIRE(high_star == game::id_star{90000});
    roster.planets.at(game::id_planet{0}).star_id = *high_star;
    roster.stars.at(*high_star).orbit_planet_ids[0] = game::id_planet{0};
    rows[0].position = {game::e_ship_location::at_star, *high_star};
    rows[1].position = {game::e_ship_location::at_star, *high_star};
    rows[0].prior_jump_gate_destination = *high_star;
    auto& records = world.events.records;
    records[EVENT_SUPERNOVA] = {.player = game::id_player{0}, .status = 2, .turn_count = 3, .star_target = *high_star};
    records[EVENT_FREAK_ACCIDENT] = {.player = game::id_player{0}, .status = 2, .target_id = 1, .amount = -1};
    records[EVENT_UNSTABLE_WORMHOLE] = {
        .player = game::id_player{0}, .status = 1, .target_id = 1, .amount = EVENTS::UNSTABLE_WORMHOLE_ANTARES,
    };
    MOX::moveable_box[0].id = 0;
    MOX::moveable_box[0].star_id = *high_star;
    s_MSG artemis{.msg_type = MSG_TYPE_ARTEMIS};
    artemis.u.artemis.destination = {game::e_star_destination::star, *high_star};
    world.messages[0] = s_message(artemis);
    s_MSG scrap{.msg_type = MSG_TYPE_SCRAP_SHIP};
    scrap.u.scrap_ship.destination = {game::e_star_destination::star, *high_star};
    game::Set_Ship_Notice(scrap.u.scrap_ship, 1, game::id_ship{90001});
    world.messages[1] = s_message(scrap);
    scrap.u.scrap_ship.ship_idx = 1;
    world.messages[2] = s_message(scrap);
    const auto owned_size = write();
    DOCTEST_REQUIRE((bytes[COLONY_RECORDS_OFFSET - 2] | (bytes[COLONY_RECORDS_OFFSET - 1] << 8)) == roster.colonies.size());
    const auto reservation_count_offset = COLONY_RECORDS_OFFSET + 4 + roster.colonies.size() * SERIAL::COLONY_BYTES;
    const auto reservation_count = bytes[reservation_count_offset] | (bytes[reservation_count_offset + 1] << 8);
    const auto queue_offset = reservation_count_offset + 2 + reservation_count * SERIAL::COLONY_RESERVATION_BYTES;
    SERIAL::Reader_ queue_count_reader(bytes.data() + queue_offset, sizeof(uint32_t), "test queue count underflow");
    DOCTEST_REQUIRE(queue_count_reader.Read_Uint32() == 1);
    SERIAL::Writer_ queue_key_writer(bytes.data() + queue_offset + sizeof(uint32_t) + sizeof(uint32_t) + sizeof(uint8_t),
        sizeof(uint32_t), "test keyed queue overflow");
    queue_key_writer.Write_Uint32(90001);
    const auto before = test_ships::Rows(roster)[0];
    test_ships::Rows(roster)[0].x = 42;
    DOCTEST_CHECK_FALSE(load(owned_size - 10));
    DOCTEST_CHECK((test_ships::Rows(roster)[0].x == 42));
    DOCTEST_REQUIRE(load(owned_size));
    DOCTEST_CHECK(roster.ship_slots.size() == 2);
    DOCTEST_CHECK(roster.next_ship_id == 90002);
    DOCTEST_CHECK(test_ships::Rows(roster)[0].id == game::id_ship{90000});
    DOCTEST_CHECK(game::Queued_Ship_Key(roster.colonies.at(game::id_colony{0}).producing[0]) == game::id_ship{90001});
    DOCTEST_CHECK(roster.leaders[1].ship_location == game::id_ship{90000});
    DOCTEST_CHECK(game::Leader_Assignment_Row(roster, roster.leaders[1]) == 0);
    DOCTEST_CHECK(roster.leaders[2].location == -1);
    DOCTEST_CHECK(roster.leaders[2].ship_location == game::id_ship{90001});
    DOCTEST_CHECK(records[EVENT_FREAK_ACCIDENT].ship_target == game::id_ship{90001});
    DOCTEST_CHECK(world.messages[1].View().u.scrap_ship.ship_id.get() == game::id_ship{90001});
    DOCTEST_CHECK(world.messages[2].View().u.scrap_ship.ship_idx == 1);
    DOCTEST_CHECK(game::Find_Ship_For_Notice(roster, world.messages[2].View().u.scrap_ship) == nullptr);
    DOCTEST_CHECK(test_ships::Rows(roster)[0] == before);
    DOCTEST_CHECK(MOX::moveable_box[0].star_id.get() == *high_star);
    DOCTEST_CHECK(world.messages[0].View().u.artemis.destination.star_id.get() == *high_star);
    DOCTEST_CHECK(records[EVENT_SUPERNOVA].star_target == *high_star);
    DOCTEST_CHECK(records[EVENT_UNSTABLE_WORMHOLE].amount == EVENTS::UNSTABLE_WORMHOLE_ANTARES);
    DOCTEST_CHECK(records[EVENT_UNSTABLE_WORMHOLE].star_target == game::NO_STAR);
    DOCTEST_CHECK_FALSE(roster.stars.contains(game::id_star{0}));
    DOCTEST_CHECK(game::Star_Key_At_Slot(roster, 0) == *high_star);
    DOCTEST_CHECK(roster.planets.at(game::id_planet{0}).star_id == *high_star);
    DOCTEST_CHECK(rows[0].position.star_id == *high_star);
    DOCTEST_CHECK(rows[0].prior_jump_gate_destination == *high_star);
    test_ships::Rows(roster).Replace_Row(1, s_ship_data{.id = game::id_ship{90002}});
    DOCTEST_CHECK(game::Find_Leader_Ship(roster, roster.leaders[2]) == nullptr);
    DOCTEST_CHECK(game::Find_Ship_For_Notice(roster, world.messages[1].View().u.scrap_ship) == nullptr);

    setup();
    ship_slots::Resize(roster, 2);
    roster.next_ship_id = 91000;
    s_ship_data interim_ship{};
    interim_ship.id = game::id_ship{90998};
    interim_ship.status = 4;
    interim_ship.officer_id = game::id_leader{2};
    test_ships::Rows(roster).Replace_Row(0, interim_ship);
    ship_slots::Reserve(roster, 1, game::owner_slot{3});
    roster.colonies.at(game::id_colony{0}).producing[0] = game::Queued_Ship_Product(interim_ship.id);
    const game::id_ship completed{90999};
    roster.colonies.at(game::id_colony{0}).just_produced = game::Queued_Ship_Product(completed);
    auto& interim_officer = roster.leaders[2];
    interim_officer.type = LEADER_TYPE_SHIP;
    interim_officer.status = 1;
    interim_officer.employer = game::id_player{0};
    interim_officer.location = 0;
    auto interim_size = write();
    // A live ship must have an explicit ID in v9.
    std::array<uint8_t, SERIAL::KEYED_SHIP_RECORD_BYTES> record{};
    SERIAL::Writer_ record_writer(record.data(), record.size(), "test ship record overflow");
    SERIAL::Write_Ship(record_writer, interim_ship);
    record_writer.Write_Uint32(interim_ship.id.id);
    const auto wire_ship = std::search(bytes.begin(), bytes.begin() + interim_size, record.begin(), record.end());
    DOCTEST_REQUIRE(wire_ship != bytes.begin() + interim_size);
    std::fill_n(wire_ship + SERIAL::SHIP_RECORD_BYTES, sizeof(uint32_t), 0xff);
    DOCTEST_CHECK_FALSE(load(interim_size));
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(test_ships::Rows(roster)[0].id == interim_ship.id);
    DOCTEST_CHECK(roster.ship_slots[1] == game::NO_SHIP);
    DOCTEST_CHECK(ship_slots::Owner(roster, 1) == game::owner_slot{3});
    DOCTEST_CHECK(roster.ships.size() == 1);
    DOCTEST_CHECK(roster.next_ship_id == 91000);
    DOCTEST_CHECK(game::Queued_Ship_Key(roster.colonies.at(game::id_colony{0}).producing[0]) == interim_ship.id);
    DOCTEST_CHECK(roster.leaders[2].ship_location == interim_ship.id);
    const auto completion = roster.colonies.at(game::id_colony{0}).just_produced;
    DOCTEST_CHECK(game::Queued_Ship_Key(completion) == completed);
    DOCTEST_CHECK(game::Find_Queued_Ship(roster, completion) == nullptr);

    setup();
    auto& paid = roster.colonies.at(game::id_colony{0});
    paid.owner = game::id_player{0};
    roster.players[0].bc = 1000;
    std::ranges::fill(paid.producing, COLONY_PRODUCTION_NONE);
    paid.producing[0] = COLONY_PRODUCTION_QUEUED_SHIP_BASE;
    paid.producing[1] = BUILDING_AUTOMATED_FACTORY;
    paid.producing[2] = BUILDING_RESEARCH_LAB;
    paid.production_spent = 50;
    paid.bought_outright = 50;
    paid.just_produced = COLONY_PRODUCTION_QUEUED_SHIP_BASE;
    auto& accident = world.events.records[EVENT_FREAK_ACCIDENT];
    accident = {.player = game::id_player{0}, .status = 2, .target_id = 0, .amount = -1};
    s_MSG notice{.msg_type = MSG_TYPE_SCRAP_SHIP};
    notice.u.scrap_ship.ship_idx = 0;
    world.messages[0] = s_message(notice);
    const auto repair_size = write();
    DOCTEST_CHECK_FALSE(load(repair_size - 10));
    DOCTEST_CHECK(roster.players[0].bc == 1000);
    DOCTEST_REQUIRE(load(repair_size));
    const auto& repaired = roster.colonies.at(game::id_colony{0});
    DOCTEST_CHECK(roster.players[0].bc == 1000);
    DOCTEST_CHECK(static_cast<int>(repaired.bought_outright) == 50);
    DOCTEST_CHECK(static_cast<int>(repaired.production_spent) == 50);
    DOCTEST_CHECK(repaired.producing[0] == game::colony_product{COLONY_PRODUCTION_QUEUED_SHIP_BASE});
    DOCTEST_CHECK(repaired.producing[1] == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_CHECK(repaired.producing[2] == BUILDING_RESEARCH_LAB);
    DOCTEST_CHECK(repaired.just_produced == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(accident.status == 3);
    DOCTEST_CHECK(game::Find_Ship_For_Notice(roster, world.messages[0].View().u.scrap_ship) == nullptr);

    constexpr game::id_ship reused{91001};
    test_ships::Rows(roster).Replace_Row(0, s_ship_data{.id = reused});
    roster.next_ship_id = reused.id + 1;
    // Even an old completion code passed to the current writer is no longer bound by slot.
    roster.colonies.at(game::id_colony{0}).just_produced = COLONY_PRODUCTION_QUEUED_SHIP_BASE;
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(roster.players[0].bc == 1000);
    DOCTEST_CHECK(game::Queued_Ship_Key(roster.colonies.at(game::id_colony{0}).producing[0]) == game::NO_SHIP);
    DOCTEST_CHECK(roster.colonies.at(game::id_colony{0}).just_produced == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(accident.status == 3);
    DOCTEST_CHECK(accident.ship_target == game::NO_SHIP);
    DOCTEST_CHECK(game::Find_Ship_For_Notice(roster, world.messages[0].View().u.scrap_ship) == nullptr);
    DOCTEST_CHECK(roster.ships.contains(reused));

    setup();
    constexpr game::id_ship stale{91000};
    test_ships::Rows(roster).Replace_Row(0, s_ship_data{.id = reused});
    roster.next_ship_id = reused.id + 1;
    auto& stale_order = roster.colonies.at(game::id_colony{0});
    stale_order.owner = game::id_player{0};
    std::ranges::fill(stale_order.producing, COLONY_PRODUCTION_NONE);
    stale_order.producing[0] = game::Queued_Ship_Product(stale);
    stale_order.producing[1] = BUILDING_AUTOMATED_FACTORY;
    stale_order.bought_outright = 50;
    stale_order.production_spent = 50;
    roster.players[0].bc = 1000;
    const auto old_queue = stale_order;
    const auto old_hull = roster.ships.at(reused);
    const auto stale_size = write();
    DOCTEST_CHECK_FALSE(load(stale_size - 10));
    DOCTEST_CHECK(roster.colonies.at(game::id_colony{0}) == old_queue);
    DOCTEST_CHECK(roster.players[0].bc == 1000);
    DOCTEST_CHECK(roster.ships.at(reused) == old_hull);
    DOCTEST_REQUIRE(load(stale_size));
    DOCTEST_CHECK(roster.players[0].bc == 1000);
    DOCTEST_CHECK(roster.colonies.at(game::id_colony{0}).producing[0] == game::Queued_Ship_Product(stale));
    DOCTEST_CHECK(static_cast<int>(roster.colonies.at(game::id_colony{0}).bought_outright) == 50);
    DOCTEST_CHECK(static_cast<int>(roster.colonies.at(game::id_colony{0}).production_spent) == 50);
    DOCTEST_CHECK(roster.ships.at(reused) == old_hull);
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(roster.players[0].bc == 1000);

    for (const auto [keyed, fault] : {std::pair{false, 0}, {false, 1}, {false, 2}, {true, 0}, {true, 1}, {true, 2}}) {
        DOCTEST_CAPTURE(keyed);
        DOCTEST_CAPTURE(fault);
        setup();
        test_stars::Resize(2, world);
        s_ship_data hull{};
        hull.id = reused;
        hull.status = fault == 0 ? 5 : 4;
        hull.owner = game::owner_slot{fault == 1 ? 1 : 0};
        if (fault != 0) hull.position = {game::e_ship_location::at_star, game::id_star{fault == 2 ? 1u : 0u}};
        test_ships::Rows(roster).Replace_Row(0, hull);
        roster.next_ship_id = reused.id + 1;
        auto& order = roster.colonies.at(game::id_colony{0});
        order.owner = game::id_player{0};
        roster.players[0].bc = 1000;
        std::ranges::fill(order.producing, COLONY_PRODUCTION_NONE);
        order.producing[0] = keyed ? game::Queued_Ship_Product(reused) : game::colony_product{COLONY_PRODUCTION_QUEUED_SHIP_BASE};
        order.producing[1] = BUILDING_AUTOMATED_FACTORY;
        order.just_produced = game::Queued_Ship_Product(reused);
        order.production_spent = 50;
        order.bought_outright = 50;
        DOCTEST_REQUIRE(load(write()));
        const auto& imported = roster.colonies.at(game::id_colony{0});
        DOCTEST_CHECK(imported.producing[0] == (keyed ? game::Queued_Ship_Product(reused) : game::colony_product{COLONY_PRODUCTION_QUEUED_SHIP_BASE}));
        DOCTEST_CHECK(imported.producing[1] == BUILDING_AUTOMATED_FACTORY);
        DOCTEST_CHECK(static_cast<int>(imported.bought_outright) == 50);
        DOCTEST_CHECK(static_cast<int>(imported.production_spent) == 50);
        DOCTEST_CHECK(roster.players[0].bc == 1000);
        DOCTEST_CHECK(game::Queued_Ship_Key(imported.just_produced) == reused);
        DOCTEST_CHECK(roster.ships.at(reused) == hull);
        DOCTEST_REQUIRE(load(write()));
        DOCTEST_CHECK(roster.players[0].bc == 1000);
    }

    setup();
    auto& edited = roster.colonies.at(game::id_colony{0});
    edited.just_produced = game::Queued_Ship_Product(reused);
    DOCTEST_CHECK_FALSE(production::Set_Completion_Building(edited, COLONY_PRODUCTION_QUEUED_SHIP_BASE));
    DOCTEST_CHECK(game::Queued_Ship_Key(edited.just_produced) == reused);
    DOCTEST_REQUIRE(production::Set_Completion_Building(edited, BUILDING_AUTOMATED_FACTORY));
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(roster.colonies.at(game::id_colony{0}).just_produced == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_REQUIRE(production::Set_Completion_Building(roster.colonies.at(game::id_colony{0}), COLONY_PRODUCTION_NONE));
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(roster.colonies.at(game::id_colony{0}).just_produced == COLONY_PRODUCTION_NONE);

    for (int8_t status : {1, 2, 4, 5, 6}) {
        setup();
        world.events.records[EVENT_SPACE_AMOEBA] = {game::NO_PLAYER, status, 0, static_cast<int16_t>(status == 1 ? 0 : -1), -1, -1};
        DOCTEST_REQUIRE(load(write()));
        DOCTEST_CHECK(world.events.records[EVENT_SPACE_AMOEBA].status == status);
    }
    setup();
    world.events.records[EVENT_EARTHQUAKE] = {game::id_player{100}, 3, 0, 5000, 0, 0};
    DOCTEST_REQUIRE(load(write()));
    DOCTEST_CHECK(world.events.records[EVENT_EARTHQUAKE].status == 3);

    for (const bool recorded_planet : {false, true}) {
        setup();
        world.colonies.erase(game::id_colony{0});
        test_planets::Record(0, world).colony_id = game::NO_COLONY;
        auto& report = world.events.records[EVENT_EARTHQUAKE];
        report = {.player = game::id_player{0}, .status = 5, .amount = 2, .max_amount = 1,
            .planet_target = recorded_planet ? game::id_planet{0} : game::NO_PLANET,
            .colony_target = recorded_planet ? game::NO_COLONY : game::id_colony{0}};
        DOCTEST_REQUIRE(load(write()));
        DOCTEST_CHECK(report.status == (recorded_planet ? 5 : 3));
        DOCTEST_CHECK(report.planet_target == (recorded_planet ? game::id_planet{0} : game::NO_PLANET));
        DOCTEST_CHECK(report.colony_target == game::NO_COLONY);
    }

    for (int scenario = 0; scenario < 24; ++scenario) {
        DOCTEST_CAPTURE(scenario);
        setup();
        switch (scenario) {
            case 0: world.player_count = MAX_PLAYERS + 1; break;
            case 1: world.player_count = 0; break;
            case 2: MOX::local_player = game::NO_PLAYER; break;
            case 3: MOX::local_player = game::id_player{2}; break;
            case 4: MOX::max_map_scale = 0; break;
            case 5: MOX::cur_map_scale = 0; break;
            case 6: world.report_count = MAX_REPORTS + 1; break;
            case 7: world.report_count = -1; break;
            case 8:
                world.first_message[0] = MAX_MESSAGES;
                world.message_count[0] = 1;
                break;
            case 9:
                world.first_message[0] = MAX_MESSAGES;
                world.message_capacity[0] = 1;
                break;
            case 10: test_planets::Record(0, world).star_id = game::id_star{5000}; break;
            case 11: test_planets::Record(0, world).orbit = -1; break;
            case 12: test_stars::Record(0, world).orbit_planet_ids[0] = game::id_planet{5000}; break;
            case 13: world.events.records[EVENT_DERELICT] = {game::id_player{0}, 2, 0, TECH_APP_COUNT, 0, 1}; break;
            case 14: world.events.records[EVENT_COMET] = {game::id_player{0}, 6, 3, 0, 50, 0}; break;
            case 15: world.events.records[EVENT_PLAGUE] = {game::id_player{100}, 2, 0, 0, 0, 1}; break;
            case 16: world.events.records[EVENT_EMPIRES_RANKING] = {game::NO_PLAYER, 6, 0, -1, 20, -1}; break;
            case 17: world.events.records[EVENT_SUPERNOVA].status = 9; break;
            case 18:
                test_stars::Resize(2, world);
                test_stars::Record(1, world);
                world.events.records[EVENT_SPACE_AMOEBA] = {game::NO_PLAYER, 4, 0, -1, -1, -1, game::id_planet{1}, game::id_colony{0}};
                break;
            case 19: test_planets::Record(0, world).colony_id = game::id_colony{70000}; break;
            case 20: test_colonies::Record(0, world).planet_id = game::id_planet{70000}; break;
            case 21: test_planets::Record(0, world).colony_id = game::NO_COLONY; break;
            case 22: test_planets::Record(1, world).colony_id = game::id_colony{0}; break;
            case 23:
                rows[0].status = 1;
                rows[0].position = {game::e_ship_location::in_flight, game::id_star{90000}};
                break;
        }
        const auto size = write();
        setup();
        world.events.records[EVENT_COMET] = {game::id_player{100}, 9, 4, 5000, -129, 0};
        world.events.last_event_stardate = 35200;
        world.events.delay_count = 37;
        const auto prior_events = world.events;
        auto& antaran = world.antarans;
        antaran.attack_pressure = 123;
        antaran.offensive_ships[1] = 7;
        antaran.offensive_deployed[1] = 3;
        antaran.attack_notified_mask = game::player_bitmap::From_Byte(0x24);
        antaran.offensive_titan_built = 0;
        antaran.offensive_limit_exhausted_mask = 0x10;
        const auto prior_antarans = antaran;
        MOX::cur_map_x = 42;
        world.colony_reservations = queues;
        world.player_count = 3;
        world.players[2].bc = 42;
        world.players[MAX_PLAYERS - 1].bc = 77;
        DOCTEST_CHECK_FALSE(load(size));
        DOCTEST_CHECK(world.events == prior_events);
        DOCTEST_CHECK(world.antarans == prior_antarans);
        DOCTEST_CHECK(MOX::cur_map_x == 42);
        DOCTEST_CHECK(world.colony_reservations == queues);
        DOCTEST_CHECK(world.player_count == 3);
        DOCTEST_CHECK(world.players[2].id == game::id_player{2});
        DOCTEST_CHECK(world.players[2].bc == 42);
        DOCTEST_CHECK(world.players[MAX_PLAYERS - 1].bc == 77);
    }

    setup();
    const uint32_t size = write();
    const uint32_t lengths[] = {0, 1, 4, 46, 100, size / 2, size - 10};
    for (uint32_t length : lengths) {
        DOCTEST_CAPTURE(length);
        DOCTEST_CHECK_FALSE(load(length));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_save_fixture, "save reader rejects invalid and unsupported headers") {
    uint8_t buffer[64] = {};
    uint8_t description[37] = {};
    s_settings settings = {};
    uint32_t random_seed = 0;
    SAVEGAME::s_metadata metadata = {};

    {
        SERIAL::Writer_ writer(buffer, sizeof(buffer), "test overflow");
        writer.Write_Uint32(0xDEADBEEF);
        SERIAL::Reader_ reader(buffer, writer.Length(), "test underflow");
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &random_seed));
    }

    {
        SERIAL::Writer_ writer(buffer, sizeof(buffer), "test overflow");
        writer.Write_Uint32(SAVEGAME::VERSIONED_HEADER);
        writer.Write_Bytes(description, sizeof(description));
        writer.Write_Int32(0);
        writer.Write_Int8(0);
        writer.Write_Uint16(SAVEGAME::CURRENT_VERSION + 1);
        SERIAL::Reader_ reader(buffer, writer.Length(), "test underflow");
        std::string error;
        DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(owner, &reader, &metadata, &settings, &random_seed, &error));
        DOCTEST_CHECK(error ==
            "Cannot load this save: its save format is newer than this game supports.\nSave format: " +
                std::to_string(SAVEGAME::CURRENT_VERSION + 1) + ".\nHighest supported format: " +
                std::to_string(SAVEGAME::CURRENT_VERSION) + ". Use a compatible newer game version.");
    }
}
