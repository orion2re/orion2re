#pragma once
#include <cstdint>

struct s_list_state;
struct s_list_item;
struct s_colors;
namespace game { struct s_game_state; }

namespace TURNSUM {
    extern s_colors turn_sum_normal_color;

    extern s_colors turn_sum_high_color;

    extern s_list_state g_turn_sum_header;
    extern uint8_t g_turn_message_ix;
    extern s_list_item* g_selected_msg_p;

    /**
     * Updates the turn summary popup selection state and redraws the visible list text.
     */
    void __cdecl Draw_Turn_Summary_Popup(game::s_game& owner);

    /**
     * Opens the turn summary popup, handles paging and message selection, and restores the caller's screen state.
     */
    void Turn_Summary_Popup(game::s_game& owner);
} // namespace TURNSUM