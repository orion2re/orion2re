#include "pch.h"

namespace COMBAT1 {
    static bool Functional(const s_combat_data& ship) {
        return ship.unit_status == 0 && ship.is_captured == 0 && ship.stasis_source_idx == COMBAT_SHIP_NONE;
    }

    int16_t __cdecl Combat_Ship_Is_Functional(game::s_combat_context& combat_state, int16_t ship_idx) {
        return Functional(combat_state.combat_data[ship_idx]);
    }

    bool Combat_Ship_Participates_In_Pass(game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp_only) {
        return Combat_Ship_Participates_In_Pass(combat_state.combat_data[ship_idx], time_warp_only);
    }

    bool Combat_Ship_Participates_In_Pass(const s_combat_data& ship, bool time_warp_only) {
        return Functional(ship) && (!time_warp_only || COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_TIME_WARP_FACILITATOR));
    }

    bool Combat_Ship_Participates_In_Turn_Order(
        game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp_only) {
        return Combat_Ship_Participates_In_Turn_Order(combat_state.combat_data[ship_idx], MOX::combat_init != 0, time_warp_only);
    }

    bool Combat_Ship_Participates_In_Turn_Order(const s_combat_data& ship, bool initiative, bool time_warp_only) {
        return ship.unit_status == 0 && ship.is_captured == 0 &&
            (initiative || ship.stasis_source_idx == COMBAT_SHIP_NONE) &&
            (!time_warp_only || COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_TIME_WARP_FACILITATOR));
    }

    int16_t Calc_Current_Speed(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship_idx) {
        const auto& ship = combat.combat_data[ship_idx];
        int16_t speed = 0;

        if ((ship.ship_id == game::NO_SHIP && ship.ftl_type == DRIVE_NO_DRIVE) ||
            ship.black_hole_source_idx != COMBAT_SHIP_NONE) {
            speed = 0;
        } else {
            int combat_speed = (uint8_t)ship.combat_speed_base;

            if (COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_AUGMENTED_ENGINES)) {
                combat_speed += DESIGN::augmented_engines_speed_bonus;
            }

            int owner = ship.owner.code;

            if (ship.ftl_type != DRIVE_NO_DRIVE) {
                int current_hits = ship.drive_current_hits;
                int max_hits = ship.drive_max_hits;

                // SELF DESTRUCT marks the ship as having a drive while it blows up (combat1.cpp sets
                // ftl_type to 1); a battlestation has no drive hits, so there is no speed to scale.
                if (max_hits <= 0) {
                    speed = 0;
                } else if (owner <= 9) {
                    int half_max = max_hits / 2;
                    int range = max_hits - half_max;
                    speed = (int16_t)(((current_hits - half_max) * combat_speed) / range);
                } else {
                    speed = (int16_t)((current_hits * combat_speed) / max_hits);
                }
            }

            if (speed < 0) {
                speed = 0;
            }

            if (owner >= 0 && owner < MAX_PLAYERS && world.players[owner].traits[TRAIT_TRANS_DIMENSIONAL] != 0) {
                speed += td_combat_speed_bonus;
            }

            if (speed > 0) {
                uint32_t tractor_beams = 0;
                for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
                    const auto& source = combat.combat_data[i];
                    if (source.special_cooldown == ship_idx && Functional(source)) {
                        for (const auto& weapon : source.weapons) {
                            if (weapon.weapon_id == WEAPON_TRACTOR_BEAM) {
                                tractor_beams += (uint8_t)weapon.count;
                            }
                        }
                    }
                }

                const int8_t size_class = ship.size_class;
                int16_t tractors_to_stop = size_class + 1;
                if (size_class >= 0 && size_class < SHIP_SIZE_COUNT) {
                    tractors_to_stop = COMBAT1::tractors_to_stop[(uint8_t)size_class];
                }

                if (tractors_to_stop <= 0 ||
                    tractor_beams >= (uint32_t)tractors_to_stop) {
                    speed = 0;
                } else {
                    speed -= (int16_t)(((uint32_t)speed * tractor_beams) /
                        (uint32_t)tractors_to_stop);
                    if (speed < 1) {
                        speed = 1;
                    }
                }
            }
        }

        return speed;
    }

    int16_t __cdecl Get_Number_Of_Ships_In_Stasis(game::s_combat_context& combat_state, int16_t source_ship_idx) {
        return Get_Number_Of_Ships_In_Stasis(static_cast<const game::s_combat_context&>(combat_state), source_ship_idx);
    }

    int16_t Get_Number_Of_Ships_In_Stasis(const game::s_combat_context& combat, int16_t source_ship_idx) {
        int16_t count = 0;

        for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
            if (source_ship_idx >= 0 && combat.combat_data[i].stasis_source_idx == source_ship_idx) {
                count++;
            }
        }

        return count;
    }

    int16_t __cdecl Enemy_Dissipator_Exists(game::s_combat_context& combat_state, game::owner_slot owner) {
        return Enemy_Dissipator_Exists(static_cast<const game::s_combat_context&>(combat_state), owner);
    }

    bool Enemy_Dissipator_Exists(const game::s_combat_context& combat, game::owner_slot owner) {
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if (ship.owner != owner && Functional(ship) && COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_WARP_DISSIPATOR)) return true;
        }

        return false;
    }

    bool Prepare_Pending_Retreat(game::s_combat_context& combat, int16_t ship_idx, game::owner_slot active_owner,
        bool initiative, bool time_warp_only) {
        auto& ship = combat.combat_data[ship_idx];
        if (!Combat_Ship_Participates_In_Pass(ship, time_warp_only) ||
            (!initiative && ship.owner != active_owner) || ship.is_retreating != 1) return false;
        if (ship.current_speed <= 0 || Enemy_Dissipator_Exists(combat, ship.owner)) {
            ship.is_retreating = 0;
            return false;
        }
        return true;
    }

    bool __cdecl Weapon_Is_On(game::s_combat_context& combat_state, int16_t ship_idx, int16_t weapon_idx) {
        return combat_state.combat_data[ship_idx].weapons[weapon_idx].active == 1;
    }
} // namespace COMBAT1
