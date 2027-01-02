#include "pch.h"
#include "session_packet_serialization.h"
#include "legacy_ids.h"

namespace DIP_SCRN {
    t_system_demand_prompt system_demand_prompt = nullptr;
    bool Commit_System_Offer(game::s_game_state& world, game::id_star selected, game::id_player giver, game::id_player receiver) {
        if (!COLCALC::May_Surrender_Star(world, selected, giver, receiver)) return false;
        COLCALC::Surrender_Star(world, selected, giver, receiver);
        return true;
    }
    s_mouse_list diplomacy_hand_mouse = {19, 0, 0, 0, 639, 479};
    s_mouse_list diplomacy_blank_mouse = {0, 0, 0, 0, 639, 479};
    uint8_t noreport = 0;
    uint8_t ambassador_option;
    int16_t main_diplomacy_help_entry[8] = {567, 568, 569, 570, 571, 572, 573, 574};
    int16_t response_message;
    uint16_t synch_up_established_flag;
    int16_t old_response_message;
    int16_t propose_treaty_help_entry[7] = {576, 577, 578, 579, 580, 613, 0};
    char* main_diplomacy_title;
    char* propose_treaty_title;
    game::id_player talker_ambassador;
    int16_t diplomacy_current_music;
    int16_t net_diplomacy_esc_pressed;
    uint8_t target_tech_list[TECH_APP_COUNT];
    game::id_player listen_ambassador;
    int16_t exchange_tech_count;
    char* main_diplomacy_list[9];
    char* propose_treaty_diplomacy_list[7];
    uint8_t exchange_tech_list[TECH_APP_COUNT];
    char chat_message[100];
    int16_t diplomacy_quit_chat_field;
    int16_t net_diplomacy_treaty_type;
    int16_t diplomacy_chat_field;
    char net_diplomacy_chat_message[100];
    char* player_number_name_buffer;
    char* player_name_ambassador_buffer;
    char receive_chat_message[110];
    game::id_player current_ambassador;
    char diplomacy_message[250];
    int16_t main_net_diplomacy_help_entry[10] = {567, 568, 569, 570, 571, 572, 573, -1, -1, 574};
    int16_t net_diplomacy_tech_offered;
    const char s_empty_string_00551100[] = "";
    const char s_empty_string[] = "";
    const char s_empty[] = "";
    const char s_jimtext_lbx[] = "jimtext.lbx";
    const char s__00551100[] = "";
    const char s_jimtext2_lbx_00552340[] = "jimtext2.lbx";
    const char s_jimtext2_lbx[] = "jimtext2.lbx";
    const char s_jimtext_lbx_00552360[] = "jimtext.lbx";
    const char s__d_BC_00552384[] = "  %d BC";
    const char s_fmt_s_0055236c[] = "  %s";
    const char s__s_0055236c[] = "  %s";
    const char s_fmt_d_bc_00552384[] = "  %d BC";
    const char s_fmt_BC[] = "%d BC";
    const char s_fmt_comma[] = "%d,%d";
    const char s_fmt_dot[] = "%d.%d";
    const char s_FWEE[] = "FWEE!";
    const char s_DIPLOMSP_LBX[] = "DIPLOMSP.LBX";
    const char s_DIPLOMSI_LBX[] = "DIPLOMSI.LBX";
    const char s_DIPLOMSS_LBX[] = "DIPLOMSS.LBX";
    const char s_DIPLOMSF_LBX[] = "DIPLOMSF.LBX";
    const char s_DIPLOMSG_LBX[] = "DIPLOMSG.LBX";
    const char s_DIPLOMSE_LBX[] = "DIPLOMSE.LBX";
    uint16_t chat_width;
    uint16_t chat_base_y;
    uint16_t chat_base_x;
    uint16_t chat_height;
    uint8_t chat_mode_flag;
    s_colors diplomacy_normal_colors = {{248, 253, 253, 253, 253, 253, 253, 253}};
    s_colors diplomacy_highlight_colors = {{250, 255, 255, 255, 255, 255, 255, 255}};
    s_colors diplomacy_special_colors = {{248, 250, 250, 250, 250, 250, 250, 250}};
    int16_t break_treaty_help_entry[7] = {582, 583, 584, 585, 586, 613, -1};
    char* break_treaty_title;
    char* break_treaty_diplomacy_list[7];
    char diplomacy_list_choice[15][50];
    s_help_box jim_help_list[15];
    int16_t demand_help_entry[11] = {588, 589, 590, 591, 592, 593, 594, 595, 596, 613, 0};
    int16_t main_repulsive_diplomacy_help_entry[7] = {578, 572, 573, 574, 0, 0, 0};
    int16_t main_net_repulsive_diplomacy_help_entry[7] = {578, 572, 573, -1, 574, 0, 0};
    char* main_repulsive_diplomacy_list[7];
    char* main_net_repulsive_diplomacy_list[6];
    s_dipscrn_net_message net_diplomacy_message;
    int16_t offer_help_entry[7] = {598, 599, 600, 601, 602, 613, -1};
    char* offer_diplomacy_list[7];
    char* offer_title;
    game::id_planet diplomacy_system_planet_list[5];
    int16_t diplomacy_system_population;
    game::id_player diplomacy_system_receiver;
    int16_t diplomacy_system_planet_count;
    int16_t diplomacy_scan_input_flag;
    game::id_player diplomacy_system_giver;
    char* demand_diplomacy_list[11];
    char* net_listen_mode_option_buffer;
    char* system_unsurrenderable_buffer;
    char* main_net_diplomacy_list[11];
    char* demand_title;
    char* agree_diplomacy_list[4];
    char* system_cancel_buffer;
    game::id_planet diplomacy_system_capitol = game::NO_PLANET;
    s_animation_header* diplomacy_system_star_background_seg;
    int16_t diplomacy_system_fields[MAX_STARS];
    uint8_t* diplomacy_mouse_bitmap;
    char* system_homeworld_buffer;
    int16_t diplomacy_good_music;
    char* statement_research_treaty_buffer;
    int16_t diplomacy_bad_music;
    char* choose_a_system_buffer;
    char* enter_your_message_buffer;
    char* statement_trade_treaty_buffer;
    char* system_million_colonists_buffer;
    char* net_listen_mode_good_bye_buffer;
    char* system_x_star_system_buffer;
    char* percent_tribute_treaty_buffer;
    char* you_were_framed_buffer;

    void Diplomacy_Load_New_Ambassador(game::s_game& owner, game::id_player player) {
        const auto& ambassador = owner.world.players.at(player.id);
        mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_blank_mouse, 1);
        fields::Deactivate_Auto_Function();
        fields::Clear_Fields();
        ERIC::Set_Fade_Percent(0);
        ERIC::Fast_Fade_Out(owner);
        DIP_SCRN::Diplomacy_Mouse_Init(owner, player);

        const auto race = ambassador.race;

        file_ani::Open_File_Animation("DIPLOMAT.LBX", (uint16_t)race * 2 + 13);
        video::Set_Page_Off();
        file_ani::Draw_File_Animation();
        video::Copy_Off_To_Back();

        DIP_SCRN::current_ambassador = player;

