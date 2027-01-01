#include "pch.h"
#include "player_orders.h"
#include "player_roster.h"

#include "string_overrides.h"

namespace MAINPUPS {
    char* g_msg_ptr;

    s_animation_header* anims[38];

    uint8_t on_officer_screen_flag;

    int16_t g_officer = -1;

    int16_t officer_gains_level_state;

    int16_t last_scanned_field;
    int16_t g_state;
    int8_t selection_state_flag;
    uint8_t g_using_colony_ship;
    int16_t g_max;
    int16_t g_min;
    char* g_msg;
    int16_t g_var;
    int16_t g_temp_tax_rate;
    int16_t field_state;
    s_colors main_scr_font_colors = {{0xA0, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9}};

    uint8_t g_special;
    int16_t g_x;
    int16_t g_y;
    int16_t g_star_n = -1;
    static auto popup_player = game::NO_PLAYER;
    int16_t field_mode;
    static game::id_star dragon_origin = game::NO_STAR;
    static game::id_star g_scanned_star = game::NO_STAR;
    static game::id_star g_old_scanned_star = game::NO_STAR;
    uint8_t no_flicker_between_mainpups_flag;
    int16_t autofunction_ctr;
    int16_t num_field_saves;
    s_fieldsav_data stats_array[3];
    uint8_t explode_flag = 1;
    int16_t g_refresh_mode;
    MOX2::action_func_t eric_saved_autofunction2;
    MOX2::action_func_t eric_saved_autofunction;

    MOX2::action_func_t temp_af;

    s_colony_combat_popup_data* g_data_ptr;

    int16_t mp_fields[26];

