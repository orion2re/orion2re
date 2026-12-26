#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "star_destination.h"
#include "planning_context.h"

struct s_ship_move_info;
struct s_ship_data;
struct s_nebula;
namespace game { struct s_game_state; }

namespace SHIPMOVE {
    enum class e_fleet_evaluation : uint8_t {
        invalid_input,
        blocked,
        can_move
    };

    enum class e_fleet_warning : uint8_t { none, black_hole, delayed };
    enum class e_fleet_order_side : uint8_t { destination, remainder };
    enum class e_fleet_order_result : uint8_t { applied, invalid_input, blocked, declined, changed };

    struct s_fleet_warning {
        e_fleet_warning reason = e_fleet_warning::none;
        int16_t delay = 0;

        bool operator==(const s_fleet_warning&) const = default;
    };

    struct s_player_movement_effects {
        uint16_t destination_count = 0;
        uint16_t remainder_count = 0;
        s_fleet_warning destination_warning;
        s_fleet_warning remainder_warning;

        bool operator==(const s_player_movement_effects&) const = default;
    };

    using t_confirm_fleet_order = bool (*)(e_fleet_order_side, s_fleet_warning, void*);

    struct s_officer_route_warnings {
        s_fleet_warning source;
        s_fleet_warning target;

        bool operator==(const s_officer_route_warnings&) const = default;
        bool requires_approval() const {
            return source.reason != e_fleet_warning::none || target.reason != e_fleet_warning::none;
        }
    };

    // Project the proposed captain links and restore them before returning.
    s_officer_route_warnings Preview_Officer_Change(game::s_game_state& world, game::id_leader officer,
        s_ship_data* target, int8_t eta);
    bool Confirm_Officer_Routes(const s_officer_route_warnings& warnings);

    // The first ship determines departure conditions. Evaluation leaves the roster unchanged.
    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> ships,
        game::s_star_destination destination, s_ship_move_info* result, const game::s_planning_context& context,
        std::optional<game::id_star> origin = std::nullopt);
    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> ships,
        game::s_star_destination destination, s_ship_move_info* result,
        std::optional<game::id_star> origin = std::nullopt);
    // Explicit map geometry for a detached route; an empty span means clear space.
    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> ships,
        game::s_star_destination destination, s_ship_move_info* result,
        std::optional<game::id_star> origin, std::span<const s_nebula> nebulas);
    bool Order_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> ships,
        game::s_star_destination destination, const s_ship_move_info* result);

    // Inspect the actual split/merge order, including consequences for the ships left behind.
    e_fleet_evaluation Preview_Player_Movement_Order(const game::s_game_state& world,
        std::span<const game::id_ship> ships, game::s_star_destination destination,
        s_ship_move_info& route, s_player_movement_effects& effects);

    // Commit both fleets, or neither. A warning needs explicit approval; a change to the
    // plan during approval invalidates the order. Route is written only on commit.
    e_fleet_order_result Apply_Player_Movement_Order(game::s_game_state& world, std::span<const game::id_ship> ships,
        game::s_star_destination destination, s_ship_move_info& route,
        t_confirm_fleet_order confirm = nullptr, void* context = nullptr);
    bool Apply_Player_Movement_Order(std::span<const game::id_ship> ships,
        game::s_star_destination destination, s_ship_move_info* result);
} // namespace SHIPMOVE
