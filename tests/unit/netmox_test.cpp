#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "game/legacy_ship_location_codec.h"
#include "game/star_serialization.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "game/colony_serialization.h"
#include "game/colony_roster_serialization.h"
#include "game/ship_serialization.h"
#include "game/combat_ship_sync.h"
#include "game/notice_serialization.h"
#include "game/battle_results_serialization.h"
#include "game/star_surrender_serialization.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/game_state.h"

#include "doctest/doctest.h"
#include "game/game_origin.h"
#include "game/game_runtime.h"
#include "game/build_queue.h"
#include "game/netproto.h"
#include "game/session_packet_serialization.h"
#include "game/turn_network_serialization.h"
#include "game/creation_serialization.h"
#include "game/history_serialization.h"
#include "game/antaran_serialization.h"
#include "game/council_queries.h"
#include "game/council_serialization.h"
#include "game/event_serialization.h"
#include "game/nebula_serialization.h"
#include "game/ship_ids.h"
#include "game/leader_serialization.h"
#include "game/planet_serialization.h"
#include "game/player_network_serialization.h"
#include "lua/lua_network.h"

#include <array>
#include <cstring>
#include <vector>

namespace netcode {
    extern void (*g_net_update_hook)();
    extern void (*g_net_send_hook)(game::s_game&, int32_t, int16_t, void*, uint32_t);
}

namespace TEST_LUA_NETWORK {
    void Set_Network_Lua_Enabled_(bool enabled);
    void Set_Queued_Load_State_(bool queued);
    void Set_Capture_Regular_State_(bool capture);
    extern bool queued_load_state;
    int Prepared_Payload_Count_();
    extern int32_t world_date_at_prepare;
    extern int32_t candidate_date_at_prepare;
    extern int32_t world_date_at_refresh;
    extern uint32_t native_ship_count_at_prepare;
    extern int32_t world_date_at_commit;
}

namespace TEST_NETMOX_UI {
    extern int ship_icon_refresh_count;
    extern int32_t last_refresh_sync_state;
    extern int mox_update_count;
}

namespace {
    int g_net_update_hook_invocations = 0;
    std::vector<uint8_t> g_game_orders_payload;
    std::vector<uint8_t> g_pick_position_payload;

    std::vector<uint8_t> Ship_Orders_(int player_idx,
                                     std::initializer_list<int16_t> colony_ids,
                                     std::initializer_list<int16_t> ship_ids) {
        std::vector<uint8_t> bytes(65536);
        NETPROTO::Packet_Writer_ writer(bytes.data(), bytes.size(), "test orders overflow");
        writer.Write_Int32(game::current_state.stardate);
        writer.Write_Uint8(player_idx);
        const auto& state = game::current_state;
        NETPROTO::Write_Player(writer, state.players[player_idx], state);
        writer.Write_Uint16(static_cast<uint16_t>(state.stars.size()));
        for (const auto& [key, star] : state.stars) {
            writer.Write_Uint32(key.id);
            const uint8_t legacy_order[24]{};
            writer.Write_Bytes(legacy_order, sizeof(legacy_order));
        }
        writer.Write_Uint32(state.next_colony_id);
        for (int16_t colony_idx : colony_ids) {
            SERIAL::Write_Colony_Packet(writer, state, state.colonies.at(game::id_colony{static_cast<uint32_t>(colony_idx)}));
        }
        writer.Write_Uint32(game::NO_COLONY.id);
        writer.Write_Int16(static_cast<int16_t>(state.ship_slots.size()));
        for (int16_t ship_idx : ship_ids) {
            writer.Write_Int16(ship_idx);
            SERIAL::Write_Ship_Packet(writer, ship_slots::At(state, ship_idx));
        }
        writer.Write_Int16(-1);
        writer.Write_Int16(-1);
        bytes.resize(writer.Length());
        return bytes;
    }

    void Prepare_Ship_Orders_State_() {
        auto& state = game::current_state;
        state = {};
        MOX::local_player = game::id_player{0};
        state.player_count = 3;
        test_stars::Resize(1);
        test_planets::Resize_Dense(2);
        ship_slots::Resize(state, 2);
        game::current_state.stardate = 35073;
        MOX::game_type = 3;
        NETMOX::net = {};
        SETTLER::max_pop_freighted = MAX_FREIGHTED_SETTLERS;
        strcpy(state.players[1].name, "Tom");
        strcpy(state.players[2].name, "Moz");
        strcpy(test_stars::Record(0).name, "Jacob");
        test_planets::Record(0).orbit = 3;
        test_planets::Record(1).orbit = 1;
        test_stars::Record(0).orbit_planet_ids[3] = game::id_planet{0};
        test_stars::Record(0).orbit_planet_ids[1] = game::id_planet{1};
        for (uint32_t i = 0; i < MAX_LEADERS; ++i) {
            state.leaders[i].id = game::id_leader{i};
            state.leaders[i].employer = game::NO_PLAYER;
            state.leaders[i].status = -1;
        }
        for (int i = 0; i < 2; ++i) {
            const auto id = static_cast<uint32_t>(i);
            auto& colony = test_colonies::Record(i);
            colony.owner = game::id_player{id + 1};
            colony.planet_id = game::id_planet{id};
            test_planets::Record(i).star_id = game::id_star{0};
            test_planets::Record(i).colony_id = colony.id;
            s_ship_data ship{};
            ship.id = game::id_ship{id};
            ship.owner = game::owner_slot{i + 1};
            ship.status = 6;
            ship.position.Set({game::e_ship_location::at_star, game::id_star{0}});
            ship_slots::Put(state, i, ship);
            std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
            colony.producing[0] = game::Queued_Ship_Product(ship.id);
        }
        state.next_ship_id = 1000;
        state.creation_budget.enabled = true;
        state.creation_budget.peer = game::id_player{0};
        state.creation_budget.ship_id_floor = 1000;
        state.creation_budget.colony_id_floor = state.next_colony_id;
        state.creation_budget.ships[1] = state.creation_budget.ships[2] = 4;
    }

    void Snapshot_Encode_Mutation_Hook_() {
        ++g_net_update_hook_invocations;
        game::current_state.players[1].bc += 999;
        netcode::g_net_update_hook = nullptr;
    }

    void Capture_Game_Orders_(game::s_game&, int32_t, int16_t packet_id, void* packet, uint32_t packet_len) {
        if (packet_id == NET_PACKET_GAME_ORDERS_PAYLOAD) {
            uint8_t* bytes = static_cast<uint8_t*>(packet);
            g_game_orders_payload.assign(bytes, bytes + packet_len);
        }
    }

    void Capture_Pick_Position_(game::s_game&, int32_t, int16_t packet_id, void* packet, uint32_t packet_len) {
        if (packet_id == NET_PACKET_PICK_YOUR_POSITION) {
            uint8_t* bytes = (uint8_t*)packet;
            g_pick_position_payload.assign(bytes, bytes + packet_len);
        }
    }

    constexpr uint32_t Broadcast_Game_Data_Snapshot_Max_Bytes_() {
        return
            sizeof(NETMOX::net.host_election_id) +
            sizeof(int32_t) +
            sizeof(MOX::settings.random_events) +
            sizeof(MOX::settings.game_difficulty) +
            sizeof(MOX::settings.number_of_players) +
            sizeof(MOX::settings.galaxy_size) +
            sizeof(MOX::settings.galaxy_age) +
            sizeof(MOX::settings.strategic_combat_flag) +
            sizeof(MOX::settings.starting_civilization_level) +
            sizeof(MOX::settings.xenons_exist) +
            sizeof(uint32_t) +
            sizeof(uint16_t) +
            MAX_PLAYERS * NETPROTO::PLAYER_BYTES +
            sizeof(uint16_t) +
            sizeof(uint32_t) + MAX_STARS * SERIAL::KEYED_STAR_BYTES + SERIAL::STAR_BYTES +
            sizeof(uint16_t) +
            sizeof(uint32_t) + MAX_PLANETS * SERIAL::PLANET_BYTES +
            sizeof(uint16_t) +
            sizeof(uint32_t) + MAX_COLONIES * SERIAL::COLONY_PACKET_BYTES + sizeof(uint16_t) +
            MAX_COLONIES * SERIAL::COLONY_RESERVATION_BYTES +
            sizeof(int16_t) + sizeof(uint32_t) + sizeof(uint16_t) +
            MAX_SHIPS * (sizeof(uint16_t) + SERIAL::SHIP_PACKET_BYTES) +
            SERIAL::LEADER_STATE_BYTES +
            sizeof(uint16_t) +
            MAX_REPORTS * SERIAL::REPORT_BYTES +
            EVENT_COUNT * SERIAL::EVENT_BYTES +
            MAX_PLAYERS * 3 + // First message, capacity and count bytes.
            MAX_MESSAGES * SERIAL::MESSAGE_BYTES +
            SERIAL::COUNCIL_BYTES +
            SERIAL::ANTARAN_SNAPSHOT_BYTES +
            sizeof(uint8_t) +
            MAX_NEBULAS * SERIAL::NEBULA_BYTES +
            sizeof(uint32_t) +
            sizeof(int16_t) +
            SERIAL::HISTORY_METADATA_BYTES + sizeof(uint32_t) + game_origin::SERIALIZED_SIZE + SERIAL::CREATION_ALLOWANCES_BYTES;
    }

    size_t Snapshot_Ships_Offset_(const std::vector<uint8_t>& bytes) {
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "snapshot layout underflow", true);
        reader.Skip(sizeof(int16_t) + sizeof(uint32_t) + 8 + sizeof(uint32_t));
        const auto players = reader.Read_Uint16();
        reader.Skip(players * NETPROTO::PLAYER_BYTES);
        const auto stars = reader.Read_Uint16();
        reader.Skip(sizeof(uint32_t) + stars * SERIAL::KEYED_STAR_BYTES + SERIAL::STAR_BYTES);
        const auto planets = reader.Read_Uint16();
        reader.Skip(sizeof(uint32_t) + planets * SERIAL::PLANET_BYTES);
        const auto colonies = reader.Read_Uint16();
        const auto state = std::make_unique<game::s_game_state>();
        DOCTEST_REQUIRE(SERIAL::Read_Keyed_Colony_Block(*state, reader, colonies, nullptr, SERIAL::e_colony_block_layout::packet));
        DOCTEST_REQUIRE_FALSE(reader.Failed());
        return reader.Length();
    }

    struct Scoped_Netmox_Roundtrip_State_ {
        game_origin::s_origin saved_origin = game_origin::state;
        s_network saved_net = NETMOX::net;
        s_settings saved_settings = MOX::settings;
        const game::s_session_state saved_session = game::current_session;
        int16_t saved_num_players = game::current_state.player_count;
        int16_t saved_num_stars = std::ssize(game::current_state.stars);
        int16_t saved_num_ships = static_cast<int16_t>(game::current_state.ship_slots.size());
        uint16_t saved_max_pop_freighted = SETTLER::max_pop_freighted;
        uint32_t saved_random_seed = game::current_state.random_seed;
        std::unique_ptr<game::s_game_state> saved_state = std::make_unique<game::s_game_state>(std::move(game::current_state));
        s_animation_header* saved_screen_seg = MOX::screen_seg;
        decltype(netcode::g_net_send_hook) saved_net_send_hook = netcode::g_net_send_hook;
        std::vector<uint8_t> saved_baseline = std::exchange(NETMOX::network_session.snapshot_baseline, {});

        std::vector<s_star_data> stars = std::vector<s_star_data>(MAX_STARS + 1);
        std::vector<s_colony> colonies = std::vector<s_colony>(MAX_COLONIES);

        Scoped_Netmox_Roundtrip_State_() {
            game::current_state = std::move(*std::make_unique<game::s_game_state>());
        }

        ~Scoped_Netmox_Roundtrip_State_() {
            game_origin::state = saved_origin;
            TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
            TEST_LUA_NETWORK::Set_Queued_Load_State_(false);
            TEST_LUA_NETWORK::Set_Capture_Regular_State_(false);
            if (MOX::screen_seg != saved_screen_seg) {
                std::free((s_alloc_header*)MOX::screen_seg - 1);
            }

            game::current_state = std::move(*saved_state);

            NETMOX::net = saved_net;
            MOX::settings = saved_settings;
            game::current_session = saved_session;
            game::current_state.player_count = saved_num_players;
            test_stars::Resize(saved_num_stars);
            ship_slots::Resize(game::current_state, saved_num_ships);
            SETTLER::max_pop_freighted = saved_max_pop_freighted;
            MOX::screen_seg = saved_screen_seg;
            netcode::g_net_send_hook = saved_net_send_hook;
            game::current_state.random_seed = saved_random_seed;

            NETMOX::network_session.snapshot_baseline = std::move(saved_baseline);
        }
    };

    void Fill_Netmox_Roundtrip_State_() {
        MOX::local_player = game::id_player{1};
        constexpr int fixture_colony_count = 5;
        ship_slots::Resize(game::current_state, 7);
        NETMOX::net.host_election_id = 77;

        test_stars::Reset();
        test_planets::Reset();
        test_colonies::Reset();
        game::current_state = std::move(*std::make_unique<game::s_game_state>());
        game::current_state.stardate = 35123;
        game::current_state.random_seed = 0x13572468u;
        game::current_state.rules = {.random_events = 1, .xenons_exist = 1, .game_difficulty = 3,
            .strategic_combat_flag = 1, .galaxy_size = 2, .galaxy_age = 1,
            .starting_civilization_level = 4, .number_of_players = 3, .start_of_game_seed = 0xabcdef01u};
        game::current_state.council = {game::e_council_phase::convened, 42};
        game::current_state.player_count = 3;
        ship_slots::Resize(game::current_state, 7);
        test_ships::Rows(game::current_state).resize(static_cast<int16_t>(game::current_state.ship_slots.size()));
        game::current_state.spare_ship_owners[7] = game::owner_slot{MAX_PLAYERS};
        game::current_state.spare_ship_owners[MAX_SHIPS - 1] = game::owner_slot{1};
        test_stars::Resize(4);
        test_planets::Resize_Dense(6);
        game::current_state.geometry.nebula_count = 2;
        game::current_state.report_count = 3;
        game::current_state.events.last_event_stardate = 123456u;
        game::current_state.events.delay_count = 9;
        game::current_state.history_metadata = {};

        for (int i = 0; i < game::current_state.player_count; ++i) {
            game::current_state.players[i].network_player_id = (int16_t)(100 + i);
            game::current_state.players[i].objectives = (i == 2) ? PLAYER_OBJECTIVE_MILITARIST : PLAYER_OBJECTIVE_HUMAN;
            game::current_state.players[i].race = (uint8_t)(i + 3);
            game::current_state.players[i].color = (uint8_t)(i + 1);
            game::current_state.players[i].home_planet_id = game::id_planet{static_cast<uint32_t>(i)};
            game::current_state.players[i].ship_range = (int16_t)(30 + i);
            game::current_state.players[i].bc = 1000 + i * 77;
            game::current_state.players[i].tech_applications[0] = (uint8_t)(11 + i);
            game::current_state.players[i].tech_applications[17] = (uint8_t)(22 + i);
            game::current_state.players[i].name[0] = (char)('A' + i);
            game::current_state.players[i].race_name[0] = (char)('K' + i);
        }

        for (int i = 0; i <= std::ssize(game::current_state.stars); ++i) {
            auto& star = i == std::ssize(game::current_state.stars) ? game::current_state.antares_destination : test_stars::Record(i);
            star.x = (int16_t)(10 + i * 3);
            star.y = (int16_t)(20 + i * 5);
            star.owner = factions::From_Legacy((int8_t)(i % game::current_state.player_count));
            star.surrender_to[0] = SERIAL::Decode_Star_Surrender(static_cast<int8_t>(i + 1));
            star.surrender_to[1] = SERIAL::Decode_Star_Surrender(static_cast<int8_t>(i + 2));
            star.officer_id[0] = leader_slots::Decode(30 + i);
        }

        for (int i = 0; i < static_cast<int16_t>(game::current_state.planets.size()); ++i) {
            test_planets::Record(i).star_id = game::id_star{static_cast<uint32_t>((int8_t)(i % std::ssize(game::current_state.stars)))};
            test_planets::Record(i).orbit = (int8_t)(i % 5);
            test_planets::Record(i).colony_id = i < fixture_colony_count ? game::id_colony{static_cast<uint32_t>(i)} : game::NO_COLONY;
            test_planets::Record(i).planet_type = (int8_t)(i + 1);
            test_planets::Record(i).climate = (char)(i + 2);
        }

        for (int i = 0; i < fixture_colony_count; ++i) {
            test_colonies::Record(i).owner = legacy_world::Decode_Player_Slot((int8_t)(i % game::current_state.player_count));
            test_colonies::Record(i).planet_id = SERIAL::Decode_Legacy_Planet_Reference((int16_t)i);
            test_colonies::Record(i).morale = (int8_t)(50 + i);
            test_colonies::Record(i).pollution = (int16_t)(i * 2);
            test_colonies::Record(i).pop_growth[0] = (int16_t)(100 + i);
        }

        game::current_state.next_ship_id = 91000;
        for (int i = 0; i < static_cast<int16_t>(game::current_state.ship_slots.size()); ++i) {
            test_ships::Rows(game::current_state).Set_Key_At_Row(i, game::Allocate_Ship_Id(game::current_state));
            test_ships::Rows(game::current_state)[i].owner = factions::From_Legacy((int8_t)(i % game::current_state.player_count));
            test_ships::Rows(game::current_state)[i].position.Set(legacy_world::Location_From_Slot(game::e_ship_location::at_star, (int16_t)(i % std::ssize(game::current_state.stars)), std::ssize(game::current_state.stars)));
            test_ships::Rows(game::current_state)[i].status = 0;
            test_ships::Rows(game::current_state)[i].turns_left = (int8_t)(i + 1);
            test_ships::Rows(game::current_state)[i].d.ship_type = (int8_t)(i % 3);
        }

        for (int i = 0; i < MAX_LEADERS; ++i) {
            auto& leader = game::current_state.leaders.at(i);
            leader.id = game::id_leader{static_cast<uint32_t>(i)};
            leader.employer = legacy_world::Decode_Player_Slot((i % game::current_state.player_count));
            leader.location = (int8_t)(i % std::ssize(game::current_state.stars));
            leader.eta = (int8_t)(i + 3);
        }

        for (int i = 0; i < game::current_state.report_count; ++i) {
            auto& report = game::current_state.reports[i];
            const auto recipient = game::id_player{static_cast<uint32_t>(i)};
            if (i == 2) {
                report = Make_Report(recipient, s_report_artifacts{game::id_planet{1}, static_cast<int16_t>(100 + i)});
            } else {
                s_unrecognized_report opaque{static_cast<uint8_t>(i + 1), static_cast<uint8_t>(7 + i)};
                opaque.wire_payload[2] = static_cast<uint8_t>(100 + i);
                report = Make_Report(recipient, opaque);
            }
        }

        for (int i = 0; i < EVENT_COUNT; ++i) {
            auto& event = game::current_state.events.records[i];
            event.player = legacy_world::Decode_Player_Slot((int8_t)(i % game::current_state.player_count));
            event.status = (int8_t)(i % 7);
            event.turn_count = (int8_t)(i * 3);
            event.target_id = (int16_t)(1000 + i);
            event.amount = (int16_t)(2000 + i);
            event.max_amount = (int16_t)(3000 + i);
            if (SERIAL::Event_Targets_Ship(i)) {
                event.target_id = 1;
                event.ship_target = game::current_state.ship_slots[1];
            }
        }

        for (int i = 0; i < game::current_state.player_count; ++i) {
            game::current_state.first_message[i] = (uint8_t)(i * 2);
            game::current_state.message_capacity[i] = (uint8_t)(10 + i);
            game::current_state.message_count[i] = (uint8_t)(3 + i);
        }

        for (int i = 0; i < 100; ++i) {
            s_MSG draft{.msg_type = MSG_TYPE_FINANCIAL, .priority = static_cast<uint8_t>(i % 5)};
            draft.u.financial = {static_cast<int16_t>(500 + i), static_cast<int16_t>(700 + i)};
            game::current_state.messages[i] = s_message(draft);
        }

        for (int i = 0; i < game::current_state.geometry.nebula_count; ++i) {
            game::current_state.geometry.nebulas[i] = {int16_t(5 + i), int16_t(7 + i), int8_t(9 + i)};
        }

        game::current_state.history_metadata = {600, 61, 602, 603, 604, 605};

        auto& antaran = game::current_state.antarans;
        antaran.attack_notified_mask = game::player_bitmap::From_Byte(3);
        antaran.attack_pressure = 4;
        antaran.resource_offensive = 5;
        antaran.resource_defensive = 6;
        antaran.defensive_ships[0] = 7;
        antaran.offensive_ships[1] = 8;
        antaran.offensive_deployed[1] = 2;
        antaran.invasion_check_suppressed = 0xa7;
        antaran.invasion_stardate = 777;
        antaran.offensive_titan_built = 1;
        antaran.offensive_limit_exhausted_mask = 0x05;
    }
}

