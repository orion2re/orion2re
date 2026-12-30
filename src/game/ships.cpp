#include "pch.h"
#include "fleet_movement.h"
#include "legacy_ids.h"
#include "ship_ids.h"
#include "ship_location_queries.h"

namespace SHIPS {

    void Set_Ship_Icon_XYs(const game::s_game_state& world) {
        int16_t ship_idx = MOX::ship_icon_count - 1;

        if (ship_idx >= 0) {
            do {
                int16_t x;
                int16_t y;

                SHIPS::Get_Ship_Icon_Coords(world, ship_idx, &x, &y);

                MOX::ship_icon[ship_idx].x = x;
                MOX::ship_icon[ship_idx].y = y;

                ship_idx--;
            } while (ship_idx >= 0);
        }
    }

    s_nonplayer_placement Live_Nonplayer_Placement() {
        return {MOX::max_map_scale, MOX::star_width, MOX::star_height};
    }

    static int16_t Set_Nonplayer_Ship_Destination(game::s_game_state& state, game::s_star_destination target,
        game::id_ship key, uint8_t is_moving);

    game::id_ship Build_Nonplayer_Ship(int16_t type, int16_t system_idx, uint8_t owner) {
        auto& state = game::current_state;
        return Build_Nonplayer_Ship(state, type, game::Destination_At_Row(state, system_idx), owner, Live_Nonplayer_Placement());
    }

    game::id_ship Build_Nonplayer_Ship(game::s_game_state& state, int16_t type,
        game::s_star_destination destination, uint8_t owner, const s_nonplayer_placement& placement) {
        s_ship_design design;

        switch (type) {
            case NONPLAYER_SHIP_TYPE_GUARDIAN:
                INITSHIP::Load_Guardian_Ship_Design(&design);
                break;
            case NONPLAYER_SHIP_TYPE_AMOEBA:
                INITSHIP::Load_Amoeba_Ship_Design(&design, owner);
                break;
            case NONPLAYER_SHIP_TYPE_CRYSTAL:
                INITSHIP::Load_Crystal_Ship_Design(&design, owner);
                break;
            case NONPLAYER_SHIP_TYPE_DRAGON:
                INITSHIP::Load_Dragon_Ship_Design(&design, owner);
                break;
            case NONPLAYER_SHIP_TYPE_EEL:
                INITSHIP::Load_Eel_Ship_Design(&design, owner);
                break;
            case NONPLAYER_SHIP_TYPE_HYDRA:
                INITSHIP::Load_Hydra_Ship_Design(&design, owner);
                break;
            default:
                return game::NO_SHIP;
        }

        const auto key = Set_Nonplayer_Ship_XY(state, destination, type, &design, owner, placement);

        if (key != game::NO_SHIP) {
            Set_Nonplayer_Ship_Destination(state, destination, key, owner);
        }

        return key;
    }

    int16_t Set_Nonplayer_Ship_Destination(int16_t star_idx, game::id_ship key, uint8_t is_moving) {
        auto& state = game::current_state;
        return Set_Nonplayer_Ship_Destination(state, game::Destination_At_Row(state, star_idx), key, is_moving);
    }

