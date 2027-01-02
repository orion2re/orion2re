#include "pch.h"

#include <ostream>

#include "doctest/doctest.h"
#include "game/game_runtime.h"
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

    void Reset_(game::s_game_state& world);
}

namespace {
    struct s_turn_fixture {
        game::s_game owner;
        s_turn_fixture() { TEST_NEXTTURN::Reset_(owner.world); }
    };
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "invalid AI inputs reject a turn before any turn side effects") {
    TEST_NEXTTURN::invalid_inputs = true;
    MOX::game_type = 0;
    const auto stardate = owner.world.stardate;
    DOCTEST_CHECK_FALSE(NEXTTURN::Next_Turn_Calc(owner));
    DOCTEST_CHECK(TEST_NEXTTURN::turn_side_effects == 0);
    DOCTEST_CHECK(owner.world.stardate == stardate);
    DOCTEST_CHECK(TEST_NEXTTURN::ai_service_order.empty());
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "turn orchestration services the application around the AI pass") {
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc(owner));
    DOCTEST_CHECK(TEST_NEXTTURN::ai_service_order ==
        std::vector<std::string>{"service", "ai_data", "ai_tech", "service"});
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "turn assessments and validation resets are isolated by game") {
    auto other = std::make_unique<game::s_game>();

    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc(owner));
    DOCTEST_REQUIRE(owner.runtime != nullptr);
    DOCTEST_CHECK(owner.runtime->ai.complete);
    DOCTEST_CHECK(owner.runtime->ai.stardate == 35000);
    DOCTEST_CHECK(other->runtime == nullptr);

    TEST_NEXTTURN::Reset_(other->world);
    other->world.stardate = 35200;
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc(*other));
    DOCTEST_REQUIRE(other->runtime != nullptr);
    DOCTEST_CHECK(other->runtime->ai.complete);
    DOCTEST_CHECK(other->runtime->ai.stardate == 35200);
    DOCTEST_CHECK(owner.runtime->ai.stardate == 35000);

    TEST_NEXTTURN::invalid_inputs = true;
    DOCTEST_CHECK_FALSE(NEXTTURN::Next_Turn_Calc(owner));
    DOCTEST_CHECK_FALSE(owner.runtime->ai.initialized);
    DOCTEST_CHECK(other->runtime->ai.complete);
    DOCTEST_CHECK(other->runtime->ai.stardate == 35200);
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "turn bookkeeping preserves the Council checkpoint and report order") {
    MOX::game_type = 0;
    RUSS::all_ai_game = 0;
    DOCTEST_REQUIRE(NEXTTURN::Next_Turn_Calc(owner));
    DOCTEST_CHECK(TEST_NEXTTURN::bookkeeping_order == std::vector<std::string>{
        "messages", "reports", "events", "blockades", "settlers", "reservations", "diplomacy",
        "council", "recruitment", "ongoing notices", "transit notices", "history"});
    DOCTEST_CHECK(owner.world.stardate == 35001);
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "network population growth is scoped to the elected host calculation") {
    NETMOX::net.local_net_id = 17;
    NETMOX::net.net_host_id = 17;

    NEXTTURN::Next_Turn_Calc(owner);

    DOCTEST_CHECK(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[0]);
    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[1]);

    TEST_NEXTTURN::Reset_(owner.world);
    NETMOX::net.local_net_id = 17;
    NETMOX::net.net_host_id = 23;

    NEXTTURN::Next_Turn_Calc(owner);

    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[0]);
    DOCTEST_CHECK_FALSE(
        TEST_NEXTTURN::colony_calculation_population_growth_scope[1]);
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "next turn applies current economy before colony changes and event selection") {

    NEXTTURN::Next_Turn_Calc(owner);

    DOCTEST_CHECK(TEST_NEXTTURN::colony_changes_saw_current_economy);
    DOCTEST_CHECK(TEST_NEXTTURN::observed_event_bc == 110);
    DOCTEST_CHECK(TEST_NEXTTURN::observed_event_research == 12);
    DOCTEST_CHECK(TEST_NEXTTURN::pirate_raid_was_eligible);
    DOCTEST_CHECK(TEST_NEXTTURN::computer_virus_was_eligible);
}

DOCTEST_TEST_CASE_FIXTURE(s_turn_fixture, "leader hire selection preserves interleaved RNG order") {
    owner.world.player_count = 4;
    owner.world.random_seed = 3;

    NEXTTURN::Next_Turn_Calc(owner);

    DOCTEST_REQUIRE(TEST_NEXTTURN::officer_check_count == 4);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[0] == 3);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[1] == 0);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[2] == 2);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_check_order[3] == 1);
    DOCTEST_CHECK(TEST_NEXTTURN::officer_offer_player == -1);
    DOCTEST_CHECK(owner.world.random_seed == 1018653819u);
}
