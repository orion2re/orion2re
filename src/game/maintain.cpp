#include "pch.h"
#include "legacy_ids.h"
#include "msg_queue.h"
#include "ship_ids.h"

namespace maintain {
    enum class e_building_scrap_phase { nonessential, upkeep, all_but_capitol };

    static void Kill_Research_Buildings(game::s_game& owner, s_player* player);
    static void Kill_Buildings(game::s_game& owner, s_player* player, e_building_scrap_phase phase);
    static void Kill_Spy(game::s_game& owner, s_player* player);
    static void Kill_Leaders(game::s_game& owner, s_player* player);

    uint8_t research_building_table[4] = {
        BUILDING_AUTOLAB,
        BUILDING_SUPERCOMPUTER,
        BUILDING_GALACTIC_CYBERNET,
        BUILDING_RESEARCH_LAB};

    /**
     * Determines if a building is processed in the first maintenance phase.
     * Buildings with no maintenance, specific AI groups, or the Capitol are excluded.
     */
    static bool Phase1_Building(int16_t building_idx) {
        if (TECHDATA::buildings[building_idx].maintenance <= 0) {
            return false;
        }

        int16_t tech_app_idx = TECHDATA::buildings[building_idx].tech_app;
        uint8_t ai_group = TECHDATA::technology_applications[tech_app_idx].ai_category;

        if (ai_group == 3 || ai_group == 1) {
            return false;
        }

        return building_idx != BUILDING_CAPITOL;
    }

    void Player_Maintenance(game::s_game& owner, game::id_player player_id) {
        auto& state = owner.world;
        auto* player = &state.players.at(player_id.id);
        if (player->do_not_research) {
            Kill_Research_Buildings(owner, player);
        }

        if ((int32_t)player->surplus_bc + player->bc >= 0) {
            return;
        }

        int32_t worths[MAX_SHIPS];
        memset(worths, 0, sizeof(worths));
        const auto kill_ships = [&](bool at_colony_only, bool restricted_mission, int16_t ship_type) {
            Kill_Ships(owner, player_id, at_colony_only, restricted_mission, ship_type, worths);
        };

        uint8_t eligible_players[MAX_PLAYERS];
        memset(eligible_players, 0, sizeof(eligible_players));

        int32_t player_idx = (int32_t)(player->id.id);
        const int32_t player_count = std::clamp<int32_t>(state.player_count, 0, MAX_PLAYERS);
        int32_t eligible_count = 0;

        for (int32_t i = 0; i < player_count; ++i) {
            if (i != player_idx && player->contact[i]) {
                eligible_players[i] = 1;
                eligible_count++;
            }
        }

        if (eligible_count == 0) {
            for (int32_t i = 0; i < player_count; ++i) {
                if (i != player_idx && !state.players[i].eliminated && state.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    eligible_players[i] = 1;
                    eligible_count++;
                }
            }
        }

        if (eligible_count == 0) {
            for (int32_t i = 0; i < player_count; ++i) {
                if (i != player_idx && !state.players[i].eliminated) {
                    eligible_players[i] = 1;
                    eligible_count++;
                }
            }
        }

        if (eligible_count > 0 && static_cast<int16_t>(state.ship_slots.size()) > 0) {
            for (int16_t j = 0; j < static_cast<int16_t>(state.ship_slots.size()); ++j) {
                if (state.ship_slots[j] == ::game::NO_SHIP) continue;
                const auto& ship = ship_slots::At(state, j);
                if (factions::Legacy_Code(ship.owner) == player_idx && ship.status < 5 && ship.d.ship_type == SHIP_TYPE_COMBAT) {
                    for (int32_t k = 0; k < player_count; ++k) {
                        if (eligible_players[k]) {
                            worths[j] += AIPOWER::Ship_Strength_Vs_Ships(&state, state.rules.strategic_combat_flag,
                                game::Ship_Key_At_Slot(state, j), factions::From_Player(state.players[k].id));
                        }
                    }
                    worths[j] = worths[j] / ((ship.d.size + 1) * eligible_count);
                }
            }
        }

        if (((int32_t)player->command_points * 4) / 3 < (int32_t)player->command_points_used) {
            kill_ships(1, 1, SHIP_TYPE_OUTPOST);
            kill_ships(1, 0, SHIP_TYPE_OUTPOST);
            kill_ships(1, 1, SHIP_TYPE_TRANSPORT);
            kill_ships(1, 1, SHIP_TYPE_COMBAT);
            kill_ships(0, 1, SHIP_TYPE_OUTPOST);
            kill_ships(0, 0, SHIP_TYPE_OUTPOST);
            kill_ships(0, 1, SHIP_TYPE_TRANSPORT);
            kill_ships(0, 1, SHIP_TYPE_COMBAT);
        }

        Kill_Buildings(owner, player, e_building_scrap_phase::nonessential);
        kill_ships(1, 1, SHIP_TYPE_OUTPOST);
        kill_ships(1, 0, SHIP_TYPE_OUTPOST);
        kill_ships(0, 1, SHIP_TYPE_OUTPOST);
        kill_ships(0, 0, SHIP_TYPE_OUTPOST);
        kill_ships(1, 1, SHIP_TYPE_TRANSPORT);
        kill_ships(1, 1, SHIP_TYPE_COMBAT);
        kill_ships(0, 1, SHIP_TYPE_TRANSPORT);
        kill_ships(0, 1, SHIP_TYPE_COMBAT);
        Kill_Buildings(owner, player, e_building_scrap_phase::upkeep);
        kill_ships(1, 0, SHIP_TYPE_TRANSPORT);
        kill_ships(0, 0, SHIP_TYPE_TRANSPORT);
        kill_ships(1, 1, SHIP_TYPE_COLONY);
        kill_ships(0, 1, SHIP_TYPE_COLONY);
        kill_ships(1, 0, SHIP_TYPE_COLONY);
        kill_ships(0, 0, SHIP_TYPE_COLONY);
        Kill_Spy(owner, player);
        kill_ships(1, 0, SHIP_TYPE_COMBAT);
        kill_ships(0, 0, SHIP_TYPE_COMBAT);
        Kill_Leaders(owner, player);
        Kill_Buildings(owner, player, e_building_scrap_phase::all_but_capitol);

    }

