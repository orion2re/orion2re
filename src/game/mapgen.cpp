#include "pch.h"

#include "legacy_ids.h"
#include "ship_ids.h"
#include "planet_pruning.h"
#include "planet_serialization.h"


#include "lua/lua_game.h"
#include "lua/lua_game_internal.h"
#include "lua/lua_game_setup.h"
#include "lua/lua_game_ship_identity.h"
#include "lua/lua_mod_runtime.h"

namespace MAPGEN {
    int16_t star_count_by_galaxy_size[GALAXY_SIZE_COUNT] = {20, 36, 54, 71, 99, 71};
    int16_t& maximum_star_count = star_count_by_galaxy_size[GALAXY_SIZE_MAXIMUM];
    s_map_layout layout[GALAXY_SIZE_COUNT] = {
        {0, 506, 400, 10, 10, 0, 0},
        {0, 759, 600, 15, 15, 1, 1},
        {0, 1012, 800, 20, 20, 2, 2},
        {0, 1518, 1200, 30, 30, 3, 3},
        {1, 1800, 1350, 30, 36, 3, 3},
        {0, 1518, 1200, 30, 30, 3, 3},
    };
    s_planet_generation_config planet_generation_config = {};
    s_home_system_config home_system_config = {3};
    s_special_generation_config special_generation_config = {1, 1, 1, 1, 1, 1};
    s_monster_generation_config monster_generation_config = {
        255, 0, 0, 0, {5, 5, 5, 8, 12}, 20};
    int16_t planet_limit = 250;
    uint8_t starting_reveal_radius;
    uint8_t star_visual_size_weight[3] = {3, 4, 3};
    s_nebula_count_config nebula_count[GALAXY_SIZE_COUNT] = {
        {0, 1, 0},
        {1, 2, 0},
        {1, 3, 0},
        {2, 4, 0},
        {2, 4, 1},
        {2, 4, 0},
    };
    uint8_t satellite_orbit_weight[5][GALAXY_AGE_COUNT] = {
        {25, 20, 10},
        {18, 20, 22},
        {17, 20, 30},
        {15, 20, 33},
        {25, 20, 5},
    };
    int8_t environment_group[6][5] = {
        {PLANET_GROUP_BOMBARDED, PLANET_GROUP_BOMBARDED, PLANET_GROUP_BOMBARDED, PLANET_GROUP_BOMBARDED, PLANET_GROUP_HOSTILE},
        {PLANET_GROUP_BOMBARDED, PLANET_GROUP_BOMBARDED, PLANET_GROUP_HOSTILE, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFELESS},
        {PLANET_GROUP_BOMBARDED, PLANET_GROUP_HOSTILE, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFELESS},
        {PLANET_GROUP_HOSTILE, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFELESS},
        {PLANET_GROUP_HOSTILE, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFELESS, PLANET_GROUP_LIFELESS, PLANET_GROUP_LIFELESS},
        {PLANET_GROUP_BOMBARDED, PLANET_GROUP_BOMBARDED, PLANET_GROUP_HOSTILE, PLANET_GROUP_LIFE_SUPPORTING, PLANET_GROUP_LIFELESS},
    };
    int8_t mineral_class[10][6] = {
        {MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ULTRA_POOR, MINERAL_RESOURCE_ULTRA_POOR, MINERAL_RESOURCE_POOR},
        {MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ULTRA_POOR, MINERAL_RESOURCE_ABUNDANT},
        {MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ABUNDANT},
        {MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ABUNDANT},
        {MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ABUNDANT},
        {MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_POOR, MINERAL_RESOURCE_ABUNDANT},
        {MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_RICH},
        {MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_RICH},
        {MINERAL_RESOURCE_ULTRA_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_RICH},
        {MINERAL_RESOURCE_ULTRA_RICH, MINERAL_RESOURCE_ULTRA_RICH, MINERAL_RESOURCE_ULTRA_RICH, MINERAL_RESOURCE_RICH, MINERAL_RESOURCE_ABUNDANT, MINERAL_RESOURCE_ULTRA_RICH},
    };
    int8_t planet_gravity[MINERAL_RESOURCE_COUNT][PLANET_SIZE_COUNT] = {
        {PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G},
        {PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G},
        {PLANET_GRAVITY_LOW_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_HEAVY_G},
        {PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_HEAVY_G, PLANET_GRAVITY_HEAVY_G},
        {PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_NORMAL_G, PLANET_GRAVITY_HEAVY_G, PLANET_GRAVITY_HEAVY_G, PLANET_GRAVITY_HEAVY_G},
    };
    const char s_raceopt_lbx[12] = "raceopt.lbx";
    const char s_starname_lbx[13] = "starname.lbx";
    uint8_t MAPGEN_TRACE = 1;

    /**
     * @brief Determines the base food production per farmer for a given planet.
     *
     * Planets in systems with non-habitable spectral classes produce no food
     * unless the system contains the Orion star special.
     */
    uint8_t Generate_Food_Per_Farmer(const s_planet_data& planet, const s_star_data& star) {
        // Check if the system is either habitable or is the Orion system
        if (star.spectral_class >= STAR_CLASS_BLACK_HOLE && star.system_special != SYSTEM_SPECIAL_ORION_STAR) {
            return 0;
        }

        int8_t climate_idx = planet.climate;

        return MOX::food_per_farmer_table[climate_idx];
    }

    uint8_t Generate_Max_Farms(const s_planet_data& planet, const s_star_data& star) {
        if (star.spectral_class >= STAR_CLASS_BLACK_HOLE && star.system_special != SYSTEM_SPECIAL_ORION_STAR) {
            return 0;
        }

        int8_t size_idx = planet.size;
        return MOX::planet_max_farms[size_idx];
    }

    static int8_t Generate_Orbit(game::s_game_state& state, const s_star_data& star) {
        uint8_t weights[5];
        bool available_orbit_has_weight = false;

        for (int i = 0; i < 5; ++i) {
            weights[i] = satellite_orbit_weight[i][state.rules.galaxy_age];
            if (star.orbit_planet_ids[i] == game::NO_PLANET && weights[i] != 0) {
                available_orbit_has_weight = true;
            }
        }

        if (available_orbit_has_weight) {
            int16_t choice;
            do {
                choice = RUSS::Get_Weighted_Choice_Char(state, weights, 5);
            } while (choice >= 0 && star.orbit_planet_ids[choice] != game::NO_PLANET);
            if (choice >= 0) return (int8_t)choice;
        }

        for (int16_t orbit = 0; orbit < 5; ++orbit) {
            if (star.orbit_planet_ids[orbit] == game::NO_PLANET) return (int8_t)orbit;
        }
        return 0;
    }

    uint8_t Generate_Size(game::s_game_state& state) {
        int32_t rand_val = game_random::Random(state, 10);

        for (int16_t i = 0; i < PLANET_SIZE_COUNT; ++i) {
            int16_t threshold = (int16_t)(int8_t)MOX::planet_size_table[i];

            if (threshold >= (int16_t)rand_val) {
                return (uint8_t)i;
            }
        }

        return 0xFF;
    }

    int8_t Generate_Mineral_Class(game::s_game_state& state, const s_star_data& star) {
        int32_t random_roll = game_random::Random(state, 10);
        int8_t spectral_class = star.spectral_class;

        if (spectral_class >= STAR_CLASS_B && spectral_class < STAR_CLASS_BLACK_HOLE) {
            return mineral_class[random_roll - 1][spectral_class];
        }

        return -1;
    }

