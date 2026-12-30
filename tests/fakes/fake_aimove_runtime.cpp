#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/fleet_movement.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

namespace {
    int16_t spawn_count;
    int move_attempt_count;
}

namespace TEST_AIMOVE {
    void Reset_(game::s_game_state& world) {
        game::Reset_Stars(world);
        world.players = ::player_roster::Make_Roster();
        game::Reset_Colonies(world);
        game::Reset_Planets(world);

        ship_slots::Resize(world, 1);
        world.next_ship_id = 90001;
        auto ships = test_ships::Rows(world);
        ships.Set_Key_At_Row(0, game::id_ship{90000});
        test_stars::Resize(2, world);
        test_stars::Record(1, world).x = 30;
        world.player_count = 1;
        AIMOVE::rules.eel_spawn_frequency = 30;
        AIMOVE::rules.max_eels = 4;
        ships[0].owner = factions::From_Legacy(NONPLAYER_SHIP_TYPE_EEL);
        ships[0].status = 0;
        ships[0].position.Set(legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, std::ssize(world.stars)));
        ships[0].d.speed = 1;
        auto& colony = test_colonies::Record(0, world);
        colony.owner = legacy_world::Decode_Player_Slot(0);
        colony.planet_id = game::id_planet{0};
        test_planets::Record(0, world).star_id = game::id_star{1};
        spawn_count = 0;
        move_attempt_count = 0;
    }

    int16_t Spawn_Count_() {
        return spawn_count;
    }

    void Set_Wandering_Eel_Count_(game::s_game_state& world, int16_t count) {
        ship_slots::Resize(world, count);
        auto ships = test_ships::Rows(world);
        for (int16_t i = 1; i < count; ++i) {
            ships.Set_Key_At_Row(i, game::id_ship{world.next_ship_id++});
            ships[i].owner = factions::From_Legacy(NONPLAYER_SHIP_TYPE_EEL);
            ships[i].status = 4;
            ships[i].d.speed = 1;
        }
    }

    void Set_Npc_(game::s_game_state& world, int8_t owner, uint8_t strategic_speed) {
        auto& ship = test_ships::Rows(world)[0];
        ship.owner = factions::From_Legacy(owner);
        ship.d.speed = strategic_speed;
    }

    int Move_Attempt_Count_() {
        return move_attempt_count;
    }
}

namespace MOX {



}

namespace INITSHIP {
    void __cdecl Load_Eel_Ship_Design(s_ship_design* design, uint8_t) {
        memset(design, 0, sizeof(*design));
        design->speed = 1;
    }
}

namespace SHIPMOVE {
    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> keys, game::s_star_destination destination,
        s_ship_move_info* result, std::optional<game::id_star>) {
        if (!result) return e_fleet_evaluation::invalid_input;
        *result = {};
        if (keys.empty() || game::Destination_Row(state, destination) < 0) return e_fleet_evaluation::invalid_input;
        ++move_attempt_count;
        return e_fleet_evaluation::blocked;
    }

    bool Order_Fleet_Move(game::s_game_state&, std::span<const game::id_ship>, game::s_star_destination, const s_ship_move_info*) {
        return true;
    }

    game::id_ship Create_Nonplayer_Ship(game::s_game_state& state, game::owner_slot, const s_ship_design*, int16_t, int16_t,
        std::optional<game::id_player>) {
        spawn_count++;
        const game::id_ship key{state.next_ship_id++};
        ship_slots::Resize(state, std::max<int16_t>(static_cast<int16_t>(state.ship_slots.size()), 2));
        test_ships::Rows(state).Set_Key_At_Row(1, key);
        test_ships::Rows(state)[1].d.date_of_design = 99;
        return key;
    }

}

namespace MSG_QUEUE {
    void Add(game::s_game_state&, game::id_player, const s_MSG&) {
    }
}

namespace SHIPS {
    void Kill_Ship(game::s_game_state&, s_ship_data&) {
    }
}

namespace GEO {
    int32_t __cdecl Parsecs_Between_Points(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
        return (std::abs(x1 - x2) + std::abs(y1 - y2) + 29) / 30;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t) {
        return 1;
    }
}
