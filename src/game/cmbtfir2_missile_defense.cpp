#include "pch.h"
#include "tactical_final_fire.h"

namespace CMBTFIR2 {
    namespace {
        uint32_t artemis_random_seed;
        bool has_artemis_random_seed;
    }

    void Save_Artemis_Random_Seed(uint32_t seed) {
        artemis_random_seed = seed;
        has_artemis_random_seed = true;
    }

    bool Apply_Strategic_Artemis_Net(game::s_game_state& world, game::s_combat_context& battle) {
        bool destroyed_all = true;
        for (int16_t i = 1; i < battle.combat_total_ship_count; ++i) {
            auto& ship = battle.qcombat_data[i];
            if (artemis_system_net.trigger_chance[ship.size] < game_random::Random(world, 100)) {
                destroyed_all = false;
                continue;
            }
            const auto damage = static_cast<int16_t>(game_random::Random(world, 201) + 74);
            const auto shield = ship.shield_id;
            ship.shield_id = SHIELD_NO_SHIELD;
            COMBAT::Apply_Damage_To_Qship(ship, damage);
            ship.shield_id = shield;
            if (ship.status != 1) {
                destroyed_all = false;
            } else {
                ship.status = 2;
                --battle.combat_attacker_count;
            }
        }
        return destroyed_all;
    }

    bool Apply_Combat_Artemis_Net(game::s_game& owner, char strategic) {
        auto& world = owner.world;
        if (has_artemis_random_seed && (MOX::game_type == 2 || MOX::game_type == 3)) {
            world.random_seed = artemis_random_seed;
        }
        if (strategic != 0) return Apply_Strategic_Artemis_Net(world, game::current_combat);

        int16_t ship_idx = 1;
        bool is_active = true;

        if (ship_idx < MOX::combat_total_ship_count) {
            do {
                const auto size_class = MOX::combat_data[ship_idx].size_class;

                int16_t chance = artemis_system_net.trigger_chance[size_class];
                int32_t roll = game_random::Random(world, 100);

                if (chance < roll) {
                    is_active = false;
                } else {
                    // Tactical combat
                    for (int i = 0; i < 4; ++i) {
                        MOX::combat_data[ship_idx].shield_arc_current[i] = 0;
                    }

                    int32_t total_damage =
                        game_random::Random(world, artemis_system_net.random_total_damage) +
                        artemis_system_net.minimum_total_damage;

                    while (total_damage > 0 && !CMBTFIRE::Is_Combat_Ship_Dead(ship_idx)) {
                        int16_t damage = artemis_system_net.single_hit_damage;
                        int16_t sys_damage = 0;
                        CMBTFIRE::Apply_Ship_Damage(owner,
                            ship_idx, &damage, &sys_damage, 0, 0, artemis_system_net.inherent_modifications, 0, 0, 0);
                        total_damage -= artemis_system_net.counter;
                    }

                    if (!CMBTFIRE::Is_Combat_Ship_Dead(ship_idx)) {
                        is_active = false;
                        int16_t shield_max = COMBINIT::Calc_Combat_Shield_Max(ship_idx);
                        for (int i = 0; i < 4; ++i) {
                            MOX::combat_data[ship_idx].shield_arc_current[i] = shield_max;
                        }
                    } else {
                        MOX::combat_data[ship_idx].unit_status = 5; // Destroyed
                    }
                }
                ship_idx++;
            } while (ship_idx < MOX::combat_total_ship_count);
        }
        return is_active;
    }

    void Final_Fire(game::s_game& owner,
        int16_t ship_idx,
        int16_t target_x,
        int16_t target_y,
        int16_t missile_idx,
        bool is_seeking) {
        int16_t center_x_offset;
        int16_t center_y_offset;

        COMBINIT::Ship_Center_Offsets(owner.world, game::current_combat, ship_idx, &center_x_offset, &center_y_offset);

        if (CMBTAI::Will_Missile_Do_Damage(owner.world, ship_idx, missile_idx) == 0) return;
        const auto& flyer = MOX::missile[missile_idx];
        if (!Final_Fire_Target_Eligible(flyer)) return;
        auto& ship = MOX::combat_data[ship_idx];
        const auto saved_active = Mask_Final_Fire_Slots(ship);
        for (int16_t i = 0; i < 8 && flyer.type > WEAPON_NO_WEAPONS; ++i) {
            auto& weapon = ship.weapons[i];
            const auto id = weapon.weapon_id;
            if (!Final_Fire_Slot_Enabled(saved_active[i], id, is_seeking)) continue;
            if (!Is_Point_Defense_Beam(weapon) && id != WEAPON_SPATIAL_COMPRESSOR && id != WEAPON_ANTI_MISSILE_ROCKET) continue;
            weapon.active = 1;
            CMBTFIRE::Fire_Ship(owner, ship_idx, target_x - center_x_offset, target_y - center_y_offset,
                missile_idx, flyer.x, flyer.y, TARGET_TYPE_MISSILE);
            weapon.active = -1;
        }
        Restore_Final_Fire_Slots(ship, saved_active);
    }
} // namespace CMBTFIR2
