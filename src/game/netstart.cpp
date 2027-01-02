#include "pch.h"
#include "session_packet_serialization.h"
#include "player_network_serialization.h"

#include "config/config_loader.h"
#include "config/config_snapshot.h"
#include "game/netstart_roster.h"
#include "game/game_wire_version.h"
#include "game/serialization.h"
#include "lua/lua_game_setup.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_network.h"

namespace NETSTART {
    char* dialing_failed_error;
    char* really_begin_game_with_unused_slots_msg;
    char* really_start_with_only_1_msg;
    char* no_more_player_slots_error;
    char* game_full_string;
    char* answering_failed_error;
    char* windows_string;

    char s_myname_005597dc[7] = "myname";

    namespace {
        bool Network_Lua_Is_Available(game::s_game& owner) {
            std::string diagnostic;
            const auto* runtimes = orion2re::lua::Get_Active_Mod_Runtimes(owner);
            if (!runtimes || orion2re::lua::Check_Network_Mod_Runtime_Compatibility(runtimes, &diagnostic)) {
                return true;
            }
            GENDRAW::Message_Box(owner, diagnostic.c_str());
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            return false;
        }

        const char* Network_Initialization_Error() {
            const char* diagnostic = netcode::Net_Initialization_Error();
            return diagnostic[0] != '\0' ? diagnostic : NETSTRAT::comm_failure_string;
        }

        bool Dispatch_Initialized(game::s_game& owner) {
            std::string diagnostic;
            if (orion2re::lua::Dispatch_Active_Initialized_Event(owner,
                    &diagnostic)) {
                return true;
            }
            GENDRAW::Message_Box(owner, diagnostic.c_str());
            return false;
        }

        void Send_Configured_Setup_Message(game::s_game& owner, uint16_t packet_id,
            const void* prefix,
            uint32_t prefix_size) {
            std::string lua_diagnostic;
            const auto* runtimes = orion2re::lua::Get_Active_Mod_Runtimes(owner);
            if (runtimes && !orion2re::lua::Check_Network_Mod_Runtime_Compatibility(runtimes, &lua_diagnostic)) {
                exitm::Exit_With_Message(lua_diagnostic.c_str());
            }
            const config::s_active_config* active_config =
                config::Get_Active_Config(owner);
            if (active_config == nullptr) {
                exitm::Exit_With_Message("network configuration is not initialized");
            }
            const config::s_prepared_config_snapshot* snapshot = nullptr;
            config::s_cfg_diagnostic config_diagnostic;
            if (!config::Get_Prepared_Active_Config_Snapshot(owner,
                    &config::synchronized_config_snapshot,
                    &snapshot,
                    &config_diagnostic)) {
                exitm::Exit_With_Message("unable to read network configuration");
            }
            const uint32_t snapshot_size =
                static_cast<uint32_t>(snapshot->bytes.size());
            uint8_t commit[16] = {};
            uint32_t commit_size = 0;
            if (!orion2re::lua::Write_Lua_Network_Setup_Commit(
                    commit, sizeof(commit), &commit_size)) {
                exitm::Exit_With_Message(
                    "Lua network setup commit is unavailable");
            }
            if (snapshot_size == 0 ||
                prefix_size > UINT32_MAX - commit_size ||
                prefix_size + commit_size > UINT32_MAX - snapshot_size) {
                exitm::Exit_With_Message("network configuration packet too large");
            }
            const uint32_t packet_size =
                prefix_size + commit_size + snapshot_size;
            allocate::Push_Block(MOX::screen_seg);
            void* packet = allocate::Allocate_Next_Block(
                MOX::screen_seg, packet_size);
            SERIAL::Writer_ writer(
                packet, packet_size, "network configuration packet overflow");
            writer.Write_Bytes(prefix, prefix_size);
            if (commit_size != 0) {
                writer.Write_Bytes(commit, commit_size);
            }
            config::Write_Prepared_Config_Snapshot(&writer, snapshot);
            NETMOX::Mox_Send_Message(owner,
                (int16_t)netadapter::NETADAPTER_BROADCAST_EXCLUDING_SELF,
                packet_id,
                packet,
                writer.Length());
            allocate::Pop_Block(MOX::screen_seg);
        }

