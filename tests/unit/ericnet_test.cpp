#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/ericnet.h"

namespace test::fakes {
    extern int16_t instructor_bonuses[MAX_LEADERS][2];
    extern int32_t last_played_sound;
    extern int32_t environmental_refresh_count;
    extern int32_t colony_can_build_product_count;
    extern s_colony* last_environmental_colony;
}

namespace {
    const int16_t default_reengage_buildings[] = {
        BUILDING_ARTEMIS_SYSTEM_NET,
        BUILDING_BATTLESTATION,
        BUILDING_MISSILE_BASE,
        BUILDING_GROUND_BATTERIES,
        BUILDING_STAR_BASE,
        BUILDING_STAR_FORTRESS,
        BUILDING_STELLAR_CONVERTER,
        BUILDING_FIGHTER_GARRISON,
    };

    const int16_t planetary_shields[] = {
        BUILDING_RADIATION_SHIELD,
        BUILDING_FLUX_SHIELD,
        BUILDING_BARRIER_SHIELD,
    };

    struct s_ericnet_fixture {
        game::s_game owner;
        game::s_game_state& world = owner.world;
        test_ships::s_rows ships{world};

        s_colony& Colony(uint32_t id) { return test_colonies::Record(id, world); }
        s_planet_data& Planet(uint32_t id) { return test_planets::Record(id, world); }
        s_star_data& Star(uint32_t id) { return test_stars::Record(id, world); }

        void Reset_Colony_() {
            game::Reset_Colonies(world);
            game::Reset_Planets(world);
            test_stars::Resize(0, world);
            test_stars::Resize(1, world);
            for (int row = 0; row < 8; ++row) ships.Replace_Row(row, {});
            memset(world.players.data(), 0, sizeof(s_player) * MAX_PLAYERS);
            ship_slots::Resize(world, 0);
            Colony(0).planet_id = game::id_planet{0};
            Planet(0).star_id = game::id_star{0};
            test::fakes::environmental_refresh_count = 0;
            test::fakes::colony_can_build_product_count = 0;
            test::fakes::last_environmental_colony = nullptr;
        }

        void Reset_Homeworld_(uint8_t civilization_level) {
            Reset_Colony_();
            MOX::settings = {};
            world.rules.starting_civilization_level = civilization_level;
            world.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
            world.players[0].ship_designs[0].ship_type = SHIP_TYPE_COMBAT;
            ERICNET::starting_ships = 1;
        }
    };

    void Restore_Default_Reengage_Buildings_() {
        memset(ERICNET::combat_reengage_buildings, BUILDING_NO_BUILDING,
               sizeof(ERICNET::combat_reengage_buildings));
        for (size_t index = 0;
             index < sizeof(default_reengage_buildings) / sizeof(default_reengage_buildings[0]);
             ++index) {
            ERICNET::combat_reengage_buildings[index] =
                static_cast<uint8_t>(default_reengage_buildings[index]);
        }
    }
}

