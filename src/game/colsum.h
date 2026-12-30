#pragma once

#include "colony_product.h"
#include <cstdint>
#include <span>

struct s_animation_header;
struct s_colsum_col_pop_ref;

namespace COLSUM {
    enum e_research_value_display : uint8_t {
        RESEARCH_VALUE_CLASSIC,
        RESEARCH_VALUE_ACCUMULATED,
        RESEARCH_VALUE_REMAINING,
        RESEARCH_VALUE_PERCENTAGE_1,
        RESEARCH_VALUE_PERCENTAGE_2,
    };

    extern uint8_t print_research_value;

    extern int16_t x_fields[14];
    extern int16_t g_sort_index;
    extern s_animation_header* anims[21];
    extern uint8_t draw_planet_sum;

    extern int16_t first;

    extern int16_t slider_bar_position;

    extern int16_t list_col_prod_fields[10];
    extern game::id_colony list_col[10];

    extern s_colsum_col_pop_ref list_col_pop_ref[30];

    extern int16_t list_col_coord_vars[32];

    extern int16_t list_col_pop_count[32];

    extern int16_t list_buy_fields[10];
    extern int16_t list_fields[10];
    extern int16_t list_buy_data[10];

    extern int16_t list_col_job_fields[30];
    extern int16_t colony_summary_saved_screen;

    void __cdecl Clear_List_Col_Array();

    void Init_Fields(const game::s_game_state& world);

    void Add_Fields(const game::s_game_state& world);

    void Add_Fields_Pop_For(const game::s_game_state& world, int16_t row_idx);

    void Update_Col_List(const game::s_game_state& world);

    void Reset_List_Col_Array(const game::s_game_state& world);

    void __cdecl Load_Col_Sum_Anims();

    extern uint8_t colsum_strings_been_loaded;

    extern int8_t event_good_lookup[36];

    extern char* wee_event_strings[36];

    void __cdecl Load_Colsum_Strings();

    bool __cdecl Event_Good(int16_t event_id);

    void Sort_Col_List(game::s_game_state& world, std::span<game::id_colony> list, int16_t mode,
        game::id_colony design_colony);

    int16_t Switched_cmp(game::s_game_state& world, int16_t mode, game::id_colony design_colony,
        game::id_colony a1, game::id_colony a2);

    void __cdecl Draw_Colony_Summary_Screen(game::s_game& owner);

    void Draw_Colony_Summary(game::s_game_state& world);

    void Update_First(const game::s_game_state& world, int16_t visible_rows, int16_t* first_visible_index, int16_t* slider_position);

    void Restore_List_Scroll(const game::s_game_state& world);

    void Decrement_First(const game::s_game_state& world, int16_t num_items);

    void Increment_First(const game::s_game_state& world, int16_t count);

    extern const char s_0_0055110c[3];
    extern const char s_1_00551110[3];

    extern const char s__005510f0[2];
    extern const char s_s_005510f4[2];
    extern const char s_f_005510f8[2];
    extern const char s_p_005510fc[2];

    void Draw_Empire_Info(const game::s_game_state& world);

    void Draw_Galaxy_Map(const game::s_game_state& world);

    void Draw_Colony_Summary_For_Colony(game::s_game_state& world, int16_t index);

    void Draw_Info_Pop_For(const game::s_game_state& world, int16_t row_idx);

    void Colsum_Connect_Galaxy_Map_Stars(const game::s_game_state& world, int16_t star_idx1, int16_t star_idx2, s_colors* pattern);

    void Draw_Bar_Indicator(const game::s_game_state& world);

    bool Evaluate_Input(game::s_game& owner, int16_t* input_val, int16_t* scan_val);

    bool Evaluate_Col_List_Input(game::s_game& owner, int16_t* field_ptr, int16_t* scan_val);

    void Evaluate_Colony_Pop_Input(game::s_game& owner, int16_t* input_field_1, int16_t* input_field_2, int16_t colony_idx_in_list);

    int16_t Get_Selected_Pop(const game::s_game_state& world, int16_t row_idx, int16_t job_idx);

    int16_t Get_Scanned_Pop(const game::s_game_state& world, int16_t colony_list_row, int16_t job_type);

    void Check_Galaxy_Map_Fields(const game::s_game_state& world, int16_t* clicked_field, int16_t* hovered_field);

    void Draw_Scan_Info(game::s_game_state& world);

    void Colony_Summary_Screen(game::s_game& owner);

    game::id_planet Pick_Best_Planet_To_Goto_At_Star(const game::s_game_state& world, int16_t star_idx);

    void Draw_Colony_Scan_Info(game::s_game_state& world);
} // namespace COLSUM