        file_ani::Open_File_Animation("DIPLOMAT.LBX", (uint16_t)race * 2 + 14);
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        file_ani::Draw_File_Animation_Stencil();
    }

    /**
     * @brief Prepares a diplomatic gift offer message based on the gift type.
     * 
     * @param player_idx The index of the player offering the gift.
     * @param offer_type The type of gift (1: BC, 2: Peace/Treaty, 3: Tech, 4: System).
     * @param value The amount of BC, tech index, or star system index.
     */
    void Get_Human_Offer_Gift_Message(game::s_game& owner, game::id_player player, int16_t offer_type, int16_t value) {
        const auto& world = owner.world;
        switch (offer_type) {
            case 1:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 18 /* 0x12 */, diplomacy_message, sizeof(diplomacy_message));
                JIM::Decode_Text_Name_And_Stat(world, diplomacy_message, player, value, 250);
                break;

            case 2:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 15 /* 0x0F */, diplomacy_message, sizeof(diplomacy_message));
                if (value == 1) {
                    JIM::Decode_Text_Name_And_Stat(world, diplomacy_message, player, 5, 250);
                } else {
                    JIM::Decode_Text_Name_And_Stat(world, diplomacy_message, player, 10, 250);
                }
                break;

            case 3:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 16 /* 0x10 */, diplomacy_message, sizeof(diplomacy_message));
                JIM::Decode_Text_Name_And_Tech(world, diplomacy_message, player, value, 250);
                break;

            case 4:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 17 /* 0x11 */, diplomacy_message, sizeof(diplomacy_message));
                JIM::Decode_Text_Name_And_System(world, diplomacy_message, player, value, 250);
                break;

            default:
                break;
        }
    }

    void Diplomacy_Break_Treaty_Resolution(game::s_game& owner, game::id_player sender, game::id_player target, int16_t treaty_type) {
        auto& world = owner.world;
        const auto sender_id = sender.id;
        const auto target_id = target.id;
        if (world.players[target_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
            if (MOX::game_type == 1) {
                Diplomacy_Load_New_Ambassador(owner, sender);
                Get_Human_Break_Treaty_Message(owner, target, treaty_type);
                response_message = 0;
                old_response_message = 0;
                Diplomacy_Display_Response(owner);
                Diplomacy_Load_New_Ambassador(owner, target);
            } else {
                net_diplomacy_message.sender_player_id = (uint8_t)sender_id;
                net_diplomacy_message.target_player_id = (uint8_t)target_id;
                net_diplomacy_message.arg1 = treaty_type;
                net_diplomacy_message.msg_type = DIP_NET_MSG_BREAK_TREATY;
                net_diplomacy_message.arg2 = response_message;
                NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[target_id].network_player_id, net_diplomacy_message);
                RUSS::Mox_Update(owner);
            }
        }

        switch (treaty_type) {
            case 1:
            case 2:
                diplomac::Break_Treaties(world, sender, target);
                if (world.players[target_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    response_message = 153 /* 0x99 */;
                } else {
                    diplomac::Get_Break_Treaty_Message(world, sender, target, &response_message);
                }
                break;

            case 7:
                diplomac::Break_Trade(world, sender, target);
                if (world.players[target_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    response_message = 156 /* 0x9c */;
                } else {
                    diplomac::Get_Break_Trade_Message(world, sender, target, &response_message);
                }
                break;

            case 8:
                diplomac::Break_Research(world, sender, target);
                if (world.players[target_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    response_message = 158 /* 0x9e */;
                } else {
                    diplomac::Get_Break_Research_Message(world, sender, target, &response_message);
                }
                break;

            case 9:
            case 10:
                diplomac::Break_Tribute(world, sender, target);
                if (world.players[target_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    response_message = 171 /* 0xab */;
                } else {
                    diplomac::Get_Break_Tribute_Treaty_Message(world, sender, target, &response_message);
                }
                break;

            default:
                break;
        }
    }

    int16_t Diplomacy_Declare_War_Resolution(game::s_game& owner, game::id_player sender, game::id_player target) {
        char buffer1[400] = {0};
        char buffer2[80];
        int16_t result = 0;

        Setup_Full_Screen_Diplomacy_Help(owner.world, 0x266);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x3B, buffer1, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x3C, buffer2, 0x50);

        if (Diplomacy_Generic_List(owner, 1, buffer1, 1, buffer2) != -1) {
            result = 1;

            if (owner.world.players.at(target.id).objectives == PLAYER_OBJECTIVE_HUMAN) {
                if (MOX::game_type == 1) {
                    Diplomacy_Load_New_Ambassador(owner, sender);
                    Get_Human_Declare_War_Message(owner, sender);
                    Diplomacy_Display_Response(owner);
                    Diplomacy_Load_New_Ambassador(owner, target);
                } else {
                    net_diplomacy_message.arg2 = (int16_t)response_message;
                    net_diplomacy_message.sender_player_id = static_cast<uint8_t>(sender.id);
                    net_diplomacy_message.target_player_id = static_cast<uint8_t>(target.id);
                    net_diplomacy_message.arg1 = 0;
                    net_diplomacy_message.msg_type = DIP_NET_MSG_DECLARE_WAR;

                    NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(target.id).network_player_id, net_diplomacy_message);
                    RUSS::Mox_Update(owner);
                }
                response_message = 0xA0;
            } else {
                diplomac::Get_Declare_War_Message(owner.world, sender, target, &response_message);
            }

            diplomac::Declare_War(owner.world, sender, target);
            diplomac::Adjust_Diplomat_Modifiers(owner.world, sender, target);
        }

        return result;
    }

    int16_t Diplomacy_Surrender(game::s_game& owner, game::id_player sender, game::id_player target) {
        int16_t status = 0;
        char msg6_buffer[40];
        char msg7_buffer[80];

        Setup_Full_Screen_Diplomacy_Help(owner.world, 612);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 6, msg6_buffer, 40);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 7, msg7_buffer, 80);

        if (DIP_SCRN::Diplomacy_Generic_List(owner, 1, msg6_buffer, 1, msg7_buffer) != -1) {
            if (COLCALC::May_Surrender_Empire(owner.world, sender, target)) {
                COLCALC::Surrender_Empire(owner.world, sender, target);
            }

            status = 1;
            s_player* target_plr = &owner.world.players.at(target.id);

            if (target_plr->objectives == PLAYER_OBJECTIVE_HUMAN) {
                if (MOX::game_type == 1) {
                    DIP_SCRN::Diplomacy_Load_New_Ambassador(owner, sender);
                    DIP_SCRN::Get_Human_Surrender_Message(owner, sender);
                    DIP_SCRN::Diplomacy_Display_Response(owner);
                    DIP_SCRN::Diplomacy_Load_New_Ambassador(owner, target);
                } else {
                    DIP_SCRN::net_diplomacy_message.arg2 = DIP_SCRN::response_message;
                    DIP_SCRN::net_diplomacy_message.sender_player_id = static_cast<uint8_t>(sender.id);
                    DIP_SCRN::net_diplomacy_message.target_player_id = static_cast<uint8_t>(target.id);
                    DIP_SCRN::net_diplomacy_message.arg1 = 0;
                    DIP_SCRN::net_diplomacy_message.msg_type = DIP_NET_MSG_SURRENDER;

                    NETPROTO::Send_Diplomacy_Message(owner, target_plr->network_player_id, net_diplomacy_message);
                    RUSS::Mox_Update(owner);
                }
            }
        }

        return status;
    }

    void Diplomacy_Chat(game::s_game& owner, game::id_player peer) {
        if (DIP_SCRN::chat_mode_flag == 0) {
            DIP_SCRN::Setup_Full_Screen_Diplomacy_Help(owner.world, 0x2b6 /* HELP_NET_CHAT */);
            fields::Clear_Fields();
            DIP_SCRN::chat_mode_flag = 1;
            fonts::Set_Font_Style_Shadow_Down(4, &DIP_SCRN::diplomacy_normal_colors);

            DIP_SCRN::chat_message[0] = *DIP_SCRN::s__00551100;
            fields::continuous_string[0] = DIP_SCRN::s__00551100[0];

            DIP_SCRN::diplomacy_quit_chat_field = fields::Add_Hidden_Field(0, 0, 0x27f, 0x1df, DIP_SCRN::s__00551100, 0);

            DIP_SCRN::diplomacy_chat_field = fields::Add_Continuous_String_Input_Field(
                DIP_SCRN::chat_base_x,
                DIP_SCRN::chat_base_y,
                DIP_SCRN::chat_width - 20,
                DIP_SCRN::chat_height,
                DIP_SCRN::chat_message,
                0x50, // Max 80 chars
                0,
                0,
                0x29, // Font ID
                0);

            fields::active_input_field_first = 1;
            fields::active_input_field_number = DIP_SCRN::diplomacy_chat_field;
            fields::input_field_active = 1;
            fields::cursor_position = 0;
            fields::cursor_on = 0;
        } else {
            if (DIP_SCRN::net_diplomacy_esc_pressed == 1) {
                DIP_SCRN::chat_mode_flag = 0;
            }

            int16_t input_field = fields::Get_Input(owner);

            if (DIP_SCRN::net_diplomacy_esc_pressed == 1) {
                DIP_SCRN::chat_mode_flag = 0;
            }

            if (input_field == DIP_SCRN::diplomacy_chat_field || input_field == DIP_SCRN::diplomacy_quit_chat_field) {
                fields::Clear_Fields();
                DIP_SCRN::chat_mode_flag = 0;

                strlcpy(DIP_SCRN::net_diplomacy_chat_message, DIP_SCRN::chat_message, sizeof(DIP_SCRN::net_diplomacy_chat_message));

                NETMOX::Mox_Send_Message(owner,
                    owner.world.players.at(peer.id).network_player_id,
                    DIP_NET_PACKET_CHAT,
                    DIP_SCRN::net_diplomacy_chat_message,
                    sizeof(DIP_SCRN::net_diplomacy_chat_message));

                RUSS::Mox_Update(owner);
                DIP_SCRN::net_diplomacy_chat_message[0] = *DIP_SCRN::s__00551100;
            }
        }
    }

    /**
     * @brief Runs the network diplomacy chat loop until the chat session closes.
     *
     * @param peer The player receiving the chat message.
     */
    void Diplomacy_Main_Net_Chat(game::s_game& owner, game::id_player peer) {
        do {
            timer::Mark_Time();
            DIP_SCRN::Diplomacy_Chat(owner, peer);

            if (DIP_SCRN::chat_mode_flag != 1) {
                break;
            }

            fields::Invoke_Auto_Function(owner);
            fonts::Set_Font_Style_Shadow_Down(4, &DIP_SCRN::diplomacy_normal_colors);
            fonts::Print(10, 117, DIP_SCRN::enter_your_message_buffer);

            graphics::Darken_Fill(DIP_SCRN::chat_base_x,
                DIP_SCRN::chat_base_y,
                DIP_SCRN::chat_base_x + DIP_SCRN::chat_width,
                DIP_SCRN::chat_base_y + DIP_SCRN::chat_height - 1);

            RUSS::Mox_Sync_Update(owner);
            timer::Release_Time(2);

        } while (DIP_SCRN::chat_mode_flag == 1);
    }

    /**
     * @brief Gets the human player's response to a treaty proposal.
     *
     * @param player_id The player proposing the treaty.
     * @param target_player_id The player receiving the proposal.
     * @param treaty_type The treaty type being proposed.
     * @return The selected response code for the proposal.
     */
    int16_t Check_Human_Treaty_Proposal(game::s_game& owner, game::id_player player, game::id_player target, int16_t treaty_type) {
        int16_t choice;

        switch (treaty_type) {
            case 1:
                response_message = 0x61;
                break;
            case 2:
                response_message = 0x62;
                break;
            case 3:
                response_message = 0x53;
                break;
            case 7:
                response_message = 0x63;
                break;
            case 8:
                response_message = 0x64;
                break;
        }

        if (MOX::game_type == 1 /* SINGLE_PLAYER */) {
            DIP_SCRN::Diplomacy_Load_New_Ambassador(owner, player);
            choice = DIP_SCRN::Get_Human_Treaty_Choice(owner, player, target, treaty_type);
            DIP_SCRN::Diplomacy_Load_New_Ambassador(owner, target);
            return choice;
        }

        DIP_SCRN::net_diplomacy_message.sender_player_id = static_cast<uint8_t>(player.id);
        DIP_SCRN::net_diplomacy_message.target_player_id = static_cast<uint8_t>(target.id);
        DIP_SCRN::net_diplomacy_message.arg1 = treaty_type;
        DIP_SCRN::net_diplomacy_message.msg_type = DIP_NET_MSG_TREATY_PROPOSAL;
        DIP_SCRN::net_diplomacy_message.arg2 = (int16_t)response_message;

        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(target.id).network_player_id, net_diplomacy_message);
        RUSS::Mox_Update(owner);

        DIP_SCRN::Get_Listen_Mode_Message(owner, target);
        DIP_SCRN::net_diplomacy_message.arg2 = -1;

        do {
            DIP_SCRN::Diplomacy_Listen_Mode(owner, target, player);
            if (DIP_SCRN::net_diplomacy_message.arg2 != -1) {
                break;
            }
        } while (DIP_SCRN::net_diplomacy_esc_pressed == 0);

        if (DIP_SCRN::net_diplomacy_esc_pressed == 1) {
            DIP_SCRN::net_diplomacy_message.arg2 = 0;
        }

        return DIP_SCRN::net_diplomacy_message.arg2;
    }

    void Get_Diplomacy_Tech_List(const game::s_game_state& world, game::id_player player_a, game::id_player player_b, int16_t* tech_count_ptr, uint8_t* tech_list_buffer) {
        int16_t local_count;
        uint8_t local_tech_list[TECH_APP_COUNT];
        int32_t local_buffer[TECH_APP_COUNT]; // Buffer for NPC diplomacy calculations

        // Initialize output buffer
        memset(tech_list_buffer, 0, 10 * sizeof(*tech_list_buffer));

        aitech::Get_Max_Technology_Value(world, player_a);

        // Get list of technologies that player B has but player A does not
        npcdiplo::Get_Differential_Tech_List(
            world,
            player_b,
            player_a,
            0,
            (int32_t)0xC343CB00,
            local_tech_list,
            local_buffer,
            &local_count,
            1);

        // Diplomacy UI can only display up to 10 technologies for trade
        if (local_count > 10) {
            local_count = 10;
        }

        *tech_count_ptr = local_count;

        if (local_count > 0) {
            memcpy(tech_list_buffer, local_tech_list, local_count);
        }
    }

    int16_t Get_Human_Treaty_Choice(game::s_game& owner, game::id_player player_a, game::id_player player_b, int16_t treaty_type) {
        char choice_text[3][40];
        char title_text[40];
        int16_t num_choices = 2;
        int16_t selected_idx;
        int16_t result = 0;

        JIM::Get_Text_Message(owner, "jimtext.lbx", 0x4F, choice_text[0], 40);
        JIM::Get_Text_Message(owner, "jimtext.lbx", 0x50, choice_text[1], 40);

        choice_text[2][0] = DIP_SCRN::s_empty[0];

        if (DIP_SCRN::Check_Better_Offer_Available(owner.world, player_a, player_b) == 1) {
            num_choices = 3;
            JIM::Get_Text_Message(owner, "jimtext.lbx", 0x52, choice_text[2], 40);
        }

        DIP_SCRN::response_message = 0;
        DIP_SCRN::old_response_message = 0;

        DIP_SCRN::Get_Human_Propose_Treaty_Message(owner, treaty_type);
        fields::Deactivate_Help_List();

        JIM::Get_Text_Message(owner, "jimtext.lbx", 0x4A, title_text, 40);

        selected_idx = DIP_SCRN::Diplomacy_Generic_List(owner, num_choices, (char*)choice_text, 0, title_text);

        if (num_choices == 2 && selected_idx == -1) {
            selected_idx = 1;
        } else if (num_choices == 3 && selected_idx == -1) {
            selected_idx = 2;
        }

        if (selected_idx == 0) {
            result = 3;
            switch (treaty_type) {
                case 1: DIP_SCRN::response_message = 0x83; break;
                case 2: DIP_SCRN::response_message = 0x84; break;
                case 3: DIP_SCRN::response_message = 0x87; break;
                case 7: DIP_SCRN::response_message = 0x85; break;
                case 8: DIP_SCRN::response_message = 0x86; break;
                default: break;
            }
        } else if (selected_idx == 1) {
            DIP_SCRN::response_message = 0x8A;
            result = 0;
        } else if (selected_idx == 2) {
            result = 1;
        }

        return result;
    }

    void Get_Listen_Mode_Message(game::s_game& owner, game::id_player peer) {
        const auto& world = owner.world;
        response_message = 0;
        old_response_message = 0;

        JIM::Get_Text_Message(owner, s_jimtext2_lbx, 12, diplomacy_message, 250);
        JIM::Decode_Text_Race(world, diplomacy_message, peer, 250);
    }

    void Diplomacy_Listen_Mode(game::s_game& owner, game::id_player peer, game::id_player other) {
        int16_t field_cancel;
        int16_t field_goodbye;
        int16_t hotkey_space;
        int16_t input_field;

        fields::Assign_Auto_Function(Draw_Diplomacy_Listen_Mode, 2);
        timer::Mark_Time();

        if (chat_mode_flag == 0) {
            diplomacy_chat_field = (int16_t)0xfc18 /* -1000 */;
            fields::Clear_Fields();
            Setup_Full_Screen_Diplomacy_Help(owner.world, 0x2b6);

            field_cancel = fields::Add_Hidden_Field(15, 139, 157, 162, "C", 0);
            field_goodbye = fields::Add_Hidden_Field(15, 165, 157, 188, "G", 0);
            hotkey_space = fields::Add_Hot_Key("\x1B");

            input_field = fields::Get_Input(owner);

            if (input_field == field_goodbye || input_field == hotkey_space) {
                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(peer.id);
                net_diplomacy_message.target_player_id = static_cast<uint8_t>(other.id);
                net_diplomacy_message.arg2 = -1;
                net_diplomacy_message.msg_type = DIP_NET_MSG_GOODBYE;

                NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(peer.id).network_player_id, net_diplomacy_message);
                RUSS::Mox_Update(owner);
                net_diplomacy_esc_pressed = 1;
            }

            if (input_field == field_cancel) {
                Diplomacy_Chat(owner, peer);
            }
        } else {
            Diplomacy_Chat(owner, peer);
        }

        Draw_Diplomacy_Listen_Mode(owner);

        if (chat_mode_flag == 1) {
            graphics::Darken_Fill(
                chat_base_x,
                chat_base_y,
                chat_base_x + chat_width,
                chat_base_y + chat_height - 1);
        }

        RUSS::Mox_Sync_Update(owner);
        timer::Release_Time(2);
        fields::Assign_Auto_Function(Draw_Diplomacy_Synch_Mode, 2);
    }

    void Get_Human_Declare_War_Message(game::s_game& owner, game::id_player player) {
        const auto& world = owner.world;
        JIM::Get_Text_Message(owner, s_jimtext2_lbx, 14, diplomacy_message, 250);
        JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
    }

    void Get_Human_Break_Treaty_Message(game::s_game& owner, game::id_player player, int16_t treaty_type) {
        const auto& world = owner.world;
        switch (treaty_type) {
            case 1:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 30, diplomacy_message, 250);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
                break;
            case 2:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 31, diplomacy_message, 250);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
                break;
            case 7:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 27, diplomacy_message, 250);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
                break;
            case 8:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 28, diplomacy_message, 250);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
                break;
            case 9:
            case 10:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 29, diplomacy_message, 250);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 250);
                break;
            default:
                break;
        }
    }

    void Get_Human_Propose_Treaty_Message(game::s_game& owner, int16_t treaty_type) {
        switch (treaty_type) {
            case 1:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 45, diplomacy_message, 250);
                break;
            case 2:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 46, diplomacy_message, 250);
                break;
            case 3:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 66, diplomacy_message, 250);
                break;
            case 7:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 42, diplomacy_message, 250);
                break;
            case 8:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 43, diplomacy_message, 250);
                break;
            case 9:
            case 10:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 44, diplomacy_message, 250);
                break;
            default:
                break;
        }
    }

    void Get_Human_Surrender_Message(game::s_game& owner, game::id_player player) {
        const auto& world = owner.world;
        JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext2_lbx, 13, DIP_SCRN::diplomacy_message, 250);
        JIM::Decode_Text_Race(world, DIP_SCRN::diplomacy_message, player, 250);
    }

    void Draw_Diplomacy_Listen_Mode(game::s_game& owner) {
        Draw_Diplomacy_Synch_Mode(owner);
        fonts::Set_Font_Style_Shadow_Down(4, &diplomacy_normal_colors);

        if (chat_mode_flag == 0) {
            fonts::Print(10, 117 /* 0x75 */, net_listen_mode_option_buffer);
            fonts::Print(10, 141 /* 0x8D */, main_net_diplomacy_list[7]);
            fonts::Print(18 /* 0x12 */, 166 /* 0xA6 */, net_listen_mode_good_bye_buffer);
        } else {
            fonts::Print(10, 117 /* 0x75 */, enter_your_message_buffer);
        }
    }

    /**
     * @brief Checks if there are better offers (systems, tech, or significant BC) available from a player.
     * 
     * @param player_idx The index of the player offering.
     * @param other_player_idx The index of the player being offered to.
     * @return 1 if a better offer is available, 0 otherwise.
     */
    int16_t Diplomacy_System_Display(game::s_game& owner, game::id_player giver, game::id_player receiver, int16_t display_mode) {
        const auto& world = owner.world;
        int16_t y, x;
        int16_t exit_field_id;
        int16_t input;
        int16_t scanned_input;
        int16_t result_star_idx = -1;
        bool done = false;
        s_animation_header* saved_star_bg_seg;

        MOX::current_screen = 6;
        saved_star_bg_seg = MOX::star_bg_seg;
        MOX::star_bg_seg = DIP_SCRN::diplomacy_system_star_background_seg;
        DIP_SCRN::diplomacy_system_giver = giver;
        DIP_SCRN::diplomacy_system_receiver = receiver;
        COLONY::using_colony_screen_palette = 1;
        MOX::star_bg_index = 0;

        if (display_mode == 1) {
            DIP_SCRN::Setup_Full_Screen_Diplomacy_Help(world, 0x261);
        } else {
            DIP_SCRN::Setup_Full_Screen_Diplomacy_Help(world, 0x268);
        }

        fields::Clear_Fields();
        fields::Assign_Auto_Function(DIP_SCRN::Draw_Diplomacy_System_Display, 2);

        int16_t text_msg_idx = (display_mode == 1) ? 0x3F : 0x37;
        JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext2_lbx, text_msg_idx, DIP_SCRN::diplomacy_message, 0xFA);
        JIM::Decode_Text_Name_And_Name(owner.world, DIP_SCRN::diplomacy_message, receiver, giver, 0xFA);

        DIP_SCRN::diplomacy_scan_input_flag = -1;
        fields::Clear_Fields();

        for (int16_t i = 0; i < std::ssize(world.stars); ++i) {
            MOVEBOX::Get_Galaxy_Map_Star_XY(world, i, 10, 0xAB, 0xB4, 0x6E, 0, 0, 1, &x, &y);
            int16_t field_id = fields::Add_Hidden_Field(x, y, x + 5, y + 5, s__00551100, 0);
            DIP_SCRN::diplomacy_system_fields[i + 1] = field_id;
        }

        exit_field_id = fields::Add_Hidden_Field(0xF, 0x8B, 0x9D, 0xA2, s__00551100, 0);

        while (true) {
            timer::Mark_Time();
            DIP_SCRN::diplomacy_scan_input_flag = -1;
            input = fields::Get_Input(owner);
            scanned_input = fields::Scan_Input();
            MOX::galaxy_map_scanned_star = game::NO_STAR;
            DIP_SCRN::diplomacy_scan_input_flag = scanned_input;

            if (scanned_input > 0) {
                if (scanned_input == exit_field_id) {
                    DIP_SCRN::diplomacy_scan_input_flag = 1000;
                } else if (scanned_input >= DIP_SCRN::diplomacy_system_fields[1] && scanned_input <= DIP_SCRN::diplomacy_system_fields[std::ssize(world.stars)]) {
                    const auto position = scanned_input - 1;
                    const auto star = game::Star_Key_At_Slot(world, position);
                    if (DIP_SCRN::Diplomacy_System_Scan(world, star, giver, &DIP_SCRN::diplomacy_system_capitol, &DIP_SCRN::diplomacy_system_planet_count, DIP_SCRN::diplomacy_system_planet_list) == factions::From_Player(giver)) {
                        MOX::galaxy_map_scanned_star = star;
                        DIP_SCRN::diplomacy_system_population = COLCALC::Get_System_Population(world, giver, position);
                        JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext2_lbx, 0x38, DIP_SCRN::system_million_colonists_buffer, 0x1E);
                        JIM::Decode_Text_Stat(owner.world, DIP_SCRN::system_million_colonists_buffer, DIP_SCRN::diplomacy_system_population, 0x1E);
                        JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext2_lbx, 0x3A, DIP_SCRN::system_x_star_system_buffer, 0x23);
                        JIM::Decode_Text_System(owner.world, DIP_SCRN::system_x_star_system_buffer, position, 0x23);
                    } else {
                        DIP_SCRN::diplomacy_scan_input_flag = -1;
                    }
                } else {
                    DIP_SCRN::diplomacy_scan_input_flag = -1;
                }
            } else {
                DIP_SCRN::diplomacy_scan_input_flag = -1;
            }

            if (input == exit_field_id || DIP_SCRN::net_diplomacy_esc_pressed == 1) {
                done = true;
            }

            if (input != 0 && !done) {
                DIP_SCRN::diplomacy_scan_input_flag = -1;
                for (int16_t i = 0; i < std::ssize(world.stars); ++i) {
                    if (done) break;
                    if (DIP_SCRN::diplomacy_system_fields[i + 1] == input) {
                        const auto star = game::Star_Key_At_Slot(world, input - 1);
                        if (DIP_SCRN::Diplomacy_System_Scan(world, star, giver, &DIP_SCRN::diplomacy_system_capitol, &DIP_SCRN::diplomacy_system_planet_count, DIP_SCRN::diplomacy_system_planet_list) == factions::From_Player(giver)) {
                            if (COLCALC::May_Surrender_Star(world, star, giver, receiver)) {
                                if (DIP_SCRN::diplomacy_system_capitol == game::NO_PLANET) {
                                    done = true;
                                    result_star_idx = i;
                                }
                            }
                        }
                    }
                }
            }

            if (done) break;

            DIP_SCRN::Draw_Diplomacy_System_Display(owner);
            RUSS::Mox_Sync_Update(owner);
            timer::Release_Time(2);
        }

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        MOX::star_bg_seg = saved_star_bg_seg;
        COLONY::using_colony_screen_palette = 0;

        return result_star_idx;
    }

    int16_t Check_Better_Offer_Available(const game::s_game_state& world, game::id_player player, game::id_player other) {
        if (Check_Surrender_System(world, player, other)) {
            return 1;
        }

        int16_t tech_count;
        uint8_t tech_list[12];
        Get_Diplomacy_Tech_List(world, player, other, &tech_count, tech_list);

        if (tech_count > 0) {
            return 1;
        }

        // Check if player has more than 100 BC
        if (world.players.at(player.id).bc > 100) {
            return 1;
        }

        return 0;
    }

    void Draw_Diplomacy_System(const game::s_game_state& world) {
        graphics::Box(9, 0xaa, 0xb6, 0x70, 1, 0xfb);
        graphics::Darken_Fill(0xa, 0xab, 0xbe, 0x118);
        MOVEBOX::Draw_Galaxy_Map_Box(world, nullptr, nullptr, 0xa, 0xab, 0xb4, 0x6e, 0, 0, 0, 0, 4, 0);
    }

    void Draw_Diplomacy_System_Display(game::s_game& owner) {
        Draw_Diplomacy_Synch_Mode(owner);
        Draw_Diplomacy_System(owner.world);

        fonts::Set_Font_Style_Shadow_Down(4, &diplomacy_normal_colors);
        fonts::Print(10, 0x75, choose_a_system_buffer);

        if (diplomacy_scan_input_flag == 1000) {
            fonts::Set_Font_Style_Shadow_Down(4, &diplomacy_highlight_colors);
            diplomacy_scan_input_flag = -1;
        }

        fonts::Print(0x12, 0x8D, system_cancel_buffer);

        if (diplomacy_scan_input_flag != -1) {
            Draw_Diplomacy_System_Text(owner.world, diplomacy_scan_input_flag - 1, diplomacy_system_capitol);
        }
    }

    void Load_Diplomacy_Text_Messages(game::s_game& owner) {
        RUSS::Mox_Update(owner);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x1E, main_diplomacy_title, 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x1F, main_diplomacy_list[0], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x20, main_diplomacy_list[1], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x21, main_diplomacy_list[2], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x22, main_diplomacy_list[3], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x23, main_diplomacy_list[4], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x24, main_diplomacy_list[5], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x25, main_diplomacy_list[6], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x26, main_diplomacy_list[7], 0x1E);

        *main_diplomacy_list[8] = *s__00551100;
        RUSS::Mox_Update(owner);

        strlcpy(main_net_diplomacy_list[0], main_diplomacy_list[0], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[1], main_diplomacy_list[1], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[2], main_diplomacy_list[2], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[3], main_diplomacy_list[3], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[4], main_diplomacy_list[4], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[5], main_diplomacy_list[5], DIP_SCRN_MAIN_LIST_CAPACITY);
        strlcpy(main_net_diplomacy_list[6], main_diplomacy_list[6], DIP_SCRN_MAIN_LIST_CAPACITY);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x41, main_net_diplomacy_list[7], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x27, main_net_diplomacy_list[8], 0x28);

        strlcpy(main_net_diplomacy_list[9], main_diplomacy_list[7], DIP_SCRN_MAIN_LIST_CAPACITY);
        *main_net_diplomacy_list[10] = *s__00551100;

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2B, main_repulsive_diplomacy_list[0], 0x1E);

        strlcpy(main_repulsive_diplomacy_list[1], main_diplomacy_list[5], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_repulsive_diplomacy_list[2], main_diplomacy_list[6], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_repulsive_diplomacy_list[3], main_diplomacy_list[7], DIP_SCRN_SMALL_LIST_CAPACITY);

        *main_repulsive_diplomacy_list[4] = *s__00551100;
        RUSS::Mox_Update(owner);

        strlcpy(main_net_repulsive_diplomacy_list[0], main_repulsive_diplomacy_list[0], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_net_repulsive_diplomacy_list[1], main_diplomacy_list[5], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_net_repulsive_diplomacy_list[2], main_diplomacy_list[6], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_net_repulsive_diplomacy_list[3], main_net_diplomacy_list[7], DIP_SCRN_SMALL_LIST_CAPACITY);
        strlcpy(main_net_repulsive_diplomacy_list[4], main_diplomacy_list[7], DIP_SCRN_SMALL_LIST_CAPACITY);

        *main_net_repulsive_diplomacy_list[5] = *s__00551100;
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x28, propose_treaty_title, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x29, propose_treaty_diplomacy_list[0], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2A, propose_treaty_diplomacy_list[1], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2B, propose_treaty_diplomacy_list[2], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2C, propose_treaty_diplomacy_list[3], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2D, propose_treaty_diplomacy_list[4], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2E, propose_treaty_diplomacy_list[5], 0x1E);

        *propose_treaty_diplomacy_list[6] = *s__00551100;
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2F, break_treaty_title, 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x30, break_treaty_diplomacy_list[0], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x31, break_treaty_diplomacy_list[1], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x32, break_treaty_diplomacy_list[2], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x33, break_treaty_diplomacy_list[3], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x34, break_treaty_diplomacy_list[4], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2E, break_treaty_diplomacy_list[5], 0x28);

        *break_treaty_diplomacy_list[6] = *s__00551100;
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x35, demand_title, 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x36, demand_diplomacy_list[0], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x37, demand_diplomacy_list[1], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x38, demand_diplomacy_list[2], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x39, demand_diplomacy_list[3], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3A, demand_diplomacy_list[4], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3B, demand_diplomacy_list[5], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3C, demand_diplomacy_list[6], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3D, demand_diplomacy_list[7], 0x28);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3E, demand_diplomacy_list[8], 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2E, demand_diplomacy_list[9], 0x23);
        *demand_diplomacy_list[10] = *s__00551100;
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x3F, offer_title, 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x40, offer_diplomacy_list[0], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x41, offer_diplomacy_list[1], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x42, offer_diplomacy_list[2], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x43, offer_diplomacy_list[3], 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x44, offer_diplomacy_list[4], 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2E, offer_diplomacy_list[5], 0x1E);
        *offer_diplomacy_list[6] = *s__00551100;

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x45, agree_diplomacy_list[0], DIP_SCRN_MAIN_LIST_CAPACITY);
        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x46, agree_diplomacy_list[1], DIP_SCRN_MAIN_LIST_CAPACITY);
        *agree_diplomacy_list[2] = *s__00551100;
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x02, choose_a_system_buffer, 0x28);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x2E, system_cancel_buffer, 0x14);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x38, system_million_colonists_buffer, 0x1E);
        RUSS::Mox_Update(owner);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x39, system_homeworld_buffer, 0x1E);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x3A, system_x_star_system_buffer, 0x23);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x43, player_number_name_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x44, player_name_ambassador_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x45, you_were_framed_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x46, system_unsurrenderable_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x47, enter_your_message_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x48, percent_tribute_treaty_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x49, statement_trade_treaty_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x4A, statement_research_treaty_buffer, 0x28);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x0A, net_listen_mode_option_buffer, 0x14);
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x0B, net_listen_mode_good_bye_buffer, 0x14);
        RUSS::Mox_Update(owner);
    }

    void Diplomacy_Exchange_Technology(game::s_game& owner, game::id_player first, game::id_player second) {
        auto& world = owner.world;
        const auto player_1 = legacy_world::Encode_Player_Slot(first);
        const auto player_2 = legacy_world::Encode_Player_Slot(second);
        char diplomacy_list[3][40];

        for (int i = 0; i < 3; i++) {
            strlcpy(diplomacy_list[i], agree_diplomacy_list[i], sizeof(diplomacy_list[i]));
        }

        uint16_t accepted = 0;

        if (exchange_tech_count > 0) {
            char text_msg[40];
            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 3, text_msg, 40);

            int16_t selected_tech_idx = Diplomacy_Generic_Exchange_Tech_List(
                owner, first, text_msg, target_tech_list, exchange_tech_count, 0);

            if (selected_tech_idx != -1) {
                uint16_t tech_1 = target_tech_list[selected_tech_idx];
                uint16_t tech_2 = 0;

                if (world.players[player_2].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    if (MOX::game_type == 1) {
                        Diplomacy_Load_New_Ambassador(owner, first);
                        Get_Human_Tech_Exchange_First_Message(owner, first, second, tech_1);
                        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 4, text_msg, 40);

                        int32_t tech_categories[TECH_APP_COUNT];
                        memset(tech_categories, 0, sizeof(tech_categories));
                        memset(tech_categories, 1, 15);

                        npcdiplo::Get_Differential_Tech_List(
                            owner.world, second, first, 0, 0xC343CB00, target_tech_list, tech_categories, &exchange_tech_count, 1);

                        int16_t ex_selected_tech_idx = Diplomacy_Generic_Exchange_Tech_List(
                            owner, second, text_msg, target_tech_list, exchange_tech_count, 0);

                        Diplomacy_Load_New_Ambassador(owner, second);

                        if (ex_selected_tech_idx != -1) {
                            tech_2 = target_tech_list[ex_selected_tech_idx];
                            Get_Human_Tech_Exchange_Message(owner, second, first, tech_1, tech_2);
                            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 5, text_msg, 40);

                            int16_t action = Diplomacy_Generic_List(owner, 2, (char*)diplomacy_list, 0, text_msg);
                            if (action == -1) {
                                Get_Human_Tech_Exchange_Decline_Message(owner);
                            } else {
                                accepted = 1;
                                Get_Human_Tech_Exchange_Accept_Message(owner);
                            }
                        }
                    } else {
                        net_diplomacy_message.arg2 = 0;
                        net_diplomacy_message.sender_player_id = (uint8_t)player_1;
                        net_diplomacy_message.msg_type = DIP_NET_MSG_TECH_EXCHANGE_PROPOSE;
                        net_diplomacy_message.target_player_id = (uint8_t)player_2;
                        net_diplomacy_message.arg1 = tech_1;

                        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[player_2].network_player_id, net_diplomacy_message);
                        RUSS::Mox_Update(owner);

                        Get_Listen_Mode_Message(owner, second);
                        net_diplomacy_message.arg2 = -2;

                        do {
                            Diplomacy_Listen_Mode(owner, second, first);
                            if (net_diplomacy_message.arg2 != -2) {
                                break;
                            }
                        } while (net_diplomacy_esc_pressed == 0);

                        if (net_diplomacy_esc_pressed == 1) {
                            net_diplomacy_message.arg2 = -1;
                        }

                        int16_t ex_selected_tech_idx = net_diplomacy_message.arg2;
                        if (ex_selected_tech_idx != -1) {
                            tech_2 = (uint16_t)ex_selected_tech_idx;
                            Get_Human_Tech_Exchange_Message(owner, second, first, tech_1, tech_2);
                            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 5, text_msg, 40);

                            int16_t action = Diplomacy_Generic_List(owner, 2, (char*)diplomacy_list, 0, text_msg);

                            net_diplomacy_message.arg1 = action;
                            net_diplomacy_message.sender_player_id = (uint8_t)player_1;
                            net_diplomacy_message.msg_type = DIP_NET_MSG_TECH_EXCHANGE_DECISION;
                            net_diplomacy_message.target_player_id = (uint8_t)player_2;
                            net_diplomacy_message.arg2 = tech_2;

                            NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[player_2].network_player_id, net_diplomacy_message);
                            RUSS::Mox_Update(owner);

                            if (action == -1) {
                                Get_Human_Tech_Exchange_Decline_Message(owner);
                            } else {
                                accepted = 1;
                                Get_Human_Tech_Exchange_Accept_Message(owner);
                            }
                        }
                    }
                } else if (exchange_tech_list[selected_tech_idx] == 0) {
                    old_response_message = -1;
                    response_message = 0xAE;
                    npcdiplo::NPC_Message_Rejection_Check(owner.world, second, first, &response_message);
                } else {
                    tech_2 = exchange_tech_list[selected_tech_idx];
                    Get_Human_Tech_Exchange_Message(owner, second, first, tech_1, tech_2);
                    JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 5, text_msg, 40);

                    int16_t action = Diplomacy_Generic_List(owner, 2, (char*)diplomacy_list, 0, text_msg);
                    if (action == -1) {
                        *diplomacy_message = MOX::s__00551100[0];
                    } else {
                        accepted = 1;
                        Get_Human_Tech_Exchange_Accept_Message(owner);
                    }
                }

                if (accepted == 1) {
                    diplomac::Change_Relations(world, 12, first, second, 0, 0, 0);
                    COLCALC::Player_Gets_Tech_App(owner, &world.players[player_1], tech_1, MOX::Tech_Grant_Context());
                    COLCALC::Player_Gets_Tech_App(owner, &world.players[player_2], tech_2, MOX::Tech_Grant_Context());

                    if (world.players[player_2].objectives != PLAYER_OBJECTIVE_HUMAN) {
                        npcdiplo::Get_Exchange_Tech_List(owner.world, first, second, &exchange_tech_count, target_tech_list, exchange_tech_list);
                        diplomac::Adjust_Diplomat_Modifiers(world, first, second);
                        world.players[player_1].tech_exchange_modifier[player_2] -= 20;
                    }
                }
            }
        }
    }

    int16_t Diplomacy_Human_Need_Better_Offer(game::s_game& owner, game::id_player player, game::id_player target) {
        auto& world = owner.world;
        const auto player_idx = player.id;
        const auto target_player_idx = target.id;
        char list_items[10][40];
        char list_title[40];
        uint8_t tech_list[12];
        int16_t result;
        int16_t tech_list_count;
        int16_t list_count;
        int16_t offer_system_id;
        int16_t offer_money_id;
        int16_t offer_tech_id;
        int16_t selection;
        int16_t system_sel;
        int16_t confirm;
        int16_t money_amount;
        int16_t tech_sel;
        int16_t tech_app_id;

        chat_mode_flag = 0;
        result = 0;
        offer_tech_id = -10;
        offer_system_id = -10;
        offer_money_id = -10;

        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 51, diplomacy_message, 250);
        JIM::Decode_Text_Race(owner.world, diplomacy_message, target, 250);

        list_count = 0;

        if (Check_Surrender_System(owner.world, player, target)) {
            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 52, list_items[list_count], 40);
            offer_system_id = list_count;
            list_count++;
        }

        Get_Diplomacy_Tech_List(owner.world, player, target, &tech_list_count, tech_list);
        if (tech_list_count > 0) {
            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 53, list_items[list_count], 40);
            offer_tech_id = list_count;
            list_count++;
        }

        if (world.players[player_idx].bc > 100) {
            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 64, list_items[list_count], 40);
            offer_money_id = list_count;
            list_count++;
        }

        list_items[list_count][0] = s__00551100[0];

        if (list_count > 0) {
            result = 0;
            fields::Deactivate_Help_List();
            JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 54, list_title, 40);
            selection = Diplomacy_Generic_List(owner, list_count, (char*)list_items, 1, list_title);

            if (selection == offer_system_id) {
                system_sel = Diplomacy_System_Display(owner, player, current_ambassador, 0);
                if (system_sel != -1) {
                    const auto offered_star = game::Star_Key_At_Slot(world, system_sel);
                    if (offered_star == game::NO_STAR) return 0;
                    snprintf(list_items[0], sizeof(list_items[0]), s_fmt_s_0055236c, world.stars.at(offered_star).name);
                    if (MOX::game_type == 1) {
                        Diplomacy_Load_New_Ambassador(owner, target);
                        const auto offered_slot = game::Star_Slot(world, offered_star);
                        if (offered_slot < 0) return 0;
                        confirm = Diplomacy_Generic_System_List(owner, offered_slot, player, target, 0);
                        if (confirm != -1) {
                            result = Commit_System_Offer(world, offered_star, player, target) ? 1 : 0;
                        }
                    } else {
                        net_diplomacy_message.sender_player_id = (uint8_t)player_idx;
                        net_diplomacy_message.target_player_id = (uint8_t)target_player_idx;
                        net_diplomacy_message.arg1 = game::Star_Slot(world, offered_star);
                        net_diplomacy_message.msg_type = DIP_NET_MSG_BETTER_OFFER_SYSTEM;
                        net_diplomacy_message.arg2 = response_message;

                        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[target_player_idx].network_player_id, net_diplomacy_message);
                        RUSS::Mox_Update(owner);
                        Get_Listen_Mode_Message(owner, target);
                        net_diplomacy_message.arg2 = -1;
                        do {
                            Diplomacy_Listen_Mode(owner, target, player);
                            if (net_diplomacy_message.arg2 != -1) break;
                        } while (net_diplomacy_esc_pressed == 0);

                        if (net_diplomacy_esc_pressed == 1) {
                            net_diplomacy_message.arg2 = 0;
                        }

                        result = net_diplomacy_message.arg2;
                        if (result == 1) {
                            result = Commit_System_Offer(world, offered_star, player, target) ? 1 : 0;
                        }
                    }
                }
            } else if (selection == offer_tech_id) {
                if (tech_list_count > 8) {
                    tech_list_count = 8;
                }
                if (tech_list_count > 0) {
                    for (int i = 0; i < tech_list_count; i++) {
                        char* tech_name = TECH::Technology_Applications_Name(owner.world, tech_list[i], MOX::local_player);
                        snprintf(list_items[i], sizeof(list_items[i]), s_fmt_s_0055236c, tech_name);
                    }
                }
                tech_sel = Diplomacy_Generic_List(owner, tech_list_count, (char*)list_items, 1, offer_title);
                if (tech_sel != -1) {
                    tech_app_id = tech_list[tech_sel];
                    char* tech_name = TECH::Technology_Applications_Name(owner.world, tech_app_id, player);
                    snprintf(list_items[0], sizeof(list_items[0]), s_fmt_s_0055236c, tech_name);

                    if (MOX::game_type == 1) {
                        Diplomacy_Load_New_Ambassador(owner, player);
                        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 9, list_title, 40);
                        confirm = Diplomacy_Generic_List(owner, 1, (char*)list_items, 1, list_title);
                        if (confirm != -1) {
                            COLCALC::Player_Gets_Tech_App(owner, &world.players[target_player_idx], tech_app_id, MOX::Tech_Grant_Context());
                            result = 1;
                        }
                        Diplomacy_Load_New_Ambassador(owner, target);
                    } else {
                        net_diplomacy_message.sender_player_id = (uint8_t)player_idx;
                        net_diplomacy_message.target_player_id = (uint8_t)target_player_idx;
                        net_diplomacy_message.arg1 = tech_app_id;
                        net_diplomacy_message.msg_type = DIP_NET_MSG_BETTER_OFFER_TECH;
                        net_diplomacy_message.arg2 = response_message;

                        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[target_player_idx].network_player_id, net_diplomacy_message);
                        RUSS::Mox_Update(owner);
                        net_diplomacy_message.arg2 = -1;
                        Get_Listen_Mode_Message(owner, target);
                        do {
                            Diplomacy_Listen_Mode(owner, target, player);
                            if (net_diplomacy_message.arg2 != -1) break;
                        } while (net_diplomacy_esc_pressed == 0);

                        if (net_diplomacy_esc_pressed == 1) {
                            net_diplomacy_message.arg2 = 0;
                        }

                        result = net_diplomacy_message.arg2;
                        if (result == 1) {
                            COLCALC::Player_Gets_Tech_App(owner, &world.players[target_player_idx], tech_app_id, MOX::Tech_Grant_Context());
                        }
                    }
                }
            } else if (selection == offer_money_id) {
                money_amount = Diplomacy_Offer_Money(owner, player, target, 0);
                if (money_amount > 0) {
                    snprintf(list_items[0], sizeof(list_items[0]), s_fmt_d_bc_00552384, money_amount);
                    if (MOX::game_type == 1) {
                        Diplomacy_Load_New_Ambassador(owner, player);
                        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 9, list_title, 40);
                        confirm = Diplomacy_Generic_List(owner, 1, (char*)list_items, 1, list_title);
                        if (confirm != -1) {
                            world.players[player_idx].bc -= money_amount;
                            world.players[target_player_idx].bc += money_amount;
                            result = 1;
                        } else {
                            result = 0;
                        }
                        Diplomacy_Load_New_Ambassador(owner, target);
                    } else {
                        net_diplomacy_message.sender_player_id = (uint8_t)player_idx;
                        net_diplomacy_message.target_player_id = (uint8_t)target_player_idx;
                        net_diplomacy_message.arg1 = money_amount;
                        net_diplomacy_message.msg_type = DIP_NET_MSG_BETTER_OFFER_BC;
                        net_diplomacy_message.arg2 = response_message;

                        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[target_player_idx].network_player_id, net_diplomacy_message);
                        RUSS::Mox_Update(owner);
                        net_diplomacy_message.arg2 = -1;
                        Get_Listen_Mode_Message(owner, target);
                        do {
                            Diplomacy_Listen_Mode(owner, target, player);
                            if (net_diplomacy_message.arg2 != -1) break;
                        } while (net_diplomacy_esc_pressed == 0);

                        if (net_diplomacy_esc_pressed == 1) {
                            net_diplomacy_message.arg2 = 0;
                        }

                        result = net_diplomacy_message.arg2;
                        if (result == 1) {
                            world.players[player_idx].bc -= money_amount;
                            world.players[target_player_idx].bc += money_amount;
                        }
                    }
                }
            }
        }

        return result;
    }

    void Diplomacy_Demand(game::s_game& owner, game::id_player player, game::id_player ambassador) {
        auto& world = owner.world;
        const auto player_num = legacy_world::Encode_Player_Slot(player);
        const auto ambassador_idx = legacy_world::Encode_Player_Slot(ambassador);
        uint8_t demand_list_flags[17];
        for (int i = 0; i < 17; ++i) {
            demand_list_flags[i] = 0;
        }

        int16_t treaties_1_count = 0;
        game::id_player treaties_1[MAX_PLAYERS];
        Get_Diplomacy_Demand_Treaty_List(world, player, ambassador, 5, &treaties_1_count, treaties_1);
        if (treaties_1_count > 0) {
            demand_list_flags[0] = 1;
        }

        int16_t treaties_2_count = 0;
        game::id_player treaties_2[MAX_PLAYERS];
        if (MOX::game_type == 0) {
            Get_Diplomacy_Demand_Treaty_List(world, player, ambassador, 3, &treaties_2_count, treaties_2);
            if (treaties_2_count > 0) {
                demand_list_flags[1] = 1;
            }
        }

        int16_t treaties_3_count = 0;
        game::id_player treaties_3[MAX_PLAYERS];
        Get_Diplomacy_Demand_Treaty_List(world, player, ambassador, 2, &treaties_3_count, treaties_3);
        if (treaties_3_count > 0) {
            demand_list_flags[2] = 1;
        }

        demand_list_flags[3] = 1;
        demand_list_flags[4] = 1;

        int p2_tribute_to_p1 = world.players[ambassador_idx].tribute_treaty[player_num];
        if (p2_tribute_to_p1 > 0) {
            demand_list_flags[3] = 0;
            demand_list_flags[4] = 0;
        } else if (world.players[player_num].tribute_treaty[ambassador_idx] > 0) {
            demand_list_flags[3] = 0;
            demand_list_flags[4] = 0;
        } else if (p2_tribute_to_p1 == 1) {
            demand_list_flags[3] = 0;
        } else if (p2_tribute_to_p1 == 2) {
            demand_list_flags[3] = 0;
            demand_list_flags[4] = 0;
        }

        demand_list_flags[5] = 1;

        int16_t differential_tech_count = 0;
        uint8_t differential_tech_ids[TECH_APP_COUNT];
        int32_t differential_tech_scores[TECH_APP_COUNT];
        newtech::s_competition_scores competition;
        npcdiplo::Get_Differential_Tech_List(owner.world, player, ambassador, 0, 0xc343cb00, differential_tech_ids, differential_tech_scores, &differential_tech_count, 1, &competition);
        if (differential_tech_count > 0 && noreport == 0) {
            demand_list_flags[6] = 1;
        }

        if (Check_Surrender_System(owner.world, ambassador, player)) {
            demand_list_flags[7] = 1;
        }

        if (SHIPMOVE::Player_Has_Ships_Pestering_Other_Player(owner.world, ambassador, player)) {
            demand_list_flags[8] = 1;
        }

        demand_list_flags[9] = 1;

        fields::Assign_Auto_Function(Draw_Diplomacy_Synch_Mode, 2);
        fields::Set_Input_Delay(1);

        for (int i = 0; i < 11; ++i) {
            strlcpy(diplomacy_list_choice[i], demand_diplomacy_list[i], sizeof(diplomacy_list_choice[i]));
        }

        fonts::Set_Font_Style(4, &diplomacy_normal_colors);
        fonts::Set_Font_Highlight_Colors(&diplomacy_highlight_colors);
        fonts::Set_Font_Special_Colors(&diplomacy_special_colors);
        fonts::Set_Font_LF(4);
        Setup_Diplomacy_Help(world, 11, demand_help_entry);

        int8_t list_index = 0;
        int16_t selection = fields::Get_List_Field(owner,
            10, 0x76, 0xF5, demand_title, (char*)diplomacy_list_choice, 0x32, &list_index, demand_list_flags, 17, nullptr, 0, nullptr, 0, 0);

        switch (selection) {
            case 0: {
                char treaties_str_list[15][40];
                for (int i = 0; i < treaties_1_count; ++i) {
                    snprintf(treaties_str_list[i], sizeof(treaties_str_list[i]), s__s_0055236c, world.players[treaties_1[i].id].name);
                }
                char title[40];
                JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x47, title, 40);
                int16_t list_sel = Diplomacy_Generic_List(owner, treaties_1_count, (char*)treaties_str_list, 1, title);
                if (list_sel == -1) break;

                old_response_message = -1;
                const int16_t treaty_val = legacy_world::Encode_Player_Slot(treaties_1[list_sel]);
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 0, treaty_val, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 0, treaty_val, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 0, treaty_val, game::NO_STAR);
                    return;
                }
                break;
            }
            case 1: {
                char treaties_str_list[15][40];
                for (int i = 0; i < treaties_2_count; ++i) {
                    snprintf(treaties_str_list[i], sizeof(treaties_str_list[i]), s__s_0055236c, world.players[treaties_2[i].id].name);
                }
                char title[40];
                JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x48, title, 40);
                int16_t list_sel = Diplomacy_Generic_List(owner, treaties_2_count, (char*)treaties_str_list, 1, title);
                if (list_sel == -1) break;

                old_response_message = -1;
                const int16_t treaty_val = legacy_world::Encode_Player_Slot(treaties_2[list_sel]);
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 1, treaty_val, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 1, treaty_val, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 1, treaty_val, game::NO_STAR);
                    return;
                }
                break;
            }
            case 2: {
                char treaties_str_list[15][40];
                for (int i = 0; i < treaties_3_count; ++i) {
                    snprintf(treaties_str_list[i], sizeof(treaties_str_list[i]), s__s_0055236c, world.players[treaties_3[i].id].name);
                }
                char title[42];
                JIM::Get_Text_Message(owner, s_jimtext_lbx_00552360, 0x49, title, sizeof(title));
                int16_t list_sel = Diplomacy_Generic_List(owner, treaties_3_count, (char*)treaties_str_list, 1, title);
                if (list_sel == -1) break;

                old_response_message = -1;
                const int16_t treaty_val = legacy_world::Encode_Player_Slot(treaties_3[list_sel]);
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 2, treaty_val, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 2, treaty_val, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 2, treaty_val, game::NO_STAR);
                    return;
                }
                break;
            }
            case 3: {
                old_response_message = -1;
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 3, 0, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 3, 0, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 3, 0, game::NO_STAR);
                    return;
                }
                break;
            }
            case 4: {
                old_response_message = -1;
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 4, 0, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 4, 0, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 4, 0, game::NO_STAR);
                    return;
                }
                break;
            }
            case 5: {
                old_response_message = -1;
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 5, 0, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 5, 0, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                return;
            }
            case 6: {
                int16_t selection_tech = Diplomacy_Generic_Exchange_Tech_List(owner, player, demand_title, differential_tech_ids, differential_tech_count, 0);
                if (selection_tech == -1) break;

                old_response_message = -1;
                uint8_t tech_val = differential_tech_ids[selection_tech];
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 6, tech_val, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 6, tech_val, &response, &response_message, &competition);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 6, tech_val, game::NO_STAR);
                    return;
                }
                break;
            }
            case 7: {
                int16_t selection_sys = Diplomacy_System_Display(owner, ambassador, player, 1);
                if (selection_sys == -1) break;
                const auto selected_system = game::Star_Key_At_Slot(world, selection_sys);
                if (selected_system == game::NO_STAR) break;

                old_response_message = -1;
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 7, selection_sys, &response, selected_system);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 7, selection_sys, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 7, selection_sys, selected_system);
                    return;
                }
                break;
            }
            case 8: {
                old_response_message = -1;
                int16_t response;
                if (world.players[ambassador_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    Get_Human_Demand_Response(owner, player, ambassador, 8, 0, &response, game::NO_STAR);
                } else {
                    diplomac::Get_Demand_Response(world, player, ambassador, 8, 0, &response, &response_message);
                }
                    diplomac::Adjust_Diplomat_Modifiers(world, player, ambassador);
                if (response == 1) {
                    Diplomacy_Give_In_To_Demand(owner, player, ambassador, 8, 0, game::NO_STAR);
                }
                return;
            }
            default:
                break;
        }
    }

    static void Start_Net_Treaty(game::s_game& owner) {
        auto& world = owner.world;
        switch (net_diplomacy_treaty_type) {
            case 1:
                diplomac::Start_Treaty(
                    world,
                    talker_ambassador,
                    listen_ambassador,
                    1);
                break;
            case 2:
                diplomac::Start_Treaty(
                    world,
                    talker_ambassador,
                    listen_ambassador,
                    2);
                break;
            case 3:
                diplomac::Declare_Peace(
                    world,
                    talker_ambassador,
                    listen_ambassador);
                break;
            case 7:
                diplomac::Start_Trade_Treaty(
                    world,
                    talker_ambassador,
                    listen_ambassador);
                break;
            case 8:
                diplomac::Start_Research_Treaty(
                    world,
                    talker_ambassador,
                    listen_ambassador);
                break;
            default:
                break;
        }

        Get_Human_Form_Treaty_Message(owner, net_diplomacy_treaty_type, 3);
    }

    void Get_Net_Diplomacy_Choices(game::s_game& owner) {
        auto& world = owner.world;
        int8_t selected;
        int16_t tech_count;
        int16_t done_flag;
        uint8_t options[11];
        char title_buf[40];
        uint8_t tech_list[TECH_APP_COUNT];
        char msg_buf[400];
        int32_t costs[TECH_APP_COUNT];

        chat_message[0] = s__00551100[0];
        chat_base_x = 10;
        chat_base_y = 0x8D;
        chat_width = 300;
        old_response_message = 0;
        chat_mode_flag = 0;
        response_message = 0;
        diplomacy_message[0] = s__00551100[0];
        chat_height = 0x32;

        if (MOX::local_player != talker_ambassador) {
                    Get_Listen_Mode_Message(owner, talker_ambassador);
            Send_Diplomacy_Handshake(owner, talker_ambassador, listen_ambassador);
            do {
                Diplomacy_Synch_Mode(owner);
            } while (synch_up_established_flag == 0);
        } else {
                    Get_Listen_Mode_Message(owner, listen_ambassador);
            Send_Diplomacy_Handshake(owner, listen_ambassador, talker_ambassador);
            do {
                Diplomacy_Synch_Mode(owner);
            } while (synch_up_established_flag == 0);
        }

        done_flag = 0;
        old_response_message = 0;
        response_message = 0;
        diplomacy_message[0] = s__00551100[0];

        if (MOX::local_player != talker_ambassador) {
                    Get_Listen_Mode_Message(owner, talker_ambassador);
        }

        fields::Set_Input_Delay(1);

        while (true) {
            if (net_diplomacy_esc_pressed != 0) {
                return;
            }

            fields::Assign_Auto_Function(Draw_Diplomacy_Synch_Mode, 2);

            if (MOX::local_player != talker_ambassador) {
                if (chat_mode_flag == 0) {
                    fields::Clear_Fields();
                }

                if (net_diplomacy_esc_pressed == 1) {
                    done_flag = 1;
                }

                if (old_response_message == response_message || response_message == 0x80) {
                    Diplomacy_Listen_Mode(owner, talker_ambassador, listen_ambassador);
                } else {
                    int32_t resp = response_message;
                    chat_mode_flag = 0;

                    if (resp <= DIP_NET_MSG_TREATY_PROPOSAL) {
                        if (resp == DIP_NET_MSG_TREATY_PROPOSAL) {
                            response_message = net_diplomacy_message.arg2;
                            net_diplomacy_treaty_type = net_diplomacy_message.arg1;
                            int16_t choice = Get_Human_Treaty_Choice(owner, talker_ambassador, listen_ambassador, net_diplomacy_message.arg1);
                            old_response_message = response_message;
                            net_diplomacy_message.msg_type = response_message;
                            net_diplomacy_message.arg2 = choice;
                            net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                            net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                            NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                            RUSS::Mox_Update(owner);
                            response_message = 0;
                            old_response_message = 0;

                            if (choice == 0 || choice == 1) {
                    Get_Listen_Mode_Message(owner, talker_ambassador);
                            } else if (choice == 3) {
                                Start_Net_Treaty(owner);
                            }
                        } else if (resp == 0x82) {
                            if (net_diplomacy_esc_pressed == 0) {
                                Diplomacy_Display_Response(owner);
                            }
                            done_flag = 1;
                        }
                    } else if (resp <= DIP_NET_MSG_BETTER_OFFER_BC) {
                        switch (resp) {
                            case DIP_NET_MSG_BREAK_TREATY: {
                                response_message = net_diplomacy_message.arg2;
                                Get_Human_Break_Treaty_Message(owner, talker_ambassador, net_diplomacy_message.arg1);
                                switch (net_diplomacy_message.arg1) {
                                    case 1:
                                    case 2:
                                        diplomac::Break_Treaties(world, talker_ambassador, listen_ambassador);
                                        break;
                                    case 7:
                                        diplomac::Break_Trade(world, talker_ambassador, listen_ambassador);
                                        break;
                                    case 8:
                                        diplomac::Break_Research(world, talker_ambassador, listen_ambassador);
                                        break;
                                    case 9:
                                    case 10:
                                        diplomac::Break_Tribute(world, talker_ambassador, listen_ambassador);
                                        break;
                                }
                                response_message = 0;
                                old_response_message = 0;
                                break;
                            }
                            case DIP_NET_MSG_DECLARE_WAR: {
                                Get_Human_Declare_War_Message(owner, talker_ambassador);
                                response_message = 0;
                                old_response_message = 0;
                                diplomac::Declare_War(world, talker_ambassador, listen_ambassador);
                                break;
                            }
                            case DIP_NET_MSG_SURRENDER: {
                                Handle_Net_Diplomacy_Surrender(owner, talker_ambassador, listen_ambassador);
                                done_flag = 1;
                                break;
                            }
                            case DIP_NET_MSG_GIFT_RESPONSE: {
                                response_message = 0;
                                old_response_message = 0;
                                const auto gift_star = net_diplomacy_message.arg1 == 4
                                    ? game::Star_Key_At_Slot(world, net_diplomacy_message.arg2) : game::NO_STAR;
                                Get_Human_Offer_Gift_Message(owner, talker_ambassador, net_diplomacy_message.arg1, net_diplomacy_message.arg2);
                                response_message = 0;
                                old_response_message = 0;
                                switch (net_diplomacy_message.arg1) {
                                    case 1:
                                        world.players.at(talker_ambassador.id).bc -= net_diplomacy_message.arg2;
                                        world.players.at(listen_ambassador.id).bc += net_diplomacy_message.arg2;
                                        break;
                                    case 2:
                                        diplomac::Start_Tribute_Treaty(world, talker_ambassador, listen_ambassador, net_diplomacy_message.arg2);
                                        break;
                                    case 3:
                                        COLCALC::Player_Gets_Tech_App(owner, &world.players.at(listen_ambassador.id), net_diplomacy_message.arg2, MOX::Tech_Grant_Context());
                                        break;
                                    case 4:
                                        Commit_System_Offer(world, gift_star, talker_ambassador, listen_ambassador);
                                        break;
                                }
                                break;
                            }
                            case DIP_NET_MSG_DEMAND: {
                                const auto type = net_diplomacy_message.arg1;
                                const auto argument = net_diplomacy_message.arg2;
                                const auto selected = type == 7 ? game::Star_Key_At_Slot(world, argument) : game::NO_STAR;
                                int16_t demand_choice = 0;
                                if (type != 7 || selected != game::NO_STAR) {
                                Get_Human_Demand_Message(owner, talker_ambassador, type, argument);
                                    demand_choice = Get_Human_Demand_Choice(owner, listen_ambassador, talker_ambassador, type, selected);
                                }
                                response_message = 0xA8;
                                if (demand_choice == 1) {
                                    Diplomacy_Give_In_To_Demand(owner, talker_ambassador, listen_ambassador, type, argument, selected);
                                    response_message = 0xA9;
                                }
                                old_response_message = response_message;
                                net_diplomacy_message.msg_type = response_message;
                                net_diplomacy_message.arg2 = demand_choice;
                                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                                net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                                NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                                RUSS::Mox_Update(owner);
                                Get_Listen_Mode_Message(owner, talker_ambassador);
                                break;
                            }
                            case DIP_NET_MSG_BETTER_OFFER_SYSTEM: {
                                response_message = old_response_message;
                                const auto selected = game::Star_Key_At_Slot(world, net_diplomacy_message.arg1);
                                int16_t list_choice = selected == game::NO_STAR ? -1
                                    : Diplomacy_Generic_System_List(owner, net_diplomacy_message.arg1, talker_ambassador, listen_ambassador, 0);
                                if (list_choice == -1) {
                                    Get_Listen_Mode_Message(owner, talker_ambassador);
                                    list_choice = 0;
                                } else {
                                    list_choice = Commit_System_Offer(world, selected, talker_ambassador, listen_ambassador) ? 1 : 0;
                                    if (list_choice == 1) Start_Net_Treaty(owner);
                                }
                                net_diplomacy_message.msg_type = response_message;
                                net_diplomacy_message.arg2 = list_choice;
                                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                                net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                                NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                                RUSS::Mox_Update(owner);
                                response_message = 0;
                                old_response_message = 0;
                                break;
                            }
                            case DIP_NET_MSG_BETTER_OFFER_TECH: {
                                response_message = old_response_message;
                                char* tech_name = TECH::Technology_Applications_Name(world, net_diplomacy_message.arg1, talker_ambassador);
                                snprintf(msg_buf, sizeof(msg_buf), "  %s", tech_name);
                                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 9, title_buf, 40);
                                int16_t list_choice = Diplomacy_Generic_List(owner, 1, msg_buf, 1, title_buf);
                                if (list_choice == -1) {
                                    Get_Listen_Mode_Message(owner, talker_ambassador);
                                    list_choice = 0;
                                } else {
                                    COLCALC::Player_Gets_Tech_App(owner, &world.players.at(listen_ambassador.id), net_diplomacy_message.arg1, MOX::Tech_Grant_Context());
                                    Start_Net_Treaty(owner);
                                    list_choice = 1;
                                }
                                net_diplomacy_message.msg_type = response_message;
                                net_diplomacy_message.arg2 = list_choice;
                                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                                net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                                NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                                RUSS::Mox_Update(owner);
                                response_message = 0;
                                old_response_message = 0;
                                break;
                            }
                            case DIP_NET_MSG_TECH_EXCHANGE_PROPOSE: {
                                response_message = 0;
                                old_response_message = 0;
                                Get_Human_Tech_Exchange_First_Message(owner, talker_ambassador, listen_ambassador, net_diplomacy_message.arg1);
                                net_diplomacy_tech_offered = net_diplomacy_message.arg1;
                                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 4, title_buf, 40);
                                npcdiplo::Get_Differential_Tech_List(world, listen_ambassador, talker_ambassador, 0, 0xC343CB00, (uint8_t*)tech_list, costs, &tech_count, 1);
                                int16_t exch_choice = Diplomacy_Generic_Exchange_Tech_List(owner, listen_ambassador, title_buf, tech_list, tech_count, 0);
                                if (exch_choice >= 0) {
                                    exch_choice = tech_list[exch_choice];
                                }
                                net_diplomacy_message.msg_type = response_message;
                                net_diplomacy_message.arg2 = exch_choice;
                                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                                net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                                NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                                RUSS::Mox_Update(owner);
                                Get_Listen_Mode_Message(owner, talker_ambassador);
                                break;
                            }
                            case DIP_NET_MSG_TECH_EXCHANGE_DECISION: {
                                response_message = 0;
                                old_response_message = 0;
                                if (net_diplomacy_message.arg1 == -1) {
                                    Get_Human_Tech_Exchange_Decline_Message(owner);
                                } else {
                                    COLCALC::Player_Gets_Tech_App(owner, &world.players.at(talker_ambassador.id), net_diplomacy_tech_offered, MOX::Tech_Grant_Context());
                                    COLCALC::Player_Gets_Tech_App(owner, &world.players.at(listen_ambassador.id), net_diplomacy_message.arg2, MOX::Tech_Grant_Context());
                                    Get_Human_Tech_Exchange_Accept_Message(owner);
                                }
                                response_message = 0;
                                old_response_message = 0;
                                break;
                            }
                            case DIP_NET_MSG_SWITCH_TALKER: {
                                response_message = 0;
                                old_response_message = 0;
                                snprintf(diplomacy_message, sizeof(diplomacy_message), "%s", s__00551100);
                                break;
                            }
                            case DIP_NET_MSG_BETTER_OFFER_BC: {
                                response_message = old_response_message;
                                snprintf(msg_buf, sizeof(msg_buf), s__d_BC_00552384, net_diplomacy_message.arg1);
                                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 9, title_buf, 40);
                                int16_t list_choice = Diplomacy_Generic_List(owner, 1, msg_buf, 1, title_buf);
                                if (list_choice == -1) {
                                    Get_Listen_Mode_Message(owner, talker_ambassador);
                                    list_choice = 0;
                                } else {
                                    world.players.at(talker_ambassador.id).bc -= net_diplomacy_message.arg1;
                                    world.players.at(listen_ambassador.id).bc += net_diplomacy_message.arg1;
                                    Start_Net_Treaty(owner);
                                    list_choice = 1;
                                }
                                net_diplomacy_message.msg_type = response_message;
                                net_diplomacy_message.arg2 = list_choice;
                                net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                                net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                                NETPROTO::Send_Diplomacy_Message(owner, world.players.at(talker_ambassador.id).network_player_id, net_diplomacy_message);
                                RUSS::Mox_Update(owner);
                                response_message = 0;
                                old_response_message = 0;
                                break;
                            }
                        }
                    }
                }
            } else {
                chat_mode_flag = 0;

                if (world.players.at(talker_ambassador.id).traits[TRAIT_REPULSIVE] == 1 || world.players.at(listen_ambassador.id).traits[TRAIT_REPULSIVE] == 1) {
                    Get_Main_Repulsive_Diplomacy_Choices(owner, talker_ambassador, listen_ambassador, 1);
                    fields::Clear_Fields();
                } else {
                    for (int i = 0; i < 11; ++i) {
                        options[i] = 1;
                    }
                    Diplomacy_Set_Main_Options(world, talker_ambassador, listen_ambassador, options);

                    for (int i = 0; i < 11; ++i) {
                        strlcpy(diplomacy_list_choice[i], main_net_diplomacy_list[i], sizeof(diplomacy_list_choice[i]));
                    }

                    fonts::Set_Font_Style(4, &diplomacy_normal_colors);
                    fonts::Set_Font_Highlight_Colors(&diplomacy_highlight_colors);
                    fonts::Set_Font_Special_Colors(&diplomacy_special_colors);
                    fonts::Set_Font_LF(4);
                    Setup_Diplomacy_Help(world, 11, main_net_diplomacy_help_entry);

                    selected = 0;
                    int16_t main_choice = fields::Get_List_Field(owner,
                        10, 118, 245, main_diplomacy_title, reinterpret_cast<char*>(diplomacy_list_choice), 50, &selected, options, 17, nullptr, 0, nullptr, 0, 0);

                    switch (main_choice) {
                        case 0:
                            diplomacy_message[0] = s__00551100[0];
                            Diplomacy_Propose_Treaty(owner, talker_ambassador, listen_ambassador);
                            response_message = 0;
                            old_response_message = 0;
                            chat_mode_flag = 0;
                            fields::Clear_Fields();
                            break;
                        case 1:
                            diplomacy_message[0] = s__00551100[0];
                            Diplomacy_Break_Treaty(owner, talker_ambassador, listen_ambassador);
                            old_response_message = 0;
                            response_message = 0;
                            diplomacy_message[0] = s__00551100[0];
                            fields::Clear_Fields();
                            break;
                        case 2:
                            diplomacy_message[0] = s__00551100[0];
                            Diplomacy_Demand(owner, talker_ambassador, listen_ambassador);
                            fields::Clear_Fields();
                            break;
                        case 3:
                            diplomacy_message[0] = s__00551100[0];
                            Diplomacy_Offer_Gift(owner, talker_ambassador, listen_ambassador);
                            fields::Clear_Fields();
                            break;
                        case 4:
                            diplomacy_message[0] = s__00551100[0];
                            Diplomacy_Exchange_Technology(owner, talker_ambassador, listen_ambassador);
                            fields::Clear_Fields();
                            break;
                        case 5:
                            if (Diplomacy_Declare_War_Resolution(owner, talker_ambassador, listen_ambassador) == 1) {
                                Diplomacy_Display_Response(owner);
                            }
                            fields::Clear_Fields();
                            break;
                        case 6:
                            if (Diplomacy_Surrender(owner, talker_ambassador, listen_ambassador) == 1) {
                                done_flag = 1;
                            }
                            fields::Clear_Fields();
                            break;
                        case 7:
                            Diplomacy_Main_Net_Chat(owner, listen_ambassador);
                            if (net_diplomacy_esc_pressed == 1) {
                                done_flag = 1;
                            }
                            fields::Clear_Fields();
                            break;
                        case 8:
                            Diplomacy_Net_Switcheroo(owner);
                            Get_Listen_Mode_Message(owner, talker_ambassador);
                            fields::Clear_Fields();
                            break;
                        case -1:
                        case 9:
                            net_diplomacy_message.sender_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(talker_ambassador));
                            net_diplomacy_message.target_player_id = static_cast<uint8_t>(legacy_world::Encode_Player_Slot(listen_ambassador));
                            net_diplomacy_message.arg2 = -1;
                            net_diplomacy_message.msg_type = 0x82;
                            done_flag = 1;
                            NETPROTO::Send_Diplomacy_Message(owner, world.players.at(listen_ambassador.id).network_player_id, net_diplomacy_message);
                            RUSS::Mox_Update(owner);
                            fields::Clear_Fields();
                            break;
                        default:
                            fields::Clear_Fields();
                            break;
                    }
                }
            }

            if (done_flag != 0) {
                return;
            }
        }
    }

    void Get_Human_Tech_Exchange_Message(game::s_game& owner, game::id_player second, game::id_player first, int16_t tech_1, int16_t tech_2) {
        const auto& world = owner.world;
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x2F, diplomacy_message, 0xFA);
        JIM::Decode_Text_Name_Tech_And_Other_Tech(world, diplomacy_message, second, first, tech_2, tech_1, 0xFA);
    }

    void Get_Human_Tech_Exchange_First_Message(game::s_game& owner, game::id_player first, game::id_player second, int16_t tech_id) {
        const auto& world = owner.world;
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x30, diplomacy_message, 0xFA);
        JIM::Decode_Text_Name_And_Other_Tech(world, diplomacy_message, first, second, tech_id, 0xFA);
    }

    void Get_Human_Tech_Exchange_Accept_Message(game::s_game& owner) {
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x31, diplomacy_message, 0xFA);
    }

    void Get_Human_Tech_Exchange_Decline_Message(game::s_game& owner) {
        JIM::Get_Text_Message(owner, s_jimtext2_lbx_00552340, 0x32, diplomacy_message, 0xFA);
    }

    /**
     * @brief Gets the human player's response to a diplomacy demand.
     *
     * @param player_id The player making the demand.
     * @param target_player_id The player receiving the demand.
     * @param demand_type The demand category being resolved.
     * @param demand_arg Extra demand data such as a tech, treaty target, or system.
     * @param out_choice Output for the selected human response.
     */
    void Get_Human_Demand_Response(game::s_game& owner, game::id_player player, game::id_player target, int16_t demand_type, int16_t demand_arg, int16_t* out_choice, game::id_star selected_system) {
        if (demand_type == 7) {
            demand_arg = game::Star_Slot(owner.world, selected_system);
            if (demand_arg < 0) { *out_choice = 0; return; }
        }
        const auto player_id = player.id;
        const auto target_player_id = target.id;
        int16_t choice_1_response = 0xA9;
        int16_t choice_else_response = 0xA8;

        if (MOX::game_type == 1 /* SINGLE_PLAYER */) {
            old_response_message = response_message;
            Get_Human_Demand_Message(owner, player, demand_type, demand_arg);
            Diplomacy_Load_New_Ambassador(owner, player);

            // Keep the demander's ambassador loaded. System confirmation takes
            // the giver first, followed by the receiver.
            int16_t choice = demand_type == 7
                ? Get_Human_Demand_Choice(owner, target, player, demand_type, selected_system, true)
                : Get_Human_Demand_Choice(owner, player, target, demand_type, game::NO_STAR);
            *out_choice = choice;

            old_response_message = -1;
            response_message = choice_1_response;

            if (*out_choice != 1) {
                response_message = choice_else_response;
            }

            Diplomacy_Load_New_Ambassador(owner, player);
        } else {
            net_diplomacy_message.sender_player_id = (uint8_t)player_id;
            net_diplomacy_message.target_player_id = (uint8_t)target_player_id;
            net_diplomacy_message.arg1 = demand_type;
            net_diplomacy_message.msg_type = DIP_NET_MSG_DEMAND;
            net_diplomacy_message.arg2 = demand_arg;

            NETPROTO::Send_Diplomacy_Message(owner, owner.world.players[target_player_id].network_player_id, net_diplomacy_message);

            RUSS::Mox_Update(owner);
                Get_Listen_Mode_Message(owner, target);
            net_diplomacy_message.arg2 = -1;

            do {
                Diplomacy_Listen_Mode(owner, target, player);
            } while (net_diplomacy_message.arg2 == -1 && net_diplomacy_esc_pressed == 0);

            if (net_diplomacy_esc_pressed == 1) {
                net_diplomacy_message.arg2 = 0;
            }

            *out_choice = net_diplomacy_message.arg2;
        }
    }

    const char* __cdecl An(char* text) {
        if (MOX::settings.language != 0) {
            return s__00551100;
        }

        char first_char = *text;

        // Check if the first character is a vowel (case-insensitive)
        if (first_char == 'A' || first_char == 'a' ||
            first_char == 'E' || first_char == 'e' ||
            first_char == 'I' || first_char == 'i' ||
            first_char == 'O' || first_char == 'o' ||
            first_char == 'U' || first_char == 'u') {
            return "an";
        }

        return "a";
    }

    void Diplomacy_Give_In_To_Demand(game::s_game& owner, game::id_player asker, game::id_player giver, int16_t demand_type, int16_t demand_data, game::id_star selected_system) {
        auto& world = owner.world;
        const auto asking_player_idx = asker.id;
        const auto giving_player_idx = giver.id;
        switch (demand_type) {
            case 0:
                world.players[giving_player_idx].delayed_diplomacy_orders[demand_data] = 0;
                break;

            case 1:
                world.players[giving_player_idx].delayed_diplomacy_orders[demand_data] = 1;
                break;

            case 2:
                world.players[giving_player_idx].delayed_diplomacy_orders[demand_data] = 2;
                break;

            case 3:
                diplomac::Start_Tribute_Treaty(world, giver, asker, 1);
                break;

            case 4:
                diplomac::Start_Tribute_Treaty(world, giver, asker, 2);
                break;

            case 6:
                COLCALC::Player_Gets_Tech_App(owner, &world.players[asking_player_idx], demand_data, MOX::Tech_Grant_Context());
                break;

            case 7:
                Commit_System_Offer(world, selected_system, giver, asker);
                break;

            case 8: {
                int32_t r1 = game_random::Random(world, 50);
                int32_t r2 = game_random::Random(world, 50);
                world.players[giving_player_idx].stop_blockading_duration[asking_player_idx] = (int8_t)r1 + (int8_t)r2 + 10;
            } break;

            case 5:
            default:
                break;
        }
    }

    void Diplomacy_Synch_Mode(game::s_game& owner) {
        old_response_message = 0;
        response_message = 0;

        fields::Assign_Auto_Function(Draw_Diplomacy_Listen_Mode, 2);
        timer::Mark_Time();
        fields::Clear_Fields();

        Draw_Diplomacy_Synch_Mode(owner);
        RUSS::Mox_Sync_Update(owner);

        timer::Release_Time(2);
        fields::Assign_Auto_Function(Draw_Diplomacy_Synch_Mode, 2);
    }

    void Get_Human_Demand_Message(game::s_game& owner, game::id_player player, int16_t demand_type, int16_t item_idx) {
        const auto& world = owner.world;
        switch (demand_type) {
            case 0:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x13, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Name(world, diplomacy_message, player, legacy_world::Decode_Player_Slot(item_idx), 0xfa);
                break;
            case 1:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x14, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Name(world, diplomacy_message, player, legacy_world::Decode_Player_Slot(item_idx), 0xfa);
                break;
            case 2:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x15, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Name(world, diplomacy_message, player, legacy_world::Decode_Player_Slot(item_idx), 0xfa);
                break;
            case 3:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x16, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Stat(world, diplomacy_message, player, 5, 0xfa);
                break;
            case 4:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x16, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Stat(world, diplomacy_message, player, 10, 0xfa);
                break;
            case 5:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x17, diplomacy_message, 0xfa);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 0xfa);
                break;
            case 6:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x18, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_Tech(world, diplomacy_message, player, item_idx, 0xfa);
                break;
            case 7:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x19, diplomacy_message, 0xfa);
                JIM::Decode_Text_Name_And_System(world, diplomacy_message, player, item_idx, 0xfa);
                break;
            case 8:
                JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x1a, diplomacy_message, 0xfa);
                JIM::Decode_Text_Race(world, diplomacy_message, player, 0xfa);
                break;
            default:
                break;
        }
    }

    /**
     * @brief Displays a list for the human player to select a demand (e.g., star system or tech).
     * 
     * @param player_idx The index of the player making the demand.
     * @param other_player_idx The index of the player being demanded from.
     * @param demand_type The type of demand being made (e.g., 7 for a Star System).
     * @param demand_item_id An additional identifier used for system selection.
     * @return int16_t 1 if a choice was made (or for system demands), 0 if cancelled.
     */
    int16_t Get_Human_Demand_Choice(game::s_game& owner, game::id_player player, game::id_player other, int16_t demand_type, game::id_star selected_system, bool local_demand) {
        char cancel_btn_text[40];
        char demand_text[80];
        int16_t result = 0;

        if (demand_type == 7) {
            const auto slot = game::Star_Slot(owner.world, selected_system);
            if (slot < 0) return 0;
            const auto first = local_demand ? other : player;
            const auto second = local_demand ? player : other;
            const auto choice = system_demand_prompt ? system_demand_prompt(owner.world, selected_system, first, second)
                : Diplomacy_Generic_System_List(owner, slot, first, second, 1);
            return choice != -1 && COLCALC::May_Surrender_Star(owner.world, selected_system, player, other) ? 1 : 0;
        } else {
            JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext_lbx, 79 /* MSG_DEMAND_HEADER */, demand_text, 40);
            JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext_lbx, 80 /* MSG_DEMAND_SUBHEADER */, &demand_text[40], 40);

            fields::Deactivate_Help_List();

            JIM::Get_Text_Message(owner, DIP_SCRN::s_jimtext2_lbx, 0 /* MSG_CANCEL */, cancel_btn_text, 40);

            if (DIP_SCRN::Diplomacy_Generic_List(owner, 2, demand_text, 0, cancel_btn_text) == 0) {
                result = 1;
            }
        }

        return result;
    }

    int16_t Diplomacy_Generic_System_List(game::s_game& owner, int16_t star_idx, game::id_player giver, game::id_player receiver, int16_t mode_flag) {
        s_animation_header* saved_bg_seg;
        int16_t result;
        int8_t current_selection;
        uint8_t enabled_flags[10];
        char list_title[40];

        COLONY::using_colony_screen_palette = 1;
        MOX::star_bg_index = 0;
        saved_bg_seg = MOX::star_bg_seg;
        MOX::current_screen = 6;
        MOX::galaxy_map_scanned_star = game::Star_Key_At_Slot(owner.world, star_idx);
        diplomacy_scan_input_flag = star_idx;
        MOX::star_bg_seg = diplomacy_system_star_background_seg;
        diplomacy_system_giver = giver;
        diplomacy_system_receiver = receiver;

        Diplomacy_System_Scan(owner.world, MOX::galaxy_map_scanned_star, giver, &diplomacy_system_capitol,
            &diplomacy_system_planet_count, diplomacy_system_planet_list);

        diplomacy_system_population = COLCALC::Get_System_Population(owner.world, giver, star_idx);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x38 /* 56 */, system_million_colonists_buffer, 0x1E /* 30 */);
        JIM::Decode_Text_Stat(owner.world, system_million_colonists_buffer, diplomacy_system_population, 0x1E);

        JIM::Get_Text_Message(owner, s_jimtext2_lbx, 0x3A /* 58 */, system_x_star_system_buffer, 0x23 /* 35 */);
        JIM::Decode_Text_System(owner.world, system_x_star_system_buffer, star_idx, 0x23);

        memset(enabled_flags, 1, sizeof(enabled_flags));

        JIM::Get_Text_Message(owner, s_jimtext_lbx, 0x4B /* 75 */, list_title, 0x28 /* 40 */);

        if (mode_flag == 1) {
            Get_Human_Demand_Message(owner, diplomacy_system_receiver, 7, star_idx);
        } else {
            JIM::Get_Text_Message(owner, s_jimtext_lbx, 0x4E /* 78 */, diplomacy_message, 0xFA /* 250 */);
        }

        JIM::Get_Text_Message(owner, s_jimtext_lbx, 0x4F /* 79 */, diplomacy_list_choice[0], 0x32 /* 50 */);
        JIM::Get_Text_Message(owner, s_jimtext_lbx, 0x50 /* 80 */, diplomacy_list_choice[1], 0x32);
        diplomacy_list_choice[2][0] = s_empty[0];

        fields::Clear_Fields();
        fields::Assign_Auto_Function(Diplomacy_Generic_System_List_Draw, 2);
        fields::Set_Input_Delay(1);

        fonts::Set_Font_Style(4, &diplomacy_normal_colors);
        fonts::Set_Font_Highlight_Colors(&diplomacy_highlight_colors);
        fonts::Set_Font_Special_Colors(&diplomacy_special_colors);
        fonts::Set_Font_LF(4);

        current_selection = 0;
        result = fields::Get_List_Field(owner, 10, 102, 245, list_title, (const char*)diplomacy_list_choice, 50, &current_selection, enabled_flags, 17, 0, 0, nullptr, 0, 0);

        MOX::star_bg_seg = saved_bg_seg;
        COLONY::using_colony_screen_palette = 0;

        if (result == -1 || result == 1) {
            result = -1;
        }

        return result;
    }

    /**
     * @brief Draws the selected system summary and colony list for the diplomacy UI.
     *
     * @param star_idx The scanned star-system index.
     * @param selected_planet_idx The highlighted planet index, or -1 when none is highlighted.
     */
    void Draw_Diplomacy_System_Text(const game::s_game_state& world, int16_t star_idx, game::id_planet selected_planet) {
        char text_buffer[80];
        bool use_special_colors = false;

        if (selected_planet == game::NO_PLANET) {
            fonts::Set_Font_Style_Shadow_Down(4, &DIP_SCRN::diplomacy_normal_colors);
        } else {
            use_special_colors = true;
            fonts::Set_Font_Style_Shadow_Down(4, &DIP_SCRN::diplomacy_special_colors);
        }

        strlcpy(text_buffer, DIP_SCRN::system_x_star_system_buffer, sizeof(text_buffer));

        if (!COLCALC::May_Surrender_Star(world, game::Star_Key_At_Slot(world, star_idx), DIP_SCRN::diplomacy_system_giver, DIP_SCRN::diplomacy_system_receiver)) {
            fonts::Set_Font_Style_Shadow_Down(4, &DIP_SCRN::diplomacy_special_colors);
            strlcat(text_buffer, DIP_SCRN::system_unsurrenderable_buffer, sizeof(text_buffer));
            use_special_colors = true;
        }

        fonts::Print(10, 287 /* 0x11f */, text_buffer);

        if (selected_planet != game::NO_PLANET || use_special_colors) {
            fonts::Set_Font_Style_Shadow_Down(3, &DIP_SCRN::diplomacy_special_colors);
        } else {
            fonts::Set_Font_Style_Shadow_Down(3, &DIP_SCRN::diplomacy_normal_colors);
        }

        fonts::Print(10, 309 /* 0x135 */, DIP_SCRN::system_million_colonists_buffer);

        if (DIP_SCRN::diplomacy_system_planet_count > 0) {
            int y_offset = 32;
            for (int16_t i = 0; i < DIP_SCRN::diplomacy_system_planet_count; ++i) {
                const auto id = DIP_SCRN::diplomacy_system_planet_list[i];
                const auto* planet = &world.planets.at(id);

                snprintf(text_buffer, sizeof(text_buffer), "%s, %s", MOX::planet_size_string[planet->size], MOX::planet_climate_string[planet->climate]);

                if (id == selected_planet) {
                    strlcat(text_buffer, DIP_SCRN::system_homeworld_buffer, sizeof(text_buffer));
                }

                fonts::Print(10, y_offset + 291 /* 0x123 */, text_buffer);
                y_offset += 14;
            }
        }
    }

    /**
     * @brief Redraws the diplomacy system selection list and current system details.
     */
    void Diplomacy_Generic_System_List_Draw(game::s_game& owner) {
        Draw_Diplomacy_Synch_Mode(owner);
        Draw_Diplomacy_System(owner.world);

        Draw_Diplomacy_System_Text(
            owner.world,
            diplomacy_scan_input_flag,
            diplomacy_system_capitol);
    }

    /**
     * @brief Swaps the active talker and listener roles during network diplomacy.
     */
    void Diplomacy_Net_Switcheroo(game::s_game& owner) {
        const auto original_talker = DIP_SCRN::talker_ambassador;
        const auto original_listen = DIP_SCRN::listen_ambassador;

        DIP_SCRN::old_response_message = -1;
        DIP_SCRN::net_diplomacy_message.arg2 = -1;

        // Perform Ambassador swap
        DIP_SCRN::talker_ambassador = original_listen;
        DIP_SCRN::listen_ambassador = original_talker;

        // Populate message with original state before variables were swapped
        DIP_SCRN::net_diplomacy_message.sender_player_id = static_cast<uint8_t>(original_listen.id);
        DIP_SCRN::net_diplomacy_message.target_player_id = static_cast<uint8_t>(original_talker.id);
        DIP_SCRN::net_diplomacy_message.msg_type = DIP_NET_MSG_SWITCH_TALKER;

        // Send message to the new talker (who was the original listener)
        NETPROTO::Send_Diplomacy_Message(owner, owner.world.players.at(DIP_SCRN::talker_ambassador.id).network_player_id,
            net_diplomacy_message);

        RUSS::Mox_Update(owner);

        DIP_SCRN::response_message = 0;
        DIP_SCRN::old_response_message = 0;
    }

    /**
     * @brief Returns whether a diplomacy message ID expects player interaction.
     *
     * @param msg_id The diplomacy message identifier to test.
     * @return 1 if the message is interactive, otherwise 0.
     */
    int8_t __cdecl Diplomacy_Message_Is_Interactive(int16_t msg_id) {
        if (msg_id >= 0x53 && msg_id <= 0x55) {
            return 1;
        }

        if (msg_id >= 0x61 && msg_id <= 0x68) {
            return 1;
        }

        if (msg_id == 0x7D) {
            return 1;
        }

        if (msg_id == 0x56) {
            return 1;
        }

        if (msg_id == 0x69) {
            return 1;
        }

        if (msg_id == 0x6A) {
            return 1;
        }

        if (msg_id >= 0x1C && msg_id <= 0x24) {
            return 1;
        }

        return 0;
    }

    void __cdecl Diplomacy_Receive_Message(uint32_t sender_net_id, uint16_t msg_code, uint32_t payload_len_or_unused, s_dipscrn_net_message* message) {
        (void)sender_net_id;
        (void)payload_len_or_unused;

        if (msg_code < DIP_NET_PACKET_MESSAGE || msg_code >= DIP_NET_PACKET_RANGE_END) {
            return;
        }

        if (msg_code == DIP_NET_PACKET_MESSAGE) {
            net_diplomacy_chat_message[0] = s__00551100[0];
            receive_chat_message[0] = s__00551100[0];

            net_diplomacy_message.sender_player_id = message->sender_player_id;
            net_diplomacy_message.target_player_id = message->target_player_id;
            net_diplomacy_message.msg_type = message->msg_type;
            net_diplomacy_message.arg2 = message->arg2;
            net_diplomacy_message.arg1 = message->arg1;

            switch (net_diplomacy_message.msg_type) {
                case DIP_NET_MSG_GOODBYE:
                    net_diplomacy_esc_pressed = 1;
                    return;

                case DIP_NET_MSG_SWITCH_TALKER:
                    net_diplomacy_message.msg_type = 0;
                    response_message = 0;
                    old_response_message = 0;
                    strlcpy(diplomacy_message, s__00551100, sizeof(diplomacy_message));
                    // Fallthrough to default behavior
                    break;

                case DIP_NET_MSG_HANDSHAKE:
                    synch_up_established_flag = 1;
                    return;

                case DIP_NET_MSG_UNUSED_0x3F6:
                    return;

                default:
                    break;
            }

            response_message = net_diplomacy_message.msg_type;
            talker_ambassador = legacy_world::Decode_Player_Slot(net_diplomacy_message.sender_player_id);
            listen_ambassador = legacy_world::Decode_Player_Slot(net_diplomacy_message.target_player_id);
            return;
        }

        if (msg_code == DIP_NET_PACKET_CHAT) {
            strlcpy(receive_chat_message, (char*)message, sizeof(receive_chat_message));
        }
    }
} // namespace DIP_SCRN
