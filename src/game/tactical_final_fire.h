#pragma once

namespace CMBTFIR2 {
    template<class Fire>
    void Run_Final_Fire(game::s_combat_context& combat, int16_t ship_idx,
        int16_t missile_idx, bool seeking, Fire fire) {
        const auto& flyer = combat.missile[missile_idx];
        if (TECHDATA::weapons[flyer.type].type == WEAPON_TYPE_TORPEDO || flyer.quantity <= 0) return;

        auto& ship = combat.combat_data[ship_idx];
        int8_t saved_active[8];
        for (int16_t i = 0; i < 8; ++i) {
            saved_active[i] = ship.weapons[i].active;
            ship.weapons[i].active = -1;
        }
        for (int16_t i = 0; i < 8 && flyer.type > WEAPON_NO_WEAPONS; ++i) {
            auto& weapon = ship.weapons[i];
            const int16_t id = weapon.weapon_id;
            if (saved_active[i] == -1 && (!seeking || id == WEAPON_SPATIAL_COMPRESSOR)) continue;
            const bool beam = TECHDATA::weapons[id].type == WEAPON_TYPE_BEAM &&
                (weapon.specials & WEAPON_MOD_FLAG_POINT_DEFENSE) != 0;
            weapon.active = 1;
            if (beam || id == WEAPON_SPATIAL_COMPRESSOR || id == WEAPON_ANTI_MISSILE_ROCKET) fire(beam);
            weapon.active = -1;
        }
        for (int16_t i = 0; i < 8; ++i) ship.weapons[i].active = saved_active[i];
    }
} // namespace CMBTFIR2
