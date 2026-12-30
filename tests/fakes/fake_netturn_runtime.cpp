#include "pch.h"
#include <stdexcept>

#include "config/config_snapshot.h"
#include "game/allocate.h"
#include "game/chat.h"
#include "game/colcalc.h"
#include "game/combfind.h"
#include "game/eric.h"
#include "game/ericnet.h"
#include "game/fields.h"
#include "game/mainscr.h"
#include "game/mox.h"
#include "game/multplay.h"
#include "game/netcode.h"
#include "game/netmox.h"
#include "game/netstart.h"
#include "game/nextturn.h"
#include "game/report.h"
#include "game/russ.h"
#include "game/sound.h"

namespace CHAT {
    s_net_chat* chat_info = nullptr;
}

#ifdef TEST_REAL_MAIN_RECEIVE
namespace exitm {
    [[noreturn]] void __cdecl Exit_With_Message(const char* message) {
        throw std::runtime_error(message);
    }
    [[noreturn]] void __cdecl Exit_With_message2(const char* message) {
        Exit_With_Message(message);
    }
}
#endif

namespace MOX {
    s_current_design* design = nullptr;
    int16_t return_screen = 0;
    int8_t previous_screen = 0;
    int16_t current_screen = 0;
    s_animation_header* screen_seg = nullptr;
    void* global_data_seg = nullptr;
    char temp_string[512] = {};
    int16_t cur_combat_x = 0;


    s_settings settings = {};


    s_colony* colony = nullptr;
    uint16_t FULL_DRAW_SCREEN_FLAG;
    s_save_game_description save_game_description[10];
} // namespace MOX

namespace TEST_NETTURN_DROP {
    int (*confirm_hook)(const char*) = nullptr;
    void (*turn_hook)() = nullptr;
    std::string prompt;
    int16_t saved_slot = -1;
    int ended_for_player = -1;
    uint8_t saved_objectives[MAX_PLAYERS];
    int32_t saved_stardate;
    bool save_succeeds = true;
    int uninit_calls;
}

namespace FILEDEF {
    bool Write_Autosave(const void* data, size_t size) {
        TEST_NETTURN_DROP::saved_slot = 9;
        SERIAL::Reader_ reader(data, static_cast<uint32_t>(size), "invalid test autosave");
        TEST_NETTURN_DROP::saved_stardate = reader.Read_Int32();
        reader.Read_Bytes(TEST_NETTURN_DROP::saved_objectives, MAX_PLAYERS);
        return TEST_NETTURN_DROP::save_succeeds;
    }
}

namespace SAVEGAME {
    bool Write_Game(const game::s_game&, const game::s_session_state&, const s_settings&,
        const game_origin::s_origin&, SERIAL::Writer_* writer, const char*, uint32_t, std::string*) {
        writer->Write_Int32(game::current_state.stardate);
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            writer->Write_Uint8(i < game::current_state.player_count ? game::current_state.players[i].objectives : 0);
        }
        return true;
    }
}

#ifndef TEST_REAL_MAIN_RECEIVE
namespace NETTURN {
    void Confirm_Player_Drop(game::s_game&, game::id_player) {}
}
#endif

namespace NETSTART {
    void Mox_Net_Uninit(game::s_game_state&) {
        ++TEST_NETTURN_DROP::uninit_calls;
    }
} // namespace NETSTART

namespace CMBTFIR2 {
    void Save_Artemis_Random_Seed(uint32_t) {}
} // namespace CMBTFIR2

namespace MULTPLAY {
    void (*g_chat_box_input_loop_hook)() = nullptr;

    void Load_Net_Next_Turn_Screen(game::s_game&, int8_t) {}
    void __cdecl Draw_Net_Next_Turn_Screen(game::s_game&) {}
    void Add_Net_Next_Turn_Fields(const game::s_game_state&) {}
    void Chat_Box_Input_Loop(game::s_game&) {
        if (g_chat_box_input_loop_hook != nullptr) {
            g_chat_box_input_loop_hook();
        }
    }
} // namespace MULTPLAY

