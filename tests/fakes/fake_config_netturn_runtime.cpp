#include "pch.h"

#include <stdexcept>

#include "game/chat.h"
#include "game/combfind.h"
#include "game/eric.h"
#include "game/ericnet.h"
#include "game/fields.h"
#include "game/game_origin.h"
#include "game/mainscr.h"
#include "game/mox.h"
#include "game/multplay.h"
#include "game/netcode.h"
#include "game/netmox.h"
#include "game/netstart.h"
#include "game/nextturn.h"
#include "game/report.h"
#include "game/russ.h"

namespace TEST_CONFIG_NETTURN {
    void (*chat_box_input_loop_hook)();
    void (*next_turn_hook)();
    int next_turn_calls;

    void Reset_() {
        chat_box_input_loop_hook = nullptr;
        next_turn_hook = nullptr;
        next_turn_calls = 0;
    }
} // namespace TEST_CONFIG_NETTURN

namespace CHAT {
    s_net_chat* chat_info;
} // namespace CHAT

namespace MOX {
    int16_t return_screen;
    int8_t previous_screen;
    int16_t current_screen;
    s_animation_header* screen_seg;
    char temp_string[512];

    uint16_t FULL_DRAW_SCREEN_FLAG;
    s_save_game_description save_game_description[10];
} // namespace MOX

namespace NETMOX {

    void __cdecl Net_Debug_Log(const char*, ...) {}
    void __cdecl Clear_Leader_Deassignments() {}
    int32_t Mox_Send_Message(game::s_game&,
        int16_t, uint16_t, void*, uint32_t) {
        return 1;
    }
    bool Decode_Game_Orders(game::s_game_state&, const void*, uint32_t, game::id_player) { return true; }
    void Broadcast_Game_Data_Differential(game::s_game&, uint8_t) {}
    int8_t Decode_Broadcast_Game_Data_Differential(game::s_game&,
        void*, size_t, uint8_t) {
        return 1;
    }
    void Send_Game_Orders(game::s_game&) {}
    void Human_Surrenders(game::s_game&, game::id_player) {}
} // namespace NETMOX

namespace FILEDEF {
    bool Write_Autosave(const void*, size_t) { return true; }
}

namespace game_origin {
    s_origin state;
}

namespace SAVEGAME {
    bool Write_Game(const game::s_game&, const game::s_session_state&, const s_settings&,
        const game_origin::s_origin&, SERIAL::Writer_* writer, const char*, uint32_t, std::string*) {
        writer->Write_Uint8(0);
        return true;
    }
}

namespace game_random {
    uint32_t __cdecl Get_Random_Seed() { return 0; }
}

namespace GENDRAW {
    int16_t Do_Confirmation_Box(game::s_game&, const char*) { return 1; }
}

namespace CMBTFIR2 {
    void Save_Artemis_Random_Seed(uint32_t) {}
} // namespace CMBTFIR2

namespace MULTPLAY {
    void Load_Net_Next_Turn_Screen(game::s_game&, int8_t) {}
    void __cdecl Draw_Net_Next_Turn_Screen(game::s_game&) {}
    void Add_Net_Next_Turn_Fields(const game::s_game_state&) {}
    void Chat_Box_Input_Loop(game::s_game&) {
        if (TEST_CONFIG_NETTURN::chat_box_input_loop_hook != nullptr) {
            TEST_CONFIG_NETTURN::chat_box_input_loop_hook();
        }
    }
} // namespace MULTPLAY

namespace fields {
    void __cdecl Assign_Auto_Function(MOX2::action_func_t, int16_t) {}
    void __cdecl Deactivate_Auto_Function() {}
} // namespace fields

namespace NEXTTURN {
    void Next_Turn(game::s_game&, AIDATA::s_state&) {
        ++TEST_CONFIG_NETTURN::next_turn_calls;
        if (TEST_CONFIG_NETTURN::next_turn_hook != nullptr) {
            TEST_CONFIG_NETTURN::next_turn_hook();
        }
    }
} // namespace NEXTTURN

namespace NETSTART {
    void Mox_Net_Uninit(game::s_game_state&) {}
} // namespace NETSTART

namespace MAINSCR {
    void Update_Ship_Icons_In_Between_Turns(game::s_game_state&) {}
} // namespace MAINSCR

namespace COLCALC {
    void __cdecl No_Op1() {}
} // namespace COLCALC

namespace COMBFIND {

    void Client_Combat_Loop(game::s_game&, s_combfind_target&, s_star_presence*, s_battle_search*) {}
} // namespace COMBFIND

namespace ERICNET {
    int __cdecl Mox_Play_Sound(int16_t) {
        return 0;
    }
} // namespace ERICNET

namespace ERIC {
    void Play_Loose_Flic(game::s_game&) {}
} // namespace ERIC

namespace RUSS {
    void __cdecl Mox_Update() {}
    void __cdecl Mox_Update(game::s_game&) {}
} // namespace RUSS

namespace REPORT {
} // namespace REPORT

namespace allocate {
    void __cdecl Pop_Block(void*) {}
} // namespace allocate

namespace netcode {
    void Net_End_Game_After_Save(const game::s_game_state&, game::id_player) {}
    int32_t __cdecl Net_Is_Sending() {
        return 0;
    }
} // namespace netcode

namespace exitm {
    [[noreturn]] void __cdecl Exit_With_Message(const char* message) {
        throw std::runtime_error(message != nullptr ? message : "");
    }
} // namespace exitm
