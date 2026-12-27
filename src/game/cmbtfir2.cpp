#include "pch.h"

using game::current_state;

namespace CMBTFIR2 {
    namespace {
        void Refresh_Shield_Capacity(s_combat_data* ship, bool nebula) {
            const auto hull = COMBINIT::Is_Combat_Satellite(ship) ? COMBINIT::Combat_Satellite_Hull_Class(ship) : ship->size_class;
            int16_t max_shield = COMBINIT::Calc_Combat_Shield_Max(*ship, hull, nebula);
            ship->shield_arc_max = max_shield;

            for (int i = 0; i < 4; ++i) {
                if (ship->shield_arc_current[i] > max_shield) {
                    ship->shield_arc_current[i] = max_shield;
                }
            }
        }

    } // namespace

    s_artemis_system_net artemis_system_net = {
        .random_total_damage = 401,
        .minimum_total_damage = 149,
        .counter = 20,
        .single_hit_damage = 20,
        .inherent_modifications = 0,
        .trigger_chance = {20, 30, 40, 50, 80, 100},
    };
    s_combat_bonus combat_bonus = {
        .battle_scanner_beam_offense = 50,
        .scout_lab_fleet_beam_offense = 20,
        .starbase_fleet_beam_offense = 0,
        .battlestation_fleet_beam_offense = 10,
        .starfortress_fleet_beam_offense = 20,
        .inertial_stabilizer_beam_defense = 50,
        .inertial_nullifier_beam_defense = 100,
        .stealth_field_beam_defense = 0,
        .cloaking_device_beam_defense = 80,
        .phasing_cloak_beam_defense = 80,
        .phasing_cloak_effective_turns = 10,
        .displacement_device_beam_miss_percent = 30,
        .displacement_device_affects_stellar_converter = 0,
        .reflection_field_strength = 15,
    };
    s_quantum_detonator quantum_detonator = {6};
    s_defensive_fire_config defensive_fire = {
        .initiative_enabled = 0,
        .maximum_range = 8,
        .alternate_enabled = 0,
        .alternate_chance = {100, 95, 90, 80, 70, 50, 30, 10},
    };

    int16_t __cdecl Helmsman_Bonus(game::id_leader leader_idx) {
        return Helmsman_Bonus(current_state, leader_idx);
    }

