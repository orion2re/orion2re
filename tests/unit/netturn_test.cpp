#include "pch.h"
#include "../fixtures/star_roster.h"

#include <cstdlib>
#include <cstring>
#include <ostream>
#include <stdexcept>
#include <string_view>

#include "doctest/doctest.h"

DOCTEST_TEST_CASE("network diagnostics distinguish own, active host, last host, and unknown IDs") {
    s_network network{};
    network.net_host_id = 11;
    network.local_net_id = 10;
    network.host_election_winner_id = 12;
    const auto active = NETMOX::Diagnostic_Network_Ids(network);
    DOCTEST_CHECK(active.Is_Local(11));
    DOCTEST_CHECK_FALSE(active.Is_Local(10));
    DOCTEST_CHECK(active.Is_Host(10));
    DOCTEST_CHECK_FALSE(active.Is_Host(12));

    network.local_net_id = -1;
    network.host_election_winner_id = 11;
    const auto idle = NETMOX::Diagnostic_Network_Ids(network);
    DOCTEST_CHECK(idle.Is_Host(11));
    DOCTEST_CHECK_FALSE(idle.Is_Local(-1));
    DOCTEST_CHECK_FALSE(idle.Is_Host(-1));

    network.net_host_id = -1;
    network.host_election_winner_id = -1;
    const auto unknown = NETMOX::Diagnostic_Network_Ids(network);
    DOCTEST_CHECK(unknown.Display_Host_Id() == -1);
    DOCTEST_CHECK_FALSE(unknown.Is_Local(-1));
    DOCTEST_CHECK_FALSE(unknown.Is_Host(-1));
}

#include "game/allocate.h"
#include "game/game_wire_version.h"
#include "game/mainscr.h"
#include "game/netmox.h"
#include "game/netturn.h"
#include "game/netstart.h"
#include "game/game_origin.h"
#include "lua/lua_network.h"
#include "../fixtures/game_state.h"
#include "game/player_network_serialization.h"

namespace MULTPLAY {
    extern void (*g_chat_box_input_loop_hook)();
}

namespace TEST_LUA_NETWORK {
    void Set_Network_Lua_Enabled_(bool enabled);
    void Set_Queued_Load_State_(bool queued);
    extern bool authority_allowed;
    extern int authority_calls;
    extern int32_t authority_host, authority_local;
    extern bool network_lua_enabled, queued_load_state;
}

namespace netcode {
    extern void (*g_net_send_hook)(int32_t, int16_t, void*, uint32_t);
}

namespace TEST_NETTURN_SYNC {
    extern void (*combat_hook)();
}

namespace TEST_NETTURN_DROP {
    extern int (*confirm_hook)(const char*);
    extern void (*turn_hook)();
    extern std::string prompt;
    extern int16_t saved_slot;
    extern int ended_for_player;
    extern uint8_t saved_objectives[MAX_PLAYERS];
    extern int32_t saved_stardate;
    extern bool save_succeeds;
    extern int uninit_calls;
}

namespace {
    struct Network_Flags_Fixture_ {
        s_network saved_network = NETMOX::net;
        decltype(game::current_state.players) saved_players = game::current_state.players;
        int16_t saved_player_count = game::current_state.player_count;
        const game::id_player saved_player_num = MOX::local_player;
        int8_t saved_game_type = game::current_session.game_type;
        uint8_t saved_update_counter = NETMOX::next_update_player_counter;
        std::array<s_player, MAX_PLAYERS>& players = game::current_state.players;

        Network_Flags_Fixture_() {
            NETMOX::net = {};
            NETMOX::net.is_network_active = 1;
            NETMOX::net.net_host_id = 200;
            NETMOX::net.diplomacy_initiator_id = game::NO_PLAYER;
            players = ::player_roster::Make_Roster();
            game::current_state.player_count = MAX_PLAYERS;
            MOX::local_player = game::id_player{0};
            MOX::game_type = 2;
            NETMOX::next_update_player_counter = 0;
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                players[i].network_player_id = 100 + i;
                players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
                players[i].surrender_to = game::NO_PLAYER;
            }
        }

        ~Network_Flags_Fixture_() {
            NETMOX::net = saved_network;
            game::current_state.players = saved_players;
            game::current_state.player_count = saved_player_count;
            MOX::local_player = saved_player_num;
            MOX::game_type = saved_game_type;
            NETMOX::next_update_player_counter = saved_update_counter;
        }
    };

