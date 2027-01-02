#include "pch.h"

#include "config/config_dump.h"
#include "config/config_loader.h"
#include "game/boarding.h"
#include "combat1_turn_order.h"
#include "player_roster.h"

namespace COMBAT1 {
    static int16_t reload_config_button;
    static int16_t reload_interface_button;
    static int16_t dump_config_button = -100;

    static int16_t Advance_Next_Ship(game::s_game& owner,
        int16_t active_player_id, COMBAT_SHIP_ACTION action);
    static int16_t Finish_Next_Ship(game::s_game& owner, int16_t result);
    static void Retreat_Ship(game::s_game& owner, int16_t ship_idx);

    static bool Process_Interface_Reload_Input(game::s_game& owner, int16_t input_value) {
        if (input_value == dump_config_button) {
            std::string message;
            if (config::Save_Active_Config_Dump(owner, &message)) {
                GENDRAW::Message_Box(owner, message.c_str());
            } else {
                GENDRAW::Warning_Box(owner, message.c_str());
            }
            return true;
        }
        const bool reload_all = input_value == reload_config_button;
        if (!reload_all && input_value != reload_interface_button) {
            return false;
        }

        config::s_cfg_diagnostic diagnostic;
        const bool network_game = MOX::game_type == 2 || MOX::game_type == 3;
        if (reload_all && network_game) {
            GENDRAW::Warning_Box(owner,
                "You may not reload config in a multiplayer game.");
            return true;
        }
        if (!(reload_all
                    ? config::Reload_All_Active_Config_Groups(owner, &diagnostic)
                    : config::Reload_Active_Config_Groups(owner,
                          network_game, &diagnostic))) {
            GENDRAW::Warning_Box(owner, diagnostic.message.c_str());
        } else if (reload_all) {
        GENDRAW::Message_Box(owner, "config reloaded");
        }
        return true;
    }

    static int16_t Get_Tactical_Input(game::s_game& owner) {
        for (;;) {
            const int16_t input_value = fields::Get_Input(owner);
            if (!Process_Interface_Reload_Input(owner, input_value)) {
                return input_value;
            }
        }
    }

    int32_t end_of_turn_button;

    uint16_t start_of_turn;

    void Add_Tactical_Combat_Fields(game::s_combat_context& combat_state, const game::s_game_state& world) {
        reload_config_button = -100;
        reload_interface_button = -100;
        dump_config_button = -100;
        int16_t auto_combat_idx = 0;
        const char* info_hotkey;
        int16_t info_y_coord;

        if (combat_state.cur_ship >= 0 && combat_state.cur_ship < combat_state.combat_total_ship_count) {
            if (combat_state.combat_data[combat_state.cur_ship].owner != combat_state.attacking_faction) {
                auto_combat_idx = 1;
            }
        }

        Set_Combat_Help_Fields(combat_state);

        if (MOX::auto_combat_flag[auto_combat_idx] == 1 ||
            (MOX::game_type != 1 && combat_state.cur_ship >= 0 && combat_state.cur_ship < combat_state.combat_total_ship_count &&
                combat_state.combat_data[combat_state.cur_ship].owner.code != legacy_world::Encode_Player_Slot(MOX::local_player) &&
                MOX::take_control_flag == 0)) {
            for (int i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                MOX::missile_field[i] = -1000;
            }
            MOX::take_control_button = -1000;
            MOX::space_field = -1000;
            MOX::map_field = -1000;
            MOX::msl_warning_button = -1000;
            MOX::speedx2_button = -100;
            MOX::draw_legal_boxes_button = -100;
            MOX::msl_impact_warning_button = -100;
            MOX::self_destruct_button = -100;
            MOX::shields_button = -100;
            MOX::grid_button = -100;
            MOX::scan_button = -100;
            COMBAT1::end_of_turn_button = -100;
            MOX::board_button = -100;
            MOX::flee_button = -100;
            MOX::wait_button = -100;
            side_wait_button = -100;
            MOX::done_button = -100;
            for (int i = 0; i < 8; ++i) {
                MOX::weapon_button[i] = -1000;
            }
            MOX::center_button = -1000;
            MOX::weapons_button = -1000;
            MOX::specials_button = -1000;
            MOX::cmbt_info_button = -1000;
            MOX::super_fast_button = -1000;
            return;
        }

        fields::Clear_Fields();
        reload_config_button = fields::Add_Multi_Hot_Key_Field("RE");
        reload_interface_button = fields::Add_Multi_Hot_Key_Field("RI");
        dump_config_button = fields::Add_Multi_Hot_Key_Field("EEE");

        if (MOX::order_info_flag == 1) {
            Add_Missile_Fields(combat_state);
            MOX::take_control_button = fields::Add_Hot_Key("[");
            MOX::space_field = fields::Add_Grid_Field(0, 0, 10, 10, 64, 36, &MOX::xpos, &MOX::ypos, 0);

            if (MOX::missile_warning == 1) {
                MOX::msl_warning_button = fields::Add_Hidden_Field(505, 370, 622, 464, "", 0);
                MOX::map_field = -1000;
            } else {
                MOX::map_field = fields::Add_Grid_Field(500, 364, 1, 1, 121, 102, &MOX::map_x, &MOX::map_y, 0);
                MOX::msl_warning_button = -1000;
            }

            MOX::weapons_button = fields::Add_Multi_Button_Field(114, 361, "", (s_animation_header*)MOX::weapons_button_seg, &MOX::ship_status_display, 0, "", 41);
            MOX::specials_button = fields::Add_Multi_Button_Field(187, 361, "", (s_animation_header*)MOX::specials_button_seg, &MOX::ship_status_display, 1, "", 41);
            MOX::auto_button = fields::Add_Radio_Button_Field(273, 364, "", (s_animation_header*)MOX::auto_button_seg, &MOX::auto_cmbt_button_value, "a", 40);
            MOX::scan_button = disable_scan == 0
                ? fields::Add_Radio_Button_Field(337, 364, "", (s_animation_header*)MOX::scan_button_seg, &MOX::skan_flag, "s", 40)
                : -100;
            MOX::board_button = fields::Add_Radio_Button_Field(273, 392, "", (s_animation_header*)MOX::board_button_seg, &MOX::board_flag, "b", 40);
            MOX::flee_button = fields::Add_Button_Field(337, 392, "", (s_animation_header*)MOX::flee_button_seg, "r", 40);
            if (ship_initiative == 2 && combat_state.strict_wait_stage) {
                MOX::wait_button = -100;
            } else {
                MOX::wait_button = fields::Add_Button_Field(273, 420, "", (s_animation_header*)MOX::wait_button_seg, "w", 40);
            }
            side_wait_button = Add_Combat_Side_Wait_Field(combat_state);
            MOX::done_button = fields::Add_Button_Field(337, 420, "", (s_animation_header*)MOX::cmbt_done_button_seg, "d", 40);
            COMBAT1::end_of_turn_button = (int)fields::Add_Hot_Key("t");

            MOX::draw_legal_boxes_button = -100;
            MOX::msl_impact_warning_button = -100;
            MOX::speedx2_button = -100;
            MOX::shields_button = -100;
            MOX::grid_button = -100;
            MOX::self_destruct_button = -100;

            const auto* attacker = player_roster::Find(world, factions::Player(combat_state.attacking_faction));
            const auto* defender = player_roster::Find(world, factions::Player(combat_state.defending_faction));
            if (attacker && defender && attacker->objectives == PLAYER_OBJECTIVE_HUMAN && defender->objectives == PLAYER_OBJECTIVE_HUMAN) {
                MOX::super_fast_button = -1000;
            } else {
                MOX::super_fast_button = fields::Add_Hot_Key("z");
            }

            info_hotkey = "O";
            info_y_coord = 448;
        } else {
            for (int i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                MOX::missile_field[i] = -1000;
            }
            MOX::take_control_button = -100;
            MOX::space_field = -100;
            MOX::map_field = fields::Add_Grid_Field(500, 364, 1, 1, 121, 102, &MOX::map_x, &MOX::map_y, 0);
            MOX::msl_warning_button = -100;
            MOX::weapons_button = -100;
            MOX::specials_button = -100;
            MOX::msl_impact_warning_button = fields::Add_Hidden_Field(264, 383, 407, 396, "", 41);
            MOX::speedx2_button = fields::Add_Hidden_Field(264, 399, 407, 412, "", 41);
            MOX::draw_legal_boxes_button = fields::Add_Hidden_Field(264, 415, 407, 428, "", 41);
            MOX::shields_button = fields::Add_Hidden_Field(264, 431, 407, 444, "", 41);
            MOX::grid_button = fields::Add_Hidden_Field(264, 447, 407, 460, "", 41);
            MOX::self_destruct_button = fields::Add_Button_Field(283, 348, "", (s_animation_header*)MOX::self_destruct_seg, "", 40);
            MOX::auto_button = -100;
            MOX::scan_button = -100;
            COMBAT1::end_of_turn_button = -100;
            MOX::super_fast_button = -1000;
            MOX::board_button = -100;
            MOX::flee_button = -100;
            MOX::wait_button = -100;
            side_wait_button = -100;
            MOX::done_button = -100;
            info_hotkey = "\x1B";
            info_y_coord = 301;
        }

        MOX::cmbt_info_button = fields::Add_Button_Field(298, info_y_coord, "", (s_animation_header*)MOX::cmbt_info_button_seg, info_hotkey, 40);

        int16_t weapon_y = 389;
        for (int i = 0; i < 8; ++i) {
            MOX::weapon_button[i] = fields::Add_Hidden_Field(120, weapon_y - 10, 255, weapon_y, "", 41);
            weapon_y += 11;
        }

        MOX::center_button = fields::Add_Hidden_Field(15, 379, 100, 460, "c", 41);
    }

