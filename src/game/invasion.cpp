#include "pch.h"
#include "msg_queue.h"

using game::current_state;

namespace invasion {
    static void Check_Rebellion(game::s_game_state& state, game::id_colony colony_id, s_colony* colony);
    static void Resolve_Rebellion_Troops(game::s_game_state& state, const s_invasion_side_info& info);
    static void Get_Rebellion_Info(const game::s_game_state& state, game::id_player rebel, int16_t marines_count,
        game::id_colony colony_id, s_colony* colony, s_invasion_side_info* side_a, s_invasion_side_info* side_b);
    static void Change_Pop_Ownership(game::s_game_state& state, game::id_colony colony_id, game::id_player new_owner);
    static void Transfer_Colony_After_Ground_Combat(game::s_game_state& state, game::id_colony colony_id,
        s_colony* colony, game::id_player new_owner);

    void __cdecl Compute_Player_Ground_Combat_Bonuses(game::owner_slot owner, s_invasion_player_bonuses* bonuses, int8_t is_defender) {
        Compute_Player_Ground_Combat_Bonuses(current_state, owner, bonuses, is_defender, current_state.rules.game_difficulty);
    }

    void Compute_Player_Ground_Combat_Bonuses(const game::s_game_state& world, game::owner_slot owner,
        s_invasion_player_bonuses* bonuses, int8_t is_defender, int16_t difficulty) {
        const auto player_idx = owner.code;
        *bonuses = {};
        if (player_idx < 0) return;

        if (player_idx >= MAX_PLAYERS) {
            bonuses->antigrav_bonus = troop.bonus.anti_grav_harness;
            bonuses->battleoids_bonus = troop.bonus.battleoids;
            bonuses->has_battleoids = 1;
            bonuses->powered_armor_bonus = troop.bonus.powered_armor;
            bonuses->has_powered_armor = 1;
            bonuses->best_armor_tech_app_id = (uint8_t)TECHDATA::armor[ARMOR_XENTRONIUM_ARMOR].tech_app_id;
            bonuses->troop_bonus = TECHDATA::armor[ARMOR_XENTRONIUM_ARMOR].troops_bonus;
            bonuses->rifle_tech_app_id = (uint8_t)TECHDATA::rifles[RIFLE_PLASMA_RIFLE].tech_app_id;
            bonuses->rifle_bonus = TECHDATA::rifles[RIFLE_PLASMA_RIFLE].bonus;
            bonuses->personal_shield_tech_app_id = (uint8_t)TECHDATA::personal_shields[PERSONAL_SHIELD_PERSONAL_SHIELD].tech_app_id;
            bonuses->personal_shield_bonus = troop.bonus.personal_shield;
            bonuses->difficulty_bonus = (difficulty * 2) - 4;
            return;
        }

        const s_player* player = &world.players[player_idx];

        if (player->tech_applications[TECH_APP_ANTI_GRAV_HARNESS] == TECH_RESEARCH_STATUS_RESEARCHED) {
            bonuses->antigrav_bonus = troop.bonus.anti_grav_harness;
        }
        if (player->tech_applications[TECH_APP_BATTLEOIDS] == TECH_RESEARCH_STATUS_RESEARCHED) {
            bonuses->battleoids_bonus = troop.bonus.battleoids;
            bonuses->has_battleoids = 1;
        }
        if (player->tech_applications[TECH_APP_POWERED_ARMOR] == TECH_RESEARCH_STATUS_RESEARCHED) {
            bonuses->powered_armor_bonus = troop.bonus.powered_armor;
            bonuses->has_powered_armor = 1;
        }

        int armor_idx = aitech::Player_Best_Armor(TECHDATA::armor, player);
        bonuses->best_armor_tech_app_id = (uint8_t)TECHDATA::armor[armor_idx].tech_app_id;
        bonuses->troop_bonus = TECHDATA::armor[armor_idx].troops_bonus;

        int rifle_idx = aitech::Player_Best_Rifle(TECHDATA::rifles, player);
        bonuses->rifle_tech_app_id = (uint8_t)TECHDATA::rifles[rifle_idx].tech_app_id;
        bonuses->rifle_bonus = TECHDATA::rifles[rifle_idx].bonus;

        int shield_idx = aitech::Player_Best_Personal_Shield(TECHDATA::personal_shields, player);
        bonuses->personal_shield_tech_app_id = (uint8_t)TECHDATA::personal_shields[shield_idx].tech_app_id;
        bonuses->personal_shield_bonus = shield_idx == PERSONAL_SHIELD_PERSONAL_SHIELD
            ? troop.bonus.personal_shield
            : 0;

        bonuses->ground_combat_bonus = player->traits[TRAIT_GROUND_COMBAT_BONUS];

        if (player->traits[TRAIT_HEAVY_G_WORLD] != 0) {
            bonuses->heavy_g_bonus = (int8_t)troop.bonus.high_g_hits;
        } else if (player->traits[TRAIT_LOW_G_WORLD] != 0) {
            bonuses->low_g_penalty = troop.bonus.low_g;
        }

        if (player->traits[TRAIT_SUBTERRANEAN] != 0 && is_defender != 0) {
            bonuses->subterranean_bonus = (int8_t)troop.bonus.subterranean;
        }

        if (player->objectives == PLAYER_OBJECTIVE_HUMAN) {
            bonuses->difficulty_bonus = 0;
        } else {
            bonuses->difficulty_bonus = difficulty - 2;
        }
    }

