#pragma once

namespace CMBTFIR2 {
    inline bool Final_Fire_Target_Eligible(const s_missile& flyer) {
        return TECHDATA::weapons[flyer.type].type != WEAPON_TYPE_TORPEDO && flyer.quantity > 0;
    }

    inline std::array<int8_t, 8> Mask_Final_Fire_Slots(s_combat_data& ship) {
        std::array<int8_t, 8> saved_active;
        for (int16_t i = 0; i < 8; ++i) {
            saved_active[i] = ship.weapons[i].active;
            ship.weapons[i].active = -1;
        }
        return saved_active;
    }

    inline bool Final_Fire_Slot_Enabled(int8_t saved_active, int16_t weapon_id, bool seeking) {
        return saved_active != -1 || (seeking && weapon_id != WEAPON_SPATIAL_COMPRESSOR);
    }

    inline bool Is_Point_Defense_Beam(const s_combat_weapon_slot& weapon) {
        return TECHDATA::weapons[weapon.weapon_id].type == WEAPON_TYPE_BEAM &&
            (weapon.specials & WEAPON_MOD_FLAG_POINT_DEFENSE) != 0;
    }

    inline void Restore_Final_Fire_Slots(s_combat_data& ship, const std::array<int8_t, 8>& saved_active) {
        for (int16_t i = 0; i < 8; ++i) ship.weapons[i].active = saved_active[i];
    }
} // namespace CMBTFIR2
