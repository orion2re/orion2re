#include "pch.h"

namespace BILL {
    namespace {
        constexpr uint8_t SPY_COUNT_MASK = spy::MAX_SPIES_PER_TARGET;
        constexpr uint8_t SPY_MISSION_MASK = static_cast<uint8_t>(~SPY_COUNT_MASK);
    }

    int16_t _pp_max_width;
    int16_t _pp_max_height;

    uint8_t space_limits[8] = {0, 1, 1, 1, 2, 3, 3, 0};

    char dest_file_name[32];
    const char s_SR_R_x_SC_LBX[14] = "SR_R%x_SC.LBX";
    const char s_SR_R_wildcard_SC_LBX[13] = "SR_R?_SC.LBX";

    void __cdecl Bill_Init() {
        MOX::bill_savegame[0] = 2;
        MOX::bill_savegame[1] = 0;
        MOX::bill_savegame[2] = 1;
        MOX::bill_savegame[3] = 1;
        MOX::bill_savegame[4] = 1;
        MOX::bill_savegame[5] = 1;
    }

    char* __cdecl Cache_Player_Spy_Anim() {
        snprintf(dest_file_name, sizeof(dest_file_name), SCIENCE::spy_anim_fmt, (uint32_t)(uint8_t)(game::current_state.players.at(MOX::local_player.id).race));

        return dest_file_name;
    }

    void __cdecl Cache_Player_Scientist_Anim() {
        Cache_Player_Scientist_Anim_Imp(MOX::local_player);
    }

    char* __cdecl Cache_Player_Scientist_Anim_Imp(game::id_player player_id) {
        const auto* player = &game::current_state.players.at(player_id.id);

        snprintf(BILL::dest_file_name, sizeof(BILL::dest_file_name), s_SR_R_x_SC_LBX, (uint32_t)(uint8_t)player->race);

        return BILL::dest_file_name;
    }

    int16_t __cdecl Get_Their_Spy_Number(game::id_player player, game::id_player target) {
        return Get_Their_Spy_Number(game::current_state, player, target);
    }

    int16_t Get_Their_Spy_Number(const game::s_game_state& state, game::id_player player, game::id_player target) {
        if (player.id >= MAX_PLAYERS || target.id >= MAX_PLAYERS) return 0;
        return Decode_Spy_Count(state.players[player.id].spies[target.id]);
    }

    int16_t __cdecl Add_Their_Spy(game::id_player player, game::id_player target) {
        if (player.id >= MAX_PLAYERS || target.id >= MAX_PLAYERS) return 0;
        const int16_t spy_count = Get_Their_Spy_Number(player, target) + 1;

        if (spy_count <= spy::MAX_SPIES_PER_TARGET) {
            game::current_state.players[player.id].spies[target.id] = (uint8_t)spy_count;
            return spy_count;
        }

        return 0;
    }

    int16_t __cdecl Get_My_Spy_Number(game::id_player target) {
        return Get_Their_Spy_Number(MOX::local_player, target);
    }

    void __cdecl Set_Their_Spy_Number(game::id_player player, game::id_player target, int16_t count) {
        Set_Their_Spy_Number(game::current_state, player, target, count);
    }

    void Set_Their_Spy_Number(game::s_game_state& state, game::id_player player, game::id_player target, int16_t count) {
        if (player.id >= MAX_PLAYERS || target.id >= MAX_PLAYERS) return;
        auto& entry = state.players[player.id].spies[target.id];
        entry = (entry & SPY_MISSION_MASK) | (count & SPY_COUNT_MASK);
    }

    int16_t __cdecl _Get_Paragraph_Max_Width(int16_t width, char* text, int16_t alignment) {
        _Print_Paragraph_Bill(0, 0, width, text, (uint16_t)alignment, 0, nullptr);
        return _pp_max_width;
    }

    int16_t __cdecl _Get_Paragraph_Max_Height(int16_t width, const char* text) {
        BILL::_Print_Paragraph_Bill(0, 0, width, text, 0, 0, nullptr);
        return BILL::_pp_max_height;
    }

