#pragma once
#include <cstdint>
#include <span>
#include "object_ids.h"

struct s_nebula;

namespace ERICNET {
    constexpr int COMBAT_REENGAGE_BUILDING_CAPACITY = BUILDING_COUNT;
    constexpr int INITIAL_BUILDING_CAPACITY = 44;

    extern uint8_t starting_outpost_ship;
    extern uint8_t starting_ships;
    extern uint8_t crew_gains_turn_xp;
    extern int8_t start_civ_level[3];
    extern int16_t buildlist[INITIAL_BUILDING_CAPACITY];
    extern uint8_t combat_reengage_buildings[COMBAT_REENGAGE_BUILDING_CAPACITY];

    /**
     * Adds a completed building to a colony and applies its side effects.
     * @param colony_idx Colony receiving the building.
     * @param building_idx Building identifier to add.
     */
    void __cdecl Add_Building(game::id_colony colony_idx, int16_t building_idx);
    void Add_Building(game::s_game_state& state, game::id_colony colony_idx, int16_t building_idx);

    /**
     * Initializes a starting colony, optionally applying homeworld-only bonuses.
     * @param planet_idx Planet that will receive the colony.
     * @param player_idx Owning player index.
     * @param is_homeworld Nonzero to apply homeworld-only starting bonuses.
     */
    void __cdecl Init_Homeworld_Colony2(game::id_planet planet_id, game::id_player player_idx, uint8_t is_homeworld);
    void Init_Homeworld_Colony2(game::s_game_state& state, game::id_planet planet, game::id_player player, uint8_t is_homeworld);

    /**
     * Initializes a player's homeworld colony.
     * @param planet_idx Planet that will receive the colony.
     * @param player_idx Owning player index.
     */
    void __cdecl Init_Homeworld_Colony(game::id_planet planet_id, game::id_player player_idx);

    /**
     * Plays a sound effect when sound effects are enabled.
     * @param sound_id Sound effect identifier.
     */
    int __cdecl Mox_Play_Sound(int16_t sound_id);

    /**
     * Initializes a non-homeworld starting colony.
     * @param planet_id Planet that will receive the colony.
     * @param player_idx Owning player index.
     */
    void __cdecl Init_Non_Homeworld_Colony(game::id_planet planet_id, game::id_player player_idx);

    /**
     * Applies periodic experience gains to all eligible ships.
     */
    void Do_All_Ships_XP_Check(game::s_game_state& state);

    /**
     * Grants academy-based experience for a ship at its current location.
     * @param ship_index Ship to evaluate.
     */
    void __cdecl Do_Academy_At_Location_Check(s_ship_data& ship);

    /**
     * Recomputes a ship's crew quality from its experience total.
     * @param ship_idx Ship to update.
     */
    void __cdecl Calc_Ship_Level(s_ship_data& ship);

    /**
     * Adds experience to a ship and refreshes its crew level.
     * @param ship_index Ship receiving experience.
     * @param xp_gain Experience amount to add.
     */
    void __cdecl Do_XP_For_Ship(s_ship_data& ship, int16_t xp_gain);

    /**
     * Removes a building from a colony and applies its side effects.
     * @param colony_idx Colony losing the building.
     * @param building_idx Building identifier to remove.
     */
    void __cdecl Remove_Building(game::s_game_state& state, game::id_colony colony_id, int16_t building_idx);
    void Remove_Building(game::s_game_state& state, game::id_colony colony_id, int16_t building_idx, std::span<const s_nebula> nebulas);

    /**
     * Computes each player's best instructor bonus from available leaders.
     * @param instructor_bonus_by_player Output array indexed by player.
     */
    void Best_Instructor_Bonus(const game::s_game_state& state, int16_t* instructor_bonus_by_player);
} // namespace ERICNET
