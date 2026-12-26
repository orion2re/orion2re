#pragma once

#include <optional>
#include <variant>

#include "fleet_movement.h"
#include "leader_data.h"
#include "ship_data.h"

namespace OFFICER {
    using t_assignment_target = std::variant<game::id_ship, game::id_star>;

    struct s_assignment_plan {
        game::id_player player;
        game::id_leader officer;
        t_assignment_target destination;
        int8_t eta;
        int32_t stardate;
        s_leader_data incoming;
        game::id_leader incumbent = game::NO_LEADER;
        std::optional<s_leader_data> outgoing;
        std::optional<s_ship_data> source_ship;
        std::optional<s_ship_data> target_ship;
        game::id_leader source_governor = game::NO_LEADER;
        SHIPMOVE::s_officer_route_warnings routes;

        bool operator==(const s_assignment_plan&) const = default;
    };

    struct s_assignment_approval {
        bool replace_incumbent = false;
        bool accept_route_warnings = false;
    };

    // Travel ETA is supplied by the caller. Preview does not leave changes in the world.
    std::optional<s_assignment_plan> Plan_Assignment(game::s_game_state& world, game::id_player player,
        game::id_leader officer, t_assignment_target destination, int8_t eta);
    bool Assignment_Is_Current(game::s_game_state& world, const s_assignment_plan& plan);
    bool Apply_Assignment(game::s_game_state& world, const s_assignment_plan& plan,
        s_assignment_approval approval = {});
}