#ifdef TEST_REAL_MAIN_RECEIVE
    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "position result preserves its signed slot and cancellation sentinel") {
        test::s_game_state game;
        auto& world = game::current_state;
        world.player_count = 2;
        world.players[0].network_player_id = 100;
        world.players[1].network_player_id = -1;
        NETMOX::net.joining_net_id = 101;
        std::array<uint8_t, 4> slot{1, 0, 0, 0};
        const auto receive = [](auto& bytes, uint32_t len) {
            MAINSCR::Main_Receive_Message(game::current_game, game::NO_PLAYER, 101, NET_PACKET_PICK_YOUR_POSITION_RESULT, len, bytes.data());
        };
        receive(slot, 3);
        std::array<uint8_t, 4> unavailable{2, 0, 0, 0};
        receive(unavailable, unavailable.size());
        DOCTEST_CHECK(world.players[1].network_player_id == -1);
        DOCTEST_CHECK((NETMOX::net.joining_net_id == 101));
        std::array<uint8_t, 4> cancel{255, 255, 255, 255};
        receive(cancel, cancel.size());
        DOCTEST_CHECK(world.players[0].network_player_id == 100);
        DOCTEST_CHECK(world.players[1].network_player_id == -1);
        DOCTEST_CHECK((NETMOX::net.joining_net_id == -1));
        NETMOX::net.joining_net_id = 101;
        receive(slot, slot.size());
        DOCTEST_CHECK(world.players[1].network_player_id == 101);
        DOCTEST_CHECK((NETMOX::net.joining_net_id == -1));
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "new and loaded multiplayer setup reject older compatibility timestamps") {
        test::s_saved_value lua_enabled(TEST_LUA_NETWORK::network_lua_enabled);
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
        const s_network before = NETMOX::net;
        for (const char* version : {"Nov 22 2026", "Nov 29 2026", "Nov 30 2026"}) {
            DOCTEST_CAPTURE(version);
            s_net_pack_start_game new_game{};
            s_load_net_screen_packet loaded_game{};
            strcpy(new_game.version_string, version);
            strcpy(loaded_game.version_string, version);
            DOCTEST_CHECK_THROWS_WITH_AS(MAINSCR::Main_Receive_Message(game::current_game,
                                             game::id_player{0}, 100, NET_PACKET_START_GAME, sizeof(new_game), &new_game),
                "Incompatible multiplayer protocol version",
                std::runtime_error);
            DOCTEST_CHECK_THROWS_WITH_AS(MAINSCR::Main_Receive_Message(game::current_game,
                                             game::id_player{0}, 100, NET_PACKET_LOAD_GAME_START, sizeof(loaded_game), &loaded_game),
                "Incompatible multiplayer protocol version",
                std::runtime_error);
            DOCTEST_CHECK(memcmp(&before, &NETMOX::net, sizeof(before)) == 0);
        }
    }

    struct s_turn_snapshot_fixture {
        test::s_game_state game;
        Network_Flags_Fixture_ network;
        test::s_saved_value<int32_t> date{game::current_state.stardate};
        test::s_saved_value<s_settings> settings{MOX::settings};
        test::s_saved_value<s_animation_header*> screen{MOX::screen_seg};
        std::vector<uint8_t> saved_baseline = std::exchange(NETMOX::network_session.snapshot_baseline, {});
        test::s_saved_value<game_origin::s_origin> origin{game_origin::state};
        test::s_saved_array<int32_t, 2> marks{allocate::mark_stack_pos};
        test::s_saved_array<allocate::s_mark_stack_entry, MARK_STACK_COUNT> mark_entries{allocate::mark_stack};
        test::s_saved_value<char*> waiting{NETTURN::waiting_message_fmt};
        test::s_saved_value<s_net_chat*> chat{CHAT::chat_info};
        test::s_saved_value<void (*)()> chat_hook{MULTPLAY::g_chat_box_input_loop_hook};
        test::s_saved_value<void (*)()> turn_hook{TEST_NETTURN_DROP::turn_hook};
        test::s_saved_value<void (*)()> combat_hook{TEST_NETTURN_SYNC::combat_hook};
        test::s_saved_value<void (*)(int32_t, int16_t, void*, uint32_t)> send_hook{netcode::g_net_send_hook};
        test::s_saved_value<bool> lua_enabled{TEST_LUA_NETWORK::network_lua_enabled};
        test::s_saved_value<bool> queued_lua{TEST_LUA_NETWORK::queued_load_state};
        test::s_saved_value<bool> authority_allowed{TEST_LUA_NETWORK::authority_allowed};
        test::s_saved_value<int> authority_calls{TEST_LUA_NETWORK::authority_calls};
        test::s_saved_value<int32_t> authority_host{TEST_LUA_NETWORK::authority_host};
        test::s_saved_value<int32_t> authority_local{TEST_LUA_NETWORK::authority_local};
        const uint32_t seed = game::current_state.random_seed;

        s_turn_snapshot_fixture() {
            game::current_state.player_count = 2;
            for (uint32_t i = 0; i < MAX_LEADERS; ++i) game::current_state.leaders[i].id = game::id_leader{i};
            game::current_state.stardate = 35037;
            MOX::settings = {};
            for (int i = 0; i < 2; ++i) {
                network.players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
                network.players[i].surrender_to = game::NO_PLAYER;
            }
            network.players[0].network_player_id = 4;
            network.players[1].network_player_id = 1;
            MOX::local_player = game::id_player{1};
            NETMOX::net.net_host_id = 1;
            NETMOX::net.host_election_id = 1;
            NETMOX::net.host_election_winner_id = 1;
            NETMOX::net.num_connected_players = 2;
            NETTURN::Net_Init_Host_Election();
            NETMOX::net.sync_state = NET_SYNC_STATE_READY;
            MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
                NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
            allocate::mark_stack_pos[0] = 0;
            NETTURN::waiting_message_fmt = const_cast<char*>("");
            TEST_LUA_NETWORK::authority_allowed = true;
            TEST_LUA_NETWORK::authority_calls = 0;
        }

        ~s_turn_snapshot_fixture() {
            NETMOX::network_session.snapshot_baseline = std::move(saved_baseline);
            std::free((s_alloc_header*)MOX::screen_seg - 1);
            game::current_state.random_seed = seed;
        }
    };

    std::vector<uint8_t> turn_snapshot;
    int16_t snapshot_sender;
    bool snapshot_pending;
    int host_turn_count;
    int turn_chat_calls;

    void Deliver_Turn_Snapshot_() {
        if (!snapshot_pending || turn_snapshot.empty()) throw std::runtime_error("missing turn snapshot");
        snapshot_pending = false;
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, snapshot_sender, NET_PACKET_COMBAT_PHASE_COMPLETE, 0, nullptr);
        const auto prior = NETMOX::net.network_data_ptr;
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{0}, 4, NET_PACKET_GAME_DATA_PAYLOAD,
            turn_snapshot.size(), turn_snapshot.data());
        DOCTEST_CHECK((NETMOX::net.network_data_ptr == prior));
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, snapshot_sender, NET_PACKET_GAME_DATA_PAYLOAD,
            turn_snapshot.size(), turn_snapshot.data());
        DOCTEST_CHECK((NETMOX::net.network_data_ptr != nullptr));
    }

    void Route_Turn_Packet_(int32_t recipient, int16_t packet, void* payload, uint32_t size) {
        if (packet == NET_PACKET_GAME_DATA_PAYLOAD) {
            snapshot_sender = NETMOX::net.net_host_id;
            const auto* bytes = static_cast<const uint8_t*>(payload);
            turn_snapshot.assign(bytes, bytes + size);
        } else if (packet == NET_PACKET_TURN_END_REQUEST) {
            if (recipient != 1 || NETMOX::net.net_host_id != 4) {
                throw std::runtime_error("loaded session host incorrectly became a client");
            }
            MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 1, NET_PACKET_SEND_GAME_ORDERS_REQUEST, 0, nullptr);
        } else if (packet == NET_PACKET_GAME_ORDERS_PAYLOAD) {
            DOCTEST_CHECK(recipient == 1);
            DOCTEST_CHECK((NETMOX::net.net_host_id == 4));
            snapshot_pending = true;
        }
    }

    void Drive_Turn_Waits_() {
        if (++turn_chat_calls > 100) throw std::runtime_error("turn synchronization stalled");
        if (NETMOX::net.sync_state == NET_SYNC_STATE_HOST_WAITING_FOR_ORDERS) {
            NETMOX::net.sync_state = NET_SYNC_STATE_HOST_BEGIN_TURN;
        } else if (snapshot_pending && TEST_NETTURN_SYNC::combat_hook == nullptr) {
            Deliver_Turn_Snapshot_();
        }
    }

    DOCTEST_TEST_CASE("loaded player-one host completes repeated native and Lua turns with early and late snapshots") {
        for (bool lua_enabled : {false, true}) {
            for (bool early_snapshot : {false, true}) {
                DOCTEST_INFO("Lua=" << lua_enabled << ", early snapshot=" << early_snapshot);
                s_turn_snapshot_fixture fixture;
                TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(lua_enabled);
                TEST_LUA_NETWORK::Set_Queued_Load_State_(lua_enabled);
                std::vector<uint8_t> initial(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
                const uint32_t initial_size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, initial.data(), initial.size());
                NETMOX::Store_Snapshot_Baseline(game::current_game, {initial.data(), initial_size});
                netcode::g_net_send_hook = Route_Turn_Packet_;
                MULTPLAY::g_chat_box_input_loop_hook = Drive_Turn_Waits_;
                TEST_NETTURN_SYNC::combat_hook = early_snapshot ? Deliver_Turn_Snapshot_ : nullptr;
                TEST_NETTURN_DROP::turn_hook = [] {
                    DOCTEST_CHECK(MOX::local_player == game::id_player{1});
                    DOCTEST_CHECK((NETMOX::net.net_host_id == 1));
                    ++host_turn_count;
                    ++game::current_state.stardate;
                };
                host_turn_count = 0;
                for (int turn = 0; turn < 3; ++turn) {
                    const auto baseline = NETMOX::network_session.snapshot_baseline;
                    const int32_t previous_date = game::current_state.stardate;
                    snapshot_pending = false;
                    turn_snapshot.clear();
                    turn_chat_calls = 0;
                    MOX::local_player = game::id_player{1};
                    NETMOX::net.net_host_id = 1;
                    TEST_LUA_NETWORK::Set_Queued_Load_State_(lua_enabled);
                    NETTURN::Net_Next_Turn(game::current_game);
                    DOCTEST_REQUIRE_FALSE(turn_snapshot.empty());
                    DOCTEST_CHECK(snapshot_sender == 1);
                    DOCTEST_CHECK((game::current_state.stardate == previous_date + 1));
                    DOCTEST_CHECK(TEST_LUA_NETWORK::authority_host == 1);
                    DOCTEST_CHECK(TEST_LUA_NETWORK::authority_local == 1);

                    MOX::local_player = game::id_player{0};
                    NETMOX::net.net_host_id = 4;
                    game::current_state.stardate = previous_date;
                    turn_chat_calls = 0;
                    NETMOX::Store_Snapshot_Baseline(game::current_game, baseline);
                    NETTURN::Net_Next_Turn(game::current_game);
                    DOCTEST_CHECK((game::current_state.stardate == previous_date + 1));
                    DOCTEST_CHECK((NETMOX::net.host_election_id == 1));
                    DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 1));
                    DOCTEST_CHECK((NETMOX::net.local_net_id == -1));
                    DOCTEST_CHECK((NETMOX::net.net_host_id == 4));
                    DOCTEST_CHECK((NETMOX::net.sync_state == NET_SYNC_STATE_READY));
                    DOCTEST_CHECK(TEST_LUA_NETWORK::authority_host == 1);
                    DOCTEST_CHECK(TEST_LUA_NETWORK::authority_local == 4);
                }
                DOCTEST_CHECK(host_turn_count == 3);
                DOCTEST_CHECK(TEST_LUA_NETWORK::authority_calls == 6);
            }
        }
    }

    struct s_authority_probe {
        test::s_saved_value<bool> allowed{TEST_LUA_NETWORK::authority_allowed};
        test::s_saved_value<int> calls{TEST_LUA_NETWORK::authority_calls};
        test::s_saved_value<int32_t> host{TEST_LUA_NETWORK::authority_host};
        test::s_saved_value<int32_t> local{TEST_LUA_NETWORK::authority_local};
        test::s_saved_value<s_net_chat*> chat{CHAT::chat_info};
        test::s_saved_value<void (*)()> hook{MULTPLAY::g_chat_box_input_loop_hook};

        s_authority_probe() {
            TEST_LUA_NETWORK::authority_allowed = false;
            TEST_LUA_NETWORK::authority_calls = 0;
            MULTPLAY::g_chat_box_input_loop_hook = nullptr;
        }
    };

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "turn readiness requires a roster participant") {
        game::current_state.player_count = 2;
        MAINSCR::Main_Receive_Message(game::current_game, game::NO_PLAYER, 200, NET_PACKET_TURN_END_REQUEST, 0, nullptr);
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{2}, 102, NET_PACKET_TURN_END_REQUEST, 0, nullptr);
        DOCTEST_CHECK(NETMOX::net.player_is_active_flags[2] == 0);
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 101, NET_PACKET_TURN_END_REQUEST, 0, nullptr);
        DOCTEST_CHECK(NETMOX::net.player_is_active_flags[1] == 1);
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "host does not count a rejected orders packet") {
        const auto saved_screen = MOX::screen_seg;
        const auto saved_hook = MULTPLAY::g_chat_box_input_loop_hook;
        MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(1024));
        game::current_state.player_count = 2;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
        NETMOX::net.local_net_id = NETMOX::net.net_host_id = players[0].network_player_id;
        NETMOX::net.host_active_player_id = game::NO_PLAYER;
        NETMOX::net.players_hit_next_turn[1] = 1;
        NETMOX::net.player_is_active_flags[1] = 1;
        MULTPLAY::g_chat_box_input_loop_hook = [] {
            if (NETMOX::net.sync_state != NET_SYNC_STATE_HOST_RECEIVING_PLAYER_DATA) return;
            uint8_t truncated = 0;
            MAINSCR::Main_Receive_Message(game::current_game, game::id_player{0}, 100, NET_PACKET_GAME_ORDERS_PAYLOAD, 1, &truncated);
            DOCTEST_CHECK((NETMOX::net.network_data_ptr == nullptr));
            MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 101, NET_PACKET_GAME_ORDERS_PAYLOAD, 1, &truncated);
            DOCTEST_CHECK(NETMOX::net.host_sync_counter == 1);
        };

        DOCTEST_CHECK_THROWS_WITH(NETTURN::Host_Next_Turn(game::current_game), "Invalid multiplayer game orders; turn not advanced.");
        DOCTEST_CHECK(NETMOX::net.host_sync_counter == 1);
        DOCTEST_CHECK(NETMOX::net.host_orders_received_flags[1] == 0);
        DOCTEST_CHECK((NETMOX::net.network_data_ptr == nullptr));
        DOCTEST_CHECK((NETMOX::net.total_bytes_received == 0));
        std::free(reinterpret_cast<s_alloc_header*>(MOX::screen_seg) - 1);
        MOX::screen_seg = saved_screen;
        MULTPLAY::g_chat_box_input_loop_hook = saved_hook;
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "new and loaded games check the wire version before applying setup") {
        const auto check = [](auto& packet, uint16_t kind) {
            DOCTEST_CAPTURE(kind);
            const auto receive = [&] {
                MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 101, kind, sizeof(packet), &packet);
            };

            std::strcpy(packet.version_string, "Aug 15 2026"); // Legacy build-date token.
            DOCTEST_CHECK_THROWS_WITH(receive(), "Incompatible multiplayer protocol version");

            std::strcpy(packet.version_string, "orion2re-keyed/6"); // Interim refactor version.
            DOCTEST_CHECK_THROWS_WITH(receive(), "Incompatible multiplayer protocol version");

            NETPROTO::Write_Setup_Version(packet.version_string);
            std::memset(packet.version_string + sizeof(NETPROTO::GAME_WIRE_VERSION) - 1,
                'x', sizeof(packet.version_string) - sizeof(NETPROTO::GAME_WIRE_VERSION) + 1);
            DOCTEST_CHECK_THROWS_WITH(receive(), "Incompatible multiplayer protocol version");

            NETPROTO::Write_Setup_Version(packet.version_string);
            DOCTEST_CHECK(std::string_view{packet.version_string} == "orion2re-keyed/1");
            // A matching version reaches configuration validation. No config follows this prefix.
            DOCTEST_CHECK_THROWS_WITH(receive(), "network configuration packet missing");
        };

        s_net_pack_start_game start{};
        s_load_net_screen_packet load{};
        check(start, NET_PACKET_START_GAME);
        check(load, NET_PACKET_LOAD_GAME_START);
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "invalid player setup fails instead of leaving the host waiting") {
        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_WAITING_FOR_PLAYER_SETUP;
        s_player player{};
        player.network_player_id = 101;

        // Older builds sent an untagged player record.
        DOCTEST_CHECK_THROWS_WITH(MAINSCR::Main_Receive_Message(game::current_game,
            game::id_player{1}, 101, NET_PACKET_PLAYER_SETUP, sizeof(player), &player),
            "Invalid multiplayer player setup packet. Make sure all players use compatible game versions.");
        DOCTEST_CHECK(NETMOX::net.player_connected_flags[1] == 0);

        auto packet = NETPROTO::Encode_Player(player, game::current_state);
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 101, NET_PACKET_PLAYER_SETUP, sizeof(packet), &packet);
        DOCTEST_CHECK(NETMOX::net.player_connected_flags[1] == 1);
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "network turns reject Lua authority before host or client execution") {
        struct s_authority_scope {
            bool allowed = TEST_LUA_NETWORK::authority_allowed;
            int calls = TEST_LUA_NETWORK::authority_calls;
            int32_t host = TEST_LUA_NETWORK::authority_host;
            int32_t local = TEST_LUA_NETWORK::authority_local;
            s_net_chat* chat = CHAT::chat_info;
            void (*hook)() = MULTPLAY::g_chat_box_input_loop_hook;
            ~s_authority_scope() {
                TEST_LUA_NETWORK::authority_allowed = allowed;
                TEST_LUA_NETWORK::authority_calls = calls;
                TEST_LUA_NETWORK::authority_host = host;
                TEST_LUA_NETWORK::authority_local = local;
                CHAT::chat_info = chat;
                MULTPLAY::g_chat_box_input_loop_hook = hook;
            }
        } scope;
        game::current_state.player_count = 1;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[0].network_player_id = 44;
        players[0].surrender_to = legacy_world::Decode_Player_Slot(-1);
        NETMOX::net.net_host_id = 99;
        MULTPLAY::g_chat_box_input_loop_hook = nullptr;
        TEST_LUA_NETWORK::authority_allowed = false;
        TEST_LUA_NETWORK::authority_calls = 0;
        DOCTEST_CHECK_THROWS_AS(NETTURN::Net_Next_Turn(game::current_game), std::runtime_error);
        DOCTEST_CHECK(TEST_LUA_NETWORK::authority_calls == 1);
        DOCTEST_CHECK(TEST_LUA_NETWORK::authority_host == 44);
        DOCTEST_CHECK(TEST_LUA_NETWORK::authority_local == 99);
        DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_NEXT_TURN_READY);
    }

    DOCTEST_TEST_CASE("repeated turn selection preserves every established host and the local peer identity") {
        for (int host_slot = 0; host_slot < MAX_PLAYERS; ++host_slot) {
            Network_Flags_Fixture_ fixture;
            s_authority_probe probe;
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                fixture.players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
                fixture.players[i].surrender_to = game::NO_PLAYER;
            }
            MOX::local_player = game::id_player{host_slot == 0 ? 1u : 0u};
            const int16_t self_id = fixture.players[MOX::local_player.id].network_player_id;
            const int16_t host_id = fixture.players[host_slot].network_player_id;
            NETMOX::net.net_host_id = self_id;
            NETMOX::net.host_election_id = host_id;
            for (int turn = 0; turn < 3; ++turn) {
                NETMOX::net.host_election_winner_id = 999;
                DOCTEST_CHECK_THROWS_AS(NETTURN::Net_Next_Turn(game::current_game), std::runtime_error);
                CHAT::chat_info = probe.chat.saved;
                DOCTEST_CHECK((NETMOX::net.local_net_id == host_id));
                DOCTEST_CHECK((NETMOX::net.host_election_id == host_id));
                DOCTEST_CHECK((NETMOX::net.host_election_winner_id == host_id));
                DOCTEST_CHECK((NETMOX::net.net_host_id == self_id));
                DOCTEST_CHECK(TEST_LUA_NETWORK::authority_host == host_id);
                DOCTEST_CHECK(TEST_LUA_NETWORK::authority_local == self_id);
                NETTURN::Net_Init_Host_Election();
                DOCTEST_CHECK((NETMOX::net.local_net_id == -1));
                DOCTEST_CHECK((NETMOX::net.host_election_id == host_id));
            }
            DOCTEST_CHECK(TEST_LUA_NETWORK::authority_calls == 3);
        }
    }

    DOCTEST_TEST_CASE("fallback publishes one authority before packets and Lua are serviced") {
        for (int fault = 0; fault < 4; ++fault) {
            for (int local_slot : {0, 2}) {
                Network_Flags_Fixture_ fixture;
                s_authority_probe probe;
                game::current_state.player_count = 3;
                MOX::local_player = game::id_player{static_cast<uint32_t>(local_slot)};
                for (int i = 0; i < 3; ++i) {
                    fixture.players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
                    fixture.players[i].surrender_to = game::NO_PLAYER;
                }
                const int16_t departed = fixture.players[1].network_player_id;
                const int16_t replacement = fixture.players[0].network_player_id;
                const int16_t self_id = fixture.players[local_slot].network_player_id;
                NETMOX::net.net_host_id = self_id;
                NETMOX::net.host_election_id = departed;
                NETMOX::net.local_net_id = departed;
                NETMOX::net.host_election_winner_id = departed;
                if (fault == 0) fixture.players[1].network_player_id = -1;
                if (fault == 1) fixture.players[1].eliminated = 1;
                if (fault == 2) fixture.players[1].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
                if (fault == 3) NETMOX::net.host_election_id = 999;
                MULTPLAY::g_chat_box_input_loop_hook = [] {
                    if (NETMOX::net.local_net_id == game::current_state.players[0].network_player_id) {
                        DOCTEST_CHECK((NETMOX::net.host_election_id == NETMOX::net.local_net_id));
                        DOCTEST_CHECK((NETMOX::net.host_election_winner_id == NETMOX::net.local_net_id));
                    }
                };
                DOCTEST_CHECK_THROWS_AS(NETTURN::Net_Next_Turn(game::current_game), std::runtime_error);
                CHAT::chat_info = probe.chat.saved;
                DOCTEST_CHECK((NETMOX::net.host_election_id == replacement));
                DOCTEST_CHECK((NETMOX::net.local_net_id == replacement));
                DOCTEST_CHECK((NETMOX::net.host_election_winner_id == replacement));
                DOCTEST_CHECK((NETMOX::net.net_host_id == self_id));
                DOCTEST_CHECK(TEST_LUA_NETWORK::authority_host == replacement);
                DOCTEST_CHECK(TEST_LUA_NETWORK::authority_local == self_id);
            }
        }
    }

    DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "no eligible host clears stale authority without entering turn execution") {
        s_authority_probe probe;
        game::current_state.player_count = 1;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[0].network_player_id = -1;
        players[0].surrender_to = game::NO_PLAYER;
        NETMOX::net.host_election_id = NETMOX::net.local_net_id = NETMOX::net.host_election_winner_id = 77;
        MULTPLAY::g_chat_box_input_loop_hook = [] {
            if (NETMOX::net.host_election_id == -1) throw std::runtime_error("no eligible host");
        };
        DOCTEST_CHECK_THROWS_AS(NETTURN::Net_Next_Turn(game::current_game), std::runtime_error);
        CHAT::chat_info = probe.chat.saved;
        DOCTEST_CHECK((NETMOX::net.host_election_id == -1));
        DOCTEST_CHECK((NETMOX::net.local_net_id == -1));
        DOCTEST_CHECK((NETMOX::net.host_election_winner_id == -1));
        DOCTEST_CHECK((NETMOX::net.net_host_id == 200));
        DOCTEST_CHECK(TEST_LUA_NETWORK::authority_calls == 0);
    }

    DOCTEST_TEST_CASE("host loss updates snapshot authority and rejects packets from the departed host") {
        s_turn_snapshot_fixture fixture;
        s_authority_probe probe;
        game::current_state.player_count = 3;
        MOX::local_player = game::id_player{2};
        fixture.network.players[1].network_player_id = -1;
        fixture.network.players[1].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
        fixture.network.players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
        fixture.network.players[2].surrender_to = game::NO_PLAYER;
        fixture.network.players[2].network_player_id = 9;
        NETMOX::net.net_host_id = 9;
        DOCTEST_CHECK_THROWS_AS(NETTURN::Net_Next_Turn(game::current_game), std::runtime_error);
        CHAT::chat_info = probe.chat.saved;
        DOCTEST_CHECK((NETMOX::net.host_election_id == 4));
        DOCTEST_CHECK((NETMOX::net.local_net_id == 4));
        DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 4));
        DOCTEST_CHECK((NETMOX::net.net_host_id == 9));
        NETMOX::net.sync_state = NET_SYNC_STATE_WAITING_FOR_GAME_DATA;
        TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
        std::vector<uint8_t> payload(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
        const uint32_t size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, payload.data(), payload.size());
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{1}, 1, NET_PACKET_GAME_DATA_PAYLOAD, size, payload.data());
        DOCTEST_CHECK((NETMOX::net.network_data_ptr == nullptr));
        DOCTEST_CHECK(allocate::mark_stack_pos[0] == 0);
        MAINSCR::Main_Receive_Message(game::current_game, game::id_player{0}, 4, NET_PACKET_GAME_DATA_PAYLOAD, size, payload.data());
        DOCTEST_REQUIRE((NETMOX::net.network_data_ptr != nullptr));
        DOCTEST_CHECK(memcmp(NETMOX::net.network_data_ptr, payload.data(), size) == 0);
        DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, NETMOX::net.network_data_ptr, size, 1) == 1);
        DOCTEST_CHECK((NETMOX::net.host_election_id == 4));
        DOCTEST_CHECK((NETMOX::net.net_host_id == 9));
        allocate::Pop_Block(MOX::screen_seg);
        NETMOX::net.network_data_ptr = nullptr;
    }
