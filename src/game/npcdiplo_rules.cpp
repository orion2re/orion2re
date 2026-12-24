#include "pch.h"

namespace npcdiplo {
    uint16_t ai_surrender_delay = 150;

    static int32_t Tech_Trade_Value(const game::s_game_state& state,
        game::id_player recipient,
        game::id_player other,
        int16_t tech_app_idx,
        const newtech::s_competition_scores& scores) {
        const auto* player = &state.players.at(recipient.id);
        if (player->tech_applications[tech_app_idx] == TECH_RESEARCH_STATUS_RESEARCHED ||
            !COLCALC::Player_May_Get_Tech_App(player, tech_app_idx, state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
            return 0;
        }

        int32_t tech_value = newtech::Calc_Tech_Value(state, recipient, tech_app_idx, scores);
        if (tech_value == 0 &&
            player->objectives == PLAYER_OBJECTIVE_HUMAN &&
            state.players.at(other.id).objectives == PLAYER_OBJECTIVE_HUMAN) {
            return 1;
        }

        return tech_value;
    }

    int32_t Tech_Trade_Value(game::id_player recipient, game::id_player other, int16_t tech_app_idx,
        const newtech::s_competition_scores& scores) {
        return Tech_Trade_Value(game::current_state, recipient, other, tech_app_idx, scores);
    }

    int __cdecl reverse_compare_tech(const void* a, const void* b) {
        return ((const s_npcdiplo_tech*)b)->value - ((const s_npcdiplo_tech*)a)->value;
    }

    void __cdecl Get_Differential_Tech_List(
        game::id_player player,
        game::id_player other,
        uint32_t min_tech_value,
        uint32_t max_tech_value,
        uint8_t* tech_list_indices,
        int32_t* tech_list_values,
        int16_t* tech_count,
        int16_t sort_flag,
        newtech::s_competition_scores* prepared_scores) {
        Get_Differential_Tech_List(game::current_state, player, other, min_tech_value, max_tech_value,
            tech_list_indices, tech_list_values, tech_count, sort_flag, prepared_scores);
    }

    void Get_Differential_Tech_List(const game::s_game_state& state, game::id_player player, game::id_player other,
        uint32_t min_tech_value, uint32_t max_tech_value, uint8_t* tech_list_indices, int32_t* tech_list_values,
        int16_t* tech_count, int16_t sort_flag, newtech::s_competition_scores* prepared_scores) {
        *tech_count = 0;

        if (player.id >= MAX_PLAYERS || other.id >= MAX_PLAYERS) return;
        const auto player_idx = player.id;
        const auto other_player_idx = other.id;
        const auto scores = newtech::Competition_Tech_Scores(state, player);
        const auto& recipient = state.players[player_idx];
        if (prepared_scores) *prepared_scores = scores;
        s_npcdiplo_tech human_tech[TECH_APP_COUNT];

        for (int16_t tech_idx = 0; tech_idx < 204; ++tech_idx) {
            if (state.players[other_player_idx].tech_applications[tech_idx] == TECH_RESEARCH_STATUS_RESEARCHED) {
                uint32_t tech_value = Tech_Trade_Value(state, player, other, tech_idx, scores);

                if (tech_idx == TECH_APP_CONFEDERATION && recipient.traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_FEUDAL) {
                    tech_value = 0;
                }
                if (tech_idx == TECH_APP_IMPERIUM && recipient.traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_DICTATORSHIP) {
                    tech_value = 0;
                }
                if (tech_idx == TECH_APP_FEDERATION && recipient.traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_DEMOCRACY) {
                    tech_value = 0;
                }
                if (tech_idx == TECH_APP_GALACTIC_UNIFICATION && recipient.traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_UNIFICATION) {
                    tech_value = 0;
                }

                if (!COLCALC::Player_May_Get_Tech_App(&recipient, tech_idx, state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                    tech_value = 0;
                }

                if (tech_value != 0 && tech_value >= min_tech_value && tech_value <= max_tech_value) {
                    human_tech[*tech_count].index = (uint8_t)tech_idx;
                    human_tech[*tech_count].value = (int32_t)tech_value;
                    *tech_count += 1;
                }
            }
        }

        if (sort_flag == 1 && *tech_count != 0) {
            qsort(human_tech, *tech_count, sizeof(s_npcdiplo_tech), reverse_compare_tech);
        }

        if (*tech_count > 0) {
            for (int16_t i = 0; i < *tech_count; ++i) {
                tech_list_indices[i] = human_tech[i].index;
                tech_list_values[i] = human_tech[i].value;
            }
        }
    }

    game::id_player __cdecl NPC_Surrender_Check(game::id_player player) {
        if (player.id >= MAX_PLAYERS) return game::NO_PLAYER;
        const auto player_idx = player.id;
        s_player* plr = &game::current_state.players[player_idx];

        // Already surrendered
        if (plr->objectives == PLAYER_OBJECTIVE_HUMAN) {
            return game::NO_PLAYER;
        }

        // Too early for surrender
        if ((game::current_state.stardate - 35000) < ai_surrender_delay) {
            return game::NO_PLAYER;
        }

        int32_t max_pop = 1;
        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            if (i != player_idx && !game::current_state.players[i].eliminated) {
                if (max_pop < game::current_state.players[i].total_pop) {
                    max_pop = game::current_state.players[i].total_pop;
                }
            }
        }

        int32_t max_strength = 1;
        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            for (int16_t j = 0; j < (int16_t)game::current_state.player_count; ++j) {
                if (i != player_idx && j != player_idx && i != j) {
                    if (!game::current_state.players[i].eliminated && !game::current_state.players[j].eliminated) {
                        if (max_strength < game::current_state.players[i].total_ship_strength[j]) {
                            max_strength = game::current_state.players[i].total_ship_strength[j];
                        }
                    }
                }
            }
        }

        int32_t contact_count = 0;
        int32_t total_strength_vs_npc = 0;
        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            if (i != player_idx && plr->contact[i] == 1 && !game::current_state.players[i].eliminated) {
                contact_count++;
                total_strength_vs_npc += plr->total_ship_strength[i];
            }
        }

