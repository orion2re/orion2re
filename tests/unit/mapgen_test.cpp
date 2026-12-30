#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include <stdexcept>

#include "doctest/doctest.h"
#include "game/planet_pruning.h"

#include "lua/lua_game.h"
#include "lua/lua_game_internal.h"
#include "lua/lua_game_setup.h"
#include "lua/lua_game_ship_identity.h"

namespace TEST_MAPGEN {
    void Reset_();
    void Use_Seeded_Random_();
    void Set_Planet_(int16_t planet_idx, int16_t star_idx, int8_t orbit,
                     int8_t planet_type, game::id_colony colony_idx);
    void Set_Weighted_Choices_(const int16_t* choices, int16_t count);
    int16_t Weighted_Choice_Count_();
    const uint16_t* Last_Short_Weights_();
    void Set_Random_Result_(uint32_t result);
    int Random_Calls_();
    void Enable_Deposit_Rules_();
    void Enable_Home_System_Edits_();
    void Fail_Generated_Event_For_Planet_(int planet_id);
    int Home_System_Event_Calls_();
    int16_t Home_System_Event_Player_(int index);
    int First_Generated_Planet_Event_Order_();
    bool Generated_Event_Observed_Home_System_();
    int Generated_Planet_Event_Calls_();
    int16_t Generated_Planet_Event_Planet_(int index);
    void Enable_Galaxy_Provider_(bool fails, bool invalid);
    void Enable_Postprocess_(bool fails, bool invalid);
    void Set_Galaxy_Exceptions_(bool provider, bool refresh);
    bool Postprocess_Observed_Finalization_();
    bool Home_System_Observed_Staged_Hero_Removal_();
    int Galaxy_Provider_Calls_();
    uint64_t Galaxy_Provider_Topology_Generation_();
    uint64_t Galaxy_Provider_Ship_Generation_();
} // namespace TEST_MAPGEN

DOCTEST_TEST_CASE("planet size thresholds and mineral climate modifiers use their data tables") {
    TEST_MAPGEN::Reset_();
    const uint8_t thresholds[] = {2, 4, 6, 8, 10};
    memcpy(MOX::planet_size_table, thresholds, sizeof(thresholds));
    TEST_MAPGEN::Set_Random_Result_(6);
    DOCTEST_CHECK(MAPGEN::Generate_Size(game::current_state) == PLANET_SIZE_MEDIUM);
    TEST_MAPGEN::Set_Random_Result_(11);
    DOCTEST_CHECK(MAPGEN::Generate_Size(game::current_state) == 0xff);
    MOX::climate_modifier_table[MINERAL_RESOURCE_ABUNDANT] = -3;
    DOCTEST_CHECK(MAPGEN::Get_Climate_Modifier(game::current_state, MINERAL_RESOURCE_ABUNDANT) == -3);
    DOCTEST_CHECK(MAPGEN::Get_Climate_Modifier(game::current_state, -1) == 0);
    DOCTEST_CHECK(MAPGEN::Get_Climate_Modifier(game::current_state, MINERAL_RESOURCE_COUNT) == 0);
}

DOCTEST_TEST_CASE("satellite count uses the spectral column and one-based random row") {
    TEST_MAPGEN::Reset_();
    test_stars::Record(0).spectral_class = STAR_CLASS_G;
    MOX::class_to_num_satellites[4][STAR_CLASS_G] = 3;
    TEST_MAPGEN::Set_Random_Result_(5);
    DOCTEST_CHECK(MAPGEN::Generate_Number_Of_Satellites(game::current_state, test_stars::Record(0)) == 3);
    test_stars::Record(0).spectral_class = STAR_CLASS_BLACK_HOLE;
    DOCTEST_CHECK(MAPGEN::Generate_Number_Of_Satellites(game::current_state, test_stars::Record(0)) == 0);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 2);
}

DOCTEST_TEST_CASE("satellite type rejects impossible inner gas giants and creates companion stars") {
    TEST_MAPGEN::Reset_();
    bool companion = false;
    const auto star = [&] { return game::Star_Key_At_Slot(game::current_state, 0); };
    DOCTEST_CHECK(MAPGEN::Generate_Satellite_Type(game::current_state, star(), -1, companion) == MAPGEN_SATELLITE_ASTEROID);
    DOCTEST_CHECK(MAPGEN::Generate_Satellite_Type(game::current_state, star(), 5, companion) == MAPGEN_SATELLITE_ASTEROID);
    for (int roll = 0; roll < 10; ++roll) {
        MOX::orbit_to_satellite_type[roll][0] = MAPGEN_SATELLITE_GAS_GIANT;
    }
    DOCTEST_CHECK(MAPGEN::Generate_Satellite_Type(game::current_state, star(), 0, companion) == MAPGEN_SATELLITE_ASTEROID);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 0);
    test_stars::Record(0).spectral_class = STAR_CLASS_B;
    MOX::orbit_to_satellite_type[1][0] = MAPGEN_SATELLITE_COMPANION_STAR;
    TEST_MAPGEN::Set_Random_Result_(2);
    DOCTEST_CHECK(MAPGEN::Generate_Satellite_Type(game::current_state, star(), 0, companion) == 5);
    DOCTEST_CHECK(companion);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 2);
    MOX::orbit_to_satellite_type[0][4] = MAPGEN_SATELLITE_INVALID;
    TEST_MAPGEN::Set_Random_Result_(1);
    bool next_star_companion = false;
    DOCTEST_CHECK(MAPGEN::Generate_Satellite_Type(game::current_state, star(), 4, next_star_companion) == MAPGEN_SATELLITE_ASTEROID);
    DOCTEST_CHECK_FALSE(next_star_companion);
}

DOCTEST_TEST_CASE("legacy planet pruning chooses positions but returns sparse identities") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Set_Random_Result_(1);
    const game::id_planet first{17}, middle{70000}, last{190001};
    const auto removed = MAPGEN::Choose_Planets_To_Prune(game::current_state, {first, middle, last}, 4, 3);
    DOCTEST_REQUIRE(removed.size() == 2);
    DOCTEST_CHECK(removed[0] == first);
    DOCTEST_CHECK(removed[1] == last);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 2);
}