    void __cdecl _Print_Paragraph(int16_t x, int16_t y, int16_t width, const char* text, int16_t alignment) {
        BILL::_Print_Paragraph_Bill(x, y, width, text, (uint16_t)alignment, 1, nullptr);
    }

    void __cdecl Squeeze_Print_Centered(int16_t x, int16_t y, const char* str, int16_t width) {
        _Squeeze_Print(x - (width / 2), y, str, width, nullptr, 2, true);
    }

    void __cdecl Squeeze_Centered_Print(uint16_t x, int16_t y, char* text, uint16_t limit) {
        _Squeeze_Print((int16_t)x, y, text, (int16_t)limit, nullptr, 2, true);
    }

    void __cdecl Squeeze_Print(int16_t x, int16_t y, const char* text, int16_t max_width) {
        _Squeeze_Print(x, y, text, max_width, nullptr, 0, true);
    }

    void __cdecl _Squeeze_Print(int16_t x, int16_t y, const char* str, int16_t limit_w, s_animation_header* bitmap, int16_t alignment, bool adjust_y) {
        bool resized = false;
        int16_t current_width = fonts::Get_String_Width(str);

        if (current_width <= limit_w) {
            _Print_String_Bill(x, y, limit_w, str, alignment, 1, bitmap);
            return;
        }

        int8_t orig_space_width = fonts::font_header.font_style_widths[32];
        int16_t orig_spacing = fonts::font_header.font_style_spacing;
        int16_t orig_current_font_style = fonts::current_font_style;
        int16_t orig_font_style = fonts::font_header.font_style;
        int16_t y_offset = 0;
        int16_t initial_height = fonts::Get_Font_Height();

        while (true) {
            while (BILL::space_limits[fonts::current_font_style] < fonts::font_header.font_style_widths[32]) {
                if (fonts::Get_String_Width(str) <= limit_w) {
                    break;
                }
                fonts::font_header.font_style_widths[32]--;
            }

            current_width = fonts::Get_String_Width(str);
            while (current_width > limit_w && fonts::font_header.font_style_spacing > 1) {
                fonts::font_header.font_style_spacing--;
                current_width = fonts::Get_String_Width(str);
            }

            current_width = fonts::Get_String_Width(str);
            if (current_width <= limit_w || fonts::current_font_style <= 0) {
                fonts::font_header.font_style = orig_font_style;
                _Print_String_Bill(x, y + y_offset, limit_w, str, alignment, 1, bitmap);

                fonts::font_header.font_style_spacing = orig_spacing;
                fonts::font_header.font_style_widths[32] = orig_space_width;

                if (resized) {
                    fonts::Set_Font_Style(orig_current_font_style, &fonts::font_header.selected_colors);
                    fonts::font_header.font_style = orig_font_style;
                }
                return;
            }

            fonts::Set_Font_Style(fonts::current_font_style - 1, &fonts::font_header.normal_colors);

            if (adjust_y) {
                int16_t new_height = fonts::Get_Font_Height();
                y_offset = (initial_height - new_height) / 2;
            }
            resized = true;
        }
    }

