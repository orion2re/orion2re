#pragma once

#include <optional>
#include <span>

#include "colony_product.h"
#include "object_ids.h"

struct s_ship_design;
namespace game { struct s_game_state; }

namespace production {
    inline constexpr std::size_t QUEUE_SLOTS = 7;
    using t_queue = std::span<const game::colony_product, QUEUE_SLOTS>;

    // Build a hull for an order or a queue draft. The caller owns queue placement.
    game::id_ship Stage_Hull(game::s_game_state& world, game::id_colony colony,
        game::id_player player, const s_ship_design& design, std::optional<game::id_player> allocation_peer = std::nullopt);
    void Retire_Removed_Hulls(game::s_game_state& world, game::id_colony colony, t_queue removed, t_queue retained);
    bool Publish_Queue(game::s_game_state& world, game::id_colony colony, game::id_player player, t_queue proposed);

    enum class e_purchase { ready, invalid, already_bought, blockaded, continuous, no_product, no_gain, unaffordable };
    struct s_purchase_quote {
        game::id_colony colony;
        game::id_player owner;
        game::id_planet planet;
        int32_t stardate = 0;
        game::colony_product product;
        int32_t cost = 0;
        int32_t remaining = 0;
        e_purchase status = e_purchase::invalid;
        bool operator==(const s_purchase_quote&) const = default;
    };
    s_purchase_quote Quote_Purchase(const game::s_game_state& world, game::id_colony colony, game::id_player player);
    bool Apply_Purchase(game::s_game_state& world, const s_purchase_quote& quote);
    bool Refund_Purchase(game::s_game_state& world, game::id_colony colony, game::id_player player);

    enum class e_scrap { surface, satellite };
    struct s_building_scrap_quote {
        game::id_colony colony;
        game::id_player owner;
        game::id_planet planet;
        int32_t stardate;
        int16_t building;
        e_scrap kind;
        int32_t refund;
        uint16_t last_turn;
        int16_t count;
        bool operator==(const s_building_scrap_quote&) const = default;
    };
    std::optional<s_building_scrap_quote> Quote_Building_Scrap(const game::s_game_state& world,
        game::id_colony colony, game::id_player player, int16_t building, e_scrap kind);
    bool Apply_Building_Scrap(game::s_game& owner, const s_building_scrap_quote& quote, bool mark_surface_rubble = false);
}