DOCTEST_TEST_SUITE("netmox packet limits") {

DOCTEST_TEST_CASE("combat destination keeps its key when star positions change") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto first = game::Create_Star(state);
    state.next_star_id = 90000;
    const auto second = game::Create_Star(state);
    DOCTEST_REQUIRE((first && second));
    const auto battle = game::Destination_At_Row(state, 1);
    const auto antares = game::Destination_At_Row(state, game::ANTARES_POSITION);
    DOCTEST_CHECK(battle.star_id.get() == *second);
    DOCTEST_REQUIRE(state.stars.erase(*first) == 1);
    game::Rebuild_Star_Order(state);
    DOCTEST_CHECK(game::Destination_Row(state, battle) == 0);
    DOCTEST_CHECK(game::Destination_Row(state, antares) == game::ANTARES_POSITION);
}

DOCTEST_TEST_CASE("host target selection refreshes ship icons before entering combat selection") {
    Scoped_Netmox_Roundtrip_State_ state;
    auto& targets = NETMOX::network_session.combat_targets;
    test::s_saved_value saved_targets{targets};
    targets.emplace();
    NETMOX::net = {};
    NETMOX::net.local_net_id = 17;
    NETMOX::net.net_host_id = 17;
    NETMOX::net.sync_state = NET_SYNC_STATE_READY;
    MOX::local_player = game::id_player{0};
    std::array<uint8_t, NETMOX::COMBAT_DESTINATION_BYTES + NETMOX::TARGET_LIST_BYTES> packet = {};
    auto& roster = game::current_state;
    game::Reset_Stars(roster);
    roster.next_star_id = 90000;
    const auto star = game::Create_Star(roster);
    DOCTEST_REQUIRE(star == game::id_star{90000});
    const game::id_colony wide_target{80000};
    test_colonies::Record(wide_target.id);
    SERIAL::Writer_ writer(packet.data(), packet.size(), "combat target list overflow");
    writer.Write_Uint8(static_cast<uint8_t>(game::e_ship_target::star));
    writer.Write_Uint32(star->id);
    writer.Write_Uint32(wide_target.id);
    for (int i = 1; i < 5; ++i) writer.Write_Uint32(game::NO_COLONY.id);
    writer.Write_Int16(1);
    for (int i = 0; i < 15; ++i) writer.Write_Int16(0);
    writer.Write_Int16(0);
    const int previous_refreshes = TEST_NETMOX_UI::ship_icon_refresh_count;

    NETMOX::Decode_Pick_Target_Info(game::current_game, packet.data(), static_cast<uint32_t>(packet.size()));

    DOCTEST_CHECK(TEST_NETMOX_UI::ship_icon_refresh_count == previous_refreshes + 1);
    DOCTEST_CHECK(TEST_NETMOX_UI::last_refresh_sync_state == NET_SYNC_STATE_READY);
    DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_PICKING_COMBAT_TARGET);
    DOCTEST_CHECK(NETMOX::net.combat_destination.star_id.get() == *star);
    DOCTEST_CHECK(game::Destination_Row(game::current_state, NETMOX::net.combat_destination) == 0);
    DOCTEST_CHECK((NETMOX::net.player_net_info[0].player_state == NET_PLAYER_STATE_PICK_TARGET_INFO));
    DOCTEST_CHECK(targets->num_colony_targets == 1);
    DOCTEST_CHECK((targets->colony_targets[0].get() == wide_target));
    roster.colonies.erase(wide_target);
    targets->num_colony_targets = 0;
    NETMOX::net.sync_state = NET_SYNC_STATE_READY;
    NETMOX::Decode_Pick_Target_Info(game::current_game, packet.data(), static_cast<uint32_t>(packet.size()));
    DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_READY);
    DOCTEST_CHECK(targets->num_colony_targets == 0);
}

DOCTEST_TEST_CASE("large combat payload allocations stay within the shared limit") {
    constexpr uint32_t max_network_payload_bytes = NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES;
    constexpr uint32_t game_orders_payload_bytes =
        sizeof(uint32_t) +
        sizeof(uint8_t) +
        NETPROTO::PLAYER_BYTES +
        sizeof(uint16_t) + MAX_STARS * (sizeof(uint32_t) + NETPROTO::STAR_ORDER_BYTES) +
        sizeof(uint32_t) +
        MAX_COLONIES * SERIAL::COLONY_PACKET_BYTES +
        sizeof(uint32_t) +
        sizeof(int16_t) +
        MAX_SHIPS * (sizeof(int16_t) + SERIAL::SHIP_PACKET_BYTES) +
        sizeof(int16_t) +
        MAX_LEADERS * SERIAL::LEADER_UPDATE_BYTES +
        sizeof(int16_t);

    constexpr uint32_t battle_results_remote_payload_bytes =
        sizeof(int16_t) * 3 + sizeof(uint32_t) +
        NETMOX::COMBAT_DESTINATION_BYTES +
        COMBFIND::STAR_PRESENCE_WIRE_BYTES +
        sizeof(int16_t) * 2 +
        2 * (sizeof(game::current_state.players[0].tech_applications) + sizeof(uint8_t)) +
        MAX_LEADERS * SERIAL::LEADER_UPDATE_BYTES +
        sizeof(int16_t) +
        (sizeof(uint32_t) * 2 + sizeof(uint8_t) * 2 + SERIAL::COLONY_PACKET_FIELDS_BYTES) +
        sizeof(int16_t) +
        MAX_SHIPS * (sizeof(int16_t) + SERIAL::SHIP_PACKET_BYTES) +
        sizeof(int16_t);

    constexpr uint32_t you_are_target_remote_payload_bytes =
        combat_ship_sync::HOST_ALLOCATION_MAX_BYTES +
        sizeof(NETMOX::s_packet_0x12) +
        COMBFIND::STAR_PRESENCE_WIRE_BYTES +
        2 * (sizeof(game::current_state.players[0].tech_fields) + sizeof(game::current_state.players[0].tech_applications)) +
        MAX_LEADERS * SERIAL::LEADER_UPDATE_BYTES +
        sizeof(int16_t) +
        2 * sizeof(uint8_t) +
        (sizeof(uint32_t) * 2 + sizeof(uint8_t) * 2 + SERIAL::COLONY_PACKET_FIELDS_BYTES) +
        sizeof(int16_t) +
        MAX_SHIPS * (sizeof(int16_t) + SERIAL::SHIP_PACKET_BYTES) +
        sizeof(int16_t);

    constexpr uint32_t pick_target_remote_payload_bytes =
        combat_ship_sync::HOST_ALLOCATION_MAX_BYTES +
        NETMOX::COMBAT_DESTINATION_BYTES +
        NETMOX::TARGET_LIST_BYTES +
        COMBFIND::STAR_PRESENCE_WIRE_BYTES +
        MAX_PLAYERS * (sizeof(game::current_state.players[0].tech_fields) + sizeof(game::current_state.players[0].tech_applications)) +
        MAX_LEADERS * SERIAL::LEADER_UPDATE_BYTES +
        sizeof(int16_t) +
        MAX_PLAYERS * sizeof(uint8_t) +
        sizeof(uint32_t) +
        5 * (sizeof(uint32_t) + sizeof(uint8_t) * 2 + SERIAL::COLONY_PACKET_FIELDS_BYTES) +
        sizeof(int16_t) +
        MAX_SHIPS * (sizeof(int16_t) + SERIAL::SHIP_PACKET_BYTES) +
        sizeof(int16_t);

    DOCTEST_CHECK(game_orders_payload_bytes <= max_network_payload_bytes);
    DOCTEST_CHECK(battle_results_remote_payload_bytes <= max_network_payload_bytes);
    DOCTEST_CHECK(you_are_target_remote_payload_bytes <= max_network_payload_bytes);
    DOCTEST_CHECK(pick_target_remote_payload_bytes <= max_network_payload_bytes);
}

DOCTEST_TEST_CASE("broadcast differential layout still matches legacy fixed-size arrays") {
    DOCTEST_CHECK(SERIAL::REPORT_BYTES == 22);
    DOCTEST_CHECK(EVENT_COUNT * SERIAL::EVENT_BYTES == 36 * 21);
    DOCTEST_CHECK(SERIAL::MESSAGE_BYTES == 21);
    DOCTEST_CHECK(sizeof(game::s_game_state::first_message) == MAX_PLAYERS);
    DOCTEST_CHECK(sizeof(game::s_game_state::message_capacity) == MAX_PLAYERS);
    DOCTEST_CHECK(sizeof(game::s_game_state::message_count) == MAX_PLAYERS);
    DOCTEST_CHECK(SERIAL::HISTORY_METADATA_BYTES == 12);
}