        void Ensure_Net_Game_Name() {
            if (NETMOX::net.cur_game_name[0] != '\0') {
                return;
            }

            if (MOX::settings.net_game_name[0] == '\0') {
                memcpy(MOX::settings.net_game_name, "Moo II ", sizeof("Moo II "));
                MOX::settings.net_game_name[6] = (char)('a' + ((int32_t)clock() % 26));
            }

            strlcpy(NETMOX::net.cur_game_name, MOX::settings.net_game_name, sizeof(NETMOX::net.cur_game_name));
        }
    } // namespace

    int8_t Net_Select_Race(game::s_game& owner) {
        auto& world = owner.world;
        uint8_t fade_flag;
        s_player* local_player = &world.players.at(MOX::local_player.id);

        RACESEL::Race_Selection_Screen(owner, local_player);

        local_player->objectives = PLAYER_OBJECTIVE_HUMAN;
        MULTPLAY::Reload_Generating_Map_Info();

        MISC::Fade_Into_Screen(owner, MULTPLAY::Draw_Generic_Net_Info_Screen, &fade_flag, 11);
        MULTPLAY::Draw_Generic_Net_Info_Screen();
        RUSS::Mox_Sync_Update(owner);

        NETMOX::net.network_data_ptr = nullptr;
        NETMOX::net.sync_state = NET_SYNC_STATE_WAITING_FOR_GAME_DATA;

        auto packet = NETPROTO::Encode_Player(*local_player, world);
        NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_PLAYER_SETUP, &packet, sizeof(packet));

        while (NETMOX::net.network_data_ptr == nullptr) {
            fields::Get_Input(owner);
            MULTPLAY::Draw_Generic_Net_Info_Screen();
            RUSS::Mox_Sync_Update(owner);
        }

        NETMOX::Decode_Broadcast_Game_Data_Differential(owner, NETMOX::net.network_data_ptr, NETMOX::net.total_bytes_received, 1);
        memset(NETMOX::net.player_phase_ready_sent_flags, 0, sizeof(NETMOX::net.player_phase_ready_sent_flags));
        NETMOX::net.network_data_ptr = nullptr;
        allocate::Pop_Block(MOX::screen_seg);
        NETMOX::net.sync_state = NET_SYNC_STATE_READY;

