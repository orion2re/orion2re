#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/ship_slots.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/game_state.h"
#include "game/ship_location_queries.h"

#include "doctest/doctest.h"
#include "lua/lua_game_ship_identity.h"

namespace {
    constexpr int16_t spawn_slot = 17;

    struct s_spawn_fixture {
        game::s_game_state world;
        int16_t saved_scale = MOX::cur_map_scale;
        int16_t saved_x = MOX::cur_map_x;
        int16_t saved_y = MOX::cur_map_y;
        int16_t saved_max_scale = MOX::max_map_scale;
        int16_t saved_star_width = MOX::star_width;
        int16_t saved_star_height = MOX::star_height;

        s_spawn_fixture() {
            world.antares_destination.x = -1;
            world.antares_destination.y = -1;
            test_stars::Resize(1, world);
            ship_slots::Resize(world, spawn_slot + 1);
            MOX::star_width = 33;
            MOX::star_height = 33;
        }

        ~s_spawn_fixture() {

            MOX::cur_map_scale = saved_scale;
            MOX::cur_map_x = saved_x;
            MOX::cur_map_y = saved_y;
            MOX::max_map_scale = saved_max_scale;
            MOX::star_width = saved_star_width;
            MOX::star_height = saved_star_height;
        }
    };

    struct s_spawn_result {
        int16_t x;
        int16_t y;
        uint32_t seed;
        uint32_t next_roll;
    };

    s_spawn_result Spawn_(game::s_game_state& world, uint32_t seed, int16_t scale, int16_t type, uint8_t randomize_xy = 1) {
        MOX::cur_map_scale = scale;
        MOX::cur_map_x = 123;
        MOX::cur_map_y = 456;
        world.random_seed = seed;
        s_ship_design design = {};
        design.cost = 321;
        design.ship_type = SHIP_TYPE_COMBAT;
        strcpy(design.name, "Spawn fixture");
        const s_ship_design original_design = design;
        ship_slots::Put(world, spawn_slot, ship_slots::Vacant(game::owner_slot{MAX_PLAYERS}));
        DOCTEST_CHECK(world.ship_slots[spawn_slot] == game::NO_SHIP);
        const uint64_t generation = orion2re::lua::game::Ship_Generation(world, spawn_slot);

        const auto key = SHIPS::Set_Nonplayer_Ship_XY(world, game::Destination_At_Row(world, 0),
            type, &design, randomize_xy, SHIPS::Live_Nonplayer_Placement());
        DOCTEST_REQUIRE(key != game::NO_SHIP);
        DOCTEST_CHECK(game::Ship_Slot(world, key) == spawn_slot);
        DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(world, spawn_slot) == generation + 1);
        const s_ship_data& spawned = test_ships::Rows(world)[spawn_slot];
        DOCTEST_CHECK((factions::Legacy_Code(spawned.owner) == type));
        DOCTEST_CHECK((spawned.d.cost == design.cost));
        DOCTEST_CHECK((spawned.d.ship_type == design.ship_type));
        DOCTEST_CHECK(strcmp(spawned.d.name, design.name) == 0);
        DOCTEST_CHECK(design == original_design);
        DOCTEST_CHECK(MOX::cur_map_scale == scale);
        DOCTEST_CHECK(MOX::cur_map_x == 123);
        DOCTEST_CHECK(MOX::cur_map_y == 456);

        return {spawned.x, spawned.y, world.random_seed, game_random::Random(world, 100)};
    }
} // namespace

DOCTEST_TEST_CASE_FIXTURE(s_spawn_fixture, "nonplayer spawning preserves full-map coordinates and random sequence regardless of star pictures") {
    struct s_case {
        uint32_t seed;
        int16_t x;
        int16_t y;
        int16_t expected_x;
        int16_t expected_y;
        uint32_t expected_seed;
    };
    const s_case cases[] = {
        {0, 759, 600, 816, 633, 0x0DAA96F5},
        {1, 759, 600, 831, 513, 0xD9E2B600},
        {0xDEADBEEF, 759, 600, 804, 555, 0x74134DE8},
        {1, 30, 30, 120, 120, 0xF94BDF32},
        {1, 1488, 1170, 1416, 1089, 0xF94BDF32},
        {UINT32_MAX, 30, 1170, 153, 1086, 0x9F609E64},
        {20, 1518, 1200, 1464, 1089, 0xB0D6E603},
    };

    MOX::max_map_scale = 30;
    world.geometry.max_x = 1518;
    world.geometry.max_y = 1200;
    for (const s_case& test_case : cases) {
        DOCTEST_CAPTURE(test_case.seed);
        test_stars::Record(0, world).x = test_case.x;
        test_stars::Record(0, world).y = test_case.y;
        const s_spawn_result result = Spawn_(world, test_case.seed, 30, NONPLAYER_SHIP_TYPE_ANTARAN);
        DOCTEST_CHECK(result.x == test_case.expected_x);
        DOCTEST_CHECK(result.y == test_case.expected_y);
        DOCTEST_CHECK(result.seed == test_case.expected_seed);
    }
}

