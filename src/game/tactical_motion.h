#pragma once

#include <algorithm>

#include "cmbtmov1_geometry.h"
#include "combat_context.h"

namespace CMBTMOV1 {
    inline int16_t Rotation_Step(int16_t from, int16_t to) {
        const int diff = from - to;
        return diff < 0 ? (diff < -8 ? -1 : 1) : (diff > 8 ? 1 : -1);
    }

    // Move all direct pursuers before drawing or resolving a hit. Resolution
    // can retarget later flyers, so recheck their target in the second pass.
    template<class Present>
    void Advance_Live_Motion_Pursuers(int16_t unit, int16_t x, int16_t y,
        int16_t ship_step, bool advance, Present present) {
        auto& combat = game::current_combat;
        int16_t hits[MAX_COMBAT_FLYERS];
        int count = 0;
        const auto& ship = combat.combat_data[unit];
        if (advance) {
            for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                const auto& flyer = combat.missile[i];
                if (!CMBTMIS::Missile_Targets_Ship(&flyer, unit)) continue;
                // Keep the full 16-bit step when passing it to missile motion.
                const int16_t speed = ship.current_speed == 0 ? 5 :
                    std::max<int16_t>(2, flyer.speed * ship_step / ship.current_speed);
                if (CMBTMIS::Move_Missile(i, x, y, speed)) hits[count++] = i;
            }
        }
        present();
        for (int n = 0; n < count && ship.unit_status == 0; ++n) {
            const auto i = hits[n];
            if (combat.missile[i].target_unit_idx == unit) CMBTMIS::Resolve_Missile(i, x, y);
        }
    }

    template<class Begin, class Present>
    void Rotate_Live_Unit(int16_t unit, int16_t facing,
        int16_t center_x, int16_t center_y, Begin begin, Present present) {
        auto& combat = game::current_combat;
        auto& ship = combat.combat_data[unit];
        int16_t current = ship.facing_dir;
        const auto step = Rotation_Step(current, facing);
        while (ship.facing_dir != facing && ship.unit_status == 0) {
            begin();
            current = (current + step + 16) % 16;
            ship.facing_dir = static_cast<int8_t>(current);
            Advance_Live_Motion_Pursuers(unit, center_x, center_y, 5,
                !COMBINIT::Has_Operational_Combat_Special(ship, SPECIAL_INERTIAL_NULLIFIER), present);
            if (CMBTFIRE::Is_Combat_Ship_Dead(unit) == 0) {
                const int16_t x = ship.x * 20, y = ship.y * 20;
                CMBTFIR2::Defensive_Fire_Check(unit, x, y, x, y);
            }
        }
    }

    template<class Present>
    void Translate_Live_Unit(int16_t unit,
        int16_t start_x, int16_t start_y, int16_t end_x, int16_t end_y,
        int16_t center_x, int16_t center_y, Present present) {
        auto& combat = game::current_combat;
        auto& ship = combat.combat_data[unit];
        int16_t x = start_x, y = start_y;
        int16_t step = 0;
        constexpr int16_t step_pixels = 2; // Rendering may skip frames; the rules never skip steps.
        while (x != end_x || y != end_y) {
            if (CMBTFIRE::Is_Combat_Ship_Dead(unit) != 0) break;
            special::Absolute_Interpolate_Line(&x, &y, start_x, start_y, end_x, end_y, step_pixels);
            ship.x = x / 20;
            ship.y = y / 20;
            ++step;
            Advance_Live_Motion_Pursuers(unit, x + center_x, y + center_y, step_pixels, true, [&] {
                present(x, y, step, x == end_x && y == end_y);
            });
            if (CMBTFIRE::Is_Combat_Ship_Dead(unit) == 0 && ship.special_status_flag != 4 && (step - 1) % 3 == 0) {
                CMBTFIR2::Defensive_Fire_Check(unit, x, y, end_x, end_y);
            }
        }
    }
}
