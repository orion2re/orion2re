#pragma once
#include <cstdint>

#define DIP_SCRN_MAIN_LIST_CAPACITY 40
#define DIP_SCRN_SMALL_LIST_CAPACITY 30

struct s_dipscrn_net_message;
namespace diplomac { struct s_conversation; }

namespace DIP_SCRN {
    using t_system_demand_prompt = int16_t (*)(game::s_game_state&, game::id_star, game::id_player, game::id_player);
    extern t_system_demand_prompt system_demand_prompt;
    bool Commit_System_Offer(game::s_game_state& world, game::id_star selected, game::id_player giver, game::id_player receiver);
    extern s_mouse_list diplomacy_hand_mouse;
    extern s_mouse_list diplomacy_blank_mouse;
    extern uint8_t noreport;
    extern uint8_t ambassador_option;
    extern int16_t main_diplomacy_help_entry[8];
    extern int16_t response_message;
    extern uint16_t synch_up_established_flag;
    extern int16_t old_response_message;
    extern int16_t propose_treaty_help_entry[7];
    extern char* main_diplomacy_title;
    extern char* propose_treaty_title;
    extern game::id_player talker_ambassador;
    extern int16_t diplomacy_current_music;
    extern int16_t net_diplomacy_esc_pressed;
    extern uint8_t target_tech_list[TECH_APP_COUNT];
    extern game::id_player listen_ambassador;
    extern int16_t exchange_tech_count;
    extern char* main_diplomacy_list[9];
    extern char* propose_treaty_diplomacy_list[7];
    extern uint8_t exchange_tech_list[TECH_APP_COUNT];
    extern char chat_message[100];
    extern int16_t diplomacy_quit_chat_field;
    extern int16_t net_diplomacy_treaty_type;
    extern int16_t diplomacy_chat_field;
    extern char net_diplomacy_chat_message[100];
    extern char* player_number_name_buffer;
    extern char* player_name_ambassador_buffer;
    extern char receive_chat_message[110];
    extern game::id_player current_ambassador;
    extern char diplomacy_message[250];
    extern int16_t main_net_diplomacy_help_entry[10];
    extern int16_t net_diplomacy_tech_offered;
    extern const char s_empty_string_00551100[];
    extern const char s_empty_string[];
    extern const char s_empty[];
    extern const char s_jimtext_lbx[];
    extern const char s__00551100[];
    extern const char s_jimtext2_lbx_00552340[];
    extern const char s_jimtext2_lbx[];
    extern const char s_jimtext_lbx_00552360[];
    extern const char s__d_BC_00552384[];
    extern const char s_fmt_s_0055236c[];
    extern const char s__s_0055236c[];
    extern const char s_fmt_d_bc_00552384[];
    extern const char s_fmt_BC[];
    extern const char s_fmt_comma[];
    extern const char s_fmt_dot[];
    extern const char s_FWEE[];
    extern const char s_DIPLOMSP_LBX[];
    extern const char s_DIPLOMSI_LBX[];
    extern const char s_DIPLOMSS_LBX[];
    extern const char s_DIPLOMSF_LBX[];
    extern const char s_DIPLOMSG_LBX[];
    extern const char s_DIPLOMSE_LBX[];

    const char* __cdecl An(char* text);

    int8_t __cdecl Diplomacy_Message_Is_Interactive(int16_t msg_id);

    extern uint16_t chat_width;

    extern uint16_t chat_base_y;

    extern uint16_t chat_base_x;

    extern uint16_t chat_height;

    extern uint8_t chat_mode_flag;

    extern s_colors diplomacy_normal_colors;

    extern s_colors diplomacy_highlight_colors;

    extern s_colors diplomacy_special_colors;

    extern int16_t break_treaty_help_entry[7];

    extern char* break_treaty_title;

    extern char* break_treaty_diplomacy_list[7];

    extern char diplomacy_list_choice[15][50];

    extern s_help_box jim_help_list[15];

    int16_t Check_Better_Offer_Available(const game::s_game_state& world, game::id_player player, game::id_player other);

    void Get_Human_Propose_Treaty_Message(game::s_game& owner, int16_t treaty_type);


    void Diplomacy_Screen(game::s_game& owner, game::id_player player);

    void Diplomacy_Fade_In(game::s_game& owner);

    void Get_Net_Diplomacy_Choices(game::s_game& owner);
    void Get_Main_Diplomacy_Choices(game::s_game& owner, diplomac::s_conversation& conversation);
    void Get_Main_Repulsive_Diplomacy_Choices(game::s_game& owner, game::id_player speaker, game::id_player listener, int8_t net_mode,
        diplomac::s_conversation* conversation = nullptr);
    void Diplomacy_Display_Response(game::s_game& owner);

    void Draw_Diplomacy_Synch_Mode(game::s_game& owner);

    void Diplomacy_Set_Main_Options(const game::s_game_state& world, game::id_player player, game::id_player target, uint8_t* options);

    void Diplomacy_Propose_Treaty(game::s_game& owner, game::id_player player, game::id_player target, diplomac::s_conversation* conversation = nullptr);

