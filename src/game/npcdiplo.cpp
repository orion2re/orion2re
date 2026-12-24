#include "pch.h"

namespace npcdiplo {

    void __cdecl Clear_Last_Proposal_Turn(game::id_player player_id_1, game::id_player player_id_2) {
        Clear_Last_Proposal_Turn(game::current_state, player_id_1, player_id_2);
    }

    void Clear_Last_Proposal_Turn(game::s_game_state& state, game::id_player player_id_1, game::id_player player_id_2) {
        auto& first = state.players.at(player_id_1.id);
        auto& second = state.players.at(player_id_2.id);
        first.last_diplomacy_proposal_turn[player_id_2.id] = 0;
        second.last_diplomacy_proposal_turn[player_id_1.id] = 0;
    }

    static void NPC_Diplomacy_Buildup_Penalties(game::s_game_state& state) {
        // Only run every 2 stardates after date 35000
        int32_t date_diff = state.stardate - 35000;
        if (date_diff % 2 != 0) {
            return;
        }

        if (state.player_count <= 0) {
            return;
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& first = state.players[i];
            for (int16_t j = 0; j < state.player_count; ++j) {
                const auto& second = state.players[j];
                if (i == j) {
                    continue;
                }

                // Skip if either player is pursuing "objective" status (e.g., Guardian/Antaran)
                if (first.objectives == PLAYER_OBJECTIVE_HUMAN) {
                    continue;
                }

                if (second.objectives == PLAYER_OBJECTIVE_HUMAN) {
                    continue;
                }

                // Only consider active players with colonies
                if (second.total_colonies <= 0) {
                    continue;
                }

                // Check for non-aggression or alliance treaties
                int8_t treaty_status = second.treaty[i];
                if (treaty_status == 2 || treaty_status == 3) {
                    continue;
                }

                int32_t galaxy_size = Galaxy_Size_For_Classic_Rules_(
                    state.rules.galaxy_size);
                int32_t threshold = galaxy_size * 3 + 3;
                if (threshold >= first.total_colonies) {
                    continue;
                }

                // 25% chance per eligible pair per turn to apply penalty
                if (game_random::Random(state, 4) == 1) {
                    int32_t difficulty_mod =
                        (galaxy_size - state.rules.game_difficulty) + 6;
                    int32_t expansion_excess = threshold - first.total_colonies;

                    // Note: expansion_excess is negative here
                    int32_t base_penalty = (expansion_excess / difficulty_mod) * game_random::Random(state, 4);
                    int16_t relations_change = (int16_t)((base_penalty / 3) * 4);
                    if (first.objectives != PLAYER_OBJECTIVE_HUMAN) {
                        relations_change /= 2;
                    }

                    diplomac::Change_Relations(state, relations_change, first.id, second.id, 8 /* Expansion buildup penalty */, 0, 0);
                }
            }
        }
    }

    static void NPC_Threats(game::s_game_state& state) {
        for (int p1_idx = 0; p1_idx < state.player_count; ++p1_idx) {
            s_player& p1 = state.players[p1_idx];
            if (p1.objectives == PLAYER_OBJECTIVE_HUMAN) {
                continue;
            }

            for (int p2_idx = 0; p2_idx < state.player_count; ++p2_idx) {
                s_player& p2 = state.players[p2_idx];
                if (p2.objectives == PLAYER_OBJECTIVE_HUMAN) {
                    continue;
                }

                int16_t severity = p1.diplomacy_severity[p2_idx];
                if (severity == 0) {
                    continue;
                }

                if (p1.diplomacy_incident[p2_idx] != 0 && severity != 10000) {
                    int8_t increment = 1;

                    // Treaty modifier check: Alliance, Peace, or Trade/Research/Tribute
                    if ((p1.treaty[p2_idx] >= 1 && p1.treaty[p2_idx] <= 3) ||
                        p1.trade_treaty[p2_idx] != 0 ||
                        p1.research_treaty[p2_idx] != 0 ||
                        p1.tribute_treaty[p2_idx] < 0) {
                        increment = 2;
                    }

                    if (severity > 0) {
                        // Positive severity reduces threats over time
                        if ((int16_t)game_random::Random(state, 100) < (severity * 2)) {
                            p1.threats[p2_idx]--;
                            if (p1.threats[p2_idx] < 0) {
                                p1.threats[p2_idx] = 0;
                            }
                            p2.threats[p1_idx] = p1.threats[p2_idx];
                        } else {
                            // Resolve incident if no threat reduction occurred
                            p1.diplomacy_incident[p2_idx] = 0;
                        }
                    } else {
                        // Negative severity (diplomatic insult/attack) increases threats
                        int16_t threat_threshold;
                        if (p1.personality == PLAYER_PERSONALITY_HONORABLE && p1.dishonored_flag[p2_idx] == 1) {
                            threat_threshold = diplodef::personality_threat_modifiers[PLAYER_PERSONALITY_DISHONORED];
                        } else {
                            threat_threshold = diplodef::personality_threat_modifiers[p1.personality];
                        }

                        // Severity is negative, so subtracting it increases the random threshold
                        if ((int16_t)game_random::Random(state, 100) < (threat_threshold - severity * 2) || increment == 2) {
                            p1.threats[p2_idx] += increment;
                            p2.threats[p1_idx] = p1.threats[p2_idx];
                        } else {
                            // Resolve incident if no threat increase occurred
                            p1.diplomacy_incident[p2_idx] = 0;
                        }
                    }
                }
            }
        }
    }