DOCTEST_TEST_CASE("pruning a keyed roster preserves surviving IDs, order, and high water mark") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Use_Seeded_Random_();
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    game::Create_Star(state);
    game::Create_Star(state);
    state.next_planet_id = 70000;
    const auto first = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(0)}});
    const auto second = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(1)}});
    const auto third = game::Create_Planet(state, { .star_id = game::id_star{static_cast<uint32_t>(1)}});
    DOCTEST_REQUIRE((first && second && third));
    std::swap(state.planet_order[1], state.planet_order[2]);
    const uint8_t protected_stars[] = {1, 0};

    MAPGEN::Prune_Planet_Roster(state, protected_stars, 3);

    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 0);
    DOCTEST_CHECK(state.random_seed == 12345u);
    DOCTEST_CHECK((state.planet_order == std::vector{*first, *second}));
    DOCTEST_CHECK_FALSE(state.planets.contains(*third));
    DOCTEST_CHECK(state.planets.at(*first).star_id.id == 0);
    DOCTEST_CHECK(state.planets.at(*second).star_id.id == 1);
    DOCTEST_CHECK(state.next_planet_id == 70003);
}

namespace {
    struct s_galaxy_snapshot {
        std::vector<s_player> players;
        std::vector<s_ship_data> ships;
        std::unique_ptr<game::s_game_state> state;
        std::vector<uint64_t> ship_generations;
        uint64_t topology_generation = 0;
        int16_t player_count = 0;
        int16_t star_count = 0;
        int16_t planet_count = 0;
        int16_t colony_count = 0;
        int16_t ship_count = 0;
    };

    s_galaxy_snapshot Capture_Galaxy_() {
        s_galaxy_snapshot snapshot = {
            {game::current_state.players.data(), game::current_state.players.data() + MAX_PLAYERS},
            test_ships::Rows(game::current_state).Copy_Rows(),
            std::make_unique<game::s_game_state>(game::current_state),
            std::vector<uint64_t>(MAX_SHIPS),
            orion2re::lua::game::internal::Topology_Generation(),
            game::current_state.player_count,
            static_cast<int16_t>(game::current_state.stars.size()),
            static_cast<int16_t>(game::current_state.planets.size()),
            static_cast<int16_t>(game::current_state.colonies.size()),
            static_cast<int16_t>(game::current_state.ship_slots.size()),
        };
        DOCTEST_REQUIRE(orion2re::lua::game::Capture_Ship_Generation_State(
            game::current_state,
            snapshot.ship_generations.data(), MAX_SHIPS));
        return snapshot;
    }

    void Check_Galaxy_Equals_(const s_galaxy_snapshot& expected) {
        DOCTEST_CHECK(memcmp(game::current_state.players.data(),
                          expected.players.data(),
                          MAX_PLAYERS * sizeof(s_player)) == 0);
        DOCTEST_CHECK(test_ships::Rows(game::current_state).Copy_Rows() == expected.ships);
        DOCTEST_CHECK(game::current_state == *expected.state);
        DOCTEST_CHECK(std::ssize(game::current_state.stars) == expected.star_count);
        DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == expected.planet_count);
        DOCTEST_CHECK(game::current_state.colonies.size() == expected.colony_count);
        DOCTEST_CHECK(std::ssize(game::current_state.ship_slots) == expected.ship_count);
        DOCTEST_CHECK(orion2re::lua::game::internal::Topology_Generation() ==
            expected.topology_generation);
        DOCTEST_CHECK(game::current_state.player_count == expected.player_count);
        std::vector<uint64_t> ship_generations(MAX_SHIPS);
        DOCTEST_REQUIRE(orion2re::lua::game::Capture_Ship_Generation_State(
            game::current_state,
            ship_generations.data(), MAX_SHIPS));
        DOCTEST_CHECK(ship_generations == expected.ship_generations);
    }

    void Set_Valid_Galaxy_Candidate_() {
        test_stars::Resize(1);
        game::current_state.player_count = 1;
        test_planets::Resize_Dense(1);
        TEST_MAPGEN::Set_Planet_(
            0, 0, 0, PLANET_TYPE_PLANET, game::id_colony{0});
        test_stars::Record(0).x = 10;
        test_stars::Record(0).y = 20;
        test_stars::Record(0).spectral_class = STAR_CLASS_G;
        test_stars::Record(0).owner = factions::From_Legacy(0);
        test_stars::Record(0).wormhole_star_id = game::NO_STAR;
        test_planets::Record(0).size = PLANET_SIZE_MEDIUM;
        test_planets::Record(0).gravity_class = PLANET_GRAVITY_NORMAL_G;
        test_planets::Record(0).climate = PLANET_CLIMATE_TERRAN;
        test_planets::Record(0).mineral_class = MINERAL_RESOURCE_ABUNDANT;
        game::current_state.players[0].home_planet_id = game::id_planet{0};
        test_colonies::Record(0).planet_id = game::id_planet{0};
        test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
    }
} // namespace

DOCTEST_TEST_CASE("Cluster defaults to Huge generation geometry") {
    const auto& huge = MAPGEN::layout[GALAXY_SIZE_HUGE];
    const auto& cluster = MAPGEN::layout[GALAXY_SIZE_CLUSTER];

    DOCTEST_CHECK(MAPGEN::star_count_by_galaxy_size[GALAXY_SIZE_CLUSTER] ==
        MAPGEN::star_count_by_galaxy_size[GALAXY_SIZE_HUGE]);
    DOCTEST_CHECK(Galaxy_Size_For_Classic_Rules_(GALAXY_SIZE_CLUSTER) ==
        GALAXY_SIZE_HUGE);
    DOCTEST_CHECK(cluster.automatic == huge.automatic);
    DOCTEST_CHECK(cluster.width == huge.width);
    DOCTEST_CHECK(cluster.height == huge.height);
    DOCTEST_CHECK(cluster.star_spacing == huge.star_spacing);
    DOCTEST_CHECK(cluster.maximum_display_scale ==
        huge.maximum_display_scale);
    DOCTEST_CHECK(cluster.maximum_zoom_level == huge.maximum_zoom_level);
    DOCTEST_CHECK(cluster.initial_zoom_level == huge.initial_zoom_level);
}

