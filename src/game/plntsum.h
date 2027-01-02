#pragma once

#include <unordered_set>

#include "object_ids.h"

struct s_animation_header;

typedef struct s_plntsum_screen s_plntsum_screen, *Ps_plntsum_screen;

struct s_plntsum_screen {
    struct s_animation_header* pics[14];
    int16_t buttons[10];
    int16_t fields[8];
    int16_t colony_icons[8];
    int16_t output_icons[8];
    int16_t up_button;
    int16_t dn_button;
    int16_t esc_button;
    int16_t planet_icons[MAX_STARS];
    bool refresh_fields;
    int16_t scanned_input;
    int16_t fields_first_row;
    int16_t fields_total_rows;
    int16_t fields_sort_choice;
};

namespace PLNTSUM {
    extern int16_t plntscrn_delta_y[9];
    extern int16_t sort_choice;
    extern int16_t filter_out_adverse_gravity_planets;
    extern int16_t filter_out_hostile_environment_planets;
    extern int16_t filter_out_mineral_scarcity_planets;
    extern int16_t filter_out_enemy_controlled_planets;
    extern int16_t filter_out_planets_out_of_range;

    extern s_plntsum_screen* screen;

    extern s_colors hi_neutral_colors;
    extern s_colors red_colors;
    extern s_colors green_colors;

    extern s_plntsum_planet* planet_summary;

    extern s_plntsum_ship* ship_summary;

    extern int16_t n_ships_in_summary;
    extern int8_t can_reach_star[MAX_STARS];

    extern std::unordered_set<game::id_planet> explored_planets;

    void __cdecl Reset_Explored_Planets();

    extern uint8_t found_outpost_ship;

    extern uint8_t draw_colony_button_status;

    extern int16_t send_choice;

    extern uint8_t found_colony_ship;

    extern uint8_t draw_outpost_button_status;

    extern int16_t plntsum_scroll_bar;

    extern uint32_t planet_summary_reserved_counter;

    extern uint8_t planet_summary_refresh_marker;

    void __cdecl Add_Planet_Summary_Bar_Field();

    void __cdecl Add_Colony_Ship_Icon_Field(int16_t* field_id, int16_t row_index);

    void __cdecl Add_Outpost_Ship_Icon_Field(int16_t* field_id, int16_t row_index);

    void Add_PlntSum_Galaxy_Map_Fields(const game::s_game_state& world, int16_t* fields_array);

    void Add_Plntsum_Fields(const game::s_game_state& world);

    void Refresh_Plntsum_Fields(const game::s_game_state& world);

    void Handle_Send_Button(game::s_game& owner, int16_t input_id);

    void Planet_Summary_Screen(game::s_game& owner);

    bool __cdecl Send_Colony_Button_Selectable();
    bool __cdecl Send_Outpost_Button_Selectable();
    bool Summary_Found_Colony_Ship(const game::s_game_state& world, int16_t ship_summary_idx);
    bool Summary_Found_Outpost_Ship(const game::s_game_state& world, int16_t ship_summary_idx);
    bool Planet_Is_Outpost_Planet(const game::s_game_state& state, game::id_planet planet_idx);
    bool Planet_Has_Players_Colony(const game::s_game_state& state, game::id_planet planet_idx);
    bool Planet_Has_Been_Visited(const game::s_game_state& state, game::id_planet planet_index);
    bool Planet_In_Range_Of_A_Colony(const game::s_game_state& state, game::id_planet planet_idx);

    int16_t Productivity_Penalty(const s_player& player, int16_t planet_gravity);

    int16_t First_Planet_In_Summary_List(const game::s_game_state& world, int16_t star_index);

    int16_t Summary_Planet_Index(const game::s_game_state& world, int16_t star_index);

    int16_t Get_ETA_To_Star(game::s_game_state& world, int16_t star_idx);

    void Set_Planet_Explored_Flags(const game::s_game_state& state);

    bool Planet_Is_Enemy_Controlled(const game::s_game_state& state, game::id_planet planet_idx, game::id_player player);

