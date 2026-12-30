#include "pch.h"
#include "refit_order.h"

#include "ship_ids.h"
#include "ship_location_queries.h"

namespace refit_order {
    bool Can_Start(const game::s_game_state& world, const s_colony& colony, const s_ship_data& ship, e_source source) {
        if (colony.owner.id >= MAX_PLAYERS || colony.owner.id >= world.player_count ||
            ship.id == game::NO_SHIP || ship.owner != factions::From_Player(colony.owner) ||
            ship.status < 0 || ship.status >= 3 || ship.d.ship_type != SHIP_TYPE_COMBAT ||
            ship.d.size < SHIP_SIZE_SMALL || ship.d.size >= SHIP_SIZE_COUNT) return false;
        const auto planet = world.planets.find(colony.planet_id);
        if (planet == world.planets.end() || !world.stars.contains(planet->second.star_id) ||
            ships::Orbit_Star(ship.position) != planet->second.star_id) return false;

        // Buildability's legacy API accepts a mutable colony pointer, but this is a query.
        auto yard = colony;
        if (source == e_source::empire_ai) {
            return ship.d.size < SHIP_SIZE_LARGE || COLCALC::Colony_Can_Build_Large_Ships(&yard);
        }
        return ship.d.previous_owner == ship.owner && ship.d.picture_num != 44 &&
            COLCALC::Colony_Can_Build_Product(world, &yard, game::Queued_Ship_Product(ship.id)) != 0;
    }

    std::optional<s_quote> Quote(const game::s_game_state& world, game::id_colony colony,
        game::id_ship ship, const s_ship_design& replacement, e_source source) {
        const auto yard = world.colonies.find(colony);
        const auto hull = world.ships.find(ship);
        if (yard == world.colonies.end() || hull == world.ships.end() ||
            !Can_Start(world, yard->second, hull->second, source) ||
            replacement.size != hull->second.d.size || replacement.ship_type != SHIP_TYPE_COMBAT) return std::nullopt;

        auto design = replacement;
        const auto owner = yard->second.owner;
        if (source == e_source::player) {
            design.cost = DESIGN::Calculate_Design(world, owner, &design, nullptr);
        }
        const auto cost = AIBUILD::Refit_Cost(&world.players[owner.id], &hull->second.d, &design);
        return s_quote{colony, hull->second, design, cost, source};
    }

    bool Install(game::s_game& owner, const s_quote& quote, e_captain captain) {
        auto& world = owner.world;
        const auto colony = world.colonies.find(quote.colony);
        const auto hull = world.ships.find(quote.original.id);
        if (colony == world.colonies.end() || hull == world.ships.end() || hull->second != quote.original ||
            !Can_Start(world, colony->second, hull->second, quote.source)) return false;

        auto& ship = hull->second;
        if (captain == e_captain::return_to_pool && ship.officer_id != game::NO_LEADER) {
            OFFICER::Move_Officer_To_Pool(owner, ship.officer_id);
            ship.officer_id = game::NO_LEADER;
        }
        ship.d = quote.replacement;
        ship.d.cost = quote.cost;
        ship.status = 4;
        return true;
    }

    e_enqueue Enqueue(game::s_game& owner, game::id_colony colony, game::id_ship ship,
        const s_ship_design& replacement, e_captain captain) {
        auto& world = owner.world;
        const auto quote = Quote(world, colony, ship, replacement, e_source::player);
        if (!quote) return e_enqueue::ineligible;
        auto& yard = world.colonies.at(colony);
        const auto product = game::Queued_Ship_Product(ship);
        if (std::ranges::find(yard.producing, product) != std::end(yard.producing)) return e_enqueue::ineligible;
        const auto slot = std::ranges::find(yard.producing, COLONY_PRODUCTION_NONE);
        if (slot == std::end(yard.producing)) return e_enqueue::queue_full;
        if (!Install(owner, *quote, captain)) return e_enqueue::ineligible;
        *slot = product;
        if (slot == std::begin(yard.producing)) yard.bought_outright = 0;
        return e_enqueue::queued;
    }
}