namespace fields {
    void __cdecl Assign_Auto_Function(MOX2::action_func_t, int16_t) {}
    void __cdecl Deactivate_Auto_Function() {}
} // namespace fields

namespace ERICNET {
    int __cdecl Mox_Play_Sound(int16_t) {
        return 0;
    }
} // namespace ERICNET

namespace ERIC {
    void Play_Loose_Flic(game::s_game&) {}
} // namespace ERIC

namespace TEST_NETMOX_UI {
    int mox_update_count;
}

namespace RUSS {
    void __cdecl Mox_Update() {
        Mox_Update(game::current_game);
    }
    void __cdecl Mox_Update(game::s_game& owner) {
        ++TEST_NETMOX_UI::mox_update_count;
        sound::Sound_Update();
        NETMOX::Mox_Net_Update(owner);
    }
    void Make_Player_Into_AI(game::s_game_state& world, game::id_player player) {
        world.players.at(player.id).objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    }
} // namespace RUSS

namespace TEST_NETMOX_UI {
    int ship_icon_refresh_count;
    int32_t last_refresh_sync_state;
}

namespace MAINSCR {
#ifndef TEST_REAL_MAIN_RECEIVE
    void Main_Receive_Message(game::s_game&,
        game::id_player, int16_t, uint16_t, uint32_t, void*) {}

    void Update_Ship_Icons_In_Between_Turns(game::s_game_state&) {
        ++TEST_NETMOX_UI::ship_icon_refresh_count;
        TEST_NETMOX_UI::last_refresh_sync_state = NETMOX::net.sync_state;
    }
#endif
} // namespace MAINSCR

namespace COLCALC {
    void __cdecl No_Op1() {}
    void __cdecl Compute_Star_Colony_Stuff(s_star_data*) {}
    void Compute_Star_Colony_Stuff(const game::s_game_state&, s_star_data&) {}
} // namespace COLCALC

namespace NEXTTURN {
    void Next_Turn(game::s_game&, AIDATA::s_state&) {
        if (TEST_NETTURN_DROP::turn_hook != nullptr) {
            TEST_NETTURN_DROP::turn_hook();
        }
    }
} // namespace NEXTTURN

namespace TEST_NETTURN_SYNC {
    void (*combat_hook)() = nullptr;
}

namespace COMBFIND {

    void Client_Combat_Loop(game::s_game&, s_combfind_target&, s_star_presence*, s_battle_search*) {
        if (TEST_NETTURN_SYNC::combat_hook != nullptr) TEST_NETTURN_SYNC::combat_hook();
    }
    void Do_Net_Combat_Update(game::s_game&, s_battle_search&, s_combfind_target&) {}
    game::id_planet Target_Colony_To_Planet(const game::s_game_state&, game::id_colony colony_idx) {
        return colony_idx == game::NO_COLONY ? game::NO_PLANET : game::id_planet{colony_idx.id};
    }
    void Decode_Star_Player_Presence(NETPROTO::Packet_Reader_*, s_star_presence*) {}
    void Send_Star_Player_Presence(NETPROTO::Packet_Writer_*, const s_star_presence&) {}
} // namespace COMBFIND

namespace EVENTS {
    void Event_Monster_Update(game::s_game_state&, game::owner_slot, game::id_planet, game::owner_slot) {}
} // namespace EVENTS

namespace REPORT {

    void Client_Initialize_Reports(game::s_game_state&) {}
} // namespace REPORT

namespace MSG_ {
} // namespace MSG_


namespace diplomac {
    void Change_Relations(game::s_game_state&, int16_t, game::id_player, game::id_player, int16_t, int16_t, int16_t) {}
    void __cdecl Change_Relations(int16_t, game::id_player, game::id_player, int16_t, int16_t, int16_t) {}
} // namespace diplomac

