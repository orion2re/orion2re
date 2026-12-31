#include "pch.h"
#include "session_packet_serialization.h"

#include "game/savegame.h"
#include "game/game_origin.h"
#include "lua/lua_network.h"

namespace NETTURN {

    char* waiting_message_fmt;

    namespace {
        const std::vector<uint8_t>* turn_checkpoint;

        bool Serialize_Autosave(const game::s_game& owner, std::vector<uint8_t>& bytes) {
            bytes.resize(SAVEGAME::BUFFER_CAPACITY);
            SERIAL::Writer_ writer(bytes.data(), SAVEGAME::BUFFER_CAPACITY, "Multiplayer autosave overflow");
            std::string error;
            const char description[sizeof(SAVEGAME::s_metadata::description)] = "(Auto Save)";
            if (!SAVEGAME::Write_Game(owner, game::current_session, MOX::settings, game_origin::state,
                    &writer, description, owner.world.random_seed, &error)) {
                SDL_Log("Unable to serialize multiplayer autosave: %s", error.c_str());
                bytes.clear();
                return false;
            }
            bytes.resize(writer.Length());
            return true;
        }

        struct Turn_Checkpoint {
            std::vector<uint8_t> bytes;
            const std::vector<uint8_t>* prior = nullptr;

            explicit Turn_Checkpoint(const game::s_game& owner) {
                if (!MULTPLAY::silent_player_drop) {
                    Serialize_Autosave(owner, bytes);
                }
                prior = std::exchange(turn_checkpoint, &bytes);
            }

            ~Turn_Checkpoint() { turn_checkpoint = prior; }
            Turn_Checkpoint(const Turn_Checkpoint&) = delete;
            Turn_Checkpoint& operator=(const Turn_Checkpoint&) = delete;
        };
    }

    const s_player* __cdecl Determine_Lowest_Active_Host_Player(const s_player* players, int32_t num_players) {
        if (players == nullptr || num_players <= 0 || num_players > MAX_PLAYERS) return nullptr;
        const auto slot = NETMOX::Determine_Host_Player(players, num_players, -1);
        return slot < 0 ? nullptr : &players[slot];
    }

    void Confirm_Player_Drop(game::s_game& owner, game::id_player player) {
        const auto& name = owner.world.players.at(player.id).name;
        const auto* checkpoint = turn_checkpoint;
        const bool mid_turn = checkpoint != nullptr;
        bool save_failed = false;
        while (true) {
            char message[320];
            snprintf(message, sizeof(message),
                "%sPlayer %.*s has disconnected. Continue with AI controlling their empire?\n\n"
                "Choose No to %s and return to the main menu.",
                save_failed ? "Autosave failed.\n\n" : "",
                (int)sizeof(name), name[0] != '\0' ? name : "(unnamed)",
                mid_turn ? "autosave from the start of turn resolution" : "autosave");
            if (GENDRAW::Do_Confirmation_Box(owner, message) != 0) {
                return;
            }
            std::vector<uint8_t> current_save;
            if (!mid_turn) {
                Serialize_Autosave(owner, current_save);
            }
            const auto& save = mid_turn ? *checkpoint : current_save;
            if (!save.empty() && FILEDEF::Write_Autosave(save.data(), save.size())) {
                netcode::Net_End_Game_After_Save(owner.world, player);
                throw netcode::session_lost{netcode::e_session_end_reason::local_save};
            }
            save_failed = true;
        }
    }