#endif

    void Client_Next_Turn_Payload_Arrives_Before_Final_Wait_() {
        static int callback_count = 0;
        ++callback_count;

        if (callback_count == 1) {
            NETMOX::net.sync_state = NET_SYNC_STATE_RECEIVING_GAME_ORDERS;
            return;
        }

        if (callback_count == 2) {
            static uint8_t payload = 0x5A;
            NETMOX::net.network_data_ptr = &payload;
            NETMOX::net.total_bytes_received = 1;
            NETMOX::net.sync_state = NET_SYNC_STATE_WAITING_FOR_GAME_DATA;
            game::current_state.players.at(MOX::local_player.id).eliminated = 1;
            MULTPLAY::g_chat_box_input_loop_hook = nullptr;
        }
    }
}

DOCTEST_TEST_SUITE("netturn host selection") {

DOCTEST_TEST_CASE("election reset clears all order flags without clearing diplomacy requests") {
    Network_Flags_Fixture_ fixture;
    NETMOX::net.human_diplomacy_request_mask = game::player_bitmap::From_Byte(0xA5);
    NETMOX::net.field130_0x1a4 = 0x5A;
    std::memset(NETMOX::net.host_orders_received_flags, 1, sizeof(NETMOX::net.host_orders_received_flags));

    NETTURN::Net_Init_Host_Election();

    DOCTEST_CHECK(NETMOX::net.human_diplomacy_request_mask == game::player_bitmap::From_Byte(0xA5));
    DOCTEST_CHECK(NETMOX::net.field130_0x1a4 == 0x5A);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        DOCTEST_CHECK(NETMOX::net.host_orders_received_flags[i] == 0);
    }
}

