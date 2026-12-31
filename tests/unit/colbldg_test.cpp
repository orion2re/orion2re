#include "pch.h"
#include "game/colony_serialization.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/colbldg.h"
#include "game/coldraw.h"
#include "game/colrefit.h"
#include "game/production_orders.h"
#include "lua/lua_game_ship_identity.h"
#include "../fixtures/game_state.h"

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "player production orders validate and commit on the supplied world") {
    auto game_owner = std::make_unique<game::s_game>();
    auto* world = &game_owner->world;
    constexpr game::id_player owner{0};
    world->player_count = 1;
    world->stardate = 35000;
    world->next_ship_id = 90000;
    world->next_colony_id = 72000;
    world->players[0].bc = 1000;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star, .climate = PLANET_CLIMATE_TERRAN, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    world->stars.at(*star).orbit_planet_ids[0] = *planet;
    const auto colony = INITGAME::Init_Colony(*world, game::NO_COLONY, *planet, owner);
    DOCTEST_REQUIRE(colony != game::NO_COLONY);
    auto& yard = world->colonies.at(colony);
    yard.n_pops = 1;
    std::ranges::fill(yard.producing, COLONY_PRODUCTION_NONE);
    yard.producing[0] = BUILDING_AUTOMATED_FACTORY;
    yard.production_spent = 10;
    auto& alternate = test::s_local_game::world;
    alternate = *world;
    const auto alternate_before = std::make_unique<game::s_game_state>(alternate);

    DOCTEST_SUBCASE("queue publication retains repeated hulls and retires only removed orders") {
        ship_slots::Reserve(*world, 0, factions::From_Player(owner));
        ship_slots::Reserve(*world, 1, factions::From_Player(owner));
        s_ship_design design{};
        const auto kept = production::Stage_Hull(*world, colony, owner, design);
        const auto removed = production::Stage_Hull(*world, colony, owner, design);
        DOCTEST_REQUIRE((kept != game::NO_SHIP && removed != game::NO_SHIP));
        yard.producing[1] = game::Queued_Ship_Product(removed);
        yard.producing[2] = game::Queued_Ship_Product(kept);
        yard.bought_outright = 25;
        auto queue = std::to_array(yard.producing);
        queue[1] = game::Queued_Ship_Product(game::id_ship{99000});
        const auto before = std::make_unique<game::s_game_state>(*world);
        DOCTEST_CHECK_FALSE(production::Publish_Queue(*world, colony, owner, queue));
        DOCTEST_CHECK(*world == *before);
        queue[1] = game::Queued_Ship_Product(kept);
        queue[2] = COLONY_PRODUCTION_REPEAT;
        DOCTEST_REQUIRE(production::Publish_Queue(*world, colony, owner, queue));
        DOCTEST_CHECK(yard.bought_outright == 25);
        DOCTEST_CHECK(yard.producing[2] == COLONY_PRODUCTION_REPEAT);
        DOCTEST_CHECK(world->ships.at(kept).status == 6);
        DOCTEST_CHECK(world->ships.at(removed).status == 5);
    }
    DOCTEST_SUBCASE("a stale purchase cannot debit the replacement head") {
        const auto quote = production::Quote_Purchase(*world, colony, owner);
        DOCTEST_REQUIRE(quote.status == production::e_purchase::ready);
        yard.producing[0] = BUILDING_RESEARCH_LAB;
        DOCTEST_CHECK_FALSE(production::Apply_Purchase(*world, quote));
        DOCTEST_CHECK(world->players[0].bc == 1000);
        yard.producing[0] = quote.product;
        DOCTEST_REQUIRE(production::Apply_Purchase(*world, quote));
        DOCTEST_CHECK(yard.bought_outright == quote.remaining);
        DOCTEST_CHECK(world->players[0].bc == 1000 - quote.cost);
        DOCTEST_REQUIRE(production::Refund_Purchase(*world, colony, owner));
        DOCTEST_CHECK(world->players[0].bc == 1000);
    }
    DOCTEST_SUBCASE("surface and orbital demolition share a per-turn limit") {
        test::s_saved_value cap{COLONY::max_buildings_scrapped_per_turn};
        COLONY::max_buildings_scrapped_per_turn = 1;
        yard.buildings[BUILDING_BIOSPHERES] = 1;
        yard.buildings[BUILDING_STAR_BASE] = 1;
        const auto surface = production::Quote_Building_Scrap(*world, colony, owner, BUILDING_BIOSPHERES, production::e_scrap::surface);
        const auto orbital = production::Quote_Building_Scrap(*world, colony, owner, BUILDING_STAR_BASE, production::e_scrap::satellite);
        DOCTEST_REQUIRE((surface && orbital));
        DOCTEST_REQUIRE(production::Apply_Building_Scrap(*game_owner, *surface));
        DOCTEST_CHECK(yard.buildings[BUILDING_BIOSPHERES] == 0);
        DOCTEST_CHECK(world->players[0].bc == 1000 + surface->refund);
        DOCTEST_CHECK_FALSE(production::Apply_Building_Scrap(*game_owner, *orbital));
        DOCTEST_CHECK(yard.buildings[BUILDING_STAR_BASE] == 1);
        ++world->stardate;
        const auto refreshed = production::Quote_Building_Scrap(*world, colony, owner, BUILDING_STAR_BASE, production::e_scrap::satellite);
        DOCTEST_REQUIRE(refreshed);
        DOCTEST_REQUIRE(production::Apply_Building_Scrap(*game_owner, *refreshed));
        DOCTEST_CHECK(yard.buildings[BUILDING_STAR_BASE] == 0);
        DOCTEST_CHECK(yard.buildings_scrapped_this_turn == 1);
    }
    DOCTEST_CHECK(alternate == *alternate_before);
    const auto committed = std::make_unique<game::s_game_state>(*world);
    const auto independent_quote = production::Quote_Purchase(alternate, colony, owner);
    DOCTEST_REQUIRE(independent_quote.status == production::e_purchase::ready);
    DOCTEST_REQUIRE(production::Apply_Purchase(alternate, independent_quote));
    DOCTEST_CHECK(*world == *committed);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "colony UI counts and orders assigned residents by conquest status") {
    constexpr game::id_colony id{0};
    auto& colony = test_colonies::Record(id.id, world);
    colony.owner = game::id_player{0};
    colony.n_pops = 4;
    colony.pop[0] = {.assigned = true, .conquered = true};
    colony.pop[1] = {.assigned = true};
    colony.pop[2] = {.conquered = true};
    colony.pop[3] = {};

    test::s_saved_value saved_count(COLONY::colonists_count);
    DOCTEST_CHECK(COLONY::Sum_Colonists(world, id, -1, -1, -1, -1, 1) == 1);
    DOCTEST_CHECK(COLONY::Sum_Colonists(world, id, -1, -1, -1, -1, 0) == 1);
    DOCTEST_CHECK(COLONY::Sum_Colonists(world, id, -1, -1, -1, -1, -1) == 2);

    s_field field{};
    char shortcut[] = "";
    test::s_saved_value saved_fields(fields::fields);
    test::s_saved_value saved_fields_count(fields::fields_count);
    test::s_saved_value saved_max(fields::max_fields_count);
    test::s_saved_value saved_shortcut(ESTRINGS::strings[12]);
    test::s_saved_value saved_squish(COLONY::step_squish);
    fields::fields = &field;
    fields::fields_count = 0;
    fields::max_fields_count = 1;
    ESTRINGS::strings[12] = shortcut;
    int16_t indices[] = {-1, -1, -1, -1};
    int16_t last_slot = -1, scroll = 0, field_id = -1;
    COLDRAW::Do_Colony_Info_Pop_Stuff_For_Pop(world, id, -1, 1, 0, 0, 300, 0,
        indices, &last_slot, &scroll, &field_id);
    DOCTEST_CHECK(last_slot == 1);
    DOCTEST_CHECK(indices[0] == 1);
    DOCTEST_CHECK(indices[1] == 0);
    DOCTEST_CHECK(indices[2] == -1);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "colony species counts resolve player groups but do not count androids or natives as owners") {
    constexpr game::id_colony id{0};
    auto& colony = test_colonies::Record(id.id, world);
    colony.owner = game::id_player{0};
    players[0].race = STOCK_RACE_HUMAN;
    players[1].race = STOCK_RACE_HUMAN;
    colony.n_pops = 4;
    colony.pop[0] = {.group = 0, .assigned = true};
    colony.pop[1] = {.group = 1, .assigned = true};
    colony.pop[2] = {.group = POP::RACE_ANDROID, .assigned = true};
    colony.pop[3] = {.group = POP::RACE_NATIVE, .assigned = true};

    test::s_saved_value saved_count(COLONY::colonists_count);
    DOCTEST_CHECK(COLONY::Sum_Colonists(world, id, -1, -1, STOCK_RACE_HUMAN, -1, -1) == 2);
    DOCTEST_CHECK(COLONY::Sum_Colonists(world, id, -1, -1, -1, -1, -1) == 4);
}