    void Net_Next_Turn(game::s_game& owner) {
        auto& world = owner.world;
        s_net_chat chat_buffer;
        s_net_election_msg election_msg;

        CMBTFIR2::Save_Artemis_Random_Seed(world.random_seed);

        if (legacy_world::Encode_Player_Slot(world.players.at(MOX::local_player.id).surrender_to) != -1) {
            NETMOX::Human_Surrenders(owner, MOX::local_player);
            NETSTART::Mox_Net_Uninit(world);
            MOX::current_screen = 10;
            MOX::return_screen = 10;
            MOX::previous_screen = 10;
            return;
        }

        NETMOX::net.human_diplomacy_request_mask.reset();
        NETMOX::net.players_active_mask.reset();
        memset(&chat_buffer, 0, sizeof(chat_buffer));
        CHAT::chat_info = &chat_buffer;

        MULTPLAY::Load_Net_Next_Turn_Screen(owner, 0);
        fields::Assign_Auto_Function(MULTPLAY::Draw_Net_Next_Turn_Screen, 1);
        MULTPLAY::Add_Net_Next_Turn_Fields(world);

        NETMOX::net.sync_state = NET_SYNC_STATE_NEXT_TURN_READY;
        NETMOX::net.players_hit_next_turn[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;

        if (NETMOX::net.host_election_player_rank[legacy_world::Encode_Player_Slot(MOX::local_player)] == -1) {
            NETMOX::net.host_election_player_rank[legacy_world::Encode_Player_Slot(MOX::local_player)] = (int8_t)legacy_world::Encode_Player_Slot(MOX::local_player);
        }

        election_msg.hit_next_turn = 1;

        for (int i = 0; i < world.player_count; ++i) {
            if (world.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                if (legacy_world::Encode_Player_Slot(MOX::local_player) != i) {
                    election_msg.rank = (int32_t)NETMOX::net.host_election_player_rank[legacy_world::Encode_Player_Slot(MOX::local_player)];
                    auto bytes = NETPROTO::Encode_Election_Rank(election_msg.rank, election_msg.hit_next_turn);
                    NETMOX::Mox_Send_Message(owner, world.players[i].network_player_id, NET_PACKET_HOST_ELECTION_RANK, bytes.data(), bytes.size());
                }
            }
            MULTPLAY::Chat_Box_Input_Loop(owner);
        }

        while (true) {
            NETMOX::Select_Gameplay_Host(&NETMOX::net, world.players.data(), world.player_count);

            MULTPLAY::Chat_Box_Input_Loop(owner);

            if (NETMOX::net.local_net_id != -1) {
                std::string lua_diagnostic;
                if (!orion2re::lua::Prepare_Lua_Gameplay_Host_Authority(
                        owner,
                        NETMOX::net.local_net_id,
                        NETMOX::net.net_host_id,
                        &lua_diagnostic)) {
                    exitm::Exit_With_Message(lua_diagnostic.c_str());
                }
                if (NETMOX::net.local_net_id == NETMOX::net.net_host_id) {
                    Host_Next_Turn(owner);
                } else {
                    Client_Next_Turn(owner);
                }

                NETMOX::net.players_active_mask.reset();
                NETMOX::net.human_diplomacy_request_mask.reset();
                CHAT::chat_info = nullptr;

                if (world.players.at(MOX::local_player.id).eliminated == 0) {
                    ERICNET::Mox_Play_Sound(0x33);
                    MOX::previous_screen = SCREEN_NET_NEXT_TURN;
                    MOX::current_screen = SCREEN_REPORTS;
                    return;
                }

                ERIC::Play_Loose_Flic(owner);
                while (netcode::Net_Is_Sending()) {
                    RUSS::Mox_Update(owner);
                }

                NETSTART::Mox_Net_Uninit(world);
                MOX::game_type = 0;
                MOX::previous_screen = SCREEN_NET_NEXT_TURN;
                MOX::current_screen = SCREEN_MAIN_MENU;
                return;
            }
        }
    }

    char* __cdecl Load_Netturn_Strings(char* string_block) {
        waiting_message_fmt = string_block;

        char* next_ptr = waiting_message_fmt + strlen(waiting_message_fmt) + 1;

        return next_ptr + strlen(next_ptr) + 1;
    }

    void Host_Next_Turn(game::s_game& owner) {
        auto& world = owner.world;
        NETMOX::Net_Debug_Log(
            "Host_Next_Turn_: start local_player=%d stardate=%u connected=%d",
            (int)legacy_world::Encode_Player_Slot(MOX::local_player),
            (unsigned int)world.stardate,
            (int)NETMOX::net.num_connected_players);
        NETMOX::Clear_Leader_Deassignments();
        NETMOX::net.host_sync_counter = 0;

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; ++i) {
                if (world.players[i].objectives != PLAYER_OBJECTIVE_HUMAN || legacy_world::Encode_Player_Slot(MOX::local_player) == i || world.players[i].eliminated != 0) {
                    NETMOX::net.host_sync_counter++;
                    NETMOX::net.host_orders_received_flags[i] = 1;
                }
            }
        }

        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_WAITING_FOR_ORDERS;
        if (NETMOX::net.host_sync_counter >= world.player_count) {
            NETMOX::net.sync_state = NET_SYNC_STATE_HOST_BEGIN_TURN;
        }

