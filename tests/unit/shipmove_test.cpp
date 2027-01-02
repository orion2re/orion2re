#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "game/ship_slots.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/fleet_movement.h"
#include "game/ship_location_queries.h"
#include "game/shipmove.h"
#include "lua/lua_game_ship_identity.h"

namespace TEST_SHIPMOVE {
    extern int icon_refresh_count;
    extern int16_t pooled_officer, killed_officer;
    extern int16_t best_warp[MAX_PLAYERS], ftl_speed[MAX_PLAYERS];
    extern int drive_queries, speed_queries;
    extern void (*on_confirmation)(game::s_game&);
    extern std::vector<std::string> confirmation_messages;
    extern size_t decline_confirmation;
    extern std::vector<s_MSG> messages;
    extern std::vector<int16_t> message_players;
    void Reset_(game::s_game_state& world);
    void Use_Seeded_Random_();
    int16_t Movement_Speed_();
    bool Navigator_Pointer_Supplied_();
    size_t Movement_Nebula_Count_();
} // namespace TEST_SHIPMOVE

namespace {
    game::id_ship Bind_Test_Ship(game::s_game_state& state, int row) {
        DOCTEST_REQUIRE(row >= 0);
        DOCTEST_REQUIRE(row < static_cast<int16_t>(state.ship_slots.size()));
        const auto existing = test_ships::Rows(state)[row].id;
        if (existing != game::NO_SHIP) return existing;
        state.next_ship_id = std::max(state.next_ship_id, 70000u);
        const auto key = game::Allocate_Ship_Id(state);
        DOCTEST_REQUIRE(key != game::NO_SHIP);
        test_ships::Rows(state).Set_Key_At_Row(row, key);
        return key;
    }

    void Bind_Test_Captain(game::s_game_state& state, game::id_ship key, s_leader_data& leader) {
        const auto& ship = state.ships.at(key);
        leader.type = LEADER_TYPE_SHIP;
        leader.status = 1;
        leader.employer = factions::Player(ship.owner);
        leader.ship_location = key;
    }

    struct s_move_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& state = owner.world;
        test_stars::Slots<MAX_STARS> stars{state};
        test_ships::s_rows rows{state};

        void Reset() { TEST_SHIPMOVE::Reset_(state); }
        game::id_ship Bind_Test_Ship(int row) { return ::Bind_Test_Ship(state, row); }
        game::s_star_destination Destination(int row) { return game::Destination_At_Row(state, row); }
        void Bind_Test_Captain(game::id_ship ship, s_leader_data& leader) { ::Bind_Test_Captain(state, ship, leader); }
    };
}