    /**
     * @brief Generates the type of satellite (planet/gas giant/etc.) for a given orbit.
     *
     * @param star_idx The index of the star in the stars array.
     * @param orbit The orbit index (0 being closest to the star).
     * @return The generated satellite type identifier.
     */
    static uint8_t Generate_Satellite_Type_For(game::s_game_state& state, const s_star_data* star,
        game::id_star star_key, int8_t orbit, bool& companion_star) {
        if (orbit < 0 || orbit >= 5) return MAPGEN_SATELLITE_ASTEROID;
        if (orbit == 0) {
            bool valid_type_exists = false;
            for (int roll = 0; roll < 10; ++roll) {
                valid_type_exists = valid_type_exists ||
                    MOX::orbit_to_satellite_type[roll][orbit] !=
                        MAPGEN_SATELLITE_GAS_GIANT;
            }
            if (!valid_type_exists) return MAPGEN_SATELLITE_ASTEROID;
        }

        uint8_t satellite_type;
        int16_t roll;

        do {
            // Randomly roll for a satellite type based on weightings in the data table
            roll = (int16_t)(game_random::Random(state, 10) - 1);

            satellite_type = MOX::orbit_to_satellite_type[roll][orbit];

            if (satellite_type == MAPGEN_SATELLITE_COMPANION_STAR) {
                int chance = game_random::Random(state, 100);

                // If the roll is specific and it's the inner-most orbit, try to spawn a binary companion
                if (roll == 1 && chance < 11 && orbit == 0) {
                    companion_star = true;
                    const auto spectral = (star ? *star : state.stars.at(star_key)).spectral_class;

                    if (spectral == STAR_CLASS_B) {
                        satellite_type = 5;
                    } else {
                        satellite_type = (uint8_t)(spectral + 4);
                    }
                } else {
                    satellite_type = MAPGEN_SATELLITE_ASTEROID;
                }
            }
        } while (satellite_type == MAPGEN_SATELLITE_GAS_GIANT && orbit == 0);

        if (satellite_type == MAPGEN_SATELLITE_INVALID) {
            satellite_type = MAPGEN_SATELLITE_ASTEROID;
        }

        return satellite_type;
    }

    uint8_t Generate_Satellite_Type(game::s_game_state& state, game::id_star star, int8_t orbit, bool& companion_star) {
        return Generate_Satellite_Type_For(state, nullptr, star, orbit, companion_star);
    }

    /**
     * @brief Generates initial data for a satellite (moon) in a star system.
     */
    static void Generate_Satellite(game::s_game_state& state, s_planet_data& planet, const s_star_data& star,
        int climate_age, bool food_planet, bool companion_star) {
        planet.star_id = star.id;
        planet.size = Generate_Size(state);
        planet.mineral_class = Generate_Mineral_Class(state, star);
        Get_Climate_Modifier(state, planet.mineral_class);
        planet.gravity_class = Generate_Gravity_Class(planet);
        planet.group = (int8_t)Get_Planet_Group(planet, star, companion_star);
        planet.climate = Generate_Climate(state, climate_age, planet.group, food_planet);
        planet.climate_bg_type = (int8_t)(game_random::Random(state, 3) - 1);
        Set_Secondary_Planet_Data(planet, star);
    }

    void Generate_Satellite(game::s_game_state& state, s_planet_data& planet, game::id_star star,
        int climate_age, bool food_planet, bool companion_star) {
        Generate_Satellite(state, planet, state.stars.at(star), climate_age, food_planet, companion_star);
    }

    void Set_Secondary_Planet_Data(s_planet_data& planet, const s_star_data& star) {
        planet.max_farms = Generate_Max_Farms(planet, star);
        planet.food_per_farmer = Generate_Food_Per_Farmer(planet, star);
        planet.colony_id = game::NO_COLONY;
    }

    int8_t Get_Climate_Modifier(const game::s_game_state& state, int8_t climate_index) {
        int8_t modifier = 0;

        if (climate_index >= MINERAL_RESOURCE_ULTRA_POOR && climate_index < MINERAL_RESOURCE_COUNT) {
            modifier = MOX::climate_modifier_table[climate_index];

            if (modifier > 0) {
                RUSS::PFMT(0, 0, "------CLIMATE modifier is %d  Planet: %d  Mineral: %d", modifier, static_cast<int>(state.planets.size()), climate_index);
            }
        }

        return modifier;
    }

    int8_t __cdecl Generate_Gravity_Class(const s_planet_data& planet) {
        int16_t mineral_class = planet.mineral_class;

        if (mineral_class >= MINERAL_RESOURCE_ULTRA_POOR && mineral_class < MINERAL_RESOURCE_COUNT) {
            int16_t size = planet.size;
            if (size >= PLANET_SIZE_TINY && size < PLANET_SIZE_COUNT) {
                return planet_gravity[mineral_class][size];
            }
        }

        return PLANET_GRAVITY_LOW_G;
    }

    void __cdecl Update_Planet_Group_Cache() {
        return;
    }

    int16_t Get_Planet_Group(const s_planet_data& planet, const s_star_data& star, bool companion_star) {
        int16_t orbit = (int16_t)planet.orbit;
        int16_t spectral_class = (int16_t)star.spectral_class;

        if (companion_star) {
            orbit -= 2;
            if (orbit < 0) {
                return PLANET_GROUP_BOMBARDED;
            }
        }

        if (spectral_class < STAR_CLASS_BLACK_HOLE) {
            int8_t group = environment_group[spectral_class][orbit];

            Update_Planet_Group_Cache();

            return (int16_t)group;
        }

        return PLANET_GROUP_BOMBARDED;
    }

    /**
     * Generates a planetary climate based on star type and galaxy age.
     * If the galaxy is young or normal, it uses one weight table; if old, another.
     * If forced to be a food planet, it ensures the chosen climate supports agriculture.
     */
    int8_t Generate_Climate(game::s_game_state& state, int climate_age, int16_t planet_group, bool food_planet) {
        uint8_t weights[PLANET_CLIMATE_COUNT];
        memset(&weights, 0, sizeof(weights));

        // 1. Determine weights based on planet group and galaxy age
        for (int i = 0; i < PLANET_CLIMATE_COUNT; ++i) {
            if (climate_age <= GALAXY_AGE_AVERAGE) {
                weights[i] = MOX::normal_gal_climate_roll_table[i][planet_group];
            } else if (climate_age == GALAXY_AGE_OLD) {
                weights[i] = MOX::old_gal_climate_roll_table[i][planet_group];
            }
        }

        int16_t result = -1; // Symbolic: NO_CLIMATE_SELECTED
        int16_t match_count = 0;

        // 2. Specialized handling for food-producing planets
        if (food_planet) {
            uint8_t match_index = 0;
            for (int i = 0; i < PLANET_CLIMATE_COUNT; ++i) {
                // Check if climate has a non-zero weight and supports food production
                if (weights[i] != 0 && MOX::food_per_farmer_table[i] > 0) {
                    match_count++;
                    match_index = (uint8_t)i;
                }
            }

            // If only one agriculture-capable climate is valid for this star, select it immediately
            if (match_count == 1) {
                result = match_index;
            }
        }

        // 3. Perform weighted selection if no unique result was forced
        if (result == -1) {
            if (!food_planet) {
                result = RUSS::Get_Weighted_Choice_Char(state, weights, PLANET_CLIMATE_COUNT);
            } else if (match_count > 0) {
                do {
                    result = RUSS::Get_Weighted_Choice_Char(state, weights, PLANET_CLIMATE_COUNT);
                } while (result >= 0 && MOX::food_per_farmer_table[result] == 0);
            }
        }
        return result >= 0 ? (int8_t)result : PLANET_CLIMATE_TERRAN;
    }

    void Enforce_Configured_Planet_Max(game::s_game_state& state, std::span<const int16_t> food_worlds) {
        const bool classic_galaxy = std::ssize(state.stars) <= ORIGINAL_MAX_STARS;
        if (classic_galaxy && planet_limit == 0) return;
        const int16_t limit = classic_galaxy ? planet_limit : MAX_PLANETS;
        const int original_count = static_cast<int>(state.planets.size());
        if (limit <= original_count && capture::Check_Release_Version() == 0) {
            const int gas_giant_count = Gas_Giants(state);
            RUSS::PFMT(0, 1, "Colony Planets: %d  Max: %d  Planet Count: %d  Removing %d planets",
                original_count - gas_giant_count, static_cast<int>(limit), original_count,
                original_count - gas_giant_count - limit);
            key::Wait_For_Key();
        }
        Enforce_Planet_Max(state, limit, food_worlds);
    }

