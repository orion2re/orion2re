#include "pch.h"

namespace CMBTMOV1 {
    namespace {
        const s_impact_prediction live_prediction{
            *+[](game::s_combat_context&, int16_t i, int16_t x, int16_t y, int16_t distance) {
                return CMBTMIS::Move_Missile(i, x, y, distance);
            },
            *+[](const game::s_combat_context&, int16_t unit, int16_t i) {
                return CMBTAI::Will_Missile_Do_Damage(unit, i) != 0;
            },
        };
        // Preserve the classic probe's direct-flyer restoration contract.
        struct s_flyer_positions {
            game::s_combat_context& combat;
            struct s_position { int16_t x, y, distance; int8_t facing; bool saved; };
            s_position positions[MAX_COMBAT_FLYERS]{};

            void Save(int16_t i) {
                auto& state = positions[i];
                if (state.saved) return;
                const auto& flyer = combat.missile[i];
                state = {flyer.x, flyer.y, flyer.travel_dist, flyer.facing_dir, true};
            }

            ~s_flyer_positions() {
                for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                    const auto& state = positions[i];
                    if (!state.saved) continue;
                    auto& flyer = combat.missile[i];
                    flyer.x = state.x;
                    flyer.y = state.y;
                    flyer.travel_dist = state.distance;
                    flyer.facing_dir = state.facing;
                }
            }
        };