DOCTEST_TEST_CASE("broadcast snapshot maximum fits the shared network payload limit") {
    constexpr uint32_t broadcast_snapshot_payload_bytes = Broadcast_Game_Data_Snapshot_Max_Bytes_();

    DOCTEST_CHECK(broadcast_snapshot_payload_bytes <= NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
}

DOCTEST_TEST_CASE("differential decode requires full shared payload workspace on the receive side") {
    constexpr uint32_t worst_case_received_diff_bytes = Broadcast_Game_Data_Snapshot_Max_Bytes_() + 1;
    constexpr uint32_t required_decode_workspace_bytes = NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES;

    DOCTEST_CHECK(required_decode_workspace_bytes >= worst_case_received_diff_bytes);
    DOCTEST_CHECK(Broadcast_Game_Data_Snapshot_Max_Bytes_() +
                  worst_case_received_diff_bytes <= required_decode_workspace_bytes);
}

DOCTEST_TEST_CASE("network packet structs stay byte packed and size stable") {
    DOCTEST_CHECK(alignof(s_net_pack_combat_target_chosen) == 1);
    DOCTEST_CHECK(sizeof(s_net_pack_combat_target_chosen) == 8);
    DOCTEST_CHECK(offsetof(s_net_pack_combat_target_chosen, combat_defender_id) == 0);
    DOCTEST_CHECK(offsetof(s_net_pack_combat_target_chosen, combat_planet_id) == 2);
    DOCTEST_CHECK(offsetof(s_net_pack_combat_target_chosen, combat_target_player_id) == 6);

    DOCTEST_CHECK(NETMOX::CHANGE_RELATIONS_BYTES == 15);

    DOCTEST_CHECK(alignof(s_net_pack_monster_update) == 1);
    DOCTEST_CHECK(sizeof(s_net_pack_monster_update) == 12);
    DOCTEST_CHECK(offsetof(s_net_pack_monster_update, monster_type) == 0);
    DOCTEST_CHECK(offsetof(s_net_pack_monster_update, target_planet_id) == 4);
    DOCTEST_CHECK(offsetof(s_net_pack_monster_update, player_idx_or_amount) == 8);

    DOCTEST_CHECK(alignof(NETMOX::s_packet_dragon_info) == 1);
    DOCTEST_CHECK(sizeof(NETMOX::s_packet_dragon_info) == sizeof(uint32_t));

    DOCTEST_CHECK(alignof(NETMOX::s_packet_0x12) == 1);
    DOCTEST_CHECK(sizeof(NETMOX::s_packet_0x12) ==
                  NETMOX::COMBAT_DESTINATION_BYTES + sizeof(int16_t) * 2 + sizeof(uint32_t));

    DOCTEST_CHECK(alignof(NETMOX::s_NET_MSG_RANK) == 1);
    DOCTEST_CHECK(sizeof(NETMOX::s_NET_MSG_RANK) ==
                  sizeof(int32_t) + sizeof(int8_t));

    DOCTEST_CHECK(alignof(NETMOX::s_NET_MSG_COLOR) == 1);
    DOCTEST_CHECK(sizeof(NETMOX::s_NET_MSG_COLOR) ==
                  sizeof(int8_t) + sizeof(int8_t));

    DOCTEST_CHECK(alignof(NETMOX::s_NET_MSG_RACE) == 1);
    DOCTEST_CHECK(sizeof(NETMOX::s_NET_MSG_RACE) ==
                  sizeof(uint8_t) + sizeof(int8_t));

    DOCTEST_CHECK(alignof(s_net_pack_drop_out_info) == 1);
    DOCTEST_CHECK(sizeof(s_net_pack_drop_out_info) ==
                  NETPROTO::PLAYER_BYTES + sizeof(s_net_star_surrender_wire));

    DOCTEST_CHECK(NETPROTO::DIPLOMACY_STATE_BYTES <= NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
}

DOCTEST_TEST_CASE("session packet codecs preserve the legacy field bytes") {
    const std::array<uint8_t, 5> rank{0x78, 0x56, 0x34, 0x12, 0xff};
    DOCTEST_CHECK(NETPROTO::Encode_Election_Rank(0x12345678, -1) == rank);
    const std::array<uint8_t, 8> diplomacy{2, 3, 0xfe, 0xff, 0x01, 0x02, 0, 0x10};
    DOCTEST_CHECK(NETPROTO::Encode_Diplomacy_Message({2, 3, -2, 0x0201, 0x1000}) == diplomacy);
    const std::array<uint8_t, 16> action{0xff, 0xff, 2, 0, 0x78, 0x56, 0x34, 0x12,
        0x23, 0x01, 4, 0, 0xfb, 0xff, 6, 0};
    DOCTEST_CHECK(NETPROTO::Encode_Tactical_Action({-1, 2, 0x12345678, 0x123, 4, -5, 6}) == action);

    s_net_pack_start_game start{};
    start.net_host_id = 0x12345678;
    start.num_connected_players = 2;
    start.net_ids[7] = -1;
    start.number_of_players = 8;
    start.version_string[0] = 'v';
    std::array<uint8_t, 96> setup{0x78, 0x56, 0x34, 0x12, 2, 0};
    std::fill_n(setup.begin() + 34, 4, 0xff);
    setup[40] = 8;
    setup[46] = 'v';
    DOCTEST_CHECK(NETPROTO::Encode_Setup_Prefix(start) == setup);
    SERIAL::Reader_ reader(setup.data(), setup.size(), "setup fixture underflow");
    const auto load = NETPROTO::Read_Setup_Prefix<s_load_net_screen_packet>(reader);
    DOCTEST_CHECK(load.begin_state == 0x5678);
    DOCTEST_CHECK(load.ignored_net_host_id_upper16 == 0x1234);
    DOCTEST_CHECK((int32_t(load.network_ids[7]) == -1));
    DOCTEST_CHECK(load.number_of_players == 8);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(NETPROTO::Encode_Setup_Prefix(load) == setup);
}

DOCTEST_TEST_CASE("diplomacy and sync state preserve the legacy block offsets") {
    static_assert(NETPROTO::PLAYER_BYTES == 14678);
    static_assert(sizeof(s_net_star_surrender_wire::bytes) == 5122);
    NETPROTO::s_diplomacy_state state{};
    state.first_slot = 0x12345678;
    state.first_player.bytes[0] = 0x11;
    state.first_player.bytes[14677] = 0x22;
    state.surrender_to.bytes[0] = 0x33;
    state.surrender_to.bytes[5121] = 0x44;
    state.second_slot = -2;
    state.second_player.bytes[0] = 0x55;
    state.second_player.bytes[14677] = 0x66;

    std::array<uint8_t, 34486> expected{0x78, 0x56, 0x34, 0x12, 0x11};
    expected[14681] = 0x22;
    expected[14682] = 0x33;
    expected[19803] = 0x44;
    expected[19804] = 0xfe;
    std::fill_n(expected.begin() + 19805, 3, 0xff);
    expected[19808] = 0x55;
    expected[34485] = 0x66;
    DOCTEST_CHECK(std::ranges::equal(NETPROTO::Encode_Diplomacy_State(state), expected));

    NETPROTO::s_diplomacy_state decoded{};
    DOCTEST_REQUIRE(NETPROTO::Decode_Diplomacy_State(expected.data(), expected.size(), decoded));
    DOCTEST_CHECK(decoded.first_slot == state.first_slot);
    DOCTEST_CHECK(decoded.second_slot == state.second_slot);
    DOCTEST_CHECK(std::ranges::equal(decoded.first_player.bytes, state.first_player.bytes));
    DOCTEST_CHECK(std::ranges::equal(decoded.surrender_to.bytes, state.surrender_to.bytes));
    DOCTEST_CHECK(std::ranges::equal(decoded.second_player.bytes, state.second_player.bytes));
    DOCTEST_CHECK_FALSE(NETPROTO::Decode_Diplomacy_State(expected.data(), expected.size() - 1, decoded));
}

DOCTEST_TEST_CASE("star orders preserve the legacy 24-byte body") {
    const NETPROTO::s_star_order order{.flags = 0x81234567, .name = "Sol", .officer_index = -2, .surrender_to = -3};
    const std::array<uint8_t, 24> expected{
        0x67, 0x45, 0x23, 0x81, 'S', 'o', 'l', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0xfe, 0xff, 0xff, 0xff, 0xfd,
    };
    std::array<uint8_t, 24> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "star order overflow");
    NETPROTO::Write_Star_Order(writer, order);
    DOCTEST_CHECK(writer.Length() == expected.size());
    DOCTEST_CHECK(bytes == expected);
    SERIAL::Reader_ reader(expected.data(), expected.size(), "star order underflow", true);
    const auto decoded = NETPROTO::Read_Star_Order(reader);
    DOCTEST_CHECK_FALSE(reader.Failed());
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(decoded.flags == order.flags);
    DOCTEST_CHECK(std::ranges::equal(decoded.name, order.name));
    DOCTEST_CHECK(decoded.officer_index == -2);
    DOCTEST_CHECK(decoded.surrender_to == -3);
}

DOCTEST_TEST_CASE("star surrender deltas use keys and reject a duplicate without applying") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto first = game::Create_Star(state);
    state.next_star_id = 90000;
    const auto second = game::Create_Star(state);
    DOCTEST_REQUIRE((first && second));
    state.stars.at(*first).surrender_to[0] = game::star_surrender_order::To(game::id_player{5});
    state.stars.at(*second).surrender_to[0] = game::star_surrender_order::Proposal(game::id_player{7});
    s_net_star_surrender_wire wire{};
    NETPROTO::Write_Star_Surrender(wire, state, game::id_player{0});
    std::ranges::reverse(state.star_order);
    state.star_order_sorted = false;
    NETPROTO::star_surrender_updates updates;
    DOCTEST_REQUIRE(NETPROTO::Read_Star_Surrender(wire, state, updates));
    NETPROTO::Apply_Star_Surrender(state, game::id_player{1}, updates);
    const auto& direct = state.stars.at(*first).surrender_to[1];
    const auto& proposal = state.stars.at(*second).surrender_to[1];
    DOCTEST_CHECK(direct.Ordered_Recipient() == game::id_player{5});
    DOCTEST_CHECK(proposal.Proposed_Recipient() == game::id_player{7});
    DOCTEST_CHECK(proposal.Ordered_Recipient() == game::NO_PLAYER);

    std::copy_n(wire.bytes + sizeof(uint16_t), sizeof(uint32_t),
        wire.bytes + sizeof(uint16_t) + sizeof(uint32_t) + sizeof(uint8_t));
    updates.clear();
    DOCTEST_CHECK_FALSE(NETPROTO::Read_Star_Surrender(wire, state, updates));
}

DOCTEST_TEST_CASE("combat target header preserves a wide colony ID") {
    Scoped_Netmox_Roundtrip_State_ scope;
    auto& state = game::current_state;
    const auto planet = game::Create_Planet(state, {});
    DOCTEST_REQUIRE(planet.has_value());
    state.next_colony_id = 70000;
    const auto colony = game::Create_Colony(state, {.planet_id = *planet});
    DOCTEST_REQUIRE(colony.has_value());
    state.planets.at(*planet).colony_id = *colony;
    NETMOX::net.local_net_id = NETMOX::net.net_host_id;

    std::array<uint8_t, sizeof(NETMOX::s_packet_0x12)> packet{};
    SERIAL::Writer_ writer(packet.data(), packet.size(), "combat target overflow");
    writer.Write_Uint8(static_cast<uint8_t>(game::e_ship_target::antares));
    writer.Write_Uint32(game::NO_STAR.id);
    writer.Write_Int16(0);
    writer.Write_Int16(1);
    writer.Write_Uint32(colony->id);
    DOCTEST_REQUIRE(writer.Length() == packet.size());
    NETMOX::Decode_You_Are_Target_Info(game::current_state, packet.data(), packet.size());
    DOCTEST_CHECK(NETMOX::net.combat_planet_id.get() == *planet);

    NETMOX::net.combat_planet_id = game::NO_PLANET;
    NETMOX::Decode_Dragon_Info(game::current_state, packet.data() + NETMOX::COMBAT_DESTINATION_BYTES + 2 * sizeof(int16_t), sizeof(uint32_t));
    DOCTEST_CHECK(NETMOX::net.combat_planet_id.get() == *planet);
}

DOCTEST_TEST_CASE("battle results preserve typed star, planet, and invasion colony references") {
    s_battle_results sent{};
    sent.player_info.combat_destination = {game::e_star_destination::star, game::id_star{90001}};
    sent.planet_id = game::id_planet{70000};
    sent.player_info.combat_planet_id = game::id_planet{80000};
    sent.player_info.combat_defender_id = game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN};
    sent.player_info.combat_attacker_id = game::owner_slot{1};
    sent.player_info.combat_target_player_id = game::NO_OWNER;
    sent.player_info.diplomacy_target_id = game::NO_PLAYER;
    sent.info.captured_tech_planet_id = game::id_planet{90000};
    sent.info.attacker_invasion.colony_id = game::id_colony{100000};
    sent.info.attacker_invasion.faction = game::owner_slot{3};
    sent.info.attacker_invasion.opponent = game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN};
    sent.bomb.colony_id = game::id_colony{100001};
    sent.bomb.attacker = game::NO_OWNER;
    sent.info.captured_techs_data[0] = 5;
    sent.info.attacker_invasion.n_ships = 2;

    std::array<uint8_t, SERIAL::BATTLE_RESULTS_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "battle results overflow");
    SERIAL::Write_Battle_Results(writer, sent);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "battle results underflow");
    s_battle_results received{};
    SERIAL::Read_Battle_Results(reader, received);
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(received.player_info.combat_destination == sent.player_info.combat_destination);
    DOCTEST_CHECK(received.planet_id.get() == game::id_planet{70000});
    DOCTEST_CHECK(received.player_info.combat_planet_id.get() == game::id_planet{80000});
    DOCTEST_CHECK(received.player_info.combat_defender_id.get() == game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN});
    DOCTEST_CHECK(received.player_info.combat_attacker_id.get() == game::owner_slot{1});
    DOCTEST_CHECK(received.player_info.combat_target_player_id.get() == game::NO_OWNER);
    DOCTEST_CHECK(received.player_info.diplomacy_target_id.get() == game::NO_PLAYER);
    DOCTEST_CHECK(received.info.captured_tech_planet_id.get() == game::id_planet{90000});
    DOCTEST_CHECK(received.info.attacker_invasion.colony_id.get() == game::id_colony{100000});
    DOCTEST_CHECK(received.info.attacker_invasion.faction.get() == game::owner_slot{3});
    DOCTEST_CHECK(received.info.attacker_invasion.opponent.get() == game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
    DOCTEST_CHECK(received.info.defender_invasion.colony_id.get() == game::NO_COLONY);
    DOCTEST_CHECK(received.bomb.colony_id.get() == game::id_colony{100001});
    DOCTEST_CHECK(received.bomb.attacker.get() == game::NO_OWNER);
    DOCTEST_CHECK((received.info.captured_techs_data[0] == 5));
    DOCTEST_CHECK((received.info.attacker_invasion.n_ships == 2));
}

DOCTEST_TEST_CASE("pick-position packet preserves expanded freight storage") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    game::current_state.player_count = MAX_PLAYERS;
    const s_settler_info freight{.source_colony = game::id_colony{80000}, .destination = game::id_planet{70000}, .race = 3, .eta = 2, .profession = 1};
    game::current_state.players[MAX_PLAYERS - 1].settlers[MAX_FREIGHTED_SETTLERS - 1] = freight;
    game::current_state.players[MAX_PLAYERS - 1].home_planet_id = game::id_planet{70000};
    game::current_state.players[MAX_PLAYERS - 1].sneak_attack_planet = game::id_planet{73000};
    game::current_state.players[MAX_PLAYERS - 1].opportunity_planet_id[0] = game::id_planet{80000};
    game::current_state.players[0].home_planet_id = game::NO_PLANET;
    game::current_state.players[0].sneak_attack_planet = game::NO_PLANET;
    game::current_state.players[0].opportunity_planet_id[MAX_PLAYERS - 1] = game::NO_PLANET;
    MOX::screen_seg = (s_animation_header*)allocate::Allocate_Space(
            NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header));

    g_pick_position_payload.clear();
    netcode::g_net_send_hook = &Capture_Pick_Position_;
    NETMOX::Send_Pick_Your_Position(game::current_game, 123);
    netcode::g_net_send_hook = nullptr;

    constexpr uint32_t expected_size =
            sizeof(int16_t) + MAX_PLAYERS * NETPROTO::PLAYER_BYTES;
    DOCTEST_CHECK(expected_size > 65535u);
    DOCTEST_REQUIRE(g_pick_position_payload.size() == expected_size);

    game::current_state.players = player_roster::Make_Roster();
    NETMOX::Decode_Pick_Your_Position(game::current_state,
            (s_net_pack_pick_your_position*)g_pick_position_payload.data(),
            (uint32_t)g_pick_position_payload.size());
    DOCTEST_CHECK((
        game::current_state.players[MAX_PLAYERS - 1].settlers[MAX_FREIGHTED_SETTLERS - 1] == freight));
    DOCTEST_CHECK(game::current_state.players[MAX_PLAYERS - 1].home_planet_id == game::id_planet{70000});
    DOCTEST_CHECK(game::current_state.players[MAX_PLAYERS - 1].sneak_attack_planet == game::id_planet{73000});
    DOCTEST_CHECK(game::current_state.players[MAX_PLAYERS - 1].opportunity_planet_id[0] == game::id_planet{80000});
    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::NO_PLANET);
    DOCTEST_CHECK(game::current_state.players[0].sneak_attack_planet == game::NO_PLANET);
    DOCTEST_CHECK(game::current_state.players[0].opportunity_planet_id[MAX_PLAYERS - 1] == game::NO_PLANET);

    game::current_state.player_count = 3;
    NETMOX::Decode_Pick_Your_Position(game::current_state,
            (s_net_pack_pick_your_position*)g_pick_position_payload.data(),
            (uint32_t)g_pick_position_payload.size() - 1);
    DOCTEST_CHECK(game::current_state.player_count == 3);

    s_net_pack_pick_your_position* packet =
            (s_net_pack_pick_your_position*)g_pick_position_payload.data();
    packet->num_players = MAX_PLAYERS + 1;
    NETMOX::Decode_Pick_Your_Position(game::current_state,
            packet, (uint32_t)g_pick_position_payload.size());
    DOCTEST_CHECK(game::current_state.player_count == 3);
}