DOCTEST_TEST_CASE("queue deletion addresses a wide colony ID in the supplied state") {
    game::s_game_state state;
    state.next_colony_id = 70000;
    const auto id = game::Create_Colony(state, {});
    DOCTEST_REQUIRE(id == game::id_colony{70000});
    auto& colony = state.colonies.at(*id);
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.producing[0] = BUILDING_AUTOMATED_FACTORY;
    colony.producing[1] = BUILDING_TERRAFORMING;
    colony.producing[2] = BUILDING_BIOSPHERES;

    COLBLDG::Delete_Prod_From_Colony_Queue(state, *id, BUILDING_TERRAFORMING);

    DOCTEST_CHECK(colony.producing[0] == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_CHECK(colony.producing[1] == BUILDING_BIOSPHERES);
    DOCTEST_CHECK(colony.producing[2] == COLONY_PRODUCTION_NONE);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "queued ship deletion follows the supplied roster across row changes") {
    auto& live = world;
    ship_slots::Resize(live, 2);
    test_ships::Rows(live).resize(2);
    test_ships::Rows(live).Replace_Row(1, s_ship_data{.status = 4, .id = game::id_ship{90000}});
    const auto live_ship = test_ships::Rows(live)[1];

    game::s_game_state state;
    state.next_colony_id = 70000;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto id = game::Create_Colony(state, {.owner = 0, .planet_id = *planet});
    DOCTEST_REQUIRE(id);
    test_ships::Rows(state).resize(2);
    ship_slots::Resize(state, 2);
    const game::id_ship original{90000}, other{90001}, replacement{90002};
    test_ships::Rows(state).Replace_Row(0, s_ship_data{.status = 4, .id = original});
    auto& original_ship = state.ships.at(original);
    original_ship.owner = game::owner_slot{0};
    original_ship.position.Set({game::e_ship_location::at_star, *star});
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.status = 4, .id = other});
    auto& colony = state.colonies.at(*id);
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.producing[1] = game::Queued_Ship_Product(original);

    DOCTEST_SUBCASE("reordered original") {
        test_ships::Rows(state).Swap_Rows(0, 1);
        COLBLDG::Delete_From_Colony_Queue(state, *id, 1);
        DOCTEST_CHECK((test_ships::Rows(state)[1].status == 5));
        DOCTEST_CHECK(test_ships::Rows(state)[1].position.Get() == game::NO_SHIP_LOCATION);
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 4));
    }
    DOCTEST_SUBCASE("stale product") {
        test_ships::Rows(state).Set_Key_At_Row(0, replacement);
        COLBLDG::Delete_From_Colony_Queue(state, *id, 1);
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 4));
        DOCTEST_CHECK((test_ships::Rows(state)[1].status == 4));
    }
    DOCTEST_CHECK(colony.producing[1] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(test_ships::Rows(live)[1] == live_ship);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "clearing captured production retires the former owner's hull and refunds the new owner") {
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony_id = game::Create_Colony(world, {.owner = 1, .planet_id = *planet});
    DOCTEST_REQUIRE(colony_id);
    constexpr game::id_ship key{90000};
    s_ship_data hull{.status = 6, .id = key};
    hull.owner = game::owner_slot{0};
    hull.position.Set({game::e_ship_location::at_star, *star});
    ships.Replace_Row(0, hull);
    auto& colony = world.colonies.at(*colony_id);
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.producing[0] = game::Queued_Ship_Product(key);
    colony.production_spent = 50;
    colony.bought_outright = 50;
    world.players[0].bc = world.players[1].bc = 1000;

    COLBLDG::Clear_Colony_Queue(world, *colony_id, game::id_player{0});

    DOCTEST_CHECK(world.ships.at(key).status == 5);
    DOCTEST_CHECK(colony.producing[0] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(world.players[0].bc == 1000);
    DOCTEST_CHECK(world.players[1].bc == 1100);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "canceling a decoded wrong-system order refunds once without retiring the hull") {
    const auto star = game::Create_Star(world);
    const auto other = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    DOCTEST_REQUIRE(other);
    const auto planet = game::Create_Planet(world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto id = game::Create_Colony(world, {.owner = 0, .planet_id = *planet});
    DOCTEST_REQUIRE(id);
    constexpr game::id_ship key{90000};
    s_ship_data hull{.status = 4, .id = key};
    hull.owner = game::owner_slot{0};
    hull.position.Set({game::e_ship_location::at_star, *other});
    ships.Replace_Row(0, hull);
    auto& colony = world.colonies.at(*id);
    auto submitted = colony;
    std::ranges::fill(submitted.producing, COLONY_PRODUCTION_NONE);
    submitted.producing[0] = game::Queued_Ship_Product(key);
    submitted.producing[1] = BUILDING_AUTOMATED_FACTORY;
    submitted.production_spent = 50;
    submitted.bought_outright = 50;
    std::array<uint8_t, SERIAL::COLONY_PACKET_FIELDS_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "colony order overflow");
    SERIAL::Write_Colony_Packet_Fields(writer, world, submitted);
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "colony order underflow");
    DOCTEST_REQUIRE(SERIAL::Read_Colony_Packet_With_Id(reader, colony, *id));
    DOCTEST_REQUIRE(game::Queued_Ship_Key(colony.producing[0]) == key);
    world.players[0].bc = 1000;
    COLBLDG::Delete_From_Colony_Queue(world, *id, 0);
    DOCTEST_CHECK(world.players[0].bc == 1100);
    DOCTEST_CHECK(static_cast<int>(colony.bought_outright) == 0);
    DOCTEST_CHECK(static_cast<int>(colony.production_spent) == 50);
    DOCTEST_CHECK(colony.producing[0] == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_CHECK(colony.producing[1] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(world.ships.at(key) == hull);
    COLBLDG::Delete_From_Colony_Queue(world, *id, 0);
    DOCTEST_CHECK(world.players[0].bc == 1100);
    DOCTEST_CHECK(world.ships.at(key) == hull);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "defense removal refreshes only the supplied system and fleet") {
    auto& live = test::s_local_game::world;
    live.player_count = 2;
    const game::id_player owner{0};
    live.next_star_id = 70000;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto id = game::Create_Colony(live, {.owner = 0, .planet_id = *planet});
    DOCTEST_REQUIRE(id);
    auto& live_star = live.stars.at(*star);
    live_star.orbit_planet_ids[0] = *planet;
    live_star.x = 60;
    live.planets.at(*planet).colony_id = *id;
    auto& live_colony = live.colonies.at(*id);
    live_colony.buildings[BUILDING_WARP_INTERDICTOR] = 1;
    live_colony.buildings[BUILDING_ARTEMIS_SYSTEM_NET] = 1;
    COLCALC::Compute_Star_Colony_Stuff(live, live_star);
    constexpr game::id_ship ship{90000};
    s_ship_data moving{.status = 1, .id = ship};
    moving.owner = game::owner_slot{1};
    moving.position.Set({game::e_ship_location::in_flight, *star});
    moving.group_has_navigator = 1;
    moving.travelling_speed = 1;
    moving.turns_left = 19;
    ships.Replace_Row(0, moving);
    auto game_owner = std::make_unique<game::s_game>();
    auto* world = &game_owner->world;
    *world = live;
    world->stars.at(*star).x = 90;
    world->colonies.at(*id).buildings[BUILDING_ARTEMIS_SYSTEM_NET] = 0;
    DOCTEST_SUBCASE("colliding live system") {}
    DOCTEST_SUBCASE("no live system") {
        live.stars.clear();
        live.star_order.clear();
    }
    const auto before = live.stars;
    const auto before_colony = live_colony;
    ERICNET::Remove_Building(*game_owner, *id, BUILDING_WARP_INTERDICTOR);
    DOCTEST_CHECK(world->colonies.at(*id).buildings[BUILDING_WARP_INTERDICTOR] == 0);
    DOCTEST_CHECK_FALSE(world->stars.at(*star).has_warp_field_interdictor.test(owner));
    DOCTEST_CHECK_FALSE(world->stars.at(*star).has_artemis_net.test(owner));
    DOCTEST_CHECK(world->ships.at(ship).turns_left == 3);
    DOCTEST_CHECK(live.stars == before);
    DOCTEST_CHECK(live_colony == before_colony);
    DOCTEST_CHECK(live.ships.at(ship) == moving);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "biosphere removal refreshes a colony absent from another world") {
    auto game_owner = std::make_unique<game::s_game>();
    auto* world = &game_owner->world;
    world->player_count = 1;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star, .climate = PLANET_CLIMATE_TERRAN});
    DOCTEST_REQUIRE(planet);
    world->planets.at(*planet).food_per_farmer = 8;
    const auto id = game::Create_Colony(*world, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(id);
    auto& colony = world->colonies.at(*id);
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.buildings[BUILDING_BIOSPHERES] = 1;
    const auto alternate_before = std::make_unique<game::s_game_state>(test::s_local_game::world);
    DOCTEST_CHECK_THROWS_AS(ERICNET::Remove_Building(owner, *id, BUILDING_BIOSPHERES), std::out_of_range);
    DOCTEST_CHECK(colony.buildings[BUILDING_BIOSPHERES] == 1);

    ERICNET::Remove_Building(*game_owner, *id, BUILDING_BIOSPHERES);
    DOCTEST_CHECK(colony.buildings[BUILDING_BIOSPHERES] == 0);
    DOCTEST_CHECK(colony.climate == PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(colony.food2_per_farmer == 8);
    DOCTEST_CHECK(test::s_local_game::world == *alternate_before);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "unresolved imported queue slots never bind to a replacement ship") {
    const auto colony_id = game::Create_Colony(world, {});
    DOCTEST_REQUIRE(colony_id);
    auto& colony = world.colonies.at(*colony_id);
    constexpr int16_t slot = 1;
    const game::colony_product old_product = COLONY_PRODUCTION_QUEUED_SHIP_BASE - slot;
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.producing[1] = old_product;
    std::array<uint8_t, 1024> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "colony queue fixture overflow");
    SERIAL::Write_Colony(writer, colony);
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "invalid colony queue fixture");
    SERIAL::Read_Colony(reader, colony);
    DOCTEST_REQUIRE(colony.producing[1] == old_product);
    test_ships::Rows(world).resize(slot + 1);
    game::Import_Colony_Queue(world, colony);
    DOCTEST_CHECK(colony.producing[1] == old_product);

    constexpr game::id_ship replacement{90000};
    test_ships::Rows(world).Replace_Row(slot, s_ship_data{.status = 4, .id = replacement});
    DOCTEST_CHECK(game::Find_Queued_Ship(world, old_product) == nullptr);
    DOCTEST_CHECK(game::Find_Queued_Ship(std::as_const(world), old_product) == nullptr);
    COLBLDG::Delete_From_Colony_Queue(world, *colony_id, 1);
    DOCTEST_CHECK(world.ships.at(replacement).status == 4);
}

