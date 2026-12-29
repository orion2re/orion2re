#include "pch.h"
#include "player_roster.h"

using game::current_state;

namespace {
    COMBINIT::s_satellite_capture_state satellite_capture_state;

} // namespace

namespace COMBINIT {
    uint8_t real_attack_flag;

    void Reactivate_Combat_Missiles_For_Pass(bool time_warp_only) {
        Reactivate_Combat_Missiles_For_Pass(game::current_combat, time_warp_only);
    }

    void Reactivate_Combat_Missiles_For_Pass(game::s_combat_context& combat, bool time_warp_only) {
        if (time_warp_only || !combat.missile) return;
        for (auto& missile : std::span(combat.missile, MAX_COMBAT_FLYERS)) {
            if (missile.type > 0) {
                if (missile.travel_dist == 0) missile.travel_dist = missile.speed * 20;
                missile.is_active = 1;
            }
        }
    }

    void __cdecl Reset_Satellite_Capture() {
        Reset_Satellite_Capture_State(&satellite_capture_state);
    }

    void __cdecl Record_Captured_Satellite(game::id_colony colony_idx, int16_t building_idx) {
        Record_Captured_Satellite_State(&satellite_capture_state, colony_idx, building_idx);
    }

    int16_t __cdecl Take_Captured_Satellite(game::id_colony colony_idx) {
        return Take_Captured_Satellite_State(&satellite_capture_state, colony_idx);
    }

    int16_t __cdecl Damaged_Drive_Combat_Speed(
        int16_t combat_speed, uint16_t drive_current_hits, uint16_t drive_max_hits) {
        if (drive_max_hits == 0) {
            return 0;
        }

        int32_t half_drive_hits = drive_max_hits / 2;
        int32_t effective_drive_hits =
            (int32_t)drive_current_hits - half_drive_hits;
        if (effective_drive_hits <= 0) {
            return 0;
        }

        return (int16_t)((int32_t)combat_speed * effective_drive_hits /
            (drive_max_hits - half_drive_hits));
    }

    static void Init_Special_Devices(s_combat_data& unit);

    void Load_Combat_Ship(const s_ship_data& backing, game::id_ship key, int16_t combat_idx) {
        Load_Combat_Ship(current_state, backing, key, MOX::combat_data[combat_idx], MOX::in_nebula_flag != 0);
    }