    game::id_planet Colony_Ship_Auto_Colonization(const s_ship_data* ship);
    bool Ship_Is_Not_Colonizing(const game::s_game_state& world, s_ship_data* ship);

    int16_t __cdecl Planet_Summary_List_Id(game::id_planet planet_idx);

    void Set_Colony_Ship_To_Star_Distances(game::s_game_state& world, int16_t summary_idx, game::id_ship key);

    void Set_Outpost_Ship_To_Star_Distances(game::s_game_state& world, int16_t summary_idx, game::id_ship key);

    void Update_Ship_Etas(game::s_game_state& world);

    extern game::id_ship last_ship_moved;

    extern const char* PTR_s_PLNTSUM_LBX_00556AC0;

    extern s_animation_header* send_colony_ship_button_seg;

    extern s_animation_header* send_outpost_ship_button_seg;

    void Load_Player_Icon(const game::s_game_state& world);

    void Load_Planet_Summary_Pictures(game::s_game& owner);

    void Load_Planet_Pictures(game::s_game& owner);

    void __cdecl Allocate_Space_For_Summary_Screen();

    void Check_For_Colony_And_Outpost_Ships(game::s_game_state& world);

    void Determine_Button_Status(game::s_game_state& world);

    void Build_Ship_Summary(game::s_game_state& world);

    int __cdecl qsort_by_climate(const void* a, const void* b);
    int __cdecl qsort_by_minerals(const void* a, const void* b);
    int __cdecl qsort_by_max_population(const void* a, const void* b);

    void __cdecl Sort_Planet_Summary();
    void Filter_Explored_Planets(game::s_game& owner, int16_t* summary_count);
    int16_t __cdecl Planet_Summary_Id(game::id_planet explored_id);

    game::id_ship Nearest_Ship_Id(const game::s_game_state& world, int16_t index);

    void Send_Nearest_Ship(game::s_game& owner, game::id_planet explored_idx);

    void Reset_Ship_To_Star_Distances(game::s_game_state& world);

    void Undo_Send_Order(game::s_game& owner, game::id_planet planet_idx, int16_t order_type);

    extern bool can_reach_scanned_planet;

    extern int8_t box_field_scanned;

    void Scan_Summary_Box_Fields(game::s_game& owner, int16_t input_field_id, int16_t clicked_field_id, int16_t* last_input_field_id_ptr);

    void Wrapper_For_Planet_Summary_Galaxy_Map(const game::s_game_state& world);

    void Draw_Nearest_Ship_Directional_Line(const game::s_game_state& world, int16_t star_idx);

    bool Get_Colony_Outpost_Marker_XY(const game::s_game_state& world, int16_t summary_idx, int16_t* out_x, int16_t* out_y);

    void __cdecl Print_Colony_Outpost_Marker(int16_t x, int16_t y, int16_t ship_summary_idx, int8_t colony, int8_t outpost);

    extern bool recalc_first_planet;

    extern uint8_t fade_flag;

    extern uint8_t planet_summary_state_marker;

    extern uint8_t skip_draw_planets;

    void __cdecl Fill_Summary_Screen_Scroll_Bar();

    extern s_animation_header** p_rotating_planet;

    void Draw_Rotating_Planets(const game::s_game_state& world);

    s_animation_header* __cdecl Load_Planet_Segment(int16_t planet_anim_idx);

    void Summary_Screen_Print_Data(const game::s_game_state& world);

    void __cdecl Draw_Colony_ETA(int16_t planet_sum_idx, int16_t scroll_idx);
    void __cdecl Draw_Outpost_ETA(int16_t planet_sum_idx, int16_t scroll_idx);

    void Player_Colors(const game::s_game_state& world, game::id_player player, s_colors* colors_out, int8_t type, uint8_t* base_color_out);

    void Colony_Owner_Colors(const game::s_game_state& world, game::id_colony colony_idx, s_colors* colors, int8_t highlight_type);

    void Summary_Screen_Print_Scanned(game::s_game_state& world);

    void __cdecl Draw_Mini_Planet_Summary_Screen(game::s_game& owner);
} // namespace PLNTSUM
