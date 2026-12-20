#include "pch.h"
#include "player_roster.h"

using game::current_state;

namespace MSG_ {

    namespace {
        const char* Notice_Player_Race_Name(game::id_player key) {
            const auto* player = player_roster::Find(current_state, key);
            return player ? player->race_name : "?";
        }

        const char* Notice_Star_Name(const game::s_star_destination& destination) {
            if (destination.kind == game::e_star_destination::antares) return "Antares";
            const auto star = current_state.stars.find(destination.star_id.get());
            return star == current_state.stars.end() ? "?" : star->second.name;
        }
    }
    namespace {
        constexpr int16_t DIPLOMACY_MSG_WAR = 0;
        constexpr int16_t DIPLOMACY_MSG_PEACE = 1;
        constexpr int16_t DIPLOMACY_MSG_ALLIANCE = 2;
        constexpr int16_t DIPLOMACY_MSG_NONAGGRESSION = 3;
        constexpr int16_t DIPLOMACY_MSG_PEACE_ENDED = 4;
    } // namespace


    char* msg_artifacts_fmt;
    char* msg_colony_your_rebellion_lost_fmt;
    char* msg_colony_starvation_food_fmt;
    char* msg_colony_1_rebel_won_fmt;
    char* msg_colony_assimilation_fmt;
    char* msg_scrap_leader_fmt;
    char* msg_colony_genocide_fmt;
    char* msg_hyperspace_beast_hungry_fmt;
    char* msg_lost_ship_fmt;
    char* s_and_s_declare_war_fmt;
    char* msg_colony_built_freighter_fmt;
    char* msg_lost_attacking_spy_fmt;
    char* msg_1_ship_killed_retreating_fmt;
    char* msg_colony_built_next_queue_fmt;
    char* lost_colony_reason_strings[4];
    char* msg_lost_defending_spies_fmt;
    char* s_and_s_declare_alliance_fmt;
    char* msg_colony_d_rebels_won_fmt;
    char* msg_hyperspace_flux_fmt;
    char* msg_financial_fmt;
    char* msg_lost_colony_leader_fmt;
    char* msg_colony_built_android_farmer_fmt;
    char* native_msg;
    char* msg_scrap_ship_hyperspace_fmt;
    char* msg_offensive_spy_fmt;
    char* msg_colony_built_android_scientist_fmt;
    char* msg_lost_defending_spy_fmt;
    char* msg_april1_fmt;
    char* msg_lost_colony_fmt;
    char* msg_colony_boom_fmt;
    char* msg_defensive_spy_fmt;
    char* msg_eel_vanished_fmt;
    char* msg_colony_built_ship_fmt;
    char* leader_fate_strings[3];
    char* msg_colony_built_auto_build_fmt;
    char* msg_colony_android_killed_organic_fmt;
    char* msg_colony_settlers_arrived_blockaded_fmt;
    char* msg_colony_comet_fmt;
    char* msg_colony_d_settlers_arrived_fmt;
    char* msg_colony_starvation_ind_fmt;
    char* msg_d_ships_killed_retreating_fmt;
    char* msg_failed_retreat_leader_fmt;
    char* msg_colony_or_outpost[2];
    char* msg_colony_1_settler_arrived_over_limit_fmt;
    char* msg_spy_assassinated_fmt;
    char* msg_spy_assassinated_victim_fmt;
    char* msg_colony_no_room_for_android_fmt;
    char* failed_retreat_reason_strings[3];
    char* msg_eel_spawned_fmt;
    char* msg_scrap_ship_bc_fmt;
    char* msg_colony_d_rebels_lost_fmt;
    char* msg_colony_scrap_building_fmt;
    char* msg_hyperspace_beast_ate_other_ship_fmt;
    char* msg_colony_built_android_worker_fmt;
    char* msg_colony_built_refit_fmt;
    char* msg_artemis_leader_fmt;
    char* msg_colony_your_rebellion_won_fmt;
    char* msg_colony_plague_fmt;
    char* msg_anomaly_fmt;
    char* msg_diplomacy_strings[5];
    char* msg_colony_starvation_both_fmt;
    char* msg_colony_built_spy_fmt;
    char* msg_colony_built_building_fmt;
    char* msg_artemis_fmt;
    char* msg_colony_1_rebel_lost_fmt;
    char* msg_hyperspace_beast_ate_your_ship_fmt;
    char* msg_colony_1_settler_arrived_fmt;
    char* msg_colony_d_settlers_arrived_over_limit_fmt;

    int16_t __cdecl N_Msgs_For_Player(game::id_player player) {
        return player.id < MAX_PLAYERS ? current_state.message_count[player.id] : 0;
    }