    void __cdecl _Squeeze_Print_Paragraph(int16_t x, int16_t y, int16_t width, int16_t max_height, char* text, int32_t color_or_alignment, s_animation_header* bitmap, bool is_formatted, bool center_y) {
        int8_t saved_space_width = fonts::font_header.font_style_widths[32];
        int16_t saved_spacing = fonts::font_header.font_style_spacing;
        uint16_t saved_leading = fonts::font_header.leading_offset;
        int16_t saved_font_style = fonts::font_header.font_style;
        int16_t saved_current_font = fonts::current_font_style;

        using GetHeightFn = int16_t (*)(int16_t, char*);
        GetHeightFn get_height = is_formatted ? (GetHeightFn)FMTPARA::Get_Formatted_Paragraph_Max_Height : (GetHeightFn)BILL::_Get_Paragraph_Max_Height;

        bool font_changed = false;
        bool done_squeezing = false;
        int16_t height = 0;

        do {
            height = get_height(width, text);
            if (max_height >= height) {
                break;
            }

            done_squeezing = true;

            while (true) {
                height = get_height(width, text);
                if (max_height >= height) {
                    break;
                }

                if (BILL::space_limits[fonts::current_font_style] >= fonts::font_header.font_style_widths[32]) {
                    break;
                }

                fonts::font_header.font_style_widths[32]--;
                done_squeezing = false;
            }

            while (true) {
                height = get_height(width, text);
                if (max_height >= height) {
                    break;
                }

                if ((int16_t)fonts::font_header.leading_offset <= 2) {
                    break;
                }

                fonts::font_header.leading_offset--;
                done_squeezing = false;
            }

            height = get_height(width, text);
            if (max_height < height && fonts::current_font_style > 0) {
                fonts::Set_Font_Style(fonts::current_font_style - 1, &fonts::font_header.normal_colors);
                font_changed = true;
                done_squeezing = false;
            }
        } while (!done_squeezing);

        if (center_y) {
            y = y - (height / 2);
        }

        if (is_formatted) {
            FMTPARA::Print_Formatted_Paragraph_To_Bitmap(x, y, width, text, (int16_t)color_or_alignment, bitmap);
        } else {
            BILL::_Print_Paragraph_Bill(x, y, width, text, (uint16_t)color_or_alignment, 1, bitmap);
        }

        fonts::font_header.font_style_spacing = saved_spacing;
        fonts::font_header.font_style_widths[32] = saved_space_width;
        fonts::font_header.leading_offset = saved_leading;

        if (font_changed) {
            fonts::Set_Font_Style(saved_current_font, &fonts::font_header.selected_colors);
            fonts::font_header.font_style = saved_font_style;
        }
    }

    void __cdecl Squeeze_Print_Paragraph(uint16_t x, int16_t y, int16_t width, int16_t height, char* text, uint16_t alignment) {
        _Squeeze_Print_Paragraph(x, y, width, height, text, alignment, nullptr, false, false);
    }

    void __cdecl Bill_Default(void) {
        if (MOX::settings.game_difficulty < GAME_DIFFICULTY_AVERAGE) {
            BILL::Set_Plyr_Info_Btns(4);
        }
        FMTPARA::Init();
    }

    void __cdecl Squeeze_Paragraph_Centered(int16_t x, int16_t y, int16_t width, int16_t height, char* text, int16_t color) {
        int16_t centered_y = (int16_t)(height / 2) + y;

        _Squeeze_Print_Paragraph(
            x,
            centered_y,
            width,
            height,
            text,
            color,
            nullptr,
            0,
            1);
    }

    void __cdecl Squeeze_Formatted_Paragraph_Centered(int16_t x, int16_t y, int16_t width, int16_t height, char* text, int16_t color) {
        BILL::_Squeeze_Print_Paragraph(x, y + (height / 2), width, height, text, color, nullptr, true, true);
    }

    void __cdecl Squeeze_Print_Formatted_Paragraph(int16_t x, int16_t y, int16_t width, int16_t height, char* text, int16_t flags) {
        _Squeeze_Print_Paragraph(
            x,
            y,
            width,
            height,
            text,
            flags,
            nullptr,
            1,
            0);
    }

    void __cdecl Set_My_Spy_Mission(game::id_player target, int8_t mission) {
        BILL::Set_Their_Spy_Mission(MOX::local_player, target, mission);
    }

    void __cdecl Set_My_Spy_Number(game::id_player target, uint8_t n_spies) {
        BILL::Set_Their_Spy_Number(MOX::local_player, target, n_spies);
    }

    void __cdecl Set_My_Agent_Number(uint8_t agent_num) {
        BILL::Set_Their_Spy_Number(MOX::local_player, MOX::local_player, agent_num);
    }