    void __cdecl Load_Colony_Fields() {
        allocate::Push_Block(MOX::screen_seg);
        anims[0] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0, MOX::screen_seg);
    }

    void __cdecl Load_SLIDER_Popup() {
        allocate::Push_Block(MOX::screen_seg);
        anims[14] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x34, MOX::screen_seg);
        anims[34] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x4a, MOX::screen_seg);
        anims[33] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x4b, MOX::screen_seg);
        anims[35] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x4c, MOX::screen_seg);
        anims[4] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x4d, MOX::screen_seg);
    }

    void __cdecl Load_Tax_Rate_Popup() {
        allocate::Push_Block(MOX::screen_seg);
        anims[27] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x3E, MOX::screen_seg);
        anims[28] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x3F, MOX::screen_seg);
        anims[29] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x40, MOX::screen_seg);
        anims[30] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x41, MOX::screen_seg);
        anims[31] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x42, MOX::screen_seg);
        anims[32] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x43, MOX::screen_seg);
        anims[35] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x44, MOX::screen_seg);
        anims[36] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x45, MOX::screen_seg);
    }

    void Load_Colony_Combat_Popup(const game::s_game_state& world) {
        allocate::Push_Block(MOX::screen_seg);

        anims[17] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 53 /* 0x35 */, MOX::screen_seg);
        anims[15] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 54 /* 0x36 */, MOX::screen_seg);
        anims[16] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 55 /* 0x37 */, MOX::screen_seg);
        anims[18] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 60 /* 0x3c */, MOX::screen_seg);
        anims[3] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 78 /* 0x4e */, MOX::screen_seg);
        anims[19] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 79 /* 0x4f */, MOX::screen_seg);
        anims[20] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 80 /* 0x50 */, MOX::screen_seg);
        anims[21] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 81 /* 0x51 */, MOX::screen_seg);
        anims[9] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 82 /* 0x52 */, MOX::screen_seg);

        anims[22] = (s_animation_header*)farload::Far_Reload_Next(COLONY::COLONY2_LBX, 46 /* 0x2e */, MOX::screen_seg);
        anims[23] = (s_animation_header*)farload::Far_Reload_Next(COLONY::COLONY2_LBX, 47 /* 0x2f */, MOX::screen_seg);
        anims[24] = (s_animation_header*)farload::Far_Reload_Next(COLONY::COLONY2_LBX, 48 /* 0x30 */, MOX::screen_seg);

        anims[25] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 61 /* 0x3d */, MOX::screen_seg);
        anims[26] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 73 /* 0x49 */, MOX::screen_seg);

        Load_Combat_Colony_Picture_To_Screen_Seg(world, g_data_ptr->colony_idx);
    }

    void __cdecl Load_System_Discovery_Popup() {
        allocate::Push_Block(MOX::screen_seg);

        anims[0] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0, MOX::screen_seg);
        anims[1] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 1, MOX::screen_seg);
    }

    void __cdecl Get_Picture_Draw_XY(s_animation_header* anim) {
        g_x = 0x140 - (animate::Get_Width(anim) / 2);
        g_y = 0xF0 - (animate::Get_Height(anim) / 2);
    }

    void Do_Popup_Setup(game::s_game& owner, int16_t star_idx, s_animation_header* popup_anim) {
        const auto& world = owner.world;
        if (MOX::current_screen != SCREEN_MAIN) {
            explode_flag = 0;
        }

        g_refresh_mode = video::Get_Refresh_Mode();
        video::Set_Refresh_Stencil();
        Get_Picture_Draw_XY(popup_anim);

        if (star_idx == -1) {
            star_idx = 0;
            const auto home = world.players.at(MOX::local_player.id).home_planet_id;
            if (home != game::NO_PLANET && home.id > 0) {
                star_idx = game::Star_Slot(world, world.planets.at(home).star_id);
            }
        }

        g_star_n = star_idx;
        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(world, star_idx);

        fields::Clear_Mouse_Buffer();
        fields::Set_Input_Delay(3);
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        graphics::Reset_Window();
        video::Clip_Off();
        video::Copy_Off_To_Back();
        video::Set_Page_Off();

        if (explode_flag != 0) {
            if (MAINSCR::Star_On_Screen(world, star_idx)) {
                const auto& star = world.stars.at(game::Star_Key_At_Slot(world, star_idx));
                MAINSCR::Center_Map(owner.world, star.x, star.y);
            }
        }

        if (autofunction_ctr == 0) {
            MOX2::Get_Auto_Function(&eric_saved_autofunction);
            MOX2::Execute_Auto_Function(owner, eric_saved_autofunction);

            bool skip_update = false;
            if (explode_flag != 0) {
                if (MAINSCR::Star_On_Screen(world, star_idx)) {
                    skip_update = true;
                }
            }

            if (!skip_update && no_flicker_between_mainpups_flag == 0) {
                RUSS::Mox_Sync_Update(owner);
                COLONY::full_draw = 1;
                MOX2::Execute_Auto_Function(owner, eric_saved_autofunction);
            }
        } else if (autofunction_ctr == 1) {
            MOX2::Get_Auto_Function(&eric_saved_autofunction2);
            COLONY::full_draw = 1;
            MOX2::Execute_Auto_Function(owner, eric_saved_autofunction);
            COLONY::full_draw = 1;
            MOX2::Execute_Auto_Function(owner, eric_saved_autofunction2);
        }

        if (autofunction_ctr == 0 || autofunction_ctr == 1) {
            autofunction_ctr++;
        }

        if (explode_flag != 0) {
            int16_t draw_x, draw_y;
            MAINSCR::Get_Star_Draw_Coords(world, star_idx, &draw_x, &draw_y);
            fields::Draw_Visible_Fields();

            if (MOX::settings.expanding_help != 0 && num_field_saves < 1) {
                if (MOX::cur_map_scale != MOX::max_map_scale) {
                    if (!MAINSCR::Star_On_Screen(world, star_idx)) {
                        const auto& star = world.stars.at(game::Star_Key_At_Slot(world, star_idx));
                        MAINSCR::Center_Map(owner.world, star.x, star.y);
                        MAINSCR::Get_Star_Draw_Coords(world, star_idx, &draw_x, &draw_y);
                    }
                }

                int16_t height = animate::Get_Height(popup_anim);
                int16_t width = animate::Get_Width(popup_anim);
                MAINSCR::Draw_Exploding_Plasma_Box(owner, draw_x, draw_y, g_x, g_y, width, height, -1);
            }
        }

        if (no_flicker_between_mainpups_flag != 0) {
            no_flicker_between_mainpups_flag = 0;
        }

        COLONY::full_draw = 1;
    }

    void __cdecl Eric_Push_Fields() {
        FIELDSAV::Save_Field_Stats(&stats_array[num_field_saves]);
        num_field_saves++;
    }

    void __cdecl Add_Tax_Rate_Fields() {
        Eric_Push_Fields();

        mp_fields[25] = fields::Add_Button_Field(
            0xed, 0xfe, ESTRINGS::E_Strings(0xc), anims[35], ESTRINGS::E_Strings(0x87), 0x28);

        mp_fields[19] = fields::Add_Multi_Button_Field(
            0x93, 0xc6, ESTRINGS::E_Strings(0xc), anims[27], &g_temp_tax_rate, 0, ESTRINGS::E_Strings(0x8e), 0x29);

        mp_fields[20] = fields::Add_Multi_Button_Field(
            0xc1, 0xc6, ESTRINGS::E_Strings(0xc), anims[28], &g_temp_tax_rate, 10, ESTRINGS::E_Strings(0x93), 0x29);

        mp_fields[21] = fields::Add_Multi_Button_Field(
            0xea, 0xc6, ESTRINGS::E_Strings(0xc), anims[29], &g_temp_tax_rate, 20, ESTRINGS::E_Strings(0x95), 0x29);

        mp_fields[22] = fields::Add_Multi_Button_Field(
            0x113, 0xc6, ESTRINGS::E_Strings(0xc), anims[30], &g_temp_tax_rate, 30, ESTRINGS::E_Strings(0x97), 0x29);

        mp_fields[23] = fields::Add_Multi_Button_Field(
            0x13c, 0xc6, ESTRINGS::E_Strings(0xc), anims[31], &g_temp_tax_rate, 40, ESTRINGS::E_Strings(0x99), 0x29);

        mp_fields[24] = fields::Add_Multi_Button_Field(
            0x165, 0xc6, ESTRINGS::E_Strings(0xc), anims[32], &g_temp_tax_rate, 50, ESTRINGS::E_Strings(0x9b), 0x29);
    }

    void __cdecl Draw_Tax_Rate_Popup(game::s_game& owner) {
        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MOX::draw_main_screen_to_back = 1;
            Mainpups_Tested_Execute_Autofunction(owner);
            COLONY::full_draw = 1;
            animate::Draw(0, 0, anims[36]);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }
    }

    void Evaluate_Tax_Rate_Input(game::s_game& owner, int16_t* input_val, int16_t* scan_val, int16_t* exit_flag) {
        if (mp_fields[25] == *input_val) {
            *exit_flag = 1;
            player_orders::Set_Tax(owner.world, MOX::local_player, static_cast<uint8_t>(g_temp_tax_rate));
        } else if (*input_val != 0) {
            if (player_orders::Set_Tax(owner.world, MOX::local_player, static_cast<uint8_t>(g_temp_tax_rate))) {
                COLCALC::Do_Player_Colony_Calculations(owner, MOX::local_player);
            }
            COLONY::full_draw = 1;
        }

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
        }
    }

    void __cdecl Eric_Pop_Fields() {
        if (num_field_saves > 0) {
            num_field_saves--;
            FIELDSAV::Restore_Field_Stats(&stats_array[num_field_saves]);
        }
    }

    void __cdecl Do_Popup_Cleanup() {
        Eric_Pop_Fields();
        fields::Deactivate_Auto_Function();

        if (autofunction_ctr == 1) {
            MOX2::Put_Auto_Function(&eric_saved_autofunction);
            autofunction_ctr--;
        } else if (autofunction_ctr == 2) {
            MOX2::Put_Auto_Function(&eric_saved_autofunction2);
            autofunction_ctr--;
        }

        video::Copy_Back_To_Off();
        MOX::FULL_DRAW_SCREEN_FLAG = 1;
        allocate::Pop_Block(MOX::screen_seg);
        ERIC::Set_Refresh_Mode(g_refresh_mode);
        MOX::draw_system_display_without_button = 0;
        explode_flag = 1;
        fields::Deactivate_Help_List();
        MOX::need_to_restore_help_list = 1;
    }

    void __cdecl Clear_System_Special_Slots() {
        anims[7] = nullptr;
        anims[0] = nullptr;
        g_msg_ptr = nullptr;
    }

    void __cdecl Clear_New_Officer_Slots() {
        anims[10] = nullptr;
        MAINPUPS::g_msg_ptr = nullptr;
    }

    void __cdecl Update_Officer_Gains_Level_Fields() {
        MAINPUPS::Eric_Push_Fields();
        MAINPUPS::Add_Officer_Gains_Level_Fields();
        ERICHELP::Set_Officer_Information_Popup_Help_List();
    }

    void __cdecl Add_Officer_Gains_Level_Fields() {
        char* hotkey;
        int16_t sound;

        sound = 0;
        hotkey = ESTRINGS::E_Strings(12 /* 0xc */);

        // Creates a full-screen (640x480) hidden input field
        MAINPUPS::mp_fields[0] = fields::Add_Hidden_Field(0, 0, 639 /* 0x27f */, 479 /* 0x1df */, hotkey, (int8_t)sound);
    }

    void Build_Generic_Planet_Or_Colony_Description_String_Formatted(const game::s_game_state& world, game::id_planet planet_idx, char* buffer, uint32_t buffer_size) {
        if (buffer == nullptr || buffer_size == 0) {
            return;
        }

        char chunk[256];
        buffer[0] = '\0';
        const s_planet_data* p = &world.planets.at(planet_idx);

        if (p->colony_id == game::NO_COLONY) {
            if (p->planet_type != PLANET_TYPE_PLANET) {
                char* planet_name = HACCESS::Get_Planet_Name(world, planet_idx);
                snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x56), planet_name);
                strlcat(buffer, chunk, buffer_size);
                strlcat(buffer, ESTRINGS::E_Strings(0x133), buffer_size);
                return;
            }

            s_potential_colony_info potential_info;
            COLCALC::Compute_Potential_Colony_Info(&world.players.at(MOX::local_player.id), p, &potential_info);

            char* planet_name = HACCESS::Get_Planet_Name(world, planet_idx);
            /* fmtpara \x1A0 and \x1A1 toggle inline paragraph justification for these stat lines. */
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x52), "\x1A"
                                                                       "0",
                planet_name);
            strlcat(buffer, chunk, buffer_size);

            char* climate_str = MOX::planet_climate_string[p->climate];
            char* size_str = MOX::planet_size_string[p->size];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x4D), "\x1A"
                                                                       "0",
                size_str,
                climate_str);
            strlcat(buffer, chunk, buffer_size);

            char* mineral_str = MOX::mineral_class_string[p->mineral_class];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x6F), "\x1A"
                                                                       "0",
                mineral_str);
            strlcat(buffer, chunk, buffer_size);

            char* gravity_str = MOX::planet_gravity_string[p->gravity_class];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x53), "\x1A"
                                                                       "0",
                gravity_str);
            strlcat(buffer, chunk, buffer_size);

            if ((potential_info.food % 2) == 0) {
                snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x65), "\x1A"
                                                                           "0",
                    "\x1A"
                    "1",
                    potential_info.food / 2);
            } else {
                snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x64), "\x1A"
                                                                           "0",
                    "\x1A"
                    "1",
                    potential_info.food / 2,
                    potential_info.food % 2);
            }
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x6B), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                potential_info.industry);
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x74), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                potential_info.research);
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x6C), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                potential_info.maintenance);
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x79), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                potential_info.worker_bonus);
            strlcat(buffer, chunk, buffer_size);

            int16_t max_pop = COLCALC::Planet_Max_Population_For_Player(world, p, MOX::local_player);
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x6D), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                max_pop);
            strlcat(buffer, chunk, buffer_size);
        } else {
            const s_colony* c = &world.colonies.at(p->colony_id);
            const char* race_name = world.players.at(c->owner.id).race_name;
            char* planet_name = HACCESS::Get_Planet_Name(world, planet_idx);

            /* fmtpara \x1A0 and \x1A1 toggle inline paragraph justification for these stat lines. */
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x49), "\x1A"
                                                                       "0",
                planet_name,
                race_name);
            strlcat(buffer, chunk, buffer_size);

            char* climate_str = MOX::planet_climate_string[static_cast<uint8_t>(c->climate)];
            char* size_str = MOX::planet_size_string[p->size];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x4D), "\x1A"
                                                                       "0",
                size_str,
                climate_str);
            strlcat(buffer, chunk, buffer_size);

            char* mineral_str = MOX::mineral_class_string[p->mineral_class];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x6F), "\x1A"
                                                                       "0",
                mineral_str);
            strlcat(buffer, chunk, buffer_size);

            char* gravity_str = MOX::planet_gravity_string[p->gravity_class];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x53), "\x1A"
                                                                       "0",
                gravity_str);
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x5E), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                static_cast<uint8_t>(c->food2_per_farmer) / 2);
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x5F), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                static_cast<uint8_t>(c->industry_per_worker));
            strlcat(buffer, chunk, buffer_size);

            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x60), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                static_cast<uint8_t>(c->research_per_scientist));
            strlcat(buffer, chunk, buffer_size);

            if (legacy_world::Encode_Player_Slot(c->owner) == legacy_world::Encode_Player_Slot(MOX::local_player)) {
                snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x70), "\x1A"
                                                                           "0",
                    "\x1A"
                    "1",
                    c->morale * 5);
                strlcat(buffer, chunk, buffer_size);
            }

            int16_t max_pop = COLCALC::Planet_Max_Population_For_Player(world, p, c->owner);
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x71), "\x1A"
                                                                       "0",
                "\x1A"
                "1",
                static_cast<uint8_t>(c->n_pops),
                max_pop);
            strlcat(buffer, chunk, buffer_size);
        }

        if (p->planet_special != SYSTEM_SPECIAL_NO_SPECIAL) {
            char* special_str = MOX::planet_special_string[p->planet_special];
            snprintf(chunk, sizeof(chunk), ESTRINGS::E_Strings(0x50), "\x1A"
                                                                       "0",
                special_str);
            strlcat(buffer, chunk, buffer_size);
        }
    }

    game::id_star Dragon_New_Star_Popup(game::s_game& owner, game::id_player player, game::id_star origin) {
        const auto star_idx = game::Star_Slot(owner.world, origin);
        if (star_idx < 0) return game::NO_STAR;
        auto ret_val = game::NO_STAR;
        int16_t scanned_input;
        int16_t input_val;
        int16_t flag;
        s_colors colors;

        colors.colors[0] = 0x9f;
        colors.colors[1] = 0xa0;
        colors.colors[2] = 0xa1;
        colors.colors[3] = 0xa2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        input_val = 0;
        flag = 0;

        popup_player = player;
        dragon_origin = origin;
        field_mode = 0;
        last_scanned_field = -1;

        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        Load_Dragon_New_Star_Popup();
        Do_Popup_Setup(owner, star_idx, anims[37]);
        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Dragon_New_Star_Popup, 1);
        ERICHELP::Set_Dragon_New_Star_Popup_Help_List();
        Update_Dragon_New_Star_Fields(owner.world);
        Draw_Dragon_New_Star_Popup(owner);
        RUSS::Mox_Sync_Update(owner);
        video::Set_Refresh_Differential();

        do {
            input_val = fields::Get_Input(owner);
            scanned_input = fields::Scan_Input();
            ret_val = Evaluate_Dragon_New_Star_Input(owner, input_val, scanned_input, &flag, origin);
            Draw_Dragon_New_Star_Popup(owner);
            RUSS::Mox_Sync_Update(owner);
        } while (flag == 0);

        Do_Popup_Cleanup();
        fields::Deactivate_Help_List();

        popup_player = game::NO_PLAYER;
        dragon_origin = game::NO_STAR;
        g_star_n = -1;

        return ret_val;
    }

    void Player_Attacked_Popup(game::s_game& owner, game::owner_slot attacker, game::owner_slot defender, int16_t star_idx, game::id_colony colony_idx) {
        const auto& world = owner.world;
        char attacker_name[500];
        char location_name[500];
        char defender_name[500];
        char formatted_msg[sizeof(attacker_name) + sizeof(location_name) + sizeof(defender_name) + 64];

        MOX2::Get_Auto_Function(&eric_saved_autofunction);

        if (colony_idx == game::NO_COLONY) {
            strlcpy(location_name, world.stars.at(game::Star_Key_At_Slot(world, star_idx)).name, sizeof(location_name));
        } else {
            strlcpy(location_name, HACCESS::Get_Planet_Name(world, world.colonies.at(colony_idx).planet_id), sizeof(location_name));
        }

        if (const auto player = factions::Player(attacker); player != game::NO_PLAYER) {
            if (MOX::settings.language == 4) {
                snprintf(attacker_name, sizeof(attacker_name), "%s", world.players[player.id].race_name);
            } else {
                snprintf(attacker_name, sizeof(attacker_name), ESTRINGS::E_Strings(0x3A), world.players[player.id].race_name);
            }
        } else {
            int16_t str_id;
            switch (attacker.code) {
                case MAX_PLAYERS: str_id = 0x1FF; break;
                case 9: str_id = 0x202; break;
                case 10: str_id = 0x9F; break;
                case 11: str_id = 0xA0; break;
                case 12: str_id = 0xA1; break;
                case 13: str_id = 0xA2; break;
                case 14: str_id = 0xA3; break;
                default: str_id = 0xA4; break;
            }
            strlcpy(attacker_name, ESTRINGS::E_Strings(str_id), sizeof(attacker_name));
        }

        if (const auto player = factions::Player(defender); player != game::NO_PLAYER) {
            snprintf(defender_name, sizeof(defender_name), ESTRINGS::E_Strings(0x46), world.players[player.id].race_name);
        } else {
            strlcpy(defender_name, ESTRINGS::E_Strings(0xA5), sizeof(defender_name));
        }

        if (MOX::settings.language == 4) {
            snprintf(
                formatted_msg,
                sizeof(formatted_msg),
                "SI COMBATTE NEL SISTEMA %s\n\n  Attaccante: %s\n  Difensore: %s",
                location_name,
                attacker_name,
                defender_name);
        } else {
            int16_t format_id = (colony_idx == game::NO_COLONY) ? 0x31 : 0x30;
            snprintf(formatted_msg, sizeof(formatted_msg), ESTRINGS::E_Strings(format_id), attacker_name, defender_name, location_name);
        }

        ERICHELP::Set_Player_Attacked_Popup_Help_List();
        GENDRAW::Message_Box_Exploding_Star(owner, formatted_msg, star_idx);
        fields::Deactivate_Help_List();
        fields::Deactivate_Auto_Function();
        MOX2::Put_Auto_Function(&eric_saved_autofunction);
    }

    defense_selection Defense_Colony_Selection_Popup(game::s_game& owner, int16_t star_idx, game::id_player player) {
        defense_selection selected_defense;
        s_animation_header* popup_buffer;
        int16_t scanned_field = 0;
        int16_t input_event = 0;
        int16_t leave_popup = 0;
        s_colors colors;

        colors.colors[0] = 0x9F;
        colors.colors[1] = 0xA0;
        colors.colors[2] = 0xA1;
        colors.colors[3] = 0xA2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        last_scanned_field = -1;
        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(owner.world, star_idx);
        MOX::local_player = player;
        popup_player = player;

        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        Load_Colony_Defense_Selection_Popup();

        popup_buffer = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", 0x49, MOX::global_cache_seg);
        Do_Popup_Setup(owner, star_idx, popup_buffer);

        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Defense_Selection_Popup, 1);

        Update_Colony_Defense_Fields(owner);
        last_scanned_field = mp_fields[1];

        Draw_Defense_Selection_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        do {
            timer::Release_Time(2);
            timer::Mark_Time();

            input_event = fields::Get_Input(owner);
            scanned_field = fields::Scan_Input();

            selected_defense = Evaluate_Defense_Selection_Input(owner, &input_event, &scanned_field, &leave_popup);

            Draw_Defense_Selection_Popup(owner);
            RUSS::Mox_Sync_Update(owner);
        } while (leave_popup == 0);

        Do_Popup_Cleanup();

        return selected_defense;
    }

    /**
     * Adds UI fields for a slider control including the scroll bar, directional buttons, 
     * and a background hidden field.
     * 
     * @param min_val The lower limit and initial value of the slider.
     * @param max_val The upper limit of the slider range.
     * @param value_ptr Pointer to the variable that will store the slider's state.
     */
    void __cdecl Add_Slider_Fields(int16_t min_val, int16_t max_val, int16_t* value_ptr) {
        char* tooltip_generic = ESTRINGS::E_Strings(12);

        // Main scroll bar field
        mp_fields[11] = fields::Add_Scroll_Field(
            g_x + 37 /* 0x25 */,
            g_y + 149 /* 0x95 */,
            min_val,
            max_val + 1,
            min_val,
            max_val,
            207 /* 0xcf */,
            13 /* 0xd */,
            value_ptr,
            tooltip_generic,
            0);

        // Slider navigation buttons
        mp_fields[10] = fields::Add_Button_Field(
            g_x + 15 /* 0xf */,
            g_y + 154 /* 0x9a */,
            tooltip_generic,
            anims[34],
            ESTRINGS::E_Strings(11 /* 0xb */),
            40 /* 0x28 */
        );

        mp_fields[9] = fields::Add_Button_Field(
            g_x + 256 /* 0x100 */,
            g_y + 154 /* 0x9a */,
            tooltip_generic,
            anims[33],
            ESTRINGS::E_Strings(137 /* 0x89 */),
            40 /* 0x28 */
        );

        mp_fields[2] = fields::Add_Button_Field(
            g_x + 15 /* 0xf */,
            g_y + 174 /* 0xae */,
            tooltip_generic,
            anims[35],
            ESTRINGS::E_Strings(135 /* 0x87 */),
            40 /* 0x28 */
        );

        mp_fields[3] = fields::Add_Button_Field(
            g_x + 208 /* 0xd0 */,
            g_y + 174 /* 0xae */,
            tooltip_generic,
            anims[4],
            ESTRINGS::E_Strings(12 /* 0xc */),
            40 /* 0x28 */
        );

        // Hidden field covering the screen to block underlying interactions
        mp_fields[0] = fields::Add_Hidden_Field(
            0,
            0,
            639 /* 0x27f */,
            479 /* 0x1df */,
            tooltip_generic,
            0);
    }

    void __cdecl Load_Slider_Fields() {
        Eric_Push_Fields();
        Add_Slider_Fields(g_min, g_max, &g_var);
    }

    int16_t Slider_Popup(game::s_game& owner, int16_t min, int16_t max, int16_t initial_value, char* msg, int16_t popup_style) {
        int16_t input = 0;
        last_scanned_field = -1;
        int16_t done = 0;
        int16_t scanned_field;

        g_min = min;
        g_max = max;
        g_msg = msg;
        g_var = initial_value;

        Load_SLIDER_Popup();
        Do_Popup_Setup(owner, popup_style, anims[14]);
        remap::Calculate_Picture_Remap_Colors(anims[14]);
        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Slider_Popup, 1);
        Load_Slider_Fields();
        Draw_Slider_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        do {
            input = fields::Get_Input(owner);
            scanned_field = fields::Scan_Input();
            Draw_Slider_Popup(owner);
            RUSS::Mox_Sync_Update(owner);
            Evaluate_Slider_Input(&input, &scanned_field, &done);
        } while (done == 0);

        Do_Popup_Cleanup();
        return g_var;
    }

    game::id_planet New_Colony_Selection_Popup(game::s_game& owner, int16_t star_idx, uint8_t using_colony_ship) {
        s_colors colors;
        colors.colors[0] = 0x9f;
        colors.colors[1] = 0xa0;
        colors.colors[2] = 0xa1;
        colors.colors[3] = 0xa2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        int16_t input = 0;
        int16_t done = 0;
        int16_t scan_input;

        g_using_colony_ship = using_colony_ship;
        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(owner.world, star_idx);
        last_scanned_field = -1;

        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        Load_Colony_Fields();
        Set_G_Special_Value(owner.world, star_idx);
        Clear_System_Special_Slots();

        s_animation_header* popup_bg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", 0x49, MOX::global_cache_seg);
        Do_Popup_Setup(owner, star_idx, popup_bg);

        fields::Deactivate_Help_List();
        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Selection_Popup, 1);

        Update_Selection_Fields(owner);
        Draw_Selection_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        game::id_planet result;
        do {
            timer::Release_Time(2);
            timer::Mark_Time();
            input = fields::Get_Input(owner);
            scan_input = fields::Scan_Input();
            result = Evaluate_Selection_Input(owner, &input, &scan_input, &done);
            Draw_Selection_Popup(owner);
            RUSS::Mox_Sync_Update(owner);
        } while (done == 0);

        if (namestar::Can_Change_Star_Name(owner.world, star_idx) != 0 &&
            MOX::settings.animations_on == 0 &&
            result != game::NO_PLANET) {
            int16_t y = namestar::Star_Name_Popup_Screen_Center_Y();
            int16_t x = namestar::Star_Name_Popup_Screen_Center_X();
            namestar::Change_Star_Name_Popup(owner, x, y, star_idx, 0);
        }

        Do_Popup_Cleanup();

        return result;
    }

    game::id_planet New_Outpost_Selection_Popup(game::s_game& owner, int16_t star_id) {
        selection_state_flag = 1;
        game::id_planet result = New_Colony_Selection_Popup(owner, star_id, 0);
        selection_state_flag = 0;
        return result;
    }

    game::id_planet Drop_Troops_Selection_Popup(game::s_game& owner, int16_t target_idx) {
        selection_state_flag = 2;
        game::id_planet result = New_Colony_Selection_Popup(owner, target_idx, 0);
        selection_state_flag = 0;
        return result;
    }

    bool Random_New_Officer_Popup(game::s_game& owner, game::id_player player) {
        auto& world = owner.world;
        const auto capital_colony = ERIC::Player_Capitol_World(world, player);
        int16_t star_idx = capital_colony != game::NO_COLONY
            ? game::Star_Slot(world, world.planets.at(world.colonies.at(capital_colony).planet_id).star_id)
            : -1;

        s_colors colors;
        colors.colors[0] = 0x9F;
        colors.colors[1] = 0xA0;
        colors.colors[2] = 0xA1;
        colors.colors[3] = 0xA2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        popup_player = player;

        if (on_officer_screen_flag == 0) {
            g_officer = leader_slots::Encode(world.players.at(player.id).officer_for_hire);
        }

        int32_t cost = OFFICER::Officer_Cost(world, player, leader_slots::Decode(g_officer));

        field_state = 2;
        if (cost <= world.players.at(player.id).bc) {
            field_state = 0;
        }

        if (star_idx == -1) {
            const game::id_colony colony_idx = ERIC::Pick_Random_Colony(world, player);
            if (colony_idx != game::NO_COLONY) {
                star_idx = game::Star_Slot(world, world.planets.at(world.colonies.at(colony_idx).planet_id).star_id);
            }
        }

        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(world, star_idx);

        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        Clear_New_Officer_Slots();

        if (on_officer_screen_flag != 0) {
            Load_New_Officer_Popup_For_Officer_Screen(world);
        } else {
            Load_New_Officer_Popup(world);
        }

        Do_Popup_Setup(owner, star_idx, anims[10]);

        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Random_New_Officer_Popup, 1);
        Update_Random_New_Officer_Fields(world);

        last_scanned_field = mp_fields[1];

        video::Set_Refresh_Stencil();
        video::Set_Page_Off();

        Draw_Random_New_Officer_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        bool done = false;
        bool accepted = false;
        const bool show_result_window =
            world.rules.game_difficulty == GAME_DIFFICULTY_TUTOR &&
            on_officer_screen_flag == 0;

        do {
            int16_t input = fields::Get_Input(owner);
            int16_t scan_input = fields::Scan_Input();

            OFFICER::Wrapper_For_Officer_Popup_Help_Fields(owner, input, g_officer);

            if (field_state == 0) {
                if (input == mp_fields[7]) {
                    int32_t hire_cost = OFFICER::Officer_Cost(world, MOX::local_player, leader_slots::Decode(g_officer));
                    if (hire_cost <= world.players.at(popup_player.id).bc) {
                        field_state = 3;
                        accepted = true;
                    } else {
                        field_state = 2;
                        accepted = false;
                    }

                    Eric_Pop_Fields();
                    Update_Random_New_Officer_Fields(world);

                    if (show_result_window) {
                        COLONY::full_draw = 1;
                    } else {
                        done = true;
                    }

                    fields::Clear_Mouse_Buffer();
                    fields::Set_Input_Delay(3);
                } else if (input == mp_fields[8]) {
                    field_state = 1;
                    accepted = false;

                    Eric_Pop_Fields();
                    Update_Random_New_Officer_Fields(world);

                    if (show_result_window) {
                        COLONY::full_draw = 1;
                    } else {
                        field_state = 0;
                        done = true;
                    }

                    fields::Clear_Mouse_Buffer();
                    fields::Set_Input_Delay(3);
                } else if (input == -mp_fields[8]) {
                    int32_t info_cost = OFFICER::Officer_Cost(world, popup_player, leader_slots::Decode(g_officer));
                    auto* leader = &world.leaders.at(g_officer);
                    char* level_name = MOX::officer_level_names[leader->level];
                    char buffer[500];

                    snprintf(buffer, sizeof(buffer), ESTRINGS::E_Strings(0x1fb), level_name, leader, info_cost);
                    TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x1bf), buffer);

                    fields::Deactivate_Auto_Function();
                    fields::Assign_Auto_Function(Draw_Random_New_Officer_Popup, 1);
                    Eric_Pop_Fields();
                    Update_Random_New_Officer_Fields(world);

                    COLONY::full_draw = 1;
                } else if (input == -mp_fields[7]) {
                    int32_t info_cost = OFFICER::Officer_Cost(world, popup_player, leader_slots::Decode(g_officer));
                    auto* leader = &world.leaders.at(g_officer);
                    char* level_name = MOX::officer_level_names[leader->level];
                    char buffer[500];

                    snprintf(buffer, sizeof(buffer), ESTRINGS::E_Strings(0x1fa), level_name, leader, info_cost);
                    TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x141), buffer);

                    fields::Deactivate_Auto_Function();
                    fields::Assign_Auto_Function(Draw_Random_New_Officer_Popup, 1);
                    Eric_Pop_Fields();
                    Update_Random_New_Officer_Fields(world);

                    COLONY::full_draw = 1;
                }
            } else if (input > 0) {
                done = true;
            }

            Draw_Random_New_Officer_Popup(owner);
            RUSS::Mox_Sync_Update(owner);

        } while (!done);

        popup_player = game::NO_PLAYER;
        Do_Popup_Cleanup();

        return accepted;
    }

    void New_System_Discovery_Popup(game::s_game& owner, int16_t star_idx, uint8_t special_flag) {
        int16_t input_val = 0;
        int16_t scanned_val = 0;
        auto leader = game::NO_LEADER;
        s_colors colors;

        colors.colors[0] = 0x9f;
        colors.colors[1] = 0xa0;
        colors.colors[2] = 0xa1;
        colors.colors[3] = 0xa2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(owner.world, star_idx);

        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        Load_System_Discovery_Popup();

        g_special = special_flag;
        Clear_System_Special_Slots();

        s_animation_header* anim = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", 0x49, MOX::global_cache_seg);
        Do_Popup_Setup(owner, star_idx, anim);

        video::Copy_Off_To_Back();
        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Discovery_Popup, 1);
        fields::Deactivate_Help_List();
        Update_Discovery_Fields(owner);

        last_scanned_field = mp_fields[1];

        Draw_Discovery_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        do {
            timer::Release_Time(2);
            timer::Mark_Time();

            input_val = fields::Get_Input(owner);
            scanned_val = fields::Scan_Input();

            if (g_special == SYSTEM_SPECIAL_NO_SPECIAL) {
                Evaluate_Discovery_Input(owner, &input_val, &scanned_val);
            } else {
                if (g_special == SYSTEM_SPECIAL_MAROONED_HERO) {
                    int16_t prev_x = g_x;
                    int16_t prev_y = g_y;

                    g_special = SYSTEM_SPECIAL_NO_SPECIAL;

                    uint8_t can_join = OFFICER::Marooned_Hero_At_Star_Can_Join(
                        owner, game::Star_Key_At_Slot(owner.world, star_idx), &leader, MOX::local_player, MOX::Tech_Grant_Context(), true);

                    if (leader != game::NO_LEADER) {
                        if (can_join == 0) Marooned_Officer_Fails_Popup(owner, star_idx, leader_slots::Encode(leader));
                        else Marooned_Officer_Joins_Popup(owner, star_idx, leader_slots::Encode(leader));
                    }

                    input_val = 0;
                    COLONY::full_draw = 1;
                    g_x = prev_x;
                    g_y = prev_y;

                    fields::Deactivate_Auto_Function();
                    fields::Assign_Auto_Function(Draw_Discovery_Popup, 1);
                } else if (input_val != 0) {
                    input_val = 0;
                    g_special = SYSTEM_SPECIAL_NO_SPECIAL;
                    COLONY::full_draw = 1;
                }

                if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                    COLONY::full_draw = 1;
                }
            }

            Draw_Discovery_Popup(owner);
            RUSS::Mox_Sync_Update(owner);

        } while (input_val < 1 || g_special != SYSTEM_SPECIAL_NO_SPECIAL);

        Do_Popup_Cleanup();
    }

    void Officer_Gains_Level_Popup(game::s_game& owner, int16_t star_handle, int16_t officer_idx) {
        s_colors colors;
        int16_t input;

        colors.colors[0] = 0x9f;
        colors.colors[1] = 0xa0;
        colors.colors[2] = 0xa1;
        colors.colors[3] = 0xa2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        COLONY::sys_disp_star_handle = game::Star_Key_At_Slot(owner.world, star_handle);
        fonts::Set_Font_Style_Shadow_Down(1, &colors);
        g_officer = officer_idx;

        Clear_New_Officer_Slots();
        Load_Officer_Gains_Level_Popup(owner.world);
        Do_Popup_Setup(owner, star_handle, anims[10]);

        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(Draw_Officer_Gains_Level_Popup, 1);

        Update_Officer_Gains_Level_Fields();
        last_scanned_field = mp_fields[1];

        video::Set_Page_Off();
        Draw_Officer_Gains_Level_Popup(owner);
        RUSS::Mox_Sync_Update(owner);

        do {
            input = fields::Get_Input(owner);
            fields::Scan_Input();
            Draw_Officer_Gains_Level_Popup(owner);
            RUSS::Mox_Sync_Update(owner);
        } while (input == 0);

        Do_Popup_Cleanup();
    }

    const char* __cdecl System_Special_Desc(int16_t desc_id) {
        if (g_msg_ptr == nullptr) {
            g_msg_ptr = (char*)farload::Far_Reload_Next_Data(
                ESTRINGS::E_Strings(0x170),
                desc_id,
                MOX::screen_seg,
                0,
                1,
                0x258 /* 600 */
            );
            string_overrides::Apply_String(ESTRINGS::E_Strings(0x170), desc_id + 1, g_msg_ptr, 600);
        }
        return g_msg_ptr;
    }

    s_animation_header* __cdecl System_Special_Anim(int16_t star_idx, int16_t anim_type) {
        if (anims[7] == nullptr) {
            if (anim_type == SYSTEM_SPECIAL_SPACE_MONSTER) {
                int16_t monster_idx = RUSS::Star_To_Monster(star_idx);
                anims[7] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, monster_idx + 15, MOX::screen_seg);
            } else {
                anims[7] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, anim_type + 4, MOX::screen_seg);
            }
        }

        if (anims[0] == nullptr) {
            anims[0] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0, MOX::screen_seg);
        }

        return anims[7];
    }

    void __cdecl Draw_Special_Info_Popup(int16_t x, int16_t y, s_animation_header* anim, const char* title, const char* text) {
        s_colors font_colors;
        font_colors.colors[0] = 0x6E; /* 'n' */
        font_colors.colors[1] = 0x71; /* 'q' */
        font_colors.colors[2] = 0x73; /* 's' */
        font_colors.colors[3] = 0;
        font_colors.colors[4] = 0;
        font_colors.colors[5] = 0;
        font_colors.colors[6] = 0;
        font_colors.colors[7] = 0;

        int16_t h = animate::Get_Height(anims[0]);
        int16_t w = animate::Get_Width(anims[0]);

        graphics::Fill(x + 3, y + 3, x + w - 3, y + h - 3, 0);

        animate::Draw(x, y, anims[0]);
        animate::Draw(x + 4, y + 4, anim);

        fonts::Set_Font_Style(1, &font_colors);
        fonts::Print_Centered(x + 0xDE, y + 10, title);

        BILL::_Print_Paragraph(x + 0x78, y + 0x17, 0xCD, text, 2);
    }

    int16_t Colony_Selection_Popup(game::s_game& owner,
        s_invasion_side_info* attacker,
        s_invasion_side_info* defender,
        int32_t random_seed,
        game::id_colony colony_idx,
        int16_t bombardment_result,
        int8_t has_stellar_converter) {
        s_colony_combat_popup_data data;

        g_data_ptr = &data;

        MOX2::Get_Auto_Function(&temp_af);
        MOX2::Execute_Auto_Function(owner, temp_af);

        RUSS::Mox_Sync_Update(owner);

        Update_CCP_Display_Data_Invasion(
            owner.world,
            g_data_ptr,
            attacker,
            defender,
            random_seed,
            colony_idx,
            bombardment_result,
            has_stellar_converter);

        return Colony_Combat_Popup(owner, &data, 0);
    }

    void Update_CCP_Display_Data_Invasion(const game::s_game_state& world,
        s_colony_combat_popup_data* ccp_data,
        s_invasion_side_info* attacker,
        s_invasion_side_info* defender,
        int32_t random_seed,
        game::id_colony colony_idx,
        int16_t bombardment_result,
        int8_t has_stellar_converter) {
        ccp_data->bombardment_result = bombardment_result;
        ccp_data->attacker = attacker;
        ccp_data->colony_idx = colony_idx;
        ccp_data->defender = defender;
        ccp_data->random_seed = random_seed;
        ccp_data->has_stellar_converter = has_stellar_converter;
        ccp_data->attacking_faction = attacker->faction.get();
        ccp_data->defending_faction = defender->faction.get();

        for (int i = 0; i < 4; ++i) {
            ccp_data->attacker_unit_counts[i] = attacker->unit_counts[i];
            ccp_data->defender_unit_counts[i] = defender->unit_counts[i];
        }

        const auto& colony = world.colonies.at(colony_idx);
        ccp_data->n_pops = static_cast<int16_t>(static_cast<uint8_t>(colony.n_pops));
        ccp_data->n_bldgs = COLONY::N_Bldgs(world, colony_idx);
        ccp_data->best_shield_bldg = Get_Colony_Best_Shield_Bldg(colony);
    }

    int16_t Colony_Combat_Popup(game::s_game& owner, s_colony_combat_popup_data* popup_data, int16_t popup_mode) {
        auto& world = owner.world;
        bool invasion_started = false;
        int16_t done = 0;
        int16_t var_1C = 0;
        int16_t scan_val = 0;
        int16_t input_val = 0;
        bool invasion_done = false;
        int16_t bomb_hit_val1;
        int16_t bomb_hit_val2;
        s_colors colors;
        char buffer[500];

        colors.colors[0] = 0x9F;
        colors.colors[1] = 0xA0;
        colors.colors[2] = 0xA1;
        colors.colors[3] = 0xA2;
        colors.colors[4] = 0;
        colors.colors[5] = 0;
        colors.colors[6] = 0;
        colors.colors[7] = 0;

        COLGCBT::g_ctr = 0;
        MAINPUPS::last_scanned_field = -1;
        g_data_ptr = popup_data;

        fonts::Load_Palette(0, 0, 0xFF);
        palette::Clear_Palette_Changes(0, 0xFF);
        fonts::Set_Font_Style_Shadow_Down(1, &colors);

        MAINPUPS::Load_Colony_Combat_Popup(owner.world);
        FLCQUEUE::Free_Flic_Queue_And_Pointers();

        s_animation_header* anim = COLONY::C_Anims(owner, 0xD);
        remap::Calculate_Picture_Remap_Colors(anim);

        int16_t star_idx = game::Star_Slot(world, world.planets.at(world.colonies.at(MAINPUPS::g_data_ptr->colony_idx).planet_id).star_id);
        MAINPUPS::Do_Popup_Setup(owner, star_idx, anims[3]);

        fields::Deactivate_Auto_Function();
        fields::Assign_Auto_Function(MAINPUPS::Draw_Colony_Combat_Popup, 1);

        MAINPUPS::Update_Colony_Combat_Fields(owner.world, popup_mode, &var_1C);
        MAINPUPS::Draw_Colony_Combat_Popup(owner);
        RUSS::Mox_Sync_Update(owner);
        video::Set_Refresh_Stencil();

        if (popup_mode == 2) {
            invasion_started = true;
        } else if (popup_mode == 1) {
            MAINPUPS::Setup_To_Apply_Bomb_Hits(MAINPUPS::g_data_ptr->bomb, &bomb_hit_val1, &bomb_hit_val2);
        }

        world.random_seed = MAINPUPS::g_data_ptr->random_seed;
        MAINPUPS::g_state = popup_mode;

        while (true) {
            timer::Mark_Time();
            COLONY::full_draw = 1;
            MAINPUPS::Eric_Pop_Fields();
            MAINPUPS::Update_Colony_Combat_Fields(owner.world, popup_mode, &var_1C);

            input_val = fields::Get_Input(owner);
            scan_val = fields::Scan_Input();

            if (popup_mode == 2) {
                if (MAINPUPS::g_data_ptr->n_pops <= 0) {
                    invasion_done = true;
                }
                while (true) {
                    bool is_combat_active = ((uint8_t)MAINPUPS::g_data_ptr->attacker->current_troop_type_idx < 4) &&
                        ((uint8_t)MAINPUPS::g_data_ptr->defender->current_troop_type_idx < 4);

                    if (is_combat_active && invasion_started) {
                        if (COLGCBT::g_ctr % 10 != 0 && !invasion_done) {
                            break;
                        }
                        invasion::Ground_Combat_Round(
                            world, MAINPUPS::g_data_ptr->attacker, MAINPUPS::g_data_ptr->defender, invasion::settings.roll_random_bonus);
                        MAINPUPS::Update_CCP_Display_Data_Invasion(
                            world,
                            MAINPUPS::g_data_ptr,
                            MAINPUPS::g_data_ptr->attacker,
                            MAINPUPS::g_data_ptr->defender,
                            world.random_seed,
                            MAINPUPS::g_data_ptr->colony_idx,
                            MAINPUPS::g_data_ptr->bombardment_result,
                            MAINPUPS::g_data_ptr->has_stellar_converter);
                        COLONY::full_draw = 1;
                    } else {
                        invasion_started = true;
                        if (input_val != 0) {
                            if (!invasion_done) {
                                input_val = 0;
                                invasion_done = true;
                            }
                        }
                    }

                    if (!invasion_done) {
                        break;
                    }

                    if ((uint8_t)MAINPUPS::g_data_ptr->attacker->current_troop_type_idx >= 4 ||
                        (uint8_t)MAINPUPS::g_data_ptr->defender->current_troop_type_idx >= 4) {
                        break;
                    }
                }
            } else if (popup_mode == 1) {
                MAINPUPS::Apply_Next_Bomb_Hit(owner, MAINPUPS::g_data_ptr->bomb, &var_1C, &bomb_hit_val1, &bomb_hit_val2);
            }

            int16_t result = MAINPUPS::Evaluate_Colony_Combat_Input(owner, &input_val, &scan_val, &done, &var_1C);
            MAINPUPS::Draw_Colony_Combat_Popup(owner);
            RUSS::Mox_Sync_Update(owner);

            if (popup_mode == 2) {
                s_invasion_side_info* attacker = MAINPUPS::g_data_ptr->attacker;
                s_invasion_side_info* defender = MAINPUPS::g_data_ptr->defender;

                if ((uint8_t)attacker->current_troop_type_idx >= 4 || (uint8_t)defender->current_troop_type_idx >= 4) {
                    int16_t str_id;
                    const auto player = factions::Player(attacker->faction.get());

                    if ((uint8_t)attacker->current_troop_type_idx < 4) {
                        str_id = 0x3F;
                    } else {
                        str_id = 0x3C;
                    }

                    char* race_name = world.players.at(player.id).race_name;
                    char* planet_name = HACCESS::Get_Planet_Name(world, world.colonies.at(MAINPUPS::g_data_ptr->colony_idx).planet_id);

                    char* fmt = ESTRINGS::E_Strings(str_id);
                    snprintf(buffer, sizeof(buffer), fmt, planet_name, race_name);
                    GENDRAW::Message_Box(owner, buffer);

                    COLONY::full_draw = 1;
                    done = 1;
                }
            }

            COLGCBT::g_ctr++;
            timer::Release_Time(1);

            if (done != 0) {
                MAINPUPS::Do_Popup_Cleanup();
                FLCQUEUE::Allocate_Flic_Queue_And_Pointers();
                sound::Stop_All_Sounds();
                if (result == 3) {
                    ERIC::Fast_Fade_Out(owner);
                }
                return result;
            }
        }
    }

    void Update_Colony_Combat_Fields(const game::s_game_state& world, int16_t popup_mode, int16_t* combat_state_ptr) {
        Eric_Push_Fields();
        Add_Colony_Combat_Fields(world, popup_mode, combat_state_ptr);
    }

    void Update_CCP_Display_Data_Bombing(const game::s_game_state& world,
        s_colony_combat_popup_data* ccp_data,
        s_combat_bomb_result* bomb,
        s_invasion_side_info* attacker,
        s_invasion_side_info* defender,
        int32_t random_seed,
        game::id_colony colony_idx,
        int16_t bombing_result,
        int8_t has_stellar_converter) {
        ccp_data->bomb = bomb;

        Update_CCP_Display_Data_Invasion(
            world,
            g_data_ptr,
            attacker,
            defender,
            random_seed,
            colony_idx,
            bombing_result,
            has_stellar_converter);

        ccp_data->defender_unit_counts[1] -= g_data_ptr->bomb->infantry_killed;
        ccp_data->defender_unit_counts[0] -= g_data_ptr->bomb->tanks_killed;
    }

    int16_t Colony_Bombing_Popup(game::s_game& owner,
        s_combat_bomb_result* bomb,
        s_invasion_side_info* attacker,
        s_invasion_side_info* defender,
        int32_t random_seed,
        game::id_colony colony_idx,
        int16_t bombing_result,
        int8_t has_stellar_converter) {
        s_colony_combat_popup_data popup_data;

        g_data_ptr = &popup_data;

        Update_CCP_Display_Data_Bombing(
            owner.world,
            &popup_data,
            bomb,
            attacker,
            defender,
            random_seed,
            colony_idx,
            bombing_result,
            has_stellar_converter);

        explode_flag = 0;

        return Colony_Combat_Popup(owner, &popup_data, 1);
    }

    int8_t Player_Has_Colony_Or_Outpost_At_Star(const game::s_game_state& world, game::id_player player, game::id_star star) {
        if (player.id >= MAX_PLAYERS) return 0;
        const auto system = world.stars.find(star);
        if (system == world.stars.end()) return 0;
        for (const auto planet_id : system->second.orbit_planet_ids) {
            const auto planet = world.planets.find(planet_id);
            if (planet == world.planets.end()) continue;
            const auto colony = world.colonies.find(planet->second.colony_id);
            if (colony != world.colonies.end() && colony->second.owner == player) return 1;
        }

        return 0;
    }

    void Apply_Next_Bomb_Hit(game::s_game& owner, s_combat_bomb_result* bomb, int16_t* state, int16_t* bomb_hits, int16_t* bio_hits) {
        auto& world = owner.world;
        s_colony* colony = &world.colonies.at(bomb->colony_id.get());

        if (*state == 1 || *state == 3 || COLGCBT::g_ctr % 5 != 0) {
            return;
        }

        do {
            if (*bio_hits + *bomb_hits <= 0) {
                if (*state == 2) {
                    *bio_hits = 0;
                    g_data_ptr->bombardment_result = 0;
                }
                *state = 3;
            } else {
                if (*bio_hits == 0) {
                    int32_t hits_processed = BOMB::Resolve_Bomb_Hit(owner, colony, bomb, *bomb_hits);
                    if (hits_processed == 0) {
                        *bomb_hits = 0;
                    } else {
                        int loops = hits_processed;
                        if (*bomb_hits == hits_processed) {
                            *bomb_hits -= hits_processed;
                            g_data_ptr->bombardment_result -= hits_processed;
                            loops = 1;
                        } else {
                            *bomb_hits -= hits_processed;
                            g_data_ptr->bombardment_result -= hits_processed;
                        }

                        if (loops > 5) {
                            loops = 5;
                        }

                        for (int i = loops; i > 0; --i) {
                            int combat_planet_w = animate::Get_Width(MOX::combat_planet_seg);
                            int anim25_w = animate::Get_Width(anims[25]);

                            int diff = (combat_planet_w / 2) - anim25_w;
                            int abs_diff = diff < 0 ? -diff : diff;

                            int anim3_h = animate::Get_Height(anims[3]);
                            int base_y = (anim3_h + g_y * 2 - 30) / 2;
                            int rand_y = base_y + game_random::Random(world, abs_diff * 2) - abs_diff;

                            int anim3_w = animate::Get_Width(anims[3]);
                            int base_x = (anim3_w + g_x * 2 - 30) / 2;
                            int rand_x = base_x + game_random::Random(world, abs_diff * 2) - abs_diff;

                            FLCQUEUE::Add_Flic_To_End_Of_Queue(rand_x, rand_y, anims[25], 1, 0);
                            ERICNET::Mox_Play_Sound(24 /* 0x18 */);
                        }
                    }
                } else {
                    BOMB::Resolve_Biological_Hit(world, colony, bomb);
                    (*bio_hits)--;
                    g_data_ptr->bombardment_result--;

                    int anim3_h = animate::Get_Height(anims[3]);
                    int base_y = (anim3_h + g_y * 2 - 30) / 2;
                    int rand_y = base_y + game_random::Random(world, 40) - 20;

                    int anim3_w = animate::Get_Width(anims[3]);
                    int base_x = (anim3_w + g_x * 2 - 30) / 2;
                    int rand_x = base_x + game_random::Random(world, 40) - 20;

                    FLCQUEUE::Add_Flic_To_End_Of_Queue(rand_x, rand_y, anims[26], 1, 0);
                    ERICNET::Mox_Play_Sound(32 /* 0x20 */);
                }

                Update_CCP_Display_Data_Bombing(
                    world,
                    g_data_ptr,
                    g_data_ptr->bomb,
                    g_data_ptr->attacker,
                    g_data_ptr->defender,
                    g_data_ptr->random_seed,
                    g_data_ptr->colony_idx,
                    g_data_ptr->bombardment_result,
                    g_data_ptr->has_stellar_converter);
                COLONY::full_draw = 1;
            }
        } while (*state == 2);
    }

    void __cdecl Setup_To_Apply_Bomb_Hits(s_combat_bomb_result* result, int16_t* p_bomb_hits_remaining, int16_t* p_bio_hits_remaining) {
        *p_bomb_hits_remaining = result->bomb_hits_remaining;
        *p_bio_hits_remaining = result->bio_hits_remaining;

        result->infantry_killed = 0;
        result->tanks_killed = 0;
        result->population_killed = 0;

        memset(result->buildings_destroyed, 0, sizeof(result->buildings_destroyed));

        result->bio_pop_killed = 0;
        result->damage_occurred = 0;
        result->colony_wiped_out = 0;
    }

    void Update_Discovery_Fields(game::s_game& owner) {
        Eric_Push_Fields();
        COLONY::Clear_Sys_Disp_Fields();

        MOX::draw_system_display_without_button = 1;

        SYS::Wrapper_For_Informational_System_Fields(owner,
            game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
            g_x,
            g_y,
            13,
            47,
            nullptr);

        char* hotkey = ESTRINGS::E_Strings(12);
        mp_fields[0] = fields::Add_Hidden_Field(0, 0, 639, 479, hotkey, 0);
    }

    void __cdecl Draw_Discovery_Popup(game::s_game& owner) {
        char msg_buffer[500];
        s_star_data* star_ptr;
        const char* format;
        s_animation_header* anim;

        video::Set_Page_Off();

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MAINPUPS::Mainpups_Tested_Execute_Autofunction(owner);
            video::Copy_Off_To_Back();
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
            COLONY::full_draw = 0;
        }

        star_ptr = &owner.world.stars.at(COLONY::sys_disp_star_handle);
        format = ESTRINGS::E_Strings(456 /* 0x1c8 */);
        snprintf(msg_buffer, sizeof(msg_buffer), format, star_ptr->name);

        anim = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", 73 /* 0x49 */, MOX::global_cache_seg);
        MAINPUPS::Get_Picture_Draw_XY(anim);

        SYS::Draw_System_Display_Popup(owner.world,
            game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
            1,
            msg_buffer,
            MAINPUPS::g_x,
            MAINPUPS::g_y,
            0,
            0,
            13 /* 0xd */,
            47 /* 0x2f */
        );

        if (MAINPUPS::g_special != SYSTEM_SPECIAL_NO_SPECIAL && MAINPUPS::g_special != SYSTEM_SPECIAL_MAROONED_HERO) {
            SYS::Draw_System_Special_Popup(
                static_cast<int16_t>(MAINPUPS::g_x + 6),
                static_cast<int16_t>(MAINPUPS::g_y + 76 /* 0x4c */),
                (int16_t)MAINPUPS::g_special,
                MAINPUPS::g_star_n);
        }
    }

    void Update_Selection_Fields(game::s_game& owner) {
        Eric_Push_Fields();
        COLONY::Clear_Sys_Disp_Fields();
        Add_Selection_Fields(owner);
        ERICHELP::Set_Planet_Selection_Popup_Help_List();
    }

    game::id_planet Evaluate_Selection_Input(game::s_game& owner, int16_t* selected_field, int16_t* field_data, int16_t* refresh_flag) {
        int16_t saved_x = g_x;
        int16_t saved_y = g_y;
        auto selection_result = game::NO_PLANET;

        if (g_special == SYSTEM_SPECIAL_NO_SPECIAL) {
            if (*selected_field == mp_fields[2]) {
                selection_result = game::NO_PLANET;
                *refresh_flag = 1;
            } else {
                selection_result = Check_System_Display_Fields_Selection(owner, selected_field, field_data, refresh_flag);
            }
        } else if (g_special == SYSTEM_SPECIAL_MAROONED_HERO) {
            game::id_leader hero;
            uint8_t can_join;

            g_special = SYSTEM_SPECIAL_NO_SPECIAL;
            can_join = OFFICER::Marooned_Hero_At_Star_Can_Join(owner,
                game::Star_Key_At_Slot(owner.world, g_star_n), &hero, MOX::local_player, MOX::Tech_Grant_Context(), true);
            if (hero != game::NO_LEADER) {
                if (can_join == 0) Marooned_Officer_Fails_Popup(owner, g_star_n, leader_slots::Encode(hero));
                else Marooned_Officer_Joins_Popup(owner, g_star_n, leader_slots::Encode(hero));
            }
            g_x = saved_x;
            COLONY::full_draw = 1;
            g_y = saved_y;
            Eric_Pop_Fields();
            Update_Selection_Fields(owner);
            video::Copy_Back_To_Off();
            Draw_Selection_Popup(owner);
            fields::Assign_Auto_Function(Draw_Selection_Popup, 1);
            ERICHELP::Set_New_System_Discovery_Popup_Help_List();
        } else if (*selected_field != 0) {
            g_special = SYSTEM_SPECIAL_NO_SPECIAL;
            COLONY::full_draw = 1;
        }

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
        }

        return selection_result;
    }

    void Load_New_Officer_Popup(const game::s_game_state& world) {
        allocate::Push_Block(MOX::screen_seg);

        anims[10] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x30, MOX::screen_seg);
        anims[12] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x31, MOX::screen_seg);
        anims[13] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x32, MOX::screen_seg);
        anims[11] = OFFICER::Load_Officer_Picture(world, legacy_world::Encode_Player_Slot(popup_player), g_officer, MOX::screen_seg, 0, 0);

        OFFICER::Load_Officer_Skill_Icons(MOX::screen_seg);
    }

    void Load_New_Officer_Popup_For_Officer_Screen(const game::s_game_state& world) {
        allocate::Push_Block(MOX::screen_seg);
        anims[10] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x39, MOX::screen_seg);
        anims[12] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x3A, MOX::screen_seg);
        anims[13] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x3B, MOX::screen_seg);
        anims[11] = OFFICER::Load_Officer_Picture(world, legacy_world::Encode_Player_Slot(popup_player), g_officer, MOX::screen_seg, 0, 0);
        if (on_officer_screen_flag == 0) {
            OFFICER::Load_Officer_Skill_Icons(MOX::screen_seg);
        }
    }

    void __cdecl Draw_Selection_Popup(game::s_game& owner) {
        char popup_text[500];
        bool draw_selection_popup = false;
        int16_t string_id = 0;

        fonts::Set_Font_Style(4, &main_scr_font_colors);

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            Mainpups_Tested_Execute_Autofunction(owner);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        switch (selection_state_flag) {
            case 0:
                string_id = (g_using_colony_ship != 0) ? 0x1ce : 0x1cd;
                draw_selection_popup = true;
                break;

            case 1:
                string_id = 0x1cb;
                draw_selection_popup = true;
                break;

            case 2:
                string_id = 0x1cf;
                draw_selection_popup = true;
                break;

            case 3:
                string_id = 0x1cc;
                draw_selection_popup = true;
                break;

            default:
                break;
        }

        if (draw_selection_popup) {
            s_star_data* selected_star = &owner.world.stars.at(game::Star_Key_At_Slot(owner.world, g_star_n));
            const char* format = ESTRINGS::E_Strings(string_id);
            snprintf(popup_text, sizeof(popup_text), format, selected_star->name);

            SYS::Draw_System_Display_Popup(owner.world,
                game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
                1,
                popup_text,
                g_x,
                g_y,
                0,
                0,
                0x0d,
                0x2f);
        }

        fonts::Set_Font_Style(1, &main_scr_font_colors);

        if (g_special != SYSTEM_SPECIAL_NO_SPECIAL && g_special != SYSTEM_SPECIAL_MAROONED_HERO) {
            SYS::Draw_System_Special_Popup(
                g_x,
                static_cast<int16_t>(g_y + 0x32),
                g_special,
                g_star_n);
        }
    }

    void Update_Random_New_Officer_Fields(const game::s_game_state& world) {
        char* button_text;
        char* base_text;
        s_animation_header* animation;
        char hotkey = '(';
        int16_t hidden_field_id;

        MAINPUPS::Eric_Push_Fields();
        fields::Clear_Mouse_Buffer();
        fields::Set_Input_Delay(3);

        if (MAINPUPS::field_state == 0) {
            hotkey = '(';
            button_text = ESTRINGS::E_Strings(0x1b4);
            animation = MAINPUPS::anims[12];
            base_text = ESTRINGS::E_Strings(0xc);
            MAINPUPS::mp_fields[8] = fields::Add_Button_Field(MAINPUPS::g_x + 0x2c, MAINPUPS::g_y + 0xe2, base_text, animation, button_text, hotkey);

            hotkey = '(';
            button_text = ESTRINGS::E_Strings(0x13c);
            animation = MAINPUPS::anims[13];
            base_text = ESTRINGS::E_Strings(0xc);
            MAINPUPS::mp_fields[7] = fields::Add_Button_Field(MAINPUPS::g_x + 0xaf, MAINPUPS::g_y + 0xe2, base_text, animation, button_text, hotkey);

            MAINPUPS::mp_fields[0] = -1000;
        } else {
            hotkey = '(';
            if (MAINPUPS::field_state == 3) {
                button_text = ESTRINGS::E_Strings(0x180);
                animation = MAINPUPS::anims[12];
                base_text = ESTRINGS::E_Strings(0xc);
                MAINPUPS::mp_fields[8] = fields::Add_Button_Field(MAINPUPS::g_x + 0x2c, MAINPUPS::g_y + 0xe2, base_text, animation, button_text, hotkey);

                hotkey = '(';
                button_text = ESTRINGS::E_Strings(0x231);
                animation = MAINPUPS::anims[13];
                base_text = ESTRINGS::E_Strings(0xc);
                MAINPUPS::mp_fields[7] = fields::Add_Button_Field(MAINPUPS::g_x + 0xaf, MAINPUPS::g_y + 0xe2, base_text, animation, button_text, hotkey);
            } else {
                button_text = ESTRINGS::E_Strings(0x180);
                animation = MAINPUPS::anims[12];
                base_text = ESTRINGS::E_Strings(0xc);
                MAINPUPS::mp_fields[8] = fields::Add_Button_Field(MAINPUPS::g_x + 0x2c, MAINPUPS::g_y + 0xe2, base_text, animation, button_text, hotkey);
                MAINPUPS::mp_fields[7] = -1000;
            }

            hidden_field_id = 0;
            base_text = ESTRINGS::E_Strings(0xc);
            MAINPUPS::mp_fields[0] = fields::Add_Hidden_Field(0, 0, 0x27f, 0x1df, base_text, (int8_t)hidden_field_id);
        }

        OFFICER::Wrapper_To_Add_Officer_Popup_Help_Fields(world, MAINPUPS::g_x, MAINPUPS::g_y + 0x35, MAINPUPS::g_officer);
    }

    void __cdecl Evaluate_Slider_Input(int16_t* input, int16_t* scanned_field, int16_t* done) {
        (void)scanned_field;

        const int16_t value = *input;

        if (value == mp_fields[3]) {
            *done = 1;
        }

        if (value == mp_fields[2]) {
            *done = 1;
            g_var = -1;
        }

        if (value == mp_fields[9]) {
            ++g_var;
        }

        if (value == mp_fields[10]) {
            --g_var;
        }
    }

    void Mainpups_Tested_Execute_Autofunction(game::s_game& owner) {
        if (MAINPUPS::autofunction_ctr == 1) {
            MOX::FULL_DRAW_SCREEN_FLAG = 1;
            COLONY::full_draw = 1;
            MOX::dont_draw_main_screen_to_back = 1;
            MOX2::Execute_Auto_Function(owner, MAINPUPS::eric_saved_autofunction);
        } else if (MAINPUPS::autofunction_ctr == 2) {
            MOX::FULL_DRAW_SCREEN_FLAG = 1;
            COLONY::full_draw = 1;
            MAINPUPS::autofunction_ctr = 0;
            MOX::dont_draw_main_screen_to_back = 1;
            MOX2::Execute_Auto_Function(owner, MAINPUPS::eric_saved_autofunction);

            MOX::FULL_DRAW_SCREEN_FLAG = 1;
            COLONY::full_draw = 1;
            MOX::dont_draw_main_screen_to_back = 1;
            MOX2::Execute_Auto_Function(owner, MAINPUPS::eric_saved_autofunction2);
            MAINPUPS::autofunction_ctr = 2;
        }

        MOX::FULL_DRAW_SCREEN_FLAG = 0;
        MOX::dont_draw_main_screen_to_back = 0;
    }

    void __cdecl Draw_Random_New_Officer_Popup(game::s_game& owner) {
        char message_buffer[500];
        char tech_buffer[500];
        char* leader_name;
        const char* format_string;
        int32_t officer_cost;
        int16_t maintenance_cost;

        if (COLONY::full_draw == 0 && MOX::FULL_DRAW_SCREEN_FLAG == 0) {
            return;
        }

        MOX::draw_main_screen_to_back = 1;
        Mainpups_Tested_Execute_Autofunction(owner);

        animate::Draw(MAINPUPS::g_x, MAINPUPS::g_y, anims[10]);
        OFFICER::Wrapper_For_Colony_Officer_Popup_Data(owner.world, MAINPUPS::g_x,
            MAINPUPS::g_y + 0x35,
            MAINPUPS::g_officer);
        animate::Draw(MAINPUPS::g_x + 0x0d, MAINPUPS::g_y + 0x37, anims[11]);

        const int16_t field_state = MAINPUPS::field_state;

        if (MAINPUPS::on_officer_screen_flag != 0 ||
            field_state == 0 ||
            field_state == 2) {
            MAINPUPS::Leader_Technology_String(owner.world, popup_player,
                MAINPUPS::g_officer,
                tech_buffer,
                sizeof(tech_buffer));
            maintenance_cost = OFFICER::Officer_Maintenance(owner.world, popup_player,
                leader_slots::Decode(MAINPUPS::g_officer));
            officer_cost = OFFICER::Officer_Cost(owner.world, popup_player,
                leader_slots::Decode(MAINPUPS::g_officer));
            leader_name = OFFICER::Leader_Name(owner.world, MAINPUPS::g_officer, 0);

            if (MAINPUPS::on_officer_screen_flag != 0) {
                format_string = HAROLD::H_Message(HESTR_125_S_WILL_COST_D_BCS_INIT);
            } else if (field_state == 2) {
                format_string = ESTRINGS::E_Strings(5);
            } else {
                format_string = ESTRINGS::E_Strings(2);
            }

            snprintf(message_buffer,
                sizeof(message_buffer),
                format_string,
                leader_name,
                officer_cost,
                maintenance_cost,
                tech_buffer);

            if (tech_buffer[0] != '\0' &&
                strstr(message_buffer, tech_buffer) == nullptr) {
                strlcat(message_buffer, "\n", sizeof(message_buffer));
                strlcat(message_buffer, tech_buffer, sizeof(message_buffer));
            }
        } else if (field_state == 1) {
            officer_cost = OFFICER::Officer_Cost(owner.world, popup_player,
                leader_slots::Decode(MAINPUPS::g_officer));
            leader_name = OFFICER::Leader_Name(owner.world, MAINPUPS::g_officer, 0);
            format_string = ESTRINGS::E_Strings(6);
            snprintf(message_buffer, sizeof(message_buffer), format_string, leader_name, officer_cost);
        } else if (field_state == 3) {
            officer_cost = OFFICER::Officer_Cost(owner.world, popup_player,
                leader_slots::Decode(MAINPUPS::g_officer));
            leader_name = OFFICER::Leader_Name(owner.world, MAINPUPS::g_officer, 0);
            format_string = ESTRINGS::E_Strings(4);
            snprintf(message_buffer, sizeof(message_buffer), format_string, leader_name, officer_cost);
        }

        BILL::Squeeze_Paragraph_Centered(MAINPUPS::g_x + 0x0e,
            MAINPUPS::g_y + 0x95,
            0x119,
            0x3e,
            message_buffer,
            2);

        leader_name = OFFICER::Leader_Name(owner.world, MAINPUPS::g_officer, 1);
        ERIC::Print_Paragraph_Centered(MAINPUPS::g_x + 0x0b,
            MAINPUPS::g_y + 0x0c,
            0x11d,
            0x21,
            leader_name);
        video::Copy_Off_To_Back();
    }

    void Evaluate_Discovery_Input(game::s_game& owner, int16_t* input_1, int16_t* input_2) {
        Do_Evaluate_Discovery_Input(owner, input_1, input_2);
    }

    void Do_Evaluate_Discovery_Input(game::s_game& owner, int16_t* mouse_x, int16_t* mouse_y) {
        game::id_planet clicked_planet;
        int16_t scanned_ship_idx;
        int16_t out_val4;
        int16_t scanned_icon_idx;

        // Scans the display fields at the given mouse coordinates.
        // Arg order derived from disassembly: *param_2 (Y), *param_1 (X)
        MAINSCR::Scan_System_Display_Fields(owner, *mouse_y, *mouse_x, MOX::planet_buttons, &clicked_planet, &scanned_ship_idx, &out_val4, &scanned_icon_idx);

        MOX::system_display_ship_scanned = scanned_ship_idx;

        if (scanned_icon_idx > -1) {
            MOX::system_icon_scanned = scanned_icon_idx;
        }
    }

    void Marooned_Officer_Fails_Popup(game::s_game& owner, int16_t star_idx, int16_t officer_idx) {
        officer_gains_level_state = 2;
        Officer_Gains_Level_Popup(owner, star_idx, officer_idx);
        officer_gains_level_state = 0;
    }

    void Marooned_Officer_Joins_Popup(game::s_game& owner, int16_t star_idx, int16_t officer_idx) {
        officer_gains_level_state = 1;
        Officer_Gains_Level_Popup(owner, star_idx, officer_idx);
        officer_gains_level_state = 0;
    }

    void __cdecl Load_Dragon_New_Star_Popup() {
        allocate::Push_Block(MOX::screen_seg);

        anims[4] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x46, MOX::screen_seg);
        anims[35] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x47, MOX::screen_seg);
        anims[37] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x48, MOX::screen_seg);

        COLONY::Load_Galaxy_Map_Anims();
    }

    void Update_Dragon_New_Star_Fields(const game::s_game_state& world) {
        Eric_Push_Fields();
        COLONY::Clear_Galaxy_Map_Fields();

        mp_fields[2] = fields::Add_Button_Field(
            186,
            313,
            ESTRINGS::E_Strings(12),
            anims[4],
            ESTRINGS::E_Strings(135),
            40);

        if (field_mode == 0) {
            mp_fields[25] = fields::Add_Button_Field(
                381,
                313,
                ESTRINGS::E_Strings(12),
                anims[35],
                ESTRINGS::E_Strings(561),
                40);
        } else {
            mp_fields[25] = -1000;
        }

        MOVEBOX::Add_Galaxy_Map_Fields_2(world,
            302,
            156,
            148,
            94,
            0,
            0,
            0,
            0,
            0,
            &COLONY::galaxy_map_name_field,
            MOX::galaxy_map_star_field,
            &MOX::galaxy_map_grid_field);
    }

    void __cdecl Load_Colony_Defense_Selection_Popup() {
        allocate::Push_Block(MOX::screen_seg);

        anims[8] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 2, MOX::screen_seg);
        anims[9] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x2f /* 47 */, MOX::screen_seg);
    }

    void Update_Colony_Defense_Fields(game::s_game& owner) {
        Eric_Push_Fields();
        COLONY::Clear_Sys_Disp_Fields();

        SYS::Wrapper_For_Informational_System_Fields(owner,
            game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
            g_x,
            g_y,
            0xd,
            0x2f,
            &mp_fields[6]);
    }

    void __cdecl Draw_Defense_Selection_Popup(game::s_game& owner) {
        char buffer[500];

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MAINPUPS::Mainpups_Tested_Execute_Autofunction(owner);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        s_star_data* star = &owner.world.stars.at(COLONY::sys_disp_star_handle);
        char* race_name = owner.world.players.at(popup_player.id).race_name;
        char* format = ESTRINGS::E_Strings(0x45);

        snprintf(buffer, sizeof(buffer), format, race_name, star->name);

        SYS::Draw_System_Display_Popup(owner.world,
            game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
            1,
            buffer,
            MAINPUPS::g_x,
            MAINPUPS::g_y,
            0,
            0,
            13,
            47);
    }

    defense_selection Evaluate_Defense_Selection_Input(game::s_game& owner, int16_t* field_idx, int16_t* mouse_status, int16_t* selection_made) {
        if (*field_idx == mp_fields[6]) {
            *selection_made = 1;
            return {};
        }

        return Check_System_Display_Fields_Defense_Selection(owner, field_idx, mouse_status, selection_made);
    }

    void __cdecl Draw_Officer_Gains_Level_Popup(game::s_game& owner) {
        char message_buffer[500];

        if (COLONY::full_draw == 0 && MOX::FULL_DRAW_SCREEN_FLAG == 0) {
            return;
        }

        COLONY::full_draw = 1;
        MOX::dont_draw_main_screen_to_back = 1;
        MOX::FULL_DRAW_SCREEN_FLAG = 1;

        Mainpups_Tested_Execute_Autofunction(owner);
        Get_Picture_Draw_XY(anims[10]);

        animate::Draw(g_x, g_y, anims[10]);
        OFFICER::Wrapper_For_Colony_Officer_Popup_Data(owner.world, g_x, g_y + 53, g_officer);
        animate::Draw(g_x + 13, g_y + 55, anims[11]);

        if (officer_gains_level_state == 0) {
            char* name = OFFICER::Leader_Name(owner.world, g_officer, 0);
            char* format = ESTRINGS::E_Strings(1);
            snprintf(message_buffer, sizeof(message_buffer), format, name);
        } else if (officer_gains_level_state == 1) {
            char* name = OFFICER::Leader_Name(owner.world, g_officer, 0);
            char* format = ESTRINGS::E_Strings(584);
            snprintf(message_buffer, sizeof(message_buffer), format, name);
        } else if (officer_gains_level_state == 2) {
            char* name = OFFICER::Leader_Name(owner.world, g_officer, 0);
            char* format = ESTRINGS::E_Strings(585);
            snprintf(message_buffer, sizeof(message_buffer), format, name);
        }
        // Preserve the original binary behavior for unexpected state values by
        // intentionally leaving message_buffer untouched.

        ERIC::Print_Paragraph_Centered(g_x + 14, g_y + 149, 281, 62, message_buffer);

        char* leader_full_name = OFFICER::Leader_Name(owner.world, g_officer, 1);
        ERIC::Print_Paragraph_Centered(g_x + 11, g_y + 12, 285, 33, leader_full_name);

        video::Copy_Off_To_Back();
        COLONY::full_draw = 0;
    }

    int16_t Get_Colony_Best_Shield_Bldg(const s_colony& colony) {
        int16_t best_shield_id = -1;

        if (colony.buildings[BUILDING_RADIATION_SHIELD] != 0) {
            best_shield_id = BUILDING_RADIATION_SHIELD;
        }

        if (colony.buildings[BUILDING_FLUX_SHIELD] != 0) {
            best_shield_id = BUILDING_FLUX_SHIELD;
        }

        if (colony.buildings[BUILDING_BARRIER_SHIELD] != 0) {
            best_shield_id = BUILDING_BARRIER_SHIELD;
        }

        return best_shield_id;
    }

    game::id_planet Check_System_Display_Fields_Selection(game::s_game& owner, int16_t* mouse_x, int16_t* mouse_y, int16_t* selection_confirmed) {
        const auto& world = owner.world;
        game::id_planet planet_idx;
        int16_t icon_scanned;
        int16_t ship_scanned;
        int16_t dummy_8;

        auto redraw_selection_popup = [](game::s_game& owner) {
            Eric_Pop_Fields();
            Update_Selection_Fields(owner);
            video::Copy_Back_To_Off();
            Draw_Selection_Popup(owner);
            fields::Assign_Auto_Function(Draw_Selection_Popup, 1);
        };

        auto fail_selection = [&]() -> game::id_planet {
            redraw_selection_popup(owner);
            return game::NO_PLANET;
        };

        auto fail_with_help = [&](int16_t help_string_id, bool mark_full_draw, bool redraw_twice) -> game::id_planet {
            GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(help_string_id));
            if (mark_full_draw) {
                COLONY::full_draw = 1;
            }
            if (redraw_twice) {
                redraw_selection_popup(owner);
            }
            return fail_selection();
        };

        int16_t scan_res = MAINSCR::Scan_System_Display_Fields(owner,
            *mouse_y, *mouse_x, MOX::planet_buttons, &planet_idx, &ship_scanned, &dummy_8, &icon_scanned);

        MOX::system_display_ship_scanned = ship_scanned;
        if (icon_scanned > -1) {
            MOX::system_icon_scanned = icon_scanned;
        }

        if (scan_res == 0 && planet_idx != game::NO_PLANET) {
            const auto& planet = world.planets.at(planet_idx);

            if (selection_state_flag == 0) {
                if (planet.planet_type != PLANET_TYPE_PLANET) {
                    return fail_with_help(0x236, true, true);
                }

                const auto col_idx = planet.colony_id;
                if (col_idx != game::NO_COLONY && world.colonies.at(col_idx).outpost_flag == 0) {
                    return fail_with_help(0x236, true, true);
                }
            }

            if (selection_state_flag == 1) {
                if (planet.colony_id != game::NO_COLONY) {
                    return fail_with_help(0x236, true, true);
                }
            }

            if (selection_state_flag == 2) {
                const auto col_idx = planet.colony_id;
                if (col_idx == game::NO_COLONY) {
                    return fail_with_help(0x23b, true, true);
                }

                if (world.colonies.at(col_idx).outpost_flag != 0) {
                    return fail_with_help(0x23b, true, true);
                }

                if (legacy_world::Encode_Player_Slot(world.colonies.at(col_idx).owner) != legacy_world::Encode_Player_Slot(MOX::local_player)) {
                    return fail_with_help(0x23b, true, true);
                }
            }

            if (selection_state_flag == 3) {
                if (planet.planet_type == PLANET_TYPE_PLANET) {
                    return fail_with_help(0x235, false, false);
                }

                *selection_confirmed = 1;
                return planet_idx;
            }

            if (selection_state_flag != 0) {
                *selection_confirmed = 1;
                return planet_idx;
            }

            if (New_Colony_Confirmation_Box(owner, planet_idx) != 0) {
                *selection_confirmed = 1;
                return planet_idx;
            }

            return fail_selection();
        }

        return game::NO_PLANET;
    }

    void __cdecl Draw_Slider_Popup(game::s_game& owner) {
        uint8_t font_style[8];
        int16_t slider_offset;
        int16_t draw_x;

        memset(font_style, 0, sizeof(font_style));
        font_style[0] = 0x6e; /* 'n' */
        font_style[1] = 0x71; /* 'q' */
        font_style[2] = 0x73; /* 's' */

        fonts::Set_Remap_Font_Style(2, (s_colors*)font_style);

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MAINPUPS::Mainpups_Tested_Execute_Autofunction(owner);

            s_animation_header* anim = anims[14];
            animate::Remap_Draw(MAINPUPS::g_x, MAINPUPS::g_y, anim);

            BILL::Squeeze_Formatted_Paragraph_Centered(MAINPUPS::g_x + 19, MAINPUPS::g_y + 19, 252 /* 0xFC */, 92 /* 0x5C */, MAINPUPS::g_msg, 2);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        fonts::Print_Integer_Centered(MAINPUPS::g_x + 32, MAINPUPS::g_y + 132, (int)MAINPUPS::g_min);
        fonts::Print_Integer_Centered(MAINPUPS::g_x + 145, MAINPUPS::g_y + 130, (int)MAINPUPS::g_var);
        fonts::Print_Integer_Centered(MAINPUPS::g_x + 257, MAINPUPS::g_y + 132, (int)MAINPUPS::g_max);

        // Calculate handle horizontal position: 207 is track width
        slider_offset = (int16_t)((207 * (MAINPUPS::g_var - MAINPUPS::g_min)) / (MAINPUPS::g_max - MAINPUPS::g_min) + 37);

        draw_x = MAINPUPS::g_x + slider_offset;
        line::Line(draw_x, MAINPUPS::g_y + 153, draw_x, MAINPUPS::g_y + 164, 32 /* ' ' */);

        draw_x++;
        line::Line(draw_x, MAINPUPS::g_y + 153, draw_x, MAINPUPS::g_y + 164, 36 /* '$' */);

        draw_x++;
        line::Line(draw_x, MAINPUPS::g_y + 153, draw_x, MAINPUPS::g_y + 164, 40 /* '(' */);

        draw_x++;
        line::Line(draw_x, MAINPUPS::g_y + 153, draw_x, MAINPUPS::g_y + 164, 36 /* '$' */);

        draw_x++;
        line::Line(draw_x, MAINPUPS::g_y + 153, draw_x, MAINPUPS::g_y + 164, 32 /* ' ' */);
    }

    void Leader_Technology_String(const game::s_game_state& world, game::id_player player, int16_t leader_idx, char* output_buf, uint32_t output_buf_size) {
        if (output_buf == nullptr || output_buf_size == 0) {
            return;
        }

        char chunk[256];
        output_buf[0] = '\0';

        for (int16_t i = 0; i < 3; ++i) {
            uint8_t tech_id = world.leaders.at(leader_idx).tech_application[i];
            if (tech_id != 0) {
                const char* prefix;
                if (i == 0) {
                    prefix = ESTRINGS::E_Strings(208 /* 0xD0 */);
                } else {
                    prefix = ", ";
                }

                strlcat(output_buf, prefix, output_buf_size);

                char* tech_name = TECHDATA::technology_applications[tech_id].name;
                const char* format = ESTRINGS::E_Strings(7);
                snprintf(chunk, sizeof(chunk), format, tech_name);
                strlcat(output_buf, chunk, output_buf_size);
            }
        }

        if (leader_idx ==
            OFFICER::progression.special_leaders.advanced_government_leader_id) {
            int8_t trait0 = world.players.at(player.id).traits[TRAIT_CURRENT_GOVERNMENT];
            // Check if the trait index is even
            if ((trait0 % 2) == 0) {
                const char* gov_label = MOX::government_labels[trait0 + 1];
                const char* format = ESTRINGS::E_Strings(207 /* 0xCF */);
                snprintf(chunk, sizeof(chunk), format, gov_label);
                strlcat(output_buf, chunk, output_buf_size);
            }
        }

        if (output_buf[0] == '\0') {
            const char* format = ESTRINGS::E_Strings(12 /* 0xC */);
            strlcpy(output_buf, format, output_buf_size);
        }
    }

    void Add_Selection_Fields(game::s_game& owner) {
        MOX::draw_system_display_without_button = 1;

        SYS::Wrapper_For_Informational_System_Fields(owner,
            game::Star_Slot(owner.world, COLONY::sys_disp_star_handle),
            g_x,
            g_y,
            13,
            47,
            &mp_fields[2]);

        char* hotkey = ESTRINGS::E_Strings(12);
        mp_fields[0] = fields::Add_Hidden_Field(0, 0, 639, 479, hotkey, 0);
    }

    void Load_Combat_Colony_Picture_To_Screen_Seg(const game::s_game_state& world, game::id_colony colony_idx) {
        const auto planet_idx = world.colonies.at(colony_idx).planet_id;
        int16_t climate = world.planets.at(planet_idx).climate;
        int16_t size = world.planets.at(planet_idx).size;

        int16_t pic_idx1 = size + (climate * 6);
        char* filename = ESTRINGS::E_Strings(0xDF);
        MOX::combat_planet_seg = (s_animation_header*)farload::Far_Reload_Next(filename, pic_idx1, MOX::screen_seg);

        int16_t pic_idx2 = (climate * 6) + 5;
        filename = ESTRINGS::E_Strings(0xDF);
        MOX::combat_planet_seg2 = (s_animation_header*)farload::Far_Reload_Next(filename, pic_idx2, MOX::screen_seg);

        animate::Draw_Palette(MOX::combat_planet_seg2);
        palette::Refresh_Palette();
        palette::Set_Palette_Changes(0, 255 /* 0xFF */);
        remap::Update_Glass_Remap_Colors();
    }

    int16_t Evaluate_Colony_Combat_Input(game::s_game& owner, int16_t* field_id_ptr, int16_t* unused_input, int16_t* close_popup_flag, int16_t* selection_idx_ptr) {
        (void)unused_input;
        int16_t field_id = *field_id_ptr;

        if (field_id == mp_fields[6]) {
            *close_popup_flag = 1;
            return -1;
        }

        if (field_id == -mp_fields[6]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x182), ESTRINGS::E_Strings(0x260));
        } else if (field_id == mp_fields[12]) {
            *close_popup_flag = 1;
            return 3;
        } else if (field_id == -mp_fields[12]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x150), ESTRINGS::E_Strings(0x261));
        } else if (field_id == mp_fields[13]) {
            *close_popup_flag = 1;
            MAINPUPS::no_flicker_between_mainpups_flag = 1;
            return 2;
        } else if (field_id == -mp_fields[13]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0xcd), ESTRINGS::E_Strings(0x262));
        } else if (field_id == mp_fields[14]) {
            *close_popup_flag = 1;
            return 1;
        } else if (field_id == -mp_fields[14]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x108), ESTRINGS::E_Strings(0x263));
        } else if (field_id == mp_fields[15]) {
            if (ERIC::Player_Can_Mind_Control_Colony_With_Help(owner, factions::Player(MAINPUPS::g_data_ptr->attacking_faction), MAINPUPS::g_data_ptr->colony_idx)) {
                *close_popup_flag = 1;
                return 4;
            }
        } else if (field_id == -mp_fields[15]) {
            if (ERIC::Player_Can_Mind_Control_Colony(owner.world, factions::Player(MAINPUPS::g_data_ptr->attacking_faction), MAINPUPS::g_data_ptr->colony_idx)) {
                TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x175), ESTRINGS::E_Strings(0x264));
            } else {
                ERIC::Player_Can_Mind_Control_Colony_With_Help(owner, factions::Player(MAINPUPS::g_data_ptr->attacking_faction), MAINPUPS::g_data_ptr->colony_idx);
            }
        } else if (field_id == mp_fields[16]) {
            *selection_idx_ptr = 2;
        } else if (field_id == -mp_fields[16]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x114), ESTRINGS::E_Strings(0x265));
        } else if (field_id == mp_fields[17]) {
            *selection_idx_ptr = 1;
        } else if (field_id == -mp_fields[17]) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0xd9), ESTRINGS::E_Strings(0x266));
        } else if (field_id == mp_fields[18]) {
            *selection_idx_ptr = 0;
            fields::Clear_Mouse_Buffer();
            fields::Set_Input_Delay(1);
            timer::Mark_Time();
        } else if ((int32_t)mp_fields[17] + field_id == 0) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0xc7), ESTRINGS::E_Strings(0x267));
        } else {
            *close_popup_flag = 0;
            return 0;
        }

        COLONY::full_draw = 1;
        *close_popup_flag = 0;
        return 0;
    }

    void __cdecl Draw_Dragon_New_Star_Popup(game::s_game& owner) {
        const auto& world = owner.world;
        char msg_buffer[300];

        if (g_scanned_star != g_old_scanned_star) {
            g_old_scanned_star = g_scanned_star;
            COLONY::full_draw = 1;
        }

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MOX::draw_main_screen_to_back = 1;
            Mainpups_Tested_Execute_Autofunction(owner);
            COLONY::full_draw = 1;

            animate::Draw(0, 0, anims[37]);

            s_animation_header* anim_c = COLONY::C_Anims(owner, 12);
            s_animation_header* anim_b = COLONY::C_Anims(owner, 11);

            MOVEBOX::Draw_Galaxy_Map_Box(world, anim_b, anim_c, 302, 156, 148, 94, 0, 0, 0, 0, 0, 0);

            if (field_mode == 1) {
                snprintf(msg_buffer, sizeof(msg_buffer), ESTRINGS::E_Strings(464), world.players.at(popup_player.id).name);
            } else {
                int16_t str_idx = (field_mode == 2) ? 583 : 555;
                const auto star = world.stars.find(dragon_origin);
                snprintf(msg_buffer, sizeof(msg_buffer), ESTRINGS::E_Strings(str_idx), COMBFIND::dragon_bribe_bc, world.players.at(popup_player.id).name, star != world.stars.end() ? star->second.name : "");
            }

            BILL::Squeeze_Formatted_Paragraph_Centered(188, 271, 262, 35, msg_buffer, 2);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        if (const auto star = world.stars.find(g_scanned_star); star != world.stars.end()) {
            fonts::Print_Centered(376, 254, star->second.name);
        }
    }

    game::id_star Evaluate_Dragon_New_Star_Input(game::s_game& owner, int16_t field_idx, int16_t mouse_field, int16_t* status_ptr, game::id_star origin) {
        const auto& world = owner.world;
        g_scanned_star = game::NO_STAR;

        if (MAINPUPS::mp_fields[2] == field_idx) {
            *status_ptr = 1;
            return game::NO_STAR;
        }

        if (MAINPUPS::mp_fields[25] == field_idx) {
            if (world.players.at(popup_player.id).bc >=
                static_cast<int32_t>(COMBFIND::dragon_bribe_bc)) {
                MAINPUPS::field_mode = 1;
                COLONY::full_draw = 1;
                return game::NO_STAR;
            } else {
                COLONY::full_draw = 1;
                MAINPUPS::field_mode = 2;
                return game::NO_STAR;
            }
        }

        if (MAINPUPS::field_mode == 1) {
            int16_t scanned_star_id;
            int16_t scanned_val;
            int16_t scan_res = MAINSCR::Scan_Galaxy_Map_Fields(world, mouse_field, field_idx, &scanned_star_id, &scanned_val);

            if (scan_res == 4 /* FIELD_SCAN_STAR */) {
                g_scanned_star = game::Star_Key_At_Slot(world, scanned_star_id);
            } else if (scan_res == 0 /* FIELD_SCAN_EMPTY */) {
                const auto selected = game::Star_Key_At_Slot(world, scanned_val);
                if (selected == game::NO_STAR) return game::NO_STAR;
                if (selected != origin) {
                    *status_ptr = 1;
                    return selected;
                }

                // Show help string 576 (0x240)
                GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(576 /* 0x240 */));
                COLONY::full_draw = 1;
            }
        }

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
        }

        return game::NO_STAR;
    }

    void Load_Officer_Gains_Level_Popup(const game::s_game_state& world) {
        allocate::Push_Block(MOX::screen_seg);

        anims[10] = (s_animation_header*)farload::Far_Reload_Next(COLONY::MAINPUPS_LBX, 0x33, MOX::screen_seg);

        anims[11] = OFFICER::Load_Officer_Picture(world,
            legacy_world::Encode_Player_Slot(MOX::local_player),
            MAINPUPS::g_officer,
            MOX::screen_seg,
            0,
            0);

        OFFICER::Load_Officer_Skill_Icons(MOX::screen_seg);
    }

    int8_t New_Colony_Confirmation_Box(game::s_game& owner, game::id_planet planet_idx) {
        auto& world = owner.world;
        s_potential_colony_info potential_info;
        char msg_buffer[2000];
        char chunk[256];
        int16_t food_val;
        int16_t food_rem;

        ERICHELP::Set_New_Colony_Confirmation_Box_Help_List();

        COLCALC::Compute_Potential_Colony_Info(
            &world.players.at(MOX::local_player.id),
            &world.planets.at(planet_idx),
            &potential_info);

        char* planet_name = HACCESS::Get_Planet_Name(world, planet_idx);
        char* format_title = ESTRINGS::E_Strings(0xD1); /* 209 */
        snprintf(msg_buffer, sizeof(msg_buffer), format_title, planet_name);

        food_val = potential_info.food;
        food_rem = food_val % 2;

        if (food_rem != 0) {
            char* format_food_odd = ESTRINGS::E_Strings(0x64); /* 100 */
            snprintf(chunk, sizeof(chunk), format_food_odd, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)(food_val / 2), (int)food_rem);
        } else {
            char* format_food_even = ESTRINGS::E_Strings(0x65); /* 101 */
            snprintf(chunk, sizeof(chunk), format_food_even, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)(food_val / 2));
        }
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        char* format_ind = ESTRINGS::E_Strings(0x6B); /* 107 */
        snprintf(chunk, sizeof(chunk), format_ind, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)potential_info.industry);
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        char* format_res = ESTRINGS::E_Strings(0x73); /* 115 */
        snprintf(chunk, sizeof(chunk), format_res, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)potential_info.research);
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        char* format_maint = ESTRINGS::E_Strings(0x6C); /* 108 */
        snprintf(chunk, sizeof(chunk), format_maint, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)potential_info.maintenance);
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        char* format_bonus = ESTRINGS::E_Strings(0x78); /* 120 */
        snprintf(chunk, sizeof(chunk), format_bonus, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)potential_info.worker_bonus);
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        int16_t max_pop = COLCALC::Planet_Max_Population_For_Player(world, &world.planets.at(planet_idx), MOX::local_player);
        char* format_pop = ESTRINGS::E_Strings(0x6E); /* 110 */
        snprintf(chunk, sizeof(chunk), format_pop, ESTRINGS::s_0_0055110c, ESTRINGS::s_1_00551110, (int)max_pop);
        strlcat(msg_buffer, chunk, sizeof(msg_buffer));

        int8_t result = (int8_t)GENDRAW::Do_Confirmation_Box(owner, msg_buffer);
        fields::Deactivate_Help_List();

        return result;
    }

    void __cdecl Draw_Colony_Combat_Popup(game::s_game& owner) {
        const auto& world = owner.world;
        s_colors colors_cfg = {0};
        colors_cfg.colors[1] = 0x11;
        colors_cfg.colors[2] = 0x13;

        char text_buffer[500];

        if (COLONY::full_draw != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            Mainpups_Tested_Execute_Autofunction(owner);

            int16_t anim_w = animate::Get_Width(anims[3]);
            int16_t anim_h = animate::Get_Height(anims[3]);

            graphics::Fill(g_x + 5, g_y + 5, anim_w - 10, anim_h - 10, 0);
            animate::Draw(g_x, g_y, anims[3]);

            int16_t x_center = (g_x * 2 + anim_w) / 2;
            int16_t y_center = (g_y * 2 + anim_h) / 2;
            ERIC::Draw_Centered(x_center, y_center, MOX::combat_planet_seg);

            s_animation_header* c_anims = COLONY::C_Anims(owner, 13);
            remap::Calculate_Picture_Remap_Colors(c_anims);
            fonts::Set_Font_Style(3, &colors_cfg);

            if (g_state == 0 || g_state == 1) {
                char* planet_name = HACCESS::Get_Planet_Name(world, world.colonies.at(g_data_ptr->colony_idx).planet_id);
                snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(458), planet_name);
            } else if (g_state == 2) {
                char* planet_name = HACCESS::Get_Planet_Name(world, world.colonies.at(g_data_ptr->colony_idx).planet_id);
                snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(337), planet_name);
            }

            fonts::Print_Centered(x_center, g_y + 20, text_buffer);

            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        fonts::Set_Font_Style(1, &colors_cfg);

        int16_t list_idx = 0;

        if (g_data_ptr->n_bldgs > 0) {
            animate::Remap_Draw(g_x + 20, g_y + 50, anims[23]);
            snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(19), g_data_ptr->n_bldgs);
            fonts::Print(g_x + 55, g_y + 50, text_buffer);
            list_idx = 1;
        }

        if (g_data_ptr->best_shield_bldg != -1) {
            int16_t y_offs = list_idx * 30;
            animate::Remap_Draw(g_x + 20, g_y + y_offs + 50, anims[24]);

            char* bldg_name = COLONY::CR_Building_Name(g_data_ptr->best_shield_bldg);
            snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(70), bldg_name);
            fonts::Print(g_x + 55, g_y + y_offs + 50, text_buffer);
            list_idx++;
        }

        if (g_data_ptr->n_pops > 0) {
            int16_t y_offs = list_idx * 30;

            auto pop_val = world.colonies.at(g_data_ptr->colony_idx).pop[0];
            int16_t anim_idx = pop_val.profession;
            uint8_t race = world.players.at(factions::Player(g_data_ptr->defending_faction).id).race;

            s_animation_header* pop_anim = COLONY::People_Anim(anim_idx, 2, race);
            animate::Remap_Draw(g_x + 20, g_y + y_offs + 50, pop_anim);

            snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(20), g_data_ptr->n_pops);
            fonts::Print(g_x + 55, g_y + y_offs + 50, text_buffer);
            list_idx++;
        }

        int16_t y_offs = list_idx * 30;
        for (int16_t unit_idx = 1; unit_idx >= 0; unit_idx--) {
            if (g_data_ptr->defender_unit_counts[unit_idx] > 0) {
                const auto defender = factions::Player(g_data_ptr->defending_faction);
                uint8_t race = world.players.at(defender.id).race;
                s_animation_header* unit_anim = COLONY::Player_Troop_Anim(world, factions::From_Player(defender), unit_idx, race);

                animate::Remap_Draw(g_x + 20, g_y + y_offs + 50, unit_anim);

                char* troop_name = COLONY::Player_Troop_Name(owner.world, factions::From_Player(defender), unit_idx);

                if (MOX::settings.language == 4) {
                    snprintf(text_buffer, sizeof(text_buffer), "%s: %d", troop_name, g_data_ptr->defender_unit_counts[unit_idx]);
                } else {
                    snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(14), g_data_ptr->defender_unit_counts[unit_idx], troop_name);
                }

                fonts::Print(g_x + 55, g_y + y_offs + 50, text_buffer);
                y_offs += 30;
            }
        }

        int16_t right_list_idx = 0;
        if (g_data_ptr->attacker_unit_counts[1] > 0) {
            const auto attacker = factions::Player(g_data_ptr->attacking_faction);
            uint8_t attacker_race = world.players.at(attacker.id).race;
            s_animation_header* att_anim = COLONY::Player_Troop_Anim(world, factions::From_Player(attacker), 1, attacker_race);

            int16_t anim_w = animate::Get_Width(anims[3]);
            animate::Remap_Draw(g_x + anim_w - 40, g_y + 50, att_anim);

            char* att_troop_name = COLONY::Player_Troop_Name(owner.world, factions::From_Player(attacker), 1);
            char* fmt = ESTRINGS::E_Strings(14);

            snprintf(text_buffer, sizeof(text_buffer), fmt, g_data_ptr->attacker_unit_counts[1], att_troop_name);
            anim_w = animate::Get_Width(anims[3]);
            fonts::Print_Right(g_x + anim_w - 45, g_y + 50, text_buffer);
            right_list_idx = 1;
        }

        if (g_data_ptr->bombardment_result >= 0) {
            int16_t right_y_offs = right_list_idx * 30;
            int16_t anim_w = animate::Get_Width(anims[3]);

            animate::Remap_Draw(g_x + anim_w - 40, g_y + right_y_offs + 50, anims[22]);

            if (g_state == 0 || g_state == 2) {
                snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(21), g_data_ptr->bombardment_result);
            } else {
                snprintf(text_buffer, sizeof(text_buffer), ESTRINGS::E_Strings(18), g_data_ptr->bombardment_result);
            }

            anim_w = animate::Get_Width(anims[3]);
            fonts::Print_Right(g_x + anim_w - 45, g_y + right_y_offs + 50, text_buffer);
        }

        FLCQUEUE::Draw_Flic_Queue();
    }

    void Add_Colony_Combat_Fields(const game::s_game_state& world, int16_t popup_mode, int16_t* combat_state_ptr) {
        int16_t si = 1;

        mp_fields[6] = fields::Add_Button_Field(
            g_x + 0xDD,
            animate::Get_Height(anims[3]) + g_y - 0x27,
            ESTRINGS::E_Strings(0xC),
            anims[9],
            ESTRINGS::E_Strings(0x87),
            0x28);

        if (popup_mode == 1) {
            if (g_data_ptr->bombardment_result < 0 || *combat_state_ptr == 0 || *combat_state_ptr == 3 || *combat_state_ptr == 2) {
                mp_fields[18] = -1000;
            } else {
                mp_fields[18] = fields::Add_Button_Field(
                    g_x + 0xDD,
                    animate::Get_Height(anims[3]) + g_y - 0x40,
                    ESTRINGS::E_Strings(0xC),
                    anims[16],
                    ESTRINGS::E_Strings(0xC1),
                    0x28);
                si = 2;
            }

            if (g_data_ptr->bombardment_result <= 0 || *combat_state_ptr == 1 || *combat_state_ptr == 3 || *combat_state_ptr == 2) {
                mp_fields[17] = -1000;
            } else {
                mp_fields[17] = fields::Add_Button_Field(
                    g_x + 0xDD,
                    animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                    ESTRINGS::E_Strings(0xC),
                    anims[18],
                    ESTRINGS::E_Strings(0x13C),
                    0x28);
                si++;
            }

            if (g_data_ptr->bombardment_result <= 0 || *combat_state_ptr == 2 || *combat_state_ptr == 3) {
                mp_fields[16] = -1000;
            } else {
                mp_fields[16] = fields::Add_Button_Field(
                    g_x + 0xDD,
                    animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                    ESTRINGS::E_Strings(0xC),
                    anims[19],
                    ESTRINGS::E_Strings(0xA6),
                    0x28);
                si++;
            }
        }

        if (g_data_ptr->bombardment_result < 0 || popup_mode == 1 || popup_mode == 2) {
            if (mp_fields[13] != -1000) {
                fields::Clear_Mouse_Buffer();
                fields::Set_Input_Delay(3);
            }
            mp_fields[13] = -1000;
        } else {
            mp_fields[13] = fields::Add_Button_Field(
                g_x + 0xDD,
                animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                ESTRINGS::E_Strings(0xC),
                anims[16],
                ESTRINGS::E_Strings(0xC1),
                0x28);
            si++;
        }

        if (g_data_ptr->attacker_unit_counts[UNIT_MARINES] <= 0 ||
            (g_data_ptr->n_pops <= 0 && g_data_ptr->n_bldgs <= 0) ||
            popup_mode == 2) {
            mp_fields[12] = -1000;
        } else {
            mp_fields[12] = fields::Add_Button_Field(
                g_x + 0xDD,
                animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                ESTRINGS::E_Strings(0xC),
                anims[15],
                ESTRINGS::E_Strings(0x147),
                0x28);
            si++;
        }

        const auto attacker = factions::Player(g_data_ptr->attacking_faction);
        const auto* roster_attacker = player_roster::Find(world, attacker);
        if (!roster_attacker || roster_attacker->traits[TRAIT_TELEPATHIC] == 0 || popup_mode == 2 || g_data_ptr->n_pops <= 0) {
            mp_fields[15] = -1000;
        } else {
            s_animation_header* anim;
            if (ERIC::Player_Can_Mind_Control_Colony(world, attacker, g_data_ptr->colony_idx)) {
                anim = anims[20];
            } else {
                anim = anims[21];
            }
            mp_fields[15] = fields::Add_Button_Field(
                g_x + 0xDD,
                animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                ESTRINGS::E_Strings(0xC),
                anim,
                ESTRINGS::E_Strings(0x16D),
                0x28);
            si++;
        }

        if (g_data_ptr->has_stellar_converter == 0 || popup_mode == 2 || g_data_ptr->n_pops <= 0) {
            mp_fields[14] = -1000;
        } else {
            mp_fields[14] = fields::Add_Button_Field(
                g_x + 0xDD,
                animate::Get_Height(anims[3]) - (si * 25) + g_y - 0x27,
                ESTRINGS::E_Strings(0xC),
                anims[17],
                ESTRINGS::E_Strings(0xFB),
                0x28);
        }

        mp_fields[0] = fields::Add_Hidden_Field(0, 0, 0x27F, 0x1DF, ESTRINGS::E_Strings(0xC), 0);
    }

    defense_selection Check_System_Display_Fields_Defense_Selection(game::s_game& owner, int16_t* mouse_x, int16_t* mouse_y, int16_t* selection_made) {
        const auto& world = owner.world;
        game::id_planet planet_id;
        int16_t scanned_ship_field;
        int16_t scanned_ship_icon;
        int16_t scanned_system_icon;

        int16_t scan_result = MAINSCR::Scan_System_Display_Fields(owner,
            *mouse_y,
            *mouse_x,
            MOX::planet_buttons,
            &planet_id,
            &scanned_ship_field,
            &scanned_ship_icon,
            &scanned_system_icon);

        MOX::system_display_ship_scanned = scanned_ship_field;

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
            MAINPUPS::Eric_Pop_Fields();
            MAINPUPS::Update_Colony_Defense_Fields(owner);
            video::Copy_Back_To_Off();
            MAINPUPS::Draw_Defense_Selection_Popup(owner);
            fields::Assign_Auto_Function(MAINPUPS::Draw_Defense_Selection_Popup, 1);
        }

        if (scanned_system_icon > -1) {
            MOX::system_icon_scanned = scanned_system_icon;
        }

        if (scan_result == 0) {
            if (const auto planet = world.planets.find(planet_id); planet != world.planets.end()) {
                const auto colony = world.colonies.find(planet->second.colony_id);

                if (colony == world.colonies.end() || colony->second.planet_id != planet_id) {
                    int16_t str_id;
                    if (planet->second.planet_type == PLANET_TYPE_PLANET) {
                        str_id = 0x250;
                    } else {
                        str_id = 0x24F;
                    }

                    GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(str_id));
                    COLONY::full_draw = 1;
                    MAINPUPS::Eric_Pop_Fields();
                    MAINPUPS::Update_Colony_Defense_Fields(owner);
                    video::Copy_Back_To_Off();
                    MAINPUPS::Draw_Defense_Selection_Popup(owner);
                    fields::Assign_Auto_Function(MAINPUPS::Draw_Defense_Selection_Popup, 1);
                } else {
                    if (colony->second.owner != popup_player) {
                        *selection_made = 1;
                        return colony->first;
                    }

                    GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x252));
                    COLONY::full_draw = 1;
                    MAINPUPS::Eric_Pop_Fields();
                    MAINPUPS::Update_Colony_Defense_Fields(owner);
                    video::Copy_Back_To_Off();
                    MAINPUPS::Draw_Defense_Selection_Popup(owner);
                    fields::Assign_Auto_Function(MAINPUPS::Draw_Defense_Selection_Popup, 1);
                }
            }

            if (scanned_ship_icon > -1) {
                int16_t ship_id = HACCESS::System_Ship_Scanned_To_Ship_Id(world, scanned_ship_icon);
                const auto owner_slot = ship_slots::At(world, ship_id).owner;
                const auto ship_owner = factions::Player(owner_slot);

                if (popup_player == ship_owner) {
                    GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x253));
                    COLONY::full_draw = 1;
                    MAINPUPS::Eric_Pop_Fields();
                    MAINPUPS::Update_Colony_Defense_Fields(owner);
                    video::Copy_Back_To_Off();
                    MAINPUPS::Draw_Defense_Selection_Popup(owner);
                    fields::Assign_Auto_Function(MAINPUPS::Draw_Defense_Selection_Popup, 1);
                } else {
                    if (MAINPUPS::Player_Has_Colony_Or_Outpost_At_Star(world, ship_owner, COLONY::sys_disp_star_handle) != 0) {
                        GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x24E));
                        COLONY::full_draw = 1;
                        MAINPUPS::Eric_Pop_Fields();
                        MAINPUPS::Update_Colony_Defense_Fields(owner);
                        video::Copy_Back_To_Off();
                        MAINPUPS::Draw_Defense_Selection_Popup(owner);
                        fields::Assign_Auto_Function(MAINPUPS::Draw_Defense_Selection_Popup, 1);
                        return {};
                    } else {
                        *selection_made = 1;
                        return owner_slot;
                    }
                }
            }
        }

        return {};
    }

    void Set_G_Special_Value(game::s_game_state& world, int16_t star_idx) {
        if ((world.stars.at(game::Star_Key_At_Slot(world, star_idx)).just_visited.test(MOX::local_player)) != 0) {
            g_special = (uint8_t)REPORT::Draw_Special(&world.stars.at(game::Star_Key_At_Slot(world, star_idx)), MOX::local_player);
            world.stars.at(game::Star_Key_At_Slot(world, star_idx)).just_visited.reset(MOX::local_player);

            if (world.stars.at(game::Star_Key_At_Slot(world, star_idx)).system_special >= 50) {
                world.stars.at(game::Star_Key_At_Slot(world, star_idx)).system_special = SYSTEM_SPECIAL_NO_SPECIAL;
            }
        } else {
            g_special = SYSTEM_SPECIAL_NO_SPECIAL;
        }
    }
} // namespace MAINPUPS
