#pragma once

struct s_animation_header;

typedef struct s_ground_unit s_ground_unit, *Ps_ground_unit;

struct s_ground_unit {
    int16_t x;
    int16_t y;
    undefined1 field2_0x4;
    uint8_t state;
    int8_t type;
    int8_t side;
    int8_t anim_frame;
    int8_t action_timer;
    int16_t y_offset;
    int8_t is_hit;
    struct s_ground_unit* target;
    int32_t sound_id;
    int32_t sound_handle;
};

namespace COLGCBT {
    extern s_help_box colony_ground_combat_screen_help[3];
    extern s_mouse_list mouse_list_blank;
    extern uint8_t N_DEF_UNIT_ROWS;
    extern uint8_t N_ATK_UNIT_ROWS;
    extern uint8_t title_changed_flag;
    extern int16_t old_ctr;
    extern int16_t g_ctr;
    extern s_invasion_side_info* g_attack_ptr;
    extern s_animation_header* explosion_anim;
    extern uint16_t display_fast;
    extern s_animation_header* heart_anim;
    extern uint16_t start_combat;
    extern s_animation_header* frame_anim;
    extern s_invasion_side_info* g_defend_ptr;
    extern int16_t fields[2];

    extern int16_t top_line;

    extern s_animation_header* anims[40];

    extern uint8_t player_color_array[MAX_PLAYERS][8];
    extern uint8_t short_player_color_array[MAX_PLAYERS][4];

    /**
     * Recolors a ground-combat animation with the selected player's palette.
     * @param anim Animation to recolor.
     * @param player_idx Player whose color ramp should be applied.
     */
    void Replace_Colgcbt_Color_With_Player_Colors(const game::s_game_state& world, s_animation_header* anim, game::id_player player);

    /**
     * Loads the colony ground-combat animation set for both sides.
     */
    void Load_Combat_Anims(const game::s_game_state& world);

    extern s_ground_unit g_units[2][40];

    int16_t __cdecl N_Slots_Left(uint8_t side);

    s_ground_unit* __cdecl Get_First_Unit(uint8_t side);

    void Add_Unit(game::s_game_state& world, uint8_t side);

    void Add_Initial_Unit(game::s_game_state& world, uint8_t side);

    int16_t __cdecl Get_Next_Troop_Type(uint8_t side);

    int16_t __cdecl N_Troop_Type(int16_t unit_type, uint8_t side_idx);

    void __cdecl Resort_Units(uint8_t side_idx);

    s_animation_header* __cdecl Action_Anim(uint8_t side, uint8_t state, int8_t type);

    int16_t __cdecl Top_Line_Y();

    int16_t __cdecl Top_Line_X(uint8_t index);

    void __cdecl Calc_Top_Line();

    void Spatter_Down_Starting_Troops(game::s_game_state& world);

    void Set_Up_Troops(game::s_game_state& world);

    void __cdecl Add_Global_Fields();

    void Draw_Colony_Combat_Screen(game::s_game& owner);

    void Draw_Summary_Box_ATK(const game::s_game_state& world);

    void Draw_Summary_Box_DEF(const game::s_game_state& world);

    void Draw_Summary_Boxes(const game::s_game_state& world);

    void Draw_Summary(const game::s_game_state& world);

    void __cdecl Verify_Legal_Totals();

    void Do_Unit_Turn(game::s_game_state& world, s_ground_unit* unit);

    int16_t __cdecl N_Left_Active_To_Process(s_ground_unit* start_unit);

    /**
     * Counts matching units from the current unit through the end of its side's unit block.
     * @param unit Unit whose side, state, and troop type define the scan.
     */
    int16_t __cdecl N_Left_Of_Me_To_Process(s_ground_unit* unit);

    s_ground_unit* __cdecl Pick_Target(uint8_t side);

    s_ground_unit* __cdecl Find_Unshot_Target(uint8_t side);

    /**
     * Finds the lowest-animation-frame unit on one side that matches the requested state.
     * @param side_idx Side row in `g_units` to scan.
     * @param state Required unit state.
     * @param require_no_target Nonzero to skip units that already have a target.
     */
    s_ground_unit* __cdecl Find_Lowest_Framed_Unit(uint8_t side_idx, int16_t state, uint8_t require_no_target);

    void Draw_Unit_Beam(const game::s_game_state& world, s_ground_unit* unit);

    void Get_Firepoint_Offsets(const game::s_game_state& world, s_ground_unit* unit, int16_t* x_off, int16_t* y_off);

    void Get_Target_Offsets(const game::s_game_state& world, s_ground_unit* unit, int16_t* out_x, int16_t* out_y);

    int16_t __cdecl Get_CGCBT_Beam_Len(uint8_t side_idx);

    void __cdecl Draw_CGCBT_Beam(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t side);

    void __cdecl Play_Unit_Beam_Sound(s_ground_unit* unit);

    void Pick_Next_Action(game::s_game_state& world, s_ground_unit* unit);

    int8_t Move_Is_Legal(game::s_game_state& world, s_ground_unit* unit);

    void Do_Legal_Move_Check(game::s_game_state& world, s_ground_unit* unit);

    void Do_Delta_Y(const game::s_game_state& world, s_ground_unit* unit);

    void __cdecl Force_Firing_Pairs();

    void Reinforce_Units(game::s_game_state& world, uint8_t side);

    void Draw_Troops(game::s_game_state& world);

    /**
     * Prints one summary modifier line for a combat side.
     * @param label Text label to print.
     * @param value Modifier value shown beside the label.
     * @param row In/out summary row index.
     * @param side_info Side whose summary box receives the line.
     */
    void __cdecl Print_Data(char* label, int16_t value, int16_t* row, s_invasion_side_info* side_info);

    /**
     * Prints the best troop-equipment modifiers for one invasion side.
     * @param side_info Side whose best equipment modifiers should be listed.
     * @param row In/out summary row index.
     */
    void __cdecl Print_Best_Summary(s_invasion_side_info* side_info, int16_t* row);

    /**
     * Prints racial and officer ground-combat modifiers for one invasion side.
     * @param side_info Side whose racial modifiers should be listed.
     * @param y_pos In/out summary row index.
     */
    void Print_Race_Summary(const game::s_game_state& world, s_invasion_side_info* side_info, int16_t* y_pos);

    /**
     * Draws the troop counts, hit points, and strength values for one invasion side.
     * @param x Left edge of the summary block.
     * @param y Top edge of the troop-total row.
     * @param side_info Side whose troop totals should be drawn.
     */
    void Print_Troop_Totals(const game::s_game_state& world, int16_t x, int16_t y, s_invasion_side_info* side_info);

    void __cdecl Set_Help_List();

    /**
     * Runs the colony ground-combat presentation loop for one invasion result.
     * @param attacker Attacking side summary and troop data.
     * @param defender Defending side summary and troop data.
     * @param seed Random seed used to simulate the combat presentation.
     * @param colony_idx Colony index whose background and state should be displayed.
     */
    void Colony_Combat_Screen(game::s_game& owner, s_invasion_side_info* attacker, s_invasion_side_info* defender, uint32_t seed, game::id_colony colony_idx);
} // namespace COLGCBT
