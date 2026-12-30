#include "pch.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/colsum.h"

namespace TEST_COLONY_SCAN_INFO {
    void Reset_();
    const char* Output_();
    void Set_Product_Cost_(int32_t product_cost);
    void Set_Breakthrough_Chance_(int32_t chance);
    void Capture_Empire_Info_();
}

namespace {
    s_colony* Prepare_Colony_() {
        TEST_COLONY_SCAN_INFO::Reset_();

        s_colony* colony = &test_colonies::Record(0);
        colony->owner = legacy_world::Decode_Player_Slot(0);
        colony->planet_id = game::id_planet{0};
        colony->climate = PLANET_CLIMATE_TERRAN;
        colony->n_pops = 7;
        colony->pop_roundoff[0] = 250;
        colony->pop_growth[0] = 1500;
        colony->production[ECON_INDUSTRY] = 18;
        colony->maintenance[ECON_INDUSTRY] = 5;
        colony->production_spent = 40;
        colony->bought_outright = 10;

        s_planet_data* planet = &test_planets::Record(0);
        planet->size = PLANET_SIZE_MEDIUM;
        planet->gravity_class = PLANET_GRAVITY_NORMAL_G;
        planet->mineral_class = MINERAL_RESOURCE_RICH;

        s_player* player = &game::current_state.players[0];
        player->settlers_freighted = 3;
        player->settlers[0].destination = game::id_planet{0};
        player->settlers[1].destination = game::id_planet{0};
        player->settlers[2].destination = game::id_planet{1};

        TEST_COLONY_SCAN_INFO::Set_Product_Cost_(120);
        return colony;
    }
}

DOCTEST_TEST_CASE("stored production comparison is descending and ignores purchased production") {
    TEST_COLONY_SCAN_INFO::Reset_();
    test_colonies::Record(0).production_spent = 32767;
    test_colonies::Record(1).production_spent = 0;
    test_colonies::Record(1).bought_outright = 32767;

    auto& world = game::current_state;
    constexpr game::id_colony a{0}, b{1};
    DOCTEST_CHECK(COLSUM::Switched_cmp(world, 7, game::NO_COLONY, a, b) < 0);
    DOCTEST_CHECK(COLSUM::Switched_cmp(world, 7, game::NO_COLONY, b, a) > 0);
    DOCTEST_CHECK(COLSUM::Switched_cmp(world, 7, game::NO_COLONY, a, a) == 0);
    DOCTEST_CHECK(COLSUM::Switched_cmp(world, 7, game::NO_COLONY, game::NO_COLONY, a) == 0);
    DOCTEST_CHECK(COLSUM::Switched_cmp(world, 7, game::NO_COLONY, a, game::NO_COLONY) == 0);
}

DOCTEST_TEST_CASE("stored production sort keeps ties stable and allows switching to industry") {
    TEST_COLONY_SCAN_INFO::Reset_();
    game::id_colony colony_list[MAX_COLONIES];
    std::fill_n(colony_list, MAX_COLONIES, game::NO_COLONY);
    for (int16_t i = 0; i < 4; ++i) {
        colony_list[i] = game::id_colony{static_cast<uint32_t>(i)};
        test_colonies::Record(i).production[ECON_INDUSTRY] = i;
    }
    test_colonies::Record(0).production_spent = 0;
    test_colonies::Record(1).production_spent = 100;
    test_colonies::Record(2).production_spent = 32767;
    test_colonies::Record(3).production_spent = 100;
    test_colonies::Record(0).bought_outright = 32767;

    COLSUM::Sort_Col_List(game::current_state, colony_list, 7, game::NO_COLONY);

    DOCTEST_CHECK(colony_list[0] == game::id_colony{2});
    DOCTEST_CHECK(colony_list[1] == game::id_colony{1});
    DOCTEST_CHECK(colony_list[2] == game::id_colony{3});
    DOCTEST_CHECK(colony_list[3] == game::id_colony{0});
    for (int i = 4; i < MAX_COLONIES; ++i) {
        DOCTEST_CHECK(colony_list[i] == game::NO_COLONY);
    }

    COLSUM::Sort_Col_List(game::current_state, colony_list, 3, game::NO_COLONY);
    for (int i = 0; i < 4; ++i) {
        DOCTEST_CHECK(colony_list[i] == game::id_colony{static_cast<uint32_t>(3 - i)});
    }

}

DOCTEST_TEST_CASE("colony summary displays inbound population and production details") {
    Prepare_Colony_();

    COLSUM::Draw_Colony_Scan_Info(game::current_state);

    DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
        "Medium Terran \nNormal Gravity\nMineral Rich\n"
        "Population (7/20)\nEnroute (2)\n"
        "250k +1500k (1)\n50/120 +13");
}

DOCTEST_TEST_CASE("colony summary preserves negative population and net production behavior") {
    s_colony* colony = Prepare_Colony_();
    colony->pop_roundoff[0] = -250;
    colony->pop_growth[0] = -750;
    colony->production[ECON_INDUSTRY] = 3;
    colony->maintenance[ECON_INDUSTRY] = 5;

    COLSUM::Draw_Colony_Scan_Info(game::current_state);

    DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
        "\x1B" "2Medium Terran \nNormal Gravity\nMineral Rich\n"
        "Population (7/20)\nEnroute (\x1B" "22)\n"
        "-250k -750k (-2)\n50/120 +0");
}

