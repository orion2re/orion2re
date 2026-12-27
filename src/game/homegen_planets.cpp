#include "pch.h"

namespace HOMEGEN {

    static void Add_Planet_To_System(game::s_game_state& state, int16_t star_idx, bool companion_star) {
        int16_t orbit = Usable_Orbit(state, star_idx);
        const auto star_id = game::Star_Key_At_Row(state, star_idx);
        auto& link = state.stars.at(star_id).orbit_planet_ids[orbit];
        const auto existing = link;

        if (existing == game::NO_PLANET) {
            if (state.planets.size() >= MAX_PLANETS) return;
            const auto id = game::Create_Planet(state, Make_One_Planet(state, star_idx, orbit, 0, companion_star));
            if (id) link = *id;
            return;
        }

        auto& planet = state.planets.at(existing);
        planet.orbit = (int8_t)orbit;
        planet.planet_type = PLANET_TYPE_PLANET;
        MAPGEN::Generate_Satellite(state, planet, star_id, false, companion_star);
    }

    static void Generate_Normal_Satellites(game::s_game_state& state, int16_t star_idx, bool* companion_star) {
        const auto star_id = game::Star_Key_At_Row(state, star_idx);
        auto& star = state.stars.at(star_id);
        int16_t satellite_count = MAPGEN::Generate_Number_Of_Satellites(state, star);
        for (int16_t i = 0; i < satellite_count; ++i) {
            if (state.planets.size() >= MAX_PLANETS) {
                break;
            }

            bool has_free_orbit = false;
            for (int16_t orbit = 0; orbit < 5; ++orbit) {
                if (star.orbit_planet_ids[orbit] == game::NO_PLANET) {
                    has_free_orbit = true;
                    break;
                }
            }
            if (!has_free_orbit) {
                break;
            }

            bool local = false;
            MAPGEN::Planet_Generation(state, star_id, companion_star ? *companion_star : local);
        }
    }

    static bool Star_Has_Planet(const game::s_game_state& state, int16_t star_index) {
        const auto& star = state.stars.at(game::Star_Key_At_Row(state, star_index));
        if (star.spectral_class == STAR_CLASS_BLACK_HOLE) {
            return false;
        }

        bool planet_found = false;
        for (int i = 0; i < 5; ++i) {
            if (planet_found) {
                return true;
            }

            const auto planet_idx = star.orbit_planet_ids[i];
            if (planet_idx != game::NO_PLANET) {
                if (state.planets.at(planet_idx).planet_type == PLANET_TYPE_PLANET) {
                    planet_found = true;
                }
            }
        }

        return planet_found;
    }

    bool __cdecl Star_Has_Planet(int16_t star_index) {
        return Star_Has_Planet(game::current_state, star_index);
    }

    void __cdecl Guarantee_A_Planet_At_Min_Dist(int16_t origin_star_idx, int16_t min_dist, int16_t* player_home_stars) {
        Guarantee_A_Planet_At_Min_Dist(game::current_state, origin_star_idx, min_dist, player_home_stars);
    }