DOCTEST_TEST_CASE("player wire records do not encode or overwrite the destination slot ID") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 70000;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    s_player source{};
    source.bc = 123;
    source.id = game::id_player{1};
    source.diplomacy_system[0] = *star;
    const auto wire = NETPROTO::Encode_Player(source, state);
    source.id = game::id_player{7};
    const auto other = NETPROTO::Encode_Player(source, state);
    DOCTEST_CHECK(std::memcmp(wire.bytes, other.bytes, sizeof(wire.bytes)) == 0);

    DOCTEST_REQUIRE(NETPROTO::Decode_Player(wire.bytes, sizeof(wire.bytes), state.players[2], state));
    DOCTEST_CHECK(state.players[2].id == game::id_player{2});
    DOCTEST_CHECK(state.players[2].bc == 123);
    DOCTEST_CHECK(state.players[2].diplomacy_system[0] == *star);
}

DOCTEST_TEST_CASE("broadcast snapshot encode and decode round trip serialized game state") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    game_origin::state = game_origin::Capture(game::current_state.players.data(), game::current_state.player_count, {2026, 11, 29});
    const game_origin::s_origin expected_origin = game_origin::state;
    DOCTEST_REQUIRE(game::Erase_Planet(game::current_state, game::id_planet{5}));
    game::current_state.next_planet_id = 70000;
    const auto wide_planet = game::Create_Planet(game::current_state, {.colony_id = game::NO_COLONY, .star_id = game::id_star{static_cast<uint32_t>(1)}, .orbit = 3});
    DOCTEST_REQUIRE(wide_planet.has_value());
    std::swap(game::current_state.planet_order.front(), game::current_state.planet_order.back());
    auto& state = game::current_state;
    auto old_star = state.stars.at(game::id_star{3});
    DOCTEST_REQUIRE(state.stars.erase(game::id_star{3}) == 1);
    game::Rebuild_Star_Order(state);
    state.next_star_id = 90000;
    const auto wide_star = game::Create_Star(state, old_star);
    DOCTEST_REQUIRE(wide_star == game::id_star{90000});
    test_ships::Rows(game::current_state)[0].position.Set({game::e_ship_location::in_flight, *wide_star});
    for (int i = 1; i < static_cast<int16_t>(game::current_state.ship_slots.size()); ++i) {
        if (test_ships::Rows(game::current_state)[i].position.star_id == game::id_star{3}) test_ships::Rows(game::current_state)[i].position.star_id = *wide_star;
    }
    for (auto& [id, planet] : state.planets) {
        if (planet.star_id == game::id_star{3}) planet.star_id = *wide_star;
    }
    state.planets.at(game::id_planet{0}).colony_id = game::NO_COLONY;
    DOCTEST_REQUIRE(state.colonies.erase(game::id_colony{0}) == 1);
    state.next_colony_id = 80000;
    const auto wide_colony = game::Create_Colony(state, {.owner = 0, .planet_id = *wide_planet});
    DOCTEST_REQUIRE(wide_colony == game::id_colony{80000});
    state.planets.at(*wide_planet).colony_id = *wide_colony;
    auto& production = state.colonies.at(*wide_colony);
    production.producing[0] = game::Queued_Ship_Product(test_ships::Rows(state)[0].id);
    production.just_produced = game::Queued_Ship_Product(game::id_ship{90042});

    const s_network expected_net = NETMOX::net;
    const auto expected_stardate = game::current_state.stardate;
    s_settings expected_settings = MOX::settings;
    MOX::Write_Rules(expected_settings, game::current_state.rules);
    const uint32_t expected_random_seed = game::current_state.random_seed;
    const int16_t expected_num_players = game::current_state.player_count;
    const int16_t expected_num_stars = std::ssize(game::current_state.stars);
    const int16_t expected_planet_count = static_cast<int16_t>(game::current_state.planets.size());
    const uint32_t expected_next_colony_id = state.next_colony_id;
    const int16_t expected_num_ships = static_cast<int16_t>(game::current_state.ship_slots.size());
    state.players[0].offensive_stagepoint = *wide_star;
    state.players[0].diplomacy_system[1] = *wide_star;
    state.players[0].diplomacy_proposal_system_bribe[1] = *wide_star;
    std::vector<s_player> expected_players(game::current_state.players.data(), game::current_state.players.data() + MAX_PLAYERS);
    test_stars::Record(1).orbit_planet_ids[3] = *wide_planet;
    test_stars::Record(1).orbit_planet_ids[4] = game::NO_PLANET;
    test_ships::Rows(game::current_state)[0].d.ship_type = SHIP_TYPE_COLONY;
    test_ships::Rows(game::current_state)[0].colonization_target = *wide_planet;
    s_MSG colony_message{.msg_type = MSG_TYPE_COLONY};
    colony_message.u.colony.planet_id = *wide_planet;
    state.messages[0] = s_message(colony_message);
    state.events.records[EVENT_MINERAL_DEPOSIT].planet_target = *wide_planet;
    state.events.records[EVENT_PLAGUE].colony_target = *wide_colony;
    constexpr size_t empty_row = 6;
    const auto removed_ship = state.ship_slots.at(empty_row);
    ship_slots::Put(state, empty_row, ship_slots::Vacant(game::owner_slot{2}));
    const auto expected_stars = game::current_state.stars;
    const auto expected_colonies = game::current_state.colonies;
    auto expected_ships = test_ships::Rows(game::current_state).Copy_Rows();
    expected_ships[empty_row] = ship_slots::Vacant();
    state.colony_reservations[0] = {game::id_colony{79998}, game::id_colony{80002}};
    state.colony_reservations[1] = {game::id_colony{80001}};
    auto expected_state_storage = std::make_unique<game::s_game_state>(game::current_state);
    expected_state_storage->spare_ship_owners.fill({});
    const auto& expected_state = *expected_state_storage;
    std::array<uint8_t, MAX_PLAYERS> expected_first_msg = {};
    std::array<uint8_t, MAX_PLAYERS> expected_max_msgs = {};
    std::array<uint8_t, MAX_PLAYERS> expected_n_msgs = {};
    const auto expected_history = game::current_state.history_metadata;

    std::ranges::copy(state.first_message, expected_first_msg.begin());
    std::ranges::copy(state.message_capacity, expected_max_msgs.begin());
    std::ranges::copy(state.message_count, expected_n_msgs.begin());

    std::vector<uint8_t> payload(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t payload_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), (uint32_t)payload.size());
    SERIAL::Reader_ prefix(payload.data(), payload_len, "invalid test snapshot prefix");
    DOCTEST_CHECK(prefix.Read_Int16() == expected_net.host_election_id);
    DOCTEST_CHECK(prefix.Read_Uint32() == expected_stardate);

    constexpr std::array<uint8_t, 11> nebula_block{2, 5, 0, 7, 0, 9, 6, 0, 8, 0, 10};
    constexpr size_t bytes_after_nebulas = sizeof(uint32_t) + sizeof(uint16_t) +
        SERIAL::HISTORY_METADATA_BYTES + sizeof(uint32_t) + game_origin::SERIALIZED_SIZE + SERIAL::CREATION_ALLOWANCES_BYTES;
    DOCTEST_REQUIRE(payload_len >= nebula_block.size() + bytes_after_nebulas);
    const auto offset = payload_len - bytes_after_nebulas - nebula_block.size();
    DOCTEST_CHECK(std::ranges::equal(nebula_block, std::span(payload).subspan(offset, nebula_block.size())));

    std::memset(&NETMOX::net, 0, sizeof(NETMOX::net));
    game::current_state.stardate = 0;
    game_origin::state = {};
    std::memset(&MOX::settings, 0, sizeof(MOX::settings));
    game::current_state.player_count = 0;
    test_stars::Resize(0);
    test_planets::Resize_Dense(0);
    ship_slots::Resize(game::current_state, 0);
    game::current_state.players = player_roster::Make_Roster();
    test_stars::Reset();
    test_planets::Reset();
    test_colonies::Reset();
    game::current_state = std::move(*std::make_unique<game::s_game_state>());
    game::current_state.history_metadata = {};
    game::current_state.random_seed = 0;

    // A fresh guest has never run local new-game or save-load initialization.
    game::current_session.game_type = 3;
    game::current_session.map.cur_map_x = 127;
    game::current_session.map.cur_map_y = -21;
    game::current_session.map.cur_map_scale = 42;
    const auto guest_session = game::current_session;
    DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, payload.data(), payload_len, 1) == 1);
    DOCTEST_CHECK(game::current_session == guest_session);


    DOCTEST_CHECK(game::current_state.player_count == expected_num_players);
    DOCTEST_CHECK(game::current_state.ship_slots.size() == expected_num_ships);
    DOCTEST_CHECK(std::ssize(game::current_state.stars) == expected_num_stars);
    DOCTEST_CHECK(std::ssize(game::current_state.colonies) == std::ssize(expected_colonies));
    DOCTEST_CHECK(std::ssize(game::current_state.planets) == expected_planet_count);

    DOCTEST_CHECK(NETMOX::net.host_election_id == expected_net.host_election_id);
    DOCTEST_CHECK(game::current_state.stardate == expected_stardate);
    DOCTEST_CHECK(game_origin::state.date.year == expected_origin.date.year);
    DOCTEST_CHECK(game_origin::state.date.month == expected_origin.date.month);
    DOCTEST_CHECK(game_origin::state.date.day == expected_origin.date.day);
    DOCTEST_CHECK(std::string(game_origin::state.player_names) == expected_origin.player_names);
    DOCTEST_CHECK(std::memcmp(&MOX::settings, &expected_settings, sizeof(expected_settings)) == 0);
    DOCTEST_CHECK(game::current_state.random_seed == expected_random_seed);
    DOCTEST_CHECK(game::current_state.player_count == expected_num_players);
    DOCTEST_CHECK(std::ssize(game::current_state.stars) == expected_num_stars);
    DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == expected_planet_count);
    DOCTEST_CHECK(game::current_state.next_colony_id == expected_next_colony_id);
    DOCTEST_CHECK(game::current_state.ship_slots.size() == expected_num_ships);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const auto expected = NETPROTO::Encode_Player(expected_players[i], game::current_state);
        const auto actual = NETPROTO::Encode_Player(game::current_state.players[i], game::current_state);
        DOCTEST_CHECK(game::current_state.players[i].id == game::id_player{static_cast<uint32_t>(i)});
        DOCTEST_CHECK(std::memcmp(expected.bytes, actual.bytes, sizeof(expected.bytes)) == 0);
    }
    DOCTEST_CHECK(game::current_state.stars == expected_stars);
    DOCTEST_CHECK(game::Star_Key_At_Row(state, 3) == *wide_star);
    DOCTEST_CHECK(state.players[0].offensive_stagepoint == *wide_star);
    DOCTEST_CHECK(state.players[0].diplomacy_system[1] == *wide_star);
    DOCTEST_CHECK(state.players[0].diplomacy_proposal_system_bribe[1] == *wide_star);
    DOCTEST_CHECK(state.players[0].diplomacy_proposal_system_bribe[2] == game::NO_STAR);
    DOCTEST_CHECK(test_ships::Rows(game::current_state)[0].position.star_id == *wide_star);
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[3] == game::id_planet{70000});
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[4] == game::NO_PLANET);
    DOCTEST_CHECK_FALSE(state.colonies.contains(game::id_colony{0}));
    DOCTEST_CHECK(state.colonies.at(*wide_colony).planet_id == *wide_planet);
    DOCTEST_CHECK(test_ships::Rows(game::current_state)[0].colonization_target == *wide_planet);
    DOCTEST_CHECK(state.messages[0].View().u.colony.planet_id.get() == *wide_planet);
    DOCTEST_CHECK(state.events.records[EVENT_MINERAL_DEPOSIT].planet_target == *wide_planet);
    DOCTEST_CHECK(state.events.records[EVENT_PLAGUE].colony_target == *wide_colony);
    DOCTEST_CHECK(expected_colonies == game::current_state.colonies);
    DOCTEST_CHECK(state.ship_slots[empty_row] == game::NO_SHIP);
    DOCTEST_CHECK_FALSE(state.ships.contains(removed_ship));
    // Empty-row owners are single-player compatibility data, not network records.
    DOCTEST_CHECK(ship_slots::Owner(state, empty_row) == game::owner_slot{});
    DOCTEST_CHECK(test_ships::Rows(game::current_state).Copy_Rows() == expected_ships);
    DOCTEST_CHECK(game::current_state == expected_state);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        DOCTEST_CAPTURE(i);
        DOCTEST_CHECK(int(state.first_message[i]) == int(expected_first_msg[i]));
        DOCTEST_CHECK(int(state.message_capacity[i]) == int(expected_max_msgs[i]));
        DOCTEST_CHECK(int(state.message_count[i]) == int(expected_n_msgs[i]));
    }
    for (size_t i = 0; i < std::size(state.messages); ++i) {
        DOCTEST_CAPTURE(i);
        std::array<uint8_t, SERIAL::MESSAGE_BYTES> expected{}, received{};
        SERIAL::Writer_ expected_writer(expected.data(), expected.size(), "test notice overflow");
        SERIAL::Writer_ received_writer(received.data(), received.size(), "test notice overflow");
        SERIAL::Write_Message(&expected_writer, &expected_state.messages[i]);
        SERIAL::Write_Message(&received_writer, &state.messages[i]);
        DOCTEST_CHECK(received == expected);
    }
    DOCTEST_CHECK(game::current_state.history_metadata == expected_history);

    std::vector<uint8_t> payload_roundtrip(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t payload_roundtrip_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload_roundtrip.data(), (uint32_t)payload_roundtrip.size());
    DOCTEST_CHECK(payload_roundtrip_len == payload_len);
    DOCTEST_CHECK(std::memcmp(payload_roundtrip.data(), payload.data(), payload_len) == 0);

}

DOCTEST_TEST_CASE("explicit snapshots use their owner without borrowing the live transport or Lua load queue") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    const auto encode_live = [] {
        std::vector<uint8_t> bytes(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
        bytes.resize(NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, bytes.data(), bytes.size()));
        return bytes;
    };
    const auto before = encode_live();
    const auto prior_transport = NETMOX::net;
    const auto prior_session = game::current_session;
    auto owner = std::make_unique<game::s_game>();
    owner->world = game::current_state;
    auto& world = owner->world;
    world.stardate += 9;
    world.random_seed = 98765;
    world.rules.start_of_game_seed = 87654;
    world.players[1].bc += 777;
    world.antarans.attack_pressure = 19;
    world.events.delay_count = 11;
    world.council.next_meeting_turn = 82;
    world.history_metadata.next_sample = 17;
    world.geometry.nebulas[0].x = 123;
    world.messages[0].priority = 7;
    const game_origin::s_origin origin{{2026, 11, 29}, "_detached"};
    std::vector<uint8_t> payload(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
    const auto size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(*owner, 306, origin, false,
        payload.data(), payload.size());
    DOCTEST_CHECK(encode_live() == before);
    DOCTEST_CHECK(std::memcmp(&prior_transport, &NETMOX::net, sizeof(prior_transport)) == 0);
    DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, payload.data(), size, 1));
    DOCTEST_CHECK(game::current_session == prior_session);
    const auto& live = game::current_state;
    DOCTEST_CHECK(live.stardate == world.stardate);
    DOCTEST_CHECK(live.random_seed == world.random_seed);
    DOCTEST_CHECK(live.rules == world.rules);
    DOCTEST_CHECK((live.players[1].bc == world.players[1].bc));
    DOCTEST_CHECK(live.antarans == world.antarans);
    DOCTEST_CHECK(live.events == world.events);
    DOCTEST_CHECK(live.council == world.council);
    DOCTEST_CHECK(live.history_metadata == world.history_metadata);
    DOCTEST_CHECK(live.geometry.nebulas == world.geometry.nebulas);
    DOCTEST_CHECK(live.messages[0] == world.messages[0]);
    DOCTEST_CHECK(NETMOX::net.host_election_id == 306);
    DOCTEST_CHECK(std::string(game_origin::state.player_names) == origin.player_names);

    game::Ensure_Game_Runtime(*owner);
    TEST_LUA_NETWORK::Set_Queued_Load_State_(true);
    const auto lua_size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(*owner, 306, origin, true,
        payload.data(), payload.size());
    DOCTEST_CHECK(lua_size == size + 20 + 1);
    DOCTEST_CHECK(TEST_LUA_NETWORK::queued_load_state);
    owner->runtime.reset();
    DOCTEST_CHECK_THROWS_WITH(NETMOX::Encode_Broadcast_Game_Data_Snapshot(*owner, 306, origin, true,
        payload.data(), payload.size()), "world has no bound Lua runtime");
    DOCTEST_CHECK(TEST_LUA_NETWORK::queued_load_state);
}

