#include "pch.h"
#include "tactical_final_fire.h"

namespace {
    bool Source_Destroyed(const s_combat_data& ship, int16_t source) {
        return source != 0 && CMBTFIRE::Combat_Ship_Death_Type(ship) != 0;
    }

    bool Slot_Ready(const s_combat_weapon_slot& weapon, uint8_t arc_mask, int16_t type) {
        return weapon.active == 1 && (arc_mask & weapon.arc) != 0 &&
            (type == WEAPON_TYPE_TORPEDO ? weapon.ammo == 0 : weapon.ammo != 0);
    }

    void Prepare_Weapon_Slot(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, s_combat_weapon_slot& weapon, game::s_game* cloak_owner) {
        auto& ship = combat.combat_data[source];
        if (weapon.shots_left == 0 && weapon.status == 1) {
            weapon.shots_left = weapon.count;
            weapon.status = 0;
        }
        if (ship.special_status_flag == 1) {
            if (cloak_owner) CMBTSPEC::Draw_Cloak(combat, *cloak_owner, source, 2);
            ship.special_status_flag = 2;
            COMBAT1::Recalculate_Combat_Ship(world, combat, source);
        } else if (ship.special_status_flag == 4) {
            if (cloak_owner) CMBTSPEC::Draw_Cloak(combat, *cloak_owner, source, 5);
            ship.special_status_flag = 6;
        }
    }

    void Finish_Weapon_Slot(s_combat_data& ship) {
        if (ship.special_status_flag == 3) ship.special_status_flag = 2;
        if (ship.special_status_flag == 7) ship.special_status_flag = 6;
    }
}

namespace CMBTFIR2 {
    void Final_Beam_Fire(game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, int16_t missile_idx, int16_t offset_x, int16_t offset_y, bool seeking,
        bool in_nebula, const CMBTAI::s_flyer_loadout& loadout) {
        auto& defender = combat.combat_data[ship_idx];
        const auto& flyer = combat.missile[missile_idx];
        if (ship_idx == 0 || !CMBTAI::Missile_Can_Damage_Unit(defender, flyer, false, false, in_nebula, loadout)) return;

        if (!Final_Fire_Target_Eligible(flyer)) return;
        const auto saved_active = Mask_Final_Fire_Slots(defender);
        for (int16_t i = 0; i < 8 && flyer.type > WEAPON_NO_WEAPONS; ++i) {
            auto& weapon = defender.weapons[i];
            if (!Final_Fire_Slot_Enabled(saved_active[i], weapon.weapon_id, seeking) || !Is_Point_Defense_Beam(weapon)) continue;
            weapon.active = 1;
            const auto bearing = CMBTDRW1::Relative_Bearing_From_Center(defender, offset_x, offset_y, flyer.x, flyer.y);
            const auto arc_mask = CMBTDRW1::Get_Weapon_Arc(bearing);
            const auto range = CMBTAI::Range_To_XY_With_Offset(defender, flyer.x, flyer.y, offset_x, offset_y);
            if (!Source_Destroyed(defender, ship_idx) && Slot_Ready(weapon, arc_mask, WEAPON_TYPE_BEAM) &&
                CMBTFIRE::Weapon_Within_Range(combat, defender, false, weapon.weapon_id, weapon.specials, range) &&
                CMBTFIRE::Flyer_Is_Legal_For_Weapon(flyer.type, weapon.weapon_id, weapon.specials)) {
                Prepare_Weapon_Slot(world, combat, ship_idx, weapon, nullptr);
                int16_t pending_kills = 0;
                while (weapon.shots_left > 0 && !Source_Destroyed(defender, ship_idx)) {
                    pending_kills += CMBTFIRE::Fire_Flyer_Beam_Shot(world, combat, ship_idx, i,
                        missile_idx, range, loadout.ordnance);
                    if (weapon.status == 2) weapon.status = 0;
                    if (flyer.quantity <= pending_kills || flyer.type == WEAPON_NO_WEAPONS) break;
                }
                Finish_Weapon_Slot(defender);
                CMBTMIS::Apply_Flyer_Kills(world, combat, missile_idx, pending_kills);
            }
            weapon.active = -1;
        }
        Restore_Final_Fire_Slots(defender, saved_active);
    }
} // namespace CMBTFIR2

