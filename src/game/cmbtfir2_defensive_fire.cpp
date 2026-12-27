#include "pch.h"

namespace CMBTFIR2 {
    void __cdecl Defensive_Fire_Check(int16_t target_idx, int16_t target_x, int16_t target_y, int16_t dest_x, int16_t dest_y) {
        (void)dest_x;
        (void)dest_y;
        const s_defensive_fire_effects effects{
            *+[](const game::s_combat_context&, int16_t target) { return CMBTFIRE::Is_Combat_Ship_Dead(target) != 0; },
            *+[](const game::s_combat_context&, int16_t attacker, int16_t target, int16_t x, int16_t y) {
                int16_t center_x, center_y;
                COMBINIT::Ship_Center_Offsets(target, &center_x, &center_y);
                return CMBTAI::Range_To_XY_From_Corner(attacker, x + center_x, y + center_y);
            },
            *+[](const game::s_game_state&, const game::s_combat_context&, int16_t attacker, int16_t slot, int16_t target, int16_t range) {
                return CMBTAI::Expected_Weapon_Damage(attacker, slot, target, 0, range);
            },
            *+[](game::s_game_state&, game::s_combat_context& combat, int16_t attacker, int16_t target, int16_t x, int16_t y) {
                const auto& ship = combat.combat_data[attacker];
                CMBTFIRE::Fire_Ship(attacker, ship.x * 20, ship.y * 20, target, x, y, 0);
            },
        };
        Defensive_Fire_Check(game::current_state, game::current_combat, MOX::combat_init != 0,
            target_idx, target_x, target_y, effects);
    }

    void Defensive_Fire_Check(game::s_game_state& world, game::s_combat_context& combat, bool initiative,
        int16_t target_idx, int16_t target_x, int16_t target_y, const s_defensive_fire_effects& effects) {
        if (initiative && defensive_fire.initiative_enabled == 0) return;
        const auto& target = combat.combat_data[target_idx];
        if (target.special_status_flag == 4) return;

        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            if (effects.is_dead(combat, target_idx)) return;
            auto& attacker = combat.combat_data[i];
            if (attacker.owner == target.owner || !COMBAT1::Combat_Ship_Participates_In_Pass(attacker, combat.time_warp_phase_active) ||
                attacker.special_status_flag == 1 || attacker.special_status_flag == 4 || attacker.ai_range_tactic <= 0) continue;

            const auto range = std::max<int16_t>(1, effects.range(combat, i, target_idx, target_x, target_y));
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
                    effects.expected_damage(world, combat, i, slot, target_idx, range) > 0) ? 1 : -1;
            }
            effects.fire(world, combat, i, target_idx, target_x, target_y);
            attacker.ai_range_tactic = static_cast<int8_t>(Max_Defensive_Fire_Range(world, combat, i));
            for (int16_t slot = 0; slot < 8; ++slot) {
                attacker.weapons[slot].active = active_backup[slot];
            }
        }
    }
} // namespace CMBTFIR2
