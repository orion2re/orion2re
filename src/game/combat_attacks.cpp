#include "pch.h"
#include "combat_fleets.h"
#include "strategic_combat_state.h"

#include "lua/lua_game.h"

namespace COMBAT {
    int16_t QGet_Target(game::s_game_state& world, const game::s_strategic_combat_state& battle, int16_t ship_idx) {
        const auto* ships = battle.qcombat_data;
        int8_t player = ships[ship_idx].player.code;
        int16_t target_count = 0;

        for (int16_t i = 1; i < battle.combat_total_ship_count; ++i) {
            // Target must belong to another player and be active
            if (ships[i].player.code != player && ships[i].status == 0 /* Active */) {
                target_count++;
            }
        }

        if (target_count != 0) {
            // Preserve target order and one RNG draw without a fixed-size target buffer.
            int random_val = game_random::Random(world, target_count);
            for (int16_t i = 1; i < battle.combat_total_ship_count; ++i) {
                if (ships[i].player.code != player && ships[i].status == 0) {
                    if (--random_val == 0) {
                        return i;
                    }
                }
            }
        }

        // If no ship targets were found, check if we can target the fixed defense (index 0)
        // Only the attacker can target the colony/starbase.
        if (battle.attacking_faction.code == player && battle.cmbt_colony_id != game::NO_COLONY) {
            if (ships[0].status == 0 /* Active */) {
                return 0;
            }
        }

        return -1;
    }

    void Stellar_Converter_Attack(game::s_strategic_combat_state& battle, int16_t target_idx) {
        for (int i = 0; i < 4; ++i) {
            Apply_Damage_To_Qship(
                battle.qcombat_data[target_idx],
                TECHDATA::weapons[WEAPON_STELLAR_CONVERTER].strat_max_damage);
        }
    }

    int16_t QGet_Target_SC(const game::s_strategic_combat_state& battle, int16_t attacker_idx) {
        int8_t attacker_player = battle.qcombat_data[attacker_idx].player.code;
        int16_t target_idx = -1;
        int16_t max_hits_remaining = 0;

        // The loop starts at ship index 1, effectively ignoring index 0
        if (battle.combat_total_ship_count > 1) {
            for (int16_t i = 1; i < battle.combat_total_ship_count; ++i) {
                const auto* ship = &battle.qcombat_data[i];

                // Target must belong to a different player and be active
                if (ship->player.code != attacker_player && ship->status == 0 /* Active */) {
                    int16_t hits_remaining = ship->max_hits - ship->structural_damage;

                    // Prefer targets with the highest remaining hit points
                    if (hits_remaining > max_hits_remaining) {
                        max_hits_remaining = hits_remaining;
                        target_idx = i;
                    }
                }
            }
        }

        return target_idx;
    }

    void Beam_Attack(game::s_game& owner, game::s_strategic_combat_state& battle, int16_t attacker_idx, int16_t target_idx) {
        auto& world = owner.world;
        s_qship* qships = battle.qcombat_data;
        int16_t beam_weapon_id = qships[attacker_idx].beam_weapon_id;
        int16_t beam_weapon_count = TECHDATA::hull_data[qships[attacker_idx].size].strat_beam;

        // Base miss threshold (hit chance = 100 - miss_threshold)
        int16_t miss_threshold = (qships[target_idx].beam_defense_bonus - qships[attacker_idx].base_ocv) + 40;

        if (miss_threshold > 95) {
            miss_threshold = 95;
        }

        if (beam_weapon_id > 0 && beam_weapon_count > 0) {
            int min_damage = TECHDATA::weapons[beam_weapon_id].strat_min_damage;
            int max_damage = TECHDATA::weapons[beam_weapon_id].strat_max_damage;

            if (qships[attacker_idx].beam_damage_modifier > 0) {
                int modifier = qships[attacker_idx].beam_damage_modifier + 100;
                min_damage = (min_damage * modifier) / 100;
                max_damage = (max_damage * modifier) / 100;
            }

            for (int i = 0; i < (int)beam_weapon_count; ++i) {
                int roll = game_random::Random(world, 100);

                // If miss_threshold <= roll, the attack hits
                if (miss_threshold <= (int16_t)roll) {
                    int damage_roll = game_random::Random(world, (max_damage - min_damage) + 1);
                    int final_damage = min_damage + damage_roll - 1;

                    orion2re::lua::game::s_combat_beam_damage_context context;
                    context.attacker = qships[attacker_idx].player;
                    context.target = qships[target_idx].player;
                    context.weapon_id = beam_weapon_id;
                    context.beam_ordinal = static_cast<std::uint16_t>(i + 1);
                    context.beam_count = static_cast<std::uint16_t>(beam_weapon_count);
                    final_damage = orion2re::lua::game::Modify_Combat_Beam_Damage(owner, &context, final_damage);

                    Apply_Damage_To_Qship(qships[target_idx], (int16_t)final_damage);

                    if (qships[target_idx].status == 1 /* STATUS_DESTROYED */) {
                        target_idx = QGet_Target(world, battle, attacker_idx);
                    }
                }

                if (target_idx == -1) {
                    break;
                }
            }
        }
    }