DOCTEST_TEST_CASE("planet trimming preserves generated Orion and stable references") {
    TEST_MAPGEN::Reset_();
    test_stars::Resize(4);
    game::current_state.player_count = 1;
    MAPGEN::special_generation_config.generate_orion = 1;

    TEST_MAPGEN::Set_Planet_(0, 1, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(1, 0, 1, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(2, 2, 0, PLANET_TYPE_PLANET, game::id_colony{0});
    TEST_MAPGEN::Set_Planet_(3, 2, 1, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(4, 3, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(5, 1, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
    test_planets::Resize_Dense(6);

    test_stars::Record(0).system_special = SYSTEM_SPECIAL_ORION_STAR;
    test_planets::Record(1).planet_special = SYSTEM_SPECIAL_ORION_STAR;
    game::current_state.players[0].home_planet_id = game::id_planet{2};
    test_colonies::Record(0).planet_id = game::id_planet{2};
    const int16_t food_worlds[] = {3};

    MAPGEN::Enforce_Planet_Max(game::current_state, 5, food_worlds);

    DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == 4);
    DOCTEST_CHECK_FALSE(game::current_state.planets.contains(game::id_planet{0}));
    DOCTEST_CHECK(game::current_state.planets.at(game::id_planet{1}).star_id.id == 0);
    DOCTEST_CHECK(game::current_state.planets.at(game::id_planet{1}).planet_special == SYSTEM_SPECIAL_ORION_STAR);
    DOCTEST_CHECK(test_stars::Record(0).system_special == SYSTEM_SPECIAL_ORION_STAR);
    DOCTEST_CHECK(test_stars::Record(0).orbit_planet_ids[1] == game::id_planet{1});

    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::id_planet{2});
    DOCTEST_CHECK(SERIAL::Encode_Legacy_Planet_Reference(test_colonies::Record(0).planet_id) == 2);
    DOCTEST_CHECK(test_stars::Record(2).orbit_planet_ids[0] == game::id_planet{2});
    DOCTEST_CHECK(test_stars::Record(2).orbit_planet_ids[1] == game::id_planet{3});
    DOCTEST_CHECK(test_stars::Record(3).orbit_planet_ids[0] == game::id_planet{4});
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[0] == game::NO_PLANET);
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[1] == game::NO_PLANET);
}

DOCTEST_TEST_CASE("planet trimming counts and removes gas giants at the threshold") {
    for (int16_t limit : {2, 3, 4}) {
        TEST_MAPGEN::Reset_();
        test_stars::Resize(3);
        test_stars::Reset(3);
        game::current_state.player_count = 1;
        MAPGEN::special_generation_config.generate_orion = 1;
        TEST_MAPGEN::Set_Planet_(0, 1, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
        TEST_MAPGEN::Set_Planet_(1, 2, 0, PLANET_TYPE_PLANET, game::id_colony{0});
        TEST_MAPGEN::Set_Planet_(2, 2, 1, PLANET_TYPE_ASTEROID, game::NO_COLONY);
        test_planets::Resize_Dense(3);
        game::current_state.players[0].home_planet_id = game::id_planet{1};
        test_colonies::Record(0).planet_id = game::id_planet{1};

        MAPGEN::Enforce_Planet_Max(game::current_state, limit, {});

        const bool trimmed = limit <= 3;
        DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == (trimmed ? 2 : 3));
        DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[1] == (trimmed ? game::NO_PLANET : game::id_planet{0}));
        DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::id_planet{1});
        DOCTEST_CHECK(SERIAL::Encode_Legacy_Planet_Reference(test_colonies::Record(0).planet_id) == 1);
        DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == (trimmed ? 1 : 0));
    }
}

DOCTEST_TEST_CASE("planet trimming retains gas giants in protected systems") {
    TEST_MAPGEN::Reset_();
    test_stars::Resize(4);
    game::current_state.player_count = 1;
    MAPGEN::special_generation_config.generate_orion = 1;
    TEST_MAPGEN::Set_Planet_(0, 3, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(1, 0, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(2, 1, 0, PLANET_TYPE_PLANET, game::id_colony{0});
    TEST_MAPGEN::Set_Planet_(3, 1, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(4, 2, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(5, 2, 1, PLANET_TYPE_GAS_GIANT, game::NO_COLONY);
    test_planets::Resize_Dense(6);
    game::current_state.players[0].home_planet_id = game::id_planet{2};
    test_colonies::Record(0).planet_id = game::id_planet{2};
    const int16_t food_worlds[] = {2};

    MAPGEN::Enforce_Planet_Max(game::current_state, 2, food_worlds);

    DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == 5);
    DOCTEST_CHECK(test_stars::Record(3).orbit_planet_ids[1] == game::NO_PLANET);
    DOCTEST_CHECK(test_stars::Record(0).orbit_planet_ids[1] == game::id_planet{1});
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[1] == game::id_planet{3});
    DOCTEST_CHECK(test_stars::Record(2).orbit_planet_ids[1] == game::id_planet{5});
    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::id_planet{2});
    DOCTEST_CHECK(SERIAL::Encode_Legacy_Planet_Reference(test_colonies::Record(0).planet_id) == 2);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
}

DOCTEST_TEST_CASE("planet trimming does not protect star zero when Orion is disabled") {
    TEST_MAPGEN::Reset_();
    test_stars::Resize(2);
    game::current_state.player_count = 1;
    MAPGEN::special_generation_config.generate_orion = 0;

    TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(1, 1, 0, PLANET_TYPE_PLANET, game::id_colony{0});
    test_planets::Resize_Dense(2);
    game::current_state.players[0].home_planet_id = game::id_planet{1};
    test_colonies::Record(0).planet_id = game::id_planet{1};

    MAPGEN::Enforce_Planet_Max(game::current_state, 2, {});

    DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == 1);
    DOCTEST_CHECK_FALSE(game::current_state.planets.contains(game::id_planet{0}));
    DOCTEST_CHECK(game::current_state.planets.at(game::id_planet{1}).star_id.id == 1);
    DOCTEST_CHECK(game::current_state.players[0].home_planet_id == game::id_planet{1});
    DOCTEST_CHECK(SERIAL::Encode_Legacy_Planet_Reference(test_colonies::Record(0).planet_id) == 1);
    DOCTEST_CHECK(test_stars::Record(0).orbit_planet_ids[0] == game::NO_PLANET);
    DOCTEST_CHECK(test_stars::Record(1).orbit_planet_ids[0] == game::id_planet{1});

    MAPGEN::special_generation_config.generate_orion = 1;
}