    static void NPC_Declarations_Of_War(game::s_game_state& state) {
        int16_t decision[MAX_PLAYERS];
        int16_t reason[MAX_PLAYERS];
        auto& players = state.players;
        const auto count = state.player_count;
        const auto difficulty = state.rules.game_difficulty;

        for (int i = 0; i < count; ++i) {
            auto& p_source = players[i];

            if (p_source.objectives == PLAYER_OBJECTIVE_HUMAN || p_source.eliminated) {
                continue;
            }

            int16_t flux = EVENTS::Event_Check_Hyperspace_Flux(state);
            if (flux != 0) {
                flux = EVENTS::Event_Check_Hyperspace_Flux(state);
                if (flux != 1 || p_source.traits[TRAIT_TRANS_DIMENSIONAL] != 1) {
                    continue;
                }
            }

            for (int j = 0; j < count; ++j) {
                if (j != i && p_source.treaty[j] >= 4 && p_source.contact[j] == 1) {
                    decision[j] = 3;
                } else {
                    decision[j] = 0;
                }
                reason[j] = 0;
            }

            // Case 1: Ruthless Aggression
            if (p_source.personality == PLAYER_PERSONALITY_ERRATIC) {
                for (int j = 0; j < count; ++j) {
                    const auto& p_target = players[j];
                    if (j != i && decision[j] == 0 && p_source.within_range[j] == 1 &&
                        p_source.peace_duration[j] < 1 && !p_target.eliminated) {
                        if (diplomac::Fleet_Strength_Comparison(state, p_source.id, p_target.id) >= 100 && p_target.objectives != PLAYER_OBJECTIVE_HUMAN) {
                            int roll_limit = (difficulty * difficulty * 2 + 2) * 15;
                            if (game_random::Random(state, roll_limit) == 1) {
                                decision[j] = 1;
                                reason[j] = 20 /* PERSONALITY_AGGRESSION */;
                            }
                        }
                    }
                }
            }

            // Case 2: Opportunistic Attack based on Relations
            for (int j = 0; j < count; ++j) {
                const auto& p_target = players[j];
                if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                    if (p_source.contact[j] == 1 && p_source.within_range[j] == 1 &&
                        p_source.peace_duration[j] < 1 &&
                        decision[j] == 0) {
                        if (diplomac::Fleet_Strength_Comparison(state, p_source.id, p_target.id) >= 100 && state.stardate % count == j) {
                            int threshold = (-5 - p_source.relations[j]) / (difficulty * 2 + 1);
                            if ((int16_t)game_random::Random(state, 100) <= threshold) {
                                decision[j] = 1;
                                reason[j] = 68 /* OPPORTUNISTIC_ATTACK */;
                            }
                        }
                    }
                }
            }

            // Case 3: Failed to Expand
            if (p_source.failed_to_expand == 1) {
                for (int j = 0; j < count; ++j) {
                    const auto& p_target = players[j];
                    if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                        if (p_source.contact[j] == 1 && p_source.within_range[j] == 1 &&
                            p_source.peace_duration[j] < 1 && decision[j] == 0) {
                            if (diplomac::Fleet_Strength_Comparison(state, p_source.id, p_target.id) >= 100) {
                                decision[j] = 1;
                                reason[j] = 113 /* EXPANSION_FAILURE */;
                            }
                        }
                    }
                }
            }