DOCTEST_TEST_CASE("colony detail readouts fall back to English for unsupported languages") {
    const uint8_t languages[] = {5, UINT8_MAX};
    for (uint8_t language : languages) {
        Prepare_Colony_();
        MOX::settings.language = language;
        COLSUM::Draw_Colony_Scan_Info(game::current_state);
        DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
            "Medium Terran \nNormal Gravity\nMineral Rich\n"
            "Population (7/20)\nEnroute (2)\n250k +1500k (1)\n50/120 +13");

        TEST_COLONY_SCAN_INFO::Reset_();
        TEST_COLONY_SCAN_INFO::Capture_Empire_Info_();
        MOX::settings.language = language;
        game::current_state.players[0].total_pop = 42;
        game::current_state.players[0].settlers_freighted = 3;
        COLSUM::Draw_Empire_Info(game::current_state);
        DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
            "BC: 0\nIncome: 0\nPopulation: 42+3\n"
            "Freighters: 0\nFood: 0\nResearch: 0");
    }
    TEST_COLONY_SCAN_INFO::Reset_();
}

DOCTEST_TEST_CASE("colony scan details leave the output empty without an active colony") {
    TEST_COLONY_SCAN_INFO::Reset_();
    COLONY::g_colony_n = game::NO_COLONY;
    COLSUM::Draw_Colony_Scan_Info(game::current_state);
    DOCTEST_CHECK(TEST_COLONY_SCAN_INFO::Output_()[0] == '\0');
    TEST_COLONY_SCAN_INFO::Reset_();
}

DOCTEST_TEST_CASE("empire info preserves the classic population row without freighted population") {
    TEST_COLONY_SCAN_INFO::Reset_();
    TEST_COLONY_SCAN_INFO::Capture_Empire_Info_();
    game::current_state.players[0].total_pop = 42;

    COLSUM::Draw_Empire_Info(game::current_state);

    DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
        "BC: 0\nIncome: 0\nPopulation: 42\n"
        "Freighters: 0\nFood: 0\nResearch: 0");
}

DOCTEST_TEST_CASE("empire info displays resident and freighted population with fitted labels") {
    struct s_population_case {
        int16_t total_population;
        int16_t freighted_population;
        const char* expected_row;
    };

    const s_population_case cases[] = {
        {42, 3, "Population: 42+3"},
        {999, 9, "Population: 999+9"},
        {1000, 9, "Pop: 1000+9"},
        {50, 10, "Population: 50+10"},
        {99, 99, "Population: 99+99"},
        {99, 100, "Pop: 99+100"},
    };

    for (const s_population_case& test_case : cases) {
        TEST_COLONY_SCAN_INFO::Reset_();
        TEST_COLONY_SCAN_INFO::Capture_Empire_Info_();
        game::current_state.players[0].total_pop = test_case.total_population;
        game::current_state.players[0].settlers_freighted = test_case.freighted_population;

        COLSUM::Draw_Empire_Info(game::current_state);

        DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()).find(test_case.expected_row) !=
                      std::string::npos);
    }
}

DOCTEST_TEST_CASE("Empire Info displays configured research values") {
    Prepare_Colony_();
    s_player* player = &game::current_state.players[0];
    player->research_produced = 25;
    player->research_accumulated = 60;
    player->current_research_field = 1;
    TEST_COLONY_SCAN_INFO::Set_Product_Cost_(100);
    TEST_COLONY_SCAN_INFO::Set_Breakthrough_Chance_(15);

    struct s_research_value_case {
        uint8_t mode;
        const char* expected;
    };

    const s_research_value_case cases[] = {
        {COLSUM::RESEARCH_VALUE_CLASSIC, "25"},
        {COLSUM::RESEARCH_VALUE_ACCUMULATED, "85"},
        {COLSUM::RESEARCH_VALUE_REMAINING, "115"},
        {COLSUM::RESEARCH_VALUE_PERCENTAGE_1, "15%"},
        {COLSUM::RESEARCH_VALUE_PERCENTAGE_2, "15%"},
    };

    for (const s_research_value_case& test_case : cases) {
        COLSUM::print_research_value = test_case.mode;
        COLSUM::Draw_Empire_Info(game::current_state);
        DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) ==
                      test_case.expected);
    }
}

DOCTEST_TEST_CASE("Empire Info percentage modes preserve zero-chance fallbacks") {
    Prepare_Colony_();
    s_player* player = &game::current_state.players[0];
    player->research_produced = 25;
    player->research_accumulated = 60;
    player->current_research_field = 1;
    TEST_COLONY_SCAN_INFO::Set_Product_Cost_(100);
    TEST_COLONY_SCAN_INFO::Set_Breakthrough_Chance_(0);

    COLSUM::print_research_value = COLSUM::RESEARCH_VALUE_PERCENTAGE_1;
    COLSUM::Draw_Empire_Info(game::current_state);
    DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) == "25");

    COLSUM::print_research_value = COLSUM::RESEARCH_VALUE_PERCENTAGE_2;
    COLSUM::Draw_Empire_Info(game::current_state);
    DOCTEST_CHECK(std::string(TEST_COLONY_SCAN_INFO::Output_()) == "15");
}
