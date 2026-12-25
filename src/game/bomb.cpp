#include "pch.h"
#include "bomb.h"
#include "mox.h"
#include "events.h"
#include "msg.h"
#include "invasion.h"
#include "colbldg.h"
#include "colcalc.h"
#include "officer.h"

namespace BOMB {

    static int32_t Resolve_Bomb_Hit(game::s_game_state& state, s_colony* colony,
        s_combat_bomb_result* bomb_result, int32_t available_bomb_strength) {
        int32_t target_building_count = 0;
        int8_t target_building_indices[BUILDING_COUNT];
        auto* owner_player = &state.players.at(colony->owner.id);

        for (int32_t building_idx = 0; building_idx < BUILDING_COUNT; ++building_idx) {
            if (colony->buildings[building_idx] != 0 &&
                (capitol_can_be_bombed || building_idx != BUILDING_CAPITOL) &&
                building_idx != BUILDING_BATTLESTATION &&
                building_idx != BUILDING_STAR_BASE &&
                building_idx != BUILDING_STAR_FORTRESS) {
                target_building_indices[target_building_count] = (int8_t)building_idx;
                target_building_count++;
            }
        }

        int32_t total_targets = (int32_t)colony->military[0] + (int32_t)colony->military[1] + target_building_count;
        if (colony->production_spent != 0) {
            total_targets++;
        }

        int32_t result_code = 0;
        if (colony->n_pops == 1) {
            if (total_targets == 0) {
                const auto pop_idx = colony->pop[0].group;
                if (pop_idx >= std::size(colony->pop_roundoff)) return 0;
                if (colony->pop_roundoff[pop_idx] <= 100) {
                    bomb_result->population_killed++;
                    colony->pop_roundoff[pop_idx] = 0;
                    colony->n_pops = 0;

                    if (colony->buildings[BUILDING_CAPITOL] != 0) {
                        ERICNET::Remove_Building(state, bomb_result->colony_id.get(), BUILDING_CAPITOL);
                    }

                    bomb_result->colony_wiped_out = 1;
                    if (bomb_result->attacker.get().code >= 0 && bomb_result->attacker.get().code < MAX_PLAYERS) {
                        owner_player->colony_war_losses[bomb_result->attacker.get().code] += 10;
                    }
                } else {
                    colony->pop_roundoff[pop_idx] -= 100;
                }
                result_code = 1;
                bomb_result->damage_occurred = 1;
            }
        } else {
            total_targets += (uint8_t)colony->n_pops;
        }

        if (result_code == 0) {
            if (total_targets == 0) {
                return 0;
            }

            int32_t hit_val = game_random::Random(state, total_targets);
            int32_t hit_idx = hit_val - 1;

            if (hit_idx < target_building_count) {
                int8_t building_id = target_building_indices[hit_idx];
                ERICNET::Remove_Building(state, bomb_result->colony_id.get(), (int16_t)building_id);
                bomb_result->buildings_destroyed[building_id] = 1;
                bomb_result->damage_occurred = 1;
                if (colony->n_pops == 0 && target_building_count == 1) {
                    bomb_result->colony_wiped_out = 1;
                    if (bomb_result->attacker.get().code >= 0 && bomb_result->attacker.get().code < MAX_PLAYERS) {
                        owner_player->colony_war_losses[bomb_result->attacker.get().code] += 10;
                    }
                }
                return 1;
            }

            hit_idx -= target_building_count;
            if (hit_idx < (int32_t)colony->military[0]) {
                int32_t needed_strength = 1;
                if (owner_player->tech_applications[TECH_APP_POWERED_ARMOR] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    needed_strength = 2;
                }
                if (owner_player->traits[TRAIT_HEAVY_G_WORLD] != 0) {
                    needed_strength++;
                }

                if (available_bomb_strength < needed_strength) {
                    return 0;
                }

                colony->military[0]--;
                bomb_result->damage_occurred = 1;
                bomb_result->infantry_killed++;
                return needed_strength;
            }

            hit_idx -= (int32_t)colony->military[0];
            if (hit_idx < (int32_t)colony->military[1]) {
                int32_t needed_strength = 2;
                if (owner_player->tech_applications[TECH_APP_BATTLEOIDS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    needed_strength = 3;
                }
                if (owner_player->traits[TRAIT_HEAVY_G_WORLD] != 0) {
                    needed_strength++;
                }

                if (available_bomb_strength < needed_strength) {
                    return 0;
                }

                colony->military[1]--;
                bomb_result->damage_occurred = 1;
                bomb_result->tanks_killed++;
                return needed_strength;
            }

            hit_idx -= (int32_t)colony->military[1];
            if (hit_idx < (int32_t)colony->production_spent) {
                bomb_result->production_lost = colony->production_spent;
                colony->production_spent = 0;
            } else {
                bomb_result->population_killed++;
                colony->n_pops--;
                colony->pop[hit_idx] = colony->pop[colony->n_pops];
                if (bomb_result->attacker.get().code >= 0 && bomb_result->attacker.get().code < MAX_PLAYERS) {
                    owner_player->colony_war_losses[bomb_result->attacker.get().code]++;
                }
            }
            result_code = 1;
            bomb_result->damage_occurred = 1;
        }

        return result_code;
    }

    int32_t __cdecl Resolve_Bomb_Hit(s_colony* colony, s_combat_bomb_result* result, int32_t strength) {
        return Resolve_Bomb_Hit(game::current_state, colony, result, strength);
    }

    static void Resolve_Biological_Hit(game::s_game_state& state, s_colony* colony, s_combat_bomb_result* bomb_result) {
        int32_t target_pop_idx = -1;
        int32_t non_android_count = 0;

        for (int32_t pop_slot_idx = 0; pop_slot_idx < (int32_t)(uint8_t)colony->n_pops; ++pop_slot_idx) {
            const auto& pop = colony->pop[pop_slot_idx];
            if (pop.group < std::size(colony->pop_roundoff) && !POP::Is_Android(pop)) {
                non_android_count++;
                if (game_random::Random(state, non_android_count) == 1) {
                    target_pop_idx = pop_slot_idx;
                }
            }
        }

        if (target_pop_idx < 0) {
            return;
        }

        bomb_result->damage_occurred = 1;

        if ((uint8_t)colony->n_pops >= 2) {
            int32_t chance_sum = (int32_t)colony->military[0] + (int32_t)colony->military[1] + (int32_t)(uint8_t)colony->n_pops;
            if (game_random::Random(state, chance_sum) <= (int32_t)(uint8_t)colony->n_pops) {
                bomb_result->population_killed++;
                bomb_result->bio_pop_killed++;

                colony->n_pops--;
                colony->pop[target_pop_idx] = colony->pop[(uint8_t)colony->n_pops];

                if (bomb_result->attacker.get().code >= 0 && bomb_result->attacker.get().code < MAX_PLAYERS) {
                    state.players.at(colony->owner.id).colony_war_losses[bomb_result->attacker.get().code]++;
                }
                return;
            }

            if (colony->military[0] != 0) {
                if ((int32_t)game_random::Random(state, (int32_t)colony->military[1] + (int32_t)colony->military[0]) <= (int32_t)colony->military[0]) {
                    colony->military[0]--;
                    bomb_result->infantry_killed++;
                    return;
                }
            }

            colony->military[1]--;
            bomb_result->tanks_killed++;
            return;
        }

        if (colony->military[0] != 0) {
            if ((int32_t)game_random::Random(state, (int32_t)colony->military[1] + (int32_t)colony->military[0]) <= (int32_t)colony->military[0]) {
                colony->military[0]--;
                bomb_result->infantry_killed++;
                return;
            }
        }

        if (colony->military[1] != 0) {
            colony->military[1]--;
            bomb_result->tanks_killed++;
            return;
        }

        const auto race_idx = colony->pop[target_pop_idx].group;
        if (colony->pop_roundoff[race_idx] <= 100) {
            bomb_result->population_killed++;
            bomb_result->bio_pop_killed++;

            colony->pop_roundoff[race_idx] = 0;
            colony->n_pops = 0;

            bool has_buildings = false;
            for (int32_t building_idx = 0; building_idx < BUILDING_COUNT; ++building_idx) {
                if (colony->buildings[building_idx] != 0) {
                    has_buildings = true;
                    break;
                }
            }

            if (!has_buildings) {
                bomb_result->colony_wiped_out = 1;
                if (bomb_result->attacker.get().code >= 0 && bomb_result->attacker.get().code < MAX_PLAYERS) {
                    state.players.at(colony->owner.id).colony_war_losses[bomb_result->attacker.get().code] += 10;
                }
            }
        } else {
            colony->pop_roundoff[race_idx] -= 100;
        }
    }

    void __cdecl Resolve_Biological_Hit(s_colony* colony, s_combat_bomb_result* result) {
        Resolve_Biological_Hit(game::current_state, colony, result);
    }

    void Apply_Bomb_Hits(game::s_game_state& state, s_combat_bomb_result& result) {
        int32_t bio_hits = result.bio_hits_remaining;
        int32_t bomb_hits = result.bomb_hits_remaining;
        const auto colony_id = result.colony_id.get();
        if (colony_id == game::NO_COLONY) return;
        auto* colony = &state.colonies.at(colony_id);

        while (bio_hits + bomb_hits > 0) {
            if (bio_hits != 0) {
                bio_hits--;
                Resolve_Biological_Hit(state, colony, &result);
            } else {
                int32_t hits_dealt = Resolve_Bomb_Hit(state, colony, &result, bomb_hits);
                if (hits_dealt == 0) {
                    bomb_hits = 0;
                } else {
                    bomb_hits -= hits_dealt;
                    result.total_hits_processed += hits_dealt;
                }
            }
        }
    }

    void __cdecl Apply_Bomb_Hits(s_combat_bomb_result* result) {
        Apply_Bomb_Hits(game::current_state, *result);
    }

    s_combat_bomb_result Apply_Planetary_Impact(game::s_game_state& state, game::id_colony colony_id,
        e_planetary_impact impact) {
        s_combat_bomb_result result{};
        result.attacker = game::NO_OWNER;
        result.colony_id = colony_id;
        result.is_planetary_hit = 1;

        const auto& colony = state.colonies.at(colony_id);
        const int32_t population = static_cast<uint8_t>(colony.n_pops);
        const auto first = game_random::Random(state, impact == e_planetary_impact::earthquake ? 2 : 3);
        const auto second = game_random::Random(state, 3);
        if (impact == e_planetary_impact::industrial_accident) {
            result.bomb_hits_remaining = 1;
            result.is_bio_weapon = 1;
            result.bio_hits_remaining = static_cast<int16_t>((first + second) * population / 10);
        } else {
            const auto buildings = std::ranges::count_if(colony.buildings, [](auto value) { return value != 0; });
            const auto hits = static_cast<int16_t>((first + second) * (buildings + population) / 10);
            result.bomb_hits_remaining = std::max<int16_t>(1, hits);
        }
        Apply_Bomb_Hits(state, result);
        return result;
    }

} // namespace BOMB
