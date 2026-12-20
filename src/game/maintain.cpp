#include "pch.h"
#include "legacy_ids.h"

namespace maintain {
    int32_t (*ship_worths)[MAX_SHIPS];
    uint8_t research_building_table[4] = {
        BUILDING_AUTOLAB,
        BUILDING_SUPERCOMPUTER,
        BUILDING_GALACTIC_CYBERNET,
        BUILDING_RESEARCH_LAB};

    /**
     * Determines if a building is processed in the first maintenance phase.
     * Buildings with no maintenance, specific AI groups, or the Capitol are excluded.
     */
    bool __cdecl Phase1_Building(int16_t building_idx) {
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

    void __cdecl Player_Maintenance(s_player* player) {
        if (player->do_not_research) {
            Kill_Research_Buildings(player);
        }

        if ((int32_t)player->surplus_bc + player->bc >= 0) {
            return;
        }

        int32_t worths[MAX_SHIPS];
        memset(worths, 0, sizeof(worths));
        ship_worths = &worths;

        uint8_t eligible_players[MAX_PLAYERS];
        memset(eligible_players, 0, sizeof(eligible_players));

        int32_t player_idx = (int32_t)(player->id.id);
        const int32_t player_count = std::clamp<int32_t>(game::current_state.player_count, 0, MAX_PLAYERS);
        int32_t eligible_count = 0;

        for (int32_t i = 0; i < player_count; ++i) {
            if (i != player_idx && player->contact[i]) {
                eligible_players[i] = 1;
                eligible_count++;
            }
        }

        if (eligible_count == 0) {
            for (int32_t i = 0; i < player_count; ++i) {
                if (i != player_idx && !game::current_state.players[i].eliminated && game::current_state.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                    eligible_players[i] = 1;
                    eligible_count++;
                }
            }
        }

        if (eligible_count == 0) {
            for (int32_t i = 0; i < player_count; ++i) {
                if (i != player_idx && !game::current_state.players[i].eliminated) {
                    eligible_players[i] = 1;
                    eligible_count++;
                }
            }
        }

        if (eligible_count > 0 && static_cast<int16_t>(game::current_state.ship_slots.size()) > 0) {
            for (int16_t j = 0; j < static_cast<int16_t>(game::current_state.ship_slots.size()); ++j) {
                if (game::current_state.ship_slots[j] == ::game::NO_SHIP) continue;
                s_ship_data& ship = ship_slots::At(game::current_state, j);
                if (factions::Legacy_Code(ship.owner) == player_idx && ship.status < 5 && ship.d.ship_type == SHIP_TYPE_COMBAT) {
                    for (int32_t k = 0; k < player_count; ++k) {
                        if (eligible_players[k]) {
                            worths[j] += AIPOWER::Ship_Strength_Vs_Ships(&game::current_state, game::current_state.rules.strategic_combat_flag, game::Ship_Key_At_Row(game::current_state, j), factions::From_Player(game::current_state.players[k].id));
                        }
                    }
                    worths[j] = worths[j] / ((ship.d.size + 1) * eligible_count);
                }
            }
        }

        if (((int32_t)player->command_points * 4) / 3 < (int32_t)player->command_points_used) {
            Kill_Ships(player, 1, 1, SHIP_TYPE_OUTPOST);
            Kill_Ships(player, 1, 0, SHIP_TYPE_OUTPOST);
            Kill_Ships(player, 1, 1, SHIP_TYPE_TRANSPORT);
            Kill_Ships(player, 1, 1, SHIP_TYPE_COMBAT);
            Kill_Ships(player, 0, 1, SHIP_TYPE_OUTPOST);
            Kill_Ships(player, 0, 0, SHIP_TYPE_OUTPOST);
            Kill_Ships(player, 0, 1, SHIP_TYPE_TRANSPORT);
            Kill_Ships(player, 0, 1, SHIP_TYPE_COMBAT);
        }

        Kill_Buildings(player, Phase1_Building);
        Kill_Ships(player, 1, 1, SHIP_TYPE_OUTPOST);
        Kill_Ships(player, 1, 0, SHIP_TYPE_OUTPOST);
        Kill_Ships(player, 0, 1, SHIP_TYPE_OUTPOST);
        Kill_Ships(player, 0, 0, SHIP_TYPE_OUTPOST);
        Kill_Ships(player, 1, 1, SHIP_TYPE_TRANSPORT);
        Kill_Ships(player, 1, 1, SHIP_TYPE_COMBAT);
        Kill_Ships(player, 0, 1, SHIP_TYPE_TRANSPORT);
        Kill_Ships(player, 0, 1, SHIP_TYPE_COMBAT);
        Kill_Buildings(player, Phase2_Building);
        Kill_Ships(player, 1, 0, SHIP_TYPE_TRANSPORT);
        Kill_Ships(player, 0, 0, SHIP_TYPE_TRANSPORT);
        Kill_Ships(player, 1, 1, SHIP_TYPE_COLONY);
        Kill_Ships(player, 0, 1, SHIP_TYPE_COLONY);
        Kill_Ships(player, 1, 0, SHIP_TYPE_COLONY);
        Kill_Ships(player, 0, 0, SHIP_TYPE_COLONY);
        Kill_Spy(player);
        Kill_Ships(player, 1, 0, SHIP_TYPE_COMBAT);
        Kill_Ships(player, 0, 0, SHIP_TYPE_COMBAT);
        Kill_Leaders(player);
        Kill_Buildings(player, All_But_Capitol);

        ship_worths = nullptr;
    }

    bool __cdecl Phase2_Building(int16_t building_idx) {
        return TECHDATA::buildings[building_idx].maintenance > 0;
    }

    bool __cdecl All_But_Capitol(int16_t building_idx) {
        return building_idx != BUILDING_CAPITOL;
    }

    /**
     * @brief Removes research-specific buildings from all colonies of a specific player and provides BC compensation.
     *
     * This function iterates through all colonies belonging to the provided player. It checks for specific
     * research buildings (IDs 6, 30, 19, 35) and removes them if present. The player is compensated with
     * half of the building's cost, and a difficulty-based bonus is applied unless they have reached objective 100.
     * If the colony was currently producing the removed building, its production is reset.
     */
    void __cdecl Kill_Research_Buildings(s_player* player) {
        int32_t player_idx = (int32_t)(player->id.id);
        bool any_removed = false;

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(game::current_state)) {
            s_colony* colony = &roster_colony;

            if (legacy_world::Encode_Player_Slot(colony->owner) == player_idx) {
                for (int32_t j = 0; j < (int32_t)(sizeof(research_building_table) / sizeof(research_building_table[0])); ++j) {
                    uint8_t building_id = maintain::research_building_table[j];

                    if (colony->buildings[building_id] != 0) {
                        int32_t cost = TECHDATA::buildings[building_id].cost;

                        ERICNET::Remove_Building(game::current_state, roster_id, (int16_t)building_id);
                        any_removed = true;

                        int32_t compensation = cost / 2;
                        player->bc += compensation;

                        if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                            player->bc += game::current_state.rules.game_difficulty;
                        }
                    }

                    if (colony->producing[0] == building_id) {
                        colony->producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
                    }
                }
            }
        }

