#include "pch.h"
#include "fleet_movement.h"
#include "colony_reservations.h"
#include "msg_queue.h"

namespace COLONIZE {
    static bool Make_New_Colony_Or_Outpost(game::s_game_state& state, game::id_planet planet_id,
        game::id_player owner, bool is_outpost, bool require_reservation = true);

    static int16_t Star_N_Uncolonized_Planets(const game::s_game_state& state, const s_star_data& star) {
        int16_t uncolonized_count = 0;

        for (const auto& link : star.orbit_planet_ids) {
            const auto id = link;
            if (id != game::NO_PLANET && state.planets.at(id).colony_id == game::NO_COLONY) {
                ++uncolonized_count;
            }
        }

        return uncolonized_count;
    }

    int16_t Star_N_Uncolonized_Planets(s_star_data* star) {
        return Star_N_Uncolonized_Planets(game::current_state, *star);
    }

    int16_t Star_N_Outpostable_Planets(s_star_data* star) {
        return Star_N_Uncolonized_Planets(star);
    }

    int16_t Star_N_Colonizable_Planets_For_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int16_t colonizable_count = 0;

        for (const auto& link : star.orbit_planet_ids) {
            const auto id = link;
            if (id == game::NO_PLANET) continue;
            const auto* planet = &state.planets.at(id);

            if (planet->planet_type == PLANET_TYPE_PLANET) {
                game::id_colony colony_idx = planet->colony_id;
                if (colony_idx == game::NO_COLONY) {
                    colonizable_count++;
                } else {
                    const auto* colony = &state.colonies.at(colony_idx);
                    if (colony->outpost_flag != 0 && legacy_world::Encode_Player_Slot(colony->owner) == player_idx) {
                        colonizable_count++;
                    }
                }
            }
        }