    void Missile_Attack(game::s_game_state& world, game::s_strategic_combat_state& battle, int16_t attacker_idx, int16_t target_idx) {
        s_qship* attacker = &battle.qcombat_data[attacker_idx];
        int16_t defense_bonus = battle.qcombat_data[target_idx].missile_defense_bonus;
        int16_t missile_weapon_id = attacker->missile_weapon_id;
        int16_t missile_count = INITSHIP::Strat_Missile_Weapon_Count(attacker->size);

        if (missile_weapon_id > 0 && missile_count > 0) {
            int16_t weapon_damage = TECHDATA::weapons[missile_weapon_id].strat_max_damage;
            int16_t damage_modifier = attacker->missile_damage_modifier;

            if (damage_modifier > 0) {
                weapon_damage = (int16_t)(((damage_modifier + 100) * (int32_t)weapon_damage) / 100);
            }

            int8_t attacker_player_idx = attacker->player.code;

            // Apply sensor bonus to hit chance by reducing target defense
            if (attacker_player_idx < MAX_PLAYERS) {
                const auto* player = &world.players[attacker_player_idx];
                if (player->tech_applications[TECH_APP_SENSORS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    defense_bonus -= CMBTMIS::missile_defense.sensors;
                } else if (player->tech_applications[TECH_APP_NEUTRON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    defense_bonus -= CMBTMIS::missile_defense.neutron_scanner;
                } else if (player->tech_applications[TECH_APP_TACHYON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    defense_bonus -= CMBTMIS::missile_defense.tachyon_scanner;
                }
            } else {
                defense_bonus -= CMBTMIS::missile_defense.sensors;
            }

            do {
                int16_t roll = (int16_t)game_random::Random(world, 100);
                if (roll > 95) {
                    roll = 1000;
                }

                if (defense_bonus <= roll) {
                    s_qship* target = &battle.qcombat_data[target_idx];
                    Apply_Damage_To_Qship(*target, weapon_damage);

                    if (target->max_hits <= target->structural_damage) {
                        target->status = 1 /* Destroyed */;
                        target_idx = QGet_Target(world, battle, attacker_idx);
                    }
                }
                missile_count--;
            } while (missile_count > 0 && target_idx != -1);
        }
    }

    void Strat_Special_Attack(game::s_game_state& world, game::s_strategic_combat_state& battle, int16_t attacker_idx, int16_t target_idx) {
        s_qship* attacker = &battle.qcombat_data[attacker_idx];
        int16_t weapon_id = attacker->special_weapon_id;
        int16_t count = INITSHIP::Strat_Special_Weapon_Count((uint32_t)attacker->size);

        if (weapon_id == 0x25 /* PULSAR */) {
            count = (count + 1) / 2;
        } else if (weapon_id == 0x26 /* GRAVITY_BEAM */) {
            count = (count + 3) / 4;
        }

        if (weapon_id > 0 && count > 0) {
            while (count > 0 && target_idx != -1) {
                int16_t min_dmg = TECHDATA::weapons[weapon_id].strat_min_damage;
                int16_t max_dmg = TECHDATA::weapons[weapon_id].strat_max_damage;

                int damage_roll = min_dmg + game_random::Random(world, max_dmg - min_dmg + 1) - 1;

                auto& target = battle.qcombat_data[target_idx];
                Apply_Damage_To_Qship(target, (int16_t)damage_roll);

                if (target.status == 1 /* Destroyed */) {
                    target_idx = QGet_Target(world, battle, attacker_idx);
                }

                count--;
            }
        }
    }

    void Strat_Bomb_Attack(game::s_game_state& world, game::s_strategic_combat_state& battle, int16_t attacker_idx) {
        auto& target = battle.qcombat_data[0];
        s_qship* attacker = &battle.qcombat_data[attacker_idx];
        int16_t weapon_id = attacker->bomb_weapon_id;
        int16_t weapon_count = TECHDATA::hull_data[attacker->size].strat_bomb;

        if (weapon_id > 0 && weapon_count > 0) {
            int16_t min_dmg = TECHDATA::weapons[weapon_id].strat_min_damage;
            int16_t max_dmg = TECHDATA::weapons[weapon_id].strat_max_damage;

            // The loop processes damage for each bomb weapon on the ship
            for (int16_t i = weapon_count; i > 0; --i) {
                int range = (int)max_dmg - (int)min_dmg + 1;
                int random_val = game_random::Random(world, range);

                // Damage calculation includes an off-by-one adjustment as per original logic
                int applied_damage = (int)min_dmg + random_val - 1;

                // Index 0 in qcombat_data is always the target of the attack
                Apply_Damage_To_Qship(target, (int16_t)applied_damage);

                // If target takes structural damage exceeding its max hits, mark it destroyed
                if (target.max_hits <= target.structural_damage) {
                    target.status = 1 /* Destroyed */;
                }
            }
        }
    }

    void Apply_Damage_To_Qship(s_qship& target, int16_t damage) {
        auto* ship = &target;
        int16_t applied_damage;

        if (ship->shield_id == 7) {
            // Special case for Antaran Damper (shield_id 7) which reduces incoming damage to 1/4.
            applied_damage = damage / 4;
        } else {
            // Normal shields block a flat amount of damage.
            applied_damage = damage - TECHDATA::shields[ship->shield_id].shield_class;
        }

        if (applied_damage < 0) {
            applied_damage = 0;
        }

        ship->structural_damage += applied_damage;

        // Cap structural damage at 30000.
        if (ship->structural_damage > 30000) {
            ship->structural_damage = 30000;
        }

        // If structural damage meets or exceeds max hits, the ship is destroyed.
        if (ship->structural_damage >= ship->max_hits) {
            ship->status = 1 /* Destroyed */;
        }
    }

    void Tactical_Bombardment(game::s_game& owner, std::span<game::id_ship> keys, s_combat_bomb_result* bomb_result) {
        const game::s_combat_arena_scope arena_scope{owner.Combat()};
        auto& world = owner.world;
        const auto colony_id = bomb_result->colony_id.get();
        if (!world.colonies.contains(colony_id)) return;
        owner.Combat().cmbt_colony_id = colony_id;
        MOX::apply_damage_to_planet = 0;
        owner.Combat().combat_total_ship_count = 1;

        allocate::Push_Block(MOX::screen_seg);

        owner.Combat().combat_data = static_cast<s_combat_data*>(allocate::Allocate_Next_Block_Aligned(
            MOX::screen_seg, sizeof(s_combat_data) * MAX_COMBAT_SHIPS, alignof(s_combat_data)));
        struct_::Clear_Structure(owner.Combat().combat_data, sizeof(s_combat_data) * MAX_COMBAT_SHIPS);

        owner.Combat().missile = (s_missile*)allocate::Allocate_Next_Block(MOX::screen_seg, sizeof(s_missile) * MAX_COMBAT_FLYERS);
        struct_::Clear_Structure(owner.Combat().missile, sizeof(s_missile) * MAX_COMBAT_FLYERS);

        owner.Combat().attacking_faction = bomb_result->attacker.get();
        owner.Combat().defending_faction = factions::From_Player(world.colonies.at(owner.Combat().cmbt_colony_id).owner);

        if ((uint16_t)owner.Combat().attacking_faction.code <= MAX_PLAYERS) {
            const int16_t attacker = owner.Combat().attacking_faction.code;
            MOX::fighter_beam_type[attacker] = INITSHIP::Best_Point_Defense_Weapon(owner.world, game::owner_slot{static_cast<int>(attacker)});
            MOX::fighter_bomb_type[attacker] = INITSHIP::Best_Bomb_Weapon(owner.world, owner.world.rules.strategic_combat_flag, game::owner_slot{static_cast<int>(attacker)});
        }

        game::Sort_Combat_Ship_Keys(world, keys);

        int16_t loaded_ships = 0;
        for (const auto key : keys) {
            if (loaded_ships >= COMBINIT::max_ships_per_side) break;
            const auto ship_entry = world.ships.find(key);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->owner == owner.Combat().attacking_faction && ship->status == 0 && ship->d.ship_type == SHIP_TYPE_COMBAT) {
                COMBINIT::Load_Combat_Ship(owner.Combat(), world, *ship, key, owner.Combat().combat_data[owner.Combat().combat_total_ship_count], MOX::in_nebula_flag != 0);
                owner.Combat().combat_data[owner.Combat().combat_total_ship_count].x = 0;
                owner.Combat().combat_data[owner.Combat().combat_total_ship_count].y = 0;
                owner.Combat().combat_total_ship_count++;
                ++loaded_ships;
            }
        }

        COMBINIT::Load_Tactical_Colony(owner.Combat(), owner, owner.Combat().cmbt_colony_id, 0);
        CMBTFIR2::Set_Combat_Ordnance_Values(owner.world, owner.Combat(), MOX::ordnance_bonus);

        owner.Combat().combat_data[0].x = 0;
        owner.Combat().combat_data[0].y = 0;

        if (owner.Combat().combat_total_ship_count > 0) {
            for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                owner.Combat().combat_data[i].tac_val_attack = CMBTFIR2::Offensive_Combat_Bonus(owner.world, owner.Combat(), i);
                owner.Combat().combat_data[i].tac_val_defense = CMBTFIR2::Defensive_Combat_Bonus(owner.world, owner.Combat(), i, 0);
                owner.Combat().combat_data[i].tac_val_evade = CMBTFIR2::Defensive_Combat_Bonus(owner.world, owner.Combat(), i, 1);
                COMBINIT::Init_Special_Devices(owner.Combat(), i);
            }
        }

        int16_t turns = 10;
        do {
            if (owner.Combat().combat_total_ship_count > 0) {
                for (int16_t i = 0; i < owner.Combat().combat_total_ship_count; ++i) {
                    for (int16_t j = 0; j < 8; ++j) {
                        owner.Combat().combat_data[i].weapons[j].shots_left = owner.Combat().combat_data[i].weapons[j].count;
                        owner.Combat().combat_data[i].weapons[j].active = 1;

                        const int16_t weapon_id = owner.Combat().combat_data[i].weapons[j].weapon_id;
                        if (weapon_id > 0 &&
                            TECHDATA::weapons[weapon_id].type == WEAPON_TYPE_TORPEDO &&
                            owner.Combat().combat_data[i].weapons[j].ammo > 0) {
                            owner.Combat().combat_data[i].weapons[j].ammo--;
                        }
                    }
                }
            }

            if (owner.Combat().combat_total_ship_count > 1) {
                for (int16_t i = 1; i < owner.Combat().combat_total_ship_count; ++i) {
                    CMBTFIRE::Fire_Ship(owner, i, 0, 0, 0, 0, 0, 0);
                }
            }

            turns--;
        } while (turns != 0);

        int16_t best_armor_idx = INITSHIP::Best_Armor(owner.world, owner.Combat().combat_data[0].owner);
        uint16_t civilian_armor_hits = CMBTFIRE::civilian_armor[best_armor_idx];
        bomb_result->bomb_hits_remaining =
            owner.Combat().combat_data[0].structure_max / civilian_armor_hits;
        bomb_result->is_planetary_hit = MOX::combat_bomb_result.is_planetary_hit;
        bomb_result->is_bio_weapon = MOX::combat_bomb_result.is_bio_weapon;
        bomb_result->bio_hits_remaining = MOX::combat_bomb_result.bio_hits_remaining;

        owner.Combat().Unbind_Arena();
        allocate::Pop_Block(MOX::screen_seg);
    }
} // namespace COMBAT
