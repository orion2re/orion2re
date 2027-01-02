#pragma once
#include <cstdint>

#include "game/ground_combat_rolls.h"

struct s_combat_data;
namespace game { struct s_game_state; struct s_combat_context; }

namespace BOARDING {
    struct s_board_range {
        uint8_t normal;
        uint8_t transporters;
    };

    struct s_boarding {
        uint8_t damper_survival_divisor;
        uint8_t auto_close_results;
        uint8_t raid_damage_per_marine;
        uint8_t raid_items_per_marine;
        invasion::s_ground_combat_roll_caps raid_roll_random_bonus;
        invasion::s_ground_combat_roll_caps capture_roll_random_bonus;
        uint16_t raid_component_damage_margin;
        uint16_t raid_defender_casualty_margin;
        uint16_t raid_attacker_casualty_margin;
    };

    enum class e_boarding_filter : uint8_t {
        allowed,
        target_in_stasis,
        transporter_blocked_by_damper,
        target_in_black_hole,
        attacker_in_black_hole,
        target_phased_out,
    };

    extern uint8_t telepathic_multiple_capture;
    extern uint8_t kill_excess_marines_after_capture;
    extern uint8_t board_in_black_hole;
    extern s_boarding boarding;
    extern s_board_range board_range;

    int16_t Captured_Marine_Count(game::s_combat_context& combat_state, const s_combat_data& target, int16_t surviving_marines);

    e_boarding_filter Filter_Boarding(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t attacker_idx, int16_t target_idx);
} // namespace BOARDING