    std::vector<game::id_planet> Choose_Planets_To_Prune(game::s_game_state& state,
        std::vector<game::id_planet> candidates, int live_count, int limit) {
        std::vector<game::id_planet> removed;
        while (limit <= live_count && !candidates.empty()) {
            const size_t choice = game_random::Random(state, static_cast<uint32_t>(candidates.size())) - 1;
            removed.push_back(candidates[choice]);
            candidates[choice] = candidates.back();
            candidates.pop_back();
            --live_count;
        }
        return removed;
    }

    void Prune_Planet_Roster(game::s_game_state& state,
        std::span<const uint8_t> protected_stars, int limit) {
        std::vector<game::id_planet> candidates;
        candidates.reserve(state.planets.size());
        for (const auto id : state.planet_order) {
            const auto star = game::Star_Row(state, state.planets.at(id).star_id);
            if (star >= 0 && static_cast<size_t>(star) < protected_stars.size() && !protected_stars[star]) {
                candidates.push_back(id);
            }
        }
        const auto removed = Choose_Planets_To_Prune(state, std::move(candidates), static_cast<int>(state.planets.size()), limit);
        for (const auto id : removed) game::Erase_Planet(state, id);
    }

    void Enforce_Planet_Max(game::s_game_state& state, int16_t max_planets, std::span<const int16_t> food_worlds) {
        if (max_planets > static_cast<int>(state.planets.size())) return;

        std::array<uint8_t, MAX_STARS> protected_stars{};
        protected_stars[0] = special_generation_config.generate_orion != 0;
        for (const auto star : food_worlds) {
            if (star >= 0 && star < std::ssize(state.stars)) protected_stars[star] = 1;
        }
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto home = state.planets.find(state.players[i].home_planet_id);
            if (home != state.planets.end()) {
                const auto row = game::Star_Row(state, home->second.star_id);
                if (row >= 0 && row < MAX_STARS) protected_stars[row] = 1;
            }
        }

        Prune_Planet_Roster(state, protected_stars, max_planets);

