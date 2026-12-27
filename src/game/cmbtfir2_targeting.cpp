#include "pch.h"

namespace CMBTFIR2 {
    int32_t __cdecl Total_Internal_Space(int16_t ship_idx) {
        return Total_Internal_Space(MOX::combat_data[ship_idx]);
    }

    int32_t Total_Internal_Space(const s_combat_data& unit) {
        const auto* ship = &unit;

        int32_t engine_space = ship->drive_current_hits == 1 ? 1 : ship->drive_current_hits / 2;
        int32_t total = engine_space + ship->computer_current_hits;

        for (int i = 0; i < 8; ++i) {
            total += ship->weapon_hits[i];
        }

        for (int i = 0; i < 8; ++i) {
            total += ship->special_hits[i];
        }

        total += ship->shield_current_hits;

        return total;
    }

    void __cdecl Select_Internal(int16_t ship_idx, int16_t* hit_type, int16_t* target_idx, int16_t heavy_hit, int16_t direct_hit, int16_t armor_piercing, int16_t internal_only) {
        Select_Internal(game::current_state, MOX::combat_data[ship_idx], hit_type, target_idx,
            heavy_hit, direct_hit, armor_piercing, internal_only);
    }

    void Select_Internal(game::s_game_state& world, const s_combat_data& ship, int16_t* hit_type,
        int16_t* target_idx, int16_t heavy_hit, int16_t direct_hit, int16_t armor_piercing, int16_t internal_only) {
        int16_t random_roll;
        int16_t internal_chance;
        int32_t total_internal_space;
        uint16_t weights[19];
        int16_t choice;
        bool found;

        random_roll = (int16_t)game_random::Random(world, 100);
        *hit_type = -1;

        if (internal_only != 0) {
            *hit_type = 5;
            return;
        }

        if (armor_piercing == 0 && ship.armor_remaining > 0 && direct_hit == 0) {
            *hit_type = 7;
            return;
        }

        total_internal_space = Total_Internal_Space(ship);
        internal_chance = 100;

        if (direct_hit == 0) {
            internal_chance = (total_internal_space * 100) /
                ((ship.structure_max - ship.structure_damage) + total_internal_space);
        }

        if (factions::Legacy_Code(ship.owner) > 9 && internal_chance > 25) {
            internal_chance = 25;
        }

        if (internal_chance < random_roll) {
            *hit_type = 0;
        } else {
            memset(weights, 0, sizeof(weights));

            weights[0] = ship.drive_current_hits;
            weights[1] = ship.computer_current_hits;

            for (int16_t i = 0; i < 8; ++i) {
                if (heavy_hit != 0) {
                    weights[i + 2] = ship.weapon_hits[i] * 3;
                } else {
                    weights[i + 2] = ship.weapon_hits[i];
                }
            }

            for (int16_t i = 0; i < 8; ++i) {
                weights[i + 10] = ship.special_hits[i];
            }

            weights[18] = ship.shield_current_hits;
            if (heavy_hit != 0) {
                weights[18] *= 3;
            }

            const auto picked = RUSS::Choose_Weighted_Index_U16(world, weights, 19);
            choice = picked ? static_cast<int16_t>(*picked) : -1;

            if (choice == 0) {
                *hit_type = 5;
                return;
            }

            if (choice == 1) {
                *hit_type = 8;
                return;
            }

            found = false;
            for (int16_t i = 0; i < 8; ++i) {
                if (i - choice == -2) {
                    found = true;
                    *hit_type = 3;
                    *target_idx = i;
                    break;
                }
            }

            if (!found) {
                for (int16_t i = 0; i < 8; ++i) {
                    if (i - choice == -10) {
                        found = true;
                        *hit_type = 9;
                        *target_idx = i;
                        break;
                    }
                }
            }

            if (choice == 18) {
                *hit_type = 2;
                return;
            }
        }
    }
} // namespace CMBTFIR2
