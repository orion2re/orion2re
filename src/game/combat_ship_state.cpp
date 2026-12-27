#include "pch.h"

namespace COMBAT1 {
    static int16_t Maximum_Combat_Speed(const game::s_game_state& world, const s_combat_data& ship) {
        int16_t speed = (uint8_t)ship.combat_speed_base;

        if (struct_::Read_Bit_Field(
                ship.special_device_flags, SPECIAL_AUGMENTED_ENGINES) != 0) {
            speed += DESIGN::augmented_engines_speed_bonus;
        }

        if (factions::Legacy_Code(ship.owner) >= 0 && factions::Legacy_Code(ship.owner) < MAX_PLAYERS &&
            world.players.at(factions::Player(ship.owner).id).traits[TRAIT_TRANS_DIMENSIONAL] != 0) {
            speed += td_combat_speed_bonus;
        }

        return speed;
    }

    void Recalculate_Combat_Ship(int16_t ship_idx, bool tractor_applied) {
        Recalculate_Combat_Ship(game::current_state, game::current_combat, ship_idx, tractor_applied);
    }

    void Recalculate_Combat_Ship(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, bool tractor_applied) {
        if (ship_idx < 0 || ship_idx >= combat.combat_total_ship_count) return;
        Recalculate_Combat_Movement(world, combat, ship_idx, tractor_applied);
        if (interactive_combat_stats != 0) {
            CMBTFIR2::Refresh_Combat_Ratings(world, combat, ship_idx);
        }
    }

    void Recalculate_Combat_Movement(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, bool tractor_applied) {
        if (ship_idx < 0 || ship_idx >= combat.combat_total_ship_count) return;
        auto& ship = combat.combat_data[ship_idx];
        const int16_t old_speed = ship.current_speed;
        const int16_t new_speed = Calc_Current_Speed(world, combat, ship_idx);
        ship.current_speed = new_speed;

        if (interactive_combat_stats != 0) {
            ship.movement_left = Adjust_Movement_After_Speed_Change(
                old_speed,
                new_speed,
                Maximum_Combat_Speed(world, ship),
                ship.movement_left,
                &combat.movement_reserve[ship_idx]);
        } else if (non_ics_tractor_and_bhg_mode != 0 &&
            ship.movement_left > new_speed &&
            (tractor_applied || ship.black_hole_source_idx != COMBAT_SHIP_NONE)) {
            ship.movement_left = new_speed;
        }
    }

    void Update_Ordinary_Cloak(int16_t ship_idx) {
        const int8_t recloak_state = recloak_next_turn != 0 ? 2 : 3;
        if (MOX::combat_data[ship_idx].special_status_flag != recloak_state) {
            return;
        }

        const bool has_ordinary_cloak =
            COMBINIT::Does_Combat_Ship_Have_Special(
                ship_idx, SPECIAL_CLOAKING_DEVICE) != 0 ||
            COMBINIT::Does_Combat_Ship_Have_Special(
                ship_idx, SPECIAL_PHASING_CLOAK) != 0 ||
            (CMBTFIR2::combat_bonus.stealth_field_beam_defense != 0 &&
                COMBINIT::Does_Combat_Ship_Have_Special(
                    ship_idx, SPECIAL_STEALTH_FIELD) != 0);
        if (!has_ordinary_cloak) {
            return;
        }

        CMBTSPEC::Draw_Cloak(ship_idx, 1);
        MOX::combat_data[ship_idx].special_status_flag = 1;
    }

    void __cdecl Update_Phasing_Cloak_Timers(bool time_warp_only) {
        Update_Phasing_Cloak_Timers(game::current_combat, time_warp_only, [](int16_t idx) {
            CMBTSPEC::Draw_Cloak(idx, 5);
            CMBTSPEC::Draw_Cloak(idx, 1);
        });
    }

    void Update_Phasing_Cloak_Timers(game::s_combat_context& combat, bool time_warp_only, void (*draw_cloak)(int16_t)) {
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            auto* ship = &combat.combat_data[i];
            if (!Combat_Ship_Participates_In_Pass(*ship, time_warp_only) || ship->special_status_flag != 4 ||
                !COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_PHASING_CLOAK)) {
                continue;
            }

            if (ship->special_status_timer > 0) {
                ship->special_status_timer--;
            }

