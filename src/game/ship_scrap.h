#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "ship_data.h"
#include "tech_grant_context.h"

namespace game { struct s_game_state; }

namespace ship_scrap {
    struct s_plan {
        game::id_player player;
        int32_t stardate;
        std::vector<s_ship_data> ships;
        bool at_owned_colony = false;
        int32_t quoted_refund = 0;
    };

    struct s_salvage {
        std::string hull_name;
        std::vector<int16_t> applications;
    };

    struct s_result {
        int32_t refund = 0;
        std::vector<s_salvage> salvaged;
    };

    enum class e_recovery { none, refund_and_salvage };

    std::optional<s_plan> Prepare(const game::s_game_state& world, game::id_player player,
        std::span<const game::id_ship> keys);
    bool Is_Current(const game::s_game_state& world, const s_plan& plan);

    // Commit a prepared and approved player order; stale plans make no changes.
    std::optional<s_result> Apply(game::s_game_state& world, const s_plan& plan,
        e_recovery recovery, const game::s_tech_grant_context& context);

    std::optional<s_salvage> Recover_Technology(game::s_game_state& world, const s_ship_data& ship,
        game::id_player player, const game::s_tech_grant_context& context);
}
