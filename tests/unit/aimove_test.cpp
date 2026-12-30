#include "pch.h"
#include "../fixtures/ship_rows.h"

#include "doctest/doctest.h"
#include "game/aimove.h"

namespace TEST_AIMOVE {
    void Reset_(game::s_game_state& world);
    int16_t Spawn_Count_();
    void Set_Wandering_Eel_Count_(game::s_game_state& world, int16_t count);
    void Set_Npc_(game::s_game_state& world, int8_t owner, uint8_t strategic_speed);
    int Move_Attempt_Count_();
}

DOCTEST_TEST_CASE("wandering Eels reproduce at the configured interval") {
    game::s_game_state world;
    TEST_AIMOVE::Reset_(world);
    AIMOVE::rules.eel_spawn_frequency = 3;

    AIMOVE::Move_NPCs(world);
    DOCTEST_CHECK((test_ships::Rows(world)[0].d.date_of_design == 1));
    DOCTEST_CHECK(TEST_AIMOVE::Spawn_Count_() == 0);

    AIMOVE::Move_NPCs(world);
    DOCTEST_CHECK((test_ships::Rows(world)[0].d.date_of_design == 2));
    DOCTEST_CHECK(TEST_AIMOVE::Spawn_Count_() == 0);

    AIMOVE::Move_NPCs(world);
    DOCTEST_CHECK((test_ships::Rows(world)[0].d.date_of_design == 0));
    DOCTEST_CHECK(TEST_AIMOVE::Spawn_Count_() == 1);
    DOCTEST_CHECK(test_ships::Rows(world)[1].d.date_of_design == 0);
}

DOCTEST_TEST_CASE("wandering Eels respect the configured population cap") {
    game::s_game_state world;
    TEST_AIMOVE::Reset_(world);
    TEST_AIMOVE::Set_Wandering_Eel_Count_(world, 4);
    AIMOVE::rules.eel_spawn_frequency = 1;
    AIMOVE::rules.max_eels = 4;

    AIMOVE::Move_NPCs(world);
    DOCTEST_CHECK(TEST_AIMOVE::Spawn_Count_() == 0);

    AIMOVE::rules.max_eels = 5;
    AIMOVE::Move_NPCs(world);
    DOCTEST_CHECK(TEST_AIMOVE::Spawn_Count_() == 1);
}

DOCTEST_TEST_CASE("zero design speed excludes retained monsters from NPC movement") {
    game::s_game_state world;
    TEST_AIMOVE::Reset_(world);
    TEST_AIMOVE::Set_Npc_(world, NONPLAYER_SHIP_TYPE_CRYSTAL, 0);

    AIMOVE::Move_NPCs(world);

    DOCTEST_CHECK(TEST_AIMOVE::Move_Attempt_Count_() == 0);

    TEST_AIMOVE::Reset_(world);
    TEST_AIMOVE::Set_Npc_(world, NONPLAYER_SHIP_TYPE_CRYSTAL, 4);

    AIMOVE::Move_NPCs(world);

    DOCTEST_CHECK(TEST_AIMOVE::Move_Attempt_Count_() == 1);

    TEST_AIMOVE::Reset_(world);
    TEST_AIMOVE::Set_Npc_(world, NONPLAYER_SHIP_TYPE_CRYSTAL, UINT8_MAX);

    AIMOVE::Move_NPCs(world);

    DOCTEST_CHECK(TEST_AIMOVE::Move_Attempt_Count_() == 1);
}