    static int16_t Set_Nonplayer_Ship_Destination(game::s_game_state& state, game::s_star_destination target,
        game::id_ship key, uint8_t is_moving) {
        const auto ship_entry = state.ships.find(key);
        auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;
        if (!ship) return -1;
        const auto star_idx = game::Destination_Row(state, target);
        if (star_idx < 0) return -1;
        const auto& destination = game::Destination_Record_At_Row(state, star_idx);
        const auto target_x = destination.x, target_y = destination.y;
        const auto position = ships::Location_At(
            is_moving ? game::e_ship_location::in_flight : game::e_ship_location::at_star, target);

        if (is_moving != 0) {
            const game::id_ship ship_list[] = {key};
            s_ship_move_info move_info{};
            SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, target, &move_info);

            if (move_info.moving != 0) {
                SHIPMOVE::Order_Fleet_Move(state, ship_list, target, &move_info);
            } else if (&state == &game::current_state) {
                RUSS::PFMT(0, 1, "Monster (ship id: %u) cannot move to %s (%d)!", key.id, destination.name, star_idx);
                key::Wait_For_Key();
                ship = [&] { const auto entry = state.ships.find(key); return entry == state.ships.end() ? nullptr : &entry->second; }();
                if (!ship) return -1;
            }
        }
        ship->status = is_moving ? 1 : 0;
        ship->position.Set(position);
        return GEO::Parsecs_Between_Points(target_x, target_y, ship->x, ship->y);
    }

    game::id_ship Set_Nonplayer_Ship_XY(int16_t system_idx, int16_t type, const s_ship_design* design, uint8_t randomize_xy) {
        auto& state = game::current_state;
        return Set_Nonplayer_Ship_XY(state, game::Destination_At_Row(state, system_idx), type, design,
            randomize_xy, Live_Nonplayer_Placement());
    }

    game::id_ship Set_Nonplayer_Ship_XY(game::s_game_state& state, game::s_star_destination target,
        int16_t type, const s_ship_design* design, uint8_t randomize_xy, const s_nonplayer_placement& placement) {
        const auto row = game::Destination_Row(state, target);
        if (row < 0 || (randomize_xy != 0 && placement.map_scale <= 0)) return game::NO_SHIP;
        const auto& destination = game::Destination_Record_At_Row(state, row);
        int16_t final_x_upscaled;
        int16_t final_y_upscaled;

        if (randomize_xy == 0) {
            final_x_upscaled = destination.x;
            final_y_upscaled = destination.y;
        } else {
            // Use the full-map projection, not the player's zoom: boundary
            // choices and offset rolls must advance the same gameplay RNG stream.
            const int32_t map_scale = placement.map_scale;
            int16_t scaled_offset = (int16_t)(30 * 10 / map_scale);
            int16_t random_iters = (int16_t)game_random::Random(state, 5);
            int16_t star_x_scaled = (int16_t)((int32_t)destination.x * 10 / map_scale);
            int16_t star_y_scaled = (int16_t)((int32_t)destination.y * 10 / map_scale);

            int16_t base_dist = (random_iters + 1) * scaled_offset + 10;
            int16_t dir_x = 0;
            int16_t dir_y = 0;

            bool x_less_than_max = (star_x_scaled + base_dist) < 526;
            bool x_greater_than_min = (star_x_scaled - base_dist) > 21;
            bool y_less_than_max = (star_y_scaled + base_dist) < 420;
            bool y_greater_than_min = (star_y_scaled - base_dist) > 21;

            if (x_less_than_max) {
                if (x_greater_than_min) {
                    dir_x = (game_random::Random(state, 2) == 1) ? -1 : 1;
                } else {
                    dir_x = 1;
                }
            } else if (x_greater_than_min) {
                dir_x = -1;
            }

            if (y_less_than_max) {
                if (y_greater_than_min) {
                    dir_y = (game_random::Random(state, 2) == 1) ? -1 : 1;
                } else {
                    dir_y = 1;
                }
            } else if (y_greater_than_min) {
                dir_y = -1;
            }

            int16_t dx = scaled_offset * dir_x;
            int16_t dy = scaled_offset * dir_y;

            if (random_iters > 0) {
                for (int i = 0; i < random_iters; ++i) {
                    dx += (int16_t)game_random::Random(state, scaled_offset) * dir_x;
                    dy += (int16_t)game_random::Random(state, scaled_offset) * dir_y;
                }
            }

            int16_t final_x_scaled = star_x_scaled + dx;
            int16_t final_y_scaled = star_y_scaled + dy;

            int16_t star_width_half = placement.star_width / 2;
            if (final_x_scaled < star_width_half + 22) {
                final_x_scaled = star_width_half + 22;
            } else {
                int16_t scaled_map_max_x = (int16_t)((int32_t)state.geometry.max_x * 10 / map_scale);
                if (final_x_scaled > (scaled_map_max_x - star_width_half)) {
                    final_x_scaled = scaled_map_max_x - star_width_half;
                }
            }

            int16_t star_height_half = placement.star_height / 2;
            if (final_y_scaled < star_height_half + 22) {
                final_y_scaled = star_height_half + 22;
            } else {
                int16_t scaled_map_max_y = (int16_t)((int32_t)state.geometry.max_y * 10 / map_scale);
                if (final_y_scaled > (scaled_map_max_y - (int16_t)placement.star_height)) {
                    final_y_scaled = scaled_map_max_y - placement.star_height;
                }
            }

            final_x_upscaled = (int16_t)(final_x_scaled * map_scale / 10);
            final_y_upscaled = (int16_t)(final_y_scaled * map_scale / 10);
        }

        return SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{type}, design, final_x_upscaled, final_y_upscaled);
    }

    void Get_Ship_Icon_Coords(const game::s_game_state& world, int16_t ship_icon_idx, int16_t* x, int16_t* y) {
        HACCESS::Ship_Icon_Star_Id(world, ship_icon_idx);

        int16_t node_idx = MOX::ship_icon[ship_icon_idx].node_idx;
        int16_t actual_ship_idx = MOX::ship_node[node_idx].ship_idx;
        const auto* ship = &ship_slots::At(world, actual_ship_idx);

        int16_t star_id = HAROLD::XY_To_Star_Id(world, ship->x, ship->y);

        if (ship->status == 1 /* STATUS_IN_TRANSIT */) {
            Get_Ship_Icon_Coords_In_Space(world, ship_icon_idx, x, y);
            return;
        }

        int16_t ox1, oy1, ox2, oy2;
        int16_t ox_arr[4], oy_arr[4];

        Get_XYs_For_Orbiting_Ships(world, star_id, ship->owner, &ox1, &oy1, &ox2, &oy2, ox_arr, oy_arr);
        int16_t slot = MOX::ship_icon[ship_icon_idx].stack_slot;

        switch (slot) {
            case 0:
                *x = ox1;
                *y = oy1;
                break;

            case 1:
                *x = ox2;
                *y = oy2;
                if (factions::Legacy_Code(ship->owner) > 9 && (MOX::cur_map_scale == 10 || MOX::cur_map_scale == 15)) {
                    *x -= 2;
                }
                break;

            case 2:
            case 3:
            case 4: {
                int idx = slot - 2;
                if (idx > 2) {
                    idx = 2;
                }
                *x = ox_arr[idx];
                *y = oy_arr[idx];
                break;
            }

            case 5:
                *x = HAROLD::Get_Scaled_Value(ship->x);
                *y = HAROLD::Get_Scaled_Value(ship->y);
                break;

            default:
                break;
        }
    }

    void __cdecl Draw_Directional_Multi_Colored_Line(int16_t x1, int16_t y1, int16_t x2, int16_t y2, s_colors* colors, int16_t phase) {
        int32_t inv_phase = 7 - phase;
        if (inv_phase <= 0) {
            inv_phase = 0;
        }

        if (x1 < x2) {
            if (y1 <= y2) {
                line::Multi_Colored_Line(x1, y1, x2, y2, colors, inv_phase);
                return;
            }
            s_colors reversed_colors;
            for (int i = 0; i < 8; ++i) {
                reversed_colors.colors[7 - i] = colors->colors[i];
            }
            line::Multi_Colored_Line(x1, y1, x2, y2, &reversed_colors, phase);
            return;
        }

        if (y1 < y2) {
            line::Multi_Colored_Line(x1, y1, x2, y2, colors, inv_phase);
            return;
        }

        s_colors reversed_colors;
        for (int i = 0; i < 8; ++i) {
            reversed_colors.colors[7 - i] = colors->colors[i];
        }
        line::Multi_Colored_Line(x1, y1, x2, y2, &reversed_colors, phase);
    }

    void Get_XYs_For_Orbiting_Ships(const game::s_game_state& world, int16_t star_idx, game::owner_slot owner, int16_t* out_x1, int16_t* out_y1, int16_t* out_x2, int16_t* out_y2, int16_t* out_arr_x, int16_t* out_arr_y) {
        s_animation_header* anim = SHIPS::Get_Ship_Icon_Pict_Seg(world, owner, 0);
        int16_t width = animate::Get_Width(anim);
        animate::Get_Height(anim); // Result ignored by original code

        int16_t zoom_level = HAROLD::Map_Scale_To_Zoom_Level();

        int16_t star_x, star_y;
        MAINSCR::Get_Star_Draw_Coords(world, star_idx, &star_x, &star_y);

        int16_t star_size = HAROLD::Map_Scale_Star_Size_To_Zoom_Level(world, star_idx);

        int16_t zoom_offset = 1 - zoom_level;
        int16_t diff_11_minus_zoom = 11 - zoom_level;

        // Coordinates adjusted by star size and zoom level
        int16_t local_x = star_x - (star_size / 2);
        int16_t local_y = star_y - (star_size / 2);
        int16_t half_width = width / 2;

        *out_x1 = zoom_offset - half_width + local_x + star_size;
        *out_y1 = local_y + zoom_offset - 1;

        *out_x2 = local_x - half_width - zoom_offset + 2;
        *out_y2 = local_y + zoom_offset - 2;

        int16_t x_ref = *out_x2 - 1;
        int16_t y_ref = *out_y2;

        out_arr_x[0] = x_ref;
        out_arr_y[0] = y_ref + diff_11_minus_zoom;

        out_arr_x[1] = x_ref;
        out_arr_y[1] = y_ref + 2 * diff_11_minus_zoom;

        out_arr_x[2] = x_ref;
        out_arr_y[2] = y_ref + 3 * diff_11_minus_zoom;
    }

    void __cdecl Get_Ship_Icon_Dimensions(int16_t zoom_level, uint8_t* width, uint8_t* height) {
        s_animation_header* anim;

        anim = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", (int)zoom_level + 0xCD, MOX::global_cache_seg);

        *width = (uint8_t)animate::Get_Width(anim);
        *height = (uint8_t)animate::Get_Height(anim);
    }

    s_animation_header* __cdecl Get_Ship_Icon_Pict_Seg(game::owner_slot owner, uint8_t is_highlighted) {
        return Get_Ship_Icon_Pict_Seg(game::current_state, owner, is_highlighted);
    }

    s_animation_header* Get_Ship_Icon_Pict_Seg(const game::s_game_state& world, game::owner_slot owner, uint8_t is_highlighted) {
        const auto ship_type_idx = owner.code;
        int16_t zoom_level = HAROLD::Map_Scale_To_Zoom_Level();
        int16_t inverted_zoom = 1;

        // Map zoom level (0-3) to inverted index (3-0)
        if (zoom_level == 3) {
            inverted_zoom = 0;
        } else if (zoom_level == 2) {
            inverted_zoom = 1;
        } else if (zoom_level == 1) {
            inverted_zoom = 2;
        } else if (zoom_level == 0) {
            inverted_zoom = 3;
        }

        if (const auto player = factions::Player(owner); player != game::NO_PLAYER) {
            uint8_t color = world.players[player.id].color;
            // Assembly contains a redundant call here
            HAROLD::Map_Scale_To_Zoom_Level();

            int index = (int)inverted_zoom + (int)color * 4;

            if (is_highlighted != 0) {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", index + 205 /* 0xcd */, MOX::global_cache_seg);
                MOX::hl_ship_icon_seg[index] = seg;
                return seg;
            } else {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", index + 205 /* 0xcd */, MOX::global_cache_seg);
                MOX::ship_icon_seg[index] = seg;
                return seg;
            }
        }

        if (ship_type_idx == MAX_PLAYERS) {
            // Monster ship uses the inverted zoom index directly
            if (is_highlighted != 0) {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", (int)inverted_zoom + 237 /* 0xed */, MOX::global_cache_seg);
                MOX::hl_monster_ship_icon_seg[inverted_zoom] = seg;
                return seg;
            } else {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", (int)inverted_zoom + 237 /* 0xed */, MOX::global_cache_seg);
                MOX::monster_ship_seg[inverted_zoom] = seg;
                return seg;
            }
        }

        if (ship_type_idx >= 9 && ship_type_idx <= 14) {
            // Antaran ships use the raw zoom level (0-3)
            int antaran_idx = (int)ship_type_idx - 9;
            int index = (int)zoom_level + antaran_idx * 4;

            if (is_highlighted != 0) {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", index + 241 /* 0xf1 */, MOX::global_cache_seg);
                MOX::hl_antaran_ship_icon_seg[index] = seg;
                return seg;
            } else {
                s_animation_header* seg = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", index + 241 /* 0xf1 */, MOX::global_cache_seg);
                MOX::antaran_ship_icons[index] = seg;
                return seg;
            }
        }

        return nullptr;
    }

    bool __cdecl Enemy_Ship_Heading_Toward_Our_Colony(int16_t node_idx) {
        bool result = false;
        int16_t ship_idx = MOX::ship_node[node_idx].ship_idx;

        if (HACCESS::Ship_Owner(ship_idx) != factions::From_Player(MOX::local_player)) {
            s_ship_data* ship = &ship_slots::At(game::current_state, ship_idx);

            if (ship->status != 0) {
                int16_t star_idx = game::Ship_Target_Row(game::current_state, ship->position);

                if (HAROLD::Player_Has_Colony(MOX::local_player, star_idx)) {
                    result = true;
                } else if (HAROLD::Star_Has_Outpost(star_idx)) {
                    result = true;
                }
            }
        }

        return result;
    }

    void __cdecl Do_Ship_Destination_Lines() {
        for (int16_t i = MOX::ship_icon_count - 1; i >= 0; --i) {
            int16_t ship_id = HACCESS::Ship_Icon_Ship_Id(i);
            int16_t node_idx = MOX::ship_icon[i].node_idx;
            int16_t owner = HACCESS::Ship_Owner(ship_id).code;
            bool is_not_player_ship = (owner != MOX::Legacy_Local_Player_Slot());

            bool is_player_ship_moving = false;
            if (owner == MOX::Legacy_Local_Player_Slot()) {
                int16_t abs_loc = game::Ship_Target_Row(game::current_state, ship_slots::At(game::current_state, ship_id).position);
                if (abs_loc != game::ANTARES_POSITION) {
                    is_player_ship_moving = true;
                }
            }

            bool show_enemy_move = false;
            if (is_not_player_ship && ship_slots::At(game::current_state, ship_id).status != 0) {
                if (MOX::settings.enemy_moves != 0 ||
                    Enemy_Ship_Heading_Toward_Our_Colony(node_idx)) {
                    show_enemy_move = true;
                }
            }

            bool is_selected = false;
            if (MOVEBOX::Moveable_Box_Selected(2) != 0) {
                if (HACCESS::Node_Ptr_From_Ship_Stack(MOX::fleet_box_ship_stack) == node_idx) {
                    is_selected = true;
                }
            }

            if (is_player_ship_moving || show_enemy_move || is_selected) {
                const auto& position = ship_slots::At(game::current_state, ship_id).position;
                if (position.kind == game::e_ship_location::in_flight || position.kind == game::e_ship_location::in_wormhole) {
                    const auto abs_loc = game::Ship_Target_Row(game::current_state, position);
                    if (abs_loc >= 0 && abs_loc != game::ANTARES_POSITION) {
                        int16_t star_x, star_y;
                        int16_t ship_x, ship_y;

                        MAINSCR::Get_Star_Draw_Coords(abs_loc, &star_x, &star_y);
                        SHIPS::Get_Ship_Icon_Coords(game::current_state, i, &ship_x, &ship_y);

                        s_colors* colors;
                        if (show_enemy_move || is_not_player_ship) {
                            colors = &MAINSCR::ship_direction_line_red_colors;
                        } else {
                            colors = &MAINSCR::ship_direction_line_green_colors;
                        }

                        SHIPS::Draw_Ship_Destination_Line(star_x, star_y, ship_x, ship_y, colors);

                        if (position.kind == game::e_ship_location::in_flight) {
                            int16_t zoom = HAROLD::Map_Scale_To_Zoom_Level();
                            SHIPS::Print_Eta_On_Ship_Icon(node_idx, zoom, ship_x, ship_y);
                        }
                    }
                }
            }
        }
    }

    void __cdecl Print_Eta_On_Ship_Icon(int16_t node_idx, int16_t style_toggle, int16_t x_offset, int16_t y_offset) {
        int16_t ship_idx;
        s_animation_header* pict_seg;
        int16_t width;
        int16_t height;
        s_colors colors;
        char buffer[80];
        const char* format;
        uint32_t turns_left;

        ship_idx = MOX::ship_node[node_idx].ship_idx;
        const auto owner = HACCESS::Ship_Stack_Owner(node_idx);
        pict_seg = SHIPS::Get_Ship_Icon_Pict_Seg(owner, 0);

        width = animate::Get_Width(pict_seg);
        height = animate::Get_Height(pict_seg);

        HAROLD::Set_Player_Font_Style(owner, 0);
        fonts::Get_Colors(&colors);

        // If style_toggle is 0 or 1, use font style 1, otherwise use 0
        fonts::Set_Font_Style(style_toggle <= 1 ? 1 : 0, &colors);

        turns_left = (uint8_t)ship_slots::At(game::current_state, ship_idx).turns_left;
        format = HAROLD::H_Message(307 /* HESTR_133_ETA_D */);

        snprintf(buffer, sizeof(buffer), format, turns_left);

        fonts::Print_Right(width + x_offset, height + y_offset, buffer);
    }

    void Get_Ship_Icon_Coords_In_Space(const game::s_game_state& world, int16_t ship_icon_idx, int16_t* x, int16_t* y) {
        int16_t ship_id = HACCESS::Ship_Icon_Ship_Id(ship_icon_idx);
        int16_t zoom_level = HAROLD::Map_Scale_To_Zoom_Level();

        uint8_t* width_ptr = &MOX::ship_icon_width[zoom_level];
        uint8_t* height_ptr = &MOX::ship_icon_height[zoom_level];

        SHIPS::Get_Ship_Icon_Dimensions(zoom_level, width_ptr, height_ptr);
        const auto* ship = &ship_slots::At(world, ship_id);

        int16_t base_x = ship->x - MOX::cur_map_x;
        int16_t scaled_x = HAROLD::Get_Scaled_Value(base_x);
        // icon_width is shifted right by 1 to center the icon (division by 2)
        *x = (scaled_x - (int16_t)(*width_ptr >> 1)) + 21 /* 0x15 */;

        int16_t base_y = ship->y - MOX::cur_map_y;
        int16_t scaled_y = HAROLD::Get_Scaled_Value(base_y);
        // icon_height is shifted right by 1 to center the icon (division by 2)
        *y = (scaled_y - (int16_t)(*height_ptr >> 1)) + 21 /* 0x15 */;
    }

    void __cdecl Draw_Ship_Destination_Line(int16_t x1, int16_t y1, int16_t x2, int16_t y2, s_colors* colors) {
        int16_t zoom_level = HAROLD::Map_Scale_To_Zoom_Level();
        int zoom_index = 3 - (int)zoom_level;
        if (zoom_index <= 0) {
            zoom_index = 0;
        }

        int16_t target_x;
        int16_t target_y;

        // Check if current screen is Galaxy (0), System (12/0x0C), or Special (39/0x27)
        if (MOX::current_screen == SCREEN_MAIN || MOX::current_screen == SCREEN_REPORTS || MOX::current_screen == SCREEN_MAIN_NEXT_TURN) {
            SHIPS::Get_Ship_Icon_Dimensions((int16_t)zoom_index, &MOX::ship_icon_width[zoom_index], &MOX::ship_icon_height[zoom_index]);

            // Adjust destination to the center of the ship icon
            target_x = x2 + (int16_t)((uint8_t)MOX::ship_icon_width[zoom_index] >> 1);
            target_y = y2 + (int16_t)((uint8_t)MOX::ship_icon_height[zoom_index] >> 1);
        } else {
            // Default fixed offset for other screens
            target_x = x2 + 4;
            target_y = y2 + 4;
        }

        SHIPS::Draw_Directional_Multi_Colored_Line(
            target_x,
            target_y,
            x1,
            y1,
            colors,
            MOX::multi_colored_line_start);
    }

    int16_t __cdecl Overlapped_Ship_Icon_Button(int16_t* in_out_ship_icon_idx, int16_t threshold_x, int16_t threshold_y) {
        int16_t current_idx = *in_out_ship_icon_idx;
        int16_t result = 0;

        int diff_x = abs((int)MOX::icon_overlay_x - (int)MOX::ship_icon[current_idx].x);
        int diff_y = abs((int)MOX::icon_overlay_y - (int)MOX::ship_icon[current_idx].y);

        if (diff_x > (int)threshold_x || diff_y > (int)threshold_y) {
            MOX::icon_overlay_x = MOX::ship_icon[current_idx].x;
            MOX::icon_overlay_y = MOX::ship_icon[current_idx].y;
            result = 0;
        } else {
            int16_t overlap_indices[50];
            int16_t num_overlaps = 0;
            int16_t stop_searching = 0;

            struct_::Set_Memory(overlap_indices, sizeof(overlap_indices), 0);

            HACCESS::Ship_Icon_Star_Id(current_idx);

            for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
                if (stop_searching != 0) {
                    break;
                }

                int d_x = abs((int)MOX::ship_icon[i].x - (int)MOX::ship_icon[current_idx].x);
                int d_y = abs((int)MOX::ship_icon[i].y - (int)MOX::ship_icon[current_idx].y);

                if (d_x < (int)threshold_x && d_y < (int)threshold_y) {
                    overlap_indices[num_overlaps] = i;
                    num_overlaps++;

                    if (num_overlaps >= 50) {
                        stop_searching = 1;
                    }
                }
            }

            if (num_overlaps > 0) {
                for (int16_t j = 0; j < num_overlaps - 1; ++j) {
                    int16_t idx1 = overlap_indices[j];
                    int16_t idx2 = overlap_indices[j + 1];

                    struct_::Swap_Structure(&MOX::ship_icon[idx1], &MOX::ship_icon[idx2], sizeof(s_ship_icon));

                    int16_t temp_stack = MOX::ship_stack_start[idx1];
                    MOX::ship_stack_start[idx1] = MOX::ship_stack_start[idx2];
                    MOX::ship_stack_start[idx2] = temp_stack;
                }

                result = 1;
                *in_out_ship_icon_idx = overlap_indices[0];
            }
        }

        return result;
    }

    int __cdecl qsort_ship_icon(const void* a, const void* b) {
        const s_ship_icon* p1 = (const s_ship_icon*)a;
        const s_ship_icon* p2 = (const s_ship_icon*)b;
        return p2->stack_slot - p1->stack_slot;
    }

    void Build_Ship_Icons(const game::s_game_state& world) {
        SHIPSTAK::Find_Ship_Stacks(world);

        allocate::Mark_Block(MOX::global_data_seg);
        s_build_ship_icon_item* build_items = (s_build_ship_icon_item*)(allocate::Allocate_Next_Block(MOX::global_data_seg, (MAX_STARS + 1) * sizeof(*build_items)));
        uint8_t* slot_counts = (uint8_t*)(allocate::Allocate_Next_Block(MOX::global_data_seg, (MAX_STARS + 1) * sizeof(*slot_counts)));
        allocate::Release_Block(MOX::global_data_seg);

        memset(slot_counts, 0x02, (MAX_STARS + 1) * sizeof(*slot_counts));
        memset(MOX::ship_icon, 0xFF, sizeof(MOX::ship_icon));
        memset(build_items, 0xFF, (MAX_STARS + 1) * sizeof(*build_items));

        MOX::ship_icon_count = 0;
        bool need_sort = false;

        if (MOX::ship_stack_count > 0) {
            for (int16_t stack_iter = 0; stack_iter < MOX::ship_stack_count; ++stack_iter) {
                int16_t stack_id = MOX::ship_stack_start[stack_iter];
                const auto ship_idx = MOX::ship_node[stack_id].ship_idx;
                const auto& ship = ship_slots::At(world, ship_idx);
                const auto owner = HACCESS::Ship_Owner(world, ship_idx);
                int16_t dest_star_id = HAROLD::XY_To_Star_Id(world, ship.x, ship.y);
                const auto& position = ship.position;
                const auto star_id = game::Ship_Target_Row(world, position);

                if (ship.status == 1) {
                    need_sort = true;
                    MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                    MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                    MOX::ship_icon[MOX::ship_icon_count].stack_slot = 5;
                    MOX::ship_icon_count++;
                } else {
                    if (star_id >= 0 && (star_id < std::ssize(world.stars) || star_id == game::ANTARES_POSITION) && position.kind == game::e_ship_location::at_star) {
                        s_build_ship_icon_item* item = &build_items[star_id];
                        const auto item_owner = item->faction.get();

                        if (item_owner == game::NO_OWNER) {
                            item->faction = owner;
                            item->ship_idx = stack_id;
                            item->icon_idx = MOX::ship_icon_count;

                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = 0;
                            MOX::ship_icon_count++;
                        } else if (item_owner != factions::From_Player(MOX::local_player) && owner == factions::From_Player(MOX::local_player)) {
                            MOX::ship_icon[item->icon_idx].stack_slot = slot_counts[star_id];
                            uint8_t slot = (uint8_t)(slot_counts[star_id] + 1);
                            if (slot > 3) slot = 3;
                            slot_counts[star_id] = slot;

                            item->faction = owner;
                            item->ship_idx = stack_id;
                            item->icon_idx = MOX::ship_icon_count;

                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = 0;
                            MOX::ship_icon_count++;
                        } else {
                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = slot_counts[star_id];

                            uint8_t slot = (uint8_t)(slot_counts[star_id] + 1);
                            if (slot > 3) slot = 3;
                            slot_counts[star_id] = slot;

                            MOX::ship_icon_count++;
                        }
                    } else {
                        if (position.kind == game::e_ship_location::in_wormhole && star_id == dest_star_id && star_id >= 0) {
                            int16_t icon_index = -1;
                            for (int16_t j = 0; j < MOX::ship_icon_count; ++j) {
                                if (MOX::ship_icon[j].stack_slot == 1 &&
                                    MOX::ship_icon[j].node_idx == stack_id &&
                                    MOX::ship_icon[j].star_idx == star_id) {
                                    icon_index = j;
                                    break;
                                }
                            }

                            if (icon_index >= 0) {
                                build_items[dest_star_id].faction = owner;
                                build_items[dest_star_id].ship_idx = MOX::ship_icon[icon_index].node_idx;
                                MOX::ship_icon[icon_index].stack_slot = 0;
                            } else {
                                MOX::ship_icon[MOX::ship_icon_count++] = {stack_id, static_cast<int16_t>(star_id), 1};
                            }
                        } else if (position.kind == game::e_ship_location::in_wormhole && dest_star_id > -1) {
                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = 1;
                            MOX::ship_icon_count++;
                        } else if (dest_star_id != star_id || star_id < 0 || star_id > std::ssize(world.stars) || position.kind != game::e_ship_location::at_star) {
                            need_sort = true;
                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = 5;
                            MOX::ship_icon_count++;
                        } else {
                            MOX::ship_icon[MOX::ship_icon_count].node_idx = stack_id;
                            MOX::ship_icon[MOX::ship_icon_count].star_idx = star_id;
                            MOX::ship_icon[MOX::ship_icon_count].stack_slot = slot_counts[star_id];

                            uint8_t slot = (uint8_t)(slot_counts[star_id] + 1);
                            if (slot > 3) slot = 3;
                            slot_counts[star_id] = slot;

                            MOX::ship_icon_count++;
                        }
                    }
                }
            }
        }

        if (MOX::ship_icon_count > 0 && need_sort) {
            qsort(MOX::ship_icon, MOX::ship_icon_count, sizeof(MOX::ship_icon[0]), SHIPS::qsort_ship_icon);
        }
    }

    int16_t Deploy_Ships_To_Attack_Antares(std::span<const game::id_ship> keys) {
        for (const auto key : keys) {
            const auto ship_entry = game::current_state.ships.find(key);
            auto* ship = ship_entry == game::current_state.ships.end() ? nullptr : &ship_entry->second;
            if (!ship || !HACCESS::Player_Can_Order_Ship(MOX::local_player, ship)) return 0;
        }
        const game::s_star_destination target{game::e_star_destination::antares, game::NO_STAR};
        s_ship_move_info move_info{};
        if (SHIPMOVE::Evaluate_Fleet_Move(game::current_state, keys, target, &move_info) != SHIPMOVE::e_fleet_evaluation::can_move) return 0;
        return SHIPMOVE::Order_Fleet_Move(game::current_state, keys, target, &move_info) ? static_cast<int16_t>(keys.size()) : 0;
    }

} // namespace SHIPS
