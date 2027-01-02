#include "pch.h"

#include "lua/lua_game.h"

namespace {
    int16_t Wrap_Int16(int64_t value) {
        int32_t wrapped = (int32_t)(value % 0x10000);
        if (wrapped < 0) {
            wrapped += 0x10000;
        }
        if (wrapped > INT16_MAX) {
            wrapped -= 0x10000;
        }
        return (int16_t)wrapped;
    }

    int16_t Saturate_Int16(int64_t value) {
        if (value > INT16_MAX) {
            return INT16_MAX;
        }
        if (value < INT16_MIN) {
            return INT16_MIN;
        }
        return (int16_t)value;
    }

    int32_t Apply_Ordnance_Bonus(int16_t damage, int16_t bonus) {
        return ((int32_t)damage * bonus) / 100;
    }

    int32_t Octagonal_Distance(int32_t dx, int32_t dy) {
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        return dx > dy ? dx + dy / 2 : dy + dx / 2;
    }

    uint8_t Spherical_Ship_Radius(CMBTFIRE::SPHERICAL_EFFECT effect) {
        switch (effect) {
            case CMBTFIRE::SPHERICAL_EFFECT_PULSAR:
                return CMBTFIRE::spherical_range_to_ship.pulsar;
            case CMBTFIRE::SPHERICAL_EFFECT_SPATIAL_COMPRESSOR:
                return CMBTFIRE::spherical_range_to_ship.spatial_compressor;
            case CMBTFIRE::SPHERICAL_EFFECT_PLASMA_FLUX:
                return CMBTFIRE::spherical_range_to_ship.plasma_flux;
            case CMBTFIRE::SPHERICAL_EFFECT_DRIVE_EXPLOSION:
                return CMBTFIRE::spherical_range_to_ship.drive_explosion;
        }
        return 0;
    }

    uint32_t Spherical_Missile_Radius(
        CMBTFIRE::SPHERICAL_EFFECT effect) {
        switch (effect) {
            case CMBTFIRE::SPHERICAL_EFFECT_PULSAR:
                return CMBTFIRE::spherical_range_to_missile.pulsar;
            case CMBTFIRE::SPHERICAL_EFFECT_SPATIAL_COMPRESSOR:
                return CMBTFIRE::spherical_range_to_missile.spatial_compressor;
            case CMBTFIRE::SPHERICAL_EFFECT_PLASMA_FLUX:
                return CMBTFIRE::spherical_range_to_missile.plasma_flux;
            case CMBTFIRE::SPHERICAL_EFFECT_DRIVE_EXPLOSION:
                return CMBTFIRE::spherical_range_to_missile.drive_explosion;
        }
        return 0;
    }

    bool Can_Bomb_Planet(
        game::s_combat_context& combat_state, const game::s_game_state& world,
        int16_t ship_idx,
        int16_t planet_idx,
        uint8_t bombing_range) {
        int16_t ship_offset_x;
        int16_t ship_offset_y;
        int16_t planet_offset_x;
        int16_t planet_offset_y;
        COMBINIT::Ship_Center_Offsets(world, combat_state,
            ship_idx, &ship_offset_x, &ship_offset_y);
        COMBINIT::Ship_Center_Offsets(world, combat_state,
            planet_idx, &planet_offset_x, &planet_offset_y);

        int32_t distance_x =
            combat_state.combat_data[ship_idx].x * 20 + ship_offset_x -
            (combat_state.combat_data[planet_idx].x * 20 + planet_offset_x);
        int32_t distance_y =
            combat_state.combat_data[ship_idx].y * 20 + ship_offset_y -
            (combat_state.combat_data[planet_idx].y * 20 + planet_offset_y);
        if (distance_x < 0) {
            distance_x = -distance_x;
        }
        if (distance_y < 0) {
            distance_y = -distance_y;
        }

        const int32_t combined_offset_x =
            ship_offset_x + planet_offset_x;
        const int32_t combined_offset_y =
            ship_offset_y + planet_offset_y;
        distance_x = distance_x > combined_offset_x
            ? distance_x - combined_offset_x
            : 0;
        distance_y = distance_y > combined_offset_y
            ? distance_y - combined_offset_y
            : 0;

        const int32_t point_distance = distance_x > distance_y
            ? distance_x + distance_y / 2
            : distance_y + distance_x / 2;
        return point_distance <= 20 * (bombing_range - 1);
    }
} // namespace

namespace CMBTFIRE {
    s_mount_damage mount_dmg[HIGH_ENERGY_FOCUS_PRESENCE_COUNT] = {
        {50, 100, 150},
        {100, 150, 200},
    };

    bool Enveloping_Applies_To_Target(int16_t target_ship_idx) {
        return planet_non_enveloping == 0 || target_ship_idx != 0;
    }

    int32_t Energy_Absorber_Blocked_Damage(int32_t damage) {
        return (int32_t)(((int64_t)damage * absorber_damage_reduction) / 100);
    }

    int32_t Damper_Field_Remaining_Damage(int32_t damage) {
        return (int32_t)(((int64_t)damage * damper_field_ratio) / 100);
    }

    int32_t Ground_Defense_Structure(int16_t armor_bonus) {
        return ((int32_t)(armor_bonus + 100) *
                   ground_defense_armor_multiplier) /
            100;
    }

    bool Spherical_Effect_In_Range(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t source_ship_idx, int16_t target_idx, int16_t target_type, SPHERICAL_EFFECT effect) {
        int16_t source_offset_x;
        int16_t source_offset_y;
        COMBINIT::Ship_Center_Offsets(world, combat,
            source_ship_idx, &source_offset_x, &source_offset_y);

        const int32_t source_x =
            combat.combat_data[source_ship_idx].x * 20 + source_offset_x;
        const int32_t source_y =
            combat.combat_data[source_ship_idx].y * 20 + source_offset_y;

        if (target_type == TARGET_TYPE_MISSILE) {
            const int32_t distance = Octagonal_Distance(
                source_x - combat.missile[target_idx].x,
                source_y - combat.missile[target_idx].y);
            return (uint32_t)distance <= Spherical_Missile_Radius(effect);
        }

        int16_t target_offset_x;
        int16_t target_offset_y;
        COMBINIT::Ship_Center_Offsets(world, combat,
            target_idx, &target_offset_x, &target_offset_y);
        int32_t distance_x = source_x -
            (combat.combat_data[target_idx].x * 20 + target_offset_x);
        int32_t distance_y = source_y -
            (combat.combat_data[target_idx].y * 20 + target_offset_y);
        if (distance_x < 0) {
            distance_x = -distance_x;
        }
        if (distance_y < 0) {
            distance_y = -distance_y;
        }
        distance_x = distance_x > target_offset_x
            ? distance_x - target_offset_x
            : 0;
        distance_y = distance_y > target_offset_y
            ? distance_y - target_offset_y
            : 0;

        const int32_t distance = Octagonal_Distance(distance_x, distance_y);
        return distance < (int32_t)Spherical_Ship_Radius(effect) * 20;
    }

    void Destroy_Colony_Defense(game::s_game& owner, int16_t n_to_destroy) {
        auto& world = owner.world;
        int16_t found_count = 0;
        int16_t defense_list[4];

        if (owner.Combat().cmbt_colony_id == game::NO_COLONY) {
            return;
        }

        s_colony* colony = &world.colonies.at(owner.Combat().cmbt_colony_id);

        if (colony->buildings[BUILDING_MISSILE_BASE] != 0) {
            defense_list[found_count] = BUILDING_MISSILE_BASE;
            found_count++;
        }

        if (colony->buildings[BUILDING_GROUND_BATTERIES] != 0) {
            defense_list[found_count] = BUILDING_GROUND_BATTERIES;
            found_count++;
        }

        if (colony->buildings[BUILDING_STELLAR_CONVERTER] != 0) {
            defense_list[found_count] = BUILDING_STELLAR_CONVERTER;
            found_count++;
        }

        if (colony->buildings[BUILDING_FIGHTER_GARRISON] != 0) {
            defense_list[found_count] = BUILDING_FIGHTER_GARRISON;
            found_count++;
        }

        if (found_count < n_to_destroy) {
            n_to_destroy = found_count;
        }

        if (n_to_destroy > 0) {
            do {
            int random_val = game_random::Random(world, found_count);
                int idx = random_val - 1;
                int16_t building_id = defense_list[idx];

                ERICNET::Remove_Building(owner, owner.Combat().cmbt_colony_id, building_id);

                switch (building_id) {
                    case BUILDING_MISSILE_BASE:
                        for (int i = 0; i < 8; ++i) {
                            int8_t weapon_type_class = TECHDATA::weapons[owner.Combat().combat_data->weapons[i].weapon_id].type;
                            if (weapon_type_class == WEAPON_TYPE_MISSILE || weapon_type_class == WEAPON_TYPE_TORPEDO) {
                                owner.Combat().combat_data->weapons[i].weapon_id = 0;
                                owner.Combat().combat_data->weapons[i].count = 0;
                            }
                        }
                        break;

                    case BUILDING_GROUND_BATTERIES:
                        for (int i = 0; i < 8; ++i) {
                            int8_t weapon_type_class = TECHDATA::weapons[owner.Combat().combat_data->weapons[i].weapon_id].type;
                            if (weapon_type_class == WEAPON_TYPE_BEAM) {
                                owner.Combat().combat_data->weapons[i].weapon_id = 0;
                                owner.Combat().combat_data->weapons[i].count = 0;
                            }
                        }
                        break;

                    case BUILDING_STELLAR_CONVERTER:
                        for (int i = 0; i < 8; ++i) {
                            int8_t weapon_type_class = TECHDATA::weapons[owner.Combat().combat_data->weapons[i].weapon_id].type;
                            if (weapon_type_class == WEAPON_TYPE_SPECIAL) {
                                owner.Combat().combat_data->weapons[i].weapon_id = 0;
                                owner.Combat().combat_data->weapons[i].count = 0;
                            }
                        }
                        break;

                    case BUILDING_FIGHTER_GARRISON:
                        for (int i = 0; i < 8; ++i) {
                            int8_t weapon_type_class = TECHDATA::weapons[owner.Combat().combat_data->weapons[i].weapon_id].type;
                            if (weapon_type_class == WEAPON_TYPE_FIGHTER) {
                                owner.Combat().combat_data->weapons[i].weapon_id = 0;
                                owner.Combat().combat_data->weapons[i].count = 0;
                            }
                        }
                        break;
                }

                strings::Delete_Structure(idx, defense_list, 2, 4);
                found_count--;
                n_to_destroy--;
            } while (n_to_destroy != 0);
        }

        if (Combat_Planet_Defenses(world, owner.Combat()) == 0) {
            struct_::Clear_Bit_Field(
                owner.Combat().combat_data->special_device_flags,
                SPECIAL_DAMPER_FIELD);
            struct_::Clear_Bit_Field(
                owner.Combat().combat_data->special_device_flags,
                SPECIAL_RANGEMASTER_UNIT);
        }
    }

