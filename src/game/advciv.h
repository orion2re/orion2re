#pragma once
#include <cstdint>
#include <map>
#include <unordered_set>
#include "object_ids.h"

struct s_planet_data;
struct s_player;
struct s_adv_civ_player;
namespace game { struct s_game_state; }
namespace MAPGEN { struct s_generation_rolls; }

namespace ADVCIV {
    // Includes homeworlds and reserved picks whose colonies have not been created yet.
    using planned_colony_owners = std::map<game::id_star, game::id_player>;

    /** Builds and assigns advanced-civilization starting colonies. */
    void Advanced_Civilization_Colonies(game::s_game_state& state, MAPGEN::s_generation_rolls& rolls,
        bool allow_monster_specials);

    /** Placeholder for per-player advanced-civilization fleet setup.
     * @param player Player whose starting fleet is initialized.
     */
    void __cdecl Init_Advanced_Civilization_Fleet(game::id_player player);

    /** Invokes the advanced-civilization fleet setup placeholder for each player. */
    void __cdecl Assign_Advanced_Civilization_Starting_Ships();

    /** Appends new candidates from this player's reachable stars. */
    void Build_Adv_Civ_Planet_List(const game::s_game_state& state, s_adv_civ_player& player,
        std::unordered_set<game::id_planet>& seen);

    /** Compares two candidate planets by descending worth for sorting.
     * @param a Pointer to the first candidate planet record.
     * @param b Pointer to the second candidate planet record.
     */
    int __cdecl qsort_planet_worth(const void* a, const void* b);

    /** Resolves planned ownership, independently of the star's current slot. */
    game::id_player Planned_Colony_Owner(const planned_colony_owners& owners, game::id_star star);

    /** Scores a candidate against the current advanced-start plan. */
    void Get_Adv_Civ_Planet_Worthiness(game::s_game_state& state, const planned_colony_owners& owners,
        s_planet_data& planet, s_player& player, int16_t base_proximity,
        int32_t* worth, int8_t* has_colony, int16_t* proximity_bonus);
} // namespace ADVCIV