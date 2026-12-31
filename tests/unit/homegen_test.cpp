#include "pch.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"

namespace TEST_HOMEGEN {
    void Reset_(game::s_game_state& world);
    int32_t Satellite_Generation_Count_();
    void Set_Satellite_Count_(int16_t satellite_count);
    int32_t Normal_Planet_Generation_Count_();
    void Set_Generated_Spectral_Class_(int8_t spectral_class);
    int32_t Non_Black_Hole_Generation_Count_();
    int32_t Special_Generation_Count_();
    int32_t Spectral_Generation_Count_();
}

DOCTEST_TEST_CASE("home-world distances use the real sorter for more than two candidates") {
    HOMEGEN::s_star_dist candidates[] = {{20, 1}, {4, 2}, {12, 3}};
    Legacy_Qsort(candidates, 3, sizeof(candidates[0]), HOMEGEN::qsort_star_dist_list);
    DOCTEST_CHECK((candidates[0].index == 2));
    DOCTEST_CHECK((candidates[1].index == 3));
    DOCTEST_CHECK((candidates[2].index == 1));
}

namespace {
    struct s_homegen_fixture {
        std::unique_ptr<game::s_game_state> storage = std::make_unique<game::s_game_state>();
        game::s_game_state& world = *storage;
        test_stars::Slots<MAX_STARS + 1> stars{world};

