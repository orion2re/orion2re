#include "pch.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/colony_roster.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

#include <cstring>

namespace {
    AIDATA::s_state ai;
} // namespace

namespace TEST_AIBUILD_CONTEXT {
    AIDATA::s_state* State_() {
        return &ai;
    }
    void Reset_(game::s_game_state& world) {
        world = game::s_game_state{};
        test_stars::Resize(1, world);
        MOX::design = nullptr;
        world.stardate = 0;
        ai = {};
        world.player_count = 1;
        auto& colony = test_colonies::Record(0, world);
        colony.owner = legacy_world::Decode_Player_Slot(0);
        colony.planet_id = game::id_planet{0};
        colony.n_pops = 4;
        colony.food2_needed_for_our_empire = 8;
        test_planets::Record(0, world).star_id = game::id_star{static_cast<uint32_t>(0)};
        ai.colonies[game::id_colony{0}].population_limit = 12;
        ai.colonies[game::id_colony{0}].food_buildings_relevant = true;
    }
} // namespace TEST_AIBUILD_CONTEXT