namespace GENDRAW {
    void Message_Box(game::s_game&, char const*) {}
    int16_t Do_Confirmation_Box(game::s_game&, const char* message) {
        TEST_NETTURN_DROP::prompt = message;
        return TEST_NETTURN_DROP::confirm_hook != nullptr ? TEST_NETTURN_DROP::confirm_hook(message) : 1;
    }
} // namespace GENDRAW

namespace DIP_SCRN {
    void __cdecl Diplomacy_Receive_Message(uint32_t, uint16_t, uint32_t, s_dipscrn_net_message*) {}
    void Diplomacy_Screen(game::s_game&, game::id_player) {}
} // namespace DIP_SCRN

namespace CMBTMOV1 {
    void __cdecl Tactical_Combat_Receive_Message(int, uint16_t, int, s_net_tactical_combat_message*) {}
} // namespace CMBTMOV1

namespace netcode {
    void Net_End_Game_After_Save(const game::s_game_state&, game::id_player player) {
        TEST_NETTURN_DROP::ended_for_player = static_cast<int>(player.id);
    }
    void (*g_net_update_hook)() = nullptr;
    void (*g_net_send_hook)(int32_t, int16_t, void*, uint32_t) = nullptr;

    uint32_t Net_Send_Message(game::s_game&, int32_t recipient, int16_t packet_id, void* packet, uint32_t packet_len) {
        if (g_net_send_hook != nullptr) {
            g_net_send_hook(recipient, packet_id, packet, packet_len);
        }
        return 1;
    }
    void Net_Update(game::s_game&) {
        if (g_net_update_hook != nullptr) {
            g_net_update_hook();
        }
    }
    int32_t __cdecl Net_Is_Sending() {
        return 0;
    }
    void __cdecl Net_Accept_Member(int32_t) {}
} // namespace netcode

namespace sound {
    void __cdecl Sound_Update() {}
} // namespace sound

namespace SHIPS {
    void Kill_Ship(s_ship_data& ship) {
        Kill_Ship(game::current_state, ship);
    }
    void Kill_Ship(game::s_game_state& world, s_ship_data& ship) {
        entity_allocation::Retire_Ship(world, ship);
        ship.position.Set(game::NO_SHIP_LOCATION);
        ship.officer_id = game::NO_LEADER;
    }
    void Build_Ship_Icons(const game::s_game_state&) {}
    void Set_Ship_Icon_XYs(const game::s_game_state&) {}
} // namespace SHIPS

namespace HAROLD {
    game::id_player Star_Owner(const game::s_game_state&, int16_t, game::id_player) {
        return game::NO_PLAYER;
    }

    bool __cdecl Star_Is_Outpost_Star(int16_t) {
        return false;
    }
} // namespace HAROLD

namespace CHAT {
    void __cdecl Receive_Chat_Msg(game::id_player, const char*) {}
} // namespace CHAT

namespace RACESEL {
    uint8_t race_flag[14] = {};
    uint8_t color_flag[MAX_PLAYERS] = {};
} // namespace RACESEL

namespace diplomac {
    void Declare_War(game::s_game_state&, game::id_player, game::id_player) {}
} // namespace diplomac

namespace BOMB {
    void __cdecl Destroy_Colony(game::s_game_state&, game::id_colony, int32_t) {}
} // namespace BOMB

namespace RUSS {
    int16_t __cdecl Get_Weighted_Choice_Char(uint8_t*, int16_t) {
        return 0;
    }
    int16_t Get_Weighted_Choice_Char(game::s_game_state&, const uint8_t*, int16_t) { return 0; }
} // namespace RUSS

namespace config {
    const s_config_snapshot_descriptor synchronized_config_snapshot = {};

    bool Apply_Config_Snapshot(game::s_game&,
        SERIAL::Reader_*, const s_config_snapshot_descriptor*) {
        return false;
    }
} // namespace config

namespace netcode {
    uint32_t Net_Session_Owner_ID(game::s_game&) {
        return UINT32_MAX;
    }
} // namespace netcode
