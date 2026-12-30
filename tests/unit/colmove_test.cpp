#include "pch.h"
#include "../fixtures/colony_roster.h"

#include "doctest/doctest.h"
#include "game/colmove.h"

namespace TEST_COLMOVE {
    extern int16_t help_call_count;
    extern int16_t settle_call_count;
    extern int16_t confirmation_count;
    extern bool accept_transfer;
    extern bool advance_date_on_confirmation;
    extern std::vector<int16_t> transfer_delays;

    void Reset_();
}

DOCTEST_TEST_CASE("farmer job change enforces farm capacity outside transfer") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).max_farms = 0;
    test_colonies::Record(0).pop[0].profession = POP::PROF_WORKER;
    test_colonies::Record(0).pop[0].assigned = true;

    DOCTEST_CHECK(COLMOVE::Give_Colonist_New_Job(game::current_state, game::id_colony{0}, 0, ECON_FOOD, false) == 0);
    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 1);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_WORKER);
}

DOCTEST_TEST_CASE("farmer job change ignores source farm capacity during transfer") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).max_farms = 0;
    test_colonies::Record(0).pop[0].profession = POP::PROF_WORKER;
    test_colonies::Record(0).pop[0].assigned = true;

    DOCTEST_CHECK(COLMOVE::Give_Colonist_New_Job(game::current_state, game::id_colony{0}, 0, ECON_FOOD, true) == 1);
    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 0);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_FARMER);
}

DOCTEST_TEST_CASE("same-colony cluster reassignment enforces farm capacity") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).max_farms = 0;
    test_colonies::Record(0).pop[0].profession = POP::PROF_WORKER;
    COLMOVE::cluster_colony_n = game::id_colony{0};

    COLMOVE::Send_Cluster(game::current_state, game::id_colony{0}, ECON_FOOD);

    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 1);
    DOCTEST_CHECK(TEST_COLMOVE::settle_call_count == 0);
    DOCTEST_CHECK(test_colonies::Record(0).pop[0].profession == POP::PROF_WORKER);
}

DOCTEST_TEST_CASE("inter-colony cluster transfer ignores source farm capacity") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).max_farms = 0;
    test_colonies::Record(0).pop[0].profession = POP::PROF_WORKER;
    test_colonies::Record(1).max_farms = UINT8_MAX;
    COLMOVE::cluster_colony_n = game::id_colony{0};

    COLMOVE::Send_Cluster(game::current_state, game::id_colony{1}, ECON_FOOD);

    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 0);
    DOCTEST_CHECK(TEST_COLMOVE::settle_call_count == 1);
    DOCTEST_CHECK(test_colonies::Record(0).n_pops == 0);
    DOCTEST_CHECK(test_colonies::Record(1).n_pops == 1);
    DOCTEST_CHECK(test_colonies::Record(1).pop[0].profession == POP::PROF_FARMER);
}

DOCTEST_TEST_CASE("live population orders call the dialog and preserve partial progress") {
    TEST_COLMOVE::Reset_();
    auto& world = game::current_state;
    auto& source = test_colonies::Record(0, world);
    auto& destination = test_colonies::Record(1, world);
    source.n_pops = 3;
    source.pop[0].profession = POP::PROF_WORKER;
    source.pop[1].profession = POP::PROF_FARMER;
    source.pop[2].profession = POP::PROF_SCIENTIST;
    constexpr std::array<int16_t, 3> selected{2, 0, 2};
    constexpr game::id_colony from{0}, to{1};
    s_settler_settle_result transfer{};
    using stop = COLMOVE::e_population_order_stop;
    DOCTEST_SUBCASE("same warning prompts once and selected rows follow compaction") {
        TEST_COLMOVE::transfer_delays = {2, 2};
        const auto result = COLMOVE::Apply_Population_Order(world, from, to, selected, -1, transfer);
        DOCTEST_CHECK(result.stop == stop::complete);
        DOCTEST_CHECK(result.processed == 2);
        DOCTEST_CHECK(TEST_COLMOVE::confirmation_count == 1);
        DOCTEST_CHECK(source.n_pops == 1);
        DOCTEST_CHECK(destination.n_pops == 2);
        DOCTEST_CHECK(destination.pop[0].profession == POP::PROF_WORKER);
        DOCTEST_CHECK(destination.pop[1].profession == POP::PROF_SCIENTIST);
    }
    DOCTEST_SUBCASE("later blocked transfer leaves completed transfer in place") {
        TEST_COLMOVE::transfer_delays = {2, -1};
        const auto result = COLMOVE::Apply_Population_Order(world, from, to, selected, -1, transfer);
        DOCTEST_CHECK(result.stop == stop::transfer_blocked);
        DOCTEST_CHECK(result.processed == 1);
        DOCTEST_CHECK(TEST_COLMOVE::confirmation_count == 1);
        DOCTEST_CHECK(source.n_pops == 2);
        DOCTEST_CHECK(destination.n_pops == 1);
    }
    DOCTEST_SUBCASE("declining a later prompt keeps earlier immediate transfers") {
        TEST_COLMOVE::transfer_delays = {0, 2};
        TEST_COLMOVE::accept_transfer = false;
        const auto result = COLMOVE::Apply_Population_Order(world, from, to, selected, -1, transfer);
        DOCTEST_CHECK(result.stop == stop::declined);
        DOCTEST_CHECK(result.processed == 1);
        DOCTEST_CHECK_FALSE(transfer.can_settle);
        DOCTEST_CHECK(TEST_COLMOVE::confirmation_count == 1);
        DOCTEST_CHECK(source.n_pops == 2);
        DOCTEST_CHECK(destination.n_pops == 1);
    }
    DOCTEST_SUBCASE("an update during confirmation invalidates the pending transfer") {
        TEST_COLMOVE::transfer_delays = {2};
        TEST_COLMOVE::advance_date_on_confirmation = true;
        const auto result = COLMOVE::Apply_Population_Order(world, from, to, selected, -1, transfer);
        DOCTEST_CHECK(result.stop == stop::changed);
        DOCTEST_CHECK(result.processed == 0);
        DOCTEST_CHECK(TEST_COLMOVE::confirmation_count == 1);
        DOCTEST_CHECK(source.n_pops == 3);
        DOCTEST_CHECK(destination.n_pops == 0);
    }
}

DOCTEST_TEST_CASE("native population transfer requires the configured policy") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).pop[0].group = POP::RACE_NATIVE;

    COLMOVE::Get_Cluster(game::current_state, game::id_colony{0}, 0);

    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 1);
    DOCTEST_CHECK(COLMOVE::cluster_colony_n == game::NO_COLONY);

    COLMOVE::native_population_transfer = true;
    COLMOVE::Get_Cluster(game::current_state, game::id_colony{0}, 0);

    DOCTEST_CHECK(TEST_COLMOVE::help_call_count == 1);
    DOCTEST_CHECK(COLMOVE::cluster_colony_n == game::id_colony{0});
}

DOCTEST_TEST_CASE("clearing an inactive cluster does not access a colony") {
    TEST_COLMOVE::Reset_();
    test_colonies::Record(0).n_pops = 1;
    test_colonies::Record(0).pop[0].assigned = false;
    COLMOVE::Clear_Cluster(game::current_state);
    DOCTEST_CHECK(COLMOVE::cluster_colony_n == game::NO_COLONY);
    DOCTEST_CHECK_FALSE(test_colonies::Record(0).pop[0].assigned);
}