DOCTEST_TEST_CASE("planet trimming protects only the supplied food worlds") {
    for (int16_t protected_star : {1, 0}) {
        TEST_MAPGEN::Reset_();
        test_stars::Resize(2);
        MAPGEN::special_generation_config.generate_orion = 0;
        TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
        TEST_MAPGEN::Set_Planet_(1, 1, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
        test_planets::Resize_Dense(2);
        const int16_t food_worlds[] = {protected_star, -1};

        MAPGEN::Enforce_Planet_Max(game::current_state, 2, food_worlds);

        DOCTEST_REQUIRE(game::current_state.planets.size() == 1);
        DOCTEST_CHECK(game::current_state.planets.begin()->second.star_id == game::id_star{static_cast<uint32_t>(protected_star)});
        DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
    }
    MAPGEN::special_generation_config.generate_orion = 1;
}

DOCTEST_TEST_CASE("configured planet threshold allows crowded classic galaxies") {
    struct s_case {
        int16_t stars;
        int16_t limit;
        int16_t retained;
    };
    const s_case cases[] = {
        {20, 250, 100},
        {49, 250, 245},
        {50, 250, 249},
        {55, 250, 249},
        {55, 260, 259},
        {55, 400, 275},
        {55, 0, 275},
        {72, 250, 249},
        {72, 400, 360},
        {72, 0, 360},
        {73, 250, 365},
    };

    for (const s_case& test_case : cases) {
        TEST_MAPGEN::Reset_();
        test_stars::Resize(test_case.stars);
        game::current_state.player_count = 0;
        MAPGEN::planet_limit = test_case.limit;
        test_planets::Resize_Dense(test_case.stars * 5);
        for (int16_t planet = 0; planet < static_cast<int16_t>(game::current_state.planets.size()); ++planet) {
            const int8_t types[] = {
                PLANET_TYPE_PLANET,
                PLANET_TYPE_GAS_GIANT,
                PLANET_TYPE_ASTEROID,
            };
            TEST_MAPGEN::Set_Planet_(
                planet, planet / 5, planet % 5, types[planet % 3], game::NO_COLONY);
        }

        MAPGEN::Enforce_Configured_Planet_Max(game::current_state, {});

        DOCTEST_CHECK(static_cast<int16_t>(game::current_state.planets.size()) == test_case.retained);
        for (const auto& [id, body] : game::current_state.planets) {
            DOCTEST_CHECK(
                (test_stars::Record(body.star_id.id).orbit_planet_ids[body.orbit] == id));
        }
    }
    MAPGEN::planet_limit = 250;
}

DOCTEST_TEST_CASE("forced food climate retries the configured weighted distribution") {
    TEST_MAPGEN::Reset_();
    MOX::normal_gal_climate_roll_table[
        PLANET_CLIMATE_TOXIC][PLANET_GROUP_LIFE_SUPPORTING] = 1;
    MOX::normal_gal_climate_roll_table[
        PLANET_CLIMATE_TERRAN][PLANET_GROUP_LIFE_SUPPORTING] = 1;
    MOX::normal_gal_climate_roll_table[
        PLANET_CLIMATE_GAIA][PLANET_GROUP_LIFE_SUPPORTING] = 1;
    MOX::food_per_farmer_table[PLANET_CLIMATE_TERRAN] = 2;
    MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = 2;
    const int16_t choices[] = {
        PLANET_CLIMATE_TOXIC,
        PLANET_CLIMATE_TERRAN,
    };
    TEST_MAPGEN::Set_Weighted_Choices_(choices, 2);

    DOCTEST_CHECK(MAPGEN::Generate_Climate(game::current_state, GALAXY_AGE_YOUNG, PLANET_GROUP_LIFE_SUPPORTING, true) ==
                  PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 2);

    TEST_MAPGEN::Set_Weighted_Choices_(choices, 2);
    DOCTEST_CHECK(MAPGEN::Generate_Climate(game::current_state, GALAXY_AGE_YOUNG, PLANET_GROUP_LIFE_SUPPORTING, false) ==
                  PLANET_CLIMATE_TOXIC);
    DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 1);
}

DOCTEST_TEST_CASE("forced food climate uses its unique configured choice directly") {
    for (int group = 0; group < PLANET_GROUP_COUNT; ++group) {
        TEST_MAPGEN::Reset_();
        MOX::normal_gal_climate_roll_table[
            PLANET_CLIMATE_GAIA][group] = UINT8_MAX;
        MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = UINT8_MAX;
        DOCTEST_CHECK(MAPGEN::Generate_Climate(game::current_state, GALAXY_AGE_AVERAGE, group, true) == PLANET_CLIMATE_GAIA);
        DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 0);
    }
}

DOCTEST_TEST_CASE("mineral generation uses the one-based random roll") {
    TEST_MAPGEN::Reset_();
    test_stars::Record(0).spectral_class = STAR_CLASS_F;
    MAPGEN::mineral_class[9][STAR_CLASS_F] = MINERAL_RESOURCE_RICH;
    TEST_MAPGEN::Set_Random_Result_(10);

    DOCTEST_CHECK(MAPGEN::Generate_Mineral_Class(game::current_state, test_stars::Record(0)) ==
                  MINERAL_RESOURCE_RICH);
}

DOCTEST_TEST_CASE("planet-special selection ignores no-special and keeps unused retries") {
    TEST_MAPGEN::Reset_();
    test_stars::Record(0);
    MOX::planet_special_weighted_chance[0] = 255;
    MOX::planet_special_weighted_chance[SYSTEM_SPECIAL_SPACE_DEBRIS] = 128;
    MOX::planet_special_weighted_chance[SYSTEM_SPECIAL_ORION_STAR] = 255;
    const int16_t choices[] = {
        SYSTEM_SPECIAL_ORION_STAR,
        SYSTEM_SPECIAL_SPACE_DEBRIS,
    };
    TEST_MAPGEN::Set_Weighted_Choices_(choices, 2);

    int16_t wormhole = 0;
    int8_t special = SYSTEM_SPECIAL_NO_SPECIAL;
    MAPGEN::s_generation_rolls rolls;
    MAPGEN::Get_A_Planet_Or_Star_Special(game::current_state,
        0, &wormhole, &special, 0, 0, rolls, false);

    const uint16_t* weights = TEST_MAPGEN::Last_Short_Weights_();
    DOCTEST_CHECK(weights[SYSTEM_SPECIAL_NO_SPECIAL] == 0);
    DOCTEST_CHECK(weights[SYSTEM_SPECIAL_SPACE_DEBRIS] == 128);
    DOCTEST_CHECK(weights[SYSTEM_SPECIAL_ORION_STAR] == 255);
    DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 2);
    DOCTEST_CHECK(special == SYSTEM_SPECIAL_SPACE_DEBRIS);
}

DOCTEST_TEST_CASE("Marooned Hero eligibility follows galaxy size instead of local zoom") {
    struct s_case {
        int8_t galaxy_size;
        int16_t maximum_heroes;
    };
    const s_case cases[] = {
        {GALAXY_SIZE_SMALL, 2},
        {GALAXY_SIZE_MEDIUM, 3},
        {GALAXY_SIZE_LARGE, 4},
        {GALAXY_SIZE_HUGE, 5},
        {GALAXY_SIZE_MAXIMUM, 5},
        {GALAXY_SIZE_CLUSTER, 5},
    };

    for (const s_case& test_case : cases) {
        TEST_MAPGEN::Reset_();
        test_stars::Record(0);
        game::current_state.rules.galaxy_size = test_case.galaxy_size;
        MOX::zoom_count = 15;
        MOX::planet_special_weighted_chance[SYSTEM_SPECIAL_MAROONED_HERO] = 37;
        MAPGEN::s_generation_rolls exhausted;
        exhausted.marooned_heroes = test_case.maximum_heroes + 1;
        const int16_t choice = SYSTEM_SPECIAL_SPACE_DEBRIS;
        TEST_MAPGEN::Set_Weighted_Choices_(&choice, 1);

        int16_t wormhole = 0;
        int8_t special = SYSTEM_SPECIAL_NO_SPECIAL;
        MAPGEN::Get_A_Planet_Or_Star_Special(game::current_state,
            0, &wormhole, &special, 0, 0, exhausted, false);

        DOCTEST_CHECK(TEST_MAPGEN::Last_Short_Weights_()
                          [SYSTEM_SPECIAL_MAROONED_HERO] == 0);

        MAPGEN::s_generation_rolls eligible;
        eligible.marooned_heroes = test_case.maximum_heroes;
        TEST_MAPGEN::Set_Weighted_Choices_(&choice, 1);
        MAPGEN::Get_A_Planet_Or_Star_Special(game::current_state,
            0, &wormhole, &special, 0, 0, eligible, false);

        DOCTEST_CHECK(TEST_MAPGEN::Last_Short_Weights_()
                          [SYSTEM_SPECIAL_MAROONED_HERO] == 37);
    }
}

