#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "fake_build_queue_runtime.h"
#include "game/build_queue.h"

namespace {
    test_colonies::Slots<4> colonies;

    test_stars::Slots<2> stars;
    auto ships = []() {
        auto rows = test_ships::Rows(game::current_state);
        rows.resize(16);
        return rows;
    }();
    auto& players = game::current_state.players;
}

namespace TEST_BUILD_QUEUE {
    int16_t rejected_product = INT16_MIN;
    int16_t next_ship = 0;
    int colony_calculations = 0;
    int player_calculations = 0;

    void Reset_() {
        colonies.Reset();
        test_planets::Reset(4);
        test_stars::Reset(stars.size(), true);
        ships.assign(16, s_ship_data{});
        players = ::player_roster::Make_Roster();
        ship_slots::Resize(game::current_state, 0);
        game::current_state.next_ship_id = 90000;
        MOX::local_player = game::id_player{0};
        rejected_product = INT16_MIN;
        next_ship = 0;
        colony_calculations = 0;
        player_calculations = 0;
        BUILD_QUEUE::autobuild_settings = {};
        for (int colony_idx = 0; colony_idx < 4; ++colony_idx) {
            colonies[colony_idx].owner = legacy_world::Decode_Player_Slot(0);
            colonies[colony_idx].planet_id = SERIAL::Decode_Legacy_Planet_Reference(colony_idx);
            for (int slot = 0; slot < 7; ++slot) {
                colonies[colony_idx].producing[slot] = COLONY_PRODUCTION_NONE;
            }
            test_planets::Record(colony_idx).star_id = game::id_star{static_cast<uint32_t>(0)};
            test_planets::Record(colony_idx).planet_type = PLANET_TYPE_PLANET;
            test_planets::Record(colony_idx).colony_id = game::id_colony{static_cast<uint32_t>(colony_idx)};
        }
        stars[0].orbit_planet_ids[0] = game::id_planet{0};
        stars[0].orbit_planet_ids[1] = game::id_planet{1};
        players[0].bc = 10000;
        players[0].ship_range = 5;
        players[0].ship_speed = 5;
    }
}

namespace MOX {

}

namespace COLBLDG {
    game::id_ship Create_Ship_From_Design(game::s_game_state& world, game::id_player player, const s_ship_design* design,
        game::id_colony colony_idx, bool, game::id_ship replacement_candidate) {
        if (TEST_BUILD_QUEUE::next_ship < 0) return game::NO_SHIP;
        const auto ship_idx = TEST_BUILD_QUEUE::next_ship < 16 ? TEST_BUILD_QUEUE::next_ship++ : game::Ship_Slot(world, replacement_candidate);
        if (ship_idx < 0) return game::NO_SHIP;
        s_ship_data ship{.d = *design, .owner = factions::From_Player(player)};
        ship.position.Set({game::e_ship_location::at_star, world.planets.at(world.colonies.at(colony_idx).planet_id).star_id});
        ship_slots::Resize(world, std::max<int16_t>(static_cast<int16_t>(world.ship_slots.size()), ship_idx + 1));
        const game::id_ship key{world.next_ship_id++};
        ship.id = key;
        test_ships::Rows(world).Replace_Row(ship_idx, ship);
        return key;
    }

    game::id_ship Create_Ship_From_Design(game::s_game_state& world, game::id_player player, const s_ship_design* design, game::id_colony colony_idx, bool strategic) {
        return Create_Ship_From_Design(world, player, design, colony_idx, strategic, game::NO_SHIP);
    }

    game::id_ship Create_Ship(game::s_game_state& world, game::id_player player, int16_t design_idx, game::id_colony colony_idx) {
        return Create_Ship_From_Design(
            world, player, &world.players.at(player.id).ship_designs[design_idx], colony_idx, false);
    }

    void Delete_Ship(game::s_game_state&, s_ship_data& ship) {
        ship.status = 5;
        ship.position.Set(game::NO_SHIP_LOCATION);
    }
}

namespace COLCALC {
    int32_t __cdecl Production_Cost_To_Buy(int32_t product_cost, int32_t production_spent) {
        if (production_spent >= product_cost) {
            return 0;
        }

        const int32_t half_cost = product_cost / 2;
        const int32_t tenth_cost = product_cost / 10;
        if (production_spent >= half_cost) {
            return (product_cost - production_spent) * 2;
        }

        int32_t cost = (product_cost - half_cost) * 2;
        if (production_spent >= tenth_cost) {
            return cost + (half_cost - production_spent) * 5;
        }

        cost += (half_cost - tenth_cost) * 5;
        return cost + (tenth_cost - production_spent) * 10;
    }

    uint8_t Colony_Can_Build_Product(const game::s_game_state&, s_colony*, game::colony_product product) {
        return product == TEST_BUILD_QUEUE::rejected_product ? 0 : 1;
    }

    int32_t Colony_Product_Cost(const game::s_game_state&, const s_colony*, game::colony_product) {
        return 100;
    }

    int32_t __cdecl Colony_Cost_To_Buy_Given_Product(const s_colony*, game::colony_product,
                                                       int32_t production_spent) {
        return std::max<int32_t>(0, 100 - production_spent);
    }

    int32_t Colony_Cost_To_Buy_Producing_Product(const game::s_game_state&, const s_colony* colony) {
        return Colony_Cost_To_Buy_Given_Product(
            colony, colony->producing[0], colony->production_spent);
    }

    void Colony_Buy_Outright(game::s_game_state& world, game::id_colony colony_idx) {
        s_colony& colony = world.colonies.at(colony_idx);
        const int32_t cost = Colony_Cost_To_Buy_Producing_Product(world, &colony);
        world.players.at(colony.owner.id).bc -= cost;
        colony.bought_outright = static_cast<int16_t>(100 - colony.production_spent);
    }

    bool Colony_Is_Blockaded(const game::s_game_state&, const s_colony*) {
        return false;
    }

    void Recalculate_Colony_And_Player(game::s_game_state&, game::id_colony) {
        ++TEST_BUILD_QUEUE::colony_calculations;
    }

    void Do_Player_Colony_Calculations(game::s_game_state&, game::id_player) {
        ++TEST_BUILD_QUEUE::player_calculations;
    }
}

namespace INITSHIP {
    void Load_Colony_Ship_Design(const game::s_game_state&, game::id_player, s_ship_design* design) {
        design->ship_type = SHIP_TYPE_COLONY;
    }

    void Load_Outpost_Ship_Design(const game::s_game_state&, game::id_player, s_ship_design* design) {
        design->ship_type = SHIP_TYPE_OUTPOST;
    }

    void Load_Transport_Ship_Design(const game::s_game_state&, game::id_player, s_ship_design* design) {
        design->ship_type = SHIP_TYPE_TRANSPORT;
    }
}
