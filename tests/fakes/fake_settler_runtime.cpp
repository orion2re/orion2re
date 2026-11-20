#include "pch.h"

static s_colony colonies[2];
static s_planet_data planets[2];
static s_player players[2];
static s_star_data stars[2];
static int16_t pop_limits[10];

namespace TEST_SETTLER {
    std::vector<std::pair<int16_t, s_MSG>> messages;

    void Reset_() {
        memset(colonies, 0, sizeof(colonies));
        memset(planets, 0, sizeof(planets));
        memset(players, 0, sizeof(players));
        memset(stars, 0, sizeof(stars));
        memset(pop_limits, 0, sizeof(pop_limits));
        SETTLER::allow_last_population_transfer = false;
        SETTLER::max_pop_freighted = ORIGINAL_MAX_FREIGHTED_SETTLERS;
        MOX::NUM_PLAYERS = 1;
        MOX::NUM_COLONIES = 2;
        MOX::NUM_STARS = 2;
        MOX::planet_count = 2;
        messages.clear();
    }

    void Set_Pop_Limit_(int32_t race_idx, int16_t pop_limit) {
        pop_limits[race_idx] = pop_limit;
    }
}

namespace MOX {
    int16_t NUM_PLAYERS;
    int16_t NUM_COLONIES;
    int16_t NUM_STARS;
    int16_t planet_count;
    s_colony* colony = colonies;
    s_planet_data* planet = planets;
    s_player* player = players;
    s_star_data* star = stars;
}

namespace COLCALC {
    int16_t __cdecl Colony_Race_Pop_Limit(s_colony*, int16_t race_idx) {
        return pop_limits[race_idx];
    }
}

namespace EVENTS {
    int16_t __cdecl Event_Check_Plague(int16_t) {
        return 0;
    }

    int16_t __cdecl Event_Check_Space_Anomaly(int16_t) {
        return 0;
    }

    int16_t __cdecl Event_Check_Space_Anomaly_At_Star(int16_t) {
        return 0;
    }
}

namespace GEO {
    int32_t __cdecl Parsecs_Between_Stars(int16_t, int16_t) {
        return 0;
    }
}

namespace MSG_ {
    void __cdecl Add_Msg(s_MSG msg, int16_t player_idx) {
        TEST_SETTLER::messages.emplace_back(player_idx, msg);
    }
}