#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/game_state.h"

#include "doctest/doctest.h"

namespace TEST_AIDUDES {
    extern bool colony_researching;
    AIDATA::s_state* State_();
    aidudes::s_ai_colony_context Context_(game::s_game_state& world);
    void Reset_(game::s_game_state& world);
    void Reset_Maintenance_Scrap_(game::s_game_state& world, bool add_replacement);
    std::span<const int32_t, MAX_SHIPS> Ship_Worths_();
    void Reset_Maintenance_Scrap_With_Incomparable_Replacements_(game::s_game_state& world);
    void Reset_Doom_Star_Update_(game::s_game_state& world);
    void Reset_Doom_Star_Refit_(game::s_game_state& world);
    int Pre_Import_Calls_();
    int8_t Status_During_Recalculation_();
    int16_t Pooled_Officer_();
    bool Doom_Star_Strategic_Mode_();
    int Doom_Star_Load_Count_();
} // namespace TEST_AIDUDES

DOCTEST_TEST_CASE("blockaded event-research colonies assign non-farmers to science") {
    game::s_game_state world;
    TEST_AIDUDES::Reset_(world);
    TEST_AIDUDES::colony_researching = true;
    test_colonies::Record(0, world).food2_per_farmer = 0;
    AIDATA::s_colony_assignment info = {};
    info.colony_id = game::id_colony{0};
    aidudes::Do_Blockaded_Colony(&world, &info);
    DOCTEST_CHECK(info.cur_pop_idx == 1);
    DOCTEST_CHECK(test_colonies::Record(0, world).pop[0].profession == POP::PROF_SCIENTIST);
    DOCTEST_CHECK(test_colonies::Record(0, world).pop[0].assigned);
    TEST_AIDUDES::Reset_(world);
}

DOCTEST_TEST_CASE("blockaded colony stops assigning farmers when recalculation disables farming") {
    game::s_game_state world;
    TEST_AIDUDES::Reset_(world);

    AIDATA::s_colony_assignment colony_info = {};
    colony_info.colony_id = game::id_colony{0};

    aidudes::Do_Blockaded_Colony(&world, &colony_info);

    DOCTEST_CHECK(TEST_AIDUDES::Pre_Import_Calls_() == 2);
    DOCTEST_CHECK(colony_info.cur_pop_idx == 1);
    DOCTEST_CHECK(POP::Is_Worker(test_colonies::Record(0, world).pop[0]));
    DOCTEST_CHECK(test_colonies::Record(0, world).pop[0].assigned);
}

DOCTEST_TEST_CASE("maintenance marks a ship scrapped before recalculation and reassigns its officer") {
    game::s_game owner;
    auto& world = owner.world;
    auto ships = test_ships::Rows(world);
    TEST_AIDUDES::Reset_Maintenance_Scrap_(world, true);

    maintain::Kill_Ships(owner, game::id_player{0}, false, false, SHIP_TYPE_COMBAT, TEST_AIDUDES::Ship_Worths_());

    DOCTEST_CHECK(TEST_AIDUDES::Status_During_Recalculation_() == 7);
    DOCTEST_CHECK(ships[0].status == 7);
    DOCTEST_CHECK(ships[0].officer_id == game::NO_LEADER);
    DOCTEST_CHECK((ships[1].officer_id == game::id_leader{0}));
    DOCTEST_CHECK(world.leaders[0].ship_location == world.ship_slots[1]);
    DOCTEST_CHECK(TEST_AIDUDES::Pooled_Officer_() == -1);
}

DOCTEST_TEST_CASE("maintenance considers officer replacements in descending ship order") {
    game::s_game owner;
    auto& world = owner.world;
    auto ships = test_ships::Rows(world);
    TEST_AIDUDES::Reset_Maintenance_Scrap_With_Incomparable_Replacements_(world);

    maintain::Kill_Ships(owner, game::id_player{0}, false, false, SHIP_TYPE_COMBAT, TEST_AIDUDES::Ship_Worths_());

    DOCTEST_CHECK(TEST_AIDUDES::Status_During_Recalculation_() == 7);
    DOCTEST_CHECK(ships[0].officer_id == game::NO_LEADER);
    DOCTEST_CHECK((ships[1].officer_id == game::NO_LEADER));
    DOCTEST_CHECK((ships[2].officer_id == game::id_leader{0}));
    DOCTEST_CHECK(world.leaders[0].ship_location == world.ship_slots[2]);
    DOCTEST_CHECK(TEST_AIDUDES::Pooled_Officer_() == -1);
}