DOCTEST_TEST_CASE("diplomacy request selection leaves every player order flag untouched") {
    Network_Flags_Fixture_ fixture;
    NETMOX::net.human_diplomacy_request_mask = game::player_bitmap::Only_Slot(MAX_PLAYERS - 1);
    std::memset(NETMOX::net.host_orders_received_flags, 1, sizeof(NETMOX::net.host_orders_received_flags));

    DOCTEST_CHECK(NETMOX::Human_Requesting_Diplomacy(game::current_state) == game::id_player{MAX_PLAYERS - 1});
    DOCTEST_CHECK(NETMOX::net.human_diplomacy_request_mask.none());
    DOCTEST_CHECK(NETMOX::Human_Requesting_Diplomacy(game::current_state) == game::NO_PLAYER);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        DOCTEST_CHECK(NETMOX::net.host_orders_received_flags[i] == 1);
    }
}

DOCTEST_TEST_CASE("phase ready flags cover all player slots without changing adjacent state") {
    Network_Flags_Fixture_ fixture;
    NETMOX::net.sync_state = NET_SYNC_STATE_READY;
    NETMOX::net.player_race_selected_alt_flags[0] = 0x5A;

    for (int i = 0; i < MAX_PLAYERS; ++i) {
        NETMOX::Mox_Net_Update(game::current_game);
        for (int j = 0; j < MAX_PLAYERS; ++j) {
            DOCTEST_CHECK(NETMOX::net.player_phase_ready_sent_flags[j] == (j <= i ? 1 : 0));
        }
    }
    DOCTEST_CHECK(NETMOX::net.is_network_active == 1);
    DOCTEST_CHECK(NETMOX::net.player_race_selected_alt_flags[0] == 0x5A);
}