    void __cdecl Add_Msg(s_MSG msg, game::id_player recipient) {
        const auto plr_idx = recipient.id;
        if (plr_idx >= MAX_PLAYERS) {
            return;
        }

        const int16_t first_msg = current_state.first_message[plr_idx];
        if (first_msg < 0 || first_msg >= MAX_MESSAGES) {
            return;
        }

        int16_t capacity = current_state.message_capacity[plr_idx];
        const int16_t remaining_capacity = MAX_MESSAGES - first_msg;
        if (capacity > remaining_capacity) {
            capacity = remaining_capacity;
        }
        if (capacity <= 0) {
            return;
        }

        MSG_QUEUE::Add(&current_state.messages[first_msg], capacity, &current_state.message_count[plr_idx], s_message(msg));
    }

    int16_t __cdecl First_Msg_For_Player(game::id_player player) {
        return player.id < MAX_PLAYERS ? current_state.first_message[player.id] : -1;
    }

    /** Calculates and allocates message pool slices for all active players. */
    void __cdecl Allocate_Msg_Slots() {
        int active_players = 0;

        // First pass: Count active players
        for (int i = 0; i < (int)game::current_state.player_count; ++i) {
            // s_player structure size is 0xea9 (3753 bytes)
            if (game::current_state.players[i].eliminated == 0) {
                active_players++;
            }
        }

        // Reset message tracking arrays for all potential players
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            current_state.first_message[i] = 0;
            current_state.message_count[i] = 0;
            current_state.message_capacity[i] = 0;
        }

