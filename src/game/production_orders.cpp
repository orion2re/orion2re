#include "pch.h"
#include "production_orders.h"

#include "build_queue.h"
#include "colony_queue.h"
#include "ship_ids.h"

namespace production {
    namespace {
        bool Owns_Colony(const game::s_game_state& world, game::id_colony colony, game::id_player player) {
            const auto entry = world.colonies.find(colony);
            return player.id < MAX_PLAYERS && entry != world.colonies.end() && entry->second.owner == player;
        }
    }

    game::id_ship Stage_Hull(game::s_game_state& world, game::id_colony colony,
        game::id_player player, const s_ship_design& design, std::optional<game::id_player> allocation_peer) {
        if (!Owns_Colony(world, colony, player)) return game::NO_SHIP;
        const auto planet = world.planets.find(world.colonies.at(colony).planet_id);
        if (planet == world.planets.end() || !world.stars.contains(planet->second.star_id)) return game::NO_SHIP;
        const auto ship = COLBLDG::Create_Ship_From_Design(world, player, &design, colony, world.rules.strategic_combat_flag != 0,
            game::NO_SHIP, allocation_peer);
        if (ship != game::NO_SHIP) world.ships.at(ship).status = 6;
        return ship;
    }

    void Retire_Removed_Hulls(game::s_game_state& world, game::id_colony colony, t_queue removed, t_queue retained) {
        const auto entry = world.colonies.find(colony);
        if (entry == world.colonies.end()) return;
        for (const auto product : removed) {
            if (!COLBLDG::Colony_Production_Is_Queued_Ship(product) ||
                std::ranges::find(retained, product) != retained.end()) continue;
            if (auto* ship = game::Find_Queued_Ship(world, product);
                ship && game::Can_Complete_Queued_Hull(world, entry->second, *ship)) {
                COLBLDG::Delete_Ship(world, *ship);
            }
        }
    }

    bool Publish_Queue(game::s_game_state& world, game::id_colony colony, game::id_player player, t_queue proposed) {
        if (!Owns_Colony(world, colony, player)) return false;
        auto& record = world.colonies.at(colony);
        const auto previous = std::to_array(record.producing);
        for (const auto product : proposed) {
            if (!COLBLDG::Colony_Production_Is_Queued_Ship(product) ||
                std::ranges::find(previous, product) != previous.end()) continue;
            const auto* ship = game::Find_Queued_Ship(std::as_const(world), product);
            if (!ship || !game::Can_Complete_Queued_Hull(world, record, *ship)) return false;
        }
        Retire_Removed_Hulls(world, colony, previous, proposed);
        std::ranges::copy(proposed, record.producing);
        if (previous.front() != record.producing[0]) record.bought_outright = 0;
        return true;
    }

    s_purchase_quote Quote_Purchase(const game::s_game_state& world, game::id_colony colony, game::id_player player) {
        s_purchase_quote quote{.colony = colony, .owner = player, .stardate = world.stardate};
        if (!Owns_Colony(world, colony, player)) return quote;
        auto record = world.colonies.at(colony);
        quote.planet = record.planet_id;
        quote.product = record.producing[0];
        const auto planet = world.planets.find(record.planet_id);
        if (planet == world.planets.end() || !world.stars.contains(planet->second.star_id)) return quote;
        if (record.bought_outright != 0) quote.status = e_purchase::already_bought;
        else if (world.stars.at(planet->second.star_id).blockaded.test(player)) quote.status = e_purchase::blockaded;
        else if (BUILD_QUEUE::Colony_Production_Is_Continuous_Project(quote.product)) quote.status = e_purchase::continuous;
        else if (quote.product == COLONY_PRODUCTION_NONE) quote.status = e_purchase::no_product;
        else if (quote.product == COLONY_PRODUCTION_REPEAT) return quote;
        else {
            if (COLBLDG::Colony_Production_Is_Queued_Ship(quote.product)) {
                const auto* hull = game::Find_Queued_Ship(world, quote.product);
                if (!hull || !game::Can_Complete_Queued_Hull(world, record, *hull)) return quote;
            }
            quote.cost = COLCALC::Colony_Cost_To_Buy_Producing_Product(world, &record);
            quote.remaining = static_cast<int16_t>(COLCALC::Colony_Product_Cost(world, &record, quote.product)) - record.production_spent;
            if (quote.cost <= 0 || quote.remaining <= 0) quote.status = e_purchase::no_gain;
            else if (world.players[player.id].bc < quote.cost) quote.status = e_purchase::unaffordable;
            else quote.status = e_purchase::ready;
        }
        return quote;
    }

    bool Apply_Purchase(game::s_game_state& world, const s_purchase_quote& quote) {
        if (quote.status != e_purchase::ready || Quote_Purchase(world, quote.colony, quote.owner) != quote) return false;
        COLCALC::Colony_Buy_Outright(world, quote.colony);
        return true;
    }

    bool Refund_Purchase(game::s_game_state& world, game::id_colony colony, game::id_player player) {
        return Owns_Colony(world, colony, player) && BUILD_QUEUE::Unbuy_Product(world, &world.colonies.at(colony));
    }

    std::optional<s_building_scrap_quote> Quote_Building_Scrap(const game::s_game_state& world,
        game::id_colony colony, game::id_player player, int16_t building, e_scrap kind) {
        if (!Owns_Colony(world, colony, player) || building <= 0 || building >= BUILDING_COUNT) return std::nullopt;
        const auto& record = world.colonies.at(colony);
        const auto planet = world.planets.find(record.planet_id);
        if (planet == world.planets.end() || !world.stars.contains(planet->second.star_id)) return std::nullopt;
        const bool satellite = TECHDATA::buildings[building].group == 7;
        const bool protected_surface = building == BUILDING_CAPITOL || building == BUILDING_ARTEMIS_SYSTEM_NET ||
            building == BUILDING_DIMENSIONAL_PORTAL || building == BUILDING_STAR_BASE ||
            building == BUILDING_BATTLESTATION || building == BUILDING_STAR_FORTRESS;
        if ((kind == e_scrap::satellite) != satellite || (kind == e_scrap::surface && protected_surface) ||
            record.buildings[building] == 0 || !COLONY::Can_Scrap_Building(record, static_cast<uint16_t>(world.stardate))) return std::nullopt;
        return s_building_scrap_quote{colony, player, record.planet_id, world.stardate, building, kind,
            TECHDATA::buildings[building].cost / 2, record.last_turn_building_destroyed, record.buildings_scrapped_this_turn};
    }

    bool Apply_Building_Scrap(game::s_game& owner, const s_building_scrap_quote& quote, bool mark_surface_rubble) {
        auto& world = owner.world;
        if (Quote_Building_Scrap(world, quote.colony, quote.owner, quote.building, quote.kind) != quote) return false;
        COLONY::Record_Building_Scrap(&world.colonies.at(quote.colony), static_cast<uint16_t>(world.stardate));
        if (mark_surface_rubble && quote.kind == e_scrap::surface) COLONY::Turn_To_Rubble_CR_Bldg(world, quote.building);
        ERICNET::Remove_Building(owner, quote.colony, quote.building);
        COLCALC::Recalculate_Colony_And_Player(owner, quote.colony);
        world.players[quote.owner.id].bc += quote.refund;
        return true;
    }
}
