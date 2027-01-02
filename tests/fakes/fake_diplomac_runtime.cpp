#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

namespace TEST_DIPLOMAC {
    void Reset_(game::s_game_state& world) {
        world = std::move(*std::make_unique<game::s_game_state>());
        for (auto& leader : world.leaders) leader.employer = game::NO_PLAYER;

        test_ships::Rows(world).resize(1);
        test_planets::Reset(world, 1);
        world.player_count = 2;
        ship_slots::Resize(world, 0);
        test_stars::Resize(0, world);
        memset(diplodef::personality_relation_modifiers, 0,
            sizeof(diplodef::personality_relation_modifiers));

        // The proposal roll and its following d30/d50 modifier roll are both 1.
        world.random_seed = 650;
    }
}
