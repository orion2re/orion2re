#pragma once

namespace HAROLD {
    uint32_t Is_Colony_Star(const game::s_game_state& state, int16_t star_idx);

    int16_t __cdecl Get_Scaled_Value(int16_t value);

    int32_t __cdecl Get_Up_Scaled_Value(int16_t value);

    bool __cdecl Empty_System(int16_t star_idx);

    bool __cdecl Is_Home_Star(int16_t star_idx);

    uint8_t __cdecl N_Planets_In_System(int16_t star_idx);
    uint8_t N_Planets_In_System(const game::s_game_state& state, int16_t star_idx);

    int16_t N_Colony_Owners(const game::s_game_state& world, int16_t star_idx);

    uint8_t __cdecl N_Satellites(int16_t star_index);
    uint8_t N_Satellites(const game::s_game_state& state, int16_t star_index);

    void __cdecl Set_Wormhole_Id(int16_t star_idx, uint8_t* star_bitmap);
    void Set_Wormhole_Id(game::s_game_state& state, int16_t star_idx, const uint8_t* star_bitmap);

    int16_t N_Food_Planets_In_System(const game::s_game_state& state, int16_t system_index);

    bool __cdecl Star_Is_Orion(int16_t star_idx);

    bool Star_Is_Outpost_Star(const game::s_game_state& world, int16_t star_idx);

    bool __cdecl Habitable_Spectral_Class(int16_t star_idx);

    /** Writes the localized font LBX filename into buffer. */
    void __cdecl Get_Font_File(char* buffer);
    /** Writes the localized officer-data LBX filename into out_name. */
    void __cdecl Get_Officer_Data_LBX_Name(char* out_name);

    void __cdecl Set_Sound_Volume_To_Settings();

    /** Verifies that planet/star orbit links are internally consistent. */
    void Confirm_Planet_And_Star_Index_Link(const game::s_game_state& world, const char* unused_context);

    int8_t Planet_Number(const game::s_game_state& state, game::id_planet id);

    void Set_All_Visited_Flags(game::s_game_state& world);

    void __cdecl Init_Moving_Boxes();

    /** Returns the localized H-string for the supplied message id. */
    const char* __cdecl H_Message(int16_t id, int unused_save_slot = 0, const struct s_save_game_description* unused_save_description = nullptr);

    int16_t __cdecl N_Player_Ships(game::owner_slot owner);

    /** Writes the localized monetary unit abbreviation into buffer. */
    void __cdecl Get_Monetary_Unit_String(char* buffer);

    void __cdecl Randomize_List(int16_t* list, int16_t size, uint8_t use_clock);
    void Randomize_List(game::s_game_state& state, int16_t* list, int16_t size, uint8_t use_clock);

    void __cdecl Save_Mouse_List();

    extern s_mouse_list saved_mouse_list[10];

    extern uint16_t saved_mouse_list_count;

    void __cdecl Init_Fleet_Movement_Box();

    void __cdecl Init_System_Display_Box();

    void __cdecl Planet_Data_Screen();

    void __cdecl Load_Language_Fonts();

    void Set_Language_Race_Names(game::s_game_state& world);

    uint8_t* __cdecl Harold_Init();

    void Harold_Defaults(game::s_game_state& world);

    /** Applies the player's palette-derived colors to the active font style. */
    void __cdecl Set_Player_Font_Style(game::owner_slot owner, bool apply_selected_color_offset);

    /** Returns the classic artwork level, including the farthest artwork for extended zoom-out. */
    int16_t __cdecl Map_Scale_To_Zoom_Level();

    /** Returns the navigation slot for the current map scale. */
    int16_t __cdecl Map_Scale_To_Zoom_Count();

    /** Returns whether the current galaxy exceeds the original 72-star capacity. */
    bool __cdecl Has_Massive_Star_Count();

    void __cdecl Decrement_Zoom_Count();

    int16_t __cdecl Increment_Zoom_Count_With_Limit();

    void __cdecl Increment_Zoom_Count();

    int16_t __cdecl Get_Map_Scale(int16_t layer_type);

    void __cdecl Draw_Multi_Colored_Box(int16_t x1, int16_t y1, int16_t x2, int16_t y2, s_colors* colors, int16_t color_offset);