    int16_t Diplomacy_Determine_Treaty_Proposal(game::s_game& owner, game::id_player proposer, game::id_player target, int16_t treaty_type,
        diplomac::s_conversation* conversation);

    void Diplomacy_Break_Treaty(game::s_game& owner, game::id_player player, game::id_player target);

    void Diplomacy_Break_Treaty_Resolution(game::s_game& owner, game::id_player sender, game::id_player target, int16_t treaty_type);

    void Diplomacy_Demand(game::s_game& owner, game::id_player player, game::id_player ambassador);

    extern int16_t demand_help_entry[11];

    void Get_Human_Demand_Response(game::s_game& owner, game::id_player player, game::id_player target, int16_t demand_type, int16_t demand_arg, int16_t* out_choice, game::id_star selected_system);

    void Diplomacy_Give_In_To_Demand(game::s_game& owner, game::id_player asker, game::id_player giver, int16_t demand_type, int16_t demand_data, game::id_star selected_system);

    void Diplomacy_Offer_Gift(game::s_game& owner, game::id_player player, game::id_player target, diplomac::s_conversation* conversation = nullptr);

    void Diplomacy_Exchange_Technology(game::s_game& owner, game::id_player first, game::id_player second);

    int16_t Diplomacy_Declare_War_Resolution(game::s_game& owner, game::id_player sender, game::id_player target);

    int16_t Diplomacy_Surrender(game::s_game& owner, game::id_player sender, game::id_player target);

    void Get_Human_Surrender_Message(game::s_game& owner, game::id_player player);


    void Diplomacy_Mouse_Init(game::s_game& owner, game::id_player ambassador);

    void Get_Diplomacy_Statement(game::s_game& owner, int16_t statement_id, game::id_player speaker, game::id_player listener, char* out_text, size_t out_text_size);

    void Setup_Back_Page(const game::s_game_state& world);

    void __cdecl Draw_Diplomacy_Fade_In_Screen();

    void Setup_Ambassador_Pic(const game::s_game_state& world, int16_t is_animated);

    void Npc_Diplomacy_Screen(game::s_game& owner, game::id_player player, int8_t is_sneak_attack);

    int16_t Diplomacy_Generic_Exchange_Tech_List(game::s_game& owner, game::id_player player, char* list_title, uint8_t* tech_ids, int16_t num_techs, int8_t mode);

    int16_t Get_Non_Player_Proposals(game::s_game& owner);

    void Accepted_Npc_Demand_Resolution(game::s_game_state& world, game::id_player player, game::id_player ambassador);
    void Npc_Give_Gift(game::s_game& owner, game::id_player player, game::id_player target);

    void Show_Sneak_Attack_Message(game::s_game& owner, game::id_player attacker, game::id_player defender);
    bool Npc_Proposal_Was_Accepted(int16_t proposal_message, int16_t selection);

    void Setup_Diplomacy_Help(const game::s_game_state& world, int16_t count, int16_t* help_ids);

    void Send_Diplomacy_Handshake(game::s_game& owner, game::id_player peer, game::id_player other);
    void Send_Repulsive_Diplomacy_Goodbye(game::s_game& owner, game::id_player speaker, game::id_player listener);
    void Handle_Net_Diplomacy_Surrender(game::s_game& owner, game::id_player speaker, game::id_player listener);

    void Diplomacy_Synch_Mode(game::s_game& owner);

    void Diplomacy_Net_Switcheroo(game::s_game& owner);

    void Get_Human_Demand_Message(game::s_game& owner, game::id_player player, int16_t demand_type, int16_t item_idx);

    int16_t Get_Human_Demand_Choice(game::s_game& owner, game::id_player player, game::id_player other, int16_t demand_type, game::id_star selected_system, bool local_demand = false);

    void Setup_Full_Screen_Diplomacy_Help(const game::s_game_state& world, int16_t help_id);

    extern int16_t main_repulsive_diplomacy_help_entry[7];
    extern int16_t main_net_repulsive_diplomacy_help_entry[7];
    extern char* main_repulsive_diplomacy_list[7];
    extern char* main_net_repulsive_diplomacy_list[6];
    extern s_dipscrn_net_message net_diplomacy_message;

    void __cdecl Diplomacy_Receive_Message(uint32_t sender_net_id, uint16_t msg_code, uint32_t payload_len_or_unused, s_dipscrn_net_message* message);

    void Diplomacy_Main_Net_Chat(game::s_game& owner, game::id_player peer);


    void Draw_Diplomacy_Listen_Mode(game::s_game& owner);

    void Diplomacy_Chat(game::s_game& owner, game::id_player peer);

    int16_t Check_Human_Treaty_Proposal(game::s_game& owner, game::id_player player, game::id_player target, int16_t treaty_type);

    int16_t Get_Human_Treaty_Choice(game::s_game& owner, game::id_player player_a, game::id_player player_b, int16_t treaty_type);

    void Get_Listen_Mode_Message(game::s_game& owner, game::id_player peer);