        int16_t Ship_In_Legal_Square(const game::s_combat_context& combat, int16_t ship_idx,
            int16_t x, int16_t y, int16_t target_x, int16_t target_y);
    }
    int8_t __cdecl Ship_Is_In_Stasis(int16_t ship_idx) {
        const int16_t stasis_source_idx = MOX::combat_data[ship_idx].stasis_source_idx == COMBAT_SHIP_NONE
            ? int16_t{-1}
            : MOX::combat_data[ship_idx].stasis_source_idx;
        return stasis_source_idx != -1;
    }

    bool __cdecl Ship_In_Black_Hole(int16_t ship_idx) {
        return MOX::combat_data[ship_idx].black_hole_source_idx != COMBAT_SHIP_NONE;
    }

    int16_t __cdecl Rotate_Ship_Until_Impact(int16_t ship_idx, int16_t* target_facing) {
        if (COMBINIT::Does_Combat_Ship_Have_Special(ship_idx, SPECIAL_INERTIAL_NULLIFIER)) return 0;
        int16_t x, y;
        COMBINIT::Ship_Center_Offsets(ship_idx, &x, &y);
        return Rotate_Ship_Until_Impact(game::current_combat, ship_idx, x, y, target_facing, live_prediction);
    }

    int16_t Rotate_Ship_Until_Impact(game::s_combat_context& combat, int16_t ship_idx,
        int16_t sx, int16_t sy, int16_t* target_facing, const s_impact_prediction& prediction) {
        const auto* ship = &combat.combat_data[ship_idx];
        if (COMBINIT::Has_Operational_Combat_Special(*ship, SPECIAL_INERTIAL_NULLIFIER)) return 0;
        int16_t impact_detected = 0;
        s_flyer_positions saved{combat};
        int16_t rotation_step;
        int8_t current_facing;

        current_facing = ship->facing_dir;

        sx += (int16_t)ship->x * 20;
        sy += (int16_t)ship->y * 20;

        int16_t diff = (int16_t)current_facing - *target_facing;
        if (diff < 0) {
            rotation_step = ((-diff) > 8) ? -1 : 1;
        } else {
            rotation_step = (diff > 8) ? 1 : -1;
        }

        if ((int16_t)current_facing != *target_facing) {
            while (impact_detected == 0) {
                current_facing = (int8_t)((current_facing + rotation_step + 16) % 16);

                for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                    auto* missile = &combat.missile[i];
                    if (CMBTMIS::Missile_Targets_Ship(missile, ship_idx) &&
                        missile->source_unit_idx != ship_idx) {
                        int16_t move_speed = 5;
                        if (ship->current_speed != 0) {
                            move_speed = (int16_t)(((int32_t)missile->speed * 5) / (int32_t)ship->current_speed);
                        }
                        if (move_speed < 2) {
                            move_speed = 2;
                        }

                        saved.Save(i);
                        if (prediction.move(combat, i, sx, sy, move_speed)) {
                            if (prediction.can_damage(combat, ship_idx, i) && missile->is_active == 1) {
                                impact_detected = 1;
                            }
                        }
                    }
                }

                if ((int16_t)current_facing == *target_facing) {
                    break;
                }
            }
        }

        if (impact_detected != 0) {
            current_facing = (int8_t)((current_facing - rotation_step + 16) % 16);
            *target_facing = (int16_t)current_facing;
        }

        return impact_detected;
    }

    int16_t __cdecl Test_Move_Until_Impact(int16_t ship_idx, int16_t* dest_x, int16_t* dest_y, int16_t* dest_facing) {
        int16_t x, y;
        COMBINIT::Ship_Center_Offsets(ship_idx, &x, &y);
        return Test_Move_Until_Impact(game::current_combat, ship_idx, MOX::cur_ship,
            x, y, dest_x, dest_y, dest_facing, live_prediction);
    }

    int16_t Test_Move_Until_Impact(game::s_combat_context& combat, int16_t ship_idx, int16_t grid_ship_idx,
        int16_t center_x, int16_t center_y, int16_t* dest_x, int16_t* dest_y, int16_t* dest_facing,
        const s_impact_prediction& prediction) {
        int16_t impact_flag = 0;
        int16_t time_spent = 0;

        s_flyer_positions saved{combat};

        int16_t target_x_val = *dest_x;
        int16_t target_y_val = *dest_y;

        const auto* ship = &combat.combat_data[ship_idx];

        int16_t start_x = ship->x * 20;
        int16_t start_y = ship->y * 20;

        // Predict with Move_Ship's step, which no longer depends on the animation speed.
        int16_t speed = 2;

        int16_t current_x = start_x;
        int16_t current_y = start_y;

        int16_t facing = Get_Facing(start_x, start_y, target_x_val, target_y_val);

        if (ship->facing_dir != facing) {
            time_spent = Rotate_Ship_Until_Impact(combat, ship_idx, center_x, center_y, &facing, prediction);
            impact_flag = time_spent;
        }

        *dest_facing = facing;

        int16_t legal_x = current_x;
        int16_t legal_y = current_y;

        if (impact_flag == 0) {
            while (true) {
                if (current_x == target_x_val && current_y == target_y_val) {
                    break;
                }

                if (Ship_In_Legal_Square(combat, grid_ship_idx, current_x, current_y, target_x_val, target_y_val)) {
                    legal_x = current_x;
                    legal_y = current_y;
                }

                special::Absolute_Interpolate_Line(&current_x, &current_y, start_x, start_y, target_x_val, target_y_val, speed);

                for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                    auto* missile = &combat.missile[i];
                    if (CMBTMIS::Missile_Targets_Ship(missile, ship_idx) &&
                        missile->source_unit_idx != ship_idx) {
                        int16_t missile_speed = 5;
                        if (ship->current_speed != 0) {
                            uint8_t m_speed = missile->speed;
                            missile_speed = (m_speed * speed) / ship->current_speed;
                        }
                        if (missile_speed < 2) {
                            missile_speed = 2;
                        }

                        saved.Save(i);
                        if (prediction.move(combat, i, current_x + center_x, current_y + center_y, missile_speed)) {
                            if (prediction.can_damage(combat, ship_idx, i)) {
                                if (missile->is_active == 1) {
                                    impact_flag = 1;
                                }
                            }
                        }
                    }
                }

                if (impact_flag != 0) {
                    break;
                }
            }
        }

        if (impact_flag != 0) {
            if (legal_x == start_x && legal_y == start_y) {
                current_x = legal_x;
                current_y = legal_y;
            } else {
                if (legal_x > target_x_val) {
                    current_x = legal_x - (legal_x % 20) + 20;
                } else {
                    current_x = legal_x - (legal_x % 20);
                }

                if (legal_y > target_y_val) {
                    current_y = legal_y - (legal_y % 20) + 20;
                } else {
                    current_y = legal_y - (legal_y % 20);
                }
            }
        }

        *dest_x = current_x;
        *dest_y = current_y;

        return time_spent;
    }

    int16_t __cdecl Ship_In_Legal_Square(int16_t ship_idx, int16_t x, int16_t y, int16_t target_x, int16_t target_y) {
        return Ship_In_Legal_Square(game::current_combat, ship_idx, x, y, target_x, target_y);
    }

    namespace {
    int16_t Ship_In_Legal_Square(const game::s_combat_context& combat, int16_t ship_idx,
        int16_t x, int16_t y, int16_t target_x, int16_t target_y) {
        int16_t grid_x;
        int16_t grid_y;

        if (target_x < x) {
            grid_x = (x - (x % 20)) + 20;
        } else {
            grid_x = x - (x % 20);
        }

        if (target_y < y) {
            grid_y = (y - (y % 20)) + 20;
        } else {
            grid_y = y - (y % 20);
        }

        int16_t cell_x = grid_x / 20;
        int16_t cell_y = grid_y / 20;

        if (cell_x < 0 || cell_x >= combat.combat_grid_width || cell_y < 0 || cell_y >= combat.combat_grid_height) {
            return 0;
        }

        int16_t cell_val = combat.combat_grid[cell_x][cell_y];

        if (cell_val == 2000 || cell_val == ship_idx) {
            return 1;
        }

        return 0;
    }
    }
} // namespace CMBTMOV1
