#include "pch.h"
#include "tactical_launch.h"

#include "missile_tracking.h"

namespace CMBTMIS {
    int8_t missile_initiative = -1;

    int16_t missile_group_offset[16][16] = {
        {0, -12, 8, -6, 15, 0, 8, 6, 0, 12, -8, 6, -15, 0, -8, -6},
        {-9, -10, 1, -8, 13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1},
        {13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1, -9, -10, 1, -8},
        {-11, -7, -3, -8, 6, -11, 10, -4, 12, 6, 3, 8, -6, 11, -10, 4},
        {0, -12, 8, -6, 15, 0, 8, 6, 0, 12, -8, 6, -15, 0, -8, -6},
        {-12, 7, -9, -3, -6, -11, 3, -8, 12, -7, 9, 3, 6, 11, -3, 8},
        {13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1, -9, -10, 1, -8},
        {-9, -10, 1, -8, 13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1},
        {0, -12, 8, -6, 15, 0, 8, 6, 0, 12, -8, 6, -15, 0, -8, -6},
        {-9, -10, 1, -8, 13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1},
        {13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1, -9, -10, 1, -8},
        {11, 7, 3, 8, -6, 11, -10, 4, -12, -6, -3, -8, 6, -11, 10, -4},
        {0, -12, 8, -6, 15, 0, 8, 6, 0, 12, -8, 6, -15, 0, -8, -6},
        {-12, 7, -9, -3, -6, -11, 3, -8, 12, -7, 9, 3, 6, 11, -3, 8},
        {13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1, -9, -10, 1, -8},
        {-9, -10, 1, -8, 13, -8, 11, 1, 9, 10, -1, 8, -13, 8, -11, -1},
    };
    int16_t torpedo_group_offset[16][8] = {
        {12, -12, 12, 12, -12, 12, -12, -12},
        {4, -16, 15, 8, -4, 16, -15, -8},
        {-1, 18, 18, 1, 1, 18, -18, -1},
        {-9, -14, 17, -5, 9, 14, -17, 5},
        {-12, -12, 12, -12, 12, 12, -12, 12},
        {-17, -5, 9, -14, 17, 5, -9, 14},
        {-18, 1, 1, -18, 18, 1, -1, 18},
        {-15, 8, -4, -16, 15, -8, 4, 16},
        {-12, 12, -12, -12, 12, -12, 12, 12},
        {-4, 16, -15, -8, 4, -16, 15, 8},
        {1, -18, -18, -1, -1, -18, 18, 1},
        {9, 14, -17, 5, -9, -14, 17, -5},
        {12, 12, -12, 12, -12, -12, 12, -12},
        {17, 5, -9, 14, -17, -5, 9, -14},
        {18, -1, -1, 18, -18, -1, 1, -18},
        {15, -8, 4, 16, -15, 8, -4, -16},
    };
    static bool Did_Missile_Hit(const game::s_combat_context& combat, int16_t missile_idx, int16_t x, int16_t y) {
        const auto& missile = combat.missile[missile_idx];
        int32_t dx = (int32_t)x - missile.x;
        int32_t dy = (int32_t)y - missile.y;
        int32_t dist_sq = dx * dx + dy * dy;

        if (missile.target_is_missile == 1) {
            return dist_sq < 64 /* 0x40 */;
        }

        int16_t target_idx = missile.target_unit_idx;
        int32_t radius = MOX::missile_hit_radius[combat.combat_data[target_idx].size_class];
        int32_t radius_sq = radius * radius;

        return dist_sq < radius_sq;
    }

    int8_t __cdecl Did_Missile_Hit(game::s_combat_context& combat_state, int16_t missile_idx, int16_t x, int16_t y) {
        return Did_Missile_Hit(static_cast<const game::s_combat_context&>(combat_state), missile_idx, x, y);
    }

    game::owner_slot __cdecl Missile_Owner(game::s_combat_context& combat_state, int16_t missile_idx) {
        return combat_state.missile[missile_idx].owner.get();
    }

    int8_t __cdecl On_Combat_Screen(int16_t x, int16_t y) {
        if (MOX::cur_combat_x <= x && x < MOX::cur_combat_x + 32 /* 0x20 */) {
            if (MOX::cur_combat_y <= y && y < MOX::cur_combat_y + 18 /* 0x12 */) {
                return 1;
            }
        }
        return 0;
    }

    int8_t __cdecl Missile_On_Combat_Screen(game::s_combat_context& combat_state, int16_t missile_idx) {
        s_missile* missile = &combat_state.missile[missile_idx];

        return CMBTMIS::On_Combat_Screen(missile->x / 20, missile->y / 20);
    }

    static void Resolve_Supplied_Arrival(game::s_game_state& world, game::s_combat_context& combat,
        const CMBTAI::s_flyer_loadout& loadout, int16_t index, int16_t x, int16_t y,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        const auto& flyer = combat.missile[index];
        if (flyer.type <= WEAPON_NO_WEAPONS) return;
        s_unit_impact_site site{x, y, 0, 0};
        if (flyer.target_is_missile == 0 && flyer.target_unit_idx > 0 && flyer.target_unit_idx < combat.combat_total_ship_count) {
            COMBINIT::Ship_Center_Offsets(world, combat, flyer.target_unit_idx, &site.target_offset_x, &site.target_offset_y);
        }
        if (TECHDATA::weapons[flyer.type].type == WEAPON_TYPE_FIGHTER) {
            Resolve_Fighter_Impact(world, combat, index, loadout, site, environment);
        } else {
            Resolve_Unit_Ordnance_Impact(world, combat, index, loadout, site, environment);
        }
    }

    static game::s_game_state& World_Of(game::s_game& owner) { return owner.world; }
    static game::s_game_state& World_Of(game::s_game_state& world) { return world; }

    template<bool live>
    using missile_context = std::conditional_t<live, game::s_game, game::s_game_state>;

    template<bool live>
    static char Advance_Missile(missile_context<live>& context, game::s_combat_context& combat,
        const CMBTAI::s_flyer_loadout& loadout, int16_t missile_idx, int16_t target_x, int16_t target_y,
        int16_t move_dist, const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = World_Of(context);
        auto* missile = &combat.missile[missile_idx];
        int16_t type = missile->type;
        char hit_flag = 0;
        int16_t dx, dy;
        combat.incoming_valid[missile_idx] = false;

        if (missile->x == target_x && missile->y == target_y) {
            return 1;
        }

        if (type > WEAPON_NO_WEAPONS) {
            const int16_t start_x = missile->x;
            const int16_t start_y = missile->y;
            int16_t dist = move_dist;
            if (missile->travel_dist < dist) {
                dist = missile->travel_dist;
            }

            Coord_Movement(missile->x, missile->y, target_x, target_y, (uint8_t)dist, &dx, &dy);

            missile->x += dx;
            missile->y += dy;

            for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                auto* other = &combat.missile[i];
                if (other->type > WEAPON_NO_WEAPONS && other->target_is_missile == 1 && other->target_unit_idx == missile_idx) {
                    if (Advance_Missile<live>(context, combat, loadout, i, missile->x, missile->y, dist, environment)) {
                        if constexpr (live) Resolve_Missile(context, i, missile->x, missile->y);
                        else Resolve_Supplied_Arrival(world, combat, loadout, i, missile->x, missile->y, environment);
                    }
                }
            }

            if (dx > 0) {
                if (target_x - 3 < missile->x) {
                    missile->x = target_x - 3;
                }
            } else if (dx < 0) {
                if (missile->x < target_x + 3) {
                    missile->x = target_x + 3;
                }
            }

            if (dy > 0) {
                if (target_y - 3 < missile->y) {
                    missile->y = target_y - 3;
                }
            } else if (dy < 0) {
                if (missile->y < target_y + 3) {
                    missile->y = target_y + 3;
                }
            }

            hit_flag = Did_Missile_Hit(combat, missile_idx, target_x, target_y);
            if (hit_flag) {
                // The three-pixel stand-off can distort a shallow approach into
                // a diagonal; retain the position before that final step.
                combat.incoming_x[missile_idx] = start_x;
                combat.incoming_y[missile_idx] = start_y;
                combat.incoming_valid[missile_idx] = true;
            }
            missile->travel_dist -= dist;
            missile->facing_dir = (int8_t)CMBTMOV1::Get_Facing(missile->x, missile->y, target_x, target_y);
        }