    void __cdecl Compute_Colony_Officer_Bonus(s_colony* colony, s_invasion_player_bonuses* bonuses) {
        Compute_Colony_Officer_Bonus(current_state, colony, bonuses);
    }

    void Compute_Colony_Officer_Bonus(const game::s_game_state& state, const s_colony* colony, s_invasion_player_bonuses* bonuses) {
        const auto leader_idx = COLCALC::Colony_Officer(state, colony);

        if (leader_idx != game::NO_LEADER) {
            const auto* leader = &state.leaders.at(leader_idx.id);

            if (leader->general_skills & LEADER_GENERAL_SKILL_COMMANDO2) {
                int16_t level = OFFICER::Owned_Officer_Level(state, leader_idx);
                bonuses->officer_bonus = ground_commando_defender_x5
                    ? ((level + 1) * 15) / 2
                    : (level + 1) * 3;
            } else if (leader->general_skills & LEADER_GENERAL_SKILL_COMMANDO) {
                int16_t level = OFFICER::Owned_Officer_Level(state, leader_idx);
                bonuses->officer_bonus =
                    (level + 1) * (ground_commando_defender_x5 ? 5 : 2);
            }

            if (bonuses->officer_bonus > 0) {
                bonuses->officer_id = leader_idx;
            }
        }
    }

    static void Compute_Attacker_Officer_Bonus(const game::s_game_state& world,
        std::span<const game::id_ship> keys, s_invasion_player_bonuses* bonuses) {
        for (size_t i = keys.size(); i > 0; --i) {
            const auto ship_entry = world.ships.find(keys[i - 1]);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (!ship || ship->status != 0) continue;
            const auto officer_idx = game::Arrived_Captain(world, *ship);
            if (officer_idx == game::NO_LEADER) continue;
            const auto& leader = world.leaders.at(officer_idx.id);
            int16_t bonus = 0;
            if ((leader.general_skills & LEADER_GENERAL_SKILL_COMMANDO2) != 0) {
                const auto level = OFFICER::Owned_Officer_Level(world, officer_idx);
                bonus = ground_commando_attacker_x2 ? (level + 1) * 3 : (level * 15 + 16) / 2;
            } else if ((leader.general_skills & LEADER_GENERAL_SKILL_COMMANDO) != 0) {
                const auto level = OFFICER::Owned_Officer_Level(world, officer_idx);
                bonus = (level + 1) * (ground_commando_attacker_x2 ? 2 : 5);
            }
            if (bonuses->officer_bonus < bonus) {
                bonuses->officer_bonus = bonus;
                bonuses->officer_id = officer_idx;
            }
        }
    }

    void Compute_Attacker_Officer_Bonus(std::span<const game::id_ship> keys, s_invasion_player_bonuses* bonuses) {
        Compute_Attacker_Officer_Bonus(current_state, keys, bonuses);
    }

    void __cdecl Compute_Ground_Combat_Info(s_invasion_side_info* side, s_invasion_player_bonuses* own_mods, s_invasion_player_bonuses* opponent_mods) {
        int16_t base_strength = (uint8_t)own_mods->troop_bonus +
            (uint8_t)own_mods->personal_shield_bonus +
            (uint8_t)own_mods->rifle_bonus +
            (uint8_t)own_mods->antigrav_bonus;

        int16_t global_mod = own_mods->ground_combat_bonus +
            own_mods->low_g_penalty +
            (uint8_t)own_mods->subterranean_bonus +
            own_mods->difficulty_bonus +
            own_mods->officer_bonus;

        for (int16_t i = 0; i < 4; ++i) {
            if (i == 3) {
                if (opponent_mods != nullptr) {
                    side->unit_strengths[i] = (uint8_t)opponent_mods->troop_bonus +
                        (uint8_t)opponent_mods->personal_shield_bonus +
                        (uint8_t)opponent_mods->rifle_bonus +
                        (uint8_t)opponent_mods->antigrav_bonus;
                } else {
                    side->unit_strengths[i] = 0;
                }
            } else {
                side->unit_strengths[i] = base_strength;
            }

            side->unit_strengths[i] += global_mod;
            side->unit_hps[i] = own_mods->heavy_g_bonus + 1;

            switch (i) {
                case 0:
                    side->unit_strengths[i] += troop.type.tanks;
                    side->unit_hps[i]++;
                    side->unit_strengths[i] += (uint8_t)own_mods->battleoids_bonus;
                    side->unit_hps[i] += own_mods->has_battleoids *
                        (int8_t)troop.bonus.battleoids_hits;
                    break;
                case 1:
                    side->unit_strengths[i] += (uint8_t)own_mods->powered_armor_bonus;
                    side->unit_hps[i] += own_mods->has_powered_armor *
                        (int8_t)troop.bonus.powered_armor_hits;
                    break;
                case 2:
                    side->unit_strengths[i] += troop.type.militia;
                    break;
                case 3:
                    side->unit_strengths[i] += troop.type.rebels;
                    break;
            }
        }

        side->round_hit_unit_type = -1;
        side->round_killed_unit_type = -1;
        side->current_troop_type_idx = 0;

        Find_Troops(side);
    }