    void Load_Combat_Ship(const game::s_game_state& world, const s_ship_data& backing, game::id_ship key,
        s_combat_data& unit, bool in_nebula) {
        const auto* ship = &backing;
        auto* combat = &unit;

        strlcpy(combat->name, ship->d.name, sizeof(combat->name));
        combat->owner = ship->owner;
        combat->previous_owner = ship->d.previous_owner;
        combat->ship_id = key;
        combat->shield_type = ship->d.shield_type;
        combat->computer_type = ship->d.computer_type;

        if (factions::Legacy_Code(combat->owner) < MAX_PLAYERS) {
            combat->ftl_type = ship->d.ftl_type;
        } else {
            combat->ftl_type = (int8_t)INITSHIP::Best_Warp_Drive(world, combat->owner);
        }

        combat->combat_speed_base = ship->d.combat_speed;
        combat->size_class = ship->d.size;
        combat->unit_status = 0;

        for (int i = 0; i < 5; ++i) {
            combat->special_device_flags[i] = ship->d.special_device_flags[i];
            combat->special_device_damage_flags[i] = ship->special_device_damage_flags[i];
        }

        for (int i = 0; i < 8; ++i) {
            combat->weapons[i].weapon_id = ship->d.ship_weapon[i].type;
            combat->weapons[i].count = ship->d.ship_weapon[i].current_count;
            combat->weapons[i].arc = ship->d.ship_weapon[i].firing_arc;
            combat->weapons[i].specials = ship->d.ship_weapon[i].specials;
            combat->weapons[i].ammo = (uint8_t)ship->d.ship_weapon[i].ammo;

            if (combat->weapons[i].arc == WEAPON_FIRING_ARC_360) {
                combat->weapons[i].arc = WEAPON_FIRING_ARC_ALL_SECTORS;
            }

            combat->weapons[i].active = 1;
            combat->weapons[i].shots_left = combat->weapons[i].count;

            uint16_t weapon_id = combat->weapons[i].weapon_id;
            if (TECHDATA::weapons[weapon_id].type == WEAPON_TYPE_TORPEDO) {
                combat->weapons[i].ammo = 0;
            } else if (TECHDATA::weapons[weapon_id].type != WEAPON_TYPE_MISSILE) {
                combat->weapons[i].ammo = TECHDATA::weapons[weapon_id].ammo;
            }

            if (combat->weapons[i].weapon_id == WEAPON_ANTI_MISSILE_ROCKET) {
                combat->weapons[i].ammo *= combat->weapons[i].count;
            }

            combat->weapons[i].status = 0;
        }

        for (int i = 0; i < 8; ++i) {
            combat->weapon_ready_flags[i] = 1;
        }

        combat->crew_quality = ship->crew_quality;

        combat->officer_id = game::Arrived_Captain(world, *ship);

        if (ship->d.ship_type == SHIP_TYPE_COMBAT && factions::Legacy_Code(ship->owner) <= MAX_PLAYERS) {
            combat->marine_count = (uint8_t)TECHDATA::hull_data[combat->size_class].marines;
            if (struct_::Test_Bit_Field(combat->special_device_flags, SPECIAL_TROOP_PODS) == 1 &&
                struct_::Test_Bit_Field(combat->special_device_damage_flags, SPECIAL_TROOP_PODS) == 0) {
                combat->marine_count *= 2;
            }
        } else {
            combat->marine_count = -1;
        }

        combat->structure_max = INITSHIP::Get_Ship_Structure(*ship, world.rules.strategic_combat_flag != 0);
        combat->armor_remaining = INITSHIP::Get_Ship_Armor_Hits(*ship) - ship->armor_damage;
        combat->armor_type = ship->d.armor_type;
        combat->structure_damage = ship->structural_damage;

        if (combat->structure_damage > combat->structure_max) {
            combat->structure_damage = combat->structure_max - 1;
        }

        if (combat->size_class == SHIP_SIZE_DOOM_STAR &&
            factions::Legacy_Code(combat->previous_owner) < MAX_PLAYERS) {
            combat->picture_num = 43 /* 0x2b */;
        } else {
            combat->picture_num = ship->d.picture_num;
        }

        combat->is_retreating = 0;
        CMBTFIR2::Init_Internal_Space(unit, combat->size_class);

        combat->shield_current_hits = (uint16_t)((int32_t)(100 - ship->shield_damage_percent) *
            combat->shield_max_hits / 100);
        combat->drive_current_hits = (uint16_t)((int32_t)(100 - ship->drive_damage_percent) *
            combat->drive_max_hits / 100);
        combat->computer_current_hits = (uint16_t)(combat->computer_max_hits - ship->computer_damage);

        combat->shield_arc_max = Calc_Combat_Shield_Max(unit, combat->size_class, in_nebula);
        for (int i = 0; i < 4; ++i) {
            combat->shield_arc_current[i] = combat->shield_arc_max;
        }

        if (factions::Legacy_Code(combat->owner) > MAX_PLAYERS && combat->ftl_type == DRIVE_NO_DRIVE) {
            switch (factions::Legacy_Code(combat->owner)) {
                case 9:
                case 11:
                    combat->ftl_type = DRIVE_ANTI_MATTER_DRIVE;
                    break;
                case 10:
                case 14:
                    combat->ftl_type = DRIVE_FUSION_DRIVE;
                    break;
                case 12:
                case 13:
                    combat->ftl_type = DRIVE_INTERPHASED_DRIVE;
                    break;
                default:
                    break;
            }
        }

        Init_Special_Devices(unit);
    }

    void __cdecl Init_Special_Devices(int16_t combat_ship_idx) {
        Init_Special_Devices(MOX::combat_data[combat_ship_idx]);
    }

    static void Init_Special_Devices(s_combat_data& unit) {
        auto* ship = &unit;

        ship->stasis_source_idx = COMBAT_SHIP_NONE;
        ship->black_hole_source_idx = COMBAT_SHIP_NONE;
        ship->reflected_damage_pool = 0;
        ship->black_hole_flag = 0;
        ship->combat_status_flags = 0;
        ship->field42_0x49 = 0;
        ship->plasma_web_damage = 0;
        ship->special_cooldown = COMBAT_SHIP_NONE;
        ship->special_status_flag = 0;
        ship->special_status_timer = 0;

        if (Has_Operational_Combat_Special(unit, SPECIAL_CLOAKING_DEVICE) ||
            (CMBTFIR2::combat_bonus.stealth_field_beam_defense != 0 &&
                Has_Operational_Combat_Special(unit, SPECIAL_STEALTH_FIELD))) {
            ship->special_status_flag = 1;
        }
        if (Has_Operational_Combat_Special(unit, SPECIAL_PHASING_CLOAK)) {
            ship->special_status_timer = CMBTFIR2::combat_bonus.phasing_cloak_effective_turns;
            ship->special_status_flag = ship->special_status_timer != 0 ? 4 : 1;
        }

        if (Has_Operational_Combat_Special(unit, SPECIAL_HYPER_X_CAPACITORS)) {
            for (int i = 0; i < 8; ++i) {
                if (TECHDATA::weapons[ship->weapons[i].weapon_id].type == WEAPON_TYPE_BEAM) {
                    ship->weapons[i].status = 1;
                }
            }
        }

        if (Has_Operational_Combat_Special(unit, SPECIAL_FAST_MISSILE_RACKS)) {
            for (int i = 0; i < 8; ++i) {
                if (TECHDATA::weapons[ship->weapons[i].weapon_id].type == WEAPON_TYPE_MISSILE) {
                    ship->weapons[i].status = 1;
                }
            }
        }
    }

