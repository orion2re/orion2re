#include "pch.h"

#include "doctest/doctest.h"
#include "game/npcdiplo.h"

namespace TEST_NPCDIPLO {
    void Reset_(game::s_game_state& world);
    void Set_Player_May_Get_Tech_(bool may_get);
    void Set_Tech_Value_(int32_t value);
    void Set_Tech_Value_For_App_(int16_t app, int32_t value);
}

DOCTEST_TEST_CASE("AI treaty scoring counts trade and research independently") {
    DOCTEST_CHECK(npcdiplo::Existing_Agreement_Score(false, false) == 0);
    DOCTEST_CHECK(npcdiplo::Existing_Agreement_Score(true, false) == 10);
    DOCTEST_CHECK(npcdiplo::Existing_Agreement_Score(false, true) == 10);
    DOCTEST_CHECK(npcdiplo::Existing_Agreement_Score(true, true) == 20);
}

namespace {
    struct s_diplomacy_fixture {
        game::s_game_state world;

        s_diplomacy_fixture() { TEST_NPCDIPLO::Reset_(world); }

        void Prepare_Human_Trade_() {
            world.players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
            world.players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
            world.players[1].tech_applications[0] = TECH_RESEARCH_STATUS_RESEARCHED;
        }

        int16_t Get_Differential_Tech_Count_(uint8_t* tech_indices, int32_t* tech_values) {
            int16_t tech_count = 0;
            npcdiplo::Get_Differential_Tech_List(world,
                game::id_player{0}, game::id_player{1}, 0, UINT32_MAX, tech_indices, tech_values, &tech_count, 0);
            return tech_count;
        }
    };
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "human technology trade includes eligible zero-valued technology") {
    Prepare_Human_Trade_();
    uint8_t tech_indices[TECH_APP_COUNT] = {};
    int32_t tech_values[TECH_APP_COUNT] = {};

    int16_t tech_count = Get_Differential_Tech_Count_(tech_indices, tech_values);

    DOCTEST_REQUIRE(tech_count == 1);
    DOCTEST_CHECK(tech_indices[0] == 0);
    DOCTEST_CHECK(tech_values[0] == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "human technology trade preserves hard zero results") {
    Prepare_Human_Trade_();
    uint8_t tech_indices[TECH_APP_COUNT] = {};
    int32_t tech_values[TECH_APP_COUNT] = {};

    TEST_NPCDIPLO::Set_Player_May_Get_Tech_(false);
    DOCTEST_CHECK(Get_Differential_Tech_Count_(tech_indices, tech_values) == 0);

    TEST_NPCDIPLO::Set_Player_May_Get_Tech_(true);
    world.players[0].tech_applications[0] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(Get_Differential_Tech_Count_(tech_indices, tech_values) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "AI technology trade still omits zero-valued technology") {
    Prepare_Human_Trade_();
    world.players[1].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    uint8_t tech_indices[TECH_APP_COUNT] = {};
    int32_t tech_values[TECH_APP_COUNT] = {};

    DOCTEST_CHECK(Get_Differential_Tech_Count_(tech_indices, tech_values) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "human technology trade preserves nonzero valuation") {
    Prepare_Human_Trade_();
    TEST_NPCDIPLO::Set_Tech_Value_(137);
    uint8_t tech_indices[TECH_APP_COUNT] = {};
    int32_t tech_values[TECH_APP_COUNT] = {};

    int16_t tech_count = Get_Differential_Tech_Count_(tech_indices, tech_values);

    DOCTEST_REQUIRE(tech_count == 1);
    DOCTEST_CHECK(tech_values[0] == 137);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "AI surrender delay gates surrender evaluation") {
    struct s_delay_scope {
        uint16_t saved = npcdiplo::ai_surrender_delay;
        ~s_delay_scope() { npcdiplo::ai_surrender_delay = saved; }
    } scope;
    world.players[0].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    world.players[1].objectives = PLAYER_OBJECTIVE_DIPLOMATIC;
    world.players[0].total_pop = 1;
    world.players[1].total_pop = 100;
    world.players[0].contact.set_slot(1);

    npcdiplo::ai_surrender_delay = 150;
    world.stardate = 35149;
    DOCTEST_CHECK(npcdiplo::NPC_Surrender_Check(world, game::id_player{0}) == game::NO_PLAYER);

    npcdiplo::ai_surrender_delay = 149;
    DOCTEST_CHECK(npcdiplo::NPC_Surrender_Check(world, game::id_player{0}) == game::id_player{1});
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "technology trade sorts multiple eligible applications by value") {
    const int16_t apps[] = {TECH_APP_NUCLEAR_DRIVE, TECH_APP_NUCLEAR_MISSILE, TECH_APP_NUCLEAR_BOMB};
    const int32_t values[] = {10, 30, 20};
    for (int i = 0; i < 3; ++i) {
        world.players[1].tech_applications[apps[i]] = TECH_RESEARCH_STATUS_RESEARCHED;
        TEST_NPCDIPLO::Set_Tech_Value_For_App_(apps[i], values[i]);
    }
    uint8_t indices[TECH_APP_COUNT] = {};
    int32_t sorted_values[TECH_APP_COUNT] = {};
    int16_t count = 0;
    npcdiplo::Get_Differential_Tech_List(world, game::id_player{0}, game::id_player{1}, 0, UINT32_MAX, indices, sorted_values, &count, 1);
    DOCTEST_REQUIRE(count == 3);
    DOCTEST_CHECK(indices[0] == apps[1]);
    DOCTEST_CHECK(indices[1] == apps[2]);
    DOCTEST_CHECK(indices[2] == apps[0]);
    DOCTEST_CHECK(sorted_values[0] == 30);
    DOCTEST_CHECK(sorted_values[1] == 20);
    DOCTEST_CHECK(sorted_values[2] == 10);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_fixture, "differential trade passes keep their own prepared competition scores") {
    Prepare_Human_Trade_();
    uint8_t indices[TECH_APP_COUNT]{};
    int32_t values[TECH_APP_COUNT]{};
    int16_t count = 0;
    newtech::s_competition_scores first;
    newtech::s_competition_scores second;
    npcdiplo::Get_Differential_Tech_List(world, game::id_player{0}, game::id_player{1}, 0, UINT32_MAX,
        indices, values, &count, 1, &first);
    npcdiplo::Get_Differential_Tech_List(world, game::id_player{1}, game::id_player{0}, 0, UINT32_MAX,
        indices, values, &count, 1, &second);

    DOCTEST_CHECK(first.categories[0] == 1);
    DOCTEST_CHECK(second.categories[0] == 2);
}
