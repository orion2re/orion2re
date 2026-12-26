#include "pch.h"
#include <unordered_set>

namespace ADVCIV {
    struct s_colony_plan {
        std::array<s_adv_civ_player, MAX_PLAYERS> players{};
        std::array<s_parsec, MAX_STARS> distances{};
        std::array<std::unordered_set<game::id_planet>, MAX_PLAYERS> candidate_ids;
        std::map<game::id_planet, game::id_player> selected;
        planned_colony_owners owners;
    };

    game::id_player Planned_Colony_Owner(const planned_colony_owners& owners, game::id_star star) {
        const auto it = owners.find(star);
        return it == owners.end() ? game::NO_PLAYER : it->second;
    }

    static int16_t Proximity_Bonus(const game::s_game_state& state, const s_colony_plan& plan,
        game::id_player player, game::id_star target_star);
    static void Twiddle_Selected_Adv_Civ_Planets(game::s_game_state& state, const s_colony_plan& plan,
        MAPGEN::s_generation_rolls& rolls, bool allow_monster_specials);
    static int8_t Twiddle_Planet(game::s_game_state& state, s_planet_data& planet, uint8_t* upgrade_weights);
    static int16_t Num_Adv_Civ_Planets(const game::s_game_state& state);

    void __cdecl Init_Advanced_Civilization_Fleet(game::id_player) {
        return;
    }

    void __cdecl Assign_Advanced_Civilization_Starting_Ships() {
        for (int16_t i = 0; i < game::current_state.player_count; ++i) {
            Init_Advanced_Civilization_Fleet(game::current_state.players[i].id);
        }
    }

    int __cdecl qsort_planet_worth(const void* left_record, const void* right_record) {
        const auto* left_planet = (const s_adv_civ_player_planet*)left_record;
        const auto* right_planet = (const s_adv_civ_player_planet*)right_record;
        return right_planet->worth - left_planet->worth;
    }

    void Get_Adv_Civ_Planet_Worthiness(game::s_game_state& state, const planned_colony_owners& owners,
        s_planet_data& planet, s_player& player, int16_t base_proximity,
        int32_t* worth, int8_t* has_colony, int16_t* proximity_bonus) {
        *proximity_bonus = 0;
        *worth = 0;
        *has_colony = 0;

        int32_t raw_worth = AIDATA::Uncolonized_Planet_Worth_To_Player(&state, &planet, &player);
        *worth = (int32_t)(raw_worth & 0xFFFF);

        *proximity_bonus = (int16_t)((int32_t)base_proximity * (*worth) / 100);

        if (Planned_Colony_Owner(owners, planet.star_id) == player.id) {
            *worth = (*worth * 67) / 100;
            *has_colony = 1;
        }

        *worth += (int32_t)(*proximity_bonus);
    }

