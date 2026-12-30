#pragma once

#include <cstdint>

#include "consts.h"
#include "object_ids.h"

struct s_combat_data;
struct s_missile;
struct s_qship;

namespace game {
    struct s_fighter_pursuit_history {
        bool valid;
        bool target_is_missile;
        int16_t target_idx;
        int16_t round;
        int16_t fighter_x;
        int16_t fighter_y;
        int16_t target_x;
        int16_t target_y;
        int32_t range;
        int32_t closing;
        uint8_t failed_rounds;
        bool escaping;
    };

    struct s_failed_fighter_target {
        bool valid;
        bool target_is_missile;
        int16_t target_idx;
        int16_t round;
        uint8_t failures;
    };

    struct s_satellite_capture_state {
        id_colony colony_idx = NO_COLONY;
        int16_t building_idx = -1;
    };

    struct s_combat_context {
        // The screen arena owns the buffers; these handles do not free them.
        s_combat_data* combat_data = nullptr;
        s_missile* missile = nullptr;
        s_qship* qcombat_data = nullptr;

        owner_slot attacking_faction{};
        owner_slot defending_faction{};
        id_colony cmbt_colony_id = NO_COLONY;
        int16_t combat_attacker_count = 0;
        int16_t combat_defender_count = 0;
        int16_t combat_total_ship_count = 0;
        uint8_t colony_defense_flags = 0;
        s_satellite_capture_state satellite_capture;
        int8_t player_mode[15]{};

        int16_t combat_grid_width = ORIGINAL_COMBAT_GRID_WIDTH;
        int16_t combat_grid_height = ORIGINAL_COMBAT_GRID_HEIGHT;
        int16_t combat_grid[MAX_COMBAT_GRID_WIDTH][MAX_COMBAT_GRID_HEIGHT]{};

        int16_t combat_turn = 0;
        int16_t cur_ship = 0;
        int16_t ship_turn_order[MAX_COMBAT_SHIPS]{};
        int16_t side_end_of_turn[15]{};
        int16_t movement_reserve[MAX_COMBAT_SHIPS]{};
        bool time_warp_phase_active = false;
        uint8_t combat_done_waiting = 0;
        bool strict_wait_stage = false;
        bool strict_ship_waited[MAX_COMBAT_SHIPS]{};
        int16_t strict_initial_order[MAX_COMBAT_SHIPS]{};
        bool side_waiting[15]{};

        int16_t incoming_x[MAX_COMBAT_FLYERS]{};
        int16_t incoming_y[MAX_COMBAT_FLYERS]{};
        bool incoming_valid[MAX_COMBAT_FLYERS]{};
        s_fighter_pursuit_history fighter_pursuit[MAX_COMBAT_FLYERS]{};
        s_failed_fighter_target failed_fighter_targets[MAX_COMBAT_FLYERS][4]{};
    };

    inline s_combat_context current_combat;
}