        while (NETMOX::net.sync_state != NET_SYNC_STATE_HOST_BEGIN_TURN) {
            for (int i = 0; i < world.player_count; ++i) {
                MULTPLAY::Chat_Box_Input_Loop(owner);
                if (NETMOX::net.sync_state == NET_SYNC_STATE_HOST_BEGIN_TURN) {
                    break;
                }

                if (NETMOX::net.players_hit_next_turn[i] != 0 && NETMOX::net.player_is_active_flags[i] != 0) {
                    NETMOX::net.player_is_active_flags[i] = 0;
                    NETMOX::net.host_active_player_id = world.players.at(i).id;
                }

                if (NETMOX::net.host_active_player_id.get() != game::NO_PLAYER) {
                    break;
                }
            }

            if (NETMOX::net.host_active_player_id.get() != game::NO_PLAYER) {
                NETMOX::net.sync_state = NET_SYNC_STATE_HOST_RECEIVING_PLAYER_DATA;
                NETMOX::Net_Debug_Log(
                    "Host_Next_Turn_: requesting game orders from player=%d host_sync_counter=%d",
                    legacy_world::Encode_Player_Slot(NETMOX::net.host_active_player_id.get()),
                    (int)NETMOX::net.host_sync_counter);
                NETMOX::Mox_Send_Message(owner, world.players.at(NETMOX::net.host_active_player_id.get().id).network_player_id, NET_PACKET_SEND_GAME_ORDERS_REQUEST, nullptr, 0);

                while (NETMOX::net.sync_state == NET_SYNC_STATE_HOST_RECEIVING_PLAYER_DATA) {
                    MULTPLAY::Chat_Box_Input_Loop(owner);
                }

                NETMOX::Net_Debug_Log(
                    "Host_Next_Turn_: received game orders from player=%d bytes=%u next_sync=%u",
                    legacy_world::Encode_Player_Slot(NETMOX::net.host_active_player_id.get()),
                    (unsigned int)NETMOX::net.total_bytes_received,
                    (unsigned int)NETMOX::net.sync_state);
                // A disconnect can end the wait without delivering a packet.
                if (NETMOX::net.network_data_ptr == nullptr) continue;
                const auto player = NETMOX::net.host_active_player_id.get().id;
                const bool valid = player < world.player_count;
                const bool connected = valid && world.players[player].network_player_id != -1;
                const bool accepted = !connected || NETMOX::Decode_Game_Orders(
                    owner, NETMOX::net.network_data_ptr, NETMOX::net.total_bytes_received, world.players[player].id);
                NETMOX::net.network_data_ptr = nullptr;
                NETMOX::net.total_bytes_received = 0;
                allocate::Pop_Block(MOX::screen_seg);
                NETMOX::net.host_active_player_id = game::NO_PLAYER;
                if (!accepted) {
                    exitm::Exit_With_Message("Invalid multiplayer game orders; turn not advanced.");
                    return;
                }
                if (valid && !NETMOX::net.host_orders_received_flags[player]) {
                    NETMOX::net.host_orders_received_flags[player] = 1;
                    if (++NETMOX::net.host_sync_counter >= world.player_count) {
                        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_BEGIN_TURN;
                    }
                }
            }
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);
        COLCALC::No_Op1();
        NETMOX::net.sync_phase_active_flag = 0;

