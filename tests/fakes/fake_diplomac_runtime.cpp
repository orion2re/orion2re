#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

namespace {
    auto& players = game::current_state.players;
    test_stars::Slots<1> stars;

    s_colony colonies[1];
}

namespace TEST_DIPLOMAC {
    void Reset_() {
        players = ::player_roster::Make_Roster();
        game::current_state = std::move(*std::make_unique<game::s_game_state>());
        for (auto& leader : game::current_state.leaders) leader.employer = game::NO_PLAYER;

        test_ships::Rows(game::current_state).resize(1);
        test_planets::Reset(1);
        game::current_state.player_count = 2;
        ship_slots::Resize(game::current_state, 0);
        test_stars::Resize(0);
        memset(diplodef::personality_relation_modifiers, 0,
            sizeof(diplodef::personality_relation_modifiers));

        // The proposal roll and its following d30/d50 modifier roll are both 1.
        game::current_state.random_seed = 650;
    }
}
