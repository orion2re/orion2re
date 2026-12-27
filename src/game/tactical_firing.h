#pragma once

namespace CMBTFIRE {
    template<class Eligible, class ShowCloak, class BeginSlot, class Fire, class Probe, class EndSlot>
    s_firing_action_result Run_Weapon_Slots(const game::s_game_state& world, game::s_combat_context& combat,
        int16_t source, uint8_t arc_mask, Eligible eligible, ShowCloak show_cloak, BeginSlot begin_slot,
        Fire fire, Probe probe_target, EndSlot end_slot) {
        auto& ship = combat.combat_data[source];
        const auto source_dead = [&] { return source != 0 && Combat_Ship_Death_Type(ship) != 0; };
        s_firing_action_result result;
        for (int16_t slot = 0; slot < 8; ++slot) {
            if (result.target_death != 0 || source_dead()) break;
            auto& weapon = ship.weapons[slot];
            if (weapon.weapon_id == WEAPON_NO_WEAPONS) continue;
            result.last_slot_fired = false;

            const int16_t type = TECHDATA::weapons[weapon.weapon_id].type;
            if (weapon.active != 1 || (arc_mask & weapon.arc) == 0 ||
                (type == WEAPON_TYPE_TORPEDO ? weapon.ammo != 0 : weapon.ammo == 0) ||
                !eligible(slot, type)) continue;

            if (weapon.shots_left == 0 && weapon.status == 1) {
                weapon.shots_left = weapon.count;
                weapon.status = 0;
            }
            if (ship.special_status_flag == 1) {
                show_cloak(2);
                ship.special_status_flag = 2;
                COMBAT1::Recalculate_Combat_Ship(world, combat, source);
            } else if (ship.special_status_flag == 4) {
                show_cloak(5);
                ship.special_status_flag = 6;
            }

            begin_slot(type);
            while (weapon.shots_left > 0 && !source_dead()) {
                const bool repeat = fire(slot, type);
                ++result.shots_fired;
                result.last_slot_fired = true;
                if (weapon.status == 2) weapon.status = 0;
                result.target_death = probe_target();
                if (result.target_death != 0 || !repeat) break;
            }

            if (ship.special_status_flag == 3) ship.special_status_flag = 2;
            if (ship.special_status_flag == 7) ship.special_status_flag = 6;
            end_slot(slot, type, result.last_slot_fired);
        }
        return result;
    }
} // namespace CMBTFIRE
