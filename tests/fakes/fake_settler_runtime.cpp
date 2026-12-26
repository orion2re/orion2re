#include "pch.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

static test_colonies::Slots<2> colonies;

auto& players = game::current_state.players;
static test_stars::Slots<2> stars;
static int16_t pop_limits[10];

namespace TEST_SETTLER {
    void Reset_() {
        colonies.Reset();
        test_planets::Reset(2);
        players = ::player_roster::Make_Roster();
        stars.Reset();
        memset(pop_limits, 0, sizeof(pop_limits));
        SETTLER::allow_last_population_transfer = false;
        SETTLER::max_pop_freighted = ORIGINAL_MAX_FREIGHTED_SETTLERS;
        game::current_state.player_count = 1;
        test_stars::Resize(2);
        test_planets::Resize_Dense(2);
        auto& state = game::current_state;
        std::ranges::fill(state.messages, s_message{});
        std::ranges::fill(state.first_message, 0);
        std::ranges::fill(state.message_count, 0);
        std::ranges::fill(state.message_capacity, 0);
    }

    void Set_Pop_Limit_(int32_t race_idx, int16_t pop_limit) {
        pop_limits[race_idx] = pop_limit;
    }
}

namespace COLCALC {
    short Colony_Race_Pop_Limit(const game::s_game_state& state, const s_colony* colony, int16_t race) {
        const auto planet = state.planets.find(colony->planet_id);
        if (planet != state.planets.end() && planet->second.max_population != 0) {
            return planet->second.max_population;
        }
        return Colony_Race_Pop_Limit(colony, race);
    }
    int16_t __cdecl Colony_Race_Pop_Limit(const s_colony*, int16_t race_idx) {
        return pop_limits[race_idx];
    }
}

namespace EVENTS {
    game::s_planning_context Planning_Context_For(const game::s_game_state&) { return {}; }
    int16_t Event_Check_Plague(const game::s_game_state&, game::id_colony) {
        return 0;
    }

    int16_t Event_Check_Space_Anomaly(const game::s_game_state&, game::id_colony) {
        return 0;
    }

    int16_t Event_Check_Space_Anomaly_At_Star(const game::s_game_state&, int16_t) {
        return 0;
    }
}

namespace GEO {
    int32_t __cdecl Parsecs_Between_Points(int16_t, int16_t, int16_t, int16_t) {
        return 0;
    }
}