DOCTEST_TEST_CASE("star-special gate uses its independent threshold") {
    TEST_MAPGEN::Reset_();
    test_stars::Record(0);
    game::current_state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    MAPGEN::monster_generation_config.natural_chance[GAME_DIFFICULTY_AVERAGE] = 0;
    MOX::planet_special = 64;
    MOX::planet_special_weighted_chance[0] = 255;
    const int16_t choices[] = {SYSTEM_SPECIAL_SPACE_DEBRIS};
    TEST_MAPGEN::Set_Weighted_Choices_(choices, 1);

    MAPGEN::s_generation_rolls rolls;
    TEST_MAPGEN::Set_Random_Result_(64);
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    MAPGEN::Generate_Star_Special(state, 0, rolls, true);
    DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 0);
    DOCTEST_CHECK(state.stars.at(*star).system_special == SYSTEM_SPECIAL_NO_SPECIAL);

    TEST_MAPGEN::Set_Random_Result_(65);
    MAPGEN::Generate_Star_Special(state, 0, rolls, true);
    DOCTEST_CHECK(TEST_MAPGEN::Weighted_Choice_Count_() == 1);
    DOCTEST_CHECK(state.stars.at(*star).system_special == SYSTEM_SPECIAL_SPACE_DEBRIS);
}

DOCTEST_TEST_CASE("detached special selection resolves and updates both records in its own world") {
    TEST_MAPGEN::Reset_();
    auto& live_star = test_stars::Record(0);
    live_star.orbit_planet_ids[0] = game::id_planet{400};
    auto world = std::make_unique<game::s_game_state>();
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .climate = PLANET_CLIMATE_TERRAN});
    DOCTEST_REQUIRE(planet);
    world->stars.at(*star).orbit_planet_ids[3] = *planet;
    MOX::planet_special_weighted_chance[SYSTEM_SPECIAL_ANCIENT_ARTIFACTS] = 1;
    const int16_t choices[]{SYSTEM_SPECIAL_ANCIENT_ARTIFACTS, 3};
    TEST_MAPGEN::Set_Weighted_Choices_(choices, 2);
    int16_t wormhole = 0;
    int8_t special = SYSTEM_SPECIAL_NO_SPECIAL;
    MAPGEN::s_generation_rolls rolls;
    MAPGEN::Get_A_Planet_Or_Star_Special(*world, 0, &wormhole, &special, 1, 0, rolls, true);
    DOCTEST_CHECK(special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS);
    DOCTEST_CHECK(world->stars.at(*star).system_special == special);
    DOCTEST_CHECK(world->planets.at(*planet).planet_special == special);
    DOCTEST_CHECK(live_star.system_special == SYSTEM_SPECIAL_NO_SPECIAL);
}

DOCTEST_TEST_CASE("planet generated event applies after native transformations") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Enable_Deposit_Rules_();
    test_stars::Resize(PLANET_SIZE_COUNT);
    test_planets::Resize_Dense(PLANET_SIZE_COUNT);
    for (int16_t size = PLANET_SIZE_TINY; size < PLANET_SIZE_COUNT;
         ++size) {
        TEST_MAPGEN::Set_Planet_(
            size, size, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
        s_planet_data& planet = test_planets::Record(size);
        planet.size = static_cast<int8_t>(size);
        planet.gravity_class = PLANET_GRAVITY_LOW_G;
        planet.climate = PLANET_CLIMATE_BARREN;
        planet.mineral_class = MINERAL_RESOURCE_POOR;
        planet.planet_special = size % 2 == 0
            ? SYSTEM_SPECIAL_GOLD_DEPOSITS
            : SYSTEM_SPECIAL_GEM_DEPOSITS;
        test_stars::Record(size).system_special = planet.planet_special;
    }

    DOCTEST_CHECK_FALSE(MAPGEN::Finalize_Configured_New_Game(game::current_game));

    const int16_t expected_minerals[PLANET_SIZE_COUNT] = {
        MINERAL_RESOURCE_RICH,
        MINERAL_RESOURCE_ABUNDANT,
        MINERAL_RESOURCE_ABUNDANT,
        MINERAL_RESOURCE_ABUNDANT,
        MINERAL_RESOURCE_POOR,
    };
    for (int16_t size = PLANET_SIZE_TINY; size < PLANET_SIZE_COUNT;
         ++size) {
        DOCTEST_CHECK(test_planets::Record(size).mineral_class ==
            expected_minerals[size]);
        DOCTEST_CHECK(test_planets::Record(size).gravity_class ==
            PLANET_GRAVITY_NORMAL_G);
        DOCTEST_CHECK(TEST_MAPGEN::Generated_Planet_Event_Planet_(size) ==
            size);
    }
    DOCTEST_CHECK(TEST_MAPGEN::Generated_Planet_Event_Calls_() ==
        PLANET_SIZE_COUNT);
}

