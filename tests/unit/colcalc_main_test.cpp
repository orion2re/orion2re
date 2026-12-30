#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/colony_pop_serialization.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"
#include "../fixtures/game_state.h"
#include "game/allocate.h"
#include "game/entity_allocation.h"
#include "game/maintain.h"
#include "game/vfs.h"

#include <chrono>
#include <filesystem>
#include <fstream>

namespace {
    struct s_production_state : test::s_game_state {
        test::s_saved_array<s_tech_building_data, BUILDING_COUNT> buildings{TECHDATA::buildings};
        test::s_saved_array<s_tech_hull_data, HULL_CLASS_COUNT> hulls{TECHDATA::hull_data};
        test::s_saved_array<s_tech_app_data, TECH_APP_COUNT> applications{TECHDATA::technology_applications};
        test::s_saved_array<s_tech_field_data, TECH_FIELD_COUNT> fields{TECHDATA::technology_fields};
        test::s_saved_array<uint8_t, PLANET_CLIMATE_COUNT> food{MOX::food_per_farmer_table};
        test::s_saved_array<uint8_t, PLANET_CLIMATE_COUNT> climate_maintenance{COLCALC::climate_maintenance_modifiers};
        test::s_saved_array<uint8_t, SHIP_SIZE_COUNT> scout_lab{COLCALC::scout_lab_research_bonus};
        test::s_saved_array<uint8_t, SHIP_SIZE_COUNT> command_usage{COLCALC::ship_command_points_usage};
        decltype(COLCALC::replicator_food_pp) food_pp = COLCALC::replicator_food_pp;
        decltype(COLCALC::replicator_food_bc) food_bc = COLCALC::replicator_food_bc;
        decltype(COLCALC::trade_goods_ratio) trade_ratio = COLCALC::trade_goods_ratio;
        decltype(COLCALC::planet_bc_bonus) planet_bc = COLCALC::planet_bc_bonus;
        decltype(COLCALC::android_morale) morale = COLCALC::android_morale;
        decltype(COLCALC::research_colony_bonus) colony_research = COLCALC::research_colony_bonus;
        decltype(COLCALC::research_scientist_bonus) scientist_research = COLCALC::research_scientist_bonus;
        decltype(COLCALC::command_points) command = COLCALC::command_points;
        int16_t mineral = COLCALC::minerals_per_mine[0];

        s_production_state() {
            memset(TECHDATA::buildings, 0, sizeof(TECHDATA::buildings));
            memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
            memset(TECHDATA::technology_applications, 0, sizeof(TECHDATA::technology_applications));
            memset(TECHDATA::technology_fields, 0, sizeof(TECHDATA::technology_fields));
            memset(MOX::food_per_farmer_table, 0, sizeof(MOX::food_per_farmer_table));
        }

        ~s_production_state() {
            COLCALC::replicator_food_pp = food_pp;
            COLCALC::replicator_food_bc = food_bc;
            COLCALC::trade_goods_ratio = trade_ratio;
            COLCALC::planet_bc_bonus = planet_bc;
            COLCALC::android_morale = morale;
            COLCALC::research_colony_bonus = colony_research;
            COLCALC::research_scientist_bonus = scientist_research;
            COLCALC::command_points = command;
            COLCALC::minerals_per_mine[0] = mineral;
        }
    };
}

#include "doctest/doctest.h"
#include "game/strbuild.h"

namespace TEST_COLONY_REPLICATORS {
    void Reset_();
}

namespace TEST_PLAYER_STATS {
    void Reset_();
}