        // Second pass: Distribute message slots among active players
        if (game::current_state.player_count > 0 && active_players > 0) {
            int cumulative_pool = 0;
            for (int i = 0; i < (int)game::current_state.player_count; ++i) {
                if (game::current_state.players[i].eliminated == 0) {
                    uint8_t start_slot = (uint8_t)(cumulative_pool / active_players);
                    cumulative_pool += MAX_MESSAGES;
                    uint8_t end_slot = (uint8_t)(cumulative_pool / active_players);

                    current_state.first_message[i] = start_slot;
                    current_state.message_capacity[i] = end_slot - start_slot;
                }
            }
        }
    }

    void __cdecl sprintf_msg(char* out_text, uint32_t out_text_size, s_MSG* msg) {
        char and_text[20];
        char append_text[200];
        char details_text[200];

        if (out_text == nullptr || out_text_size == 0) {
            return;
        }

        out_text[0] = '\0';

        switch (msg->msg_type) {
            case MSG_TYPE_COLONY: {
                const auto& colony_msg = msg->u.colony;
                const char* planet_name = HACCESS::Get_Planet_Name(current_state, colony_msg.planet_id.get());

                switch (colony_msg.subtype) {
                    case MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED: {
                        const auto& scrap_msg = colony_msg.c.scrap;
                        snprintf(out_text, out_text_size, msg_colony_scrap_building_fmt, TECHDATA::buildings[scrap_msg.building_id].name, planet_name, (int)scrap_msg.refund_bc);
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED: {
                        const auto& build_msg = colony_msg.c.build;
                        int16_t build_id = build_msg.completed_product;
                        if (build_id < BUILDING_ALIEN_CONTROL_CENTER || build_id >= BUILDING_COUNT) {
                            if (COLBLDG::Colony_Production_Is_Queued_Ship(build_id)) {
                                const char* build_fmt = msg_colony_built_ship_fmt;
                                if (build_msg.is_refit != 0) {
                                    build_fmt = msg_colony_built_refit_fmt;
                                }
                                if (const auto* ship = game::Find_Production_Notice_Ship(current_state, build_id, build_msg.built_ship.get())) {
                                    snprintf(out_text, out_text_size, build_fmt, planet_name, ship);
                                } else {
                                    snprintf(out_text, out_text_size, "%s completed ship production (ship record unavailable).", planet_name);
                                }
                            } else {
                                switch (build_id) {
                                    case COLONY_PRODUCTION_FREIGHTERS:
                                        snprintf(out_text, out_text_size, msg_colony_built_freighter_fmt, planet_name);
                                        break;
                                    case COLONY_PRODUCTION_SPY:
                                        snprintf(out_text, out_text_size, msg_colony_built_spy_fmt, planet_name);
                                        break;
                                    case COLONY_PRODUCTION_SCIENTIST:
                                        snprintf(out_text, out_text_size, msg_colony_built_android_scientist_fmt, planet_name);
                                        break;
                                    case COLONY_PRODUCTION_WORKER:
                                        snprintf(out_text, out_text_size, msg_colony_built_android_worker_fmt, planet_name);
                                        break;
                                    case COLONY_PRODUCTION_FARMER:
                                        snprintf(out_text, out_text_size, msg_colony_built_android_farmer_fmt, planet_name);
                                        break;
                                    default:
                                        break;
                                }
                            }
                        } else {
                            snprintf(out_text, out_text_size, msg_colony_built_building_fmt, planet_name, TECHDATA::buildings[build_id].name);
                        }

                        int16_t product_id = build_msg.next_product;
                        if (product_id != COLONY_PRODUCTION_NONE) {
                            const char* queue_fmt = msg_colony_built_next_queue_fmt;
                            if (build_msg.auto_build_wording != 0) {
                                queue_fmt = msg_colony_built_auto_build_fmt;
                            }
                            const char* product_name;
                            if (game::Is_Keyed_Ship_Notice(product_id)) {
                                const auto key = build_msg.next_ship.get();
                                product_name = [&] { const auto entry = current_state.ships.find(key); return entry == current_state.ships.end() ? nullptr : &entry->second; }()
                                    ? COLBLDG::Selection_Name(game::Queued_Ship_Product(key)) : "ship record unavailable";
                            } else {
                                product_name = AIBUILD::Product_Name(product_id);
                            }
                            snprintf(details_text, sizeof(details_text), queue_fmt, product_name);
                            strlcat(out_text, details_text, out_text_size);
                            return;
                        }
                        break;
                    }
                    case MSG_COLONY_SUBTYPE_GENOCIDE: {
                        uint32_t race_idx = colony_msg.c.assimilation.population_group;
                        const char* victim_race_name = native_msg;
                        if ((int)race_idx < (int)game::current_state.player_count) {
                            victim_race_name = game::current_state.players[race_idx].race_name;
                        }
                        snprintf(out_text, out_text_size, msg_colony_genocide_fmt, victim_race_name, planet_name);
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_ASSIMILATION:
                        snprintf(out_text, out_text_size, msg_colony_assimilation_fmt, game::current_state.players[colony_msg.c.assimilation.population_group].race_name, planet_name);
                        return;
                    case MSG_COLONY_SUBTYPE_STARVATION: {
                        uint8_t food_loss = colony_msg.c.starvation.food_shortfall;
                        if (food_loss == 0) {
                            snprintf(out_text, out_text_size, msg_colony_starvation_ind_fmt, planet_name, (uint32_t)(uint8_t)colony_msg.c.starvation.industry_shortfall);
                            return;
                        }
                        uint8_t industry_loss = colony_msg.c.starvation.industry_shortfall;
                        if (industry_loss != 0) {
                            snprintf(out_text, out_text_size, msg_colony_starvation_both_fmt, planet_name, (uint32_t)food_loss, (uint32_t)industry_loss);
                            return;
                        }
                        snprintf(out_text, out_text_size, msg_colony_starvation_food_fmt, planet_name, (uint32_t)food_loss);
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED: {
                        const auto& settlers_msg = colony_msg.c.settlers;
                        uint8_t settler_count = settlers_msg.settlers;
                        const char* settlers_fmt = msg_colony_d_settlers_arrived_fmt;
                        if (settler_count == 1) {
                            settlers_fmt = msg_colony_1_settler_arrived_fmt;
                        }
                        snprintf(out_text, out_text_size, settlers_fmt, (uint32_t)settler_count, planet_name);
                        if (settlers_msg.blockaded != 0) {
                            strlcat(out_text, msg_colony_settlers_arrived_blockaded_fmt, out_text_size);
                            return;
                        }
                        uint8_t over_limit = settlers_msg.over_limit;
                        if (over_limit != 0) {
                            const char* over_limit_fmt = msg_colony_d_settlers_arrived_over_limit_fmt;
                            if (over_limit == 1) {
                                over_limit_fmt = msg_colony_1_settler_arrived_over_limit_fmt;
                            }
                            snprintf(append_text, sizeof(append_text), over_limit_fmt, (uint32_t)over_limit);
                            strlcat(out_text, append_text, out_text_size);
                        }
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE: {
                        const auto& transit = colony_msg.c.settlers_enroute;
                        snprintf(out_text, out_text_size, "%u settler%s enroute to %s, ETA %u turn%s",
                            (unsigned)transit.count, transit.count == 1 ? " is" : "s are",
                            planet_name, (unsigned)transit.eta, transit.eta == 1 ? "" : "s");
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_PLAGUE:
                        snprintf(out_text, out_text_size, msg_colony_plague_fmt, planet_name);
                        return;
                    case MSG_COLONY_SUBTYPE_POPULATION_BOOM:
                        snprintf(out_text, out_text_size, msg_colony_boom_fmt, planet_name);
                        return;
                    case MSG_COLONY_SUBTYPE_COMET:
                        snprintf(out_text, out_text_size, msg_colony_comet_fmt, planet_name);
                        return;
                    case MSG_COLONY_SUBTYPE_REBELLION: {
                        const auto& rebels_msg = colony_msg.c.rebels;
                        const auto owner = rebels_msg.owner_player.get();
                        uint8_t rebel_count = rebels_msg.rebels;
                        if (MOX::local_player != owner) {
                            if ((uint8_t)rebels_msg.lost < rebel_count) {
                                const char* rebellion_fmt = msg_colony_d_rebels_won_fmt;
                                if (rebel_count == 1) {
                                    rebellion_fmt = msg_colony_1_rebel_won_fmt;
                                }
                                snprintf(out_text, out_text_size, rebellion_fmt, (uint32_t)rebel_count, game::current_state.players.at(owner.id).race_name, planet_name, (uint32_t)(uint8_t)rebels_msg.lost);
                                return;
                            }
                            const char* rebellion_fmt = msg_colony_d_rebels_lost_fmt;
                            if (rebel_count == 1) {
                                rebellion_fmt = msg_colony_1_rebel_lost_fmt;
                            }
                            snprintf(out_text, out_text_size, rebellion_fmt, (uint32_t)rebel_count, game::current_state.players.at(owner.id).race_name, planet_name);
                            return;
                        }
                        uint8_t lost_rebels = rebels_msg.lost;
                        if (lost_rebels < rebel_count) {
                            snprintf(out_text, out_text_size, msg_colony_your_rebellion_won_fmt, (uint32_t)rebel_count, planet_name, (uint32_t)lost_rebels);
                            return;
                        }
                        snprintf(out_text, out_text_size, msg_colony_your_rebellion_lost_fmt, (uint32_t)rebel_count, planet_name);
                        return;
                    }
                    case MSG_COLONY_SUBTYPE_NO_ROOM_FOR_ANDROID:
                        snprintf(out_text, out_text_size, msg_colony_no_room_for_android_fmt, planet_name);
                        return;
                    case MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC: {
                        uint8_t race_idx = colony_msg.c.android_killed.race_idx;
                        const char* victim_race_name = native_msg;
                        if (race_idx < MAX_PLAYERS) {
                            victim_race_name = game::current_state.players[race_idx].race_name;
                        }
                        snprintf(out_text, out_text_size, msg_colony_android_killed_organic_fmt, planet_name, victim_race_name);
                        return;
                    }
                }
                break;
            }
            case MSG_TYPE_DECLARE_ALLIANCE:
                snprintf(out_text, out_text_size, s_and_s_declare_alliance_fmt, game::current_state.players.at(msg->u.players.player_a.get().id).race_name, game::current_state.players.at(msg->u.players.player_b.get().id).race_name);
                return;
            case MSG_TYPE_DECLARE_WAR:
                snprintf(out_text, out_text_size, s_and_s_declare_war_fmt, game::current_state.players.at(msg->u.players.player_a.get().id).race_name, game::current_state.players.at(msg->u.players.player_b.get().id).race_name);
                return;
            case MSG_TYPE_FINANCIAL:
                snprintf(out_text, out_text_size, msg_financial_fmt, (int)msg->u.financial.treasury_bc, (int)msg->u.financial.surplus_bc);
                return;
            case MSG_TYPE_LOST_SHIP: {
                const auto& lost_ship_msg = msg->u.lost_ship;
                const auto* ship = game::Find_Ship_For_Notice(current_state, lost_ship_msg);
                if (!ship) {
                    strlcpy(out_text, "Lost ship (record unavailable).", out_text_size);
                    return;
                }
                snprintf(out_text, out_text_size, msg_lost_ship_fmt, TECHDATA::hull_data[ship->d.size].name, ship, (int)ship->d.cost, Notice_Star_Name(lost_ship_msg.destination));
                uint8_t leader_idx = lost_ship_msg.leader_idx;
                if (leader_idx != 0xFF) {
                    snprintf(append_text, sizeof(append_text), leader_fate_strings[lost_ship_msg.fate], current_state.leaders.at(leader_idx).name);
                    strlcat(out_text, append_text, out_text_size);
                    return;
                }
                break;
            }
            case MSG_TYPE_SCRAP_SHIP: {
                const auto& scrap_ship_msg = msg->u.scrap_ship;
                const auto* ship = game::Find_Ship_For_Notice(current_state, scrap_ship_msg);
                if (!ship) {
                    strlcpy(out_text, "Scrapped ship (record unavailable).", out_text_size);
                    return;
                }
                if (current_state.stars.contains(scrap_ship_msg.destination.star_id.get())) {
                    snprintf(out_text, out_text_size, msg_scrap_ship_bc_fmt, TECHDATA::hull_data[ship->d.size].name, ship, (int)ship->d.cost, Notice_Star_Name(scrap_ship_msg.destination), (int)scrap_ship_msg.refund_bc);
                    return;
                }
                snprintf(out_text, out_text_size, msg_scrap_ship_hyperspace_fmt, TECHDATA::hull_data[ship->d.size].name, ship, (int)ship->d.cost);
                return;
            }
            case MSG_TYPE_LOST_COLONY: {
                const auto& lost_colony_msg = msg->u.lost_colony;
                const char* reason_text = lost_colony_reason_strings[lost_colony_msg.reason];
                const char* planet_name = HACCESS::Get_Planet_Name(current_state, lost_colony_msg.planet_id.get());
                snprintf(out_text, out_text_size, msg_lost_colony_fmt, msg_colony_or_outpost[(uint8_t)lost_colony_msg.colony_or_outpost], planet_name, reason_text);
                int16_t leader_idx = lost_colony_msg.leader_idx;
                if (leader_idx != -1) {
                    snprintf(append_text, sizeof(append_text), msg_lost_colony_leader_fmt, current_state.leaders.at(leader_idx).name);
                    strlcat(out_text, append_text, out_text_size);
                    return;
                }
                break;
            }
            case MSG_TYPE_HYPERSPACE_FLUX:
                strlcpy(out_text, msg_hyperspace_flux_fmt, out_text_size);
                return;
            case MSG_TYPE_HYPERSPACE_BEAST: {
                const auto& beast_msg = msg->u.hyperspace_beast;
                if (beast_msg.ship_idx == -1) {
                    strlcpy(out_text, msg_hyperspace_beast_hungry_fmt, out_text_size);
                    return;
                }
                const auto* ship = game::Find_Ship_For_Notice(current_state, beast_msg);
                if (!ship) {
                    strlcpy(out_text, "Hyperspace beast attacked a ship (record unavailable).", out_text_size);
                    return;
                }
                if (beast_msg.victim_is_recipient == 0) {
                    snprintf(out_text, out_text_size, msg_hyperspace_beast_ate_other_ship_fmt, game::current_state.players.at(factions::Player(ship->owner).id).race_name);
                    return;
                }
                snprintf(out_text, out_text_size, msg_hyperspace_beast_ate_your_ship_fmt, ship, Notice_Star_Name(beast_msg.destination));
                uint8_t officer_idx = beast_msg.officer_idx;
                if (officer_idx != 0xFF) {
                    snprintf(append_text, sizeof(append_text), leader_fate_strings[(uint8_t)beast_msg.leader_status], current_state.leaders.at(officer_idx).name);
                    strlcat(out_text, append_text, out_text_size);
                    return;
                }
                break;
            }
            case MSG_TYPE_LOST_ATTACKING_SPY:
                snprintf(out_text, out_text_size, msg_lost_attacking_spy_fmt, game::current_state.players.at(msg->u.lost_attacking_spy.player.get().id).race_name);
                return;
            case MSG_TYPE_LOST_DEFENDING_SPY: {
                int16_t spy_count = msg->u.lost_defending_spy.count;
                if (spy_count != 1) {
                    snprintf(out_text, out_text_size, msg_lost_defending_spies_fmt, (int)spy_count);
                    return;
                }
                strlcpy(out_text, msg_lost_defending_spy_fmt, out_text_size);
                return;
            }
            case MSG_TYPE_ARTEMIS: {
                snprintf(out_text, out_text_size, msg_artemis_fmt, Notice_Star_Name(msg->u.artemis.destination));
                return;
            }
            case MSG_TYPE_ARTEMIS_LEADER: {
                const auto& artemis_leader_msg = msg->u.artemis_leader;
                snprintf(out_text, out_text_size, msg_artemis_leader_fmt, Notice_Star_Name(artemis_leader_msg.destination));
                snprintf(append_text, sizeof(append_text), leader_fate_strings[artemis_leader_msg.fate], current_state.leaders.at(artemis_leader_msg.leader_idx).name);
                strlcat(out_text, append_text, out_text_size);
                return;
            }
            case MSG_TYPE_FAILED_RETREAT: {
                const auto& retreat_msg = msg->u.retreat;
                uint16_t ships_lost = retreat_msg.ships_lost;
                const char* retreat_fmt = msg_d_ships_killed_retreating_fmt;
                if (ships_lost == 1) {
                    retreat_fmt = msg_1_ship_killed_retreating_fmt;
                }
                snprintf(out_text, out_text_size, retreat_fmt, (uint32_t)ships_lost, Notice_Star_Name(retreat_msg.destination));
                snprintf(details_text, sizeof(details_text), "  %s", failed_retreat_reason_strings[(uint8_t)retreat_msg.reason]);
                strlcat(out_text, details_text, out_text_size);
                uint8_t leader_count = retreat_msg.leader_count;
                if (leader_count != 0) {
                    snprintf(append_text, sizeof(append_text), msg_failed_retreat_leader_fmt, (uint32_t)leader_count);
                    strlcat(out_text, append_text, out_text_size);
                    return;
                }
                break;
            }
            case MSG_TYPE_SPY_ASSASSINATION: {
                const auto& assassination_msg = msg->u.spy_assassination;
                const auto defender = assassination_msg.defender.get();
                const auto attacker = assassination_msg.attacker.get();
                if (attacker == defender) {
                    strlcpy(details_text, msg_defensive_spy_fmt, sizeof(details_text));
                } else {
                    snprintf(details_text, sizeof(details_text), msg_offensive_spy_fmt, Notice_Player_Race_Name(defender));
                }
                if (assassination_msg.leader_owner.get() != MOX::local_player) {
                    snprintf(out_text, out_text_size, msg_spy_assassinated_fmt, details_text);
                    return;
                }
                if (MOX::settings.language == 4) {
                    snprintf(out_text, out_text_size, msg_spy_assassinated_victim_fmt, current_state.leaders.at((uint8_t)assassination_msg.leader_slot).name, details_text, Notice_Player_Race_Name(attacker));
                    return;
                }
                snprintf(out_text, out_text_size, msg_spy_assassinated_victim_fmt, current_state.leaders.at((uint8_t)assassination_msg.leader_slot).name, Notice_Player_Race_Name(attacker), details_text);
                return;
            }
            case MSG_TYPE_ANOMALY: {
                snprintf(out_text, out_text_size, msg_anomaly_fmt, Notice_Star_Name(msg->u.anomaly.destination));
                return;
            }
            case MSG_TYPE_DIPLOMACY:
                snprintf(out_text, out_text_size, msg_diplomacy_strings[(uint8_t)msg->u.diplomacy.message_kind], Notice_Player_Race_Name(msg->u.diplomacy.first_player.get()), Notice_Player_Race_Name(msg->u.diplomacy.second_player.get()));
                return;
            case MSG_TYPE_EEL_SPAWNED: {
                snprintf(out_text, out_text_size, msg_eel_spawned_fmt, Notice_Star_Name(msg->u.eel.destination));
                return;
            }
            case MSG_TYPE_EEL_VANISHED: {
                snprintf(out_text, out_text_size, msg_eel_vanished_fmt, Notice_Star_Name(msg->u.eel.destination));
                return;
            }
            case MSG_TYPE_ARTIFACTS: {
                const auto& artifacts_msg = msg->u.artifacts;
                const auto& [first_app, second_app] = artifacts_msg.discovered_tech_apps;
                if (second_app == 0) {
                    snprintf(details_text, sizeof(details_text), MOX::s_fmt_s, TECHDATA::technology_applications[first_app].name);
                } else {
                    KEN::Ken_Get_Text_Message(0x68, and_text, 0x13);
                    snprintf(details_text, sizeof(details_text), "%s %s %s", TECHDATA::technology_applications[first_app].name, and_text, TECHDATA::technology_applications[second_app].name);
                }
                snprintf(out_text, out_text_size, msg_artifacts_fmt, details_text, Notice_Star_Name(artifacts_msg.destination));
                return;
            }
            case MSG_TYPE_APRIL1:
                strlcpy(out_text, msg_april1_fmt, out_text_size);
                return;
            case MSG_TYPE_SCRAP_LEADER:
                snprintf(out_text, out_text_size, msg_scrap_leader_fmt, current_state.leaders.at((uint8_t)msg->u.scrap_leader.leader_idx).name);
                return;
            default:
                break;
        }
        return;
    }

    void __cdecl Add_Ongoing_Event_Msgs() {
        s_MSG msg;

        if (EVENTS::Event_Check_Hyperspace_Flux(current_state) != 0) {
            memset(&msg, 0, sizeof(msg));
            msg.msg_type = MSG_TYPE_HYPERSPACE_FLUX;
            msg.priority = 0;

            for (int16_t player_idx = 0; player_idx < game::current_state.player_count; ++player_idx) {
                Add_Msg(msg, game::current_state.players[player_idx].id);
            }
        }

        for (auto& [roster_id, roster_colony] : game::current_state.colonies) {
            const auto colony_idx = roster_id;
            const auto owner = roster_colony.owner;
            if (owner.id < MAX_PLAYERS) {
                if (EVENTS::Event_Check_Plague(current_state, colony_idx) != 0) {
                    memset(&msg, 0, sizeof(msg));
                    msg.msg_type = MSG_TYPE_COLONY;
                    msg.u.colony.planet_id = roster_colony.planet_id;
                    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_PLAGUE;
                    Add_Msg(msg, owner);
                }

                if (EVENTS::Event_Check_Population_Boom(current_state, colony_idx) != 0) {
                    memset(&msg, 0, sizeof(msg));
                    msg.msg_type = MSG_TYPE_COLONY;
                    msg.u.colony.planet_id = roster_colony.planet_id;
                    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_POPULATION_BOOM;
                    Add_Msg(msg, owner);
                }

                if (EVENTS::Event_Check_Comet(current_state, colony_idx) != 0) {
                    memset(&msg, 0, sizeof(msg));
                    msg.msg_type = MSG_TYPE_COLONY;
                    msg.u.colony.planet_id = roster_colony.planet_id;
                    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_COMET;
                    Add_Msg(msg, owner);
                }
            }
        }

        for (int16_t star_idx = 0; star_idx < std::ssize(current_state.stars); ++star_idx) {
            if (EVENTS::Event_Check_Space_Anomaly_At_Star(current_state, star_idx) != 0) {
                memset(&msg, 0, sizeof(msg));
                msg.msg_type = MSG_TYPE_ANOMALY;
                msg.u.anomaly.destination = game::Destination_At_Row(current_state, star_idx);

                for (int16_t player_idx = 0; player_idx < game::current_state.player_count; ++player_idx) {
                    Add_Msg(msg, game::current_state.players[player_idx].id);
                }
            }
        }

        if (current_state.stardate == 35023) {
            time_t current_time = time(NULL);
            tm* time_info = localtime(&current_time);

            if (time_info->tm_mon == 3 /* April */ && time_info->tm_mday == 1) {
                msg.msg_type = MSG_TYPE_APRIL1;
                Add_Msg_All(msg);
            }
        }
    }

    static void Add_Diplomacy_Msg(game::id_player first, game::id_player second, int16_t diplomacy_idx);

    void __cdecl Add_Peace_Ended_Msg(game::id_player first, game::id_player second) {
        Add_Diplomacy_Msg(first, second, DIPLOMACY_MSG_PEACE_ENDED);
    }

    /**
     * Adds a diplomacy message indicating peace has been declared between two players.
     */
    void __cdecl Add_Peace_Msg(game::id_player first, game::id_player second) {
        Add_Diplomacy_Msg(first, second, DIPLOMACY_MSG_PEACE);
    }

    static void Add_Diplomacy_Msg(game::id_player first, game::id_player second, int16_t diplomacy_idx) {
        if (first.id >= MAX_PLAYERS || second.id >= MAX_PLAYERS) return;
        s_MSG msg = {};
        msg.msg_type = MSG_TYPE_DIPLOMACY;
        msg.u.diplomacy.message_kind = static_cast<int8_t>(diplomacy_idx);
        msg.u.diplomacy.first_player = first;
        msg.u.diplomacy.second_player = second;

        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                const auto& observer = game::current_state.players[i];
                if (diplomacy_idx == DIPLOMACY_MSG_PEACE_ENDED) {
                    if (observer.id == first || observer.id == second) {
                        Add_Msg(msg, observer.id);
                    }
                } else {
                    if (observer.contact[first.id] != 0 || observer.contact[second.id] != 0) {
                        Add_Msg(msg, observer.id);
                    }
                }
            }
        }
    }

    void __cdecl Add_Nonaggression_Msg(game::id_player first, game::id_player second) {
        Add_Diplomacy_Msg(first, second, DIPLOMACY_MSG_NONAGGRESSION);
    }

    void __cdecl Add_Msg_All(s_MSG msg) {
        for (int16_t i = 0; i < game::current_state.player_count; ++i) {
            Add_Msg(msg, game::current_state.players[i].id);
        }
    }

    void __cdecl Add_Alliance_Msg(game::id_player first, game::id_player second) {
        Add_Diplomacy_Msg(first, second, DIPLOMACY_MSG_ALLIANCE);
    }

    void __cdecl Add_War_Msg(game::id_player first, game::id_player second) {
        Add_Diplomacy_Msg(first, second, DIPLOMACY_MSG_WAR);
    }

    /**
     * @brief Transitions to the colony screen for a colony mentioned in a message.
     *
     * If the message is of type MSG_TYPE_COLONY and the player owns the colony,
     * this function updates the screen state to navigate to that colony's management view.
     */
    int8_t __cdecl Goto_Msg_Colony(s_MSG* msg) {
        if (msg->msg_type == MSG_TYPE_COLONY) {
            const auto planet = current_state.planets.find(msg->u.colony.planet_id.get());
            const auto colony_idx = planet == current_state.planets.end() ? game::NO_COLONY : planet->second.colony_id;

            if (colony_idx != game::NO_COLONY) {
                s_colony* colony = &game::current_state.colonies.at(colony_idx);

                if (legacy_world::Encode_Player_Slot(colony->owner) == MOX::Legacy_Local_Player_Slot()) {
                    MOX::return_screen = SCREEN_INFO;
                    MOX::current_screen = SCREEN_COLONY;

                    s_planet_data* planet = &current_state.planets.at(colony->planet_id);
                    MOX::screen_star_id = planet->star_id;
                    COLONY::screen_colony_id = colony_idx;

                    return 1;
                }
            }
        }

        return 0;
    }

    char* __cdecl Load_Msg_Strings(char* native_msg) {
        auto next_string = [](char* s) -> char* {
            return s + strlen(s) + 1;
        };

        char* cursor = native_msg;

        MSG_::native_msg = cursor;
        cursor = next_string(cursor);

        s_and_s_declare_alliance_fmt = cursor;
        cursor = next_string(cursor);

        s_and_s_declare_war_fmt = cursor;
        cursor = next_string(cursor);

        msg_financial_fmt = cursor;
        cursor = next_string(cursor);

        msg_lost_ship_fmt = cursor;
        cursor = next_string(cursor);

        msg_scrap_ship_bc_fmt = cursor;
        cursor = next_string(cursor);

        msg_scrap_ship_hyperspace_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_or_outpost[0] = cursor;
        cursor = next_string(cursor);

        msg_colony_or_outpost[1] = cursor;
        cursor = next_string(cursor);

        msg_lost_colony_fmt = cursor;
        cursor = next_string(cursor);

        msg_lost_colony_leader_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_scrap_building_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_building_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_ship_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_refit_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_spy_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_android_farmer_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_android_worker_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_android_scientist_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_freighter_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_next_queue_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_built_auto_build_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_genocide_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_assimilation_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_starvation_food_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_starvation_ind_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_starvation_both_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_1_settler_arrived_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_d_settlers_arrived_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_settlers_arrived_blockaded_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_1_settler_arrived_over_limit_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_d_settlers_arrived_over_limit_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_plague_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_boom_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_comet_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_your_rebellion_won_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_your_rebellion_lost_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_1_rebel_won_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_d_rebels_won_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_1_rebel_lost_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_d_rebels_lost_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_no_room_for_android_fmt = cursor;
        cursor = next_string(cursor);

        msg_colony_android_killed_organic_fmt = cursor;
        cursor = next_string(cursor);

        msg_hyperspace_flux_fmt = cursor;
        cursor = next_string(cursor);

        msg_hyperspace_beast_hungry_fmt = cursor;
        cursor = next_string(cursor);

        msg_hyperspace_beast_ate_your_ship_fmt = cursor;
        cursor = next_string(cursor);

        msg_hyperspace_beast_ate_other_ship_fmt = cursor;
        cursor = next_string(cursor);

        msg_lost_attacking_spy_fmt = cursor;
        cursor = next_string(cursor);

        msg_lost_defending_spy_fmt = cursor;
        cursor = next_string(cursor);

        msg_lost_defending_spies_fmt = cursor;
        cursor = next_string(cursor);

        msg_artemis_fmt = cursor;
        cursor = next_string(cursor);

        msg_artemis_leader_fmt = cursor;
        cursor = next_string(cursor);

        msg_1_ship_killed_retreating_fmt = cursor;
        cursor = next_string(cursor);

        msg_d_ships_killed_retreating_fmt = cursor;
        cursor = next_string(cursor);

        msg_defensive_spy_fmt = cursor;
        cursor = next_string(cursor);

        msg_offensive_spy_fmt = cursor;
        cursor = next_string(cursor);

        msg_spy_assassinated_victim_fmt = cursor;
        cursor = next_string(cursor);

        msg_spy_assassinated_fmt = cursor;
        cursor = next_string(cursor);

        msg_anomaly_fmt = cursor;
        cursor = next_string(cursor);

        msg_diplomacy_strings[0] = cursor;
        cursor = next_string(cursor);

        msg_diplomacy_strings[1] = cursor;
        cursor = next_string(cursor);

        msg_diplomacy_strings[2] = cursor;
        cursor = next_string(cursor);

        msg_diplomacy_strings[3] = cursor;
        cursor = next_string(cursor);

        msg_diplomacy_strings[4] = cursor;
        cursor = next_string(cursor);

        msg_eel_spawned_fmt = cursor;
        cursor = next_string(cursor);

        msg_eel_vanished_fmt = cursor;
        cursor = next_string(cursor);

        msg_artifacts_fmt = cursor;
        cursor = next_string(cursor);

        msg_april1_fmt = cursor;
        cursor = next_string(cursor);

        msg_scrap_leader_fmt = cursor;
        cursor = next_string(cursor);

        failed_retreat_reason_strings[0] = cursor;
        cursor = next_string(cursor);

        failed_retreat_reason_strings[1] = cursor;
        cursor = next_string(cursor);

        failed_retreat_reason_strings[2] = cursor;
        cursor = next_string(cursor);

        msg_failed_retreat_leader_fmt = cursor;
        cursor = next_string(cursor);

        leader_fate_strings[0] = cursor;
        cursor = next_string(cursor);

        leader_fate_strings[1] = cursor;
        cursor = next_string(cursor);

        leader_fate_strings[2] = cursor;
        cursor = next_string(cursor);

        lost_colony_reason_strings[0] = cursor;
        cursor = next_string(cursor);

        lost_colony_reason_strings[1] = cursor;
        cursor = next_string(cursor);

        lost_colony_reason_strings[2] = cursor;
        cursor = next_string(cursor);

        lost_colony_reason_strings[3] = cursor;
        cursor = next_string(cursor);

        return cursor;
    }
} // namespace MSG_