        std::ranges::fill(NETMOX::net.player_net_info, s_net_player_info{});

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; ++i) {
                NETMOX::net.player_net_info[i].combat_attacker_id = game::NO_OWNER;
                NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_READY;
            }
        }

        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
        {
            const Turn_Checkpoint checkpoint(owner);
            NEXTTURN::Next_Turn(owner, AIDATA::state);
        }

        NETMOX::net.host_election_winner_id = NETMOX::net.net_host_id;
        Net_Init_Host_Election();
        NETMOX::net.field130_0x1a4 = 0;

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; ++i) {
                if (legacy_world::Encode_Player_Slot(MOX::local_player) != i && world.players[i].network_player_id != -1 && world.players[i].eliminated != 0) {
                    NETMOX::Mox_Send_Message(owner, world.players[i].network_player_id, NET_PACKET_FORCE_PLAYER_ELIMINATED, nullptr, 0);
                    world.players[i].objectives = 0;
                    world.players[i].network_player_id = -1;
                    NETMOX::net.num_connected_players--;
                    RUSS::Mox_Update(owner);
                }
            }
        }

        NETMOX::Net_Debug_Log(
            "Host_Next_Turn_: broadcasting differential stardate=%u connected=%d",
            (unsigned int)world.stardate,
            (int)NETMOX::net.num_connected_players);
        NETMOX::Broadcast_Game_Data_Differential(owner, 0);

        if (world.players.at(MOX::local_player.id).eliminated == 0) {
            NETMOX::net.player_race_selected_flags[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;
            memset(NETMOX::net.player_phase_ready_sent_flags, 0, sizeof(NETMOX::net.player_phase_ready_sent_flags));
            NETMOX::net.sync_state = NET_SYNC_STATE_READY;

            if (world.player_count > 0) {
                for (int i = 0; i < world.player_count; ++i) {
                    NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_READY;
                    NETMOX::net.player_net_info[i].diplomacy_target_id = game::NO_PLAYER;
                }
            }

            MAINSCR::Update_Ship_Icons_In_Between_Turns(world);

            if (NETMOX::net.num_connected_players == 1) {
                NETSTART::Mox_Net_Uninit(world);
                MOX::game_type = 0;
                world.report_progress.something_interesting_happened[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;
            }
        }

        NETMOX::Net_Debug_Log(
            "Host_Next_Turn_: done stardate=%u sync=%u connected=%d",
            (unsigned int)world.stardate,
            (unsigned int)NETMOX::net.sync_state,
            (int)NETMOX::net.num_connected_players);
    }

    int8_t Must_Broadcast_AI_Player_Data(const game::s_game_state& world) {
        int16_t num_players = world.player_count;

        for (int i = 0; i < num_players; ++i) {
            const auto sync_mask = NETMOX::net.players_sync_mask[i];

            for (int j = 0; j < num_players; ++j) {
                if (sync_mask.test_slot(j)) {
                    return 1;
                }
            }
        }

        return 0;
    }

    void __cdecl Net_Init_Host_Election() {
        memset(
            NETMOX::net.host_election_player_rank,
            -1,
            sizeof(NETMOX::net.host_election_player_rank));
        memset(
            NETMOX::net.host_election_rank_sync_cache,
            -1,
            sizeof(NETMOX::net.host_election_rank_sync_cache));
        memset(
            NETMOX::net.players_hit_next_turn,
            0,
            sizeof(NETMOX::net.players_hit_next_turn));

        NETMOX::net.local_net_id = -1;
        NETMOX::net.host_active_player_id = game::NO_PLAYER;
        NETMOX::net.field23_0xc6 = 0;
        NETMOX::net.diplomacy_initiator_id = game::NO_PLAYER;

        memset(
            NETMOX::net.host_orders_received_flags,
            0,
            sizeof(NETMOX::net.host_orders_received_flags));

        memset(
            NETMOX::net.player_is_active_flags,
            0,
            sizeof(NETMOX::net.player_is_active_flags));
        memset(
            NETMOX::net.player_race_selected_flags,
            0,
            sizeof(NETMOX::net.player_race_selected_flags));
    }

    void Client_Next_Turn(game::s_game& owner) {
        auto& world = owner.world;
        const auto ids = NETMOX::Diagnostic_Network_Ids(NETMOX::net);
        NETMOX::Net_Debug_Log(
            "Client_Next_Turn_: start local_player=%d stardate=%u own_net_id=%d turn_host_net_id=%d sync=%u",
            (int)legacy_world::Encode_Player_Slot(MOX::local_player),
            (unsigned int)world.stardate,
            (int)ids.own_net_id,
            (int)ids.turn_host_net_id,
            (unsigned int)NETMOX::net.sync_state);

        NETMOX::net.network_data_ptr = nullptr;
        NETMOX::net.total_bytes_received = 0;

        NETMOX::Mox_Send_Message(owner, NETMOX::net.local_net_id, NET_PACKET_TURN_END_REQUEST, nullptr, 0);
        NETMOX::Net_Debug_Log("Client_Next_Turn_: sent TURN_END_REQUEST");

        do {
            MULTPLAY::Chat_Box_Input_Loop(owner);
        } while (NETMOX::net.sync_state == NET_SYNC_STATE_NEXT_TURN_READY);

        NETMOX::Net_Debug_Log(
            "Client_Next_Turn_: left NEXT_TURN_READY sync=%u",
            (unsigned int)NETMOX::net.sync_state);

        std::optional<Turn_Checkpoint> checkpoint;
        {
            auto& session = NETMOX::network_session;
            auto& targets = session.combat_targets.emplace();
            auto& presence = session.received_combat_presence.emplace();
            while (NETTURN::Must_Broadcast_AI_Player_Data(world)) {
                MULTPLAY::Chat_Box_Input_Loop(owner);
            }

            NETMOX::Send_Game_Orders(owner);
            NETMOX::Net_Debug_Log(
                "Client_Next_Turn_: sent game orders sync=%u",
                (unsigned int)NETMOX::net.sync_state);
            checkpoint.emplace(owner);
            COMBFIND::Client_Combat_Loop(owner, targets, &presence);
            session.received_combat_presence.reset();
            session.combat_targets.reset();
        }

        strlcpy(MOX::temp_string, NETTURN::waiting_message_fmt, sizeof(MOX::temp_string));
        NETMOX::Net_Debug_Log("Client_Next_Turn_: waiting for broadcast game data payload");

        while (NETMOX::net.network_data_ptr == nullptr && world.players.at(MOX::local_player.id).eliminated == 0) {
            MULTPLAY::Chat_Box_Input_Loop(owner);
        }

        if (world.players.at(MOX::local_player.id).eliminated == 0) {
            NETMOX::Net_Debug_Log(
                "Client_Next_Turn_: received payload bytes=%u sync=%u",
                (unsigned int)NETMOX::net.total_bytes_received,
                (unsigned int)NETMOX::net.sync_state);
            while (!NETMOX::Decode_Broadcast_Game_Data_Differential(owner, NETMOX::net.network_data_ptr, NETMOX::net.total_bytes_received, 0)) {
                exitm::Exit_With_Message("craziness");
            }

            memset(NETMOX::net.player_phase_ready_sent_flags, 0, sizeof(NETMOX::net.player_phase_ready_sent_flags));
            NETMOX::net.network_data_ptr = nullptr;
            allocate::Pop_Block(MOX::screen_seg);
            NETMOX::net.sync_state = NET_SYNC_STATE_READY;

            MAINSCR::Update_Ship_Icons_In_Between_Turns(world);

            if (NETMOX::net.num_connected_players == 1) {
                NETSTART::Mox_Net_Uninit(world);
                MOX::game_type = 0;
            }

            NETMOX::Net_Debug_Log(
                "Client_Next_Turn_: decode complete stardate=%u sync=%u connected=%d",
                (unsigned int)world.stardate,
                (unsigned int)NETMOX::net.sync_state,
                (int)NETMOX::net.num_connected_players);
        }

    }
} // namespace NETTURN