        s_homegen_fixture() { TEST_HOMEGEN::Reset_(world); }
    };
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "minimum-distance planet generation preserves existing satellite records") {
    int16_t home_stars[1] = {0};

    HOMEGEN::Guarantee_A_Planet_At_Min_Dist(world, 0, 4, home_stars, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 2);
    DOCTEST_CHECK(stars[1].orbit_planet_ids[2] == game::id_planet{0});
    DOCTEST_CHECK(test_planets::Record(0, world).star_id.id == 1);
    DOCTEST_CHECK(test_planets::Record(0, world).planet_type == PLANET_TYPE_PLANET);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() == 2);
    DOCTEST_CHECK(TEST_HOMEGEN::Non_Black_Hole_Generation_Count_() == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "minimum-distance generation converts black holes through galaxy-age spectral generation") {
    TEST_HOMEGEN::Set_Generated_Spectral_Class_(STAR_CLASS_G);
    stars[1].spectral_class = STAR_CLASS_BLACK_HOLE;
    int16_t home_stars[1] = {0};

    HOMEGEN::Guarantee_A_Planet_At_Min_Dist(world, 0, 4, home_stars, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(stars[1].spectral_class == STAR_CLASS_G);
    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 2);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() == 2);
    DOCTEST_CHECK(TEST_HOMEGEN::Non_Black_Hole_Generation_Count_() == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "minimum-distance conversion runs configured generation before its planet guarantee") {
    TEST_HOMEGEN::Set_Satellite_Count_(1);
    stars[1].spectral_class = STAR_CLASS_BLACK_HOLE;
    int16_t home_stars[1] = {0};

    HOMEGEN::Guarantee_A_Planet_At_Min_Dist(world, 0, 4, home_stars, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(TEST_HOMEGEN::Normal_Planet_Generation_Count_() == 1);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() == 3);
    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 3);
    DOCTEST_CHECK(stars[1].orbit_planet_ids[2] == game::id_planet{0});
    DOCTEST_CHECK(test_planets::Record(0, world).planet_type == PLANET_TYPE_PLANET);
    DOCTEST_CHECK(HAROLD::N_Planets_In_System(world, 1) == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "minimum-distance planet guarantee promotes brown dwarfs to red stars") {
    stars[1].spectral_class = STAR_CLASS_DWARF;
    int16_t home_stars[1] = {0};

    DOCTEST_SUBCASE("existing brown dwarf") {
    }
    DOCTEST_SUBCASE("black hole rerolled as a brown dwarf") {
        stars[1].spectral_class = STAR_CLASS_BLACK_HOLE;
        TEST_HOMEGEN::Set_Generated_Spectral_Class_(STAR_CLASS_DWARF);
        TEST_HOMEGEN::Set_Satellite_Count_(1);
    }

    HOMEGEN::Guarantee_A_Planet_At_Min_Dist(world, 0, 4, home_stars, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(stars[1].spectral_class == STAR_CLASS_M);
    DOCTEST_CHECK(HAROLD::N_Planets_In_System(world, 1) == 2);
}

DOCTEST_TEST_CASE("minimum-distance planet guarantee preserves normal star classes") {
    for (int8_t spectral_class = STAR_CLASS_B; spectral_class <= STAR_CLASS_M; ++spectral_class) {
        s_homegen_fixture fixture;
        auto& world = fixture.world;
        fixture.stars[1].spectral_class = spectral_class;
        int16_t home_stars[1] = {0};

        HOMEGEN::Guarantee_A_Planet_At_Min_Dist(world, 0, 4, home_stars, GALAXY_AGE_YOUNG);

        DOCTEST_CHECK(fixture.stars[1].spectral_class == spectral_class);
        DOCTEST_CHECK(HAROLD::N_Planets_In_System(world, 1) == 2);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "food-world generation rerolls unsuitable stars without allowing black holes") {
    TEST_HOMEGEN::Set_Generated_Spectral_Class_(STAR_CLASS_K);
    stars[0].spectral_class = STAR_CLASS_DWARF;

    const auto planet = HOMEGEN::Make_One_Planet(world, 0, 0, 1, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(stars[0].spectral_class == STAR_CLASS_K);
    DOCTEST_CHECK(planet.star_id.id == 0);
    DOCTEST_CHECK(planet.orbit == 0);
    DOCTEST_CHECK(stars[0].orbit_planet_ids[0] == game::NO_PLANET);
    DOCTEST_CHECK(TEST_HOMEGEN::Non_Black_Hole_Generation_Count_() == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "home-system minimum follows map configuration") {
    MAPGEN::home_system_config.minimum_planets = 5;
    stars[0].spectral_class = STAR_CLASS_G;
    stars[0].orbit_planet_ids[0] = game::id_planet{0};
    test_planets::Resize_Dense(1, world);
    const int32_t generation_count = TEST_HOMEGEN::Satellite_Generation_Count_();

    HOMEGEN::Enforce_3_Planet_Minimum(world, 0, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 5);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() - generation_count == 5);
    MAPGEN::home_system_config.minimum_planets = 3;
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "habitable home-system minimum skips ordinary generation") {
    TEST_HOMEGEN::Set_Satellite_Count_(5);
    MAPGEN::home_system_config.minimum_planets = 3;
    stars[0].spectral_class = STAR_CLASS_G;

    HOMEGEN::Enforce_3_Planet_Minimum(world, 0, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(TEST_HOMEGEN::Normal_Planet_Generation_Count_() == 0);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() == 3);
    DOCTEST_CHECK(HAROLD::N_Planets_In_System(world, 0) == 3);
    DOCTEST_CHECK(static_cast<int16_t>(world.planets.size()) == 4);
    DOCTEST_CHECK(stars[1].orbit_planet_ids[2] == game::id_planet{0});
    DOCTEST_CHECK(test_planets::Record(0, world).planet_type == PLANET_TYPE_ASTEROID);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "converted home systems run configured ordinary generation") {
    TEST_HOMEGEN::Set_Satellite_Count_(1);
    MAPGEN::home_system_config.minimum_planets = 3;
    stars[0].spectral_class = STAR_CLASS_BLACK_HOLE;

    HOMEGEN::Enforce_3_Planet_Minimum(world, 0, GALAXY_AGE_YOUNG);

    DOCTEST_CHECK(TEST_HOMEGEN::Normal_Planet_Generation_Count_() == 1);
    DOCTEST_CHECK(TEST_HOMEGEN::Satellite_Generation_Count_() == 4);
    DOCTEST_CHECK(HAROLD::N_Planets_In_System(world, 0) == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "guarded systems stop when configured specials have no valid choice") {

    MAPGEN::s_generation_rolls rolls;
    HOMEGEN::Set_Special_For_Star_Guarded_By_Monster(world, stars[0], 10,
        rolls, MOX2::user_wants_n_space_monsters != 0);

    DOCTEST_CHECK(TEST_HOMEGEN::Special_Generation_Count_() == 1);
    DOCTEST_CHECK(stars[0].system_special == SYSTEM_SPECIAL_NO_SPECIAL);
}

DOCTEST_TEST_CASE_FIXTURE(s_homegen_fixture, "mineral richness exhaustion selects a compatible configured class") {
    TEST_HOMEGEN::Set_Generated_Spectral_Class_(STAR_CLASS_DWARF);
    world.rules.galaxy_age = GALAXY_AGE_YOUNG;
    MOX::star_class_table[STAR_CLASS_B][GALAXY_AGE_YOUNG] = 1;
    MAPGEN::mineral_class[0][STAR_CLASS_B] = MINERAL_RESOURCE_RICH;
    MAPGEN::planet_gravity[MINERAL_RESOURCE_RICH][PLANET_SIZE_MEDIUM] =
        PLANET_GRAVITY_HEAVY_G;
    stars[0].spectral_class = STAR_CLASS_DWARF;
    auto& planet = test_planets::Record(0, world);
    planet.star_id = game::id_star{0};
    planet.size = PLANET_SIZE_MEDIUM;

    HOMEGEN::Enforce_Mineral_Richness(world, planet, MINERAL_RESOURCE_RICH);

    DOCTEST_CHECK(TEST_HOMEGEN::Spectral_Generation_Count_() == 200);
    DOCTEST_CHECK(stars[0].spectral_class == STAR_CLASS_B);
    DOCTEST_CHECK(planet.mineral_class == MINERAL_RESOURCE_RICH);
    DOCTEST_CHECK(planet.gravity_class == PLANET_GRAVITY_HEAVY_G);
}
