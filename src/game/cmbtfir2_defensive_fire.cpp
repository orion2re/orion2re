#include "pch.h"

namespace CMBTFIR2 {
    void Defensive_Fire_Check(game::s_game& owner, int16_t target_idx, int16_t target_x, int16_t target_y, int16_t dest_x, int16_t dest_y) {
        auto& world = owner.world;
        (void)dest_x;
        (void)dest_y;
        auto& combat = owner.Combat();
        if (MOX::combat_init != 0 && defensive_fire.initiative_enabled == 0) return;
        const auto& target = combat.combat_data[target_idx];
        if (target.special_status_flag == 4) return;

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            if (CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), target_idx) != 0) return;
            auto& attacker = combat.combat_data[i];
            if (attacker.owner == target.owner || !COMBAT1::Combat_Ship_Participates_In_Pass(attacker, combat.time_warp_phase_active) ||
                attacker.special_status_flag == 1 || attacker.special_status_flag == 4 || attacker.ai_range_tactic <= 0) continue;

            int16_t center_x, center_y;
            COMBINIT::Ship_Center_Offsets(world, combat, target_idx, &center_x, &center_y);
            const auto range = std::max<int16_t>(1,
                CMBTAI::Range_To_XY_From_Corner(owner.Combat(), i, target_x + center_x, target_y + center_y));
            if (range > defensive_fire.maximum_range || (defensive_fire.alternate_enabled != 0 && range > 8)) continue;
            const auto effective_range = combat.combat_turn == 0
                ? std::max<int>(1, attacker.ai_range_tactic / 3) : attacker.ai_range_tactic;
            const int16_t threshold = defensive_fire.alternate_enabled != 0
                ? defensive_fire.alternate_chance[range - 1]
                : static_cast<int16_t>(100 * (9 - range) / (((-2 - effective_range) / 3) + 9));
            if (static_cast<int>(game_random::Random(world, 100)) > threshold) continue;

            int8_t active_backup[8];
            for (int16_t slot = 0; slot < 8; ++slot) {
                auto& weapon = attacker.weapons[slot];
                active_backup[slot] = weapon.active;
                weapon.active = (TECHDATA::weapons[weapon.weapon_id].type == WEAPON_TYPE_BEAM &&
                    active_backup[slot] != -1 && (weapon.specials & 6) == 0 &&
                    CMBTAI::Expected_Weapon_Damage(owner.Combat(), owner.world, i, slot, target_idx, 0, range) > 0) ? 1 : -1;
            }
            CMBTFIRE::Fire_Ship(owner, i, attacker.x * 20, attacker.y * 20, target_idx, target_x, target_y, TARGET_TYPE_SHIP);
            attacker.ai_range_tactic = static_cast<int8_t>(Max_Defensive_Fire_Range(world, combat, i));
            for (int16_t slot = 0; slot < 8; ++slot) {
                attacker.weapons[slot].active = active_backup[slot];
            }
        }
    }
} // namespace CMBTFIR2
