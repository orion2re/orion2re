#pragma once

namespace CMBTDRW1 {
    extern const char s_combat_lbx[11];
    extern uint8_t green[16];
    extern MOX2::action_func_t k_save;

    extern int16_t g_max;
    extern int16_t g_min;
    extern char* g_msg;
    extern int16_t g_var;

    extern s_animation_header* board_capture_button_seg;
    extern s_animation_header* board_raid_button_seg;
    extern s_animation_header* board_left_button_seg;
    extern s_animation_header* board_right_button_seg;

    void Detailed_View_Ship(game::s_game& owner, game::id_ship ship_id);

    void __cdecl Draw_Board_Popup();

    void Draw_Internals_Display(game::s_game& owner, int16_t x_off, int16_t y_off);
    void Full_Draw_Combat_Screen(game::s_game& owner);
    /** Highlights reachable combat-grid cells for the currently selected ship. */
    void __cdecl Draw_Legal_Boxes(game::s_combat_context& combat_state);
    /** Draws the compact status panel for the given ship or planet at the requested panel position. */
    void Draw_Ship_Status(game::s_game& owner, int16_t x, int16_t y, int16_t ship_idx);
    void Draw_Grey_Damage_Bars(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t x, int16_t y, int16_t ship_idx);
    void Draw_Crew_Level_Stars(game::s_game& owner, int16_t ship_idx, int16_t x, int16_t y);
    void Draw_Reduced_Combat_Map(game::s_combat_context& combat_state, const game::s_game_state& world);
    void Draw_Current_Ship_Blip(game::s_combat_context& combat_state, const game::s_game_state& world);

    void __cdecl Draw_Reduced_Map_Box(game::s_combat_context& combat_state);

    void __cdecl Draw_Fake_Combat_Buttons();

    void __cdecl Draw_Option_Panel_Lights();

    void __cdecl Draw_Blip2(int16_t x, int16_t y, int16_t intensity_a, int16_t intensity_b);

    void __cdecl Draw_Blip3(int16_t x, int16_t y, int16_t base_color, int16_t color_offset);

    void __cdecl Draw_Blip4(int16_t x, int16_t y, int16_t base_color, int16_t color_offset);

    void __cdecl Draw_Blip5(int16_t x, int16_t y, int16_t color_base_a, int16_t color_base_b);

    /** Draws directional shield-arc labels for the currently selected ship. */
    void Draw_Shield_Arcs(game::s_combat_context& combat_state, const game::s_game_state& world);

    /** Draws the current weapon list, highlighting legality against the hovered ship or missile target. */
    void Draw_Weapon_Status_Display(game::s_game& owner, int16_t target_ship_idx, int16_t target_missile_idx);

    void Draw_Special_Status_Display(game::s_game& owner);

    void Draw_Main_Combat_Screen(game::s_game& owner);

    void Refresh_Combat_Screen_Full(game::s_game& owner);

    void Draw_Super_Fast_Screen(game::s_game& owner);

    void Move_Options_Background(game::s_game& owner);

    void Display_Combat_View_Ship(game::s_game& owner, int16_t ship_idx);

    void Scroll_Draw_Combat_Screen(game::s_game& owner);

    void __cdecl Create_Ship_Darken_Map();

    int16_t Ship_Completely_On_Screen(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    int16_t Relative_Bearing_XY(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t target_x, int16_t target_y);
    int16_t Relative_Bearing_From_Center(const s_combat_data& ship, int16_t offset_x, int16_t offset_y,
        int16_t target_x, int16_t target_y);

    int16_t Relative_Bearing(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t ship_a_idx, int16_t ship_b_idx);

    int16_t Ship_On_Screen(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    /** Draws a combat ship or planet sprite at the supplied screen position. */
    void Draw_Ship(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t draw_x, int16_t draw_y);

    void Get_Draw_Ship_Offsets(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t* out_x, int16_t* out_y);

    void Draw_Ship_To_Bitmap(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t layer, int16_t plasma_mode, int16_t plasma_progress);

    void Draw_Retreating_Ship(game::s_game& owner, int16_t ship_idx);

    void Get_Ship_Center_Draw_XY(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t combat_idx, int16_t* x_out, int16_t* y_out);

    void Get_Ship_Actual_Size(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_id, int16_t* width, int16_t* height);

    uint8_t __cdecl Get_Weapon_Arc(int16_t bearing);

    int16_t Board_Popup(game::s_game& owner, int16_t min_val, int16_t max_val, char* msg, int16_t* out_val);

    /** Applies the animated plasma darkening mask to a ship bitmap for the requested effect mode. */
    void __cdecl Plasma_Darken(s_animation_header* bitmap, int16_t progress, int16_t mode);

    void Draw_Bombs(game::s_game& owner, int16_t attacker_idx, int16_t target_idx, int16_t weapon_id, int16_t damage);

    int32_t Ship_View_FTL_Speed(const game::s_game_state& world, s_combat_data& ship);
    void __cdecl Combat_Draw_View_Ship(game::s_game& owner);

    void Remap_Draw_Ship_Status(const game::s_game_state& world, int16_t x, int16_t y);

    char* Crew_Quality_String(game::s_game& owner, int16_t crew_quality);
} // namespace CMBTDRW1