    void __cdecl Get_Boarding_Info(game::owner_slot attacker, int16_t attacker_unit_count, int16_t attacker_additional_modifier, game::owner_slot defender, int16_t defender_unit_count, int16_t defender_additional_modifier, s_invasion_side_info* side_a, s_invasion_side_info* side_b) {
        memset(side_a, 0, sizeof(s_invasion_side_info));
        side_a->colony_id = game::NO_COLONY;
        side_a->faction = attacker;
        side_a->opponent = defender;
        side_a->n_ships = 0;
        side_a->unit_counts[1] = attacker_unit_count;

        memset(side_b, 0, sizeof(s_invasion_side_info));
        side_b->colony_id = game::NO_COLONY;
        side_b->faction = defender;
        side_b->opponent = attacker;
        side_b->n_ships = 0;
        side_b->unit_counts[1] = defender_unit_count;

        invasion::Compute_Player_Ground_Combat_Bonuses(attacker, &side_a->combat_modifiers, 0);
        side_a->combat_modifiers.officer_bonus = attacker_additional_modifier;

        invasion::Compute_Player_Ground_Combat_Bonuses(defender, &side_b->combat_modifiers, 0);
        side_b->combat_modifiers.officer_bonus = defender_additional_modifier;

        invasion::Compute_Ground_Combat_Info(side_a, &side_a->combat_modifiers, &side_b->combat_modifiers);
        invasion::Compute_Ground_Combat_Info(side_b, &side_b->combat_modifiers, &side_a->combat_modifiers);
    }

    void __cdecl Check_All_Rebellions() {
        Check_All_Rebellions(current_state);
    }

