#include "pch.h"

namespace TRADE {
    static int16_t Trade_Agreement_Goal(const game::s_game_state& world, const s_player* player, game::id_player other);
    static int32_t Research_Agreement_Goal(const game::s_game_state& world, const s_player* player, game::id_player other);
    static void Compute_N_Trade_And_Research_Pops(game::s_game_state& world);

    static void Process_Research_Agreement(game::s_game_state& world, s_player* player, game::id_player other) {
        const auto other_player_idx = other.id;
        int32_t goal = Research_Agreement_Goal(world, player, other);
        int16_t current_level = player->current_research_agreement_level[other_player_idx];

        if (current_level < goal) {
            int16_t increment = 0;
            int16_t remainder = goal % 5;

            if (remainder != 0) {
                if ((int16_t)game_random::Random(world, 5) <= remainder) {
                    increment = 1;
                }
            }

            int16_t next_level = (goal / 5) + current_level + increment;

            if (next_level <= goal) {
                current_level = next_level;
            } else {
                current_level = goal;
            }
        } else {
            current_level = goal;
        }

        player->research_agreement_goal[other_player_idx] = goal;
        player->current_research_agreement_level[other_player_idx] = current_level;
    }

    static void Process_Trade_Agreement(game::s_game_state& world, s_player* player, game::id_player other) {
        const auto other_player_idx = other.id;
        int16_t goal = Trade_Agreement_Goal(world, player, other);
        int16_t current_level = player->current_trade_agreement_level[other_player_idx];

        if (current_level < goal) {
            int16_t increment = 0;
            int16_t remainder = goal % 5;

            if (remainder != 0) {
                if ((int16_t)game_random::Random(world, 5) <= remainder) {
                    increment = 1;
                }
            }

            current_level += (goal / 5) + increment;

            if (current_level > goal) {
                current_level = goal;
            }
        } else {
            current_level = goal;
        }

        player->trade_agreement_goal[other_player_idx] = goal;
        player->current_trade_agreement_level[other_player_idx] = current_level;
    }

    void __cdecl Process_Trade_And_Research_Agreements() {
        Process_Trade_And_Research_Agreements(game::current_state);
    }

    void Process_Trade_And_Research_Agreements(game::s_game_state& world) {
        for (int32_t i = 0; i < world.player_count; ++i) {
            s_player* current_player = &world.players[i];

            for (int16_t other_idx = 0; other_idx < world.player_count; ++other_idx) {
                const auto other = world.players[other_idx].id;
                if (current_player->trade_treaty[other_idx] != 0) {
                    Process_Trade_Agreement(world, current_player, other);
                }

                if (current_player->research_treaty[other_idx] != 0) {
                    Process_Research_Agreement(world, current_player, other);
                }
            }
        }

        Compute_N_Trade_And_Research_Pops(world);
    }

    static int16_t Base_Trade_Agreement_Goal(const game::s_game_state& world, const s_player* player, game::id_player other) {
        int16_t other_trade_pops = world.players.at(other.id).n_trade_pops;
        int16_t player_trade_pops = player->n_trade_pops;

        int16_t min_pops = (other_trade_pops < player_trade_pops) ? other_trade_pops : player_trade_pops;
        int16_t goal = min_pops / 2;

        if (EVENTS::Event_Check_Pirate_Activity(world, player->id) != 0 ||
            EVENTS::Event_Check_Pirate_Activity(world, other) != 0) {
            goal /= 2;
        }

        return goal;
    }

    static int32_t Get_Combined_Research_Points(const game::s_game_state& world, const s_player* player, game::id_player other) {
        int16_t other_research_pops = world.players.at(other.id).n_research_pops;
        int16_t player_research_pops = player->n_research_pops;

        int16_t min_research_pops = other_research_pops;
        if (player_research_pops < other_research_pops) {
            min_research_pops = player_research_pops;
        }

        return (int32_t)min_research_pops / 2;
    }