    void __cdecl Get_Players_Alive_Or_Omniscient(int32_t start_idx, char include_previously_contacted) {
        Get_Active_Players(start_idx, include_previously_contacted);

        for (int16_t i = 0; i < game::current_state.player_count; ++i) {
            // Do not add yourself
            if (i == MOX::Legacy_Local_Player_Slot()) {
                continue;
            }

            // If the current player is omniscient, add all other alive players to the active list
            if (HAROLD::Player_Is_Omniscient(MOX::local_player)) {
                if (game::current_state.players[i].eliminated == 0) {
                    bool is_found = false;
                    for (int16_t j = 0; j < MOX::active_count; ++j) {
                        if (MOX::active_player[j] == game::current_state.players[i].id) {
                            is_found = true;
                            break;
                        }
                    }

                    if (!is_found) {
                        int16_t index = MOX::active_count;
                        MOX::active_count++;
                        MOX::active_player[index] = game::current_state.players[i].id;
                    }
                }
            }
        }
    }

    void __cdecl Get_Players_Dead_Or_Alive_Or_Omniscient(int32_t start_idx, char include_previously_contacted) {
        BILL::Get_Active_Players(start_idx, include_previously_contacted);

        for (int16_t i = 0; i < game::current_state.player_count; ++i) {
            // Skip the current player being updated
            if (i == MOX::Legacy_Local_Player_Slot()) {
                continue;
            }

            // Logic to include players even if they are dead (eliminated) or if the current player sees all
            if (HAROLD::Player_Is_Omniscient(MOX::local_player) || game::current_state.players[i].eliminated != 0) {
                bool already_in_list = false;
                for (int16_t j = 0; j < MOX::active_count; ++j) {
                    if (MOX::active_player[j] == game::current_state.players[i].id) {
                        already_in_list = true;
                        break;
                    }
                }

                if (!already_in_list) {
                    int16_t index = MOX::active_count;
                    MOX::active_count++;
                    MOX::active_player[index] = game::current_state.players[i].id;
                }
            }
        }
    }

    int8_t __cdecl Get_My_Spy_Mission(game::id_player target) {
        return Get_Their_Spy_Mission(MOX::local_player, target);
    }

    void __cdecl Set_Their_Spy_Mission(game::id_player player, game::id_player target, int8_t mission) {
        if (player.id >= MAX_PLAYERS || target.id >= MAX_PLAYERS) return;
        auto& entry = game::current_state.players[player.id].spies[target.id];
        entry = (entry & SPY_COUNT_MASK) | (static_cast<uint8_t>(mission) << spy::SPY_COUNT_BITS);
    }

    int16_t __cdecl Get_My_Agent_Number() {
        return Get_Their_Spy_Number(MOX::local_player, MOX::local_player);
    }

    int16_t __cdecl Get_Their_Spy_Mission(game::id_player player, game::id_player target) {
        if (player.id >= MAX_PLAYERS || target.id >= MAX_PLAYERS) return 0;
        return game::current_state.players[player.id].spies[target.id] >> spy::SPY_COUNT_BITS;
    }

    void __cdecl _Print_1_Or_More_Lines_Centered(int16_t x, int16_t y, int16_t width, const char* text, s_animation_header* bitmap) {
        int16_t max_height = _Get_Paragraph_Max_Height(width, text);
        int16_t current_height = (int16_t)fonts::font_header.current_height;

        int16_t new_y = y + (int16_t)((current_height - max_height) / 2);

        if (new_y < 0) {
            new_y = 0;
        }

        if (bitmap == nullptr) {
            _Print_Paragraph(x, new_y, width, text, 2);
        } else {
            _Print_Paragraph_Bill_Aux(x, new_y, width, text, 2, bitmap);
        }
    }

    void __cdecl Print_1_Or_More_Lines_Centered_To_Bitmap(int32_t x, int32_t y, int32_t width, const char* str, s_animation_header* bmp) {
        _Print_1_Or_More_Lines_Centered((int16_t)x, (int16_t)y, (int16_t)width, str, bmp);
    }

    void __cdecl Set_Plyr_Info_Btns(int16_t btn_val) {
        game::current_state.players.at(MOX::local_player.id).history_btns &= 0x8F;
        game::current_state.players.at(MOX::local_player.id).history_btns |= (btn_val & 0x7) << 4;
    }