namespace TEST_GOVERNMENT_BONUS {
    void Reset_();
    void Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "bankruptcy liquidates and retires assets only in the supplied world") {
    constexpr game::id_player owner{0}, rival{1};
    constexpr game::id_leader captain{0};
    constexpr game::id_ship scrap{90000};
    constexpr auto lab = BUILDING_RESEARCH_LAB;
    constexpr auto factory = BUILDING_AUTOMATED_FACTORY;
    constexpr auto mine = BUILDING_DEEP_CORE_MINE;
    test::s_saved_value refund_rate{maintain::ship_scrap_refund_percent};
    maintain::ship_scrap_refund_percent = 25;
    COLCALC::command_points.starting = 0;
    COLCALC::ship_command_points_usage[SHIP_SIZE_SMALL] = 1;
    TECHDATA::buildings[lab].cost = 20;
    TECHDATA::buildings[factory].cost = 80;
    TECHDATA::buildings[factory].maintenance = 1;
    TECHDATA::buildings[mine].cost = 80; // Only the final, zero-upkeep pass may sell it.

    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 2;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.stardate = 35100;
    state.next_star_id = 70000;
    state.next_planet_id = 80000;
    state.message_capacity[owner.id] = 8;
    auto& player = state.players[owner.id];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.bc = -130;
    player.do_not_research = 1;
    BILL::Set_Their_Spy_Number(state, owner, owner, 2);
    BILL::Set_Their_Spy_Number(state, owner, rival, 1);
    BILL::Set_Their_Spy_Mission(state, owner, rival, 1);

    std::array<game::id_colony, 2> colonies{};
    for (size_t i = 0; i < colonies.size(); ++i) {
        const auto star = game::Create_Star(state, {.x = static_cast<int16_t>(120 + 60 * i), .y = 30});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .max_population = 10});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet});
        DOCTEST_REQUIRE(colony);
        colonies[i] = *colony;
        state.planets.at(*planet).colony_id = *colony;
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        state.stars.at(*star).has_colony.set(owner);
        state.colonies.at(*colony).buildings[factory] = 1;
    }
    auto& first = state.colonies.at(colonies[0]);
    auto& second = state.colonies.at(colonies[1]);
    first.buildings[lab] = 1;
    first.buildings[mine] = 1;
    first.producing[0] = lab;
    player.home_planet_id = first.planet_id;

    auto& leader = state.leaders.at(captain.id);
    leader.id = captain;
    leader.employer = owner;
    leader.type = LEADER_TYPE_SHIP;
    leader.status = 2;
    s_ship_data ship{};
    ship.id = scrap;
    ship.owner = factions::From_Player(owner);
    ship.d.ship_type = SHIP_TYPE_OUTPOST;
    ship.d.size = SHIP_SIZE_SMALL;
    ship.d.cost = 40;
    ship.officer_id = captain;
    // A wormhole departure is valued at its current coordinates, not its destination.
    ship.status = 2;
    ship.position.Set({game::e_ship_location::in_wormhole, state.star_order[1]});
    ship.x = 120;
    ship.y = 30;
    game::Set_Leader_Ship(leader, ship, 0);
    ship_slots::Resize(state, 1);
    ship_slots::Put(state, 0, ship);
    state.next_ship_id = scrap.id + 1;
    state.creation_budget.enabled = true;

    auto solvent_owner = std::make_unique<game::s_game>();
    auto* solvent = &solvent_owner->world;
    *solvent = state;
    solvent->players[owner.id].do_not_research = 0;
    solvent->players[owner.id].bc = 200;
    solvent->stars.at(state.star_order[0]).has_colony.reset();
    const auto solvent_before = std::make_unique<game::s_game_state>(*solvent);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto allowance = *entity_allocation::Ship_Allowance(state.creation_budget, ship.owner);
    DOCTEST_CHECK(maintain::Ship_Scrap_Value(state, state.ships.at(scrap)) == 10);
    DOCTEST_CHECK(maintain::Ship_Scrap_Value(*solvent, solvent->ships.at(scrap)) == 0);

    maintain::Player_Maintenance(*game_owner, owner);

    DOCTEST_CHECK(first.buildings[lab] == 0);
    DOCTEST_CHECK(first.producing[0] == COLONY_PRODUCTION_TRADE_GOODS);
    DOCTEST_CHECK(first.buildings[factory] == 0);
    DOCTEST_CHECK(second.buildings[factory] == 0);
    DOCTEST_CHECK(first.buildings[mine] == 0);
    DOCTEST_CHECK(player.bc == 10); // 10 lab + 10 ship + 40 + 40 factories + 40 mine.
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(state, owner, owner) == 0);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(state, owner, rival) == 0);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Mission(state, owner, rival) == 1);
    DOCTEST_CHECK(leader.employer == game::NO_PLAYER);
    DOCTEST_CHECK(state.ships.at(scrap).officer_id == game::NO_LEADER);
    DOCTEST_CHECK(int(state.ships.at(scrap).status) == 7);
    DOCTEST_CHECK(state.random_seed == 12345u); // One draw for the two equal-worth factories.
    DOCTEST_REQUIRE(state.message_count[owner.id] == 5);
    const auto ship_notice = state.messages[0].View();
    DOCTEST_CHECK(ship_notice.msg_type == MSG_TYPE_SCRAP_SHIP);
    DOCTEST_CHECK(ship_notice.u.scrap_ship.ship_id.get() == scrap);
    DOCTEST_CHECK(ship_notice.u.scrap_ship.destination.kind == game::e_star_destination::none);
    DOCTEST_CHECK(ship_notice.u.scrap_ship.refund_bc == 10);
    const auto check_building_notice = [&](size_t index, const s_colony& colony, int16_t building) {
        const auto notice = state.messages[index].View();
        DOCTEST_CHECK(notice.msg_type == MSG_TYPE_COLONY);
        DOCTEST_CHECK(notice.u.colony.planet_id.get() == colony.planet_id);
        DOCTEST_CHECK(notice.u.colony.subtype == MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED);
        DOCTEST_CHECK(notice.u.colony.c.scrap.building_id == building);
        DOCTEST_CHECK(notice.u.colony.c.scrap.refund_bc == 40);
    };
    check_building_notice(1, second, factory);
    check_building_notice(2, first, factory);
    DOCTEST_CHECK(state.messages[3].View().msg_type == MSG_TYPE_SCRAP_LEADER);
    check_building_notice(4, first, mine);

    DOCTEST_CHECK(*entity_allocation::Ship_Allowance(state.creation_budget, ship.owner) == allowance);
    maintain::Make_Scrap_Ships_Dead(state);
    DOCTEST_CHECK(int(state.ships.at(scrap).status) == 5);
    DOCTEST_CHECK(state.ships.at(scrap).position.Get() == game::NO_SHIP_LOCATION);
    DOCTEST_CHECK(*entity_allocation::Ship_Allowance(state.creation_budget, ship.owner) == allowance + 1);
    DOCTEST_CHECK(state.ship_slots[0] == scrap); // The report can still resolve the retired record.
    DOCTEST_CHECK(*solvent == *solvent_before);
    maintain::Player_Maintenance(*solvent_owner, owner);
    DOCTEST_CHECK(*solvent == *solvent_before);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "colony construction spends one pool and advances keyed repeat orders only in the supplied world") {
    constexpr game::id_player owner{0};
    constexpr game::id_ship hull{90000}, replacement{90001};
    test::s_saved_value multibuild{COLCALC::multibuild};
    test::s_saved_value nonbuilding_only{COLCALC::multibuild_nonbuilding_products_only};
    test::s_saved_value costs{COLCALC::misc_costs};
    test::s_saved_value feudal_freighters{COLCALC::feudal_affects_freighters};
    test::s_saved_value freighter_bonus{COLCALC::freighters_cash_bonus};
    COLCALC::multibuild = 1;
    COLCALC::multibuild_nonbuilding_products_only = 0;
    COLCALC::misc_costs.freighters = 30;
    COLCALC::feudal_affects_freighters = 0;
    COLCALC::freighters_cash_bonus = 7;
    TECHDATA::buildings[BUILDING_TERRAFORMING].cost = 40;

    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 1;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = replacement.id;
    state.message_capacity[owner.id] = 8;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto key = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(key);
    state.planets.at(*planet).colony_id = *key;
    state.planets.at(*planet).climate = PLANET_CLIMATE_BARREN;
    state.stars.at(*star).orbit_planet_ids[2] = *planet;
    state.stars.at(*star).ignore_combat_ships.set(owner);
    state.players[owner.id].home_planet_id = *planet;
    auto& colony = state.colonies.at(*key);
    colony.climate = PLANET_CLIMATE_BARREN;
    colony.producing[0] = BUILDING_TERRAFORMING;
    colony.producing[1] = COLONY_PRODUCTION_FREIGHTERS;
    colony.producing[2] = game::Queued_Ship_Product(hull);
    colony.producing[3] = COLONY_PRODUCTION_REPEAT;
    colony.production_spent = 100;
    colony.production[ECON_INDUSTRY] = 20;
    colony.bought_outright = 5;

    s_ship_data ship{};
    ship.id = hull;
    ship.owner = factions::From_Player(owner);
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship.status = 6;
    ship.d.ship_type = SHIP_TYPE_COLONY;
    ship.d.cost = 50;
    ship_slots::Resize(state, 2);
    ship_slots::Put(state, 0, ship);
    ship_slots::Reserve(state, 1, ship.owner);

    auto paused_owner = std::make_unique<game::s_game>();
    auto* paused = &paused_owner->world;
    *paused = state;
    paused->events.records[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = *star};
    const auto paused_before = std::make_unique<game::s_game_state>(*paused);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    auto ai = std::make_unique<AIDATA::s_state>();

    COLCALC::Apply_Production(*game_owner, *ai, *key);

    DOCTEST_CHECK(int(state.planets.at(*planet).climate) == PLANET_CLIMATE_DESERT);
    DOCTEST_CHECK(int(state.planets.at(*planet).n_terraforms) == 1);
    DOCTEST_CHECK(state.random_seed == 12345u);
    DOCTEST_CHECK(state.players[owner.id].n_freighters == 5);
    DOCTEST_CHECK(state.players[owner.id].bc == 7);
    DOCTEST_CHECK(int(colony.production_spent) == 5);
    DOCTEST_CHECK(int(colony.bought_outright) == 0);
    DOCTEST_CHECK(int(state.ships.at(hull).status) == 0);
    DOCTEST_CHECK(int(state.ships.at(hull).just_built) == 1);
    DOCTEST_REQUIRE(state.ships.contains(replacement));
    DOCTEST_CHECK(int(state.ships.at(replacement).status) == 6);
    DOCTEST_CHECK(state.ships.at(replacement).d == state.ships.at(hull).d);
    DOCTEST_CHECK(colony.producing[0] == game::Queued_Ship_Product(replacement));
    DOCTEST_CHECK(colony.producing[1] == COLONY_PRODUCTION_REPEAT);
    DOCTEST_CHECK(state.ship_slots[1] == replacement);
    DOCTEST_CHECK(!state.stars.at(*star).ignore_combat_ships.test(owner));
    DOCTEST_CHECK(state.stars.at(*star).ignore_colony_ships.test(owner));

    DOCTEST_REQUIRE(state.message_count[owner.id] == 3);
    DOCTEST_CHECK(state.messages[0].View().u.colony.c.build.completed_product == BUILDING_TERRAFORMING);
    const auto freight_notice = state.messages[1].View();
    DOCTEST_CHECK(freight_notice.u.colony.c.build.completed_product == COLONY_PRODUCTION_FREIGHTERS);
    DOCTEST_CHECK(freight_notice.u.colony.c.build.next_ship.get() == hull);
    const auto ship_notice = state.messages[2].View();
    DOCTEST_CHECK(ship_notice.u.colony.planet_id.get() == *planet);
    DOCTEST_CHECK(ship_notice.u.colony.c.build.built_ship.get() == hull);
    DOCTEST_CHECK(ship_notice.u.colony.c.build.next_ship.get() == replacement);
    DOCTEST_CHECK(*paused == *paused_before);
    COLCALC::Apply_Production(*paused_owner, *ai, *key);
    DOCTEST_CHECK(*paused == *paused_before);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "system gifts precede empire surrender and defeat cleanup stays in the supplied world") {
    constexpr game::id_player giver{0}, heir{1}, gift_recipient{2}, defeated{3};
    constexpr game::id_ship inherited_ship{90000}, defeated_ship{90001};
    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 4;
    state.stardate = 35123;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    for (auto& player : state.players) player.surrender_to = game::NO_PLAYER;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90002;

    const auto add_colony = [&](game::id_player owner, int16_t x, bool outpost) {
        const auto star = game::Create_Star(state, {.x = x});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet});
        DOCTEST_REQUIRE(colony);
        auto& record = state.colonies.at(*colony);
        record.outpost_flag = outpost;
        state.planets.at(*planet).colony_id = *colony;
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        std::ranges::fill(state.stars.at(*star).surrender_to, game::star_surrender_order::None());
        state.stars.at(*star).has_colony.set(owner);
        state.stars.at(*star).visited.set(owner);
        return std::tuple{*star, *planet, *colony};
    };
    const auto [capital_star, capital_planet, capital] = add_colony(giver, 120, false);
    const auto [gift_star, gift_planet, gift] = add_colony(giver, 180, false);
    const auto [outpost_star, outpost_planet, outpost] = add_colony(defeated, 240, true);
    state.players[giver.id].home_planet_id = capital_planet;
    state.players[heir.id].home_planet_id = game::NO_PLANET;
    state.players[gift_recipient.id].home_planet_id = game::NO_PLANET;
    state.players[defeated.id].home_planet_id = game::NO_PLANET;
    state.players[heir.id].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_FEUDAL;
    state.players[giver.id].tech_applications[TECH_APP_CONFEDERATION] = TECH_RESEARCH_STATUS_RESEARCHED;
    state.players[giver.id].bc = 75;
    state.players[giver.id].n_freighters = 3;
    state.players[heir.id].bc = 25;
    state.players[heir.id].n_freighters = 2;
    state.players[giver.id].last_attacker = factions::From_Player(heir);
    state.players[defeated.id].last_attacker = factions::From_Player(heir);
    state.colonies.at(capital).buildings[BUILDING_CAPITOL] = 1;
    state.colonies.at(gift).producing[0] = BUILDING_MARINE_BARRACKS;
    state.colonies.at(gift).n_turns_existed = 16;
    state.players[heir.id].trade_treaty[giver.id] = 1;
    state.players[giver.id].trade_treaty[heir.id] = 1;
    BILL::Set_Their_Spy_Number(state, giver, giver, 4);
    BILL::Set_Their_Spy_Number(state, giver, heir, 6);
    BILL::Set_Their_Spy_Number(state, heir, heir, 50);
    BILL::Set_Their_Spy_Number(state, heir, giver, 5);
    BILL::Set_Their_Spy_Mission(state, heir, giver, 1);

    ship_slots::Resize(state, 2);
    const auto add_ship = [&](int row, game::id_ship id, game::id_player owner, game::id_star star) {
        s_ship_data ship{};
        ship.id = id;
        ship.owner = factions::From_Player(owner);
        ship.officer_id = game::NO_LEADER;
        ship.position.Set({game::e_ship_location::at_star, star});
        ship_slots::Put(state, row, ship);
    };
    add_ship(0, inherited_ship, giver, capital_star);
    add_ship(1, defeated_ship, defeated, outpost_star);

    auto untouched = std::make_unique<game::s_game_state>(state);
    const auto untouched_before = std::make_unique<game::s_game_state>(*untouched);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    COLCALC::Surrender_Star(state, gift_star, giver, gift_recipient);
    COLCALC::Surrender_Empire(state, giver, heir);
    const game::s_tech_grant_context tech_grant{};
    COLCALC::Do_Surrenders(*game_owner, tech_grant, false);

    DOCTEST_CHECK(state.colonies.at(gift).owner == gift_recipient);
    DOCTEST_CHECK(state.colonies.at(gift).producing[0] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(int(state.colonies.at(gift).n_turns_existed) == 0);
    DOCTEST_CHECK(state.stars.at(gift_star).surrender_to[giver.id].Is_None());
    DOCTEST_CHECK(state.stars.at(gift_star).visited.test(gift_recipient));
    DOCTEST_CHECK(state.colonies.at(capital).owner == heir);
    DOCTEST_CHECK(state.colonies.at(capital).buildings[BUILDING_CAPITOL] == 0);
    DOCTEST_CHECK(state.ships.at(inherited_ship).owner == factions::From_Player(heir));
    DOCTEST_CHECK(state.players[heir.id].traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_CONFEDERATION);
    DOCTEST_CHECK(state.players[heir.id].bc == 100);
    DOCTEST_CHECK(state.players[heir.id].n_freighters == 5);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(state, heir, heir) == spy::MAX_SPIES_PER_TARGET);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(state, heir, giver) == 0);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Mission(state, heir, giver) == 1);
    DOCTEST_CHECK(state.players[heir.id].trade_treaty[giver.id] == 0);
    DOCTEST_CHECK(state.players[giver.id].trade_treaty[heir.id] == 0);
    DOCTEST_CHECK(state.players[giver.id].eliminated == 1);
    DOCTEST_CHECK(state.players[giver.id].surrender_to == game::NO_PLAYER);
    DOCTEST_CHECK(state.players[heir.id].player_defeated[giver.id] == 35123);
    DOCTEST_CHECK(state.events.records[EVENT_EMPIRE_DESTROYED].status == 0);

    COLCALC::Check_For_Eliminated_Players(*game_owner);
    DOCTEST_CHECK(state.players[defeated.id].eliminated == 1);
    DOCTEST_CHECK(state.players[defeated.id].last_attacker == game::NO_OWNER);
    DOCTEST_CHECK(!state.colonies.contains(outpost));
    DOCTEST_CHECK(state.planets.at(outpost_planet).colony_id == game::NO_COLONY);
    DOCTEST_CHECK(int(state.ships.at(defeated_ship).status) == 5);
    DOCTEST_CHECK(state.players[heir.id].player_defeated[defeated.id] == 35123);
    DOCTEST_CHECK(state.events.records[EVENT_EMPIRE_DESTROYED].status == 1);
    DOCTEST_CHECK(state.events.records[EVENT_EMPIRE_DESTROYED].player == defeated);
    DOCTEST_CHECK(*untouched == *untouched_before);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "colonization reserves and founds in the supplied world without changing live rosters") {
    constexpr game::id_player ai{0}, human{1};
    constexpr game::id_ship colony_ship{90000}, outpost_ship{90001};
    test::s_saved_value saved_first_pop{COLONIZE::first_pop_to_production};
    COLONIZE::first_pop_to_production = 0;
    TECHDATA::buildings[BUILDING_COLONY_BASE].cost = 200;
    COLCALC::minerals_per_mine[MINERAL_RESOURCE_ULTRA_POOR] = 1;

    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    state.player_count = 2;
    state.stardate = 35100; // The reservation rotation starts with slot zero.
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90002;
    state.players[ai.id].objectives = PLAYER_OBJECTIVE_EXPANSIONIST;
    state.players[human.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[human.id].home_planet_id = game::NO_PLANET;
    state.message_capacity[ai.id] = 4;

    const auto settled = game::Create_Star(state, {.x = 120});
    const auto full = game::Create_Star(state, {.x = 180});
    const auto frontier = game::Create_Star(state, {.x = 240});
    DOCTEST_REQUIRE(settled);
    DOCTEST_REQUIRE(full);
    DOCTEST_REQUIRE(frontier);
    const auto add_planet = [&](game::id_star star, int orbit) {
        const auto planet = game::Create_Planet(state, {.star_id = star, .planet_type = PLANET_TYPE_PLANET,
            .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
            .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4, .max_population = 10});
        DOCTEST_REQUIRE(planet);
        state.stars.at(star).orbit_planet_ids[orbit] = *planet;
        return *planet;
    };
    const auto home = add_planet(*settled, 0);
    const auto first_site = add_planet(*settled, 1);
    const auto second_site = add_planet(*settled, 2);
    const auto occupied = add_planet(*full, 0);
    const auto outpost_site = add_planet(*frontier, 0);
    const auto add_base = [&](game::id_planet planet) {
        const auto key = game::Create_Colony(state, {.owner = ai, .planet_id = planet, .n_pops = 1});
        DOCTEST_REQUIRE(key);
        state.planets.at(planet).colony_id = *key;
        state.colonies.at(*key).buildings[BUILDING_COLONY_BASE] = 1;
        return *key;
    };
    const auto used_base = add_base(home);
    const auto redundant_base = add_base(occupied);
    state.players[ai.id].home_planet_id = home;

    ship_slots::Resize(state, 2);
    const auto add_ship = [&](int row, game::id_ship key, game::id_player owner, game::id_star star, int8_t type) {
        s_ship_data ship{};
        ship.id = key;
        ship.owner = factions::From_Player(owner);
        ship.officer_id = game::NO_LEADER;
        ship.position.Set({game::e_ship_location::at_star, star});
        ship.d.ship_type = type;
        ship_slots::Put(state, row, ship);
    };
    add_ship(0, colony_ship, ai, *settled, SHIP_TYPE_COLONY);
    add_ship(1, outpost_ship, human, *frontier, SHIP_TYPE_OUTPOST);

    // Same keys, but no reserved sites yet in the second world.
    auto other_owner = std::make_unique<game::s_game>();
    auto* other = &other_owner->world;
    *other = state;
    const auto other_before = std::make_unique<game::s_game_state>(*other);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_CHECK_FALSE(COLONIZE::Found_From_Ship(*other_owner, outpost_ship, *frontier, outpost_site, human, true));
    DOCTEST_CHECK(*other == *other_before);

    COLONIZE::Allocate_New_Colony_Slots(state);
    DOCTEST_CHECK((state.colony_reservations[ai.id] == std::vector{game::id_colony{72002}, game::id_colony{72004}}));
    DOCTEST_CHECK((state.colony_reservations[human.id] == std::vector{game::id_colony{72003}}));
    DOCTEST_CHECK(state.colonies.at(redundant_base).buildings[BUILDING_COLONY_BASE] == 0);
    DOCTEST_CHECK(state.players[ai.id].bc == 100);
    DOCTEST_REQUIRE(state.message_count[ai.id] == 1);
    const auto notice = state.messages[0].View();
    DOCTEST_CHECK(notice.u.colony.planet_id.get() == occupied);
    DOCTEST_CHECK(notice.u.colony.subtype == MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED);
    DOCTEST_CHECK(notice.u.colony.c.scrap.refund_bc == 100);

    COLONIZE::All_AI_Colonize(*owner);
    DOCTEST_CHECK(state.planets.at(first_site).colony_id == game::id_colony{72002});
    DOCTEST_CHECK(state.planets.at(second_site).colony_id == game::id_colony{72004});
    DOCTEST_CHECK(state.colonies.at(used_base).buildings[BUILDING_COLONY_BASE] == 0);
    DOCTEST_CHECK(int(state.ships.at(colony_ship).status) == 5);
    DOCTEST_CHECK(state.colony_reservations[ai.id].empty());
    DOCTEST_CHECK(state.planets.at(outpost_site).colony_id == game::NO_COLONY);
    DOCTEST_REQUIRE(COLONIZE::Found_From_Ship(*owner, outpost_ship, *frontier, outpost_site, human, true));
    const auto outpost = state.planets.at(outpost_site).colony_id;
    DOCTEST_CHECK(outpost == game::id_colony{72003});
    DOCTEST_CHECK(state.colonies.at(outpost).outpost_flag == 1);
    DOCTEST_CHECK(state.colonies.at(outpost).owner == human);
    DOCTEST_CHECK(int(state.ships.at(outpost_ship).status) == 5);
    DOCTEST_CHECK(state.colony_reservations[human.id].empty());
    DOCTEST_CHECK(*other == *other_before);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "economic settlement posts empire balances before colony decay and production") {
    constexpr game::id_player owner{0};
    test::s_saved_value loss_policy{COLCALC::zero_colony_lost};
    test::s_saved_value multibuild{COLCALC::multibuild};
    COLCALC::zero_colony_lost = 0;
    COLCALC::multibuild = 0;
    TECHDATA::buildings[BUILDING_RESEARCH_LAB].cost = 12;

    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 1;
    state.stardate = 35100;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.message_capacity[owner.id] = 8;
    const auto add_colony = [&](int16_t x, uint8_t population) {
        const auto star = game::Create_Star(state, {.x = x});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .gravity_class = PLANET_GRAVITY_NORMAL_G,
            .climate = PLANET_CLIMATE_TERRAN, .max_population = 10});
        DOCTEST_REQUIRE(planet);
        const auto key = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = population});
        DOCTEST_REQUIRE(key);
        state.planets.at(*planet).colony_id = *key;
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        state.stars.at(*star).has_colony.set(owner);
        auto& colony = state.colonies.at(*key);
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.occupation_policy = 1;
        return std::pair{*key, *planet};
    };
    const auto [rescued, rescue_planet] = add_colony(120, 0);
    const auto [lost, lost_planet] = add_colony(180, 0);
    const auto [productive, home] = add_colony(240, 1);
    state.colonies.at(rescued).buildings[BUILDING_AUTOMATED_FACTORY] = 1;
    auto& active = state.colonies.at(productive);
    active.pop[0] = {.group = 0, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = owner};
    active.production[ECON_INDUSTRY] = 20;
    active.production[ECON_RESEARCH] = 7;
    active.maintenance[ECON_BC] = 3;
    active.maintenance[ECON_FOOD] = 1;
    active.producing[0] = BUILDING_RESEARCH_LAB;
    auto& player = state.players[owner.id];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.home_planet_id = home;
    player.bc = 30;
    player.surplus_bc = -3;
    player.research_accumulated = 5;
    player.settlers_freighted = 1;
    player.settlers[0] = {.source_colony = productive, .destination = rescue_planet, .eta = 1,
        .profession = POP::PROF_WORKER};

    auto forced_loss_owner = std::make_unique<game::s_game>();
    auto* forced_loss = &forced_loss_owner->world;
    *forced_loss = state;
    const auto forced_loss_before = std::make_unique<game::s_game_state>(*forced_loss);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    auto ai = std::make_unique<AIDATA::s_state>();
    const game::s_tech_grant_context tech_grant{};
    COLCALC::Apply_All_Player_Changes(*game_owner, &tech_grant);
    DOCTEST_CHECK(player.bc == 27);
    DOCTEST_CHECK(player.research_accumulated == 12);
    DOCTEST_CHECK(state.report_progress.something_interesting_happened[owner.id] == 1);
    DOCTEST_REQUIRE(state.message_count[owner.id] == 1);
    const auto financial = state.messages[0].View();
    DOCTEST_CHECK(financial.msg_type == MSG_TYPE_FINANCIAL);
    DOCTEST_CHECK(int(financial.u.financial.treasury_bc) == 27);
    DOCTEST_CHECK(int(financial.u.financial.surplus_bc) == -3);

    COLCALC::Apply_All_Colony_Changes(*game_owner, *ai);
    DOCTEST_REQUIRE(state.colonies.contains(rescued));
    DOCTEST_CHECK(state.colonies.at(rescued).buildings[BUILDING_AUTOMATED_FACTORY] == 0);
    DOCTEST_CHECK(state.colonies.at(rescued).n_pops == 0);
    DOCTEST_CHECK(!state.colonies.contains(lost));
    DOCTEST_CHECK(state.planets.at(lost_planet).colony_id == game::NO_COLONY);
    DOCTEST_CHECK(active.buildings[BUILDING_RESEARCH_LAB] == 1);
    DOCTEST_CHECK(int(active.production_spent) == 8);
    DOCTEST_CHECK(state.random_seed == 12345u); // One decay roll for the remaining building.
    DOCTEST_REQUIRE(state.message_count[owner.id] == 3);
    const auto loss = state.messages[1].View();
    DOCTEST_CHECK(loss.msg_type == MSG_TYPE_LOST_COLONY);
    DOCTEST_CHECK(loss.u.lost_colony.planet_id.get() == lost_planet);
    DOCTEST_CHECK(int(loss.u.lost_colony.reason) == 3);
    const auto build = state.messages[2].View();
    DOCTEST_CHECK(build.u.colony.planet_id.get() == home);
    DOCTEST_CHECK(build.u.colony.subtype == MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED);

    SETTLER::Move_Settlers(state);
    DOCTEST_CHECK(state.colonies.at(rescued).n_pops == 1);
    DOCTEST_CHECK(player.settlers_freighted == 0);
    DOCTEST_REQUIRE(state.message_count[owner.id] == 4);
    DOCTEST_CHECK(state.messages[3].View().u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED);
    DOCTEST_CHECK(*forced_loss == *forced_loss_before);

    COLCALC::zero_colony_lost = 1;
    COLCALC::Apply_All_Colony_Changes(*forced_loss_owner, *ai);
    DOCTEST_CHECK(!forced_loss->colonies.contains(rescued));
    DOCTEST_CHECK(forced_loss->planets.at(rescue_planet).colony_id == game::NO_COLONY);
    DOCTEST_CHECK(forced_loss->players[owner.id].settlers_freighted == 1); // Transit still runs later.
    DOCTEST_CHECK(forced_loss->random_seed == 12345u);
    DOCTEST_CHECK(state.colonies.at(rescued).n_pops == 1);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "rebellion resolves combat and transfers the colony only in the supplied world") {
    constexpr game::id_player old_owner{0}, rebel{1};
    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    state.player_count = 2;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.random_seed = 187; // One eligible faction, then a successful chance roll of 3.
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.first_message[rebel.id] = 4;
    state.message_capacity[old_owner.id] = state.message_capacity[rebel.id] = 4;
    state.players[old_owner.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[rebel.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[rebel.id].home_planet_id = game::NO_PLANET;
    state.players[rebel.id].traits[TRAIT_GROUND_COMBAT_BONUS] = 120;

    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
        .climate = PLANET_CLIMATE_TERRAN, .max_population = 10});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = old_owner, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    state.stars.at(*star).has_colony.set(old_owner);
    state.players[old_owner.id].home_planet_id = *planet;
    auto& settlement = state.colonies.at(*colony);
    settlement.pop[0] = {.group = 0, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = old_owner};
    settlement.pop[1] = {.group = 1, .profession = POP::PROF_WORKER, .assigned = true, .conquered = true, .original_owner = rebel};
    settlement.occupation_policy = 3;
    settlement.military[0] = 1;
    settlement.buildings[BUILDING_CAPITOL] = 1;
    settlement.buildings[BUILDING_MARINE_BARRACKS] = 1;
    std::ranges::fill(settlement.producing, COLONY_PRODUCTION_NONE);
    settlement.producing[0] = BUILDING_RESEARCH_LAB;
    settlement.production_spent = 10;

    auto defended_owner = std::make_unique<game::s_game>();
    auto* defended = &defended_owner->world;
    *defended = state;
    defended->players[rebel.id].traits[TRAIT_GROUND_COMBAT_BONUS] = -120;
    const auto defended_before = std::make_unique<game::s_game_state>(*defended);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    invasion::Check_All_Rebellions(*owner);
    DOCTEST_CHECK(settlement.owner == rebel);
    DOCTEST_CHECK(state.stars.at(*star).has_colony.test(rebel));
    DOCTEST_CHECK(!state.stars.at(*star).has_colony.test(old_owner));
    DOCTEST_CHECK(settlement.just_produced == COLONY_PRODUCTION_JUST_LIBERATED);
    DOCTEST_CHECK(settlement.military[0] == 1);
    DOCTEST_CHECK(settlement.buildings[BUILDING_CAPITOL] == 0);
    DOCTEST_CHECK(settlement.buildings[BUILDING_MARINE_BARRACKS] == 0);
    DOCTEST_CHECK(settlement.producing[0] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(int(settlement.production_spent) == 0);
    DOCTEST_CHECK(state.players[old_owner.id].home_planet_id == game::NO_PLANET);
    DOCTEST_CHECK(state.players[rebel.id].home_planet_id == *planet);
    DOCTEST_CHECK(state.players[old_owner.id].colony_war_losses[rebel.id] == 12);
    DOCTEST_CHECK(state.players[rebel.id].captured_population == 2);
    // The winning world consumes two additional draws for its resident shuffle.
    DOCTEST_CHECK(state.random_seed == 2661353378u);

    const auto check_notices = [&](const game::s_game_state& result, int lost) {
        for (const auto player : {old_owner, rebel}) {
            DOCTEST_REQUIRE(result.message_count[player.id] == 1);
            const auto notice = result.messages[result.first_message[player.id]].View();
            DOCTEST_CHECK(notice.msg_type == MSG_TYPE_COLONY);
            DOCTEST_CHECK(notice.u.colony.planet_id.get() == *planet);
            DOCTEST_CHECK(notice.u.colony.subtype == MSG_COLONY_SUBTYPE_REBELLION);
            DOCTEST_CHECK(notice.u.colony.c.rebels.owner_player.get() == rebel);
            DOCTEST_CHECK(int(notice.u.colony.c.rebels.rebels) == 1);
            DOCTEST_CHECK(int(notice.u.colony.c.rebels.lost) == lost);
        }
    };
    check_notices(state, 0);
    DOCTEST_CHECK(*defended == *defended_before);

    invasion::Check_All_Rebellions(*defended_owner);
    check_notices(*defended, 1);
    DOCTEST_CHECK(defended->colonies.at(*colony) == defended_before->colonies.at(*colony));
    DOCTEST_CHECK(defended->random_seed == 746216324u);
    DOCTEST_CHECK(settlement.owner == rebel);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "ground invasion forecasts and resolves transport losses and capture in the supplied world") {
    constexpr game::id_player attacker{0}, defender{1};
    constexpr game::id_ship lead{90000}, landing{90001};
    constexpr int16_t lab_tech = TECH_APP_JUMP_GATE, resident_tech = TECH_APP_STAR_GATE;
    test::s_saved_value capture{invasion::settings};
    test::s_saved_value capacity{COLCALC::population_capacity};
    test::s_saved_array applications{TECHDATA::technology_applications};
    invasion::settings.technology_chance.building_player = 1000;
    invasion::settings.technology_chance.population_player = 2000;
    COLCALC::population_capacity.size[PLANET_SIZE_MEDIUM] = 12;
    std::ranges::fill(COLCALC::population_capacity.climate, 100);
    TECHDATA::buildings[BUILDING_RESEARCH_LAB].tech_app = lab_tech;
    TECHDATA::technology_applications[lab_tech].tech_field_id = TECH_FIELD_PHYSICS;
    TECHDATA::technology_applications[resident_tech].tech_field_id = TECH_FIELD_PHYSICS;

    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 2;
    state.stardate = 35100;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90002;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G, .climate = PLANET_CLIMATE_TERRAN});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = defender, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    state.stars.at(*star).has_colony.set(defender);
    state.players[attacker.id].home_planet_id = game::NO_PLANET;
    state.players[defender.id].home_planet_id = *planet;
    state.players[attacker.id].objectives = state.players[defender.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[attacker.id].traits[TRAIT_GROUND_COMBAT_BONUS] = 120;
    state.players[defender.id].traits[TRAIT_GROUND_COMBAT_BONUS] = -120;
    state.players[defender.id].tech_applications[resident_tech] = TECH_RESEARCH_STATUS_RESEARCHED;

    auto& target = state.colonies.at(*colony);
    std::ranges::fill(target.producing, COLONY_PRODUCTION_NONE);
    target.producing[0] = BUILDING_AUTOMATED_FACTORY;
    target.production_spent = 10;
    target.buildings[BUILDING_RESEARCH_LAB] = 1;
    target.buildings[BUILDING_MARINE_BARRACKS] = 1;
    target.military[0] = 1;
    const s_colony_pop resident{.group = 1, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = defender};
    target.pop[0] = target.pop[1] = resident;

    ship_slots::Resize(state, 2);
    const game::id_ship fleet[]{lead, landing};
    for (size_t slot = 0; slot < std::size(fleet); ++slot) {
        s_ship_data ship{};
        ship.id = fleet[slot];
        ship.owner = factions::From_Player(attacker);
        ship.officer_id = game::NO_LEADER;
        ship.d.ship_type = SHIP_TYPE_TRANSPORT;
        ship.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Put(state, slot, ship);
    }
    auto forecast = std::make_unique<game::s_game_state>(state);
    auto repelled_owner = std::make_unique<game::s_game>();
    auto* repelled = &repelled_owner->world;
    *repelled = state;
    repelled->players[attacker.id].traits[TRAIT_GROUND_COMBAT_BONUS] = -120;
    repelled->players[defender.id].traits[TRAIT_GROUND_COMBAT_BONUS] = 120;
    const auto repelled_before = std::make_unique<game::s_game_state>(*repelled);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const game::s_tech_grant_context context{};

    DOCTEST_CHECK_FALSE(aibomb::AI_Invasion_Will_Succeed(*forecast, attacker, {}, *colony, 0));
    DOCTEST_CHECK(forecast->random_seed == 0);
    DOCTEST_CHECK(aibomb::AI_Invasion_Will_Succeed(*forecast, attacker, {}, *colony, 1));
    DOCTEST_CHECK(forecast->random_seed == 639546082u); // Seven wins, two rolls each.
    forecast->random_seed = 0;
    DOCTEST_CHECK(*forecast == state);

    s_battle_results_info victory{};
    DOCTEST_REQUIRE(invasion::Invade(*game_owner, attacker, fleet, *colony, victory, &context));
    DOCTEST_CHECK(int(victory.attacker_invasion.unit_counts[UNIT_MARINES]) == 8);
    DOCTEST_CHECK(int(victory.ground_defense_strength) == 0);
    DOCTEST_CHECK(target.owner == attacker);
    DOCTEST_CHECK(target.pop[0].conquered);
    DOCTEST_CHECK(target.buildings[BUILDING_MARINE_BARRACKS] == 0);
    DOCTEST_CHECK(target.producing[0] == COLONY_PRODUCTION_NONE);
    DOCTEST_CHECK(int(target.military[0]) == 4);
    DOCTEST_CHECK(state.ships.at(lead).status == 0);
    DOCTEST_CHECK(state.ships.at(landing).status == 5);
    DOCTEST_CHECK(state.players[defender.id].home_planet_id == game::NO_PLANET);
    DOCTEST_CHECK(state.players[attacker.id].home_planet_id == *planet);
    DOCTEST_CHECK(state.players[defender.id].colony_war_losses[attacker.id] == 12);
    DOCTEST_REQUIRE(int(victory.captured_tech_id) == 2);
    DOCTEST_CHECK(int(victory.captured_techs_data[0]) == lab_tech);
    DOCTEST_CHECK(int(victory.captured_techs_data[1]) == resident_tech);
    DOCTEST_CHECK(state.players[attacker.id].tech_applications[lab_tech] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(state.players[attacker.id].tech_applications[resident_tech] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(state.random_seed == 3441282840u);
    DOCTEST_CHECK(*repelled == *repelled_before);

    s_battle_results_info defeat{};
    DOCTEST_REQUIRE(invasion::Invade(*repelled_owner, attacker, fleet, *colony, defeat, &context));
    DOCTEST_CHECK(repelled->colonies.at(*colony) == repelled_before->colonies.at(*colony));
    DOCTEST_CHECK(repelled->ships.at(lead).status == 5);
    DOCTEST_CHECK(repelled->ships.at(landing).status == 5);
    DOCTEST_CHECK(int(defeat.captured_tech_id) == 0);
    DOCTEST_CHECK(repelled->random_seed == 1695770928u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "tech grant guards leave state unchanged for invalid identifiers") {
    const s_player before = players[0];
    COLCALC::Player_Gets_Tech_App(game::current_game, &players[0], -1, MOX::Tech_Grant_Context());
    COLCALC::Player_Gets_Tech_App(game::current_game, &players[0], TECH_APP_COUNT, MOX::Tech_Grant_Context());
    COLCALC::Player_Gets_Tech_App(game::current_game, nullptr, 0, MOX::Tech_Grant_Context());
    const int invalid_fields[] = {-1, TECH_FIELD_COUNT};
    for (int field : invalid_fields) {
        COLCALC::Ensure_Uncreative_Field_OK(game::current_state, &players[0], field, {});
        COLCALC::Advance_Player_Field(&players[0], field, false);
        COLCALC::Give_Player_Field(game::current_game, &players[0], field, 0, MOX::Tech_Grant_Context());
    }
    COLCALC::Ensure_Uncreative_Field_OK(game::current_state, nullptr, 0, {});
    COLCALC::Advance_Player_Field(nullptr, 0, false);
    COLCALC::Give_Player_Field(game::current_game, nullptr, 0, 0, MOX::Tech_Grant_Context());
    DOCTEST_CHECK(memcmp(&before, &players[0], sizeof(before)) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "research completion, technology finds, and design rebuilds stay in the supplied world") {
    test::s_saved_value fixed_cost{COLCALC::fixed_research_cost};
    test::s_saved_value keep_breakthrough{COLCALC::keep_research_on_breakthrough};
    test::s_saved_value keep_find{COLCALC::keep_research_on_finds};
    test::s_saved_value rebuild{DESIGN::rebuild_ship_designs_after_field[TECH_FIELD_COLD_FUSION]};
    test::s_saved_value combat_position{MOX::cur_combat_x};
    COLCALC::fixed_research_cost = 0;
    COLCALC::keep_research_on_breakthrough = 1;
    COLCALC::keep_research_on_finds = 1;
    DESIGN::rebuild_ship_designs_after_field[TECH_FIELD_COLD_FUSION] = true;
    MOX::cur_combat_x = 42;

    char hull_name[] = "Test hull";
    for (auto& hull : TECHDATA::hull_data) hull.name = hull_name;
    constexpr int field = TECH_FIELD_COLD_FUSION;
    constexpr int next_field = 75;
    constexpr int find_field = 40;
    TECHDATA::technology_fields[field].tech[0] = TECH_APP_CONFEDERATION;
    TECHDATA::technology_fields[field].cost = 100;
    TECHDATA::technology_fields[field].next_field_id = next_field;
    TECHDATA::technology_applications[TECH_APP_CONFEDERATION].tech_field_id = field;
    auto& found = TECHDATA::technology_fields[find_field];
    found.tech[0] = TECH_APP_IMPERIUM;
    found.tech[1] = TECH_APP_FEDERATION;
    found.tech[2] = TECH_APP_GALACTIC_UNIFICATION;
    found.next_field_id = next_field;
    for (const auto app : {TECH_APP_IMPERIUM, TECH_APP_FEDERATION, TECH_APP_GALACTIC_UNIFICATION}) {
        TECHDATA::technology_applications[app].tech_field_id = find_field;
        TECHDATA::technology_applications[app].in_strategic = 1;
    }

    constexpr game::id_player researcher{1};
    auto first_owner = std::make_unique<game::s_game>();
    auto* first = &first_owner->world;
    *first = game::current_state;
    first->player_count = 2;
    first->random_seed = 0;
    first->stardate = 35121;
    first->rules.strategic_combat_flag = 1;
    first->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    first->rules.xenons_exist = 1;
    auto& player = first->players[researcher.id];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.current_research_field = field;
    player.current_research_application = TECH_APP_CONFEDERATION;
    player.tech_fields[field] = 2;
    player.tech_applications[TECH_APP_CONFEDERATION] = TECH_RESEARCH_STATUS_AVAILABLE;
    player.research_accumulated = 250;
    player.research_produced = 25;
    auto second_owner = std::make_unique<game::s_game>();
    auto* second = &second_owner->world;
    *second = *first;
    second->random_seed = 1;
    second->stardate = 35222;
    auto& discoverer = second->players[researcher.id];
    discoverer.traits[TRAIT_UNCREATIVE] = 1;
    discoverer.tech_fields[find_field] = 2;
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    COLCALC::Check_For_Research_Breakthrough(*first_owner, &player, {});

    DOCTEST_CHECK(first->random_seed == 12345u);
    DOCTEST_CHECK(int(player.research_breakthrough) == 1);
    DOCTEST_CHECK(player.research_accumulated == 75);
    DOCTEST_CHECK(int(player.tech_fields[field]) == 3);
    DOCTEST_CHECK(int(player.tech_fields[next_field]) == 2);
    DOCTEST_CHECK(player.tech_applications[TECH_APP_CONFEDERATION] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(int(player.traits[TRAIT_CURRENT_GOVERNMENT]) == GOVERNMENT_CONFEDERATION);
    for (int i = 0; i < SHIP_SIZE_COUNT; ++i) {
        const auto& design = player.ship_designs[i];
        DOCTEST_CHECK(int(design.date_of_design) == first->stardate);
        DOCTEST_CHECK(design.previous_owner == factions::From_Player(researcher));
    }
    DOCTEST_CHECK(*second == *second_before);
    const auto first_after = std::make_unique<game::s_game_state>(*first);

    COLCALC::Player_Gets_Tech_App(*second_owner, &discoverer, TECH_APP_IMPERIUM, {});

    DOCTEST_CHECK(second->random_seed == 2524885223u);
    DOCTEST_CHECK(discoverer.tech_applications[TECH_APP_IMPERIUM] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(discoverer.tech_applications[TECH_APP_FEDERATION] == TECH_RESEARCH_STATUS_AVAILABLE);
    DOCTEST_CHECK(discoverer.tech_applications[TECH_APP_GALACTIC_UNIFICATION] == TECH_RESEARCH_STATUS_UNAVAILABLE);
    DOCTEST_CHECK(int(discoverer.tech_fields[find_field]) == 2);
    DOCTEST_CHECK(discoverer.research_accumulated == 250);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(MOX::cur_combat_x == 42);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "Phase Shifter grants do not require a technology field") {
    namespace fs = std::filesystem;
    test::s_saved_value saved_data{MOX::global_data_seg};
    const fs::path root = fs::temp_directory_path() /
        ("orion-tech-grant-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root / "SHIPNAME.LBX");
    MOX::global_data_seg = allocate::Allocate_Space(0x2800 + MAX_SHIPS - ORIGINAL_MAX_SHIPS);
    struct Cleanup {
        fs::path root;
        ~Cleanup() {
            vfs::Shutdown();
            free(reinterpret_cast<allocate::s_alloc_header*>(MOX::global_data_seg) - 1);
            std::error_code error;
            fs::remove_all(root, error);
        }
    } cleanup{root};
    {
        const uint16_t count = 64;
        const uint16_t width = sizeof(MOX::design->name);
        const std::string names(count * width, '\0');
        std::ofstream file(root / "SHIPNAME.LBX" / "000", std::ios::binary);
        file.write(reinterpret_cast<const char*>(&count), sizeof(count));
        file.write(reinterpret_cast<const char*>(&width), sizeof(width));
        file.write(names.data(), names.size());
        DOCTEST_REQUIRE(file.good());
    }
    DOCTEST_REQUIRE(vfs::Init(root.string().c_str()));
    for (auto& hull : TECHDATA::hull_data) hull.size = 100;
    TECHDATA::technology_applications[TECH_APP_PHASE_SHIFTER].tech_field_id = TECH_FIELD_INVALID;
    players[0].current_research_application = TECH_APP_PHASE_SHIFTER;
    players[0].current_research_field = -1;
    COLCALC::Player_Gets_Tech_App(game::current_game, &players[0], TECH_APP_PHASE_SHIFTER, MOX::Tech_Grant_Context());
    DOCTEST_CHECK(players[0].tech_applications[TECH_APP_PHASE_SHIFTER] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(players[0].got_new_app == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "government economy bonuses apply generically to every government") {
    COLCALC::s_government_bonus saved_bonuses[GOVERNMENT_COUNT];
    memcpy(saved_bonuses, COLCALC::government_bonuses, sizeof(saved_bonuses));

    for (int government = 0; government < GOVERNMENT_COUNT; ++government) {
        TEST_GOVERNMENT_BONUS::Reset_();
        s_colony* colony = &test_colonies::Record(0);
        colony->n_pops = 1;
        colony->pop[0] = SERIAL::Decode_Colony_Pop(0x200);

        game::current_state.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = (int8_t)government;
        COLCALC::government_bonuses[government] = {
            { 0, 1 }, 5, 20, 15, 10,
        };

        s_colony_job_production breakdown = {};
        DOCTEST_CHECK(COLCALC::Colony_Job_Production(game::current_state,
            colony, ECON_FOOD, &breakdown) == 2);
        DOCTEST_CHECK((breakdown.govt_bonus == 30));

        colony->pop[0] = SERIAL::Decode_Colony_Pop(0x280);
        DOCTEST_CHECK(COLCALC::Colony_Job_Production(game::current_state,
            colony, ECON_INDUSTRY, &breakdown) == 2);
        DOCTEST_CHECK((breakdown.govt_bonus == 10));

        colony->pop[0] = SERIAL::Decode_Colony_Pop(0x300);
        DOCTEST_CHECK(COLCALC::Colony_Job_Production(game::current_state,
            colony, ECON_RESEARCH, &breakdown) == 4);
        DOCTEST_CHECK((breakdown.govt_bonus == 15));

        colony->pop[0] = {};
        COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
        DOCTEST_CHECK((colony->production[ECON_BC] == 2));
    }

    memcpy(COLCALC::government_bonuses, saved_bonuses, sizeof(saved_bonuses));
    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "Android morale policy applies to the selected jobs") {
    struct s_policy {
        uint8_t value;
        bool applies[3];
    };
    const s_policy policies[] = {
        {COLCALC::ANDROID_MORALE_WORKERS_ONLY, {false, true, false}},
        {COLCALC::ANDROID_MORALE_FARMERS_ONLY, {true, false, false}},
        {COLCALC::ANDROID_MORALE_SCIENTISTS_ONLY, {false, false, true}},
        {COLCALC::ANDROID_MORALE_FARMERS_AND_WORKERS, {true, true, false}},
        {COLCALC::ANDROID_MORALE_WORKERS_AND_SCIENTISTS, {false, true, true}},
        {COLCALC::ANDROID_MORALE_FARMERS_AND_SCIENTISTS, {true, false, true}},
        {COLCALC::ANDROID_MORALE_ALL_DROIDS, {true, true, true}},
        {COLCALC::ANDROID_MORALE_NONE, {false, false, false}},
    };
    const int16_t jobs[] = {ECON_FOOD, ECON_INDUSTRY, ECON_RESEARCH};

    for (const s_policy& policy : policies) {
        for (int index = 0; index < 3; ++index) {
            TEST_GOVERNMENT_BONUS::Reset_();
            s_colony* colony = &test_colonies::Record(0);
            colony->n_pops = 1;
            colony->morale = 10;
            colony->pop[0] = SERIAL::Decode_Colony_Pop(0x200u | (static_cast<uint32_t>(jobs[index]) << 7) | 8u);
            game::current_state.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_FEUDAL;
            COLCALC::android_morale = COLCALC::ANDROID_MORALE_ALL_DROIDS;

            s_colony_job_production all_droids = {};
            COLCALC::Colony_Job_Production(game::current_state, colony, jobs[index], &all_droids);
            DOCTEST_REQUIRE((all_droids.morale_bonus != 0));

            COLCALC::android_morale = policy.value;
            s_colony_job_production configured = {};
            COLCALC::Colony_Job_Production(game::current_state, colony, jobs[index], &configured);
            DOCTEST_CHECK((configured.morale_bonus ==
                (policy.applies[index] ? all_droids.morale_bonus : 0)));

            game::current_state.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
            s_colony_job_production unification = {};
            COLCALC::Colony_Job_Production(game::current_state, colony, jobs[index], &unification);
            DOCTEST_CHECK((unification.morale_bonus == 0));
        }
    }

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured planet special BC bonuses feed colony income") {
    TEST_GOVERNMENT_BONUS::Reset_();

    s_colony* colony = &test_colonies::Record(0);
    colony->n_pops = 5;
    COLCALC::planet_bc_bonus = {7, 13};

    test_planets::Record(0).planet_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 12));

    colony->buildings[BUILDING_SPACEPORT] = 1;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 18));

    colony->buildings[BUILDING_SPACEPORT] = 0;
    test_planets::Record(0).planet_special = SYSTEM_SPECIAL_GEM_DEPOSITS;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 18));

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured Trade Goods ratios apply by Fantastic Traders trait") {
    TEST_GOVERNMENT_BONUS::Reset_();

    s_colony* colony = &test_colonies::Record(0);
    colony->n_pops = 1;
    colony->producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
    colony->production[ECON_INDUSTRY] = 9;

    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 6));

    game::current_state.players[0].traits[TRAIT_FANTASTIC_TRADERS] = 1;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 10));

    COLCALC::trade_goods_ratio = {40, 175};
    game::current_state.players[0].traits[TRAIT_FANTASTIC_TRADERS] = 0;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 5));

    game::current_state.players[0].traits[TRAIT_FANTASTIC_TRADERS] = 1;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 17));

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured colony BC bonuses apply independently") {
    TEST_GOVERNMENT_BONUS::Reset_();
    const COLCALC::s_bc_bonus saved_bonus = COLCALC::bc_bonus;

    s_colony* colony = &test_colonies::Record(0);
    colony->n_pops = 5;
    COLCALC::bc_bonus = {75, 125, 50};

    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 5));

    colony->buildings[BUILDING_SPACEPORT] = 1;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 8));

    colony->buildings[BUILDING_SPACEPORT] = 0;
    colony->buildings[BUILDING_STOCK_EXCHANGE] = 1;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 11));

    colony->buildings[BUILDING_STOCK_EXCHANGE] = 0;
    game::current_state.players[0].tech_applications[TECH_APP_GALACTIC_CURRENCY_EXCHANGE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    COLCALC::Colony_BC_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_BC] == 7));

    COLCALC::bc_bonus = saved_bonus;
    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured research bonuses drive production and predictions") {
    TEST_GOVERNMENT_BONUS::Reset_();

    COLCALC::research_colony_bonus = {41, 43, 47, 53};
    COLCALC::research_scientist_bonus = {
        7, 11, 13, 17, 19, 23, 29, 31, 37,
    };

    s_colony* colony = &test_colonies::Record(0);
    s_planet_data* planet = &test_planets::Record(0);
    colony->n_pops = 1;
    colony->buildings[BUILDING_ASTRO_UNIVERSITY] = 1;
    colony->buildings[BUILDING_SUPERCOMPUTER] = 1;
    colony->buildings[BUILDING_GALACTIC_CYBERNET] = 1;
    colony->buildings[BUILDING_RESEARCH_LAB] = 1;
    planet->planet_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;

    s_colony_job_production breakdown = {};
    DOCTEST_CHECK(COLCALC::Colony_Research_Per_Scientist(game::current_state,
        colony, &breakdown) == 106);
    DOCTEST_CHECK(breakdown.base_prod == 7);
    DOCTEST_CHECK((breakdown.artifacts_bonus == 11));
    DOCTEST_CHECK((breakdown.buildings_prod[BUILDING_ASTRO_UNIVERSITY] == 29));
    DOCTEST_CHECK((breakdown.buildings_prod[BUILDING_SUPERCOMPUTER] == 19));
    DOCTEST_CHECK(breakdown.buildings_prod[BUILDING_GALACTIC_CYBERNET] == 23);
    DOCTEST_CHECK(breakdown.buildings_prod[BUILDING_RESEARCH_LAB] == 17);

    planet->planet_special = SYSTEM_SPECIAL_ORION_STAR;
    DOCTEST_CHECK(COLCALC::Colony_Research_Per_Scientist(game::current_state,
        colony, nullptr) == 108);

    memset(colony->buildings, 0, sizeof(colony->buildings));
    planet->planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
    colony->research_per_scientist = 7;
    game::current_state.players[0].tech_applications[TECH_APP_HEIGHTENED_INTELLIGENCE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(COLCALC::Colony_Empire_Base_Research_Produced(
        game::current_state, colony, game::id_player{0}, 0, nullptr) == 44);
    DOCTEST_CHECK(COLCALC::Colony_Empire_Base_Research_Produced(
        game::current_state, colony, game::id_player{0}, 8, nullptr) == 38);

    s_potential_colony_info info = {};
    planet->planet_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
    COLCALC::Compute_Potential_Colony_Info(&game::current_state.players[0], planet, &info);
    DOCTEST_CHECK(info.research == 55);
    planet->planet_special = SYSTEM_SPECIAL_ORION_STAR;
    COLCALC::Compute_Potential_Colony_Info(&game::current_state.players[0], planet, &info);
    DOCTEST_CHECK(info.research == 57);

    game::current_state.players[0].tech_applications[TECH_APP_HEIGHTENED_INTELLIGENCE] = 0;
    colony->pop[0] = {};
    colony->buildings[BUILDING_RESEARCH_LAB] = 1;
    colony->buildings[BUILDING_SUPERCOMPUTER] = 1;
    colony->buildings[BUILDING_GALACTIC_CYBERNET] = 1;
    colony->buildings[BUILDING_AUTOLAB] = 1;
    COLCALC::Colony_Research_Production(game::current_state, game::id_colony{0}, colony, nullptr);
    DOCTEST_CHECK((colony->production[ECON_RESEARCH] == 184));

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "hyper-advanced research costs use the configured increment") {
    const uint16_t saved_increment = COLCALC::hyper_advanced_cost_increment;
    const uint32_t saved_base_cost =
        TECHDATA::technology_fields[TECH_FIELD_BIOLOGY].cost;
    COLCALC::hyper_advanced_cost_increment = 12000;
    TECHDATA::technology_fields[TECH_FIELD_BIOLOGY].cost = 25000;

    s_player player = {};
    player.hyper_advanced_tech[0] = 2;
    DOCTEST_CHECK(COLCALC::Player_Research_Cost(
                      &player, TECH_FIELD_BIOLOGY) == 49000);

    COLCALC::Compute_Player_Total_Known_Tech_Cost(&player);
    DOCTEST_CHECK((player.total_known_tech_cost == 37000));

    COLCALC::hyper_advanced_cost_increment = saved_increment;
    TECHDATA::technology_fields[TECH_FIELD_BIOLOGY].cost = saved_base_cost;
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "research projection counts a first-turn breakthrough once") {
    const int field = TECH_FIELD_CHEMISTRY;
    const uint32_t saved_cost = TECHDATA::technology_fields[field].cost;
    TECHDATA::technology_fields[field].cost = 100;

    s_player player = {};
    player.current_research_field = (int8_t)field;
    player.tech_fields[field] = 2;
    player.research_accumulated = 100;
    player.research_produced = 100;

    s_player saved_player;
    memcpy(&saved_player, &player, sizeof(player));

    DOCTEST_CHECK(
        COLCALC::Player_N_Turns_Until_Research_Complete(&player) == 1);
    DOCTEST_CHECK(memcmp(&player, &saved_player, sizeof(player)) == 0);

    TECHDATA::technology_fields[field].cost = saved_cost;
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "breakthrough chance uses widened arithmetic") {
    DOCTEST_CHECK(COLCALC::Chance_For_Research_Breakthrough_Aux(
        INT32_MAX, 1, 1) == 100);
    DOCTEST_CHECK(COLCALC::Chance_For_Research_Breakthrough_Aux(
        (int64_t)INT32_MAX + 1, 1, INT32_MAX) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured pollution reductions preserve order and upward rounding") {
    struct s_pollution_case {
        uint8_t exempt_production;
        uint8_t nano_coefficient;
        uint16_t processor_ratio;
        uint16_t renewer_ratio;
        bool has_nano_disassemblers;
        bool has_pollution_processor;
        bool has_atmospheric_renewer;
        int16_t expected_pollution;
    };

    const s_pollution_case cases[] = {
        {2, 2, 50, 25, false, false, false, 9},
        {6, 2, 50, 25, false, false, false, 7},
        {6, 3, 50, 25, true, false, false, 1},
        {2, 2, 40, 25, false, true, false, 3},
        {2, 2, 50, 30, false, false, true, 2},
        {2, 2, 40, 30, false, true, true, 1},
    };

    for (const s_pollution_case& test_case : cases) {
        TEST_GOVERNMENT_BONUS::Reset_();

        s_colony* colony = &test_colonies::Record(0);
        colony->n_pops = 1;
        colony->pop[0] = SERIAL::Decode_Colony_Pop(0x280);
        colony->industry_per_worker = 20;
        colony->buildings[BUILDING_POLLUTION_PROCESSOR] =
            test_case.has_pollution_processor;
        colony->buildings[BUILDING_ATMOSPHERE_RENEWER] =
            test_case.has_atmospheric_renewer;

        if (test_case.has_nano_disassemblers) {
            game::current_state.players[0].tech_applications[TECH_APP_NANO_DISASSEMBLERS] =
                TECH_RESEARCH_STATUS_RESEARCHED;
        }

        COLCALC::planet_no_pollution_prod[0] = test_case.exempt_production;
        COLCALC::nano_disassemblers_coeff = test_case.nano_coefficient;
        COLCALC::pollution_processor_ratio = test_case.processor_ratio;
        COLCALC::atmospheric_renewer_ratio = test_case.renewer_ratio;

        COLCALC::Colony_Industry_Production(game::current_state, game::id_colony{0}, colony, nullptr);

        DOCTEST_CHECK(colony->pollution == test_case.expected_pollution);
        DOCTEST_CHECK((
            colony->production[ECON_INDUSTRY] ==
            20 - test_case.expected_pollution));
    }

    COLCALC::planet_no_pollution_prod[0] = 2;
    COLCALC::nano_disassemblers_coeff = 2;
    COLCALC::pollution_processor_ratio = 50;
    COLCALC::atmospheric_renewer_ratio = 25;
    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "high Pollution Processor ratios preserve wide arithmetic") {
    struct s_ratio_case {
        uint16_t ratio;
        int16_t expected_pollution;
        int16_t expected_industry;
    };
    const s_ratio_case cases[] = {
        {0, 0, 1},
        {32767, 164, -163},
        {32768, 164, -163},
        {65535, 328, -327},
    };

    for (const s_ratio_case& test_case : cases) {
        TEST_GOVERNMENT_BONUS::Reset_();

        s_colony* colony = &test_colonies::Record(0);
        colony->n_pops = 1;
        colony->pop[0] = SERIAL::Decode_Colony_Pop(0x280);
        colony->industry_per_worker = 1;
        colony->buildings[BUILDING_POLLUTION_PROCESSOR] = 1;
        COLCALC::planet_no_pollution_prod[0] = 0;
        COLCALC::pollution_processor_ratio = test_case.ratio;

        COLCALC::Colony_Industry_Production(game::current_state, game::id_colony{0}, colony, nullptr);

        DOCTEST_CHECK(colony->pollution == test_case.expected_pollution);
        DOCTEST_CHECK((
            colony->production[ECON_INDUSTRY] == test_case.expected_industry));
    }

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured worker production stays consistent across calculations") {
    TEST_GOVERNMENT_BONUS::Reset_();
    uint8_t saved_worker_base[8];
    memcpy(saved_worker_base, COLCALC::minerals_per_mine,
           sizeof(saved_worker_base));
    const COLCALC::s_production_worker_bonus saved_worker_bonus =
        COLCALC::production_worker_bonus;

    COLCALC::minerals_per_mine[MINERAL_RESOURCE_ULTRA_POOR] = 4;
    COLCALC::production_worker_bonus = {2, 3, 4, 5, 1, 7, 5};

    s_colony* colony = &test_colonies::Record(0);
    colony->buildings[BUILDING_ASTRO_UNIVERSITY] = 1;
    colony->buildings[BUILDING_AUTOMATED_FACTORY] = 1;
    colony->buildings[BUILDING_ROBO_MINER_PLANT] = 1;
    colony->buildings[BUILDING_DEEP_CORE_MINE] = 1;
    game::current_state.players[0].tech_applications[TECH_APP_MICROLITE_CONSTRUCTION] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    s_colony_job_production breakdown = {};
    DOCTEST_CHECK(COLCALC::Colony_Industry_Per_Worker(game::current_state,
        colony, game::id_player{0}, &breakdown) == 19);
    DOCTEST_CHECK(breakdown.base_prod == 4);
    DOCTEST_CHECK(
        breakdown.buildings_prod[BUILDING_ASTRO_UNIVERSITY] == 1);
    DOCTEST_CHECK(
        breakdown.buildings_prod[BUILDING_AUTOMATED_FACTORY] == 2);
    DOCTEST_CHECK(
        breakdown.buildings_prod[BUILDING_ROBO_MINER_PLANT] == 3);
    DOCTEST_CHECK(
        breakdown.buildings_prod[BUILDING_DEEP_CORE_MINE] == 4);
    DOCTEST_CHECK(
        breakdown.tech_apps[TECH_APP_MICROLITE_CONSTRUCTION] == 5);

    colony->industry_per_worker = 255;
    DOCTEST_CHECK(COLCALC::Colony_Empire_Base_Industry_Produced(
        game::current_state, colony, game::id_player{0}, 0, nullptr) == 255);

    colony->industry_per_worker = 6;
    DOCTEST_CHECK(COLCALC::Colony_Empire_Base_Industry_Produced(
        game::current_state, colony, game::id_player{0}, 8, nullptr) == 13);

    s_potential_colony_info potential = {};
    COLCALC::Compute_Potential_Colony_Info(
        &game::current_state.players[0], &test_planets::Record(0), &potential);
    DOCTEST_CHECK(potential.industry == 9);

    memcpy(COLCALC::minerals_per_mine, saved_worker_base,
           sizeof(saved_worker_base));
    COLCALC::production_worker_bonus = saved_worker_bonus;
    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "worker production cache preserves the configured low byte") {
    const uint8_t values[] = {0, 127, 128, 255};

    for (uint8_t value : values) {
        TEST_GOVERNMENT_BONUS::Reset_();
        s_colony* colony = &test_colonies::Record(0);
        colony->owner = legacy_world::Decode_Player_Slot(0);
        colony->planet_id = game::id_planet{0};
        test_planets::Record(0).mineral_class = MINERAL_RESOURCE_ULTRA_POOR;
        COLCALC::minerals_per_mine[MINERAL_RESOURCE_ULTRA_POOR] = value;
        COLCALC::production_worker_bonus = {};

        COLCALC::Pre_Import_Computing(game::current_state, game::id_colony{0}, colony);

        DOCTEST_CHECK(colony->industry_per_worker == value);
        DOCTEST_CHECK(COLCALC::Colony_Empire_Base_Industry_Produced(
            game::current_state, colony, game::id_player{0}, 0, nullptr) == value);
    }

    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured fixed production and Recyclotron bonuses are applied") {
    TEST_GOVERNMENT_BONUS::Reset_();
    const COLCALC::s_production_worker_bonus saved_worker_bonus =
        COLCALC::production_worker_bonus;
    const COLCALC::s_production_colony_bonus saved_colony_bonus =
        COLCALC::production_colony_bonus;

    COLCALC::production_worker_bonus.recyclotron = 5;
    COLCALC::production_colony_bonus = {2, 3, 4, {7, 8, 9, 10, 11}};

    s_colony* colony = &test_colonies::Record(0);
    colony->n_pops = 3;
    colony->pop[0] = SERIAL::Decode_Colony_Pop(0x200);
    colony->pop[1] = SERIAL::Decode_Colony_Pop(0x200);
    colony->pop[2] = SERIAL::Decode_Colony_Pop(0x200);
    test_planets::Record(0).mineral_class = MINERAL_RESOURCE_RICH;
    colony->buildings[BUILDING_AUTOMATED_FACTORY] = 1;
    colony->buildings[BUILDING_ROBO_MINER_PLANT] = 1;
    colony->buildings[BUILDING_DEEP_CORE_MINE] = 1;
    colony->buildings[BUILDING_ROBOTIC_FACTORY] = 1;
    colony->buildings[BUILDING_RECYCLOTRON] = 1;
    colony->buildings[BUILDING_CORE_WASTE_DUMP] = 1;

    COLCALC::Colony_Industry_Production(game::current_state, game::id_colony{0}, colony, nullptr);

    DOCTEST_CHECK((colony->production[ECON_INDUSTRY] == 34));
    DOCTEST_CHECK(colony->n_industry_recyclers == 15);

    COLCALC::production_worker_bonus = saved_worker_bonus;
    COLCALC::production_colony_bonus = saved_colony_bonus;
    TEST_GOVERNMENT_BONUS::Cleanup_();
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "Scout Lab research uses the configured bonus for every ship size") {
    for (uint8_t size_class = 0; size_class < SHIP_SIZE_COUNT; ++size_class) {
        TEST_PLAYER_STATS::Reset_();
        uint8_t expected = (uint8_t)(40 + size_class);
        COLCALC::scout_lab_research_bonus[size_class] = expected;

        s_ship_data* ship = &test_ships::Rows(game::current_state)[0];
        ship->owner = factions::From_Legacy(0);
        ship->status = 0;
        ship->d.size = size_class;
        ship->d.special_device_flags[SPECIAL_SCOUT_LAB >> 3] |=
            (uint8_t)(1U << (SPECIAL_SCOUT_LAB & 7));

        COLCALC::Update_Player_Stats(game::current_state, &game::current_state.players[0]);

        DOCTEST_CHECK(game::current_state.players[0].research_produced == expected);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured planet climate modifiers change building maintenance") {
    TEST_COLONY_REPLICATORS::Reset_();

    s_colony* colony = &test_colonies::Record(0);
    colony->n_pops = 1;
    colony->buildings[BUILDING_AUTOMATED_FACTORY] = 1;

    struct s_case {
        uint8_t modifier;
        uint8_t expected_maintenance;
    };
    const s_case cases[] = {
        {0, 2}, {127, 5}, {128, 5}, {255, 7},
    };
    for (const s_case& test_case : cases) {
        COLCALC::climate_maintenance_modifiers[PLANET_CLIMATE_TOXIC] =
            test_case.modifier;
        colony->climate = PLANET_CLIMATE_TOXIC;
        COLCALC::Colony_BC_Maintenance(game::current_state, game::id_colony{0}, colony);
        DOCTEST_CHECK((uint8_t)colony->maintenance[ECON_BC] ==
                      test_case.expected_maintenance);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured command-point values and ship usage drive maintenance") {
    TEST_PLAYER_STATS::Reset_();
    ship_slots::Resize(game::current_state, 2);

    game::current_state.players[0].traits[TRAIT_WARLORD] = 1;
    game::current_state.players[0].tech_applications[TECH_APP_HYPERSPACE_COMMUNICATIONS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    test_colonies::Record(0).buildings[BUILDING_STAR_BASE] = 1;
    test_colonies::Record(1).buildings[BUILDING_BATTLESTATION] = 1;
    test_colonies::Record(2).buildings[BUILDING_STAR_FORTRESS] = 1;

    COLCALC::command_points = {7, 2, 4, 6, 1, 3, 5, 3};
    const uint8_t usage[SHIP_SIZE_COUNT] = {2, 5, 8, 11, 14, 17};
    memcpy(COLCALC::ship_command_points_usage, usage, sizeof(usage));

    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[0].d.ship_type = SHIP_TYPE_COMBAT;
    test_ships::Rows(game::current_state)[0].d.size = SHIP_SIZE_LARGE;
    test_ships::Rows(game::current_state)[1].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[1].d.ship_type = SHIP_TYPE_COLONY;
    test_ships::Rows(game::current_state)[1].d.size = SHIP_SIZE_MEDIUM;

    COLCALC::Compute_Player_Maintenance(game::current_state, &game::current_state.players[0], nullptr);

    DOCTEST_CHECK(game::current_state.players[0].command_points == 43);
    DOCTEST_CHECK(game::current_state.players[0].command_points_used == 13);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "detached economy totals use their own colonies and leader anomaly state") {
    auto& live = game::current_state;
    live.player_count = 2;
    live.next_star_id = 700;
    live.next_planet_id = 800;
    live.next_colony_id = 900;
    live.players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    const auto first_star = game::Create_Star(live);
    const auto second_star = game::Create_Star(live);
    DOCTEST_REQUIRE(first_star);
    DOCTEST_REQUIRE(second_star);
    const auto first_planet = game::Create_Planet(live, {.star_id = *first_star});
    const auto second_planet = game::Create_Planet(live, {.star_id = *second_star});
    DOCTEST_REQUIRE(first_planet);
    DOCTEST_REQUIRE(second_planet);
    const auto first_colony = game::Create_Colony(live, {.owner = 0, .planet_id = *first_planet, .n_pops = 2});
    const auto second_colony = game::Create_Colony(live, {.owner = 1, .planet_id = *second_planet, .n_pops = 5});
    DOCTEST_REQUIRE(first_colony);
    DOCTEST_REQUIRE(second_colony);
    auto& first = live.colonies.at(*first_colony);
    first.production[ECON_FOOD] = 6;
    first.production[ECON_INDUSTRY] = 8;
    first.production[ECON_RESEARCH] = 10;
    first.production[ECON_BC] = 12;
    first.maintenance[ECON_FOOD] = 2;
    first.maintenance[ECON_BC] = 3;
    first.buildings[BUILDING_STAR_BASE] = 1;
    auto& second = live.colonies.at(*second_colony);
    second.production[ECON_FOOD] = 9;
    second.production[ECON_INDUSTRY] = 15;
    second.production[ECON_RESEARCH] = 21;
    second.production[ECON_BC] = 25;
    second.maintenance[ECON_FOOD] = 3;
    second.maintenance[ECON_BC] = 7;
    second.buildings[BUILDING_BATTLESTATION] = 1;
    auto& leader = live.leaders[0];
    leader.id = game::id_leader{0};
    leader.type = LEADER_TYPE_COLONY;
    leader.employer = game::id_player{0};
    leader.status = 1;
    leader.eta = 0;
    leader.general_skills = LEADER_GENERAL_SKILL_MEGAWEALTH |
        LEADER_GENERAL_SKILL_RESEARCHER | LEADER_GENERAL_SKILL_OPERATIONS;
    leader.Set_Star_Location(*first_star);
    live.leaders[1] = leader;
    live.leaders[1].id = game::id_leader{1};
    live.leaders[1].general_skills = 0;
    COLCALC::command_points = {5, 2, 4, 6, 1, 3, 5, 3};

    for (const auto [detached_anomaly, relocated] : {
             std::pair{true, false}, std::pair{false, false}, std::pair{true, true}}) {
        DOCTEST_CAPTURE(detached_anomaly);
        DOCTEST_CAPTURE(relocated);
        auto detached = std::make_unique<game::s_game_state>(live);
        auto& world = *detached;
        std::swap(world.star_order[0], world.star_order[1]);
        world.star_order_sorted = false;
        world.colonies.at(*first_colony).owner = game::id_player{1};
        world.colonies.at(*second_colony).owner = game::id_player{0};
        world.players[0].traits[TRAIT_WARLORD] = 1;
        if (relocated) {
            world.leaders[0].Set_Star_Location(*second_star);
            world.leaders[1].Set_Star_Location(*second_star);
        }
        world.events.records[EVENT_TIME_SPACE_ANOMALY] = {
            .status = 2, .star_target = detached_anomaly ? *first_star : *second_star};
        live.events.records[EVENT_TIME_SPACE_ANOMALY] = {
            .status = 2, .star_target = detached_anomaly ? *second_star : *first_star};
        const auto live_before = std::make_unique<game::s_game_state>(live);
        const auto level = OFFICER::Owned_Officer_Level(world, game::id_leader{0});
        const bool suspended = detached_anomaly && !relocated;
        const int leader_bonus = suspended ? 0 : level + 1;
        const int full_upkeep = OFFICER::Officer_Maintenance(world, game::id_player{0}, game::id_leader{0}) +
            OFFICER::Officer_Maintenance(world, game::id_player{0}, game::id_leader{1});
        DOCTEST_REQUIRE(full_upkeep > 0);
        const int upkeep = suspended ? 0 : full_upkeep;
        auto& player = world.players[0];

        COLCALC::Update_Player_Stats(world, &player);

        DOCTEST_CHECK((player.total_pop == 5));
        DOCTEST_CHECK((player.industry_produced == 15));
        DOCTEST_CHECK((player.research_produced == 21 + leader_bonus * 5));
        DOCTEST_CHECK((player.bc_produced == 28 + (suspended ? 0 : 10)));
        DOCTEST_CHECK((player.command_points == 12 + leader_bonus * 2));
        DOCTEST_CHECK((player.maintenance[5] == upkeep));
        DOCTEST_CHECK((player.total_maintenance == 7 + upkeep));
        DOCTEST_CHECK(live == *live_before);

        COLCALC::Compute_Player_Maintenance(world, &player, nullptr);
        DOCTEST_CHECK((player.command_points == 12 + leader_bonus * 2));
        DOCTEST_CHECK((player.maintenance[5] == upkeep));
        const auto detached_before = std::make_unique<game::s_game_state>(world);
        COLCALC::Update_Player_Stats(live, &live.players[0]);
        DOCTEST_CHECK((live.players[0].total_pop == 2));
        DOCTEST_CHECK((live.players[0].industry_produced == 8));
        DOCTEST_CHECK((live.players[0].bc_produced == 14 + (detached_anomaly ? 10 : 0)));
        DOCTEST_CHECK(world == *detached_before);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "colony production refresh keeps two detached economies independent") {
    auto& live = game::current_state;
    live.player_count = 2;
    live.next_star_id = 700;
    live.next_planet_id = 800;
    live.next_colony_id = 900;
    live.players[0].objectives = live.players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star, .size = PLANET_SIZE_MEDIUM,
        .gravity_class = PLANET_GRAVITY_NORMAL_G, .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(colony);
    live.players[0].home_planet_id = *planet;
    auto& populated = live.colonies.at(*colony);
    populated.buildings[BUILDING_CAPITOL] = 1;
    populated.pop[0] = {.profession = POP::PROF_FARMER, .assigned = true};
    populated.pop[1] = populated.pop[0];
    auto first = std::make_unique<game::s_game_state>(live);
    auto second = std::make_unique<game::s_game_state>(live);
    auto& other = second->colonies.at(*colony);
    other.owner = game::id_player{1};
    other.n_pops = 5;
    other.buildings[BUILDING_AUTOMATED_FACTORY] = 1;
    other.buildings[BUILDING_RESEARCH_LAB] = 1;
    for (int i = 0; i < other.n_pops; ++i) {
        other.pop[i] = {.group = 1, .profession = POP::PROF_FARMER, .assigned = true, .original_owner = game::id_player{1}};
    }
    second->players[1].home_planet_id = *planet;
    second->players[1].traits[TRAIT_CYBERNETIC] = 1;
    second->planets.at(*planet).food_per_farmer = 8;
    TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY].maintenance = 2;
    TECHDATA::buildings[BUILDING_RESEARCH_LAB].maintenance = 3;

    DOCTEST_SUBCASE("opposing live economy") {
        live.planets.at(*planet).food_per_farmer = 0;
        live.players[0].traits[TRAIT_CYBERNETIC] = 1;
        live.colonies.at(*colony).n_pops = 1;
    }
    DOCTEST_SUBCASE("no live colony or planet with the same key") {
        game::Reset_Colonies(live);
        game::Reset_Planets(live);
    }
    const auto live_before = std::make_unique<game::s_game_state>(live);
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto refresh = [&](game::s_game_state& world, game::id_player owner) {
        COLCALC::Pre_Import_Computing(world, *colony, &world.colonies.at(*colony));
        COLCALC::Update_Player_Stats(world, &world.players[owner.id]);
    };

    refresh(*first, game::id_player{0});
    DOCTEST_CHECK(*second == *second_before);
    const auto first_after = std::make_unique<game::s_game_state>(*first);
    refresh(*second, game::id_player{1});
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(live == *live_before);
    const auto& ordinary = first->colonies.at(*colony);
    DOCTEST_CHECK((ordinary.food2_per_farmer == 4));
    DOCTEST_CHECK((ordinary.maintenance[ECON_FOOD] == 2));
    DOCTEST_CHECK((ordinary.maintenance[ECON_INDUSTRY] == 0));
    DOCTEST_CHECK((other.food2_per_farmer == 8));
    DOCTEST_CHECK((other.maintenance[ECON_FOOD] == 3));
    DOCTEST_CHECK((other.maintenance[ECON_INDUSTRY] == 3));
    DOCTEST_CHECK((other.maintenance[ECON_BC] == 5));
    DOCTEST_CHECK(ordinary.production[ECON_FOOD] != other.production[ECON_FOOD]);
    DOCTEST_CHECK((first->players[0].total_pop == 2));
    DOCTEST_CHECK((second->players[1].total_pop == 5));
    refresh(*first, game::id_player{0});
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "economy refresh and population advancement stay in the supplied world") {
    auto first_owner = std::make_unique<game::s_game>();
    auto* first = &first_owner->world;
    *first = game::current_state;
    first->player_count = 2;
    first->random_seed = 0;
    first->next_star_id = 70000;
    first->next_planet_id = 71000;
    first->next_colony_id = 72000;
    constexpr game::id_player owner{0}, foreign{1};
    first->players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    first->players[0].traits[TRAIT_WARLORD] = 1;
    first->players[1].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
    first->players[0].tech_fields[1] = 3;
    first->first_message[0] = 8;
    first->message_capacity[0] = 4;
    const auto star = game::Create_Star(*first, {.has_colony = game::player_bitmap::From_Byte(1)});
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*first, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
        .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto key = game::Create_Colony(*first, {.owner = owner, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(key);
    first->stars.at(*star).orbit_planet_ids[0] = *planet;
    first->planets.at(*planet).colony_id = *key;
    first->players[0].home_planet_id = *planet;
    auto& colony = first->colonies.at(*key);
    colony.pop[0] = {.profession = POP::PROF_SCIENTIST, .assigned = true};
    colony.pop[1] = {.group = 1, .profession = POP::PROF_WORKER, .assigned = true,
        .conquered = true, .original_owner = foreign};
    colony.buildings[BUILDING_ALIEN_CONTROL_CENTER] = 1;
    colony.buildings[BUILDING_MARINE_BARRACKS] = 1;
    colony.buildings[BUILDING_ARMOR_BARRACKS] = 1;
    colony.occupation_policy = 4;
    colony.occupation_points = 120;
    colony.n_turns_existed = 6;
    colony.military[0] = 1;
    colony.infantry_roundoff = colony.tank_roundoff = 4;

    ship_slots::Resize(*first, 2);
    s_ship_data ship{};
    ship.id = game::id_ship{90000};
    ship.owner = factions::From_Player(owner);
    ship.officer_id = game::NO_LEADER;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = SHIP_SIZE_MEDIUM;
    ship_slots::Put(*first, 1, ship);

    auto second_owner = std::make_unique<game::s_game>();
    auto* second = &second_owner->world;
    *second = *first;
    second->random_seed = 42;
    second->events.records[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = *star};
    second->players[0].tech_fields[1] = 0;
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    COLCALC::Refresh_Colony_Economy(*first_owner);

    DOCTEST_CHECK(int(colony.food2_per_farmer) == 4);
    DOCTEST_CHECK(int(first->players[0].total_pop) == 2);
    DOCTEST_CHECK(int(first->players[0].total_research) == 1);
    DOCTEST_CHECK(int(first->players[0].total_ships) == (1 << SHIP_SIZE_MEDIUM));
    DOCTEST_CHECK(first->random_seed == 0u);

    // Preset the forecast for one birth, forcing an unbiased worker/scientist draw.
    std::ranges::fill(colony.pop_growth, 0);
    colony.pop_growth[0] = 1;
    colony.pop_roundoff[0] = 999;
    colony.food2_per_farmer = 0;
    colony.production[ECON_INDUSTRY] = 10;
    colony.maintenance[ECON_INDUSTRY] = 0;
    DOCTEST_REQUIRE(COLCALC::Advance_Colony_Population(*first, *key) == COLCALC::e_colony_population_step::processed);
    DOCTEST_REQUIRE(int(colony.n_pops) == 3);
    DOCTEST_CHECK(colony.pop[2].profession == POP::PROF_SCIENTIST);
    DOCTEST_CHECK(int(colony.pop_roundoff[0]) == 0);
    DOCTEST_CHECK_FALSE(colony.pop[1].conquered);
    DOCTEST_CHECK(colony.pop[1].original_owner == owner);
    DOCTEST_CHECK(int(colony.occupation_policy) == 4);
    DOCTEST_CHECK(int(colony.occupation_points) == 0);
    DOCTEST_CHECK(int(colony.n_turns_existed) == 7);
    DOCTEST_CHECK(int(colony.military[0]) == 2);
    DOCTEST_CHECK(int(colony.military[1]) == 1);
    // Shuffle, weighted job draw, and one assimilation candidate.
    DOCTEST_CHECK(first->random_seed == 2802067423u);
    DOCTEST_REQUIRE(int(first->message_count[0]) == 1);
    const auto notice = first->messages[8].View();
    DOCTEST_CHECK(notice.msg_type == MSG_TYPE_COLONY);
    DOCTEST_CHECK(notice.u.colony.subtype == MSG_COLONY_SUBTYPE_ASSIMILATION);
    DOCTEST_CHECK(notice.u.colony.planet_id.get() == *planet);
    DOCTEST_CHECK(int(notice.u.colony.c.assimilation.population_group) == 1);
    DOCTEST_CHECK(*second == *second_before);

    const auto first_after = std::make_unique<game::s_game_state>(*first);
    COLCALC::Refresh_Colony_Economy(*second_owner);
    DOCTEST_CHECK(int(second->players[0].total_research) == 0);
    const auto suspended = std::make_unique<game::s_game_state>(*second);
    DOCTEST_CHECK(COLCALC::Advance_Colony_Population(*second, *key) == COLCALC::e_colony_population_step::suspended);
    DOCTEST_CHECK(*second == *suspended);
    DOCTEST_CHECK(second->random_seed == 42u);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "officer arrivals, cooldowns, and offers use the supplied world") {
    constexpr game::id_player owner{0}, previous_employer{1};
    constexpr game::id_leader incoming{0}, expiring{1};
    test::s_saved_value progression{OFFICER::progression};
    test::s_saved_value keep_timer{OFFICER::rejected_offer_keeps_timer};
    OFFICER::progression.availability = {0, 200, 0};
    OFFICER::progression.hire_chance = {50, 0, 0};
    OFFICER::progression.max_level = 5;
    for (size_t i = 0; i < std::size(OFFICER::progression.experience_thresholds); ++i) {
        OFFICER::progression.experience_thresholds[i] = static_cast<uint16_t>(60 * (i + 1));
    }
    OFFICER::rejected_offer_keeps_timer = 0;

    auto game_owner = std::make_unique<game::s_game>();
    auto& state = game_owner->world;
    state.player_count = 2;
    state.stardate = 35100;
    state.next_star_id = 70000;
    const auto star = game::Create_Star(state, {.has_colony = game::player_bitmap::Only_Slot(0)});
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
        .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    state.stars.at(*star).officer_id[owner.id] = incoming;
    auto& settlement = state.colonies.at(*colony);
    settlement.pop[0] = {.group = 0, .profession = POP::PROF_FARMER, .assigned = true, .original_owner = owner};
    settlement.production[ECON_BC] = -17; // Recalculated on arrival, not while traveling.
    auto& player = state.players[owner.id];
    player.home_planet_id = *planet;
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    auto& governor = state.leaders[incoming.id];
    governor.id = incoming;
    governor.employer = owner;
    governor.type = LEADER_TYPE_COLONY;
    governor.status = 1;
    governor.eta = 1;
    governor.general_skills = LEADER_GENERAL_SKILL_MEGAWEALTH;
    governor.Set_Star_Location(*star);
    auto& candidate = state.leaders[expiring.id];
    candidate.id = expiring;
    candidate.employer = previous_employer;
    candidate.type = LEADER_TYPE_SHIP;
    candidate.status = 4;
    candidate.eta = 29;

    auto early_owner = std::make_unique<game::s_game>();
    auto* early = &early_owner->world;
    *early = state;
    early->stardate = 35040;
    early->leaders[incoming.id].eta = 2;
    early->leaders[expiring.id].eta = 28;
    const auto early_before = std::make_unique<game::s_game_state>(*early);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    OFFICER::Decrement_Officer_ETA(*game_owner);
    DOCTEST_CHECK(int(governor.eta) == 0);
    DOCTEST_CHECK(int(settlement.production[ECON_BC]) != -17);
    DOCTEST_CHECK(player.bc_produced >= 10); // The arrived governor now contributes Megawealth.
    DOCTEST_CHECK(candidate.employer == game::NO_PLAYER);
    DOCTEST_CHECK(int(candidate.status) == -1);
    DOCTEST_CHECK(int(candidate.eta) == 0);
    DOCTEST_CHECK(int(candidate.xp) == 60);
    DOCTEST_CHECK(state.random_seed == 0);

    OFFICER::Random_Officer_Check(state, owner);
    DOCTEST_CHECK(player.officer_for_hire == expiring);
    DOCTEST_CHECK(candidate.employer == owner);
    DOCTEST_CHECK(player.stardate_last_offered_hero == 35100);
    DOCTEST_CHECK(state.random_seed == 3554416254u); // Chance roll, then slot 1 in the two-leader pool.
    DOCTEST_CHECK(*early == *early_before);

    OFFICER::Decrement_Officer_ETA(*early_owner);
    OFFICER::Random_Officer_Check(*early, owner);
    DOCTEST_CHECK(int(early->leaders[incoming.id].eta) == 1);
    DOCTEST_CHECK(int(early->leaders[expiring.id].eta) == 29);
    DOCTEST_CHECK(early->leaders[expiring.id].employer == previous_employer);
    DOCTEST_CHECK(int(early->colonies.at(*colony).production[ECON_BC]) == -17);
    DOCTEST_CHECK(early->players[owner.id].officer_for_hire == game::NO_LEADER);
    DOCTEST_CHECK(early->random_seed == 0);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "fleet training, promotions, and colony repair use the supplied world") {
    test::s_saved_array crew_rules{MOX::crew_data};
    test::s_saved_value turn_xp{ERICNET::crew_gains_turn_xp};
    test::s_saved_value ratio{OFFICER::instructor_xp_ratio};
    test::s_saved_value progression{OFFICER::progression};
    test::s_saved_value warlord_bonus{OFFICER::leader_warlord_bonus};
    test::s_saved_value skill{MOX::skill_data[0x16]};
    test::s_saved_value improved_skill{MOX::skill_data[0x17]};
    MOX::crew_data[CREW_QUALITY_REGULAR].experience = 50;
    MOX::crew_data[CREW_QUALITY_VETERAN].experience = 150;
    MOX::crew_data[CREW_QUALITY_ELITE].experience = 500;
    MOX::crew_data[CREW_QUALITY_ULTRA_ELITE].experience = 1000;
    ERICNET::crew_gains_turn_xp = 1;
    OFFICER::instructor_xp_ratio = {1, 1};
    OFFICER::progression.experience_thresholds[0] = 60;
    OFFICER::progression.experience_thresholds[1] = 150;
    OFFICER::progression.experience_thresholds[2] = 300;
    OFFICER::progression.experience_thresholds[3] = 500;
    OFFICER::progression.experience_thresholds[4] = 1000;
    OFFICER::progression.max_level = 5;
    OFFICER::leader_warlord_bonus = 0;
    MOX::skill_data[0x16].skill_mask = LEADER_COLONY_SKILL_INSTRUCTOR;
    MOX::skill_data[0x16].strength = 40;
    MOX::skill_data[0x16].level_up = 1;
    MOX::skill_data[0x17].skill_mask = LEADER_COLONY_SKILL_INSTRUCTOR2;

    constexpr game::id_player owner{0};
    constexpr game::id_ship ship_key{90000};
    auto first_owner = std::make_unique<game::s_game>();
    auto* first = &first_owner->world;
    *first = game::current_state;
    first->player_count = 2;
    first->players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    first->players[0].traits[TRAIT_WARLORD] = 1;
    first->next_star_id = 70000;
    const auto star = game::Create_Star(*first, {.has_colony = game::player_bitmap::From_Byte(1)});
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*first, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
        .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
        .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*first, {.owner = owner, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    first->planets.at(*planet).colony_id = *colony;
    auto& system = first->stars.at(*star);
    system.orbit_planet_ids[0] = *planet;
    system.officer_id[0] = game::id_leader{0};
    auto& settlement = first->colonies.at(*colony);
    settlement.buildings[BUILDING_SPACE_ACADEMY] = 1;
    settlement.pop[0] = {.profession = POP::PROF_FARMER, .assigned = true};
    first->players[0].home_planet_id = *planet;
    auto& instructor = first->leaders[0];
    instructor.id = game::id_leader{0};
    instructor.employer = owner;
    instructor.type = LEADER_TYPE_COLONY;
    instructor.status = 1;
    instructor.xp = 59;
    instructor.special_skills = LEADER_COLONY_SKILL_INSTRUCTOR;
    instructor.Set_Star_Location(*star);
    auto& learner = first->leaders[1];
    learner.id = game::id_leader{1};
    learner.employer = owner;
    learner.type = LEADER_TYPE_SHIP;
    learner.status = 0;

    s_ship_data ship{};
    ship.id = ship_key;
    ship.owner = factions::From_Player(owner);
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.crew_experience = 44;
    ship.structural_damage = 9;
    ship.d.ship_weapon[0].count = 3;
    ship.d.ship_weapon[0].current_count = 1;
    ship_slots::Resize(*first, 3);
    ship_slots::Put(*first, 2, ship);

    auto second_owner = std::make_unique<game::s_game>();
    auto* second = &second_owner->world;
    *second = *first;
    second->players[0].traits[TRAIT_WARLORD] = 0;
    second->leaders[0].eta = 1;
    second->leaders[0].xp = 10;
    second->colonies.at(*colony).owner = game::id_player{1};
    second->stars.at(*star).has_colony = game::player_bitmap::From_Byte(2);
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    const auto upkeep = [](game::s_game& owner) {
        auto& state = owner.world;
        ERICNET::Do_All_Ships_XP_Check(state);
        OFFICER::Check_For_Officer_Level(owner);
        INITSHIP::Repair_Ships_At_Colonies(state);
    };
    upkeep(*first_owner);

    const auto& trained = first->ships.at(ship_key);
    DOCTEST_CHECK(int(trained.crew_experience) == 50); // 44 + 4 Instructor + 1 academy + 1 turn.
    DOCTEST_CHECK(int(trained.crew_quality) == CREW_QUALITY_VETERAN); // Regular + Warlord.
    DOCTEST_CHECK(int(instructor.xp) == 64);
    DOCTEST_CHECK(int(learner.xp) == 5); // Instructor promotion must not change this pass's award.
    DOCTEST_CHECK(int(instructor.display_level_popup) == 1);
    DOCTEST_CHECK(int(settlement.food2_per_farmer) == 4);
    DOCTEST_CHECK(int(first->players[0].total_pop) == 1);
    DOCTEST_CHECK(int(trained.structural_damage) == 0);
    DOCTEST_CHECK(int(trained.d.ship_weapon[0].current_count) == 3);
    DOCTEST_CHECK(*second == *second_before);
    const auto first_after = std::make_unique<game::s_game_state>(*first);

    upkeep(*second_owner);

    const auto& untrained = second->ships.at(ship_key);
    DOCTEST_CHECK(int(untrained.crew_experience) == 45);
    DOCTEST_CHECK(int(untrained.crew_quality) == CREW_QUALITY_GREEN);
    DOCTEST_CHECK(int(second->leaders[0].xp) == 11);
    DOCTEST_CHECK(int(second->leaders[1].xp) == 1);
    DOCTEST_CHECK(int(second->leaders[0].display_level_popup) == 0);
    DOCTEST_CHECK(int(untrained.structural_damage) == 9);
    DOCTEST_CHECK(int(untrained.d.ship_weapon[0].current_count) == 1);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "negative command-point settings retain signed capacity and summary semantics") {
    const int8_t values[] = {-1, -128};
    char starting_msg[] = "starting";
    char used_msg[] = "used";

    for (int8_t value : values) {
        TEST_PLAYER_STATS::Reset_();
        ship_slots::Resize(game::current_state, 0);
        COLCALC::command_points.starting = value;
        COLCALC::starting_command_points_msg = starting_msg;
        COLCALC::total_command_points_used_msg = used_msg;

        char output[128];
        STRBUILD::s_builder builder = STRBUILD::Init(output, sizeof(output));
        COLCALC::Compute_Player_Maintenance(game::current_state, &game::current_state.players[0], &builder);

        char expected[128];
        snprintf(expected, sizeof(expected),
            "%d starting\n-------------------\n0 used\n-------------------\n",
            value);
        DOCTEST_CHECK(game::current_state.players[0].command_points == value);
        DOCTEST_CHECK(strcmp(output, expected) == 0);

        TEST_PLAYER_STATS::Reset_();
        ship_slots::Resize(game::current_state, 0);
        test_colonies::Record(0).buildings[BUILDING_STAR_BASE] = 1;
        game::current_state.players[0].tech_applications[TECH_APP_TACHYON_COMMUNICATIONS] =
            TECH_RESEARCH_STATUS_RESEARCHED;
        COLCALC::command_points = {};
        COLCALC::command_points.tachyon_communications = value;

        COLCALC::Compute_Player_Maintenance(game::current_state, &game::current_state.players[0], nullptr);
        DOCTEST_CHECK(game::current_state.players[0].command_points == value);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "configured Food Replicator PP costs cap spending without negative production") {
    struct s_case {
        uint8_t pp_cost;
        int16_t expected_food;
        int16_t expected_industry;
    };

    const s_case cases[] = {
        {0, 2, 3},
        {1, 2, 1},
        {2, 1, 1},
        {3, 1, 0},
    };

    for (const s_case& test_case : cases) {
        TEST_COLONY_REPLICATORS::Reset_();
        COLCALC::replicator_food_pp = test_case.pp_cost;

        s_colony* colony = &test_colonies::Record(0);
        colony->buildings[BUILDING_FOOD_REPLICATORS] = 1;
        colony->production[ECON_INDUSTRY] = 3;
        colony->food2_needed_for_conquered = 3;

        COLCALC::Colony_Replicators(colony);

        DOCTEST_CHECK((uint8_t)colony->n_food_replicated == test_case.expected_food);
        DOCTEST_CHECK((colony->production[ECON_FOOD] == test_case.expected_food));
        DOCTEST_CHECK((colony->production[ECON_INDUSTRY] == test_case.expected_industry));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_production_state, "Food Replicator BC cost is applied after climate-adjusted building maintenance") {
    struct s_case {
        uint8_t bc_cost;
        uint8_t expected_maintenance;
    };

    const s_case cases[] = {
        {0, 3},
        {1, 5},
        {3, 9},
    };

    for (const s_case& test_case : cases) {
        TEST_COLONY_REPLICATORS::Reset_();
        COLCALC::replicator_food_bc = test_case.bc_cost;

        s_colony* colony = &test_colonies::Record(0);
        colony->n_pops = 1;
        colony->climate = PLANET_CLIMATE_TOXIC;
        colony->buildings[BUILDING_AUTOMATED_FACTORY] = 1;
        colony->n_food_replicated = 2;

        COLCALC::Colony_BC_Maintenance(game::current_state, game::id_colony{0}, colony);

        DOCTEST_CHECK((uint8_t)colony->maintenance[ECON_BC] == test_case.expected_maintenance);
    }
}