            if (ship->special_status_timer == 0) {
                if (draw_cloak) draw_cloak(i);
                ship->special_status_flag = 1;
            }
        }
    }

    void __cdecl Init_Ship_For_Start_Of_Turn(int16_t ship_idx) {
        Init_Ship_For_Start_Of_Turn(game::current_state, game::current_combat, ship_idx);
    }

    void Init_Ship_For_Start_Of_Turn(const game::s_game_state& world, game::s_combat_context& combat, int16_t ship_idx) {
        auto* ship = &combat.combat_data[ship_idx];
        constexpr uint8_t capturing_flag = 1 << 4;
        ship->combat_status_flags &= capturing_flag;
        ship->field42_0x49 = 0;

        if (ship->is_captured == 1) {
            ship->movement_left = 0;
            ship->special_status_flag = 2;
            for (int i = 0; i < 8; ++i) {
                ship->weapons[i].shots_left = 0;
                ship->weapons[i].status = 0;
            }
            ship->ai_range_tactic =
                (int8_t)CMBTFIR2::Max_Defensive_Fire_Range(world, combat, ship_idx);
            return;
        }

        int16_t stasis_count = Get_Number_Of_Ships_In_Stasis(combat, ship_idx);
        int16_t speed = Calc_Current_Speed(world, combat, ship_idx);
        ship->current_speed = speed;
        ship->movement_left = speed;
        combat.movement_reserve[ship_idx] = Maximum_Combat_Speed(world, *ship) - speed;

        if (ship->special_status_flag < 4 &&
            ship->special_status_timer != 0 &&
            COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_PHASING_CLOAK)) {
            ship->special_status_flag = 6;
        }
        if (ship->special_status_flag == 2) {
            ship->special_status_flag = 3;
        }
        if (ship->special_status_flag == 6) {
            ship->special_status_flag = 7;
        }

        for (int i = 0; i < 8; ++i) {
            s_combat_weapon_slot* slot = &ship->weapons[i];
            uint8_t count = slot->count;

            if (slot->weapon_id == WEAPON_STASIS_FIELD) {
                if ((int16_t)count < stasis_count) {
                    slot->shots_left = 0;
                    stasis_count -= (int16_t)count;
                } else {
                    slot->shots_left = (uint8_t)((int16_t)count - stasis_count);
                    stasis_count = 0;
                }
            } else {
                slot->shots_left = count;
            }

            if (slot->active != -1) {
                slot->active = 1;
            }

            if (COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_HYPER_X_CAPACITORS)) {
                if (TECHDATA::weapons[slot->weapon_id].type == WEAPON_TYPE_BEAM && slot->status != 1) {
                    slot->status = 2;
                }
            }

            if (COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_FAST_MISSILE_RACKS)) {
                if (TECHDATA::weapons[slot->weapon_id].type == WEAPON_TYPE_MISSILE && slot->status != 1) {
                    slot->status = 2;
                }
            }

            if (slot->weapon_id > 0 && TECHDATA::weapons[slot->weapon_id].type == WEAPON_TYPE_TORPEDO) {
                if (slot->ammo > 0) {
                    slot->ammo--;
                }
            }
        }

        if (continuous_bhg != 0) {
            int16_t active_target_count = 0;
            for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
                if (combat.combat_data[i].black_hole_source_idx == ship_idx) {
                    active_target_count++;
                }
            }

            for (int i = 0; i < 8 && active_target_count > 0; ++i) {
                s_combat_weapon_slot* slot = &ship->weapons[i];
                if (slot->weapon_id != WEAPON_BLACK_HOLE_GENERATOR) {
                    continue;
                }

                int16_t committed_shots = slot->shots_left;
                if (committed_shots > active_target_count) {
                    committed_shots = active_target_count;
                }
                slot->shots_left -= (uint8_t)committed_shots;
                active_target_count -= committed_shots;
            }
        }
        ship->ai_range_tactic =
            (int8_t)CMBTFIR2::Max_Defensive_Fire_Range(world, combat, ship_idx);
    }

    void __cdecl Remove_Continuing_Effect_Specials(int16_t source_idx) {
        Clear_Continuing_Effect_Links(game::current_combat, source_idx);
        Refresh_After_Continuing_Effect_Removal();
    }

    void Clear_Continuing_Effect_Links(game::s_combat_context& combat, int16_t source_idx) {
        if (source_idx >= 0 && source_idx < combat.combat_total_ship_count) {
            combat.combat_data[source_idx].special_cooldown = COMBAT_SHIP_NONE;
        }

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            auto& ship = combat.combat_data[i];
            if (ship.stasis_source_idx == source_idx) {
                ship.stasis_source_idx = COMBAT_SHIP_NONE;
            }

            if (ship.black_hole_source_idx == source_idx) {
                ship.black_hole_flag = 0;
                ship.black_hole_source_idx = COMBAT_SHIP_NONE;
            }

            if (ship.special_cooldown == source_idx) {
                ship.special_cooldown = COMBAT_SHIP_NONE;
            }
        }
    }

    void Refresh_After_Continuing_Effect_Removal() {
        Refresh_After_Continuing_Effect_Removal(game::current_state, game::current_combat, MOX::ordnance_bonus);
    }

    void Refresh_After_Continuing_Effect_Removal(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t (&ordnance)[15]) {
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            Recalculate_Combat_Ship(world, combat, i);
        }
        if (interactive_combat_stats != 0) {
            CMBTFIR2::Set_Combat_Ordnance_Values(world, combat, ordnance);
        }
    }

    void Complete_Tactical_Retreat(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, int16_t (&ordnance)[15]) {
        auto& ship = combat.combat_data[ship_idx];
        ship.unit_status = 5;
        ship.is_retreating = 2;
        CMBTFIRE::Retarget_Missiles_Aimed_At(world, combat, ship_idx);
        Clear_Continuing_Effect_Links(combat, ship_idx);
        Refresh_After_Continuing_Effect_Removal(world, combat, ordnance);
    }

} // namespace COMBAT1