DOCTEST_TEST_CASE("rejected snapshots preserve native state, peer session and baseline") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    auto& world = game::current_state;
    std::vector<uint8_t> payload(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
    uint32_t size = 0;
    bool lua_payload = false;
    bool saved_state = false;
    const auto sent_stardate = world.stardate;
    const auto sent_ship_count = world.ship_slots.size();
    DOCTEST_SUBCASE("late native rejection") {
        size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), payload.size());
        // A trailing byte is rejected after the native records have been read.
        payload[size++] = 0;
    }
    DOCTEST_SUBCASE("late regular Lua rejection") {
        lua_payload = true;
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(true);
        TEST_LUA_NETWORK::Set_Capture_Regular_State_(true);
        size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), payload.size());
        payload[size - 1] = 0;
    }
    DOCTEST_SUBCASE("late saved-game Lua rejection") {
        lua_payload = true;
        saved_state = true;
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(true);
        TEST_LUA_NETWORK::Set_Queued_Load_State_(true);
        size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), payload.size());
        payload[size - 1] = 0;
    }
    TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
    world.stardate += 17;
    world.random_seed = 65432;
    world.events.delay_count = 8;
    world.antarans.attack_pressure = 9;
    world.players[1].bc += 321;
    world.geometry.max_x = 987;
    game_origin::state = {{2026, 11, 28}, "_receiver"};
    game::current_session.map.cur_map_x = 83;
    MOX::settings.animations_on = 0;
    NETMOX::net.host_election_id = 312;
    const auto prior_transport = NETMOX::net;
    const auto prior_session = game::current_session;
    const auto prior_settings = MOX::settings;
    const auto prior_world = std::make_unique<game::s_game_state>(world);
    const auto first_star = world.star_order.front();
    const auto* prior_star = &world.stars.at(first_star);
    const std::vector<uint8_t> baseline{1, 2, 3};
    NETMOX::Store_Snapshot_Baseline(game::current_game, baseline);
    std::vector<uint8_t> before(payload.size());
    before.resize(NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, before.data(), before.size()));
    for (const bool differential : {false, true}) {
        DOCTEST_CAPTURE(differential);
        std::vector<uint8_t> received(payload.size());
        const auto received_size = differential
            ? NETMOX::Make_Difference_Buffer(game::current_game, baseline, payload.data(), size, received.data(), received.size())
            : static_cast<int32_t>(size);
        if (!differential) std::copy_n(payload.begin(), size, received.begin());
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(lua_payload);
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(
            game::current_game, received.data(), received_size, differential ? 0 : 1));
        if (lua_payload) {
            DOCTEST_CHECK(TEST_LUA_NETWORK::world_date_at_prepare == prior_world->stardate);
            DOCTEST_CHECK(TEST_LUA_NETWORK::candidate_date_at_prepare == sent_stardate);
            DOCTEST_CHECK(TEST_LUA_NETWORK::native_ship_count_at_prepare == sent_ship_count);
        }
        DOCTEST_CHECK(&world.stars.at(first_star) == prior_star);
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
        std::vector<uint8_t> after(payload.size());
        after.resize(NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, after.data(), after.size()));
        DOCTEST_CHECK(after == before);
        DOCTEST_CHECK(world == *prior_world);
        DOCTEST_CHECK(game::current_session == prior_session);
        DOCTEST_CHECK(std::memcmp(&prior_transport, &NETMOX::net, sizeof(prior_transport)) == 0);
        DOCTEST_CHECK(std::memcmp(&prior_settings, &MOX::settings, sizeof(prior_settings)) == 0);
        DOCTEST_CHECK(NETMOX::network_session.snapshot_baseline == baseline);
    }
}

DOCTEST_TEST_CASE("Lua state extends the current native snapshot") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    orion2re::lua::Reset_Lua_Network_Session();

    NETMOX::net.host_election_id = 306;
    game::current_state.players[0].network_player_id = 306;
    game::current_state.players[1].network_player_id = 308;
    game::current_state.players[2].network_player_id = -1;
    game::current_state.players[2].objectives = PLAYER_OBJECTIVE_ECOLOGIST;
    game::current_state.players[1].bc += 999;
    game::current_state.stardate = 35200;
    const int32_t expected_player_bc = game::current_state.players[1].bc;
    TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(true);
    bool saved_state = false;
    DOCTEST_SUBCASE("saved-game setup restores the candidate before publishing and refreshing") {
        saved_state = true;
        TEST_LUA_NETWORK::Set_Queued_Load_State_(true);
    }
    DOCTEST_SUBCASE("regular Lua state prepares before native publication") {
        TEST_LUA_NETWORK::Set_Capture_Regular_State_(true);
    }
    const auto sent_ship_count = game::current_state.ship_slots.size();

    std::vector<uint8_t> payload(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
    const uint32_t payload_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(
        game::current_game, payload.data(), static_cast<uint32_t>(payload.size()));
    SERIAL::Reader_ envelope(
        payload.data(), payload_len, "invalid test Lua network envelope");
    envelope.Skip(sizeof(uint32_t) + sizeof(uint16_t) * 2);
    const uint32_t native_size = envelope.Read_Uint32();
    envelope.Skip(sizeof(uint32_t) * 2);

    SERIAL::Reader_ native(
        envelope.Ptr(), native_size, "invalid test native network snapshot");
    DOCTEST_CHECK(native.Read_Int16() == 306);
    DOCTEST_CHECK(native.Read_Uint32() == 35200);
    native.Skip(sizeof(MOX::settings.random_events) +
        sizeof(MOX::settings.game_difficulty) +
        sizeof(MOX::settings.number_of_players) +
        sizeof(MOX::settings.galaxy_size) +
        sizeof(MOX::settings.galaxy_age) +
        sizeof(MOX::settings.strategic_combat_flag) +
        sizeof(MOX::settings.starting_civilization_level) +
        sizeof(MOX::settings.xenons_exist) +
        sizeof(uint32_t));
    DOCTEST_REQUIRE(native.Read_Int16() == game::current_state.player_count);
    std::array<s_player, 3> transferred_players = {};
    const auto& state = game::current_state;
    for (auto& player : transferred_players) DOCTEST_REQUIRE(NETPROTO::Read_Player(native, player, state));
    DOCTEST_CHECK(native.Read_Uint16() == state.stars.size());
    DOCTEST_CHECK(native.Read_Uint32() == state.next_star_id);
    native.Skip(state.stars.size() * SERIAL::KEYED_STAR_BYTES + SERIAL::STAR_BYTES);
    DOCTEST_CHECK(native.Read_Uint16() == state.planets.size());
    DOCTEST_CHECK(native.Read_Uint32() == state.next_planet_id);
    native.Skip(state.planets.size() * SERIAL::PLANET_BYTES);
    DOCTEST_CHECK(native.Read_Uint16() == state.colonies.size());
    DOCTEST_CHECK(native.Read_Uint32() == state.next_colony_id);

    DOCTEST_CHECK((transferred_players[0].network_player_id == 306));
    DOCTEST_CHECK((transferred_players[1].network_player_id == 308));
    DOCTEST_CHECK((transferred_players[2].network_player_id == -1));
    DOCTEST_CHECK(transferred_players[2].objectives == PLAYER_OBJECTIVE_ECOLOGIST);
    DOCTEST_CHECK((transferred_players[1].bc == expected_player_bc));
    DOCTEST_CHECK(envelope.Remaining() == native_size + 1);
    envelope.Skip(native_size);
    DOCTEST_CHECK(envelope.Read_Uint8() == 0xA5);

    game::current_state.stardate = 0;
    if (!saved_state) ship_slots::Resize(game::current_state, 0);
    game::current_state.players[0].network_player_id = -1;
    game::current_state.players[1].bc = 0;
    DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(
        game::current_game, payload.data(), payload_len, 1) == 1);
    DOCTEST_CHECK(game::current_state.stardate == 35200);
    DOCTEST_CHECK((game::current_state.players[0].network_player_id == 306));
    DOCTEST_CHECK((game::current_state.players[1].bc == expected_player_bc));
    DOCTEST_CHECK(TEST_LUA_NETWORK::Prepared_Payload_Count_() == 1);
    DOCTEST_CHECK(TEST_LUA_NETWORK::world_date_at_prepare == 0);
    DOCTEST_CHECK(TEST_LUA_NETWORK::candidate_date_at_prepare == 35200);
    DOCTEST_CHECK(TEST_LUA_NETWORK::world_date_at_refresh == (saved_state ? 35200 : -1));
    DOCTEST_CHECK(TEST_LUA_NETWORK::native_ship_count_at_prepare == sent_ship_count);
    DOCTEST_CHECK(TEST_LUA_NETWORK::world_date_at_commit == (saved_state ? -1 : 35200));
    DOCTEST_CHECK(NETMOX::network_session.snapshot_baseline == std::vector(payload.begin(), payload.begin() + payload_len));
}

DOCTEST_TEST_CASE("broadcast differential decode round trips against cached prior snapshot") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    game_origin::state.date = {2026, 11, 29};
    strlcpy(game_origin::state.player_names, "_ir_tom", sizeof(game_origin::state.player_names));

    std::vector<uint8_t> base_payload(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t base_payload_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, base_payload.data(), (uint32_t)base_payload.size());

    NETMOX::Store_Snapshot_Baseline(game::current_game, {base_payload.data(), base_payload_len});

    game::current_state.stardate += 19;
    game::current_state.rules.galaxy_age = 3;
    game::current_state.players[1].bc += 321;
    game::current_state.players[1].tech_applications[3] ^= 0x5a;
    test_stars::Record(2).owner = factions::From_Legacy(2);
    test_stars::Record(2).surrender_to[1] = game::star_surrender_order::To(game::id_player{7});
    test_planets::Record(3).planet_type = 9;
    test_colonies::Record(1).morale = 88;
    test_ships::Rows(game::current_state)[3].turns_left = 12;
    game::current_state.leaders[4].eta = 21;
    game::current_state.report_count = 2;
    std::get<s_unrecognized_report>(game::current_state.reports[0].payload).wire_type = 9;
    game::current_state.events.records[5].status = 6;
    game::current_state.first_message[1] = 44;
    game::current_state.messages[7].priority = 4;
    game::current_state.council = {game::e_council_phase::other_nominee_won, 99};
    game::current_state.players[1].won_council_vote = 1;
    game::current_state.antarans.attack_pressure = 8;
    game::current_state.geometry.nebulas[0].x = 44;
    game::current_state.events.last_event_stardate = 654321u;
    game::current_state.events.delay_count = 4;
    game::current_state.history_metadata.next_sample = 77;

    DOCTEST_SUBCASE("unchanged snapshot length") {}
    DOCTEST_SUBCASE("snapshot grows") {
        game::current_state.geometry.nebula_count = 3;
    }
    DOCTEST_SUBCASE("snapshot shrinks") {
        game::current_state.geometry.nebula_count = 1;
        game::current_state.geometry.nebulas[1] = {};
    }

    const s_network expected_net = NETMOX::net;
    const auto expected_stardate = game::current_state.stardate;
    s_settings expected_settings = MOX::settings;
    MOX::Write_Rules(expected_settings, game::current_state.rules);
    const uint32_t expected_random_seed = game::current_state.random_seed;
    const int16_t expected_num_players = game::current_state.player_count;
    const int16_t expected_num_stars = std::ssize(game::current_state.stars);
    const int16_t expected_planet_count = static_cast<int16_t>(game::current_state.planets.size());
    const int16_t expected_num_colonies = game::current_state.next_colony_id;
    const int16_t expected_num_ships = static_cast<int16_t>(game::current_state.ship_slots.size());
    std::vector<s_player> expected_players(game::current_state.players.data(), game::current_state.players.data() + MAX_PLAYERS);
    const auto expected_stars = game::current_state.stars;
    const auto expected_colonies = game::current_state.colonies;
    const auto expected_ships = test_ships::Rows(game::current_state).Copy_Rows();
    auto expected_state_storage = std::make_unique<game::s_game_state>(game::current_state);
    expected_state_storage->spare_ship_owners.fill({});
    const auto& expected_state = *expected_state_storage;
    std::array<uint8_t, MAX_PLAYERS> expected_first_msg = {};
    std::array<uint8_t, MAX_PLAYERS> expected_max_msgs = {};
    std::array<uint8_t, MAX_PLAYERS> expected_n_msgs = {};
    const auto expected_history = game::current_state.history_metadata;

    std::ranges::copy(game::current_state.first_message, expected_first_msg.begin());
    std::ranges::copy(game::current_state.message_capacity, expected_max_msgs.begin());
    std::ranges::copy(game::current_state.message_count, expected_n_msgs.begin());

    std::vector<uint8_t> next_payload(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t next_payload_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, next_payload.data(), (uint32_t)next_payload.size());

    std::vector<uint8_t> diff_payload(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES - next_payload_len);
    const int32_t diff_payload_len = NETMOX::Make_Difference_Buffer(game::current_game,
        NETMOX::network_session.snapshot_baseline,
        next_payload.data(),
        (int32_t)next_payload_len,
        diff_payload.data(),
        (int32_t)diff_payload.size());

    game_origin::state = {};
    std::memset(&NETMOX::net, 0, sizeof(NETMOX::net));
    game::current_state.stardate = 0;
    std::memset(&MOX::settings, 0, sizeof(MOX::settings));
    game::current_state.player_count = 0;
    test_stars::Resize(0);
    test_planets::Resize_Dense(0);
    ship_slots::Resize(game::current_state, 0);
    game::current_state.players = player_roster::Make_Roster();
    test_stars::Reset();
    test_planets::Reset();
    test_colonies::Reset();
    game::current_state = std::move(*std::make_unique<game::s_game_state>());
    game::current_state.history_metadata = {};
    game::current_state.random_seed = 0;

    DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, diff_payload.data(), (size_t)diff_payload_len, 0) == 1);

    DOCTEST_CHECK(game_origin::state.date.year == 2026);
    DOCTEST_CHECK(game_origin::state.date.month == 11);
    DOCTEST_CHECK(game_origin::state.date.day == 29);
    DOCTEST_CHECK(std::string(game_origin::state.player_names) == "_ir_tom");
    DOCTEST_CHECK(NETMOX::net.host_election_id == expected_net.host_election_id);
    DOCTEST_CHECK(game::current_state.stardate == expected_stardate);
    DOCTEST_CHECK(std::memcmp(&MOX::settings, &expected_settings, sizeof(expected_settings)) == 0);
    DOCTEST_CHECK(game::current_state.random_seed == expected_random_seed);
    DOCTEST_CHECK(game::current_state.player_count == expected_num_players);
    DOCTEST_CHECK(std::ssize(game::current_state.stars) == expected_num_stars);
    DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == expected_planet_count);
    DOCTEST_CHECK(game::current_state.next_colony_id == expected_num_colonies);
    DOCTEST_CHECK(game::current_state.ship_slots.size() == expected_num_ships);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const auto expected = NETPROTO::Encode_Player(expected_players[i], game::current_state);
        const auto actual = NETPROTO::Encode_Player(game::current_state.players[i], game::current_state);
        DOCTEST_CHECK(std::memcmp(expected.bytes, actual.bytes, sizeof(expected.bytes)) == 0);
    }
    DOCTEST_CHECK(game::current_state.stars == expected_stars);
    DOCTEST_CHECK(expected_colonies == game::current_state.colonies);
    DOCTEST_CHECK(test_ships::Rows(game::current_state).Copy_Rows() == expected_ships);
    DOCTEST_CHECK(game::current_state == expected_state);
    DOCTEST_CHECK(council::Accepted_Winner(game::current_state) == game::id_player{1});
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        DOCTEST_CAPTURE(i);
        DOCTEST_CHECK(int(game::current_state.first_message[i]) == int(expected_first_msg[i]));
        DOCTEST_CHECK(int(game::current_state.message_capacity[i]) == int(expected_max_msgs[i]));
        DOCTEST_CHECK(int(game::current_state.message_count[i]) == int(expected_n_msgs[i]));
    }
    DOCTEST_CHECK(game::current_state.history_metadata == expected_history);

    std::vector<uint8_t> payload_roundtrip(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t payload_roundtrip_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload_roundtrip.data(), (uint32_t)payload_roundtrip.size());
    DOCTEST_CHECK(payload_roundtrip_len == next_payload_len);
    DOCTEST_CHECK(std::memcmp(payload_roundtrip.data(), next_payload.data(), next_payload_len) == 0);
}

