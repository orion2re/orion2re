#include "pch.h"

namespace {
    auto& players = game::current_state.players;
    bool player_may_get_tech;
    int32_t tech_values[TECH_APP_COUNT];
}

namespace TEST_NPCDIPLO {
    void Reset_() {
        game::current_state.stardate = 35000;
        players = ::player_roster::Make_Roster();
        game::current_state.player_count = 2;
        player_may_get_tech = true;
        memset(tech_values, 0, sizeof(tech_values));
    }

    void Set_Player_May_Get_Tech_(bool may_get) {
        player_may_get_tech = may_get;
    }

    void Set_Tech_Value_(int32_t value) {
        std::fill_n(tech_values, TECH_APP_COUNT, value);
    }

    void Set_Tech_Value_For_App_(int16_t app, int32_t value) {
        tech_values[app] = value;
    }
}

namespace MOX {

    [[maybe_unused]] const bool initial_player_count = [] { game::current_state.player_count = 2; return true; }();
    s_settings settings = {};
}

namespace COLCALC {
    bool __cdecl Player_May_Get_Tech_App(const s_player*, int) {
        return player_may_get_tech;
    }

    bool Player_May_Get_Tech_App(const s_player* player, int app, bool, bool) {
        return Player_May_Get_Tech_App(player, app);
    }

    bool May_Surrender_Empire(const game::s_game_state&, game::id_player, game::id_player) {
        return true;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t max_val) { return Random(max_val); }

    uint32_t __cdecl Random(uint32_t) {
        return 1;
    }
}

namespace newtech {
    s_competition_scores Competition_Tech_Scores(game::id_player player) {
        s_competition_scores scores;
        scores.categories[0] = static_cast<int16_t>(player.id + 1);
        return scores;
    }

    s_competition_scores Competition_Tech_Scores(const game::s_game_state&, game::id_player player) {
        return Competition_Tech_Scores(player);
    }

    int32_t Calc_Tech_Value(game::id_player, int16_t app, const s_competition_scores&) {
        return tech_values[app];
    }

    int32_t Calc_Tech_Value(const game::s_game_state&, game::id_player player, int16_t app, const s_competition_scores& scores) {
        return Calc_Tech_Value(player, app, scores);
    }
}