        if (any_removed) {
            COLCALC::Do_Player_Colony_Calculations(player->id);
        }
    }

    /**
     * @brief Checks if the ship is currently located at a star system where its owner has a colony.
     *
     * @param ship Pointer to the ship data.
     * @return true if the ship is at a colony belonging to its owner, false otherwise.
     */
    void __cdecl Make_Scrap_Ships_Dead() {
        int32_t num_ships = (int32_t)static_cast<int16_t>(game::current_state.ship_slots.size());

        SHIPMOVE::Recalculate_All_Moving_Fleets();

        for (int16_t i = 0; i < num_ships; ++i) {
            if (game::current_state.ship_slots[i] == game::NO_SHIP) continue;
            auto& ship = ship_slots::At(game::current_state, i);
            if (ship.status == 7 || ship.status == 8) {
                SHIPS::Kill_Ship(ship);
            }
        }
    }


    /**
     * Reduces the number of spies for a player if they have a negative BC balance (deficit).
     * The spies are removed until the deficit is cleared or all spies are gone.
     */
    void __cdecl Kill_Spy(s_player* player) {
        int deficit = (int)player->bc + (int)player->surplus_bc;

        if (deficit < 0) {
            deficit = -deficit;
            int16_t player_idx = (int16_t)(player->id.id);

            for (int i = 0; i < (int)game::current_state.player_count; ++i) {
                if (deficit == 0) {
                    break;
                }

                if (game::current_state.players[i].eliminated == 0) {
                    const auto target = game::current_state.players[i].id;
                    int16_t num_spies = BILL::Get_Their_Spy_Number(player->id, target);

                    if (num_spies != 0) {
                        if (deficit < (int)num_spies) {
                            int16_t new_spy_count = num_spies - (int16_t)deficit;
                            BILL::Set_Their_Spy_Number(player->id, target, new_spy_count);
                            deficit = 0;
                        } else {
                            deficit -= (int)num_spies;
                            BILL::Set_Their_Spy_Number(player->id, target, 0);
                        }
                    }
                }
            }

            COLCALC::Do_Player_Colony_Post_Production(player->id);
        }
    }

    void __cdecl Kill_Leaders(s_player* player) {
        int32_t player_idx = (int32_t)(player->id.id);
        bool searched_without_removal = false;
        int32_t balance = (int32_t)player->surplus_bc + player->bc;

        do {
            if (balance >= 0 || searched_without_removal) {
                return;
            }

            searched_without_removal = true;
            for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
                const auto& state = game::current_state;
                if (player->id != game::NO_PLAYER && state.leaders.at(leader_idx).employer == player->id) {
                    const auto leader = state.leaders.at(leader_idx).id;
                    if (OFFICER::Officer_Maintenance(player->id, leader) > 0) {
                        OFFICER::Deassign_Officer(leader);
                        searched_without_removal = false;
                        COLCALC::Do_Player_Colony_Calculations(player->id);

                        s_MSG msg;
                        memset(&msg, 0, sizeof(msg));
                        msg.msg_type = MSG_TYPE_SCRAP_LEADER;
                        msg.u.scrap_leader.leader_idx = (int8_t)leader_idx;

                        MSG_::Add_Msg(msg, player->id);
                        break;
                    }
                }
            }

            balance = (int32_t)player->surplus_bc + player->bc;
        } while (true);
    }

    int32_t __cdecl Building_Worth(s_colony* colony, int16_t building_idx) {
        int32_t worth = TECHDATA::buildings[building_idx].cost;

        switch (building_idx) {
            case BUILDING_ARMOR_BARRACKS:
            case BUILDING_MARINE_BARRACKS: {
                const int32_t owner_player_idx = legacy_world::Encode_Player_Slot(colony->owner);
                const int32_t owner_trait_group = game::current_state.players[owner_player_idx].traits[0] / 2;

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
                const int32_t owner_trait_group = game::current_state.players[owner_player_idx].traits[0] / 2;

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

    void __cdecl Kill_Buildings(s_player* player, bool(__cdecl* can_scrap)(int16_t)) {
        int16_t player_idx = (int16_t)(player->id.id);
        bool no_more_buildings = false;

        while ((player->bc + player->surplus_bc < 0) && !no_more_buildings) {
            int32_t min_worth = 0x7FFF;
            int32_t candidates_count = 0;
            auto best_colony_id = game::NO_COLONY;
            int32_t best_building = 0;

            for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(game::current_state)) {
                s_colony* col = &roster_colony;
                if (legacy_world::Encode_Player_Slot(col->owner) == (int8_t)player_idx) {
                    for (int32_t building_idx = 0; building_idx < (int32_t)(sizeof(col->buildings) / sizeof(col->buildings[0])); ++building_idx) {
                        if (col->buildings[building_idx] != 0 && can_scrap((int16_t)building_idx)) {
                            int32_t worth = Building_Worth(col, (int16_t)building_idx);
                            if (worth < min_worth) {
                                min_worth = worth;
                                candidates_count = 1;
                                best_colony_id = roster_id;
                                best_building = building_idx;
                            } else if (worth == min_worth) {
                                candidates_count++;
                                if (game_random::Random((uint32_t)candidates_count) == 1) {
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

                ERICNET::Remove_Building(game::current_state, best_colony_id, (int16_t)best_building);

                player->bc += scrap_value;
                if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                    player->bc += game::current_state.rules.game_difficulty;
                }

                COLCALC::Colony_Calculation(colony_idx);

                s_MSG msg;
                memset(&msg, 0, sizeof(msg));
                msg.msg_type = MSG_TYPE_COLONY;
                msg.u.colony.planet_id = game::current_state.colonies.at(best_colony_id).planet_id;
                msg.u.colony.subtype = MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED;
                msg.u.colony.c.scrap.building_id = (int16_t)best_building;
                msg.u.colony.c.scrap.refund_bc = scrap_value;

                MSG_::Add_Msg(msg, game::current_state.players[player_idx].id);
            }
        }
    }
} // namespace maintain