    void Guarantee_A_Planet_At_Min_Dist(game::s_game_state& state, int16_t origin_star_idx, int16_t min_dist,
        const int16_t* player_home_stars, bool* companion_star) {
        std::vector<s_star_dist> scratch;
        const auto count = std::ssize(state.stars);
        auto* star_list = &state == &game::current_state
            ? static_cast<s_star_dist*>(allocate::Allocate_First_Block(MOX::global_data_seg, sizeof(s_star_dist) * MAX_STARS))
            : (scratch.resize(count), scratch.data());

        for (int16_t i = 0; i < count; ++i) {
            star_list[i].dist = 999;
            star_list[i].index = 999;
        }

        bool planet_found = false;
        for (int16_t i = 1; i < count; ++i) {
            if (i == origin_star_idx) continue;

            star_list[i].index = i;
            int16_t dist = GEO::Parsecs_Between_Stars(state, origin_star_idx, i);
            star_list[i].dist = dist;

            if (Star_Has_Planet(state, i) && dist <= min_dist) {
                planet_found = true;
                break;
            }
        }

        if (!planet_found) {
            qsort(star_list, count, sizeof(*star_list), qsort_star_dist_list);

            int16_t list_idx = 0;
            int16_t target_star_idx;
            while (true) {
                target_star_idx = star_list[list_idx].index;
                bool is_home_star = false;
                for (int16_t p = 0; p < state.player_count; ++p) {
                    if (player_home_stars[p] == target_star_idx) {
                        is_home_star = true;
                        break;
                    }
                }
                if (!is_home_star) {
                    break;
                }
                ++list_idx;
                if (count <= list_idx) {
                    break;
                }
            }

            if (target_star_idx < 0 || target_star_idx >= count || list_idx >= count) return;
            auto* target_star = &state.stars.at(game::Star_Key_At_Row(state, target_star_idx));
            if (!Star_Has_Planet(state, target_star_idx)) {
                const bool generate_normal_satellites = target_star->spectral_class >= STAR_CLASS_BLACK_HOLE;
                if (generate_normal_satellites) {
                    target_star->spectral_class =
                        MAPGEN::Generate_Non_Black_Hole_Spectral_Class(state, state.rules.galaxy_age);
                }
                if (target_star->spectral_class >= STAR_CLASS_DWARF) {
                    target_star->spectral_class = STAR_CLASS_M;
                }
                if (generate_normal_satellites) {
                    Generate_Normal_Satellites(state, target_star_idx, companion_star);
                }

                int32_t r_size = game_random::Random(state, 10) - 1;
                if (r_size < 3)
                    target_star->size = 0;
                else if (r_size < 7)
                    target_star->size = 1;
                else
                    target_star->size = 2;

                target_star->pict_type = (char)(game_random::Random(state, 3) - 1);

                int32_t planets_to_add = 2 - (int32_t)HAROLD::N_Planets_In_System(state, target_star_idx);
                for (int32_t j = 0; j < planets_to_add; ++j) {
                    Add_Planet_To_System(state, target_star_idx, companion_star && *companion_star);
                }
            }

            const auto& origin = state.stars.at(game::Star_Key_At_Row(state, origin_star_idx));
            do {
                int16_t delta_x, delta_y;
                CMBTMIS::Coord_Movement(target_star->x, target_star->y, origin.x, origin.y, 10, &delta_x, &delta_y);
                target_star->x += delta_x;
                target_star->y += delta_y;
            } while (GEO::Parsecs_Between_Stars(state, origin_star_idx, target_star_idx) > min_dist);
        }
    }

    int32_t __cdecl qsort_star_dist_list(const void* star_dist_a, const void* star_dist_b) {
        const s_star_dist* left = (const s_star_dist*)star_dist_a;
        const s_star_dist* right = (const s_star_dist*)star_dist_b;

        if (left->dist == right->dist) {
            return 0;
        }

        return (left->dist > right->dist) ? 1 : -1;
    }

    s_planet_data __cdecl Make_One_Planet(int16_t star_idx, int16_t orbit_idx, int8_t is_food_planet) {
        return Make_One_Planet(game::current_state, star_idx, orbit_idx, is_food_planet);
    }

    s_planet_data Make_One_Planet(game::s_game_state& state, int16_t star_idx, int16_t orbit_idx,
        int8_t is_food_planet, bool companion_star) {
        const auto star_id = game::Star_Key_At_Row(state, star_idx);
        auto& star = state.stars.at(star_id);

        if (is_food_planet != 0 && star.spectral_class >= STAR_CLASS_DWARF) {
            star.spectral_class =
                MAPGEN::Generate_Non_Black_Hole_Spectral_Class(state, state.rules.galaxy_age);
        }

        s_planet_data planet{};
        planet.planet_special = SYSTEM_SPECIAL_NO_SPECIAL;

        planet.orbit = (int8_t)orbit_idx;
        planet.planet_type = PLANET_TYPE_PLANET;

        MAPGEN::Generate_Satellite(state, planet, star_id, is_food_planet != 0, companion_star);

        return planet;
    }