        MOX2::Init_Map_Pictures_Default_(owner);
        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        MAPGEN::Init_Main_Screen(world, MOX::settings.galaxy_size);
        HAROLD::Harold_Init();
        MOX2::Init_Map_Defaults(owner.world);
        MAINSCR2::main_screen_fade_in_flag = 1;
        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);

        return 1;
    }

    char* __cdecl Load_Netstart_Strings(char* buffer) {
        char* current = buffer;

        windows_string = current;
        current += strlen(current) + 1;

        NETSTRAT::comm_failure_string = current;
        current += strlen(current) + 1;

        game_full_string = current;
        current += strlen(current) + 1;

        current += strlen(current) + 1;

        answering_failed_error = current;
        current += strlen(current) + 1;

        no_more_player_slots_error = current;
        current += strlen(current) + 1;

        dialing_failed_error = current;
        current += strlen(current) + 1;

        really_begin_game_with_unused_slots_msg = current;
        current += strlen(current) + 1;

        really_start_with_only_1_msg = current;
        current += strlen(current) + 1;

        return current;
    }

    uint8_t Join_Net_Screen(game::s_game& owner) {
        auto& world = owner.world;
        if (!Network_Lua_Is_Available(owner)) {
            return 0;
        }
        uint8_t result = 0;
        uint8_t fade_status;
        const char* myname_str = s_myname_005597dc;

        NETMOX::net.sync_state = NET_SYNC_STATE_CLIENT_JOINING;

        NETTURN::Net_Init_Host_Election();
        MULTPLAY::Reload_Initializing_Net_Info();
        fields::Assign_Auto_Function(MULTPLAY::Draw_Generic_Net_Info_Screen, 1);
        MISC::Fade_Into_Screen(owner, MULTPLAY::Draw_Generic_Net_Info_Screen, &fade_status, 11);
        MULTPLAY::Draw_Generic_Net_Info_Screen();
        RUSS::Mox_Sync_Update(owner);
        RUSS::Mox_Update(owner);

        if (!netcode::Do_Net_Init(owner, NETMOX::net.mode, NETMOX::Receive_Message, &NETMOX::net)) {
            RUSS::Mox_Update(owner);
            GENDRAW::Message_Box(owner, Network_Initialization_Error());
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            return 0;
        }

        if (NETMOX::net.mode == 0 || NETMOX::net.mode == 1) {
            MULTPLAY::Choose_Multi_Network_Game_Screen(owner);
            if (NETMOX::net.cur_session_id == 0) {
                MOX::current_screen = SCREEN_MULTI_PLAYER;
                NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
                return 0;
            }

            if (!netcode::Net_Join_Game(owner, NETMOX::net.cur_session_id, "", myname_str)) {
                MULTPLAY::Reload_Initializing_Net_Info();
                const char* diagnostic = netcode::Net_Join_Error();
                GENDRAW::Message_Box(owner, diagnostic[0] != '\0'
                        ? diagnostic
                        : NETSTART::game_full_string);
                NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
                MOX::current_screen = SCREEN_MULTI_PLAYER;
                NETSTART::Mox_Net_Uninit(world);
                return 0;
            }
        } else {
            GENDRAW::Message_Box(owner, NETSTRAT::comm_failure_string);
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            NETSTART::Mox_Net_Uninit(world);
            return 0;
        }

        NETMOX::net.is_network_active = 1;
        NETMOX::net.net_host_id = netcode::Net_Host_ID();
        MULTPLAY::Reload_Join_Net_Screen();
        fields::Clear_Fields();
        fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
        fields::Assign_Auto_Function(MULTPLAY::Draw_Generic_Net_Info_Screen, 2);

        memset(RACESEL::color_flag, 0, sizeof(RACESEL::color_flag));
        memset(RACESEL::race_flag, 0, sizeof(RACESEL::race_flag));

        while (NETMOX::net.sync_state == NET_SYNC_STATE_CLIENT_JOINING) {
            fields::Get_Input(owner);
            MULTPLAY::Draw_Generic_Net_Info_Screen();
            RUSS::Mox_Sync_Update(owner);
        }

        if (NETMOX::net.sync_state == NET_SYNC_STATE_CLIENT_NO_AVAILABLE_SLOT) {
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            NETSTART::Mox_Net_Uninit(world);
            GENDRAW::Message_Box(owner, NETSTART::no_more_player_slots_error);
            return 0;
        }

        uint8_t sync_status[NETPROTO::NETWORK_SYNC_STATUS_BYTES];
        SERIAL::Writer_ sync_writer(sync_status, sizeof(sync_status), "network sync status overflow");
        sync_writer.Write_Uint32(MOX::nebula_screen_seg != nullptr);
        if (NETMOX::net.sync_state == NET_SYNC_STATE_CLIENT_SELECT_RACE) {
            NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_NETWORK_SYNC_STATUS, sync_status, sizeof(sync_status));
            result = (uint8_t)NETSTART::Net_Select_Race(owner);
        } else if (NETMOX::net.sync_state == NET_SYNC_STATE_CLIENT_PICK_POSITION) {
            NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_NETWORK_SYNC_STATUS, sync_status, sizeof(sync_status));
            result = (uint8_t)NETSTART::Net_Pick_Position(owner);
            if (!result) {
                NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
                MOX::current_screen = SCREEN_MULTI_PLAYER;
                NETSTART::Mox_Net_Uninit(world);
            }
        }

        return result;
    }

    uint8_t Start_Net_Screen(game::s_game& owner) {
        auto& world = owner.world;
        if (!Network_Lua_Is_Available(owner)) {
            return 0;
        }
        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_STARTUP;
        NETTURN::Net_Init_Host_Election();
        MULTPLAY::Reload_Initializing_Net_Info();
        fields::Assign_Auto_Function(MULTPLAY::Draw_Generic_Net_Info_Screen, 1);

        uint8_t unused;
        MISC::Fade_Into_Screen(owner, MULTPLAY::Draw_Generic_Net_Info_Screen, &unused, 11);
        MULTPLAY::Draw_Generic_Net_Info_Screen();
        RUSS::Mox_Sync_Update(owner);

        if (netcode::Do_Net_Init(owner, NETMOX::net.mode, NETMOX::Receive_Message, &NETMOX::net) == 0) {
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            GENDRAW::Message_Box(owner, Network_Initialization_Error());
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            return 0;
        }

        if (NETMOX::net.mode == 0 || NETMOX::net.mode == 1) {
            if (Russ_Net_Create_Game(owner, NETMOX::net.cur_game_name, MAX_PLAYERS, "", s_myname_005597dc) == 0) {
                GENDRAW::Message_Box(owner, NETSTRAT::comm_failure_string);
                NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
                MOX::current_screen = SCREEN_MULTI_PLAYER;
                Mox_Net_Uninit(world);
                return 0;
            }
        }

        NETMOX::net.is_network_active = 1;
        NETMOX::net.net_host_id = netcode::Net_Host_ID();
        NETMOX::net.host_election_id = NETMOX::net.net_host_id;

        if (MOX::nebula_screen_seg == 0) {
            NETMOX::net.network_sync_complete_flag = 0;
        } else {
            NETMOX::net.network_sync_complete_flag = 1;
        }

        if (NETMOX::net.mode == 0 || NETMOX::net.mode == 1) {
            MULTPLAY::Reload_Waiting_For_Joiners_Screen();
            fields::Clear_Fields();
            MULTPLAY::Add_Waiting_For_Joiners_Field();
            fields::Assign_Auto_Function(MULTPLAY::Draw_Wait_For_New_Joiners_Screen, 2);
            MULTPLAY::Draw_Wait_For_New_Joiners_Screen(owner);
            RUSS::Mox_Sync_Update(owner);

            while (true) {
                int32_t input = fields::Get_Input(owner);
                MULTPLAY::Draw_Wait_For_New_Joiners_Screen(owner);
                RUSS::Mox_Sync_Update(owner);

                if (input != 0) {
                    if (netcode::Net_Get_Users(owner, nullptr) == 1) {
                        input = GENDRAW::Do_Confirmation_Box(owner, really_start_with_only_1_msg);
                    }
                    if (input != 0) {
                        break;
                    }
                }

                if (netcode::Net_Get_Users(owner, nullptr) >= MOX::settings.number_of_players) {
                    break;
                }
            }

            netcode::Net_Disable_New_Players(owner);
        }

        int16_t users[256];
        NETMOX::net.num_connected_players = static_cast<int8_t>(netcode::Net_Get_Users(owner, users));

        if (NETMOX::net.num_connected_players > MOX::settings.number_of_players) {
            NETMOX::net.num_connected_players = MOX::settings.number_of_players;
        }

        Dump_Users(owner);

        s_net_pack_start_game msg;
        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_ASSIGN_PLAYERS;
        MOX::local_player = Assign_New_Game_Network_Roster_(world.players,
            &msg,
            users,
            NETMOX::net.num_connected_players,
            NETMOX::net.net_host_id);
        if (world.creation_budget.enabled) world.creation_budget.peer = MOX::local_player;

        Dump_Users(owner);

        world.player_count = MOX::settings.number_of_players;

        msg.net_host_id = NETMOX::net.net_host_id;
        msg.num_connected_players = NETMOX::net.num_connected_players;
        msg.random_events = MOX::settings.random_events;
        msg.game_difficulty = MOX::settings.game_difficulty;
        msg.number_of_players = MOX::settings.number_of_players;
        msg.galaxy_size = MOX::settings.galaxy_size;
        msg.galaxy_age = MOX::settings.galaxy_age;
        msg.strategic_combat_flag = MOX::settings.strategic_combat_flag;
        msg.starting_civilization_level = MOX::settings.starting_civilization_level;
        msg.xenons_exist = MOX::settings.xenons_exist;

        NETPROTO::Write_Setup_Version(msg.version_string);

        memset(RACESEL::color_flag, 0, sizeof(RACESEL::color_flag));
        memset(NETMOX::net.player_connected_flags, 0, sizeof(NETMOX::net.player_connected_flags));
        memset(RACESEL::race_flag, 0, sizeof(RACESEL::race_flag));
        memset(NETMOX::net.player_color_selected_flags, 0, sizeof(NETMOX::net.player_color_selected_flags));

        NETMOX::net.sync_state = NET_SYNC_STATE_HOST_WAITING_FOR_PLAYER_SETUP;

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; i++) {
                world.players[i].color = 8;
            }
        }

        RACESEL::Race_Selection_Screen(owner, &world.players.at(MOX::local_player.id));

        NETMOX::net.player_color_selected_flags[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;
        world.players.at(MOX::local_player.id).objectives = PLAYER_OBJECTIVE_HUMAN;

        RUSS::Mox_Update(owner);

        auto prefix = NETPROTO::Encode_Setup_Prefix(msg);
        Send_Configured_Setup_Message(owner, NET_PACKET_START_GAME, prefix.data(), prefix.size());

        MULTPLAY::Reload_Wait_For_Race_Info();
        MISC::Fade_Into_Screen(owner, MULTPLAY::Draw_Generic_Net_Info_Screen, &unused, 11);

        NETMOX::net.player_connected_flags[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;

        if (NETMOX::net.num_connected_players != 0) {
            while (true) {
                MULTPLAY::Draw_Wait_For_Race_Info_Screen(owner);

                int32_t ready_count = 0;
                if (world.player_count > 0) {
                    for (int i = 0; i < world.player_count; i++) {
                        if (NETMOX::net.player_connected_flags[i] != 0) {
                            ready_count++;
                        }
                    }
                }

                fields::Get_Input(owner);
                RUSS::Mox_Sync_Update(owner);

                if (NETMOX::net.num_connected_players <= ready_count) {
                    break;
                }
            }
        }

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();

        bool initialized;
        {
            orion2re::lua::game::s_network_new_game_host_scope host_setup;
            initialized = INITGAME::Init_New_Game(owner,
                (int16_t)MOX::settings.game_difficulty,
                (int16_t)MOX::settings.galaxy_size,
                (int16_t)MOX::settings.galaxy_age,
                NEWGAME::Player_Count_For_Initialization(),
                (int16_t)MOX::settings.strategic_combat_flag,
                (int16_t)MOX::settings.starting_civilization_level);
        }
        if (!initialized) {
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            Mox_Net_Uninit(world);
            return 0;
        }
        if (world.player_count > NETMOX::net.num_connected_players) {
            for (int i = NETMOX::net.num_connected_players; i < world.player_count; i++) {
                world.players[i].network_player_id = -1;
            }
        }

        uint8_t color_used[8] = {0};

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; i++) {
                if (world.players[i].color != 8) {
                    color_used[world.players[i].color] = 1;
                }
            }
        }

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; i++) {
                if (world.players[i].color == 8) {
                    int8_t selected_color = -1;
                    int32_t num_available = 0;

                    for (int j = 0; j < 8; j++) {
                        if (color_used[j] == 0) {
                            num_available++;
                            if (game_random::Random(world, num_available) == 1) {
                                selected_color = static_cast<int8_t>(j);
                            }
                        }
                    }

                    world.players[i].color = selected_color;
                    color_used[selected_color] = 1;
                }
            }
        }

        MULTPLAY::Reload_Sending_Data_Info(owner);
        video::Set_Page_Off();
        MULTPLAY::Draw_SendGet_Net_Info_Screen();
        fields::Assign_Auto_Function(MULTPLAY::Draw_SendGet_Net_Info_Screen, 2);
        RUSS::Mox_Sync_Update(owner);

        if (NETMOX::net.network_sync_complete_flag == 0) {
            world.geometry.nebula_count = 0;
        }

        if (world.player_count > 0) {
            for (int i = 0; i < world.player_count; i++) {
                NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_READY;
                NETMOX::net.player_net_info[i].diplomacy_target_id = game::NO_PLAYER;
            }
        }

        NETMOX::net.host_election_winner_id = NETMOX::net.net_host_id;

        if (orion2re::lua::Network_Lua_Enabled(owner) &&
            !Dispatch_Initialized(owner)) {
            Mox_Net_Uninit(world);
            return 0;
        }
        NETMOX::Broadcast_Game_Data_Differential(owner, 1);

        NETMOX::net.player_race_selected_flags[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;
        memset(NETMOX::net.player_phase_ready_sent_flags, 0, sizeof(NETMOX::net.player_phase_ready_sent_flags));
        NETMOX::net.sync_state = NET_SYNC_STATE_READY;

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();

        MAPGEN::Init_Main_Screen(owner.world, MOX::settings.galaxy_size);
        HAROLD::Harold_Init();
        MOX2::Init_Map_Defaults(owner.world);

        MAINSCR2::main_screen_fade_in_flag = 1;
        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);

        return 1;
    }

    void Mox_Net_Uninit(game::s_game_state& world) {
        orion2re::lua::Reset_Lua_Network_Session();
        netcode::Net_Uninit();
        NETMOX::Clear_Leader_Deassignments();
        std::vector<uint8_t>().swap(NETMOX::network_session.snapshot_baseline);

        for (int i = 0; i < MAX_PLAYERS; ++i) {
            world.players[i].network_player_id = -1;
        }

        NETMOX::net.is_network_active = 0;
    }

    int8_t Request_Race(game::s_game& owner, uint8_t race_idx) {
        auto& world = owner.world;
        while (NETMOX::net.race_selection_changed != 0) {
            RUSS::Mox_Update(owner);
        }

        world.players.at(MOX::local_player.id).race = 14;

        if (RACESEL::race_flag[race_idx] != 0) {
            return 0;
        }

        NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_REQUEST_PLAYER_RACE, &race_idx, sizeof(race_idx));

        while (RACESEL::race_flag[race_idx] == 0) {
            RUSS::Mox_Update(owner);
        }

        return world.players.at(MOX::local_player.id).race == race_idx;
    }

    uint8_t Load_Net_Screen(game::s_game& owner) {
        auto& world = owner.world;
        if (!Network_Lua_Is_Available(owner)) {
            return 0;
        }
        uint8_t fade_flag = 0;
        uint8_t status[MAX_PLAYERS] = {0};
        s_load_net_screen_packet payload = {};
        int16_t user_list[256];

        NETMOX::net.sync_state = NET_SYNC_STATE_LOAD_GAME_HOST_SETUP;
        NETTURN::Net_Init_Host_Election();
        MULTPLAY::Reload_Initializing_Net_Info();

        fields::Assign_Auto_Function(MULTPLAY::Draw_Generic_Net_Info_Screen, 1);
        MISC::Fade_Into_Screen(owner, MULTPLAY::Draw_Generic_Net_Info_Screen, &fade_flag, 11);
        MULTPLAY::Draw_Generic_Net_Info_Screen();
        RUSS::Mox_Sync_Update(owner);

        if (netcode::Do_Net_Init(owner, NETMOX::net.mode, NETMOX::Receive_Message, &NETMOX::net) == 0) {
            GENDRAW::Message_Box(owner, Network_Initialization_Error());
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            return 0;
        }

        if (NETMOX::net.mode == 0 || NETMOX::net.mode == 1) {
            if (Russ_Net_Create_Game(owner, NETMOX::net.cur_game_name, MAX_PLAYERS, "", s_myname_005597dc) == 0) {
                GENDRAW::Message_Box(owner, NETSTRAT::comm_failure_string);
                NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
                MOX::current_screen = SCREEN_MULTI_PLAYER;
                Mox_Net_Uninit(world);
                return 0;
            }
        }

        fields::Clear_Fields();
        fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);

        fields::Assign_Auto_Function(SCORE::nullsub, 2);

        NETMOX::net.is_network_active = 1;
        NETMOX::net.net_host_id = netcode::Net_Host_ID();
        NETMOX::net.host_election_id = NETMOX::net.net_host_id;

        if (MOX::nebula_screen_seg != 0) {
            NETMOX::net.network_sync_complete_flag = 1;
        } else {
            NETMOX::net.network_sync_complete_flag = 0;
        }

        int16_t choose_result = MULTPLAY::Choose_Network_Plyrs_Screen(owner, &payload.begin_state, status, 0, 1);

        fields::Clear_Fields();
        fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);

        if (choose_result == -1) {
            NETMOX::net.sync_state = NET_SYNC_STATE_IDLE;
            MOX::current_screen = SCREEN_MULTI_PLAYER;
            Mox_Net_Uninit(world);
            return 0;
        }

        int16_t player_0 = payload.begin_state;
        status[player_0] = 1;
        world.players[player_0].network_player_id = NETMOX::net.net_host_id;
        NETMOX::net.joining_net_id = -1;
        MOX::local_player = legacy_world::Decode_Player_Slot(player_0);
        if (world.creation_budget.enabled) world.creation_budget.peer = MOX::local_player;

        payload.begin_state = 0;

        fields::Assign_Auto_Function(MULTPLAY::Draw_Wait_For_New_Joiners_Screen, 2);

        MULTPLAY::Reload_Waiting_For_Joiners_Screen();
        fields::Clear_Fields();
        MULTPLAY::Add_Waiting_For_Joiners_Field();

        NETMOX::net.num_connected_players = 0;
        if (world.player_count > 0) {
            for (int32_t i = 0; i < world.player_count; i++) {
                if (world.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    NETMOX::net.num_connected_players++;
                }
            }
        }

        int32_t connected_count = 1;

        while (true) {
            if (NETMOX::net.joining_net_id == -1) {
                int32_t num_users = netcode::Net_Get_Users(owner, user_list);
                if (num_users > 0) {
                    for (int32_t i = num_users - 1; i >= 0; i--) {
                        if (NETMOX::net.joining_net_id != -1) {
                            break;
                        }
                        if (NETMOX::Net_Id_To_Player_Id(world, user_list[i]) == game::NO_PLAYER) {
                            connected_count++;
                            NETMOX::net.joining_net_id = user_list[i];
                            NETMOX::Send_Pick_Your_Position(owner, user_list[i]);
                        }
                    }
                }
            }

            MULTPLAY::Draw_Wait_For_New_Joiners_Screen(owner);
            RUSS::Mox_Sync_Update(owner);

            if (NETMOX::net.joining_net_id == -1) {
                if (NETMOX::net.num_connected_players == connected_count ||
                    (connected_count == 2 && NETMOX::net.mode == 1)) {
                    payload.begin_state = 1;
                } else {
                    if (netcode::Net_Get_Users(owner, nullptr) == connected_count) {
                        if (fields::Get_Input(owner) == MOX::mp_screen->field_id_begin) {
                            if (NETMOX::net.num_connected_players > connected_count) {
                                payload.begin_state = (int16_t)(uint8_t)GENDRAW::Do_Confirmation_Box(owner, really_begin_game_with_unused_slots_msg);
                            } else {
                                payload.begin_state = 1;
                            }
                        }
                    }
                }
            }

            RUSS::Mox_Update(owner);
            MULTPLAY::Draw_Wait_For_New_Joiners_Screen(owner);
            RUSS::Mox_Sync_Update(owner);

            if (payload.begin_state != 0) {
                break;
            }
        }

        if (NETMOX::net.mode == 0 || NETMOX::net.mode == 1) {
            netcode::Net_Disable_New_Players(owner);
        }

        fields::Assign_Auto_Function(SCORE::nullsub, 2);

        NETMOX::net.num_connected_players = 0;
        if (world.player_count > 0) {
            for (int32_t i = 0; i < world.player_count; i++) {
                if (world.players[i].network_player_id == -1) {
                    if (world.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                        RUSS::Make_Player_Into_AI(owner, world.players[i].id);
                    }
                } else {
                    world.players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
                    NETMOX::net.num_connected_players++;
                }
            }
        }

        if (world.player_count > 0) {
            for (int32_t i = 0; i < world.player_count; i++) {
                COLCALC::Do_Player_Colony_Calculations(owner, world.players[i].id);
            }
        }

        if (NETMOX::net.network_sync_complete_flag == 0) {
            world.geometry.nebula_count = 0;
            if (std::ssize(world.stars) > 0) {
                for (auto& [key, star] : world.stars) {
                    star.in_nebula = 0;
                }
            }
        }

        MOX::temp_string[0] = '\0';
        MULTPLAY::Reload_Sending_Data_Info(owner);
        video::Set_Page_Off();
        MULTPLAY::Draw_SendGet_Net_Info_Screen();

        fields::Assign_Auto_Function(MULTPLAY::Draw_SendGet_Net_Info_Screen, 2);
        RUSS::Mox_Sync_Update(owner);

        if (world.player_count > 0) {
            for (int32_t i = 0; i < world.player_count; i++) {
                NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_READY;
                NETMOX::net.player_net_info[i].diplomacy_target_id = game::NO_PLAYER;
            }
        }

        payload.number_of_players = (int8_t)world.player_count;
        if (world.player_count > 0) {
            for (int32_t i = 0; i < world.player_count; i++) {
                payload.network_ids[i] = world.players[i].network_player_id;
            }
        }

        NETPROTO::Write_Setup_Version(payload.version_string);
        auto prefix = NETPROTO::Encode_Setup_Prefix(payload);
        Send_Configured_Setup_Message(owner, NET_PACKET_LOAD_GAME_START, prefix.data(), prefix.size());

        NETMOX::net.host_election_winner_id = NETMOX::net.net_host_id;
        if (orion2re::lua::Network_Lua_Enabled(owner) &&
            !orion2re::lua::Has_Queued_Lua_Network_Load_State()) {
            GENDRAW::Message_Box(owner,
                "Loaded Lua save state is unavailable for network transfer.");
            Mox_Net_Uninit(world);
            return 0;
        }
        NETMOX::Broadcast_Game_Data_Differential(owner, 1);
        NETMOX::net.player_race_selected_flags[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;

        memset(NETMOX::net.player_phase_ready_sent_flags, 0, sizeof(NETMOX::net.player_phase_ready_sent_flags));
        NETMOX::net.sync_state = NET_SYNC_STATE_READY;

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        MAPGEN::Init_Main_Screen(owner.world, MOX::settings.galaxy_size);
        HAROLD::Harold_Init();
        MAINSCR2::main_screen_fade_in_flag = 1;
        MOX2::Init_Map_Defaults(owner.world);
        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);

        return 1;
    }

    int32_t Russ_Net_Create_Game(game::s_game& owner, const char* game_name, int32_t max_players, const char* str1, const char* str2) {
        RUSS::Mox_Update(owner);
        if ((NETMOX::net.mode == 0 || NETMOX::net.mode == 1) && (game_name == nullptr || game_name[0] == '\0')) {
            Ensure_Net_Game_Name();
            game_name = NETMOX::net.cur_game_name;
        }
        int32_t result = netcode::Net_Create_Game(owner, game_name, max_players, str1, str2);
        RUSS::Mox_Update(owner);
        return result;
    }

    int Dump_Users(game::s_game& owner) {
        int16_t buffer[20];
        return netcode::Net_Get_Users(owner, buffer);
    }

    int8_t Request_Banner_Color(game::s_game& owner, uint8_t requested_color) {
        const auto& world = owner.world;
        if (RACESEL::color_flag[requested_color] != 0) {
            return 0;
        }

        NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_REQUEST_PLAYER_COLOR, &requested_color, sizeof(requested_color));

        while (RACESEL::color_flag[requested_color] == 0) {
            int32_t unused_zero = 0;
            (void)unused_zero;
            RUSS::Mox_Update(owner);
        }

        return static_cast<int8_t>(
            static_cast<uint8_t>(world.players.at(MOX::local_player.id).color) == requested_color);
    }

} // namespace NETSTART