DOCTEST_TEST_CASE("colony navigation wraps over sparse keys and skips outposts") {
    test::s_local_game fixture;
    auto& world = fixture.world;
    const game::id_colony home{0};
    const game::id_colony outpost{70000};
    const game::id_colony other{80000};
    test_colonies::Record(home.id, world).owner = legacy_world::Decode_Player_Slot(0);
    test_colonies::Set(outpost.id, {.owner = 0, .outpost_flag = 1}, world);
    test_colonies::Record(other.id, world).owner = legacy_world::Decode_Player_Slot(0);
    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, home, 0) == other);
    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, home, 1) == other);
    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, other, 0) == home);
}

DOCTEST_TEST_CASE("colony navigation follows slots under multiplayer creation budgeting") {
    test::s_local_game fixture;
    auto& world = fixture.world;
    const game::id_colony first{10}, second{20}, replacement{30}, outpost{40};
    for (auto key : {first, second, replacement}) {
        test_colonies::Record(key.id, world).owner = game::id_player{0};
    }
    test_colonies::Set(outpost.id, {.owner = 0, .outpost_flag = 1}, world);
    world.colony_slots = {replacement, outpost, game::NO_COLONY, first, second};
    world.creation_budget.enabled = true;

    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, replacement, 0) == first);
    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, first, 1) == replacement);
    DOCTEST_CHECK(COLONY::Get_Next_Colony(world, second, 0) == replacement);
}

