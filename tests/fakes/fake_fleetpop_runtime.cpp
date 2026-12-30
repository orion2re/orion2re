#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

namespace TEST_FLEETPOP {
    void Reset_(game::s_game_state& world) {
        game::Reset_Stars(world);
        for (uint32_t i = 0; i < MAX_STARS; ++i) {
            auto& star = test_stars::Record(i, world);
            memset(&star, 0xff, sizeof(star));
            star.id = game::id_star{i};
        }
        game::Reset_Planets(world);
        memset(world.players.data(), 0, sizeof(s_player) * MAX_PLAYERS);
        game::Reset_Colonies(world);
        for (int i = 0; i <= MAX_STARS; ++i) test_stars::Record(i, world).visited.reset();
        memset(MOX::ship_node, 0xff, sizeof(MOX::ship_node));
        memset(MOX::ship_stack_start, 0xff, sizeof(MOX::ship_stack_start));

        MOX::local_player = game::id_player{0};
        world.player_count = 2;
        test_stars::Resize(2, world);
        ship_slots::Resize(world, 2);
        MOX::fleet_box_ship_stack = 0;
        MOX::small_ship_stack_ptr = 0;
        MOX::ship_stack_count = 1;
        MOX::ship_stack_start[0] = 0;
        MOX::ship_node[0].ship_idx = 0;
        MOX::ship_node[0].next_node = -1;
        test_ships::Rows(world)[0].owner = factions::From_Legacy(0);
        test_ships::Rows(world)[0].d.ship_type = SHIP_TYPE_OUTPOST;
        test_stars::Record(1, world).colonize_player = factions::From_Legacy(0);
        test_stars::Record(1, world).orbit_planet_ids[0] = game::id_planet{0};
        test_planets::Record(0, world).colony_id = game::NO_COLONY;
    }
}
