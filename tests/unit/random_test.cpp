#include "pch.h"

#include "doctest/doctest.h"
#include "game/legacy_ids.h"

using game::id_ship;

DOCTEST_TEST_CASE("world RNG preserves classic draws and seed advancement") {
    game::s_game_state world;
    const uint32_t expected[] = {1, 828, 653, 838, 54, 759};
    DOCTEST_CHECK(game_random::Random(world, 0) == 1);
    DOCTEST_CHECK(world.random_seed == 0);
    for (uint32_t value : expected) DOCTEST_CHECK(game_random::Random(world, 1000) == value);
    DOCTEST_CHECK(world.random_seed == 3256818826u);
}

DOCTEST_TEST_CASE("cosmetic draws stay in range and leave the rules seed alone") {
    game::s_game_state world;
    world.random_seed = 12345;
    DOCTEST_CHECK(game_random::Cosmetic_Random(0) == 1);
    uint32_t first = game_random::Cosmetic_Random(UINT32_MAX);
    DOCTEST_CHECK(game_random::Cosmetic_Random(UINT32_MAX) != first);
    for (int i = 0; i < 100; ++i) {
        const uint32_t value = game_random::Cosmetic_Random(5);
        DOCTEST_CHECK(value >= 1);
        DOCTEST_CHECK(value <= 5);
    }
    DOCTEST_CHECK(world.random_seed == 12345);
}

DOCTEST_TEST_CASE("detached rules draws mutate only their own world") {
    game::s_game_state sentinel;
    sentinel.random_seed = 12345;
    auto world = std::make_unique<game::s_game_state>();
    DOCTEST_CHECK(game_random::Random(*world, 0) == 1);
    DOCTEST_CHECK(world->random_seed == 0);
    DOCTEST_CHECK(game_random::Random(*world, 1000) == 1);
    DOCTEST_CHECK(world->random_seed == 12345);
    DOCTEST_CHECK(game_random::Random(*world, 1000) == 828);
    DOCTEST_CHECK(world->random_seed == 3554416254u);
    DOCTEST_CHECK(sentinel.random_seed == 12345);
}

DOCTEST_TEST_CASE("weighted choices use the world RNG with explicit absence and fixed-width positions") {
    game::s_game_state world;
    const uint16_t zero[] = {0, 0};
    DOCTEST_CHECK_FALSE(RUSS::Choose_Weighted_Index_U16(world, zero, 2));
    DOCTEST_CHECK(world.random_seed == 0);

    const uint16_t weights[] = {0, 5, 0, 7};
    DOCTEST_CHECK(RUSS::Choose_Weighted_Index_U16(world, weights, 4) == 1);
    DOCTEST_CHECK(RUSS::Choose_Weighted_Index_U16(world, weights, 4) == 3);
    DOCTEST_CHECK(world.random_seed == 3554416254u);

    std::vector<uint16_t> large(40000);
    large.back() = 1;
    DOCTEST_CHECK(RUSS::Choose_Weighted_Index_U16(world, large.data(), 40000) == 39999);
}

DOCTEST_TEST_CASE("typed ship ID shuffling keeps the legacy permutation and RNG consumption") {
    int16_t old_ids[] = {0, 1, 2, 3, 4, 5};
    id_ship ids[] = {game::id_ship{0}, game::id_ship{1}, game::id_ship{2}, game::id_ship{3}, game::id_ship{4}, game::id_ship{5}};
    const uint32_t expected[] = {4, 0, 1, 5, 3, 2};
    game::s_game_state world;
    world.random_seed = 42;
    RUSS::Shuffle_Sint(world, old_ids, 6);
    const uint32_t legacy_seed = world.random_seed;
    world.random_seed = 42;
    game_random::Shuffle<game::id_ship>(world, ids);
    for (uint32_t i = 0; i < 6; ++i) {
        DOCTEST_CHECK(ids[i] == game::id_ship{static_cast<uint32_t>(expected[i])});
        DOCTEST_CHECK(ids[i] == game::id_ship{static_cast<uint32_t>(old_ids[i])});
    }
    DOCTEST_CHECK(world.random_seed == legacy_seed);
    DOCTEST_CHECK(world.random_seed == 2219150180u);
}

DOCTEST_TEST_CASE("weighted choice helpers and legacy return conventions share the world RNG stream") {
    game::s_game_state world;
    uint8_t bytes[] = {0, 5, 0, 7};
    uint16_t shorts[] = {0, 5, 0, 7};
    uint32_t ints[] = {0, 5, 0, 7};
    DOCTEST_CHECK(RUSS::Choose_Weighted_Index_U8(world, bytes, 4) == 1);
    DOCTEST_CHECK(RUSS::Choose_Weighted_Index_U32(world, ints, 4) == 3);
    const uint32_t seed = world.random_seed;

    world.random_seed = 0;
    DOCTEST_CHECK(RUSS::Get_Weighted_Choice_Char(world, bytes, 4) == 1);
    DOCTEST_CHECK(RUSS::Get_Weighted_Choice_Short(world, shorts, 4) == 3);
    DOCTEST_CHECK(world.random_seed == seed);

    world.random_seed = 0;
    DOCTEST_CHECK(RUSS::Get_Weighted_Choice_Int(world, ints, 4) == 1);
    DOCTEST_CHECK(game_random::Random(world, 12) == 10);
    DOCTEST_CHECK(world.random_seed == seed);

    DOCTEST_CHECK_FALSE(RUSS::Choose_Weighted_Index_U8(world, bytes, 0));
    DOCTEST_CHECK_FALSE(RUSS::Choose_Weighted_Index_U32(world, ints, 0));
    DOCTEST_CHECK(world.random_seed == seed);
}

DOCTEST_TEST_CASE("typed star ID shuffling keeps the legacy permutation and RNG consumption") {
    int16_t indices[] = {0, 1, 2, 3, 4, 5};
    game::id_star ids[] = {game::id_star{0}, game::id_star{1}, game::id_star{2}, game::id_star{3}, game::id_star{4}, game::id_star{5}};
    game::s_game_state world;
    world.random_seed = 42;
    RUSS::Shuffle_Sint(world, indices, 6);
    const uint32_t legacy_seed = world.random_seed;
    world.random_seed = 42;
    game_random::Shuffle<game::id_star>(world, ids);
    for (size_t i = 0; i < std::size(ids); ++i) DOCTEST_CHECK(ids[i] == game::id_star{static_cast<uint32_t>(indices[i])});
    DOCTEST_CHECK(world.random_seed == legacy_seed);
}
