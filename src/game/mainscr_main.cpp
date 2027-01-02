#include "pch.h"

#include "game/config_refresh.h"
#include "game/fleet_movement.h"

namespace MAINSCR {
    /**
     * Runs the main-screen event loop, including map interaction, popups, and screen transitions.
     */
    void Main_Screen(game::s_game& owner) {
        auto& world = owner.world;
        int16_t exit_flag = 0;
        int16_t hovered_target_id = 0;
        int16_t boxes_saved_flag = 0;
        uint8_t icon_selected_flag = 0;
        auto clicked_planet = game::NO_PLANET;
        int16_t selected_target_id = 0;
        int16_t system_hover_selection_id = 0;
        int16_t m_ship_idx = 0;
        int16_t ship_idx = 0;

        char msg_buffer[512];

        bool is_main_palette = MAINSCR::Is_Main_Screen_Palette();
        moving_a_stack = 0;
        track_time_flag = 1;
        fields::Assign_Auto_Function(static_cast<MOX2::owned_action_func_t>(MAINSCR::Draw_Main_Screen), 1);
        MAINSCR::Allocate_First_Screen_Seg(5);
        SYS::Clear_System_Display_Loaded_Flag();
        mouse::Clear_Mouse_XY();
        EVANHELP::Set_Main_Screen_Help_List();
        MAINSCR::Clear_Twinkling_Star_Data(world);
        MOX::fleet_ship_scanned = -1;
        MOX::galaxy_map_scanned_star = game::NO_STAR;
        fields::Set_Field_Outline_Color(20);
        fields::Disable_Cancel();
        zoom_box_increment_value = 1;
        officer_screen_return_screen = SCREEN_UNKNOWN;
        MOX::draw_system_display_without_button = 0;
        MOX::skip_fields = 0;
        main_screen_scanned_star = -1;

        if (MOX::game_type != 1) {
            if (MOVEBOX::Fleet_Box_Selected()) {
                if (HACCESS::Get_Stack_Start_From_Saved_Ship_Array(world) == 0) {
                    MOVEBOX::Vanish_Fleet_Movement_Box();
                }
            }
        }

        video::Set_Refresh_Stencil();
        MOX::draw_main_screen_to_back = 1;
        icon_selected_flag = 0;
        MOX::zoom_count = HAROLD::Map_Scale_To_Zoom_Count(world);
        exit_flag = 0;

        fields::Clear_Fields();
        MAINSCR::Clear_Main_Screen_Fields(world);
        MAINSCR::Add_Cheats();

        if (!is_main_palette && MOX::previous_screen == SCREEN_REPORTS) {
            if (MOVEBOX::Moveable_Box_Selected(world, 0) && MOX::at_least_one_report) {
                SYS::skip_draw_system_planets = 1;
            }
        }

        MAINSCR::Update_Star_Owners(world);
        SHIPS::Build_Ship_Icons(world);
        SHIPS::Set_Ship_Icon_XYs(world);

        if (clear_fleet_fields == 0) {
            if (FLEETPOP::Some_Icon_Selected(world)) {
                FLEETPOP::Reload_Ship_Selection_Status(world);
            }
        } else {
            MOX::first_node_ptr_in_stack_ = -1;
        }

        if (MAINSCR2::force_main_screen_fade == 0 &&
            (is_main_palette || (MAINSCR2::main_screen_fade_in_flag == 0 && MOX::at_least_one_tactical_combat == 0))) {
            if (MOVEBOX::Moveable_Box_Selected(world, 0)) {
                MOX::system_star_id = game::NO_STAR;
                SYS::Clear_System_Display_Loaded_Flag();
            }
            fonts::Load_Palette(0, 0, 0xad);
            if (MOX::previous_screen == SCREEN_TECH_CHANGE) {
                video::Set_Page_Off();
                MAINSCR::Draw_Mini_Main_Screen(owner);
                video::Copy_Off_To_Back();
                RUSS::Mox_Sync_Update(owner);
                video::Set_Refresh_Stencil();
            }
            MAINSCR::Add_Map_Fields(owner);
        } else {
            MAINSCR::Fade_Into_Main_Screen(owner);
            MOX::draw_fleet_screen_to_back = 1;
        }

        track_time_flag = 0;
        clear_fleet_fields = 1;

        const std::string load_warning = FILEDEF::Consume_Load_Warning();
        if (!load_warning.empty()) {
                    GENDRAW::Warning_Box(owner, load_warning.c_str());
        }

        std::string loaded_config_message =
            SAVEGAME::Consume_Loaded_Config_Message(owner);
        if (!loaded_config_message.empty()) {
                    GENDRAW::Message_Box(owner, loaded_config_message.c_str());
        }

        if (MOX::given_chance_to_rename_home_star[legacy_world::Encode_Player_Slot(MOX::local_player)] == 0) {
            if (world.stardate == 35000) {
                fields::Deactivate_Help_List();
                MAINSCR::Change_Home_Star_Name(owner);
                EVANHELP::Set_Main_Screen_Help_List();
            }
            MOX::given_chance_to_rename_home_star[legacy_world::Encode_Player_Slot(MOX::local_player)] = 1;
        }

        MAINSCR2::main_screen_fade_in_flag = 1;
        MOX::at_least_one_tactical_combat = 0;

        if (MOX::game_type != 0) {
            uint8_t player_num = (uint8_t)legacy_world::Encode_Player_Slot(MOX::local_player);
            if (warn_about_cheaters.test(MOX::local_player)) {
                warn_about_cheaters.reset(MOX::local_player);
                MAINSCR::Warn_About_Cheating_Players(owner);
            }
        }

        while (exit_flag == 0 && MOX::global_esc == 0 &&
            !CONFIG_REFRESH::Resource_Reload_Pending()) {
            if (MOX::game_type == 2 || MOX::game_type == 3) {
                if (MAINSCR::Check_For_Diplomacy_Request(owner) == 1) {
                    fields::Assign_Auto_Function(static_cast<MOX2::owned_action_func_t>(MAINSCR::Draw_Main_Screen), 1);
                    fields::Clear_Fields();
                    MAINSCR::Clear_Main_Screen_Fields(world);
                    MAINSCR::Add_Cheats();
                    ERIC::Fast_Fade_Out(owner);
                    MAINSCR::Add_Map_Fields(owner);

                    if (MOVEBOX::Fleet_Box_Selected()) {
                        already_faded_into_main_screen = 0;
                        MOX::reloaded_ship_palette = 0;
                    } else if (MOVEBOX::Moveable_Box_Selected(world, 0)) {
                        SYS::Clear_System_Display_Loaded_Flag();
                    }
                    MAINSCR::Fade_Into_Main_Screen(owner);
                }
            }

            fleet_ship_selection_status = -1;
            timer::Mark_Time();

            int16_t input = fields::Get_Input(owner);
            if (input < 0) {
                if (merging_relocations != 0) {
                    merging_relocations = 0;
                }
                if (MOX::zoom_in == 1) {
                    MAINSCR::Exit_Zooming_Mode(&boxes_saved_flag);
                }
            }

            if (RUSS::all_ai_game != 0) {
                // Disabled on purpose so all-AI mode can remain on the main screen
                // without automatically advancing the turn.
                // video::Set_Page_Off();
                // MAINSCR::Draw_Main_Screen();
                // input = next_button;
            }
            if (legacy_world::Encode_Player_Slot(world.players.at(MOX::local_player.id).surrender_to) != -1) {
                video::Set_Page_Off();
                MAINSCR::Draw_Main_Screen(owner);
                RUSS::Mox_Sync_Update(owner);
                input = next_button;
            }

            int16_t mouse_input = fields::Scan_Input();
            if (MOX::main_screen_grid_field == input || (-MOX::main_screen_grid_field == input)) {
                int mx = mouse::Pointer_X();
                int my = mouse::Pointer_Y();
                icon_selected_flag = static_cast<uint8_t>((input <= 0) + 1);

                if (MOVEBOX::Fleet_Box_Selected()) {
                    MAINSCR::Check_Stars_XY(world, mx, my, static_cast<int8_t>(icon_selected_flag));
                    if (game::Star_Slot(world, MOX::mouse_XY.star_id.get()) == -1) {
                        MAINSCR::Check_Ships_XY(world, mx, my, static_cast<int8_t>(icon_selected_flag));
                    }
                } else {
                    MAINSCR::Check_Ships_XY(world, mx, my, static_cast<int8_t>(icon_selected_flag));
                    if (MOX::mouse_XY.ship_icon_idx == -1) {
                        MAINSCR::Check_Stars_XY(world, mx, my, static_cast<int8_t>(icon_selected_flag));
                    }
                }
            } else {
                MOX::mouse_XY.ship_icon_idx = -1;
                MOX::mouse_XY.star_id = game::NO_STAR;
            }

            if (MOX::skip_fields == 0) {
                icon_selected_flag = 0;

                int16_t mouse_status = MAINSCR::Get_Mouse_Field(world, 0, &hovered_target_id, &selected_target_id);
                main_screen_scanned_star = hovered_target_id;

                if ((mouse_status == 0 || mouse_status == 4) && MOVEBOX::Fleet_Box_Selected()) {
                    icon_selected_flag = FLEETPOP::Some_Icon_Selected(world);
                }

                if (mouse_status == 0 && world.stars.at(game::Star_Key_At_Slot(world, selected_target_id)).spectral_class != STAR_CLASS_BLACK_HOLE && merging_relocations != 0) {
                    merging_relocations = 0;
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                    HACCESS::Set_All_Star_Relocations(world, game::Star_Key_At_Slot(world, selected_target_id), MOX::local_player);
                    Show_Relocation_Confirmation(owner, selected_target_id, HESTR_0DD_ALL_NEW_SHIPS_BUILT_WI, &MOX::draw_main_screen_to_back);
                } else {
                    if (mouse_status == 0 && selected_target_id >= 0) {
                        if (!icon_selected_flag) {
                            game::id_colony colony_idx = game::NO_COLONY;
                            if (MOX::settings.auto_select_colony && world.stars.at(game::Star_Key_At_Slot(world, selected_target_id)).spectral_class != STAR_CLASS_BLACK_HOLE) {
                                colony_idx = HACCESS::Last_Colony_Selected(world, selected_target_id, MOX::local_player);
                            }
                            if (colony_idx == game::NO_COLONY) {
                                MAINSCR::Do_System_Popup(owner, selected_target_id);
                            } else {
                                MAINSCR::Do_Colony_Screen(owner, colony_idx, &exit_flag);
                            }
                        }
                    }

                    if (icon_selected_flag) {
                        if (selected_target_id > -1 && mouse_status == 0 && world.stars.at(game::Star_Key_At_Slot(world, selected_target_id)).spectral_class != STAR_CLASS_BLACK_HOLE) {
                            const auto ships = HACCESS::Selected_Fleet_Ship_Keys(world);
                            const auto destination = game::Destination_At_Row(world, selected_target_id);
                            SHIPMOVE::Evaluate_Fleet_Move(world, ships, destination, &MOX::g_ship_move_info);

                            if (MOX::g_ship_move_info.moving == 0) {
                                int msg_id = 0;
                                if (MOX::g_ship_move_info.blackhole_blocks != 0)
                                    msg_id = HESTR_021_A_BLACK_HOLE_BLOCKS_MO;
                                else if (MOX::g_ship_move_info.insufficient_fuel != 0)
                                    msg_id = HESTR_022_ONE_OR_MORE_SHIPS_DOES;
                                else if (MOX::g_ship_move_info.immobile != 0)
                                    msg_id = HESTR_023_ONE_OR_MORE_SHIPS_CHOS;
                                else if (MOX::g_ship_move_info.hyperspace_flux != 0)
                                    msg_id = HESTR_024_SHIP_MOVEMENT_IS_NOT_A;

                                if (msg_id != 0) {
                                    const char* msg = HAROLD::H_Message(msg_id);
                                    strlcpy(msg_buffer, msg, sizeof(msg_buffer));
                                    HAROLD::User_Box(owner, &MOX::draw_main_screen_to_back, msg_buffer, 3);
                                }
                            } else {
                                const bool moves_whole_stack = FLEETPOP::Fleet_Buttons_Chosen(world) == MOX::fleet_box.count;
                                const auto focus = HACCESS::Fleet_Movement_Ship_Key(world, moves_whole_stack ? 0 : FLEETPOP::First_Unselected_Icon(world));
                                if (SHIPMOVE::Apply_Player_Movement_Order(owner,
                                        ships, destination, MOX::g_ship_move_info) != SHIPMOVE::e_fleet_order_result::applied) {
                                    continue;
                                }
                                MOX::eta_star_id = game::NO_STAR;

                                if (moves_whole_stack) {
                                    MOX::just_moved_stack = 1;
                                }

                                SHIPS::Build_Ship_Icons(world);
                                SHIPS::Set_Ship_Icon_XYs(world);

                                MOX::fleet_box_ship_stack = HACCESS::Ship_Stack_From_Ship_Key(world, focus);

                                FLEETPOP::Set_Fleet_Movement_Icon_Selections(world, 0, 0);
                                HACCESS::Clear_Fleet_Box_Selected_Ship_Status();

                                if (MOX::fleet_box_ship_stack == -1) {
                                    MOVEBOX::Vanish_Fleet_Movement_Box();
                                }

                                MOX::draw_main_screen_to_back = 1;
                                MOX::first_node_ptr_in_stack_ = -1;
                            }
                        } else if (mouse_status == 4 && MOVEBOX::Fleet_Box_Selected()) {
                            MOX::fleet_ship_scanned = -1;
                            if (world.stars.at(game::Star_Key_At_Slot(world, hovered_target_id)).spectral_class == STAR_CLASS_BLACK_HOLE) {
                                MOX::eta_star_id = game::NO_STAR;
                            } else {
                                MOX::eta_star_id = game::Star_Key_At_Slot(world, hovered_target_id);
                            }
                        }
                    }
                }
            }

            if (MOVEBOX::Moveable_Box_Selected(world, 0) && MOX::skip_fields == 0) {
                if (world.stars.contains(MOX::system_star_id) && input != MOX::moveable_box[0].close_btn) {
                    int mx = mouse::Pointer_X();
                    int my = mouse::Pointer_Y();

                    int res = MAINSCR::Scan_System_Display_Fields(owner, mouse_input, input, MOX::planet_buttons, &clicked_planet, &m_ship_idx, &ship_idx, &system_hover_selection_id);

                    MOX::system_display_ship_scanned = m_ship_idx;
                    if (system_hover_selection_id == -1 && MOX::system_icon_scanned > 2000 && MOX::system_icon_scanned < 2004) {
                        MOX::system_icon_scanned = -1;
                    } else if (system_hover_selection_id > -1) {
                        MOX::system_icon_scanned = system_hover_selection_id;
                    }

                    // Boundary check against moveable box
                    if (mx < MOX::moveable_box[0].x || mx > MOX::moveable_box[0].x + MOX::moveable_box[0].width ||
                        my < MOX::moveable_box[0].y || my > MOX::moveable_box[0].y + MOX::moveable_box[0].height) {
                        MOX::system_icon_scanned = -1;
                    }

                    if (res == 0) {
                        if (clicked_planet != game::NO_PLANET) {
                            const auto colony_id = world.planets.at(clicked_planet).colony_id;
                            if (world.colonies.contains(colony_id) && world.colonies.at(colony_id).owner == MOX::local_player) {
                                MAINSCR::Do_Colony_Screen(owner, colony_id, &exit_flag);
                            }
                        } else if (ship_idx >= 0) {
                            int16_t ship_icon = HACCESS::Ship_Icon_Id_From_Node_Ptr(world, ship_idx);
                            MAINSCR::Do_Fleet_Popup(owner, ship_icon, 0);
                        }
                    }
                }
            }

            MAINSCR::Scan_Moveable_Box_Fields(owner, MOX::skip_fields, input, mouse_input, &exit_flag);

            if (MOX::skip_fields == 0) {
                int field_res = MAINSCR::Get_Mouse_Field(world, 1, &hovered_target_id, &selected_target_id);
                main_screen_ship_icon_scanned = hovered_target_id;
                if (hovered_target_id != -1) {
                    MOX::eta_star_id = game::NO_STAR;
                }
                if (field_res == 0) {
                    MAINSCR::Do_Fleet_Popup(owner, selected_target_id, 1);
                }

                MAINSCR::Check_Function_Keys(owner, input, &exit_flag);
                MAINSCR::Check_Hot_Keys(owner, input);
            }

            if (CONFIG_REFRESH::Resource_Reload_Pending()) {
                if (MOX::zoom_in != 0) {
                    MAINSCR::Exit_Zooming_Mode(&boxes_saved_flag);
                }
                break;
            }

            if (input == exit_game_hot_key && MOX::skip_fields == 0) {
                const char* msg = HAROLD::H_Message(0xde);
                exitm::Exit_Normally(msg);
                // This will exit application
            }

            if (input == game_button && MOX::skip_fields == 0) {
                MOX::current_screen = SCREEN_GAME;
                exit_flag = 1;
                MOX::screen_data = 0;
                MOX::return_screen = SCREEN_MAIN;
            }

            const int8_t active_save_slot = MOX::settings.active_save_slot;
            if (MOX::skip_fields == 0 && active_save_slot > -1 && active_save_slot < 10 && input == -0x455) {
                if (MOX::game_type == 0 || MOX::game_type == 1) {
                    LOADSAVE::Auto_Save_Last_Saved_Game(owner, &exit_flag);
                } else {
                    const char* msg = HAROLD::H_Message(0x20);
                    strlcpy(msg_buffer, msg, sizeof(msg_buffer));
                    HAROLD::User_Box(owner, &MOX::draw_main_screen_to_back, msg_buffer, 3);
                }
            }

            if (MOX::skip_fields == 0 && active_save_slot > -1 && active_save_slot < 10 && input == -0x456) {
                LOADSAVE::Auto_Load_Last_Saved_Game(owner, &exit_flag);
            }

            if (input == fleets_button && MOX::skip_fields == 0) {
                if (MOVEBOX::Fleet_Box_Selected() || MOVEBOX::Moveable_Box_Selected(world, 0)) {
                    fields::Clear_Fields();
                    video::Set_Page_Off();
                    MAINSCR::Draw_Mini_Main_Screen(owner);
                    RUSS::Mox_Sync_Update(owner);
                }
                MOX::return_screen = SCREEN_MAIN;
                MOX::current_screen = SCREEN_FLEET;
                officer_screen_return_screen = SCREEN_FLEET;
                exit_flag = 1;
            }

            if (input == colonies_button && MOX::skip_fields == 0) {
                MOX::current_screen = SCREEN_COLONY_SUMMARY;
                exit_flag = 1;
                MOX::return_screen = SCREEN_MAIN;
            }

            if (input == info_button && MOX::skip_fields == 0) {
                MOX::current_screen = SCREEN_INFO;
                exit_flag = 1;
                MOX::return_screen = SCREEN_MAIN;
            }

            if (input == next_button && MOX::skip_fields == 0) {
                RUSS::Assert_Settings();
                MOX::auto_turn_exit = 0;
                next_turn_hit = 1;
                MOX::global_exit_field = -1000;
                MAINSCR::Do_Next_Turn(owner, &exit_flag, 0);
            }

            if (input == races_button && MOX::skip_fields == 0) {
                MOX::current_screen = SCREEN_RACE;
                exit_flag = 1;
                MOX::return_screen = SCREEN_MAIN;
            }

            if (input == planets_button && MOX::skip_fields == 0) {
                MOX::current_screen = SCREEN_PLANET_SUMMARY;
                exit_flag = 1;
                MOX::return_screen = SCREEN_MAIN;
            }

            if (input == leaders_button && MOX::skip_fields == 0) {
                int16_t design_num;
                if (MOX::officer_scrn_type == LEADER_TYPE_SHIP) {
                    if (MOVEBOX::Fleet_Box_Selected()) {
                        design_num = MOX::fleet_box_ship_stack;
                    } else {
                        design_num = MAINSCR::Get_Ship_Stack_For_Officers_Screen(owner.world);
                    }
                } else {
                    design_num = MAINSCR::Get_Star_Id_For_Officers_Screen(owner.world);
                }
                MOX::temp_star_handle = design_num;
                officer_screen_return_screen = SCREEN_MAIN;
                MOX::current_screen = SCREEN_OFFICERS;
                exit_flag = 1;
                MOX::return_screen = SCREEN_MAIN;
            }

            if (input == research_window_field && MOX::skip_fields == 0) {
                MOX::dont_draw_main_screen_to_back = 1;
                fields::Clear_Fields();
                MAINSCR::Clear_Main_Screen_Fields(world);
                video::Set_Page_Off();
                MAINSCR::Draw_Mini_Main_Screen(owner);
                video::Copy_Off_To_Back();
                RUSS::Mox_Sync_Update(owner);
                video::Set_Refresh_Stencil();
                if (MOVEBOX::Fleet_Box_Selected()) {
                    MAINSCR2::force_main_screen_fade = 1;
                }
                MOX::return_screen = SCREEN_MAIN;
                clear_fleet_fields = 0;
                MOX::current_screen = SCREEN_TECH_CHANGE;
                exit_flag = 1;
            } else if (input == freighters_window_field) {
                if (world.players.at(MOX::local_player.id).n_freighters < 1) {
                    const char* msg = HAROLD::H_Message(HESTR_0DF_YOU_DO_NOT_HAVE_ANY_FR);
                    strlcpy(msg_buffer, msg, sizeof(msg_buffer));
                    HAROLD::User_Box(owner, &MOX::draw_main_screen_to_back, msg_buffer, 3);
                } else {
                    MOX::return_screen = SCREEN_MAIN;
                    clear_fleet_fields = 0;
                    MOX::current_screen = HESTR_023_ONE_OR_MORE_SHIPS_CHOS;
                    exit_flag = 1;
                }
            } else if (input == command_points_window_field && MOX::skip_fields == 0) {
                MOX::return_screen = SCREEN_MAIN;
                clear_fleet_fields = 0;
                MOX::current_screen = HESTR_02B_COST;
                exit_flag = 1;
            } else if (input == treasury_window_field) {
                input = -1;
                fields::Clear_Fields();
                MAINSCR::Clear_Main_Screen_Fields(world);
                fields::Assign_Auto_Function(static_cast<MOX2::owned_action_func_t>(MAINSCR::Draw_Mini_Main_Screen), 1);
                video::Set_Page_Off();
                MAINSCR::Draw_Mini_Main_Screen(owner);
                video::Copy_Off_To_Back();
                video::Set_Refresh_Stencil();
                RUSS::Mox_Sync_Update(owner);
                MAINSCR::Tax_Rate_Popup(owner);
                COLCALC::Do_Player_Colony_Calculations(owner, MOX::local_player);
                MOX::current_screen = SCREEN_MAIN;
                exit_flag = 1;
                clear_fleet_fields = 0;
            }

            // Zoom Logic
            if ((input == zoom_out_button && MOX::cur_map_scale < MOX::max_map_scale) ||
                (input == zoom_in_button && HAROLD::Map_Scale_To_Zoom_Count(world) > 0)) {
                Clear_Twinkling_Star_Data(world);
                fields::Deactivate_Help_List();
            }

            if (input == zoom_in_button && HAROLD::Map_Scale_To_Zoom_Count(world) > 0 && MOX::skip_fields == 0) {
                if (boxes_saved_flag == 0) {
                    MOVEBOX::Save_And_Remove_Boxes(world);
                }
                boxes_saved_flag += 1;

                if (MOX::zoom_in == 0) {
                    fields::Deactivate_Help_List();
                    MOX::zoom_in = 1;
                    palette::Set_Palette_Changes(0, 0xff);
                    remap::Update_Glass_Remap_Colors();
                    video::Set_Refresh_Full();
                    video::Set_Page_Off();
                    MAINSCR::Draw_Mini_Main_Screen(owner);
                    allocate::Push_Block(MOX::screen_seg);
                    uint32_t bitmap_size = bitmap::Get_Bitmap_Size(0x1fb, 0x191);
                    temp_bitmap = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, bitmap_size);
                    bitmap::Screen_Bitmap_Capture(0x16, 0x16, 0x20f, 0x1a5, temp_bitmap);
                    allocate::Pop_Block(MOX::screen_seg);
                    MISC::_Darken_Fill(0x16, 0x16, 0x20f, 0x1a5);
                    video::Copy_Off_To_Back();
                    video::Set_Refresh_Stencil();
                    fields::Assign_Auto_Function(MAINSCR::Draw_Main_Screen_For_Zooming, 1);
                }

                MOX::zoom_in = 1;
                fields::Clear_Fields_Above(last_field);
                MAINSCR::Add_Map_Fields(owner);
                mouse::Set_Mouse_List(MOX::mouse_list_zoom_mode, 5);

                HAROLD::Decrement_Zoom_Count();

                MOX::draw_main_screen_to_back = 1;
            } else if (input == zoom_out_button && MOX::zoom_in == 1 && MOX::skip_fields == 0) {
                if (HAROLD::Increment_Zoom_Count_With_Limit(world) == 0) {
                    MAINSCR::Exit_Zooming_Mode(&boxes_saved_flag);
                }
            } else if (input == zoom_out_button && MOX::cur_map_scale < MOX::max_map_scale && MOX::skip_fields == 0) {
                int old_x = MOX::cur_map_x;
                int old_y = MOX::cur_map_y;
                int z1 = HAROLD::Map_Scale_To_Zoom_Count(world);
                HAROLD::Increment_Zoom_Count();
                MOX::cur_map_scale = HAROLD::Get_Map_Scale(world, MOX::zoom_count);
                int z2 = HAROLD::Map_Scale_To_Zoom_Count(world);

                // Centering logic
                int diff_w = (z1 - z2) * 0x1fa;
                MOX::cur_map_x += (diff_w + ((diff_w < 0) ? 3 : 0)) / 4;

                int diff_h = (z1 - z2) * 400;
                MOX::cur_map_y += (diff_h + ((diff_h < 0) ? 3 : 0)) / 4;

                MOX::cur_map_x = MAP_SCALE::Clamp_Map_Offset_(MOX::cur_map_x, world.geometry.max_x, HAROLD::Get_Up_Scaled_Value(506));
                MOX::cur_map_y = MAP_SCALE::Clamp_Map_Offset_(MOX::cur_map_y, world.geometry.max_y, HAROLD::Get_Up_Scaled_Value(400));

                MOX::draw_main_screen_to_back = 1;
                MAINSCR::Get_New_Paralax_XYs(MOX::cur_map_x - old_x, MOX::cur_map_y - old_y, 1);
            } else if (input == whole_screen_field && MOX::zoom_in == 1 && MOX::skip_fields == 0) {
                MOVEBOX::Restore_Boxes(owner);
                boxes_saved_flag = 0;
                MOX::zoom_in = 0;
                EVANHELP::Set_Main_Screen_Help_List();
                mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                fields::Assign_Auto_Function(static_cast<MOX2::owned_action_func_t>(MAINSCR::Draw_Main_Screen), 1);

                MOX::cur_map_x += HAROLD::Get_Up_Scaled_Value(zoom_box_x - 0x15);
                MOX::cur_map_y += HAROLD::Get_Up_Scaled_Value(zoom_box_y - 0x15);
                MOX::cur_map_scale = HAROLD::Get_Map_Scale(world, MOX::zoom_count);

                MOX::far_star_x = 0x16;
                MOX::mid_star_x = 0x16;
                MOX::near_star_x = 0x16;
                MOX::far_star_y = 0x16;
                MOX::mid_star_y = 0x16;
                MOX::near_star_y = 0x16;
                MOX::draw_main_screen_to_back = 1;
            }

            // Scroll map logic
            if (-MOX::main_screen_grid_field == input && MOX::skip_fields == 0 && MOX::max_map_scale != MOX::cur_map_scale) {
                int target_y = HAROLD::Get_Up_Scaled_Value(MOX::main_screen_grid_y) + MOX::cur_map_y;
                int target_x = HAROLD::Get_Up_Scaled_Value(MOX::main_screen_grid_x) + MOX::cur_map_x;
                MAINSCR::Scroll_Map(owner, target_x, target_y);
            }

            // Redraw cycle
            if (exit_flag == 0 && MOX::global_esc == 0) {
                if (MOX::skip_fields == 0) {
                    fields::Clear_Fields_Above(last_field);
                    fields::Enable_Draw_All_Fields();
                    fields::Enable_Mouse_Pressed_Field_Update();
                } else {
                    MOX::skip_fields = 0;
                    fields::Disable_Draw_All_Fields();
                    fields::Clear_Fields();
                    MAINSCR::Clear_Main_Screen_Fields(world);
                    MAINSCR::Add_Cheats();
                }
                MAINSCR::Add_Map_Fields(owner);

                if (MOX::zoom_in == 1) {
                    video::Set_Page_Off();
                    MAINSCR::Draw_Main_Screen_For_Zooming(owner);
                } else {
                    video::Set_Page_Off();
                    MAINSCR::Draw_Main_Screen(owner);
                }
                RUSS::Mox_Sync_Update(owner);
            }

            // Mouse click logic
            if (MOVEBOX::Fleet_Box_Selected()) {
                if (mouse_btn_pressed != 0) {
                    if (mouse::Mouse_Button() == 0) {
                        mouse_btn_pressed = 0;
                        fields::Set_Input_Delay(2);
                    }
                }
                FLEETPOP::Save_Ship_Selection_Status(world);
                if (!FLEETPOP::Some_Icon_Selected(world)) {
                    MOX::eta_star_id = game::NO_STAR;
                }
            }

            timer::Release_Time(1);
        }