    static int16_t Trade_Agreement_Goal(const game::s_game_state& world, const s_player* player, game::id_player other) {
        int32_t trait_multiplier = 100;
        int16_t base_goal = Base_Trade_Agreement_Goal(world, player, other);

        if (player->traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_DEMOCRACY) {
            trait_multiplier = 150;
        } else if (player->traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_FEDERATION) {
            trait_multiplier = 175;
        }

        if (player->traits[TRAIT_FANTASTIC_TRADERS] != 0) {
            trait_multiplier += 50;
        }

        int16_t max_leader_bonus = 0;

        for (int32_t i = 0; i < MAX_LEADERS; ++i) {
            const auto* leader = &world.leaders.at(i);

            if (leader->employer == player->id &&
                leader->status >= 0 && leader->status < 3) {
                int32_t leader_bonus = 0;
                if (leader->general_skills & LEADER_GENERAL_SKILL_TRADER2) {
                    int16_t level = OFFICER::Owned_Officer_Level(world, static_cast<int16_t>(i));
                    leader_bonus = (level * 3 + 3) * 5;
                } else if (leader->general_skills & LEADER_GENERAL_SKILL_TRADER) {
                    int16_t level = OFFICER::Owned_Officer_Level(world, static_cast<int16_t>(i));
                    leader_bonus = (level * 5 + 5) * 2;
                }

                if (max_leader_bonus < (int16_t)leader_bonus) {
                    max_leader_bonus = (int16_t)leader_bonus;
                }
            }
        }

        return ((int32_t)base_goal * (max_leader_bonus + trait_multiplier)) / 100;
    }

    static int32_t Research_Agreement_Goal(const game::s_game_state& world, const s_player* player, game::id_player other) {
        int32_t combined_points = Get_Combined_Research_Points(world, player, other);
        int16_t truncated_combined_points = (int16_t)combined_points;

        switch (player->traits[TRAIT_CURRENT_GOVERNMENT]) {
            case GOVERNMENT_FEUDAL:
                return (int16_t)((int32_t)truncated_combined_points / 2);
            case GOVERNMENT_CONFEDERATION:
                return (int16_t)(((int32_t)truncated_combined_points * 3) / 4);
            case GOVERNMENT_DEMOCRACY:
                return (int16_t)(((int32_t)truncated_combined_points * 3) / 2);
            case GOVERNMENT_FEDERATION:
                return (int16_t)(((int32_t)truncated_combined_points * 7) / 4);
            default:
                return combined_points;
        }
    }

    static void Compute_N_Trade_And_Research_Pops(game::s_game_state& world) {
        for (int32_t i = 0; i < world.player_count; ++i) {
            world.players[i].n_trade_pops = 0;
            world.players[i].n_research_pops = 0;
        }

        for (const auto& [id, colony] : world.colonies) {

            if (legacy_world::Encode_Player_Slot(colony.owner) != -1) {
                int16_t colony_trade_pops = 0;
                int16_t colony_research_pops = 0;
                uint8_t n_pops = (uint8_t)colony.n_pops;

                for (int32_t j = 0; j < n_pops; ++j) {
                    const auto& pop_unit = colony.pop[j];

                    if (POP::Group_Player(pop_unit) != game::NO_PLAYER) {
                        colony_trade_pops++;
                        colony_research_pops++;
                    } else if (POP::Is_Android(pop_unit) && pop_unit.profession == POP::PROF_SCIENTIST) {
                        colony_research_pops++;
                    }
                }

                world.players[colony.owner.id].n_trade_pops += colony_trade_pops;
                world.players[colony.owner.id].n_research_pops += colony_research_pops;
            }
        }
    }

    void __cdecl Start_Trade_Agreement(s_player* player, game::id_player other) {
        auto& world = game::current_state;
        int16_t base_goal = Base_Trade_Agreement_Goal(world, player, other);
        const auto player_idx = player->id.id;
        const auto other_player_idx = other.id;
        s_player* other_player = &world.players[other_player_idx];

        player->trade_treaty[other_player_idx] = 1;
        player->current_trade_agreement_level[other_player_idx] = -base_goal;
        player->trade_agreement_goal[other_player_idx] = Trade_Agreement_Goal(world, player, other);

        other_player->trade_treaty[player_idx] = 1;
        other_player->current_trade_agreement_level[player_idx] = -base_goal;
        other_player->trade_agreement_goal[player_idx] = Trade_Agreement_Goal(world, other_player, player->id);

        COLCALC::Update_Player_Stats(player);
        COLCALC::Update_Player_Stats(other_player);
    }

    void __cdecl Start_Research_Agreement(s_player* player, game::id_player other) {
        auto& world = game::current_state;
        const auto combined_points = (int16_t)Get_Combined_Research_Points(world, player, other);
        const auto player_idx = player->id.id;
        const auto other_player_idx = other.id;

        player->research_treaty[other_player_idx] = 1;
        player->current_research_agreement_level[other_player_idx] = -combined_points;

        auto* other_player = &world.players[other_player_idx];

        player->research_agreement_goal[other_player_idx] = Research_Agreement_Goal(world, player, other);

        other_player->research_treaty[player_idx] = 1;
        other_player->current_research_agreement_level[player_idx] = -combined_points;

        other_player->research_agreement_goal[player_idx] = Research_Agreement_Goal(world, other_player, player->id);

        COLCALC::Update_Player_Stats(player);
        COLCALC::Update_Player_Stats(other_player);
    }
} // namespace TRADE