DOCTEST_TEST_CASE(
    "planet generated event observes finalized home-system callback edits") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Enable_Home_System_Edits_();
    TEST_MAPGEN::Enable_Deposit_Rules_();
    test_stars::Resize(1);
    game::current_state.player_count = 1;
    test_planets::Resize_Dense(1);
    TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    game::current_state.players[0].home_planet_id = game::id_planet{0};
    test_planets::Record(0).size = PLANET_SIZE_MEDIUM;
    test_planets::Record(0).gravity_class = PLANET_GRAVITY_LOW_G;
    test_planets::Record(0).climate = PLANET_CLIMATE_BARREN;
    test_planets::Record(0).mineral_class = MINERAL_RESOURCE_POOR;
    MOX::planet_max_farms[PLANET_SIZE_HUGE] = 7;
    MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = 6;

    DOCTEST_CHECK_FALSE(MAPGEN::Finalize_Configured_New_Game(game::current_game));

    DOCTEST_CHECK(TEST_MAPGEN::Home_System_Event_Calls_() == 1);
    DOCTEST_CHECK(TEST_MAPGEN::First_Generated_Planet_Event_Order_() == 1);
    REQUIRE(TEST_MAPGEN::Generated_Planet_Event_Calls_() == 1);
    DOCTEST_CHECK(TEST_MAPGEN::Generated_Event_Observed_Home_System_());
    DOCTEST_CHECK(test_planets::Record(0).size == PLANET_SIZE_HUGE);
    DOCTEST_CHECK(test_planets::Record(0).climate == PLANET_CLIMATE_GAIA);
    DOCTEST_CHECK(test_planets::Record(0).mineral_class == MINERAL_RESOURCE_POOR);
    DOCTEST_CHECK(test_planets::Record(0).gravity_class == PLANET_GRAVITY_NORMAL_G);
    DOCTEST_CHECK(test_planets::Record(0).food_per_farmer == 6);
    DOCTEST_CHECK(test_planets::Record(0).max_farms == 7);
    DOCTEST_CHECK(test_planets::Record(0).planet_special ==
        SYSTEM_SPECIAL_GOLD_DEPOSITS);
    DOCTEST_CHECK(test_stars::Record(0).system_special ==
        SYSTEM_SPECIAL_GOLD_DEPOSITS);
}

DOCTEST_TEST_CASE("finalization preserves soil enrichment after planet refresh") {
    TEST_MAPGEN::Reset_();
    test_stars::Resize(1);
    test_planets::Resize_Dense(2);
    TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    TEST_MAPGEN::Set_Planet_(1, 0, 1, PLANET_TYPE_PLANET, game::NO_COLONY);
    MOX::food_per_farmer_table[PLANET_CLIMATE_TERRAN] = 4;
    for (int16_t planet_idx = 0; planet_idx < static_cast<int16_t>(game::current_state.planets.size()); ++planet_idx) {
        test_planets::Record(planet_idx).size = PLANET_SIZE_MEDIUM;
        test_planets::Record(planet_idx).climate = PLANET_CLIMATE_TERRAN;
        test_planets::Record(planet_idx).mineral_class = MINERAL_RESOURCE_ABUNDANT;
        test_planets::Record(planet_idx).gravity_class = PLANET_GRAVITY_NORMAL_G;
    }
    test_planets::Record(0).environmental_alterations = 0x2;
    test_planets::Record(0).food_per_farmer = 6;
    test_planets::Record(1).food_per_farmer = 4;

    DOCTEST_CHECK_FALSE(MAPGEN::Finalize_Configured_New_Game(game::current_game));
    DOCTEST_CHECK(test_planets::Record(0).food_per_farmer == 6);
    DOCTEST_CHECK(test_planets::Record(1).food_per_farmer == 4);
    DOCTEST_CHECK(test_planets::Record(0).environmental_alterations == 0x2);
}

DOCTEST_TEST_CASE("soil enrichment survives a home-system climate change") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Enable_Home_System_Edits_();
    test_stars::Resize(1);
    game::current_state.player_count = 1;
    test_planets::Resize_Dense(1);
    TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    game::current_state.players[0].home_planet_id = game::id_planet{0};
    test_planets::Record(0).size = PLANET_SIZE_MEDIUM;
    test_planets::Record(0).climate = PLANET_CLIMATE_TERRAN;
    test_planets::Record(0).mineral_class = MINERAL_RESOURCE_ABUNDANT;
    test_planets::Record(0).gravity_class = PLANET_GRAVITY_NORMAL_G;
    test_planets::Record(0).environmental_alterations = 0x2;
    test_planets::Record(0).food_per_farmer = 6;
    MOX::food_per_farmer_table[PLANET_CLIMATE_TERRAN] = 4;
    MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = 6;

    DOCTEST_CHECK_FALSE(MAPGEN::Finalize_Configured_New_Game(game::current_game));
    DOCTEST_CHECK(test_planets::Record(0).climate == PLANET_CLIMATE_GAIA);
    DOCTEST_CHECK(test_planets::Record(0).food_per_farmer == 8);
    DOCTEST_CHECK(test_planets::Record(0).environmental_alterations == 0x2);
}

DOCTEST_TEST_CASE("galaxy generator fallback leaves native state untouched") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    const s_galaxy_snapshot before = Capture_Galaxy_();
    std::string diagnostic = "stale";

    DOCTEST_REQUIRE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));

    DOCTEST_CHECK(diagnostic.empty());
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 0);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 0);
    Check_Galaxy_Equals_(before);
}

DOCTEST_TEST_CASE("compacting a draft preserves a leader originally assigned by position") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    auto& state = game::current_state;
    const auto removed = *game::Create_Star(state, {.spectral_class = -1});
    state.next_star_id = 90000;
    const auto retained = *game::Create_Star(state, {.x = 90, .y = 20, .spectral_class = STAR_CLASS_G,
        .system_special = SYSTEM_SPECIAL_MAROONED_HERO});
    auto& leader = state.leaders[0];
    leader.status = 5;
    leader.location = game::Star_Row(state, retained);
    TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
    std::string diagnostic;
    const auto applied = MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic);
    DOCTEST_CAPTURE(diagnostic);
    DOCTEST_REQUIRE(applied);
    DOCTEST_CHECK_FALSE(state.stars.contains(removed));
    DOCTEST_CHECK(game::Star_Row(state, retained) == 1);
    DOCTEST_CHECK(state.leaders[0].star_location == retained);
    DOCTEST_CHECK(game::Leader_Assignment_Row(state, state.leaders[0]) == 1);
}

DOCTEST_TEST_CASE(
    "galaxy generator runs only with host authority in both LAN and Online") {
    for (const int8_t game_type : {int8_t{2}, int8_t{3}}) {
        DOCTEST_CAPTURE(static_cast<int>(game_type));
        TEST_MAPGEN::Reset_();
        Set_Valid_Galaxy_Candidate_();
        TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
        MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = 6;
        MOX::planet_max_farms[PLANET_SIZE_MEDIUM] = 7;
        MOX::game_type = game_type;
        std::string diagnostic;
        {
            orion2re::lua::game::s_network_new_game_host_scope host_setup;
            DOCTEST_REQUIRE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));
        }
        DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 1);
        DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
        DOCTEST_CHECK((test_stars::Record(0).x == 77));
        DOCTEST_CHECK(test_planets::Record(0).climate == PLANET_CLIMATE_GAIA);

        TEST_MAPGEN::Reset_();
        Set_Valid_Galaxy_Candidate_();
        TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
        MOX::game_type = game_type;
        const s_galaxy_snapshot client_before_transfer = Capture_Galaxy_();

        DOCTEST_REQUIRE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));
        DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 0);
        DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 0);
        Check_Galaxy_Equals_(client_before_transfer);
    }
}