DOCTEST_TEST_CASE("race deselection sync tracks and clears each player independently") {
    Network_Flags_Fixture_ fixture;
    NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
    NETMOX::net.race_selection_changed = 0x5A;
    std::memset(NETMOX::net.player_race_deselected_flags, 1, sizeof(NETMOX::net.player_race_deselected_flags));

    for (int i = 0; i < MAX_PLAYERS; ++i) {
        NETMOX::Mox_Net_Update(game::current_game);
        DOCTEST_CHECK(NETMOX::net.player_race_deselected_flags[i] == 0);
        for (int j = 0; j < MAX_PLAYERS; ++j) {
            DOCTEST_CHECK(NETMOX::net.player_race_selection_sync_pending[j] == (j <= i ? 1 : 0));
        }
    }
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        NETMOX::Mox_Net_Update(game::current_game);
        for (int j = 0; j < MAX_PLAYERS; ++j) {
            DOCTEST_CHECK(NETMOX::net.player_race_selection_sync_pending[j] == (j <= i ? 0 : 1));
        }
    }
    DOCTEST_CHECK(NETMOX::net.race_selection_changed == 0x5A);
}

DOCTEST_TEST_CASE("selects the lowest active player slot") {
    s_player players[3]{};
    players[0].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    players[0].network_player_id = 10;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = 21;
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].network_player_id = 22;

    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, 3) == &players[1]);
}