    int16_t Combat_Planet_Defenses(const game::s_game_state& world, const game::s_combat_context& combat) {
        if (combat.cmbt_colony_id != game::NO_COLONY) {
            int16_t defenses = 0;
            const auto& colony = world.colonies.at(combat.cmbt_colony_id);

            if (colony.buildings[BUILDING_MISSILE_BASE] != 0) {
                defenses |= COMBAT_PLANET_DEFENSE_MISSILE_BASE;
            }
            if (colony.buildings[BUILDING_GROUND_BATTERIES] != 0) {
                defenses |= COMBAT_PLANET_DEFENSE_GROUND_BATTERIES;
            }
            if (colony.buildings[BUILDING_STELLAR_CONVERTER] != 0) {
                defenses |= COMBAT_PLANET_DEFENSE_STELLAR_CONVERTER;
            }
            if (colony.buildings[BUILDING_FIGHTER_GARRISON] != 0) {
                defenses |= COMBAT_PLANET_DEFENSE_FIGHTER_GARRISON;
            }

            return defenses;
        }
        return 0;
    }

    int16_t __cdecl Is_Combat_Ship_Dead(game::s_combat_context& combat_state, int16_t ship_idx) {
        return ship_idx == 0 ? 0 : Combat_Ship_Death_Type(combat_state.combat_data[ship_idx]);
    }

