#pragma once

#include <optional>
#include <variant>

#include "fleet_movement.h"
#include "leader_data.h"
#include "ship_data.h"
#include "tech_grant_context.h"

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

    struct s_hire_plan {
        game::id_player player;
        game::id_leader officer;
        s_leader_data incoming;
        int32_t date;
        int32_t cost;
        bool offer;
        bool operator==(const s_hire_plan&) const = default;
    };
    std::optional<s_hire_plan> Plan_Hire(const game::s_game_state& world, game::id_player player,
        game::id_leader officer, bool offer);
    bool Apply_Hire(game::s_game_state& world, const s_hire_plan& plan, bool accept,
        const game::s_tech_grant_context& context, bool publish_deassignment);

    struct s_release_plan {
        game::id_leader officer;
        s_leader_data leader;
        std::optional<s_ship_data> fleet;
        game::id_leader governor_slot;
        int32_t date;
        SHIPMOVE::s_officer_route_warnings routes;
        bool operator==(const s_release_plan&) const = default;
    };
    std::optional<s_release_plan> Plan_Release(game::s_game_state& world, game::id_leader officer);
    bool Apply_Release(game::s_game_state& world, const s_release_plan& plan, bool dismiss, bool accept_route_warning, bool publish_deassignment);
}