DOCTEST_TEST_CASE("ship records follow sparse keys independently of projected rows") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.ship_slots.resize(4, game::NO_SHIP);
    const game::id_ship first{90000};
    const game::id_ship second{70000};
    ship_slots::Put(state, 0, s_ship_data{.id = first});
    ship_slots::Put(state, 3, s_ship_data{.id = second});
    const auto* record = &state.ships.at(first);
    DOCTEST_CHECK(state.ships.size() == 2);
    std::swap(state.ship_slots[0], state.ship_slots[3]);
    DOCTEST_CHECK(&state.ships.at(first) == record);
    DOCTEST_CHECK(state.ship_slots[3] == first);
    DOCTEST_CHECK(state.ship_slots[0] == second);
    DOCTEST_CHECK_THROWS_AS(ship_slots::Put(state, 1, *record), std::logic_error);
    DOCTEST_CHECK(state.ship_slots[3] == first);
    DOCTEST_CHECK(state.ship_slots[1] == game::NO_SHIP);

    const game::id_ship replacement{120000};
    ship_slots::Put(state, 3, ship_slots::Vacant(game::owner_slot{1}));
    DOCTEST_CHECK_FALSE(state.ships.contains(first));
    DOCTEST_CHECK(state.ship_slots[3] == game::NO_SHIP);
    DOCTEST_CHECK(state.ship_slots.size() == 4);
    DOCTEST_CHECK(ship_slots::Owner(state, 3) == game::owner_slot{1});
    ship_slots::Put(state, 3, s_ship_data{.owner = game::owner_slot{1}, .id = replacement});
    DOCTEST_CHECK(state.ship_slots[3] == replacement);
    DOCTEST_CHECK(state.ship_slots[0] == second);
    DOCTEST_CHECK_FALSE(state.ships.contains(first));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "fuel loss marks out-of-range ships in each supplied world") {
    Reset();
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    DOCTEST_REQUIRE(game::Create_Star(state, {.has_colony = game::player_bitmap::From_Byte(1)}));
    const auto distant = *game::Create_Star(state, {.x = 300});
    test_ships::Rows(state).resize(1);
    ship_slots::Resize(state, 1);
    test_ships::Rows(state)[0].position = {game::e_ship_location::at_star, distant};
    state.players[0].ship_range = 2;
    state.player_count = 1;
    lostship::Mark_Out_Of_Range_Ships(state, game::id_player{0});

    DOCTEST_CHECK((test_ships::Rows(state)[0].status == 9));
    lostship::Mark_Out_Of_Range_Ships(owner.world, game::id_player{0});
    DOCTEST_CHECK((rows[0].status == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "indexed fuel reach preserves allied supply through a visited wormhole") {
    Reset();
    auto storage = std::make_unique<game::s_game_state>();
    auto& world = *storage;
    constexpr game::id_player player{0}, ally{1};
    world.player_count = 2;
    world.players[player.id].ship_range = 2;
    world.players[player.id].treaty[ally.id] = 2;
    world.next_star_id = 90000;
    const auto supply = *game::Create_Star(world, {.has_colony = game::player_bitmap::Only(ally)});
    const auto exit = *game::Create_Star(world, {.x = 90});
    const auto target = *game::Create_Star(world, {.x = 600});
    world.stars.at(target).wormhole_star_id = exit;
    world.stars.at(exit).visited.set(ally);
    const auto& destination = world.stars.at(target);
    DOCTEST_CHECK_FALSE(SHIPMOVE::Star_In_Normal_Range_Of_Player(world, destination, player));
    DOCTEST_CHECK(SHIPMOVE::Star_In_Extended_Range_Of_Player(world, destination, player));
    SHIPMOVE::s_fuel_range_queries queries(world);
    DOCTEST_CHECK(queries.Reach(destination, player) == SHIPMOVE::e_fuel_reach::extended);
    DOCTEST_CHECK(queries.Reach(world.stars.at(supply), player) == SHIPMOVE::e_fuel_reach::normal);

    world.stars.at(exit).visited.reset(ally);
    SHIPMOVE::s_fuel_range_queries unvisited(world);
    DOCTEST_CHECK(unvisited.Reach(destination, player) == SHIPMOVE::e_fuel_reach::outside);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "nonplayer slot reuse does not reuse a ship identity") {
    Reset();
    ship_slots::Resize(state, 1);
    state.next_ship_id = 90000;
    rows[0].owner = game::owner_slot{MAX_PLAYERS};
    rows[0].status = 5;
    DOCTEST_REQUIRE(SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{MAX_PLAYERS}, nullptr, 0, 0) == game::id_ship{90000});
    DOCTEST_CHECK(rows[0].id == game::id_ship{90000});
    rows[0].status = 5;
    DOCTEST_REQUIRE(SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{MAX_PLAYERS}, nullptr, 0, 0) == game::id_ship{90001});
    DOCTEST_CHECK(rows[0].id == game::id_ship{90001});
    DOCTEST_CHECK(state.next_ship_id == 90002);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "stopping transit changes location and activity without arrival side effects") {
    Reset();
    auto* ship = &rows[0];
    ship->status = 2;
    ship->position = legacy_world::Location_From_Slot(game::e_ship_location::in_wormhole, 1, std::ssize(state.stars));
    ship->x = 37;
    ship->y = 19;
    ship->mission = 5;
    DOCTEST_REQUIRE(SHIPMOVE::Stop_Ship_Transit(state, ship, Destination(0)));
    DOCTEST_CHECK((int8_t)ship->status == 0);
    DOCTEST_CHECK(game::Ship_Orbit_Row(state, ship->position) == 0);
    DOCTEST_CHECK((int16_t)ship->x == 37);
    DOCTEST_CHECK((int16_t)ship->y == 19);
    DOCTEST_CHECK((int8_t)ship->mission == 5);
    ship->status = 2;
    DOCTEST_CHECK_FALSE(SHIPMOVE::Stop_Ship_Transit(state, ship, {game::e_star_destination::star, game::NO_STAR}));
    DOCTEST_CHECK((int8_t)ship->status == 2);
    DOCTEST_REQUIRE(SHIPMOVE::Stop_Ship_Transit(state, ship, {}));
    DOCTEST_CHECK(game::Ship_Orbit_Row(state, ship->position) == -1);
    DOCTEST_CHECK((int8_t)ship->status == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "hypothetical fleet origins preserve legacy evaluation without mutating ships") {
    struct s_case {
        int8_t status;
        bool partial;
    };
    const s_case cases[] = {{0, false}, {1, false}, {2, false}, {0, true}, {1, true}, {2, true}};
    for (auto test : cases) {
        const int8_t status = test.status;
        Reset();
        test_stars::Resize(3, state);
        ship_slots::Resize(state, 2);
        stars[2].x = 240;
        stars[0].has_jumpgate = game::player_bitmap::From_Byte(1);
        stars[2].has_jumpgate = game::player_bitmap::From_Byte(1);
        for (int32_t i = 0; i < 2; ++i) {
            if (i != 0) {
                auto copy = rows[0];
                copy.id = game::id_ship{static_cast<uint32_t>(i)};
                rows.Replace_Row(i, copy);
            }
            auto& ship = rows[i];
            ship.owner = game::owner_slot{0};
            ship.status = status;
            ship.position = {static_cast<game::e_ship_location>(status), game::id_star{1}};
            ship.x = 120;
            ship.travelling_speed = 6;
            ship.group_has_navigator = 1;
            ship.special_device_damage_flags[0] |= 1;
            ship.prior_jump_gate_stardate = state.stardate;
            ship.prior_jump_gate_destination = game::id_star{2};
        }
        const auto lead = Bind_Test_Ship(0);
        const auto escort = Bind_Test_Ship(1);
        const std::array<s_ship_data, 2> before{test_ships::Rows(state)[0], test_ships::Rows(state)[1]};
        const auto ships = test.partial ? std::vector{lead, lead} : std::vector{lead, escort, lead};
        for (const auto key : ships) {
            const auto ship_entry = state.ships.find(key);
            auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;
            ship->position = legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, std::ssize(state.stars));
            ship->x = stars[0].x;
            ship->y = stars[0].y;
        }
        s_ship_move_info expected{};
        SHIPMOVE::Evaluate_Fleet_Move(state, ships, Destination(2), &expected);
        for (int32_t i = 0; i < 2; ++i) rows[i] = before[i];

        s_ship_move_info actual{};
        SHIPMOVE::Evaluate_Fleet_Move(state, ships, Destination(2), &actual, game::Star_Key_At_Slot(state, 0));
        DOCTEST_CHECK(memcmp(&actual, &expected, sizeof(actual)) == 0);
        for (int32_t i = 0; i < 2; ++i) DOCTEST_CHECK(rows[i] == before[i]);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "movement to assigned planet star keeps auto-colonization") {
    struct s_case {
        int16_t initial_location;
        int8_t turns_left;
        int16_t expected_location;
    };

    const s_case cases[] = {
        {0, 0, 7},
        {0, 1, 7 + SHIP_LOCATION_WORMHOLE_OFFSET},
        {SHIP_LOCATION_MOVING_OFFSET, 1, 7 + SHIP_LOCATION_MOVING_OFFSET},
    };

    for (const s_case& test_case : cases) {
        Reset();
        test_planets::Record(70000, state).star_id = game::id_star{7};
        test_stars::Resize(9, state);
        test_stars::Reset(state, 9);
        rows[0].d.ship_type = SHIP_TYPE_COLONY;
        rows[0].colonization_target = game::id_planet{70000};
        rows[0].position = legacy_world::Decode_Stored_Ship_Location(test_case.initial_location, std::ssize(state.stars));

        const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
        s_ship_move_info move_info = {};
        move_info.turns_left = test_case.turns_left;

        DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(7), &move_info));

        DOCTEST_CHECK(rows[0].position == legacy_world::Decode_Stored_Ship_Location(test_case.expected_location, std::ssize(state.stars)));
        DOCTEST_CHECK(rows[0].colonization_target == game::id_planet{70000});
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "fleet range refresh uses the highest researched fuel tier and drive services") {
    Reset();
    state.player_count = 2;
    auto& players = state.players;
    TECHDATA::fuel[1].tech_app_id = TECH_APP_NUCLEAR_DRIVE;
    TECHDATA::fuel[1].ship_range = 4;
    TECHDATA::fuel[2].tech_app_id = TECH_APP_NUCLEAR_BOMB;
    TECHDATA::fuel[2].ship_range = 9;
    for (int i = 0; i < 2; ++i) players[i].tech_applications[TECH_APP_NUCLEAR_DRIVE] = TECH_RESEARCH_STATUS_RESEARCHED;
    players[1].tech_applications[TECH_APP_NUCLEAR_BOMB] = TECH_RESEARCH_STATUS_RESEARCHED;
    TEST_SHIPMOVE::best_warp[0] = 2;
    TEST_SHIPMOVE::best_warp[1] = 3;
    TEST_SHIPMOVE::ftl_speed[0] = 5;
    TEST_SHIPMOVE::ftl_speed[1] = 8;
    SHIPMOVE::Update_All_Ship_Ranges(state);
    DOCTEST_CHECK((players[0].ship_range == 4));
    DOCTEST_CHECK((players[1].ship_range == 9));
    DOCTEST_CHECK((players[0].best_ftl_drive == 2));
    DOCTEST_CHECK((players[1].best_ftl_drive == 3));
    DOCTEST_CHECK((players[0].ship_speed == 5));
    DOCTEST_CHECK((players[1].ship_speed == 8));
    DOCTEST_CHECK(TEST_SHIPMOVE::drive_queries == 2);
    DOCTEST_CHECK(TEST_SHIPMOVE::speed_queries == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "spare ship slots reserve bounded Antaran capacity before player rotation") {
    for (int antaran_count : {0, 25}) {
        Reset();
        state.player_count = 2;
        ship_slots::Resize(state, 0);
        rows.resize(0);
        state.antarans.offensive_ships[0] = antaran_count;
        SHIPMOVE::Allocate_New_Ship_Slots(state);
        const int reserved = antaran_count == 0 ? 2 : 20;
        DOCTEST_CHECK(rows.empty());
        for (int i = 0; i < reserved; ++i) DOCTEST_CHECK(ship_slots::Owner(state, i) == game::owner_slot{MAX_PLAYERS});
        for (int i = reserved; i < MAX_SHIPS; ++i) DOCTEST_CHECK(ship_slots::Owner(state, i) == game::owner_slot{(i - reserved) % 2});
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "reservation restoration ignores invalid colony owners and terminates without living players") {
    Reset();
    state.player_count = 2;
    MOX::local_player = game::id_player{0};
    test_colonies::Record(0, state).owner = game::id_player{INT8_MAX};
    ship_slots::Resize(state, 1);
    test_ships::Rows(state)[0].status = 0;
    test_ships::Rows(state)[0].owner = game::owner_slot{1};
    SHIPMOVE::Allocate_New_Ship_Slots(state);
    DOCTEST_CHECK(ship_slots::Owner(state, 0) == game::owner_slot{1});
    DOCTEST_CHECK(ship_slots::At(state, 0).status == 0);
    state.players[0].eliminated = state.players[1].eliminated = 1;
    SHIPMOVE::Allocate_New_Ship_Slots(state);
    DOCTEST_CHECK(state.ship_slots.size() == 1);
    state.player_count = 0;
    SHIPMOVE::Allocate_New_Ship_Slots(state);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "nonplayer allocation grows through reserved holes without reordering them") {
    Reset();
    test_ships::Rows(state).resize(0);
    ship_slots::Resize(state, 0);
    ship_slots::Reserve(state, 0, game::owner_slot{1});
    ship_slots::Reserve(state, 1, game::owner_slot{2});
    ship_slots::Reserve(state, 2, game::owner_slot{MAX_PLAYERS});
    ship_slots::Reserve(state, 3, game::owner_slot{MAX_PLAYERS});

    const auto key = SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{MAX_PLAYERS}, nullptr, 0, 0);
    DOCTEST_REQUIRE(key != game::NO_SHIP);
    DOCTEST_REQUIRE(test_ships::Rows(state).size() == 3);
    DOCTEST_CHECK(state.ship_slots.size() == 3);
    DOCTEST_CHECK(state.ship_slots == std::vector{game::NO_SHIP, game::NO_SHIP, key});
    DOCTEST_CHECK(state.ships.size() == 1);
    DOCTEST_CHECK(ship_slots::Owner(state, 0) == game::owner_slot{1});
    DOCTEST_CHECK(ship_slots::Owner(state, 1) == game::owner_slot{2});
    DOCTEST_CHECK(ship_slots::Owner(state, 3) == game::owner_slot{MAX_PLAYERS});
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "whole-turn movement updates arrivals and idle missions without refreshing icons") {
    Reset();
    ship_slots::Resize(state, 2);
    stars[0].just_visited = game::player_bitmap::From_Byte(1);
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].travelling_speed = 4;
    rows[0].turns_left = 1;
    rows[1].mission = 7;
    SHIPMOVE::Move_All_Ships_Toward_Stars(state, true);
    DOCTEST_CHECK((game::Ship_Orbit_Row(state, rows[0].position) == 1));
    DOCTEST_CHECK((rows[0].status == 0));
    DOCTEST_CHECK((rows[1].mission == 0));
    DOCTEST_CHECK((stars[0].just_visited.none()));
    DOCTEST_CHECK((stars[1].just_visited == game::player_bitmap::From_Byte(1)));
    DOCTEST_CHECK(TEST_SHIPMOVE::icon_refresh_count == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "strategic travel advances only the supplied fleet, geometry, and arrival state") {
    Reset();
    auto& live = state;
    const auto key = Bind_Test_Ship(0);
    const auto target = game::Star_Key_At_Slot(live, 1);
    auto& ship = live.ships.at(key);
    ship.status = 2;
    ship.position = {game::e_ship_location::in_wormhole, target};
    ship.d.ship_type = SHIP_TYPE_COLONY;
    ship.travelling_speed = 4;
    ship.turns_left = 2;
    ship.just_built = 1;
    ship.mission = 7;
    ship.special_device_damage_flags[0] = SHIPMOVE::JUMP_GATE_ROUTE_MASK;
    ship.prior_jump_gate_destination = target;
    ship.prior_jump_gate_stardate = live.stardate;
    auto arriving = std::make_unique<game::s_game_state>(live);
    auto travelling = std::make_unique<game::s_game_state>(live);
    std::ranges::reverse(arriving->star_order);
    arriving->star_order_sorted = false;
    arriving->geometry.nebula_count = 1;
    auto& orion_star = arriving->stars.at(target);
    orion_star.system_special = SYSTEM_SPECIAL_ORION_STAR;
    orion_star.ignore_combat_ships.set_slot(0);
    orion_star.ignore_colony_ships.set_slot(0);
    const auto origin = game::Star_Key_At_Slot(live, 0);
    arriving->stars.at(origin).just_visited.set_slot(0);
    arriving->stars.at(origin).ignore_combat_ships.set_slot(0);
    travelling->stars.at(origin).just_visited.set_slot(0);
    travelling->stars.at(target).x = 300;
    const auto before = std::make_unique<game::s_game_state>(*travelling);
    const auto live_before = std::make_unique<game::s_game_state>(live);

    SHIPMOVE::Move_All_Ships_Toward_Stars(*arriving, true);
    DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Nebula_Count_() == 1);
    SHIPMOVE::Unmark_Just_Built_AI_Ships(*arriving);
    SHIPMOVE::Reset_Needless_Ignore_Combat_Ships_Flags(*arriving);
    const auto& docked = arriving->ships.at(key);
    DOCTEST_CHECK((docked.position == game::s_ship_location{game::e_ship_location::at_star, target}));
    DOCTEST_CHECK(int(docked.x) == 120);
    DOCTEST_CHECK(int(docked.status) == 0);
    DOCTEST_CHECK(int(docked.turns_left) == 1);
    DOCTEST_CHECK(int(docked.just_built) == 0);
    DOCTEST_CHECK(int(docked.mission) == 0);
    DOCTEST_CHECK(docked.prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK((docked.special_device_damage_flags[0] & SHIPMOVE::JUMP_GATE_ROUTE_MASK) == 0);
    DOCTEST_CHECK(orion_star.just_visited.test_slot(0));
    DOCTEST_CHECK(orion_star.ignore_colony_ships.none());
    DOCTEST_CHECK(orion_star.ignore_combat_ships.none());
    DOCTEST_CHECK(arriving->stars.at(origin).ignore_combat_ships.none());
    DOCTEST_CHECK(arriving->stars.at(origin).just_visited.none());
    DOCTEST_CHECK(int(arriving->report_progress.something_interesting_happened[0]) == 1);
    DOCTEST_CHECK(int(arriving->events.records[EVENT_ORION_VISITED].status) == 1);
    DOCTEST_CHECK(arriving->events.records[EVENT_ORION_VISITED].player == game::id_player{0});
    DOCTEST_CHECK(*travelling == *before);

    const auto arrived = std::make_unique<game::s_game_state>(*arriving);
    SHIPMOVE::Move_All_Ships_Toward_Stars(*travelling, false);
    const auto& moving = travelling->ships.at(key);
    DOCTEST_CHECK((moving.position == game::s_ship_location{game::e_ship_location::in_flight, target}));
    DOCTEST_CHECK(int(moving.status) == 1);
    DOCTEST_CHECK(int(moving.x) == 120);
    DOCTEST_CHECK(int(moving.turns_left) == 1);
    DOCTEST_CHECK(travelling->stars.at(origin).just_visited.test_slot(0));
    DOCTEST_CHECK(travelling->stars.at(target).visited.none());
    DOCTEST_CHECK(*arriving == *arrived);
    DOCTEST_CHECK(live == *live_before);
    DOCTEST_CHECK(TEST_SHIPMOVE::icon_refresh_count == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Antares portal orders survive ETA updates, arrival and live-star cleanup") {
    Reset();
    const auto slot = game::ANTARES_POSITION;
    state.antares_destination.x = 420;
    state.antares_destination.y = 240;
    ship_slots::Resize(state, 1);
    const game::id_ship key{90000};
    state.next_ship_id = key.id + 1;
    test_ships::Rows(state).Set_Key_At_Row(0, key);
    auto& ship = test_ships::Rows(state)[0];
    stars[0].has_dimensional_portal = game::player_bitmap::From_Byte(1);
    const game::id_ship ships[] = {key};
    const game::s_star_destination destination{game::e_star_destination::antares, game::NO_STAR};
    s_ship_move_info move{};
    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, ships, destination, move) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK((ship.travelling_speed == UINT8_MAX));
    SHIPMOVE::Update_Ship_ETAs(state, game::NO_PLAYER);
    DOCTEST_CHECK((ship.turns_left == 1));

    SHIPMOVE::Move_All_Ships_Toward_Stars(state, false);

    DOCTEST_CHECK((game::Ship_Orbit_Row(state, ship.position) == slot));
    DOCTEST_CHECK((ship.status == 0));
    DOCTEST_CHECK((ship.x == 420));
    DOCTEST_CHECK((ship.y == 240));
    DOCTEST_CHECK_FALSE(state.stars.contains(game::id_star{static_cast<uint32_t>(slot)}));
    stars[0].ignore_combat_ships = game::player_bitmap::From_Byte(1);
    SHIPMOVE::Reset_Needless_Ignore_Combat_Ships_Flags(state);
    DOCTEST_CHECK(stars[0].ignore_combat_ships.none());
    lostship::Lose_Out_Of_Range_Ships(owner);
    DOCTEST_CHECK((ship.status == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "keyed fleet movement preserves departure order across a row reorder") {
    Reset();
    const game::id_ship lead{90001}, escort{90000};
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90002;
    s_ship_data ship{};
    ship.id = lead;
    ship.status = 1;
    ship.x = 30;
    ship.travelling_speed = 7;
    ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
    test_ships::Rows(state).Replace_Row(0, ship);
    ship.id = escort;
    ship.travelling_speed = 4;
    test_ships::Rows(state).Replace_Row(1, ship);

    const game::id_ship keys[] = {lead, lead, escort};
    const auto destination = game::Destination_At_Row(state, 1);
    s_ship_move_info before_reorder{};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(state, keys, destination, &before_reorder) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK((before_reorder.traveling_speed == 7));

    test_ships::Rows(state).Swap_Rows(0, 1);
    s_ship_move_info keyed{};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(state, keys, destination, &keyed) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK((keyed.traveling_speed == before_reorder.traveling_speed));
    DOCTEST_CHECK((keyed.turns_left == before_reorder.turns_left));
    DOCTEST_CHECK((test_ships::Rows(state)[0].travelling_speed == 4));
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, keys, destination, &keyed));
    DOCTEST_CHECK((test_ships::Rows(state)[0].travelling_speed == 7));

    test_ships::Rows(state).Replace_Row(1, s_ship_data{.id = game::id_ship{90002}});
    const auto before = test_ships::Rows(state).Copy_Rows();
    DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(state, keys, destination, &keyed) == SHIPMOVE::e_fleet_evaluation::invalid_input);
    DOCTEST_CHECK_FALSE(SHIPMOVE::Order_Fleet_Move(state, keys, destination, &before_reorder));
    DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, destination, keyed) == SHIPMOVE::e_fleet_order_result::invalid_input);
    DOCTEST_CHECK(test_ships::Rows(state).Copy_Rows() == before);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "fleet movement reads and writes the supplied world") {
    Reset();
    const auto key = Bind_Test_Ship(0);
    auto detached = std::make_unique<game::s_game_state>(state);
    const auto source = game::Star_Key_At_Slot(*detached, 0);
    const auto target = game::Star_Key_At_Slot(*detached, 1);
    detached->stars.at(source).has_stargate.set_slot(0);
    detached->stars.at(target).has_stargate.set_slot(0);
    const auto before = state.ships.at(key);
    const std::array keys{key};
    const game::s_star_destination destination{game::e_star_destination::star, target};
    s_ship_move_info info{};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*detached, keys, destination, &info, source) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK((info.has_stargate_route == 1));
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(*detached, keys, destination, &info));
    DOCTEST_CHECK(detached->ships.at(key).position.star_id == target);
    DOCTEST_CHECK(state.ships.at(key) == before);
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(state, keys, destination, &info, source) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK((info.has_stargate_route == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "fleet evaluation and ordering reject invalid keyed requests without changing ships") {
    Reset();
    const std::array fleet{Bind_Test_Ship(0)};
    const auto original = state.ships.at(fleet[0]);
    const auto target = Destination(1);
    s_ship_move_info result{};
    for (const auto id : {2u, 32768u, 65536u, UINT32_MAX}) {
        const std::array missing{game::id_ship{id}};
        const game::s_star_destination missing_star{game::e_star_destination::star, game::id_star{id}};
        result.moving = 1;
        DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(state, missing, target, &result) == SHIPMOVE::e_fleet_evaluation::invalid_input);
        DOCTEST_CHECK_FALSE(result.moving);
        DOCTEST_CHECK_FALSE(SHIPMOVE::Order_Fleet_Move(state, missing, target, &result));
        DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(state, fleet, missing_star, &result) == SHIPMOVE::e_fleet_evaluation::invalid_input);
        DOCTEST_CHECK_FALSE(SHIPMOVE::Order_Fleet_Move(state, fleet, missing_star, &result));
        DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(state, fleet, target, &result, game::id_star{id}) == SHIPMOVE::e_fleet_evaluation::invalid_input);
        DOCTEST_CHECK(state.ships.at(fleet[0]) == original);
    }
    state.next_star_id = 90000;
    const auto sparse = game::Replace_Draft_Star(state, 1);
    DOCTEST_REQUIRE(sparse == game::id_star{90000});
    const game::s_star_destination sparse_target{game::e_star_destination::star, *sparse};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(state, fleet, sparse_target, &result) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, fleet, sparse_target, &result));
    DOCTEST_CHECK(state.ships.at(fleet[0]).position.star_id == *sparse);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "real fleet order distinguishes invalid, blocked and accepted moves") {
    Reset();
    const std::array ships{Bind_Test_Ship(0)};
    const auto destination = Destination(1);
    auto& world = state;
    auto draft_owner = std::make_unique<game::s_game>();
    auto* draft = &draft_owner->world;
    *draft = world;
    s_ship_move_info route{};
    using result = SHIPMOVE::e_fleet_order_result;
    auto apply = [&](auto keys, game::s_star_destination target) {
        return SHIPMOVE::Apply_Player_Movement_Order(*draft_owner, keys, target, route);
    };
    const auto old_ship = draft->ships.at(ships[0]);
    DOCTEST_CHECK(apply(std::array{game::id_ship{123456}}, destination) == result::invalid_input);
    DOCTEST_CHECK(apply(ships, {game::e_star_destination::star, game::id_star{123456}}) == result::invalid_input);
    world.events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, ships, destination, route) == result::blocked);
    DOCTEST_CHECK(world.ships.at(ships[0]) == old_ship);
    DOCTEST_CHECK(draft->ships.at(ships[0]) == old_ship);
    DOCTEST_CHECK(apply(ships, destination) == result::applied);
    DOCTEST_CHECK(draft->ships.at(ships[0]).position.star_id == destination.star_id);
    DOCTEST_CHECK(world.ships.at(ships[0]) == old_ship);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "a player order is cancelled when confirmation replaces the selected ship") {
    Reset();
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90002;
    const game::id_ship key{90000};
    s_ship_data ship{};
    ship.id = key;
    ship.status = 1;
    ship.x = 30;
    ship.travelling_speed = 4;
    ship.position = {game::e_ship_location::in_flight, game::id_star{0}};
    test_ships::Rows(state).Replace_Row(0, ship);
    ship.id = game::id_ship{90001};
    ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
    // The combined fleet takes longer than this target fleet's current ETA.
    ship.turns_left = 0;
    test_ships::Rows(state).Replace_Row(1, ship);
    TEST_SHIPMOVE::on_confirmation = [](game::s_game& prompt_owner) {
        test_ships::Rows(prompt_owner.world).Replace_Row(0, s_ship_data{.id = game::id_ship{90002}});
    };

    const game::id_ship keys[] = {key};
    s_ship_move_info result{};
    DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, game::Destination_At_Row(state, 1), result) == SHIPMOVE::e_fleet_order_result::changed);
    TEST_SHIPMOVE::on_confirmation = nullptr;
    DOCTEST_CHECK(test_ships::Rows(state)[0] == s_ship_data{.id = game::id_ship{90002}});
    DOCTEST_CHECK(test_ships::Rows(state)[1] == ship);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "captain transfer preview restores keyed ship assignments after a row reorder") {
    Reset();
    ship_slots::Resize(state, 2);
    state.next_ship_id = 90002;
    s_ship_data ship{};
    ship.id = game::id_ship{90000};
    ship.status = 1;
    ship.x = 30;
    ship.travelling_speed = 4;
    ship.officer_id = game::id_leader{0};
    ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
    test_ships::Rows(state).Replace_Row(0, ship);
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.officer_id = game::NO_LEADER, .id = game::id_ship{90001}});

    auto& leader = state.leaders[0];
    leader.type = LEADER_TYPE_SHIP;
    leader.special_skills = LEADER_SHIP_SKILL_NAVIGATOR;
    game::Set_Leader_Ship(leader, test_ships::Rows(state)[0], 0);
    test_ships::Rows(state).Swap_Rows(0, 1);
    const auto before = leader;
    DOCTEST_REQUIRE(SHIPMOVE::Confirm_Officer_Change(owner, game::id_leader{0}, &rows[0], 1));
    DOCTEST_CHECK(leader == before);
    DOCTEST_CHECK((test_ships::Rows(state)[0].officer_id == game::NO_LEADER));
    DOCTEST_CHECK((test_ships::Rows(state)[1].officer_id == game::id_leader{0}));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "ETA recalculation simulates a moving ship even at maximum travel speed") {
    Reset();
    auto& ship = rows[0];
    ship.status = 2;
    ship.position = {game::e_ship_location::in_wormhole, game::id_star{1}};
    ship.travelling_speed = UINT8_MAX;
    ship.turns_left = 1;
    stars[1].x = 7800; // More than one simulated step at 255 x 30 units.

    SHIPMOVE::Update_Ship_ETAs(state, game::NO_PLAYER);
    DOCTEST_CHECK((ship.turns_left == 2));
    DOCTEST_CHECK((ship.x == 0));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "combat-ignore cleanup keeps flags only while another empire is present") {
    Reset();
    state.player_count = 2;
    test_colonies::Record(0, state).owner = legacy_world::Decode_Player_Slot(1);
    test_colonies::Record(0, state).planet_id = game::id_planet{0};
    test_planets::Record(0, state).star_id = game::id_star{0};
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::at_star, 1, std::ssize(state.stars));
    stars[0].ignore_combat_ships = game::player_bitmap::From_Byte(1);
    stars[1].ignore_combat_ships = game::player_bitmap::From_Byte(1);
    SHIPMOVE::Reset_Needless_Ignore_Combat_Ships_Flags(state);
    DOCTEST_CHECK((stars[0].ignore_combat_ships == game::player_bitmap::From_Byte(1)));
    DOCTEST_CHECK((stars[1].ignore_combat_ships.none()));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "hyperspace beasts report the lost ship and officer fate to each player") {
    Reset();
    state.player_count = 2;
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].officer_id = game::id_leader{0};
    SHIPMOVE::Do_Hyperspace_Beast(owner, game::id_player{0});
    DOCTEST_CHECK(TEST_SHIPMOVE::pooled_officer == 0);
    DOCTEST_CHECK(TEST_SHIPMOVE::killed_officer == 0);
    DOCTEST_CHECK((rows[0].status == 8));
    DOCTEST_REQUIRE(TEST_SHIPMOVE::messages.size() == 2);
    for (int i = 0; i < 2; ++i) {
        DOCTEST_CHECK(TEST_SHIPMOVE::message_players[i] == i);
        const s_MSG& message = TEST_SHIPMOVE::messages[i];
        DOCTEST_CHECK((message.msg_type == MSG_TYPE_HYPERSPACE_BEAST));
        DOCTEST_CHECK(game::Is_Keyed_Ship_Notice(message.u.hyperspace_beast.ship_idx));
        DOCTEST_CHECK(message.u.hyperspace_beast.ship_id.get() == state.ship_slots[0]);
        DOCTEST_CHECK(message.u.hyperspace_beast.destination.star_id.get() == game::id_star{1});
        DOCTEST_CHECK((message.u.hyperspace_beast.leader_status == 0));
        DOCTEST_CHECK((message.u.hyperspace_beast.victim_is_recipient == (i == 0 ? 1 : 0)));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "survival pods transfer a beast victim's officer to a matching travelling ship") {
    Reset();
    ship_slots::Resize(state, 2);
    state.players[0].tech_applications[TECH_APP_SURVIVAL_PODS] = TECH_RESEARCH_STATUS_RESEARCHED;
    for (int i = 0; i < 2; ++i) {
        auto& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.status = 1;
        ship.position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
        ship.travelling_speed = 4;
        ship.d.ship_type = SHIP_TYPE_COMBAT;
    }
    rows[1].officer_id = game::id_leader{0};
    SHIPMOVE::Do_Hyperspace_Beast(owner, game::id_player{0});
    DOCTEST_CHECK(TEST_SHIPMOVE::pooled_officer == 0);
    DOCTEST_CHECK(TEST_SHIPMOVE::killed_officer == -1);
    DOCTEST_CHECK((rows[0].officer_id == game::id_leader{0}));
    const auto& leader = state.leaders[0];
    DOCTEST_CHECK(leader.ship_location == state.ship_slots[0]);
    DOCTEST_CHECK(leader.status == 1);
    DOCTEST_REQUIRE(TEST_SHIPMOVE::messages.size() == 1);
    DOCTEST_CHECK((TEST_SHIPMOVE::messages[0].u.hyperspace_beast.leader_status == 2));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "new nonplayer ship lifetime advances Lua slot generation") {
    Reset();
    ship_slots::Resize(state, 0);
    rows.resize(0);
    ship_slots::Reserve(state, 0, game::owner_slot{MAX_PLAYERS});

    const auto first = SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{MAX_PLAYERS}, nullptr, 0, 0);
    DOCTEST_REQUIRE(first != game::NO_SHIP);
    DOCTEST_CHECK(::ship_slots::Slot(state, first) == 0);
    DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(state, 0) == 1);

    rows[0].status = 5;
    const auto second = SHIPMOVE::Create_Nonplayer_Ship(state, game::owner_slot{MAX_PLAYERS}, nullptr, 0, 0);
    DOCTEST_REQUIRE(second != game::NO_SHIP);
    DOCTEST_CHECK(second != first);
    DOCTEST_CHECK(::ship_slots::Slot(state, second) == 0);
    DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(state, 0) == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "movement away from assigned planet clears auto-colonization") {
    Reset();
    test_stars::Resize(9, state);
    test_stars::Reset(state, 9);

    test_planets::Record(70000, state).star_id = game::id_star{7};
    rows[0].d.ship_type = SHIP_TYPE_OUTPOST;
    rows[0].colonization_target = game::id_planet{70000};

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info = {};

    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(8), &move_info));

    DOCTEST_CHECK(rows[0].colonization_target == game::NO_PLANET);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "in-flight recalculation preserves departure speed during hyperspace flux") {
    Reset();
    state.events.records[EVENT_HYPERSPACE_FLUX].status = 2;

    state.players[0].ship_speed = 8;
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].x = 30;
    rows[0].travelling_speed = 4;

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);

    DOCTEST_CHECK(move_info.moving == 1);
    DOCTEST_CHECK(move_info.hyperspace_flux == 0);
    DOCTEST_CHECK(move_info.traveling_speed == 4);
    DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == 4);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "in-flight recalculation keeps route after fuel range is lost") {
    Reset();

    state.players[0].ship_range = 0;
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].x = 30;
    rows[0].travelling_speed = 4;

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);

    DOCTEST_CHECK(move_info.moving == 1);
    DOCTEST_CHECK(move_info.traveling_speed == 4);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "extended fuel range rounds odd ranges up") {
    Reset();

    state.players[0].ship_range = 9;
    stars[1].x = 14 * 30;

    DOCTEST_CHECK_FALSE(SHIPMOVE::Star_In_Normal_Range_Of_Player(state, stars[1], game::id_player{0}));
    DOCTEST_CHECK(SHIPMOVE::Star_In_Extended_Range_Of_Player(state, stars[1], game::id_player{0}));
    DOCTEST_CHECK_FALSE(SHIPMOVE::Star_In_Extended_Range_Of_Player(state, stars[1], game::id_player{65536}));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "movement stores the numeric navigator bonus") {
    Reset();

    auto& leader = state.leaders[0];
    leader.eta = 0;
    leader.xp = 5;
    leader.special_skills = LEADER_SHIP_SKILL_NAVIGATOR2;
    rows[0].officer_id = game::id_leader{0};

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    Bind_Test_Captain(ship_list[0], leader);
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(1), &move_info));

    DOCTEST_CHECK(move_info.has_navigator == 2);
    DOCTEST_CHECK(rows[0].group_has_navigator == 2);
    DOCTEST_CHECK(rows[0].travelling_speed == 6);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Phase Shifter scales departing fleet speed using an exact ratio") {
    struct s_case {
        s_ratio16 multiplier;
        uint8_t base_speed;
        bool first_has_phase_shifter;
        bool second_has_phase_shifter;
        int16_t expected_speed;
    };
    const s_case cases[] = {
        {{1, 1}, 4, true, true, 4},
        {{2, 1}, 4, true, true, 8},
        {{1, 2}, 4, true, true, 2},
        {{2, 1}, 4, false, false, 4},
        {{2, 1}, 4, true, false, 4},
        {{2, 1}, 4, false, true, 4},
        {{1, 2}, 4, true, false, 2},
        {{1, 2}, 4, false, true, 2},
        {{1, 2}, 5, true, true, 2},
        {{1, 2}, 1, true, true, 1},
        {{32767, 1}, 255, true, true, 254},
    };

    for (const s_case& test_case : cases) {
        Reset();
        SHIPMOVE::phase_shifter_speed_multiplier = test_case.multiplier;
        state.players[0].ship_speed = test_case.base_speed;
        ship_slots::Resize(state, 2);
        auto escort = rows[0];
        escort.id = game::id_ship{1};
        rows.Replace_Row(1, escort);
        const bool equipped[] = {
            test_case.first_has_phase_shifter,
            test_case.second_has_phase_shifter,
        };
        for (int i = 0; i < 2; ++i) {
            if (equipped[i]) {
                rows[i].d.special_device_flags[SPECIAL_PHASE_SHIFTER / 8] |=
                    1 << (SPECIAL_PHASE_SHIFTER % 8);
            }
        }
        rows[0].d.combat_speed = 7;

        const game::id_ship ship_list[] = {Bind_Test_Ship(0), Bind_Test_Ship(1)};
        s_ship_move_info move_info;
        SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);

        DOCTEST_CHECK_FALSE(move_info.immobile);
        DOCTEST_CHECK(move_info.traveling_speed == test_case.expected_speed);
        DOCTEST_CHECK(move_info.turns_left == (4 + test_case.expected_speed - 1) / test_case.expected_speed);
        DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == test_case.expected_speed);
        DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(1), &move_info));
        DOCTEST_CHECK(rows[0].travelling_speed == test_case.expected_speed);
        DOCTEST_CHECK(rows[1].travelling_speed == test_case.expected_speed);
        DOCTEST_CHECK(rows[0].d.combat_speed == 7);
    }
    SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Phase Shifter does not create propulsion or permit nonpositive speed") {
    struct s_case {
        s_ratio16 multiplier;
        uint8_t base_speed;
    };
    const s_case cases[] = {
        {{2, 1}, 0},
        {{0, 1}, 4},
        {{-1, 2}, 4},
    };
    for (const s_case& test_case : cases) {
        Reset();
        SHIPMOVE::phase_shifter_speed_multiplier = test_case.multiplier;
        state.players[0].ship_speed = test_case.base_speed;
        rows[0].d.special_device_flags[SPECIAL_PHASE_SHIFTER / 8] |=
            1 << (SPECIAL_PHASE_SHIFTER % 8);

        const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
        s_ship_move_info move_info;
        SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
        DOCTEST_CHECK(move_info.immobile == 1);
        DOCTEST_CHECK(move_info.moving == 0);
        DOCTEST_CHECK(move_info.turns_left == UINT8_MAX);
    }
    SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Phase Shifter leaves Navigator and Jump Gate bonuses additive") {
    Reset();
    SHIPMOVE::phase_shifter_speed_multiplier = {2, 1};
    rows[0].d.special_device_flags[SPECIAL_PHASE_SHIFTER / 8] |=
        1 << (SPECIAL_PHASE_SHIFTER % 8);
    auto& leader = state.leaders[0];
    leader.xp = 5;
    leader.special_skills = LEADER_SHIP_SKILL_NAVIGATOR2;
    rows[0].officer_id = game::id_leader{0};
    stars[0].has_jumpgate = game::player_bitmap::From_Byte(1);
    stars[1].has_jumpgate = game::player_bitmap::From_Byte(1);

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    Bind_Test_Captain(ship_list[0], leader);
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.traveling_speed == 13);
    DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == 13);

    state.players[0].ship_speed = 127;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.traveling_speed == 254);
    DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == 254);

    SHIPMOVE::jump_gate_speed_bonus = UINT8_MAX;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.traveling_speed == 254);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(1), &move_info));
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].x = 30;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.traveling_speed == 254);
    DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == 254);
    SHIPMOVE::jump_gate_speed_bonus = 3;
    SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Phase Shifter is not reapplied to in-flight departure speed") {
    Reset();
    SHIPMOVE::phase_shifter_speed_multiplier = {2, 1};
    rows[0].d.special_device_flags[SPECIAL_PHASE_SHIFTER / 8] |=
        1 << (SPECIAL_PHASE_SHIFTER % 8);
    stars[1].x = 600;
    test_stars::Resize(3, state);
    stars[2].x = 540;

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_REQUIRE(move_info.traveling_speed == 8);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(state, ship_list, Destination(1), &move_info));
    rows[0].status = 1;
    rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
    rows[0].x = 30;
    state.players[0].ship_speed = 6;

    for (int16_t target : {1, 2}) {
        SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(target), &move_info);
        DOCTEST_CHECK(move_info.traveling_speed == 8);
        DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == 8);
    }
    SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "Phase Shifter does not change instantaneous travel routes") {
    Reset();
    SHIPMOVE::phase_shifter_speed_multiplier = {2, 1};
    rows[0].d.special_device_flags[SPECIAL_PHASE_SHIFTER / 8] |=
        1 << (SPECIAL_PHASE_SHIFTER % 8);
    stars[0].wormhole_star_id = game::id_star{1};

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.uses_wormhole == 1);
    DOCTEST_CHECK(move_info.traveling_speed == UINT8_MAX);
    DOCTEST_CHECK(move_info.turns_left == 1);

    stars[0].wormhole_star_id = game::NO_STAR;
    stars[0].has_stargate = game::player_bitmap::From_Byte(1);
    stars[1].has_stargate = game::player_bitmap::From_Byte(1);
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.has_stargate_route == 1);
    DOCTEST_CHECK(move_info.traveling_speed == UINT8_MAX);
    DOCTEST_CHECK(move_info.turns_left == 1);
    SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "jump gate speed preserves the complete unsigned byte domain") {
    struct s_speed_case {
        uint8_t bonus;
        int16_t route_speed;
        uint8_t stored_speed;
    };
    const s_speed_case cases[] = {
        {0, 4, 4},
        {127, 131, 131},
        {128, 132, 132},
        {255, 259, 3},
    };

    for (const s_speed_case& test_case : cases) {
        Reset();

        SHIPMOVE::jump_gate_speed_bonus = test_case.bonus;
        SHIPMOVE::jump_gate_pass_nebula = true;
        stars[0].has_jumpgate = game::player_bitmap::From_Byte(1);
        stars[1].has_jumpgate = game::player_bitmap::From_Byte(1);

        const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
        s_ship_move_info move_info;
        SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);

        DOCTEST_CHECK(move_info.has_jumpgate_route == 1);
        DOCTEST_CHECK(move_info.traveling_speed == test_case.stored_speed);
        DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == test_case.route_speed);
        DOCTEST_CHECK_FALSE(TEST_SHIPMOVE::Navigator_Pointer_Supplied_());

        rows[0].status = 1;
        rows[0].position = legacy_world::Location_From_Slot(game::e_ship_location::in_flight, 1, std::ssize(state.stars));
        rows[0].x = 30;
        rows[0].travelling_speed = test_case.stored_speed;
        rows[0].special_device_damage_flags[0] = 1;
        SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(1), &move_info);

        DOCTEST_CHECK(move_info.has_jumpgate_route == 1);
        DOCTEST_CHECK(move_info.traveling_speed == test_case.stored_speed);
        DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == test_case.route_speed);

        DOCTEST_CHECK(SHIPMOVE::Player_N_Turns_From_Star_To_Star(state, game::id_player{0}, stars[0].id, stars[1].id) == 1);
        DOCTEST_CHECK(TEST_SHIPMOVE::Movement_Speed_() == test_case.route_speed);
    }

    SHIPMOVE::jump_gate_speed_bonus = 3;
    SHIPMOVE::jump_gate_pass_nebula = false;
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "communications relay ranges use configured parsec limits") {
    Reset();

    rows[0].status = 1;
    rows[0].x = 90;
    state.players[0].tech_applications[TECH_APP_TACHYON_COMMUNICATIONS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    stars[0].has_tachyon = game::player_bitmap::From_Byte(1);

    DOCTEST_CHECK(SHIPMOVE::Can_Order_Ship(state, rows[0]));

    rows[0].x = 120;
    DOCTEST_CHECK_FALSE(SHIPMOVE::Can_Order_Ship(state, rows[0]));

    rows[0].x = 180;
    stars[0].has_tachyon.reset();
    stars[0].has_subspace = game::player_bitmap::From_Byte(1);
    state.players[0].tech_applications[TECH_APP_SUB_SPACE_COMMUNICATIONS] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    DOCTEST_CHECK(SHIPMOVE::Can_Order_Ship(state, rows[0]));

    rows[0].x = 210;
    DOCTEST_CHECK_FALSE(SHIPMOVE::Can_Order_Ship(state, rows[0]));

    SHIPMOVE::ship_communication_range = {3, 6};
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "fleet orders confirm a split and merge and reject stale approvals") {
    Reset();
    auto& live = state;
    ship_slots::Resize(live, 4);
    test_stars::Resize(3, state);
    stars[2].x = 180;
    const auto original = Destination(1);
    const auto destination = Destination(2);
    const auto selected = Bind_Test_Ship(0);
    const auto remaining = Bind_Test_Ship(1);
    const auto joined = Bind_Test_Ship(2);
    const auto outsider = Bind_Test_Ship(3);
    for (const auto id : {selected, remaining, joined, outsider}) {
        auto& ship = live.ships.at(id);
        ship.owner = factions::From_Player(game::id_player{0});
        ship.x = id == outsider ? 60 : 30;
        ship.status = 1;
        ship.travelling_speed = 4;
        ship.turns_left = 0; // Both existing fleets will get a delay warning.
        ship.officer_id = game::NO_LEADER;
        ship.position = {game::e_ship_location::in_flight, (id == selected || id == remaining)
            ? original.star_id.get() : destination.star_id.get()};
    }

    using result = SHIPMOVE::e_fleet_order_result;
    using warning = SHIPMOVE::e_fleet_warning;

    const auto before = std::make_unique<game::s_game_state>(live);
    const std::array keys{selected, selected};
    s_ship_move_info forecast{};
    SHIPMOVE::s_player_movement_effects effects;
    DOCTEST_REQUIRE(SHIPMOVE::Preview_Player_Movement_Order(live, keys, destination, forecast, effects) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK(effects.destination_count == 2);
    DOCTEST_CHECK(effects.remainder_count == 1);
    DOCTEST_CHECK(effects.destination_warning.reason == warning::delayed);
    DOCTEST_CHECK(effects.remainder_warning.reason == warning::delayed);
    DOCTEST_CHECK(live == *before);

    s_ship_move_info route{};
    DOCTEST_CHECK(TEST_SHIPMOVE::confirmation_messages.empty());

    DOCTEST_SUBCASE("approval commits both routes and leaves other fleets alone") {
        DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, destination, route) == result::applied);
        DOCTEST_CHECK(route == forecast);
        DOCTEST_CHECK(ships::Destination(live.ships.at(selected).position) == destination);
        DOCTEST_CHECK(live.ships.at(selected).turns_left == live.ships.at(joined).turns_left);
        DOCTEST_CHECK(ships::Destination(live.ships.at(remaining).position) == original);
        DOCTEST_CHECK(live.ships.at(remaining).turns_left > 0);
        DOCTEST_CHECK(live.ships.at(outsider) == before->ships.at(outsider));
    }
    DOCTEST_SUBCASE("declining the second warning applies neither route") {
        TEST_SHIPMOVE::decline_confirmation = 2;
        DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, destination, route) == result::declined);
        DOCTEST_CHECK(live == *before);
        DOCTEST_CHECK_FALSE(route.moving);
    }
    DOCTEST_SUBCASE("a previously uninvolved ship can invalidate a merge") {
        TEST_SHIPMOVE::on_confirmation = [](game::s_game& prompt_owner) {
            auto& state = prompt_owner.world;
            state.ships.at(state.ship_slots[3]).x = 30;
        };
        DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, destination, route) == result::changed);
        DOCTEST_CHECK(live.ships.at(outsider).x == 30);
        DOCTEST_CHECK(live.ships.at(selected) == before->ships.at(selected));
        DOCTEST_CHECK(live.ships.at(remaining) == before->ships.at(remaining));
        DOCTEST_CHECK(live.ships.at(joined) == before->ships.at(joined));
    }
    DOCTEST_SUBCASE("changed route geometry invalidates the old approval") {
        TEST_SHIPMOVE::on_confirmation = [](game::s_game& prompt_owner) { test_stars::Record(2, prompt_owner.world).x = 300; };
        DOCTEST_CHECK(SHIPMOVE::Apply_Player_Movement_Order(owner, keys, destination, route) == result::changed);
        DOCTEST_CHECK(live.ships == before->ships);
        DOCTEST_CHECK_FALSE(route.moving);
    }
    const auto warning_text = [](int delay) {
        return "The fleet without navigator will be delayed by " + std::to_string(delay) +
            (delay == 1 ? " turn. Continue?" : " turns. Continue?");
    };
    DOCTEST_CHECK((TEST_SHIPMOVE::confirmation_messages == std::vector{
        warning_text(effects.destination_warning.delay), warning_text(effects.remainder_warning.delay)}));
    TEST_SHIPMOVE::on_confirmation = nullptr;
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "splitting an in-flight fleet recalculates the remaining ships") {
    Reset();

    ship_slots::Resize(state, 2);
    test_stars::Resize(3, state);
    stars[2].x = 180;
    stars[2].y = 0;
    auto& leader = state.leaders[0];
    leader.eta = 0;
    leader.xp = 5;
    leader.special_skills = LEADER_SHIP_SKILL_NAVIGATOR2;

    for (int16_t i = 0; i < 2; ++i) {
        Bind_Test_Ship(i);
        auto& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.status = 1;
        ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
        ship.x = 30;
        ship.y = 0;
        ship.group_has_navigator = 2;
        ship.travelling_speed = 6;
        ship.turns_left = 10;
        ship.officer_id = game::NO_LEADER;
    }
    rows[0].officer_id = game::id_leader{0};

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    Bind_Test_Captain(ship_list[0], leader);
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, Destination(2), &move_info);

    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, ship_list, Destination(2), move_info) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[0]) == 2);
    DOCTEST_CHECK(rows[0].travelling_speed == 6);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[1]) == 1);
    DOCTEST_CHECK(rows[1].group_has_navigator == 0);
    DOCTEST_CHECK(rows[1].travelling_speed == 4);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "joining an in-flight fleet updates only the ships on its route") {
    Reset();

    ship_slots::Resize(state, 4);
    test_stars::Resize(3, state);
    stars[2].x = 180;
    for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        Bind_Test_Ship(i);
        s_ship_data& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.officer_id = game::NO_LEADER;
        ship.x = 30;
        ship.y = 0;
    }
    for (int16_t i = 1; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        auto& ship = rows[i];
        ship.status = 1;
        ship.position = {game::e_ship_location::in_flight, game::id_star{i == 3 ? 1u : 2u}};
        ship.travelling_speed = 4;
    }

    const game::id_ship ship_list[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info = {};
    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, ship_list, Destination(2), move_info) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[0]) == 2);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[1]) == 2);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[2]) == 2);
    DOCTEST_CHECK(SHIPMOVE::Ship_Destination_Star(state, &rows[3]) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "complete in-flight fleet can return to its prior jump gate destination once in the same turn") {
    Reset();

    ship_slots::Resize(state, 2);
    test_stars::Resize(3, state);
    stars[1].x = 120;
    stars[2].x = 240;
    for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        s_ship_data& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.status = 1;
        ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
        ship.x = 30;
        ship.travelling_speed = 7;
        ship.officer_id = game::NO_LEADER;
        ship.special_device_damage_flags[0] = 1;
    }

    const game::id_ship complete_fleet[] = {Bind_Test_Ship(0), Bind_Test_Ship(1)};
    s_ship_move_info move_info;
    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, complete_fleet, Destination(2), move_info) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK(move_info.has_jumpgate_route == 0);
    DOCTEST_CHECK(rows[0].prior_jump_gate_destination == game::id_star{1});
    DOCTEST_CHECK(rows[1].prior_jump_gate_destination == game::id_star{1});

    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, complete_fleet, Destination(1), move_info) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK(move_info.has_jumpgate_route == 1);
    DOCTEST_CHECK(move_info.traveling_speed == 7);
    DOCTEST_CHECK(rows[0].prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK(rows[1].prior_jump_gate_destination == game::NO_STAR);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "prior jump gate destination does not grant a partial fleet or survive the turn") {
    Reset();

    ship_slots::Resize(state, 2);
    test_stars::Resize(3, state);
    stars[1].x = 120;
    stars[2].x = 240;
    for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        s_ship_data& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.status = 1;
        ship.position = {game::e_ship_location::in_flight, game::id_star{2}};
        ship.x = 30;
        ship.travelling_speed = 4;
        ship.officer_id = game::NO_LEADER;
        ship.prior_jump_gate_destination = game::id_star{1};
        ship.prior_jump_gate_stardate = state.stardate;
    }

    const game::id_ship partial_fleet[] = {Bind_Test_Ship(0)};
    s_ship_move_info move_info;
    SHIPMOVE::Evaluate_Fleet_Move(state, partial_fleet, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.has_jumpgate_route == 0);
    DOCTEST_CHECK(move_info.traveling_speed == 4);

    DOCTEST_REQUIRE(SHIPMOVE::Apply_Player_Movement_Order(owner, partial_fleet, Destination(1), move_info) == SHIPMOVE::e_fleet_order_result::applied);
    DOCTEST_CHECK(move_info.has_jumpgate_route == 0);
    DOCTEST_CHECK(rows[0].prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK(rows[1].prior_jump_gate_destination == game::NO_STAR);

    const game::id_ship complete_fleet[] = {partial_fleet[0], Bind_Test_Ship(1)};
    for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        auto& ship = rows[i];
        ship.status = 1;
        ship.position = {game::e_ship_location::in_flight, game::id_star{2}};
        ship.x = 30;
        ship.prior_jump_gate_destination = game::id_star{1};
        ship.prior_jump_gate_stardate = state.stardate;
    }
    ++state.stardate;
    SHIPMOVE::Evaluate_Fleet_Move(state, complete_fleet, Destination(1), &move_info);
    DOCTEST_CHECK(move_info.has_jumpgate_route == 0);
    DOCTEST_CHECK(move_info.traveling_speed == 4);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "detached jump gate redirects use the supplied stardate") {
    Reset();
    auto& live = state;
    test_stars::Resize(3, state);
    stars[2].x = 240;
    const game::id_ship fleet[] = {Bind_Test_Ship(0)};
    auto draft = std::make_unique<game::s_game_state>(live);
    draft->stardate = live.stardate + 1;
    auto& ship = draft->ships.at(fleet[0]);
    ship.status = 1;
    ship.x = 30;
    ship.travelling_speed = 7;
    ship.special_device_damage_flags[0] = SHIPMOVE::JUMP_GATE_ROUTE_MASK;
    ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
    const auto live_before = std::make_unique<game::s_game_state>(live);

    s_ship_move_info move{};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*draft, fleet, Destination(2), &move) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(*draft, fleet, Destination(2), &move));
    DOCTEST_CHECK(ship.prior_jump_gate_stardate == draft->stardate);
    DOCTEST_CHECK(ship.prior_jump_gate_destination == game::id_star{1});
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*draft, fleet, Destination(1), &move) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK(int(move.has_jumpgate_route) == 1);
    DOCTEST_REQUIRE(SHIPMOVE::Order_Fleet_Move(*draft, fleet, Destination(1), &move));
    DOCTEST_CHECK(ship.prior_jump_gate_destination == game::NO_STAR);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "detached wormholes choose and relocate a matching fleet with their own RNG") {
    Reset();
    TEST_SHIPMOVE::Use_Seeded_Random_();
    auto& live = state;
    ship_slots::Resize(live, 3);
    const auto first = Bind_Test_Ship(0);
    const auto escort = Bind_Test_Ship(2);
    auto draft = std::make_unique<game::s_game_state>(live);
    draft->random_seed = 0;
    s_ship_data ship{};
    ship.owner = game::owner_slot{0};
    ship.status = 1;
    ship.turns_left = 2;
    ship.position = {game::e_ship_location::in_flight, game::id_star{1}};
    ship.id = first;
    draft->ships.at(first) = ship;
    ship.id = escort;
    draft->ships.at(escort) = ship;
    const auto live_before = std::make_unique<game::s_game_state>(live);

    s_wormhole_data result{};
    SHIPMOVE::Do_Wormhole_Event(*draft, game::id_player{0}, &result);
    DOCTEST_CHECK(int(result.success) == 1);
    DOCTEST_CHECK(int(result.ships_moved) == 2);
    DOCTEST_CHECK(result.destination == Destination(1));
    DOCTEST_CHECK(int(draft->ships.at(first).status) == 0);
    DOCTEST_CHECK(int(draft->ships.at(escort).status) == 0);
    DOCTEST_CHECK(draft->random_seed == 3554416254u);
    DOCTEST_CHECK(draft->ship_slots[1] == game::NO_SHIP);
    DOCTEST_CHECK(TEST_SHIPMOVE::icon_refresh_count == 0);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "unstable wormhole accepts a fleet with one turn remaining") {
    Reset();
    rows[0].status = 1;
    rows[0].turns_left = 1;
    rows[0].position = {game::e_ship_location::in_flight, game::id_star{1}};

    s_wormhole_data result = {};
    SHIPMOVE::Do_Wormhole_Event(state, game::id_player{0}, &result);

    DOCTEST_CHECK(result.success == 1);
    DOCTEST_CHECK(rows[0].status == 0);
    DOCTEST_CHECK((rows[0].position == game::s_ship_location{game::e_ship_location::at_star, game::id_star{1}}));
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "unstable wormhole excludes a fleet already arriving") {
    Reset();
    rows[0].status = 1;
    rows[0].turns_left = 0;
    rows[0].position = {game::e_ship_location::in_flight, game::id_star{1}};

    s_wormhole_data result = {};
    SHIPMOVE::Do_Wormhole_Event(state, game::id_player{0}, &result);

    DOCTEST_CHECK(result.success == 0);
    DOCTEST_CHECK(rows[0].status == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_move_fixture, "unstable wormhole can select Antares but skips stale star keys") {
    Reset();
    ship_slots::Resize(state, 3);
    const auto valid = game::s_ship_location{game::e_ship_location::in_flight, game::id_star{1}};
    const auto antares = game::s_ship_location{game::e_ship_location::in_flight, game::NO_STAR, game::e_ship_target::antares};
    const auto missing = game::s_ship_location{game::e_ship_location::in_flight, game::id_star{90000}};
    const game::s_ship_location destinations[] = {valid, antares, missing};
    for (int i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
        auto& ship = rows[i];
        ship.owner = game::owner_slot{0};
        ship.officer_id = game::NO_LEADER;
        ship.status = 1;
        ship.turns_left = 1;
        ship.position = destinations[i];
    }

    s_wormhole_data result{};
    SHIPMOVE::Do_Wormhole_Event(state, game::id_player{0}, &result);
    DOCTEST_CHECK(result.success == 1);
    DOCTEST_CHECK((result.ships_moved == 1));
    DOCTEST_CHECK(result.destination.kind == game::e_star_destination::antares);
    DOCTEST_CHECK((rows[0].status == 1));
    DOCTEST_CHECK((rows[1].status == 0));
    DOCTEST_CHECK(game::Ship_Orbit_Row(state, rows[1].position) == game::ANTARES_POSITION);
    DOCTEST_CHECK(rows[2].position == missing);

    DOCTEST_REQUIRE(rows[0].position == valid);
    SHIPMOVE::Do_Wormhole_Event(state, game::id_player{0}, &result);
    DOCTEST_CHECK(result.success == 1);
    DOCTEST_CHECK(result.destination.star_id.get() == valid.star_id);
    DOCTEST_CHECK((rows[0].status == 0));

    SHIPMOVE::Do_Wormhole_Event(state, game::id_player{0}, &result);
    DOCTEST_CHECK(result.success == 0);
    DOCTEST_CHECK((rows[2].status == 1));
}