DOCTEST_TEST_CASE("skips active slots without a valid network id") {
    s_player players[3]{};
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[0].network_player_id = -1;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = -1;
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].network_player_id = 42;

    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, 3) == &players[2]);
}

DOCTEST_TEST_CASE("ignores inactive or eliminated slots even if they have network ids") {
    s_player players[3]{};
    players[0].objectives = 12;
    players[0].network_player_id = 7;
    players[1].objectives = 99;
    players[1].network_player_id = 8;
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].network_player_id = 9;

    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, 3) == &players[2]);
}

DOCTEST_TEST_CASE("skips eliminated active players") {
    s_player players[3]{};
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[0].network_player_id = 15;
    players[0].eliminated = 1;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = 27;
    players[1].eliminated = 0;
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].network_player_id = 39;
    players[2].eliminated = 0;

    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, 3) == &players[1]);
}

DOCTEST_TEST_CASE("returns no host when no active player has a valid network id") {
    s_player players[3]{};
    players[0].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    players[0].network_player_id = -1;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = -1;
    players[2].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    players[2].network_player_id = 12;

    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, 3) == nullptr);
}

DOCTEST_TEST_CASE("returns no host for empty input") {
    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(nullptr, 0) == nullptr);
}

DOCTEST_TEST_CASE("established hosts in every player slot take precedence over lower slots and network ids") {
    s_player players[MAX_PLAYERS]{};
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[i].network_player_id = 100 - i * 7;
    }
    const auto before = std::vector<s_player>(players, players + MAX_PLAYERS);
    for (int slot = 0; slot < MAX_PLAYERS; ++slot) {
        DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS, players[slot].network_player_id) == slot);
    }
    DOCTEST_CHECK(memcmp(before.data(), players, sizeof(players)) == 0);
}

DOCTEST_TEST_CASE("ineligible or missing established hosts fall back to the lowest eligible player slot") {
    for (int fault = 0; fault < 4; ++fault) {
        s_player players[3]{};
        for (int i = 0; i < 3; ++i) {
            players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
            players[i].network_player_id = 40 - i;
        }
        int16_t established = players[2].network_player_id;
        if (fault == 0) players[2].network_player_id = -1;
        if (fault == 1) players[2].eliminated = 1;
        if (fault == 2) players[2].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
        if (fault == 3) established = 99;
        DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, 3, established) == 0);
        players[0].network_player_id = -1;
        DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, 3, established) == 1);
        players[1].eliminated = 1;
        DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, 3, established) == (fault == 3 ? 2 : -1));
    }
}

DOCTEST_TEST_CASE("host selection rejects unset disconnected and out-of-roster preferences and bounds player counts") {
    s_player players[MAX_PLAYERS]{};
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[i].network_player_id = -1;
    }
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(nullptr, MAX_PLAYERS, 1) == -1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, 0, 1) == -1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, -1, 1) == -1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS, -1) == -1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS + 1, 1) == -1);
    DOCTEST_CHECK(NETTURN::Determine_Lowest_Active_Host_Player(players, MAX_PLAYERS + 1) == nullptr);
    players[MAX_PLAYERS - 1].network_player_id = 77;
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS + 1, 77) == MAX_PLAYERS - 1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS - 1, 77) == -1);
    DOCTEST_CHECK(NETMOX::Determine_Host_Player(players, MAX_PLAYERS, -1) == MAX_PLAYERS - 1);
}

DOCTEST_TEST_CASE("publishing gameplay authority changes only the three host fields") {
    s_player players[2]{};
    players[0].objectives = players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[0].network_player_id = 4;
    players[1].network_player_id = 1;
    s_network network;
    memset(&network, 0xA5, sizeof(network));
    network.host_election_id = 1;
    s_network expected = network;
    expected.host_election_id = expected.local_net_id = expected.host_election_winner_id = 1;
    NETMOX::Select_Gameplay_Host(&network, players, 2);
    DOCTEST_CHECK(memcmp(&expected, &network, sizeof(network)) == 0);
    expected.host_election_id = expected.local_net_id = expected.host_election_winner_id = -1;
    NETMOX::Select_Gameplay_Host(&network, nullptr, 2);
    DOCTEST_CHECK(memcmp(&expected, &network, sizeof(network)) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "No during resolution saves the checkpoint with the human empire") {
    using namespace TEST_NETTURN_DROP;
    using test::s_saved_value;
    s_saved_value silent(MULTPLAY::silent_player_drop);
    s_saved_value confirm(confirm_hook);
    s_saved_value simulate(turn_hook);
    s_saved_value save_ok(save_succeeds);
    s_saved_value stardate(game::current_state.stardate);
    s_saved_value chat_hook(MULTPLAY::g_chat_box_input_loop_hook);
    MULTPLAY::silent_player_drop = false;
    save_succeeds = true;
    game::current_state.player_count = 2;
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    NETMOX::net.num_connected_players = 2;
    NETMOX::net.local_net_id = NETMOX::net.net_host_id = players[0].network_player_id;
    NETMOX::net.host_active_player_id = game::NO_PLAYER;
    MULTPLAY::g_chat_box_input_loop_hook = [] { NETMOX::net.sync_state = NET_SYNC_STATE_HOST_BEGIN_TURN; };
    confirm_hook = [](const char*) { return 0; };
    turn_hook = [] {
        const auto& combat = NETMOX::net.player_net_info[0];
        DOCTEST_CHECK(combat.combat_destination == game::s_star_destination{});
        DOCTEST_CHECK(combat.combat_planet_id.get() == game::NO_PLANET);
        DOCTEST_CHECK(combat.combat_defender_id.get() == game::NO_OWNER);
        DOCTEST_CHECK(combat.combat_target_player_id.get() == game::NO_OWNER);
        DOCTEST_CHECK(combat.diplomacy_target_id.get() == game::NO_PLAYER);
        ++game::current_state.stardate;
        NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{1});
    };
    DOCTEST_CHECK_THROWS_AS(NETTURN::Host_Next_Turn(game::current_game), netcode::session_lost);
    DOCTEST_CHECK(saved_stardate == stardate.saved);
    DOCTEST_CHECK(saved_objectives[1] == PLAYER_OBJECTIVE_HUMAN);
    DOCTEST_CHECK(players[1].objectives == PLAYER_OBJECTIVE_HUMAN);

    // Unwinding the turn must stop later prompts from seeing its checkpoint.
    DOCTEST_CHECK_THROWS_AS(NETTURN::Confirm_Player_Drop(game::current_game, game::id_player{1}), netcode::session_lost);
    DOCTEST_CHECK(saved_stardate == stardate.saved + 1);
}