DOCTEST_TEST_CASE("gameplay sound playback follows settings and combat speed") {
    MOX::settings.sound_fx_on = 1;
    MOX::super_fast_flag = 0;

    test::fakes::last_played_sound = -1;
    DOCTEST_CHECK(ERICNET::Mox_Play_Sound(68) == 68);
    DOCTEST_CHECK(test::fakes::last_played_sound == 68);

    test::fakes::last_played_sound = -1;
    DOCTEST_CHECK(ERICNET::Mox_Play_Sound(69) == 69);
    DOCTEST_CHECK(test::fakes::last_played_sound == 69);

    MOX::super_fast_flag = 1;
    DOCTEST_CHECK(ERICNET::Mox_Play_Sound(33) == 0);
    DOCTEST_CHECK(test::fakes::last_played_sound == 69);

    MOX::super_fast_flag = 0;
    MOX::settings.sound_fx_on = 0;
    DOCTEST_CHECK(ERICNET::Mox_Play_Sound(33) == 0);
    DOCTEST_CHECK(test::fakes::last_played_sound == 69);
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "starting Outpost Ships follow the configured civilization levels") {
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
    ERICNET::starting_outpost_ship = 0;
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 3);
    DOCTEST_CHECK(ships[2].d.ship_type == SHIP_TYPE_COLONY);

    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
    ERICNET::starting_outpost_ship = 1;
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 4);
    DOCTEST_CHECK(ships[2].d.ship_type == SHIP_TYPE_OUTPOST);
    DOCTEST_CHECK(ships[3].d.ship_type == SHIP_TYPE_COLONY);

    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_POST_WARP);
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 4);

    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_ADVANCED);
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 0);

    ERICNET::starting_outpost_ship = 0;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "space academy XP is awarded only at a live colony star") {
    Reset_Colony_();
    ship_slots::Resize(world, 1);
    Colony(0).owner = legacy_world::Decode_Player_Slot(0);
    Colony(0).buildings[BUILDING_SPACE_ACADEMY] = 1;
    Planet(0).colony_id = game::id_colony{0};
    Star(0).orbit_planet_ids[0] = game::id_planet{0};
    auto& ship = ships[0];
    ship.position.Set({game::e_ship_location::at_star, game::NO_STAR, game::e_ship_target::antares});
    ERICNET::Do_Academy_At_Location_Check(world, ship);
    DOCTEST_CHECK((ship.crew_experience == 0));
    ship.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ERICNET::Do_Academy_At_Location_Check(world, ship);
    DOCTEST_CHECK((ship.crew_experience == 1));
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "starting Outpost Ships are allocated for every player") {
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
    ERICNET::starting_outpost_ship = 1;
    world.players[1].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
    world.players[1].ship_designs[0].ship_type = SHIP_TYPE_COMBAT;
    Planet(1).star_id = game::id_star{0};

    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{1}, game::id_player{1}, 1);

    DOCTEST_REQUIRE(world.ship_slots.size() == 8);
    for (int16_t ship_idx = 0; ship_idx < 4; ++ship_idx) {
        DOCTEST_CHECK(factions::Legacy_Code(ships[ship_idx].owner) == 0);
    }
    for (int16_t ship_idx = 4; ship_idx < 8; ++ship_idx) {
        DOCTEST_CHECK(factions::Legacy_Code(ships[ship_idx].owner) == 1);
    }
    DOCTEST_CHECK(ships[6].d.ship_type == SHIP_TYPE_OUTPOST);
    DOCTEST_CHECK(ships[7].d.ship_type == SHIP_TYPE_COLONY);

    ERICNET::starting_outpost_ship = 0;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "starting ships can be disabled without changing civilization eligibility") {
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
    ERICNET::starting_ships = 0;
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 0);

    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_POST_WARP);
    ERICNET::starting_ships = 0;
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == 0);

    ERICNET::starting_ships = 1;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "starting outposts prepare reservations for the final player slot in Average and Post-Warp games") {
    for (uint8_t civilization_level : {STARTING_CIVILIZATION_LEVEL_AVERAGE,
                                       STARTING_CIVILIZATION_LEVEL_POST_WARP}) {
        Reset_Homeworld_(civilization_level);
        ERICNET::starting_outpost_ship = 1;
        const int player_idx = MAX_PLAYERS - 1;
        world.players[player_idx].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
        ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{static_cast<uint32_t>(player_idx)}, 1);
        DOCTEST_REQUIRE(world.ship_slots.size() == 4);
        for (int i = 0; i < 4; ++i) DOCTEST_CHECK(ship_slots::Owner(world, i) == game::owner_slot{player_idx});
        DOCTEST_CHECK(ship_slots::At(world, 2).d.ship_type == SHIP_TYPE_OUTPOST);
        DOCTEST_CHECK(ship_slots::At(world, 3).d.ship_type == SHIP_TYPE_COLONY);
    }
    ERICNET::starting_outpost_ship = 0;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "starting ship reservation preparation does not write beyond full ship storage") {
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
    ship_slots::Resize(world, MAX_SHIPS);
    ERICNET::starting_outpost_ship = 1;
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(world.ship_slots.size() == MAX_SHIPS);
    ERICNET::starting_outpost_ship = 0;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "configured starting population stays within colony storage") {
    const INITGAME::s_start saved = INITGAME::start;
    const uint8_t populations[] = {0, 42};

    for (uint8_t population : populations) {
        Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
        ERICNET::starting_ships = 0;
        INITGAME::start.population = population;
        Colony(0).pop_roundoff[0] = 0;

        ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);

        const auto& colony = world.colonies.at(Planet(0).colony_id);
        DOCTEST_CHECK((uint8_t)colony.n_pops == population);
        for (uint8_t index = 0; index < population; ++index) {
            DOCTEST_CHECK((colony.pop[index] != s_colony_pop{}));
        }
        DOCTEST_CHECK(colony.pop_roundoff[0] == 0);
    }

    INITGAME::start = saved;
    ERICNET::starting_ships = 1;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "configured starting marines use the complete byte domain") {
    const INITGAME::s_start saved = INITGAME::start;
    const uint8_t marines[] = {0, 255};

    for (uint8_t marine_count : marines) {
        Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_AVERAGE);
        ERICNET::starting_ships = 0;
        INITGAME::start.marines = marine_count;

        ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);

        DOCTEST_CHECK(world.colonies.at(Planet(0).colony_id).military[0] == marine_count);
    }

    INITGAME::start = saved;
    ERICNET::starting_ships = 1;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "Advanced civilization derives population independently of configuration") {
    const INITGAME::s_start saved = INITGAME::start;
    const uint8_t populations[] = {0, 42};

    for (uint8_t population : populations) {
        Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_ADVANCED);
        INITGAME::start.population = population;

        ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);

        DOCTEST_CHECK((uint8_t)world.colonies.at(Planet(0).colony_id).n_pops == 8);
    }

    INITGAME::start = saved;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "crew turn updates use the best active colony instructor for each owner") {
    struct s_crew_scope {
        decltype(test::fakes::instructor_bonuses) saved_bonuses;
        uint8_t saved_turn_xp = ERICNET::crew_gains_turn_xp;
        uint16_t saved_cap = MOX::crew_data[CREW_QUALITY_ELITE].experience;

        s_crew_scope() {
            memcpy(saved_bonuses, test::fakes::instructor_bonuses, sizeof(saved_bonuses));
        }

        ~s_crew_scope() {
            memcpy(test::fakes::instructor_bonuses, saved_bonuses, sizeof(saved_bonuses));
            ERICNET::crew_gains_turn_xp = saved_turn_xp;
            MOX::crew_data[CREW_QUALITY_ELITE].experience = saved_cap;
        }
    } crew_scope;
    Reset_Colony_();
    auto& state = world;
    state.leaders = game::s_game_state{}.leaders;
    memset(test::fakes::instructor_bonuses, 0, sizeof(test::fakes::instructor_bonuses));
    for (auto& leader : state.leaders) leader.employer = game::NO_PLAYER;
    for (int i = 0; i < 6; ++i) {
        auto& leader = state.leaders.at(i);
        leader.id = leader_slots::Decode(i);
        leader.employer = legacy_world::Decode_Player_Slot(i < 2 || i == 5 ? 0 : 1);
        leader.type = LEADER_TYPE_COLONY;
    }
    test::fakes::instructor_bonuses[0][0] = 3;
    test::fakes::instructor_bonuses[1][1] = 5;
    test::fakes::instructor_bonuses[2][0] = 7;
    state.leaders[2].eta = 1;
    test::fakes::instructor_bonuses[3][0] = 9;
    state.leaders[3].type = LEADER_TYPE_SHIP;
    test::fakes::instructor_bonuses[4][0] = 2;
    test::fakes::instructor_bonuses[5][0] = 99;
    state.leaders[5].status = -1;
    int16_t bonuses[MAX_PLAYERS] = {};
    ERICNET::Best_Instructor_Bonus(state, bonuses);
    DOCTEST_CHECK(bonuses[0] == 5);
    DOCTEST_CHECK(bonuses[1] == 2);

    ship_slots::Resize(state, 4);
    test_ships::Rows(state).resize(static_cast<int16_t>(state.ship_slots.size()));
    for (int i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) test_ships::Rows(state)[i].status = 5;
    for (int i = 0; i < 4; ++i) ships[i].crew_experience = 10;
    ships[0].status = 0;
    ships[0].owner = factions::From_Legacy(0);
    ships[1].status = 0;
    ships[1].owner = factions::From_Legacy(1);
    ships[2].owner = factions::From_Legacy(0);
    ships[3].status = 0;
    ships[3].owner = factions::From_Legacy(MAX_PLAYERS);
    ERICNET::crew_gains_turn_xp = 1;
    MOX::crew_data[CREW_QUALITY_ELITE].experience = 1000;
    ERICNET::Do_All_Ships_XP_Check(state);
    DOCTEST_CHECK((ships[0].crew_experience == 16));
    DOCTEST_CHECK((ships[1].crew_experience == 13));
    DOCTEST_CHECK((ships[2].crew_experience == 10));
    DOCTEST_CHECK((ships[3].crew_experience == 10));
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "crew turn experience can be disabled without suppressing other gains") {
    Reset_Colony_();
    ships[0].crew_experience = 10;
    ERICNET::crew_gains_turn_xp = 1;
    ERICNET::Do_XP_For_Ship(world, ships[0], 2);
    DOCTEST_CHECK(ships[0].crew_experience == 13);

    ships[0].crew_experience = 10;
    ERICNET::crew_gains_turn_xp = 0;
    ERICNET::Do_XP_For_Ship(world, ships[0], 2);
    DOCTEST_CHECK(ships[0].crew_experience == 12);

    ERICNET::crew_gains_turn_xp = 1;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "crew progression preserves the full unsigned experience domain") {
    Reset_Colony_();
    MOX::crew_data[CREW_QUALITY_GREEN].experience = 0;
    MOX::crew_data[CREW_QUALITY_REGULAR].experience = 32768;
    MOX::crew_data[CREW_QUALITY_VETERAN].experience = 40000;
    MOX::crew_data[CREW_QUALITY_ELITE].experience = UINT16_MAX;
    MOX::crew_data[CREW_QUALITY_ULTRA_ELITE].experience = UINT16_MAX;
    ships[0].crew_experience = 32768;

    ERICNET::Calc_Ship_Level(world, ships[0]);
    DOCTEST_CHECK(ships[0].crew_quality == CREW_QUALITY_REGULAR);

    ERICNET::crew_gains_turn_xp = 1;
    ships[0].crew_experience = UINT16_MAX;
    ERICNET::Do_XP_For_Ship(world, ships[0], 2);
    DOCTEST_CHECK(ships[0].crew_experience == UINT16_MAX);
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "crew XP ceiling allows extra experience without changing crew ranks") {
    Reset_Colony_();
    const uint16_t thresholds[] = {0, 50, 150, 500, 1000};
    uint16_t saved_thresholds[CREW_QUALITY_COUNT];
    for (int i = 0; i < CREW_QUALITY_COUNT; ++i) {
        saved_thresholds[i] = MOX::crew_data[i].experience;
        MOX::crew_data[i].experience = thresholds[i];
    }
    const uint16_t saved_xp_cap = ERICNET::crew_xp_cap;
    const uint8_t saved_turn_xp = ERICNET::crew_gains_turn_xp;
    ERICNET::crew_gains_turn_xp = 1;
    s_ship_data ship{};
    ship.owner = factions::From_Player(game::id_player{0});
    ship.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship.crew_experience = 498;

    ERICNET::crew_xp_cap = 0;
    ERICNET::Do_XP_For_Ship(world, ship, 5);
    DOCTEST_CHECK((ship.crew_experience == 500));
    DOCTEST_CHECK(ship.crew_quality == CREW_QUALITY_ELITE);

    ERICNET::crew_xp_cap = 1500;
    ERICNET::Do_XP_For_Ship(world, ship, 600);
    DOCTEST_CHECK((ship.crew_experience == 1101));
    DOCTEST_CHECK(ship.crew_quality == CREW_QUALITY_ELITE);
    world.players[0].traits[TRAIT_WARLORD] = 1;
    ERICNET::Do_XP_For_Ship(world, ship, 600);
    DOCTEST_CHECK((ship.crew_experience == 1500));
    DOCTEST_CHECK(ship.crew_quality == CREW_QUALITY_ULTRA_ELITE);

    ERICNET::crew_xp_cap = UINT16_MAX;
    ship.crew_experience = UINT16_MAX;
    // An academy grant at the storage ceiling must not wrap XP to zero.
    std::ranges::fill(Star(0).orbit_planet_ids, game::NO_PLANET);
    Star(0).orbit_planet_ids[0] = game::id_planet{0};
    Planet(0).colony_id = game::id_colony{0};
    Colony(0).owner = game::id_player{0};
    Colony(0).buildings[BUILDING_SPACE_ACADEMY] = 1;
    ERICNET::Do_XP_For_Ship(world, ship, 2);
    DOCTEST_CHECK((ship.crew_experience == UINT16_MAX));

    for (int i = 0; i < CREW_QUALITY_COUNT; ++i) {
        MOX::crew_data[i].experience = saved_thresholds[i];
    }
    ERICNET::crew_xp_cap = saved_xp_cap;
    ERICNET::crew_gains_turn_xp = saved_turn_xp;
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "Warlord promotion stays within the crew quality table") {
    Reset_Colony_();
    MOX::crew_data[CREW_QUALITY_GREEN].experience = 0;
    MOX::crew_data[CREW_QUALITY_REGULAR].experience = 50;
    MOX::crew_data[CREW_QUALITY_VETERAN].experience = 150;
    MOX::crew_data[CREW_QUALITY_ELITE].experience = 500;
    MOX::crew_data[CREW_QUALITY_ULTRA_ELITE].experience = 501;
    ships[0].owner = factions::From_Legacy(0);
    ships[0].crew_experience = 500;
    world.players[0].traits[TRAIT_WARLORD] = 1;

    ERICNET::Calc_Ship_Level(world, ships[0]);

    DOCTEST_CHECK(ships[0].crew_quality == CREW_QUALITY_ULTRA_ELITE);
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "initial building priority stops at none and stays within its capacity") {
    int16_t saved[ERICNET::INITIAL_BUILDING_CAPACITY];
    memcpy(saved, ERICNET::buildlist, sizeof(saved));

    for (int index = 0; index < ERICNET::INITIAL_BUILDING_CAPACITY; ++index) {
        ERICNET::buildlist[index] = BUILDING_AUTOMATED_FACTORY;
    }
    ERICNET::buildlist[2] = BUILDING_NO_BUILDING;
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_ADVANCED);
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(test::fakes::colony_can_build_product_count == 2);

    for (int index = 0; index < ERICNET::INITIAL_BUILDING_CAPACITY; ++index) {
        ERICNET::buildlist[index] = BUILDING_AUTOMATED_FACTORY;
    }
    Reset_Homeworld_(STARTING_CIVILIZATION_LEVEL_ADVANCED);
    ERICNET::Init_Homeworld_Colony2(world, game::id_planet{0}, game::id_player{0}, 1);
    DOCTEST_CHECK(test::fakes::colony_can_build_product_count ==
                  ERICNET::INITIAL_BUILDING_CAPACITY);

    memcpy(ERICNET::buildlist, saved, sizeof(saved));
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "Artificial Planets use configured population capacity") {
    const COLCALC::s_population_capacity saved = COLCALC::population_capacity;

    struct s_case {
        int8_t source_type;
        int8_t expected_size;
        uint8_t capacity;
    };
    const s_case cases[] = {
        {PLANET_TYPE_GAS_GIANT, PLANET_SIZE_HUGE, 255},
        {PLANET_TYPE_ASTEROID, PLANET_SIZE_LARGE, 128},
    };

    for (const s_case& test_case : cases) {
        Reset_Colony_();
        test_planets::Set(1, {}, world);
        for (int orbit = 0; orbit < 5; ++orbit) {
            Star(0).orbit_planet_ids[orbit] = game::NO_PLANET;
        }
        Star(0).orbit_planet_ids[0] = game::id_planet{1};
        Planet(1).planet_type = test_case.source_type;
        COLCALC::population_capacity.size[test_case.expected_size] =
            test_case.capacity;

        ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_ARTIFICIAL_PLANET);

        DOCTEST_CHECK(Planet(1).planet_type == PLANET_TYPE_PLANET);
        DOCTEST_CHECK(Planet(1).size == test_case.expected_size);
        DOCTEST_CHECK(Planet(1).max_population == test_case.capacity);
    }

    COLCALC::population_capacity = saved;
}