    void Check_All_Rebellions(game::s_game_state& state) {
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            auto& colony = roster_colony;
            if (legacy_world::Encode_Player_Slot(colony.owner) != -1 && colony.outpost_flag == 0) {
                Check_Rebellion(state, roster_id, &colony);
            }
        }
    }

    static void Ground_Combat_Round(game::s_game_state& state, s_invasion_side_info* side1, s_invasion_side_info* side2, s_ground_combat_roll_caps roll_caps) {
        int16_t roll1 = side1->unit_strengths[(uint8_t)side1->current_troop_type_idx] + (roll_caps.attacker ? (int16_t)game_random::Random(state, roll_caps.attacker) : 0);
        int16_t roll2 = side2->unit_strengths[(uint8_t)side2->current_troop_type_idx] + (roll_caps.defender ? (int16_t)game_random::Random(state, roll_caps.defender) : 0);

        side1->round_hit_unit_type = -1;
        side1->round_killed_unit_type = -1;

        if (roll2 >= roll1) {
            uint8_t idx = (uint8_t)side1->current_troop_type_idx;
            side1->current_unit_damage++;

            if (side1->unit_hps[idx] == side1->current_unit_damage) {
                side1->round_killed_unit_type = idx;
                side1->unit_counts[idx]--;
                side1->current_unit_damage = 0;

                if (side1->unit_counts[idx] == 0) {
                    Find_Troops(side1);
                }
            } else {
                side1->round_hit_unit_type = idx;
            }
        }

        side2->round_hit_unit_type = -1;
        side2->round_killed_unit_type = -1;

        if (roll2 <= roll1) {
            uint8_t idx = (uint8_t)side2->current_troop_type_idx;
            side2->current_unit_damage++;

            if (side2->unit_hps[idx] == side2->current_unit_damage) {
                side2->round_killed_unit_type = idx;
                side2->unit_counts[idx]--;
                side2->current_unit_damage = 0;

                if (side2->unit_counts[idx] == 0) {
                    Find_Troops(side2);
                }
            } else {
                side2->round_hit_unit_type = idx;
            }
        }
    }

    void __cdecl Ground_Combat_Round(s_invasion_side_info* side1, s_invasion_side_info* side2, s_ground_combat_roll_caps roll_caps) {
        Ground_Combat_Round(current_state, side1, side2, roll_caps);
    }

    void Resolve_Ground_Combat(game::s_game_state& state, s_invasion_side_info* side_a, s_invasion_side_info* side_b, s_ground_combat_roll_caps roll_caps) {
        while ((uint8_t)side_a->current_troop_type_idx < 4 &&
            (uint8_t)side_b->current_troop_type_idx < 4) {
            Ground_Combat_Round(state, side_a, side_b, roll_caps);
        }
    }

    void __cdecl Resolve_Ground_Combat(s_invasion_side_info* side_a, s_invasion_side_info* side_b, s_ground_combat_roll_caps roll_caps) {
        Resolve_Ground_Combat(current_state, side_a, side_b, roll_caps);
    }

    void __cdecl Find_Troops(s_invasion_side_info* side_info) {
        uint8_t idx = (uint8_t)side_info->current_troop_type_idx;
        while (idx < UNIT_COUNT && side_info->unit_counts[idx] == 0) {
            idx++;
        }

        side_info->current_troop_type_idx = (int8_t)idx;
        side_info->current_unit_damage = 0;
    }

    /**
 * @brief Assigns a new home planet to a player by selecting their colony with the largest population.
 * 
 * @param player The player receiving the new home planet.
 * @param excluded_colony_idx An index of a colony to exclude from the search (usually the one being lost).
 */
    void __cdecl Assign_New_Home_Planet(game::s_game_state& state, game::id_player player, game::id_colony excluded_colony) {
        if (player.id >= MAX_PLAYERS) return;
        int max_pops = 0;
        auto home = game::NO_PLANET;
        for (const auto& [id, colony] : game::Colonies_In_Slot_Order(state)) {
            if (id == excluded_colony || colony.owner != player || colony.outpost_flag) continue;
            const auto pops = static_cast<uint8_t>(colony.n_pops);
            if (pops >= max_pops) {
                max_pops = pops;
                home = colony.planet_id;
            }
        }
        state.players[player.id].home_planet_id = home;
    }

    int Unload_Transports(s_colony& colony, std::span<const game::id_ship> transports) {
        return Unload_Transports(current_state, colony, transports);
    }

    int Unload_Transports(game::s_game_state& state, s_colony& colony, std::span<const game::id_ship> transports) {
        const auto planet = state.planets.find(colony.planet_id);
        if (legacy_world::Encode_Player_Slot(colony.owner) < 0 || legacy_world::Encode_Player_Slot(colony.owner) >= MAX_PLAYERS || planet == state.planets.end()) return 0;
        const game::s_ship_location orbit{game::e_ship_location::at_star, planet->second.star_id};
        int count = 0;
        const int limit = Colony_Infantry_Limit(state, &colony);
        for (const auto key : transports) {
            if (colony.military[0] >= limit) break;
            const auto ship_entry = state.ships.find(key);
            auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;
            if (!ship || factions::Legacy_Code(ship->owner) != legacy_world::Encode_Player_Slot(colony.owner) || ship->status != 0 || ship->d.ship_type != SHIP_TYPE_TRANSPORT ||
                ship->position.Get() != orbit) continue;
            SHIPS::Kill_Ship(state, *ship);
            colony.military[0] += 4;
            ++count;
        }

        COLCALC::Update_Player_Stats(state, &state.players.at(colony.owner.id));

        return count;
    }

    void __cdecl Check_Rebellion(game::id_colony colony_id, s_colony* colony) {
        Check_Rebellion(current_state, colony_id, colony);
    }

    static void Check_Rebellion(game::s_game_state& state, game::id_colony colony_id, s_colony* colony) {
        if (colony->occupation_policy == 4) {
            return;
        }

        uint8_t rebel_weights[MAX_PLAYERS] = {0};
        int total_rebel_pop = 0;

        if (colony->n_pops != 0) {
            for (int i = 0; i < colony->n_pops; i++) {
                const auto& pop = colony->pop[i];
                if (pop.conquered) {
                    const auto player = POP::Group_Player(pop);
                    if (player != game::NO_PLAYER && !state.players[player.id].eliminated) {
                        total_rebel_pop++;
                        rebel_weights[player.id]++;
                    }
                }
            }
        }

        if (total_rebel_pop <= 0) {
            return;
        }

        const int16_t rebel_slot = RUSS::Get_Weighted_Choice_Char(state, rebel_weights, state.player_count);
        if (rebel_slot < 0 || rebel_slot >= MAX_PLAYERS) return;
        const auto rebel_player = state.players[rebel_slot].id;

        int chance = total_rebel_pop * 10;

        if (state.players.at(colony->owner.id).objectives == PLAYER_OBJECTIVE_HUMAN &&
            state.players[rebel_player.id].objectives != PLAYER_OBJECTIVE_HUMAN) {
            chance += state.rules.game_difficulty * 4 - 8;
        }

        if (colony->buildings[BUILDING_ALIEN_CONTROL_CENTER] != 0) {
            chance /= 2;
        }

        if (colony->occupation_policy == 0) {
            chance *= 2;
        }

        if ((int32_t)game_random::Random(state, 1000) <= chance) {
            int rebel_count = game_random::Random(state, total_rebel_pop);
            s_invasion_side_info rebel_side;
            s_invasion_side_info defender_side;

            Get_Rebellion_Info(state, rebel_player, rebel_count, colony_id, colony, &rebel_side, &defender_side);
            Resolve_Ground_Combat(state, &rebel_side, &defender_side, classic_ground_combat_roll_caps);

            s_MSG msg = {};
            msg.msg_type = MSG_TYPE_COLONY;
            msg.u.colony.planet_id = colony->planet_id;
            msg.u.colony.subtype = MSG_COLONY_SUBTYPE_REBELLION;
            msg.u.colony.c.rebels.owner_player = rebel_player;
            msg.u.colony.c.rebels.rebels = (int8_t)rebel_count;
            msg.u.colony.c.rebels.lost = (int8_t)(rebel_count - rebel_side.unit_counts[3]);

            MSG_QUEUE::Add(state, colony->owner, msg);
            MSG_QUEUE::Add(state, rebel_player, msg);

            if (rebel_side.current_troop_type_idx < 4) {
                Transfer_Colony_After_Ground_Combat(state, colony_id, colony, factions::Player(rebel_side.faction.get()));
                Resolve_Rebellion_Troops(state, rebel_side);
                colony->just_produced = COLONY_PRODUCTION_JUST_LIBERATED;
            }
        }
    }

    void __cdecl Get_Rebellion_Info(game::id_player rebel, int16_t marines_count, game::id_colony colony_id, s_colony* colony, s_invasion_side_info* side_a, s_invasion_side_info* side_b) {
        Get_Rebellion_Info(current_state, rebel, marines_count, colony_id, colony, side_a, side_b);
    }

    static void Get_Rebellion_Info(const game::s_game_state& state, game::id_player rebel, int16_t marines_count,
        game::id_colony colony_id, s_colony* colony, s_invasion_side_info* side_a, s_invasion_side_info* side_b) {
        memset(side_a, 0, sizeof(s_invasion_side_info));

        side_a->faction = factions::From_Player(rebel);
        side_a->opponent = factions::From_Player(colony->owner);
        side_a->n_ships = 0;
        side_a->colony_id = colony_id;
        side_a->unit_counts[3] = marines_count;

        memset(side_b, 0, sizeof(s_invasion_side_info));

        side_b->faction = factions::From_Player(colony->owner);
        side_b->opponent = side_a->faction;
        side_b->n_ships = 0;
        side_b->colony_id = colony_id;
        side_b->unit_counts[0] = colony->military[1]; // Tanks
        side_b->unit_counts[1] = colony->military[0]; // Infantry
        side_b->unit_counts[2] = Colony_N_Militia(colony);

        Compute_Player_Ground_Combat_Bonuses(state, side_a->faction.get(), &side_a->combat_modifiers, 0, state.rules.game_difficulty);
        side_a->combat_modifiers.officer_bonus = 0;

        Compute_Player_Ground_Combat_Bonuses(state, side_b->faction.get(), &side_b->combat_modifiers, 1, state.rules.game_difficulty);
        Compute_Colony_Officer_Bonus(state, colony, &side_b->combat_modifiers);

        Compute_Ground_Combat_Info(side_a, &side_a->combat_modifiers, &side_b->combat_modifiers);
        Compute_Ground_Combat_Info(side_b, &side_b->combat_modifiers, &side_a->combat_modifiers);
    }

    void __cdecl Resolve_Rebellion_Troops(s_invasion_side_info info) {
        Resolve_Rebellion_Troops(current_state, info);
    }

    static void Resolve_Rebellion_Troops(game::s_game_state& state, const s_invasion_side_info& info) {
        s_colony* colony = &state.colonies.at(info.colony_id.get());
        int16_t limit = (int16_t)Colony_Infantry_Limit(state, colony);

        if (info.unit_counts[3] < 4) {
            colony->military[0] = info.unit_counts[3];
        } else {
            colony->military[0] = 4;
        }

        if (colony->military[0] >= limit) {
            colony->military[0] = limit;
        }

        COLCALC::Compute_Star_Colony_Stuff(state, state.stars.at(state.planets.at(colony->planet_id).star_id));
    }

    static void Resolve_Invasion_Troops(game::s_game_state& world, const s_invasion_side_info& info,
        std::span<const game::id_ship> keys) {
        auto* colony = &world.colonies.at(info.colony_id.get());
        int16_t limit = (int16_t)Colony_Infantry_Limit(world, colony);

        colony->military[0] = 1;
        int16_t remaining_infantry = info.unit_counts[1] - 1;

        for (const auto key : keys) {
            const auto ship_entry = world.ships.find(key);
            auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->status == 0 && factions::Legacy_Code(ship->owner) == info.faction.get().code && ship->d.ship_type == SHIP_TYPE_TRANSPORT) {
                if (remaining_infantry < 4) SHIPS::Kill_Ship(world, *ship);
                else remaining_infantry -= 4;
            }
        }

        int16_t final_infantry = colony->military[0] + remaining_infantry;
        colony->military[0] = final_infantry;

        if (final_infantry >= limit) {
            colony->military[0] = limit;
        }

        const auto planet_idx = colony->planet_id;

        COLCALC::Compute_Star_Colony_Stuff(world, world.stars.at(world.planets.at(planet_idx).star_id));
    }

    static void Transfer_Colony_After_Ground_Combat(game::s_game_state& state, game::id_colony colony_id,
        s_colony* colony, game::id_player new_owner) {
        if (new_owner.id >= MAX_PLAYERS || colony->owner.id >= MAX_PLAYERS) return;
        const auto old_owner_idx = colony->owner.id;
        const auto new_owner_idx = new_owner.id;
        const auto colony_idx = colony_id;

        // Increase war losses for the old owner against the new owner
        state.players[old_owner_idx].colony_war_losses[new_owner_idx] += 10;

        Change_Pop_Ownership(state, colony_idx, new_owner);

        const int16_t captured_satellite = &state == &current_state ? COMBINIT::Take_Captured_Satellite(colony_idx) : -1;
        if (captured_satellite != -1) {
            ERICNET::Add_Building(state, colony_idx, captured_satellite);
        }

        // Remove defensive/security buildings upon capture
        if (colony->buildings[BUILDING_ARMOR_BARRACKS] != 0) {
            ERICNET::Remove_Building(state, colony_idx, BUILDING_ARMOR_BARRACKS);
        }
        if (colony->buildings[BUILDING_MARINE_BARRACKS] != 0) {
            ERICNET::Remove_Building(state, colony_idx, BUILDING_MARINE_BARRACKS);
        }
        if (colony->buildings[BUILDING_ALIEN_CONTROL_CENTER] != 0) {
            ERICNET::Remove_Building(state, colony_idx, BUILDING_ALIEN_CONTROL_CENTER);
        }

        // Reset military units and roundoff buffers
        colony->military[0] = 0;
        colony->infantry_roundoff = 0;
        colony->military[1] = 0;
        colony->tank_roundoff = 0;

        // Record captured population for the new owner
        state.players[new_owner_idx].captured_population += (uint8_t)colony->n_pops;
    }

    void Change_Colony_Ownership(game::s_game_state& state, game::id_colony colony_id,
        s_colony* colony, game::id_player new_owner, s_battle_results_info* results,
        const game::s_tech_grant_context& tech_grant) {
        if (new_owner.id >= MAX_PLAYERS || colony->owner.id >= MAX_PLAYERS) return;
        const auto old_owner_idx = colony->owner.id;
        const auto new_owner_idx = new_owner.id;
        Transfer_Colony_After_Ground_Combat(state, colony_id, colony, new_owner);

        if (results != nullptr) {
            auto& recipient = state.players[new_owner_idx];
            const auto& previous = state.players[old_owner_idx];
            const auto may_get = [&](int app) {
                return COLCALC::Player_May_Get_Tech_App(&recipient, app,
                    state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0);
            };
            const auto grant = [&](int16_t app) {
                COLCALC::Player_Gets_Tech_App(state, &recipient, app,
                    &state == &current_state ? MOX::Tech_Grant_Context() : tech_grant);
            };
            int16_t captured_techs[4] = {0};
            uint16_t weights[TECH_APP_COUNT];
            int32_t captured_count = 0;
            int32_t building_chance;

            if (recipient.objectives == PLAYER_OBJECTIVE_HUMAN) {
                building_chance = settings.technology_chance.building_player;
            } else {
                building_chance = state.rules.game_difficulty * 5 +
                    settings.technology_chance.building_ai;
            }

            for (int32_t i = 0; i < BUILDING_COUNT; ++i) {
                if (colony->buildings[i] != 0) {
                    int16_t tech_app = TECHDATA::buildings[i].tech_app;
                    if (may_get(tech_app)) {
                        if ((int32_t)game_random::Random(state, 1000) <=
                            (building_chance / (captured_count + 1))) {
                            captured_techs[captured_count] = tech_app;
                            captured_count++;
                            grant(tech_app);

                            if (captured_count >= 4) {
                                break;
                            }
                        }
                    }
                }
            }

            if (captured_count < 4) {
                int32_t population_chance;
                if (recipient.objectives == PLAYER_OBJECTIVE_HUMAN) {
                    population_chance = settings.technology_chance.population_player;
                } else {
                    population_chance = state.rules.game_difficulty * 5 +
                        settings.technology_chance.population_ai;
                }

                memset(weights, 0, sizeof(weights));
                for (int32_t i = 0; i < 204; ++i) {
                    if (previous.tech_applications[i] == TECH_RESEARCH_STATUS_RESEARCHED) {
                        if (may_get(i)) {
                            weights[i] = 1;
                        }
                    }
                }

                int32_t n_tries = (uint8_t)colony->n_pops;
                while (n_tries > 0 && captured_count < 4) {
                    if ((int32_t)game_random::Random(state, 1000) <=
                        (population_chance / (captured_count + 1))) {
                        const auto tech = RUSS::Choose_Weighted_Index_U16(state, weights, 204);
                        if (!tech) {
                            n_tries = 0; // No more techs to capture
                        } else {
                            const auto tech_id = static_cast<int16_t>(*tech);
                            weights[tech_id] = 0;
                            captured_techs[captured_count] = tech_id;
                            captured_count++;
                            grant(tech_id);
                        }
                    }
                    n_tries--;
                }
            }

            memcpy(results->captured_techs_data, captured_techs, captured_count * sizeof(int16_t));
            results->captured_tech_id = (int16_t)captured_count;
            results->captured_tech_planet_id = colony->planet_id;
        }
    }

    void __cdecl Change_Colony_Ownership(game::id_colony colony_id, s_colony* colony, game::id_player new_owner, s_battle_results_info* results) {
        Change_Colony_Ownership(current_state, colony_id, colony, new_owner, results, MOX::Tech_Grant_Context());
    }

    void __cdecl Change_Pop_Ownership(game::id_colony colony_idx, game::id_player new_owner) {
        Change_Pop_Ownership(current_state, colony_idx, new_owner);
    }

    static void Change_Pop_Ownership(game::s_game_state& state, game::id_colony colony_idx, game::id_player new_owner) {
        s_colony* colony = &state.colonies.at(colony_idx);
        const auto old_owner = colony->owner;
        if (new_owner.id >= MAX_PLAYERS || old_owner.id >= MAX_PLAYERS) return;
        auto& recipient = state.players[new_owner.id];

        BOMB::Handle_Leader_At_Lost_Colony(state, colony_idx);

        state.players[old_owner.id].colony_war_losses[new_owner.id] += (uint8_t)colony->n_pops;

        if (colony->buildings[BUILDING_CAPITOL] != 0) {
            ERICNET::Remove_Building(state, colony_idx, BUILDING_CAPITOL);
        }

        const game::id_planet planet_id = colony->planet_id;
        if (state.players[old_owner.id].home_planet_id == planet_id) {
            invasion::Assign_New_Home_Planet(state, old_owner, colony_idx);
        }

        colony->owner = new_owner;
        COLCALC::Do_Colony_Owner_Change_Star_Colony_Stuff(state, *colony);

        if (recipient.home_planet_id == game::NO_PLANET) {
            recipient.home_planet_id = planet_id;
        }

        colony->auto_building = 0;

        if (recipient.traits[0] / 2 == GOVERNMENT_UNIFICATION / 2) {
            if (colony->buildings[BUILDING_HOLO_SIMULATOR] != 0) {
                ERICNET::Remove_Building(state, colony_idx, BUILDING_HOLO_SIMULATOR);
                recipient.bc += TECHDATA::buildings[BUILDING_HOLO_SIMULATOR].cost / 2;
            }
            if (colony->buildings[BUILDING_PLEASURE_DOME] != 0) {
                ERICNET::Remove_Building(state, colony_idx, BUILDING_PLEASURE_DOME);
                recipient.bc += TECHDATA::buildings[BUILDING_PLEASURE_DOME].cost / 2;
            }
        }

        int n_pops = (uint8_t)colony->n_pops;
        for (int i = 0; i < n_pops; ++i) {
            auto& pop = colony->pop[i];
            if (POP::Group_Player(pop) == new_owner) {
                pop.conquered = false;
                pop.original_owner = new_owner;
            } else if (POP::Is_Android_Or_Native(pop)) {
                pop.original_owner = new_owner;
            } else if (pop.original_owner == new_owner) {
                pop.conquered = false;
            } else if (recipient.traits[TRAIT_TELEPATHIC] != 0) {
                pop.conquered = false;
                pop.original_owner = new_owner;
            } else {
                pop.conquered = true;
            }
        }

        COLCALC::Colony_Environmental_Stuff(state, *colony);
        invasion::Enforce_Population_Limits_At_Colony(state, *colony);
        COLBLDG::Clear_Colony_Queue(state, colony_idx, old_owner);

        colony->production_spent = 0;
        colony->bought_outright = 0;
        colony->just_produced = COLONY_PRODUCTION_JUST_CONQUERED;
        colony->occupation_points = 0;
        colony->occupation_policy = 4;
        colony->buildings[BUILDING_COLONY_BASE] = 0;

        COLCALC::Compute_Star_Colony_Stuff(state, state.stars.at(state.planets.at(colony->planet_id).star_id));

        colony->n_turns_existed = 0;
    }

    void __cdecl Enforce_Population_Limits_At_Colony(s_colony* colony) {
        Enforce_Population_Limits_At_Colony(current_state, *colony);
    }

    void Enforce_Population_Limits_At_Colony(game::s_game_state& world, s_colony& record) {
        auto* colony = &record;
        int16_t race_pop_limit[COLONY_POP_RACE_COUNT];
        uint8_t limit_has_pops[MAX_COLONY_POPULATION];

        memset(limit_has_pops, 0, sizeof(limit_has_pops));
        std::ranges::fill(race_pop_limit, -1);

        for (int i = 0; i < (int)colony->n_pops; ++i) {
            const auto race = colony->pop[i].group;
            if (race >= std::size(race_pop_limit)) continue;
            if (race_pop_limit[race] == -1) {
                race_pop_limit[race] = COLCALC::Colony_Race_Pop_Limit(world, colony, (int16_t)race);
                if (race_pop_limit[race] >= 0 &&
                    race_pop_limit[race] < MAX_COLONY_POPULATION) {
                    limit_has_pops[race_pop_limit[race]] = 1;
                }
            }
        }

        RUSS::Shuffle(world, colony->pop, sizeof(colony->pop[0]), (int16_t)colony->n_pops);

        for (int current_limit = 1;
             current_limit < MAX_COLONY_POPULATION;
             ++current_limit) {
            if (limit_has_pops[current_limit] == 0) {
                continue;
            }

            bool limit_satisfied = false;
            while (!limit_satisfied) {
                s_colony_pop* ptr_race_9 = nullptr;
                s_colony_pop* ptr_diff_orig_owner = nullptr;
                s_colony_pop* ptr_same_orig_owner = nullptr;
                s_colony_pop* ptr_race_8 = nullptr;
                s_colony_pop* ptr_owner_race = nullptr;
                int pops_with_limit = 0;

                for (int i = 0; i < (int)colony->n_pops; ++i) {
                    const auto& pop = colony->pop[i];
                    const auto race = pop.group;
                    if (race < std::size(race_pop_limit) && race_pop_limit[race] <= current_limit) {
                        pops_with_limit++;
                        if (race == 9) {
                            ptr_race_9 = &colony->pop[i];
                        } else if (race == 8) {
                            ptr_race_8 = &colony->pop[i];
                        } else if (POP::Group_Player(pop) == colony->owner) {
                            ptr_owner_race = &colony->pop[i];
                        } else {
                            if (pop.original_owner == colony->owner) {
                                ptr_same_orig_owner = &colony->pop[i];
                            } else {
                                ptr_diff_orig_owner = &colony->pop[i];
                            }
                        }
                    }
                }

                if (pops_with_limit <= current_limit) {
                    limit_satisfied = true;
                } else {
                    colony->n_pops--;
                    s_colony_pop* target_ptr = nullptr;
                    if (ptr_race_9 != nullptr) {
                        target_ptr = ptr_race_9;
                    } else if (ptr_diff_orig_owner != nullptr) {
                        target_ptr = ptr_diff_orig_owner;
                    } else if (ptr_same_orig_owner != nullptr) {
                        target_ptr = ptr_same_orig_owner;
                    } else if (ptr_race_8 != nullptr) {
                        target_ptr = ptr_race_8;
                    } else {
                        target_ptr = ptr_owner_race;
                    }
                    *target_ptr = colony->pop[(int)colony->n_pops];
                }
            }
        }

        if (COLCALC::Colony_Food2_Per_Farmer(world, colony, colony->owner, nullptr) == 0) {
            for (int i = 0; i < (int)colony->n_pops; ++i) {
                auto pop = colony->pop[i];
                if (pop.profession == POP::PROF_FARMER && !POP::Is_Android(pop)) {
                    colony->pop[i].profession = POP::PROF_WORKER;
                }
            }
        }
    }

    void Get_Invasion_Info(const game::s_game_state& world, game::id_player attacker,
        std::span<const game::id_ship> keys, game::id_colony colony_id,
        s_invasion_side_info* attacker_side, s_invasion_side_info* defender_side) {
        const auto* colony = &world.colonies.at(colony_id);
        memset(attacker_side, 0, sizeof(s_invasion_side_info));

        const auto attacking_owner = factions::From_Player(attacker);
        attacker_side->faction = attacking_owner;
        attacker_side->opponent = factions::From_Player(colony->owner);
        attacker_side->colony_id = colony_id;
        std::vector<game::id_ship> active;
        for (const auto key : keys) {
            const auto ship_entry = world.ships.find(key);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (!ship || ship->status != 0 || ship->owner != attacking_owner) continue;
            active.push_back(key);
            if (ship->d.ship_type == SHIP_TYPE_TRANSPORT) attacker_side->unit_counts[1] += 4;
        }
        attacker_side->n_ships = static_cast<int16_t>(active.size());

        memset(defender_side, 0, sizeof(s_invasion_side_info));

        defender_side->faction = factions::From_Player(colony->owner);
        defender_side->opponent = attacker_side->faction;
        defender_side->colony_id = colony_id;
        defender_side->n_ships = attacker_side->n_ships;

        defender_side->unit_counts[0] = colony->military[1];
        defender_side->unit_counts[1] = colony->military[0];
        defender_side->unit_counts[2] = (int16_t)Colony_N_Militia(colony);

        Compute_Player_Ground_Combat_Bonuses(world, attacking_owner, &attacker_side->combat_modifiers, 0, world.rules.game_difficulty);
        Compute_Attacker_Officer_Bonus(world, active, &attacker_side->combat_modifiers);

        Compute_Player_Ground_Combat_Bonuses(world, defender_side->faction.get(), &defender_side->combat_modifiers, 1, world.rules.game_difficulty);
        Compute_Colony_Officer_Bonus(world, colony, &defender_side->combat_modifiers);

        Compute_Ground_Combat_Info(attacker_side, &attacker_side->combat_modifiers, &defender_side->combat_modifiers);
        Compute_Ground_Combat_Info(defender_side, &defender_side->combat_modifiers, &attacker_side->combat_modifiers);
    }

    bool Invade(game::id_player attacker, std::span<const game::id_ship> keys, game::id_colony colony_id, s_battle_results_info* battle_results) {
        return Invade(current_state, attacker, keys, colony_id, *battle_results, MOX::Tech_Grant_Context());
    }

    bool Invade(game::s_game_state& world, game::id_player attacker, std::span<const game::id_ship> keys,
        game::id_colony colony_id, s_battle_results_info& results, const game::s_tech_grant_context& tech_grant) {
        if (attacker.id >= MAX_PLAYERS) return false;
        s_invasion_side_info local_attacker;
        s_invasion_side_info local_defender;

        const auto entry = world.colonies.find(colony_id);
        if (entry == world.colonies.end()) return false;
        auto* colony = &entry->second;

        Get_Invasion_Info(world, attacker, keys, colony_id, &local_attacker, &local_defender);
        if (local_attacker.unit_counts[1] == 0) return false;

        results.attacker_invasion = local_attacker;
        results.defender_invasion = local_defender;

        const bool live = &world == &current_state;
        const auto random_seed = live ? game_random::Get_Random_Seed() : world.random_seed;
        results.captured_tech_id = 0;
        results.ground_defense_strength = (int32_t)random_seed;

        Resolve_Ground_Combat(world, &local_attacker, &local_defender, settings.roll_random_bonus);

        if ((uint8_t)local_attacker.current_troop_type_idx < 4) {
            Change_Colony_Ownership(world, colony_id, colony, attacker, &results, tech_grant);
            Resolve_Invasion_Troops(world, local_attacker, keys);
        } else {
            colony->military[1] = local_defender.unit_counts[0];
            colony->military[0] = local_defender.unit_counts[1];

            for (const auto key : keys) {
                const auto ship_entry = world.ships.find(key);
                auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                if (ship && ship->status == 0 && ship->owner == factions::From_Player(attacker) && ship->d.ship_type == SHIP_TYPE_TRANSPORT) SHIPS::Kill_Ship(world, *ship);
            }
        }

        if (live) MAINSCR::Update_Ship_Icons_In_Between_Turns();
        return true;
    }

    void __cdecl Compute_Colony_Ground_Combat_Info(game::id_colony colony_id, s_colony* colony, s_invasion_side_info* side_info, bool include_rebels) {
        memset(side_info, 0, sizeof(s_invasion_side_info));

        side_info->opponent = factions::From_Legacy(-1);
        side_info->faction = factions::From_Player(colony->owner);
        side_info->n_ships = 0;

        side_info->colony_id = colony_id;

        side_info->unit_counts[0] = colony->military[1];
        side_info->unit_counts[1] = colony->military[0];
        side_info->unit_counts[2] = (int16_t)Colony_N_Militia(colony);

        Compute_Player_Ground_Combat_Bonuses(side_info->faction.get(), &side_info->combat_modifiers, 1);
        Compute_Colony_Officer_Bonus(colony, &side_info->combat_modifiers);
        Compute_Ground_Combat_Info(
            side_info,
            &side_info->combat_modifiers,
            include_rebels ? &side_info->combat_modifiers : nullptr);
    }

} // namespace invasion
