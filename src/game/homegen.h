#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include "object_ids.h"

struct s_planet_data;
namespace MAPGEN { struct s_generation_rolls; }

namespace HOMEGEN {
#pragma pack(push, 1)
    struct s_star_dist {
        int16_t dist;
        int16_t index;
    };
#pragma pack(pop)

    extern const char s_Orion[8];

    /** Generates player home worlds and Orion, returning nonzero on success. */
    uint16_t Generate_Home_Worlds(game::s_game_state& state, const int16_t& map_scale, const uint8_t& classic_galaxy_size,
        std::span<int16_t, MAX_PLAYERS> food_worlds, int climate_age, bool* companion_star = nullptr,
        std::optional<game::id_player> allocation_peer = std::nullopt);

#pragma pack(push, 1)
    struct CandidateList {
        int16_t stars[20];
        int16_t count;
    };

    struct s_orion_candidate {
        int32_t dist;
        int16_t star_idx;
    };

    struct StarCandidate {
        int32_t distance;
        int16_t star_id;
    };
#pragma pack(pop)

    /** Compares Orion placement candidates by distance. */
    int __cdecl qsort_1(const void* candidate_a, const void* candidate_b);

    /** Compares star-distance records by their distance field. */
    int32_t __cdecl qsort_star_dist_list(const void* star_dist_a, const void* star_dist_b);

    /** Returns the squared distance between two map points. */
    int32_t __cdecl Dist_Between_Points(int16_t x1, int16_t y1, int16_t x2, int16_t y2);

    /** Places space monsters on eligible systems. */
    uint8_t Make_System_Monsters(game::s_game_state& state, std::span<const int16_t> food_worlds,
        uint8_t natural_count, uint8_t requested_count, int16_t map_scale);

    /** Assigns race-specific names to home stars. */
    void Assign_Home_Star_Names(game::s_game_state& state);

    /** Ensures a home system contains a planet with the requested climate. */
    game::id_planet Enforce_Climate(game::s_game_state& state, game::id_star star_id, int16_t climate_id);

    /** Sets a planet's size field. */
    void __cdecl Set_Planet_Size(s_planet_data& planet, int8_t size);

    /** Forces a planet to medium size and refreshes dependent farm data. */
    void __cdecl Enforce_Medium_Planet_Size(s_planet_data& planet);

    /** Forces the specified body to be a normal planet. */
    void __cdecl Enforce_Planet_Type(s_planet_data& planet);

    /** Forces a planet to at least abundant mineral richness. */
    void __cdecl Enforce_Planet_Abundant_Mineral_Class(s_planet_data& planet);

    /** Forces a planet to the requested mineral richness and adjusts gravity data. */
    void Enforce_Mineral_Richness(game::s_game_state& state, s_planet_data& planet, int16_t mineral_class);

    /** Guarantees a nearby planet-bearing system within min_dist of a home star. */
    void Guarantee_A_Planet_At_Min_Dist(game::s_game_state& state, int16_t star_idx, int16_t min_dist,
        const int16_t* home_star_ids, int climate_age, bool* companion_star = nullptr);

    /** Chooses a usable orbit slot in a star system. */
    int16_t Usable_Orbit(game::s_game_state& state, int16_t star_idx);

    /** Generates the record for a system orbit without allocating or linking it. */
    s_planet_data Make_One_Planet(game::s_game_state& state, int16_t star_idx, int16_t orbit_idx,
        int8_t is_food_planet, int climate_age, bool companion_star = false);

    /** Ensures a system contains at least three planetary bodies. */
    void Enforce_3_Planet_Minimum(game::s_game_state& state, int16_t star_idx, int climate_age, bool* companion_star = nullptr);

    /** Chooses a random existing planet in the system. */
    game::id_planet Random_Planet(game::s_game_state& state, game::id_star star_id);

    /** Assigns a compatible special to a monster-guarded star system. */
    void Set_Special_For_Star_Guarded_By_Monster(game::s_game_state& state, s_star_data& star,
        int16_t monster_type, MAPGEN::s_generation_rolls& rolls, bool allow_monsters);

    /** Upgrades a monster-guarded planet and refreshes its parent star special. */
    void Upgrade_Planet_Guarded_By_Monster(game::s_game_state& state, s_planet_data& planet,
        int16_t monster_type, MAPGEN::s_generation_rolls& rolls, bool allow_monsters);

} // namespace HOMEGEN