    /** Returns the native star field dimension for the selected artwork level. */
    int16_t __cdecl Map_Scale_Star_Size_To_Zoom_Level(int16_t star_idx);
    int16_t Map_Scale_Star_Size_To_Zoom_Level(const game::s_game_state& world, int16_t star_idx);

    int16_t Galaxy_Size_From_N_Stars(const game::s_game_state& world);

    void __cdecl Restore_Mouse_List();

    int8_t __cdecl Was_Mouse_List_Saved();

    bool Player_Sighted_Monster(const game::s_game_state& world, game::id_player player, int16_t star_id);

    void __cdecl Load_Leader_Titles();

    void __cdecl Load_H_Strings();

    int16_t User_Box(game::s_game& owner, uint8_t* refresh_flag, const char* message, int16_t type);

    int16_t Get_N_Remaining_Humans(const game::s_game_state& world);

    /** Returns the visible owner with the most colonies in the system for the viewing player. */
    game::id_player __cdecl Star_Owner(int16_t star_idx, game::id_player viewer);
    game::id_player Star_Owner(const game::s_game_state& world, int16_t star_idx, game::id_player viewer);
    game::id_player Star_Owner(const game::s_game_state& state, game::id_star star, game::id_player preferred);



    int16_t __cdecl XY_To_Star_Id(int16_t x, int16_t y);
    int16_t XY_To_Star_Id(const game::s_game_state& state, int16_t x, int16_t y);

    int16_t N_Turns_To_Star(game::s_game_state& world, game::id_ship ship, game::s_star_destination destination);

    bool __cdecl Player_Is_Omniscient(game::id_player player);
    bool Player_Is_Omniscient(const game::s_game_state& world, game::id_player player);

    extern uint8_t set_fade_for_first_fltpop;

    int16_t __cdecl Zoom_Level_Font_Style();

    /** Builds a font color ramp for the specified player and style. */
    void __cdecl Get_Player_Font_Colors(game::owner_slot owner, int16_t style_idx, s_colors* style_buf, bool apply_selected_color_offset);

    bool __cdecl Contact_With_Player(game::id_player player, game::id_player target);
    bool Contact_With_Player(const game::s_game_state& world, game::id_player player, game::id_player target);

    char __cdecl Contact_With_One_Colony(int16_t star_idx);
    char Contact_With_One_Colony(const game::s_game_state& world, int16_t star_idx);

    bool __cdecl Player_Has_Stargate(game::id_player player, int16_t star_idx);

    bool __cdecl Player_Has_Jumpgate(game::id_player player, int16_t star_idx);

    bool Player_Has_Colony(const game::s_game_state& world, game::id_player player, int16_t star_idx);

    /** Returns whether any planet in the system currently hosts an outpost. */
    bool Star_Has_Outpost(const game::s_game_state& world, int16_t star_idx);

    int8_t Planet_Has_Outpost(const game::s_game_state& world, game::id_planet planet_idx);

    bool __cdecl Player_Has_Visited(game::id_player player, int16_t star_idx);
    bool Player_Has_Visited(const game::s_game_state& state, game::id_player player, int16_t star_idx);

    bool __cdecl Star_Has_Artemis_Net(const s_star_data* star);

    bool __cdecl Player_Has_Artemis_Net(const s_player* player, const s_star_data* star);

    bool __cdecl Player_Has_Dimensional_Portal(const s_player* player, const s_star_data* star);

    bool __cdecl Star_Has_Dimensional_Portal(const s_star_data* star);

    int16_t __cdecl Planet_Type(int16_t star_idx, int16_t star_planet);

    void __cdecl Colony_Owners(int16_t star_idx, int16_t* player_counts, int16_t* total_count, bool have_contact);
    void Colony_Owners(const game::s_game_state& world, int16_t star_idx, int16_t* player_counts, int16_t* total_count, bool have_contact);

    game::id_player __cdecl Home_Player_At_Star(int16_t star_idx);
    game::id_player Home_Player_At_Star(const game::s_game_state& state, int16_t star_idx);


    extern const char s_after_home_world_gen[];

    extern const char s___s__00556ae4[];
    extern const char s_in_next_turn[];

    bool Star_Guarded_By_Monster(const game::s_game_state& world, int16_t location_idx, int16_t* monster_owner);

    int16_t First_Monster_Orbiting_Star(const game::s_game_state& world, game::id_star star_id);

    void __cdecl Write_Language_Setting_File();
} // namespace HAROLD