DOCTEST_TEST_CASE("snapshot baseline owns a copy of the latest snapshot") {
    Scoped_Netmox_Roundtrip_State_ scope;
    uint8_t source[] = {1, 2, 3};
    NETMOX::Store_Snapshot_Baseline(game::current_game, source);
    source[0] = 4;
    const auto& baseline = NETMOX::network_session.snapshot_baseline;
    DOCTEST_CHECK((baseline == std::vector<uint8_t>{1, 2, 3}));

    NETMOX::Store_Snapshot_Baseline(game::current_game, std::span(source).first(1));
    DOCTEST_CHECK((baseline == std::vector<uint8_t>{4}));
}

DOCTEST_TEST_CASE("snapshot differences round trip growing and shrinking state") {
    const std::array<int, 11> lengths = {1, 2, 8, 9, 10, 243, 244, 245, 488, 489, 1024};
    for (int base_size : lengths) {
        for (int next_size : lengths) {
            DOCTEST_CAPTURE(base_size);
            DOCTEST_CAPTURE(next_size);
            std::vector<uint8_t> baseline(base_size, 0x42);

            for (int pattern = 0; pattern < 3; ++pattern) {
                DOCTEST_CAPTURE(pattern);
                std::vector<uint8_t> next(next_size, 0x42);
                for (int i = 0; i < next_size; ++i) {
                    if (pattern == 1 || (pattern == 2 && i % 3 == 0)) {
                        next[i] = 0x73;
                    }
                }
                std::vector<uint8_t> diff(next_size * 2 + 1);
                const int diff_size = NETMOX::Make_Difference_Buffer(game::current_game,
                    baseline, next.data(), next_size, diff.data(), static_cast<int>(diff.size()));
                DOCTEST_REQUIRE(diff_size > 0);
                DOCTEST_REQUIRE(diff_size <= static_cast<int>(diff.size()));
                DOCTEST_CHECK(diff[diff_size - 1] == 0xFF);

                std::vector<uint8_t> decoded(next_size);
                DOCTEST_REQUIRE(NETMOX::Decode_Difference_Buffer(game::current_game, baseline, decoded.data(), next_size, diff.data(), diff_size) == next_size);
                DOCTEST_CHECK(decoded == next);
                DOCTEST_CHECK(baseline == std::vector<uint8_t>(base_size, 0x42));
            }
        }
    }
}

DOCTEST_TEST_CASE("snapshot difference decoder accepts legacy copy and literal runs") {
    std::array<uint8_t, 6> baseline = {1, 2, 3, 4, 5, 6};
    std::array<uint8_t, 6> diff = {2, 0xF7, 7, 8, 2, 0xFF};
    std::array<uint8_t, 6> decoded = {};
    const std::array<uint8_t, 6> expected = {1, 2, 7, 8, 5, 6};

    DOCTEST_REQUIRE(NETMOX::Decode_Difference_Buffer(game::current_game, baseline, decoded.data(), static_cast<int>(decoded.size()), diff.data(), static_cast<int>(diff.size())) == static_cast<int>(expected.size()));
    DOCTEST_CHECK(decoded == expected);
}

DOCTEST_TEST_CASE("broadcast snapshot encode suppresses live network updates while serializing") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();

    MOX::game_type = 3;
    NETMOX::net.is_network_active = 1;
    NETMOX::net.sync_state = NET_SYNC_STATE_READY;
    g_net_update_hook_invocations = 0;
    netcode::g_net_update_hook = &Snapshot_Encode_Mutation_Hook_;

    std::vector<uint8_t> payload(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const int32_t expected_bc = game::current_state.players[1].bc;
    const uint32_t payload_len = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), (uint32_t)payload.size());

    DOCTEST_CHECK(payload_len > 0);
    DOCTEST_CHECK(g_net_update_hook_invocations == 0);
    DOCTEST_CHECK((game::current_state.players[1].bc == expected_bc));

    netcode::g_net_update_hook = nullptr;
}

DOCTEST_TEST_CASE("client snapshots retain host creation allowances regardless of local player") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    auto& state = game::current_state;
    entity_allocation::Refresh_Ships(state, game::id_player{0}, state.stardate, 2);
    const auto expected = state.creation_budget;
    const auto count = state.ship_slots.size();
    std::vector<uint8_t> payload(Broadcast_Game_Data_Snapshot_Max_Bytes_());
    const uint32_t size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), payload.size());
    MOX::local_player = game::id_player{2};
    state.creation_budget.ships.fill(0);
    DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, payload.data(), size, 1) == 1);
    DOCTEST_CHECK(state.ship_slots.size() == count);
    DOCTEST_CHECK(state.creation_budget.ships == expected.ships);
    DOCTEST_CHECK(state.creation_budget.nonplayer_ships == expected.nonplayer_ships);
    DOCTEST_CHECK(state.creation_budget.peer == game::id_player{2});
}

DOCTEST_TEST_CASE("peer orders encode, validate and commit without binding a live world") {
    Scoped_Netmox_Roundtrip_State_ scope;
    const auto updates_before = TEST_NETMOX_UI::mox_update_count;
    Prepare_Ship_Orders_State_();
    constexpr game::id_player sender{1};
    const auto& live = game::current_state;
    const auto live_before = std::make_unique<game::s_game_state>(live);
    auto source = std::make_unique<game::s_game_state>(live);
    auto receiver = std::make_unique<game::s_game_state>(live);
    ++source->stardate;
    receiver->stardate = source->stardate;
    source->players[sender.id].bc = 512;
    source->next_star_id = receiver->next_star_id = 90000;
    const auto stagepoint = game::Create_Star(*source);
    DOCTEST_REQUIRE(stagepoint);
    DOCTEST_REQUIRE(game::Create_Star(*receiver) == stagepoint);
    DOCTEST_CHECK_FALSE(live.stars.contains(*stagepoint));
    source->players[sender.id].offensive_stagepoint = *stagepoint;
    source->colonies.at(game::id_colony{0}).production_spent = 29;
    constexpr game::id_star location{0};
    source->stars.at(location).ignore_combat_ships.set(sender);
    source->stars.at(location).officer_id[sender.id] = game::id_leader{7};
    strlcpy(source->stars.at(location).name, "Sender name", sizeof(s_star_data::name));
    const bool send_name = source->stars.at(location).colonize_player == factions::From_Player(sender);
    constexpr game::id_ship ordered{0}, other{1};
    source->ships.at(ordered).status = 4;
    std::swap(receiver->ship_slots[0], receiver->ship_slots[1]);
    receiver->leaders[3].employer = sender;
    receiver->leaders[3].status = 0;
    source->leaders[3].xp = 65;
    std::array<uint8_t, MAX_LEADERS> deassignments{};
    deassignments[3] = 1;
    std::vector<uint8_t> bytes(65536);
    NETPROTO::Packet_Writer_ writer(bytes.data(), bytes.size(), "test orders overflow");
    DOCTEST_REQUIRE(NETMOX::Write_Game_Orders(*source, sender, writer, deassignments));
    // Old receivers use the signed low byte even though the field is four bytes.
    constexpr size_t officer_offset = 4 + 1 + NETPROTO::PLAYER_BYTES + 2 + 4 + 19;
    DOCTEST_REQUIRE(writer.Length() > officer_offset + 3);
    DOCTEST_CHECK(bytes[officer_offset] == 7);
    bytes[officer_offset + 1] = 1;
    const auto receiver_before = std::make_unique<game::s_game_state>(*receiver);
    std::string diagnostic;
    DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(live, sender, bytes.data(), writer.Length(), &diagnostic));
    DOCTEST_CHECK_FALSE(NETMOX::Apply_Game_Orders(*receiver, game::id_player{2}, bytes.data(), writer.Length(), &diagnostic));
    DOCTEST_CHECK_FALSE(NETMOX::Apply_Game_Orders(*receiver, sender, bytes.data(), writer.Length() - 1, &diagnostic));
    DOCTEST_REQUIRE(NETMOX::Validate_Game_Orders(*receiver, sender, bytes.data(), writer.Length(), &diagnostic));
    DOCTEST_CHECK(*receiver == *receiver_before);
    DOCTEST_REQUIRE(NETMOX::Apply_Game_Orders(*receiver, sender, bytes.data(), writer.Length(), &diagnostic));
    DOCTEST_CHECK(receiver->players[sender.id].bc == 512);
    DOCTEST_CHECK(receiver->players[sender.id].offensive_stagepoint == *stagepoint);
    DOCTEST_CHECK(receiver->colonies.at(game::id_colony{0}).production_spent == 29);
    DOCTEST_CHECK(receiver->stars.at(location).ignore_combat_ships.test(sender));
    DOCTEST_CHECK(receiver->stars.at(location).officer_id[sender.id] == game::id_leader{7});
    DOCTEST_CHECK(std::string_view(receiver->stars.at(location).name) == (send_name ? "Sender name" : "Jacob"));
    DOCTEST_CHECK(receiver->ship_slots[1] == ordered);
    DOCTEST_CHECK(receiver->ships.at(ordered).status == 4);
    DOCTEST_CHECK(receiver->ship_slots[0] == other);
    DOCTEST_CHECK(receiver->ships.at(other) == receiver_before->ships.at(other));
    DOCTEST_CHECK(receiver->leaders[3].employer == game::NO_PLAYER);
    DOCTEST_CHECK(receiver->leaders[3].xp == 65);
    DOCTEST_CHECK(live == *live_before);
    DOCTEST_CHECK(TEST_NETMOX_UI::mox_update_count == updates_before);
}

DOCTEST_TEST_CASE("independent reserved ship orders merge without aliasing either colony queue") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    auto& state = game::current_state;
    state.creation_budget = {};
    ship_slots::Resize(state, 0);
    for (int i = 0; i < 2; ++i) {
        test_colonies::Record(i).producing[0] = COLONY_PRODUCTION_NONE;
    }
    state.creation_budget.enabled = true;
    state.creation_budget.peer = game::id_player{0};
    state.creation_budget.ship_id_floor = state.next_ship_id;
    state.creation_budget.ships[1] = state.creation_budget.ships[2] = 1;
    const auto base = std::make_unique<game::s_game_state>(state);
    std::array<std::vector<uint8_t>, 2> orders;
    std::array<game::id_ship, 2> keys;
    for (uint32_t peer = 1; peer <= 2; ++peer) {
        state = *base;
        state.creation_budget.peer = game::id_player{peer};
        s_ship_data ship{};
        ship.id = ship_slots::Allocate_Key(state, {});
        keys[peer - 1] = ship.id;
        ship.owner = game::owner_slot{static_cast<int32_t>(peer)};
        ship.status = 6;
        ship.position.Set({game::e_ship_location::at_star, game::id_star{0}});
        ship_slots::Grow(state, 1);
        ship_slots::Put(state, 0, ship);
        test_colonies::Record(peer - 1).producing[0] = game::Queued_Ship_Product(ship.id);
        orders[peer - 1] = Ship_Orders_(peer, {static_cast<int16_t>(peer - 1)}, {0});
    }
    state = *base;
    std::string diagnostic;
    for (uint32_t peer = 1; peer <= 2; ++peer) {
        auto& packet = orders[peer - 1];
        DOCTEST_REQUIRE(NETMOX::Validate_Game_Orders(game::current_state, packet.data(), packet.size(), &diagnostic));
        DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(game::current_game, packet.data(), packet.size(), game::id_player{peer}));
    }
    DOCTEST_CHECK(keys[0] != keys[1]);
    DOCTEST_CHECK(test_colonies::Record(0).producing[0] == game::Queued_Ship_Product(keys[0]));
    DOCTEST_CHECK(test_colonies::Record(1).producing[0] == game::Queued_Ship_Product(keys[1]));
    DOCTEST_CHECK(state.ships.at(keys[0]).owner == game::owner_slot{1});
    DOCTEST_CHECK(state.ships.at(keys[1]).owner == game::owner_slot{2});
    DOCTEST_CHECK(BUILD_QUEUE::Validate_Queued_Ships(&state, &diagnostic));
}

DOCTEST_TEST_CASE("ship slot collisions are rejected before any orders mutate host state") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    auto& state = game::current_state;
    int target = 0, sender = 2;
    DOCTEST_SUBCASE("existing foreign ship") {}
    DOCTEST_SUBCASE("retired foreign identity") {
        ship_slots::Grow(state, 3);
        auto retired = ship_slots::Vacant(game::owner_slot{2});
        retired.id = game::id_ship{2};
        ship_slots::Put(state, 2, retired);
        target = 2;
        sender = 1;
    }
    const int colony_idx = sender - 1;
    const auto before = std::make_unique<game::s_game_state>(state);
    auto& ship = ship_slots::At(state, target);
    test_colonies::Record(colony_idx).producing[0] = game::Queued_Ship_Product(ship.id);
    ship.owner = game::owner_slot{sender};
    ship.status = 6;
    auto orders = Ship_Orders_(sender, {static_cast<int16_t>(colony_idx)}, {static_cast<int16_t>(target)});
    state = *before;
    std::string diagnostic;
    DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, orders.data(), orders.size(), &diagnostic));
    DOCTEST_CHECK(diagnostic.find("collision") != std::string::npos);
    DOCTEST_CHECK_FALSE(NETMOX::Try_Decode_Game_Orders(game::current_game, orders.data(), orders.size(), &diagnostic));
    DOCTEST_CHECK(state == *before);
}

DOCTEST_TEST_CASE("queued ship orders require a live unique owned construction record at the colony star") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    std::string diagnostic;
    DOCTEST_SUBCASE("valid refit") {
        ship_slots::At(game::current_state, 0).status = 4;
        const auto orders = Ship_Orders_(1, {0}, {0});
        DOCTEST_CHECK(NETMOX::Validate_Game_Orders(game::current_state, orders.data(), orders.size(), &diagnostic));
        return;
    }
    DOCTEST_SUBCASE("missing ship") {
        const auto orders = Ship_Orders_(1, {0}, {});
        DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, orders.data(), orders.size(), &diagnostic));
        return;
    }
    DOCTEST_SUBCASE("already completed ship") { ship_slots::At(game::current_state, 0).status = 0; }
    DOCTEST_SUBCASE("wrong location") {
        test_stars::Resize(2);
        ship_slots::At(game::current_state, 0).position.Set({game::e_ship_location::at_star, game::id_star{1}});
    }
    DOCTEST_SUBCASE("out of range queue reference") { test_colonies::Record(0).producing[0] = INT16_MIN; }
    DOCTEST_SUBCASE("duplicate queue reference") { test_colonies::Record(0).producing[1] = test_colonies::Record(0).producing[0]; }
    const auto orders = Ship_Orders_(1, {0}, {0});
    DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, orders.data(), orders.size(), &diagnostic));
    DOCTEST_CHECK_FALSE(diagnostic.empty());
    DOCTEST_CHECK(diagnostic.find("Tom - Jacob IV") != std::string::npos);
}