    bool Combat_Ship_Participates_In_Current_Pass(game::s_combat_context& combat_state, int16_t ship_idx) {
        return Combat_Ship_Participates_In_Pass(combat_state,
            ship_idx, combat_state.time_warp_phase_active);
    }

    void Process_Live_Retreats(game::s_game& owner, game::owner_slot active_owner, bool time_warp_only) {
        auto& combat = owner.Combat();
        const bool initiative = MOX::combat_init != 0;
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            if (!Prepare_Pending_Retreat(combat, i, active_owner, initiative, time_warp_only)) continue;
            if (MOX::net_flag != 0 && MOX::combat_init != 0) {
                NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
            }
            combat.cur_ship = i;
            Retreat_Ship(owner, i);
        }
    }

    static void End_Side_Turn(game::s_combat_context& combat_state) {
        const int8_t owner = combat_state.combat_data[combat_state.cur_ship].owner.code;

        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = combat_state.ship_turn_order[i];
            if (ship_idx == -10) {
                break;
            }
            if (ship_idx >= 0 &&
                ship_idx < combat_state.combat_total_ship_count &&
                combat_state.combat_data[ship_idx].owner.code == owner) {
                combat_state.ship_turn_order[i] = -1;
            }
        }

        combat_state.side_end_of_turn[owner] = 1;
        combat_state.cur_ship = -1;
    }

    static void Advance_After_Ship_Owner_Change(game::s_game& owner,
        int8_t original_owner,
        int16_t active_player_id,
        int16_t* next_ship_flag) {
        if (owner.Combat().combat_data[owner.Combat().cur_ship].owner.code == original_owner) {
            return;
        }

        const COMBAT_SHIP_ACTION action = ship_initiative == 2
            ? COMBAT_SHIP_ACTION_NONE
            : COMBAT_SHIP_ACTION_DONE;
        *next_ship_flag = Advance_Next_Ship(owner, active_player_id, action);
    }

    void Do_Combat_Turn(game::s_game& owner, game::owner_slot active_owner, int16_t time_warp_only) {
        const auto active_player_id = active_owner.code;
        owner.Combat().time_warp_phase_active = time_warp_only != 0;
        owner.Combat().player_mode[owner.Combat().attacking_faction.code] = CMBTAI::Get_Player_Mode(owner, owner.Combat().attacking_faction);
        owner.Combat().player_mode[owner.Combat().defending_faction.code] = CMBTAI::Get_Player_Mode(owner, owner.Combat().defending_faction);

        for (int16_t i = 0; i < 15; ++i) {
            owner.Combat().side_end_of_turn[i] = 0;
        }
        Reset_Combat_Side_Waits(owner.Combat());

        if (owner.Combat().combat_total_ship_count > 0) {
            for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                if (Combat_Ship_Participates_In_Pass(owner.Combat(), i, time_warp_only != 0)) {
                    if (MOX::combat_init != 0 || owner.Combat().combat_data[i].owner.code == active_player_id) {
                        Init_Ship_For_Start_Of_Turn(owner.world, owner.Combat(), i);
                    }
                }
            }
        }

        Process_Live_Retreats(owner, active_owner, time_warp_only != 0);
        RUSS::Mox_Update(owner);

        int16_t order_idx = Collect_Combat_Turn_Order(owner.Combat(), active_owner,
            MOX::combat_init != 0, time_warp_only != 0);

        if (order_idx == 0) {
            owner.Combat().time_warp_phase_active = false;
            return;
        }

        if (order_idx != 0) {
            if (MOX::combat_init != 0) {
                Sort_Combat_Initiative(owner.Combat(), owner.world, order_idx);
            }
            owner.Combat().ship_turn_order[order_idx++] = -10;
            while (order_idx < MAX_COMBAT_SHIPS) {
                owner.Combat().ship_turn_order[order_idx++] = -1;
            }
            Reset_Strict_Combat_Sequence(owner.Combat());

            RUSS::Mox_Update(owner);
            COMBAT1::start_of_turn = 1;
            MOX::cur_ptr = -1;
            int16_t next_ship_flag = Advance_Next_Ship(owner,
                active_player_id, COMBAT_SHIP_ACTION_NONE);

            if (next_ship_flag == 1) {
                owner.Combat().time_warp_phase_active = false;
                return;
            }

            if (next_ship_flag != 1) {
                fields::Assign_Auto_Function(CMBTDRW1::Draw_Main_Combat_Screen, 2);
                MOX::skan_flag = 0;
                MOX::board_flag = 0;
                RUSS::Mox_Update(owner);

                if (owner.Combat().combat_total_ship_count > 0) {
                    for (int16_t i = 1; i < owner.Combat().combat_total_ship_count; ++i) {
                        if (COMBINIT::Is_Combat_Satellite(owner.Combat(), &owner.Combat().combat_data[i]) &&
                            owner.Combat().combat_data[i].unit_status == 0) {
                            if (CMBTMOV1::Ship_Is_In_Stasis(owner.Combat(), i) == 0) {
                                CMBTMOV1::Rotate_Ship(owner, i, (owner.Combat().combat_data[i].facing_dir + 2) & 0xf, (owner.Combat().combat_data[i].x - MOX::cur_combat_x) * 20, (owner.Combat().combat_data[i].y - MOX::cur_combat_y) * 20);
                            }
                        }
                    }
                }

                COMBAT1::start_of_turn = 0;

                while (next_ship_flag == 0 &&
                    owner.Combat().ship_turn_order[MOX::cur_ptr] >= 0) {
                    timer::Mark_Time();
                    MOX::FULL_DRAW_SCREEN_FLAG = 0;
                    int16_t m_left = owner.Combat().combat_data[owner.Combat().cur_ship].movement_left;

                    if (Ship_Controlled_By_Computer(owner.Combat(), owner.world, owner.Combat().cur_ship) != 0 &&
                        (MOX::net_flag == 0 || owner.Combat().combat_data[owner.Combat().cur_ship].owner.code == legacy_world::Encode_Player_Slot(MOX::local_player))) {
                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_AUTO_TURN, 0, 0, 0);
                        }
                        CMBTAI::Do_Auto_Ship_Turn(owner);
                        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                            Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                            Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                            CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                        }
                        owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                        next_ship_flag = Advance_Next_Ship(owner,
                            active_player_id, COMBAT_SHIP_ACTION_AUTOMATIC);
                        if (MOX::net_flag != 0) {
                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                        }
                        timer::Release_Time(1);
                        continue;
                    } else {
                        owner.Combat().cur_ship = owner.Combat().ship_turn_order[MOX::cur_ptr];
                        if (CMBTMOV1::Ship_Is_In_Stasis(owner.Combat(), owner.Combat().cur_ship) == 0) {
                            if (MOX::combat_init != 0 || owner.Combat().combat_data[owner.Combat().cur_ship].owner.code == active_player_id) {
                                if (MOX::net_flag == 0 || owner.Combat().combat_data[owner.Combat().cur_ship].owner.code == legacy_world::Encode_Player_Slot(MOX::local_player)) {
                                    int16_t input_val = 0;
                                    if (CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), owner.Combat().cur_ship) != 0) {
                                        input_val = MOX::done_button;
                                    } else {
                                        input_val = Get_Tactical_Input(owner);
                                    }

                                    for (int16_t m_idx = 0; m_idx < MAX_COMBAT_FLYERS; ++m_idx) {
                                        if (MOX::missile_field[m_idx] == input_val) {
                                            if (CMBTMIS::Missile_Owner(owner.Combat(), m_idx).code != owner.Combat().combat_data[owner.Combat().cur_ship].owner.code) {
                                                if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                    Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_FIRE_WEAPON, m_idx, 1, 0);
                                                }
                                                CMBTFIRE::Fire_Ship(owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, m_idx, owner.Combat().missile[m_idx].x, owner.Combat().missile[m_idx].y, 1);
                                                Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                                Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                for (int16_t i = 0; i < 8; ++i) {
                                                    if (owner.Combat().combat_data[owner.Combat().cur_ship].weapons[i].active == 0) {
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].weapons[i].active = 1;
                                                    }
                                                }
                                                if (MOX::net_flag != 0) {
                                                    NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                    CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                }
                                            }
                                            input_val = 0;
                                            break;
                                        }
                                    }

                                    if (input_val == MOX::msl_impact_warning_button) {
                                        MOX::msl_impact_warning_flag = 1 - MOX::msl_impact_warning_flag;
                                        MOX::saved_msl_warning = MOX::msl_impact_warning_flag;
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Mox_Send_Message(owner, owner.world.players.at(MOX::net_destination.id).network_player_id, TACTICAL_NET_PACKET_MISSILE_WARNING, &MOX::msl_impact_warning_flag, sizeof(MOX::msl_impact_warning_flag));
                                        }
                                        input_val = 0;
                                    }

                                    if (Consume_Combat_Side_Wait_Input(&input_val)) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Combat_Side_Wait_Message(owner, MOX::net_destination);
                                        }
                                        next_ship_flag = Finish_Next_Ship(owner,
                                            Select_After_Combat_Side_Wait(owner.Combat(), owner.world));
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                    }

                                    if (input_val == MOX::speedx2_button) {
                                        MOX::speedx2_flag = 1 - MOX::speedx2_flag;
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::grid_button) {
                                        MOX::grid_flag = 1 - MOX::grid_flag;
                                        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::draw_legal_boxes_button) {
                                        MOX::draw_legal_boxes_flag = 1 - MOX::draw_legal_boxes_flag;
                                        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::shields_button) {
                                        MOX::shields_flag = 1 - MOX::shields_flag;
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::super_fast_button) {
                                        MOX::super_fast_flag = 1;
                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].owner == owner.Combat().attacking_faction) {
                                            MOX::auto_combat_flag[0] = 1 - MOX::auto_combat_flag[0];
                                            MOX::auto_combat = MOX::auto_combat_flag[0];
                                        } else {
                                            MOX::auto_combat_flag[1] = 1 - MOX::auto_combat_flag[1];
                                            MOX::auto_combat = MOX::auto_combat_flag[1];
                                        }
                                        CMBTDRW1::Draw_Super_Fast_Screen(owner);
                                    }

                                    if (input_val == MOX::self_destruct_button) {
                                        char buf[80];
                                        if (owner.Combat().cur_ship == 0) {
                                            KEN::Ken_Get_Text_Message(owner, 56, buf, sizeof(buf));
                                            palette::Refresh_Palette();
                        GENDRAW::Message_Box(owner, buf);
                                        } else {
                                            KEN::Ken_Get_Text_Message(owner, 57, buf, sizeof(buf));
                                            palette::Refresh_Palette();
                                            if (GENDRAW::Do_Confirmation_Box(owner, buf) != 0) {
                                                MOX::order_info_flag = 1 - MOX::order_info_flag;
                                                CMBTDRW1::Move_Options_Background(owner);
                                                if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                    Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_SELF_DESTRUCT, 0, 0, 0);
                                                }
                                                owner.Combat().combat_data[owner.Combat().cur_ship].drive_current_hits = 0;
                                                int8_t saved_ftl_type = owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type;
                                                owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type = 1;
                                                CMBTFIRE::Destroy_Ship(owner.Combat(), owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), owner.Combat().cur_ship));
                                                owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type = saved_ftl_type;
                                                owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                next_ship_flag = Next_Ship(owner, active_player_id);
                                                if (MOX::net_flag != 0) {
                                                    NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                    CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                }
                                            }
                                        }
                                        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::msl_warning_button) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_CYCLE_MISSILE_WARNING, 0, 0, 0);
                                        }
                                        MOX::missile_warning = (MOX::missile_warning + 1) % 3;
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                        Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::auto_button) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_TOGGLE_AUTO_COMBAT, 0, 0, 0);
                                        }
                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].owner == owner.Combat().attacking_faction) {
                                            MOX::auto_combat_flag[0] = 1 - MOX::auto_combat_flag[0];
                                            MOX::auto_combat = MOX::auto_combat_flag[0];
                                        } else {
                                            MOX::auto_combat_flag[1] = 1 - MOX::auto_combat_flag[1];
                                            MOX::auto_combat = MOX::auto_combat_flag[1];
                                        }
                                        if (MOX::auto_combat == 0) {
                                            MOX::super_fast_flag = 0;
                                        }
                                        fields::Clear_Fields();
                                        MOX::auto_button = fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::weapons_button) {
                                        MOX::last_ship_status = -1;
                                        Set_Combat_Help_Fields(owner.Combat());
                                    }

                                    if (input_val == MOX::specials_button) {
                                        MOX::last_ship_status = -1;
                                        Set_Combat_Help_Fields(owner.Combat());
                                    }

                                    if (input_val == MOX::wait_button) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_WAIT, 0, 0, 0);
                                        }
                                        next_ship_flag = Advance_Next_Ship(owner,
                                            active_player_id,
                                            COMBAT_SHIP_ACTION_WAIT);
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        input_val = 0;
                                    }

                                    for (int16_t w_idx = 0; w_idx < 8; ++w_idx) {
                                        if (MOX::weapon_button[w_idx] == input_val) {
                                            if (MOX::ship_status_display == 0) {
                                                if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                    Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_TOGGLE_WEAPON, w_idx, 0, 0);
                                                }
                                                owner.Combat().combat_data[owner.Combat().cur_ship].weapons[w_idx].active -= 1;
                                                if (owner.Combat().combat_data[owner.Combat().cur_ship].weapons[w_idx].active < -1) {
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].weapons[w_idx].active = 1;
                                                }
                                                if (MOX::net_flag != 0) {
                                                    NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                    CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                }
                                                MOX::last_ship_status = -1;
                                            }
                                            input_val = 0;
                                            break;
                                        }
                                    }

                                    if (input_val == MOX::cmbt_info_button) {
                                        MOX::order_info_flag = 1 - MOX::order_info_flag;
                                        CMBTDRW1::Move_Options_Background(owner);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::scan_button) {
                                        MOX::board_flag = 0;
                                        Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::flee_button) {
                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].is_retreating == 0) {
                                            int16_t msg_id = 0;
                                            if (Enemy_Dissipator_Exists(owner.Combat(), owner.Combat().combat_data[owner.Combat().cur_ship].owner) == 0) {
                                                if (owner.Combat().cur_ship == 0 ||
                                                    COMBINIT::Is_Combat_Satellite(owner.Combat(),
                                                        &owner.Combat().combat_data[owner.Combat().cur_ship])) {
                                                    msg_id = 59;
                                                } else if (owner.Combat().combat_data[owner.Combat().cur_ship].current_speed < 1) {
                                                    msg_id = 79;
                                                }
                                            } else {
                                                msg_id = 58;
                                            }
                                            if (msg_id != 0) {
                                                char buf[80];
                                                KEN::Ken_Get_Text_Message(owner, msg_id, buf, sizeof(buf));
                                                palette::Refresh_Palette();
                            GENDRAW::Message_Box(owner, buf);
                                                CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                            } else {
                                                if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                    Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_RETREAT, 0, 0, 0);
                                                }
                                                owner.Combat().combat_data[owner.Combat().cur_ship].is_retreating = 1;
                                                owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                next_ship_flag = Next_Ship(owner, active_player_id);
                                                if (MOX::net_flag != 0) {
                                                    NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                    CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                }
                                            }
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::board_button) {
                                        MOX::skan_flag = 0;
                                        if (CMBTFIR2::Already_Boarded(owner.Combat(), owner.Combat().cur_ship) != 0) {
                                            char buf[80];
                                            KEN::Ken_Get_Text_Message(owner, 60, buf, sizeof(buf));
                                            palette::Refresh_Palette();
                            GENDRAW::Message_Box(owner, buf);
                                            CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                            MOX::board_flag = 0;
                                        } else {
                                            Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                            Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::map_field) {
                                        COMBINIT::Snap_Center_Combat_Screen(owner, (MOX::map_x * 2) / 3, (MOX::map_y * 2 * owner.Combat().combat_grid_height) / (3 * ORIGINAL_COMBAT_GRID_HEIGHT));
                                        input_val = 0;
                                    }

                                    int16_t ptr_x = mouse::Pointer_X();
                                    if ((ptr_x < 5 && MOX::cur_combat_x > 0) ||
                                        (mouse::Pointer_X() > 635 && MOX::cur_combat_x < owner.Combat().combat_grid_width - COMBAT_GRID_VIEW_WIDTH) ||
                                        (mouse::Pointer_Y() < 5 && MOX::cur_combat_y > 0) ||
                                        (mouse::Pointer_Y() > 475 && MOX::cur_combat_y < owner.Combat().combat_grid_height - COMBAT_GRID_VIEW_HEIGHT)) {
                                        COMBINIT::Scroll_Combat_Screen(owner);
                                    }

                                    if (input_val == MOX::center_button) {
                                        COMBINIT::Snap_Center_Combat_Screen(owner, owner.Combat().combat_data[owner.Combat().cur_ship].x, owner.Combat().combat_data[owner.Combat().cur_ship].y);
                                    }

                                    if ((int16_t)(input_val + MOX::space_field) == 0) {
                                        int16_t face_x = MOX::cur_combat_x + MOX::xpos / 2;
                                        int16_t face_y = MOX::cur_combat_y + MOX::ypos / 2;
                                        int8_t original_owner = owner.Combat().combat_data[owner.Combat().cur_ship].owner.code;
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_TURN_TO_FACE, face_x, face_y, 0);
                                        }
                                        CMBTMOV1::Turn_To_Face(owner, owner.Combat().cur_ship, face_x, face_y);
                                        Advance_After_Ship_Owner_Change(owner, original_owner, active_player_id, &next_ship_flag);
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::space_field) {
                                        int16_t tx = MOX::cur_combat_x + MOX::xpos / 2;
                                        int16_t ty = MOX::cur_combat_y + MOX::ypos / 2;
                                        int16_t img_num = mouse::Get_Pointer_Image_Number();

                                        if (img_num >= 4 && img_num <= 11 && owner.Combat().combat_data[owner.Combat().cur_ship].size_class != 0) {
                                            if (owner.Combat().combat_data[owner.Combat().cur_ship].size_class <= 2) {
                                                tx = MOX::cur_combat_x - 1 + (MOX::xpos + 1) / 2;
                                                ty = MOX::cur_combat_y - 1 + (MOX::ypos + 1) / 2;
                                            } else {
                                                tx = MOX::cur_combat_x - 1 + MOX::xpos / 2;
                                                ty = MOX::cur_combat_y - 1 + MOX::ypos / 2;
                                            }
                                        }

                                        int16_t tgt_idx = -1;
                                        if (tx >= 0 && tx < owner.Combat().combat_grid_width && ty >= 0 && ty < owner.Combat().combat_grid_height) {
                                            tgt_idx = owner.Combat().combat_grid[tx][ty];
                                        }
                                        if (MOX::board_flag + MOX::skan_flag <= 0) {
                                            if (tgt_idx == 2000) {
                                                int8_t orig_owner = owner.Combat().combat_data[owner.Combat().cur_ship].owner.code;
                                                if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                    Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_MOVE_SHIP, tx, ty, 0);
                                                }
                                                int16_t move_cost = CMBTMOV1::Move_Cost(owner.Combat(), owner.Combat().cur_ship, tx, ty);
                                                if (owner.Combat().combat_data[owner.Combat().cur_ship].movement_left < 0) {
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].movement_left = 0;
                                                }
                                                int16_t used_tp1 = CMBTFIR2::Used_Teleporter(owner.Combat(), owner.Combat().cur_ship);
                                                int16_t act_cost = CMBTMOV1::Move_Ship(owner, owner.Combat().cur_ship, tx, ty, move_cost);
                                                int16_t used_tp2 = CMBTFIR2::Used_Teleporter(owner.Combat(), owner.Combat().cur_ship);
                                                if (used_tp1 == used_tp2) {
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].movement_left -= act_cost;
                                                    if (owner.Combat().combat_data[owner.Combat().cur_ship].movement_left < 0) {
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].movement_left = 0;
                                                    }
                                                }
                                                Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                                Advance_After_Ship_Owner_Change(owner, orig_owner, active_player_id, &next_ship_flag);
                                                if (MOX::net_flag != 0) {
                                                    NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                    CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                }
                                            } else if (tgt_idx >= 0 && tgt_idx < owner.Combat().combat_total_ship_count && owner.Combat().combat_data[tgt_idx].unit_status == 0) {
                                                if (owner.Combat().combat_data[owner.Combat().cur_ship].owner == owner.Combat().combat_data[tgt_idx].owner) {
                                                    if (MOX::combat_init == 0) {
                                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_SELECT_SHIP, tgt_idx, 0, 0);
                                                        }
                                                        Set_Cur_Ship_To(owner, tgt_idx);
                                                        if (MOX::net_flag != 0) {
                                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                        }
                                                    }
                                                } else {
                                                    if (CMBTMOV1::Ship_Is_In_Stasis(owner.Combat(), tgt_idx) != 0) {
                                                        char buf[80];
                                                        KEN::Ken_Get_Text_Message(owner, 61, buf, sizeof(buf));
                                                        palette::Set_Palette_Gradient(144, 32, 0, 0, 0, 0, 0, 0);
                                                        palette::Refresh_Palette();
                                                        if (GENDRAW::Do_Confirmation_Box(owner, buf) != 0) {
                                                            if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                                Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_REMOVE_STASIS, tgt_idx, 0, 0);
                                                            }
                                                            CMBTFIRE::Remove_Stasis_Beam(owner.Combat(), tgt_idx);
                                                            if (MOX::net_flag != 0) {
                                                                NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                                CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                            }
                                                        }
                                                        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                                    } else if (owner.Combat().combat_data[tgt_idx].special_status_flag == 4) {
                                                        char buf[80];
                                                        KEN::Ken_Get_Text_Message(owner, 80, buf, sizeof(buf));
                                                        palette::Refresh_Palette();
                GENDRAW::Message_Box(owner, buf);
                                                        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                                    } else {
                                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_FIRE_WEAPON, tgt_idx, 0, 0);
                                                        }
                                                        CMBTFIRE::Fire_Ship(owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, tgt_idx, owner.Combat().combat_data[tgt_idx].x * 20, owner.Combat().combat_data[tgt_idx].y * 20, 0);
                                                        Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                                        Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                        for (int16_t w = 0; w < 8; ++w) {
                                                            if (owner.Combat().combat_data[owner.Combat().cur_ship].weapons[w].active == 0) {
                                                                owner.Combat().combat_data[owner.Combat().cur_ship].weapons[w].active = 1;
                                                            }
                                                        }
                                                        if (MOX::net_flag != 0) {
                                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                                        }
                                                    }
                                                }
                                            }
                                        } else if (MOX::skan_flag != 0 && tgt_idx >= 0 && tgt_idx < owner.Combat().combat_total_ship_count && owner.Combat().combat_data[tgt_idx].unit_status == 0) {
                                            CMBTDRW1::Display_Combat_View_Ship(owner, tgt_idx);
                                        } else if (MOX::board_flag != 0 && tgt_idx >= 0 && tgt_idx < owner.Combat().combat_total_ship_count && owner.Combat().combat_data[tgt_idx].unit_status == 0) {
                                            Initiate_Boarding_Action(owner, owner.Combat().cur_ship, tgt_idx);
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == end_of_turn_button) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_END_TURN, MOX::cur_combat_x, MOX::cur_combat_y, 0);
                                        }
                                        if (MOX::combat_init == 0) {
                                            next_ship_flag = 1;
                                        } else {
                                            End_Side_Turn(owner.Combat());
                                            next_ship_flag = Next_Ship(owner, active_player_id);
                                        }
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        input_val = 0;
                                    }

                                    if (input_val == MOX::done_button) {
                                        if (MOX::net_flag != 0 && MOX::local_player != MOX::net_destination) {
                                            Send_Tactical_Combat_Message(owner, MOX::net_destination, TACTICAL_NET_MSG_SHIP_DONE, 0, 0, 0);
                                        }
                                        CMBTFIR2::Set_Combat_Ship_Done(owner.Combat(), owner.Combat().cur_ship);
                                        owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                        next_ship_flag = Next_Ship(owner, active_player_id);
                                        if (MOX::net_flag != 0) {
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                        fields::Set_Input_Delay(3);
                                    }

                                    if (next_ship_flag == 0) {
                                        if (MOX::FULL_DRAW_SCREEN_FLAG == 0 && owner.Combat().combat_data[owner.Combat().cur_ship].movement_left == m_left) {
                                            video::Set_Page_Off();
                                            CMBTDRW1::Draw_Main_Combat_Screen(owner);
                                            RUSS::Mox_Sync_Update(owner);
                                        } else {
                                            Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                            Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                            CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                        }
                                    }

                                } else {
                                    int16_t net_processed = 0;
                                    while (net_processed == 0) {
                                        if (MOX::tactical_net_choice == 0) {
                                            timer::Mark_Time();
                                            if (MOX::net_flag != 0) {
                                                if (Get_Tactical_Input(owner) == MOX::auto_button) {
                                                    CMBTAI::Toggle_Auto_Combat_Flags(owner);
                                                }
                                            }
                                            video::Set_Page_Off();
                                            CMBTDRW1::Draw_Main_Combat_Screen(owner);
                                            RUSS::Mox_Sync_Update(owner);
                                            Get_Tactical_Input(owner);
                                            timer::Release_Time(1);
                                        } else {
                                            net_processed = 1;
                                            COMBINIT::Snap_Center_Combat_Screen(owner, MOX::new_message.viewport_x + 16, MOX::new_message.viewport_y + 9);
                                            int16_t f10 = MOX::new_message.arg1;
                                            int16_t f12 = MOX::new_message.arg2;
                                            int16_t f14 = MOX::new_message.arg3;
                                            int16_t f8 = MOX::new_message.message_code;
                                        owner.world.random_seed = MOX::new_message.random_seed;
                                            struct_::Clear_Structure(&MOX::new_message, sizeof(MOX::new_message));

                                            NETMOX::Net_Debug_Log(
                                                "tactical action consume local_player=%d action=%d args=%d,%d,%d turn=%d cur_ship=%d cur_ptr=%d",
                                                (int)legacy_world::Encode_Player_Slot(MOX::local_player),
                                                (int)f8,
                                                f10,
                                                f12,
                                                f14,
                                                (int)owner.Combat().combat_turn,
                                                owner.Combat().cur_ship,
                                                (int)MOX::cur_ptr);
                                            switch (f8) {
                                                case TACTICAL_NET_MSG_SELF_DESTRUCT:
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].drive_current_hits = 0;
                                                    {
                                                        int8_t saved_ftl_type = owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type;
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type = 1;
                                                        CMBTFIRE::Destroy_Ship(owner.Combat(), owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), owner.Combat().cur_ship));
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].ftl_type = saved_ftl_type;
                                                    }
                                                    MOX::tactical_net_choice = TACTICAL_NET_MSG_SELF_DESTRUCT;
                                                    owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                    next_ship_flag = Next_Ship(owner, active_player_id);
                                                    break;
                                                case TACTICAL_NET_MSG_AUTO_TURN:
                                                    CMBTAI::Do_Auto_Ship_Turn(owner);
                                                    owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                    next_ship_flag = Advance_Next_Ship(owner,
                                                        active_player_id,
                                                        COMBAT_SHIP_ACTION_AUTOMATIC);
                                                    break;
                                                case TACTICAL_NET_MSG_SHIP_DONE:
                                                    owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                    next_ship_flag = Next_Ship(owner, active_player_id);
                                                    break;
                                                case TACTICAL_NET_MSG_MOVE_SHIP: {
                                                    int8_t orig_owner = owner.Combat().combat_data[owner.Combat().cur_ship].owner.code;
                                                    int16_t move_cost = CMBTMOV1::Move_Cost(owner.Combat(), owner.Combat().cur_ship, f10, f12);
                                                    if (owner.Combat().combat_data[owner.Combat().cur_ship].movement_left < 0) {
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].movement_left = 0;
                                                    }
                                                    int16_t used_tp1 = CMBTFIR2::Used_Teleporter(owner.Combat(), owner.Combat().cur_ship);
                                                    int16_t act_cost = CMBTMOV1::Move_Ship(owner, owner.Combat().cur_ship, f10, f12, move_cost);
                                                    int16_t used_tp2 = CMBTFIR2::Used_Teleporter(owner.Combat(), owner.Combat().cur_ship);
                                                    if (used_tp1 == used_tp2) {
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].movement_left -= act_cost;
                                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].movement_left < 0) {
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].movement_left = 0;
                                                        }
                                                    }
                                                    Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                    CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                                                    Advance_After_Ship_Owner_Change(owner, orig_owner, active_player_id, &next_ship_flag);
                                                    break;
                                                }
                                                case TACTICAL_NET_MSG_FIRE_WEAPON:
                                                    if (f12 == 0) {
                                                        CMBTFIRE::Fire_Ship(owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, f10, owner.Combat().combat_data[f10].x * 20, owner.Combat().combat_data[f10].y * 20, f12);
                                                    } else {
                                                        CMBTFIRE::Fire_Ship(owner, owner.Combat().cur_ship, owner.Combat().combat_data[owner.Combat().cur_ship].x * 20, owner.Combat().combat_data[owner.Combat().cur_ship].y * 20, f10, owner.Combat().missile[f10].x, owner.Combat().missile[f10].y, f12);
                                                    }
                                                    Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                                    Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                    for (int16_t i = 0; i < 8; ++i) {
                                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].weapons[i].active == 0) {
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].weapons[i].active = 1;
                                                        }
                                                    }
                                                    break;
                                                case TACTICAL_NET_MSG_CYCLE_MISSILE_WARNING:
                                                    MOX::missile_warning = (MOX::missile_warning + 1) % 3;
                                                    Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                                                    Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                                                    break;
                                                case TACTICAL_NET_MSG_TOGGLE_AUTO_COMBAT:
                                                    fields::Clear_Fields();
                                                    MOX::auto_button = fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
                                                    if (owner.Combat().combat_data[owner.Combat().cur_ship].owner == owner.Combat().attacking_faction) {
                                                        MOX::auto_combat_flag[0] = 1 - MOX::auto_combat_flag[0];
                                                        MOX::auto_combat = MOX::auto_combat_flag[0];
                                                    } else {
                                                        MOX::auto_combat_flag[1] = 1 - MOX::auto_combat_flag[1];
                                                        MOX::auto_combat = MOX::auto_combat_flag[1];
                                                    }
                                                    break;
                                                case TACTICAL_NET_MSG_WAIT:
                                                    next_ship_flag = Advance_Next_Ship(owner,
                                                        active_player_id,
                                                        COMBAT_SHIP_ACTION_WAIT);
                                                    break;
                                                case TACTICAL_NET_MSG_SIDE_WAIT:
                                                    next_ship_flag = Finish_Next_Ship(owner,
                                                        Select_After_Combat_Side_Wait(owner.Combat(), owner.world));
                                                    break;
                                                case TACTICAL_NET_MSG_TOGGLE_WEAPON:
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].weapons[f10].active -= 1;
                                                    if (owner.Combat().combat_data[owner.Combat().cur_ship].weapons[f10].active < -1) {
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].weapons[f10].active = 1;
                                                    }
                                                    break;
                                                case TACTICAL_NET_MSG_RETREAT:
                                                    owner.Combat().combat_data[owner.Combat().cur_ship].is_retreating = 1;
                                                    owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                                                    next_ship_flag = Next_Ship(owner, active_player_id);
                                                    break;
                                                case TACTICAL_NET_MSG_TURN_TO_FACE: {
                                                    int8_t original_owner = owner.Combat().combat_data[owner.Combat().cur_ship].owner.code;
                                                    CMBTMOV1::Turn_To_Face(owner, owner.Combat().cur_ship, f10, f12);
                                                    Advance_After_Ship_Owner_Change(owner, original_owner, active_player_id, &next_ship_flag);
                                                    break;
                                                }
                                                case TACTICAL_NET_MSG_REMOVE_STASIS:
                                                    CMBTFIRE::Remove_Stasis_Beam(owner.Combat(), f10);
                                                    break;
                                                case TACTICAL_NET_MSG_SELECT_SHIP:
                                                    if (MOX::combat_init == 0) {
                                                        Set_Cur_Ship_To(owner, f10);
                                                    }
                                                    break;
                                                case TACTICAL_NET_MSG_BOARDING_ACTION:
                                                    if (f14 == 1) {
                                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag == 1) {
                                                            if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                                                                CMBTSPEC::Draw_Cloak(owner.Combat(), owner, owner.Combat().cur_ship, 2);
                                                            }
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag = 2;
                                                            Recalculate_Combat_Ship(owner.world, owner.Combat(), owner.Combat().cur_ship);
                                                        } else if (owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag == 4) {
                                                            if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                                                                CMBTSPEC::Draw_Cloak(owner.Combat(), owner, owner.Combat().cur_ship, 5);
                                                            }
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag = 6;
                                                        }
                                                        CMBTFIR2::Set_Boarded_Flag(owner.Combat(), owner.Combat().cur_ship);
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].marine_count -= (int8_t)f12;
                                                        CMBTFIR2::Resolve_Raid(owner, owner.Combat().cur_ship, f10, &f12);
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].marine_count += (int8_t)f12;
                                                    } else {
                                                        if (owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag == 1) {
                                                            if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                                                                CMBTSPEC::Draw_Cloak(owner.Combat(), owner, owner.Combat().cur_ship, 2);
                                                            }
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag = 2;
                                                            Recalculate_Combat_Ship(owner.world, owner.Combat(), owner.Combat().cur_ship);
                                                        } else if (owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag == 4) {
                                                            if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                                                                CMBTSPEC::Draw_Cloak(owner.Combat(), owner, owner.Combat().cur_ship, 5);
                                                            }
                                                            owner.Combat().combat_data[owner.Combat().cur_ship].special_status_flag = 6;
                                                        }
                                                        CMBTFIR2::Set_Boarded_Flag(owner.Combat(), owner.Combat().cur_ship);
                                                        owner.Combat().combat_data[owner.Combat().cur_ship].marine_count -= (int8_t)f12;
                                                        CMBTFIR2::Resolve_Capture(owner, owner.Combat().cur_ship, f10, f12, owner.Combat().combat_data[f10].x * 20, owner.Combat().combat_data[f10].y * 20);
                                                    }
                                                    break;
                                                case TACTICAL_NET_MSG_END_TURN:
                                                    if (MOX::combat_init == 0) {
                                                        next_ship_flag = 1;
                                                    } else {
                                                        End_Side_Turn(owner.Combat());
                                                        next_ship_flag = Next_Ship(owner, active_player_id);
                                                    }
                                                    break;
                                            }
                                            MOX::tactical_net_choice = 0;
                                            NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                                            CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
                                        }
                                    }
                                }
                            }
                        } else {
                            owner.Combat().ship_turn_order[MOX::cur_ptr] = -1;
                            next_ship_flag = Next_Ship(owner, active_player_id);
                        }
                    }

                    if (next_ship_flag == 0) {
                        if (MOX::FULL_DRAW_SCREEN_FLAG == 0 && owner.Combat().combat_data[owner.Combat().cur_ship].movement_left == m_left) {
                            video::Set_Page_Off();
                            CMBTDRW1::Draw_Main_Combat_Screen(owner);
                            RUSS::Mox_Sync_Update(owner);
                        } else {
                            Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
                            Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
                            CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                        }
                    }
                    timer::Release_Time(1);
                }
            }
        }

        if (MOX::combat_init == 0 && owner.Combat().combat_total_ship_count > 0) {
            for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                if (Combat_Ship_Participates_In_Current_Pass(owner.Combat(), i)) {
                    if (absorber_keep_charge == 0 &&
                        owner.Combat().combat_data[i].owner.code == active_player_id) {
                        owner.Combat().combat_data[i].reflected_damage_pool = 0;
                    }
                }
            }
        }

        Seeking_Missiles(owner, active_owner, time_warp_only != 0);

        if (owner.Combat().combat_total_ship_count > 0) {
            for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                if (Combat_Ship_Participates_In_Current_Pass(owner.Combat(), i)) {
                    if (MOX::combat_init != 0 ||
                        owner.Combat().combat_data[i].owner.code == active_player_id) {
                        for (int16_t j = 0; j < 8; ++j) {
                            if (owner.Combat().combat_data[i].weapons[j].status == 2) {
                                owner.Combat().combat_data[i].weapons[j].status = 1;
                            }
                        }
                        Update_Ordinary_Cloak(owner, i);
                        const int8_t rephase_state =
                            rephase_cloak_next_turn != 0 ? 6 : 7;
                        if (owner.Combat().combat_data[i].special_status_flag == rephase_state &&
                            owner.Combat().combat_data[i].special_status_timer > 0 &&
                            COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(),
                                i, SPECIAL_PHASING_CLOAK) != 0) {
                            CMBTSPEC::Draw_Cloak(owner.Combat(), owner, i, 4);
                            owner.Combat().combat_data[i].special_status_flag = 4;

                            const uint16_t tractor_target_idx = owner.Combat().combat_data[i].special_cooldown;
                            owner.Combat().combat_data[i].special_cooldown = COMBAT_SHIP_NONE;
                            if (tractor_target_idx < owner.Combat().combat_total_ship_count) {
                                Recalculate_Combat_Ship(owner.world, owner.Combat(), tractor_target_idx);
                            }

                            for (int16_t tractor_ship_idx = 0;
                                 tractor_ship_idx < owner.Combat().combat_total_ship_count;
                                 ++tractor_ship_idx) {
                                if (owner.Combat().combat_data[tractor_ship_idx].special_cooldown == i) {
                                    owner.Combat().combat_data[tractor_ship_idx].special_cooldown = COMBAT_SHIP_NONE;
                                }
                            }

                            Recalculate_Combat_Ship(owner.world, owner.Combat(), i);
                            CMBTDRW1::Refresh_Combat_Screen_Full(owner);

                            for (int16_t m = 0; m < MAX_COMBAT_FLYERS; ++m) {
                                if (owner.Combat().missile[m].type > 0 && owner.Combat().missile[m].target_unit_idx == i && owner.Combat().missile[m].source_unit_idx != i) {
                                    CMBTMIS::Retarget_Missile(owner.world, owner.Combat(), m);
                                }
                            }
                        }
                        owner.Combat().combat_data[i].ai_range_tactic = (int8_t)CMBTFIR2::Max_Defensive_Fire_Range(owner.world, owner.Combat(), i);
                    }
                }
            }
        }

        if (MOX::net_flag != 0) {
            if (legacy_world::Encode_Player_Slot(MOX::local_player) != active_player_id) {
                MOX::msl_impact_warning_flag = MOX::saved_msl_warn;
            }
            if (MOX::net_flag != 0) {
                NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
            }
        }
        owner.Combat().time_warp_phase_active = false;
    }

    static int16_t Finish_Next_Ship(game::s_game& owner, int16_t result) {
        if (result == 0) {
            if ((MOX::combat_init != 0 && center_on_next_ship) ||
                (CMBTDRW1::Ship_Completely_On_Screen(owner.Combat(), owner.world, owner.Combat().cur_ship) == 0 &&
                    COMBAT1::start_of_turn != 0)) {
                COMBINIT::Snap_Center_Combat_Screen(owner, owner.Combat().combat_data[owner.Combat().cur_ship].x, owner.Combat().combat_data[owner.Combat().cur_ship].y);
            }

            COMBAT1::Add_Tactical_Combat_Fields(owner.Combat(), owner.world);
            COMBAT1::Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
            CMBTDRW1::Refresh_Combat_Screen_Full(owner);

            int8_t ship_owner = owner.Combat().combat_data[owner.Combat().cur_ship].owner.code;
            if (ship_owner == owner.Combat().attacking_faction.code) {
                MOX::auto_combat = MOX::auto_combat_flag[0];
            } else {
                MOX::auto_combat = MOX::auto_combat_flag[1];
            }

            if (MOX::net_flag != 0) {
                if (ship_owner == owner.Combat().attacking_faction.code) {
                    MOX::net_destination = factions::Player(owner.Combat().defending_faction);
                } else {
                    MOX::net_destination = factions::Player(owner.Combat().attacking_faction);
                }

                if (ship_owner == legacy_world::Encode_Player_Slot(MOX::local_player)) {
                    MOX::msl_impact_warning_flag = MOX::saved_msl_warning;
                    NETMOX::Mox_Send_Message(owner, owner.world.players.at(MOX::net_destination.id).network_player_id, TACTICAL_NET_PACKET_MISSILE_WARNING, &MOX::msl_impact_warning_flag, sizeof(MOX::msl_impact_warning_flag));
                }
                NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
            }
        }

        if (MOX::super_fast_flag != 0) {
            CMBTDRW1::Draw_Super_Fast_Screen(owner);
        }
        return result;
    }

    static int16_t Advance_Next_Ship(game::s_game& owner,
        int16_t active_player_id, COMBAT_SHIP_ACTION action) {
        (void)active_player_id;
        if (ship_initiative == 2) {
            return Finish_Next_Ship(owner, Select_Next_Strict_Ship(owner.Combat(), owner.world, action));
        }
        return Finish_Next_Ship(owner, Select_Next_Classic_Ship(owner.Combat(), owner.world, action));
    }

    int16_t Next_Ship(game::s_game& owner, int16_t unused_player_idx) {
        return Advance_Next_Ship(
            owner, unused_player_idx, COMBAT_SHIP_ACTION_DONE);
    }

    static void Retreat_Ship(game::s_game& owner, int16_t ship_idx) {
        if (!Validate_Retreating_Ship(owner.Combat(), owner.world, ship_idx)) {
            return;
        }

        s_combat_data* ship = &owner.Combat().combat_data[ship_idx];

        if (MOX::apply_damage_to_planet == 1) {
            if (MOX::super_fast_flag == 0) {
                COMBINIT::Snap_Center_Combat_Screen(owner, ship->x, ship->y);
            }

            // Turning to the side's map edge is a rule (missile hits and defensive
            // fire), so it happens in super-fast mode too.
            const int16_t exit_facing = (owner.Combat().attacking_faction == ship->owner) ? 8 : 0;
            if (ship->facing_dir != exit_facing) {
                CMBTMOV1::Rotate_Ship(owner,
                    ship_idx, exit_facing, MOX::cur_combat_x * -20 + ship->x * 20, MOX::cur_combat_y * -20 + ship->y * 20);
            }
            if (!Validate_Retreating_Ship(owner.Combat(), owner.world, ship_idx)) {
                return;
            }

            if (MOX::super_fast_flag == 0) {
                CMBTDRW1::Draw_Retreating_Ship(owner, ship_idx);
            }
        }

        Complete_Tactical_Retreat(owner.world, owner.Combat(), ship_idx, MOX::ordnance_bonus);
    }

    void __cdecl Add_Missile_Fields(game::s_combat_context& combat_state) {
        MOX::cur_missile_count = 0;

        graphics::Set_Window(0, 0, 0x27F, 0x15E);
        video::Clip_On();

        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            s_missile* missile = &combat_state.missile[i];

            if (missile->type > 0 && CMBTMIS::On_Combat_Screen((missile->x - 8) / 20, (missile->y - 8) / 20)) {
                int16_t local_x = missile->x - (MOX::cur_combat_x * 20);
                int16_t local_y = missile->y - (MOX::cur_combat_y * 20);

                MOX::missile_field[i] = fields::Add_Clipped_Hidden_Field(
                    local_x - 16,
                    local_y - 16,
                    local_x - 8,
                    local_y - 8,
                    "",
                    0);

                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].x1 = local_x - 16;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].x2 = local_x - 8;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].y1 = local_y - 16;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].y2 = local_y - 8;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].frame = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].icon = 12;

                MOX::cur_missile_count++;
            } else {
                MOX::missile_field[i] = -1000;

                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].x1 = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].x2 = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].y1 = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].y2 = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].frame = 0;
                MOX::combat_mouse_grid[i + COMBAT_MOUSE_FLYER_BASE].icon = 0;
            }
        }

        video::Clip_Off();
        graphics::Reset_Window();
    }

    void __cdecl Assign_Mouse_Images(game::s_combat_context& combat_state) {
        if (MOX::game_type != 1 && combat_state.combat_data[combat_state.cur_ship].owner.code != legacy_world::Encode_Player_Slot(MOX::local_player)) {
            MOX::cmbt_mouse_list_clock.icon = MOX::combat_clock_frame;
            mouse::Set_Mouse_List(&MOX::cmbt_mouse_list_clock, 1);
            return;
        }

        if (MOX::order_info_flag != 1) {
            mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
            return;
        }

        int grid_idx = 1;
        int16_t x_val = 0;

        for (int i = 0; i < COMBAT_GRID_VIEW_WIDTH; ++i) {
            int16_t y_val = 0;
            for (int j = 0; j < COMBAT_GRID_VIEW_HEIGHT; ++j) {
                MOX::combat_mouse_grid[grid_idx].x1 = x_val;
                MOX::combat_mouse_grid[grid_idx].x2 = x_val + 0x13;
                MOX::combat_mouse_grid[grid_idx].y1 = y_val;

                if (j == COMBAT_GRID_VIEW_MAX_Y) {
                    MOX::combat_mouse_grid[grid_idx].y2 = y_val + 0x16;
                } else {
                    MOX::combat_mouse_grid[grid_idx].y2 = y_val + 0x13;
                }

                grid_idx++;
                y_val += 0x14;
            }
            x_val += 0x14;
        }

        int16_t size_info = 0;
        if (combat_state.combat_data[combat_state.cur_ship].size_class > 0) {
            if (combat_state.combat_data[combat_state.cur_ship].size_class <= 2) {
                size_info = 10;
            } else {
                size_info = 20;
            }
        }

        for (int grid_x = COMBAT_GRID_VIEW_MAX_X; grid_x >= 0; --grid_x) {
            for (int grid_y = COMBAT_GRID_VIEW_MAX_Y; grid_y >= 0; --grid_y) {
                int idx = grid_x * COMBAT_GRID_VIEW_HEIGHT + grid_y + 1;
                int16_t target_ship = -1;
                int16_t world_x = grid_x + MOX::cur_combat_x;
                int16_t world_y = grid_y + MOX::cur_combat_y;

                if (world_x >= 0 && world_x < combat_state.combat_grid_width && world_y >= 0 && world_y < combat_state.combat_grid_height) {
                    target_ship = combat_state.combat_grid[world_x][world_y];
                }

                if (MOX::skan_flag == 1) {
                    if (target_ship < 0 || target_ship >= combat_state.combat_total_ship_count) {
                        MOX::combat_mouse_grid[idx].icon = 14;
                        MOX::combat_mouse_grid[idx].frame = 12;
                    } else {
                        MOX::combat_mouse_grid[idx].icon = 13;
                        MOX::combat_mouse_grid[idx].frame = 12;
                    }
                } else if (MOX::board_flag == 1) {
                    if (target_ship < 0 || target_ship >= combat_state.combat_total_ship_count ||
                        combat_state.combat_data[target_ship].owner == combat_state.combat_data[combat_state.cur_ship].owner) {
                        MOX::combat_mouse_grid[idx].icon = 2;
                        MOX::combat_mouse_grid[idx].frame = 12;
                    } else {
                        MOX::combat_mouse_grid[idx].icon = 3;
                        MOX::combat_mouse_grid[idx].frame = 12;
                    }
                } else {
                    if (target_ship < 0) {
                        MOX::combat_mouse_grid[idx].icon = 2;
                        MOX::combat_mouse_grid[idx].frame = 12;
                    } else if (target_ship >= combat_state.combat_total_ship_count) {
                        if (target_ship == 2000) {
                            int16_t facing = CMBTMOV1::Get_Facing(
                                combat_state.combat_data[combat_state.cur_ship].x,
                                combat_state.combat_data[combat_state.cur_ship].y,
                                MOX::cur_combat_x + grid_x,
                                MOX::cur_combat_y + grid_y);
                            MOX::combat_mouse_grid[idx].icon = (facing / 2) + 4;
                            MOX::combat_mouse_grid[idx].frame = 12;
                        }
                    } else {
                        if (combat_state.combat_data[target_ship].owner == combat_state.combat_data[combat_state.cur_ship].owner) {
                            if (target_ship == combat_state.cur_ship) {
                                MOX::combat_mouse_grid[idx].icon = 2;
                                MOX::combat_mouse_grid[idx].frame = 12;
                            } else {
                                MOX::combat_mouse_grid[idx].icon = 1;
                                MOX::combat_mouse_grid[idx].frame = 0;
                            }
                        } else {
                            if (CMBTMOV1::Ship_Is_In_Stasis(combat_state, target_ship) == 0) {
                                MOX::combat_mouse_grid[idx].icon = 12;
                                MOX::combat_mouse_grid[idx].frame = 12;
                            } else {
                                MOX::combat_mouse_grid[idx].icon = 1;
                                MOX::combat_mouse_grid[idx].frame = 0;
                            }
                        }
                    }
                }
            }
        }

        if (size_info > 0) {
            int idx_base = 558;
            int16_t x_val_base = size_info + 620;

            for (int grid_x = COMBAT_GRID_VIEW_MAX_X; grid_x >= 0; --grid_x) {
                int16_t y_end = size_info + 340;

                for (int grid_y = COMBAT_GRID_VIEW_MAX_Y; grid_y >= 0; --grid_y) {
                    int idx = idx_base + grid_y + 1;
                    int16_t icon = MOX::combat_mouse_grid[idx].icon;

                    if (icon >= 4 && icon <= 11) {
                        if (size_info == 20) {
                            if (grid_x < COMBAT_GRID_VIEW_MAX_X && grid_y < COMBAT_GRID_VIEW_MAX_Y) {
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].icon = icon;
                            }
                        } else if (size_info == 10) {
                            int16_t icon19 = MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].icon;
                            if (icon19 < 4 || icon19 > 11) {
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].x1 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].x2 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].y1 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT + 1].y2 = 0;
                            }

                            int16_t icon1 = MOX::combat_mouse_grid[idx + 1].icon;
                            if (icon1 < 4 || icon1 > 11) {
                                MOX::combat_mouse_grid[idx + 1].x1 = 0;
                                MOX::combat_mouse_grid[idx + 1].x2 = 0;
                                MOX::combat_mouse_grid[idx + 1].y1 = 0;
                                MOX::combat_mouse_grid[idx + 1].y2 = 0;
                            }

                            int16_t icon18 = MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT].icon;
                            if (icon18 < 4 || icon18 > 11) {
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT].x1 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT].x2 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT].y1 = 0;
                                MOX::combat_mouse_grid[idx + COMBAT_GRID_VIEW_HEIGHT].y2 = 0;
                            }
                        }

                        MOX::combat_mouse_grid[idx].x1 = x_val_base;
                        MOX::combat_mouse_grid[idx].x2 = x_val_base + 0x13;
                        MOX::combat_mouse_grid[idx].y1 = y_end;
                        MOX::combat_mouse_grid[idx].y2 = y_end + 0x13;
                    }
                    y_end -= 20;
                }
                x_val_base -= 20;
                idx_base -= COMBAT_GRID_VIEW_HEIGHT;
            }
        }

        mouse::Set_Mouse_List(MOX::combat_mouse_grid, COMBAT_MOUSE_COUNT);
    }

    void Set_Cur_Ship_To(game::s_game& owner, int16_t ship_idx) {
        const auto& world = owner.world;
        if (ship_idx == 0) {
            if (CMBTFIRE::Combat_Planet_Defenses(world, owner.Combat()) <= 0) {
                return;
            }
        }

        int16_t cur_ptr_idx = -1;
        int16_t total_ships = owner.Combat().combat_total_ship_count;

        for (int16_t i = 0; i < total_ships; ++i) {
            int16_t order_val = owner.Combat().ship_turn_order[i];
            if (order_val == -10) {
                break;
            }
            if (ship_idx == order_val) {
                cur_ptr_idx = i;
            }
        }

        if (cur_ptr_idx == -1) {
            for (int16_t i = 0; i < total_ships; ++i) {
                if (owner.Combat().ship_turn_order[i] == -1) {
                    cur_ptr_idx = i;
                    owner.Combat().ship_turn_order[i] = ship_idx;
                    break;
                }
            }
        }

        MOX::cur_ptr = cur_ptr_idx;
        owner.Combat().cur_ship = ship_idx;

        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
    }

    void Assign_Combat_Grids(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t active_ship_idx) {
        Rebuild_Combat_Occupancy(world, combat_state, active_ship_idx,
            MOX::order_info_flag == 1, MOX::skan_flag == 1 || MOX::board_flag == 1);
        if (combat_state.cur_ship == active_ship_idx && active_ship_idx >= 0) {
            COMBAT1::Set_Legal_Moves(combat_state, active_ship_idx, combat_state.combat_data[active_ship_idx].movement_left, 1);
            COMBAT1::Assign_Mouse_Images(combat_state);
        }
    }

    void Rebuild_Combat_Occupancy(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t active_ship_idx, bool populate, bool expand_active) {
        for (int16_t x = 0; x < combat.combat_grid_width; ++x) {
            std::fill_n(combat.combat_grid[x], combat.combat_grid_height, int16_t{-1});
        }
        if (!populate) return;

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if (ship.unit_status != 0) continue;
            int16_t width = 1;
            if (i != active_ship_idx || expand_active) {
                if (i == 0) {
                    const auto size = combat.cmbt_colony_id == game::NO_COLONY ? PLANET_SIZE_MEDIUM :
                        world.planets.at(world.colonies.at(combat.cmbt_colony_id).planet_id).size;
                    switch (size) {
                        case PLANET_SIZE_TINY: width = 3; break;
                        case PLANET_SIZE_SMALL: width = 4; break;
                        case PLANET_SIZE_LARGE: width = 7; break;
                        case PLANET_SIZE_HUGE: width = 8; break;
                        default: width = 6; break;
                    }
                } else {
                    const auto dim = (ship.size_class + 1) / 2;
                    width = dim == 1 ? 2 : (dim == 2 || dim == 3 ? 3 : 1);
                }
            }
            for (int16_t x = 0; x < width; ++x) {
                for (int16_t y = 0; y < width; ++y) combat.combat_grid[ship.x + x][ship.y + y] = i;
            }
        }
    }

    int16_t __cdecl Ship_Initiative_Value(game::s_combat_context& combat_state, int16_t ship_idx) {
        int16_t initiative = -5;

        if (ship_idx != -1) {
            s_combat_data* ship = &combat_state.combat_data[ship_idx];
            initiative = (ship->tac_val_attack / 10) + ship->current_speed;
        }

        return initiative;
    }


} // namespace COMBAT1
