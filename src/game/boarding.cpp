#include "pch.h"

#include "game/boarding.h"

namespace BOARDING {
    int16_t Captured_Marine_Count(game::s_combat_context& combat_state, const s_combat_data& target, int16_t surviving_marines) {
        if (kill_excess_marines_after_capture == 0) {
            return surviving_marines;
        }

        int16_t hull_class = target.size_class;
        if (COMBINIT::Is_Combat_Satellite(combat_state, &target)) {
            hull_class = COMBINIT::Combat_Satellite_Hull_Class(&target);
        }

        int32_t capacity = TECHDATA::hull_data[hull_class].marines;
        if (struct_::Read_Bit_Field(
                target.special_device_flags, SPECIAL_TROOP_PODS) &&
            !struct_::Read_Bit_Field(
                target.special_device_damage_flags, SPECIAL_TROOP_PODS)) {
            capacity *= 2;
        }

        return surviving_marines > capacity
            ? (int16_t)capacity
            : surviving_marines;
    }

    e_boarding_filter Filter_Boarding(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t attacker_idx, int16_t target_idx) {
        const s_combat_data& attacker = combat.combat_data[attacker_idx];
        const s_combat_data& target = combat.combat_data[target_idx];

        if (target.stasis_source_idx != COMBAT_SHIP_NONE) {
            return e_boarding_filter::target_in_stasis;
        }

        const int16_t range =
            CMBTAI::Range_To_Ship_Squares(world, combat, attacker_idx, target_idx);
        const bool normal_ok =
            range <= board_range.normal &&
            COMBAT1::Calc_Current_Speed(world, combat, target_idx) == 0;
        const bool transporters_ok =
            range <= board_range.transporters &&
            COMBINIT::Has_Operational_Combat_Special(attacker, SPECIAL_TRANSPORTERS) &&
            !COMBINIT::Has_Operational_Combat_Special(target, SPECIAL_HARD_SHIELDS) &&
            target.shield_arc_current[CMBTFIRE::Facing_Shield(
                CMBTDRW1::Relative_Bearing(world, combat, target_idx, attacker_idx))] == 0;

        if (!normal_ok && transporters_ok &&
            boarding.damper_survival_divisor == 0 &&
            COMBINIT::Has_Operational_Combat_Special(target, SPECIAL_DAMPER_FIELD)) {
            return e_boarding_filter::transporter_blocked_by_damper;
        }
        if (!normal_ok && !transporters_ok) {
            return e_boarding_filter::allowed;
        }
        if (board_in_black_hole == 0) {
            if (target.black_hole_source_idx != COMBAT_SHIP_NONE) {
                return e_boarding_filter::target_in_black_hole;
            }
            if (attacker.black_hole_source_idx != COMBAT_SHIP_NONE) {
                return e_boarding_filter::attacker_in_black_hole;
            }
        }
        if (target.special_status_flag == 4) {
            return e_boarding_filter::target_phased_out;
        }
        return e_boarding_filter::allowed;
    }
} // namespace BOARDING