    void __cdecl _Print_String_Bill(int16_t x, int16_t y, int16_t width, const char* str, uint16_t mode, uint8_t draw_flag, s_animation_header* bitmap) {
        if (width >= 10 && width <= 640 &&
            x >= 0 && x < 640 &&
            y >= 0 && y < 480 &&
            str != nullptr) {
            int16_t str_width = fonts::Get_String_Width(str);

            if (mode == 1 || mode == 3) {
                str_width = width;
            }

            if (draw_flag != 0) {
                if (bitmap != nullptr) {
                    mode |= 0x800;
                }

                switch (mode) {
                    case 0:
                        fonts::Print(x, y, str);
                        break;
                    case 1:
                        fonts::Print_Right(x + width - 1, y, str);
                        break;
                    case 2:
                        fonts::Print_Centered(x + width / 2, y, str);
                        break;
                    case 3:
                        Print_Display_Auto_Width(x, y, str, (int32_t)width);
                        break;
                    case 0x800:
                        fonts::Print_To_Bitmap(x, y, str, (void*)bitmap);
                        break;
                    case 0x801:
                        Print_Right_Aligned_To_Bitmap(x + width - 1, y, str, bitmap);
                        break;
                    case 0x802:
                        fonts::Print_Centered_To_Bitmap(x + width / 2, y, str, bitmap);
                        break;
                    case 0x803:
                        Print_Display_To_Bitmap_Auto_Width(x, y, str, width, bitmap);
                        break;
                }
            }

            if ((int32_t)(uint16_t)(_pp_max_width) < (int32_t)str_width) {
                _pp_max_width = str_width;
            }
        }
    }