DOCTEST_TEST_CASE("client next turn preserves a payload that arrives before the final wait loop") {
    s_player players[2]{};
    players[0].network_player_id = 176;
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = 174;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;

    for (uint32_t i = 0; i < std::size(players); ++i) {
        game::current_state.players[i] = players[i];
        game::current_state.players[i].id = game::id_player{i};
    }
    MOX::local_player = game::id_player{1};
    game::current_state.player_count = 2;
    test_stars::Resize(0);
    MOX::game_type = 3;
    game::current_state.stardate = 35155;
    MOX::screen_seg = static_cast<s_animation_header*>(allocate::Allocate_Space(
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES + sizeof(s_alloc_header)));
    NETTURN::waiting_message_fmt = const_cast<char*>("");

    NETMOX::net = {};
    NETMOX::net.local_net_id = 174;
    NETMOX::net.net_host_id = 176;
    NETMOX::net.sync_state = NET_SYNC_STATE_NEXT_TURN_READY;
    NETMOX::net.num_connected_players = 2;

    MULTPLAY::g_chat_box_input_loop_hook = &Client_Next_Turn_Payload_Arrives_Before_Final_Wait_;
    NETTURN::Client_Next_Turn(game::current_game);

    DOCTEST_CHECK(MULTPLAY::g_chat_box_input_loop_hook == nullptr);
    DOCTEST_CHECK((NETMOX::net.total_bytes_received == 1));

    std::free((s_alloc_header*)MOX::screen_seg - 1);
    MOX::screen_seg = nullptr;
}

DOCTEST_TEST_CASE("Lua game data accepts only the elected sender with full decode workspace") {
    const uint8_t payload[] = {0x4F, 0x32, 0x47, 0x44, 0x5A};
    uint8_t retained_payload = 0xA5;
    MOX::screen_seg = static_cast<s_animation_header*>(
        allocate::Allocate_Space(
            NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES +
            sizeof(s_alloc_header)));
    allocate::mark_stack_pos[0] = 0;
    NETMOX::net = {};
    NETMOX::net.host_election_id = 176;
    NETMOX::net.host_election_winner_id = 91;
    NETMOX::net.network_data_ptr = &retained_payload;
    NETMOX::net.total_bytes_received = 1;
    TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(true);

    MAINSCR::Main_Receive_Message(game::current_game,
        game::id_player{1}, 174, NET_PACKET_GAME_DATA_PAYLOAD, sizeof(payload), const_cast<uint8_t*>(payload));

    DOCTEST_CHECK((NETMOX::net.network_data_ptr == &retained_payload));
    DOCTEST_CHECK((NETMOX::net.total_bytes_received == 1));
    DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 91));
    DOCTEST_CHECK(allocate::mark_stack_pos[0] == 0);

    MAINSCR::Main_Receive_Message(game::current_game,
        game::id_player{1}, 176, NET_PACKET_GAME_DATA_PAYLOAD, sizeof(payload), const_cast<uint8_t*>(payload));

    DOCTEST_REQUIRE((NETMOX::net.network_data_ptr != nullptr));
    DOCTEST_CHECK(std::memcmp(
                      NETMOX::net.network_data_ptr, payload, sizeof(payload)) ==
        0);
    DOCTEST_CHECK((NETMOX::net.total_bytes_received == sizeof(payload)));
    DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 176));
    DOCTEST_CHECK(allocate::Get_Max_Block_Space(
                      NETMOX::net.network_data_ptr) ==
        NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
    DOCTEST_CHECK(allocate::mark_stack_pos[0] == 1);

    allocate::Pop_Block(MOX::screen_seg);
    std::free((s_alloc_header*)MOX::screen_seg - 1);
    MOX::screen_seg = nullptr;
    NETMOX::net.network_data_ptr = nullptr;
    TEST_LUA_NETWORK::Set_Network_Lua_Enabled_(false);
}
}

DOCTEST_TEST_SUITE("netmox disconnect recovery") {

DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "the turn host decides whether to autosave after a player disconnects") {
    using namespace TEST_NETTURN_DROP;
    test::s_saved_value silent(MULTPLAY::silent_player_drop);
    test::s_saved_value confirm(confirm_hook);
    test::s_saved_value save_ok(save_succeeds);

    game::current_state.player_count = 2;
    NETMOX::net.net_host_id = players[0].network_player_id;
    NETMOX::net.sync_state = NET_SYNC_STATE_READY;
    NETMOX::net.num_connected_players = 2;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    strlcpy(players[1].name, "Orion", sizeof(players[1].name));
    prompt.clear();
    saved_slot = -1;
    ended_for_player = -1;
    save_succeeds = true;
    MULTPLAY::silent_player_drop = false;

    bool leaves = false;
    bool saves = false;
    bool shows_prompt = true;
    bool takes_over = true;
    confirm_hook = [](const char*) -> int {
        DOCTEST_CHECK(game::current_state.players[1].objectives == PLAYER_OBJECTIVE_HUMAN);
        return 1;
    };
    DOCTEST_SUBCASE("Yes continues") {}
    DOCTEST_SUBCASE("No autosaves and leaves") {
        confirm_hook = [](const char*) -> int {
            DOCTEST_CHECK(game::current_state.players[1].objectives == PLAYER_OBJECTIVE_HUMAN);
            return 0;
        };
        leaves = saves = true;
        takes_over = false;
    }
    DOCTEST_SUBCASE("a failed autosave does not leave") {
        save_succeeds = false;
        saves = true;
        confirm_hook = [](const char* message) -> int {
            DOCTEST_CHECK(game::current_state.players[1].objectives == PLAYER_OBJECTIVE_HUMAN);
            if (saved_slot == 9) {
                DOCTEST_CHECK(std::strstr(message, "Autosave failed") != nullptr);
                return 1;
            }
            return 0;
        };
    }
    DOCTEST_SUBCASE("silent mode skips the prompt") {
        MULTPLAY::silent_player_drop = true;
        shows_prompt = false;
    }
    DOCTEST_SUBCASE("a non-host does not prompt") {
        game::current_state.player_count = 3;
        MOX::local_player = game::id_player{2};
        NETMOX::net.net_host_id = players[2].network_player_id;
        players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
        shows_prompt = false;
        takes_over = false;
    }

    bool saved_and_left = false;
    try {
        NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{1});
    } catch (const netcode::session_lost& ended) {
        DOCTEST_CHECK(ended.reason == netcode::e_session_end_reason::local_save);
        saved_and_left = true;
    }
    DOCTEST_CHECK(saved_and_left == leaves);
    DOCTEST_CHECK((!prompt.empty()) == shows_prompt);
    if (shows_prompt) {
        DOCTEST_CHECK(prompt.find("Player Orion has disconnected") != std::string::npos);
    }
    DOCTEST_CHECK(saved_slot == (saves ? 9 : -1));
    DOCTEST_CHECK(ended_for_player == (leaves ? 1 : -1));
    if (saves) {
        DOCTEST_CHECK(saved_objectives[1] == PLAYER_OBJECTIVE_HUMAN);
    }
    DOCTEST_CHECK(players[1].objectives == (takes_over ? PLAYER_OBJECTIVE_DIPLOMATIC : PLAYER_OBJECTIVE_HUMAN));
    DOCTEST_CHECK(static_cast<int>(players[1].network_player_id) == (takes_over ? -1 : 101));
}

DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "dropping the player currently supplying orders releases the host wait") {
    game::current_state.player_count = 3;
    NETMOX::net.local_net_id = NETMOX::net.net_host_id = players[0].network_player_id;
    NETMOX::net.num_connected_players = 3;
    NETMOX::net.host_sync_counter = 1;
    NETMOX::net.host_active_player_id = game::id_player{1};
    NETMOX::net.sync_state = NET_SYNC_STATE_HOST_RECEIVING_PLAYER_DATA;

    NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{1});

    DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_HOST_WAITING_FOR_ORDERS);
    DOCTEST_CHECK(NETMOX::net.host_active_player_id.get() == game::NO_PLAYER);
    DOCTEST_CHECK(NETMOX::net.host_orders_received_flags[1] == 1);
    DOCTEST_CHECK(NETMOX::net.host_sync_counter == 2);
}

DOCTEST_TEST_CASE("a live non-lowest host remains the recovery authority when another client disconnects") {
    for (int local_slot : {0, 2}) {
        Network_Flags_Fixture_ fixture;
        test::s_saved_value silent(MULTPLAY::silent_player_drop);
        test::s_saved_value confirm(TEST_NETTURN_DROP::confirm_hook);
        test::s_saved_value prompt(TEST_NETTURN_DROP::prompt);
        test::s_saved_value stars(game::current_state.stars);
        test::s_saved_value order(game::current_state.star_order);
        game::current_state.stars.clear();
        game::current_state.star_order.clear();
        game::current_state.player_count = 3;
        MOX::local_player = game::id_player{static_cast<uint32_t>(local_slot)};
        MULTPLAY::silent_player_drop = false;
        TEST_NETTURN_DROP::prompt.clear();
        TEST_NETTURN_DROP::confirm_hook = [](const char*) { return 1; };
        NETMOX::net.net_host_id = fixture.players[local_slot].network_player_id;
        NETMOX::net.host_election_id = fixture.players[2].network_player_id;
        NETMOX::net.host_election_winner_id = fixture.players[2].network_player_id;
        NETMOX::net.local_net_id = -1;
        NETMOX::net.sync_state = NET_SYNC_STATE_READY;
        NETMOX::net.num_connected_players = 3;
        DOCTEST_CHECK(NETMOX::Is_Disconnect_Recovery_Host(game::current_state, game::id_player{1}, fixture.players[2].network_player_id));
        DOCTEST_CHECK_FALSE(NETMOX::Is_Disconnect_Recovery_Host(game::current_state, game::id_player{1}, fixture.players[0].network_player_id));
        NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{1});
        DOCTEST_CHECK(TEST_NETTURN_DROP::prompt.empty() == (local_slot != 2));
        DOCTEST_CHECK((NETMOX::net.host_election_id == 102));
        DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 102));
        DOCTEST_CHECK((NETMOX::net.net_host_id == fixture.players[local_slot].network_player_id));
        DOCTEST_CHECK((fixture.players[1].network_player_id == (local_slot == 2 ? -1 : 101)));
    }
}

DOCTEST_TEST_CASE_FIXTURE(Network_Flags_Fixture_, "host disconnect hands authority to an eligible human rather than a connected AI slot") {
    test::s_saved_value silent(MULTPLAY::silent_player_drop);
    test::s_saved_value stars(game::current_state.stars);
    test::s_saved_value order(game::current_state.star_order);
    MULTPLAY::silent_player_drop = true;
    game::current_state.stars.clear();
    game::current_state.star_order.clear();
    game::current_state.player_count = 3;
    MOX::local_player = game::id_player{1};
    players[0].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    NETMOX::net.net_host_id = players[1].network_player_id;
    NETMOX::net.host_election_id = players[2].network_player_id;
    NETMOX::net.host_election_winner_id = players[2].network_player_id;
    NETMOX::net.local_net_id = players[2].network_player_id;
    NETMOX::net.num_connected_players = 3;
    DOCTEST_CHECK_FALSE(NETMOX::Is_Disconnect_Recovery_Host(game::current_state, game::id_player{2}, players[0].network_player_id));
    DOCTEST_CHECK(NETMOX::Is_Disconnect_Recovery_Host(game::current_state, game::id_player{2}, players[1].network_player_id));
    NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{2});
    DOCTEST_CHECK((players[2].network_player_id == -1));
    DOCTEST_CHECK((NETMOX::net.host_election_id == 101));
    DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 101));
    DOCTEST_CHECK((NETMOX::net.local_net_id == 101));
    DOCTEST_CHECK((NETMOX::net.net_host_id == 101));
}

DOCTEST_TEST_CASE("client handles host disconnect when local player becomes recovery coordinator") {
    s_player players[3]{};

    players[0].network_player_id = 202;
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[0].eliminated = 0;

    players[1].network_player_id = 101;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].eliminated = 0;

    players[2].network_player_id = 303;
    players[2].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].eliminated = 0;

    for (uint32_t i = 0; i < std::size(players); ++i) {
        game::current_state.players[i] = players[i];
        game::current_state.players[i].id = game::id_player{i};
    }
    MOX::local_player = game::id_player{0};
    game::current_state.player_count = 3;
    test_stars::Resize(0);

    NETMOX::net = {};
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    NETMOX::net.host_election_id = 101;
    NETMOX::net.host_election_winner_id = 101;
    NETMOX::net.num_connected_players = 3;

    NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{1});

    DOCTEST_CHECK((game::current_state.players[1].network_player_id == -1));
    DOCTEST_CHECK(NETMOX::net.num_connected_players == 2);
    DOCTEST_CHECK(NETMOX::net.players_hit_next_turn[1] == 1);
    DOCTEST_CHECK(NETMOX::net.host_election_id == 202);
    DOCTEST_CHECK((NETMOX::net.host_election_winner_id == 202));
    DOCTEST_CHECK(NETMOX::net.local_net_id == 202);
}

DOCTEST_TEST_CASE("local player disconnect is ignored") {
    s_player players[2]{};

    players[0].network_player_id = 202;
    players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[1].network_player_id = 101;
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;

    for (uint32_t i = 0; i < std::size(players); ++i) {
        game::current_state.players[i] = players[i];
        game::current_state.players[i].id = game::id_player{i};
    }
    MOX::local_player = game::id_player{0};
    game::current_state.player_count = 2;
    test_stars::Resize(0);

    NETMOX::net = {};
    NETMOX::net.is_network_active = 1;
    NETMOX::net.net_host_id = 101;
    NETMOX::net.local_net_id = 202;
    NETMOX::net.num_connected_players = 2;

    NETMOX::Handle_Network_Player_Disconnected(game::current_game, game::id_player{0});

    DOCTEST_CHECK((game::current_state.players[0].network_player_id == 202));
    DOCTEST_CHECK(NETMOX::net.num_connected_players == 2);
}

}