DOCTEST_TEST_CASE(
    "galaxy generator commits a validated isolated candidate atomically") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
    MOX::food_per_farmer_table[PLANET_CLIMATE_GAIA] = 6;
    MOX::planet_max_farms[PLANET_SIZE_MEDIUM] = 7;
    s_galaxy_snapshot expected = Capture_Galaxy_();
    expected.state->stars.at(game::id_star{0}).x = 77;
    expected.state->geometry.nebulas[0] = {31, 42, 1};
    expected.state->geometry.nebula_count = 1;
    auto& expected_planet = expected.state->planets.at(game::id_planet{0});
    expected_planet.climate = PLANET_CLIMATE_GAIA;
    ++expected.state->leaders[0].xp;
    expected_planet.food_per_farmer = 6;
    expected_planet.max_farms = 7;
    expected.topology_generation += 2;
    for (uint64_t& generation : expected.ship_generations) {
        generation = generation == 0 ? 2 : generation + 2;
    }
    std::ranges::copy(expected.ship_generations, expected.state->ship_generations.begin());
    std::string diagnostic;

    DOCTEST_REQUIRE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));

    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 1);
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Topology_Generation_() ==
        expected.topology_generation - 1);
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Ship_Generation_() ==
        expected.ship_generations[0] - 1);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
    Check_Galaxy_Equals_(expected);
}

DOCTEST_TEST_CASE(
    "galaxy generator failure discards its candidate after consuming RNG") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    TEST_MAPGEN::Set_Random_Result_(40);
    TEST_MAPGEN::Enable_Galaxy_Provider_(true, false);
    const s_galaxy_snapshot before = Capture_Galaxy_();
    std::string diagnostic;

    DOCTEST_CHECK_FALSE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));

    DOCTEST_CHECK(diagnostic == "provider failed");
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Topology_Generation_() ==
        before.topology_generation + 1);
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Ship_Generation_() ==
        before.ship_generations[0] + 1);
    Check_Galaxy_Equals_(before);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
}

DOCTEST_TEST_CASE("galaxy draft exceptions restore the world and its identity bindings") {
    for (const bool postprocess : {false, true}) {
        for (const bool during_refresh : {false, true}) {
            DOCTEST_CAPTURE(postprocess);
            DOCTEST_CAPTURE(during_refresh);
            TEST_MAPGEN::Reset_();
            Set_Valid_Galaxy_Candidate_();
            if (postprocess) TEST_MAPGEN::Enable_Postprocess_(false, false);
            else TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
            TEST_MAPGEN::Set_Galaxy_Exceptions_(!during_refresh, during_refresh);
            const auto before = Capture_Galaxy_();
            std::string diagnostic;
            bool invoked = false;
            const auto apply = [&] {
                return postprocess
                    ? MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic)
                    : MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic);
            };

            DOCTEST_CHECK_THROWS_AS(apply(), std::out_of_range);

            Check_Galaxy_Equals_(before);
            DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Topology_Generation_() == before.topology_generation + 1);
            DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
        }
    }
}

DOCTEST_TEST_CASE("galaxy generator rejects a leader assigned to a vacant ship row") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    TEST_MAPGEN::Enable_Galaxy_Provider_(false, false);
    auto& state = game::current_state;
    const auto vacant_row = static_cast<int16_t>(state.ship_slots.size());
    ship_slots::Grow(state, vacant_row + 1);
    auto& leader = state.leaders[0];
    leader.status = 1;
    leader.type = LEADER_TYPE_SHIP;
    leader.employer = game::id_player{0};
    leader.location = vacant_row;
    const s_galaxy_snapshot before = Capture_Galaxy_();
    std::string diagnostic;

    DOCTEST_CHECK_FALSE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));
    DOCTEST_CHECK(diagnostic.find("invalid construction state") != std::string::npos);
    Check_Galaxy_Equals_(before);
}

DOCTEST_TEST_CASE("galaxy generator validation rejects invalid candidate") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    TEST_MAPGEN::Enable_Galaxy_Provider_(false, true);
    const s_galaxy_snapshot before = Capture_Galaxy_();
    std::string diagnostic;

    DOCTEST_CHECK_FALSE(MAPGEN::Apply_Lua_Galaxy_Generator(game::current_game, &diagnostic));

    DOCTEST_CHECK(diagnostic.find("invalid construction state") !=
        std::string::npos);
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
    Check_Galaxy_Equals_(before);
}

DOCTEST_TEST_CASE("configured new games reveal nearby stars before publishing the draft") {
    TEST_MAPGEN::Reset_();
    auto& state = game::current_state;
    test_stars::Resize(3);
    test_stars::Record(0).x = 100;
    test_stars::Record(1).x = 125;
    test_stars::Record(2).x = 200;
    test_planets::Resize_Dense(1);
    TEST_MAPGEN::Set_Planet_(0, 0, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
    state.player_count = 1;
    state.players[0].home_planet_id = game::id_planet{0};
    const auto old_radius = MAPGEN::starting_reveal_radius;
    MAPGEN::starting_reveal_radius = 1;
    bool succeeded = false;
    MAPGEN::Finalize_Configured_New_Game(game::current_game, &succeeded);
    MAPGEN::starting_reveal_radius = old_radius;
    DOCTEST_REQUIRE(succeeded);
    DOCTEST_CHECK(test_stars::Record(0).visited.test(game::id_player{0}));
    DOCTEST_CHECK(test_stars::Record(1).visited.test(game::id_player{0}));
    DOCTEST_CHECK_FALSE(test_stars::Record(2).visited.test(game::id_player{0}));
}

DOCTEST_TEST_CASE("home-system events dispatch in ascending player order") {
    TEST_MAPGEN::Reset_();
    test_stars::Resize(2);
    game::current_state.player_count = 2;
    test_planets::Resize_Dense(2);
    for (int16_t player_idx = 0; player_idx < game::current_state.player_count;
         ++player_idx) {
        TEST_MAPGEN::Set_Planet_(
            player_idx, player_idx, 0, PLANET_TYPE_PLANET, game::NO_COLONY);
        game::current_state.players[player_idx].home_planet_id = game::id_planet{static_cast<uint32_t>(player_idx)};
        test_planets::Record(player_idx).size = PLANET_SIZE_MEDIUM;
        test_planets::Record(player_idx).gravity_class = PLANET_GRAVITY_NORMAL_G;
        test_planets::Record(player_idx).climate = PLANET_CLIMATE_TERRAN;
        test_planets::Record(player_idx).mineral_class = MINERAL_RESOURCE_ABUNDANT;
    }

    DOCTEST_CHECK_FALSE(MAPGEN::Finalize_Configured_New_Game(game::current_game));

    REQUIRE(TEST_MAPGEN::Home_System_Event_Calls_() == 2);
    DOCTEST_CHECK(TEST_MAPGEN::Home_System_Event_Player_(0) == 0);
    DOCTEST_CHECK(TEST_MAPGEN::Home_System_Event_Player_(1) == 1);
}

DOCTEST_TEST_CASE("new-game postprocessing observes native hero removal and planet events") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    TEST_MAPGEN::Enable_Postprocess_(false, false);
    test_stars::Record(0).system_special = SYSTEM_SPECIAL_MAROONED_HERO;
    game::current_state.leaders[0].status = 5;
    game::current_state.leaders[0].Set_Star_Location(game::id_star{0});
    game::current_state.leaders[0].employer = game::NO_PLAYER;
    const auto prior_specials = MAPGEN::special_generation_config;
    MAPGEN::special_generation_config.remove_marooned_heroes = 1;
    bool succeeded = false;

    DOCTEST_CHECK(MAPGEN::Finalize_Configured_New_Game(game::current_game, &succeeded));

    MAPGEN::special_generation_config = prior_specials;
    DOCTEST_CHECK(succeeded);
    DOCTEST_CHECK(TEST_MAPGEN::Postprocess_Observed_Finalization_());
    DOCTEST_CHECK(TEST_MAPGEN::Home_System_Observed_Staged_Hero_Removal_());
    DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 1);
    DOCTEST_CHECK(test_stars::Record(0).x == 77);
}