            // Case 4: Food Shortage desperation
            if ((int16_t)game_random::Random(state, 100) < p_source.food_shortage_duration) {
                for (int j = 0; j < count; ++j) {
                    const auto& p_target = players[j];
                    if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                        if (p_source.contact[j] == 1 && p_source.within_range[j] == 1 &&
                            p_source.peace_duration[j] < 1 && decision[j] == 0) {
                            if (diplomac::Fleet_Strength_Comparison(state, p_source.id, p_target.id) >= 100) {
                                decision[j] = 1;
                                reason[j] = 113 /* HUNGER_ATTACK */;
                            }
                        }
                    }
                }
            }

            // Case 5: Revenge for colony losses
            for (int j = 0; j < count; ++j) {
                const auto& p_target = players[j];
                if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                    if (p_source.contact[j] == 1 && p_source.within_range[j] == 1 &&
                        p_source.peace_duration[j] < 1 && decision[j] == 0) {
                        if (p_source.colony_war_losses[j] > 0) {
                            decision[j] = 2;
                            reason[j] = 22 /* REVENGE */;
                        }
                    }
                }
            }

            // Case 6: Suppress declarations against targets already at war with an objective player
            for (int j = 0; j < count; ++j) {
                const auto& p_target = players[j];
                if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                    for (int k = 0; k < count; ++k) {
                        const auto& p_other = players[k];
                        if (k != i && k != j && p_other.objectives == PLAYER_OBJECTIVE_HUMAN && !p_other.eliminated) {
                            if (p_other.treaty[j] >= 4) {
                                decision[j] = 0;
                            }
                        }
                    }
                }
            }

            // Case 7: Detailed personality threshold comparison
            for (int j = 0; j < count; ++j) {
                const auto& p_target = players[j];
                if (j != i && p_target.objectives != PLAYER_OBJECTIVE_HUMAN && !p_target.eliminated) {
                    if (p_source.contact[j] == 1 && p_source.within_range[j] == 1 &&
                        decision[j] == 0 && p_source.peace_duration[j] < 1 &&
                        state.stardate % count == j) {
                        int personality_idx = diplomac::Get_Player_Diplomacy_Personality(state, p_source.id, p_target.id);
                        int threshold = diplodef::personality_relation_modifiers[personality_idx] * 3 +
                            game_random::Random(state, 200) + (difficulty + 5) * 25;

                        int8_t t = p_source.treaty[j];
                        if (t == 1)
                            threshold += 50;
                        else if (t == 2)
                            threshold += 100;
                        else if (t == 3)
                            threshold += 200;

                        if (p_source.trade_treaty[j]) threshold += 50;
                        if (p_source.research_treaty[j]) threshold += 50;
                        if (p_source.tribute_treaty[j] == 1)
                            threshold += 50;
                        else if (p_source.tribute_treaty[j] == 2)
                            threshold += 100;

                        for (int k = 0; k < count; ++k) {
                            const auto& third = players[k];
                            if (k != i && k != j && !third.eliminated &&
                                third.objectives == PLAYER_OBJECTIVE_HUMAN && third.within_range[j] == 1) {
                                int strength = diplomac::Fleet_Strength_Comparison(state, third.id, p_source.id);
                                if (strength > 100) {
                                    threshold -= strength;
                                }
                            }
                        }

                        if (diplomac::Fleet_Strength_Comparison(state, p_source.id, p_target.id) >= threshold) {
                            decision[j] = 1;
                            reason[j] = 23 /* CALCULATED_ATTACK */;
                        }
                    }
                }
            }

            // Case 8: Alliance protection logic (Difficulty >= Average)
            if (difficulty >= GAME_DIFFICULTY_HARD) {
                for (int j = 0; j < count; ++j) {
                    if (j != i && !players[j].eliminated && players[j].objectives != PLAYER_OBJECTIVE_HUMAN) {
                        for (int k = 0; k < count; ++k) {
                            if (k != i && k != j && !players[k].eliminated && players[k].objectives != PLAYER_OBJECTIVE_HUMAN) {
                                if (players[k].treaty[j] >= 4) {
                                    decision[j] = 0;
                                }
                            }
                        }
                    }
                }
            }

            // Execution Loop 1: Immediate/Forced Declarations
            for (int j = 0; j < count; ++j) {
                if (j != i && decision[j] == 2 && p_source.peace_duration[j] < 1) {
                    if (players[j].objectives == PLAYER_OBJECTIVE_HUMAN) {
                        diplomac::Change_Relations(state, -10000, players[j].id, p_source.id, reason[j], 0, 0);
                    }
                    diplomac::Declare_War(state, p_source.id, players[j].id);
                }
            }

            // Execution Loop 2: Randomly pick ONE from potential declarations
            int protective_treaties = 0;
            int potential_targets_count = 0;
            for (int j = 0; j < count; ++j) {
                if (j != i && p_source.peace_duration[j] < 1) {
                    if (p_source.treaty[j] >= 4 || p_source.sneak_attack_planet != game::NO_PLANET) {
                        protective_treaties++;
                    }
                    if (decision[j] == 1) {
                        potential_targets_count++;
                    }
                }
            }

            if (protective_treaties == 0 && potential_targets_count > 0) {
                int target_idx = game_random::Random(state, potential_targets_count);
                for (int j = 0; j < count; ++j) {
                    if (j != i && decision[j] == 1) {
                        if (--target_idx == 0) {
                            if (players[j].objectives == PLAYER_OBJECTIVE_HUMAN) {
                                diplomac::Change_Relations(state, -10000, players[j].id, p_source.id, reason[j], 0, 0);
                            }
                            diplomac::Declare_War(state, p_source.id, players[j].id);
                            break;
                        }
                    }
                }
            }
        }
    }

    static void NPC_Tech_Exchange(game::s_game_state& state, const game::s_tech_grant_context& tech_grant) {
        const auto count = state.player_count;
        if (count <= 0) {
            return;
        }
        const auto may_get = [&](const s_player* player, int16_t app) {
            return COLCALC::Player_May_Get_Tech_App(player, app, state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0);
        };
        const auto grant = [&](s_player* player, int16_t app) {
            // A live design rebuild may change the tactical coordinate between grants.
            COLCALC::Player_Gets_Tech_App(state, player, app,
                &state == &game::current_state ? MOX::Tech_Grant_Context() : tech_grant);
        };

        for (int16_t p1_idx = 0; p1_idx < count; ++p1_idx) {
            s_player* p1 = &state.players[p1_idx];

            if (p1->objectives != PLAYER_OBJECTIVE_HUMAN && p1->traits[TRAIT_REPULSIVE] == 0) {
                if (state.stardate % count == p1_idx) {
                    for (int16_t p2_idx = 0; p2_idx < count; ++p2_idx) {
                        if (p1_idx == p2_idx) continue;

                        s_player* p2 = &state.players[p2_idx];
                        if (p2->objectives != PLAYER_OBJECTIVE_HUMAN && p2->traits[TRAIT_REPULSIVE] == 0 && p1->contact[p2_idx] != 0) {
                            if ((int16_t)game_random::Random(state, 100) < (int)p1->relations[p2_idx] + 50) {
                                if ((int16_t)game_random::Random(state, 4) <= state.rules.game_difficulty) {
                                    int16_t best_tech_for_p1 = -1;
                                    uint32_t max_val_for_p1 = 0;
                                    int16_t best_tech_for_p2 = -1;
                                    uint32_t max_val_for_p2 = 0;

                                    for (int16_t tech_id = 1; tech_id < 204; ++tech_id) {
                                        // P1 offers to P2
                                        if (p1->tech_applications[tech_id] == TECH_RESEARCH_STATUS_RESEARCHED && p2->tech_applications[tech_id] != TECH_RESEARCH_STATUS_RESEARCHED) {
                                            if (may_get(p2, tech_id)) {
                                                int16_t field_id = TECHDATA::technology_applications[tech_id].tech_field_id;
                                                uint32_t cost = TECHDATA::technology_fields[field_id].cost;
                                                if (TECHDATA::technology_applications[tech_id].ai_category == 39) {
                                                    cost *= 1000;
                                                }
                                                if (cost > max_val_for_p2) {
                                                    max_val_for_p2 = cost;
                                                    best_tech_for_p2 = tech_id;
                                                }
                                            }
                                        }

                                        // P2 offers to P1
                                        if (p2->tech_applications[tech_id] == TECH_RESEARCH_STATUS_RESEARCHED && p1->tech_applications[tech_id] != TECH_RESEARCH_STATUS_RESEARCHED) {
                                            if (may_get(p1, tech_id)) {
                                                int16_t field_id = TECHDATA::technology_applications[tech_id].tech_field_id;
                                                uint32_t cost = TECHDATA::technology_fields[field_id].cost;
                                                if (TECHDATA::technology_applications[tech_id].ai_category == 39) {
                                                    cost *= 1000;
                                                }
                                                if (cost > max_val_for_p1) {
                                                    max_val_for_p1 = cost;
                                                    best_tech_for_p1 = tech_id;
                                                }
                                            }
                                        }
                                    }

                                    if (best_tech_for_p1 != -1 && best_tech_for_p2 != -1) {
                                        grant(p1, best_tech_for_p1);
                                        grant(p2, best_tech_for_p2);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    static void NPC_Peace_Negotiations(game::s_game_state& state) {
        for (int16_t i = 0; i < state.player_count; ++i) {
            auto& p_i = state.players[i];

            if (p_i.objectives == PLAYER_OBJECTIVE_HUMAN || p_i.eliminated != 0) {
                continue;
            }

            for (int16_t j = 0; j < state.player_count; ++j) {
                if (i == j) {
                    continue;
                }

                const auto& p_j = state.players[j];

                if (p_j.objectives == PLAYER_OBJECTIVE_HUMAN || p_j.eliminated != 0) {
                    continue;
                }

                // Check if at war (treaty 4 or 5) and in contact
                if ((p_i.treaty[j] == 4 || p_i.treaty[j] == 5) && p_i.contact[j] == 1) {
                    int16_t war_count = 0;
                    for (int16_t k = 0; k < state.player_count; ++k) {
                        const auto& p_k = state.players[k];
                        if (p_k.objectives == PLAYER_OBJECTIVE_HUMAN && p_k.eliminated == 0) {
                            if (i != k && j != k && p_i.treaty[k] >= 4) {
                                war_count++;
                            }
                        }
                    }

                    int threshold = (6 - state.rules.game_difficulty) * 15 - (int)war_count * 20;

                    if (threshold < (int)(uint8_t)p_i.time_since_last_attack[j]) {
                        const auto surrender_to = NPC_Surrender_Check(state, p_i.id);
                        if (surrender_to == game::NO_PLAYER) {
                            diplomac::Declare_Peace(state, p_j.id, p_i.id);
                        } else {
                            COLCALC::Surrender_Empire(state, p_i.id, surrender_to);
                            EVENTS::Event_Surrender(state, p_i.id, surrender_to);
                        }
                    }
                }
            }
        }
    }

    void NPC_Treaty_Hatred(game::s_game_state& state) {
        const auto difficulty = state.rules.game_difficulty;
        if (difficulty < GAME_DIFFICULTY_HARD) {
            return;
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            s_player& p_i = state.players[i];

            if (p_i.objectives == PLAYER_OBJECTIVE_HUMAN) {
                int16_t hatred_score = 0;

                for (int16_t j = 0; j < state.player_count; ++j) {
                    if (j != i && p_i.contact[j]) {
                        if (p_i.treaty[j] == 1 /* Non-aggression treaty */) {
                            hatred_score += 100;
                        } else if (p_i.treaty[j] == 2 /* Alliance treaty */) {
                            hatred_score += 200;
                        }

                        if (p_i.trade_treaty[j] != 0) {
                            hatred_score += 50;
                        }

                        if (p_i.research_treaty[j] != 0) {
                            hatred_score += 50;
                        }
                    }
                }

                // Resistance to jealousy if Xeno Psychology learned
                if (p_i.tech_applications[TECH_APP_XENO_PSYCHOLOGY] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    hatred_score = (int16_t)((hatred_score * 2) / 3);
                }

                // Reduction on Hard difficulty compared to Impossible
                if (difficulty == GAME_DIFFICULTY_HARD) {
                    hatred_score /= 2;
                }

                if (hatred_score > 0) {
                    for (int16_t k = 0; k < state.player_count; ++k) {
                        s_player& p_k = state.players[k];

                        // Check for contact and ensure p_k is not also looking for a diplomatic win 'd'
                        if (p_k.objectives != PLAYER_OBJECTIVE_HUMAN &&
                            p_i.contact[k] &&
                            p_i.treaty[k] == 0 &&
                            p_i.research_treaty[k] == 0 &&
                            p_i.trade_treaty[k] == 0 &&
                            p_k.personality != PLAYER_PERSONALITY_PACIFIST) {
                            // Relationship penalty based on total treaties held by the winner candidate
                            p_i.relations[k] -= (int8_t)(hatred_score / 100);

                            // Probabilistic reduction for the remainder
                            if ((int32_t)game_random::Random(state, 100) <= (hatred_score % 100)) {
                                p_i.relations[k] -= 1;
                            }

                            // Clamp relationship minimum
                            if (p_i.relations[k] < -100) {
                                p_i.relations[k] = -100;
                            }

                            // Mirror relationship changes
                            p_k.relations[i] = p_i.relations[k];
                        }
                    }
                }
            }
        }
    }

    static void Eliminate_NPC_Treaty_Conflicts(game::s_game_state& state) {
        auto& players = state.players;
        for (int16_t i = 0; i < state.player_count; ++i) {
            int16_t k = i + 1;

            if (k >= state.player_count) {
                break;
            }

            if (players[i].objectives != PLAYER_OBJECTIVE_HUMAN) {
                for (int16_t j = k; j < state.player_count; ++j) {
                    if (players[j].objectives != PLAYER_OBJECTIVE_HUMAN) {
                        /*
                         * Break player i's treaties with both empires when their
                         * existing treaty state conflicts with player i's pair of treaties.
                         */
                        if (players[j].treaty[k] >= 4 && players[i].treaty[j] == 2 && players[i].treaty[k] == 2) {
                            diplomac::Break_Treaties(state, players[i].id, players[j].id);
                            diplomac::Break_Treaties(state, players[i].id, players[k].id);
                        }
                    }
                }
            }
        }
    }

    static void Honor_Alliances(game::s_game_state& state, game::id_player player, game::id_player ally) {
        const auto player_idx = player.id;
        const auto ally_idx = ally.id;
        auto& first = state.players[player_idx];
        const auto& second = state.players[ally_idx];
        if (first.treaty[ally_idx] == 2 /* TREATY_ALLIANCE */) {
            for (int16_t i = 0; i < state.player_count; ++i) {
                if (i == player_idx) {
                    continue;
                }

                const auto& enemy = state.players[i];
                if (second.treaty[i] >= 4 /* TREATY_WAR */ && first.treaty[i] < 4 &&
                    first.contact[i] == 1 && first.within_range[i] == 1) {
                    if (enemy.objectives == PLAYER_OBJECTIVE_HUMAN) {
                        diplomac::Change_Relations(state, -10000, enemy.id, player, 19 /* 0x13 */, 0, 0);
                    }

                    first.diplomacy_proposal_war_player[ally_idx] = enemy.id;
                    diplomac::Declare_War(state, player, enemy.id);
                }
            }
        }
    }

    static void NPC_To_NPC_Treaty_Negotiations(game::s_game_state& state) {
        auto& players = state.players;
        const auto count = state.player_count;
        const auto difficulty = state.rules.game_difficulty;
        for (int16_t i = 0; i < count; ++i) {
            s_player& plr_i = players[i];
            if (plr_i.objectives == PLAYER_OBJECTIVE_HUMAN) continue;

            for (int16_t j = 0; j < count; ++j) {
                s_player& plr_j = players[j];

                if (plr_j.objectives == PLAYER_OBJECTIVE_HUMAN) continue;
                if (plr_i.traits[TRAIT_REPULSIVE] != 0) continue;
                if (plr_j.traits[TRAIT_REPULSIVE] != 0) continue;
                if (i == j) continue;

                if (game_random::Random(state, 250 - (40 * difficulty)) != 1) continue;
                if (plr_i.contact[j] != 1) continue;

                if (plr_i.treaty[j] < 4 && plr_i.treaty_modifier[j] > -30) {
                    int32_t score_base = (int32_t)plr_i.relations[j] + (int32_t)plr_i.broken_treaties_modifier[j];

                    if (plr_i.treaty[j] == 1 /* TREATY_PEACE */) score_base += 20;
                    if (plr_i.treaty[j] == 2 /* TREATY_NON_AGGRESSION */) score_base += 40;
                    if (plr_i.trade_treaty[j] != 0) score_base += 10;
                    if (plr_i.trade_treaty[j] != 0) score_base += 10;

                    int32_t common_score = score_base;
                    for (int16_t k = 0; k < count; ++k) {
                        if (k != i && k != j) {
                            if (plr_i.treaty[k] >= 4) common_score += 10;
                            if (plr_j.treaty[k] >= 4) common_score += 20;
                            if (plr_j.threats[k] > 0) common_score += 5;
                        }
                    }

                    int32_t num_player_allies = 0;
                    int32_t num_nonplayer_allies = 0;
                    for (int16_t k = 0; k < count; ++k) {
                        if (k != i && k != j) {
                            if (plr_j.treaty[k] >= 4) {
                                if (players[k].objectives == PLAYER_OBJECTIVE_HUMAN) {
                                    num_player_allies++;
                                } else {
                                    num_nonplayer_allies++;
                                }
                            }
                            if (plr_i.treaty[k] >= 4) {
                                if (players[k].objectives == PLAYER_OBJECTIVE_HUMAN) {
                                    num_player_allies++;
                                } else {
                                    num_nonplayer_allies++;
                                }
                            }
                        }
                    }

                    int32_t alliance_score = common_score +
                        diplodef::personality_relation_modifiers[(uint8_t)plr_j.personality] +
                        diplodef::personality_relation_modifiers[(uint8_t)plr_i.personality] +
                        plr_i.treaty_modifier[j] + game_random::Random(state, 100) + (num_player_allies * 50);

                    if (alliance_score >= 200 && plr_i.treaty[j] == 1 /* TREATY_PEACE */ && num_nonplayer_allies == 0) {
                        diplomac::Start_Treaty(state, plr_i.id, plr_j.id, 2 /* ALLIANCE_TYPE */);
                    } else if (alliance_score >= 100 && plr_i.treaty[j] != 1 && plr_i.treaty[j] != 2) {
                        diplomac::Start_Treaty(state, plr_i.id, plr_j.id, 1 /* PEACE_TYPE */);
                    }

                    int32_t trade_score = common_score +
                        diplodef::personality_relation_modifiers[(uint8_t)plr_j.personality] +
                        plr_i.trade_modifier[j] + game_random::Random(state, 100);

                    if (trade_score >= 111) {
                        if (plr_i.research_treaty[j] == 0) {
                            plr_i.research_treaty[j] = 1;
                            plr_j.research_treaty[i] = 1;
                        }
                    } else if (trade_score > 80) {
                        if (plr_i.trade_treaty[j] == 0) {
                            plr_i.trade_treaty[j] = 1;
                            plr_j.trade_treaty[i] = 1;
                        }
                    }

                    int32_t tribute_score_val = common_score +
                        diplodef::personality_relation_modifiers[(uint8_t)plr_j.personality] +
                        diplodef::personality_relation_modifiers[(uint8_t)plr_i.personality] +
                        plr_i.treaty_modifier[j] + game_random::Random(state, 100);

                    bool is_paying_tribute = false;
                    if (count > 0) {
                        int16_t n = count;
                        do {
                            if (plr_i.tribute_treaty[j] < 0) {
                                is_paying_tribute = true;
                            }
                        } while (--n != 0);
                    }

                    if (tribute_score_val > 150 && !is_paying_tribute) {
                        if (diplomac::Fleet_Strength_Comparison(state, plr_i.id, plr_j.id) < 100) {
                            if (plr_i.bc_produced < plr_j.bc_produced &&
                                (int32_t)game_random::Random(state, 20) <= difficulty + 1) {
                                game_random::Random(state, 4);
                                diplomac::Start_Tribute_Treaty(state, plr_i.id, plr_j.id, 2);

                                int32_t rel_change = game_random::Random(state, 3) + 3;
                                diplomac::Change_Relations(state, (int16_t)rel_change, plr_i.id, plr_j.id, 14 /* TRIBUTE_START */, 0, 0);
                            }
                        }
                    }
                }

                Honor_Alliances(state, plr_i.id, plr_j.id);
                for (int adjustment = 0; adjustment < 3; ++adjustment) {
                    diplomac::Adjust_Diplomat_Modifiers(state, plr_i.id, plr_j.id);
                }
            }
        }

        Eliminate_NPC_Treaty_Conflicts(state);
    }

    void NPC_Diplomacy(game::s_game_state& state, const game::s_tech_grant_context& tech_grant) {
        diplomac::NPC_Sneak_Attacks(state);
        NPC_Diplomacy_Buildup_Penalties(state);
        NPC_Threats(state);
        NPC_To_NPC_Treaty_Negotiations(state);
        NPC_Declarations_Of_War(state);
        NPC_Peace_Negotiations(state);
        NPC_Tech_Exchange(state, tech_grant);
    }

    /**
     * @brief Adjusts the diplomacy proposal rejection value between two players based on personality and acceptance.
     *
     * This function is called when a diplomatic proposal is either accepted or rejected.
     * It modifies the rejection counter which tracks the player's history of rejecting proposals from another player.
     *
     * @param player_idx The index of the player whose personality influences the change.
     * @param other_player_idx The index of the other involved player.
     * @param accepted Whether the proposal was accepted (1) or rejected (0).
     */
    void __cdecl NPC_Proposal_Rejection_Accept(game::id_player player_id, game::id_player other, int8_t accepted) {
        const auto player_idx = player_id.id;
        const auto other_player_idx = other.id;
        s_player* player = &game::current_state.players[player_idx];
        int16_t rejection_val = player->diplomacy_proposal_rejection[other_player_idx];

        if (accepted == 1) {
            if (rejection_val < 0) {
                switch (player->personality) {
                    case PLAYER_PERSONALITY_XENOPHOBIC:
                        rejection_val++;
                        break;
                    case PLAYER_PERSONALITY_RUTHLESS:
                    case PLAYER_PERSONALITY_AGGRESSIVE:
                    case PLAYER_PERSONALITY_ERRATIC:
                    case PLAYER_PERSONALITY_HONORABLE:
                    case PLAYER_PERSONALITY_PACIFIST:
                        rejection_val = 1;
                        break;
                }
            } else {
                rejection_val++;
            }
        } else {
            // Case for rejection (accepted != 1)
            if (rejection_val <= 0) {
                rejection_val--;
            } else {
                switch (player->personality) {
                    case PLAYER_PERSONALITY_XENOPHOBIC:
                        rejection_val = -1;
                        break;
                    case PLAYER_PERSONALITY_RUTHLESS:
                    case PLAYER_PERSONALITY_AGGRESSIVE:
                    case PLAYER_PERSONALITY_ERRATIC:
                        rejection_val /= 2;
                        break;
                    case PLAYER_PERSONALITY_HONORABLE:
                        if (player->dishonored_flag[other_player_idx] == 1) {
                            rejection_val = -1;
                        }
                        break;
                    case PLAYER_PERSONALITY_PACIFIST:
                        rejection_val--;
                        break;
                }
            }
        }

        player->diplomacy_proposal_rejection[other_player_idx] = rejection_val;
        game::current_state.players[other_player_idx].diplomacy_proposal_rejection[player_idx] = rejection_val;
    }

    bool __cdecl NPC_Good_Proposal_Check(game::id_player npc_id, game::id_player player) {
        return NPC_Good_Proposal_Check(game::current_state, npc_id, player);
    }

    bool NPC_Good_Proposal_Check(game::s_game_state& state, game::id_player npc_id, game::id_player player) {
        const auto npc_idx = npc_id.id;
        const auto player_idx = player.id;
        const auto* npc = &state.players[npc_idx];
        const auto* other = &state.players[player_idx];

        // Skip proposal generation while already in a high-conflict treaty state.
        if (npc->treaty[player_idx] >= 4) {
            return false;
        }

        int bonus = COLCALC::Best_Leader_Diplomat_Bonus(state, player);
        int score = bonus / -15;

        score -= diplodef::personality_relation_modifiers[(uint8_t)npc->personality] / 5;
        score -= npc->broken_treaties_modifier[player_idx] / 20;
        score += npc->relations[player_idx] / 20;
        score += -npc->treaty_modifier[player_idx] / 20;
        score += npc->diplomacy_proposal_rejection[player_idx] * 3;
        score += 10 + state.rules.game_difficulty * 4;

        if (other->treaty[npc_idx] == 1 /* TREATY_NON_AGGRESSION */) {
            score -= 4;
        } else if (other->treaty[npc_idx] == 2 /* TREATY_TRADE_AGREEMENT */) {
            score -= 8;
        }

        // Xeno Psychology makes diplomatic proposals slightly more likely.
        if (other->tech_applications[TECH_APP_XENO_PSYCHOLOGY] == TECH_RESEARCH_STATUS_RESEARCHED) {
            score -= 5;
        }

        if (score < 0) {
            score = 0;
        }
        if (score > 40) {
            score = 40;
        }

        int divisor = (score * score) / 50 + 1;
        int threshold = (int)npc->last_diplomacy_proposal_turn[player_idx] / divisor;

        int random_val = game_random::Random(state, 100);

        return random_val <= threshold;
    }

    int __cdecl compare_tech(const void* a, const void* b) {
        return ((const s_npcdiplo_tech*)a)->value - ((const s_npcdiplo_tech*)b)->value;
    }

    int16_t __cdecl Get_Tech_Exchange_Reaction(game::id_player player, game::id_player target, int16_t reaction_bonus_flag) {
        const auto player_idx = player.id;
        const auto target_idx = target.id;
        int32_t rand_val = game_random::Random(150);

        int32_t reaction = game::current_state.players[player_idx].diplomacy_proposal_rejection[target_idx] * 20 + COLCALC::Best_Leader_Diplomat_Bonus(player) + (GAME_DIFFICULTY_HARD - game::current_state.rules.game_difficulty) * 50 + game::current_state.players[player_idx].broken_treaties_modifier[target_idx] + game::current_state.players[player_idx].relations[target_idx];

        if (game::current_state.players[player_idx].traits[TRAIT_CHARISMATIC] != 0) {
            reaction += 50;
        }

        if (game::current_state.players[player_idx].tech_applications[TECH_APP_XENO_PSYCHOLOGY] == TECH_RESEARCH_STATUS_RESEARCHED) {
            reaction += 50;
        }

        int32_t personality_modifier;
        if (game::current_state.players[target_idx].personality == PLAYER_PERSONALITY_HONORABLE && game::current_state.players[target_idx].dishonored_flag[player_idx] == 1) {
            personality_modifier = diplodef::personality_relation_modifiers[PLAYER_PERSONALITY_DISHONORED];
        } else {
            personality_modifier = diplodef::personality_relation_modifiers[game::current_state.players[target_idx].personality];
        }

        reaction += personality_modifier;

        if (reaction_bonus_flag == 1) {
            reaction += 150;
        } else {
            reaction += rand_val + game::current_state.players[player_idx].tech_exchange_modifier[target_idx] - 1;
        }

        if (reaction < 0) {
            return (int16_t)(10000 / (100 - reaction));
        }

        return (int16_t)(reaction + 100);
    }

    void __cdecl NPC_Message_Rejection_Check(game::id_player player, game::id_player target, int16_t* msg_type) {
        const auto player_idx = player.id;
        const auto target_idx = target.id;
        int16_t rejection_val = game::current_state.players[player_idx].diplomacy_proposal_rejection[target_idx];
        if (rejection_val > -4) {
            return;
        }

        if (*msg_type != 0x8a && *msg_type != 0x8b && *msg_type != 0x8c &&
            *msg_type != 0x8d && *msg_type != 0x8e && *msg_type != 0x8f &&
            *msg_type != 0x90 && *msg_type != 0x91 && *msg_type != 0x92 &&
            *msg_type != 0x93 && *msg_type != 0x94 && *msg_type != 0x95 &&
            *msg_type != 0x96 && *msg_type != 0x97 && *msg_type != 0x98 &&
            *msg_type != 0xae) {
            return;
        }

        *msg_type = 0xaf;

        switch (game::current_state.players[player_idx].personality) {
            case PLAYER_PERSONALITY_XENOPHOBIC:
                rejection_val = (int16_t)(game_random::Random(4) - 6);
                break;
            case PLAYER_PERSONALITY_RUTHLESS:
            case PLAYER_PERSONALITY_AGGRESSIVE:
                rejection_val = (int16_t)(-1 - (int32_t)game_random::Random(3));
                break;
            case PLAYER_PERSONALITY_ERRATIC:
                rejection_val = (int16_t)(-(int32_t)game_random::Random(4));
                break;
            case PLAYER_PERSONALITY_HONORABLE:
                if (game::current_state.players[player_idx].dishonored_flag[target_idx] == 1) {
                    rejection_val = (int16_t)(game_random::Random(4) - 6);
                } else {
                    rejection_val = (int16_t)(-(int32_t)game_random::Random(3));
                }
                break;
            case PLAYER_PERSONALITY_PACIFIST:
                rejection_val = (int16_t)(-(int32_t)game_random::Random(3));
                break;
            default:
                break;
        }

        game::current_state.players[player_idx].diplomacy_proposal_rejection[target_idx] = rejection_val;
        game::current_state.players[target_idx].diplomacy_proposal_rejection[player_idx] = rejection_val;
    }

    static int32_t Get_Tech_Exchange_Expectation(game::s_game_state& state, game::id_player player, game::id_player target) {
        const auto player_idx = player.id;
        const auto target_idx = target.id;
        int32_t expectation = game_random::Random(state, 150 /* 0x96 */);

        expectation -= state.rules.game_difficulty * 25;
        expectation += state.players[player_idx].broken_treaties_modifier[target_idx];

        if (state.players[player_idx].traits[TRAIT_CHARISMATIC] != 0) {
            expectation += 50;
        }

        if (state.players[player_idx].tech_applications[TECH_APP_XENO_PSYCHOLOGY] == TECH_RESEARCH_STATUS_RESEARCHED) {
            expectation += 50;
        }

        if (state.players[target_idx].personality == PLAYER_PERSONALITY_HONORABLE && state.players[target_idx].dishonored_flag[player_idx] == 1) {
            expectation += diplodef::personality_relation_modifiers[PLAYER_PERSONALITY_DISHONORED];
        } else {
            expectation += diplodef::personality_relation_modifiers[(uint8_t)state.players[target_idx].personality];
        }

        if (expectation < 0) {
            return 10000 / (100 - expectation);
        }

        return expectation + 100;
    }

    int32_t __cdecl Get_Tech_Exchange_Expectation(game::id_player player, game::id_player target) {
        return Get_Tech_Exchange_Expectation(game::current_state, player, target);
    }

    void __cdecl NPC_Tech_Exchange_Check(game::id_player player, game::id_player target) {
        NPC_Tech_Exchange_Check(game::current_state, player, target);
    }

    void NPC_Tech_Exchange_Check(game::s_game_state& state, game::id_player player, game::id_player target) {
        const auto player_idx = player.id;
        const auto target_player_idx = target.id;
        int16_t available_tech_count = 0;
        uint8_t available_tech_ids[TECH_APP_COUNT];
        int32_t available_tech_values[TECH_APP_COUNT];

        auto& npc = state.players[player_idx];
        if (npc.diplomacy_message[target_player_idx] == '\0' && npc.treaty[target_player_idx] < 4) {
            int32_t expectation = Get_Tech_Exchange_Expectation(state, target, player);
            if (expectation < 10) {
                expectation = 10;
            }

            int32_t num_elements = 0;
            const auto scores = newtech::Competition_Tech_Scores(state, player);
            s_npcdiplo_tech human_tech[TECH_APP_COUNT];

            for (int32_t i = 0; i < 204; ++i) {
                if (state.players[target_player_idx].tech_applications[i] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    int32_t tech_value = newtech::Calc_Tech_Value(state, player, i, scores);
                    if (tech_value * 2 != 0) {
                        human_tech[num_elements].index = i;
                        human_tech[num_elements].value = tech_value * 2;
                        num_elements++;
                    }
                }
            }

            if (num_elements > 0) {
                qsort(human_tech, num_elements, sizeof(s_npcdiplo_tech), reverse_compare_tech);
                int32_t random_pick = game_random::Random(state, (num_elements + 1) / 2);
                uint8_t selected_tech_index = human_tech[random_pick - 1].index;
                int32_t exchange_val = (human_tech[random_pick - 1].value * expectation) / 100;

                Get_Differential_Tech_List(state, target, player, 0, (uint32_t)exchange_val, available_tech_ids, available_tech_values, &available_tech_count, 0);

                if (available_tech_count > 0) {
                    npc.diplomacy_message[target_player_idx] = 101; /* 'e' */
                    npc.diplomacy_proposal_exchange_max_value[target_player_idx] = exchange_val;
                    npc.diplomacy_proposal_exchange_tech[target_player_idx] = selected_tech_index;
                }
            }
        }
    }

    void __cdecl Get_Exchange_Tech_List(game::id_player offerer, game::id_player recipient, int16_t* out_count, uint8_t* out_tech_index, uint8_t* out_human_tech_index) {
        const auto player_a = offerer.id;
        const auto player_b = recipient.id;
        int16_t reaction_modifier = Get_Tech_Exchange_Reaction(offerer, recipient, 0);

        if (reaction_modifier <= 0) {
            *out_count = 0;
            return;
        }

        const auto recipient_scores = newtech::Competition_Tech_Scores(recipient);
        s_npcdiplo_tech human_tech[TECH_APP_COUNT];
        s_npcdiplo_tech target_tech[TECH_APP_COUNT];
        int human_count = 0;

        for (int i = 0; i < 204; i++) {
            if (game::current_state.players[player_a].tech_applications[i] == TECH_RESEARCH_STATUS_RESEARCHED) {
                if (COLCALC::Player_May_Get_Tech_App(&game::current_state.players[player_b], i)) {
                    int32_t val = Tech_Trade_Value(recipient, offerer, i, recipient_scores);
                    if (val != 0) {
                        human_tech[human_count].index = (uint8_t)i;
                        human_tech[human_count].value = val;
                        human_count++;
                    }
                }
            }
        }

        int max_human_tech = 0;
        if (human_count > 0) {
            for (int i = 0; i < human_count; i++) {
                int scaled_val = (human_tech[i].value * reaction_modifier) / 100;
                if (max_human_tech < scaled_val) {
                    max_human_tech = scaled_val;
                }
                human_tech[i].value = scaled_val;
            }
        }

        int target_count = 0;
        const auto offerer_scores = newtech::Competition_Tech_Scores(offerer);

        int max_target_val = (reaction_modifier * max_human_tech) / reaction_modifier;

        for (int i = 0; i < TECH_APP_COUNT; i++) {
            if (game::current_state.players[player_b].tech_applications[i] == TECH_RESEARCH_STATUS_RESEARCHED) {
                if (COLCALC::Player_May_Get_Tech_App(&game::current_state.players[player_a], i)) {
                    int32_t val = Tech_Trade_Value(offerer, recipient, i, offerer_scores);
                    if (val != 0 && val <= max_target_val) {
                        target_tech[target_count].index = (uint8_t)i;
                        target_tech[target_count].value = val;
                        target_count++;
                    }
                }
            }
        }

        if (human_count == 0 || target_count == 0) {
            *out_count = 0;
            return;
        }

        qsort(human_tech, human_count, sizeof(human_tech[0]), compare_tech);
        qsort(target_tech, target_count, sizeof(target_tech[0]), reverse_compare_tech);

        int median_human_tech = human_tech[human_count / 2].value;
        *out_count = 0;

        for (int i = 0; i < target_count; i++) {
            int target_val = target_tech[i].value;

            if (target_val > max_human_tech) {
                out_tech_index[*out_count] = target_tech[i].index;
                out_human_tech_index[*out_count] = 0;
            } else {
                int j = (target_val < median_human_tech) ? 0 : (human_count / 2);
                while (j < human_count) {
                    if (human_tech[j].value >= target_val) {
                        break;
                    }
                    j++;
                }

                if (j < human_count) {
                    out_tech_index[*out_count] = target_tech[i].index;
                    out_human_tech_index[*out_count] = human_tech[j].index;
                } else {
                    out_tech_index[*out_count] = target_tech[i].index;
                    out_human_tech_index[*out_count] = 1;
                }
            }
            (*out_count)++;
        }
    }
} // namespace npcdiplo