        return colonizable_count;
    }

    int16_t Star_N_Colonizable_Planets_For_Player(s_star_data* star, game::id_player player_key) {
        return Star_N_Colonizable_Planets_For_Player(game::current_state, *star, player_key);
    }

    void Find_Colonize_Players() {
        Find_Colonize_Players(game::current_state);
    }

    void Find_Colonize_Players(game::s_game_state& state) {
        std::array<game::player_bitmap, MAX_STARS> colony_bits{};
        std::array<game::player_bitmap, MAX_STARS> outpost_bits{};

        // Reset priority for all stars
        for (auto& [key, star] : state.stars) {
            star.colonize_player = factions::From_Legacy(MAX_PLAYERS);
        }

        // Phase 1: Check ships (Colony and Outpost ships)
        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
            const auto* ship = &ship_slots::At(state, i);
            if (ship->status == 0) { // Active
                if (ship->d.ship_type == SHIP_TYPE_COLONY || ship->d.ship_type == SHIP_TYPE_OUTPOST) {
                    int16_t star_idx = game::Ship_Orbit_Row(state, ship->position);
                    if (star_idx >= 0 && star_idx < MAX_STARS) {
                        s_star_data* star = &state.stars.at(game::Star_Key_At_Row(state, star_idx));
                        if (factions::Legacy_Code(star->colonize_player) == MAX_PLAYERS) {
                            star->colonize_player = ship->owner;
                        }

                        if (star->colonize_player == ship->owner) {
                            if (ship->d.ship_type == SHIP_TYPE_OUTPOST) {
                                outpost_bits[star_idx].set(factions::Player(ship->owner));
                            } else {
                                colony_bits[star_idx].set(factions::Player(ship->owner));
                            }
                        } else {
                            star->colonize_player = factions::From_Legacy(-1); // Conflict
                        }
                    }
                }
            }
        }

        // Phase 2: Check existing colonies with colony bases
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) != -1 && colony->buildings[BUILDING_COLONY_BASE] != 0) {
                int16_t star_idx = game::Star_Row(state, state.planets.at(colony->planet_id).star_id);
                s_star_data* star = &state.stars.at(game::Star_Key_At_Row(state, star_idx));
                if (factions::Legacy_Code(star->colonize_player) == MAX_PLAYERS) {
                    star->colonize_player = factions::From_Player(colony->owner);
                }

                if (factions::Legacy_Code(star->colonize_player) == legacy_world::Encode_Player_Slot(colony->owner)) {
                    colony_bits[star_idx].set(colony->owner);
                } else {
                    star->colonize_player = factions::From_Legacy(-1);
                }
            }
        }

        // Phase 3: Validate priority against actual colonizable/outpostable planets
        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto star_id = state.star_order[i];
            s_star_data* star = &state.stars.at(star_id);
            const auto priority_player = factions::Player(star->colonize_player);
            if (priority_player == game::NO_PLAYER) {
                star->colonize_player = game::NO_OWNER;
            } else {
                bool keep = false;
                if (colony_bits[i].test(priority_player)) {
                    if (Star_N_Colonizable_Planets_For_Player(state, *star, priority_player) > 0) {
                        keep = true;
                    }
                }
                if (!keep && outpost_bits[i].test(priority_player)) {
                    if (Star_N_Uncolonized_Planets(state, *star) > 0) {
                        keep = true;
                    }
                }

                if (!keep) {
                    star->colonize_player = game::NO_OWNER;
                }
            }
        }

        // Phase 4: Block priority if an enemy/rival warship is present
        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
            const auto* ship = &ship_slots::At(state, i);
            if (ship->status == 0 && ship->d.ship_type == SHIP_TYPE_COMBAT) {
                int16_t star_idx = game::Ship_Orbit_Row(state, ship->position);
                if (star_idx >= 0 && star_idx < MAX_STARS) {
                    s_star_data* star = &state.stars.at(game::Star_Key_At_Row(state, star_idx));
                    int8_t colonizer = factions::Legacy_Code(star->colonize_player);
                    if (colonizer >= 0 && colonizer < MAX_PLAYERS && factions::Legacy_Code(ship->owner) != colonizer) {
                        if (factions::Legacy_Code(ship->owner) >= MAX_PLAYERS) {
                            star->colonize_player = factions::From_Legacy(-1);
                        } else {
                            // Check treaty status: if we have peace/alliance (4, 5, 6), priority is contested
                            int8_t treaty = state.players[colonizer].treaty[factions::Legacy_Code(ship->owner)];
                            if (treaty >= 4 && treaty <= 6) {
                                star->colonize_player = factions::From_Legacy(-1);
                            }
                        }
                    }
                }
            }
        }

        // Phase 5: Cleanup redundant colony bases
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) != -1 && colony->buildings[BUILDING_COLONY_BASE] != 0) {
                const auto* star = &state.stars.at(state.planets.at(colony->planet_id).star_id);

                bool remove_base = false;
                if (factions::Legacy_Code(star->colonize_player) != legacy_world::Encode_Player_Slot(colony->owner)) {
                    remove_base = true;
                } else if (Star_N_Colonizable_Planets_For_Player(state, *star, colony->owner) == 0) {
                    remove_base = true;
                }

                if (remove_base) {
                    Scrap_Colony_Base(state, *colony);
                }
            }
        }
    }

    void Scrap_Colony_Base(s_colony* colony) {
        Scrap_Colony_Base(game::current_state, *colony);
    }

    void Scrap_Colony_Base(game::s_game_state& state, s_colony& colony) {
        const int16_t owner = legacy_world::Encode_Player_Slot(colony.owner);
        const int32_t refund = TECHDATA::buildings[BUILDING_COLONY_BASE].cost / 2;
        colony.buildings[BUILDING_COLONY_BASE] = 0;
        state.players[owner].bc += refund;

        s_MSG msg = {};
        msg.msg_type = MSG_TYPE_COLONY;
        msg.u.colony.planet_id = colony.planet_id;
        msg.u.colony.subtype = MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED;
        msg.u.colony.c.scrap.building_id = BUILDING_COLONY_BASE;
        msg.u.colony.c.scrap.refund_bc = (int16_t)refund;
        MSG_QUEUE::Add(state, colony.owner, msg);
    }

    void Allocate_New_Colony_Slots() {
        Allocate_New_Colony_Slots(game::current_state);
    }

    void Allocate_New_Colony_Slots(game::s_game_state& state) {
        Find_Colonize_Players(state);
        for (auto& [id, colony] : state.colonies) {
            colony.allocated_to = legacy_world::Decode_Player_Slot(-1);
        }
        game::Reserve_Colony_Ids(state, state.player_count, state.stardate);
    }

    void __cdecl AI_Colonize(game::id_player player_key) {
        AI_Colonize(game::current_state, player_key);
    }

    void AI_Colonize(game::s_game_state& state, game::id_player player_key) {
        if (player_key.id >= MAX_PLAYERS) return;
        auto& player = state.players[player_key.id];
        const auto owner = factions::From_Player(player_key);
        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto star_id = state.star_order[i];
            s_star_data* star = &state.stars.at(star_id);
            bool done_with_star = false;

            while (!done_with_star) {
                if (star->colonize_player == owner) {
                    auto colony_base_id = REPORT::Player_Colony_Base_At_Star(state, player_key, star_id);
                    s_ship_data* colony_ship_ptr = REPORT::Player_Ship_Type_At_Star(state, player_key, SHIP_TYPE_COLONY, i, 1);

                    if (colony_base_id == game::NO_COLONY && colony_ship_ptr == nullptr) {
                        done_with_star = true;
                    } else {
                        uint32_t best_worth = 0;
                        auto best_planet_id = game::NO_PLANET;

                        for (const auto& link : star->orbit_planet_ids) {
                            const auto id = link;
                            if (id == game::NO_PLANET) continue;
                            auto& planet = state.planets.at(id);
                            if (planet.colony_id == game::NO_COLONY) {
                                uint32_t worth = AIDATA::Uncolonized_Planet_Worth_To_Player(&state, &planet, &player);
                                if (best_worth < (worth & 0xFFFF)) {
                                    best_planet_id = id;
                                    best_worth = worth & 0xFFFF;
                                }
                            }
                        }

                        if (best_planet_id == game::NO_PLANET) {
                            done_with_star = true;
                            if (colony_base_id != game::NO_COLONY) {
                                // Sell colony base buildings if no worthwhile planets found
                                do {
                                    player.bc += TECHDATA::buildings[BUILDING_COLONY_BASE].cost / 2;
                                    state.colonies.at(colony_base_id).buildings[BUILDING_COLONY_BASE] = 0;
                                    colony_base_id = REPORT::Player_Colony_Base_At_Star(state, player_key, star_id);
                                } while (colony_base_id != game::NO_COLONY);
                            }
                        } else {
                            // Legacy saves omit reservations beyond the saved colony extent.
                            // The original AI still spends its ship or base on the attempt.
                            Make_New_Colony_Or_Outpost(state, best_planet_id, player_key, false);

                            if (colony_base_id == game::NO_COLONY) {
                                // Consumed a colony ship
                                for (int16_t s = 0; s < static_cast<int16_t>(state.ship_slots.size()); ++s) {
                                    if (state.ship_slots[s] == ::game::NO_SHIP) continue;
                                    s_ship_data* ship = &ship_slots::At(state, s);
                                    if (ship->mission == 4 && ship->owner == owner && game::Ship_Orbit_Row(state, ship->position) == i) {
                                        ship->mission = 0;
                                    }
                                }
                                SHIPS::Kill_Ship(state, *colony_ship_ptr);
                                if (&state == &game::current_state) MAINSCR::Update_Ship_Icons_In_Between_Turns();
                            } else {
                                // Consumed an existing colony base building
                                ERICNET::Remove_Building(state, colony_base_id, BUILDING_COLONY_BASE);
                            }
                            // Continue checking system (logic loops to see if more ships/bases exist)
                        }
                    }
                } else {
                    done_with_star = true;
                }
            }
        }
    }

    void __cdecl All_AI_Colonize() {
        All_AI_Colonize(game::current_state);
    }

    void All_AI_Colonize(game::s_game_state& state) {
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& player = state.players[i];
            if (player.objectives != PLAYER_OBJECTIVE_HUMAN) {
                AI_Colonize(state, player.id);
            }
        }
    }

    static bool Make_New_Colony_Or_Outpost(game::s_game_state& state, game::id_planet planet_id,
        game::id_player owner, bool is_outpost, bool require_reservation) {
        const auto target = state.planets.find(planet_id);
        if (target == state.planets.end() || owner.id >= MAX_PLAYERS) return false;
        auto& player = state.players[owner.id];
        auto* planet = &target->second;
        const bool is_reused = planet->colony_id != game::NO_COLONY;
        if (state.creation_budget.enabled && !is_reused) {
            const auto priority = factions::Player(state.stars.at(planet->star_id).colonize_player);
            if (priority != game::NO_PLAYER && priority != owner) return false;
        }
        if (is_reused) {
            const auto existing = state.colonies.find(planet->colony_id);
            if (is_outpost || existing == state.colonies.end() || existing->second.owner != owner ||
                !existing->second.outpost_flag || existing->second.planet_id != planet_id) return false;
        }
        auto& reservations = state.colony_reservations[owner.id];
        const bool legacy_reservation = require_reservation && !state.creation_budget.enabled;
        if (!is_reused && legacy_reservation && reservations.empty()) return false;
        const auto reserved = is_reused ? planet->colony_id : legacy_reservation ? reservations.front() : game::NO_COLONY;
        const auto colony_id = INITGAME::Init_Colony(state, reserved, planet_id, owner);
        if (colony_id == game::NO_COLONY) return false;
        if (!is_reused && legacy_reservation) reservations.erase(reservations.begin());
        auto* colony = &state.colonies.at(colony_id);

        colony->allocated_to = game::NO_PLAYER;

        if (is_outpost == 0) {
            colony->n_pops = 1;

            if (first_pop_to_production != 0 ||
                planet->food_per_farmer < 1 ||
                player.traits[TRAIT_EATS_MINERALS] != 0 ||
                player.traits[TRAIT_CYBERNETIC] != 0) {
                colony->pop[0].profession = POP::PROF_WORKER;
            } else {
                colony->pop[0].profession = POP::PROF_FARMER;
            }

            colony->pop[0].group = static_cast<uint8_t>(colony->owner.id);
            colony->pop[0].original_owner = colony->owner;
            colony->pop[0].assigned = true;

            if (planet->planet_special == SYSTEM_SPECIAL_NATIVES) {
                for (int32_t i = 1; i < 4; ++i) {
                    colony->pop[i] = {
                        .group = POP::RACE_NATIVE,
                        .assigned = true,
                        .original_owner = colony->owner,
                    };
                }
                colony->n_pops = 4;
                planet->planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
                state.stars.at(planet->star_id).system_special = SYSTEM_SPECIAL_NO_SPECIAL;
            }

            if (is_reused) {
                colony->buildings[BUILDING_MARINE_BARRACKS] = 1;
            }

            COLCALC::Recalculate_Colony_And_Player(state, colony_id);
            colony->just_produced = COLONY_PRODUCTION_JUST_COLONIZED;
            if (player.home_planet_id == game::NO_PLANET) {
                player.home_planet_id = planet_id;
            }
        } else {
            colony->outpost_flag = 1;
            colony->n_pops = 0;
            colony->climate = planet->planet_type == PLANET_TYPE_PLANET
                ? planet->climate
                : PLANET_CLIMATE_BARREN;
        }

        colony->producing[0] = COLONY_PRODUCTION_NONE;
        COLCALC::Compute_Star_Colony_Stuff(state, state.stars.at(planet->star_id));
        return true;
    }

    bool __cdecl Make_New_Colony(game::id_planet planet_id, game::id_player player_key) {
        return Make_New_Colony_Or_Outpost(game::current_state, planet_id, player_key, false);
    }

    bool __cdecl Make_New_Outpost(game::id_planet planet_id, game::id_player player_key) {
        return Make_New_Colony_Or_Outpost(game::current_state, planet_id, player_key, true);
    }

    bool Found_Settlement(game::s_game_state& world, game::id_planet site, game::id_player player, bool outpost) {
        return Make_New_Colony_Or_Outpost(world, site, player, outpost);
    }

    bool Order_Settlement(game::s_game_state& world, game::id_ship key, game::id_planet site,
        game::id_player player, const s_ship_move_info& route) {
        const auto ship = world.ships.find(key);
        const auto planet = world.planets.find(site);
        if (player.id >= MAX_PLAYERS || !route.moving || ship == world.ships.end() || planet == world.planets.end() ||
            ship->second.owner != factions::From_Player(player) || ship->second.status >= 3 ||
            (ship->second.d.ship_type != SHIP_TYPE_COLONY && ship->second.d.ship_type != SHIP_TYPE_OUTPOST)) return false;
        const game::id_ship keys[] = {key};
        if (!SHIPMOVE::Order_Fleet_Move(world, keys, {game::e_star_destination::star, planet->second.star_id}, &route)) return false;
        ship->second.colonization_target = site;
        return true;
    }

    bool Found_From_Ship(game::id_ship key, game::id_star source, game::id_planet site, game::id_player player_key, bool outpost) {
        return Found_From_Ship(game::current_state, key, source, site, player_key, outpost);
    }

    bool Found_From_Ship(game::s_game_state& state, game::id_ship key, game::id_star source, game::id_planet site, game::id_player player_key, bool outpost) {
        if (player_key.id >= MAX_PLAYERS) return false;
        const auto ship_entry = state.ships.find(key);
        auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;
        const auto planet = state.planets.find(site);
        if (!ship || ship->owner != factions::From_Player(player_key) || ship->status != 0 ||
            ship->d.ship_type != (outpost ? SHIP_TYPE_OUTPOST : SHIP_TYPE_COLONY) ||
            ship->position.Get() != game::s_ship_location{game::e_ship_location::at_star, source} ||
            !state.stars.contains(source) || planet == state.planets.end() || planet->second.star_id != source) return false;
        if (!Make_New_Colony_Or_Outpost(state, site, player_key, outpost)) return false;
        // The main-screen flow marks the consumed hull for later cleanup.
        entity_allocation::Retire_Ship(state, *ship);
        return true;
    }

    void Make_Debug_Colony(game::id_planet planet_id, game::id_player player_key) {
        Make_New_Colony_Or_Outpost(game::current_state, planet_id, player_key, false, false);
    }
} // namespace COLONIZE
