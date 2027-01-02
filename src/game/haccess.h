#pragma once
#include "deps.h"
#include <vector>

namespace HACCESS {
    /** Copies the resolved race name into the caller-provided buffer.
     * @param race_id Player or race identifier to resolve.
     * @param race_name_out Destination buffer for the copied name.
     * @param race_name_out_size Size of the destination buffer in bytes.
     */
    void Race_Name(const game::s_game_state& world, game::owner_slot owner, char* race_name_out, uint32_t race_name_out_size);

    void Set_Colony_Auto_Select_For_Star(game::s_game_state& world, int16_t star_idx, game::id_player player, game::id_planet* out_planet_idx);

    game::id_star Relocation(const game::s_game_state& state, game::id_star source, game::id_player player);

    game::owner_slot Ship_Owner(const game::s_game_state& world, int16_t ship_idx);
    int16_t Ship_Stack_From_Saved_Array(const game::s_game_state& world);
    int16_t Node_Ptr_From_Ship_Stack(const game::s_game_state& world, int16_t index);

    /** Returns the ship icon index that contains the given ship-node index.
     * @param ship_node_idx Ship-node index to search for.
     */
    int16_t Ship_Icon_Id_From_Node_Ptr(const game::s_game_state& world, int16_t ship_node_idx);

    /** Returns the owning player index for a ship icon.
     * @param icon_idx Ship icon index.
     */
    game::owner_slot Ship_Icon_Owner(const game::s_game_state& world, int16_t icon_idx);

    /** Returns the selected design name in the shared temporary buffer.
     * @param player_idx Owning player index.
     * @param design_idx Ship design index.
     */
    char* Design_Name(const game::s_game_state& world, game::id_player player, int16_t design_idx);







    bool Fleet_Movement_Icon_Selected(const game::s_game_state& world, int16_t icon_idx);


    char* Get_Planet_Name(const game::s_game_state& state, game::id_planet id);

    game::id_colony Last_Colony_Selected(game::s_game_state& world, int16_t star_idx, game::id_player player);

    void Set_All_Star_Relocations(game::s_game_state& state, game::id_star target, game::id_player player);

    void Clear_All_Star_Relocations(game::s_game_state& world, game::id_player player);

    game::id_ship Fleet_Movement_Ship_Key(const game::s_game_state& world, int16_t icon_idx);

    int16_t Ship_Stack_From_Ship_Key(const game::s_game_state& world, game::id_ship ship);
    int16_t Ship_Stack_Star_Id(const game::s_game_state& world, int16_t node_idx);

    int8_t Get_Stack_Start_From_Saved_Ship_Array(const game::s_game_state& world);

    // Map previews use node-array order; deployment uses linked stack order.
    std::vector<game::id_ship> Selected_Fleet_Ship_Keys(const game::s_game_state& world, int16_t ship_type_filter = 0xFF);
    std::vector<game::id_ship> Selected_Stack_Ship_Keys(const game::s_game_state& world, int16_t stack);

    void __cdecl Clear_Fleet_Box_Selected_Ship_Status();

    game::owner_slot Ship_Stack_Owner(const game::s_game_state& world, int16_t stack_idx);

    int16_t Ship_Stack_From_Ship_Icon(const game::s_game_state& world, int16_t ship_icon_id);

    int16_t __cdecl Weapons_Index_From_Tech_App(int16_t tech_app_id);

    char* Race_Name_String(const game::s_game_state& world, game::owner_slot owner);

    bool Player_Has_Colony_In_System(const game::s_game_state& state, game::id_player player, game::id_star system);

    void Set_Relocation(game::s_game_state& state, game::id_star source, game::id_player player, game::id_star destination);

    int16_t N_Colonies_At_Star(const game::s_game_state& state, game::id_star star, game::id_player owner_filter);


    char* Get_Planet_Name_No_Prime(const game::s_game_state& state, game::id_planet id);

    int16_t N_Star_Relocations(const game::s_game_state& world, game::id_player player);

    game::id_player Orion_Owner(const game::s_game_state& state);

    int16_t Ship_Stack_X(const game::s_game_state& world, int16_t stack_idx);
    int16_t Ship_Stack_Y(const game::s_game_state& world, int16_t node_idx);

    int16_t Ship_Icon_Star_Id(const game::s_game_state& world, int16_t ship_icon_idx);

    int16_t Ship_Icon_Ship_Id(const game::s_game_state& world, int16_t icon_idx);

    void Build_Saved_Ship_Array(const game::s_game_state& world);

    bool Player_Can_Order_Ship(const game::s_game_state& world, game::id_player player, const s_ship_data* ship);

    /** Finds the nearest reachable player-owned star to the given coordinates.
     * @param ship_coords Pointer to the source XY coordinate pair.
     */
    game::id_star Nearest_Friendly_Star(game::s_game_state& world, game::id_ship ship, game::id_player player);

    void Clear_Star_Relocation(game::s_game_state& state, game::id_star source, game::id_player player);

    int8_t __cdecl Special_Is_Planet_Special(int16_t special_type);



    bool Enemy_Ship_Going_To_My_Colony(const game::s_game_state& world);

    void Set_All_Colony_Auto_Select_Flags(game::s_game_state& world);

    int16_t System_Ship_Scanned_To_Ship_Id(const game::s_game_state& world, int16_t ship_node_idx);

    void Set_Hotseat_Fleet_Box_To_Last_Stack(game::s_game_state& world, game::id_player player);

    void Save_Hotseat_Fleet_Box_Ship(const game::s_game_state& world, game::id_player player);
} // namespace HACCESS