namespace CMBTFIRE {
    static void Spend_Flyer_Shot(s_combat_weapon_slot& weapon, int16_t type) {
        if (type == WEAPON_TYPE_TORPEDO) weapon.ammo = TECHDATA::weapons[weapon.weapon_id].ammo;
        else --weapon.ammo;
        weapon.shots_left = 0;
    }

    void Draw_Energy_Absorber(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t x, int16_t y) {
        int16_t lbx_entry;
        s_animation_header* seg;
        int16_t frame_count;
        int16_t off_x, off_y;
        int frame;
        int16_t width, height;

        int8_t size_class = combat_state.combat_data[ship_idx].size_class;

        lbx_entry = (int16_t)((-1 - (int)size_class) / 2) + 0x33;
        if (size_class == 4) {
            lbx_entry--;
        }

        seg = (s_animation_header*)buffer::Buffer_Reload("cmbtsfx.lbx", (int)lbx_entry, MOX::global_cache_seg);
        frame_count = animate::Get_Animation_Frame_Count(seg);
        COMBINIT::Ship_Center_Offsets(world, combat_state, ship_idx, &off_x, &off_y);

        if (ship_idx == MOX::dont_draw_ship) {
            frame = 1;
        } else {
            frame = ((int)(MOX::ship_frame / 2) + ship_idx) % (int)frame_count;
        }

        animate::Set_Animation_Frame(seg, frame);
        width = animate::Get_Width(seg);
        height = animate::Get_Height(seg);

        animate::Draw(x + off_x - (width / 2), y + off_y - (height / 2), seg);
    }

    void Draw_BHG(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t x_adj, int16_t y_adj) {
        int16_t off_x;
        int16_t off_y;
        int16_t v1;
        int16_t v2;
        int16_t w;
        int16_t h;

        COMBINIT::Ship_Center_Offsets(world, combat_state, ship_idx, &off_x, &off_y);

        s_combat_data* ship = &combat_state.combat_data[ship_idx];

        off_x += (ship->x - MOX::cur_combat_x) * 20 + x_adj;
        off_y += (ship->y - MOX::cur_combat_y) * 20 + y_adj;

        allocate::Push_Block(MOX::screen_seg);
        allocate::Allocate_Next_Block(MOX::screen_seg, 22500 /* 0x57e4 */);
        s_animation_header* h1 = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, 22500 /* 0x57e4 */);

        int32_t entry_num = (-1 - ship->size_class) / 2 + 46 /* 0x2e */;
        s_animation_header* anim = (s_animation_header*)buffer::Buffer_Reload("cmbtsfx.lbx", entry_num, MOX::global_cache_seg);

        int16_t frame = (MOX::ship_frame / 2) % 8;

        if (ship->black_hole_flag != 1) {
            frame += 8;
        }

        animate::Set_Animation_Frame(anim, frame);
        bitmap::Draw_Picture_To_Bitmap(h1, anim);

        palette::Restore_Glass_Remap_Block(MOX::bhg_remap_colors);
        bitmap::Set_Picture_Glassed(h1);

        bitmap::Get_Bitmap_Actual_Size(h1, &v1, &v2, &w, &h);
        animate::Draw(off_x - w / 2, off_y - h / 2, h1);

