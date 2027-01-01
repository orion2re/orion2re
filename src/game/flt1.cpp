#include "pch.h"


namespace FLT1 {

    int16_t fleet_screen_bad_ship_id;
    int16_t combat_filter_button;
    uint8_t relocate_button_mode;
    int16_t support_filter_button;
    void* multi_button_support_seg;
    uint8_t merging_relocations;
    void* multi_button_combat_seg;
    s_mouse_list mouse_list_from[4] = {
        {2, 0, 0, 0, 639, 479},
        {17, 0, 15, 52, 319, 233},
        {17, 0, 447, 383, 517, 405},
        {1, 0, 345, 428, 625, 458},
    };
    s_mouse_list mouse_list_to[4] = {
        {2, 0, 0, 0, 639, 479},
        {18, 0, 15, 52, 319, 233},
        {1, 0, 447, 383, 517, 405},
        {1, 0, 345, 428, 625, 458},
    };
    s_mouse_list mouse_list_all_to[4] = {
        {2, 0, 0, 0, 639, 479},
        {16, 0, 15, 52, 319, 233},
        {1, 0, 447, 383, 517, 405},
        {1, 0, 345, 428, 625, 458},
    };
    void __cdecl Initialize_Scroll_Bar(s_scroll_bar* scroll_bar) {
        int16_t scroll_height;

        scroll_bar->visible_rows = 5;
        scroll_bar->track_len_px = 0xea /* 234 */;

        scroll_height = SCROLL::Get_Vertical_Scroll_Bar_Height(scroll_bar);
        scroll_bar->thumb_height_px = scroll_height;

        scroll_bar->last_thumb_center_y = -1;
        scroll_bar->type = 0;
        scroll_bar->row_step = 1;

        scroll_bar->thumb_center_y = scroll_bar->track_len_px - (scroll_height / 2);
    }

    void Draw_Fltscrn_Big_Ship_Icons(const game::s_game_state& world, int16_t screen_id) {
        int16_t damage_width;
        int16_t damage_y_off;
        int16_t damage_x_off;

        if (screen_id == 0x1d) {
            damage_width = 3;
            damage_y_off = 0x39;
            damage_x_off = 0x39;
        } else {
            damage_x_off = 0x38;
            damage_y_off = 0x39;
            damage_width = 1;
        }

        int16_t index_global = MOX::scroll_bar->first_visible_row * MOX::big_icon_display_columns;

        bool done = false;
        int16_t index = 0;

        while (index_global < MOX::n_fltscrn_big_icons) {
            if (done) {
                break;
            }

            const auto ship_id = MOX::fltscrn_big_icon[index_global].ship_key.get();
            const auto ship = world.ships.find(ship_id);
            if (ship == world.ships.end()) {
                ++index_global;
                if (++index >= MOX::big_icon_display_rows * MOX::big_icon_display_columns) break;
                continue;
            }

            s_animation_header* pic_seg = KEN::Get_Ship_Picture_Seg(world, ship->second);
            int16_t width = animate::Get_Width(pic_seg);
            int16_t height = animate::Get_Height(pic_seg);

            int16_t x;
            int16_t y;
            FLT2::Get_Fltscrn_Big_Icon_XY(index, &x, &y);

            int32_t width_diff = 0x39 - width;
            int16_t half_w_diff = (int16_t)((width_diff - (width_diff >> 31)) >> 1);
            int32_t height_diff = 0x39 - height;
            int16_t half_h_diff = (int16_t)((height_diff - (height_diff >> 31)) >> 1);

            if (MOX::scanned_big_ship == index_global && MOX::current_screen == SCREEN_FLEET) {
                Draw_Box_Around_Scanned_Ship(index_global);
            }

            if (MOX::fltscrn_big_icon[index_global].selected != 0) {
                int16_t draw_x;
                int16_t draw_y;
                if (MOX::current_screen == SCREEN_FLEET) {
                    draw_y = y + 1;
                    draw_x = x - 2;
                } else {
                    draw_y = y - 1;
                    draw_x = x - 1;
                }
                animate::Draw(draw_x, draw_y, MOX::selected_box_seg);
            }

            pic_seg = KEN::Get_Ship_Picture_Seg(world, ship->second);
            animate::Draw(x + half_w_diff + 1, y + half_h_diff + 2, pic_seg);

            if (ship->second.d.ship_type == SHIP_TYPE_COMBAT) {
                FLEETPOP::Draw_Damage_Bars(world, x, y, damage_width, damage_y_off, damage_x_off, ship_id);
            }

            index++;
            if (MOX::big_icon_display_rows * MOX::big_icon_display_columns <= index) {
                done = true;
            }

            index_global++;
        }
    }