DOCTEST_TEST_CASE("overlapping ship diagnostics identify both colonies without changing their records") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    auto& world = game::current_state;
    test_colonies::Record(1).owner = game::id_player{1};
    test_colonies::Record(1).producing[0] = test_colonies::Record(0).producing[0];
    const auto before = std::make_unique<game::s_game_state>(world);
    std::string diagnostic;
    DOCTEST_CHECK_FALSE(BUILD_QUEUE::Validate_Queued_Ships(&world, &diagnostic));
    DOCTEST_CHECK(diagnostic.find("Tom - Jacob IV") != std::string::npos);
    DOCTEST_CHECK(diagnostic.find("Tom - Jacob II") != std::string::npos);
    DOCTEST_CHECK(diagnostic.find("same ship build") != std::string::npos);
    DOCTEST_CHECK(world == *before);
}

DOCTEST_TEST_CASE("ship warning labels bound unterminated saved names") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    auto& world = game::current_state;
    memset(world.players[1].name, 'T', sizeof(world.players[1].name));
    memset(test_stars::Record(0).name, 'J', sizeof(test_stars::Record(0).name));
    test_colonies::Record(0).producing[1] = test_colonies::Record(0).producing[0];
    std::string diagnostic;
    DOCTEST_CHECK_FALSE(BUILD_QUEUE::Validate_Queued_Ships(&world, &diagnostic));
    DOCTEST_CHECK(diagnostic.find(std::string(20, 'T') + " - " + std::string(15, 'J') + " IV") != std::string::npos);
}

DOCTEST_TEST_CASE("game orders preflight rejects truncated and duplicate records without mutation") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    const auto orders = Ship_Orders_(1, {0}, {0});
    std::string diagnostic;
    for (uint32_t length : {0u, 4u, 5u, static_cast<uint32_t>(5 + sizeof(s_player)),
                            static_cast<uint32_t>(orders.size() - 1)}) {
        DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, orders.data(), length, &diagnostic));
        DOCTEST_CHECK_FALSE(diagnostic.empty());
    }
    const auto duplicate_ships = Ship_Orders_(1, {0}, {0, 0});
    DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, duplicate_ships.data(), duplicate_ships.size(), &diagnostic));
    const auto duplicate_colonies = Ship_Orders_(1, {0, 0}, {0});
    DOCTEST_CHECK_FALSE(NETMOX::Validate_Game_Orders(game::current_state, duplicate_colonies.data(), duplicate_colonies.size(), &diagnostic));
    DOCTEST_CHECK(ship_slots::At(game::current_state, 0).status == 6);
    DOCTEST_CHECK(test_colonies::Record(0).producing[0] == game::Queued_Ship_Product(game::id_ship{0}));
}

DOCTEST_TEST_CASE("only live peer-order entry points service the game, including each committed colony") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Prepare_Ship_Orders_State_();
    auto& world = game::current_state;
    constexpr game::id_player sender{1};
    MOX::local_player = sender;
    world.colonies.at(game::id_colony{1}).owner = sender;
    world.ships.at(game::id_ship{1}).owner = factions::From_Player(sender);
    world.colonies.at(game::id_colony{0}).production_spent = 10;
    world.colonies.at(game::id_colony{1}).production_spent = 20;
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    NETMOX::Clear_Leader_Deassignments();

    const auto before = TEST_NETMOX_UI::mox_update_count;
    std::vector<uint8_t> bytes(65536);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test game orders overflow");
    DOCTEST_REQUIRE(NETMOX::Write_Game_Orders(world, sender, writer));
    bytes.resize(writer.Length());
    DOCTEST_CHECK(TEST_NETMOX_UI::mox_update_count == before);

    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;
    DOCTEST_REQUIRE(g_game_orders_payload == bytes);
    // Player, star, colony, and ship sections, plus the pre-send update.
    const auto after_send = TEST_NETMOX_UI::mox_update_count;
    DOCTEST_CHECK(after_send - before == 5);

    DOCTEST_REQUIRE(NETMOX::Apply_Game_Orders(world, sender, bytes.data(), bytes.size(), nullptr));
    DOCTEST_CHECK(TEST_NETMOX_UI::mox_update_count == after_send);
    DOCTEST_CHECK_FALSE(NETMOX::Decode_Game_Orders(game::current_game, bytes.data(), bytes.size() - 1, sender));
    DOCTEST_CHECK(TEST_NETMOX_UI::mox_update_count == after_send);

    world.colonies.at(game::id_colony{0}).production_spent = 0;
    world.colonies.at(game::id_colony{1}).production_spent = 0;
    DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(game::current_game, bytes.data(), bytes.size(), sender));
    // Five section boundaries and one update per colony.
    DOCTEST_CHECK(TEST_NETMOX_UI::mox_update_count - after_send == 7);
    DOCTEST_CHECK((world.colonies.at(game::id_colony{0}).production_spent == 10));
    DOCTEST_CHECK((world.colonies.at(game::id_colony{1}).production_spent == 20));
}

DOCTEST_TEST_CASE("game orders preserve expanded freight storage") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();

    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    test_stars::Resize(0);
    ship_slots::Resize(game::current_state, 0);
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;

    SETTLER::max_pop_freighted = MAX_FREIGHTED_SETTLERS;
    s_player* player = &game::current_state.players.at(MOX::local_player.id);
    player->settlers_freighted = MAX_FREIGHTED_SETTLERS;
    const s_settler_info freight{.destination = game::id_planet{70000}, .race = 2, .eta = 3};
    player->settlers[MAX_FREIGHTED_SETTLERS - 1] = freight;

    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;

    DOCTEST_REQUIRE(!g_game_orders_payload.empty());

    player->settlers_freighted = 0;
    std::memset(player->settlers, 0, sizeof(player->settlers));

    DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(
        game::current_game, g_game_orders_payload.data(),
        static_cast<uint32_t>(g_game_orders_payload.size()), game::id_player{1}));

    DOCTEST_CHECK(player->settlers_freighted == MAX_FREIGHTED_SETTLERS);
    DOCTEST_CHECK(
        player->settlers[MAX_FREIGHTED_SETTLERS - 1] == freight);
}

DOCTEST_TEST_CASE("game orders preserve the advanced XP of a deassigned leader") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();

    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    test_stars::Resize(0);
    ship_slots::Resize(game::current_state, 0);
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;

    constexpr int16_t leader_idx = 4;
    auto& leader = game::current_state.leaders.at(leader_idx);
    leader.id = game::id_leader{leader_idx};
    leader.employer = game::id_player{1};
    leader.status = 0;
    leader.xp = 59;

    NETMOX::Mark_Leader_Deassigned(leader_idx);
    leader.xp = 60;
    NETMOX::Ditch_Leader(game::current_state, leader.id);

    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;

    DOCTEST_REQUIRE(!g_game_orders_payload.empty());

    leader.employer = game::id_player{1};
    leader.status = 0;
    leader.xp = 59;

    DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(
        game::current_game, g_game_orders_payload.data(),
        static_cast<uint32_t>(g_game_orders_payload.size()), game::id_player{1}));

    DOCTEST_CHECK(leader.xp == 60);
    DOCTEST_CHECK(leader.id == game::id_leader{leader_idx});
    DOCTEST_CHECK(leader.employer == game::NO_PLAYER);
    DOCTEST_CHECK(leader.status == -1);
}

DOCTEST_TEST_CASE("rejected game orders do not apply earlier sections") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    ship_slots::Resize(game::current_state, 0);
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;

    auto& state = game::current_state;
    constexpr game::id_colony valid{70000};
    constexpr game::id_colony conflicting{70001};
    const auto first = game::Create_Planet(state, {.colony_id = valid});
    const auto second = game::Create_Planet(state, {.colony_id = conflicting});
    DOCTEST_REQUIRE((first && second));
    test_colonies::Set(valid.id, {.owner = 1, .planet_id = *first});
    test_colonies::Set(conflicting.id, {.owner = 1, .planet_id = *second});
    game::current_state.players[1].bc = 800;
    test_stars::Record(0).ignore_colony_ships |= game::player_bitmap::From_Byte(2);

    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;
    DOCTEST_REQUIRE(!g_game_orders_payload.empty());

    for (int mode = 0; mode < 3; ++mode) {
        DOCTEST_CAPTURE(mode);
        state.colonies.erase(valid);
        state.colonies.erase(conflicting);
        state.planets.at(*first).colony_id = game::NO_COLONY;
        state.planets.at(*second).colony_id = game::NO_COLONY;
        state.colony_reservations[2] = mode == 0 ? std::vector{conflicting} : std::vector<game::id_colony>{};
        state.next_colony_id = 70000;
        game::current_state.players[1].bc = 17;
        test_stars::Record(0).ignore_colony_ships &= game::player_bitmap::From_Byte(~2);
        const auto before = state;
        const auto bytes = static_cast<uint32_t>(g_game_orders_payload.size());
        DOCTEST_CHECK_FALSE(NETMOX::Decode_Game_Orders(game::current_game, g_game_orders_payload.data(),
            mode == 1 ? bytes - 1 : bytes, game::id_player{mode == 2 ? 2u : 1u}));
        DOCTEST_CHECK(state == before);
        DOCTEST_CHECK((game::current_state.players[1].bc == 17));
        DOCTEST_CHECK_FALSE(test_stars::Record(0).ignore_colony_ships.test(game::id_player{1}));
    }
}

DOCTEST_TEST_CASE("game orders require both ship identity and a valid wide destination") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    ship_slots::Resize(game::current_state, 1);
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    auto& state = game::current_state;
    state.next_star_id = 90000;
    const auto destination = *game::Create_Star(state);
    const auto ship_key = test_ships::Rows(state)[0].id;
    for (int mode = 0; mode < 3; ++mode) {
        DOCTEST_CAPTURE(mode);
        const auto key = mode == 1 ? game::id_star{90001} : destination;
        test_ships::Rows(state).Set_Key_At_Row(0, mode == 2 ? game::NO_SHIP : ship_key);
        test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(1);
        test_ships::Rows(game::current_state)[0].status = 1;
        test_ships::Rows(game::current_state)[0].position.Set({game::e_ship_location::in_flight, key});
        game::current_state.players[1].bc = 800;
        g_game_orders_payload.clear();
        netcode::g_net_send_hook = &Capture_Game_Orders_;
        NETMOX::Send_Game_Orders(game::current_game);
        netcode::g_net_send_hook = nullptr;
        DOCTEST_REQUIRE(!g_game_orders_payload.empty());
        test_ships::Rows(state).Set_Key_At_Row(0, ship_key);
        test_ships::Rows(game::current_state)[0].position.Set({game::e_ship_location::at_star, game::id_star{0}});
        game::current_state.players[1].bc = 17;
        const auto before = state;
        const bool decoded = NETMOX::Decode_Game_Orders(game::current_game, g_game_orders_payload.data(),
            static_cast<uint32_t>(g_game_orders_payload.size()), game::id_player{1});
        if (mode == 0) {
            DOCTEST_CHECK(decoded);
            DOCTEST_CHECK(test_ships::Rows(game::current_state)[0].position.star_id == destination);
        } else {
            DOCTEST_CHECK_FALSE(decoded);
            DOCTEST_CHECK(state == before);
            DOCTEST_CHECK(test_ships::Rows(game::current_state)[0].position.star_id == game::id_star{0});
            DOCTEST_CHECK((game::current_state.players[1].bc == 17));
        }
    }
}

DOCTEST_TEST_CASE("orders reconcile a collision between peer ship rows by stable key") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    auto& state = game::current_state;
    ship_slots::Resize(state, 1);
    state.next_ship_id = 90002;
    const game::id_ship host_ship{90000};
    const game::id_ship peer_ship{90001};
    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(1);
    test_ships::Rows(game::current_state)[0].status = 4;
    test_ships::Rows(game::current_state).Set_Key_At_Row(0, peer_ship);
    auto& queue = state.colonies.at(game::id_colony{1});
    DOCTEST_REQUIRE(legacy_world::Encode_Player_Slot(queue.owner) == 1);
    queue.producing[0] = game::Queued_Ship_Product(peer_ship);
    queue.just_produced = game::Queued_Ship_Product(peer_ship);
    test_ships::Rows(state)[0].position.Set({game::e_ship_location::at_star, state.planets.at(queue.planet_id).star_id});
    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;
    DOCTEST_REQUIRE(!g_game_orders_payload.empty());

    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state).Set_Key_At_Row(0, host_ship);
    const auto bytes = static_cast<uint32_t>(g_game_orders_payload.size());
    DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(game::current_game, g_game_orders_payload.data(), bytes, game::id_player{1}));
    DOCTEST_CHECK(state.ship_slots.size() == 2);
    DOCTEST_CHECK(test_ships::Rows(game::current_state)[0].id == host_ship);
    DOCTEST_CHECK(test_ships::Rows(game::current_state)[1].id == peer_ship);
    DOCTEST_CHECK(game::Queued_Ship_Key(state.colonies.at(game::id_colony{1}).producing[0]) == peer_ship);
    DOCTEST_CHECK(game::Queued_Ship_Key(state.colonies.at(game::id_colony{1}).just_produced) == peer_ship);
    DOCTEST_REQUIRE(NETMOX::Decode_Game_Orders(game::current_game, g_game_orders_payload.data(), bytes, game::id_player{1}));
    DOCTEST_CHECK(state.ship_slots.size() == 2);
    DOCTEST_CHECK(test_ships::Rows(game::current_state)[1].id == peer_ship);
}

DOCTEST_TEST_CASE("compact snapshots scale with records, preserve ordering, and bind allowances to the guest") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    auto& state = game::current_state;
    entity_allocation::Refresh_Ships(state, game::id_player{0}, state.stardate, 2);
    std::array<size_t, MAX_PLAYERS> demand{};
    entity_allocation::Refresh_Colonies(state, game::id_player{0}, state.stardate, demand);
    std::vector<uint8_t> bytes(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
    const auto small_size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, bytes.data(), bytes.size());
    DOCTEST_CHECK(small_size < MAX_SHIPS * SERIAL::SHIP_PACKET_BYTES / 2);
    ship_slots::Grow(state, MAX_SHIPS);
    const auto size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, bytes.data(), bytes.size());
    DOCTEST_CHECK(size == small_size);
    bytes.resize(size);
    const auto ships_offset = Snapshot_Ships_Offset_(bytes);
    SERIAL::Reader_ ships(bytes.data() + ships_offset, bytes.size() - ships_offset, "compact ships underflow", true);
    DOCTEST_CHECK(ships.Read_Uint16() == MAX_SHIPS);
    DOCTEST_CHECK(ships.Read_Uint32() == state.next_ship_id);
    DOCTEST_CHECK(ships.Read_Uint16() == state.ships.size());
    const auto expected = std::make_unique<game::s_game_state>(state);
    DOCTEST_SUBCASE("restore the host projection without materializing vacancies") {
        MOX::local_player = game::id_player{2};
        state = {};
        DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
        DOCTEST_CHECK(state.ships == expected->ships);
        DOCTEST_CHECK(state.ship_slots == expected->ship_slots);
        DOCTEST_CHECK(state.creation_budget.ships == expected->creation_budget.ships);
        DOCTEST_CHECK(state.creation_budget.colonies == expected->creation_budget.colonies);
        DOCTEST_CHECK(state.creation_budget.peer == game::id_player{2});
        DOCTEST_CHECK(state.colony_reservations[0].empty());
        DOCTEST_CHECK(ship_slots::First_Available_Reservation(state, game::owner_slot{2}) == 7);
    }
    DOCTEST_SUBCASE("reject more records than projected slots") {
        bytes[ships_offset + 6] = 0xff;
        bytes[ships_offset + 7] = 0xff;
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
    }
    DOCTEST_SUBCASE("reject repeated row positions") {
        const auto second = ships_offset + 8 + sizeof(uint16_t) + SERIAL::SHIP_PACKET_BYTES;
        bytes[second] = bytes[ships_offset + 8];
        bytes[second + 1] = bytes[ships_offset + 9];
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
    }
    DOCTEST_SUBCASE("reject a record outside the projection") {
        bytes[ships_offset + 8] = 0xff;
        bytes[ships_offset + 9] = 0xff;
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
    }
    DOCTEST_SUBCASE("reject vacant records disguised as real ships") {
        const auto key = ships_offset + 8 + sizeof(uint16_t) + SERIAL::SHIP_RECORD_BYTES;
        std::fill_n(bytes.begin() + key, sizeof(uint32_t), 0xff);
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
    }
    DOCTEST_SUBCASE("reject overcommitted creation allowances") {
        const auto credit = bytes.size() - SERIAL::CREATION_ALLOWANCES_BYTES + 1 + 2 * sizeof(uint32_t);
        bytes[credit] = bytes[credit + 1] = 0xff;
        DOCTEST_CHECK_THROWS(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, bytes.data(), bytes.size(), 1));
    }
}

