#include "pch.h"

#include "cmbtmov1_geometry.h"

namespace CMBTMOV1 {
    namespace {
        int16_t Rotation_Step(int16_t from, int16_t to) {
            const int diff = from - to;
            return diff < 0 ? (diff < -8 ? -1 : 1) : (diff > 8 ? 1 : -1);
        }

        int Advance_Live_Pursuers(game::s_game& owner, int16_t unit, int16_t x, int16_t y, int16_t ship_step,
            int16_t (&hits)[MAX_COMBAT_FLYERS]) {
            const auto& combat = owner.Combat();
            const auto& ship = combat.combat_data[unit];
            int count = 0;
            for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                const auto& flyer = combat.missile[i];
                if (!CMBTMIS::Missile_Targets_Ship(&flyer, unit)) continue;
                const int16_t speed = ship.current_speed == 0 ? 5 :
                    std::max<int16_t>(2, flyer.speed * ship_step / ship.current_speed);
                if (CMBTMIS::Move_Missile(owner.Combat(), owner, i, x, y, speed)) hits[count++] = i;
            }
            return count;
        }

        void Resolve_Live_Pursuer_Hits(game::s_game& owner, int16_t unit, int16_t x, int16_t y, std::span<const int16_t> hits) {
            auto& combat = owner.Combat();
            for (const auto i : hits) {
                if (combat.combat_data[unit].unit_status != 0) break;
                // An earlier impact can retarget the later flyers.
                if (combat.missile[i].target_unit_idx == unit) CMBTMIS::Resolve_Missile(owner, i, x, y);
            }
        }
    }

    void Rotate_Ship(game::s_game& owner, int16_t ship_idx, int16_t target_facing, int16_t screen_x, int16_t screen_y) {
        int16_t center_x;
        int16_t center_y;
        auto& combat = owner.Combat();
        auto& ship = combat.combat_data[ship_idx];
        COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), ship_idx, &center_x, &center_y);

        center_x += ship.x * 20;
        center_y += ship.y * 20;

        const auto saved_dont_draw = MOX::dont_draw_ship;
        MOX::dont_draw_ship = ship_idx;

        int16_t current = ship.facing_dir;
        const auto step = Rotation_Step(current, target_facing);
        while (ship.facing_dir != target_facing && ship.unit_status == 0) {
            timer::Mark_Time();
            current = (current + step + 16) % 16;
            ship.facing_dir = static_cast<int8_t>(current);
            int16_t hits[MAX_COMBAT_FLYERS];
            const auto count = COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_INERTIAL_NULLIFIER) ? 0 :
                Advance_Live_Pursuers(owner, ship_idx, center_x, center_y, 5, hits);
            if (MOX::super_fast_flag == 0 && CMBTDRW1::Ship_On_Screen(owner.Combat(), owner.world, ship_idx) != 0) {
                video::Set_Page_Off();
                for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                    const int16_t tractor_target_idx = owner.Combat().combat_data[i].special_cooldown == COMBAT_SHIP_NONE
                        ? int16_t{-1}
                        : owner.Combat().combat_data[i].special_cooldown;
                    if (owner.Combat().combat_data[i].unit_status == 0 && tractor_target_idx != -1) {
                        CMBTSPEC::Draw_Continuing_Tractor(owner.Combat(), owner.world, i);
                    }
                }
                CMBTDRW1::Draw_Main_Combat_Screen(owner);
                graphics::Set_Window(0, 0, 639, 350);
                video::Clip_On();
                CMBTDRW1::Draw_Ship(owner.Combat(), owner.world, ship_idx, screen_x, screen_y);
                video::Clip_Off();
                graphics::Reset_Window();

                for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                    s_missile* missile = &owner.Combat().missile[i];
                    if (CMBTMIS::Missile_Targets_Ship(missile, ship_idx)) {
                        CMBTMIS::Draw_Missile(owner.Combat(), owner.world, i, missile->x - MOX::cur_combat_x * 20, missile->y - MOX::cur_combat_y * 20, 0);
                    }
                }
                RUSS::Mox_Sync_Update(owner);
                timer::Release_Time(1);
            }

            Resolve_Live_Pursuer_Hits(owner, ship_idx, center_x, center_y, std::span(hits).first(count));
            if (CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), ship_idx) == 0) {
                const int16_t x = ship.x * 20, y = ship.y * 20;
                CMBTFIR2::Defensive_Fire_Check(owner, ship_idx, x, y, x, y);
            }
        }

        MOX::dont_draw_ship = saved_dont_draw;
    }

    void Wait_Until_Net_Opponent_Finished(game::s_game& owner, int16_t show_wait_message) {
        int16_t opponent_idx;
        char message_buffer[80];

        opponent_idx = owner.Combat().attacking_faction.code;
        if (legacy_world::Encode_Player_Slot(MOX::local_player) == owner.Combat().attacking_faction.code) {
            opponent_idx = owner.Combat().defending_faction.code;
        }

        NETMOX::Net_Debug_Log(
            "tactical barrier send local_player=%d opponent=%d turn=%d cur_ship=%d cur_ptr=%d counter_before=%u choice=%d show=%d",
            (int)legacy_world::Encode_Player_Slot(MOX::local_player),
            (int)opponent_idx,
            (int)owner.Combat().combat_turn,
            owner.Combat().cur_ship,
            (int)MOX::cur_ptr,
            (unsigned int)owner.Combat().combat_done_waiting,
            (int)MOX::tactical_net_choice,
            (int)show_wait_message);
        NETMOX::Mox_Send_Message(owner, owner.world.players[opponent_idx].network_player_id, TACTICAL_NET_PACKET_WAIT_FOR_OPPONENT, &opponent_idx, sizeof(opponent_idx));

        while (owner.Combat().combat_done_waiting == 0) {
            if (show_wait_message == 0) {
                RUSS::Mox_Update(owner);
            } else {
                timer::Mark_Time();
                video::Set_Page_Off();
                CMBTDRW1::Draw_Main_Combat_Screen(owner);
                fonts::Set_Font_Style(3, &MOX::combat_green);
                KEN::Ken_Get_Text_Message(owner, 55, message_buffer, sizeof(message_buffer));
                fonts::Print(20, 8, message_buffer);
                RUSS::Mox_Sync_Update(owner);
                timer::Release_Time(1);
            }
            fields::Get_Input(owner);
        }

        owner.Combat().combat_done_waiting -= 1;
        NETMOX::Net_Debug_Log(
            "tactical barrier complete local_player=%d opponent=%d turn=%d cur_ship=%d cur_ptr=%d counter_after=%u choice=%d",
            (int)legacy_world::Encode_Player_Slot(MOX::local_player),
            (int)opponent_idx,
            (int)owner.Combat().combat_turn,
            owner.Combat().cur_ship,
            (int)MOX::cur_ptr,
            (unsigned int)owner.Combat().combat_done_waiting,
            (int)MOX::tactical_net_choice);
    }

    int16_t Move_Ship(game::s_game& owner, int16_t ship_idx, int16_t dest_x, int16_t dest_y, int16_t move_cost_unused) {
        (void)move_cost_unused;
        int16_t tractor_count = 0;
        int16_t test_move_result = 0;
        int16_t used_teleporter = CMBTFIR2::Used_Teleporter(owner.Combat(), ship_idx) != 0;
        int16_t move_cost = 0;
        int16_t old_missile_warning_gt_0 = MOX::missile_warning > 0;
        int16_t old_shields_flag = MOX::shields_flag;

        int16_t dest_x_px = dest_x * 20;
        int16_t dest_y_px = dest_y * 20;

        int16_t tractor_ships[MAX_SHIPS + 1];
        int16_t tractor_target_idx;
        s_combat_data* ship = &owner.Combat().combat_data[ship_idx];

        if (CMBTSPEC::Try_Get_Active_Tractor_Target(owner.Combat(), ship_idx, &tractor_target_idx)) {
            tractor_ships[tractor_count++] = ship_idx;
        }

        for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
            const int16_t active_tractor_target_idx = owner.Combat().combat_data[i].special_cooldown == COMBAT_SHIP_NONE
                ? int16_t{-1}
                : owner.Combat().combat_data[i].special_cooldown;
            if (active_tractor_target_idx == ship_idx &&
                CMBTSPEC::Try_Get_Active_Tractor_Target(owner.Combat(), i, &tractor_target_idx)) {
                tractor_ships[tractor_count++] = i;
            }
        }

        bool has_teleporter = COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), ship_idx, SPECIAL_SUB_SPACE_TELEPORTER) != 0 ||
            COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), ship_idx, SPECIAL_PHASE_SHIFTER) != 0;

        bool skip_normal_move = false;

        if (has_teleporter && !used_teleporter) {
            if (Teleporter_Destination_In_Range(owner.Combat(),
                    ship_idx, dest_x_px, dest_y_px)) {
                CMBTFIR2::Set_Teleporter_Used(owner.Combat(), ship_idx);
                Draw_Teleporting_Ship(owner, ship_idx, dest_x, dest_y);
                skip_normal_move = true;
            }
        }

        if (!skip_normal_move) {
            int16_t center_x, center_y;
            COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), ship_idx, &center_x, &center_y);

            if (owner.Combat().combat_grid[dest_x][dest_y] != 2000) {
                return 0;
            }

            MOX::shields_flag = 0;

            int16_t start_x_px = ship->x * 20;
            int16_t start_y_px = ship->y * 20;
            int16_t draw_interval = 1;
            if (MOX::net_flag != 0) {
                draw_interval = 3;
            } else if (MOX::speedx2_flag == 1) {
                draw_interval = 6;
            }
            MOX::dont_draw_ship = ship_idx;

            if (MOX::super_fast_flag == 0) {
                CMBTSPEC::Start_Ship_Engine_SFX();
                video::Set_Page_Off();
                CMBTDRW1::Full_Draw_Combat_Screen(owner);

                if (MOX::ship_status_display == 0) {
                    CMBTDRW1::Draw_Weapon_Status_Display(owner, -1, -1);
                } else {
                    CMBTDRW1::Draw_Special_Status_Display(owner);
                }

                graphics::Interlaced_Fill(401, 362, 489, 374, 0, 199);
                graphics::Interlaced_Fill(401, 379, 488, 467, 0, 199);
                CMBTDRW1::Draw_Internals_Display(owner, 401, 379);

                MOX::last_ship_status = 666;
                MOX::draw_active_missiles = 0;
                CMBTDRW1::Draw_Main_Combat_Screen(owner);
                MOX::draw_active_missiles = 1;
                fields::Draw_Visible_Fields();
                video::Copy_Off_To_Back();
            }

            fields::Disable_Draw_All_Fields();

            int16_t facing_dir = ship->facing_dir;

            if (MOX::msl_impact_warning_flag == 1 && MOX::auto_msl_warning_off == 0 && MOX::missile_warning != 2) {
                test_move_result = Test_Move_Until_Impact(owner, ship_idx, &dest_x_px, &dest_y_px, &facing_dir);
                if (test_move_result == 1 || dest_x * 20 != dest_x_px || dest_y * 20 != dest_y_px) {
                    MOX::missile_warning = 1;
                }
            }

            if (test_move_result != 0) {
                int16_t turns = Facing_Distance(facing_dir, ship->facing_dir);
                move_cost = turns * Turn_Cost(owner.Combat(), ship_idx);
            } else {
                move_cost = Move_Cost(owner.Combat(), ship_idx, dest_x_px / 20, dest_y_px / 20);
            }

            if (move_cost > 0 && test_move_result == 0) {
                facing_dir = Get_Facing(ship->x, ship->y, dest_x_px / 20, dest_y_px / 20);
                if (old_missile_warning_gt_0) {
                    MOX::missile_warning = 0;
                }
            }

            if (ship->facing_dir != facing_dir) {
                Rotate_Ship(owner, ship_idx, facing_dir, start_x_px - MOX::cur_combat_x * 20, start_y_px - MOX::cur_combat_y * 20);
            }

            if (ship->unit_status == 0 && test_move_result == 0) {
                int16_t cur_x_px = start_x_px, cur_y_px = start_y_px;
                int16_t step_count = 0;
                constexpr int16_t step_pixels = 2;
                while (cur_x_px != dest_x_px || cur_y_px != dest_y_px) {
                    if (CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), ship_idx) != 0) break;
                    special::Absolute_Interpolate_Line(&cur_x_px, &cur_y_px, start_x_px, start_y_px,
                        dest_x_px, dest_y_px, step_pixels);
                    ship->x = cur_x_px / 20;
                    ship->y = cur_y_px / 20;
                    ++step_count;
                    int16_t hits[MAX_COMBAT_FLYERS];
                    const int16_t impact_x = cur_x_px + center_x, impact_y = cur_y_px + center_y;
                    const auto count = Advance_Live_Pursuers(owner, ship_idx, impact_x, impact_y, step_pixels, hits);
                    const bool last_step = cur_x_px == dest_x_px && cur_y_px == dest_y_px;
                    if (MOX::super_fast_flag == 0 && (step_count % draw_interval == 0 || last_step)) {
                        graphics::Set_Window(0, 0, 639, 350);
                        video::Clip_On();
                        video::Set_Page_Off();

                        if (tractor_count > 0) {
                            for (int16_t t = 0; t < tractor_count; ++t) {
                                CMBTSPEC::Draw_Moving_Tractor(owner.Combat(), owner.world, tractor_ships[t], cur_x_px, cur_y_px);
                            }
                            CMBTDRW1::Draw_Main_Combat_Screen(owner);
                            graphics::Set_Window(0, 0, 639, 350);
                            video::Clip_On();
                        }

                        CMBTDRW1::Draw_Ship(owner.Combat(), owner.world, ship_idx, cur_x_px - MOX::cur_combat_x * 20, cur_y_px - MOX::cur_combat_y * 20);

                        for (int16_t m = 0; m < MAX_COMBAT_FLYERS; ++m) {
                            s_missile* msl = &owner.Combat().missile[m];
                            if (CMBTMIS::Missile_Targets_Ship(msl, ship_idx)) {
                                CMBTMIS::Draw_Missile(owner.Combat(), owner.world, m, msl->x - MOX::cur_combat_x * 20, msl->y - MOX::cur_combat_y * 20, 0);
                            }
                        }

                        RUSS::Mox_Sync_Update(owner);
                        MOX::ship_frame++;
                        if (MOX::ship_frame == 32000) {
                            MOX::ship_frame = 0;
                        }

                        graphics::Reset_Window();
                        video::Clip_Off();
                    }

                    Resolve_Live_Pursuer_Hits(owner, ship_idx, impact_x, impact_y, std::span(hits).first(count));
                    if (CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), ship_idx) == 0 && ship->special_status_flag != 4 && (step_count - 1) % 3 == 0) {
                        CMBTFIR2::Defensive_Fire_Check(owner, ship_idx, cur_x_px, cur_y_px, dest_x_px, dest_y_px);
                    }
                }
            }

            if (MOX::super_fast_flag == 0) {
                CMBTSPEC::End_Ship_Engine_SFX();
            }
        }

        ship->x = dest_x_px / 20;
        ship->y = dest_y_px / 20;
        ship->ai_range_tactic =
            (int8_t)CMBTFIR2::Max_Defensive_Fire_Range(owner.world, owner.Combat(), ship_idx);
        MOX::dont_draw_ship = -1;
        owner.Combat().cur_ship = ship_idx;
        MOX::shields_flag = old_shields_flag;

        if (tractor_count > 0) {
            for (int16_t t = 0; t < tractor_count; ++t) {
                int16_t t_ship_idx = tractor_ships[t];
                int16_t target_ship_idx;
                if (CMBTSPEC::Try_Get_Active_Tractor_Target(owner.Combat(), t_ship_idx, &target_ship_idx)) {
                    if (CMBTAI::Range_To_Ship(owner.world, owner.Combat(), t_ship_idx, target_ship_idx) > 4) {
                        owner.Combat().combat_data[t_ship_idx].special_cooldown = COMBAT_SHIP_NONE;
                        COMBAT1::Recalculate_Combat_Ship(owner.world, owner.Combat(), target_ship_idx);
                    }
                }
            }
        }

        fields::Enable_Draw_All_Fields();
        return move_cost;
    }

    void Turn_To_Face(game::s_game& owner, int16_t ship_idx, int16_t target_x, int16_t target_y) {
        if (owner.Combat().combat_data[ship_idx].movement_left == 0) {
            return;
        }

        int16_t turn_cost = CMBTMOV1::Turn_Cost(owner.Combat(), ship_idx);
        int16_t target_facing = CMBTMOV1::Get_Facing(
            owner.Combat().combat_data[ship_idx].x,
            owner.Combat().combat_data[ship_idx].y,
            target_x,
            target_y);

        int16_t facing_dir = owner.Combat().combat_data[ship_idx].facing_dir;
        int16_t warning_already_active = MOX::missile_warning == 1;

        if (MOX::msl_impact_warning_flag == 1 &&
            MOX::auto_msl_warning_off == 0 &&
            MOX::missile_warning != 2) {
            int16_t safe_facing = target_facing;
            if (Rotate_Ship_Until_Impact(owner, ship_idx, &safe_facing) != 0) {
                MOX::missile_warning = 1;
                target_facing = warning_already_active ? facing_dir : safe_facing;
            }
        }

        int16_t diff = facing_dir - target_facing;

        int16_t sign;
        if (diff < 0) {
            if (abs(diff) <= 8) {
                sign = 1;
            } else {
                sign = -1;
            }
        } else {
            if (diff <= 8) {
                sign = -1;
            } else {
                sign = 1;
            }
        }

        if (diff < 0) {
            diff += 16;
        }
        if (diff > 8) {
            diff = 16 - diff;
        }

        int32_t movement_left = owner.Combat().combat_data[ship_idx].movement_left;
        int32_t cost = diff * turn_cost;

        if (cost <= movement_left) {
            owner.Combat().combat_data[ship_idx].movement_left -= (int16_t)cost;
        } else {
            int16_t turns = (turn_cost + movement_left - 1) / turn_cost;
            int16_t new_facing = facing_dir + (turns * sign);

            if (new_facing < 0) {
                new_facing += 16;
            }

            owner.Combat().combat_data[ship_idx].movement_left = 0;
            target_facing = new_facing % 16;
        }

        int32_t dx = (owner.Combat().combat_data[ship_idx].x - MOX::cur_combat_x) * 20;
        int32_t dy = (owner.Combat().combat_data[ship_idx].y - MOX::cur_combat_y) * 20;

        CMBTMOV1::Rotate_Ship(owner, ship_idx, target_facing, (int16_t)dx, (int16_t)dy);
        COMBAT1::Assign_Combat_Grids(owner.Combat(), owner.world, ship_idx);
        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
    }

    void Draw_Teleporting_Ship(game::s_game& owner, int16_t ship_idx, int16_t target_x, int16_t target_y) {
        int16_t off_x, off_y;
        int16_t ship_screen_x, ship_screen_y;
        int16_t target_screen_x, target_screen_y;
        s_animation_header* anim;
        int32_t sound_handle;
        int16_t step;
        int16_t step_10;
        int16_t counter;
        int16_t vanish_out, vanish_in;
        int32_t pitch;

        if (MOX::super_fast_flag != 0) {
            return;
        }

        if (!CMBTMIS::On_Combat_Screen(target_x, target_y)) {
            COMBINIT::Snap_Center_Combat_Screen(owner, target_x, target_y);
        }

        MOX::dont_draw_ship = ship_idx;
        CMBTDRW1::Get_Draw_Ship_Offsets(owner.Combat(), owner.world, ship_idx, &off_x, &off_y);

        ship_screen_x = (owner.Combat().combat_data[ship_idx].x - MOX::cur_combat_x) * 20 + off_x;
        ship_screen_y = (owner.Combat().combat_data[ship_idx].y - MOX::cur_combat_y) * 20 + off_y;

        target_screen_x = (target_x - MOX::cur_combat_x) * 20 + off_x;
        target_screen_y = (target_y - MOX::cur_combat_y) * 20 + off_y;

        allocate::Push_Block(MOX::screen_seg);
        anim = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, 0x2584);
        video::Set_Page_Off();
        CMBTDRW1::Full_Draw_Combat_Screen(owner);

        if (MOX::speedx2_flag == 1 || MOX::net_flag != 0) {
            step = 2;
        } else {
            step = 1;
        }

        sound_handle = ERICNET::Mox_Play_Sound(0x37);
        pitch = (2 - (int32_t)owner.Combat().combat_data[ship_idx].size_class) * 2500;
        sound::Pitch_Bend_Sound(sound_handle, pitch);

        counter = 0;
        step_10 = step * 10;
        vanish_out = 0;
        vanish_in = 100;

        do {
            CMBTDRW1::Draw_Main_Combat_Screen(owner);
            graphics::Set_Window(0, 0, 639, 350);
            video::Clip_On();

            // Ship vanishing at current location
            CMBTDRW1::Draw_Ship_To_Bitmap(owner.Combat(), owner.world, ship_idx, 0, 0, 0);
            bitmap::Vanish_Bitmap(anim, MOX::draw_ship_bitmap, vanish_out);
            animate::Draw(ship_screen_x, ship_screen_y, anim);

            // Ship appearing at target location
            CMBTDRW1::Draw_Ship_To_Bitmap(owner.Combat(), owner.world, ship_idx, 0, 0, 0);
            bitmap::Vanish_Bitmap(anim, MOX::draw_ship_bitmap, vanish_in);
            animate::Draw(target_screen_x, target_screen_y, anim);

            video::Clip_Off();
            graphics::Reset_Window();
            RUSS::Mox_Sync_Update(owner);

            counter += step;
            vanish_out += step_10;
            vanish_in -= step_10;
        } while (counter < 10);

        video::Clip_Off();
        allocate::Pop_Block(MOX::screen_seg);
        sound::Fadeout_Sound(sound_handle, 10);
    }


} // namespace CMBTMOV1