namespace {
    struct s_building_state : test::s_local_game {
        test::s_saved_array<s_tech_building_data, BUILDING_COUNT> buildings{TECHDATA::buildings};
        test::s_saved_array<COLBLDG::s_build_list_format, COLBLDG::BUILD_LIST_PRODUCT_COUNT> formats{COLBLDG::build_list_format};
        test::s_saved_array<char*, ESTRINGS_COUNT> strings{ESTRINGS::strings};
        test::s_saved_array<int16_t, 54> building_indexes{COLBLDG::building_indexes};
        test::s_saved_array<int16_t, 54> military_indexes{COLBLDG::military_indexes};
        test::s_saved_array<game::colony_product, 7> items{COLBLDG::current_item};
        test::s_saved_array<int16_t, 4> active{COLBLDG::active_prod};
        int16_t building_count = COLBLDG::n_building_indexes;
        int16_t military_count = COLBLDG::n_military_indexes;
        game::id_colony handle = COLONY::colony_handle;
        uint8_t cheats = COLONY::cheats;
        uint8_t housing = COLCALC::disable_housing;
        uint8_t mode = COLBLDG::field_mode;
        game::id_ship refitting = COLBLDG::refitting_ship;
        bool had_pending = COLBLDG::Pending_Refit_Design() != nullptr;
        s_ship_design pending = {};