    void __cdecl Record_History() {
        uint32_t building_costs[MAX_PLAYERS];
        uint32_t fleet_history_tmp[350];
        uint32_t pop_history_tmp[350];
        uint32_t prod_history_tmp[350];
        uint32_t tech_history_tmp[350];

        COLCALC::Compute_Total_Building_Costs((int32_t*)building_costs);

        if (MOX::bill_savegame[2] == 0) {
            MOX::bill_savegame[2] = 1;
        }
        if (MOX::bill_savegame[3] == 0) {
            MOX::bill_savegame[3] = 1;
        }
        if (MOX::bill_savegame[4] == 0) {
            MOX::bill_savegame[4] = 1;
        }
        if (MOX::bill_savegame[5] == 0) {
            MOX::bill_savegame[5] = 1;
        }

        uint16_t savegame2 = MOX::bill_savegame[2];
        uint16_t savegame3 = MOX::bill_savegame[3];
        uint16_t savegame4 = MOX::bill_savegame[4];
        uint16_t savegame5 = MOX::bill_savegame[5];

        memset(fleet_history_tmp, 0, sizeof(fleet_history_tmp));

        auto& state = game::current_state;
        ship_slots::Visit_Records(state, [&](const s_ship_data& ship) {
            if (ship.status < 2 && factions::Legacy_Code(ship.owner) >= 0 && factions::Legacy_Code(ship.owner) < std::ssize(fleet_history_tmp)) {
                fleet_history_tmp[factions::Legacy_Code(ship.owner)] += (10 << (ship.d.size + 1));
            }
        });

        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                pop_history_tmp[i] = game::current_state.players[i].total_pop + game::current_state.players[i].settlers_freighted;
                prod_history_tmp[i] = building_costs[i];
                tech_history_tmp[i] = game::current_state.players[i].total_known_tech_cost;

                while (pop_history_tmp[i] / (uint32_t)savegame2 > 250) {
                    savegame2++;
                }
                while (prod_history_tmp[i] / (uint32_t)savegame3 > 250) {
                    savegame3++;
                }
                while (tech_history_tmp[i] / (uint32_t)savegame5 > 250) {
                    savegame5++;
                }
                while (fleet_history_tmp[i] / (uint32_t)savegame4 > 250) {
                    savegame4++;
                }
            }
        }

        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                pop_history_tmp[i] /= (uint32_t)savegame2;
                prod_history_tmp[i] /= (uint32_t)savegame3;
                tech_history_tmp[i] /= (uint32_t)savegame5;
                fleet_history_tmp[i] /= (uint32_t)savegame4;
            }
        }

        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                if (savegame2 != MOX::bill_savegame[2] ||
                    savegame3 != MOX::bill_savegame[3] ||
                    savegame4 != MOX::bill_savegame[4] ||
                    savegame5 != MOX::bill_savegame[5]) {
                    for (int32_t j = 0; j < 350; ++j) {
                        game::current_state.players[i].population_history[j] = (int8_t)(((int32_t)(uint8_t)game::current_state.players[i].population_history[j] * MOX::bill_savegame[2]) / (int32_t)savegame2);
                        game::current_state.players[i].production_history[j] = (int8_t)(((int32_t)(uint8_t)game::current_state.players[i].production_history[j] * MOX::bill_savegame[3]) / (int32_t)savegame3);
                        game::current_state.players[i].tech_history[j] = (int8_t)(((int32_t)(uint8_t)game::current_state.players[i].tech_history[j] * MOX::bill_savegame[5]) / (int32_t)savegame5);
                        game::current_state.players[i].fleet_history[j] = (int8_t)(((int32_t)(uint8_t)game::current_state.players[i].fleet_history[j] * MOX::bill_savegame[4]) / (int32_t)savegame4);
                    }
                }
                int turn = MOX::bill_savegame[1];
                game::current_state.players[i].population_history[turn] = (int8_t)pop_history_tmp[i];
                game::current_state.players[i].production_history[turn] = (int8_t)prod_history_tmp[i];
                game::current_state.players[i].tech_history[turn] = (int8_t)tech_history_tmp[i];
                game::current_state.players[i].fleet_history[turn] = (int8_t)fleet_history_tmp[i];
            }
        }

        MOX::bill_savegame[2] = savegame2;
        MOX::bill_savegame[3] = savegame3;
        MOX::bill_savegame[4] = savegame4;
        MOX::bill_savegame[5] = savegame5;

        MOX::bill_savegame[1]++;
        if (MOX::bill_savegame[1] >= 350) {
            MOX::bill_savegame[1] = 0;
        }
    }

    int16_t __cdecl Get_History_Params(int16_t* out_history_length) {
        int16_t history_param = (int16_t)MOX::stardate + 30536;

        if (history_param > 350) {
            *out_history_length = 350;
            return MOX::bill_savegame[1];
        }

        *out_history_length = history_param;
        return 0;
    }

    void __cdecl Print_Display_Auto_Width(int16_t x, int16_t y, const char* text, int32_t width) {
        if (width < 0) {
            width = 0;
        }
        fonts::Print_Display(x, y, text, width);
    }

    void __cdecl Get_Active_Players(int32_t start_idx, int8_t include_previously_contacted) {
        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; i++) {
                if (i != MOX::Legacy_Local_Player_Slot()) {
                    if (game::current_state.players[i].eliminated == 0) {
                        if (game::current_state.players.at(MOX::local_player.id).contact[i] != 0) {
                            MOX::active_player[start_idx] = game::current_state.players[i].id;
                            start_idx++;
                        }
                    }
                }
            }
        }

        if (include_previously_contacted != 0) {
            if (game::current_state.player_count > 0) {
                for (int16_t i = 0; i < game::current_state.player_count; i++) {
                    if (i != MOX::Legacy_Local_Player_Slot()) {
                        if (game::current_state.players[i].eliminated == 0) {
                            if (game::current_state.players.at(MOX::local_player.id).contact[i] == 0) {
                                if (game::current_state.players.at(MOX::local_player.id).n_times_established_contact[i] != 0) {
                                    MOX::active_player[start_idx] = game::current_state.players[i].id;
                                    start_idx++;
                                }
                            }
                        }
                    }
                }
            }
        }

        MOX::active_count = (int16_t)start_idx;
    }

    void __cdecl Print_Right_Aligned_To_Bitmap(int16_t x, int16_t y, const char* str, s_animation_header* bitmap) {
        int16_t width = fonts::Get_String_Width(str);
        fonts::Print_To_Bitmap(x - (width - 1), y, str, (void*)bitmap);
    }

    void __cdecl Print_Display_To_Bitmap_Auto_Width(int16_t x, int16_t y, const char* text, int16_t width, s_animation_header* bitmap) {
        if (width < 0) {
            width = 0;
        }
        fonts::Print_Display_To_Bitmap(x, y, text, (int32_t)width, bitmap);
    }

    void __cdecl Turn_Off_Palettes(int16_t start, int16_t end) {
        palstore::Darken_Palette(100);
        palette::Clear_Palette_Changes(0, 255);
    }

    void __cdecl _Print_Paragraph_Bill_Aux(int16_t x, int16_t y, int16_t width, const char* text, int16_t color, s_animation_header* bitmap) {
        _Print_Paragraph_Bill(x, y, width, text, (uint16_t)color, 1, bitmap);
    }

    void __cdecl _Print_Paragraph_Bill(int16_t x, int16_t y, int16_t width, const char* text, uint16_t color, uint8_t draw_flag, s_animation_header* bitmap) {
        if (width >= 10 && width <= 0x280 && x >= 0 && x < 0x280 && y >= 0 && y < 0x1E0 && text != nullptr) {
            int16_t char_index = 0;
            char break_char = 0;
            _pp_max_width = 0;
            int16_t out_index = 0;
            int16_t current_width = 0;
            int16_t last_break_char_index = 0;
            int16_t last_break_out_index = 0;
            int16_t current_y = y;
            int16_t max_y = 0x1DF - (int16_t)fonts::font_header.current_height;
            char wrapped_line[200];

            char current_char = text[0];
            while (current_char != '\0') {
                if (current_char == '\t') {
                    current_char = ' ';
                }

                if (current_char == ' ' || (current_char == '\b' && (current_width + fonts::font_header.font_style_widths['-'] <= width))) {
                    last_break_char_index = char_index;
                    break_char = current_char;
                    last_break_out_index = out_index;
                }

                bool process_line_break = false;

                if (current_char == '\r' || current_char == '\n') {
                    break_char = '\r';
                    process_line_break = true;
                } else if ((uint8_t)current_char >= 0x20) {
                    current_width += fonts::font_header.font_style_widths[(uint8_t)current_char];

                    if (current_char != ' ' && current_width > width) {
                        if (last_break_out_index != 0) {
                            out_index = last_break_out_index;
                        }

                        if (last_break_char_index != 0) {
                            char_index = last_break_char_index;
                        }
                        process_line_break = true;
                    } else {
                        char_index++;
                        wrapped_line[out_index] = current_char;
                        out_index++;
                        current_width += fonts::font_header.font_style_spacing;
                    }
                } else {
                    char_index++;
                }

                if (process_line_break) {
                    if (out_index > 0 && wrapped_line[out_index - 1] == ' ') {
                        while (out_index > 1) {
                            out_index--;
                            if (wrapped_line[out_index - 1] != ' ') {
                                break;
                            }
                        }
                    }

                    if (out_index > 0 || break_char == '\r') {
                        if (break_char == '\b') {
                            wrapped_line[out_index] = '-';
                            out_index++;
                        } else if ((uint8_t)break_char <= 0x20) {
                            char_index++;
                        }

                        wrapped_line[out_index] = '\0';
                        _Print_String_Bill(x, current_y, width, wrapped_line, color, draw_flag, bitmap);

                        current_y += (int16_t)fonts::font_header.line_height;
                        out_index = 0;
                        if (current_y > max_y) {
                            break;
                        }
                    }

                    current_width = 0;
                    break_char = 0;
                    last_break_char_index = 0;
                    last_break_out_index = 0;
                }

                current_char = text[char_index];
            }

            wrapped_line[out_index] = '\0';
            if (out_index > 0) {
                if (color == 3) {
                    color = 0;
                }
                _Print_String_Bill(x, current_y, width, wrapped_line, color, draw_flag, bitmap);
            }

            _pp_max_height = current_y - y + (int16_t)fonts::font_header.current_height;
        }
    }

    char* __cdecl Cache_Player_Trooper_Anim() {
        snprintf(
            BILL::dest_file_name,
            sizeof(BILL::dest_file_name),
            SCIENCE::trooper_anim_fmt,
            (unsigned int)(uint8_t)(game::current_state.players.at(MOX::local_player.id).race));

        return BILL::dest_file_name;
    }
} // namespace BILL
