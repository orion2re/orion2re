#include "pch.h"
#include "game/fleet_movement.h"

namespace SHIPMOVE {
    bool Order_Fleet_Move(game::s_game_state&, std::span<const game::id_ship>, game::s_star_destination,
        const s_ship_move_info*) { return false; }
}
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

namespace {
    test_colonies::Slots<MAX_COLONIES> colonies;

    test_stars::Slots<MAX_STARS> stars;
    auto ships = []() {
        auto rows = test_ships::Rows(game::current_state);
        return rows;
    }();
    auto& players = game::current_state.players;
}

namespace TEST_COLONIZE {
    s_MSG last_msg;
    int16_t last_msg_player;
    int msg_count;
    uint32_t planet_worth;

    void Reset_() {
        last_msg = {};
        last_msg_player = -1;
        msg_count = 0;
        game::current_state.creation_budget = {};
        planet_worth = 0;
        colonies.Reset();
        test_planets::Reset(0);
        test_stars::Reset(1, true);
        players = ::player_roster::Make_Roster();
        test_stars::Resize(1);
        for (auto& ids : game::current_state.colony_reservations) ids.push_back(game::id_colony{0});
        ship_slots::Resize(game::current_state, 0);
        ship_slots::Resize(game::current_state, 2);
        game::current_state.player_count = 1;
        game::current_state.stardate = 0;
        COLONIZE::first_pop_to_production = 0;
    }
}

namespace MOX {


}

namespace AIDATA {
    int32_t __cdecl Uncolonized_Planet_Worth_To_Player(game::s_game_state*, s_planet_data*, s_player*) {
        return TEST_COLONIZE::planet_worth;
    }
}

namespace COLCALC {
    void Recalculate_Colony_And_Player(game::s_game_state&, game::id_colony) {
    }

    void Compute_Star_Colony_Stuff(const game::s_game_state&, s_star_data&) {
    }
}

namespace ERICNET {
    void __cdecl Remove_Building(game::s_game_state&, game::id_colony, int16_t) {
    }
}

namespace INITGAME {
    game::id_colony __cdecl Init_Colony(game::s_game_state& state, game::id_colony colony_id, game::id_planet id, game::id_player player) {
        if (colony_id == game::NO_COLONY && state.creation_budget.enabled) {
            const auto created = game::Create_Colony(state, {.owner = player, .planet_id = id});
            if (!created) return game::NO_COLONY;
            colony_id = *created;
        }
        if (colony_id == game::NO_COLONY) colony_id = game::id_colony{state.next_colony_id};
        const auto colony_idx = colony_id.id;
        auto& colony = test_colonies::Record(colony_idx, state);
        colony.owner = player;
        colony.planet_id = id;
        state.planets.at(id).colony_id = colony_id;
        return colony_id;
    }
}

namespace MAINSCR {
    void Update_Ship_Icons_In_Between_Turns(game::s_game_state&) {
    }
}

namespace MSG_QUEUE {
    void Add(game::s_game_state&, game::id_player player, const s_MSG& msg) {
        TEST_COLONIZE::last_msg = msg;
        TEST_COLONIZE::last_msg_player = legacy_world::Encode_Player_Slot(player);
        ++TEST_COLONIZE::msg_count;
    }
}

namespace REPORT {
    game::id_colony Player_Colony_Base_At_Star(const game::s_game_state&, game::id_player, game::id_star) {
        return game::NO_COLONY;
    }

    s_ship_data* Player_Ship_Type_At_Star(game::s_game_state& state, game::id_player player, int16_t type, int16_t star, int8_t) {
        for (const auto key : state.ship_slots) {
            if (key == game::NO_SHIP) continue;
            auto& ship = state.ships.at(key);
            if (ship.status == 0 && ship.owner == factions::From_Player(player) &&
                ship.d.ship_type == type && game::Ship_Orbit_Row(state, ship.position) == star) return &ship;
        }
        return nullptr;
    }
}

namespace SHIPS {
    void Kill_Ship(game::s_game_state&, s_ship_data& ship) {
        ship.status = 5;
        ship.position.Set(game::NO_SHIP_LOCATION);
    }
}

namespace TECHDATA {
    s_tech_building_data buildings[BUILDING_COUNT];
}