    int16_t __cdecl Usable_Orbit(int16_t star_idx) {
        return Usable_Orbit(game::current_state, star_idx);
    }

    int16_t Usable_Orbit(game::s_game_state& state, int16_t star_idx) {
        const auto& star = state.stars.at(game::Star_Key_At_Row(state, star_idx));
        int16_t result_orbit = -1;
        bool found = false;

        // Try 101 times to find a random usable orbit
        for (int i = 0; i <= 100; ++i) {
            if (found) break;

            int r = game_random::Random(state, 5);
            int16_t orbit_candidate = (int16_t)(r - 1);

            if (orbit_candidate < 0 || orbit_candidate > 4) continue;

            const auto p_idx = star.orbit_planet_ids[orbit_candidate];

            if (p_idx == game::NO_PLANET) {
                result_orbit = orbit_candidate;
                found = true;
            } else if (state.planets.contains(p_idx)) {
                if (state.planets.at(p_idx).planet_type != PLANET_TYPE_PLANET) {
                    result_orbit = orbit_candidate;
                    found = true;
                }
            }
        }

        // Sequential search fallback if random attempts fail
        if (!found) {
            for (int16_t i = 0; i < 5; ++i) {
                const auto p_idx = star.orbit_planet_ids[i];
                if (p_idx == game::NO_PLANET || state.planets.at(p_idx).planet_type != PLANET_TYPE_PLANET) {
                    result_orbit = i;
                    found = true;
                    break;
                }
            }
        }

        // Final fallback: just pick a random orbit if search failed
        if (result_orbit == -1) {
            result_orbit = (int16_t)(game_random::Random(state, 5) - 1);
        }

        return result_orbit;
    }

    void __cdecl Set_Special_For_Star_Guarded_By_Monster(s_star_data* star, int16_t monster_type) {
        MAPGEN::s_generation_rolls local;
        Set_Special_For_Star_Guarded_By_Monster(game::current_state, *star, monster_type,
            local, MOX2::user_wants_n_space_monsters != 0);
    }

    void Set_Special_For_Star_Guarded_By_Monster(game::s_game_state& state, s_star_data& star,
        int16_t monster_type, MAPGEN::s_generation_rolls& rolls, bool allow_monsters) {
        const auto star_idx = game::Star_Row(state, star.id);
        int16_t need_new_special = 0;

        if (&state == &game::current_state) {
            char race_name[200];
            HACCESS::Race_Name(factions::From_Legacy(monster_type), race_name, sizeof(race_name));
        }

        int32_t monster_mask = 2;
        if (monster_type == 12) {
            monster_mask = 0xA96;
        } else if (monster_type == 13) {
            monster_mask = 0xF4E;
        }

        bool has_planet_special = false;
        for (const auto& link : star.orbit_planet_ids) {
            const auto id = link;
            if (id != game::NO_PLANET && state.planets.at(id).planet_special > SYSTEM_SPECIAL_NO_SPECIAL) {
                has_planet_special = true;
                break;
            }
        }

        if (has_planet_special) {
            if ((monster_mask >> ((uint8_t)star.system_special & 0x1F)) & 1) {
                for (const auto& link : star.orbit_planet_ids) {
                    const auto id = link;
                    if (id != game::NO_PLANET) {
                        state.planets.at(id).planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
                    }
                }
                need_new_special = 1;
            }
        } else {
            need_new_special = 1;
        }

        if (need_new_special) {
            MAPGEN::Get_A_Planet_Or_Star_Special(
                state, star_idx, &need_new_special, &star.system_special, 1, monster_mask, rolls, allow_monsters);
        }
    }