        allocate::Pop_Block(MOX::screen_seg);
        palette::Restore_Glass_Remap_Block(MOX::shield_remap_colors);
    }

    int16_t Fire_Ship(game::s_game& owner, int16_t source_ship_idx, int16_t sx, int16_t sy, int16_t target_ship_idx, int16_t tx, int16_t ty, int16_t flag) {
        auto& world = owner.world;
        s_beam_fx_entry beam_fx_entries[16]{};
        int16_t primary_damage_total = 0;
        int16_t secondary_damage_total = 0;
        int16_t total_hits_on_target = 0;
        int16_t beam_fx_count = 0;
        const bool ship_target = flag == TARGET_TYPE_SHIP;
        const auto bearing = ship_target ? CMBTDRW1::Relative_Bearing(world, owner.Combat(), source_ship_idx, target_ship_idx)
            : CMBTDRW1::Relative_Bearing_XY(owner.Combat(), world,
                source_ship_idx,
                owner.Combat().missile[target_ship_idx].x,
                owner.Combat().missile[target_ship_idx].y);
        const uint8_t target_arc_mask = MOX::apply_damage_to_planet == 0 ? uint8_t{WEAPON_FIRING_ARC_ALL_SECTORS}
            : CMBTDRW1::Get_Weapon_Arc(bearing);
        Pre_Weapon_Specials(owner, source_ship_idx, target_ship_idx, flag);

        const auto flush_beams = [&] {
            if (beam_fx_entries[0].weapon_id == 0) return;
            if (!ship_target) CMBTMIS::Apply_Beam_Volley_To_Missile(world, owner.Combat(), target_ship_idx, beam_fx_entries);
            if (MOX::super_fast_flag == 0) {
                BEAMS::Beam_SFX(owner, source_ship_idx, sx - MOX::cur_combat_x * 20, sy - MOX::cur_combat_y * 20,
                    target_ship_idx, tx - MOX::cur_combat_x * 20, ty - MOX::cur_combat_y * 20, beam_fx_entries, flag);
            }
        };
        const auto begin_slot = [&](int16_t type) {
            total_hits_on_target = secondary_damage_total = primary_damage_total = 0;
            if (MOX::apply_damage_to_planet != 1) return;
            const bool needs_snap = ship_target ? CMBTDRW1::Ship_Completely_On_Screen(owner.Combat(), world, target_ship_idx) == 0
                : CMBTMIS::On_Combat_Screen(tx / 20, ty / 20) == 0;
            if (needs_snap && type == WEAPON_TYPE_BEAM && MOX::super_fast_flag == 0) {
                const auto x = ship_target ? owner.Combat().combat_data[target_ship_idx].x : tx / 20;
                const auto y = ship_target ? owner.Combat().combat_data[target_ship_idx].y : ty / 20;
                COMBINIT::Snap_Center_Combat_Screen(owner, x, y);
            }
            if (beam_fx_entries[0].weapon_id != 0 && type != WEAPON_TYPE_BEAM) {
                flush_beams();
                beam_fx_count = 0;
                struct_::Clear_Structure(beam_fx_entries, sizeof(beam_fx_entries));
            }
        };
        const auto fire = [&](int16_t weapon_slot_idx, int16_t weapon_type_class) {
            auto* weapon = &owner.Combat().combat_data[source_ship_idx].weapons[weapon_slot_idx];
            bool repeat = true;
            switch (weapon_type_class) {
                case WEAPON_TYPE_BEAM: {
                    s_unit_beam_result shot{};
                    if (ship_target && source_ship_idx != 0 && target_ship_idx != 0) {
                        const s_unit_beam_geometry geometry{
                            CMBTAI::Range_To_Ship(world, owner.Combat(), source_ship_idx, target_ship_idx),
                            Facing_Shield(CMBTDRW1::Relative_Bearing(world, owner.Combat(), target_ship_idx, source_ship_idx)),
                            Facing_Shield(CMBTDRW1::Relative_Bearing(world, owner.Combat(), source_ship_idx, target_ship_idx)),
                        };
                        shot = Fire_Unit_Beam_Shot(world, owner.Combat(),
                            source_ship_idx, weapon_slot_idx, target_ship_idx, geometry,
                            MOX::ordnance_bonus, CMBTFIR2::Live_Damage_Environment());
                    } else {
                        shot.flags = Fire_Beam_Weapon(owner, source_ship_idx, target_ship_idx, weapon->weapon_id,
                            weapon->specials, flag, &shot.target_damage, &shot.target_shield_damage, &shot.source_damage);
                        if (shot.source_damage > 0) {
                            const auto arc = Facing_Shield(CMBTDRW1::Relative_Bearing(world, owner.Combat(), source_ship_idx, target_ship_idx));
                            Apply_Ship_Damage(owner, source_ship_idx, &shot.source_damage, &shot.source_shield_damage, arc,
                                0, TECHDATA::weapons[weapon->weapon_id].natural_mods, 0, 0, 0);
                        } else {
                            shot.source_damage = 0;
                        }
                        --weapon->shots_left;
                    }

                    primary_damage_total += shot.source_damage;
                    secondary_damage_total += shot.source_shield_damage;
                    auto& entry = beam_fx_entries[beam_fx_count];
                    entry.result_flags |= shot.flags & 1;
                    if ((shot.flags & 2) != 0) entry.special_flag = 1;
                    ++entry.shot_count;
                    entry.accum_hit_x += shot.target_damage;
                    entry.accum_hit_y += shot.target_shield_damage;
                    entry.specials = weapon->specials;
                    if (TECHDATA::weapons[weapon->weapon_id].natural_mods & WEAPON_NATURAL_FLAG_ENVELOPING) {
                        entry.specials |= WEAPON_MOD_FLAG_ENVELOPING;
                    }
                    entry.is_damage_entry = 0;
                    total_hits_on_target += shot.target_damage;
                    break;
                }
                case WEAPON_TYPE_MISSILE:
                case WEAPON_TYPE_TORPEDO:
                case WEAPON_TYPE_FIGHTER:
                    CMBTMIS::Fire_Missile(owner, source_ship_idx, target_ship_idx, weapon_slot_idx, flag);
                    Spend_Flyer_Shot(*weapon, weapon_type_class);
                    break;
                case WEAPON_TYPE_BOMB:
                    total_hits_on_target = Fire_Bomb(owner, source_ship_idx, target_ship_idx, weapon_slot_idx);
                    weapon->shots_left = 0;
                    --weapon->ammo;
                    break;
                case WEAPON_TYPE_SPECIAL:
                    Fire_Special_Weapon(owner, source_ship_idx, sx, sy, target_ship_idx, weapon_slot_idx, flag);
                    repeat = weapon->weapon_id != WEAPON_STASIS_FIELD && weapon->weapon_id != WEAPON_BLACK_HOLE_GENERATOR;
                    break;
            }
            COMBINIT::real_attack_flag = 1;
            return repeat;
        };
        const auto end_slot = [&](int16_t slot, int16_t type, bool fired) {
            if (!fired || MOX::apply_damage_to_planet != 1) return;
            const auto weapon_id = owner.Combat().combat_data[source_ship_idx].weapons[slot].weapon_id;
            if (type == WEAPON_TYPE_BEAM) {
                beam_fx_entries[beam_fx_count].weapon_id = weapon_id;
                if (primary_damage_total > 0 || secondary_damage_total > 0) {
                    struct_::Copy_Structure(&beam_fx_entries[beam_fx_count + 1], &beam_fx_entries[beam_fx_count], 15);
                    auto& entry = beam_fx_entries[++beam_fx_count];
                    entry.is_damage_entry = 1;
                    entry.accum_hit_x = primary_damage_total;
                    entry.special_flag = primary_damage_total > 0;
                    entry.accum_hit_y = secondary_damage_total;
                    entry.result_flags = secondary_damage_total > 0;
                    if (MOX::super_fast_flag == 0) {
                        video::Set_Page_Back();
                        CMBTDRW1::Draw_Ship_Status(owner, 14, 0x178, owner.Combat().cur_ship);
                        CMBTDRW1::Draw_Grey_Damage_Bars(owner.Combat(), world, 14, 0x178, owner.Combat().cur_ship);
                        CMBTDRW1::Draw_Crew_Level_Stars(owner, owner.Combat().cur_ship, 15, 0x17B);
                        video::Set_Page_Off();
                    }
                }
                ++beam_fx_count;
            } else if (type == WEAPON_TYPE_BOMB && MOX::super_fast_flag == 0) {
                CMBTDRW1::Draw_Bombs(owner, source_ship_idx, target_ship_idx, weapon_id, total_hits_on_target);
            }
        };

        s_firing_action_result result;
        const bool blocked = flag != TARGET_TYPE_MISSILE && CMBTMOV1::Ship_Is_In_Stasis(owner.Combat(), target_ship_idx) != 0;
        if (!blocked && (ship_target ? Is_Combat_Ship_Dead(owner.Combat(), target_ship_idx) == 0 : owner.Combat().missile[target_ship_idx].quantity > 0)) {
            auto& ship = owner.Combat().combat_data[source_ship_idx];
            for (int16_t slot = 0; slot < 8 && result.target_death == 0 && !Source_Destroyed(ship, source_ship_idx); ++slot) {
                auto& weapon = ship.weapons[slot];
                if (weapon.weapon_id == WEAPON_NO_WEAPONS) continue;
                result.last_slot_fired = false;
                const auto type = TECHDATA::weapons[weapon.weapon_id].type;
                if (!Slot_Ready(weapon, target_arc_mask, type) ||
                    !Weapon_In_Range(owner.Combat(), world, slot, source_ship_idx, target_ship_idx, flag, 0) ||
                    !Target_Is_Legal_For_Weapon(owner.Combat(), weapon.weapon_id, weapon.specials, target_ship_idx, flag)) continue;

                Prepare_Weapon_Slot(world, owner.Combat(), source_ship_idx, weapon,
                    MOX::apply_damage_to_planet == 1 && MOX::super_fast_flag == 0 ? &owner : nullptr);
                begin_slot(type);
                while (weapon.shots_left > 0 && !Source_Destroyed(ship, source_ship_idx)) {
                    const bool repeat = fire(slot, type);
                    result.last_slot_fired = true;
                    if (weapon.status == 2) weapon.status = 0;
                    if (ship_target) result.target_death = Is_Combat_Ship_Dead(owner.Combat(), target_ship_idx);
                    else {
                        const auto& missile = owner.Combat().missile[target_ship_idx];
                        const int16_t remaining = missile.quantity - total_hits_on_target;
                        result.target_death = remaining <= 0 || missile.type == 0;
                    }
                    if (result.target_death != 0 || !repeat) break;
                }
                Finish_Weapon_Slot(ship);
                end_slot(slot, type, result.last_slot_fired);
            }
        }
        flush_beams();

        int16_t src_dead = Is_Combat_Ship_Dead(owner.Combat(), source_ship_idx);
        if (src_dead > 0) {
            Destroy_Ship(owner.Combat(), owner, source_ship_idx, sx, sy, src_dead);
        }

        if (result.target_death != 0 && ship_target && owner.Combat().combat_data[target_ship_idx].unit_status == 0) {
            Destroy_Ship_By(owner, target_ship_idx, tx, ty, result.target_death, source_ship_idx);
        }

        MOX::last_ship_status = -1;
        return result.last_slot_fired;
    }

    static s_firing_action_result Fire_Unit_Weapon_Slots(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t target, uint8_t target_arc_mask, s_unit_beam_geometry geometry,
        const int16_t (&ordnance)[15], const CMBTFIR2::s_tactical_damage_environment& environment,
        const CMBTMIS::s_tactical_launch* launch, const CMBTAI::s_flyer_loadout* flyer_loadout) {
        auto& attacker = combat.combat_data[source];
        const auto& defender = combat.combat_data[target];
        if (defender.stasis_source_idx != COMBAT_SHIP_NONE || Combat_Ship_Death_Type(defender) != 0) return {};

        s_firing_action_result result;
        for (int16_t slot = 0; slot < 8 && result.target_death == 0 && !Source_Destroyed(attacker, source); ++slot) {
            auto& weapon = attacker.weapons[slot];
            if (weapon.weapon_id == WEAPON_NO_WEAPONS) continue;
            result.last_slot_fired = false;
            const auto type = TECHDATA::weapons[weapon.weapon_id].type;
            const bool supported = type == WEAPON_TYPE_BEAM || (launch &&
                (type == WEAPON_TYPE_MISSILE || type == WEAPON_TYPE_TORPEDO || type == WEAPON_TYPE_FIGHTER));
            if (!Slot_Ready(weapon, target_arc_mask, type) || !supported ||
                !Weapon_Within_Range(combat, attacker, false, weapon.weapon_id, weapon.specials, geometry.range) ||
                !Unit_Is_Legal_For_Weapon(defender, false, weapon.weapon_id)) continue;

            Prepare_Weapon_Slot(world, combat, source, weapon, nullptr);
            while (weapon.shots_left > 0 && !Source_Destroyed(attacker, source)) {
                if (type == WEAPON_TYPE_BEAM) {
                    Fire_Unit_Beam_Shot(world, combat, source, slot, target, geometry, ordnance, environment);
                } else {
                    CMBTMIS::Launch_Flyer(world, combat, source, target, slot, 0, *flyer_loadout, *launch, environment);
                    Spend_Flyer_Shot(weapon, type);
                }
                ++result.shots_fired;
                result.last_slot_fired = true;
                if (weapon.status == 2) weapon.status = 0;
                result.target_death = Combat_Ship_Death_Type(defender);
                if (result.target_death != 0) break;
            }
            Finish_Weapon_Slot(attacker);
        }
        return result;
    }

    s_firing_action_result Fire_Unit_Beams(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t target, uint8_t target_arc_mask, s_unit_beam_geometry geometry,
        const int16_t (&ordnance)[15], const CMBTFIR2::s_tactical_damage_environment& environment) {
        return Fire_Unit_Weapon_Slots(world, combat, source, target, target_arc_mask, geometry, ordnance, environment, nullptr, nullptr);
    }

    s_firing_action_result Fire_Unit_Weapons(game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, int16_t target, uint8_t target_arc_mask, s_unit_beam_geometry geometry,
        const CMBTAI::s_flyer_loadout& loadout, const CMBTFIR2::s_tactical_damage_environment& environment,
        const CMBTMIS::s_tactical_launch& launch) {
        return Fire_Unit_Weapon_Slots(world, combat, source, target, target_arc_mask, geometry, loadout.ordnance, environment, &launch, &loadout);
    }

    void Pre_Weapon_Specials(game::s_game& owner, int16_t unit_idx, int16_t target_idx, int16_t target_type) {
        int16_t range;
        int16_t special_idx;
        int16_t bit_idx;

        if (target_type != 0) {
            CMBTMIS::Missile_Type(owner.Combat(), target_idx);
            if (target_type != 0) {
                range = CMBTAI::Range_To_Missile(owner.world, owner.Combat(), unit_idx, target_idx);
            } else {
                range = CMBTAI::Range_To_Ship(owner.world, owner.Combat(), unit_idx, target_idx);
            }
        } else {
            range = CMBTAI::Range_To_Ship(owner.world, owner.Combat(), unit_idx, target_idx);
        }

        special_idx = 0;
        for (bit_idx = 0; bit_idx < 39; ++bit_idx) {
            // Check for Energy Absorber (Bit 10)
            if (bit_idx == SPECIAL_ENERGY_ABSORBER && target_type == 0 && range <= 8) {
                if (owner.Combat().combat_data[unit_idx].reflected_damage_pool > 0) {
                    if (CMBTFIRE::Special_Is_On(owner.Combat(), unit_idx, special_idx)) {
                        CMBTFIRE::Energy_Absorber_Attack(owner, unit_idx, target_idx);
                    }
                }
            }

            if (struct_::Test_Bit_Field(owner.Combat().combat_data[unit_idx].special_device_flags, bit_idx)) {
                special_idx++;
            }
        }
    }

    void Fire_Special_Weapon(game::s_game& owner, int16_t ship_idx, int16_t x, int16_t y, int16_t target_idx, int16_t weapon_slot_idx, int16_t target_type) {
        int16_t dx;
        int16_t dy;
        int16_t range;

        COMBINIT::Ship_Center_Offsets(owner.world, owner.Combat(), ship_idx, &dx, &dy);

        if (target_type == 0) {
            range = CMBTAI::Range_To_Ship(owner.world, owner.Combat(), ship_idx, target_idx);
        } else {
            range = special::Range(x + dx, y + dy, owner.Combat().missile[target_idx].x, owner.Combat().missile[target_idx].y);
            range = ((range + 19) / 20 + 2) / 3;
        }

        switch (owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].weapon_id) {
            case WEAPON_SPATIAL_COMPRESSOR:
                if (MOX::apply_damage_to_planet == 1) {
                    CMBTSPEC::Do_Spherical_SFX(owner, ship_idx, x, y, 2, owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left);
                }
                owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                break;
            case WEAPON_STASIS_FIELD:
                if (target_idx != 0 && target_type == 0) {
                    CMBTSPEC::Draw_Stasis_Beam(owner, ship_idx, target_idx);
                    Place_Ship_In_Stasis(owner.Combat(), owner.world, target_idx, ship_idx);
                    CMBTDRW1::Refresh_Combat_Screen_Full(owner);
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left--;
                }
                break;
            case WEAPON_ANTI_MISSILE_ROCKET:
                if (target_type != 0) {
                    int16_t type = owner.Combat().missile[target_idx].type;
                    if (TECHDATA::weapons[type].type == WEAPON_TYPE_MISSILE || TECHDATA::weapons[type].type == WEAPON_TYPE_FIGHTER) {
                        if (CMBTMIS::Missile_Owner(owner.Combat(), target_idx).code != owner.Combat().combat_data[ship_idx].owner.code) {
                            CMBTSPEC::Anti_Missile_Rockets(owner, ship_idx, x, y, target_idx, weapon_slot_idx, range);
                        }
                    }
                }
                break;
            case WEAPON_GYRO_DESTABILIZER:
                if (target_idx != 0 && target_type == 0) {
                    CMBTSPEC::Gyro_Destablizer(owner, ship_idx, target_idx, owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left);
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                }
                break;
            case WEAPON_PLASMA_WEB:
            case WEAPON_CAUSTIC_SLIME:
                if (target_idx != 0) {
                    CMBTSPEC::Plasma_Web(owner, ship_idx, target_idx, weapon_slot_idx);
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                } else if (MOX::apply_damage_to_planet == 0) {
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                }
                break;
            case WEAPON_PULSAR:
                if (MOX::apply_damage_to_planet == 1) {
                    CMBTSPEC::Do_Spherical_SFX(owner, ship_idx, x, y, 1, owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left);
                }
                owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                break;
            case WEAPON_BLACK_HOLE_GENERATOR: {
                s_combat_weapon_slot* weapon = &owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx];
                if (target_idx != 0 && target_type == 0 && weapon->shots_left > 0) {
                    BHG(owner, ship_idx, target_idx);
                    weapon->shots_left--;
                }
                break;
            }
            case WEAPON_STELLAR_CONVERTER:
                if (target_type == 0) {
                    CMBTSPEC::Stellar_Converter(owner, ship_idx, target_idx, owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left);
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                }
                break;
            case WEAPON_TRACTOR_BEAM: {
                const int16_t tractor_target_idx = owner.Combat().combat_data[ship_idx].special_cooldown == COMBAT_SHIP_NONE
                    ? int16_t{-1}
                    : owner.Combat().combat_data[ship_idx].special_cooldown;
                if (target_idx == 0) {
                    if (MOX::apply_damage_to_planet == 0) {
                        owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                        return;
                    }
                } else {
                    if (target_type == 0 && tractor_target_idx != target_idx && owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left > 0) {
                        CMBTSPEC::Tractor_Beam(owner, ship_idx, target_idx);
                        owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                    }
                }

                if (owner.Combat().combat_data[ship_idx].special_cooldown != COMBAT_SHIP_NONE) {
                    owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                }
                break;
            }
            case WEAPON_PLASMA_FLUX:
                if (MOX::apply_damage_to_planet == 1) {
                    CMBTSPEC::Do_Spherical_SFX(owner, ship_idx, x, y, 0, owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left);
                }
                owner.Combat().combat_data[ship_idx].weapons[weapon_slot_idx].shots_left = 0;
                break;
            default:
                break;
        }
    }

    void BHG(game::s_game& owner, int16_t source_idx, int16_t target_idx) {
        const auto& world = owner.world;
        int16_t x1, y1, x2, y2;
        int16_t frame_count;
        s_animation_header* anim_seg;
        s_animation_header* temp_bitmap;
        int32_t sound_handle;
        int16_t speed_step;
        int16_t loop_counter;

        if (MOX::apply_damage_to_planet != 0 && MOX::super_fast_flag == 0) {
            anim_seg = (s_animation_header*)buffer::Buffer_Reload("cmbtsfx.lbx", 0x2F /* 47 */, MOX::global_cache_seg);
            animate::Draw_Palette(anim_seg);
            frame_count = animate::Get_Animation_Frame_Count(anim_seg);

            COMBINIT::Ship_Center_Offsets(world, owner.Combat(), source_idx, &x1, &y1);
            x1 += (owner.Combat().combat_data[source_idx].x - MOX::cur_combat_x) * 20;
            y1 += (owner.Combat().combat_data[source_idx].y - MOX::cur_combat_y) * 20;

            COMBINIT::Ship_Center_Offsets(world, owner.Combat(), target_idx, &x2, &y2);
            x2 += (owner.Combat().combat_data[target_idx].x - MOX::cur_combat_x) * 20;
            y2 += (owner.Combat().combat_data[target_idx].y - MOX::cur_combat_y) * 20;

            y2 -= animate::Get_Height(anim_seg) / 2;

            if (MOX::speedx2_flag == 1 || MOX::net_flag != 0) {
                speed_step = 2;
            } else {
                speed_step = 1;
            }

            allocate::Push_Block(MOX::screen_seg);
            temp_bitmap = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, 50000 /* 0xC350 */);

            sound_handle = ERICNET::Mox_Play_Sound(10);
            loop_counter = 0;

            do {
                timer::Mark_Time();
                video::Set_Page_Off();

                int16_t current_frame = loop_counter % frame_count;
                loop_counter += speed_step;

                animate::Set_Animation_Frame(anim_seg, (int32_t)current_frame);
                anim_seg = (s_animation_header*)buffer::Buffer_Reload("cmbtsfx.lbx", 0x2F, MOX::global_cache_seg);
                bitmap::Draw_Picture_To_Bitmap((s_animation_header*)temp_bitmap, anim_seg);

                graphics::Set_Window(0, 0, 639 /* 0x27F */, 350 /* 0x15E */);
                video::Clip_On();
                bitmap::Draw_Bitmap_Line(x1, y1, x2, y2, temp_bitmap);
                graphics::Reset_Window();
                video::Clip_Off();

                CMBTDRW1::Draw_Main_Combat_Screen(owner);
                RUSS::Mox_Sync_Update(owner);
                timer::Release_Time(1);
            } while (loop_counter < 12);

            MOX::dont_draw_ship = -1;
            sound::Fadeout_Sound(sound_handle, 10);
            allocate::Pop_Block(MOX::screen_seg);
        }

        owner.Combat().combat_data[target_idx].black_hole_flag = 1;
        owner.Combat().combat_data[target_idx].black_hole_source_idx = (uint16_t)source_idx;
        COMBAT1::Recalculate_Combat_Ship(world, owner.Combat(), target_idx);
    }
} // namespace CMBTFIRE