        for (auto& [key, star] : state.stars) std::ranges::fill(star.orbit_planet_ids, game::NO_PLANET);
        for (const auto& [id, planet] : state.planets) {
            state.stars.at(planet.star_id).orbit_planet_ids[planet.orbit] = id;
        }
    }

    static void Choose_Orbit_Special(game::s_game_state& state, const std::array<s_planet_data*, 5>& orbits,
        s_star_data& star, int16_t* wormhole_out, int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask,
        s_generation_rolls& rolls, bool allow_monsters) {
        const auto galaxy_size = state.rules.galaxy_size;
        const auto choose = [&](const uint16_t* weights, int count) -> int16_t {
            const auto index = RUSS::Choose_Weighted_Index_U16(state, weights, count);
            return index ? static_cast<int16_t>(*index) : -1;
        };
        uint16_t valid_planets[5] = {0};
        uint16_t large_planets[5] = {0};
        uint16_t habitable_planets[5] = {0};
        bool has_large = false;
        bool has_habitable = false;

        for (int i = 0; i < 5; ++i) {
            if (const auto* planet = orbits[i]) {
                if (planet->planet_type == PLANET_TYPE_PLANET && planet->planet_special == SYSTEM_SPECIAL_NO_SPECIAL) {
                    valid_planets[i] = 1;
                    int8_t climate = planet->climate;
                    // Habitable climates: Desert, Arid, Tundra, Ocean, Swamp, Terran, Gaia
                    if (climate == PLANET_CLIMATE_DESERT || climate == PLANET_CLIMATE_ARID ||
                        climate == PLANET_CLIMATE_TUNDRA || climate == PLANET_CLIMATE_OCEAN ||
                        climate == PLANET_CLIMATE_SWAMP || climate == PLANET_CLIMATE_TERRAN ||
                        climate == PLANET_CLIMATE_GAIA) {
                        habitable_planets[i] = 1;
                        has_habitable = true;
                        if (planet->size >= PLANET_SIZE_MEDIUM) { // Medium or larger
                            large_planets[i] = 1;
                            has_large = true;
                        }
                    }
                }
            }
        }

        int16_t tries = 0;
        uint16_t system_weights[SYSTEM_SPECIAL_COUNT];
        system_weights[SYSTEM_SPECIAL_NO_SPECIAL] = 0;

        while (true) {
            for (int s = SYSTEM_SPECIAL_STABLE_WORMHOLE; s < SYSTEM_SPECIAL_COUNT; ++s) {
                if ((excluded_mask >> s) & 1) {
                    system_weights[s] = 0;
                } else if (s == SYSTEM_SPECIAL_STABLE_WORMHOLE &&
                    !special_generation_config.generate_wormholes) {
                    system_weights[s] = 0;
                } else if (s == SYSTEM_SPECIAL_MAROONED_HERO) { // Marooned Hero
                    system_weights[s] =
                        (std::min<int16_t>(
                             Galaxy_Size_For_Classic_Rules_(galaxy_size),
                             GALAXY_SIZE_HUGE) + 2 >=
                            rolls.marooned_heroes)
                        ? MOX::planet_special_weighted_chance[s]
                        : 0;
                } else if (s == SYSTEM_SPECIAL_NATIVES || s == SYSTEM_SPECIAL_SPLINTER_COLONY) { // Natives, Splinter Colony
                    system_weights[s] = (has_large) ? MOX::planet_special_weighted_chance[s] : 0;
                } else if (s == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) { // Ancient Artifacts
                    system_weights[s] = (has_habitable) ? MOX::planet_special_weighted_chance[s] : 0;
                } else if (s == SYSTEM_SPECIAL_SPACE_MONSTER) { // Space Monster
                    system_weights[s] = allow_monsters ? MOX::planet_special_weighted_chance[s] : 0;
                } else {
                    system_weights[s] = MOX::planet_special_weighted_chance[s];
                }
            }

            int16_t choice = choose(system_weights, SYSTEM_SPECIAL_COUNT);
            *special_out = (int8_t)choice;
            bool success = false;

            if (choice >= SYSTEM_SPECIAL_STABLE_WORMHOLE && choice <= SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) {
                switch (choice) {
                    case SYSTEM_SPECIAL_STABLE_WORMHOLE:
                        if (commit_changes && rolls.wormholes < (Galaxy_Size_For_Classic_Rules_(galaxy_size) * 4 + 4)) {
                            *wormhole_out = 1;
                            rolls.wormholes++;
                            success = true;
                        }
                        break;

                    case SYSTEM_SPECIAL_SPACE_DEBRIS:
                    case SYSTEM_SPECIAL_PIRATE_CACHE:
                    case SYSTEM_SPECIAL_SPACE_MONSTER:
                        if (commit_changes) {
                            star.system_special = (int8_t)choice;
                        }
                        success = true;
                        break;

                    case SYSTEM_SPECIAL_GOLD_DEPOSITS:
                    case SYSTEM_SPECIAL_GEM_DEPOSITS: {
                        int16_t p_idx = choose(valid_planets, 5);
                        if (p_idx >= 0) {
                            if (commit_changes) {
                                orbits[p_idx]->planet_special = (int8_t)choice;
                                star.system_special = (int8_t)choice;
                            }
                            success = true;
                        }
                        break;
                    }

                    case SYSTEM_SPECIAL_NATIVES:
                    case SYSTEM_SPECIAL_SPLINTER_COLONY: {
                        int16_t p_idx = choose(large_planets, 5);
                        if (p_idx >= 0) {
                            if (commit_changes) {
                                orbits[p_idx]->planet_special = (int8_t)choice;
                                star.system_special = (int8_t)choice;
                            }
                            success = true;
                        }
                        break;
                    }

                    case SYSTEM_SPECIAL_MAROONED_HERO:
                        rolls.marooned_heroes++;
                        if (commit_changes) {
                            star.system_special = (int8_t)choice;
                        }
                        success = true;
                        break;

                    case SYSTEM_SPECIAL_ANCIENT_ARTIFACTS: {
                        int16_t p_idx = choose(habitable_planets, 5);
                        if (p_idx >= 0) {
                            if (commit_changes) {
                                orbits[p_idx]->planet_special = (int8_t)choice;
                                star.system_special = (int8_t)choice;
                            }
                            success = true;
                        }
                        break;
                    }
                }
            }

            if (success) break;

            tries++;
            if (tries > 100) {
                *special_out = SYSTEM_SPECIAL_NO_SPECIAL;
                break;
            }
        }
    }

    void Get_A_Planet_Or_Star_Special(game::s_game_state& state, int16_t star_idx, int16_t* wormhole_out,
        int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask, s_generation_rolls& rolls, bool allow_monsters) {
        auto& star = state.stars.at(game::Star_Key_At_Slot(state, star_idx));
        std::array<s_planet_data*, 5> orbits{};
        for (size_t orbit = 0; orbit < orbits.size(); ++orbit) {
            const auto id = star.orbit_planet_ids[orbit];
            const auto it = state.planets.find(id);
            if (it != state.planets.end()) orbits[orbit] = &it->second;
        }
        Choose_Orbit_Special(state, orbits, star, wormhole_out, special_out, commit_changes, excluded_mask, rolls, allow_monsters);
    }

    void Generate_Star_Special(game::s_game_state& state, int16_t star_idx, s_generation_rolls& rolls, bool allow_monsters) {
        int8_t special_type = SYSTEM_SPECIAL_NO_SPECIAL;
        int16_t wormhole = 0;

        if (game_random::Random(state, 100) > MOX::planet_special) {
            const int32_t excluded_mask = special_generation_config.generate_splinter_colonies ? 0 : 1 << SYSTEM_SPECIAL_SPLINTER_COLONY;
            Get_A_Planet_Or_Star_Special(state, star_idx, &wormhole, &special_type, 1, excluded_mask, rolls, allow_monsters);
        }

        int16_t monster_chance =
            monster_generation_config.natural_chance[state.rules.game_difficulty];

        if ((int32_t)game_random::Random(state, 100) - 1 < (int32_t)monster_chance &&
            rolls.space_monsters < monster_generation_config.natural_count_cap) {
            rolls.space_monsters++;
        }
    }

    int16_t Gas_Giants(const game::s_game_state& world) {
        int16_t gas_giant_count = 0;

        for (const auto star_id : world.star_order) {
            for (const auto planet_id : world.stars.at(star_id).orbit_planet_ids) {
                if (planet_id != game::NO_PLANET && world.planets.at(planet_id).planet_type == PLANET_TYPE_GAS_GIANT) {
                    ++gas_giant_count;
                }
            }
        }

        return gas_giant_count;
    }

    /**
     * Rolls the number of planetary orbits to populate for a star system.
     * @param star_idx The star whose spectral class is used for the roll.
     * @return The generated satellite count.
     */
    int16_t Generate_Number_Of_Satellites(game::s_game_state& state, const s_star_data& star) {
        int32_t random_val = game_random::Random(state, 10);
        int16_t result = 0;

        if (star.spectral_class < STAR_CLASS_BLACK_HOLE) {
            int32_t row_index = random_val - 1;
            int8_t spectral_class = star.spectral_class;
            result = (int16_t)MOX::class_to_num_satellites[row_index][spectral_class];
        }

        return result;
    }

    static std::optional<s_planet_data> Generate_Planet_Record(game::s_game_state& state, const s_star_data& star, int climate_age, bool& companion_star) {
        s_planet_data planet{};
        int16_t orbit_res = Generate_Orbit(state, star);
        int8_t orbit = (int8_t)orbit_res;
        int16_t type = Generate_Satellite_Type_For(state, &star, game::NO_STAR, orbit, companion_star);

        if (type == MAPGEN_SATELLITE_ASTEROID || type == MAPGEN_SATELLITE_GAS_GIANT || type == MAPGEN_SATELLITE_PLANET) {
            planet.orbit = orbit;
            planet.planet_type = (int8_t)type;

            Generate_Satellite(state, planet, star, climate_age, false, companion_star);
            return planet;
        }
        return std::nullopt;
    }

    void Planet_Generation(game::s_game_state& state, game::id_star star_id) {
        bool companion_star = false;
        Planet_Generation(state, star_id, state.rules.galaxy_age, companion_star);
    }

    void Planet_Generation(game::s_game_state& state, game::id_star star_id, int climate_age, bool& companion_star) {
        const auto entry = state.stars.find(star_id);
        if (entry == state.stars.end()) return;
        auto& star = entry->second;
        if (const auto planet = Generate_Planet_Record(state, star, climate_age, companion_star)) {
            const auto id = game::Create_Planet(state, *planet);
            if (!id) return;
            star.orbit_planet_ids[planet->orbit] = *id;
        }
    }

    void Populate_Planetary_System(game::s_game& owner, int16_t row, s_generation_rolls& rolls,
        int climate_age, bool allow_monster_specials) {
        auto& state = owner.world;
        const auto key = game::Star_Key_At_Row(state, row);
        auto& star = state.stars.at(key);
        star.owner = game::NO_OWNER;
        const auto size = RUSS::Get_Weighted_Choice_Char(state, star_visual_size_weight, 3);
        star.size = static_cast<int8_t>(size >= 0 ? size : 1);
        star.pict_type = static_cast<int8_t>(game_random::Random(state, 3) - 1);
        std::ranges::fill(star.orbit_planet_ids, game::NO_PLANET);
        rolls.companion_star = false;
        if (star.spectral_class < STAR_CLASS_BLACK_HOLE) {
            const auto count = Generate_Number_Of_Satellites(state, star);
            for (int16_t i = 0; i < count; ++i) {
                RUSS::Mox_Update(owner);
                Planet_Generation(state, key, climate_age, rolls.companion_star);
            }
            if (count > 0 && row > 0 && state.stars.at(key).spectral_class != STAR_CLASS_BLACK_HOLE) {
                Generate_Star_Special(state, row, rolls, allow_monster_specials);
            }
        }
        state.stars.at(key).wormhole_star_id = game::NO_STAR;
    }

    namespace {

        bool Valid_Generated_Map(const game::s_game_state& state) {
            if (state.planets.size() > MAX_PLANETS || state.stars.size() > MAX_STARS || state.player_count < 0 ||
                state.player_count > MAX_PLAYERS) {
                return false;
            }
            for (int16_t star_idx = 0; star_idx < std::ssize(state.star_order);
                 ++star_idx) {
                const auto star_id_ = state.star_order[star_idx];
                const s_star_data& star = state.stars.at(star_id_);
                if (star.system_special < SYSTEM_SPECIAL_NO_SPECIAL ||
                    star.system_special >= SYSTEM_SPECIAL_COUNT) {
                    return false;
                }
                for (int16_t orbit = 0; orbit < 5; ++orbit) {
                    const auto id = star.orbit_planet_ids[orbit];
                    if (id == game::NO_PLANET) continue;
                    const auto it = state.planets.find(id);
                    if (it == state.planets.end() || game::Star_Row(state, it->second.star_id) != star_idx || it->second.orbit != orbit) {
                        return false;
                    }
                }
            }
            for (const auto& [id, planet] : state.planets) {
                if (game::Star_Row(state, planet.star_id) < 0 ||
                    game::Star_Row(state, planet.star_id) >= std::ssize(state.stars) || planet.orbit < 0 ||
                    planet.orbit >= 5 ||
                    state.stars.at(planet.star_id).orbit_planet_ids[planet.orbit] != id ||
                    planet.planet_type < PLANET_TYPE_ASTEROID ||
                    planet.planet_type > PLANET_TYPE_PLANET ||
                    planet.size < PLANET_SIZE_TINY ||
                    planet.size >= PLANET_SIZE_COUNT ||
                    planet.gravity_class < PLANET_GRAVITY_LOW_G ||
                    planet.gravity_class >= PLANET_GRAVITY_COUNT ||
                    planet.climate < PLANET_CLIMATE_TOXIC ||
                    planet.climate >= PLANET_CLIMATE_COUNT ||
                    planet.mineral_class < MINERAL_RESOURCE_ULTRA_POOR ||
                    planet.mineral_class >= MINERAL_RESOURCE_COUNT ||
                    planet.planet_special < SYSTEM_SPECIAL_NO_SPECIAL ||
                    planet.planet_special >= SYSTEM_SPECIAL_COUNT) {
                    return false;
                }
                if (planet.planet_special != SYSTEM_SPECIAL_NO_SPECIAL &&
                    state.stars.at(planet.star_id).system_special !=
                        planet.planet_special) {
                    return false;
                }
            }
            for (int16_t player_idx = 0; player_idx < state.player_count;
                 ++player_idx) {
                const auto home = state.players[player_idx].home_planet_id;
                if (!state.planets.contains(home)) {
                    return false;
                }
            }
            return true;
        }

        bool Valid_Galaxy_Candidate(game::s_game_state& state) {
            const auto& geometry = state.geometry;
            if (!Valid_Generated_Map(state) ||
                state.colonies.size() > MAX_COLONIES || state.ship_slots.size() > MAX_SHIPS ||
                geometry.nebula_count > MAX_NEBULAS) {
                return false;
            }
            for (const auto& [star_id, star] : state.stars) {
                const auto exit = state.stars.find(star.wormhole_star_id);
                if (star.x < 0 || star.x >= geometry.max_x || star.y < 0 ||
                    star.y >= geometry.max_y ||
                    star.spectral_class < STAR_CLASS_B ||
                    star.spectral_class > STAR_CLASS_BLACK_HOLE ||
                    factions::Legacy_Code(star.owner) < -1 || factions::Legacy_Code(star.owner) >= state.player_count ||
                    star.wormhole_star_id == star.id ||
                    (star.wormhole_star_id != game::NO_STAR &&
                        (exit == state.stars.end() || exit->second.wormhole_star_id != star.id))) {
                    return false;
                }
            }
            // The star's displayed owner depends on the viewer, unlike the colony's owner.
            for (int16_t player_idx = 0; player_idx < state.player_count;
                 ++player_idx) {
                const auto home = state.players[player_idx].home_planet_id;
                const auto home_planet = state.planets.find(home);
                if (home_planet == state.planets.end()) return false;
                const auto& planet = home_planet->second;
                if (planet.planet_type != PLANET_TYPE_PLANET ||
                    !state.colonies.contains(planet.colony_id) ||
                    state.colonies.at(planet.colony_id).planet_id != home ||
                    legacy_world::Encode_Player_Slot(state.colonies.at(planet.colony_id).owner) != player_idx) {
                    return false;
                }
            }
            for (const auto& [colony_id, colony] : state.colonies) {
                const auto it = state.planets.find(colony.planet_id);
                if (it == state.planets.end() || it->second.colony_id != colony_id ||
                    legacy_world::Encode_Player_Slot(colony.owner) < 0 || legacy_world::Encode_Player_Slot(colony.owner) >= state.player_count) {
                    return false;
                }
            }
            for (const auto& [id, planet] : state.planets) {
                const auto colony_id = planet.colony_id;
                if (colony_id != game::NO_COLONY &&
                    (!state.colonies.contains(colony_id) || state.colonies.at(colony_id).planet_id != id)) {
                    return false;
                }
            }
            for (int16_t ship_idx = 0; ship_idx < static_cast<int16_t>(state.ship_slots.size());
                 ++ship_idx) {
                if (state.ship_slots[ship_idx] == ::game::NO_SHIP) continue;
                const s_ship_data& ship = ship_slots::At(state, ship_idx);
                const auto orbit = game::Ship_Orbit_Row(state, ship.position);
                if (ship.position.kind != game::e_ship_location::at_star ||
                    orbit >= std::ssize(state.stars) ||
                    (ship.status == 0 && orbit < 0) ||
                    (ship.prior_jump_gate_destination != game::NO_STAR &&
                        !state.stars.contains(ship.prior_jump_gate_destination))) {
                    return false;
                }
                if (ship.officer_id != game::NO_LEADER && ship.officer_id.id >= MAX_LEADERS) {
                    return false;
                }
            }
            for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS;
                 ++leader_idx) {
                const auto& leader = state.leaders.at(leader_idx);
                const auto star = state.stars.find(leader.star_location);
                if (leader.status == 5 &&
                    (star == state.stars.end() || star->second.system_special != SYSTEM_SPECIAL_MAROONED_HERO)) {
                    return false;
                }
                if (leader.status == 1 &&
                    leader.type == LEADER_TYPE_COLONY &&
                    (star == state.stars.end() || leader.employer.id >= MAX_PLAYERS ||
                        leader.employer.id >= state.player_count || star->second.officer_id[leader.employer.id] != leader.id)) {
                    return false;
                }
                if (leader.status == 1 && leader.type == LEADER_TYPE_SHIP) {
                    const auto* ship = game::Find_Leader_Ship(state, leader);
                    if (!ship || ship->officer_id != leader.id) return false;
                }
            }
            for (const auto star_id : state.star_order) {
                if (state.stars.at(star_id).system_special !=
                    SYSTEM_SPECIAL_MAROONED_HERO) {
                    continue;
                }
                int leader_count = 0;
                for (const auto& leader : state.leaders) {
                    leader_count += leader.status == 5 && leader.star_location == star_id;
                }
                if (leader_count != 1) {
                    return false;
                }
            }
            for (int16_t nebula_idx = 0;
                 nebula_idx < geometry.nebula_count;
                 ++nebula_idx) {
                const s_nebula& nebula = geometry.nebulas[nebula_idx];
                if (nebula.type < 0 || nebula.type >= 12 || nebula.x < 0 ||
                    nebula.x >= geometry.max_x || nebula.y < 0 ||
                    nebula.y >= geometry.max_y) {
                    return false;
                }
            }
            GEO::Initialize_Black_Hole_Blocks(state, 45);
            bool reached[MAX_STARS] = {};
            int16_t pending[MAX_STARS];
            int16_t pending_count = 0;
            int16_t non_black_holes = 0;
            for (int16_t star_idx = 0; star_idx < std::ssize(state.star_order);
                 ++star_idx) {
                const auto star_id = state.star_order[star_idx];
                if (state.stars.at(star_id).spectral_class ==
                    STAR_CLASS_BLACK_HOLE) {
                    continue;
                }
                ++non_black_holes;
                if (pending_count == 0) {
                    reached[star_idx] = true;
                    pending[pending_count++] = star_idx;
                }
            }
            int16_t reached_count = pending_count;
            while (pending_count > 0) {
                const int16_t source = pending[--pending_count];
                for (int16_t destination = 0;
                     destination < std::ssize(state.star_order);
                     ++destination) {
                    const auto destination_id = state.star_order[destination];
                    if (reached[destination] ||
                        state.stars.at(destination_id).spectral_class ==
                            STAR_CLASS_BLACK_HOLE ||
                        struct_::Test_Bit_Field(
                            state.stars.at(game::Star_Key_At_Row(state, source)).black_hole_blocks,
                            destination) ||
                        GEO::Parsecs_Between_Stars(state, source, destination) > 8) {
                        continue;
                    }
                    reached[destination] = true;
                    pending[pending_count++] = destination;
                    ++reached_count;
                }
            }
            return non_black_holes > 0 && reached_count == non_black_holes;
        }

        bool Compact_Galaxy_Candidate(game::s_game_state& state) {
            if (state.stars.size() > MAX_STARS) return false;
            int16_t star_remap[MAX_STARS];
            memset(star_remap, 0xff, sizeof(star_remap));

            int16_t next_star = 0;
            for (int16_t star_id = 0; star_id < std::ssize(state.star_order);
                 ++star_id) {
                const auto star_id_ = state.star_order[star_id];
                auto& star_record = state.stars.at(star_id_);
                if (star_record.spectral_class < STAR_CLASS_B ||
                    star_record.spectral_class >
                        STAR_CLASS_BLACK_HOLE) {
                    continue;
                }
                star_remap[star_id] = next_star;
                ++next_star;
            }

            std::erase_if(state.planets, [&](const auto& entry) {
                const auto star = game::Star_Row(state, entry.second.star_id);
                return star < 0 || star >= MAX_STARS || star_remap[star] < 0;
            });
            std::erase_if(state.planet_order, [&](auto id) { return !state.planets.contains(id); });
            for (auto& [id, planet] : state.planets) {
                if (planet.colony_id != game::NO_COLONY && !state.colonies.contains(planet.colony_id)) return false;
            }

            for (int16_t star_id = 0; star_id < std::ssize(state.stars); ++star_id) {
                if (star_remap[star_id] < 0) continue;
                const auto& star = state.stars.at(game::Star_Key_At_Row(state, star_id));
                const auto live_or_none = [&](game::id_star id) {
                    const auto position = game::Star_Row(state, id);
                    return id == game::NO_STAR || (position >= 0 && star_remap[position] >= 0);
                };
                if (!live_or_none(star.wormhole_star_id) || !live_or_none(star.next_wfi_in_list) ||
                    !std::ranges::all_of(star.relocate_ship_to, live_or_none)) return false;
            }
            for (int16_t ship_id = 0; ship_id < static_cast<int16_t>(state.ship_slots.size());
                 ++ship_id) {
                if (state.ship_slots[ship_id] == ::game::NO_SHIP) continue;
                s_ship_data& ship = ship_slots::At(state, ship_id);
                const auto orbit = game::Ship_Orbit_Row(state, ship.position);
                if (orbit >= 0) {
                    if (orbit >= MAX_STARS ||
                        star_remap[orbit] < 0) {
                        return false;
                    }
                    const auto& star = state.stars.at(ship.position.star_id);
                    ship.x = star.x;
                    ship.y = star.y;
                }
                const auto redirect = ship.prior_jump_gate_destination;
                if (redirect != game::NO_STAR) {
                    const auto position = game::Star_Row(state, redirect);
                    if (position < 0 || star_remap[position] < 0) return false;
                }
            }
            for (auto& leader : state.leaders) {
                if (leader.status == 5 ||
                    (leader.status == 1 &&
                        leader.type == LEADER_TYPE_COLONY)) {
                    const auto position = game::Leader_Assignment_Row(state, leader);
                    if (position < 0 || position >= MAX_STARS || star_remap[position] < 0) {
                        return false;
                    }
                    if (leader.star_location == game::NO_STAR) leader.Set_Star_Location(game::Star_Key_At_Row(state, position));
                }
            }
            for (int position = 0; position < std::ssize(state.star_order); ++position) {
                if (star_remap[position] < 0) state.stars.erase(game::Star_Key_At_Row(state, position));
            }
            std::erase_if(state.star_order, [&](auto id) { return !state.stars.contains(id); });
            state.star_order_sorted = std::is_sorted(state.star_order.begin(), state.star_order.end());
            int16_t next_nebula = 0;
            for (int16_t nebula_id = 0;
                 nebula_id < state.geometry.nebula_count;
                 ++nebula_id) {
                if (state.geometry.nebulas[nebula_id].type < 0) {
                    continue;
                }
                if (next_nebula != nebula_id) {
                    state.geometry.nebulas[next_nebula] = state.geometry.nebulas[nebula_id];
                }
                ++next_nebula;
            }
            state.geometry.nebula_count = static_cast<uint8_t>(next_nebula);
            std::fill(state.geometry.nebulas.begin() + next_nebula, state.geometry.nebulas.end(), s_nebula{});
            return true;
        }

        void Refresh_Configured_Planet(const game::s_game_state& state, s_planet_data& planet) {
            const auto& star = state.stars.at(planet.star_id);
            planet.food_per_farmer = MAPGEN::Generate_Food_Per_Farmer(planet, star);
            if ((planet.environmental_alterations & 0x2) != 0) {
                planet.food_per_farmer += COLCALC::food_farmer_bonus.soil_enrichment;
            }
            planet.max_farms = MAPGEN::Generate_Max_Farms(planet, star);
        }

        bool Transform_Generated_Planets(game::s_game_state& state) {
            bool colony_state_changed = false;
            for (const auto id : state.planet_order) {
                auto* planet = &state.planets.at(id);
                auto& star = state.stars.at(planet->star_id);
                const int8_t original_climate = planet->climate;
                const int8_t original_mineral_class = planet->mineral_class;
                const int8_t original_gravity_class = planet->gravity_class;
                const int8_t original_size = planet->size;
                const int8_t original_special = planet->planet_special;

                if (MAPGEN::planet_generation_config.convert_toxic_to_radiated &&
                    planet->climate == PLANET_CLIMATE_TOXIC) {
                    planet->climate = PLANET_CLIMATE_RADIATED;
                }
                if (MAPGEN::planet_generation_config.improve_ultra_poor_minerals &&
                    planet->mineral_class == MINERAL_RESOURCE_ULTRA_POOR) {
                    planet->mineral_class = planet->size == PLANET_SIZE_HUGE ? MINERAL_RESOURCE_POOR : MINERAL_RESOURCE_ABUNDANT;
                }
                if (planet->colony_id == game::NO_COLONY &&
                    MAPGEN::planet_generation_config.normalize_low_gravity &&
                    planet->gravity_class == PLANET_GRAVITY_LOW_G) {
                    planet->gravity_class = PLANET_GRAVITY_NORMAL_G;
                }
                if (planet->colony_id == game::NO_COLONY &&
                    MAPGEN::planet_generation_config.normalize_heavy_gravity &&
                    planet->gravity_class == PLANET_GRAVITY_HEAVY_G) {
                    planet->gravity_class = PLANET_GRAVITY_NORMAL_G;
                }
                if (MAPGEN::planet_generation_config.upgrade_tiny_planets &&
                    planet->size == PLANET_SIZE_TINY) {
                    if (MAPGEN::planet_generation_config.upgrade_small_planets) {
                        planet->size = PLANET_SIZE_MEDIUM;
                    } else {
                        planet->size = (int8_t)game_random::Random(state, PLANET_SIZE_LARGE);
                        if (planet->size == PLANET_SIZE_LARGE &&
                            planet->mineral_class == MINERAL_RESOURCE_RICH) {
                            planet->size = PLANET_SIZE_MEDIUM;
                        }
                    }
                }
                if (MAPGEN::planet_generation_config.upgrade_small_planets &&
                    planet->size == PLANET_SIZE_SMALL) {
                    planet->size = PLANET_SIZE_MEDIUM;
                }
                if (MAPGEN::special_generation_config.replace_splinter_colonies_with_gems &&
                    planet->planet_special == SYSTEM_SPECIAL_SPLINTER_COLONY) {
                    planet->planet_special = SYSTEM_SPECIAL_GEM_DEPOSITS;
                    star.system_special = SYSTEM_SPECIAL_GEM_DEPOSITS;
                }
                if (MAPGEN::special_generation_config.replace_natives_with_gold &&
                    planet->planet_special == SYSTEM_SPECIAL_NATIVES) {
                    planet->planet_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;
                    star.system_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;
                }
                const bool planet_state_changed = planet->climate != original_climate ||
                    planet->mineral_class != original_mineral_class ||
                    planet->gravity_class != original_gravity_class ||
                    planet->size != original_size;
                if (planet_state_changed) {
                    Refresh_Configured_Planet(state, *planet);
                }
                colony_state_changed |= planet->colony_id != game::NO_COLONY &&
                    (planet_state_changed || planet->planet_special != original_special);
            }
            return colony_state_changed;
        }

        void Transform_Marooned_Heroes(game::s_game_state& state) {
            if (MAPGEN::special_generation_config.highlight_marooned_heroes) {
                for (auto& [key, star] : state.stars) {
                    if (star.system_special == SYSTEM_SPECIAL_MAROONED_HERO) {
                        star.spectral_class = STAR_CLASS_DWARF;
                    } else if (star.spectral_class == STAR_CLASS_DWARF) {
                        star.spectral_class = STAR_CLASS_M;
                    }
                }
            }

            if (MAPGEN::special_generation_config.remove_marooned_heroes) {
                for (auto& leader : state.leaders) {
                    const auto star = state.stars.find(leader.star_location);
                    if (leader.status == 5 && star != state.stars.end()) {
                        star->second.system_special = SYSTEM_SPECIAL_PIRATE_CACHE;
                        leader.Clear_Location();
                        leader.status = -1;
                    }
                }
            }
        }

        bool Transform_Monster_Guarded_Planets(game::s_game_state& state) {
            bool colony_state_changed = false;
            for (const auto key : state.ship_slots) {
                if (key == game::NO_SHIP) continue;
                const auto* ship = &state.ships.at(key);
                const auto orbit = game::Ship_Orbit_Row(state, ship->position);
                if (factions::Legacy_Code(ship->owner) < NONPLAYER_SHIP_TYPE_AMOEBA ||
                    factions::Legacy_Code(ship->owner) > NONPLAYER_SHIP_TYPE_HYDRA ||
                    orbit < 0 || orbit >= std::ssize(state.stars)) {
                    continue;
                }
                const auto* star = &state.stars.at(ship->position.star_id);
                for (int orbit = 0; orbit < 5; ++orbit) {
                    const auto it = state.planets.find(star->orbit_planet_ids[orbit]);
                    if (it == state.planets.end()) continue;
                    auto* planet = &it->second;
                    const int8_t original_climate = planet->climate;
                    const int8_t original_mineral_class = planet->mineral_class;
                    const int8_t original_gravity_class = planet->gravity_class;
                    const int8_t original_size = planet->size;
                    if (MAPGEN::monster_generation_config.terraform_guarded_natives &&
                        planet->planet_special == SYSTEM_SPECIAL_NATIVES &&
                        planet->climate < PLANET_CLIMATE_OCEAN) {
                        planet->climate = PLANET_CLIMATE_SWAMP;
                    }
                    if (MAPGEN::monster_generation_config.recalculate_guarded_planet_gravity &&
                        planet->mineral_class >= MINERAL_RESOURCE_RICH) {
                        if ((planet->mineral_class == MINERAL_RESOURCE_ULTRA_RICH &&
                                planet->size >= PLANET_SIZE_MEDIUM) ||
                            (planet->mineral_class == MINERAL_RESOURCE_RICH &&
                                planet->size >= PLANET_SIZE_LARGE)) {
                            planet->gravity_class = PLANET_GRAVITY_HEAVY_G;
                        } else {
                            planet->gravity_class = PLANET_GRAVITY_NORMAL_G;
                        }
                    }
                    if (MAPGEN::monster_generation_config.improve_guarded_planets) {
                        planet->gravity_class = PLANET_GRAVITY_NORMAL_G;
                        if (planet->mineral_class >= MINERAL_RESOURCE_RICH &&
                            planet->climate < PLANET_CLIMATE_TERRAN) {
                            planet->climate = PLANET_CLIMATE_TERRAN;
                        }
                    }
                    const bool planet_state_changed = planet->climate != original_climate ||
                        planet->mineral_class != original_mineral_class ||
                        planet->gravity_class != original_gravity_class ||
                        planet->size != original_size;
                    if (planet_state_changed) {
                        Refresh_Configured_Planet(state, *planet);
                    }
                    colony_state_changed |= planet->colony_id != game::NO_COLONY && planet_state_changed;
                }
            }
            return colony_state_changed;
        }

        void Transform_Home_Systems(game::s_game_state& state) {
            const bool flatten = MAPGEN::home_system_config.normalize_unoccupied_planets ||
                MAPGEN::home_system_config.use_fixed_unoccupied_planets;
            for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
                s_player* player = &state.players[player_idx];
                const auto* home = &state.planets.at(player->home_planet_id);
                const auto* star = &state.stars.at(home->star_id);
                int unoccupied_index = 0;
                for (int orbit = 0; orbit < 5; ++orbit) {
                    const auto it = state.planets.find(star->orbit_planet_ids[orbit]);
                    if (it == state.planets.end()) continue;
                    auto* planet = &it->second;
                    if (planet->colony_id != game::NO_COLONY) continue;
                    const int8_t original_climate = planet->climate;
                    const int8_t original_mineral_class = planet->mineral_class;
                    const int8_t original_gravity_class = planet->gravity_class;
                    const int8_t original_size = planet->size;

                    const int8_t normal_gravity = home->gravity_class == PLANET_GRAVITY_LOW_G ? PLANET_GRAVITY_LOW_G : PLANET_GRAVITY_NORMAL_G;
                    if (flatten) {
                        planet->mineral_class = MINERAL_RESOURCE_ABUNDANT;
                        if (planet->climate < PLANET_CLIMATE_BARREN) {
                            planet->climate = PLANET_CLIMATE_BARREN;
                        }
                    }
                    if (unoccupied_index == 0) {
                        if (flatten) {
                            planet->gravity_class = home->gravity_class;
                            planet->size = PLANET_SIZE_LARGE;
                            if (MAPGEN::home_system_config.use_fixed_unoccupied_planets) {
                                planet->climate = PLANET_CLIMATE_SWAMP;
                            }
                        }
                        if (MAPGEN::home_system_config.minimum_starting_planet_production &&
                            planet->mineral_class < MINERAL_RESOURCE_ABUNDANT) {
                            planet->mineral_class = MINERAL_RESOURCE_ABUNDANT;
                        }
                        if (MAPGEN::home_system_config.ultra_rich_starting_planet) {
                            planet->mineral_class = MINERAL_RESOURCE_ULTRA_RICH;
                            planet->gravity_class = home->gravity_class;
                        } else if (MAPGEN::home_system_config.rich_starting_planet) {
                            planet->mineral_class = MINERAL_RESOURCE_RICH;
                            planet->gravity_class = home->gravity_class;
                        }
                        if (MAPGEN::home_system_config.huge_starting_planet) {
                            planet->size = PLANET_SIZE_HUGE;
                            planet->gravity_class = home->gravity_class;
                        }
                        if (MAPGEN::home_system_config.improve_first_unoccupied_planet ||
                            MAPGEN::home_system_config.make_first_unoccupied_planet_rich) {
                            planet->mineral_class = MINERAL_RESOURCE_RICH;
                        }
                        if (MAPGEN::home_system_config.improve_first_unoccupied_planet ||
                            MAPGEN::home_system_config.make_first_unoccupied_planet_huge) {
                            planet->size = PLANET_SIZE_HUGE;
                        }
                        if (MAPGEN::home_system_config.improve_first_unoccupied_planet) {
                            planet->climate = PLANET_CLIMATE_TERRAN;
                        }
                    } else if (flatten && unoccupied_index == 1) {
                        planet->gravity_class = normal_gravity;
                        planet->size = PLANET_SIZE_LARGE;
                        if (MAPGEN::home_system_config.use_fixed_unoccupied_planets) {
                            planet->climate = PLANET_CLIMATE_ARID;
                        }
                    } else if (flatten && unoccupied_index == 2) {
                        planet->gravity_class = normal_gravity;
                        planet->size = PLANET_SIZE_LARGE;
                        if (MAPGEN::home_system_config.use_fixed_unoccupied_planets) {
                            planet->climate = PLANET_CLIMATE_TUNDRA;
                            planet->mineral_class = MINERAL_RESOURCE_POOR;
                        }
                    } else if (unoccupied_index == 3) {
                        if (flatten) {
                            planet->gravity_class = normal_gravity;
                            planet->size = PLANET_SIZE_MEDIUM;
                            if (MAPGEN::home_system_config.use_fixed_unoccupied_planets) {
                                planet->climate = PLANET_CLIMATE_TERRAN;
                                planet->mineral_class = MINERAL_RESOURCE_POOR;
                            }
                        }
                        if (MAPGEN::home_system_config.improve_fourth_unoccupied_planet) {
                            planet->mineral_class = MINERAL_RESOURCE_POOR;
                            if (player->traits[TRAIT_CREATIVE] ||
                                player->traits[TRAIT_AQUATIC] ||
                                player->traits[TRAIT_ENVIRONMENT_IMMUNE]) {
                                planet->climate = PLANET_CLIMATE_TERRAN;
                                planet->size = PLANET_SIZE_MEDIUM;
                            } else {
                                planet->climate = PLANET_CLIMATE_GAIA;
                                planet->size = PLANET_SIZE_SMALL;
                            }
                        }
                    }
                    const bool planet_state_changed = planet->climate != original_climate ||
                        planet->mineral_class != original_mineral_class ||
                        planet->gravity_class != original_gravity_class ||
                        planet->size != original_size;
                    if (planet_state_changed) {
                        Refresh_Configured_Planet(state, *planet);
                    }
                    ++unoccupied_index;
                }
            }
        }

        bool Transform_Lua_Home_Systems(const game::s_game& owner, game::s_game_state& state, bool* succeeded) {
            *succeeded = false;
            if (!Valid_Generated_Map(state)) {
                exitm::Exit_With_Message(
                    "invalid map before Lua home-system setup");
            }
            auto draft = std::make_unique<game::s_game_state>(state);
            auto& staged = *draft;
            for (int16_t player_idx = 0; player_idx < staged.player_count; ++player_idx) {
                const auto& player = staged.players[player_idx];
                const orion2re::lua::game::s_home_system_generated_event event{
                    player.id,
                    static_cast<int16_t>(game::Star_Row(staged, staged.planets.at(player.home_planet_id).star_id)),
                };
                orion2re::lua::game::Home_System_Generated(owner, staged, &event);
            }
            for (const auto id : staged.planet_order) {
                const orion2re::lua::game::s_planet_generated_event event{id};
                orion2re::lua::game::Planet_Generated(owner, staged, &event);
            }
            if (!Valid_Generated_Map(staged)) {
                exitm::Exit_With_Message("Lua home-system setup produced an invalid map");
            }
            bool colony_state_changed = false;
            for (const auto id : staged.planet_order) {
                s_planet_data& planet = staged.planets.at(id);
                const s_planet_data& original = state.planets.at(id);
                const bool economy_changed =
                    planet.size != original.size ||
                    planet.climate != original.climate ||
                    planet.mineral_class != original.mineral_class ||
                    planet.gravity_class != original.gravity_class ||
                    planet.planet_special != original.planet_special ||
                    staged.stars.at(planet.star_id).system_special != state.stars.at(planet.star_id).system_special;
                Refresh_Configured_Planet(staged, planet);
                colony_state_changed |= planet.colony_id != game::NO_COLONY && economy_changed;
            }
            state = std::move(staged);
            *succeeded = true;
            return colony_state_changed;
        }

        bool Transform_Native_Galaxy(game::s_game_state& state) {
            bool colony_state_changed = Transform_Generated_Planets(state);
            Transform_Marooned_Heroes(state);
            colony_state_changed |= Transform_Monster_Guarded_Planets(state);
            Transform_Home_Systems(state);
            return colony_state_changed;
        }

        void Reveal_Starting_Area(game::s_game_state& state) {
            const uint32_t radius = MAPGEN::starting_reveal_radius;
            if (radius == 0) return;

            const uint32_t radius_sq = radius * radius * 900;
            for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
                const auto home_planet = state.players[player_idx].home_planet_id;
                const s_star_data* home = &state.stars.at(state.planets.at(home_planet).star_id);
                for (auto& [key, star] : state.stars) {
                    const int32_t dx = star.x - home->x;
                    const int32_t dy = star.y - home->y;
                    if ((uint32_t)(dx * dx + dy * dy) <= radius_sq) {
                        star.visited.set_slot(player_idx);
                    }
                }
            }
        }

    } // namespace

    bool Finalize_Configured_New_Game(game::s_game& owner, bool* succeeded, const s_map_generation* generation) {
        auto& world = owner.world;
        bool local_succeeded = false;
        if (succeeded == nullptr) succeeded = &local_succeeded;
        *succeeded = false;
        auto draft = std::make_unique<game::s_game_state>(world);
        auto& staged = *draft;
        bool colony_state_changed = Transform_Native_Galaxy(staged);
        bool lua_succeeded = false;
        colony_state_changed |= Transform_Lua_Home_Systems(owner, staged, &lua_succeeded);
        if (!lua_succeeded) return false;
        world = std::move(staged);
        bool invoked = false;
        std::string diagnostic;
        if (!Apply_Lua_New_Game_Postprocess(owner, &invoked, &diagnostic, generation)) {
            const std::string message =
                "Lua new_game.postprocess failed: " + diagnostic;
            exitm::Exit_With_Message(message.c_str());
        }
        Reveal_Starting_Area(world);
        *succeeded = true;
        return colony_state_changed || invoked;
    }

    static bool Apply_Lua_Galaxy_Changes(game::s_game& owner, bool postprocess,
        bool* invoked, std::string* diagnostic, const s_map_generation* generation) {
        auto& world = owner.world;
        *invoked = false;
        std::string local_diagnostic;
        if (diagnostic == nullptr) diagnostic = &local_diagnostic;
        diagnostic->clear();
        if (!orion2re::lua::game::s_network_new_game_host_scope::Allows_Setup(
                MOX::game_type) ||
            !(postprocess
                    ? orion2re::lua::Has_Active_New_Game_Postprocess(owner)
                    : orion2re::lua::Has_Active_Galaxy_Generator(owner))) {
            return true;
        }

        auto draft = std::make_unique<game::s_game_state>(world);
        auto& candidate_state = *draft;
        for (uint64_t& generation : candidate_state.ship_generations) {
            if (generation == UINT64_MAX) {
                *diagnostic = "galaxy ship identity generation exhausted";
                return false;
            }
            generation = generation == 0 ? 1 : generation + 1;
        }

        namespace identity = orion2re::lua::game::internal;
        identity::s_topology_identity topology{.epoch = identity::Reserve_Topology_Generation()};
        const bool succeeded = postprocess
            ? orion2re::lua::Dispatch_Active_New_Game_Postprocess(owner, invoked, diagnostic, generation, &candidate_state, &topology)
            : orion2re::lua::Dispatch_Active_Galaxy_Generator(owner, invoked, diagnostic, generation, &candidate_state, &topology);
        if (!succeeded) return false;
        if (!*invoked || !Compact_Galaxy_Candidate(candidate_state) || !Valid_Galaxy_Candidate(candidate_state)) {
            if (diagnostic->empty()) {
                *diagnostic = std::string(postprocess
                        ? "new_game.postprocess"
                        : "galaxy_generator") +
                    " produced invalid construction state";
            }
            return false;
        }
        for (auto& [id, planet] : candidate_state.planets) Refresh_Configured_Planet(candidate_state, planet);
        GEO::Initialize_Star_In_Nebula_Info(candidate_state);
        for (uint64_t& generation : candidate_state.ship_generations) {
            if (generation == UINT64_MAX) {
                *diagnostic = "galaxy ship identity generation exhausted";
                return false;
            }
            ++generation;
        }

        world = std::move(candidate_state);
        orion2re::lua::game::Advance_Ship_World();
        identity::Advance_Topology_Generation();
        return true;
    }

    bool Apply_Lua_Galaxy_Generator(game::s_game& owner, std::string* diagnostic, const s_map_generation* generation) {
        bool invoked = false;
        return Apply_Lua_Galaxy_Changes(owner, false, &invoked, diagnostic, generation);
    }

    bool Apply_Lua_New_Game_Postprocess(game::s_game& owner,
        bool* invoked, std::string* diagnostic, const s_map_generation* generation) {
        if (invoked == nullptr) return false;
        return Apply_Lua_Galaxy_Changes(owner, true, invoked, diagnostic, generation);
    }
} // namespace MAPGEN