DOCTEST_TEST_CASE("nonplayer event spawning, reproduction, routing and beast loss stay in the supplied world") {
    constexpr game::id_player victim{0};
    constexpr game::id_ship transport{90000}, parent{90001}, offspring{90002};
    test::s_saved_value saved_settings{MOX::settings};
    test::s_saved_value saved_player{MOX::local_player};
    test::s_saved_value eel_design{SHIP_CONFIG::eel_templates[1]};
    test::s_saved_value eel_name{MOX::race_names[18]};
    test::s_saved_value npc_rules{AIMOVE::rules};
    static char name[] = "Space Eel";
    MOX::settings = {};
    MOX::local_player = victim;
    MOX::race_names[18] = name;
    SHIP_CONFIG::eel_templates[1].ftl_type = DRIVE_NUCLEAR_DRIVE;
    AIMOVE::rules.eel_spawn_frequency = 30;
    AIMOVE::rules.max_eels = 4;

    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    state.player_count = 2;
    state.stardate = 35123;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = parent.id;
    state.geometry.max_x = 1518;
    state.geometry.max_y = 1200;
    state.message_capacity[0] = state.message_capacity[1] = 4;
    state.first_message[1] = 4;
    const auto origin = game::Create_Star(state, {.x = 759, .y = 600});
    const auto target = game::Create_Star(state, {.x = 879, .y = 600});
    DOCTEST_REQUIRE(origin);
    DOCTEST_REQUIRE(target);
    const auto planet = game::Create_Planet(state, {.star_id = *target});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = victim, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*target).orbit_planet_ids[0] = *planet;
    state.stars.at(*target).has_colony.set(victim);

    s_ship_data ship{};
    ship.id = transport;
    ship.owner = factions::From_Player(victim);
    ship.officer_id = game::NO_LEADER;
    ship.d.ship_type = SHIP_TYPE_TRANSPORT;
    ship.position.Set({game::e_ship_location::in_flight, *target});
    ship.status = 1;
    ship_slots::Resize(state, 3);
    ship_slots::Put(state, 0, ship);
    for (int slot : {1, 2}) ship_slots::Put(state, slot, ship_slots::Vacant(game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN}));
    state.events.records[EVENT_SPACE_EEL] = {.status = 1, .star_target = *origin};

    const auto sentinel = std::make_unique<game::s_game_state>();
    const auto live_before = std::make_unique<game::s_game_state>(*sentinel);
    auto exhausted_owner = std::make_unique<game::s_game>();
    auto* exhausted = &exhausted_owner->world;
    *exhausted = state;
    exhausted->spare_ship_owners.fill(game::NO_OWNER);
    const auto exhausted_before = std::make_unique<game::s_game_state>(*exhausted);
    const SHIPS::s_nonplayer_placement placement{30, 33, 33};

    EVENTS::Event_Twiddle(*owner, {}, placement);
    DOCTEST_REQUIRE(state.ship_slots[1] == parent);
    DOCTEST_CHECK(state.next_ship_id == offspring.id);
    const auto& spawned = state.ships.at(parent);
    DOCTEST_CHECK(int(spawned.x) == 816);
    DOCTEST_CHECK(int(spawned.y) == 633);
    DOCTEST_CHECK(spawned.position.kind == game::e_ship_location::in_flight);
    DOCTEST_CHECK(spawned.position.star_id == *origin);
    DOCTEST_CHECK(state.random_seed == 229283573u);
    DOCTEST_CHECK(*exhausted == *exhausted_before);

    SHIPMOVE::Do_Hyperspace_Beast(*owner, victim);
    DOCTEST_CHECK(int(state.ships.at(transport).status) == 8);
    DOCTEST_CHECK(state.random_seed == 3256818826u);
    for (int i = 0; i < 2; ++i) {
        DOCTEST_REQUIRE(state.message_count[i] == 1);
        const auto notice = state.messages[state.first_message[i]].View();
        DOCTEST_CHECK(notice.msg_type == MSG_TYPE_HYPERSPACE_BEAST);
        DOCTEST_CHECK(notice.u.hyperspace_beast.ship_id.get() == transport);
        DOCTEST_CHECK(notice.u.hyperspace_beast.victim_is_recipient == (i == 0));
    }

    for (int turn = 0; turn < 10 && state.ships.at(parent).status != 0; ++turn) {
        SHIPMOVE::Move_All_Ships_Toward_Stars(state, false);
    }
    DOCTEST_REQUIRE(state.ships.at(parent).status == 0);
    state.ships.at(parent).d.date_of_design = 29;
    AIMOVE::Move_NPCs(state);
    DOCTEST_REQUIRE(state.ship_slots[2] == offspring);
    const auto& routed = state.ships.at(offspring);
    DOCTEST_CHECK(int(routed.d.date_of_design) == 1);
    DOCTEST_CHECK(routed.position.star_id == *target);
    DOCTEST_CHECK(int(routed.status) == 2);
    DOCTEST_CHECK(state.random_seed == 3441282840u); // Destination checks for parent and offspring.
    DOCTEST_REQUIRE(state.message_count[0] == 2);
    DOCTEST_CHECK(state.messages[1].View().msg_type == MSG_TYPE_EEL_SPAWNED);

    EVENTS::Event_Twiddle(*exhausted_owner, {}, placement);
    DOCTEST_CHECK(!exhausted->ships.contains(parent));
    DOCTEST_CHECK(exhausted->next_ship_id == parent.id);
    DOCTEST_CHECK(exhausted->random_seed == 229283573u); // Placement still rolls before reservation failure.
    DOCTEST_CHECK(*sentinel == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_spawn_fixture, "nonplayer spawn coordinates and subsequent randomness are independent of zoom") {
    const int16_t map_scales[] = {30, 10, 15, 20, 36, 54, 100};
    const int16_t classic_scales[] = {10, 15, 20, 30};
    const int16_t types[] = {NONPLAYER_SHIP_TYPE_ANTARAN, NONPLAYER_SHIP_TYPE_AMOEBA};
    const uint32_t seeds[] = {0, 1, 2, 3, 4, 5, 17, 42, 0x12345678, 0xDEADBEEF, UINT32_MAX};

    for (int16_t map_scale : map_scales) {
        DOCTEST_CAPTURE(map_scale);
        MOX::max_map_scale = map_scale;
        auto& geometry = world.geometry;
        geometry.max_x = (int16_t)(506 * map_scale / 10);
        geometry.max_y = (int16_t)(400 * map_scale / 10);
        const int16_t xs[] = {(int16_t)(geometry.max_x / 2), 30, (int16_t)(geometry.max_x - 30)};
        const int16_t ys[] = {(int16_t)(geometry.max_y / 2), 30, (int16_t)(geometry.max_y - 30)};

        for (int16_t x : xs) {
            for (int16_t y : ys) {
                DOCTEST_CAPTURE(x);
                DOCTEST_CAPTURE(y);
                test_stars::Record(0, world).x = x;
                test_stars::Record(0, world).y = y;
                for (uint32_t seed : seeds) {
                    DOCTEST_CAPTURE(seed);
                    const s_spawn_result expected = Spawn_(world, seed, map_scale, NONPLAYER_SHIP_TYPE_ANTARAN);
                    for (int16_t zoom = 0; zoom <= 3; ++zoom) {
                        const int16_t scale = map_scale <= 30
                            ? std::min(map_scale, classic_scales[zoom])
                            : MAP_SCALE::Extended_Scale_For_Zoom_Level_(
                                  map_scale, 3, zoom, MAP_SCALE::MAXIMUM_GALAXY_ZOOM_HALF);
                        DOCTEST_CAPTURE(scale);
                        for (int16_t type : types) {
                            const s_spawn_result actual = Spawn_(world, seed, scale, type);
                            DOCTEST_CHECK(actual.x == expected.x);
                            DOCTEST_CHECK(actual.y == expected.y);
                            DOCTEST_CHECK(actual.seed == expected.seed);
                            DOCTEST_CHECK(actual.next_roll == expected.next_roll);
                        }
                    }
                }
            }
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_spawn_fixture, "nonrandomized nonplayer spawning uses the star coordinates without consuming randomness") {
    test_stars::Record(0, world).x = 731;
    test_stars::Record(0, world).y = 509;
    MOX::max_map_scale = 30;
    for (int16_t scale : {10, 15, 20, 30}) {
        const s_spawn_result result = Spawn_(world, 0x12345678, scale, NONPLAYER_SHIP_TYPE_GUARDIAN, 0);
        DOCTEST_CHECK(result.x == 731);
        DOCTEST_CHECK(result.y == 509);
        DOCTEST_CHECK(result.seed == 0x12345678);
    }
}