        s_building_state() {
            if (had_pending) pending = *COLBLDG::Pending_Refit_Design();
        }

        ~s_building_state() {
            if (had_pending) COLBLDG::Set_Pending_Refit_Design(refitting, &pending);
            else COLBLDG::Clear_Pending_Refit_Design();
            COLBLDG::n_building_indexes = building_count;
            COLBLDG::n_military_indexes = military_count;
            COLONY::colony_handle = handle;
            COLONY::cheats = cheats;
            COLCALC::disable_housing = housing;
            COLBLDG::field_mode = mode;
        }
    };
}

namespace TEST_COLBLDG {
    void Reset_(game::s_game_state& world);
    void Set_Buildable_(game::s_game_state& world, int16_t building_id, bool value);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "build-list format defaults preserve classic ordering and colors") {
    TEST_COLBLDG::Reset_(world);

    DOCTEST_CHECK(COLBLDG::build_list_format[COLBLDG::BUILD_LIST_PRODUCT_TRADE_GOODS].order == -2);
    DOCTEST_CHECK(COLBLDG::build_list_format[COLBLDG::BUILD_LIST_PRODUCT_HOUSING].order == -1);

    const COLBLDG::s_build_list_color& normal =
        COLBLDG::build_list_colors[COLBLDG::BUILD_LIST_COLOR_DEFAULT][COLBLDG::BUILD_LIST_HIGHLIGHT_NORMAL];
    const COLBLDG::s_build_list_color& queued =
        COLBLDG::build_list_colors[COLBLDG::BUILD_LIST_COLOR_DEFAULT][COLBLDG::BUILD_LIST_HIGHLIGHT_QUEUED];
    DOCTEST_CHECK(normal.base == 0xCB);
    DOCTEST_CHECK(normal.dim == 0xCA);
    DOCTEST_CHECK(normal.dark == 0xB7);
    DOCTEST_CHECK(queued.base == 0xBB);
    DOCTEST_CHECK(queued.dim == 0xBA);
    DOCTEST_CHECK(queued.dark == 0xB8);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "build-list ordering includes Housing and Trade Goods") {
    TEST_COLBLDG::Reset_(world);

    static char alpha[] = "Alpha";
    static char zeta[] = "Zeta";
    TECHDATA::buildings[BUILDING_ARMOR_BARRACKS].name = alpha;
    TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY].name = zeta;
    TEST_COLBLDG::Set_Buildable_(world, BUILDING_ARMOR_BARRACKS, true);
    TEST_COLBLDG::Set_Buildable_(world, BUILDING_AUTOMATED_FACTORY, true);

    COLBLDG::build_list_format[COLBLDG::BUILD_LIST_PRODUCT_HOUSING].order = -4;
    COLBLDG::build_list_format[COLBLDG::BUILD_LIST_PRODUCT_TRADE_GOODS].order = 4;

    COLBLDG::Calculate_Building_Array(world);

    DOCTEST_REQUIRE(COLBLDG::n_building_indexes == 4);
    DOCTEST_CHECK(COLBLDG::building_indexes[0] == COLONY_PRODUCTION_HOUSING);
    DOCTEST_CHECK(COLBLDG::building_indexes[1] == BUILDING_ARMOR_BARRACKS);
    DOCTEST_CHECK(COLBLDG::building_indexes[2] == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_CHECK(COLBLDG::building_indexes[3] == COLONY_PRODUCTION_TRADE_GOODS);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "disabled Housing is omitted from the build list") {
    TEST_COLBLDG::Reset_(world);
    COLCALC::disable_housing = 1;

    COLBLDG::Calculate_Building_Array(world);

    DOCTEST_REQUIRE(COLBLDG::n_building_indexes == 1);
    DOCTEST_CHECK(COLBLDG::building_indexes[0] ==
                  COLONY_PRODUCTION_TRADE_GOODS);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "enemy outpost is not a colony base target") {
    TEST_COLBLDG::Reset_(world);

    for (int16_t i = 0; i < 5; ++i) {
        stars[0].orbit_planet_ids[i] = game::id_planet{static_cast<uint32_t>(i)};
        test_planets::Record(i, world).planet_type = PLANET_TYPE_PLANET;
    }

    test_planets::Record(0, world).colony_id = game::id_colony{0};
    colonies[0].owner = legacy_world::Decode_Player_Slot(0);

    test_planets::Record(1, world).colony_id = game::NO_COLONY;

    test_planets::Record(2, world).colony_id = game::id_colony{1};
    colonies[1].owner = legacy_world::Decode_Player_Slot(0);
    colonies[1].outpost_flag = 1;

    test_planets::Record(3, world).colony_id = game::id_colony{2};
    colonies[2].owner = legacy_world::Decode_Player_Slot(1);
    colonies[2].outpost_flag = 1;

    test_planets::Record(4, world).colony_id = game::NO_COLONY;
    test_planets::Record(4, world).planet_type = PLANET_TYPE_ASTEROID;

    DOCTEST_CHECK(COLBLDG::Star_N_Uncolonized_Worlds(world, 0) == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "queuing the last legal Colony Base removes it from the military list") {
    TEST_COLBLDG::Reset_(world);

    colonies[0].owner = legacy_world::Decode_Player_Slot(0);
    colonies[0].planet_id = game::id_planet{0};
    auto& home = test_planets::Record(0, world);
    home.colony_id = game::id_colony{0};
    home.planet_type = PLANET_TYPE_PLANET;
    home.star_id = game::id_star{0};
    auto& other = test_planets::Record(1, world);
    other.colony_id = game::NO_COLONY;
    other.planet_type = PLANET_TYPE_PLANET;
    other.star_id = game::id_star{0};
    stars[0].orbit_planet_ids[0] = game::id_planet{0};
    stars[0].orbit_planet_ids[1] = game::id_planet{1};
    TEST_COLBLDG::Set_Buildable_(world, BUILDING_COLONY_BASE, true);

    COLBLDG::Calculate_Military_Array(world);
    DOCTEST_REQUIRE(COLBLDG::n_military_indexes == 2);
    DOCTEST_CHECK(COLBLDG::military_indexes[0] == BUILDING_COLONY_BASE);

    COLBLDG::current_item[0] = BUILDING_COLONY_BASE;
    COLBLDG::Calculate_Military_Array(world);

    DOCTEST_CHECK(COLBLDG::n_military_indexes == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "pending refit design owns an independent transient copy") {
    s_ship_design source = {};
    strcpy(source.name, "Refit");
    source.size = SHIP_SIZE_LARGE;
    source.cost = 321;

    COLBLDG::Set_Pending_Refit_Design(game::id_ship{90000}, &source);
    source.cost = 999;

    s_ship_design* pending = COLBLDG::Pending_Refit_Design();
    DOCTEST_REQUIRE(pending != nullptr);
    DOCTEST_CHECK(strcmp(pending->name, "Refit") == 0);
    DOCTEST_CHECK(pending->size == SHIP_SIZE_LARGE);
    DOCTEST_CHECK((pending->cost == 321));
    DOCTEST_CHECK(COLBLDG::refitting_ship == game::id_ship{90000});

    COLBLDG::Clear_Pending_Refit_Design();
    DOCTEST_CHECK(COLBLDG::Pending_Refit_Design() == nullptr);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "pending refit cannot change a replacement ship") {
    TEST_COLBLDG::Reset_(world);
    auto& state = world;
    ship_slots::Resize(state, 1);
    test_ships::Rows(state).Set_Key_At_Row(0, game::id_ship{90000});
    s_ship_design new_design{};
    new_design.cost = 100;
    COLBLDG::Set_Pending_Refit_Design(game::id_ship{90000}, &new_design);
    test_ships::Rows(state).Set_Key_At_Row(0, game::id_ship{90001});
    const auto& ship = test_ships::Rows(state)[0];
    const auto replacement = ship;
    COLBLDG::Add_Refited_Ship_To_Queue(owner);
    DOCTEST_CHECK(ship == replacement);
    DOCTEST_CHECK(COLBLDG::Pending_Refit_Design() == nullptr);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "refit design selection follows the original ship key") {
    TEST_COLBLDG::Reset_(world);
    test::s_saved_array<int16_t, 12> fields{COLREFIT::fields};
    test::s_saved_value<decltype(COLREFIT::esc)> esc{COLREFIT::esc};
    test::s_saved_value<decltype(COLREFIT::scanned_ship_d_index)> scanned{COLREFIT::scanned_ship_d_index};
    test::s_saved_value<decltype(COLREFIT::lscanned_field)> scanned_field{COLREFIT::lscanned_field};
    test::s_saved_value<decltype(MOX::screen_star_id)> star{MOX::screen_star_id};
    test::s_saved_value<decltype(MOX::temp_star_handle)> temp_star{MOX::temp_star_handle};
    auto& state = world;
    ship_slots::Resize(state, 2);
    MOX::screen_star_id = game::Star_Key_At_Row(state, 0);
    const game::id_ship key{90000}, other{90001}, replacement{90002};
    s_ship_data ship{};
    ship.id = key;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = SHIP_SIZE_SMALL;
    ship.position.Set({game::e_ship_location::at_star, MOX::screen_star_id});
    test_ships::Rows(state).Replace_Row(0, ship);
    ship.id = other;
    test_ships::Rows(state).Replace_Row(1, ship);
    players[0].ship_designs[0].size = SHIP_SIZE_SMALL;
    COLREFIT::fields[5] = 100;
    int16_t selected = 100, hovered = 100;

    test_ships::Rows(state).Swap_Rows(0, 1);
    DOCTEST_CHECK(COLREFIT::Evaluate2_Input(owner, key, &selected, &hovered) == -3);
    DOCTEST_CHECK(COLBLDG::refitting_ship == key);
    COLBLDG::Clear_Pending_Refit_Design();

    test_ships::Rows(state).Set_Key_At_Row(1, replacement);
    DOCTEST_CHECK(COLREFIT::Evaluate2_Input(owner, key, &selected, &hovered) == -1);
    DOCTEST_CHECK(COLBLDG::Pending_Refit_Design() == nullptr);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "replacement prefers the retiring slot over a later free slot") {
    TEST_COLBLDG::Reset_(world);
    const game::id_player player{0};
    const game::id_colony colony{0};
    colonies[0].owner = player;
    colonies[0].planet_id = game::id_planet{0};
    test_planets::Record(0, world).star_id = game::id_star{0};
    test_stars::Record(0, world);
    ship_slots::Resize(world, 2);
    const game::id_ship retiring{90000};
    s_ship_data old{.owner = factions::From_Player(player), .status = 6, .id = retiring};
    old.d.ship_type = SHIP_TYPE_COMBAT;
    old.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship_slots::Put(world, 0, old);
    ship_slots::Reserve(world, 1, old.owner);
    s_ship_design design{};
    design.ship_type = SHIP_TYPE_COMBAT;

    const auto replacement = COLBLDG::Create_Ship_From_Design(world, player, &design, colony, false, retiring);
    DOCTEST_REQUIRE(replacement != game::NO_SHIP);
    DOCTEST_CHECK(replacement != retiring);
    DOCTEST_CHECK(world.ship_slots[0] == replacement);
    DOCTEST_CHECK(world.ship_slots[1] == game::NO_SHIP);
    DOCTEST_CHECK_FALSE(world.ships.contains(retiring));
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "ship allocation skips foreign reservations beyond the saved records") {
    test::s_saved_value mode{MOX::game_type};
    TEST_COLBLDG::Reset_(world);
    MOX::game_type = 2;
    colonies[0].planet_id = game::id_planet{0};
    test_planets::Record(0, world).star_id = game::id_star{0};
    ship_slots::Resize(world, 1);
    ships[0].owner = factions::From_Legacy(0);
    ships[0].status = 0;
    ship_slots::Reserve(world, 1, factions::From_Legacy(2));
    ship_slots::Reserve(world, 2, factions::From_Legacy(1));
    s_ship_design design = {};
    design.ship_type = SHIP_TYPE_OUTPOST;

    const auto key =
        COLBLDG::Create_Ship_From_Design(world, game::id_player{1}, &design,
            game::id_colony{0}, world.rules.strategic_combat_flag != 0, game::NO_SHIP,
            ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));

    DOCTEST_REQUIRE(key != game::NO_SHIP);
    DOCTEST_CHECK(key.id % MAX_PLAYERS == MOX::local_player.id);
    const auto ship_idx = game::Ship_Slot(world, key);
    DOCTEST_REQUIRE(ship_idx == 2);
    DOCTEST_CHECK(world.ship_slots.size() == 3);
    DOCTEST_CHECK(ship_slots::Owner(world, 1) == factions::From_Legacy(2));
    DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(world, 1) == 0);
    DOCTEST_CHECK(factions::Legacy_Code(ships[ship_idx].owner) == 1);
    DOCTEST_CHECK(ships[ship_idx].d.ship_type == SHIP_TYPE_OUTPOST);
    DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(world, ship_idx) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "single-player creation respects reservations beyond the current extent") {
    test::s_saved_value mode{MOX::game_type};
    TEST_COLBLDG::Reset_(world);
    MOX::game_type = 0;
    auto& state = world;
    colonies[0].planet_id = game::id_planet{0};
    test_planets::Record(0, world).star_id = game::id_star{0};
    ship_slots::Resize(state, 1);
    test_ships::Rows(state)[0].owner = game::owner_slot{0};
    test_ships::Rows(state)[0].status = 0;
    ship_slots::Reserve(state, 1, game::owner_slot{2});
    ship_slots::Reserve(state, 2, game::owner_slot{1});
    s_ship_design design{};
    design.ship_type = SHIP_TYPE_OUTPOST;
    const auto key = COLBLDG::Create_Ship_From_Design(state, game::id_player{1}, &design,
        game::id_colony{0}, state.rules.strategic_combat_flag != 0);
    DOCTEST_REQUIRE(key != game::NO_SHIP);
    DOCTEST_CHECK(game::Ship_Slot(state, key) == 2);
    DOCTEST_CHECK(state.ship_slots.size() == 3);
    DOCTEST_CHECK(ship_slots::Owner(state, 1) == game::owner_slot{2});
    DOCTEST_CHECK(state.ships.at(key).owner == game::owner_slot{1});
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "independent multiplayer builders allocate disjoint ship identities") {
    test::s_saved_value<int8_t> saved_game_type{MOX::game_type};
    TEST_COLBLDG::Reset_(world);
    auto& state = world;
    state.player_count = 3;
    ship_slots::Resize(state, 0);
    MOX::game_type = 2;
    test_planets::Record(0, world).star_id = game::id_star{0};
    colonies[0].planet_id = game::id_planet{0};
    world.antarans = {};
    SHIPMOVE::Allocate_New_Ship_Slots(world);
    const auto reserved = std::make_unique<game::s_game_state>(state);
    s_ship_design design{};
    game::id_ship allocated[2][2];
    for (int player = 1; player <= 2; ++player) {
        state = *reserved;
        state.creation_budget.peer = game::id_player{static_cast<uint32_t>(player)};
        for (int q = 0; q < 2; ++q) {
            allocated[player - 1][q] = COLBLDG::Create_Ship_From_Design(state,
                game::id_player{static_cast<uint32_t>(player)}, &design, game::id_colony{0}, state.rules.strategic_combat_flag != 0);
            DOCTEST_REQUIRE(allocated[player - 1][q] != game::NO_SHIP);
            DOCTEST_CHECK(allocated[player - 1][q].id % MAX_PLAYERS == player);
        }
    }
    for (auto first : allocated[0]) {
        for (auto second : allocated[1]) DOCTEST_CHECK(first != second);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "ship allocation reuses only an owner-matched destroyed slot") {
    TEST_COLBLDG::Reset_(world);
    colonies[0].planet_id = game::id_planet{0};
    test_planets::Record(0, world).star_id = game::id_star{0};
    ship_slots::Resize(world, 2);
    ships[0].owner = factions::From_Legacy(0);
    ships[0].status = 5;
    ships[1].owner = factions::From_Legacy(1);
    ships[1].status = 5;
    s_ship_design design = {};

    const auto key =
        COLBLDG::Create_Ship_From_Design(world, game::id_player{1}, &design,
            game::id_colony{0}, world.rules.strategic_combat_flag != 0);

    DOCTEST_REQUIRE(key != game::NO_SHIP);
    const auto ship_idx = game::Ship_Slot(world, key);
    DOCTEST_REQUIRE(ship_idx == 1);
    DOCTEST_CHECK(world.ship_slots.size() == 2);
    DOCTEST_CHECK(ships[0].status == 5);
    DOCTEST_CHECK(orion2re::lua::game::Ship_Generation(world, ship_idx) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "ship allocation fails when capacity has no reusable slot") {
    TEST_COLBLDG::Reset_(world);
    colonies[0].planet_id = game::id_planet{0};
    test_planets::Record(0, world).star_id = game::id_star{0};
    ship_slots::Resize(world, MAX_SHIPS);
    for (int16_t ship_idx = 0; ship_idx < MAX_SHIPS; ++ship_idx) {
        ships[ship_idx].owner = factions::From_Legacy(0);
        ships[ship_idx].status = 0;
    }
    s_ship_design design = {};

    DOCTEST_CHECK(COLBLDG::Create_Ship_From_Design(world, game::id_player{1}, &design,
        game::id_colony{0}, world.rules.strategic_combat_flag != 0) == game::NO_SHIP);
    DOCTEST_CHECK(world.ship_slots.size() == MAX_SHIPS);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_local_game, "detached online hull creation consumes and refunds its own allowance") {
    const auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star.has_value());
    const auto planet = game::Create_Planet(*world, {.star_id = *star});
    DOCTEST_REQUIRE(planet.has_value());
    const auto colony = game::Create_Colony(*world, {.owner = game::id_player{1}, .planet_id = *planet});
    DOCTEST_REQUIRE(colony.has_value());
    world->next_ship_id = 90000;
    world->creation_budget.enabled = true;
    world->creation_budget.peer = game::id_player{1};
    world->creation_budget.ship_id_floor = 90000;
    world->creation_budget.ships[1] = 1;
    auto& alternate = test::s_local_game::world;
    alternate = *world;
    alternate.creation_budget.ships[1] = 0;
    const auto alternate_before = std::make_unique<game::s_game_state>(alternate);
    s_ship_design design{};
    design.ship_type = SHIP_TYPE_OUTPOST;
    const auto first = COLBLDG::Create_Ship_From_Design(*world, game::id_player{1}, &design, *colony, false);
    DOCTEST_REQUIRE(first != game::NO_SHIP);
    DOCTEST_CHECK(first.id % MAX_PLAYERS == 1);
    DOCTEST_CHECK(world->creation_budget.ships[1] == 0);
    DOCTEST_CHECK(COLBLDG::Create_Ship_From_Design(*world, game::id_player{1}, &design, *colony, false) == game::NO_SHIP);
    COLBLDG::Delete_Ship(*world, world->ships.at(first));
    COLBLDG::Delete_Ship(*world, world->ships.at(first));
    DOCTEST_CHECK(world->creation_budget.ships[1] == 1);
    const auto second = COLBLDG::Create_Ship_From_Design(*world, game::id_player{1}, &design, *colony, false);
    DOCTEST_REQUIRE(second != game::NO_SHIP);
    DOCTEST_CHECK(second.id == first.id + MAX_PLAYERS);
    DOCTEST_CHECK(world->ship_slots.size() == 1);
    DOCTEST_CHECK(world->ships.size() == 1);
    DOCTEST_CHECK_FALSE(world->ships.contains(first));
    DOCTEST_CHECK(alternate == *alternate_before);
    DOCTEST_CHECK(COLBLDG::Create_Ship_From_Design(alternate, game::id_player{1}, &design, *colony, false) == game::NO_SHIP);
    DOCTEST_CHECK(alternate == *alternate_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "moving a Repeat pair forward preserves unrelated queue entries") {
    TEST_COLBLDG::Reset_(world);
    const game::colony_product initial[7] = {
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_RESEARCH_LAB,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_SPACEPORT,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    memcpy(COLBLDG::current_item, initial, sizeof(initial));

    COLBLDG::Insert_Before_Queue_Slot(1, 0);

    const game::colony_product expected[7] = {
        BUILDING_RESEARCH_LAB,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_SPACEPORT,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    DOCTEST_CHECK(std::ranges::equal(COLBLDG::current_item, expected));
    DOCTEST_CHECK(COLBLDG::active_prod[0] == -1);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "moving before a Repeat marker preserves its product pair") {
    TEST_COLBLDG::Reset_(world);
    const game::colony_product initial[7] = {
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_RESEARCH_LAB,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_SPACEPORT,
        BUILDING_MARINE_BARRACKS,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    memcpy(COLBLDG::current_item, initial, sizeof(initial));

    COLBLDG::Insert_Before_Queue_Slot(4, 2);

    const game::colony_product expected[7] = {
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_MARINE_BARRACKS,
        BUILDING_RESEARCH_LAB,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_SPACEPORT,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    DOCTEST_CHECK(std::ranges::equal(COLBLDG::current_item, expected));
    DOCTEST_CHECK(COLBLDG::active_prod[0] == -1);
}

DOCTEST_TEST_CASE_FIXTURE(s_building_state, "moving a Repeat pair backward preserves unrelated queue entries") {
    TEST_COLBLDG::Reset_(world);
    const game::colony_product initial[7] = {
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_RESEARCH_LAB,
        BUILDING_SPACEPORT,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_MARINE_BARRACKS,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    memcpy(COLBLDG::current_item, initial, sizeof(initial));

    COLBLDG::Insert_Before_Queue_Slot(3, 0);

    const game::colony_product expected[7] = {
        BUILDING_SPACEPORT,
        COLONY_PRODUCTION_REPEAT,
        BUILDING_AUTOMATED_FACTORY,
        BUILDING_RESEARCH_LAB,
        BUILDING_MARINE_BARRACKS,
        COLONY_PRODUCTION_NONE,
        COLONY_PRODUCTION_NONE,
    };
    DOCTEST_CHECK(std::ranges::equal(COLBLDG::current_item, expected));
    DOCTEST_CHECK(COLBLDG::active_prod[0] == -1);
}