DOCTEST_TEST_CASE("maintenance pools an officer when the scrapped ship has no replacement") {
    game::s_game owner;
    auto& world = owner.world;
    TEST_AIDUDES::Reset_Maintenance_Scrap_(world, false);

    maintain::Kill_Ships(owner, game::id_player{0}, false, false, SHIP_TYPE_COMBAT, TEST_AIDUDES::Ship_Worths_());

    DOCTEST_CHECK(TEST_AIDUDES::Status_During_Recalculation_() == 7);
    DOCTEST_CHECK(test_ships::Rows(world)[0].officer_id == game::NO_LEADER);
    DOCTEST_CHECK(world.leaders[0].location == -1);
    DOCTEST_CHECK(TEST_AIDUDES::Pooled_Officer_() == 0);
}

DOCTEST_TEST_CASE("maintenance scraps the first eligible slot when ship worths tie") {
    auto owner = std::make_unique<game::s_game>();
    auto ships = test_ships::Rows(owner->world);
    TEST_AIDUDES::Reset_Maintenance_Scrap_(owner->world, true);
    const int32_t worths[MAX_SHIPS]{};
    maintain::Kill_Ships(*owner, game::id_player{0}, false, false, SHIP_TYPE_COMBAT, worths);
    DOCTEST_CHECK(ships[0].status == 7);
    DOCTEST_CHECK(ships[1].status != 7);
}

DOCTEST_TEST_CASE("ship scrapping uses the configured refund percentage") {
    game::s_game_state world;
    TEST_AIDUDES::Reset_Maintenance_Scrap_(world, false);

    maintain::ship_scrap_refund_percent = 25;
    DOCTEST_CHECK(maintain::Ship_Scrap_Value(world, test_ships::Rows(world)[0]) == 10);

    maintain::ship_scrap_refund_percent = 50;
    DOCTEST_CHECK(maintain::Ship_Scrap_Value(world, test_ships::Rows(world)[0]) == 20);

    maintain::ship_scrap_refund_percent = 25;
}

DOCTEST_TEST_CASE("AI queued Doom Star updates use strategic designs") {
    game::s_game owner;
    auto& world = owner.world;
    TEST_AIDUDES::Reset_Doom_Star_Update_(world);

    auto context = TEST_AIDUDES::Context_(world);
    aidudes::Keep_Ship_Designs_Up_To_Date(owner, &context);

    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Load_Count_() == 1);
    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Strategic_Mode_());
    DOCTEST_CHECK(test_ships::Rows(world)[0].d.ship_type == SHIP_TYPE_COMBAT);
    DOCTEST_CHECK(test_ships::Rows(world)[0].d.size == SHIP_SIZE_DOOM_STAR);
}

DOCTEST_TEST_CASE("AI queued design update follows a ship key across row changes") {
    game::s_game owner;
    auto& state = owner.world;
    TEST_AIDUDES::Reset_Doom_Star_Update_(state);
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90003;
    const game::id_ship key{90000};
    test_ships::Rows(state).Set_Key_At_Row(0, key);
    test_ships::Rows(state).Set_Key_At_Row(1, game::id_ship{90001});
    test_colonies::Record(0, state).producing[0] = game::Queued_Ship_Product(key);
    auto context = TEST_AIDUDES::Context_(state);

    test_ships::Rows(state).Swap_Rows(0, 1);
    const auto unrelated = test_ships::Rows(state)[0];
    aidudes::Keep_Ship_Designs_Up_To_Date(owner, &context);
    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Load_Count_() == 1);
    DOCTEST_CHECK(test_ships::Rows(state)[0] == unrelated);

    test_ships::Rows(state).Set_Key_At_Row(1, game::id_ship{90002});
    const auto replacement = test_ships::Rows(state)[1];
    aidudes::Keep_Ship_Designs_Up_To_Date(owner, &context);
    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Load_Count_() == 1);
    DOCTEST_CHECK(test_ships::Rows(state)[1] == replacement);
}

DOCTEST_TEST_CASE("AI Doom Star upgrade refits use strategic designs") {
    game::s_game owner;
    auto& world = owner.world;
    TEST_AIDUDES::Reset_Doom_Star_Refit_(world);

    auto context = TEST_AIDUDES::Context_(world);
    aidudes::Do_Ship_Upgrade_Cheats(TEST_AIDUDES::State_(), owner, &context);

    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Load_Count_() == 1);
    DOCTEST_CHECK(TEST_AIDUDES::Doom_Star_Strategic_Mode_());
    DOCTEST_CHECK(test_ships::Rows(world)[0].d.ship_type == SHIP_TYPE_COMBAT);
    DOCTEST_CHECK(test_ships::Rows(world)[0].d.size == SHIP_SIZE_DOOM_STAR);
}
