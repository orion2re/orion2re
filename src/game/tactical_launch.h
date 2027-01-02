#pragma once

namespace CMBTMIS {
    inline int16_t Prepare_Launch_Flight(s_missile& flyer) {
        if ((flyer.type == WEAPON_PROTON_TORPEDO && proton_torpedo_apply_speed_base == 0) ||
            flyer.type == WEAPON_DRAGON_BREATH) {
            flyer.travel_dist = 10000;
            return 10000;
        }
        return 8;
    }

    inline constexpr int16_t LAUNCH_STEP = 3;

    inline bool Launch_Target_Lost(const game::s_combat_context& combat, int16_t index,
        int16_t original_target, int16_t targets_flyer) {
        return targets_flyer == 1
            ? combat.missile[original_target].quantity <= 0
            : combat.combat_data[combat.missile[index].target_unit_idx].unit_status != 0;
    }
} // namespace CMBTMIS
