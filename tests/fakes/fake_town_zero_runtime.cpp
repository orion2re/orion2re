#include "pch.h"
#include "../fixtures/colony_roster.h"

namespace TEST_TOWN_ZERO {
    void Reset_(game::s_game_state& world) {
        test_colonies::Reset(world, 1);
        world.players = ::player_roster::Make_Roster();
        auto& colony = test_colonies::Record(0, world);
        colony.owner = legacy_world::Decode_Player_Slot(0);
        colony.planet_id = game::id_planet{0};
    }
}

namespace MOX {

}

namespace ERICNET {
    void Remove_Building(game::s_game& owner, game::id_colony id, int16_t building_idx) {
        auto& state = owner.world;
        state.colonies.at(id).buildings[building_idx] = 0;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t) {
        return 1;
    }
}
