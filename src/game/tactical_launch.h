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

    template<class Advance, class Present, class Retarget, class Resolve>
    void Run_Launch_Flight(game::s_combat_context& combat, int16_t index, int16_t original_target,
        int16_t targets_flyer, int16_t limit, Advance advance, Present present, Retarget retarget, Resolve resolve) {
        constexpr int16_t step = 3;
        int16_t frame = 0;
        for (int16_t distance = 0; distance < limit; distance += step) {
            bool hit = advance(step << 2) != 0;
            present(++frame, hit);
            const bool lost_target = targets_flyer == 1
                ? combat.missile[original_target].quantity <= 0
                : combat.combat_data[combat.missile[index].target_unit_idx].unit_status != 0;
            if (lost_target) {
                hit = false;
                retarget();
            }
            if (hit) {
                resolve();
                break;
            }
        }
    }
} // namespace CMBTMIS