    static void Get_Worth_For_All_Planets(game::s_game_state& state, s_colony_plan& plan) {
        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            auto& player = plan.players[player_idx];

            for (int16_t i = 0; i < player.candidate_planet_count; ++i) {
                s_adv_civ_player_planet& planet = player.planets[i];

                int32_t worth = 0;
                int8_t has_colony = 0;
                int16_t proximity_bonus = 0;

                const auto id = planet.planet_id;
                if (id == game::NO_PLANET) {
                    worth = -1;
                } else if (!plan.selected.contains(id)) {
                    auto& target = state.planets.at(id);
                    auto& empire = state.players[player_idx];
                    Get_Adv_Civ_Planet_Worthiness(state, plan.owners, target, empire,
                        Proximity_Bonus(state, plan, empire.id, target.star_id), &worth, &has_colony, &proximity_bonus);
                }

                planet.worth = worth;
            }

            qsort(player.planets, MAX_PLANETS, sizeof(s_adv_civ_player_planet), qsort_planet_worth);
        }
    }

    static void Build_Adv_Civ_Star_List(game::s_game_state& state, s_colony_plan& plan) {
        int16_t max_dist_so_far = 0;

        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            const auto& player = state.players[player_idx];
            auto& candidates = plan.players[player_idx];
            candidates.candidate_star_count = 0;

            const auto home_slot = game::Star_Slot(state, state.planets.at(player.home_planet_id).star_id);
            for (int16_t star_slot = 1; star_slot < MAX_STARS; ++star_slot) {
                int16_t distance = (int16_t)plan.distances[home_slot].dist[star_slot];
                if (max_dist_so_far < distance) {
                    max_dist_so_far = distance;
                }
            }

            candidates.furthest_star_dist_from_home = max_dist_so_far;

            for (int16_t colony_slot = 1; colony_slot < std::ssize(state.star_order); ++colony_slot) {
                const auto colony_star_id = game::Star_Key_At_Slot(state, colony_slot);
                const auto& colony_star = state.stars.at(colony_star_id);
                if (colony_star.system_special != SYSTEM_SPECIAL_SPACE_MONSTER &&
                    Planned_Colony_Owner(plan.owners, colony_star_id) == player.id) {
                    for (int16_t target_slot = 1; target_slot < std::ssize(state.star_order); ++target_slot) {
                        const auto target_id = game::Star_Key_At_Slot(state, target_slot);
                        int16_t distance = (int16_t)plan.distances[colony_slot].dist[target_slot];
                        if (distance < 10 && state.stars.at(target_id).system_special != SYSTEM_SPECIAL_SPACE_MONSTER) {
                            auto& star_proximity = candidates.stars[target_slot];
                            if (distance <= star_proximity.min_dist_to_colony) {
                                star_proximity.min_dist_to_colony = distance;
                            }
                            star_proximity.star_slot = target_slot;
                        }
                    }
                }
            }
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            Build_Adv_Civ_Planet_List(state, plan.players[i], plan.candidate_ids[i]);
        }
        Get_Worth_For_All_Planets(state, plan);
    }

    void Build_Adv_Civ_Planet_List(const game::s_game_state& state, s_adv_civ_player& player,
        std::unordered_set<game::id_planet>& seen) {
        for (const auto& nearby : player.stars) {
            if (nearby.min_dist_to_colony >= 10 || nearby.star_slot <= 0 || nearby.star_slot >= std::ssize(state.star_order)) continue;
            ++player.candidate_star_count;
            const auto& star = state.stars.at(game::Star_Key_At_Slot(state, nearby.star_slot));
            for (const auto planet_id : star.orbit_planet_ids) {
                const auto it = state.planets.find(planet_id);
                if (it == state.planets.end()) continue;
                const auto& planet = it->second;
                if (planet.planet_type != PLANET_TYPE_PLANET || planet.colony_id != game::NO_COLONY) continue;
                if (!seen.insert(planet_id).second) continue;
                auto& candidate = player.planets[player.candidate_planet_count++];
                candidate = {};
                candidate.planet_id = planet_id;
            }
        }
    }

    /**
     * Returns the next available candidate planet for an advanced-civilization player.
     * Skips planets that exceed the expansion distance limit or share a star with an enemy colony.
     */
    static int16_t Get_Next_Adv_Civ_Planet(const game::s_game_state& state, const s_colony_plan& plan, const s_player& player) {
        const auto& adv_player = plan.players[player.id.id];
        const auto home_slot = game::Star_Slot(state, state.planets.at(player.home_planet_id).star_id);

        int16_t expansion_cutoff = Num_Adv_Civ_Planets(state);

        if (adv_player.settled_planet_count < expansion_cutoff) {
            int16_t total_planet_count = adv_player.candidate_planet_count;

            int32_t dist_calc = ((int32_t)adv_player.furthest_star_dist_from_home * 4) / 10;
            int32_t galaxy_limit = (int32_t)Galaxy_Size_For_Classic_Rules_(
                                       state.rules.galaxy_size) +
                9;
            int16_t max_dist = (int16_t)((dist_calc > galaxy_limit) ? dist_calc : galaxy_limit);

            for (int16_t i = 0; i < total_planet_count; ++i) {
                const auto id = adv_player.planets[i].planet_id;

                if (id != game::NO_PLANET && !plan.selected.contains(id)) {
                    const auto star = state.planets.at(id).star_id;
                    const auto owner = Planned_Colony_Owner(plan.owners, star);

                    if (owner == game::NO_PLAYER || owner == player.id) {
                        const auto slot = game::Star_Slot(state, star);
                        if (slot < 0) continue;
                        int16_t distance = (int16_t)plan.distances[home_slot].dist[slot];
                        if (distance <= max_dist) {
                            return i;
                        }
                    }
                }
            }
        }

        return -1;
    }

    static int16_t Num_Adv_Civ_Planets(const game::s_game_state& state) {
        int32_t stars_half = (int32_t)std::ssize(state.stars) / 2;
        int32_t scaled_stars = (int16_t)stars_half * 10;
        int32_t players = state.player_count;

        int32_t result_val = (scaled_stars / players) + 9;
        return (int16_t)(result_val / 10) - 1;
    }

    static void Build_Parsec_Star_Distances(const game::s_game_state& state, std::array<s_parsec, MAX_STARS>& parsec_distances) {
        for (int16_t i = 0; i < MAX_STARS; ++i) {
            memset(parsec_distances[i].dist, 0xFF, sizeof(parsec_distances[i].dist));

            if (i < std::ssize(state.star_order)) {
                for (int16_t j = 0; j < std::ssize(state.star_order); ++j) {
                    if (i == j) {
                        parsec_distances[i].dist[j] = 0;
                    } else {
                        parsec_distances[i].dist[j] = GEO::Parsecs_Between_Stars(state, i, j);
                    }
                }
            }
        }
    }

    static void Choose_Adv_Civ_Planets(game::s_game_state& state, s_colony_plan& plan) {
        int16_t target_planet_count = Num_Adv_Civ_Planets(state);
        int16_t active_players_count = state.player_count;

        std::array<game::id_player, MAX_PLAYERS> active_player_order;
        active_player_order.fill(game::NO_PLAYER);
        int16_t picked_planet_idx[MAX_PLAYERS];
        int16_t round_active_players_count;

        for (int16_t i = 0; i < MAX_PLAYERS; ++i) {
            picked_planet_idx[i] = -1;
        }
        for (int16_t i = 0; i < state.player_count; ++i) {
            active_player_order[i] = state.players[i].id;
        }

        while (active_players_count > 0) {
            for (int16_t i = 0; i < MAX_PLAYERS; ++i) {
                picked_planet_idx[i] = -1;
            }

            round_active_players_count = active_players_count;

            Build_Adv_Civ_Star_List(state, plan);
            // Match Randomize_List's swap count and RNG order, including empty entries.
            for (int i = 0; i < 3 * MAX_PLAYERS / 2; ++i) {
                const auto first = game_random::Random(state, MAX_PLAYERS) - 1;
                const auto second = game_random::Random(state, MAX_PLAYERS) - 1;
                std::swap(active_player_order[first], active_player_order[second]);
            }

            for (auto& player : active_player_order) {
                if (player == game::NO_PLAYER) continue;

                int16_t candidate_planet_idx = Get_Next_Adv_Civ_Planet(state, plan, state.players[player.id]);
                if (candidate_planet_idx == -1) {
                    active_players_count--;
                    player = game::NO_PLAYER;
                } else {
                    const auto id = plan.players[player.id].planets[candidate_planet_idx].planet_id;
                    picked_planet_idx[player.id] = candidate_planet_idx;
                    plan.selected[id] = player;
                    plan.owners[state.planets.at(id).star_id] = player;
                }
            }

            int16_t round_pick_count = 0;
            for (int16_t i = 0; i < state.player_count; ++i) {
                if (picked_planet_idx[i] != -1) {
                    round_pick_count++;
                }
            }

            if (round_pick_count == round_active_players_count) {
                for (int16_t p = 0; p < state.player_count; ++p) {
                    int16_t candidate_planet_idx = picked_planet_idx[p];
                    if (candidate_planet_idx == -1) continue;

                    auto& plr = plan.players[p];
                    s_adv_civ_player_planet& cand_planet = plr.planets[candidate_planet_idx];

                    plr.settled_planet_count++;
                    cand_planet.worth = -32766;

                    if (plr.candidate_planet_count > 1) {
                        plr.planets[candidate_planet_idx] = plr.planets[plr.candidate_planet_count - 1];
                    }
                    plr.candidate_planet_count--;

                    if (plr.settled_planet_count >= target_planet_count) {
                        const auto retiring = std::ranges::find(active_player_order, state.players[p].id);
                        if (retiring != active_player_order.end()) *retiring = game::NO_PLAYER;
                        active_players_count--;
                    }
                }
            } else {
                for (int16_t i = 0; i < state.player_count; ++i) {
                    int16_t candidate_planet_idx = picked_planet_idx[i];
                    if (candidate_planet_idx >= 0 && candidate_planet_idx < MAX_PLANETS) {
                        plan.selected.erase(plan.players[i].planets[candidate_planet_idx].planet_id);
                    }
                }
                active_players_count = 0;
            }
        }
    }

    static int32_t Get_Players_Planet_Worthiness_Average(game::s_game_state& state, const s_colony_plan& plan, s_player& player) {
        int32_t total_worth = 0;

        for (const auto& [planet_id, owner] : plan.selected) {
            if (owner == player.id) {
                int32_t planet_worth;
                int8_t has_colony_at_star;
                int16_t proximity_bonus;

                auto& planet = state.planets.at(planet_id);
                Get_Adv_Civ_Planet_Worthiness(state, plan.owners, planet, player,
                    Proximity_Bonus(state, plan, player.id, planet.star_id), &planet_worth, &has_colony_at_star, &proximity_bonus);

                total_worth += planet_worth;
            }
        }

        const auto count = plan.players[player.id.id].settled_planet_count;
        return count ? (total_worth * 10) / count : 0;
    }

    void Advanced_Civilization_Colonies(game::s_game_state& state, MAPGEN::s_generation_rolls& rolls,
        bool allow_monster_specials) {
        if (state.player_count <= 0 || state.player_count > MAX_PLAYERS || state.star_order.size() > MAX_STARS ||
            state.planet_order.size() > MAX_PLANETS) return;
        auto plan = std::make_unique<s_colony_plan>();
        for (int16_t p_idx = 0; p_idx < state.player_count; ++p_idx) {
            const auto& player = state.players[p_idx];
            const auto home_id = player.home_planet_id;
            const auto home = state.planets.find(home_id);
            if (home == state.planets.end()) return;
            const auto home_star = home->second.star_id;
            const auto home_slot = game::Star_Slot(state, home_star);
            if (home_slot < 0) return;

            auto& candidates = plan->players[p_idx];
            for (auto& entry : candidates.planets) entry.planet_id = game::NO_PLANET;
            // Preserve the old sort's negative placeholder at the home world's rank.
            const auto home_rank = std::ranges::find(state.planet_order, home_id);
            if (home_rank != state.planet_order.end()) {
                candidates.planets[home_rank - state.planet_order.begin()].worth = -32766;
            }

            for (auto& star : candidates.stars) {
                star.star_slot = -1;
                star.min_dist_to_colony = 9999;
            }

            candidates.stars[home_slot].star_slot = home_slot;
            plan->owners[home_star] = player.id;
        }

        const bool live = &state == &game::current_state;
        const auto service = [&] { if (live) RUSS::Mox_Update(); };
        state.random_seed = state.rules.start_of_game_seed;
        service();
        Build_Parsec_Star_Distances(state, plan->distances);
        service();
        Choose_Adv_Civ_Planets(state, *plan);
        service();
        Twiddle_Selected_Adv_Civ_Planets(state, *plan, rolls,
            live ? MOX2::user_wants_n_space_monsters != 0 : allow_monster_specials);
        service();
        for (const auto& [planet, owner] : plan->selected) {
            ERICNET::Init_Homeworld_Colony2(state, planet, owner, 0);
        }
        service();
    }

    /**
     * Balances weaker advanced-civilization starts against the strongest one.
     * Improves selected planets until each player reaches at least 90% of the best average worth.
     */
    static void Twiddle_Selected_Adv_Civ_Planets(game::s_game_state& state, const s_colony_plan& plan,
        MAPGEN::s_generation_rolls& rolls, bool allow_monster_specials) {
        if (&state == &game::current_state) MAPGEN::MAPGEN_TRACE = 0;
        int16_t player_special_count[MAX_PLAYERS] = {0};
        int32_t max_worthiness = 0;
        int16_t best_player_idx = 0;

        for (int16_t i = 0; i < state.player_count; ++i) {
            int32_t current_worth = Get_Players_Planet_Worthiness_Average(state, plan, state.players[i]);
            if (current_worth > max_worthiness) {
                max_worthiness = current_worth;
                best_player_idx = i;
            }
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            for (const auto& [planet_id, owner] : plan.selected) {
                if (owner == state.players[i].id) {
                    int8_t spec = state.planets.at(planet_id).planet_special;
                    if (spec == SYSTEM_SPECIAL_GEM_DEPOSITS || spec == SYSTEM_SPECIAL_GOLD_DEPOSITS || spec == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) {
                        player_special_count[i]++;
                    }
                }
            }
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            if (i == best_player_idx) continue;

            bool player_satisfied = false;
            for (const auto& [planet_id, owner] : plan.selected) {
                if (player_satisfied) break;
                if (owner == state.players[i].id) {
                    auto& planet = state.planets.at(planet_id);
                    auto& star = state.stars.at(planet.star_id);
                    int8_t generated_special = SYSTEM_SPECIAL_NO_SPECIAL;
                    uint8_t targets[3];
                    targets[0] = (uint8_t)(PLANET_SIZE_HUGE - planet.size);
                    int32_t climate_diff = PLANET_CLIMATE_TERRAN - planet.climate;
                    targets[1] = (climate_diff < 0) ? 0 : (uint8_t)climate_diff;
                    targets[2] = (uint8_t)(MINERAL_RESOURCE_ULTRA_RICH - planet.mineral_class);

                    if (player_special_count[i] < player_special_count[best_player_idx] &&
                        planet.planet_special == SYSTEM_SPECIAL_NO_SPECIAL &&
                        star.system_special == SYSTEM_SPECIAL_NO_SPECIAL) {
                        if (!(state.players[i].home_planet_id == planet_id && state.players[i].traits[TRAIT_ANCIENT_HOME_WORLD] != 0)) {
                            int16_t attempts = 0;
                            do {
                                int16_t unused_special_slot;
                                MAPGEN::Get_A_Planet_Or_Star_Special(state, game::Star_Slot(state, planet.star_id),
                                    &unused_special_slot, &generated_special, 0, 0, rolls, allow_monster_specials);
                                if (generated_special == SYSTEM_SPECIAL_GEM_DEPOSITS || generated_special == SYSTEM_SPECIAL_GOLD_DEPOSITS || generated_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) {
                                    attempts = 100;
                                } else {
                                    generated_special = SYSTEM_SPECIAL_NO_SPECIAL;
                                }
                                attempts++;
                            } while (attempts < 100);
                        }

                        if (generated_special > SYSTEM_SPECIAL_NO_SPECIAL) {
                            planet.planet_special = generated_special;
                            player_special_count[i]++;
                            star.system_special = generated_special;
                        }

                        if (Get_Players_Planet_Worthiness_Average(state, plan, state.players[i]) >= (max_worthiness * 90 / 100)) {
                            player_satisfied = true;
                        }
                    }

                    if (generated_special == SYSTEM_SPECIAL_NO_SPECIAL) {
                        for (int16_t k = 0; k < 6 && !player_satisfied; ++k) {
                            int8_t twiddle_result = Twiddle_Planet(state, planet, targets);
                            if (twiddle_result != 0) {
                                break;
                            }
                            MAPGEN::Set_Secondary_Planet_Data(planet, star);
                            if (Get_Players_Planet_Worthiness_Average(state, plan, state.players[i]) >= (max_worthiness * 90 / 100)) {
                                player_satisfied = true;
                            }
                        }
                    }
                }
            }
        }
    }

    /**
     * Applies one weighted upgrade step to the selected planet.
     * Returns 1 when no further weighted upgrade choice is available.
     */
    static int8_t Twiddle_Planet(game::s_game_state& state, s_planet_data& planet, uint8_t* upgrade_weights) {
        int16_t choice = RUSS::Get_Weighted_Choice_Char(state, upgrade_weights, 3);

        if (choice == -1) {
            return 1;
        }

        if (choice == 0) {
            int32_t new_size = (int32_t)planet.size + 1;
            if (new_size > PLANET_SIZE_HUGE) {
                new_size = PLANET_SIZE_HUGE;
            }
            planet.size = (int8_t)new_size;
            upgrade_weights[0]--;
        } else if (choice == 1) {
            int32_t new_climate = (int32_t)planet.climate + 1;
            if (new_climate > PLANET_CLIMATE_GAIA) {
                new_climate = PLANET_CLIMATE_GAIA;
            }
            planet.climate = (int8_t)new_climate;
            upgrade_weights[1]--;
        } else if (choice == 2) {
            int32_t new_minerals = (int32_t)planet.mineral_class + 1;
            if (new_minerals > MINERAL_RESOURCE_ULTRA_RICH) {
                new_minerals = MINERAL_RESOURCE_ULTRA_RICH;
            }
            planet.mineral_class = (int8_t)new_minerals;
            upgrade_weights[2]--;
        }

        return 0;
    }

    static int16_t Proximity_Bonus(const game::s_game_state& state, const s_colony_plan& plan,
        game::id_player player, game::id_star target_star) {
        int16_t proximity_bonus = 0;
        int16_t i = 0;
        const auto target_slot = game::Star_Slot(state, target_star);
        if (target_slot < 0) return 0;
        const auto num_stars = std::ssize(state.star_order);

        if (num_stars > 0) {
            do {
                const auto colony_slot = plan.players[player.id].stars[i].star_slot;
                const auto colony_star = game::Star_Key_At_Slot(state, colony_slot);

                if (colony_star != game::NO_STAR && Planned_Colony_Owner(plan.owners, colony_star) == player) {
                    const int16_t distance =
                        (int16_t)plan.distances[colony_slot].dist[target_slot];

                    if (distance <= 9) {
                        switch (distance) {
                            case 1:
                            case 2:
                                proximity_bonus = (int16_t)(proximity_bonus + 20);
                                break;

                            case 3:
                            case 4:
                                proximity_bonus = (int16_t)(proximity_bonus + 10);
                                break;

                            case 5:
                                proximity_bonus = (int16_t)(proximity_bonus + 5);
                                break;

                            default:
                                break;
                        }
                    }
                }

                ++i;
            } while (i < num_stars);
        }

        return proximity_bonus;
    }

} // namespace ADVCIV