    void __cdecl Enforce_3_Planet_Minimum(int16_t star_idx) {
        Enforce_3_Planet_Minimum(game::current_state, star_idx);
    }

    void Enforce_3_Planet_Minimum(game::s_game_state& state, int16_t star_idx, bool* companion_star) {
        int8_t planets_in_system = HAROLD::N_Planets_In_System(state, star_idx);
        auto& star = state.stars.at(game::Star_Key_At_Row(state, star_idx));

        const int8_t minimum_planets = (int8_t)MAPGEN::home_system_config.minimum_planets;
        if (planets_in_system < minimum_planets) {
            // Ensure the star has a spectral class capable of hosting a system
            if (star.spectral_class >= STAR_CLASS_BLACK_HOLE) {
                for (int attempt = 0; attempt < 200; ++attempt) {
                    star.spectral_class = MAPGEN::Generate_Spectral_Class(state, state.rules.galaxy_age);
                    if (star.spectral_class < STAR_CLASS_BLACK_HOLE) break;
                }
                if (star.spectral_class >= STAR_CLASS_BLACK_HOLE) star.spectral_class = STAR_CLASS_M;
                Generate_Normal_Satellites(state, star_idx, companion_star);
            }

            planets_in_system = HAROLD::N_Planets_In_System(state, star_idx);

            int32_t planets_to_add = minimum_planets - (int32_t)planets_in_system;
            for (int32_t i = 0; i < planets_to_add; ++i) {
                Add_Planet_To_System(state, star_idx, companion_star && *companion_star);
            }
        }
    }

    void __cdecl Enforce_Mineral_Richness(s_planet_data& planet, int16_t mineral_class) {
        Enforce_Mineral_Richness(game::current_state, planet, mineral_class);
    }

    void Enforce_Mineral_Richness(game::s_game_state& state, s_planet_data& planet, int16_t mineral_class) {
        planet.mineral_class = (int8_t)mineral_class;

        s_star_data* star = &state.stars.at(planet.star_id);

        bool richness_is_valid = false;
        for (int attempt = 0; attempt < 200; ++attempt) {
            // Only spectral classes 0-4 have specific mineral restrictions checked via table
            if (star->spectral_class < STAR_CLASS_DWARF) {
                for (int i = 0; i < 10; ++i) {
                    if (MAPGEN::mineral_class[i][star->spectral_class] ==
                        (int8_t)mineral_class) {
                        richness_is_valid = true;
                        break;
                    }
                }
            }

            if (richness_is_valid) break;

            // If class is Dwarf (>=5) or richness not allowed for this class, regenerate spectral class
            star->spectral_class = MAPGEN::Generate_Spectral_Class(state, state.rules.galaxy_age);
        }
        if (!richness_is_valid) {
            const int galaxy_age = state.rules.galaxy_age;
            for (int spectral_class = STAR_CLASS_B;
                 spectral_class < STAR_CLASS_DWARF;
                 ++spectral_class) {
                if (MOX::star_class_table[spectral_class][galaxy_age] == 0) {
                    continue;
                }

                for (int roll = 0; roll < 10; ++roll) {
                    if (MAPGEN::mineral_class[roll][spectral_class] ==
                        (int8_t)mineral_class) {
                        star->spectral_class = (int8_t)spectral_class;
                        richness_is_valid = true;
                        break;
                    }
                }

                if (richness_is_valid) break;
            }
        }

        // Update gravity class based on mineral class and planet size
        if (planet.mineral_class >= MINERAL_RESOURCE_ULTRA_POOR &&
            planet.mineral_class < MINERAL_RESOURCE_COUNT &&
            planet.size >= PLANET_SIZE_TINY && planet.size < PLANET_SIZE_COUNT) {
            planet.gravity_class =
                MAPGEN::planet_gravity[planet.mineral_class][planet.size];
        } else {
            planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
        }
    }
} // namespace HOMEGEN