        int32_t avg_strength = 0;
        if (contact_count > 0) {
            avg_strength = total_strength_vs_npc / contact_count;
        }

        int32_t pop_ratio = (plr->total_pop * 100) / max_pop;
        int32_t surrender_prob = 0;
        int32_t strength_ratio = (avg_strength * 100) / max_pop;

        if (pop_ratio < 26 || strength_ratio < 26) {
            surrender_prob = 5;
            if (pop_ratio < 26) {
                surrender_prob = ((26 - pop_ratio) * 5) / 12;
            }
            if (strength_ratio < 26) {
                surrender_prob = ((26 - strength_ratio) * surrender_prob) / 12;
            }
        }

        int32_t total_pop = plr->total_pop;
        if (total_pop < 1) total_pop = 1;

        int16_t losses = 0;
        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            if (i != player_idx) {
                losses += plr->colony_war_losses[i];
            }
        }

        int32_t loss_factor = (int32_t)losses;
        loss_factor = ((loss_factor * loss_factor * 100) / (total_pop + loss_factor)) / (total_pop + loss_factor);

        if (surrender_prob < loss_factor) {
            surrender_prob = loss_factor;
        }

        if ((int32_t)game_random::Random(100) > surrender_prob) {
            return game::NO_PLAYER;
        }

        auto best_target = game::NO_PLAYER;
        int16_t best_pop = 0;

        // Search 1: Pick best contact (max pop) with no war.
        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            if (plr->contact[i] == 1 && i != player_idx && !game::current_state.players[i].eliminated) {
                if (!COLCALC::May_Surrender_Empire(player, game::current_state.players[i].id)) continue;
                if (game::current_state.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) continue;
                if (plr->treaty[i] >= 4 /* NO_WAR */) continue;
                if (best_pop <= game::current_state.players[i].total_pop) {
                    best_target = game::current_state.players[i].id;
                    best_pop = game::current_state.players[i].total_pop;
                }
            }
        }

        if (best_target == game::NO_PLAYER) {
            // Search 2: Pick best contact with minimal pop.
            best_pop = 0;
            for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
                if (plr->contact[i] == 1 && i != player_idx && !game::current_state.players[i].eliminated) {
                    if (game::current_state.players[i].objectives != PLAYER_OBJECTIVE_HUMAN &&
                        COLCALC::May_Surrender_Empire(player, game::current_state.players[i].id)) {
                        if (best_pop > game::current_state.players[i].total_pop) {
                            best_target = game::current_state.players[i].id;
                            best_pop = game::current_state.players[i].total_pop;
                        }
                    }
                }
            }
        }

        if (best_target == game::NO_PLAYER && game::current_state.rules.game_difficulty < GAME_DIFFICULTY_HARD) {
            // Search 3: Low difficulty fallback.
            best_pop = 0;
            for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
                if (plr->contact[i] == 1 && i != player_idx && !game::current_state.players[i].eliminated) {
                    if (COLCALC::May_Surrender_Empire(player, game::current_state.players[i].id) &&
                        plr->treaty[i] < 4 /* NO_WAR */) {
                        if (best_pop > game::current_state.players[i].total_pop) {
                            best_target = game::current_state.players[i].id;
                            best_pop = game::current_state.players[i].total_pop;
                        }
                    }
                }
            }
        }

        if (best_target == game::NO_PLAYER && game::current_state.rules.game_difficulty < GAME_DIFFICULTY_HARD) {
            // Search 4: Final low difficulty fallback (Max Pop)
            best_pop = 0;
            for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
                if (plr->contact[i] == 1 && i != player_idx && !game::current_state.players[i].eliminated) {
                    if (COLCALC::May_Surrender_Empire(player, game::current_state.players[i].id)) {
                        if (best_pop < game::current_state.players[i].total_pop) {
                            best_target = game::current_state.players[i].id;
                            best_pop = game::current_state.players[i].total_pop;
                        }
                    }
                }
            }
        }

        return best_target;
    }
} // namespace npcdiplo