DOCTEST_TEST_SUITE("building combat re-engagement") {

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "adding an environmental building refreshes the affected colony") {
    Reset_Colony_();
    Colony(0).climate = PLANET_CLIMATE_ARID;
    Planet(0).climate = PLANET_CLIMATE_ARID;

    ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_TERRAFORMING);

    DOCTEST_CHECK(Planet(0).climate == PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(test::fakes::environmental_refresh_count == 1);
    DOCTEST_CHECK(test::fakes::last_environmental_colony == &Colony(0));
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "default defenses invalidate ignored combat when added or removed") {
    Restore_Default_Reengage_Buildings_();
    for (int16_t building_id : default_reengage_buildings) {
        Reset_Colony_();
        Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
        ERICNET::Add_Building(world, game::id_colony{0}, building_id);
        DOCTEST_CHECK(Star(0).ignore_combat_ships.none());

        Reset_Colony_();
        Colony(0).buildings[building_id] = 1;
        Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
        ERICNET::Remove_Building(owner, game::id_colony{0}, building_id);
        DOCTEST_CHECK(Star(0).ignore_combat_ships.none());
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "planetary shields preserve ignored combat by default") {
    Restore_Default_Reengage_Buildings_();
    for (int16_t building_id : planetary_shields) {
        Reset_Colony_();
        Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
        ERICNET::Add_Building(world, game::id_colony{0}, building_id);
        DOCTEST_CHECK(Star(0).ignore_combat_ships == game::player_bitmap::From_Byte(0x3F));

        Reset_Colony_();
        Colony(0).buildings[building_id] = 1;
        Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
        ERICNET::Remove_Building(owner, game::id_colony{0}, building_id);
        DOCTEST_CHECK(Star(0).ignore_combat_ships == game::player_bitmap::From_Byte(0x3F));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_ericnet_fixture, "configured building list controls combat invalidation") {
    memset(ERICNET::combat_reengage_buildings, BUILDING_NO_BUILDING,
           sizeof(ERICNET::combat_reengage_buildings));
    ERICNET::combat_reengage_buildings[0] = BUILDING_RADIATION_SHIELD;

    Reset_Colony_();
    Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
    ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_RADIATION_SHIELD);
    DOCTEST_CHECK(Star(0).ignore_combat_ships.none());

    Reset_Colony_();
    Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
    ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_MISSILE_BASE);
    DOCTEST_CHECK(Star(0).ignore_combat_ships == game::player_bitmap::From_Byte(0x3F));

    Reset_Colony_();
    Colony(0).buildings[BUILDING_RADIATION_SHIELD] = 1;
    Star(0).ignore_combat_ships = game::player_bitmap::From_Byte(0x3F);
    ERICNET::Remove_Building(owner, game::id_colony{0}, BUILDING_RADIATION_SHIELD);
    DOCTEST_CHECK(Star(0).ignore_combat_ships.none());

    Restore_Default_Reengage_Buildings_();
}

}