        // Cleanup
        MAINSCR::Set_Reload_Fleet_Box_Palette_Flag();
        fields::Deactivate_Auto_Function();
        MOX::first_fleet_movement_icon = 0;
        if (clear_fleet_fields != 0) {
            MOX::first_node_ptr_in_stack_ = -1;
        }

        MOX::eta_star_id = game::NO_STAR;
        MOX::stencil_box_id = -1;
        MOX::draw_main_screen_stencilled = 0;

        SYS::Clear_System_Display_Loaded_Flag();
        fields::Deactivate_Help_List();
        already_faded_into_main_screen = 0;
        MOX::reloaded_ship_palette = 0;
    }

    /**
     * Draws one main-screen frame, including map contents, overlays, and movable boxes.
     */
    void __cdecl Draw_Main_Screen(game::s_game& owner) {
        Draw_Main_Screen_In_World(owner);
    }

    void Draw_Main_Screen_In_World(game::s_game& owner) {
        auto& world = owner.world;
        if (MOX::stencil_box_id >= 0 && MOX::stencil_box_id <= 4) {
            Draw_Main_Screen_While_Moving_Boxes(owner);
            video::Clip_Off();
            graphics::Reset_Window();
        } else {
            graphics::Set_Window(0x16, 0x16, 0x20F, 0x1A5);
            video::Clip_On();

            if (MOX::draw_main_screen_to_back == 1 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                Draw_Main_Screen_Filled(world, 1);
                MOX::draw_main_screen_to_back = 0;
            } else {
                Draw_Wormhole_Links(world);
                Draw_Relocation_Links(world);
                Print_Star_Names(world);
            }

            graphics::Set_Window(0x16, 0x16, 0x20F, 0x1A5);
            video::Clip_On();

            if (MOX::settings.end_of_turn_wait != 0) {
                s_colors colors = {{0, 10, 12, 14, 16, 18, 20, 22}};
                char text_buffer[80];
                int32_t stardate = world.stardate;
                const char* format = HAROLD::H_Message(0xDA);

                snprintf(text_buffer, sizeof(text_buffer), format, stardate / 10, stardate % 10);

                fonts::Set_Font_Style(1, &colors);
                fonts::Print_Right(0x27F, 0, text_buffer);
            }

            Draw_Black_Holes(world);
            Draw_Gate_Icons(world);
            SHIPS::Do_Ship_Destination_Lines(world);
            const bool draw_star_highlights_after_stars =
                Use_Maximum_Galaxy_Overview(world);

            if (game::Star_Slot(world, MOX::eta_star_id) > -1 && MOX::fleet_ship_scanned == -1) {
                Draw_ETA_Destination_Line(world);
                if (!draw_star_highlights_after_stars) {
                    Highlight_Star(world, game::Star_Slot(world, MOX::eta_star_id));
                }
            }

            if (main_screen_scanned_star != -1 && !draw_star_highlights_after_stars) {
                Highlight_Star(world, main_screen_scanned_star);
            }

            Draw_Stars(world);
            Draw_Ship_Icons(world, false);

            if (draw_star_highlights_after_stars) {
                if (game::Star_Slot(world, MOX::eta_star_id) > -1 && MOX::fleet_ship_scanned == -1) {
                    Highlight_Star(world, game::Star_Slot(world, MOX::eta_star_id));
                }
                if (main_screen_scanned_star != -1) {
                    Highlight_Star(world, main_screen_scanned_star);
                }
            }

            if (mouse::Mouse_Button() == 1) {
                if (MOVEBOX::Fleet_Box_Selected()) {
                    if (FLEETPOP::Can_Select_Fleet_Box_Ship(world, 0) && MOVEBOX::Mouse_Within_Fleet_Box()) {
                        int16_t scanned_field = fields::Scan_Input();
                        if (scanned_field != MOX::moveable_box[2].drag_field) {
                            if (mouse_btn_pressed == 0) {
                                fltpop_field_selection_status = (FLEETPOP::Icon_Selection_Status(world, scanned_field) == 0);
                            }
                            Set_Painted_Fleet_Fields(world, scanned_field);
                        }
                        mouse_btn_pressed = 1;
                    }
                }
            }

            for (int16_t i = 4; i >= 0; --i) {
                int16_t box_id = MOX::moveable_box_order[i];
                if (MOVEBOX::Moveable_Box_Selected(world, box_id)) {
                    if (box_id == 0) {
                        Highlight_Star(world, game::Star_Slot(world, MOX::moveable_box[0].star_id.get()));
                    }
                    if (box_id == 2) {
                        Draw_Fleet_Box_Selected_Ship_Seg(world);
                    }
                }
            }

            if (main_screen_ship_icon_scanned > -1 && main_screen_ship_icon_scanned < MOX::ship_icon_count) {
                Draw_Scanned_Ship_Seg(world);
            }

            for (int16_t i = 4; i >= 0; --i) {
                int16_t box_id = MOX::moveable_box_order[i];
                if (MOVEBOX::Moveable_Box_Selected(world, box_id) && box_id != (int16_t)MOX::stencil_box_id) {
                    int16_t btn = mouse::Mouse_Button();
                    if (btn != 0) {
                        int16_t target_field = MOX::moveable_box[box_id].drag_field;
                        if (target_field == fields::Auto_Input() || MOX::moveable_box[box_id].active == 1) {
                            MOVEBOX::Move_Moveable_Box(world, box_id, btn);
                        }
                    }
                    MOVEBOX::Draw_Moveable_Box(owner, box_id);
                }
            }

            if (world.stars.contains(MOX::galaxy_map_scanned_star)) {
                Print_Galaxy_Map_Scanned_Star(world);
            }

            video::Clip_Off();
            graphics::Reset_Window();
            Print_Main_Screen_Data(world);

            int32_t next_idx = (int32_t)MOX::multi_colored_line_start + 1;
            MOX::multi_colored_line_start = (int16_t)(next_idx % 8);
        }

        if (MOX::game_type == 2 || MOX::game_type == 3) {
            Draw_Diplomacy_Request_Lights(world);
        }
        if (MOX::game_type == 1 || MOX::game_type == 2 || MOX::game_type == 3) {
            Draw_Player_Done_Lights(world);
        }

        Check_Mouse_XY_Fields(world);

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MOX::skip_fields = 1;
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
        }

        MOX::red_color_pulse_value += MOX::red_color_pulse_incr;
        if (MOX::red_color_pulse_value == 0 || MOX::red_color_pulse_value == 8) {
            MOX::red_color_pulse_incr = -MOX::red_color_pulse_incr;
        }
    }
} // namespace MAINSCR