    void Draw_Fltscrn_Ship_Destination_Lines(const game::s_game_state& world, int16_t screen_id) {
        bool draw_dest = false;
        int16_t icon_idx = -1;
        int16_t view_x1, view_y1, view_x2, view_y2;
        int16_t out_x, out_y;
        s_colors temp_color;

        s_colors local_green = MAINSCR::ship_direction_line_green_colors;
        s_colors local_red = MAINSCR::ship_direction_line_red_colors;

        if (screen_id == SCREEN_FLEET) {
            if (relocate_button_mode != 1 && MOX::small_ship_stack_ptr > -1) {
                if (First_Selected_Ship(world) != game::NO_SHIP) {
                    if (world.stars.contains(MOX::galaxy_map_scanned_star)) {
                        icon_idx = F_Ship_Icon_From_Node_Ptr(world.ship_stacks.Head(MOX::small_ship_stack_ptr));
                        if (icon_idx > -1) {
                            draw_dest = true;
                        }
                    }
                }
            }
            view_x1 = 15;
            view_y1 = 52;
            view_x2 = 305;
            view_y2 = 182;
        } else {
            view_x1 = 306;
            view_y1 = 235;
            view_x2 = 318;
            view_y2 = 169;
        }

        if (draw_dest) {
            if (MOX::g_ship_move_info.moving == 0 || world.stars.at(MOX::galaxy_map_scanned_star).spectral_class == STAR_CLASS_BLACK_HOLE) {
                temp_color = local_red;
            } else {
                temp_color = local_green;
            }

            MOVEBOX::Get_Galaxy_Map_Star_XY(world,
                game::Star_Slot(world, MOX::galaxy_map_scanned_star),
                view_x1,
                view_y1,
                view_x2,
                view_y2,
                0,
                0,
                1,
                &out_x,
                &out_y);

            SHIPS::Draw_Ship_Destination_Line(
                out_x + 3, out_y + 3, MOX::ship_icon[icon_idx].x, MOX::ship_icon[icon_idx].y, &temp_color);
        }

        if (MOX::ship_icon_count > 0) {
            for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
                draw_dest = false;
                int16_t ship_id = HACCESS::Ship_Icon_Ship_Id(world, i);
                const auto owner = HACCESS::Ship_Owner(world, ship_id);

                if (owner == factions::From_Player(MOX::local_player)) {
                    const auto& position = ship_slots::At(world, ship_id).position;
                    int16_t abs_loc = game::Ship_Target_Row(world, position);
                    if (abs_loc != game::ANTARES_POSITION && abs_loc >= 0 && position.kind != game::e_ship_location::at_star) {
                        draw_dest = true;
                        temp_color = local_green;
                    }
                } else {
                    if (SHIPS::Enemy_Ship_Heading_Toward_Our_Colony(world, MOX::ship_icon[i].node_idx)) {
                        draw_dest = true;
                        temp_color = local_red;
                    }
                }

                if (draw_dest) {
                    int16_t actual_star_id;
                    actual_star_id = game::Ship_Target_Row(world, ship_slots::At(world, ship_id).position);

                    MOVEBOX::Get_Galaxy_Map_Star_XY(world,
                        actual_star_id,
                        view_x1,
                        view_y1,
                        view_x2,
                        view_y2,
                        0,
                        0,
                        1,
                        &out_x,
                        &out_y);

                    SHIPS::Draw_Ship_Destination_Line(
                        out_x + 3, out_y + 3, MOX::ship_icon[i].x, MOX::ship_icon[i].y, &temp_color);
                }
            }
        }
    }

    void Draw_Fltscrn_Small_Ship_Icons(const game::s_game_state& world) {
        for (int16_t i = MOX::ship_icon_count - 1; i >= 0; --i) {
            s_animation_header* anim;
            int16_t node_idx = MOX::ship_icon[i].node_idx;
            const auto owner = HACCESS::Ship_Stack_Owner(world, node_idx).code;

            if (owner < MAX_PLAYERS) {
                uint8_t color = world.players[owner].color;
                animate::Reset_Animation_Frame(MOX::fltscrn_small_ship_icon_seg[color]);
                anim = MOX::fltscrn_small_ship_icon_seg[color];
            } else {
                int16_t ship_idx = world.ship_stacks.Row(world, node_idx);
                int8_t ship_owner = (ship_slots::At(world, ship_idx).owner).code;
                animate::Reset_Animation_Frame(MOX::fltscrn_monster_ship_icon[ship_owner - MAX_PLAYERS]);
                anim = MOX::fltscrn_monster_ship_icon[ship_owner - MAX_PLAYERS];
            }

            animate::Draw(MOX::ship_icon[i].x, MOX::ship_icon[i].y, anim);
        }
    }

    void Draw_Flashing_Small_Ship_Icon(const game::s_game_state& world) {
        int16_t node_idx;
        int16_t owner_idx;
        int16_t icon_idx;
        s_animation_header* flashing_anim;

        node_idx = world.ship_stacks.Head(MOX::small_ship_stack_ptr);
        owner_idx = HACCESS::Ship_Owner(world, world.ship_stacks.Row(world, node_idx)).code;

        if (owner_idx < MAX_PLAYERS) {
            uint8_t color_idx = (uint8_t)world.players[owner_idx].color;
            flashing_anim = MOX::fltscrn_flashing_ship_pict_seg[color_idx];
        } else {
            flashing_anim = MOX::fltscrn_flashing_monster_ship_icon[owner_idx - MAX_PLAYERS];
        }

        icon_idx = FLT1::F_Ship_Icon_From_Node_Ptr(node_idx);

        if (icon_idx != -1) {
            animate::Draw(MOX::ship_icon[icon_idx].x, MOX::ship_icon[icon_idx].y, flashing_anim);
        }
    }

    game::id_ship First_Selected_Ship(const game::s_game_state& world) {
        for (int i = 0; i < MOX::n_fltscrn_big_icons; ++i) {
            const auto& icon = MOX::fltscrn_big_icon[i];
            if (!icon.selected) continue;
            const auto ship_entry = world.ships.find(icon.ship_key.get());
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship) return icon.ship_key.get();
        }
        return game::NO_SHIP;
    }

    void Set_Small_Ship_Stack_Pointer(const game::s_game_state& world, bool check_box) {
        MOX::small_ship_stack_ptr = -1;
        MOX::fltscrn_stack_owner = game::NO_OWNER;

        if (MOVEBOX::Fleet_Box_Selected() && check_box) {
            MOX::small_ship_stack_ptr = MOX::fleet_box_ship_stack;
        } else {
            for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
                const auto owner_player = HACCESS::Ship_Stack_Owner(world, MOX::ship_icon[i].node_idx);
                if (owner_player == factions::From_Player(MOX::local_player)) {
                    int16_t stack_idx = HACCESS::Ship_Stack_From_Ship_Icon(world, i);
                    if (stack_idx > -1) {
                        MOX::small_ship_stack_ptr = stack_idx;
                        break;
                    }
                }
            }
        }

        if (MOX::small_ship_stack_ptr > -1) {
            FLT2::Set_Fleet_Screen_Stack_Owner(world);
            MOX::old_fltscrn_stack_owner = MOX::fltscrn_stack_owner;
        }

        Restore_Current_Fleet_Summary(world);
    }

    void __cdecl Allocate_Fltscrn_Next_Screen_Seg() {
        MOX::fltscrn_big_icon = (s_big_icon*)allocate::Allocate_Next_Block(
            (void*)(uintptr_t)MOX::screen_seg, SHIP_LIST_CAPACITY * sizeof(*MOX::fltscrn_big_icon));
        MOX::officer_id_list = (int16_t*)allocate::Allocate_Next_Block(
            (void*)(uintptr_t)MOX::screen_seg, MAX_LEADERS * sizeof(*MOX::officer_id_list));
        MOX::scroll_bar = (s_scroll_bar*)allocate::Allocate_Next_Block(
            (void*)(uintptr_t)MOX::screen_seg, sizeof(*MOX::scroll_bar));

        if (MOX::scroll_bar) {
            memset(MOX::scroll_bar, 0, sizeof(*MOX::scroll_bar));
        }

        allocate::Get_Remaining_Block_Space((void*)(uintptr_t)MOX::screen_seg);
    }

    void __cdecl Draw_Fleet_Screen(game::s_game& owner) {
        if (MOX::draw_fleet_screen_to_back != 0 || MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            graphics::Reset_Window();
            graphics::Fill(0, 0, 639, 479, 0);
            animate::Draw(0, 0, MOX::fleet_background_seg);
            FLT1::Draw_Fltscrn_Small_Ship_Icons(owner.world);
            video::Copy_Off_To_Back();

            if (MOX::draw_fleet_screen_to_back != 0) {
                MOX::draw_fleet_screen_to_back = 0;
            }
            if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                MOX::FULL_DRAW_SCREEN_FLAG = 0;
            }
        }

        if (game::Star_Slot(owner.world, MOX::galaxy_map_scanned_star) >= 0) {
            FLT2::Print_Fltscrn_Scanned_Star_Name(owner);
        }

        if (MOX::scanned_big_ship > -1 && MOX::scanned_big_ship < MOX::n_fltscrn_big_icons && MOX::current_screen == SCREEN_FLEET) {
            graphics::Set_Window(15, 282, 320, 465);
            video::Clip_On();
            FLT2::Print_Scanned_Ship_Data(owner, MOX::fltscrn_big_icon[MOX::scanned_big_ship].ship_key.get());
            video::Clip_Off();
            graphics::Reset_Window();
        }

        FLT1::Draw_Fltscrn_Relocation_Lines(owner.world, SCREEN_FLEET);
        FLT1::Draw_Fltscrn_Ship_Destination_Lines(owner.world, SCREEN_FLEET);
        MOVEBOX::Draw_Galaxy_Map_Box(owner.world, nullptr, nullptr, 15, 52, 305, 182, 0, 0, 0, 0, 1, -1);

        if (FLT1::relocate_button_mode != 1) {
            if (mouse::Mouse_Button() == 1) {
                int16_t icon_limit = MOX::big_icon_display_rows * MOX::big_icon_display_columns;
                int16_t start_idx = MOX::scroll_bar->first_visible_row * MOX::big_icon_display_columns;

                for (int16_t i = 0; i < icon_limit; ++i) {
                    int16_t icon_idx = start_idx + i;
                    if (icon_idx >= MOX::n_fltscrn_big_icons) {
                        break;
                    }

                    int16_t input_id = fields::Auto_Input();
                    if (MOX::fltscrn_big_icon[icon_idx].button_id == input_id) {
                        if (MAINSCR::fleet_ship_selection_status == -1) {
                            MAINSCR::fleet_ship_selection_status = (MOX::fltscrn_big_icon[icon_idx].selected == 0);
                        }
                        MOX::fltscrn_big_icon[icon_idx].selected = MAINSCR::fleet_ship_selection_status;
                        if (MOX::fltscrn_big_icon[icon_idx].selected == 0) {
                            MOX::draw_main_screen_to_back = 1;
                        }
                        FLT1::Draw_Box_Around_Scanned_Ship(icon_idx);
                    }
                }
            }
        }

        if (MOX::scanned_small_ship > -1) {
            OFFICER::Print_Galmap_Scanned_Ship(owner.world, MOX::scanned_small_ship);
        }

        if (MOX::small_ship_stack_ptr > -1) {
            FLT1::Draw_Flashing_Small_Ship_Icon(owner.world);
        }

        if (MOX::n_fltscrn_big_icons > 0) {
            if (SCROLL::Draw_Generic_Vertical_Scroll_Bar(MOX::scroll_bar, FLT1::Fill_FltScrn_Scroll_Bar)) {
                MOX::scanned_big_ship = -1;
            }
        }

        if (MOX::fltscrn_stack_owner != game::NO_OWNER && MOX::skip_draw_ships == 0 && MOX::small_ship_stack_ptr > -1) {
            FLT1::Draw_Fltscrn_Big_Ship_Icons(owner.world, SCREEN_FLEET);
        } else {
            MOX::skip_draw_ships = 0;
        }

        s_animation_header* relocate_anim;
        if (FLT1::relocate_button_mode == 2) {
            relocate_anim = (s_animation_header*)MOX::dimmed_relocate_button_seg;
        } else {
            if (FLT1::relocate_button_mode == 0) {
                animate::Reset_Animation_Frame(MOX::relocate_fleet_button_seg);
            } else {
                animate::Set_Animation_Frame(MOX::relocate_fleet_button_seg, 1);
            }
            relocate_anim = MOX::relocate_fleet_button_seg;
        }
        animate::Draw(441, 380, relocate_anim);

        if (MOX::add_scrap_button == 0) {
            animate::Draw(549, 380, (s_animation_header*)MOX::dimmed_scrap_button_seg);
        }
        if (MOX::add_all_button == 0) {
            animate::Draw(348, 380, (s_animation_header*)MOX::dimmed_all_button_seg);
        }
        if (MOX::add_officers_button == 0) {
            animate::Draw(342, 430, (s_animation_header*)MOX::dimmed_officers_button_seg);
        }

        int32_t next_idx = (int32_t)MOX::multi_colored_line_start + 1;
        MOX::multi_colored_line_start = (int16_t)(next_idx % 8);
    }

    void Fleet_Screen(game::s_game& owner) {
        auto& world = owner.world;
        int16_t saved_map_scale = MOX::cur_map_scale;

        union {
            uint32_t full;
            int16_t words[2];
        } scan_val;

        scan_val.words[1] = -1;
        auto relocation_source = game::NO_STAR;
        int16_t exit_flag = 0;
        bool redraw_skip = false;
        bool reinit_scroll = false;

        int16_t hovered_icon_idx;
        int16_t clicked_icon_idx;
        int16_t scanned_star_id;
        int16_t clicked_star_id;

        SYS::Clear_System_Display_Loaded_Flag();
        MOX::big_icon_display_columns = 4;
        MOX::big_icon_display_rows = 5;
        MOX::scroll_bar = nullptr;
        relocate_button_mode = 0;
        MOX::big_icon_display_max_icons = 20;
        MOX::big_icon_x_offset = 0x15B;
        MOX::big_icon_y_offset = 0x35;

        Reload_Fleet_Screen(world);
        fields::Assign_Auto_Function(Draw_Fleet_Screen, 1);
        MOX::icon_overlay_x = -1;
        MOX::icon_overlay_y = -1;
        MOX::drawing_officer_popup = 0;
        MOX::n_fltscrn_big_icons_added = 0;
        COLONY::using_colony_screen_palette = 0;
        MOX::n_fltscrn_big_icons = 0;
        MOX::n_fltscrn_rows = 0;
        MOX::galaxy_star_anim_count = 0;
        MOX::n_big_icons_selected = 0;
        MOX::scanned_small_ship = -1;
        MOX::scanned_big_ship = -1;

        FLT::Set_Fltscrn_Small_Ship_Icon_XYs(owner.world, 15, 52, 305, 182);
        FLT2::Set_Initial_Stack_Pointer(world);

        MOX::old_small_ship_stack_ptr = -1;
        MOX::global_var = 0;
        MOX::skip_draw_ships = 1;
        fleet_screen_bad_ship_id = -1;

        fields::Clear_Fields();

        int16_t btn_relocate, btn_scrap, btn_close, btn_scroll_up, btn_scroll_down;
        int16_t btn_next_ship, btn_prev_ship, btn_add_officers, btn_all_ships, btn_scroll_field;

        Add_Fleet_Screen_Fields(world, &btn_relocate, &btn_scrap, &btn_close, &btn_scroll_up, &btn_scroll_down, &btn_next_ship, &btn_prev_ship, &btn_add_officers, &btn_all_ships, &btn_scroll_field);

        Initialize_Scroll_Bar(MOX::scroll_bar);
        EVANHELP::Set_Fleet_Screen_Help_List(MOX::n_fltscrn_big_icons_added);
        fields::Disable_Draw_All_Fields();
        MOX::refresh_mode = 2;
        video::Set_Refresh_Stencil();
        MOX::draw_fleet_screen_to_back = 1;

        mouse::Set_Mouse_List(&MOX::mouse_list_none, 1);
        ERIC::Fast_Fade_Out(owner);
        fonts::Load_Palette(8, 0, 255);
        palette::Set_Palette_Changes(0, 255);

        if (MOX::n_fltscrn_big_icons > 0) {
            const auto ship = world.ships.find(MOX::fltscrn_big_icon[0].ship_key.get());
            if (ship != world.ships.end()) KEN::Load_Player_Ship_Palette(world, ship->second.owner);
        }
        palstore::Darken_Palette(100);
        video::Set_Page_Off();
        Draw_Fleet_Screen(owner);

        animate::Set_Animation_Frame((s_animation_header*)multi_button_support_seg, 1);
        animate::Draw(0x1A9, 0x1B3, (s_animation_header*)multi_button_support_seg);
        animate::Set_Animation_Frame((s_animation_header*)multi_button_combat_seg, 1);
        animate::Draw(0x1E7, 0x1B3, (s_animation_header*)multi_button_combat_seg);

        palette::Clear_Palette_Changes(0, 255);
        RUSS::Mox_Sync_Update(owner);
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        ERIC::Fast_Fade_In(owner);
        fields::Enable_Draw_All_Fields();

        do {
            MAINSCR::fleet_ship_selection_status = -1;
            timer::Mark_Time();
            MOX::fix_palette = 0;

            int16_t input = fields::Get_Input(owner);
            scan_val.words[0] = fields::Scan_Input();

            if (input < 0 && relocate_button_mode == 1) {
                relocation_source = game::NO_STAR;
                relocate_button_mode = 0;
                mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
            } else if (input == (int16_t)0xFBAF) {
                HACCESS::Clear_All_Star_Relocations(world, MOX::local_player);
                char msg_buf_76[200];
                strlcpy(msg_buf_76, HAROLD::H_Message(0x76), sizeof(msg_buf_76));
                HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, msg_buf_76, 0);
            } else if (input == (int16_t)0xFC13) {
                if (merging_relocations == 0) {
                    relocate_button_mode = 2;
                    merging_relocations = 1;
                    mouse::Set_Mouse_List(mouse_list_all_to, 4);
                } else {
                    relocate_button_mode = 0;
                    merging_relocations = 0;
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                }
            }

            if (factions::From_Player(MOX::local_player) == MOX::fltscrn_stack_owner) {
                int16_t ret = FLT2::Scan_Fltscrn_Big_Icons(scan_val.full, input, &hovered_icon_idx, &clicked_icon_idx);
                if (hovered_icon_idx >= 0) {
                    MOX::scanned_big_ship = hovered_icon_idx;
                    Restore_Current_Fleet_Summary(world);
                }
                if (ret == 1) {
                    fields::Deactivate_Help_List();
                    if (clicked_icon_idx >= 0 && clicked_icon_idx < MOX::n_fltscrn_big_icons) {
                        CMBTDRW1::Detailed_View_Ship(owner, MOX::fltscrn_big_icon[clicked_icon_idx].ship_key.get());
                    }
                    EVANHELP::Set_Fleet_Screen_Help_List(MOX::n_fltscrn_big_icons_added);
                    MOX::draw_fleet_screen_to_back = 1;
                }
            }

            int16_t ret_map = MAINSCR::Scan_Galaxy_Map_Fields(world, scan_val.full, input, &scanned_star_id, &clicked_star_id);
            if (scanned_star_id >= 0) {
                MOX::galaxy_map_scanned_star = game::Star_Key_At_Slot(world, scanned_star_id);
                MOX::scanned_small_ship = -1;
            }

            if (ret_map == 1 && relocate_button_mode == 1) {
                Cancel_Star_Relocation(owner, game::Star_Key_At_Slot(world, clicked_star_id));
            } else if (ret_map == 0) {
                if (merging_relocations == 0) {
                    if (relocate_button_mode == 1) {
                        Star_Relocation(owner, relocation_source, clicked_star_id);
                    } else if (world.stars.at(game::Star_Key_At_Slot(world, clicked_star_id)).spectral_class == STAR_CLASS_BLACK_HOLE) {
                        char msg_buf_78[80];
                        strlcpy(msg_buf_78, HAROLD::H_Message(0x78), sizeof(msg_buf_78));
                        HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, msg_buf_78, 3);
                    } else {
                        if (const auto first_ship_entry = world.ships.find(First_Selected_Ship(world)); first_ship_entry != world.ships.end()) {
                            auto* first_ship = &first_ship_entry->second;
                            if (HACCESS::Player_Can_Order_Ship(world, MOX::local_player, first_ship)) {
                                FLT2::Fltscrn_Move_Ships(owner, clicked_star_id);
                            } else {
                                Cant_Order_Ship_Message(owner, first_ship);
                            }
                        }
                    }
                } else {
                    merging_relocations = 0;
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                    relocate_button_mode = 0;
                    HACCESS::Set_All_Star_Relocations(world, game::Star_Key_At_Slot(world, clicked_star_id), MOX::local_player);
                    MAINSCR::Show_Relocation_Confirmation(owner, clicked_star_id, HESTR_077_ALL_SHIPS_WILL_BE_RELO, &MOX::draw_fleet_screen_to_back);
                    relocation_source = game::NO_STAR;
                }
            }

            int16_t ret_small = Scan_Small_Ship_Icons(world, scan_val.full, input, &hovered_icon_idx, &clicked_icon_idx);
            if (ret_small == 0) {
                MOX::draw_fleet_screen_to_back = 1;
                MOX::scroll_bar->thumb_center_y = MOX::scroll_bar->track_len_px;
                if (MOX::old_small_ship_stack_ptr != MOX::small_ship_stack_ptr) {
                    if (MOX::old_small_ship_stack_ptr == -1 || MOX::small_ship_stack_ptr == -1 ||
                        HACCESS::Ship_Stack_Owner(world, world.ship_stacks.Head(MOX::old_small_ship_stack_ptr)) != HACCESS::Ship_Stack_Owner(world, world.ship_stacks.Head(MOX::small_ship_stack_ptr))) {
                        MOX::skip_draw_ships = 1;
                    }
                    MOX::scanned_big_ship = -1;
                }
            } else if (ret_small == 4 && hovered_icon_idx >= 0) {
                MOX::scanned_small_ship = hovered_icon_idx;
                MOX::galaxy_map_scanned_star = game::NO_STAR;
            }

            if (input == btn_all_ships && MOX::n_fltscrn_big_icons > 0) {
                const auto first_entry = world.ships.find(MOX::fltscrn_big_icon[0].ship_key.get());
                const auto* first = first_entry == world.ships.end() ? nullptr : &first_entry->second;
                if (first && first->owner.code == legacy_world::Encode_Player_Slot(MOX::local_player)) Set_Fltscrn_Big_Icons(MOX::n_big_icons_selected != MOX::n_fltscrn_big_icons);
            }

            if (input == btn_close) {
                MOX::current_screen = SCREEN_MAIN;
                fields::Clear_Fields();
                fields::Deactivate_Auto_Function();
                MOX::galaxy_map_scanned_star = game::NO_STAR;
                OFFICER::Move_From_Limbo_To_Pool(owner.world);
                exit_flag = 1;
            }

            if (input == btn_scrap) {
                std::vector<game::id_ship> selected;
                for (int i = 0; i < MOX::n_fltscrn_big_icons; ++i) {
                    const auto& icon = MOX::fltscrn_big_icon[i];
                    if (icon.selected) selected.push_back(icon.ship_key.get());
                }
                const bool scrapped = Scrap_Ships(owner, MOX::local_player, selected, true);
                scan_val.full = (scan_val.full & 0xFFFFFF00) | scrapped;

                int16_t selected_count = N_Fltscrn_Ships_Selected();
                MOX::draw_fleet_screen_to_back = 1;
                MOX::old_small_ship_stack_ptr = -1;

                if (selected_count == MOX::n_fltscrn_big_icons && (int8_t)scan_val.words[0] != 0) {
                    MOX::n_fltscrn_big_icons = 0;
                    MOX::galaxy_map_scanned_star = game::NO_STAR;
                    SHIPS::Build_Ship_Icons(world);
                    FLT::Set_Fltscrn_Small_Ship_Icon_XYs(owner.world, 15, 52, 305, 182);
                    Set_Small_Ship_Stack_Pointer(world, 0);
                }
                MOX::scanned_big_ship = -1;
            }

            if (input == btn_add_officers) {
                if (MOX::add_officers_button == 0) {
                    char msg_buf_79[200];
                    strlcpy(msg_buf_79, HAROLD::H_Message(0x79), sizeof(msg_buf_79));
                    HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, msg_buf_79, 0);
                } else {
                    MOX::current_screen = SCREEN_OFFICERS;
                    MOX::return_screen = SCREEN_FLEET;
                    exit_flag = 1;
                    MOX::temp_star_handle = MOX::small_ship_stack_ptr;
                }
            }

            if (input == btn_scroll_down) {
                SCROLL::Scroll_Down_One_Item(MOX::scroll_bar);
            } else if (input == btn_scroll_up) {
                SCROLL::Scroll_Up_One_Item(MOX::scroll_bar);
            }

            if (input == btn_relocate && relocate_button_mode != 2) {
                if (relocate_button_mode == 0) {
                    mouse::Set_Mouse_List(mouse_list_from, 4);
                    relocate_button_mode = 1;
                } else if (relocate_button_mode == 1) {
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                    relocate_button_mode = 0;
                    relocation_source = game::NO_STAR;
                }
            }

            if (input == btn_next_ship || input == (int16_t)0xFC16) {
                int16_t old_ptr = MOX::small_ship_stack_ptr;
                Next_Ship_Icon(world);
                if (old_ptr != MOX::small_ship_stack_ptr) {
                    reinit_scroll = true;
                    MOX::scroll_bar->thumb_center_y = -1;
                    MOX::draw_fleet_screen_to_back = 1;
                    MOX::skip_draw_ships = 1;
                    MOX::scanned_big_ship = -1;
                }
            }

            if (input == btn_prev_ship || input == (int16_t)0xFC17) {
                int16_t old_ptr = MOX::small_ship_stack_ptr;
                Previous_Ship_Icon(world);
                if (old_ptr != MOX::small_ship_stack_ptr) {
                    MOX::scanned_big_ship = -1;
                    MOX::scroll_bar->thumb_center_y = -1;
                    MOX::draw_fleet_screen_to_back = 1;
                    MOX::skip_draw_ships = 1;
                    reinit_scroll = true;
                }
            }

            if (input == support_filter_button || input == combat_filter_button) {
                if (input == support_filter_button) {
                    if (MOX::fltscrn_support_button_status == 0 && MOX::fltscrn_combat_button_status == 0) {
                        MOX::fltscrn_combat_button_status = 1;
                    }
                } else {
                    if (MOX::fltscrn_support_button_status == 0 && MOX::fltscrn_combat_button_status == 0) {
                        MOX::fltscrn_support_button_status = 1;
                    }
                }

                if (MOX::small_ship_stack_ptr >= 0 && MOX::small_ship_stack_ptr < world.ship_stacks.Count()) {
                    if (FLT2::Fltscrn_Ships_To_Be_Displayed(world, world.ship_stacks.Head(MOX::small_ship_stack_ptr)) == 0) {
                        Next_Ship_Icon(world);
                    }
                }

                redraw_skip = true;
                MOX::scroll_bar->thumb_center_y = MOX::scroll_bar->track_len_px;
                MOX::draw_fleet_screen_to_back = 1;
                MOX::skip_draw_ships = 1;
                MOX::scroll_bar->first_visible_row = -1;
                MOX::scanned_big_ship = -1;
            }

            fields::Clear_Fields();
            Add_Fleet_Screen_Fields(world, &btn_relocate, &btn_scrap, &btn_close, &btn_scroll_up, &btn_scroll_down, &btn_next_ship, &btn_prev_ship, &btn_add_officers, &btn_all_ships, &btn_scroll_field);

            if (reinit_scroll) {
                Initialize_Scroll_Bar(MOX::scroll_bar);
                reinit_scroll = false;
            }

            EVANHELP::Set_Fleet_Screen_Help_List(MOX::n_fltscrn_big_icons_added);

            if (MOX::fix_palette != 0) {
                FLT2::Fix_Palette(owner, HACCESS::Ship_Stack_Owner(world, world.ship_stacks.Head(MOX::small_ship_stack_ptr)));
            }

            if (exit_flag == 0) {
                if (MOX::small_ship_stack_ptr >= 0) {
                    MOX::n_big_icons_selected = Count_Selected_Ships(world);
                }
                if (redraw_skip) {
                    redraw_skip = false;
                } else {
                    video::Set_Page_Off();
                    Draw_Fleet_Screen(owner);
                    RUSS::Mox_Sync_Update(owner);
                }
            }

            timer::Release_Time(1);

        } while (exit_flag == 0);

        if (MOVEBOX::Fleet_Box_Selected()) {
            MOX::fleet_box_ship_stack = MOX::small_ship_stack_ptr;
            if (MOX::small_ship_stack_ptr == -1) {
                HACCESS::Clear_Fleet_Box_Selected_Ship_Status();
                MOVEBOX::Vanish_Fleet_Movement_Box();
            }
        }

        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        MOX::cur_map_scale = saved_map_scale;
        MOX::reloaded_ship_palette = 0;
    }

    int16_t Scan_Small_Ship_Icons(const game::s_game_state& world, int16_t scanned_field_id, int16_t clicked_field_id, int16_t* scanned_icon_idx, int16_t* clicked_icon_idx) {
        int16_t result = -1;
        bool found = false;

        *scanned_icon_idx = -1;
        *clicked_icon_idx = -1;

        for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
            if (found) {
                break;
            }
            if (MOX::ship_icon[i].stack_id == clicked_field_id) {
                result = 0;
                SHIPS::Overlapped_Ship_Icon_Button(world, &i, 7, 4);
                *clicked_icon_idx = i;
                MOX::small_ship_stack_ptr = HACCESS::Ship_Stack_From_Ship_Icon(world, i);
                Restore_Current_Fleet_Summary(world);

                if (MOX::old_small_ship_stack_ptr != MOX::small_ship_stack_ptr) {
                    MOX::old_small_ship_stack_ptr = -1;
                }

                found = true;
            }
        }

        if (result == -1) {
            found = false;
            for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
                if (found) {
                    break;
                }
                if (MOX::ship_icon[i].stack_id == scanned_field_id) {
                    result = 4;
                    found = true;
                    *scanned_icon_idx = i;
                }
            }
        }

        return result;
    }

    void Cancel_Star_Relocation(game::s_game& owner, game::id_star key) {
        auto& world = owner.world;
        char message[100];
        const char* format;
        const auto star = world.stars.find(key);
        if (star == world.stars.end()) return;

        format = HAROLD::H_Message(137);

        snprintf(message, sizeof(message), format, star->second.name);

        HACCESS::Clear_Star_Relocation(world, key, MOX::local_player);

        HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, message, 3);
    }

    void Star_Relocation(game::s_game& owner, game::id_star& source, int16_t star_idx) {
        auto& world = owner.world;
        const auto clicked = game::Star_Key_At_Slot(world, star_idx);
        if (clicked == game::NO_STAR) return;
        if (!world.stars.contains(source)) source = game::NO_STAR;
        if (source == game::NO_STAR) {
            if (Okay_To_Set_Relocate_Star2(owner, star_idx)) {
                source = clicked;
                mouse::Set_Mouse_List(mouse_list_to, 4);
            }
        } else {
            if (Okay_To_Set_Relocate_To_Star(owner, game::Star_Slot(world, source), star_idx)) {
                mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);

                if (clicked == source) {
                    Cancel_Star_Relocation(owner, source);
                } else {
                    HACCESS::Set_Relocation(world, source, MOX::local_player, clicked);
                }

                mouse::Set_Mouse_List(mouse_list_from, 4);
                source = game::NO_STAR;
            }
        }
    }

    void Cant_Order_Ship_Message(game::s_game& owner, const s_ship_data* ship) {
        char buffer[80];
        const char* format;

        format = HAROLD::H_Message(0x75 /* HESTR_075_S_CANNOT_RECEIVE_ORDER */);
        snprintf(buffer, sizeof(buffer), format, ship->d.name);

        HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, buffer, 0);

        fleet_screen_bad_ship_id = -1;
    }

    /** Counts selected fleet-screen ships from the current scroll position onward. */
    int16_t __cdecl N_Fltscrn_Ships_Selected() {
        int16_t selected_count = 0;
        int16_t start_index = MOX::scroll_bar->first_visible_row * MOX::big_icon_display_columns;

        for (int16_t i = start_index; i < MOX::n_fltscrn_big_icons; ++i) {
            if (MOX::fltscrn_big_icon[i].selected != 0) {
                selected_count++;
            }
        }

        return selected_count;
    }

    void Next_Ship_Icon(const game::s_game_state& world) {
        if (world.ship_stacks.Count() <= 0) {
            return;
        }

        int16_t initial_ptr = MOX::small_ship_stack_ptr;
        const auto original_owner = HACCESS::Ship_Stack_Owner(world, world.ship_stacks.Head(initial_ptr));
        const auto local_owner = factions::From_Player(MOX::local_player);
        int16_t current_ptr = initial_ptr;
        bool done = false;

        do {
            current_ptr++;
            if (world.ship_stacks.Count() <= current_ptr) {
                current_ptr = 0;
            }

            int16_t current_ship_stack = world.ship_stacks.Head(current_ptr);
            auto current_owner = HACCESS::Ship_Stack_Owner(world, current_ship_stack);

            if (current_owner == local_owner && original_owner == local_owner) {
                if (FLT2::Fltscrn_Ships_To_Be_Displayed(world, current_ship_stack) > 0) {
                    MOX::small_ship_stack_ptr = current_ptr;
                    done = true;
                }
            } else {
                current_owner = HACCESS::Ship_Stack_Owner(world, current_ship_stack);
                if (current_owner != local_owner && original_owner != local_owner) {
                    if (FLT2::Fltscrn_Ships_To_Be_Displayed(world, current_ship_stack) > 0) {
                        MOX::small_ship_stack_ptr = current_ptr;
                        done = true;
                    }
                }
            }

            if (current_ptr == initial_ptr) {
                done = true;
            }
        } while (!done);

        Restore_Current_Fleet_Summary(world);
    }

    void Previous_Ship_Icon(const game::s_game_state& world) {
        if (world.ship_stacks.Count() <= 0) {
            return;
        }

        int16_t initial_ptr = MOX::small_ship_stack_ptr;
        const auto initial_owner = HACCESS::Ship_Stack_Owner(world, world.ship_stacks.Head(initial_ptr));
        const auto local_owner = factions::From_Player(MOX::local_player);
        int16_t current_ptr = initial_ptr;
        bool found = false;

        do {
            current_ptr--;
            if (current_ptr < 0) {
                current_ptr = world.ship_stacks.Count() - 1;
            }

            int16_t ship_idx = world.ship_stacks.Head(current_ptr);
            auto owner = HACCESS::Ship_Stack_Owner(world, ship_idx);

            bool is_match = false;
            if (owner == local_owner) {
                if (local_owner == initial_owner) {
                    is_match = true;
                }
            } else {
                // Redundant call preserved from original binary behavior
                owner = HACCESS::Ship_Stack_Owner(world, ship_idx);
                if (owner != local_owner && local_owner != initial_owner) {
                    is_match = true;
                }
            }

            if (is_match) {
                if (FLT2::Fltscrn_Ships_To_Be_Displayed(world, ship_idx) > 0) {
                    MOX::small_ship_stack_ptr = current_ptr;
                    found = true;
                }
            }

            if (initial_ptr == current_ptr) {
                found = true;
            }

        } while (!found);

        Restore_Current_Fleet_Summary(world);
    }

    int16_t Count_Selected_Ships(const game::s_game_state& world) {
        int16_t selected_count = 0;
        for (int i = 0; i < MOX::n_fltscrn_big_icons; ++i) {
            const auto& icon = MOX::fltscrn_big_icon[i];
            if (!icon.selected) continue;
            const auto ship_entry = world.ships.find(icon.ship_key.get());
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->owner.code == legacy_world::Encode_Player_Slot(MOX::local_player)) ++selected_count;
        }
        return selected_count;
    }

    void __cdecl Draw_Box_Around_Scanned_Ship(int16_t icon_idx) {
        s_big_icon* icon = &MOX::fltscrn_big_icon[icon_idx];
        int16_t x = icon->screen_x;
        int16_t y = icon->screen_y;

        if (MOX::current_screen == SCREEN_FLEET) {
            animate::Draw(x - 3, y - 1, MOX::scanned_box_seg);
        } else {
            animate::Draw(x - 2, y - 2, MOX::scanned_box_seg);
        }
    }

    /**
     * Searches the ship icon array for a record matching the provided node index.
     * Returns the index of the first match found, or -1 if no match exists.
     */
    void Reload_Fleet_Screen(const game::s_game_state& world) {
        int16_t matching_officer_count = 0;

        MAINSCR::Allocate_First_Screen_Seg(5);

        MOX::fleet_background_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 0, MOX::screen_seg);
        MOX::fleet_scroll_anim_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 1, MOX::screen_seg);
        MOX::up_scroll_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 2, MOX::screen_seg);
        MOX::prev_fleet_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 3, MOX::screen_seg);
        MOX::next_fleet_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 4, MOX::screen_seg);
        MOX::down_scroll_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 5, MOX::screen_seg);
        MOX::fleet_all_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 6, MOX::screen_seg);
        MOX::relocate_fleet_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 7, MOX::screen_seg);
        MOX::scrap_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 8, MOX::screen_seg);
        FLT1::multi_button_support_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 9, MOX::screen_seg);
        FLT1::multi_button_combat_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 10, MOX::screen_seg);
        MOX::officers_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 11, MOX::screen_seg);
        MOX::fleet_return_button_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 12, MOX::screen_seg);
        MOX::dimmed_all_button_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 13, MOX::screen_seg);
        MOX::dimmed_relocate_button_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 14, MOX::screen_seg);
        MOX::dimmed_scrap_button_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 15, MOX::screen_seg);
        MOX::dimmed_officers_button_seg = farload::Far_Reload_Next(PTR_s_FLEET_LBX, 16, MOX::screen_seg);
        MOX::selected_box_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 17, MOX::screen_seg);
        MOX::scanned_box_seg = (s_animation_header*)farload::Far_Reload_Next(PTR_s_FLEET_LBX, 18, MOX::screen_seg);

        MOX::temp_officers_pict = (s_animation_header**)allocate::Allocate_Next_Block(MOX::screen_seg, MAX_LEADERS * sizeof(s_animation_header*));
        FLT1::Allocate_Fltscrn_Next_Screen_Seg();

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            const auto* leader = &world.leaders.at(i);
            if (leader->employer == MOX::local_player && leader->status == 1 && leader->type == LEADER_TYPE_SHIP) {
                MOX::temp_officers_pict[matching_officer_count] = (s_animation_header*)FLT1::Load_Fltscrn_Officer_Picture(world, i, MOX::screen_seg, 0);
                MOX::officer_id_list[matching_officer_count] = i;
                matching_officer_count++;
            }
        }

        FLT1::Reload_Small_Ship_Icons();
        FLT1::Load_Galaxy_Stars();
    }

    void* Load_Fltscrn_Officer_Picture(const game::s_game_state& world, int16_t leader_idx, void* buffer, uint8_t reload_flag) {
        int16_t entry_num = (int16_t)world.leaders.at(leader_idx).pict_num + 0x2d;

        if (reload_flag != 0) {
            return farload::Far_Reload("FLEET.LBX", entry_num, buffer);
        } else {
            return farload::Far_Reload_Next("FLEET.LBX", entry_num, buffer);
        }
    }

    void Add_Fleet_Screen_Fields(const game::s_game_state& world, int16_t* relocate_fleet_field_id, int16_t* scrap_button_field_id, int16_t* fleet_return_button_field_id, int16_t* up_scroll_button_field_id, int16_t* down_scroll_button_field_id, int16_t* next_fleet_button_field_id, int16_t* prev_fleet_button_field_id, int16_t* officers_button_field_id, int16_t* all_button_field_id, int16_t* scroll_field_id) {
        int16_t temp_field_id;

        if (MOX::n_big_icons_selected > 0 && factions::From_Player(MOX::local_player) == MOX::fltscrn_stack_owner && FLT1::relocate_button_mode != 1) {
            MOX::add_scrap_button = 1;
            *scrap_button_field_id = fields::Add_Button_Field(549, 380, "", MOX::scrap_button_seg, "S", 40);
        } else {
            MOX::add_scrap_button = 0;
            *scrap_button_field_id = -1000;
        }

        if (MOX::n_fltscrn_big_icons > 0 && factions::From_Player(MOX::local_player) == MOX::fltscrn_stack_owner && FLT1::relocate_button_mode != 1) {
            MOX::add_all_button = 1;
            *all_button_field_id = fields::Add_Button_Field(348, 380, "", MOX::fleet_all_button_seg, "A", 40);
        } else {
            MOX::add_all_button = 0;
            *all_button_field_id = -1000;
        }

        *fleet_return_button_field_id = fields::Add_Button_Field(
            556, 430, "", MOX::fleet_return_button_seg, "\x1b", /* ESC control byte, not a printable space. */
            40);

        *up_scroll_button_field_id = -1000;
        *down_scroll_button_field_id = -1000;
        *prev_fleet_button_field_id = -1000;
        *next_fleet_button_field_id = -1000;

        if (MOX::n_fltscrn_big_icons > 20) {
            *up_scroll_button_field_id = fields::Add_Button_Field(606, 59, "", MOX::up_scroll_button_seg, "-", 40);
            *down_scroll_button_field_id = fields::Add_Button_Field(605, 325, "", MOX::down_scroll_button_seg, "+", 40);
        }
        *prev_fleet_button_field_id = fields::Add_Button_Field(19, 249, "", MOX::prev_fleet_button_seg, ",", 40);
        *next_fleet_button_field_id = fields::Add_Button_Field(283, 249, "", MOX::next_fleet_button_seg, ".", 40);

        MOX::scroll_bar->dn_btn = *down_scroll_button_field_id;
        MOX::scroll_bar->up_btn = *up_scroll_button_field_id;

        if (FLT1::relocate_button_mode == 2) {
            FLT1::relocate_button_mode = 2;
            *relocate_fleet_field_id = 0;
        } else {
            int h = animate::Get_Height(MOX::relocate_fleet_button_seg);
            int w = animate::Get_Width(MOX::relocate_fleet_button_seg);
            *relocate_fleet_field_id = fields::Add_Hidden_Field(441, 380, w + 441, h + 380, "R", 41);
        }

        bool has_officer = FLT1::At_Least_One_Officer(world, MOX::local_player);
        if (has_officer) {
            *officers_button_field_id = fields::Add_Button_Field(342, 430, "", MOX::officers_button_seg, "L", 40);
            MOX::add_officers_button = 1;
        } else {
            int h = animate::Get_Height(MOX::officers_button_seg);
            int w = animate::Get_Width(MOX::officers_button_seg);
            *officers_button_field_id = fields::Add_Hidden_Field(342, 430, w + 342, h + 430, "", 41);
            MOX::add_officers_button = 0;
        }

        FLT2::Add_Fltscrn_Small_Icon_Fields(world);

        if (MOX::small_ship_stack_ptr > -1) {
            FLT2::Fleet_Screen_Big_Icon_Fields(world, scroll_field_id, 605, 86, 14, 234);
            MOX::scroll_bar->total_rows = MOX::n_fltscrn_rows;
        }

        MOVEBOX::Add_Galaxy_Map_Fields_2(world, 15, 52, 305, 182, 0, 0, 0, 0, 1, &temp_field_id, MOX::galaxy_map_star_field, &MOX::galaxy_map_grid_field);

        MAINSCR::debug_field = fields::Add_Hidden_Field(0, 470, 10, 479, "", 41);

        FLT1::support_filter_button = fields::Add_Radio_Button_Field(425, 435, "", (s_animation_header*)FLT1::multi_button_support_seg, &MOX::fltscrn_support_button_status, "U", 41);
        FLT1::combat_filter_button = fields::Add_Radio_Button_Field(487, 435, "", (s_animation_header*)FLT1::multi_button_combat_seg, &MOX::fltscrn_combat_button_status, "C", 41);

        fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
    }

    void __cdecl Reload_Small_Ship_Icons() {
        int16_t entry_idx = 19;

        allocate::Get_Remaining_Block_Space(MOX::screen_seg);

        for (int i = 0; i < MAX_PLAYERS; ++i) {
            int16_t current_entry = entry_idx++;

            MOX::fltscrn_small_ship_icon_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                "FLEET.LBX",
                (int)current_entry,
                MOX::screen_seg);

            MOX::fltscrn_flashing_ship_pict_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                "FLEET.LBX",
                (int)current_entry,
                MOX::screen_seg);
        }

        for (int i = 0; i < 7; ++i) {
            int16_t current_entry = entry_idx++;

            MOX::fltscrn_monster_ship_icon[i] = (s_animation_header*)farload::Far_Reload_Next(
                "FLEET.LBX",
                (int)current_entry,
                MOX::screen_seg);

            MOX::fltscrn_flashing_monster_ship_icon[i] = (s_animation_header*)farload::Far_Reload_Next(
                "FLEET.LBX",
                (int)current_entry,
                MOX::screen_seg);
        }

        allocate::Get_Remaining_Block_Space(MOX::screen_seg);
    }

    /**
     * @brief Checks if the given player has at least one officer (leader) assigned.
     *
     * Iterates through the global leaders array to find any leader that belongs
     * to the given player and has an active status (status >= 0).
     *
     * @return true if at least one active officer is found, false otherwise.
     */
    bool At_Least_One_Officer(const game::s_game_state& world, game::id_player player) {
        if (player.id >= MAX_PLAYERS) return false;

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            const auto& leader = world.leaders.at(i);
            if (leader.employer == player && leader.status >= 0) {
                return true;
            }
        }
        return false;
    }

    /** Loads the animated galaxy-star assets used by the fleet screen. */
    void __cdecl Load_Galaxy_Stars(void) {
        int lbx_entry = 0x22 /* 34 */;

        for (int i = 0; i < 11; ++i) {
            MOX::fleet_galaxy_star_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                "FLEET.LBX",
                lbx_entry++,
                MOX::screen_seg);
        }
    }

    void Draw_Fltscrn_Relocation_Lines(const game::s_game_state& world, int16_t screen_id) {
        s_colors colors;
        int16_t map_left;
        int16_t view_y;
        int16_t view_x;
        int16_t zoom;
        int16_t x1, y1;
        int16_t x2, y2;

        colors.colors[0] = 6;
        colors.colors[1] = 7;
        colors.colors[2] = 7;
        colors.colors[3] = 8;
        colors.colors[4] = 8;
        colors.colors[5] = 9;
        colors.colors[6] = 9;
        colors.colors[7] = 10;

        if (screen_id == SCREEN_FLEET) {
            map_left = 52 /* 0x34 */;
            view_y = 15 /* 0x0F */;
            view_x = 305 /* 0x131 */;
            zoom = 182 /* 0xB6 */;
        } else {
            map_left = 235 /* 0xEB */;
            view_y = 306 /* 0x132 */;
            view_x = 318 /* 0x13E */;
            zoom = 169 /* 0xA9 */;
        }

        for (int16_t star_idx = 0; star_idx < std::ssize(world.stars); ++star_idx) {
            const auto destination = HACCESS::Relocation(world, game::Star_Key_At_Slot(world, star_idx), MOX::local_player);
            const auto relocation_target_idx = game::Star_Slot(world, destination);
            if (relocation_target_idx >= 0) {

                MOVEBOX::Get_Galaxy_Map_Star_XY(world, star_idx, view_y, map_left, view_x, zoom, 0, 0, 1, &x1, &y1);
                MOVEBOX::Get_Galaxy_Map_Star_XY(world, relocation_target_idx, view_y, map_left, view_x, zoom, 0, 0, 1, &x2, &y2);

                SHIPS::Draw_Ship_Destination_Line(x2 + 3, y2 + 3, x1, y1, &colors);
            }
        }
    }

    /** Validates a relocation-source selection and restores the source cursor set. */
    uint8_t Okay_To_Set_Relocate_Star2(game::s_game& owner, int16_t star_idx) {
        uint8_t result;

        result = FLT1::Okay_To_Set_Relocate_Star(owner, star_idx, 0);
        mouse::Set_Mouse_List(FLT1::mouse_list_from, 4);

        return result;
    }

    void __cdecl Set_Fltscrn_Big_Icons(int16_t select_flag) {
        if (select_flag != 0) {
            if (MOX::n_fltscrn_big_icons > 0) {
                for (int16_t i = 0; i < MOX::n_fltscrn_big_icons; ++i) {
                    MOX::fltscrn_big_icon[i].selected = 1;
                }
            }
        } else {
            if (MOX::n_fltscrn_big_icons > 0) {
                for (int16_t i = 0; i < MOX::n_fltscrn_big_icons; ++i) {
                    MOX::fltscrn_big_icon[i].selected = 0;
                }
            }
        }
    }

    uint8_t Okay_To_Set_Relocate_To_Star(game::s_game& owner, int16_t src_star_idx, int16_t dst_star_idx) {
        auto& world = owner.world;
        uint8_t result;
        char message[100];
        const char* fmt;

        result = FLT1::Okay_To_Set_Relocate_Star(owner, dst_star_idx, 1);
        mouse::Set_Mouse_List(FLT1::mouse_list_to, 4);

        if (result != 0) {
            if (struct_::Test_Bit_Field(world.stars.at(game::Star_Key_At_Slot(world, src_star_idx)).black_hole_blocks, dst_star_idx) != 0) {
                fmt = HAROLD::H_Message(0x82 /* 130 */);
                snprintf(message, sizeof(message), fmt, world.stars.at(game::Star_Key_At_Slot(world, src_star_idx)).name, world.stars.at(game::Star_Key_At_Slot(world, dst_star_idx)).name);

                result = 0;
                HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, message, 3);
            }
        }

        return result;
    }

    bool Okay_To_Set_Relocate_Star(game::s_game& owner, int16_t star_idx, uint8_t prompt_flag) {
        auto& world = owner.world;
        int16_t guarded_by_race = 0;
        char msg_buf[80];
        char race_name_buf[20];
        char sprintf_buf[120];

        msg_buf[0] = '\0';
        bool ok_to_relocate = true;

        const auto* star = &world.stars.at(game::Star_Key_At_Slot(world, star_idx));

        if (star->spectral_class == STAR_CLASS_BLACK_HOLE) {
            ok_to_relocate = false;
            if (prompt_flag == 0) {
                strlcpy(msg_buf, HAROLD::H_Message(0x84), sizeof(msg_buf));
            } else {
                strlcpy(msg_buf, HAROLD::H_Message(0x83), sizeof(msg_buf));
            }
        } else {
            if (HAROLD::Player_Has_Visited(world, MOX::local_player, star_idx)) {
                if (HAROLD::Star_Guarded_By_Monster(world, star_idx, &guarded_by_race)) {
                    HACCESS::Race_Name(world, game::owner_slot{static_cast<int>(guarded_by_race)}, race_name_buf, sizeof(race_name_buf));
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);

                    if (prompt_flag != 0) {
                        snprintf(sprintf_buf, sizeof(sprintf_buf), HAROLD::H_Message(0x87), star->name, race_name_buf);
                        ok_to_relocate = (bool)HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, sprintf_buf, 1);
                    } else {
                        ok_to_relocate = false;
                    }
                } else {
                    if (prompt_flag == 0 && !HACCESS::Player_Has_Colony_In_System(world, MOX::local_player, game::Star_Key_At_Slot(world, star_idx))) {
                        snprintf(msg_buf, sizeof(msg_buf), HAROLD::H_Message(0x88), star->name);
                        ok_to_relocate = false;
                    }
                }
            } else {
                ok_to_relocate = false;
                if (prompt_flag == 0) {
                    strlcpy(msg_buf, HAROLD::H_Message(0x86), sizeof(msg_buf));
                } else {
                    strlcpy(msg_buf, HAROLD::H_Message(0x85), sizeof(msg_buf));
                }
            }
        }

        if (!ok_to_relocate && msg_buf[0] != '\0') {
            HAROLD::User_Box(owner, &MOX::draw_fleet_screen_to_back, msg_buf, 3);
        }

        return ok_to_relocate;
    }
} // namespace FLT1