DOCTEST_TEST_CASE("online orders admit only current-lane creations within host-issued allowances") {
    Scoped_Netmox_Roundtrip_State_ scope;
    Fill_Netmox_Roundtrip_State_();
    auto& state = game::current_state;
    MOX::game_type = 3;
    MOX::local_player = game::id_player{1};
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    ship_slots::Resize(state, 0);
    for (auto& [key, colony] : state.colonies) {
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.just_produced = COLONY_PRODUCTION_NONE;
    }
    const auto site = game::Create_Planet(state, {.star_id = game::id_star{0}});
    DOCTEST_REQUIRE(site.has_value());
    state.stars.at(game::id_star{0}).orbit_planet_ids[4] = *site;
    state.stars.at(game::id_star{0}).colonize_player = game::owner_slot{1};
    state.next_ship_id = 90000;
    state.next_colony_id = 80000;
    state.creation_budget.enabled = true;
    state.creation_budget.peer = game::id_player{0};
    state.creation_budget.ship_id_floor = state.next_ship_id;
    state.creation_budget.colony_id_floor = state.next_colony_id;
    state.creation_budget.ships[1] = 2;
    state.creation_budget.colonies[1] = 1;
    const auto host = std::make_unique<game::s_game_state>(state);
    state.creation_budget.peer = game::id_player{1};
    auto ship_key = ship_slots::Allocate_Key(state, {});
    s_ship_data ship{};
    ship.id = ship_key;
    ship.owner = game::owner_slot{1};
    ship.status = 4;
    ship.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship_slots::Grow(state, 1);
    ship_slots::Put(state, 0, ship);
    const auto colony = game::Create_Colony(state, {.owner = game::id_player{1}, .planet_id = *site});
    DOCTEST_REQUIRE(colony.has_value());
    state.planets.at(*site).colony_id = *colony;
    state.colonies.at(*colony).producing[0] = game::Queued_Ship_Product(ship_key);
    bool valid = true;
    bool replaces_retired = false;
    DOCTEST_SUBCASE("valid creations and repeated packets consume credits only once") {}
    DOCTEST_SUBCASE("a new ship cannot use another player's identity lane") {
        ship_key = game::id_ship{90000};
        ship.id = ship_key;
        ship_slots::Put(state, 0, ship);
        state.colonies.at(*colony).producing[0] = game::Queued_Ship_Product(ship_key);
        valid = false;
    }
    DOCTEST_SUBCASE("a new colony cannot use another player's identity lane") {
        auto moved = state.colonies.at(*colony);
        state.colonies.erase(*colony);
        moved.id = game::id_colony{80000};
        state.colonies.emplace(moved.id, moved);
        state.planets.at(*site).colony_id = moved.id;
        valid = false;
    }
    g_game_orders_payload.clear();
    netcode::g_net_send_hook = &Capture_Game_Orders_;
    NETMOX::Send_Game_Orders(game::current_game);
    netcode::g_net_send_hook = nullptr;
    DOCTEST_REQUIRE(!g_game_orders_payload.empty());
    state = *host;
    DOCTEST_SUBCASE("scrapping an existing hull can fund its replacement with zero remaining credit") {
        const auto creation = state.creation_budget;
        state.creation_budget.enabled = false;
        ship_slots::Grow(state, 1);
        auto old = ship;
        old.id = game::id_ship{1};
        ship_slots::Put(state, 0, old);
        state.creation_budget = creation;
        state.creation_budget.ships[1] = 0;
        replaces_retired = true;
    }
    DOCTEST_SUBCASE("ship creation cannot exceed the host's allowance") {
        state.creation_budget.ships[1] = 0;
        valid = false;
    }
    DOCTEST_SUBCASE("colony creation cannot exceed the host's allowance") {
        state.creation_budget.colonies[1] = 0;
        valid = false;
    }
    DOCTEST_SUBCASE("a matching ship lane does not admit identities older than the issued floor") {
        state.next_ship_id = 90032;
        state.creation_budget.ship_id_floor = 90016;
        valid = false;
    }
    DOCTEST_SUBCASE("a matching colony lane does not admit identities older than the issued floor") {
        state.next_colony_id = 80032;
        state.creation_budget.colony_id_floor = 80016;
        valid = false;
    }
    DOCTEST_SUBCASE("an old turn packet cannot spend a later turn's credits") {
        ++game::current_state.stardate;
        valid = false;
    }
    DOCTEST_SUBCASE("colonization priority is independent of the creation allowance") {
        state.stars.at(game::id_star{0}).colonize_player = game::owner_slot{2};
        valid = false;
    }
    const auto before = std::make_unique<game::s_game_state>(state);
    const auto decode = [&]() {
        return NETMOX::Decode_Game_Orders(game::current_game, g_game_orders_payload.data(), g_game_orders_payload.size(), game::id_player{1});
    };
    DOCTEST_CHECK(decode() == valid);
    if (valid) {
        DOCTEST_CHECK(state.creation_budget.ships[1] == (replaces_retired ? 0 : 1));
        DOCTEST_CHECK(state.creation_budget.colonies[1] == 0);
        DOCTEST_CHECK(state.ships.contains(ship_key));
        DOCTEST_CHECK(state.colonies.contains(*colony));
        const auto accepted = std::make_unique<game::s_game_state>(state);
        DOCTEST_REQUIRE(decode());
        DOCTEST_CHECK(state == *accepted);
    } else DOCTEST_CHECK(state == *before);
}

DOCTEST_TEST_CASE("combat colony records retain refit keys across row collisions and missing participants") {
    const game::id_ship queued{90000}, absent{90001}, unrelated{90002};
    auto sender_storage = std::make_unique<game::s_game_state>();
    auto& sender = *sender_storage;
    ship_slots::Resize(sender, 2);
    test_ships::Rows(sender).resize(2);
    test_ships::Rows(sender).Replace_Row(0, s_ship_data{.id = queued});
    test_ships::Rows(sender).Replace_Row(1, s_ship_data{.id = absent});
    s_colony colony{};
    colony.id = game::id_colony{70000};
    colony.producing[0] = game::Queued_Ship_Product(queued);
    colony.producing[1] = game::Queued_Ship_Product(absent);
    colony.producing[2] = BUILDING_MARINE_BARRACKS;
    colony.just_produced = game::Queued_Ship_Product(queued);
    for (uint32_t i = 0; i < std::size(colony.pop); ++i) {
        colony.pop[i] = SERIAL::Decode_Colony_Pop(0xBEEF0000u + i * 57);
    }

    std::array<uint8_t, SERIAL::COLONY_PACKET_FIELDS_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "combat colony test overflow");
    SERIAL::Write_Colony_Packet_Fields(writer, sender, colony);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());

    s_colony decoded{};
    SERIAL::Reader_ truncated(bytes.data(), bytes.size() - 1, "combat colony test underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Colony_Packet_With_Id(truncated, decoded, colony.id));
    DOCTEST_CHECK(decoded == s_colony{});
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "combat colony test underflow", true);
    DOCTEST_REQUIRE(SERIAL::Read_Colony_Packet_With_Id(reader, decoded, colony.id));
    DOCTEST_CHECK(reader.Remaining() == 0);
    DOCTEST_CHECK(game::Queued_Ship_Key(decoded.producing[0]) == queued);
    DOCTEST_CHECK(game::Queued_Ship_Key(decoded.producing[1]) == absent);
    DOCTEST_CHECK(decoded.producing[2] == BUILDING_MARINE_BARRACKS);
    DOCTEST_CHECK(game::Queued_Ship_Key(decoded.just_produced) == queued);
    DOCTEST_CHECK(std::ranges::equal(decoded.pop, colony.pop));

    auto receiver_storage = std::make_unique<game::s_game_state>();
    auto& receiver = *receiver_storage;
    ship_slots::Resize(receiver, 2);
    test_ships::Rows(receiver).resize(2);
    test_ships::Rows(receiver).Replace_Row(0, s_ship_data{.id = unrelated});
    test_ships::Rows(receiver).Replace_Row(1, s_ship_data{.id = queued});
    DOCTEST_CHECK(game::Queued_Ship_Row(receiver, decoded.producing[0]) == 1);
    DOCTEST_CHECK(game::Queued_Ship_Row(receiver, decoded.producing[1]) == -1);
}

DOCTEST_TEST_CASE("combat results match survivors by key rather than sender row") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto location = *game::Create_Star(state);
    test_ships::Rows(state).resize(3);
    ship_slots::Resize(state, 3);
    state.next_ship_id = 90003;
    for (int row = 0; row < static_cast<int16_t>(state.ship_slots.size()); ++row) {
        s_ship_data ship{};
        ship.id = game::id_ship{90000u + static_cast<uint32_t>(row)};
        ship.owner = factions::From_Legacy(row == 2 ? 2 : 0);
        ship.position.Set({game::e_ship_location::at_star, location});
        test_ships::Rows(state).Replace_Row(row, ship);
    }
    const auto& casualty = test_ships::Rows(state)[0];
    auto survivor = test_ships::Rows(state)[1];
    survivor.crew_experience = 80;
    std::array<uint8_t, 2 * SERIAL::SHIP_PACKET_BYTES + 8> bytes{};
    const auto write = [&](bool duplicate, bool missing_key = false) {
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "combat test overflow");
        writer.Write_Int16(2);
        writer.Write_Int16(0);
        auto incoming = survivor;
        if (missing_key) incoming.id = game::NO_SHIP;
        SERIAL::Write_Ship_Packet(writer, incoming);
        if (duplicate) {
            writer.Write_Int16(1);
            SERIAL::Write_Ship_Packet(writer, survivor);
        }
        writer.Write_Int16(-1);
        return writer.Length();
    };
    combat_ship_sync::s_batch batch;
    SERIAL::Reader_ rejected(bytes.data(), write(true), "combat test underflow", true);
    DOCTEST_CHECK_FALSE(combat_ship_sync::Read_Batch(rejected, state, batch));
    DOCTEST_CHECK(batch.updates.empty());
    DOCTEST_CHECK(casualty.id == game::id_ship{90000});
    SERIAL::Reader_ missing(bytes.data(), write(false, true), "combat test underflow", true);
    DOCTEST_CHECK_FALSE(combat_ship_sync::Read_Batch(missing, state, batch));
    DOCTEST_CHECK(batch.updates.empty());

    SERIAL::Reader_ reader(bytes.data(), write(false), "combat test underflow", true);
    DOCTEST_REQUIRE(combat_ship_sync::Read_Batch(reader, state, batch));
    DOCTEST_CHECK(combat_ship_sync::Casualty_Keys(state, batch, 0, game::owner_slot{0}, game::owner_slot{1}) == std::vector{game::id_ship{90000}});
    combat_ship_sync::Apply_Batch(state, batch);
    DOCTEST_CHECK(state.ship_slots.size() == 3);
    DOCTEST_CHECK(test_ships::Rows(state)[0].id == game::id_ship{90000});
    DOCTEST_CHECK(test_ships::Rows(state)[1] == survivor);
    DOCTEST_CHECK(test_ships::Rows(state)[2].id == game::id_ship{90002});

}

DOCTEST_TEST_CASE("combat participants retain host order without replacing guest strategic rows") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto location = *game::Create_Star(state);
    const auto other_star = *game::Create_Star(state);
    const auto destination = game::Destination_At_Row(state, 0);
    const game::id_ship first{90001}, second{90000}, nonparticipant{90002}, refit{90003}, new_ship{91000};
    test_ships::Rows(state).resize(4);
    ship_slots::Resize(state, 4);
    state.next_ship_id = 90004;
    s_ship_data ship{};
    ship.position.Set({game::e_ship_location::at_star, location});
    ship.id = second;
    test_ships::Rows(state).Replace_Row(0, ship);
    ship.id = first;
    test_ships::Rows(state).Replace_Row(1, ship);
    ship.id = nonparticipant;
    test_ships::Rows(state).Replace_Row(2, ship);
    ship.id = refit;
    ship.status = 4;
    ship.position.Set({game::e_ship_location::at_star, other_star});
    test_ships::Rows(state).Replace_Row(3, ship);
    const auto off_battle_entry = state.ships.find(refit);
    const auto* off_battle = off_battle_entry == state.ships.end() ? nullptr : &off_battle_entry->second;
    const auto off_battle_copy = *off_battle;
    const auto product = game::Queued_Ship_Product(refit);
    game::Set_Leader_Ship(state.leaders.at(0), *off_battle, -1);

    std::array<uint8_t, 3 * (sizeof(int16_t) + SERIAL::SHIP_PACKET_BYTES) + 2 * sizeof(int16_t)> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "participant test overflow");
    writer.Write_Int16(3);
    writer.Write_Int16(0);
    SERIAL::Write_Ship_Packet(writer, state.ships.at(first));
    writer.Write_Int16(1);
    SERIAL::Write_Ship_Packet(writer, state.ships.at(second));
    writer.Write_Int16(2);
    ship = state.ships.at(second);
    ship.id = new_ship;
    ship.owner = factions::From_Legacy(1);
    SERIAL::Write_Ship_Packet(writer, ship);
    writer.Write_Int16(-1);

    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "participant test underflow", true);
    combat_ship_sync::s_batch batch;
    DOCTEST_REQUIRE(combat_ship_sync::Read_Batch(reader, state, batch));
    const auto order = combat_ship_sync::Participant_Order(batch, destination);
    combat_ship_sync::Apply_Batch(state, batch);
    DOCTEST_CHECK(state.ship_slots.size() == 5);
    DOCTEST_CHECK(game::Ship_Slot(state, first) == 1);
    DOCTEST_CHECK(game::Ship_Slot(state, second) == 0);
    DOCTEST_CHECK(game::Ship_Slot(state, nonparticipant) == 2);
    DOCTEST_CHECK(game::Ship_Slot(state, new_ship) == 4);
    DOCTEST_CHECK(game::Find_Queued_Ship(state, product) == off_battle);
    DOCTEST_CHECK(game::Find_Leader_Ship(state, state.leaders.at(0)) == off_battle);
    DOCTEST_CHECK(*off_battle == off_battle_copy);
    const auto fleets = game::Select_Combat_Fleets(state, 0, game::owner_slot{0}, game::owner_slot{1}, &order);
    DOCTEST_CHECK(fleets.attacker == std::vector{first, second});
    DOCTEST_CHECK(fleets.defender == std::vector{new_ship});
    DOCTEST_CHECK(game::Initiative_Roster_Rank(state, first, &order) < game::Initiative_Roster_Rank(state, second, &order));
}

}