    int16_t __cdecl Calc_Combat_Shield_Max(int16_t ship_idx) {
        const auto* ship = &MOX::combat_data[ship_idx];
        const auto hull = Is_Combat_Satellite(ship) ? Combat_Satellite_Hull_Class(ship) : ship->size_class;
        return Calc_Combat_Shield_Max(*ship, hull, MOX::in_nebula_flag != 0);
    }

    int16_t Calc_Combat_Shield_Max(const s_combat_data& unit, int16_t hull_class, bool in_nebula) {
        int16_t max_shield = 0;
        const auto shield_type = unit.shield_type;
        if (shield_type > 0) {
            max_shield = (int16_t)TECHDATA::Shield_Strength(hull_class, shield_type);

            // Shields are suppressed in a nebula unless the ship has specific warp/shield stabilization (Special 13)
            if (in_nebula) {
                if (!Has_Operational_Combat_Special(unit, SPECIAL_HARD_SHIELDS)) {
                    max_shield = 0;
                }
            }

            // Multi-Phased Shields apply the configured capacity bonus.
            if (Has_Operational_Combat_Special(unit, SPECIAL_MULTI_PHASED_SHIELDS)) {
                max_shield = (int16_t)
                    TECHDATA::Apply_Multi_Phased_Shields_Bonus(max_shield);
            }
        }

        return max_shield;
    }

    int16_t __cdecl Does_Combat_Ship_Have_Special(int16_t ship_idx, int16_t special_id) {
        return Has_Operational_Combat_Special(MOX::combat_data[ship_idx], special_id);
    }

    bool Has_Operational_Combat_Special(const s_combat_data& unit, int16_t special_id) {
        return struct_::Read_Bit_Field(unit.special_device_flags, special_id) &&
            !struct_::Read_Bit_Field(unit.special_device_damage_flags, special_id);
    }
    void __cdecl Recharge_Shields(bool time_warp_only) {
        Recharge_Shields(game::current_combat, time_warp_only);
    }