    void Diplomacy_Listen_Mode(game::s_game& owner, game::id_player peer, game::id_player other);

    int16_t Diplomacy_Need_Better_Offer(game::s_game& owner, int16_t type, int16_t tech_app, int16_t bc, int16_t star_idx, int16_t tribute);

    int16_t Diplomacy_Human_Need_Better_Offer(game::s_game& owner, game::id_player player, game::id_player target);

    void Get_Human_Form_Treaty_Message(game::s_game& owner, int16_t treaty_type, int16_t msg_type);

    void Get_Human_Declare_War_Message(game::s_game& owner, game::id_player player);

    void Get_Diplomacy_Demand_Treaty_List(const game::s_game_state& world, game::id_player first, game::id_player second, int16_t treaty_type, int16_t* out_count, game::id_player* out_list);

    void Get_Diplomacy_Tech_List(const game::s_game_state& world, game::id_player player_a, game::id_player player_b, int16_t* tech_count_ptr, uint8_t* tech_list_buffer);

    int16_t Diplomacy_Generic_List(game::s_game& owner, int16_t item_count, char* list_strings, int8_t add_cancel, char* title);

    int16_t Diplomacy_Generic_System_List(game::s_game& owner, int16_t star_idx, game::id_player giver, game::id_player receiver, int16_t mode_flag);

    extern int16_t offer_help_entry[7];
    extern char* offer_diplomacy_list[7];
    extern char* offer_title;

    extern game::id_planet diplomacy_system_planet_list[5];
    extern int16_t diplomacy_system_population;
    extern game::id_player diplomacy_system_receiver;
    extern int16_t diplomacy_system_planet_count;
    extern int16_t diplomacy_scan_input_flag;
    extern game::id_player diplomacy_system_giver;

    extern char* demand_diplomacy_list[11];
    extern char* net_listen_mode_option_buffer;
    extern char* system_unsurrenderable_buffer;
    extern char* main_net_diplomacy_list[11];
    extern char* demand_title;
    extern char* agree_diplomacy_list[4];
    extern char* system_cancel_buffer;
    extern game::id_planet diplomacy_system_capitol;
    extern s_animation_header* diplomacy_system_star_background_seg;
    extern int16_t diplomacy_system_fields[MAX_STARS];
    extern uint8_t* diplomacy_mouse_bitmap;
    extern char* system_homeworld_buffer;
    extern int16_t diplomacy_good_music;
    extern char* statement_research_treaty_buffer;
    extern int16_t diplomacy_bad_music;
    extern char* choose_a_system_buffer;
    extern char* enter_your_message_buffer;
    extern char* statement_trade_treaty_buffer;
    extern char* system_million_colonists_buffer;
    extern char* net_listen_mode_good_bye_buffer;
    extern char* system_x_star_system_buffer;
    extern char* percent_tribute_treaty_buffer;
    extern char* you_were_framed_buffer;

    void Load_Diplomacy_Text_Messages(game::s_game& owner);

    bool Check_Surrender_System(const game::s_game_state& world, game::id_player player_a, game::id_player player_b);

    void Get_Human_Offer_Gift_Message(game::s_game& owner, game::id_player player, int16_t offer_type, int16_t value);

    void Diplomacy_Load_New_Ambassador(game::s_game& owner, game::id_player player);

    void Get_Human_Tech_Exchange_First_Message(game::s_game& owner, game::id_player first, game::id_player second, int16_t tech_id);

    void Get_Human_Tech_Exchange_Message(game::s_game& owner, game::id_player second, game::id_player first, int16_t tech_1, int16_t tech_2);

    void Get_Human_Tech_Exchange_Accept_Message(game::s_game& owner);

    void Get_Human_Tech_Exchange_Decline_Message(game::s_game& owner);

    void Get_Human_Break_Treaty_Message(game::s_game& owner, game::id_player player, int16_t treaty_type);

    void Get_Human_Gift_Response(game::s_game& owner, game::id_player sender, game::id_player target, int16_t gift_type, int16_t gift_arg);

    int16_t Diplomacy_System_Display(game::s_game& owner, game::id_player giver, game::id_player receiver, int16_t display_mode);

    void Draw_Diplomacy_System_Display(game::s_game& owner);

    void Draw_Diplomacy_System(const game::s_game_state& world);

    void Draw_Diplomacy_System_Text(const game::s_game_state& world, int16_t star_idx, game::id_planet selected_planet);

    int16_t Diplomacy_Offer_Money(game::s_game& owner, game::id_player player, game::id_player target, int8_t do_transaction,
        diplomac::s_conversation* conversation = nullptr);

    void __cdecl Start_Diplomacy_Music(int16_t music_type);

    game::owner_slot Diplomacy_System_Scan(const game::s_game_state& state, game::id_star star, game::id_player player,
        game::id_planet* capitol, int16_t* owned_count, game::id_planet* planet_ids);

    void Diplomacy_Generic_System_List_Draw(game::s_game& owner);
} // namespace DIP_SCRN