    int16_t Helmsman_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        const auto skills = world.leaders.at(leader_idx.id).special_skills;
        if (!(skills & (LEADER_SHIP_SKILL_HELMSMAN | LEADER_SHIP_SKILL_HELMSMAN2))) return 0;
        return Officer_Ship_Combat_Bonus(skills, LEADER_SHIP_SKILL_HELMSMAN, LEADER_SHIP_SKILL_HELMSMAN2,
            OFFICER::Owned_Officer_Level(world, leader_idx));
    }

    int16_t __cdecl Weaponry_Bonus(game::id_leader leader_idx) {
        return Weaponry_Bonus(current_state, leader_idx);
    }

    int16_t Weaponry_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        const auto skills = world.leaders.at(leader_idx.id).special_skills;
        if (!(skills & (LEADER_SHIP_SKILL_WEAPONRY | LEADER_SHIP_SKILL_WEAPONRY2))) return 0;
        return Officer_Ship_Combat_Bonus(skills, LEADER_SHIP_SKILL_WEAPONRY, LEADER_SHIP_SKILL_WEAPONRY2,
            OFFICER::Owned_Officer_Level(world, leader_idx));
    }

    int16_t __cdecl Engineer_Bonus(game::id_leader leader_idx) {
        return Engineer_Bonus(current_state, leader_idx);
    }

    int16_t Engineer_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        int16_t bonus = 0;

        const auto skills = world.leaders.at(leader_idx.id).special_skills;
        if ((skills & LEADER_SHIP_SKILL_ENGINEER) != 0) {
            bonus = OFFICER::Owned_Officer_Level(world, leader_idx);
            return bonus * 2 + 2;
        }

        if ((skills & LEADER_SHIP_SKILL_ENGINEER2) != 0) {
            bonus = OFFICER::Owned_Officer_Level(world, leader_idx);
            bonus = (bonus + 1) * 3;
        }

        return bonus;
    }

    static int16_t Fighter_Pilot_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        int16_t bonus = 0;
        uint32_t special_skills = world.leaders.at(leader_idx.id).special_skills;

        if (special_skills & LEADER_SHIP_SKILL_FIGHTER_PILOT) {
            int16_t level = OFFICER::Owned_Officer_Level(world, leader_idx);
            return (level + 1) * 5;
        }

        if (special_skills & LEADER_SHIP_SKILL_FIGHTER_PILOT2) {
            int16_t level = OFFICER::Owned_Officer_Level(world, leader_idx);
            bonus = (int16_t)(((level * 3 + 3) * 5) / 2);
        }

        return bonus;
    }

    int16_t __cdecl Fighter_Pilot_Bonus(game::id_leader leader_idx) {
        return Fighter_Pilot_Bonus(current_state, leader_idx);
    }

    /**
     * @brief Calculates the Galactic Lore bonus for a leader.
     * @param leader_idx Index of the leader in the global leaders array.
     * @return The calculated bonus value.
     */
    int16_t __cdecl Galactic_Lore_Bonus(game::id_leader leader_idx) {
        return Galactic_Lore_Bonus(current_state, leader_idx);
    }

    int16_t Galactic_Lore_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        int16_t bonus = 0;
        uint32_t special_skills = world.leaders.at(leader_idx.id).special_skills;

        if (special_skills & LEADER_SHIP_SKILL_GALACTIC_LORE) {
            int16_t level = OFFICER::Owned_Officer_Level(world, leader_idx);
            return (int16_t)((level + 1) * 5);
        }

        if (special_skills & LEADER_SHIP_SKILL_GALACTIC_LORE2) {
            int32_t level = OFFICER::Owned_Officer_Level(world, leader_idx);
            bonus = (int16_t)(((level * 3 + 3) * 5) / 2);
        }

        return bonus;
    }

    void __cdecl Set_Combat_Ordnance_Values() {
        Set_Combat_Ordnance_Values(current_state, game::current_combat, MOX::ordnance_bonus);
    }

    void Set_Combat_Ordnance_Values(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t (&ordnance)[15]) {
        ordnance[combat.attacking_faction.code] = Get_Fleet_Ordnance_Bonus(world, combat, combat.attacking_faction) + 100;
        ordnance[combat.defending_faction.code] = Get_Fleet_Ordnance_Bonus(world, combat, combat.defending_faction) + 100;
    }

    int16_t __cdecl Crew_Defense_Bonus(int16_t combat_idx) {
        int8_t quality = MOX::combat_data[combat_idx].crew_quality;
        return MOX::crew_data[quality].defense;
    }

    int16_t __cdecl Fleet_Defensive_Bonus(game::owner_slot owner, int16_t mode, int16_t* bonus_val_ptr) {
        return Fleet_Defensive_Bonus(current_state, game::current_combat, owner, mode, bonus_val_ptr);
    }

    int16_t Fleet_Defensive_Bonus(const game::s_game_state& world, const game::s_combat_context& combat,
        game::owner_slot owner, int16_t mode, int16_t* bonus_val_ptr) {
        int16_t max_helmsman_bonus = 0;
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if (ship.owner != owner || ship.is_captured != 0 || ship.unit_status != 0) continue;
            if (mode == 1 && ship.stasis_source_idx == COMBAT_SHIP_NONE &&
                COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_WIDE_AREA_JAMMER)) {
                *bonus_val_ptr = CMBTMIS::missile_defense.wide_area_jammer_fleet_missile_defense;
            }
            if (ship.officer_id != game::NO_LEADER) {
                max_helmsman_bonus = std::max(max_helmsman_bonus, Helmsman_Bonus(world, ship.officer_id));
            }
        }
        return mode == 1 ? (max_helmsman_bonus / 2) + *bonus_val_ptr : max_helmsman_bonus;
    }

    static int16_t Ship_Specials_Defensive_Bonus(const s_combat_data& ship, int16_t target_type, int16_t* field_bonus_out);

    int16_t __cdecl Defensive_Combat_Bonus(int16_t combat_unit_idx, int16_t target_type) {
        return Defensive_Combat_Bonus(current_state, game::current_combat, combat_unit_idx, target_type);
    }

    int16_t Defensive_Combat_Bonus(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t combat_unit_idx, int16_t target_type) {
        const auto& ship = combat.combat_data[combat_unit_idx];
        int16_t specials_base = 0;
        int16_t fleet_base = 0;
        int16_t trait_bonus = 0;
        int16_t speed_bonus;
        int16_t crew_bonus = MOX::crew_data[ship.crew_quality].defense;

        if (target_type == 0) {
            speed_bonus = ship.current_speed * 5;
            if (ship.current_speed == 0) {
                speed_bonus = -20;
            }
        } else {
            speed_bonus = 0;
            crew_bonus /= 2;
        }

        int16_t specials_bonus = Ship_Specials_Defensive_Bonus(ship, target_type, &specials_base);
        int8_t owner = factions::Legacy_Code(ship.owner);
        int16_t fleet_bonus = Fleet_Defensive_Bonus(world, combat, ship.owner, target_type, &fleet_base);

        if (fleet_base > specials_base) {
            specials_bonus -= specials_base;
        } else {
            fleet_bonus -= fleet_base;
        }

        if ((ship.ship_id != game::NO_SHIP ||
                satellite_racial_defense_bonus) &&
            owner < MAX_PLAYERS) {
            trait_bonus = (int16_t)world.players[owner].traits[TRAIT_SHIP_DEFENSE];
        }

        return fleet_bonus + trait_bonus + speed_bonus + specials_bonus + crew_bonus;
    }

    static int16_t Computer_Bonus(const s_combat_data& ship) {
        if (ship.computer_current_hits < 1) {
            return 0;
        }

        return TECHDATA::computers[ship.computer_type].bonus;
    }

    int16_t __cdecl Computer_Bonus(int16_t ship_idx) {
        return Computer_Bonus(MOX::combat_data[ship_idx]);
    }

    int16_t __cdecl Crew_Attack_Bonus(int16_t ship_idx) {
        int8_t quality = MOX::combat_data[ship_idx].crew_quality;
        return MOX::crew_data[quality].attack;
    }

    static int16_t Ship_Specials_Offensive_Bonus(const s_combat_data& ship) {
        int16_t bonus = 0;

        if (COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_BATTLE_SCANNER)) {
            bonus = combat_bonus.battle_scanner_beam_offense;
        }

        return bonus;
    }

    int16_t __cdecl Ship_Specials_Offensive_Bonus(int16_t ship_idx) {
        return Ship_Specials_Offensive_Bonus(MOX::combat_data[ship_idx]);
    }

    int16_t __cdecl Fleet_Offensive_Bonus(game::owner_slot owner) {
        return Fleet_Offensive_Bonus(current_state, game::current_combat, owner);
    }

    int16_t Fleet_Offensive_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner) {
        int16_t size_bonus = 0;
        int16_t special_bonus = 0;
        int16_t max_weaponry_bonus = 0;
        int16_t max_lore_bonus = 0;
        int16_t is_ancient = 0;

        if (combat.attacking_faction.code > MAX_PLAYERS ||
            combat.defending_faction.code > MAX_PLAYERS ||
            (lab_and_lore_against_antarans &&
                (combat.attacking_faction.code == MAX_PLAYERS ||
                    combat.defending_faction.code == MAX_PLAYERS))) {
            is_ancient = 1;
        }

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto* ship = &combat.combat_data[i];

            if (ship->owner == owner && ship->is_captured == 0 && ship->unit_status == 0) {
                if (COMBINIT::Is_Combat_Satellite(ship) &&
                    ship->stasis_source_idx == COMBAT_SHIP_NONE) {
                    const int16_t station_tier =
                        COMBINIT::Combat_Satellite_Hull_Class(ship) - HULL_STAR_BASE;
                    size_bonus = station_tier == 0
                        ? combat_bonus.starbase_fleet_beam_offense
                        : station_tier == 1
                        ? combat_bonus.battlestation_fleet_beam_offense
                        : combat_bonus.starfortress_fleet_beam_offense;
                }

                const auto officer_idx = ship->officer_id;
                if (officer_idx != game::NO_LEADER) {
                    int16_t w_bonus = CMBTFIR2::Weaponry_Bonus(world, officer_idx);
                    if (w_bonus > max_weaponry_bonus) {
                        max_weaponry_bonus = w_bonus;
                    }

                    if (is_ancient != 0) {
                        int16_t l_bonus = CMBTFIR2::Galactic_Lore_Bonus(world, officer_idx);
                        if (l_bonus > max_lore_bonus) {
                            max_lore_bonus = l_bonus;
                        }
                    }
                }

                if (is_ancient == 1) {
                    if (ship->stasis_source_idx == COMBAT_SHIP_NONE &&
                        COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_SCOUT_LAB)) {
                        special_bonus = combat_bonus.scout_lab_fleet_beam_offense;
                    }
                }
            }
        }

        return max_lore_bonus + size_bonus + max_weaponry_bonus + special_bonus;
    }

    int16_t __cdecl Offensive_Combat_Bonus(int16_t ship_idx) {
        return Offensive_Combat_Bonus(current_state, game::current_combat, ship_idx);
    }

    int16_t Offensive_Combat_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship_idx) {
        const auto& ship = combat.combat_data[ship_idx];
        const auto owner = factions::Player(ship.owner);
        const int16_t trait = owner == game::NO_PLAYER ? 0 : world.players[owner.id].traits[TRAIT_SHIP_ATTACK];
        return Computer_Bonus(ship) + MOX::crew_data[ship.crew_quality].attack + trait +
            Fleet_Offensive_Bonus(world, combat, ship.owner) + Ship_Specials_Offensive_Bonus(ship);
    }

    void Refresh_Combat_Ratings(const game::s_game_state& world, game::s_combat_context& combat, int16_t ship_idx) {
        auto& ship = combat.combat_data[ship_idx];
        ship.tac_val_attack = Offensive_Combat_Bonus(world, combat, ship_idx);
        ship.tac_val_defense = Defensive_Combat_Bonus(world, combat, ship_idx, 0);
        ship.tac_val_evade = Defensive_Combat_Bonus(world, combat, ship_idx, 1);
    }

    int16_t __cdecl Being_Captured(int16_t ship_idx) {
        return (int16_t)struct_::Test_Bit_Field(&MOX::combat_data[ship_idx].combat_status_flags, 4);
    }

    void __cdecl Set_Capturing_Flag(int16_t unit_idx) {
        struct_::Set_Bit_Field(&MOX::combat_data[unit_idx].combat_status_flags, 4);
    }

    void __cdecl Set_Combat_Ship_Done(int16_t ship_idx) {
        struct_::Set_Bit_Field(&MOX::combat_data[ship_idx].combat_status_flags, 2);
    }

    int16_t __cdecl Used_Teleporter(int16_t ship_idx) {
        return (int16_t)struct_::Test_Bit_Field(&MOX::combat_data[ship_idx].combat_status_flags, 0);
    }

    void __cdecl Set_Teleporter_Used(int16_t ship_idx) {
        struct_::Set_Bit_Field(&MOX::combat_data[ship_idx].combat_status_flags, 0);
    }

    int16_t __cdecl Get_Fleet_Ordnance_Bonus(game::owner_slot owner) {
        return Get_Fleet_Ordnance_Bonus(current_state, game::current_combat, owner);
    }

    int16_t Get_Fleet_Ordnance_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner) {
        int16_t max_bonus = 0;

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if (ship.owner == owner && ship.is_captured == 0 && ship.unit_status == 0 &&
                ship.officer_id != game::NO_LEADER) {
                int16_t bonus = Leader_Ordnance_Bonus(world, ship.officer_id);

                if (bonus > max_bonus) {
                    max_bonus = bonus;
                }
            }
        }

        return max_bonus;
    }

    int16_t __cdecl Get_Fleet_Engineer_Bonus(game::owner_slot owner) {
        int16_t max_bonus = 0;

        if (MOX::combat_total_ship_count <= 0) {
            return max_bonus;
        }

        for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
            s_combat_data* ship = &MOX::combat_data[i];

            if (ship->owner == owner && ship->is_captured == 0 && ship->unit_status == 0) {
                if (ship->officer_id != game::NO_LEADER) {
                    int16_t current_bonus = CMBTFIR2::Engineer_Bonus(ship->officer_id);
                    if (current_bonus > max_bonus) {
                        max_bonus = current_bonus;
                    }
                }
            }
        }

        return max_bonus;
    }

    int16_t __cdecl Get_Fleet_Pilot_Bonus(game::owner_slot owner) {
        return Get_Fleet_Pilot_Bonus(current_state, game::current_combat, owner);
    }

    int16_t Get_Fleet_Pilot_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner) {
        int16_t max_bonus = 0;
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if (ship.owner == owner && ship.is_captured == 0 && ship.unit_status == 0 && ship.officer_id != game::NO_LEADER) {
                max_bonus = std::max(max_bonus, Fighter_Pilot_Bonus(world, ship.officer_id));
            }
        }

        return max_bonus;
    }

    int16_t Leader_Ordnance_Bonus(game::id_leader leader_idx) {
        return Leader_Ordnance_Bonus(current_state, leader_idx);
    }

    int16_t Leader_Ordnance_Bonus(const game::s_game_state& world, game::id_leader leader_idx) {
        int16_t bonus = 0;

        const auto skills = world.leaders.at(leader_idx.id).special_skills;
        if ((skills & LEADER_SHIP_SKILL_ORDNANCE) != 0) {
            bonus = (OFFICER::Owned_Officer_Level(world, leader_idx) + 1) * 5;
        } else if ((skills & LEADER_SHIP_SKILL_ORDNANCE2) != 0) {
            int16_t level = OFFICER::Owned_Officer_Level(world, leader_idx);
            bonus = (int16_t)(((level * 3 + 3) * 5) / 2);
        }

        return bonus;
    }

    int16_t __cdecl Max_Defensive_Fire_Range(int16_t ship_idx) {
        return Max_Defensive_Fire_Range(game::current_state, game::current_combat, ship_idx);
    }

    int16_t Max_Defensive_Fire_Range(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship_idx) {
        int16_t min_range = -1;
        const auto& ship = combat.combat_data[ship_idx];

        for (int i = 0; i < 8; ++i) {
            uint16_t weapon_id = ship.weapons[i].weapon_id;
            if ((int16_t)weapon_id > 0 &&
                TECHDATA::weapons[(int16_t)weapon_id].type == WEAPON_TYPE_BEAM &&
                (ship.weapons[i].specials & 6) == 0 &&
                ship.weapons[i].shots_left > 0) {
                min_range = 24;
            }
        }

        if (min_range > 0 && combat.combat_total_ship_count > 1) {
            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                const auto& target = combat.combat_data[i];
                if (target.owner != ship.owner && target.is_captured == 0 && target.unit_status == 0) {
                    int16_t move_cost = CMBTMOV1::Move_Cost(combat, i, ship.x, ship.y);
                    int16_t current_speed = COMBAT1::Calc_Current_Speed(world, combat, i);
                    int16_t range = 1;
                    if (move_cost - current_speed > 1) {
                        range = move_cost - current_speed;
                    }
                    if (range < min_range) {
                        min_range = range;
                    }
                }
            }
        }
        return min_range;
    }

    int32_t __cdecl Max_Total_Internal_Space(int16_t ship_idx) {
        s_combat_data* ship = &MOX::combat_data[ship_idx];

        int32_t total_space = ship->drive_max_hits / 2;
        total_space += ship->computer_max_hits;

        for (int i = 0; i < 8; ++i) {
            total_space += ship->weapon_total_hits[i];
        }

        for (int i = 0; i < 8; ++i) {
            total_space += ship->special_device_hits[i];
        }

        total_space += ship->shield_max_hits;

        return total_space;
    }

    int16_t __cdecl Ship_Specials_Defensive_Bonus(int16_t ship_idx, int16_t target_type, int16_t* field_bonus_out) {
        return Ship_Specials_Defensive_Bonus(MOX::combat_data[ship_idx], target_type, field_bonus_out);
    }

    static int16_t Ship_Specials_Defensive_Bonus(const s_combat_data& ship, int16_t target_type, int16_t* field_bonus_out) {
        int16_t total_bonus = 0;
        const auto has_special = [&](int16_t id) { return COMBINIT::Has_Operational_Combat_Special(ship, id); };

        // target_type: 0 = Ship, 1 = Missile/Other
        if (ship.special_status_flag == 1 /* STATUS_PHANTOM_SHADOW */ ||
            (ship.special_status_flag == 4 &&
                COMBAT1::phasing_cloak_decloak_defense != 0 &&
                COMBAT1::interactive_combat_stats == 0)) {
            if (target_type == 0) {
                if (has_special(SPECIAL_STEALTH_FIELD)) {
                    total_bonus = combat_bonus.stealth_field_beam_defense;
                }
                if (has_special(SPECIAL_CLOAKING_DEVICE) &&
                    combat_bonus.cloaking_device_beam_defense > total_bonus) {
                    total_bonus = combat_bonus.cloaking_device_beam_defense;
                }
                if (has_special(SPECIAL_PHASING_CLOAK) &&
                    combat_bonus.phasing_cloak_beam_defense > total_bonus) {
                    total_bonus = combat_bonus.phasing_cloak_beam_defense;
                }
            } else {
                total_bonus = CMBTMIS::missile_defense.cloaking_device_missile_defense;
            }
        }

        if (target_type == 1) {
            *field_bonus_out = 0;
            if (has_special(SPECIAL_WIDE_AREA_JAMMER)) {
                *field_bonus_out = CMBTMIS::missile_defense.wide_area_jammer_missile_defense;
            } else if (has_special(SPECIAL_MULTI_WAVE_ECM_JAMMER)) {
                *field_bonus_out = CMBTMIS::missile_defense.multi_wave_jammer_missile_defense;
            } else if (has_special(SPECIAL_ECM_JAMMER)) {
                *field_bonus_out = CMBTMIS::missile_defense.ecm_jammer_missile_defense;
            }
            total_bonus += *field_bonus_out;
        }

        if (has_special(SPECIAL_INERTIAL_NULLIFIER)) {
            if (target_type == 0) {
                total_bonus += combat_bonus.inertial_nullifier_beam_defense;
            }
            if (target_type == 1) {
                total_bonus += CMBTMIS::missile_defense.inertial_nullifier_missile_defense;
            }
        }

        if (has_special(SPECIAL_INERTIAL_STABILIZER)) {
            if (target_type == 0) {
                total_bonus += combat_bonus.inertial_stabilizer_beam_defense;
            }
            if (target_type == 1) {
                total_bonus += CMBTMIS::missile_defense.inertial_stabilizer_missile_defense;
            }
        }

        return total_bonus;
    }

    void __cdecl Kill_Crew(int16_t combat_data_idx, int16_t kill_count) {
        Kill_Crew(MOX::combat_data[combat_data_idx], kill_count);
    }

    void Kill_Crew(s_combat_data& ship, int16_t kill_count) {
        // The assembly treats current marine_count as unsigned (0-255) for comparison
        if ((int16_t)(uint8_t)ship.marine_count < kill_count) {
            ship.marine_count = 0;
        } else {
            ship.marine_count -= (int8_t)kill_count;
        }
    }

    int16_t __cdecl Combat_Ship_Done(int16_t ship_idx) {
        return struct_::Test_Bit_Field(&MOX::combat_data[ship_idx].combat_status_flags, 2);
    }

    void __cdecl Apply_Internal_Damage(int16_t target_ship_idx, int16_t* remaining_damage, int16_t sys_index, int16_t count, int16_t flag) {
        Apply_Internal_Damage(game::current_state, game::current_combat, target_ship_idx,
            remaining_damage, sys_index, count, flag, Live_Damage_Environment());
    }

    s_tactical_damage_environment Live_Damage_Environment() {
        return {MOX::in_nebula_flag, [] { MOX::ken_trace = 0; }};
    }

    void Apply_Internal_Damage(game::s_game_state& world, game::s_combat_context& combat,
        int16_t target_ship_idx, int16_t* remaining_damage, int16_t sys_index, int16_t count,
        int16_t flag, const s_tactical_damage_environment& environment) {
        auto* ship = &combat.combat_data[target_ship_idx];

        if (sys_index == 7) {
            if (ship->armor_remaining < *remaining_damage) {
                sys_index = -1;
                *remaining_damage -= ship->armor_remaining;
                ship->armor_remaining = 0;
            } else {
                ship->armor_remaining -= *remaining_damage;
                *remaining_damage = 0;
            }
        }

        int16_t initial_damage = *remaining_damage;

        if (initial_damage > 0) {
            if (sys_index == 2) {
                if (ship->shield_current_hits <= initial_damage) {
                    *remaining_damage = initial_damage - ship->shield_current_hits;
                    ship->shield_current_hits = 0;
                    for (int i = 0; i < 4; ++i) {
                        ship->shield_arc_current[i] = 0;
                    }
                    ship->shield_arc_max = 0;
                } else {
                    ship->shield_current_hits -= initial_damage;
                    Refresh_Shield_Capacity(ship, environment.in_nebula != 0);
                    *remaining_damage = 0;
                }
            } else if (sys_index == 3) {
                int16_t rem = ship->weapon_hits[count] % ship->weapon_hits_per_unit[count];
                if (rem == 0) {
                    rem = ship->weapon_hits_per_unit[count];
                }

                if (rem < initial_damage) {
                    ship->weapon_hits[count] -= rem;
                    *remaining_damage -= rem;
                } else {
                    ship->weapon_hits[count] -= initial_damage;
                    *remaining_damage = 0;
                }

                int16_t old_count = ship->weapons[count].count;
                ship->weapons[count].count = (ship->weapon_hits[count] + ship->weapon_hits_per_unit[count] - 1) / ship->weapon_hits_per_unit[count];

                if (ship->weapons[count].weapon_id == 0x20) {
                    if (old_count != ship->weapons[count].count) {
                        if (ship->weapons[count].shots_left != 0) {
                            ship->weapons[count].shots_left--;
                        } else {
                            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                                if (combat.combat_data[i].stasis_source_idx == target_ship_idx) {
                                    combat.combat_data[i].stasis_source_idx = COMBAT_SHIP_NONE;
                                    break;
                                }
                            }
                        }
                    }
                } else if (ship->weapons[count].weapon_id == 0x25) {
                    if (old_count != ship->weapons[count].count) {
                        if (ship->weapons[count].shots_left != 0) {
                            ship->weapons[count].shots_left--;
                        } else {
                            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                                if (combat.combat_data[i].black_hole_source_idx == target_ship_idx) {
                                    combat.combat_data[i].black_hole_flag = 0;
                                    combat.combat_data[i].black_hole_source_idx = COMBAT_SHIP_NONE;
                                    COMBAT1::Recalculate_Combat_Ship(world, combat, i);
                                    break;
                                }
                            }
                        }
                    }
                } else if (ship->weapons[count].weapon_id == WEAPON_TRACTOR_BEAM) {
                    const uint16_t target_idx = ship->special_cooldown;
                    if (ship->weapons[count].count == 0) {
                        ship->special_cooldown = COMBAT_SHIP_NONE;
                    }
                    if (target_idx < combat.combat_total_ship_count) {
                        COMBAT1::Recalculate_Combat_Ship(world, combat, target_idx);
                    }
                }

                if (ship->weapons[count].shots_left > ship->weapons[count].count) {
                    ship->weapons[count].shots_left = ship->weapons[count].count;
                }
            } else if (sys_index == 5) {
                if (ship->drive_current_hits < initial_damage) {
                    *remaining_damage = initial_damage - ship->drive_current_hits;
                    ship->drive_current_hits = 0;
                } else {
                    ship->drive_current_hits -= initial_damage;
                    *remaining_damage = 0;
                }

                if (*remaining_damage > 0) {
                    ship->structure_damage += *remaining_damage;
                    if (ship->structure_damage > ship->structure_max) {
                        ship->structure_damage = ship->structure_max;
                    }
                    *remaining_damage = 0;
                }
            } else if (sys_index == 8) {
                if (ship->computer_current_hits < initial_damage) {
                    *remaining_damage = initial_damage - ship->computer_current_hits;
                    ship->computer_current_hits = 0;
                } else {
                    ship->computer_current_hits -= initial_damage;
                    *remaining_damage = 0;
                }
            } else if (sys_index == 9) {
                ship->special_hits[count] -= initial_damage;
                if (ship->special_hits[count] <= 0) {
                    *remaining_damage = -ship->special_hits[count];
                    ship->special_hits[count] = 0;

                    int16_t flag_idx = 0;
                    for (int16_t i = 0; i < 39; ++i) {
                        if (struct_::Test_Bit_Field(ship->special_device_flags, i)) {
                            if (flag_idx == count) {
                                struct_::Set_Bit_Field(ship->special_device_damage_flags, i);
                                if (i == SPECIAL_CLOAKING_DEVICE ||
                                    i == SPECIAL_PHASING_CLOAK ||
                                    (i == SPECIAL_STEALTH_FIELD &&
                                        combat_bonus.stealth_field_beam_defense != 0)) {
                                    const bool has_ordinary_cloak =
                                        COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_CLOAKING_DEVICE) ||
                                        (combat_bonus.stealth_field_beam_defense != 0 &&
                                            COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_STEALTH_FIELD));
                                    COMBAT1::Handle_Destroyed_Cloak(
                                        &ship->special_status_flag,
                                        ship->special_status_timer,
                                        i == SPECIAL_PHASING_CLOAK,
                                        has_ordinary_cloak,
                                        COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_PHASING_CLOAK));
                                }
                                if (i == SPECIAL_MULTI_PHASED_SHIELDS) {
                                    Refresh_Shield_Capacity(ship, environment.in_nebula != 0);
                                }
                                if (i == SPECIAL_HARD_SHIELDS && environment.in_nebula == 1) {
                                    for (int j = 0; j < 4; ++j) {
                                        ship->shield_arc_current[j] = 0;
                                    }
                                    ship->shield_arc_max = 0;
                                }
                                break;
                            }
                            flag_idx++;
                        }
                    }
                } else {
                    *remaining_damage = 0;
                }
            } else if (sys_index == 7 || sys_index == 0) {
                ship->structure_damage += initial_damage;
                if (ship->structure_damage > ship->structure_max) {
                    ship->structure_damage = ship->structure_max;
                }
                *remaining_damage = 0;
            }
        }

        int16_t damage_absorbed = initial_damage - *remaining_damage;

        if (flag == 1 && ship->marine_count != 0xFF && damage_absorbed > 0) {
            for (int16_t i = 0; i < damage_absorbed; ++i) {
                if (game_random::Random(world, 100) <= 1) {
                    Kill_Crew(*ship, 1);
                }
                if (environment.clear_trace) environment.clear_trace();
            }
        }

        COMBAT1::Recalculate_Combat_Ship(world, combat, target_ship_idx);
    }

    int16_t __cdecl Get_Fleet_Commando_Bonus(game::owner_slot owner) {
        int16_t max_bonus = 0;

        for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
            s_combat_data& ship = MOX::combat_data[i];

            if (ship.owner == owner && ship.is_captured == 0 && ship.unit_status == 0) {
                if (ship.officer_id != game::NO_LEADER) {
                    int16_t bonus = CMBTFIR2::Commando_Bonus(ship.officer_id);
                    if (bonus > max_bonus) {
                        max_bonus = bonus;
                    }
                }
            }
        }

        return max_bonus;
    }

    int16_t __cdecl Commando_Bonus(game::id_leader leader_idx) {
        const auto& leader = current_state.leaders.at(leader_idx.id);

        if (leader.general_skills & LEADER_GENERAL_SKILL_COMMANDO) {
            return OFFICER::Owned_Officer_Level(leader_idx) * 2 + 2;
        }

        if (leader.general_skills & LEADER_GENERAL_SKILL_COMMANDO2) {
            return (OFFICER::Owned_Officer_Level(leader_idx) + 1) * 3;
        }

        return 0;
    }

    int16_t __cdecl Crew_Boarding_Combat_Bonus(int16_t ship_idx) {
        return MOX::crew_data[MOX::combat_data[ship_idx].crew_quality].ground;
    }

    int16_t __cdecl Get_Fleet_Security_Bonus(game::owner_slot owner) {
        int16_t max_bonus = 0;

        if (MOX::combat_total_ship_count > 0) {
            for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
                s_combat_data& ship = MOX::combat_data[i];

                if (ship.owner == owner && ship.is_captured == 0 && ship.unit_status == 0) {
                    if (ship.officer_id != game::NO_LEADER) {
                        int16_t current_bonus = CMBTFIR2::Security_Bonus(ship.officer_id);
                        if (current_bonus > max_bonus) {
                            max_bonus = current_bonus;
                        }
                    }
                }
            }
        }

        return max_bonus;
    }

    int16_t __cdecl Security_Bonus(game::id_leader leader_idx) {
        const auto skills = current_state.leaders.at(leader_idx.id).special_skills;
        if ((skills & LEADER_SHIP_SKILL_SECURITY) != 0) {
            return OFFICER::Owned_Officer_Level(leader_idx) * 2 + 2;
        }

        if ((skills & LEADER_SHIP_SKILL_SECURITY2) != 0) {
            return (OFFICER::Owned_Officer_Level(leader_idx) + 1) * 3;
        }

        return 0;
    }

} // namespace CMBTFIR2