    int16_t Combat_Ship_Death_Type(const s_combat_data& ship) {
        int16_t result = 0;
        if (ship.reflected_damage_pool == INT16_MAX) result = 4;
        else if (ship.structure_damage >= ship.structure_max) result = 1;
        else if (broken_engine_explodes != 0 && ship.drive_current_hits == 0 &&
            ship.owner.code <= 9 && ship.ftl_type > 0) {
            result = 3;
        }
        if (result != 0 && COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_QUANTUM_DETONATOR)) return 4;
        return result;
    }

    int16_t __cdecl Facing_Shield(int16_t angle) {
        if (angle > 315 || angle <= 45) {
            return 0;
        }
        if (angle <= 135) {
            return 3;
        }
        if (angle <= 225) {
            return 2;
        }
        return 1;
    }

    bool __cdecl Special_Is_On(game::s_combat_context& combat_state, int16_t ship_idx, int16_t weapon_idx) {
        return combat_state.combat_data[ship_idx].weapon_ready_flags[weapon_idx] == 1;
    }

    int8_t Special_Is_Turned_On(game::s_combat_context& combat_state, int16_t ship_idx, int16_t special_idx) {
        int16_t found_count = 0;
        int8_t is_on = 0;
        bool found_target = false;

        for (int16_t bit_idx = 0; bit_idx < 39; ++bit_idx) {
            if (found_target) {
                break;
            }

            if (special_idx == bit_idx) {
                if (Special_Is_On(combat_state, ship_idx, found_count)) {
                    is_on = 1;
                    found_target = true;
                }
            }

            if (struct_::Test_Bit_Field(combat_state.combat_data[ship_idx].special_device_flags, bit_idx) == 1) {
                found_count++;
            }
        }
        return is_on;
    }

    void __cdecl Remove_Stasis_Beam(game::s_combat_context& combat_state, int16_t ship_idx) {
        combat_state.combat_data[ship_idx].stasis_source_idx = COMBAT_SHIP_NONE;
    }

    struct s_destruction_guard {
        s_combat_data& ship;
        explicit s_destruction_guard(s_combat_data& unit) : ship(unit) {
            ship.combat_status_flags |= COMBAT_STATUS_DESTRUCTION_IN_PROGRESS;
        }
        ~s_destruction_guard() { ship.combat_status_flags &= ~COMBAT_STATUS_DESTRUCTION_IN_PROGRESS; }
    };

    template<bool live>
    static void Clear_Destruction_Links(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t (&ordnance)[15]) {
        if constexpr (live) COMBAT1::Remove_Continuing_Effect_Specials(combat, world, source);
        else {
            COMBAT1::Clear_Continuing_Effect_Links(combat, source);
            COMBAT1::Refresh_After_Continuing_Effect_Removal(world, combat, ordnance);
        }
    }

    template<bool live>
    static void Finish_Ship_Destruction(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, game::owner_slot new_owner, int16_t (&ordnance)[15]) {
        Retarget_Missiles_Aimed_At(world, combat, ship_idx);
        if (combat.combat_data[ship_idx].previous_owner.code == 11) {
            for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
                auto& escort = combat.combat_data[i];
                if (i != ship_idx && escort.owner.code == 11) {
                    escort.owner = new_owner;
                    escort.ship_image_seg = nullptr;
                    Clear_Destruction_Links<live>(world, combat, i, ordnance);
                }
            }
        }
    }

    void Destroy_Ship_By(game::s_game& owner, int16_t ship_idx, int16_t draw_x, int16_t draw_y, int16_t death_state, int16_t killer_ship_idx) {
        if (ship_idx < 0 || ship_idx >= MAX_COMBAT_SHIPS) return;
        auto& world = owner.world;
        auto& combat = owner.Combat();
        auto& ship = combat.combat_data[ship_idx];
        // A spherical blast can re-enter before the source is marked destroyed.
        if (ship.combat_status_flags & COMBAT_STATUS_DESTRUCTION_IN_PROGRESS) return;
        const s_destruction_guard guard{ship};

        const bool first_destruction = ship.unit_status == 0;
        const auto new_owner = ship.owner == combat.attacking_faction ? combat.defending_faction : combat.attacking_faction;
        ship.is_retreating = 0;
        Clear_Destruction_Links<true>(world, combat, ship_idx, MOX::ordnance_bonus);

        if (MOX::apply_damage_to_planet != 1) {
            ship.unit_status = 5;
        } else if (ship.unit_status == 0) {
            const int16_t destruction_type = death_state > 1 ? death_state : 1;
            if (MOX::super_fast_flag == 0) {
                CMBTSPEC::Destroy_Ship_FX(owner, ship_idx, draw_x, draw_y, destruction_type);
            } else if (destruction_type > 1 && ship.previous_owner.code < 10) {
                const int16_t damage = CMBTFIR2::Damage_From_Ship_Exploding(owner, ship_idx);
                CMBTSPEC::Do_Spherical_SFX(owner, ship_idx, draw_x, draw_y, destruction_type, damage);
                ship.unit_status = 5;
            } else {
                ship.plasma_web_damage = 0;
                ship.unit_status = 5;
                COMBAT1::Assign_Combat_Grids(owner.Combat(), owner.world, owner.Combat().cur_ship);
            }
        }
        Finish_Ship_Destruction<true>(world, combat, ship_idx, new_owner, MOX::ordnance_bonus);
        if (first_destruction) {
            const orion2re::lua::game::s_ship_destroyed_event event{ship_idx, killer_ship_idx, death_state};
            orion2re::lua::game::Ship_Destroyed(owner, &event);
        }
    }

    void Destroy_Supplied_Ship(game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, int16_t death_state, int16_t (&ordnance)[15],
        std::span<const int16_t, 2> explosion_widths, const CMBTFIR2::s_tactical_damage_environment& environment) {
        if (ship_idx <= 0 || ship_idx >= combat.combat_total_ship_count || death_state < 1 || death_state > 4 ||
            explosion_widths[0] < 2 || explosion_widths[1] < 2) return;
        auto& ship = combat.combat_data[ship_idx];
        if (ship.unit_status != 0 || (ship.combat_status_flags & COMBAT_STATUS_DESTRUCTION_IN_PROGRESS)) return;
        const s_destruction_guard guard{ship};
        const auto new_owner = ship.owner == combat.attacking_faction ? combat.defending_faction : combat.attacking_faction;
        ship.is_retreating = 0;
        Clear_Destruction_Links<false>(world, combat, ship_idx, ordnance);
        if (death_state > 1 && ship.previous_owner.code < 10) {
            CMBTSPEC::Resolve_Supplied_Spherical_Effect(world, combat, ship_idx, ship.x * 20, ship.y * 20,
                death_state, CMBTFIR2::Damage_From_Ship_Exploding(ship), ordnance, explosion_widths, environment);
            ship.unit_status = 5;
        } else {
            ship.plasma_web_damage = 0;
            ship.unit_status = 5;
            COMBAT1::Rebuild_Combat_Occupancy(world, combat, combat.cur_ship, true, false);
        }
        Finish_Ship_Destruction<false>(world, combat, ship_idx, new_owner, ordnance);
    }

    void Destroy_Ship(game::s_combat_context& combat_state, game::s_game& owner, int16_t ship_idx, int16_t draw_x, int16_t draw_y, int16_t death_state) {
        Destroy_Ship_By(owner, ship_idx, draw_x, draw_y, death_state, -1);
    }

    int16_t __cdecl Target_Is_Legal_For_Weapon(game::s_combat_context& combat_state, int16_t weapon_id, uint16_t specials, int16_t target_idx, int16_t target_type) {
        if (target_type == 1 /* Missile */) {
            return Flyer_Is_Legal_For_Weapon(combat_state.missile[target_idx].type, weapon_id, specials);
        }

        return Unit_Is_Legal_For_Weapon(combat_state.combat_data[target_idx], target_idx == 0, weapon_id);
    }

    bool Flyer_Is_Legal_For_Weapon(int16_t flyer_type, int16_t weapon_id, uint16_t specials) {
        const auto type = TECHDATA::weapons[flyer_type].type;
        return Weapon_Can_Fire_At_Missiles(weapon_id, specials) != 0 && type != WEAPON_TYPE_TORPEDO &&
            !(type == WEAPON_TYPE_FIGHTER && weapon_id == WEAPON_ANTI_MISSILE_ROCKET);
    }

    bool Unit_Is_Legal_For_Weapon(const s_combat_data& target, bool planet, int16_t weapon_id) {
        bool is_legal = true;
        if (target.stasis_source_idx != COMBAT_SHIP_NONE) {
            is_legal = 0;
        } else {
            if ((TECHDATA::weapons[weapon_id].natural_mods & WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE) != 0) {
                uint8_t prev_owner = target.previous_owner.code;
                if (prev_owner >= MAX_PLAYERS &&
                    prev_owner != NONPLAYER_SHIP_TYPE_GUARDIAN &&
                    (prev_owner != NONPLAYER_SHIP_TYPE_ANTARAN ||
                        ion_affects_antarans == 0)) {
                    is_legal = 0;
                }
            }

            if (is_legal != 0) {
                int8_t weapon_type_class = TECHDATA::weapons[weapon_id].type;
                if (weapon_type_class == WEAPON_TYPE_BOMB && !planet) {
                    is_legal = 0;
                } else if (weapon_id == WEAPON_ANTI_MISSILE_ROCKET) {
                    is_legal = 0;
                } else if (planet) {
                    if (weapon_id == WEAPON_ASSAULT_SHUTTLE) {
                        is_legal = 0;
                    }
                    if (weapon_type_class == WEAPON_TYPE_SPECIAL) {
                        switch (weapon_id) {
                            case WEAPON_SPATIAL_COMPRESSOR:
                            case WEAPON_STASIS_FIELD:
                            case WEAPON_GYRO_DESTABILIZER:
                            case WEAPON_PLASMA_WEB:
                            case WEAPON_PULSAR:
                            case WEAPON_BLACK_HOLE_GENERATOR:
                            case WEAPON_TRACTOR_BEAM:
                            case WEAPON_PLASMA_FLUX:
                            case WEAPON_CAUSTIC_SLIME:
                                is_legal = 0;
                                break;
                            default:
                                break;
                        }
                    }
                } else if (weapon_id == WEAPON_ASSAULT_SHUTTLE) {
                    if (target.owner.code > MAX_PLAYERS) {
                        is_legal = 0;
                    }
                }
            }
        }

        if (target.black_hole_flag != 0 && weapon_id == WEAPON_BLACK_HOLE_GENERATOR) {
            is_legal = 0;
        }

        return is_legal;
    }

    void Retarget_Missiles_Aimed_At(const game::s_game_state& world, game::s_combat_context& combat, int16_t unit_idx) {
        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            const auto& flyer = combat.missile[i];
            if (!CMBTMIS::Missile_Targets_Ship(&flyer, unit_idx)) continue;
            if (flyer.source_unit_idx == unit_idx) CMBTMIS::Kill_Missile(world, combat, i);
            else CMBTMIS::Retarget_Missile(world, combat, i);
        }
    }

    int16_t Weapon_In_Range(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t weapon_slot_idx, int16_t ship_idx, int16_t target_idx, int16_t target_type, int16_t range) {
        uint16_t specials;
        int16_t weapon_id;

        specials = combat_state.combat_data[ship_idx].weapons[weapon_slot_idx].specials;
        weapon_id = combat_state.combat_data[ship_idx].weapons[weapon_slot_idx].weapon_id;

        if (weapon_id == WEAPON_TRACTOR_BEAM && target_type == 0 &&
            combat_state.combat_data[ship_idx].special_cooldown == target_idx) {
            return 0;
        }

        const int8_t weapon_type = TECHDATA::weapons[weapon_id].type;
        if (weapon_type == WEAPON_TYPE_BOMB) {
            if (target_idx != 0) {
                return 0;
            }

            uint8_t bombing_range = bomb_range.normal;
            if (COMBINIT::Does_Combat_Ship_Have_Special(combat_state,
                    ship_idx, SPECIAL_TRANSPORTERS) != 0) {
                bombing_range = BOARDING::board_range.transporters;
            }
            return Can_Bomb_Planet(combat_state, world,
                ship_idx, target_idx, bombing_range);
        }

        if (range == 0) {
            switch (weapon_id) {
                case WEAPON_PULSAR:
                    return Spherical_Effect_In_Range(world, combat_state,
                        ship_idx, target_idx, target_type, SPHERICAL_EFFECT_PULSAR);
                case WEAPON_SPATIAL_COMPRESSOR:
                    return Spherical_Effect_In_Range(world, combat_state,
                        ship_idx, target_idx, target_type, SPHERICAL_EFFECT_SPATIAL_COMPRESSOR);
                case WEAPON_PLASMA_FLUX:
                    return Spherical_Effect_In_Range(world, combat_state,
                        ship_idx, target_idx, target_type, SPHERICAL_EFFECT_PLASMA_FLUX);
                default:
                    break;
            }

            if (target_type == 1) {
                range = CMBTAI::Range_To_Missile(world, combat_state, ship_idx, target_idx);
            } else {
                range = CMBTAI::Range_To_Ship(world, combat_state, ship_idx, target_idx);
            }
        }

        return Weapon_Within_Range(combat_state, combat_state.combat_data[ship_idx], ship_idx == 0, weapon_id, specials, range);
    }

    bool Weapon_Within_Range(game::s_combat_context& combat_state, const s_combat_data& source, bool planet, int16_t weapon_id, uint16_t specials, int16_t range) {
        if (planet || COMBINIT::Is_Combat_Satellite(combat_state, &source)) {
            range -= defensive_range_bonus;
            if (range < 0) {
                range = 0;
            }
        }

        // Double range flag
        if (specials & 0x4) {
            range *= 2;
        }

        // Half range flag
        if (specials & 0x2) {
            range /= 2;
        }

        switch (TECHDATA::weapons[weapon_id].type) {
            case 0: // Standard Beam / Direct fire
                if (range <= 8) {
                    return 1;
                }
                break;

            case 1:
            case 2:
            case 4: // Missiles and Torpedoes
                if (weapon_id == WEAPON_PROTON_TORPEDO &&
                    range > weapon_range.proton_torpedo) {
                    return 0;
                }
                if (weapon_id == WEAPON_DRAGON_BREATH &&
                    range > weapon_range.dragon_breath) {
                    return 0;
                }
                return true;

            case 5: // Specials
                if (weapon_id == WEAPON_TRACTOR_BEAM && range <= weapon_range.tractor_beam) return 1;
                if (weapon_id == WEAPON_STASIS_FIELD && range <= weapon_range.stasis_field) return 1;
                if (weapon_id == WEAPON_ANTI_MISSILE_ROCKET && range <= weapon_range.anti_missile_rocket) return 1;
                if (weapon_id == WEAPON_GYRO_DESTABILIZER && range <= weapon_range.gyro_destabilizer) return 1;
                if (weapon_id == WEAPON_PLASMA_WEB && range <= weapon_range.plasma_web) return 1;
                if (weapon_id == WEAPON_PULSAR && range <= 1) return 1;
                if (weapon_id == WEAPON_BLACK_HOLE_GENERATOR && range <= weapon_range.black_hole_generator) return 1;
                if (weapon_id == WEAPON_STELLAR_CONVERTER) return 1;
                if (weapon_id == WEAPON_SPATIAL_COMPRESSOR && range <= 1) return 1;
                if (weapon_id == WEAPON_PLASMA_FLUX && range <= 1) return 1;
                if (weapon_id == WEAPON_CAUSTIC_SLIME && range <= weapon_range.caustic_slime) return 1;
                break;

            default:
                break;
        }

        return false;
    }

    int16_t __cdecl Weapon_Can_Fire_At_Missiles(int16_t weapon_idx, uint16_t flags) {
        int16_t result = 0;

        if (weapon_idx == 0) {
            return 0;
        }

        int8_t weapon_type_class = TECHDATA::weapons[weapon_idx].type;

        if ((uint32_t)(int32_t)weapon_type_class > WEAPON_TYPE_SPECIAL) {
            return 0;
        }

        switch (weapon_type_class) {
            case WEAPON_TYPE_BEAM:
                if ((flags & 0x0002) == 0) {
                    return 1;
                }
                break;

            case WEAPON_TYPE_FIGHTER:
                if (weapon_idx == WEAPON_INTERCEPTOR ||
                    (heavy_fighter_can_scramble != 0 &&
                        weapon_idx == WEAPON_HEAVY_FIGHTER)) {
                    result = 1;
                }
                // fallthrough

            case WEAPON_TYPE_SPECIAL:
                if (weapon_idx == WEAPON_PULSAR || weapon_idx == WEAPON_SPATIAL_COMPRESSOR || weapon_idx == WEAPON_ANTI_MISSILE_ROCKET) {
                    result = 1;
                }
                break;

            case WEAPON_TYPE_MISSILE:
            case WEAPON_TYPE_TORPEDO:
            case WEAPON_TYPE_BOMB:
            default:
                break;
        }

        return result;
    }

    static int16_t Accumulate_Flyer_Damage(s_missile& missile, int16_t damage, int16_t max_hits);

    template<bool live>
    using fighter_context = std::conditional_t<live, game::s_game, game::s_game_state>;

    template<bool live>
    static game::s_game_state& Fighter_World(fighter_context<live>& context) {
        if constexpr (live) return context.world;
        else return context;
    }

    template<bool live>
    static void Apply_Fighter_Hit(fighter_context<live>& context, game::s_combat_context& combat,
        int16_t target, int16_t& damage, int16_t& shield, int16_t arc, uint16_t specials, uint16_t flags,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = Fighter_World<live>(context);
        if constexpr (live) {
            if (target == 0) {
                shield = 0;
                Apply_Damage_To_Planet(context, &damage, specials, flags);
                return;
            }
            Apply_Unit_Damage(world, combat, target, &damage, &shield, arc, specials, flags, 0, 0, 0,
                CMBTFIR2::Live_Damage_Environment());
        } else {
            Apply_Unit_Damage(world, combat, target, &damage, &shield, arc, specials, flags, 0, 0, 0, environment);
        }
    }

    template<bool live>
    static CMBTMIS::s_ordnance_damage Fire_Fighter_Beam_In_Arena(fighter_context<live>& context, game::s_combat_context& combat,
        int16_t missile_idx, int16_t shield_arc, int16_t target_is_missile,
        const CMBTAI::s_flyer_loadout& loadout, const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = Fighter_World<live>(context);
        int16_t struct_damage = 0;
        CMBTMIS::s_ordnance_damage total{};
        const auto& fighter = combat.missile[missile_idx];
        const int16_t target_idx = fighter.target_unit_idx;
        const auto source_owner = combat.combat_data[fighter.source_unit_idx].owner;

        int16_t weapon_id = loadout.fighter_beams[source_owner.code];
        uint16_t specials = 0;
        uint16_t weapon_flags = TECHDATA::weapons[weapon_id].natural_mods;

        if (weapon_flags & WEAPON_NATURAL_FLAG_IGNORES_SHIELDS) {
            specials = 0x40;
        }

        uint32_t weapon_damage = (uint32_t)Apply_Ordnance_Bonus(
            TECHDATA::weapons[weapon_id].max_damage, loadout.ordnance[source_owner.code]);
        uint32_t weapon_min_damage = (uint32_t)Apply_Ordnance_Bonus(
            TECHDATA::weapons[weapon_id].min_damage, loadout.ordnance[source_owner.code]);

        int64_t chance_to_hit = CMBTMIS::Fighter_Ocv(world, combat, source_owner);
        if (target_is_missile == 0) {
            chance_to_hit -= combat.combat_data[target_idx].tac_val_defense;
        } else {
            const auto& target = combat.missile[target_idx];
            chance_to_hit -= CMBTMIS::Missile_Dcv(world, combat, target.type, combat.combat_data[target.source_unit_idx].owner);
        }

        if (fighters_use_point_defense != 0) {
            chance_to_hit += 25;

            const uint32_t modifier =
                mount_dmg[HIGH_ENERGY_FOCUS_ABSENT].pd;
            uint64_t adjusted_min_damage =
                ((uint64_t)weapon_min_damage * modifier + 50) / 100;
            if (adjusted_min_damage < 1) {
                adjusted_min_damage = 1;
            }
            if (adjusted_min_damage > INT16_MAX) {
                adjusted_min_damage = INT16_MAX;
            }
            weapon_min_damage = (uint32_t)adjusted_min_damage;

            uint64_t adjusted_max_damage =
                ((uint64_t)weapon_damage * modifier + 50) / 100;
            if (adjusted_max_damage < weapon_min_damage) {
                adjusted_max_damage = weapon_min_damage;
            }
            if (adjusted_max_damage > INT16_MAX) {
                adjusted_max_damage = INT16_MAX;
            }
            weapon_damage = (uint32_t)adjusted_max_damage;
        }

        if (weapon_min_damage > INT16_MAX) {
            weapon_min_damage = INT16_MAX;
        }
        if (weapon_damage > INT16_MAX) {
            weapon_damage = INT16_MAX;
        }
        const int16_t minimum_damage = (int16_t)weapon_min_damage;
        const int16_t maximum_damage = (int16_t)weapon_damage;
        int16_t damage_diff = maximum_damage - minimum_damage;

        for (int16_t i = 0; i < fighter.quantity; i++) {
            if (!CMBTMIS::Is_Missile_Target_Alive(combat, missile_idx)) {
                break;
            }

            int64_t rand_val = game_random::Random(world, 100);
            if (rand_val > 95) {
                rand_val = 100;
            } else {
                rand_val += chance_to_hit;
                if (rand_val > 100) {
                    rand_val = 100;
                }
            }

            if (rand_val >= 40) {
                int16_t damage_done = minimum_damage;
                if (damage_diff > 0) {
                    damage_done = Saturate_Int16(
                        (int64_t)damage_done +
                        ((rand_val - 40) * (damage_diff + 1)) / 60);
                    if (fighter_beam_no_plus_one != 0 &&
                        damage_done > maximum_damage) {
                        damage_done = maximum_damage;
                    }
                }

                if (target_is_missile == 0) {
                    struct_damage = 0;
                    if (target_idx == 0) {
                        damage_done /= 2;
                    }

                    Apply_Fighter_Hit<live>(context, combat, target_idx, damage_done, struct_damage, shield_arc,
                        specials, weapon_flags, environment);
                    total.absorbed += damage_done;
                    total.internal += struct_damage;
                } else {
                    auto& target = combat.missile[target_idx];
                    const auto hits = (int16_t)CMBTMIS::Get_Missile_Hits(world, target.type, target.owner.get(), target.specials);
                    const auto killed = Accumulate_Flyer_Damage(target, damage_done, hits);
                    target.quantity -= killed;
                    total.absorbed += killed;
                }
            }
        }

        if (!CMBTMIS::Is_Missile_Target_Alive(combat, missile_idx)) {
            if (target_is_missile == 1) {
                CMBTMIS::Retarget_Missile(world, combat, missile_idx);
                CMBTMIS::Kill_Missile(world, combat, target_idx);
            }
        }
        return total;
    }

    static int16_t Accumulate_Flyer_Damage(s_missile& missile, int16_t damage, int16_t max_hits) {
        int16_t destroyed_count = 0;
        int16_t hit_pool = missile.hits_taken + std::min(max_hits, damage);
        while (max_hits <= hit_pool) {
            hit_pool -= max_hits;
            ++destroyed_count;
        }
        missile.hits_taken = hit_pool;
        return destroyed_count;
    }

    void Apply_Damage_To_Missile(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t missile_idx, int16_t* damage_io, uint16_t specials, uint16_t weapon_flags) {
        auto& missile = combat_state.missile[missile_idx];
        int16_t max_hits = (int16_t)CMBTMIS::Get_Missile_Hits(world,
            missile.type, game::owner_slot{static_cast<int>(missile.owner.get().code)}, missile.specials);
        *damage_io = Accumulate_Flyer_Damage(missile, *damage_io, max_hits);
    }

    template<bool live>
    static CMBTMIS::s_ordnance_damage Fire_Fighter_Bomb_In_Arena(fighter_context<live>& context, game::s_combat_context& combat,
        int16_t missile_idx, int16_t damage_modifier, const CMBTAI::s_flyer_loadout& loadout,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = Fighter_World<live>(context);
        int16_t target_unit_idx;
        int16_t source_unit_idx;
        int16_t weapon_id;
        uint16_t weapon_flags;
        uint16_t damage_special_flags;
        int16_t min_damage;
        int16_t max_damage;
        int16_t damage_range;
        int16_t roll;
        int16_t damage;
        int16_t internal_damage;
        int8_t owner;

        const auto& fighter = combat.missile[missile_idx];
        target_unit_idx = fighter.target_unit_idx;
        source_unit_idx = fighter.source_unit_idx;
        owner = combat.combat_data[source_unit_idx].owner.code;
        CMBTMIS::s_ordnance_damage total{};

        weapon_id = loadout.fighter_bombs[owner];
        weapon_flags = TECHDATA::weapons[weapon_id].natural_mods;
        damage_special_flags = 0;

        if ((weapon_flags & WEAPON_NATURAL_FLAG_IGNORES_SHIELDS) != 0) {
            damage_special_flags = 0x40;
        }

        min_damage = TECHDATA::weapons[weapon_id].min_damage;
        max_damage = TECHDATA::weapons[weapon_id].max_damage;
        const auto ordnance_bonus = loadout.ordnance[fighter.owner.get().code];
        min_damage = (int16_t)Apply_Ordnance_Bonus(min_damage, ordnance_bonus);
        max_damage = (int16_t)Apply_Ordnance_Bonus(max_damage, ordnance_bonus);
        damage_range = max_damage - min_damage;

        for (int16_t i = 0; i < fighter.quantity; ++i) {
            roll = (int16_t)game_random::Random(world, 100);
            if (roll > 0) {
                internal_damage = 0;
                if (damage_range > 0) {
                    // Specific weighted damage calculation logic found in original assembly
                    damage = (int16_t)((((100 / (damage_range * 2)) + roll) * damage_range) / 100) + min_damage;
                } else {
                    damage = min_damage;
                }

                Apply_Fighter_Hit<live>(context, combat, target_unit_idx, damage, internal_damage, damage_modifier,
                    damage_special_flags, weapon_flags, environment);
                total.absorbed += damage;
                total.internal += internal_damage;
            }
        }
        return total;
    }

    void Fire_Fighter_Beam(game::s_game& owner, int16_t missile_idx, int16_t shield_arc, int16_t target_is_missile,
        int16_t* total_damage, int16_t* total_struct_damage) {
        const auto total = Fire_Fighter_Beam_In_Arena<true>(owner, owner.Combat(), missile_idx,
            shield_arc, target_is_missile, {MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type}, {});
        *total_damage = total.absorbed;
        *total_struct_damage = total.internal;
    }

    void Fire_Fighter_Bomb(game::s_game& owner, int16_t missile_idx, int16_t shield_arc, int16_t* total_damage, int16_t* total_internal_damage) {
        const auto total = Fire_Fighter_Bomb_In_Arena<true>(owner, owner.Combat(), missile_idx,
            shield_arc, {MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type}, {});
        *total_damage = total.absorbed;
        *total_internal_damage = total.internal;
    }

    template<bool live>
    static CMBTMIS::s_ordnance_damage Run_Fighter_Strike(fighter_context<live>& context, game::s_combat_context& combat,
        int16_t missile_idx, int16_t type, int16_t shield_arc, int16_t targets_flyer,
        const CMBTAI::s_flyer_loadout& loadout, const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& fighter = combat.missile[missile_idx];
        CMBTMIS::s_ordnance_damage total{};
        if (type != WEAPON_BOMBER) {
            total = Fire_Fighter_Beam_In_Arena<live>(context, combat, missile_idx, shield_arc, targets_flyer, loadout, environment);
            if (type == WEAPON_INTERCEPTOR || targets_flyer != 0) --fighter.fighter_count;
        }
        if (fighter.fighter_count != 0 && type != WEAPON_INTERCEPTOR && targets_flyer == 0) {
            const auto bombs = Fire_Fighter_Bomb_In_Arena<live>(context, combat, missile_idx, shield_arc, loadout, environment);
            --fighter.fighter_count;
            total.absorbed += bombs.absorbed;
            total.internal += bombs.internal;
        }
        return total;
    }

    CMBTMIS::s_ordnance_damage Fire_Live_Fighter_Strike(game::s_game& owner, int16_t missile_idx, int16_t type,
        int16_t shield_arc, int16_t targets_flyer) {
        return Run_Fighter_Strike<true>(owner, owner.Combat(), missile_idx, type, shield_arc, targets_flyer,
            {MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type}, {});
    }

    CMBTMIS::s_ordnance_damage Fire_Fighter_Strike(game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, int16_t type, int16_t shield_arc, int16_t targets_flyer,
        const CMBTAI::s_flyer_loadout& loadout, const CMBTFIR2::s_tactical_damage_environment& environment) {
        return Run_Fighter_Strike<false>(world, combat, missile_idx, type, shield_arc, targets_flyer, loadout, environment);
    }

    uint16_t Apply_Ship_Damage(game::s_game& owner,
        int16_t target_ship_idx,
        int16_t* dmg_out,
        int16_t* sys_dmg,
        int16_t shield_arc,
        uint16_t specials,
        uint16_t weapon_flags,
        int16_t has_structural_analyzer,
        int16_t force_armor_bypass,
        int16_t internal_only) {
        if (target_ship_idx == 0) {
            *sys_dmg = 0;
            return Apply_Damage_To_Planet(owner, dmg_out, specials, weapon_flags);
        }
        return Apply_Unit_Damage(owner.world, owner.Combat(), target_ship_idx,
            dmg_out, sys_dmg, shield_arc, specials, weapon_flags, has_structural_analyzer,
            force_armor_bypass, internal_only, CMBTFIR2::Live_Damage_Environment());
    }

    uint16_t Apply_Unit_Damage(game::s_game_state& world, game::s_combat_context& combat,
        int16_t target_ship_idx, int16_t* dmg_out, int16_t* sys_dmg, int16_t shield_arc,
        uint16_t specials, uint16_t weapon_flags, int16_t has_structural_analyzer,
        int16_t force_armor_bypass, int16_t internal_only,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& unit = combat.combat_data[target_ship_idx];
        const auto has_special = [&](int16_t id) { return COMBINIT::Has_Operational_Combat_Special(unit, id); };
        int16_t internal_hit_type = 0;
        int16_t internal_hit_count = 0;
        int16_t structural_bonus_damage = 0;
        uint16_t retval = 0;

        *sys_dmg = 0;

        if (has_special(SPECIAL_ENERGY_ABSORBER)) {
            int16_t reflected =
                (int16_t)Energy_Absorber_Blocked_Damage(*dmg_out);
            if (reflected < 2) {
                reflected = 1;
            }
            *dmg_out -= reflected;
            unit.reflected_damage_pool = Wrap_Int16((int32_t)unit.reflected_damage_pool + reflected);
        }

        if (has_special(SPECIAL_DAMPER_FIELD)) {
            *dmg_out = (int16_t)Damper_Field_Remaining_Damage(
                (uint16_t)*dmg_out);
        }

        int16_t remaining_shield_hits = unit.shield_arc_current[shield_arc];
        if ((specials & 0x40) != 0) {
            if (!has_special(SPECIAL_HARD_SHIELDS)) {
                remaining_shield_hits = 0;
            }
        }

        if (unit.shield_type > 0 && unit.shield_current_hits > 0) {
            if (has_special(SPECIAL_HARD_SHIELDS) &&
                (specials & WEAPON_MOD_FLAG_SHIELD_PIERCING) != 0 &&
                (weapon_flags & WEAPON_NATURAL_FLAG_ANTI_SHIELD) == 0) {
                specials ^= WEAPON_MOD_FLAG_SHIELD_PIERCING;
            }

            if (!(specials & 0x40)) {
                if (!environment.in_nebula || has_special(SPECIAL_HARD_SHIELDS)) {
                    *dmg_out -= TECHDATA::shields[unit.shield_type].shield_class;
                    if (has_special(SPECIAL_HARD_SHIELDS)) {
                        *dmg_out -= TECHDATA::hard_shields_damage_reduction;
                    }
                }
            }

            if (*dmg_out < 0) {
                *dmg_out = 0;
            }

            if (*dmg_out > 0) {
                if (!environment.in_nebula || has_special(SPECIAL_HARD_SHIELDS)) {
                    retval |= 1;
                }
            }

            if (*dmg_out < remaining_shield_hits) {
                unit.shield_arc_current[shield_arc] -= *dmg_out;
                *sys_dmg = *dmg_out;
                *dmg_out = 0;
            } else {
                *dmg_out -= remaining_shield_hits;
                *sys_dmg = remaining_shield_hits;
                unit.shield_arc_current[shield_arc] -= remaining_shield_hits;
            }
        }

        if (weapon_flags & WEAPON_NATURAL_FLAG_ANTI_SHIELD) {
            *dmg_out = 0;
        }

        if ((weapon_flags & WEAPON_NATURAL_FLAG_KILLS_MARINES) != 0) {
            if (!has_special(marine_kill_damage_blocker)) {
                if (unit.marine_count != 0xFF) {
                    CMBTFIR2::Kill_Crew(unit, *dmg_out / marine_kill_damage);
                }
            }
        }

        if (has_structural_analyzer != 0) {
            const int64_t adjusted_damage =
                ((int64_t)*dmg_out *
                    ((uint32_t)analyzer_bonus + 100)) /
                100;
            *dmg_out = (int16_t)adjusted_damage;
        }

        int16_t ignore_armor;
        if (force_armor_bypass == 0) {
            ignore_armor = (specials & 8) != 0;
            if (has_special(SPECIAL_HEAVY_ARMOR) || unit.armor_type == ARMOR_XENTRONIUM_ARMOR) {
                ignore_armor = 0;
            }
        } else {
            ignore_armor = 1;
        }

        if ((weapon_flags & WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE) && unit.owner.code > 9) {
            *dmg_out /= 4;
        }

        if (*dmg_out > 0) {
            retval |= 2;

            if (weapon_flags & WEAPON_NATURAL_FLAG_EXTRA_STRUCTURAL_DAMAGE) {
                structural_bonus_damage = (int16_t)
                    TECHDATA::Extra_Structural_Damage(*dmg_out);
                unit.structure_damage = (int16_t)(unit.structure_damage + structural_bonus_damage);
            }

            const auto apply_internals = [&](int16_t remaining_damage, int16_t armor_piercing) {
                while (remaining_damage > 0 && !Combat_Ship_Death_Type(unit)) {
                    CMBTFIR2::Select_Internal(world, unit, &internal_hit_type, &internal_hit_count,
                        force_armor_bypass, weapon_flags & WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE, armor_piercing, internal_only);
                    if (internal_hit_type == -1) {
                        remaining_damage = 0;
                    }
                    CMBTFIR2::Apply_Internal_Damage(world, combat, target_ship_idx, &remaining_damage,
                        internal_hit_type, internal_hit_count, 1, environment);
                }
            };
            apply_internals(*dmg_out, ignore_armor);
        }

        *dmg_out += structural_bonus_damage;
        return retval;
    }

    static int16_t Beam_Range_To_Hit_Bonus(bool rangemaster, int16_t range) {
        if (rangemaster) {
            range /= 3;
        }

        return MOX::ranged_to_hit_penalty[std::clamp<int>(range, 0, std::size(MOX::ranged_to_hit_penalty) - 1)];
    }

    int16_t __cdecl Get_Beam_Range_To_Hit_Bonus(game::s_combat_context& combat_state, int16_t ship_idx, int16_t range) {
        return Beam_Range_To_Hit_Bonus(COMBINIT::Does_Combat_Ship_Have_Special(combat_state, ship_idx, SPECIAL_RANGEMASTER_UNIT) == 1, range);
    }

    int16_t Fire_Bomb(game::s_game& owner, int16_t ship_idx, int16_t unused_target_idx, int16_t weapon_slot_idx) {
        auto& world = owner.world;
        int16_t total_damage = 0;
        (void)unused_target_idx;
        int32_t ordnance_bonus = MOX::ordnance_bonus[owner.Combat().combat_data[ship_idx].owner.code];
        int16_t weapon_id = owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].weapon_id;

        int16_t min_damage = (int16_t)((TECHDATA::weapons[weapon_id].min_damage * ordnance_bonus) / 100);
        int16_t max_damage = (int16_t)((TECHDATA::weapons[weapon_id].max_damage * ordnance_bonus) / 100);

        if (owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left > 0) {
            int32_t damage_range = max_damage - min_damage;

            for (int16_t i = 0; i < owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left; ++i) {
                int16_t current_damage = (int16_t)(((game_random::Random(world, 100) * damage_range) / 100) + min_damage);
                Apply_Damage_To_Planet(owner, &current_damage, 0, TECHDATA::weapons[weapon_id].natural_mods);
                total_damage += current_damage;
            }
        }

        return total_damage;
    }

    int16_t Apply_Damage_To_Planet(game::s_game& owner, int16_t* damage, uint16_t specials, uint16_t flags) {
        auto& world = owner.world;
        s_combat_bomb_result bomb_stats{};
        int16_t defense_hits = 0;
        int16_t colony_hits = 0;
        int16_t shield_hit_flag = 0;


        int16_t best_armor_idx = INITSHIP::Best_Armor(world, owner.Combat().combat_data->owner);
        int16_t armor_threshold = (int16_t)Ground_Defense_Structure(
            TECHDATA::armor[best_armor_idx].ships_bonus);
        uint16_t civilian_armor_hits = civilian_armor[best_armor_idx];

        (void)specials;

        if (flags & WEAPON_NATURAL_FLAG_BIOLOGICAL) {
            MOX::bio_weapon_flag = 1;
            MOX::combat_bomb_result.is_bio_weapon = 1;
            bomb_stats.is_bio_weapon = 1;

            if ((COMBINIT::planet.shields_block_bioweapons != 0 &&
                    owner.Combat().combat_data->shield_type == BUILDING_NO_BUILDING) ||
                (COMBINIT::planet.shields_block_bioweapons == 0 &&
                    owner.Combat().combat_data->shield_type != BUILDING_BARRIER_SHIELD)) {
                s_player* defender = &world.players[owner.Combat().defending_faction.code];

                if (defender->tech_applications[TECH_APP_MICROBIOTICS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    *damage = *damage / 2;
                } else if (defender->tech_applications[TECH_APP_UNIVERSAL_ANTIDOTE] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    *damage = (int16_t)((*damage + (((int32_t)*damage >> 31) & 3)) >> 2);
                }

                    if ((int)game_random::Random(world, 100) <= *damage) {
                    colony_hits = 1;
                    bomb_stats.attacker = owner.Combat().attacking_faction;
                    MOX::combat_bomb_result.bio_hits_remaining += 1;
                    bomb_stats.bomb_hits_remaining = 0;
                    bomb_stats.colony_id = owner.Combat().cmbt_colony_id;
                    bomb_stats.bio_hits_remaining = 1;
                    bomb_stats.is_planetary_hit = 0;
                    MOX::combat_bomb_result.is_bio_weapon = 1;

                    if (MOX::apply_damage_to_planet != 0 && owner.Combat().cmbt_colony_id != game::NO_COLONY) {
                        BOMB::Apply_Bomb_Hits(owner, bomb_stats);
                    }
                }
            }
        } else {
                if (CMBTFIRE::Combat_Planet_Defenses(world, owner.Combat()) > 0) {
                if (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(),
                        0, SPECIAL_DAMPER_FIELD) != 0) {
                    defense_hits =
                        *damage - owner.Combat().combat_data->shield_arc_current[1];
                    if (defense_hits < 0) {
                        defense_hits = 0;
                    }
                    defense_hits = (int16_t)Damper_Field_Remaining_Damage(
                        (uint16_t)defense_hits);
                } else {
                    defense_hits =
                        *damage - owner.Combat().combat_data->shield_arc_current[0];
                }
                if (owner.Combat().combat_data->shield_type > 0) {
                    shield_hit_flag = 1;
                }
                colony_hits = 0;
            } else {
                defense_hits = 0;
                if (owner.Combat().combat_data->shield_type > 0) {
                    shield_hit_flag = 1;
                }
                colony_hits = *damage - owner.Combat().combat_data->shield_arc_current[1];
            }

            if (defense_hits > 0 &&
                !(flags & (WEAPON_NATURAL_FLAG_ANTI_SHIELD | WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE))) {
                if (flags & WEAPON_NATURAL_FLAG_EXTRA_STRUCTURAL_DAMAGE) {
                    defense_hits += (int16_t)
                        TECHDATA::Extra_Structural_Damage(defense_hits);
                }
                owner.Combat().combat_data->structure_damage += defense_hits;
                if (owner.Combat().combat_data->structure_damage >= armor_threshold) {
                    int16_t hits = owner.Combat().combat_data->structure_damage / armor_threshold;
                    *damage = hits;
                    CMBTFIRE::Destroy_Colony_Defense(owner, hits);
                    owner.Combat().combat_data->structure_damage %= armor_threshold;
                }
            } else {
                defense_hits = 0;
            }

            if (colony_hits > 0) {
                if (owner.Combat().cmbt_colony_id != game::NO_COLONY &&
                    !(flags & (WEAPON_NATURAL_FLAG_ANTI_SHIELD | WEAPON_NATURAL_FLAG_IGNORES_ARMOR_STRUCTURE))) {
                    if (flags & WEAPON_NATURAL_FLAG_EXTRA_STRUCTURAL_DAMAGE) {
                        colony_hits *= 2;
                    }

                    if (owner.Combat().combat_data->structure_max < 32000) {
                        owner.Combat().combat_data->structure_max += colony_hits;
                    }

                    if (owner.Combat().combat_data->structure_max >= civilian_armor_hits) {
                        bomb_stats.attacker = owner.Combat().attacking_faction;
                        bomb_stats.colony_id = owner.Combat().cmbt_colony_id;
                        bomb_stats.is_planetary_hit = 1;
                        MOX::combat_bomb_result.is_planetary_hit = 1;
                        bomb_stats.bomb_hits_remaining = owner.Combat().combat_data->structure_max / civilian_armor_hits;

                        if (MOX::apply_damage_to_planet != 0 && owner.Combat().cmbt_colony_id != game::NO_COLONY) {
                            BOMB::Apply_Bomb_Hits(owner, bomb_stats);

                            if (bomb_stats.buildings_destroyed[BUILDING_RADIATION_SHIELD] != 0) {
                                owner.Combat().combat_data->shield_type = 0;
                                owner.Combat().combat_data->shield_arc_current[0] -= TECHDATA::planetary_shields[PLANETARY_RADIATION_SHIELD].absorption;
                                owner.Combat().combat_data->shield_arc_current[1] -= TECHDATA::planetary_shields[PLANETARY_RADIATION_SHIELD].absorption;
                            } else if (bomb_stats.buildings_destroyed[BUILDING_BARRIER_SHIELD] != 0) {
                                owner.Combat().combat_data->shield_type = 0;
                                owner.Combat().combat_data->shield_arc_current[0] -= TECHDATA::planetary_shields[PLANETARY_BARRIER_SHIELD].absorption;
                                owner.Combat().combat_data->shield_arc_current[1] -= TECHDATA::planetary_shields[PLANETARY_BARRIER_SHIELD].absorption;
                            } else if (bomb_stats.buildings_destroyed[BUILDING_FLUX_SHIELD] != 0) {
                                owner.Combat().combat_data->shield_type = 0;
                                owner.Combat().combat_data->shield_arc_current[0] -= TECHDATA::planetary_shields[PLANETARY_FLUX_SHIELD].absorption;
                                owner.Combat().combat_data->shield_arc_current[1] -= TECHDATA::planetary_shields[PLANETARY_FLUX_SHIELD].absorption;
                            }
                        }
                        owner.Combat().combat_data->structure_max -=
                            (int16_t)(bomb_stats.total_hits_processed * civilian_armor_hits);
                    }
                } else {
                    if (owner.Combat().cmbt_colony_id != game::NO_COLONY) {
                        colony_hits = 0;
                    }
                }
            } else {
                colony_hits = 0;
            }
        }

        *damage = defense_hits + colony_hits;
        return shield_hit_flag;
    }

    static void Beam_Weapon_Modifiers(bool rangemaster, bool focus, int16_t range, uint16_t wpn_modifier_flags,
        int16_t wpn_idx, int32_t* hit_bonus_out, int32_t* dmg_mod_out);

    struct s_beam_trigger {
        int16_t shots;
        uint16_t specials;
        uint16_t flags;
        int16_t min_damage;
        int16_t max_damage;
        int32_t threshold;
        int64_t hit_chance;
    };

    static s_beam_trigger Prepare_Beam_Trigger(int16_t weapon_id, uint16_t specials,
        int16_t range, bool rangemaster, bool focus, int64_t hit_chance, int16_t ordnance) {
        int32_t weapon_dmg_bonus = 0;

        uint16_t weapon_flags_00 = TECHDATA::weapons[weapon_id].natural_mods;
        if (weapon_flags_00 & WEAPON_NATURAL_FLAG_IGNORES_SHIELDS) {
            specials |= 0x40;
        }
        if (weapon_flags_00 & WEAPON_NATURAL_FLAG_ENVELOPING) {
            specials |= WEAPON_MOD_FLAG_ENVELOPING;
        }
        if (weapon_flags_00 & WEAPON_NATURAL_FLAG_CONTINUOUS) {
            specials |= 0x10;
        }

        int16_t max_damage = TECHDATA::weapons[weapon_id].max_damage;
        int16_t min_damage = TECHDATA::weapons[weapon_id].min_damage;

        int32_t hit_modifier = 0;
        Beam_Weapon_Modifiers(rangemaster, focus, range, specials, weapon_id, &hit_modifier, &weapon_dmg_bonus);

        int16_t total_shots;
        if ((specials & 0x80) == 0) {
            total_shots = 1;
        } else {
            total_shots = 3;
            hit_chance -= 20;
        }

        if ((specials & 0x10) != 0) {
            hit_chance += 25;
        }

        const int32_t dmg_mod = ordnance + weapon_dmg_bonus - 100;

        int64_t min_dmg_calc = ((int64_t)min_damage * dmg_mod + 50) / 100;
        if (min_dmg_calc <= 1) {
            min_dmg_calc = 1;
        }
        min_damage = Saturate_Int16(min_dmg_calc);

        int64_t max_dmg_calc = ((int64_t)max_damage * dmg_mod + 50) / 100;
        if (max_dmg_calc <= min_damage) {
            max_dmg_calc = min_damage;
        }
        max_damage = Saturate_Int16(max_dmg_calc);

        int32_t range_modifier = hit_threshold_fixed_value;
        if (simplified_beam_formula != 0) {
            hit_chance += hit_modifier;
        } else {
            range_modifier -= hit_modifier;
        }
        if (range_modifier > 95) {
            range_modifier = 95;
        }

        return {total_shots, specials, weapon_flags_00, min_damage, max_damage, range_modifier, hit_chance};
    }

    static std::optional<int16_t> Roll_Beam_Shot(game::s_game_state& world, const s_beam_trigger& trigger,
        const s_combat_data* defender) {
        int64_t roll = game_random::Random(world, 100);
        if ((trigger.flags & WEAPON_NATURAL_FLAG_ALWAYS_HITS) != 0 || roll > 95) {
            roll = 100;
        } else {
            roll = std::min<int64_t>(100, roll + trigger.hit_chance);
        }

        if (defender && COMBINIT::Has_Operational_Combat_Special(*defender, SPECIAL_DISPLACEMENT_DEVICE) &&
            game_random::Random(world, 100) <= CMBTFIR2::combat_bonus.displacement_device_beam_miss_percent) {
            roll = -1000;
        }
        if (roll < trigger.threshold) return std::nullopt;

        const int16_t damage_variance = trigger.max_damage - trigger.min_damage;
        int64_t damage = trigger.min_damage;
        if (damage_variance > 0) {
            damage += (roll - trigger.threshold) * (damage_variance + 1) / (100 - trigger.threshold);
        }
        return static_cast<int16_t>(std::min<int64_t>(damage, trigger.max_damage));
    }

    struct s_unit_beam_trigger {
        uint16_t flags = 0;
        int16_t damage = 0;
        int16_t shield_damage = 0;
        int16_t reflected = 0;
    };

    static s_unit_beam_trigger Resolve_Unit_Beam_Trigger(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t target, int16_t weapon_id, uint16_t modifiers, int16_t range, int16_t shield_arc,
        int16_t ordnance, const CMBTFIR2::s_tactical_damage_environment& environment) {
        const auto& attacker = combat.combat_data[source];
        const auto& defender = combat.combat_data[target];
        const auto has_special = COMBINIT::Has_Operational_Combat_Special;
        s_unit_beam_trigger result;
        const auto trigger = Prepare_Beam_Trigger(weapon_id, modifiers, range,
            has_special(attacker, SPECIAL_RANGEMASTER_UNIT), has_special(attacker, SPECIAL_HIGH_ENERGY_FOCUS),
            attacker.tac_val_attack - defender.tac_val_defense, ordnance);
        for (int16_t shot = 0; shot < trigger.shots; ++shot) {
            const auto damage = Roll_Beam_Shot(world, trigger, &defender);
            if (!damage) continue;
            if (has_special(defender, SPECIAL_REFLECTION_FIELD) &&
                static_cast<int>(game_random::Random(world, *damage + CMBTFIR2::combat_bonus.reflection_field_strength)) > *damage) {
                result.reflected += *damage;
                continue;
            }
            if (*damage <= 0) continue;
            const bool enveloping = trigger.specials & WEAPON_MOD_FLAG_ENVELOPING;
            const int16_t arcs = enveloping ? 4 : 1;
            for (int16_t i = 0; i < arcs; ++i) {
                int16_t hull = *damage;
                int16_t shield = 0;
                result.flags |= Apply_Unit_Damage(world, combat, target, &hull, &shield,
                    enveloping ? i : shield_arc, trigger.specials, trigger.flags,
                    has_special(attacker, SPECIAL_STRUCTURAL_ANALYZER),
                    has_special(attacker, SPECIAL_ACHILLES_TARGETING_UNIT), 0, environment);
                result.damage += hull;
                result.shield_damage += shield;
            }
        }
        return result;
    }

    struct s_flyer_beam_result { int16_t flags = 0; int16_t kills = 0; };

    static s_flyer_beam_result Resolve_Flyer_Beam_Trigger(game::s_game_state& world, const s_combat_data& attacker,
        s_missile& flyer, int16_t weapon_id, uint16_t specials, int16_t range, int16_t ordnance,
        int64_t defense, bool rangemaster, bool focus) {
        s_flyer_beam_result result;
        const auto trigger = Prepare_Beam_Trigger(weapon_id, specials, range, rangemaster, focus,
            attacker.tac_val_attack - defense, ordnance);
        for (int16_t shot = 0; shot < trigger.shots; ++shot) {
            const auto damage = Roll_Beam_Shot(world, trigger, nullptr);
            if (!damage) continue;
            result.flags = 2;
            const int hits = (trigger.specials & WEAPON_MOD_FLAG_ENVELOPING) ? 4 : 1;
            for (int i = 0; i < hits; ++i) {
                const auto hp = CMBTMIS::Get_Missile_Hits(world, flyer.type, flyer.owner.get(), flyer.specials);
                result.kills += Accumulate_Flyer_Damage(flyer, *damage, static_cast<int16_t>(hp));
            }
            if (flyer.quantity <= 0 || flyer.type == WEAPON_NO_WEAPONS) break;
        }
        return result;
    }

    int16_t Fire_Flyer_Beam_Shot(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t slot, int16_t target, int16_t range, const int16_t (&ordnance)[15]) {
        auto& attacker = combat.combat_data[source];
        auto& flyer = combat.missile[target];
        auto& weapon = attacker.weapons[slot];
        const auto result = Resolve_Flyer_Beam_Trigger(world, attacker, flyer, weapon.weapon_id, weapon.specials,
            range, ordnance[attacker.owner.code], CMBTMIS::Missile_Dcv(world, combat, flyer.type, combat.combat_data[flyer.source_unit_idx].owner),
            COMBINIT::Has_Operational_Combat_Special(attacker, SPECIAL_RANGEMASTER_UNIT),
            COMBINIT::Has_Operational_Combat_Special(attacker, SPECIAL_HIGH_ENERGY_FOCUS));
        --weapon.shots_left;
        return result.kills;
    }

    int16_t Fire_Beam_Weapon(game::s_game& owner, int16_t source, int16_t target, int16_t weapon_id, uint16_t specials, uint16_t target_type, int16_t* hit_x, int16_t* hit_y, int16_t* damage) {
        auto& world = owner.world;
        *hit_x = *hit_y = *damage = 0;
        uint16_t return_flags = 0;
        const bool ship_target = target_type == TARGET_TYPE_SHIP;
        const int16_t shield_arc = ship_target ? Facing_Shield(CMBTDRW1::Relative_Bearing(world, owner.Combat(), target, source)) : 0;
        const int16_t range = ship_target ? CMBTAI::Range_To_Ship(world, owner.Combat(), source, target)
            : CMBTAI::Range_To_Missile(world, owner.Combat(), source, target);
        const auto ordnance = MOX::ordnance_bonus[owner.Combat().combat_data[source].owner.code];
        if (ship_target && target != 0) {
            const auto result = Resolve_Unit_Beam_Trigger(world, owner.Combat(), source, target,
                weapon_id, specials, range, shield_arc, ordnance, CMBTFIR2::Live_Damage_Environment());
            *hit_x = result.damage;
            *hit_y = result.shield_damage;
            *damage = result.reflected;
            return result.flags;
        }
        if (!ship_target) {
            auto& flyer = owner.Combat().missile[target];
            const auto result = Resolve_Flyer_Beam_Trigger(world, owner.Combat().combat_data[source], flyer,
                weapon_id, specials, range, ordnance, CMBTMIS::Missile_Dcv(world, owner.Combat(),
                    flyer.type, owner.Combat().combat_data[flyer.source_unit_idx].owner),
                COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source, SPECIAL_RANGEMASTER_UNIT) == 1,
                COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source, SPECIAL_HIGH_ENERGY_FOCUS) != 0);
            *hit_x = result.kills;
            return result.flags;
        }
        const auto& defender = owner.Combat().combat_data[target];
        const auto trigger = Prepare_Beam_Trigger(weapon_id, specials, range,
            COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source, SPECIAL_RANGEMASTER_UNIT) == 1,
            COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source, SPECIAL_HIGH_ENERGY_FOCUS) != 0,
            owner.Combat().combat_data[source].tac_val_attack - defender.tac_val_defense, ordnance);
        for (int16_t shot = 0; shot < trigger.shots; ++shot) {
            const auto hit = Roll_Beam_Shot(world, trigger, &defender);
            if (!hit) continue;
            const int16_t current_damage = *hit / 2;
            if (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), target, SPECIAL_REFLECTION_FIELD) &&
                static_cast<int>(game_random::Random(world,
                    current_damage + CMBTFIR2::combat_bonus.reflection_field_strength)) > current_damage) {
                *damage += current_damage;
                continue;
            }
            if (current_damage <= 0) continue;
            const int hits = (trigger.specials & WEAPON_MOD_FLAG_ENVELOPING) && Enveloping_Applies_To_Target(target) ? 4 : 1;
            for (int i = 0; i < hits; ++i) {
                int16_t hull = current_damage;
                return_flags |= Apply_Damage_To_Planet(owner, &hull, trigger.specials, trigger.flags);
                *hit_x += hull;
            }
        }

        return (int16_t)return_flags;
    }

    s_unit_beam_result Fire_Unit_Beam_Shot(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t slot, int16_t target, s_unit_beam_geometry geometry,
        const int16_t (&ordnance)[15], const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& attacker = combat.combat_data[source];
        auto& weapon = attacker.weapons[slot];
        const auto trigger = Resolve_Unit_Beam_Trigger(world, combat, source, target, weapon.weapon_id, weapon.specials,
            geometry.range, geometry.target_arc, ordnance[attacker.owner.code], environment);
        s_unit_beam_result result{trigger.flags, trigger.damage, trigger.shield_damage, 0, 0};
        // Reflections return after all sub-shots, before the weapon spends its shot.
        if (trigger.reflected > 0) {
            result.source_damage = trigger.reflected;
            Apply_Unit_Damage(world, combat, source, &result.source_damage, &result.source_shield_damage,
                geometry.source_arc, 0, TECHDATA::weapons[weapon.weapon_id].natural_mods, 0, 0, 0, environment);
        }
        --weapon.shots_left;
        return result;
    }

    void Energy_Absorber_Attack(game::s_game& owner, int16_t source_ship_idx, int16_t target_ship_idx) {
        auto& world = owner.world;
        s_beam_fx_entry beam_fx_entries[16];
        struct_::Clear_Structure(beam_fx_entries, sizeof(beam_fx_entries));

        int32_t damage_bonus = 0;
        int16_t target_shield_arc = Facing_Shield(CMBTDRW1::Relative_Bearing(world, owner.Combat(), target_ship_idx, source_ship_idx));

        int16_t range = CMBTAI::Range_To_Ship(world, owner.Combat(), source_ship_idx, target_ship_idx);
        int32_t hit_bonus;
        Get_Beam_Weapon_Modifiers(owner.Combat(), source_ship_idx, range, 0, 3, &hit_bonus, &damage_bonus);

        int32_t bonus = MOX::ordnance_bonus[owner.Combat().combat_data[source_ship_idx].owner.code] + damage_bonus;
        int16_t damage = Saturate_Int16(
            ((int64_t)(bonus - 100) *
                    owner.Combat().combat_data[source_ship_idx].reflected_damage_pool +
                50) /
            100);

        if (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), target_ship_idx, SPECIAL_DISPLACEMENT_DEVICE) != 0) {
                if (game_random::Random(world, 100) <=
                CMBTFIR2::combat_bonus.displacement_device_beam_miss_percent) {
                damage = 0;
            }
        }

        if (target_ship_idx == 0) {
            damage /= 2;
        }

        uint16_t damage_result_flags = 0;
        int16_t shield_hit_result = 0;

        if (damage > 0) {
            int16_t analyzer_bonus = COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source_ship_idx, SPECIAL_ACHILLES_TARGETING_UNIT);
            int16_t structural_analyzer_bonus = COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), source_ship_idx, SPECIAL_STRUCTURAL_ANALYZER);
            damage_result_flags = Apply_Ship_Damage(owner, target_ship_idx, &damage, &shield_hit_result, target_shield_arc, 0, 0, structural_analyzer_bonus, analyzer_bonus, 0);
        }

        int16_t is_dead = Is_Combat_Ship_Dead(owner.Combat(), target_ship_idx);

        if (MOX::apply_damage_to_planet != 0 && MOX::super_fast_flag == 0) {
            if (CMBTDRW1::Ship_Completely_On_Screen(owner.Combat(), world, target_ship_idx) == 0) {
                COMBINIT::Snap_Center_Combat_Screen(owner, owner.Combat().combat_data[target_ship_idx].x, owner.Combat().combat_data[target_ship_idx].y);
            }

            beam_fx_entries[0].weapon_id = 0x2e;
            beam_fx_entries[0].shot_count = 1;
            beam_fx_entries[0].special_flag = damage_result_flags & 1;
            beam_fx_entries[0].result_flags = (damage_result_flags & 2) != 0;
            beam_fx_entries[0].accum_hit_x = damage;
            beam_fx_entries[0].accum_hit_y = shield_hit_result;
            beam_fx_entries[0].is_damage_entry = 0;
            beam_fx_entries[0].specials = 0;

            BEAMS::Beam_SFX(owner,
                source_ship_idx,
                (owner.Combat().combat_data[source_ship_idx].x - MOX::cur_combat_x) * 20,
                (owner.Combat().combat_data[source_ship_idx].y - MOX::cur_combat_y) * 20,
                target_ship_idx,
                (owner.Combat().combat_data[target_ship_idx].x - MOX::cur_combat_x) * 20,
                (owner.Combat().combat_data[target_ship_idx].y - MOX::cur_combat_y) * 20,
                beam_fx_entries,
                0);
        }

        if (is_dead != 0) {
            Destroy_Ship_By(owner, target_ship_idx,
                owner.Combat().combat_data[target_ship_idx].x * 20,
                owner.Combat().combat_data[target_ship_idx].y * 20,
                is_dead,
                source_ship_idx);
        }

        owner.Combat().combat_data[source_ship_idx].reflected_damage_pool = 0;
    }

    void __cdecl Get_Beam_Weapon_Modifiers(game::s_combat_context& combat_state, int16_t ship_idx, int16_t range, uint16_t wpn_modifier_flags, int16_t wpn_idx, int32_t* hit_bonus_out, int32_t* dmg_mod_out) {
        Beam_Weapon_Modifiers(COMBINIT::Does_Combat_Ship_Have_Special(combat_state, ship_idx, SPECIAL_RANGEMASTER_UNIT) == 1,
            COMBINIT::Does_Combat_Ship_Have_Special(combat_state, ship_idx, SPECIAL_HIGH_ENERGY_FOCUS) != 0,
            range, wpn_modifier_flags, wpn_idx, hit_bonus_out, dmg_mod_out);
    }

    static void Beam_Weapon_Modifiers(bool rangemaster, bool focus, int16_t range, uint16_t wpn_modifier_flags,
        int16_t wpn_idx, int32_t* hit_bonus_out, int32_t* dmg_mod_out) {
        int16_t effective_range;

        *dmg_mod_out = 100;
        *hit_bonus_out = 0;

        if (wpn_modifier_flags & WEAPON_MOD_FLAG_HEAVY_MOUNT) {
            effective_range = range / 2;
        } else if (wpn_modifier_flags & WEAPON_MOD_FLAG_POINT_DEFENSE) {
            effective_range = range * 2;
            if (effective_range > 8) {
                effective_range = 8;
            }
        } else {
            effective_range = range;
        }

        *hit_bonus_out = Beam_Range_To_Hit_Bonus(rangemaster, effective_range);

        const bool has_double_range_penalty =
            (TECHDATA::weapons[wpn_idx].natural_mods &
                WEAPON_NATURAL_FLAG_DOUBLE_RANGE_PENALTY) != 0;
        if (has_double_range_penalty && double_range_accuracy_penalty != 0) {
            *hit_bonus_out *= 2;
        }

        const int focus_state = focus ? HIGH_ENERGY_FOCUS_PRESENT : HIGH_ENERGY_FOCUS_ABSENT;
        const s_mount_damage* mount_damage = &mount_dmg[focus_state];

        if (!(wpn_modifier_flags & 0x20) && !(TECHDATA::weapons[wpn_idx].natural_mods & WEAPON_NATURAL_FLAG_NO_RANGE_DISSIPATION)) {
            int32_t range_damage_penalty =
                MOX::ranged_damage_penalty[std::clamp<int>(effective_range, 0, std::size(MOX::ranged_damage_penalty) - 1)];
            if (double_range_damage_penalty != 0) {
                range_damage_penalty *= 2;
            }
            *dmg_mod_out += range_damage_penalty;
        }

        uint16_t configured_damage;
        if (wpn_modifier_flags & WEAPON_MOD_FLAG_POINT_DEFENSE) {
            *hit_bonus_out += 25;
            configured_damage = mount_damage->pd;
        } else if (wpn_modifier_flags & WEAPON_MOD_FLAG_HEAVY_MOUNT) {
            configured_damage = mount_damage->heavy;
        } else {
            configured_damage = mount_damage->nomod;
        }

        *dmg_mod_out += (int32_t)configured_damage - 100;
        if (*dmg_mod_out < 0) {
            *dmg_mod_out = 0;
        }
    }

    void Place_Ship_In_Stasis(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t source_idx) {
        combat_state.combat_data[ship_idx].stasis_source_idx = (uint16_t)source_idx;
        CMBTFIRE::Retarget_Missiles_Aimed_At(world, combat_state, ship_idx);
        COMBAT1::Remove_Continuing_Effect_Specials(combat_state, world, ship_idx);
    }

} // namespace CMBTFIRE