DOCTEST_TEST_CASE("new-game postprocessing requires LAN and Online host authority") {
    for (const int8_t game_type : {int8_t{2}, int8_t{3}}) {
        TEST_MAPGEN::Reset_();
        Set_Valid_Galaxy_Candidate_();
        TEST_MAPGEN::Enable_Postprocess_(false, false);
        MOX::game_type = game_type;
        const s_galaxy_snapshot before = Capture_Galaxy_();
        bool invoked = true;
        std::string diagnostic;
        DOCTEST_REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(
            game::current_game, &invoked, &diagnostic));
        DOCTEST_CHECK_FALSE(invoked);
        Check_Galaxy_Equals_(before);
        DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 0);
        {
            orion2re::lua::game::s_network_new_game_host_scope host_setup;
            DOCTEST_REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(
                game::current_game, &invoked, &diagnostic));
        }
        DOCTEST_CHECK(invoked);
        DOCTEST_CHECK(TEST_MAPGEN::Galaxy_Provider_Calls_() == 1);
        DOCTEST_CHECK(test_stars::Record(0).x == 77);
    }
}

DOCTEST_TEST_CASE("new-game postprocessing discards failed and invalid candidates") {
    for (bool invalid : {false, true}) {
        TEST_MAPGEN::Reset_();
        Set_Valid_Galaxy_Candidate_();
        TEST_MAPGEN::Enable_Postprocess_(!invalid, invalid);
        const s_galaxy_snapshot before = Capture_Galaxy_();
        bool invoked = false;
        std::string diagnostic;

        DOCTEST_CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(
            game::current_game, &invoked, &diagnostic));

        DOCTEST_CHECK(invoked);
        DOCTEST_CHECK(diagnostic.find(invalid
                ? "new_game.postprocess produced invalid construction state"
                : "provider failed") != std::string::npos);
        DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 1);
        Check_Galaxy_Equals_(before);
    }
}

DOCTEST_TEST_CASE("new-game postprocessing without callbacks leaves state untouched") {
    TEST_MAPGEN::Reset_();
    Set_Valid_Galaxy_Candidate_();
    const s_galaxy_snapshot before = Capture_Galaxy_();
    bool invoked = true;
    std::string diagnostic = "stale";
    DOCTEST_REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(
        game::current_game, &invoked, &diagnostic));
    DOCTEST_CHECK_FALSE(invoked);
    DOCTEST_CHECK(diagnostic.empty());
    DOCTEST_CHECK(TEST_MAPGEN::Random_Calls_() == 0);
    Check_Galaxy_Equals_(before);
}

DOCTEST_TEST_CASE("planet generated event failure leaves native planets unchanged") {
    TEST_MAPGEN::Reset_();
    TEST_MAPGEN::Enable_Home_System_Edits_();
    TEST_MAPGEN::Enable_Deposit_Rules_();
    TEST_MAPGEN::Fail_Generated_Event_For_Planet_(1);
    test_stars::Resize(1);
    game::current_state.player_count = 1;
    test_planets::Resize_Dense(2);
    for (int16_t planet_idx = 0; planet_idx < static_cast<int16_t>(game::current_state.planets.size());
         ++planet_idx) {
        TEST_MAPGEN::Set_Planet_(
            planet_idx, 0, planet_idx, PLANET_TYPE_PLANET, game::NO_COLONY);
        s_planet_data& planet = test_planets::Record(planet_idx);
        planet.size = PLANET_SIZE_SMALL;
        planet.gravity_class = PLANET_GRAVITY_LOW_G;
        planet.climate = PLANET_CLIMATE_BARREN;
        planet.mineral_class = MINERAL_RESOURCE_POOR;
        planet.planet_special = planet_idx == 0
            ? SYSTEM_SPECIAL_GOLD_DEPOSITS
            : SYSTEM_SPECIAL_NO_SPECIAL;
    }
    game::current_state.players[0].home_planet_id = game::id_planet{0};
    test_stars::Record(0).system_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;

    DOCTEST_CHECK_THROWS_AS(
        MAPGEN::Finalize_Configured_New_Game(game::current_game), std::runtime_error);

    for (int16_t planet_idx = 0; planet_idx < static_cast<int16_t>(game::current_state.planets.size());
         ++planet_idx) {
        DOCTEST_CHECK(test_planets::Record(planet_idx).mineral_class ==
            MINERAL_RESOURCE_POOR);
        DOCTEST_CHECK(test_planets::Record(planet_idx).gravity_class ==
            PLANET_GRAVITY_LOW_G);
        DOCTEST_CHECK(test_planets::Record(planet_idx).size == PLANET_SIZE_SMALL);
        DOCTEST_CHECK(test_planets::Record(planet_idx).climate ==
            PLANET_CLIMATE_BARREN);
        DOCTEST_CHECK(test_planets::Record(planet_idx).planet_special ==
            (planet_idx == 0 ? SYSTEM_SPECIAL_GOLD_DEPOSITS
                             : SYSTEM_SPECIAL_NO_SPECIAL));
    }
    DOCTEST_CHECK(test_stars::Record(0).system_special ==
        SYSTEM_SPECIAL_GOLD_DEPOSITS);
}
