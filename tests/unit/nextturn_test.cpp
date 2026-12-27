#include "pch.h"

#include <ostream>

#include "doctest/doctest.h"
#include "game/nextturn.h"

namespace TEST_NEXTTURN {
    extern bool invalid_inputs;
    extern int32_t turn_side_effects;
    extern std::vector<std::string> ai_service_order;
    extern std::vector<std::string> bookkeeping_order;
    extern int32_t observed_event_bc;
    extern int32_t observed_event_research;
    extern bool colony_changes_saw_current_economy;
    extern bool pirate_raid_was_eligible;
    extern bool computer_virus_was_eligible;
    extern int16_t officer_check_order[MAX_PLAYERS];
    extern int16_t officer_check_count;
    extern int16_t officer_offer_player;
    extern bool colony_calculation_population_growth_scope[2];

    void Reset_();
}

DOCTEST_TEST_CASE("invalid AI inputs reject a turn before any turn side effects") {
    TEST_NEXTTURN::Reset_();
    TEST_NEXTTURN::invalid_inputs = true;
    MOX::game_type = 0;
    const auto stardate = game::current_state.stardate;
    DOCTEST_CHECK_FALSE(NEXTTURN::Next_Turn_Calc());
    DOCTEST_CHECK(TEST_NEXTTURN::turn_side_effects == 0);
    DOCTEST_CHECK(game::current_state.stardate == stardate);
    DOCTEST_CHECK(TEST_NEXTTURN::ai_service_order.empty());
}

DOCTEST_TEST_CASE("turn orchestration services the application around the AI pass") {
    TEST_NEXTTURN::Reset_();
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc());
    DOCTEST_CHECK(TEST_NEXTTURN::ai_service_order ==
        std::vector<std::string>{"service", "ai_data", "ai_tech", "service"});
}

DOCTEST_TEST_CASE("turn bookkeeping preserves the Council checkpoint and report order") {
    TEST_NEXTTURN::Reset_();
    MOX::game_type = 0;
    RUSS::all_ai_game = 0;
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc());
    DOCTEST_CHECK(TEST_NEXTTURN::bookkeeping_order == std::vector<std::string>{
        "messages", "reports", "events", "blockades", "settlers", "reservations", "diplomacy",
        "council", "recruitment", "ongoing notices", "transit notices", "history"});
    DOCTEST_CHECK(game::current_state.stardate == 35001);
}

DOCTEST_TEST_CASE("live profiling uses the production phases and only precombat stops before encounters") {
    using t_phases = std::vector<std::string_view>;
    const auto record = [](void* context, const char* name) { static_cast<t_phases*>(context)->push_back(name); };
    const t_phases early{"prepare", "ai_data", "diplomacy", "leaders", "colony_ai", "movement_ai",
        "colonization_research", "production_movement", "spy_colony_calculation", "apply_changes"};

    TEST_NEXTTURN::Reset_();
    t_phases phases;
    DOCTEST_REQUIRE(NEXTTURN::Profile_Live_Turn(true, record, &phases));
    DOCTEST_CHECK(phases == early);
    DOCTEST_CHECK(game::current_state.stardate == 35000);
    DOCTEST_CHECK(TEST_NEXTTURN::bookkeeping_order == std::vector<std::string>{"messages", "reports"});

    TEST_NEXTTURN::Reset_();
    const auto initial = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc());
    const auto expected = std::make_unique<game::s_game_state>(game::current_state);
    const auto bookkeeping = TEST_NEXTTURN::bookkeeping_order;
    TEST_NEXTTURN::Reset_();
    game::current_state = *initial;
    phases.clear();
    DOCTEST_REQUIRE(NEXTTURN::Profile_Live_Turn(false, record, &phases));
    auto all = early;
    all.insert(all.end(), {"encounters", "events_council_finalize"});
    DOCTEST_CHECK(phases == all);
    DOCTEST_CHECK(game::current_state == *expected);
    DOCTEST_CHECK(TEST_NEXTTURN::bookkeeping_order == bookkeeping);
}

DOCTEST_TEST_CASE("network population growth is scoped to the elected host calculation") {
    TEST_NEXTTURN::Reset_();
    NETMOX::net.local_net_id = 17;
    NETMOX::net.net_host_id = 17;

    NEXTTURN::Next_Turn_Calc();

    DOCTEST_CHECK(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[0]);
    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[1]);

    TEST_NEXTTURN::Reset_();
    NETMOX::net.local_net_id = 17;
    NETMOX::net.net_host_id = 23;

    NEXTTURN::Next_Turn_Calc();

    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[0]);
    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[1]);
}

DOCTEST_TEST_CASE("next turn applies current economy before colony changes and event selection") {
    TEST_NEXTTURN::Reset_();

    NEXTTURN::Next_Turn_Calc();

    DOCTEST_CHECK(TEST_NEXTTURN::colony_changes_saw_current_economy);
    DOCTEST_CHECK(TEST_NEXTTURN::observed_event_bc == 110);
    DOCTEST_CHECK(TEST_NEXTTURN::observed_event_research == 12);
    DOCTEST_CHECK(TEST_NEXTTURN::pirate_raid_was_eligible);
    DOCTEST_CHECK(TEST_NEXTTURN::computer_virus_was_eligible);
}

DOCTEST_TEST_CASE("leader hire selection preserves interleaved RNG order") {
    TEST_NEXTTURN::Reset_();
    game::current_state.player_count = 4;
    game_random::Set_Random_Seed(3);

    NEXTTURN::Next_Turn_Calc();

    DOCTEST_REQUIRE(TEST_NEXTTURN::officer_check_count == 4);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[0] == 3);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[1] == 0);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[2] == 2);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[3] == 1);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_offer_player == -1);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 1018653819u);
}
