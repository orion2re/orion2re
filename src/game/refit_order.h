#pragma once

#include <optional>
#include "object_ids.h"
#include "ship_data.h"

struct s_colony;
namespace game { struct s_game_state; }

namespace refit_order {
    enum class e_source { player, empire_ai };
    enum class e_captain { keep, return_to_pool };
    enum class e_enqueue { queued, ineligible, queue_full };

    struct s_quote {
        game::id_colony colony;
        s_ship_data original;
        s_ship_design replacement;
        int16_t cost;
        e_source source;
    };

    bool Can_Start(const game::s_game_state& world, const s_colony& colony, const s_ship_data& ship, e_source source);
    // Player designs are repriced in this world. AI designs already carry their build price.
    std::optional<s_quote> Quote(const game::s_game_state& world, game::id_colony colony,
        game::id_ship ship, const s_ship_design& replacement, e_source source);

    // For callers that own queue placement. Does not modify the queue.
    bool Install(game::s_game_state& world, const s_quote& quote, e_captain captain);

    // Append to the persistent queue, retaining any existing head order and bought flag.
    e_enqueue Enqueue(game::s_game_state& world, game::id_colony colony, game::id_ship ship,
        const s_ship_design& replacement, e_captain captain);
}