    static bool Can_Scrap_Building(int16_t building_idx, e_building_scrap_phase phase) {
        switch (phase) {
            case e_building_scrap_phase::nonessential: return Phase1_Building(building_idx);
            case e_building_scrap_phase::upkeep: return TECHDATA::buildings[building_idx].maintenance > 0;
            case e_building_scrap_phase::all_but_capitol: return building_idx != BUILDING_CAPITOL;
        }
        return false;
    }

    /**
     * @brief Removes research-specific buildings from all colonies of a specific player and provides BC compensation.
     *
     * This function iterates through all colonies belonging to the provided player. It checks for specific
     * research buildings (IDs 6, 30, 19, 35) and removes them if present. The player is compensated with
     * half of the building's cost, and a difficulty-based bonus is applied unless they have reached objective 100.
     * If the colony was currently producing the removed building, its production is reset.
     */
    static void Kill_Research_Buildings(game::s_game& owner, s_player* player) {
        auto& state = owner.world;
        int32_t player_idx = (int32_t)(player->id.id);
        bool any_removed = false;

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;

            if (legacy_world::Encode_Player_Slot(colony->owner) == player_idx) {
                for (int32_t j = 0; j < (int32_t)(sizeof(research_building_table) / sizeof(research_building_table[0])); ++j) {
                    uint8_t building_id = maintain::research_building_table[j];

                    if (colony->buildings[building_id] != 0) {
                        int32_t cost = TECHDATA::buildings[building_id].cost;

                        ERICNET::Remove_Building(state, roster_id, (int16_t)building_id);
                        any_removed = true;

                        int32_t compensation = cost / 2;
                        player->bc += compensation;

                        if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                            player->bc += state.rules.game_difficulty;
                        }
                    }

                    if (colony->producing[0] == building_id) {
                        colony->producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
                    }
                }
            }
        }

        if (any_removed) {
            COLCALC::Do_Player_Colony_Calculations(owner, player->id);
        }
    }

    void Make_Scrap_Ships_Dead(game::s_game_state& state) {
        const auto num_ships = static_cast<int16_t>(state.ship_slots.size());

        SHIPMOVE::Recalculate_All_Moving_Fleets(state);

        for (int16_t i = 0; i < num_ships; ++i) {
            if (state.ship_slots[i] == game::NO_SHIP) continue;
            auto& ship = ship_slots::At(state, i);
            if (ship.status == 7 || ship.status == 8) {
                // A lost fleet did not return arrived captains to the pool.
                if (ship.status == 8) game::Unlink_Arrived_Captain(state, ship);
                SHIPS::Kill_Ship(state, ship);
            }
        }
    }


    /**
     * Reduces the number of spies for a player if they have a negative BC balance (deficit).
     * The spies are removed until the deficit is cleared or all spies are gone.
     */
    static void Kill_Spy(game::s_game& owner, s_player* player) {
        auto& state = owner.world;
        int deficit = (int)player->bc + (int)player->surplus_bc;

        if (deficit < 0) {
            deficit = -deficit;
            for (int i = 0; i < (int)state.player_count; ++i) {
                if (deficit == 0) {
                    break;
                }

                if (state.players[i].eliminated == 0) {
                    const auto target = state.players[i].id;
                    int16_t num_spies = BILL::Get_Their_Spy_Number(state, player->id, target);

                    if (num_spies != 0) {
                        if (deficit < (int)num_spies) {
                            int16_t new_spy_count = num_spies - (int16_t)deficit;
                            BILL::Set_Their_Spy_Number(state, player->id, target, new_spy_count);
                            deficit = 0;
                        } else {
                            deficit -= (int)num_spies;
                            BILL::Set_Their_Spy_Number(state, player->id, target, 0);
                        }
                    }
                }
            }

            COLCALC::Do_Player_Colony_Post_Production(owner, player->id);
        }
    }

    static void Kill_Leaders(game::s_game& owner, s_player* player) {
        auto& state = owner.world;
        bool searched_without_removal = false;
        int32_t balance = (int32_t)player->surplus_bc + player->bc;

        do {
            if (balance >= 0 || searched_without_removal) {
                return;
            }

            searched_without_removal = true;
            for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
                if (player->id != game::NO_PLAYER && state.leaders.at(leader_idx).employer == player->id) {
                    const auto leader = state.leaders.at(leader_idx).id;
                    if (OFFICER::Officer_Maintenance(state, player->id, leader) > 0) {
                        OFFICER::Deassign_Officer(state, leader, true);
                        searched_without_removal = false;
                        COLCALC::Do_Player_Colony_Calculations(owner, player->id);

                        s_MSG msg;
                        memset(&msg, 0, sizeof(msg));
                        msg.msg_type = MSG_TYPE_SCRAP_LEADER;
                        msg.u.scrap_leader.leader_idx = (int8_t)leader_idx;

                        MSG_QUEUE::Add(state, player->id, msg);
                        break;
                    }
                }
            }

            balance = (int32_t)player->surplus_bc + player->bc;
        } while (true);
    }

    static int32_t Building_Worth(const game::s_game_state& state, const s_colony* colony, int16_t building_idx) {
        int32_t worth = TECHDATA::buildings[building_idx].cost;

        switch (building_idx) {
            case BUILDING_ARMOR_BARRACKS:
            case BUILDING_MARINE_BARRACKS: {
                const int32_t owner_player_idx = legacy_world::Encode_Player_Slot(colony->owner);
                const int32_t owner_trait_group = state.players[owner_player_idx].traits[0] / 2;

                if (owner_trait_group >= GOVERNMENT_FEUDAL / 2 && owner_trait_group <= GOVERNMENT_DICTATORSHIP / 2) {
                    if (building_idx == BUILDING_MARINE_BARRACKS) {
                        if (colony->buildings[BUILDING_ARMOR_BARRACKS] == 0) {
                            return worth * 8;
                        }
                    } else {
                        if (colony->buildings[BUILDING_MARINE_BARRACKS] == 0) {
                            return worth * 8;
                        }
                    }
                }
                break;
            }

            case BUILDING_AUTOMATED_FACTORY:
                return worth * 8;

            case BUILDING_DEEP_CORE_MINE:
                return worth * 7;

            case BUILDING_BIOSPHERES:
                return worth * 8;

            case BUILDING_HOLO_SIMULATOR:
            case BUILDING_PLEASURE_DOME: {
                const int32_t owner_player_idx = legacy_world::Encode_Player_Slot(colony->owner);
                const int32_t owner_trait_group = state.players[owner_player_idx].traits[0] / 2;

                if (owner_trait_group != GOVERNMENT_UNIFICATION / 2) {
                    return worth * 7;
                }
                break;
            }

            case BUILDING_HYDROPONIC_FARM:
                return worth * 6;

            case BUILDING_GRAVITY_GENERATOR:
                return worth * 4;

            default:
                break;
        }

        return worth;
    }

    static void Kill_Buildings(game::s_game& owner, s_player* player, e_building_scrap_phase phase) {
        auto& state = owner.world;
        int16_t player_idx = (int16_t)(player->id.id);
        bool no_more_buildings = false;

        while ((player->bc + player->surplus_bc < 0) && !no_more_buildings) {
            int32_t min_worth = 0x7FFF;
            int32_t candidates_count = 0;
            auto best_colony_id = game::NO_COLONY;
            int32_t best_building = 0;

            for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
                s_colony* col = &roster_colony;
                if (legacy_world::Encode_Player_Slot(col->owner) == (int8_t)player_idx) {
                    for (int32_t building_idx = 0; building_idx < (int32_t)(sizeof(col->buildings) / sizeof(col->buildings[0])); ++building_idx) {
                        if (col->buildings[building_idx] != 0 && Can_Scrap_Building((int16_t)building_idx, phase)) {
                            int32_t worth = Building_Worth(state, col, (int16_t)building_idx);
                            if (worth < min_worth) {
                                min_worth = worth;
                                candidates_count = 1;
                                best_colony_id = roster_id;
                                best_building = building_idx;
                            } else if (worth == min_worth) {
                                candidates_count++;
                                if (game_random::Random(state, (uint32_t)candidates_count) == 1) {
                                    best_colony_id = roster_id;
                                    best_building = building_idx;
                                }
                            }
                        }
                    }
                }
            }

            if (best_colony_id == game::NO_COLONY) {
                no_more_buildings = true;
            } else {
                int16_t scrap_value = (int16_t)(TECHDATA::buildings[best_building].cost / 2);
                const auto colony_idx = best_colony_id;

                ERICNET::Remove_Building(state, best_colony_id, (int16_t)best_building);

                player->bc += scrap_value;
                if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                    player->bc += state.rules.game_difficulty;
                }

                COLCALC::Recalculate_Colony_And_Player(owner, colony_idx);

                s_MSG msg;
                memset(&msg, 0, sizeof(msg));
                msg.msg_type = MSG_TYPE_COLONY;
                msg.u.colony.planet_id = state.colonies.at(best_colony_id).planet_id;
                msg.u.colony.subtype = MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED;
                msg.u.colony.c.scrap.building_id = (int16_t)best_building;
                msg.u.colony.c.scrap.refund_bc = scrap_value;

                MSG_QUEUE::Add(state, player->id, msg);
            }
        }
    }
} // namespace maintain