    void Recharge_Shields(game::s_combat_context& combat, bool time_warp_only) {
        if (combat.combat_total_ship_count <= 1) {
            return;
        }

        for (int16_t ship_idx = 1; ship_idx < combat.combat_total_ship_count; ++ship_idx) {
            auto* ship = &combat.combat_data[ship_idx];

            if (time_warp_only && !Has_Operational_Combat_Special(*ship, SPECIAL_TIME_WARP_FACILITATOR)) {
                continue;
            }

            if (ship->shield_type > 0 &&
                ship->stasis_source_idx == COMBAT_SHIP_NONE &&
                ship->shield_current_hits > 0) {
                uint32_t recharge_rate = shield_recharge_rate.standard;
                if (Has_Operational_Combat_Special(*ship, SPECIAL_SHIELD_CAPACITOR)) {
                    recharge_rate = shield_recharge_rate.capacitor;
                }

                uint64_t recharge_pool =
                    ((uint64_t)ship->shield_arc_max * recharge_rate) / 10;

                if (recharge_pool > 0) {
                    bool changed = true;
                    while (recharge_pool > 0 && changed) {
                        changed = false;
                        for (int16_t arc = 0; arc < 4; ++arc) {
                            if (ship->shield_arc_current[arc] < ship->shield_arc_max) {
                                if (recharge_pool > 0) {
                                    recharge_pool--;
                                    changed = true;
                                    ship->shield_arc_current[arc]++;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    void __cdecl Increment_Bhg(game::owner_slot owner, bool time_warp_only) {
        auto& combat = game::current_combat;
        const bool initiative = MOX::combat_init != 0;
        bool collapse[MAX_COMBAT_SHIPS] = {};
        uint8_t collapse_count[MAX_COMBAT_SHIPS] = {};
        uint16_t collapse_source[MAX_COMBAT_SHIPS] = {};

        if (combat.combat_total_ship_count > 1) {
            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                s_combat_data& ship = combat.combat_data[i];

                if (ship.unit_status == 0 &&
                    (initiative || ship.owner == owner) &&
                    (!time_warp_only ||
                        !initiative ||
                        Has_Operational_Combat_Special(ship, SPECIAL_TIME_WARP_FACILITATOR))) {
                    if (ship.stasis_source_idx == COMBAT_SHIP_NONE && ship.black_hole_source_idx != COMBAT_SHIP_NONE) {
                        ship.black_hole_flag++;

                        if (ship.black_hole_flag == 3) {
                            collapse[i] = true;
                            collapse_count[i] = ship.black_hole_flag;
                            collapse_source[i] = ship.black_hole_source_idx;
                        }
                    }
                }
            }

            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                if (collapse[i]) {
                    for (int16_t pending = 1;
                         pending < combat.combat_total_ship_count;
                         ++pending) {
                        if (collapse[pending]) {
                            combat.combat_data[pending].black_hole_flag =
                                collapse_count[pending];
                            combat.combat_data[pending].black_hole_source_idx =
                                collapse_source[pending];
                        }
                    }

                    combat.cur_ship = i;
                    const auto& ship = combat.combat_data[i];
                    CMBTFIRE::Destroy_Ship(i, ship.x * 20, ship.y * 20, 1);
                }
            }

            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                if (collapse[i]) {
                    combat.combat_data[i].black_hole_flag = 0;
                    combat.combat_data[i].black_hole_source_idx = COMBAT_SHIP_NONE;
                }
            }
        }
    }

    static void Refresh_Combat_Stats(bool time_warp_only) {
        for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
            if (i == 0 && MOX::cmbt_colony_id == game::NO_COLONY) continue;
            if (time_warp_only && !Does_Combat_Ship_Have_Special(i, SPECIAL_TIME_WARP_FACILITATOR)) continue;
            auto& ship = MOX::combat_data[i];
            ship.current_speed = COMBAT1::Calc_Current_Speed(i);
            ship.tac_val_attack = CMBTFIR2::Offensive_Combat_Bonus(i);
            ship.tac_val_defense = CMBTFIR2::Defensive_Combat_Bonus(i, 0);
            ship.tac_val_evade = CMBTFIR2::Defensive_Combat_Bonus(i, 1);
        }
    }

    int16_t Run_Live_Tactical_Round() {
        auto& combat = game::current_combat;
        auto first = combat.attacking_faction;
        auto second = combat.defending_faction;
        if (second.code == MAX_PLAYERS) std::swap(first, second);
        const auto show = [] { if (MOX::super_fast_flag != 0) CMBTDRW1::Draw_Super_Fast_Screen(); };

        Refresh_Combat_Stats(false);
        RUSS::Mox_Update();
        Reactivate_Combat_Missiles_For_Pass(false);
        RUSS::Mox_Update();
        CMBTAI::fleet_target = -1;
        int16_t winner;

        if (MOX::combat_init == 0) {
            COMBAT1::Do_Combat_Turn(first, false);
            COMBAT1::Check_For_Winner();
            Plasma_Web_Damage(second, false);
            show();

            winner = COMBAT1::Check_For_Winner();
            if (winner == 0) {
                CMBTAI::fleet_target = -1;
                COMBAT1::Do_Combat_Turn(second, false);
                COMBAT1::Check_For_Winner();
            }
            Plasma_Web_Damage(first, false);
            show();

            winner = COMBAT1::Check_For_Winner();
            if (winner == 0) {
                CMBTAI::fleet_target = -1;
                COMBAT1::Do_Combat_Turn(first, true);
                COMBAT1::Check_For_Winner();
                Increment_Bhg(first, true);
            }
            show();

            winner = COMBAT1::Check_For_Winner();
            if (winner == 0) {
                CMBTAI::fleet_target = -1;
                COMBAT1::Do_Combat_Turn(second, true);
                COMBAT1::Check_For_Winner();
                Increment_Bhg(second, true);
            }
            show();
            winner = COMBAT1::Check_For_Winner();
        } else {
            constexpr game::owner_slot all_sides{0};
            COMBAT1::Do_Combat_Turn(all_sides, false);
            Increment_Bhg(all_sides, false);
            Plasma_Web_Damage(game::NO_OWNER, false);
            winner = COMBAT1::Check_For_Winner();
            if (winner == 0) {
                COMBAT1::Update_Phasing_Cloak_Timers(combat, true);
                Recharge_Shields(true);
                Repair_All_Combat_Ships(true);
                Refresh_Combat_Stats(true);
                Reactivate_Combat_Missiles_For_Pass(true);
                RUSS::Mox_Update();
                COMBAT1::Do_Combat_Turn(all_sides, true);
                Increment_Bhg(all_sides, true);
                Plasma_Web_Damage(game::NO_OWNER, true);
                winner = COMBAT1::Check_For_Winner();
            }
            show();
        }

        ++combat.combat_turn;
        End_Of_Turn_Bookeeping();
        return winner;
    }

    void __cdecl End_Of_Turn_Bookeeping() {
        COMBAT1::Update_Phasing_Cloak_Timers(game::current_combat, false);
        Recharge_Shields(false);
        Repair_All_Combat_Ships(false);

        int16_t turn = MOX::combat_turn;
        if (MOX::combat_data->unit_status == 0 &&
            (int16_t)(turn % ground_defense.garrison_turns_to_replace) == 0) {
            for (int16_t i = 0; i < 8; ++i) {
                s_combat_weapon_slot* slot = &MOX::combat_data->weapons[i];
                uint16_t weapon_id = slot->weapon_id;

                if (TECHDATA::weapons[weapon_id].type == WEAPON_TYPE_FIGHTER) {
                    if (weapon_id == WEAPON_HEAVY_FIGHTER) {
                        slot->count = ground_defense.garrison_heavy_fighters;
                    } else if (weapon_id == WEAPON_BOMBER) {
                        slot->count = ground_defense.garrison_bombers;
                    } else if (weapon_id == WEAPON_INTERCEPTOR) {
                        slot->count = ground_defense.garrison_interceptors;
                    }
                    slot->ammo = 1;
                }
            }
        }
    }

    void __cdecl Repair_All_Combat_Ships(bool time_warp_only) {
        int32_t attacker_bonus;
        int32_t defender_bonus;

        attacker_bonus = CMBTFIR2::Get_Fleet_Engineer_Bonus(MOX::attacking_faction);
        defender_bonus = CMBTFIR2::Get_Fleet_Engineer_Bonus(MOX::defending_faction);

        if (const auto* attacker = player_roster::Find(current_state, factions::Player(MOX::attacking_faction));
            attacker && attacker->traits[TRAIT_CYBERNETIC] != 0) {
            attacker_bonus += repair_rate.cyber;
        }

        if (const auto* defender = player_roster::Find(current_state, factions::Player(MOX::defending_faction));
            defender && defender->traits[TRAIT_CYBERNETIC] != 0) {
            defender_bonus += repair_rate.cyber;
        }

        for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
            int32_t repair_amount = 0;

            if (time_warp_only && Does_Combat_Ship_Have_Special(i, SPECIAL_TIME_WARP_FACILITATOR) == 0) {
                continue;
            }

            if (MOX::combat_data[i].unit_status == 0 &&
                MOX::combat_data[i].is_captured == 0 &&
                !CMBTMOV1::Ship_Is_In_Stasis(i)) {
                if (COMBINIT::Does_Combat_Ship_Have_Special(i, SPECIAL_AUTOMATED_REPAIR_UNIT) != 0) {
                    repair_amount = repair_rate.aru;
                }

                if (amoeba_regeneration != 0 &&
                    COMBINIT::Does_Combat_Ship_Have_Special(i, SPECIAL_REGENERATION) != 0) {
                    repair_amount += repair_rate.regen;
                }

                if (factions::Legacy_Code(MOX::combat_data[i].owner) == MOX::attacking_faction.code) {
                    repair_amount += attacker_bonus;
                } else {
                    repair_amount += defender_bonus;
                }

                if (repair_amount > 0) {
                    if (repair_amount > INT16_MAX) {
                        repair_amount = INT16_MAX;
                    }
                    CMBTFIR2::Repair_Combat_Ship(i, (int16_t)repair_amount);
                }
            }
        }
    }
    static void Unload_Combat_Ship(game::s_game_state& state, s_combat_data& unit, int16_t live_index);

    static void Change_Battle_Relations(game::s_game_state& state, int16_t change, game::id_player player,
        game::id_player target, int16_t reason, int16_t star_idx, int16_t losses) {
        if (&state == &current_state) NETMOX::Russ_Change_Relations(change, player, target, reason, star_idx, losses);
        else diplomac::Change_Relations(state, change, player, target, reason, star_idx, losses);
    }

    static void Apply_Bio_Weapon_Penalty(game::s_game_state& state, game::id_player player,
        int16_t star_idx, int16_t colony_pop_lost);

    static bool Is_Antaran_Reserve(const s_combat_data& unit) {
        return unit.ship_id == game::NO_SHIP && unit.previous_owner == game::owner_slot{MAX_PLAYERS} &&
            unit.officer_id == game::NO_LEADER;
    }

    static bool Has_Detached_Engineer(const game::s_game_state& state,
        std::span<const s_combat_data> units, game::owner_slot owner) {
        return std::ranges::any_of(units, [&](const s_combat_data& unit) {
            return unit.owner == owner && unit.is_captured == 0 && unit.unit_status == 0 &&
                unit.officer_id != game::NO_LEADER && CMBTFIR2::Engineer_Bonus(state, unit.officer_id) > 0;
        });
    }

    static void Settle_Tactical_Battle(game::s_game_state& state, std::span<s_combat_data> units,
        const s_tactical_aftermath& aftermath, int16_t star_idx, s_satellite_capture_state& satellites) {
        const bool live = &state == &current_state;
        const auto attacker_faction = aftermath.attacker;
        const auto defender_faction = aftermath.defender;
        const auto colony = aftermath.colony;
        const auto colony_pop_lost = aftermath.population_lost;
        const auto combat_winner = aftermath.winner;
        int16_t leader_count = 0;
        int16_t defender_losses = 0;
        int16_t attacker_losses = 0;
        int32_t defender_power_lost = 0;
        int32_t attacker_power_lost = 0;
        game::id_leader leaders[MAX_LEADERS];

        auto victor = game::NO_OWNER;
        if (combat_winner < 0) {
            victor = defender_faction;
        } else if (combat_winner == 666) {
            victor = game::NO_OWNER;
        } else {
            victor = attacker_faction;
        }
        const auto victor_player = factions::Player(victor);

        for (size_t row = 0; row < units.size(); ++row) {
            const auto live_index = static_cast<int16_t>(row + 1);
            if (live) COMBINIT::Init_Special_Devices(live_index);
            auto* ship = &units[row];

            if (ship->ship_id == game::NO_SHIP && ship->ftl_type == DRIVE_NO_DRIVE && !Is_Antaran_Reserve(*ship) &&
                (ship->unit_status == 5 ||
                    victor == attacker_faction || ship->owner != defender_faction)) {
                const auto entry = state.colonies.find(colony);
                if (star_idx != game::ANTARES_POSITION && entry != state.colonies.end()) {
                    const auto* col = &entry->second;
                    int16_t satellite_building = -1;
                    if (col->buildings[BUILDING_STAR_BASE] != 0) {
                        satellite_building = BUILDING_STAR_BASE;
                    } else if (col->buildings[BUILDING_BATTLESTATION] != 0) {
                        satellite_building = BUILDING_BATTLESTATION;
                    } else if (col->buildings[BUILDING_STAR_FORTRESS] != 0) {
                        satellite_building = BUILDING_STAR_FORTRESS;
                    }

                    if (satellite_building != -1) {
                        if (ship->unit_status != 5 && aftermath.capture_satellites &&
                            attacker_faction != game::NO_OWNER && victor == attacker_faction && ship->owner == attacker_faction) {
                            Record_Captured_Satellite_State(&satellites, colony, satellite_building);
                        }
                        ERICNET::Remove_Building(state, colony, satellite_building);
                    }
                }
                continue;
            }

            const bool discard_monster_capture =
                factions::Legacy_Code(ship->owner) >= MAX_PLAYERS &&
                ship->previous_owner != ship->owner &&
                !aftermath.keep_monster_captures;
            const auto strategic_entry = state.ships.find(ship->ship_id);
            auto* strategic = strategic_entry == state.ships.end() ? nullptr : &strategic_entry->second;

            if ((ship->unit_status == 5 && ship->is_retreating != 2) ||
                (ship->is_captured != 0 && ship->owner != victor) ||
                discard_monster_capture) {
                ship->unit_status = 5;

                if (attacker_faction == ship->owner) {
                    attacker_losses += (ship->size_class + 1);
                    attacker_power_lost += (1 << (ship->size_class + 1));
                } else {
                    defender_losses += (ship->size_class + 1);
                    defender_power_lost += (1 << (ship->size_class + 1));
                }

                if (strategic && ship->officer_id != game::NO_LEADER) {
                    const auto officer_idx = ship->officer_id;
                    if (state.leaders.at(officer_idx.id).eta > 0) {
                        OFFICER::Move_Officer_To_Pool(state, officer_idx);
                    } else {
                        const auto* owner = player_roster::Find(state, factions::Player(ship->owner));
                        if (owner && owner->tech_applications[TECH_APP_SURVIVAL_PODS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                            leaders[leader_count] = officer_idx;
                            leader_count++;
                            strategic->officer_id = game::NO_LEADER;
                        } else {
                            OFFICER::Kill_Officer(state, officer_idx);
                        }
                    }
                }
            } else {
                const bool repair_unit = struct_::Read_Bit_Field(ship->special_device_flags, SPECIAL_AUTOMATED_REPAIR_UNIT) &&
                    !struct_::Read_Bit_Field(ship->special_device_damage_flags, SPECIAL_AUTOMATED_REPAIR_UNIT);
                const auto* owner = player_roster::Find(state, factions::Player(ship->owner));
                if (repair_unit || (live ? CMBTFIR2::Get_Fleet_Engineer_Bonus(ship->owner) > 0 : Has_Detached_Engineer(state, units, ship->owner)) ||
                    (owner && (owner->tech_applications[TECH_APP_ADVANCED_DAMAGE_CONTROL] == TECH_RESEARCH_STATUS_RESEARCHED ||
                        owner->traits[TRAIT_CYBERNETIC] != 0))) {
                    CMBTFIR2::Clear_Internal_Space(ship);
                    for (int16_t j = 0; j < 5; ++j) {
                        ship->special_device_damage_flags[j] = 0;
                    }
                    ship->structure_damage = 0;
                    if (strategic) {
                        ship->armor_remaining = INITSHIP::Get_Ship_Armor_Hits(*strategic);
                    }
                }

                const bool retained_crystal_capture =
                    aftermath.keep_monster_captures &&
                    factions::Legacy_Code(ship->owner) == NONPLAYER_SHIP_TYPE_CRYSTAL &&
                    ship->previous_owner != ship->owner &&
                    ship->owner == victor &&
                    strategic;
                if (retained_crystal_capture) {
                    strategic->d.speed = 0;
                }

                Unload_Combat_Ship(state, *ship, live ? live_index : -1);
            }
        }

        const auto attacking_player = factions::Player(attacker_faction);
        const auto defending_player = factions::Player(defender_faction);
        if (auto* attacker = player_roster::Find(state, attacking_player)) {
            if (aftermath.biological_weapons) {
                Apply_Bio_Weapon_Penalty(state, attacking_player, star_idx, colony_pop_lost);
            }
            if (auto* defender = player_roster::Find(state, defending_player)) {
                attacker->ship_war_losses[defending_player.id] += (int16_t)attacker_power_lost;
                defender->ship_war_losses[attacking_player.id] += (int16_t)defender_power_lost;

                if (defender_losses <= 0) {
                    defender_losses = 1;
                }

                if (aftermath.real_attack) {
                    if (colony_pop_lost > 0) {
                        Change_Battle_Relations(state, -10000, attacking_player, defending_player, 10, star_idx, colony_pop_lost);
                    }
                    Change_Battle_Relations(state, -15 * defender_losses, attacking_player, defending_player, 11, star_idx, 0);
                }
            }
        }

        for (const auto& unit : units) {
            const auto* ship = &unit;
            if ((ship->unit_status == 0 || ship->is_retreating == 2) &&
                ship->officer_id != game::NO_LEADER &&
                ship->owner == victor &&
                state.ships.contains(ship->ship_id)) {
                int16_t xp = (victor == attacker_faction) ? defender_losses : attacker_losses;
                xp /= 2;
                if (xp < 1) {
                    xp = 1;
                }
                OFFICER::Give_Officer_XP(state, victor_player, ship->officer_id, xp);
            }
        }

        if (leader_count > 0) {
            for (int16_t j = 0; j < leader_count; ++j) {
                int16_t ship_idx_found = 0;
                int16_t ship_assigned = 0;
                const auto leader_id = leaders[j];

                for (auto& unit : units) {
                    if (ship_idx_found != 0) {
                        break;
                    }
                    auto* ship = &unit;
                    if (ship->unit_status == 5 && ship->is_retreating != 2) continue;
                    const auto strategic_entry = state.ships.find(ship->ship_id);
                    auto* strategic = strategic_entry == state.ships.end() ? nullptr : &strategic_entry->second;
                    auto& leader = state.leaders.at(leader_id.id);
                    if (!strategic || factions::From_Player(leader.employer) != ship->owner) continue;
                    if (strategic->officer_id == game::NO_LEADER) {
                        ship_idx_found = 1;
                        if (auto* original = game::Find_Leader_Ship(state, leader)) original->officer_id = game::NO_LEADER;
                        strategic->officer_id = leader_id;
                        ship->officer_id = leader_id;
                        game::Set_Leader_Ship(leader, *strategic, -1);
                    }
                    ship_assigned = 1;
                }

                if (ship_idx_found != 0 || ship_assigned != 0) {
                    if (victor_player != game::NO_PLAYER && state.leaders.at(leader_id.id).employer == victor_player) {
                        int16_t xp = (victor == attacker_faction) ? defender_losses : attacker_losses;
                        xp /= 2;
                        if (xp < 1) {
                            xp = 1;
                        }
                        OFFICER::Give_Officer_XP(state, victor_player, leader_id, xp);
                    }
                }

                if (ship_idx_found == 0) {
                    if (ship_assigned == 1) {
                        OFFICER::Move_Officer_To_Pool(state, leader_id);
                    } else {
                        OFFICER::Kill_Officer(state, leader_id);
                    }
                }
            }
        }

        for (const auto& unit : units) {
            const auto* ship = &unit;
            const auto strategic_entry = state.ships.find(ship->ship_id);
            auto* strategic = strategic_entry == state.ships.end() ? nullptr : &strategic_entry->second;

            if (star_idx == game::ANTARES_POSITION &&
                Is_Antaran_Reserve(*ship) &&
                ship->unit_status == 5) {
                antarans::Kill_Antaran_Defensive_Ship(state, ship->size_class);
            } else if (ship->unit_status == 5 && strategic && ship->is_retreating != 2) {
                if (factions::Legacy_Code(ship->previous_owner) == MAX_PLAYERS) {
                    antarans::Kill_Antaran_Offensive_Ship(state, ship->size_class);
                }
                if (strategic->officer_id != game::NO_LEADER) {
                    OFFICER::Move_Officer_To_Pool(state, strategic->officer_id);
                }
                SHIPS::Kill_Ship(state, *strategic);
            } else if (ship->owner == victor && strategic) {
                int16_t xp = (victor == attacker_faction) ? defender_losses : attacker_losses;
                xp /= 2;
                if (xp < 1) {
                    xp = 1;
                }
                const uint16_t max_xp = ERICNET::crew_xp_cap != 0 && factions::Player(strategic->owner) != game::NO_PLAYER
                    ? ERICNET::crew_xp_cap : UINT16_MAX;
                strategic->crew_experience = (uint16_t)std::min<int32_t>(
                    strategic->crew_experience + xp, max_xp);
            }
        }

        if (const auto entry = state.colonies.find(colony); entry != state.colonies.end()) {
            const auto* col = &entry->second;
            if (col->outpost_flag == 0 && col->n_pops == 0) {
                int16_t has_buildings = 0;
                for (int16_t i = 0; i < BUILDING_COUNT; ++i) {
                    if (has_buildings != 0) {
                        break;
                    }
                    has_buildings += col->buildings[i];
                }
                if (has_buildings == 0) {
                    BOMB::Destroy_Colony(state, colony, 1);
                }
            }
        }
    }

    s_satellite_capture_state Apply_Tactical_Aftermath(game::s_game_state& state,
        std::span<s_combat_data> units, const s_tactical_aftermath& aftermath) {
        s_satellite_capture_state satellites;
        if (&state != &current_state) {
            Settle_Tactical_Battle(state, units, aftermath, game::Destination_Row(state, aftermath.destination), satellites);
        }
        return satellites;
    }

    void __cdecl End_Of_Combat(int16_t star_idx, int16_t colony_pop_lost, int16_t combat_winner) {
        const s_tactical_aftermath aftermath{
            .colony = MOX::cmbt_colony_id, .attacker = MOX::attacking_faction, .defender = MOX::defending_faction,
            .population_lost = colony_pop_lost, .winner = combat_winner,
            .biological_weapons = MOX::bio_weapon_flag != 0, .real_attack = real_attack_flag != 0,
            .keep_monster_captures = crystal_keep != 0, .capture_satellites = satellite_capture_enabled != 0,
        };
        const auto units = MOX::combat_total_ship_count > 1
            ? std::span(MOX::combat_data + 1, static_cast<size_t>(MOX::combat_total_ship_count - 1))
            : std::span<s_combat_data>{};
        Settle_Tactical_Battle(current_state, units, aftermath, star_idx, satellite_capture_state);
    }

    void __cdecl Unload_Combat_Ship(int16_t combat_ship_idx) {
        Unload_Combat_Ship(current_state, MOX::combat_data[combat_ship_idx], combat_ship_idx);
    }

    static void Unload_Combat_Ship(game::s_game_state& state, s_combat_data& unit, int16_t live_index) {
        const auto strategic_entry = state.ships.find(unit.ship_id);
        auto* strategic = strategic_entry == state.ships.end() ? nullptr : &strategic_entry->second;
        if (!strategic) return;
        auto& ship = *strategic;

        if (ship.d.combat_speed == 0) {
            unit.drive_current_hits = unit.drive_max_hits;
        } else if (live_index >= 0) {
            while (unit.current_speed < 1) {
                unit.drive_current_hits++;
                unit.current_speed = COMBAT1::Calc_Current_Speed(live_index);
            }
        }

        if (unit.drive_max_hits < unit.drive_current_hits) unit.drive_current_hits = unit.drive_max_hits;

        ship.owner = unit.owner;
        for (int16_t i = 0; i < 8; ++i) {
            ship.d.ship_weapon[i].current_count = unit.weapons[i].count;
        }
        for (int16_t i = 0; i < 5; ++i) {
            ship.special_device_damage_flags[i] = unit.special_device_damage_flags[i];
        }

        ship.structural_damage = unit.structure_damage;
        ship.armor_damage = INITSHIP::Get_Ship_Armor_Hits(ship) - unit.armor_remaining;
        ship.computer_damage = unit.computer_max_hits - unit.computer_current_hits;

        if (unit.shield_max_hits > 0) {
            ship.shield_damage_percent = static_cast<int8_t>(Damage_Percent_From_Hits(unit.shield_max_hits, unit.shield_current_hits));
        }
        if (unit.drive_max_hits > 0) {
            ship.drive_damage_percent = static_cast<int8_t>(Damage_Percent_From_Hits(unit.drive_max_hits, unit.drive_current_hits));
        }

        for (int16_t i = 0; i < 8; ++i) {
            if (TECHDATA::weapons[unit.weapons[i].weapon_id].type == WEAPON_TYPE_FIGHTER) {
                ship.d.ship_weapon[i].current_count = Surviving_Weapon_Count_From_Hits(unit.weapon_hits[i], unit.weapon_hits_per_unit[i]);
            }
        }
    }

    void __cdecl Apply_Bio_Weapon_Penalty(game::id_player player, int16_t star_idx, int16_t colony_pop_lost) {
        Apply_Bio_Weapon_Penalty(current_state, player, star_idx, colony_pop_lost);
    }

    static void Apply_Bio_Weapon_Penalty(game::s_game_state& state, game::id_player player, int16_t star_idx, int16_t colony_pop_lost) {
        if (player.id >= MAX_PLAYERS) return;
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& other = state.players[i];
            if (other.objectives != PLAYER_OBJECTIVE_HUMAN && other.id != player) {
                int16_t change = -(int16_t)game_random::Random(state, 10);
                Change_Battle_Relations(state, change, player, other.id, 6, star_idx, colony_pop_lost);
            }
        }
    }
} // namespace COMBINIT
