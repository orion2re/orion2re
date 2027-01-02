#pragma once
#include <cstdint>

struct s_fleet_box;

namespace FLEETPOP {
    void __cdecl Fleet_Movement_Scroll_Callback();

    bool Set_Attack_Antares_Button_Flag(const game::s_game_state& world);

    int8_t Set_Transport_Troops_Flag(const game::s_game_state& world, int16_t ship_count);

    int8_t Set_Colonize_Button_Flag(const game::s_game_state& world, int16_t ship_count);

    uint8_t Set_Build_Outpost_Button_Flag(const game::s_game_state& world, int16_t ship_count);

    uint8_t Can_Build_Outpost(const game::s_game_state& world, game::id_planet planet_idx);

    int8_t Set_Engage_Enemy_Forces_Flag(const game::s_game_state& world, int16_t ship_count);

    int8_t Planet_Is_Colonizable(const game::s_game_state& world, game::id_planet planet_idx);

    void Reload_Fleet_Box_Data(const game::s_game_state& world);

    bool Ship_Should_Be_Auto_Selected(const game::s_game_state& world, const s_ship_data& ship);

    int16_t N_Fleet_Icons(const game::s_game_state& world, int16_t node_idx);

    void __cdecl Initialize_Scroll_Bar(s_scroll_bar* scroll_bar, int16_t total_rows);

    void __cdecl Buffer_Reload_Fleetpop_Frame();

    void __cdecl Draw_Large_Fleet_Box_Frame(
        int16_t x,
        int16_t y,
        int16_t x_offset,
        int16_t y_offset,
        uint32_t unused_fleet_count,
        int16_t* current_y);

    void __cdecl Draw_Small_Fleet_Box_Frame(
        int16_t x,
        int16_t y,
        int16_t x_offset,
        int16_t y_offset,
        int16_t fleet_count,
        int16_t* current_y);

    void __cdecl Draw_Fleet_Pop_Added_Buttons(int16_t x, int16_t y);

    void __cdecl Get_Fleet_Icon_Button_XY(int16_t fleet_icon_index, int16_t* out_x, int16_t* out_y);

    void Print_Fleet_Box_Info(const game::s_game_state& world);

    void Get_Absolute_Location_Scan_Info(
        const game::s_game_state& world,
        const s_ship_data& ship,
        int16_t* value,
        int16_t* star_idx,
        int16_t* info_type);

    /** Formats the currently scanned fleet-ship name into the caller-provided buffer. */
    void Get_Fleetpop_Scanned_Ship_Info(const game::s_game_state& world, char* out_text, uint32_t out_text_size);

    extern uint8_t n_added_buttons;

    bool Check_For_Colonization_Button(const game::s_game_state& world);

    bool Check_For_Transport_Troops_Button(const game::s_game_state& world);

    bool Check_For_Build_Outpost_Button(const game::s_game_state& world);

    bool Check_For_Engage_Enemy_Forces_Button(const game::s_game_state& world);

    bool Check_For_Attack_Antares_Button(const game::s_game_state& world);

    void __cdecl Set_Fleet_Box_Data_Dimensions(void);

    void Set_Added_Button_Stuff(const game::s_game_state& world);

    void Fleet_Box_Data(const game::s_game_state& world, int16_t icon_count);

    int16_t Fleet_Buttons_Chosen(const game::s_game_state& world);
    bool At_Least_One_Ship_Of_Type_Selected(const game::s_game_state& world, int16_t ship_type);

    /** Marks all selectable fleet icons as selected or unselected, with optional auto-select filtering. */
    void Set_Fleet_Movement_Icon_Selections(const game::s_game_state& world, int16_t state, uint8_t auto_select_flag);

    /** Returns true when at least one fleet icon is currently selected. */
    bool Some_Icon_Selected(const game::s_game_state& world);

    /** Restores ship-node selection flags from the saved fleet-icon bitfield. */
    void Reload_Ship_Selection_Status(const game::s_game_state& world);

    int16_t First_Unselected_Icon(const game::s_game_state& world);

    /** Saves ship-node selection flags into the fleet-icon selection bitfield. */
    void Save_Ship_Selection_Status(const game::s_game_state& world);

    int16_t __cdecl Fleet_Box_Grid_Height(int16_t grid_type);
    int16_t __cdecl Fleet_Box_Width(int16_t unused_ship_count);
    int16_t __cdecl Fleet_Box_Height(int16_t fleet_count);

    void __cdecl Set_Fleet_Movement_Box_Dimensions(int16_t count);

    bool Can_Select_Fleet_Box_Ship(const game::s_game_state& world, int16_t icon_index);

    int16_t Icon_Selection_Status(const game::s_game_state& world, int16_t icon_field_id);

    void Clear_Ship_Node_Selection_Flags(const game::s_game_state& world);

    void Reload_Fleet_Box_Palette(const game::s_game_state& world, game::owner_slot owner);

    void Draw_Damage_Bars(const game::s_game_state& world, int16_t x, int16_t y, int16_t width, int16_t y_offset, int16_t x_offset, game::id_ship ship);

    void __cdecl Add_Added_Buttons(int16_t x_offset, int16_t y_offset);

    /** Adds fleet-box input fields for the current stack when the stack head has not changed. */
    void Add_Fleet_Movement_Box_Fields(const game::s_game_state& world, int16_t node_ptr, int16_t allow_input_fields);

    void Draw_Fleet_Movement_Box(game::s_game& owner);
} // namespace FLEETPOP