        missile = &combat.missile[missile_idx];
        type = missile->type;
        if ((type == WEAPON_PLASMA_TORPEDO || type == WEAPON_DRAGON_BREATH) &&
            hit_flag == 0 &&
            (missile->specials & WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION) == 0) {
            const auto owner = missile->owner.get();
            int64_t bonus = loadout.ordnance[owner.code];
            if (missile->specials & WEAPON_MOD_FLAG_OVERLOADED) {
                bonus += 50;
            }

            int64_t base_damage =
                (int64_t)TECHDATA::weapons[type].max_damage * bonus / 100;
            int64_t remaining_damage;
            if (type == WEAPON_PLASMA_TORPEDO) {
                remaining_damage = Plasma_Torpedo_Remaining_Damage(
                    world, missile, base_damage, false);
            } else {
                int64_t speed = Missile_Speed(world, type, missile->specials, owner);
                int64_t distance =
                    speed * ((int64_t)missile->fighter_count + 1) * 20 -
                    missile->travel_dist;
                remaining_damage = base_damage - (distance / 20) * 15;
            }

            if (remaining_damage < 1) {
                Kill_Missile(world, combat, missile_idx);
            }
        }

        return hit_flag;
    }

    char Move_Missile(game::s_combat_context& combat_state, game::s_game& owner, int16_t missile_idx, int16_t target_x, int16_t target_y, int16_t move_dist) {
        return Advance_Missile<true>(owner, owner.Combat(),
            {MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type},
            missile_idx, target_x, target_y, move_dist, CMBTFIR2::Live_Damage_Environment());
    }

    char Move_Missile(game::s_game_state& world, game::s_combat_context& combat,
        const CMBTAI::s_flyer_loadout& loadout, int16_t missile_idx, int16_t target_x, int16_t target_y,
        int16_t move_dist, const CMBTFIR2::s_tactical_damage_environment& environment) {
        return Advance_Missile<false>(world, combat, loadout, missile_idx, target_x, target_y, move_dist, environment);
    }

    void __cdecl Coord_Movement(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t step, int16_t* out_x, int16_t* out_y) {
        int16_t dx = x2 - x1;
        int16_t dy = y2 - y1;
        int32_t abs_dx = (dx < 0) ? -dx : dx;
        int32_t abs_dy = (dy < 0) ? -dy : dy;

        if (abs_dx < abs_dy) {
            int16_t sy = (dy < 0) ? -1 : 1;
            int16_t v = (int16_t)(sy * step);

            *out_y = v;
            *out_x = (int16_t)((int32_t)v * dx / dy);
        } else {
            int16_t sx = (dx < 0) ? -1 : 1;
            int16_t v = (int16_t)(sx * step);

            *out_x = v;
            *out_y = (int16_t)((int32_t)v * dy / dx);
        }
    }

    int16_t __cdecl Get_Facing(game::s_combat_context& combat_state, int16_t missile_idx, int16_t target_x, int16_t target_y) {
        return CMBTMOV1::Get_Facing(
            combat_state.missile[missile_idx].x,
            combat_state.missile[missile_idx].y,
            target_x,
            target_y);
    }

    template<bool legacy_target>
    static s_ordnance_damage Apply_Ordnance_Volley(missile_context<legacy_target>& context, game::s_combat_context& combat,
        int16_t missile_idx, const s_ordnance_impact& hit, const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = World_Of(context);
        auto& flyer = combat.missile[missile_idx];
        const auto& target = combat.combat_data[hit.target];
        s_ordnance_damage total{};
        for (int16_t shot = 0; shot < flyer.quantity; ++shot) {
            int16_t roll = game_random::Random(world, 100);
            if (COMBINIT::Has_Operational_Combat_Special(target, SPECIAL_DISPLACEMENT_DEVICE) &&
                Missile_Defense_Roll_Succeeds(game_random::Random(world, 100), missile_defense.displacement_device_missiles_miss_percent)) {
                roll = -1000;
            }
            if (target.special_status_flag == 1 && missile_defense.cloaking_device_missile_defense == 0 &&
                Missile_Defense_Roll_Succeeds(game_random::Random(world, 100), missile_defense.cloaking_device_missile_miss_percent)) {
                roll = -1000;
            }
            if (hit.evade >= roll) continue;
            const auto apply = [&](int16_t arc) {
                int16_t absorbed = hit.damage;
                int16_t internal = 0;
                const auto emissions = hit.specials & WEAPON_MOD_FLAG_EMISSION_GUIDANCE;
                if constexpr (legacy_target) {
                    CMBTFIRE::Apply_Ship_Damage(context, hit.target, &absorbed, &internal, arc, hit.specials, hit.weapon_flags, 0, 0, emissions);
                } else {
                    CMBTFIRE::Apply_Unit_Damage(world, combat, hit.target, &absorbed, &internal, arc,
                        hit.specials, hit.weapon_flags, 0, 0, emissions, environment);
                }
                total.absorbed += absorbed;
                total.internal += internal;
            };
            if ((hit.specials & WEAPON_MOD_FLAG_ENVELOPING) &&
                (!legacy_target || CMBTFIRE::Enveloping_Applies_To_Target(hit.target))) {
                for (int16_t arc = 0; arc < 4; ++arc) apply(arc);
            } else {
                apply(hit.shield);
            }
        }
        return total;
    }

    s_ordnance_damage Resolve_Ordnance_Volley(game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, const s_ordnance_impact& hit, const CMBTFIR2::s_tactical_damage_environment& environment) {
        if (hit.target <= 0 || hit.target >= combat.combat_total_ship_count) return {};
        return Apply_Ordnance_Volley<false>(world, combat, missile_idx, hit, environment);
    }

    static void Apply_Impact_Lightning(game::s_game_state& world, s_missile& missile) {
        if (lightning_field_mode == LIGHTNING_FIELD_MODE_UNIFORM) {
            int16_t destroyed = 0;
            const int16_t count = missile.quantity;
            for (int16_t i = 0; i < count; ++i) {
                if (game_random::Random(world, 100) <= lightning_field_ratio) ++destroyed;
            }
            missile.quantity -= destroyed;
        } else {
            for (int16_t i = 0; i < missile.quantity; ++i) {
                if (game_random::Random(world, 100) <= lightning_field_ratio) --missile.quantity;
            }
        }
    }

    static int16_t Impact_Evade(const game::s_game_state& world, int16_t owner, int16_t evade,
        int16_t type, uint16_t specials) {
        if (owner < MAX_PLAYERS) {
            const auto& tech = world.players[owner].tech_applications;
            if (tech[TECH_APP_SENSORS] == TECH_RESEARCH_STATUS_RESEARCHED) evade -= missile_defense.sensors;
            else if (tech[TECH_APP_NEUTRON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) evade -= missile_defense.neutron_scanner;
            else if (tech[TECH_APP_TACHYON_SCANNER] == TECH_RESEARCH_STATUS_RESEARCHED) evade -= missile_defense.tachyon_scanner;
        } else {
            evade -= missile_defense.neutron_scanner;
        }
        if (evade < 0 || type == WEAPON_DRAGON_BREATH) return 0;
        return (specials & WEAPON_MOD_FLAG_ECCM) ? evade / 2 : evade;
    }

    static int16_t Shield_Hit_Direction(int16_t bearing, const s_combat_data& unit) {
        return ((bearing * 2 + 22) / 45 + unit.facing_dir) % 16;
    }

    static int16_t Prepare_Ordnance_Damage(const game::s_game_state& world, s_missile& missile,
        int16_t target, int16_t type, uint16_t specials, const int16_t (&ordnance)[15]) {
        int64_t bonus = ordnance[missile.owner.get().code];
        if (specials & WEAPON_MOD_FLAG_OVERLOADED) bonus += 50;
        int64_t damage = (int64_t)TECHDATA::weapons[type].max_damage * bonus / 100;
        if ((type == WEAPON_PLASMA_TORPEDO || type == WEAPON_DRAGON_BREATH) &&
            !(specials & WEAPON_MOD_FLAG_NO_RANGE_DISSIPATION)) {
            if (type == WEAPON_PLASMA_TORPEDO) {
                damage = Plasma_Torpedo_Remaining_Damage(world, &missile, damage, true);
            } else {
                const int64_t distance = std::max<int64_t>(0, 9980 - missile.travel_dist);
                damage -= (distance / 20) * 15;
            }
            if (damage <= 0) missile.quantity = 0;
        }
        if (target == 0 && TECHDATA::weapons[type].type == WEAPON_TYPE_TORPEDO) damage /= 2;
        return static_cast<int16_t>(std::min<int64_t>(damage, INT16_MAX));
    }

    static void Defend_Supplied_Impact(game::s_game_state& world, game::s_combat_context& combat,
        int16_t target, int16_t missile_idx, const CMBTAI::s_flyer_loadout& loadout, const s_unit_impact_site& site,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        if (COMBINIT::Has_Operational_Combat_Special(combat.combat_data[target], SPECIAL_LIGHTNING_FIELD)) {
            Apply_Impact_Lightning(world, combat.missile[missile_idx]);
        }
        CMBTFIR2::Final_Beam_Fire(world, combat, target, missile_idx, site.target_offset_x, site.target_offset_y,
            site.is_seeking, environment.in_nebula != 0, loadout);
    }

    template<bool live>
    static s_unit_impact_result Resolve_Unit_Impact(missile_context<live>& context, game::s_combat_context& combat,
        int16_t missile_idx, const CMBTAI::s_flyer_loadout& loadout, const s_unit_impact_site& site,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& world = World_Of(context);
        auto& missile = combat.missile[missile_idx];
        const int16_t target = missile.target_unit_idx;
        const int16_t type = missile.type;
        if (missile.is_active != 1 || missile.target_is_missile != 0 || target <= 0 ||
            target >= combat.combat_total_ship_count || target == missile.source_unit_idx ||
            type <= WEAPON_NO_WEAPONS || TECHDATA::weapons[type].type == WEAPON_TYPE_FIGHTER) return {};
        const auto& unit = combat.combat_data[target];
        if (CMBTFIRE::Combat_Ship_Death_Type(unit) != 0) return {};
        const auto owner = missile.owner.get();
        const uint16_t specials = missile.specials;
        const uint16_t flags = TECHDATA::weapons[type].natural_mods;

        if constexpr (live) {
            if (COMBINIT::Has_Operational_Combat_Special(unit, SPECIAL_LIGHTNING_FIELD)) {
                Apply_Impact_Lightning(world, missile);
                if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                    CMBTSPEC::Lightning_Field(context, target, missile_idx, site.x, site.y);
                }
            }
            CMBTFIR2::Final_Fire(context, target, site.x, site.y, missile_idx, site.is_seeking);
        } else {
            Defend_Supplied_Impact(world, combat, target, missile_idx, loadout, site, environment);
        }

        const auto point = Missile_Approach_Point(combat, missile_idx);
        const int16_t bearing = CMBTDRW1::Relative_Bearing_From_Center(unit,
            site.target_offset_x, site.target_offset_y, point.x, point.y);
        const int16_t shield = CMBTFIRE::Facing_Shield(bearing);
        const int16_t shield_hit_dir = Shield_Hit_Direction(bearing, unit);
        const int16_t evade = Impact_Evade(world, owner.code, unit.tac_val_evade, type, specials);
        if (missile.quantity <= 0) {
            Kill_Missile(world, combat, missile_idx);
            return {};
        }
        if (specials & WEAPON_MOD_FLAG_MIRV) missile.quantity *= 4;

        const int16_t damage = Prepare_Ordnance_Damage(world, missile, target, type, specials, loadout.ordnance);
        const auto total = Resolve_Ordnance_Volley(world, combat, missile_idx,
            {target, shield, damage, evade, specials, flags}, environment);
        Kill_Missile(world, combat, missile_idx);
        return {total, shield_hit_dir, CMBTFIRE::Combat_Ship_Death_Type(unit), true};
    }

    s_unit_impact_result Resolve_Unit_Ordnance_Impact(game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, const CMBTAI::s_flyer_loadout& loadout, const s_unit_impact_site& site,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        return Resolve_Unit_Impact<false>(world, combat, missile_idx, loadout, site, environment);
    }

    static int16_t Weakest_Shield(const s_combat_data& unit);

    static void Finish_Fighter_Sortie(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t index, int16_t type) {
        auto& flyer = combat.missile[index];
        if (flyer.fighter_count == 0) {
            const int16_t source_idx = flyer.source_unit_idx;
            const auto& source = combat.combat_data[source_idx];
            if (source.owner == flyer.owner.get() && COMBAT1::Combat_Ship_Participates_In_Pass(source, false) &&
                type != WEAPON_ASSAULT_SHUTTLE) {
                flyer.target_unit_idx = source_idx;
                flyer.target_is_missile = 0;
                flyer.is_active = 1;
            } else {
                Kill_Missile(world, combat, index);
            }
        } else if (flyer.target_unit_idx == 0 && flyer.target_is_missile == 0 &&
            !CMBTFIRE::Combat_Planet_Defenses(world, combat)) {
            Retarget_Missile(world, combat, index);
        }
    }

    s_fighter_impact_result Resolve_Fighter_Impact(game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, const CMBTAI::s_flyer_loadout& loadout, const s_unit_impact_site& site,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        auto& fighter = combat.missile[missile_idx];
        const int16_t type = fighter.type;
        const int16_t target = fighter.target_unit_idx;
        const int16_t targets_flyer = fighter.target_is_missile;
        if (fighter.is_active != 1 || type <= WEAPON_NO_WEAPONS || type == WEAPON_ASSAULT_SHUTTLE ||
            TECHDATA::weapons[type].type != WEAPON_TYPE_FIGHTER) return {};
        if (Try_Land_Returning_Flyer(world, combat, missile_idx)) return {};
        if ((targets_flyer == 0 && target == 0) || !Is_Missile_Target_Alive(combat, missile_idx)) return {};
        const uint16_t specials = fighter.specials;

        int16_t shield = 0;
        if (targets_flyer == 0) {
            const auto& unit = combat.combat_data[target];
            Defend_Supplied_Impact(world, combat, target, missile_idx, loadout, site, environment);
            shield = Weakest_Shield(unit);
        }
        if (fighter.quantity <= 0) {
            Kill_Missile(world, combat, missile_idx);
            return {};
        }
        if (specials & WEAPON_MOD_FLAG_MIRV) fighter.quantity *= 4;
        fighter.is_active = 0;
        const auto damage = CMBTFIRE::Fire_Fighter_Strike(world, combat, missile_idx, type,
            shield, targets_flyer, loadout, environment);
        const int16_t death = targets_flyer == 0 ? CMBTFIRE::Combat_Ship_Death_Type(combat.combat_data[target]) : 0;
        Finish_Fighter_Sortie(world, combat, missile_idx, type);
        return {damage, death, true};
    }

    int16_t Resolve_Missile(game::s_game& owner,
        int16_t missile_idx,
        int16_t x,
        int16_t y,
        bool is_seeking) {
        auto& world = owner.world;
        int16_t missile_owner = Missile_Owner(owner.Combat(), missile_idx).code;
        MOX::missile_warning = 0;

        s_missile* missile = &owner.Combat().missile[missile_idx];
        if (missile->is_active != 1) {
            MOX::missile_warning = 0;
            return 0;
        }

        int16_t target_unit_idx = missile->target_unit_idx;
        int16_t type = missile->type;
        uint16_t specials = missile->specials;
        int16_t target_is_missile = missile->target_is_missile;
        const bool targets_missile = target_is_missile != 0;

        if (Try_Land_Returning_Flyer(world, owner.Combat(), missile_idx)) return 0;

        if (!Is_Missile_Target_Alive(owner.Combat(), missile_idx)) {
            return 0;
        }

        int16_t shield_idx = 0;
        int16_t evade = 0;
        uint16_t weapon_flags = TECHDATA::weapons[type].natural_mods;
        int16_t shield_hit_dir = 0;
        const bool is_fighter = TECHDATA::weapons[type].type == WEAPON_TYPE_FIGHTER;
        const bool unit_ordnance = !targets_missile && target_unit_idx > 0 && type > WEAPON_NO_WEAPONS && !is_fighter;

        if (!unit_ordnance && target_is_missile == 0) {
            if (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), target_unit_idx, SPECIAL_LIGHTNING_FIELD)) {
                Apply_Impact_Lightning(world, *missile);

                if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                    CMBTSPEC::Lightning_Field(owner, target_unit_idx, missile_idx, x, y);
                }
            }

            CMBTFIR2::Final_Fire(owner,
                target_unit_idx, x, y, missile_idx, is_seeking);

            int16_t bearing = is_fighter
                ? CMBTDRW1::Relative_Bearing_XY(owner.Combat(), world, target_unit_idx, missile->x, missile->y)
                : Missile_Shield_Bearing(owner.Combat(), world, missile_idx, target_unit_idx);
            shield_hit_dir = Shield_Hit_Direction(bearing, owner.Combat().combat_data[target_unit_idx]);

            if (is_fighter) {
                shield_idx = Find_Weakest_Shield(owner.Combat(), target_unit_idx);
                evade = 0;
            } else {
                shield_idx = CMBTFIRE::Facing_Shield(bearing);
                evade = owner.Combat().combat_data[target_unit_idx].tac_val_evade;
            }

            evade = Impact_Evade(world, missile_owner, evade, type, specials);
        }

        if (!unit_ordnance && missile->quantity <= 0) {
            Kill_Missile(world, owner.Combat(), missile_idx);
            return 0;
        }

        if (!unit_ordnance && (specials & WEAPON_MOD_FLAG_MIRV)) {
            missile->quantity *= 4;
        }

        int16_t dmg_accum = 0;
        int16_t sys_dmg_accum = 0;

        if (unit_ordnance) {
            s_unit_impact_site site{x, y, 0, 0, is_seeking};
            COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_unit_idx, &site.target_offset_x, &site.target_offset_y);
            const auto impact = Resolve_Unit_Impact<true>(owner, owner.Combat(), missile_idx,
                {MOX::ordnance_bonus, MOX::fighter_beam_type, MOX::fighter_bomb_type}, site, CMBTFIR2::Live_Damage_Environment());
            if (!impact.reached_volley) return 0;
            shield_hit_dir = impact.shield_hit_dir;
            dmg_accum = impact.damage.absorbed;
            sys_dmg_accum = impact.damage.internal;
        } else if (is_fighter) {
            missile->is_active = 0;
            if (type == WEAPON_ASSAULT_SHUTTLE) {
                CMBTFIR2::Resolve_Capture(owner, missile->source_unit_idx, target_unit_idx, missile->quantity, x, y);
                missile->fighter_count = 0;
            } else {
                const auto strike = CMBTFIRE::Fire_Live_Fighter_Strike(owner, missile_idx, type, shield_idx, target_is_missile);
                if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                    Fighter_Combat_SFX(owner, missile_idx, x, y, strike.absorbed, strike.internal);
                }
            }
        } else {
            const auto damage = Prepare_Ordnance_Damage(world, *missile, target_unit_idx,
                type, specials, MOX::ordnance_bonus);
            const auto result = Apply_Ordnance_Volley<true>(owner, owner.Combat(), missile_idx,
                {target_unit_idx, shield_idx, damage, evade, specials, weapon_flags}, CMBTFIR2::Live_Damage_Environment());
            dmg_accum = result.absorbed;
            sys_dmg_accum = result.internal;
            Kill_Missile(world, owner.Combat(), missile_idx);
        }

        if (sys_dmg_accum + dmg_accum > 0) {
            if (target_is_missile == 0) {
                if (MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0) {
                    if (!CMBTDRW1::Ship_Completely_On_Screen(owner.Combat(), world, target_unit_idx)) {
                        COMBINIT::Snap_Center_Combat_Screen(owner, x / 20, y / 20);
                    }
                    int16_t offset_x, offset_y;
                    COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_unit_idx, &offset_x, &offset_y);

                    BEAMS::Add_Damage_Indicator_For_Ship(owner.Combat(), world,
                        (MOX::cur_combat_x * -20) - offset_x + x,
                        (MOX::cur_combat_y * -20) - offset_y + y,
                        target_unit_idx,
                        1,
                        dmg_accum,
                        sys_dmg_accum);

                    if (sys_dmg_accum <= 0) {
                        while (!BEAMS::Done_Drawing_Damage_Message_Queue()) {
                            timer::Mark_Time();
                            video::Set_Page_Off();
                            CMBTDRW1::Draw_Main_Combat_Screen(owner);
                            graphics::Set_Window(0, 0, 639, 350);
                            video::Clip_On();

                            if (target_unit_idx == MOX::dont_draw_ship) {
                                int16_t d_x, d_y;
                                COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_unit_idx, &d_x, &d_y);
                                CMBTDRW1::Draw_Ship(owner.Combat(), world, target_unit_idx,
                                    (MOX::cur_combat_x * -20) - d_x + x,
                                    (MOX::cur_combat_y * -20) - d_y + y);
                            }

                            BEAMS::Draw_Damage_Message_Queue();
                            RUSS::Mox_Sync_Update(owner);
                            timer::Release_Time(1);
                            video::Clip_Off();
                            graphics::Reset_Window();
                        }
                    } else {
                        BEAMS::Draw_Shield_Hit_Once_Through(owner, target_unit_idx, shield_hit_dir, MOX::cur_combat_x * -20 + x, MOX::cur_combat_y * -20 + y);
                    }
                }
            }
        }

        if (target_is_missile == 0) {
            int16_t death_type = CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), target_unit_idx);
            if (death_type != 0) {
                int16_t off_x, off_y;
                COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_unit_idx, &off_x, &off_y);
                CMBTFIRE::Destroy_Ship(owner.Combat(), owner, target_unit_idx, x - off_x, y - off_y, death_type);
            }
        }

        if (TECHDATA::weapons[type].type == WEAPON_TYPE_FIGHTER) {
            Finish_Fighter_Sortie(world, owner.Combat(), missile_idx, type);
        }

        return 0;
    }

    int16_t __cdecl Is_Missile_Target_Alive(game::s_combat_context& combat_state, int16_t missile_idx) {
        return Is_Missile_Target_Alive(static_cast<const game::s_combat_context&>(combat_state), missile_idx);
    }

    bool Is_Missile_Target_Alive(const game::s_combat_context& combat, int16_t missile_idx) {
        const auto& flyer = combat.missile[missile_idx];
        const int16_t target = flyer.target_unit_idx;
        if (flyer.target_is_missile != 0) return combat.missile[target].quantity > 0;
        return target == 0 || CMBTFIRE::Combat_Ship_Death_Type(combat.combat_data[target]) == 0;
    }

    int16_t __cdecl Find_Weakest_Shield(game::s_combat_context& combat_state, int16_t ship_idx) {
        return Weakest_Shield(combat_state.combat_data[ship_idx]);
    }

    static int16_t Weakest_Shield(const s_combat_data& unit) {
        int16_t weakest_idx = 0;
        int16_t min_shield = 200;

        for (int16_t i = 0; i < 4; ++i) {
            if (unit.shield_arc_current[i] < min_shield) {
                min_shield = unit.shield_arc_current[i];
                weakest_idx = i;
            }
        }

        return weakest_idx;
    }

    void Get_Multiple_Torpedo_Coords(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t missile_idx, int16_t group_size, int16_t* out_x, int16_t* out_y) {
        uint8_t facing_dir = (uint8_t)combat_state.missile[missile_idx].facing_dir;

        memset(out_x, 0, sizeof(*out_x) * 4);
        memset(out_y, 0, sizeof(*out_y) * 4);

        int32_t stardate_mod = world.stardate % 2;

        if (group_size == 2) {
            if (stardate_mod == 1) {
                out_x[0] = torpedo_group_offset[facing_dir][0];
                out_y[0] = torpedo_group_offset[facing_dir][1];
                out_x[1] = torpedo_group_offset[facing_dir][4];
                out_y[1] = torpedo_group_offset[facing_dir][5];
            } else {
                out_x[0] = torpedo_group_offset[facing_dir][2];
                out_y[0] = torpedo_group_offset[facing_dir][3];
                out_x[1] = torpedo_group_offset[facing_dir][6];
                out_y[1] = torpedo_group_offset[facing_dir][7];
            }
        } else if (group_size == 3) {
            if (stardate_mod == 1) {
                out_x[1] = torpedo_group_offset[facing_dir][0];
                out_y[1] = torpedo_group_offset[facing_dir][1];
                out_x[2] = torpedo_group_offset[facing_dir][4];
                out_y[2] = torpedo_group_offset[facing_dir][5];
            } else {
                out_x[1] = torpedo_group_offset[facing_dir][2];
                out_y[1] = torpedo_group_offset[facing_dir][3];
                out_x[2] = torpedo_group_offset[facing_dir][6];
                out_y[2] = torpedo_group_offset[facing_dir][7];
            }
        } else if (group_size == 4) {
            for (int16_t i = 0; i < 4; ++i) {
                out_x[i] = torpedo_group_offset[facing_dir][i * 2];
                out_y[i] = torpedo_group_offset[facing_dir][i * 2 + 1];
            }
        }
    }

    void Get_Multiple_Missile_Coords(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t missile_idx, int16_t quantity, int16_t* out_x, int16_t* out_y) {
        uint8_t dir = (uint8_t)combat_state.missile[missile_idx].facing_dir;

        memset(out_x, 0, sizeof(*out_x) * 9);
        memset(out_y, 0, sizeof(*out_y) * 9);

        if ((uint16_t)(quantity - 2) > 7) {
            return;
        }

        switch (quantity) {
            case 2:
                out_x[0] = (int16_t)((int32_t)CMBTMIS::missile_group_offset[dir][2] / 2);
                out_y[0] = (int16_t)((int32_t)CMBTMIS::missile_group_offset[dir][3] / 2);
                out_x[1] = (int16_t)((int32_t)CMBTMIS::missile_group_offset[dir][10] / 2);
                out_y[1] = (int16_t)((int32_t)CMBTMIS::missile_group_offset[dir][11] / 2);
                break;

            case 3:
                if ((world.stardate % 2) == 1) {
                    out_x[1] = CMBTMIS::missile_group_offset[dir][6];
                    out_y[1] = CMBTMIS::missile_group_offset[dir][7];
                    out_x[2] = CMBTMIS::missile_group_offset[dir][14];
                    out_y[2] = CMBTMIS::missile_group_offset[dir][15];
                } else {
                    out_x[1] = CMBTMIS::missile_group_offset[dir][2];
                    out_y[1] = CMBTMIS::missile_group_offset[dir][3];
                    out_x[2] = CMBTMIS::missile_group_offset[dir][10];
                    out_y[2] = CMBTMIS::missile_group_offset[dir][11];
                }
                break;

            case 4:
                out_x[0] = CMBTMIS::missile_group_offset[dir][2];
                out_y[0] = CMBTMIS::missile_group_offset[dir][3];
                out_x[1] = CMBTMIS::missile_group_offset[dir][6];
                out_y[1] = CMBTMIS::missile_group_offset[dir][7];
                out_x[2] = CMBTMIS::missile_group_offset[dir][10];
                out_y[2] = CMBTMIS::missile_group_offset[dir][11];
                out_x[3] = CMBTMIS::missile_group_offset[dir][14];
                out_y[3] = CMBTMIS::missile_group_offset[dir][15];
                break;

            case 5:
                out_x[1] = CMBTMIS::missile_group_offset[dir][2];
                out_y[1] = CMBTMIS::missile_group_offset[dir][3];
                out_x[2] = CMBTMIS::missile_group_offset[dir][6];
                out_y[2] = CMBTMIS::missile_group_offset[dir][7];
                out_x[3] = CMBTMIS::missile_group_offset[dir][10];
                out_y[3] = CMBTMIS::missile_group_offset[dir][11];
                out_x[4] = CMBTMIS::missile_group_offset[dir][14];
                out_y[4] = CMBTMIS::missile_group_offset[dir][15];
                break;

            case 6:
                out_x[0] = CMBTMIS::missile_group_offset[dir][2];
                out_y[0] = CMBTMIS::missile_group_offset[dir][3];
                out_x[1] = CMBTMIS::missile_group_offset[dir][4];
                out_y[1] = CMBTMIS::missile_group_offset[dir][5];
                out_x[2] = CMBTMIS::missile_group_offset[dir][6];
                out_y[2] = CMBTMIS::missile_group_offset[dir][7];
                out_x[3] = CMBTMIS::missile_group_offset[dir][10];
                out_y[3] = CMBTMIS::missile_group_offset[dir][11];
                out_x[4] = CMBTMIS::missile_group_offset[dir][12];
                out_y[4] = CMBTMIS::missile_group_offset[dir][13];
                out_x[5] = CMBTMIS::missile_group_offset[dir][14];
                out_y[5] = CMBTMIS::missile_group_offset[dir][15];
                break;

            case 7:
                out_x[1] = CMBTMIS::missile_group_offset[dir][2];
                out_y[1] = CMBTMIS::missile_group_offset[dir][3];
                out_x[2] = CMBTMIS::missile_group_offset[dir][4];
                out_y[2] = CMBTMIS::missile_group_offset[dir][5];
                out_x[3] = CMBTMIS::missile_group_offset[dir][6];
                out_y[3] = CMBTMIS::missile_group_offset[dir][7];
                out_x[4] = CMBTMIS::missile_group_offset[dir][10];
                out_y[4] = CMBTMIS::missile_group_offset[dir][11];
                out_x[5] = CMBTMIS::missile_group_offset[dir][12];
                out_y[5] = CMBTMIS::missile_group_offset[dir][13];
                out_x[6] = CMBTMIS::missile_group_offset[dir][14];
                out_y[6] = CMBTMIS::missile_group_offset[dir][15];
                break;

            case 8:
                for (int32_t i = 0; i < 8; ++i) {
                    out_x[i] = CMBTMIS::missile_group_offset[dir][i * 2];
                    out_y[i] = CMBTMIS::missile_group_offset[dir][i * 2 + 1];
                }
                break;

            case 9:
                for (int32_t i = 0; i < 8; ++i) {
                    out_x[i + 1] = CMBTMIS::missile_group_offset[dir][i * 2];
                    out_y[i + 1] = CMBTMIS::missile_group_offset[dir][i * 2 + 1];
                }
                break;
        }
    }

    void Fighter_Combat_SFX(game::s_game& owner, int16_t missile_idx, int16_t x, int16_t y, int16_t dmg, int16_t sys_dmg) {
        int16_t missile_type;
        int16_t target_unit_idx;
        int16_t target_x_scr, target_y_scr;
        int16_t source_x_scr, source_y_scr;
        int16_t beam_count;
        int16_t missile_x_offsets[10];
        int16_t missile_y_offsets[10];
        int16_t beams[18];
        int16_t shot_idx;
        int16_t off_x, off_y;
        uint8_t drawing;

        s_missile* missile = &owner.Combat().missile[missile_idx];
        missile_type = missile->type;
        target_unit_idx = missile->target_unit_idx;

        if (missile->target_is_missile) {
            if (!Missile_On_Combat_Screen(owner.Combat(), target_unit_idx)) {
                COMBINIT::Snap_Center_Combat_Screen(owner, owner.Combat().missile[target_unit_idx].x / 20, owner.Combat().missile[target_unit_idx].y / 20);
            }
            target_x_scr = owner.Combat().missile[target_unit_idx].x - MOX::cur_combat_x * 20;
            target_y_scr = owner.Combat().missile[target_unit_idx].y - MOX::cur_combat_y * 20;
        } else {
            if (!CMBTDRW1::Ship_Completely_On_Screen(owner.Combat(), owner.world, target_unit_idx)) {
                COMBINIT::Snap_Center_Combat_Screen(owner, owner.Combat().combat_data[target_unit_idx].x, owner.Combat().combat_data[target_unit_idx].y);
            }
            target_x_scr = x - MOX::cur_combat_x * 20;
            target_y_scr = y - MOX::cur_combat_y * 20;
        }

        source_x_scr = missile->x - MOX::cur_combat_x * 20;
        source_y_scr = missile->y - MOX::cur_combat_y * 20;

        beam_count = (missile->quantity + (missile->quantity < 0 ? 3 : 0)) / 4;
        if (beam_count > 9) beam_count = 9;
        if (beam_count < 1) beam_count = 1;

        CMBTMIS::Get_Multiple_Missile_Coords(owner.Combat(), owner.world, missile_idx, beam_count, missile_x_offsets, missile_y_offsets);
        shot_idx = 0;

        do {
            timer::Mark_Time();
            video::Set_Page_Off();
            missile->type = WEAPON_NO_WEAPONS;
            CMBTDRW1::Draw_Main_Combat_Screen(owner);
            missile->type = missile_type;

            if (!missile->target_is_missile && missile->target_unit_idx == MOX::dont_draw_ship) {
                COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), missile->target_unit_idx, &off_x, &off_y);
                graphics::Set_Window(0, 0, 639, 350);
                video::Clip_On();
                CMBTDRW1::Draw_Ship(owner.Combat(), owner.world, missile->target_unit_idx, target_x_scr - off_x, target_y_scr - off_y);
                video::Clip_Off();
                graphics::Reset_Window();
            }

            for (int16_t i = 0; i < beam_count; ++i) {
                beams[i * 2] = missile_x_offsets[i] + source_x_scr - 2;
                beams[i * 2 + 1] = missile_y_offsets[i] + source_y_scr - 2;
            }

            CMBTMIS::Draw_Fighter(owner.Combat(), owner.world, missile_idx, source_x_scr, source_y_scr, 1);
            int16_t side = CMBTMIS::Missile_Owner(owner.Combat(), missile_idx).code;
            drawing = BEAMS::Draw_Fighter_Beam(beams, beam_count, target_x_scr, target_y_scr, MOX::fighter_beam_type[side], shot_idx);

            RUSS::Mox_Sync_Update(owner);
            timer::Release_Time(1);
            shot_idx++;
        } while (drawing);

        if (missile->target_is_missile) {
            BEAMS::Add_Damage_Indicator_For_Missile(target_x_scr, target_y_scr, 1, dmg);
            BEAMS::Draw_Damage_Message_Queue_Until_Done(owner);
        } else {
            COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), target_unit_idx, &off_x, &off_y);
            BEAMS::Add_Damage_Indicator_For_Ship(owner.Combat(), owner.world, target_x_scr - off_x, target_y_scr - off_y, target_unit_idx, 1, dmg, sys_dmg);

            while (!BEAMS::Done_Drawing_Damage_Message_Queue()) {
                timer::Mark_Time();
                video::Set_Page_Off();
                CMBTDRW1::Draw_Main_Combat_Screen(owner);
                graphics::Set_Window(0, 0, 639, 350);
                video::Clip_On();
                if (target_unit_idx == MOX::dont_draw_ship) {
                    COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), target_unit_idx, &off_x, &off_y);
                    CMBTDRW1::Draw_Ship(owner.Combat(), owner.world, target_unit_idx, target_x_scr - off_x, target_y_scr - off_y);
                }
                BEAMS::Draw_Damage_Message_Queue();
                RUSS::Mox_Sync_Update(owner);
                timer::Release_Time(1);
                video::Clip_Off();
                graphics::Reset_Window();
            }
        }
    }

    int16_t __cdecl Missile_Type(game::s_combat_context& combat_state, int16_t missile_idx) {
        switch (combat_state.missile[missile_idx].type) {
            case WEAPON_NUCLEAR_MISSILE:
                return 0;
            case WEAPON_MERCULITE_MISSILE:
                return 1;
            case WEAPON_PULSON_MISSILE:
                return 2;
            case WEAPON_ZEON_MISSILE:
                return 3;
            case WEAPON_ANTI_MATTER_TORP:
                return 4;
            case WEAPON_PROTON_TORPEDO:
                return 5;
            case WEAPON_PLASMA_TORPEDO:
            case WEAPON_DRAGON_BREATH:
                return 6;
            case WEAPON_ASSAULT_SHUTTLE:
                return 3;
            case WEAPON_HEAVY_FIGHTER:
                return 1;
            case WEAPON_BOMBER:
                return 2;
            case WEAPON_INTERCEPTOR:
                return 0;
            default:
                return 0;
        }
    }

    int16_t __cdecl Picture_Count(game::s_combat_context& combat_state, int16_t missile_idx) {
        s_missile* missile = &combat_state.missile[missile_idx];
        int8_t weapon_type_class = TECHDATA::weapons[missile->type].type;
        int16_t count;

        if (weapon_type_class == WEAPON_TYPE_MISSILE) {
            count = (missile->quantity / 5) + 1;
            if (count <= 0) {
                return 1;
            }
            if (count > 9) {
                return 9;
            }
            return count;
        }

        if (weapon_type_class == WEAPON_TYPE_TORPEDO) {
            count = (missile->quantity / 5) + 1;
            if (count <= 0) {
                return 1;
            }
            if (count > 4) {
                return 4;
            }
            return count;
        }

        if (weapon_type_class == WEAPON_TYPE_FIGHTER) {
            count = missile->quantity;
            if (count <= 9) {
                count = 9;
            }
            return count;
        }

        return 1;
    }

    void Draw_Fighter(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t missile_idx, int16_t base_x, int16_t base_y, int16_t combat_view_type) {
        int16_t rand_x = 0;
        int16_t rand_y = 0;
        int16_t num_missiles;
        int16_t x_coords[10];
        int16_t y_coords[10];
        int16_t type;
        int16_t owner;
        int16_t window_height;
        int16_t facing_dir;
        s_animation_header* fighter_anim;
        int16_t final_target_idx = Final_Flyer_Target(combat_state.missile, missile_idx);

        num_missiles = combat_state.missile[missile_idx].quantity / 4;
        if (num_missiles > 9) {
            num_missiles = 9;
        }
        if (num_missiles < 1) {
            num_missiles = 1;
        }

        Get_Multiple_Missile_Coords(combat_state, world, missile_idx, num_missiles, x_coords, y_coords);

        if (combat_view_type == 1) {
            window_height = 479;
        } else {
            window_height = 350;
        }

        graphics::Set_Window(0, 0, 639, window_height);
        video::Clip_On();

        for (int16_t i = 0; i < num_missiles; ++i) {
            type = Missile_Type(combat_state, missile_idx);

            if (combat_view_type == 0 && (MOX::ship_frame % 3 == 0)) {
                uint32_t seed = (uint32_t)clock() + i + missile_idx;
                rand_x = (int16_t)game_random::Random_From_Seed(seed, 3) - 2;
                rand_y = (int16_t)game_random::Random_From_Seed(seed, 3) - 2;
            }

            owner = Missile_Owner(combat_state, missile_idx).code;
            facing_dir = (uint8_t)combat_state.missile[missile_idx].facing_dir;
            fighter_anim = MOX::fighter_seg[owner][type * 16 + facing_dir];

            if (final_target_idx == combat_state.cur_ship) {
                animate::Set_Animation_Frame(fighter_anim, (MOX::ship_frame + missile_idx) % 3);
            } else {
                animate::Reset_Animation_Frame(fighter_anim);
            }

            animate::Draw(x_coords[i] + base_x + rand_x - 12,
                y_coords[i] + base_y + rand_y - 12,
                fighter_anim);
        }

        video::Clip_Off();
        graphics::Reset_Window();
    }

    void Draw_Missile(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t missile_idx, int16_t screen_x, int16_t screen_y, int16_t draw_fullscreen_view) {
        if (combat_state.missile[missile_idx].type > WEAPON_NO_WEAPONS) {
            if (Missile_On_Combat_Screen(combat_state, missile_idx) != 0 || draw_fullscreen_view != 0) {
                Missile_Owner(combat_state, missile_idx).code;
                int16_t type_idx = Missile_Type(combat_state, missile_idx);
                int16_t facing_idx = (int16_t)(uint8_t)combat_state.missile[missile_idx].facing_dir;
                int16_t final_target_idx = Final_Flyer_Target(combat_state.missile, missile_idx);

                if (TECHDATA::weapons[combat_state.missile[missile_idx].type].type != WEAPON_TYPE_FIGHTER) {
                    if (combat_state.missile[missile_idx].target_unit_idx == combat_state.cur_ship ||
                        (combat_state.missile[missile_idx].type == WEAPON_PROTON_TORPEDO &&
                            proton_torpedo_apply_speed_base == 0)) {
                        animate::Set_Animation_Frame(MOX::msl_seg[type_idx * 16 + facing_idx], (MOX::ship_frame + missile_idx) % 3);
                    } else {
                        animate::Reset_Animation_Frame(MOX::msl_seg[type_idx * 16 + facing_idx]);
                    }
                }

                if (final_target_idx != combat_state.cur_ship || MOX::draw_active_missiles == 1) {
                    int16_t weapon_type = combat_state.missile[missile_idx].type;
                    if (TECHDATA::weapons[weapon_type].type == WEAPON_TYPE_FIGHTER) {
                        Draw_Fighter(combat_state, world, missile_idx, screen_x, screen_y, draw_fullscreen_view);
                        return;
                    }

                    int16_t count = Picture_Count(combat_state, missile_idx);
                    int16_t coords_x[10];
                    int16_t coords_y[10];

                    if (TECHDATA::weapons[weapon_type].type != WEAPON_TYPE_MISSILE && weapon_type != WEAPON_ANTI_MATTER_TORP) {
                        Get_Multiple_Torpedo_Coords(combat_state, world, missile_idx, count, coords_y, coords_x);
                        graphics::Set_Window(0, 0, 0x27f, (draw_fullscreen_view == 1) ? 0x1df : 0x15e);
                        video::Clip_On();
                        for (int32_t i = 0; i < count; ++i) {
                            animate::Draw(coords_x[i] + screen_x - 0x17, coords_y[i] + screen_y - 0x17, MOX::msl_seg[type_idx * 16 + facing_idx]);
                        }
                        video::Clip_Off();
                        graphics::Reset_Window();
                    } else {
                        Get_Multiple_Missile_Coords(combat_state, world, missile_idx, count, coords_y, coords_x);
                        graphics::Set_Window(0, 0, 0x27f, (draw_fullscreen_view == 1) ? 0x1df : 0x15e);
                        video::Clip_On();
                        for (int32_t i = 0; i < count; ++i) {
                            animate::Draw(coords_x[i] + screen_x - 0xc, coords_y[i] + screen_y - 0xc, MOX::msl_seg[type_idx * 16 + facing_idx]);
                        }
                        video::Clip_Off();
                        graphics::Reset_Window();
                    }
                }
            }
        }
    }

    void Fire_Missile(game::s_game& owner, int16_t source_idx, int16_t target_idx, int16_t weapon_slot, int16_t is_anti_rocket) {
        auto& world = owner.world;
        const auto missile_idx = Next_Missile_Id(owner.Combat(), owner.Combat().combat_data[source_idx].owner);
        if (missile_idx == -1) return;
        s_launch_geometry geometry{};
        COMBINIT::Ship_Center_Offsets(world, owner.Combat(), source_idx, &geometry.source_x, &geometry.source_y);
        geometry.source_x += owner.Combat().combat_data[source_idx].x * 20;
        geometry.source_y += owner.Combat().combat_data[source_idx].y * 20;
        if (is_anti_rocket == 0) {
            COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_idx, &geometry.target_x, &geometry.target_y);
            geometry.target_x += owner.Combat().combat_data[target_idx].x * 20;
            geometry.target_y += owner.Combat().combat_data[target_idx].y * 20;
        }
        Initialize_Flyer_Launch(world, owner.Combat(), missile_idx, source_idx, target_idx,
            weapon_slot, is_anti_rocket, MOX::combat_init != 0, geometry);
        if (MOX::apply_damage_to_planet == 1) {
            CMBTSPEC::Missile_Launch_FX(owner, missile_idx, geometry.target_x, geometry.target_y, is_anti_rocket);
        } else {
            Resolve_Missile(owner, missile_idx, geometry.target_x, geometry.target_y);
        }
        Merge_Missile(world, owner.Combat(), missile_idx, MOX::apply_damage_to_planet != 0);
    }

    void Initialize_Flyer_Launch(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, int16_t source_idx, int16_t target_idx, int16_t weapon_slot,
        int16_t targets_flyer, bool initiative, s_launch_geometry& geometry) {
        combat.incoming_valid[missile_idx] = false;
        Clear_Fighter_Slot_History(combat, missile_idx);
        auto& missile = combat.missile[missile_idx];
        memset(&missile, 0, sizeof(missile));

        const auto& source = combat.combat_data[source_idx];
        const auto& weapon = source.weapons[weapon_slot];
        missile.source_unit_idx = source_idx;
        missile.owner = source.owner;
        missile.type = weapon.weapon_id;
        missile.quantity = weapon.count;
        missile.specials = weapon.specials;
        missile.target_unit_idx = target_idx;
        missile.x = geometry.source_x;
        missile.y = geometry.source_y;
        if (targets_flyer != 0) {
            geometry.target_x = combat.missile[target_idx].x;
            geometry.target_y = combat.missile[target_idx].y;
        }
        missile.facing_dir = (int8_t)CMBTMOV1::Get_Facing(missile.x, missile.y, geometry.target_x, geometry.target_y);
        missile.fighter_count = initiative ? missile_initiative : 0;
        missile.speed = (uint8_t)Missile_Speed(world, missile.type, missile.specials, missile.owner.get());
        missile.travel_dist = int16_t(missile.speed * 20);
        missile.is_active = 1;
        missile.target_is_missile = (int8_t)targets_flyer;

        if (TECHDATA::weapons[missile.type].type == WEAPON_TYPE_FIGHTER) {
            missile.quantity = int16_t(weapon.count << 2);
            switch (missile.type) {
                case WEAPON_ASSAULT_SHUTTLE: missile.fighter_count = 1; break;
                case WEAPON_BOMBER: missile.fighter_count = fighter_shots.bomber; break;
                case WEAPON_HEAVY_FIGHTER: missile.fighter_count = fighter_shots.heavy_fighter; break;
                case WEAPON_INTERCEPTOR: missile.fighter_count = fighter_shots.interceptor; break;
            }
        }
    }

    void Launch_Flyer(game::s_game_state& world, game::s_combat_context& combat, int16_t source_idx,
        int16_t target_idx, int16_t weapon_slot, int16_t targets_flyer,
        const CMBTAI::s_flyer_loadout& loadout, const s_tactical_launch& launch,
        const CMBTFIR2::s_tactical_damage_environment& environment) {
        const auto index = Next_Missile_Id(combat, combat.combat_data[source_idx].owner);
        if (index == -1) return;
        auto geometry = launch.geometry;
        Initialize_Flyer_Launch(world, combat, index, source_idx, target_idx, weapon_slot,
            targets_flyer, launch.initiative, geometry);
        const auto limit = Prepare_Launch_Flight(combat.missile[index]);
        for (int16_t distance = 0; distance < limit; distance += LAUNCH_STEP) {
            const bool hit = Move_Missile(world, combat, loadout, index,
                geometry.target_x, geometry.target_y, LAUNCH_STEP << 2, environment) != 0;
            if (Launch_Target_Lost(combat, index, target_idx, targets_flyer)) {
                Retarget_Missile(world, combat, index);
            } else if (hit) {
                Resolve_Supplied_Arrival(world, combat, loadout, index, geometry.target_x, geometry.target_y, environment);
                break;
            }
        }
        Merge_Missile(world, combat, index, true);
    }

    void Draw_Missiles(game::s_combat_context& combat_state, const game::s_game_state& world) {
        for (int16_t i = MAX_COMBAT_FLYERS - 1; i >= 0; --i) {
            int16_t screen_x = combat_state.missile[i].x - (MOX::cur_combat_x * 20);
            int16_t screen_y = combat_state.missile[i].y - (MOX::cur_combat_y * 20);

            Draw_Missile(combat_state, world, i, screen_x, screen_y, 0);
        }
    }

    void Draw_Missile_Status(game::s_game& owner, int16_t x_off, int16_t y_off, int16_t missile_idx) {
        const auto& world = owner.world;
        char status_str[40];
        char msg_buf[80];
        s_animation_header* anim;
        const char* target_name;

        graphics::Fill(401, 379, 488, 467, 0);

        anim = (s_animation_header*)buffer::Buffer_Reload("combat.lbx", 45, MOX::global_cache_seg);
        animate::Draw(401, 379, anim);

        CMBTMIS::Draw_Missile(owner.Combat(), world, missile_idx, x_off + 44, y_off + 44, 1);
        fonts::Set_Font_Style(0, &MOX::combat_green);

        KEN::Ken_Get_Text_Message(owner, 52, msg_buf, 80);
        strlcpy(status_str, msg_buf, sizeof(status_str));

        if (owner.Combat().missile[missile_idx].target_is_missile == 0) {
            target_name = owner.Combat().combat_data[owner.Combat().missile[missile_idx].target_unit_idx].name;
        } else {
            int16_t target_idx = owner.Combat().missile[missile_idx].target_unit_idx;
            target_name = TECHDATA::weapons[owner.Combat().missile[target_idx].type].name;
        }

        strlcat(status_str, target_name, sizeof(status_str));
        fonts::Print_Centered(x_off + 43, y_off + 2, status_str);

        snprintf(status_str, sizeof(status_str), "%i", owner.Combat().missile[missile_idx].quantity);

        int16_t weapon_type = owner.Combat().missile[missile_idx].type;
        if (TECHDATA::weapons[weapon_type].type == WEAPON_TYPE_MISSILE) {
            int16_t msg_id = (owner.Combat().missile[missile_idx].quantity == 1) ? 53 : 107;
            KEN::Ken_Get_Text_Message(owner, msg_id, msg_buf, 80);
            strlcat(status_str, msg_buf, sizeof(status_str));
        } else if (TECHDATA::weapons[weapon_type].type == WEAPON_TYPE_FIGHTER) {
            strlcat(status_str, " ", sizeof(status_str));
            const char* weapon_name;
            if (weapon_type == WEAPON_BOMBER) {
                weapon_name = (owner.Combat().missile[missile_idx].quantity == 1) ? TECHDATA::weapons[WEAPON_BOMBER].name : TECHDATA::weapons[WEAPON_BOMBER].name_plural;
            } else if (weapon_type == WEAPON_INTERCEPTOR) {
                weapon_name = (owner.Combat().missile[missile_idx].quantity == 1) ? TECHDATA::weapons[WEAPON_INTERCEPTOR].name : TECHDATA::weapons[WEAPON_INTERCEPTOR].name_plural;
            } else if (weapon_type == WEAPON_HEAVY_FIGHTER) {
                weapon_name = (owner.Combat().missile[missile_idx].quantity == 1) ? TECHDATA::weapons[WEAPON_HEAVY_FIGHTER].name : TECHDATA::weapons[WEAPON_HEAVY_FIGHTER].name_plural;
            } else {
                weapon_name = (owner.Combat().missile[missile_idx].quantity == 1) ? TECHDATA::weapons[WEAPON_ASSAULT_SHUTTLE].name : TECHDATA::weapons[WEAPON_ASSAULT_SHUTTLE].name_plural;
            }
            strlcat(status_str, weapon_name, sizeof(status_str));
        } else {
            int16_t msg_id = (owner.Combat().missile[missile_idx].quantity == 1) ? 54 : 108;
            KEN::Ken_Get_Text_Message(owner, msg_id, msg_buf, 80);
            strlcat(status_str, msg_buf, sizeof(status_str));
        }

        fonts::Print_Centered(x_off + 43, y_off + 81, status_str);
    }

} // namespace CMBTMIS
