#include "pch.h"
#include "../fixtures/game_state.h"
#include "game/ship_slots.h"

#include "doctest/doctest.h"

namespace {
    struct s_colony_keys {
        game::id_star star;
        game::id_planet planet;
        game::id_colony colony;
    };

    s_colony_keys Add_Colony_(game::s_game_state& state, game::id_player owner) {
        const auto star = game::Create_Star(state);
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = 1});
        DOCTEST_REQUIRE(colony);
        state.planets.at(*planet).colony_id = *colony;
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        state.stars.at(*star).has_colony.set(owner);
        return {*star, *planet, *colony};
    }

    s_message Colony_Notice_(game::id_planet planet, MSG_COLONY_SUBTYPE subtype) {
        s_MSG msg{};
        msg.msg_type = MSG_TYPE_COLONY;
        msg.u.colony.planet_id = planet;
        msg.u.colony.subtype = subtype;
        return s_message(msg);
    }

    s_message Anomaly_Notice_(game::id_star star) {
        s_MSG msg{};
        msg.msg_type = MSG_TYPE_ANOMALY;
        msg.u.anomaly.destination = {game::e_star_destination::star, star};
        return s_message(msg);
    }
}

DOCTEST_TEST_CASE("monster report prepares its payload and clears only the acknowledged target") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->stardate = 35002;
    world->next_star_id = 70000;
    world->next_planet_id = 71000;
    const auto target = Add_Colony_(*world, game::id_player{0});
    const auto other = Add_Colony_(*world, game::id_player{1});
    auto& event = world->events.records[EVENT_SPACE_DRAGON];
    event.status = 4;
    event.colony_target = target.colony;
    event.planet_target = target.planet;
    const auto live = std::make_unique<game::s_game_state>(game::current_state);
    const auto prepared = EVENTS::Prepare_Event_Report(*world, EVENT_SPACE_DRAGON);
    DOCTEST_REQUIRE(prepared);
    DOCTEST_REQUIRE(prepared->acknowledgment);
    DOCTEST_CHECK(prepared->subtype == 3);
    DOCTEST_CHECK(prepared->text.colony == target.colony);
    DOCTEST_CHECK(prepared->text.planet == target.planet);
    DOCTEST_CHECK(event.planet_target == target.planet);
    event.planet_target = other.planet;
    DOCTEST_CHECK_FALSE(EVENTS::Acknowledge_Event_Report(*world, *prepared->acknowledgment));
    DOCTEST_CHECK(event.planet_target == other.planet);
    event.planet_target = target.planet;
    DOCTEST_REQUIRE(EVENTS::Acknowledge_Event_Report(*world, *prepared->acknowledgment));
    DOCTEST_CHECK(event.planet_target == game::NO_PLANET);
    DOCTEST_CHECK(game::current_state == *live);
}

DOCTEST_TEST_CASE("dragon bribery relocates the selected hull before charging the supplied player") {
    test::s_game_state fixture;
    test::s_saved_value cost{COMBFIND::dragon_bribe_bc};
    COMBFIND::dragon_bribe_bc = 50;
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 1;
    const auto origin = game::Create_Star(world);
    const auto destination = game::Create_Star(world);
    DOCTEST_REQUIRE((origin && destination));
    world.stars.at(*destination).x = 90;
    constexpr game::id_player payer{0};
    constexpr game::id_ship dragon{90000};
    s_ship_data ship{.id = dragon};
    ship.owner = factions::From_Legacy(NONPLAYER_SHIP_TYPE_DRAGON);
    ship.position.Set({game::e_ship_location::at_star, *origin});
    ship_slots::Resize(world, 1);
    ship_slots::Put(world, 0, ship);
    auto& player = world.players[payer.id];
    const auto live = std::make_unique<game::s_game_state>(game::current_state);
    const game::s_star_destination from{game::e_star_destination::star, *origin}, to{game::e_star_destination::star, *destination};
    player.bc = 49;
    DOCTEST_CHECK_FALSE(COMBFIND::Apply_Dragon_Bribe(world, payer, from, to));
    DOCTEST_CHECK(world.ships.at(dragon) == ship);
    DOCTEST_CHECK(player.bc == 49);
    player.bc = 100;
    DOCTEST_REQUIRE(COMBFIND::Apply_Dragon_Bribe(world, payer, from, to));
    DOCTEST_CHECK(world.ships.at(dragon).position.star_id == *destination);
    DOCTEST_CHECK(player.bc == 50);
    DOCTEST_CHECK(game::current_state == *live);
}

DOCTEST_TEST_CASE("ongoing event notices use the supplied world and preserve recipient order") {
    test::s_game_state fixture;
    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 2;
    first->next_star_id = 70000;
    first->next_planet_id = 71000;
    first->next_colony_id = 72000;
    const auto a = Add_Colony_(*first, game::id_player{0});
    const auto b = Add_Colony_(*first, game::id_player{0});
    first->first_message[0] = 3;
    first->first_message[1] = 20;
    first->message_capacity[0] = first->message_capacity[1] = 8;
    auto& events = first->events.records;
    events[EVENT_HYPERSPACE_FLUX].status = 2;
    events[EVENT_COMET] = {.status = 2, .colony_target = a.colony};
    events[EVENT_PLAGUE] = {.status = 6, .colony_target = b.colony};
    events[EVENT_POPULATION_BOOM] = {.status = 4, .colony_target = b.colony};
    events[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = b.star};

    auto second = std::make_unique<game::s_game_state>(*first);
    second->colonies.at(a.colony).owner = game::id_player{1};
    second->stars.at(a.star).has_colony = game::player_bitmap::From_Byte(2);
    second->first_message[1] = 30;
    second->events.records = {};
    second->events.records[EVENT_PLAGUE] = {.status = 2, .colony_target = a.colony};
    second->events.records[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = a.star};
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    auto& live = game::current_state;
    live = *first;
    live.events.records = {};
    const auto live_before = std::make_unique<game::s_game_state>(live);

    auto expected_first = std::make_unique<game::s_game_state>(*first);
    s_MSG flux{};
    flux.msg_type = MSG_TYPE_HYPERSPACE_FLUX;
    expected_first->messages[3] = expected_first->messages[20] = s_message(flux);
    expected_first->messages[4] = Colony_Notice_(a.planet, MSG_COLONY_SUBTYPE_COMET);
    expected_first->messages[5] = Colony_Notice_(b.planet, MSG_COLONY_SUBTYPE_PLAGUE);
    expected_first->messages[6] = Colony_Notice_(b.planet, MSG_COLONY_SUBTYPE_POPULATION_BOOM);
    expected_first->messages[7] = expected_first->messages[21] = Anomaly_Notice_(b.star);
    expected_first->message_count[0] = 5;
    expected_first->message_count[1] = 2;

    MSG_::Add_Ongoing_Event_Msgs(*first);

    DOCTEST_CHECK(*first == *expected_first);
    DOCTEST_CHECK(*second == *second_before);
    DOCTEST_CHECK(live == *live_before);

    auto expected_second = std::make_unique<game::s_game_state>(*second);
    expected_second->messages[30] = Colony_Notice_(a.planet, MSG_COLONY_SUBTYPE_PLAGUE);
    expected_second->messages[3] = expected_second->messages[31] = Anomaly_Notice_(a.star);
    expected_second->message_count[0] = 1;
    expected_second->message_count[1] = 2;

    MSG_::Add_Ongoing_Event_Msgs(*second);

    DOCTEST_CHECK(*second == *expected_second);
    DOCTEST_CHECK(*first == *expected_first);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "turn bookkeeping reconciles blockades and finalizes the supplied world's records") {
    constexpr game::id_player defender{0}, attacker{1};
    auto draft = std::make_unique<game::s_game_state>();
    auto& state = *draft;
    state.player_count = 2;
    state.stardate = 35000;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    const auto target = Add_Colony_(state, defender);
    const auto base = Add_Colony_(state, attacker);
    state.stars.at(base.star).x = 90;
    for (const auto keys : {target, base}) {
        auto& colony = state.colonies.at(keys.colony);
        state.players[colony.owner.id].home_planet_id = keys.planet;
        state.players[colony.owner.id].ship_range = 20;
        state.players[colony.owner.id].objectives = PLAYER_OBJECTIVE_HUMAN;
        auto& planet = state.planets.at(keys.planet);
        planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
        planet.food_per_farmer = 8;
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.pop[0] = {.group = static_cast<uint8_t>(colony.owner.id), .profession = POP::PROF_FARMER,
            .assigned = true, .original_owner = colony.owner};
    }
    auto& player = state.players[defender.id];
    player.treaty[attacker.id] = state.players[attacker.id].treaty[defender.id] = 6;
    player.n_freighters = 5;
    player.settlers_freighted = 2;
    player.settlers[0] = {.source_colony = target.colony, .destination = target.planet,
        .race = defender.id, .eta = 1, .profession = POP::PROF_FARMER};
    player.settlers[1] = player.settlers[0];
    player.settlers[1].eta = 3;
    state.events.records[EVENT_HYPERSPACE_FLUX].status = 2;

    s_ship_data ship{.id = game::id_ship{90000}};
    ship.owner = factions::From_Player(attacker);
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = HULL_FRIGATE;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, target.star});
    ship_slots::Resize(state, 1);
    ship_slots::Put(state, 0, ship);
    state.report_count = 1;
    state.report_progress.done_colonize_check[0] = 1;
    state.report_progress.something_interesting_happened[0] = 1;
    state.report_progress.displayed_gnn.set(defender);
    state.antarans.attack_notified_mask.set(attacker);
    state.message_count[0] = state.message_capacity[0] = 1;
    state.message_count[2] = state.message_capacity[2] = 1;
    state.history_metadata.next_sample = 7;
    test::s_saved_value delay{OFFICER::progression.hire_chance.initial_delay};
    OFFICER::progression.hire_chance.initial_delay = 100;

    game::current_state = state;
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto live_seed = game_random::Get_Random_Seed();
    MSG_::Allocate_Msg_Slots(state);
    REPORT::Initialize_Reports(state);
    DOCTEST_CHECK(state.message_count[0] == 0);
    DOCTEST_CHECK(state.message_capacity[2] == 0);
    DOCTEST_CHECK(state.message_capacity[0] + state.message_capacity[1] == MAX_MESSAGES);
    DOCTEST_CHECK(state.first_message[1] == state.message_capacity[0]);
    DOCTEST_CHECK(state.report_count == 0);
    DOCTEST_CHECK(state.report_progress.done_colonize_check[0] == 0);
    DOCTEST_CHECK(state.report_progress.something_interesting_happened[0] == 0);
    DOCTEST_CHECK(state.report_progress.displayed_gnn.none());
    DOCTEST_CHECK(state.antarans.attack_notified_mask.none());

    NEXTTURN::Reconcile_After_Events(state, defender, 0);
    DOCTEST_CHECK(state.stardate == 35000);
    DOCTEST_CHECK(state.stars.at(target.star).blockaded.test(defender));
    DOCTEST_CHECK(state.colonies.at(target.colony).n_pops == 1);
    DOCTEST_CHECK(player.settlers_freighted == 1);
    DOCTEST_REQUIRE(state.message_count[0] >= 1);
    const auto arrival = state.messages[0].View();
    DOCTEST_REQUIRE(arrival.msg_type == MSG_TYPE_COLONY);
    DOCTEST_CHECK(arrival.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED);
    DOCTEST_CHECK(arrival.u.colony.c.settlers.blockaded != 0);
    DOCTEST_CHECK(ship_slots::Owner(state, 1) == game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
    DOCTEST_CHECK(state.random_seed == 12345u);

    NEXTTURN::Finalize_Turn(state);
    DOCTEST_CHECK(state.random_seed == 2802067423u); // Two player selection draws, no hire rolls.
    DOCTEST_CHECK(state.stardate == 35001);
    DOCTEST_CHECK(state.history_metadata.next_sample == 8);
    DOCTEST_CHECK(player.population_history[7] == 2); // One resident and one in transit.
    DOCTEST_REQUIRE(state.message_count[0] >= 3);
    DOCTEST_CHECK(state.messages[state.message_count[0] - 2].View().msg_type == MSG_TYPE_HYPERSPACE_FLUX);
    const auto transit = state.messages[state.message_count[0] - 1].View();
    DOCTEST_REQUIRE(transit.msg_type == MSG_TYPE_COLONY);
    DOCTEST_CHECK(transit.u.colony.subtype == MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "Council acceptance and rejection settle a due meeting in the supplied world") {
    constexpr game::id_player local{0}, opposition{1}, member{2};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 3;
    world.stardate = 35024;
    world.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    const int16_t populations[]{100, 40, 20};
    for (const auto id : {local, opposition, member}) {
        const auto keys = Add_Colony_(world, id);
        auto& player = world.players[id.id];
        player.home_planet_id = keys.planet;
        player.total_pop = populations[id.id];
        player.surrender_to = game::NO_PLAYER;
        player.council_voted_for = game::NO_PLAYER;
        player.objectives = id == local ? PLAYER_OBJECTIVE_HUMAN : PLAYER_OBJECTIVE_INDUSTRIALIST;
        auto& star = world.stars.at(keys.star);
        star.owner = factions::From_Player(id);
        std::ranges::fill(star.surrender_to, game::star_surrender_order::None());
        auto& colony = world.colonies.at(keys.colony);
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.buildings[BUILDING_CAPITOL] = 1;
        colony.pop[0] = {.group = static_cast<uint8_t>(id.id), .profession = POP::PROF_FARMER,
            .assigned = true, .original_owner = id};
        world.planets.at(keys.planet).gravity_class = PLANET_GRAVITY_NORMAL_G;
    }
    world.players[member.id].treaty[local.id] = 2; // Guaranteed to vote for the local nominee.
    world.players[member.id].treaty[opposition.id] = 6;
    world.players[local.id].treaty[opposition.id] = world.players[opposition.id].treaty[local.id] = 2;
    world.players[local.id].trade_treaty[opposition.id] = world.players[opposition.id].trade_treaty[local.id] = 1;
    world.players[local.id].research_treaty[opposition.id] = world.players[opposition.id].research_treaty[local.id] = 1;
    world.players[opposition.id].tribute_treaty[local.id] = 5;
    const auto member_colony = world.planets.at(world.players[member.id].home_planet_id).colony_id;
    const council::s_meeting_policy accept{
        .schedule = {25, 10},
        .ballot = [](const game::s_game_state& state, game::id_player voter, std::span<const game::id_player, 2> nominees) -> int8_t {
            DOCTEST_CHECK(voter == game::id_player{0});
            DOCTEST_CHECK(nominees[0] == game::id_player{0});
            DOCTEST_CHECK(nominees[1] == game::id_player{1});
            DOCTEST_CHECK(state.players[2].council_voted_for == voter); // NPCs vote first.
            return 1;
        },
        .accept_ruling = [](const game::s_game_state&, game::id_player voter, game::id_player winner) {
            DOCTEST_CHECK(winner == voter);
            return true;
        },
    };
    auto reject = accept;
    reject.accept_ruling = [](const game::s_game_state&, game::id_player voter, game::id_player winner) {
        DOCTEST_CHECK(winner == voter);
        return false;
    };
    const auto early = std::make_unique<game::s_game_state>(world);
    DOCTEST_CHECK_FALSE(council::Run_Meeting(world, local, accept, {}));
    DOCTEST_CHECK(world == *early);

    world.stardate = 35025;
    auto rejected = std::make_unique<game::s_game_state>(world);
    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_REQUIRE(council::Run_Meeting(world, local, accept, {}));
    DOCTEST_CHECK(world.council.phase == game::e_council_phase::local_nominee_won);
    DOCTEST_CHECK(world.players[local.id].won_council_vote == 1);
    DOCTEST_CHECK(world.players[local.id].trade_treaty[opposition.id] == 1);
    DOCTEST_CHECK(world.colonies.at(member_colony).owner == member);
    DOCTEST_CHECK(world.council.next_meeting_turn == 35);
    DOCTEST_CHECK(world.random_seed == 3554416254u); // Two candidate checks for the non-nominee.
    DOCTEST_CHECK_FALSE(council::Run_Meeting(world, local, accept, {}));
    DOCTEST_CHECK(world.random_seed == 3554416254u);

    DOCTEST_REQUIRE(council::Run_Meeting(*rejected, local, reject, {}));
    DOCTEST_CHECK(rejected->council.phase == game::e_council_phase::local_nominee_won);
    DOCTEST_CHECK(rejected->players[local.id].won_council_vote == 0);
    DOCTEST_CHECK(rejected->players[member.id].eliminated == 1);
    DOCTEST_CHECK(rejected->colonies.at(member_colony).owner == opposition);
    DOCTEST_CHECK(rejected->players[local.id].treaty[opposition.id] == 5);
    DOCTEST_CHECK(rejected->players[local.id].trade_treaty[opposition.id] == 0);
    DOCTEST_CHECK(rejected->players[local.id].research_treaty[opposition.id] == 0);
    DOCTEST_CHECK(rejected->players[opposition.id].tribute_treaty[local.id] == 0);
    DOCTEST_CHECK(rejected->council.next_meeting_turn == 35);
    DOCTEST_CHECK(rejected->report_progress.something_interesting_happened[local.id] == 1);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "a detached turn runs AI, encounters, events and history without changing the live campaign") {
    constexpr game::id_player human{0}, npc{1};
    constexpr game::id_ship guardian{90000};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    world.stardate = 35000;
    world.rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    world.next_ship_id = 90001;
    const auto home = Add_Colony_(world, human);
    const auto remote = Add_Colony_(world, npc);
    world.stars.at(remote.star).x = 1200;
    for (const auto keys : {home, remote}) {
        auto& colony = world.colonies.at(keys.colony);
        auto& player = world.players[colony.owner.id];
        player.home_planet_id = keys.planet;
        player.surrender_to = game::NO_PLAYER;
        player.objectives = colony.owner == human ? PLAYER_OBJECTIVE_HUMAN : PLAYER_OBJECTIVE_INDUSTRIALIST;
        player.do_not_research = 1;
        player.ship_range = 5;
        player.ship_speed = 2;
        std::ranges::fill(player.delayed_diplomacy_orders, -1);
        std::ranges::fill(world.stars.at(keys.star).surrender_to, game::star_surrender_order::None());
        auto& planet = world.planets.at(keys.planet);
        planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
        planet.climate = PLANET_CLIMATE_TERRAN;
        planet.size = PLANET_SIZE_MEDIUM;
        planet.food_per_farmer = 8;
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
        colony.pop[0] = {.group = static_cast<uint8_t>(colony.owner.id), .profession = POP::PROF_FARMER,
            .assigned = true, .original_owner = colony.owner};
        colony.buildings[BUILDING_CAPITOL] = 1;
    }
    world.events.records[EVENT_DONATION] = {.player = human, .status = 1, .target_id = 30};
    s_ship_data ship{.id = guardian};
    ship.owner = game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN};
    ship.officer_id = game::NO_LEADER;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    ship.position.Set({game::e_ship_location::at_star, home.star});
    ship_slots::Resize(world, 1);
    ship_slots::Put(world, 0, ship);

    test::s_saved_value delay{OFFICER::progression.hire_chance.initial_delay};
    OFFICER::progression.hire_chance.initial_delay = 100;
    auto& hull = TECHDATA::hull_data[HULL_FRIGATE];
    test::s_saved_value saved_hull{hull};
    bool native = false;
    DOCTEST_SUBCASE("custom encounter policy") {}
    DOCTEST_SUBCASE("built-in strategic encounter policy") {
        native = true;
        world.rules.strategic_combat_flag = 1;
        world.ships.at(guardian).owner = game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN};
        world.antarans.offensive_deployed[HULL_FRIGATE] = 1;
        hull.strat_missile = hull.strat_beam = hull.strat_bomb = 0;
    }
    const auto placement = SHIPS::s_nonplayer_placement{30, 33, 33};
    const auto research = newtech::Live_Research_Context(world);
    NEXTTURN::s_detached_turn_context context{
        .placement = placement, .research = research,
        .resolve_encounter = [](game::s_game_state& state, const COMBFIND::s_scheduled_encounter& encounter,
                                COMBFIND::s_star_presence& presence) {
            DOCTEST_CHECK(encounter.attacker.code == NONPLAYER_SHIP_TYPE_GUARDIAN);
            DOCTEST_CHECK(encounter.defender == game::owner_slot{0});
            DOCTEST_CHECK(state.events.records[EVENT_DONATION].status == 1);
            SHIPS::Kill_Ship(state, state.ships.at(game::id_ship{90000}));
            presence.nonplayer = 0;
            return COMBFIND::e_search_progress::continue_search;
        },
        .viewer = human,
        .council_checkpoint = [](game::s_game_state& state) {
            DOCTEST_CHECK(state.events.records[EVENT_DONATION].status == 5);
            DOCTEST_CHECK(state.stardate == 35000);
            DOCTEST_CHECK(state.history_metadata.next_sample == 0);
        },
    };
    if (native) context.resolve_encounter = nullptr;

    auto second = std::make_unique<game::s_game_state>(world);
    second->events.records[EVENT_DONATION].target_id = 60;
    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto ai = std::make_unique<AIDATA::s_state>();
    const auto other_ai = std::make_unique<AIDATA::s_state>();

    DOCTEST_REQUIRE(NEXTTURN::Run_Detached_Turn(world, *ai, context));
    DOCTEST_CHECK(*second == *second_before);
    DOCTEST_REQUIRE(NEXTTURN::Run_Detached_Turn(*second, *other_ai, context));
    DOCTEST_CHECK(world.stardate == 35001);
    DOCTEST_CHECK(second->stardate == world.stardate);
    DOCTEST_CHECK(world.history_metadata.next_sample == 1);
    DOCTEST_CHECK(world.players[human.id].population_history[0] >= 1);
    DOCTEST_CHECK(world.players[human.id].bc + 30 == second->players[human.id].bc);
    DOCTEST_CHECK(world.ships.at(guardian).status == 5);
    DOCTEST_CHECK(second->ships.at(guardian).status == 5);
    if (native) {
        DOCTEST_CHECK(world.antarans.offensive_deployed[HULL_FRIGATE] == 0);
        DOCTEST_CHECK(second->antarans.offensive_deployed[HULL_FRIGATE] == 0);
        DOCTEST_CHECK(world.report_progress.something_interesting_happened[human.id] == 1);
        DOCTEST_CHECK(world.colonies.at(home.colony).owner == human);
    }
    DOCTEST_CHECK(world.random_seed != 0);
    DOCTEST_CHECK(world.random_seed == second->random_seed);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "automated battle search preserves encounter order and the post-combat discovery census") {
    constexpr game::id_player defender{0}, eliminated{1};
    constexpr game::owner_slot raider{NONPLAYER_SHIP_TYPE_ANTARAN};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    world.stardate = 35100;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    world.message_capacity[defender.id] = 8;
    world.players[defender.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    world.players[eliminated.id].home_planet_id = game::NO_PLANET;
    const auto first = Add_Colony_(world, defender);
    const auto second = Add_Colony_(world, defender);
    const auto anomalous = Add_Colony_(world, defender);
    world.players[defender.id].home_planet_id = first.planet;
    world.events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    world.events.records[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = anomalous.star};
    test::s_saved_value rewards{COMBFIND::system_discovery_bc};
    COMBFIND::system_discovery_bc.space_debris = 40;
    ship_slots::Resize(world, 6);
    for (int row = 0; row < 3; ++row) {
        const auto star = world.star_order[row];
        world.stars.at(star).x = 120 * row;
        world.stars.at(star).system_special = SYSTEM_SPECIAL_SPACE_DEBRIS;
        s_ship_data ship{.id = game::id_ship{90000u + 2u * static_cast<uint32_t>(row)}};
        ship.owner = factions::From_Player(defender);
        ship.officer_id = game::NO_LEADER;
        ship.d.ship_type = SHIP_TYPE_COMBAT;
        ship.d.size = HULL_FRIGATE;
        ship.d.ftl_type = DRIVE_NUCLEAR_DRIVE;
        ship.x = world.stars.at(star).x;
        ship.position.Set({game::e_ship_location::at_star, star});
        ship_slots::Put(world, 2 * row, ship);
        ship.id = game::id_ship{ship.id.id + 1};
        ship.owner = raider;
        ship_slots::Put(world, 2 * row + 1, ship);
    }
    game::current_state = world;
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto live_seed = game_random::Get_Random_Seed();

    bool stop = false;
    DOCTEST_SUBCASE("schedule all eligible encounters") {}
    DOCTEST_SUBCASE("stop after the first encounter and still finalize") {
        stop = true;
        ++world.stardate;
    }

    const auto ai = std::make_unique<AIDATA::s_state>();
    const auto resolve = +[](game::s_game_state& state, const COMBFIND::s_scheduled_encounter& encounter,
                             COMBFIND::s_star_presence& presence) {
        const auto row = game::Destination_Row(state, encounter.destination);
        DOCTEST_REQUIRE((row == 0 || row == 1));
        DOCTEST_CHECK(state.random_seed == (row == 1 ? 3596950572u : 1051550459u));
        DOCTEST_CHECK(encounter.attacker.code == NONPLAYER_SHIP_TYPE_ANTARAN);
        DOCTEST_CHECK(encounter.defender == game::owner_slot{0});
        DOCTEST_CHECK(state.players[0].last_attacker == encounter.attacker);
        DOCTEST_CHECK(presence.players[0].colony_count == 1);
        DOCTEST_CHECK(presence.players[0].has_player == 1);
        DOCTEST_CHECK(COMBFIND::s_scoped_combat_selection::Get() == nullptr);
        const game::id_ship fleet[]{state.ship_slots[2 * row + 1]};
        s_battle_results results{};
        const COMBFIND::s_colony_victory_effects effects{
            .bombard = [](game::s_game_state&, s_combat_bomb_result&) {},
        };
        DOCTEST_REQUIRE(COMBFIND::Resolve_Automated_Colony_Victory(state, fleet, encounter.attacker,
            encounter.colony, presence, results, {}, effects));
        DOCTEST_CHECK(presence.nonplayer == 0);
        // Leave the combat census intact while queuing a strategic retreat.
        ship_slots::At(state, 2 * row).status = 9;
        return state.stardate == 35101 ? COMBFIND::e_search_progress::stop_search : COMBFIND::e_search_progress::continue_search;
    };
    COMBFIND::Resolve_Automated_Battles(world, *ai, {}, resolve);

    DOCTEST_CHECK(ship_slots::At(world, 0).status == (stop ? 0 : 5));
    DOCTEST_CHECK(ship_slots::At(world, 2).status == 5);
    DOCTEST_CHECK(ship_slots::At(world, 4).status == 0);
    DOCTEST_CHECK(world.players[defender.id].bc == (stop ? 40 : 80));
    DOCTEST_CHECK(world.stars.at(first.star).system_special == (stop ? SYSTEM_SPECIAL_SPACE_DEBRIS : 50));
    DOCTEST_CHECK(world.stars.at(second.star).system_special == 50);
    DOCTEST_CHECK(world.stars.at(anomalous.star).system_special == SYSTEM_SPECIAL_SPACE_DEBRIS);
    DOCTEST_CHECK(world.players[defender.id].last_attacker == game::NO_OWNER);
    DOCTEST_CHECK(world.players[eliminated.id].eliminated == 1);
    DOCTEST_CHECK(world.random_seed == (stop ? 229283573u : 551188310u));
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "strategic fleet combat settles losses and Artemis interception in the supplied world") {
    constexpr game::id_player attacker{0}, defender{1};
    constexpr game::id_ship attack_ship{90000}, defend_ship{90001};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    world.rules.strategic_combat_flag = 1;
    world.next_star_id = 70000;
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    const game::s_star_destination destination{game::e_star_destination::star, *star};
    auto& frigate = TECHDATA::hull_data[HULL_FRIGATE];
    auto& destroyer = TECHDATA::hull_data[HULL_DESTROYER];
    auto& missile = TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE];
    auto& armor = TECHDATA::armor[ARMOR_TITANIUM_ARMOR];
    auto& shield = TECHDATA::shields[SHIELD_NO_SHIELD];
    test::s_saved_value save_frigate{frigate}, save_destroyer{destroyer};
    test::s_saved_value save_missile{missile};
    test::s_saved_value save_armor{armor};
    test::s_saved_value save_shield{shield};
    test::s_saved_value save_net{CMBTFIR2::artemis_system_net};
    frigate.strat_hits = destroyer.strat_hits = 40;
    frigate.strat_missile = 1;
    destroyer.strat_missile = 0;
    frigate.strat_beam = destroyer.strat_beam = 0;
    missile.strat_max_damage = 80;
    armor.ships_bonus = shield.shield_class = 0;
    CMBTFIR2::artemis_system_net.trigger_chance[HULL_FRIGATE] = 100;

    ship_slots::Resize(world, 2);
    s_ship_data ship{.id = attack_ship};
    ship.owner = factions::From_Player(attacker);
    ship.officer_id = game::NO_LEADER;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = HULL_FRIGATE;
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship_slots::Put(world, 0, ship);
    ship.id = defend_ship;
    ship.owner = factions::From_Player(defender);
    ship.d.size = HULL_DESTROYER;
    ship_slots::Put(world, 1, ship);
    auto intercepted = std::make_unique<game::s_game_state>(world);
    intercepted->stars.at(*star).has_artemis_net.set(defender);
    const auto before_intercept = std::make_unique<game::s_game_state>(*intercepted);
    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto live_queue = MOX::qcombat_data;
    const auto live_count = MOX::combat_total_ship_count;
    const game::id_ship attackers[]{attack_ship}, defenders[]{defend_ship};

    DOCTEST_CHECK(COMBAT::Strategic_Combat(world, attackers, defenders, destination, game::NO_COLONY) == 1);
    DOCTEST_CHECK(world.ships.at(attack_ship).status == 0);
    DOCTEST_CHECK(world.ships.at(defend_ship).status == 5);
    DOCTEST_CHECK(world.random_seed == 2802067423u); // Target, missile roll, return target.
    DOCTEST_CHECK(*intercepted == *before_intercept);

    DOCTEST_CHECK(COMBAT::Strategic_Combat(*intercepted, attackers, defenders, destination, game::NO_COLONY) == -1);
    DOCTEST_CHECK(intercepted->ships.at(attack_ship).status == 5);
    DOCTEST_CHECK(intercepted->ships.at(defend_ship) == ship); // Defender never loaded.
    DOCTEST_CHECK(intercepted->random_seed == 3554416254u); // Artemis trigger and damage.
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
    DOCTEST_CHECK(MOX::qcombat_data == live_queue);
    DOCTEST_CHECK(MOX::combat_total_ship_count == live_count);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "strategic bombardment loads each world's fleet and generates hits without applying casualties") {
    constexpr game::id_player attacker{0}, defender{1};
    constexpr game::id_ship bomber{90000}, in_transit{90001};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    world.rules.strategic_combat_flag = 1;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    const auto target = Add_Colony_(world, defender);
    auto& colony = world.colonies.at(target.colony);
    colony.n_pops = 2;
    world.players[defender.id].home_planet_id = target.planet;
    world.players[attacker.id].home_planet_id = game::NO_PLANET;

    auto& hull = TECHDATA::hull_data[HULL_FRIGATE];
    auto& nuclear = TECHDATA::weapons[WEAPON_NUCLEAR_BOMB];
    auto& antimatter = TECHDATA::weapons[WEAPON_ANTI_MATTER_BOMB];
    test::s_saved_value saved_hull{hull};
    test::s_saved_value saved_nuclear{nuclear};
    test::s_saved_value saved_antimatter{antimatter};
    test::s_saved_value saved_shield{TECHDATA::shields[SHIELD_NO_SHIELD]};
    hull.strat_missile = hull.strat_beam = 0;
    hull.strat_bomb = 1;
    nuclear.type = antimatter.type = WEAPON_TYPE_BOMB;
    nuclear.tech_app_id = TECH_APP_NUCLEAR_BOMB;
    antimatter.tech_app_id = TECH_APP_ANTI_MATTER_BOMB;
    nuclear.strat_min_damage = nuclear.strat_max_damage = 40;
    antimatter.strat_min_damage = antimatter.strat_max_damage = 80;
    TECHDATA::shields[SHIELD_NO_SHIELD].shield_class = 0;
    world.players[attacker.id].tech_applications[TECH_APP_NUCLEAR_BOMB] = TECH_RESEARCH_STATUS_RESEARCHED;

    s_ship_data ship{.id = bomber};
    ship.owner = factions::From_Player(attacker);
    ship.officer_id = game::NO_LEADER;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = HULL_FRIGATE;
    ship.position.Set({game::e_ship_location::at_star, target.star});
    ship_slots::Resize(world, 2);
    ship_slots::Put(world, 0, ship);
    ship.id = in_transit;
    ship.status = 1;
    ship.position.Set({game::e_ship_location::in_flight, target.star});
    ship_slots::Put(world, 1, ship);

    auto advanced = std::make_unique<game::s_game_state>(world);
    advanced->players[attacker.id].tech_applications[TECH_APP_ANTI_MATTER_BOMB] = TECH_RESEARCH_STATUS_RESEARCHED;
    const auto advanced_before = std::make_unique<game::s_game_state>(*advanced);
    const auto colony_before = colony;
    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto live_queue = MOX::qcombat_data;
    const auto live_count = MOX::combat_total_ship_count;
    const auto live_target = MOX::cmbt_colony_id;

    s_combat_bomb_result basic{};
    basic.attacker = factions::From_Player(attacker);
    basic.colony_id = target.colony;
    auto improved = basic;
    COMBAT::Strategic_Bombardment(world, basic);
    DOCTEST_CHECK(int(basic.bomb_hits_remaining) == 3);
    DOCTEST_CHECK(world.random_seed == 2802067423u); // Three fixed-damage bomb volleys.
    DOCTEST_CHECK(*advanced == *advanced_before);
    COMBAT::Strategic_Bombardment(*advanced, improved);
    DOCTEST_CHECK(int(improved.bomb_hits_remaining) == 6);
    DOCTEST_CHECK(advanced->random_seed == world.random_seed);
    DOCTEST_CHECK(improved.is_planetary_hit == 1);
    DOCTEST_CHECK(improved.bio_hits_remaining == 0);
    DOCTEST_CHECK(colony == colony_before);
    DOCTEST_CHECK(advanced->colonies.at(target.colony) == colony_before);
    DOCTEST_CHECK(world.ships.at(in_transit) == ship);

    BOMB::Apply_Bomb_Hits(*advanced, improved);
    DOCTEST_CHECK(improved.colony_wiped_out == 1);
    DOCTEST_CHECK(advanced->colonies.at(target.colony).n_pops == 0);
    DOCTEST_CHECK(colony == colony_before);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
    DOCTEST_CHECK(MOX::qcombat_data == live_queue);
    DOCTEST_CHECK(MOX::combat_total_ship_count == live_count);
    DOCTEST_CHECK(MOX::cmbt_colony_id == live_target);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "automated colony victory resolves surrender, invasion and monster aftermath in the supplied world") {
    constexpr game::id_player attacker{0}, defender{1};
    constexpr game::id_ship key{90000};
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    world.rules.game_difficulty = GAME_DIFFICULTY_HARD;
    world.stardate = 35000;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    const auto source = Add_Colony_(world, attacker);
    const auto target = Add_Colony_(world, defender);
    const auto capital = Add_Colony_(world, defender);
    world.stars.at(target.star).x = 90;
    world.stars.at(capital.star).x = 180;
    for (auto& [id, star] : world.stars) std::ranges::fill(star.surrender_to, game::star_surrender_order::None());
    world.players[attacker.id].home_planet_id = source.planet;
    world.players[defender.id].home_planet_id = capital.planet;
    auto& player = world.players[attacker.id];
    auto& victim = world.players[defender.id];
    player.ship_range = 20;
    player.treaty[defender.id] = victim.treaty[attacker.id] = 6;
    player.contact[defender.id] = victim.contact[attacker.id] = 1;
    player.objectives = victim.objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    auto& colony = world.colonies.at(target.colony);
    auto& planet = world.planets.at(target.planet);
    planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
    planet.climate = PLANET_CLIMATE_TERRAN;
    planet.size = PLANET_SIZE_MEDIUM;
    planet.food_per_farmer = 8;
    colony.n_pops = 2;
    colony.pop[0] = colony.pop[1] = {.group = 1, .profession = POP::PROF_FARMER, .assigned = true, .original_owner = defender};
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    s_ship_data ship{.id = key};
    ship.owner = factions::From_Player(attacker);
    ship.d.ship_type = SHIP_TYPE_TRANSPORT;
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, target.star});
    ship_slots::Resize(world, 1);
    ship_slots::Put(world, 0, ship);
    const game::id_ship fleet[]{key};
    COMBFIND::s_star_presence presence{};
    presence.players[defender.id].colony_count = 1;
    s_battle_results results{};
    const game::s_tech_grant_context tech_grant{};
    game::current_state = world;
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    DOCTEST_SUBCASE("a chosen bombing result cannot consume a replacement colony") {
        results.bomb.attacker = ship.owner;
        results.bomb.colony_id = target.colony;
        results.bomb.colony_wiped_out = 1;
        using choice = COMBFIND::e_colony_choice;
        const auto before = std::make_unique<game::s_game_state>(world);
        DOCTEST_CHECK_FALSE(COMBFIND::Apply_Chosen_Colony_Outcome(world, {target.colony, capital.planet, target.star, defender},
            attacker, fleet, choice::bombing_result, presence, results, tech_grant));
        DOCTEST_CHECK(world == *before);
        DOCTEST_REQUIRE(COMBFIND::Apply_Chosen_Colony_Outcome(world, {target.colony, target.planet, target.star, defender},
            attacker, fleet, choice::bombing_result, presence, results, tech_grant));
        DOCTEST_CHECK_FALSE(world.colonies.contains(target.colony));
        DOCTEST_CHECK(world.colonies.contains(capital.colony));
        DOCTEST_CHECK(presence.players[defender.id].colony_count == 0);
    }

    DOCTEST_SUBCASE("an eligible defender offers the system without using the hits or transports") {
        const COMBFIND::s_colony_victory_effects effects{
            .bombard = [](game::s_game_state&, s_combat_bomb_result& bomb) { bomb.bomb_hits_remaining = 4; },
        };
        DOCTEST_REQUIRE(COMBFIND::Resolve_Automated_Colony_Victory(world, fleet, ship.owner, target.colony,
            presence, results, tech_grant, effects));
        DOCTEST_CHECK(world.stars.at(target.star).surrender_to[defender.id].Proposed_Recipient() == attacker);
        DOCTEST_CHECK(colony.owner == defender);
        DOCTEST_CHECK(colony.n_pops == 2);
        DOCTEST_CHECK(world.ships.at(key).status == 0);
        DOCTEST_CHECK(presence.players[defender.id].colony_count == 1);
        DOCTEST_CHECK(world.random_seed == 0);
    }

    DOCTEST_SUBCASE("a biological hit precedes a transport invasion when surrender is unavailable") {
        victim.objectives = PLAYER_OBJECTIVE_HUMAN;
        victim.traits[TRAIT_GROUND_COMBAT_BONUS] = -120;
        player.traits[TRAIT_GROUND_COMBAT_BONUS] = 120;
        test::s_saved_value capacity{COLCALC::population_capacity};
        COLCALC::population_capacity.size[PLANET_SIZE_MEDIUM] = 12;
        std::ranges::fill(COLCALC::population_capacity.climate, 100);
        const COMBFIND::s_colony_victory_effects effects{
            .bombard = [](game::s_game_state&, s_combat_bomb_result& bomb) { bomb.bio_hits_remaining = 1; },
        };
        DOCTEST_REQUIRE(COMBFIND::Resolve_Automated_Colony_Victory(world, fleet, ship.owner, target.colony,
            presence, results, tech_grant, effects));
        DOCTEST_CHECK(results.bomb.bio_pop_killed == 1);
        DOCTEST_CHECK(colony.owner == attacker);
        DOCTEST_CHECK(colony.n_pops == 1);
        DOCTEST_CHECK(victim.colony_war_losses[attacker.id] == 12);
        DOCTEST_CHECK(world.ships.at(key).status == 5);
        DOCTEST_CHECK(presence.players[attacker.id].colony_count == 1);
        DOCTEST_CHECK(presence.players[defender.id].colony_count == 0);
    }

    DOCTEST_SUBCASE("amoeba bombardment retires the monster and leaves the planet toxic") {
        test::s_saved_value stay{COMBFIND::monsters_stay};
        COMBFIND::monsters_stay = false;
        world.ships.at(key).owner = game::owner_slot{NONPLAYER_SHIP_TYPE_AMOEBA};
        world.events.records[EVENT_SPACE_AMOEBA].status = 2;
        const COMBFIND::s_colony_victory_effects effects{
            .bombard = [](game::s_game_state&, s_combat_bomb_result& bomb) { DOCTEST_CHECK(int(bomb.bomb_hits_remaining) == 20); },
        };
        DOCTEST_REQUIRE(COMBFIND::Resolve_Automated_Colony_Victory(world, fleet, world.ships.at(key).owner,
            target.colony, presence, results, tech_grant, effects));
        DOCTEST_CHECK(results.bomb.colony_wiped_out == 1);
        DOCTEST_CHECK(!world.colonies.contains(target.colony));
        DOCTEST_CHECK(planet.climate == PLANET_CLIMATE_TOXIC);
        DOCTEST_CHECK(planet.food_per_farmer == 0);
        DOCTEST_CHECK(world.ships.at(key).status == 5);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "event scheduling uses the supplied cooldown, victim, and colony roster") {
    constexpr game::id_player victim{2};
    constexpr uint8_t comet = EVENT_COMET + 1;
    test::s_saved_value saved_delay{EVENTS::all_events_delay};
    test::s_saved_value saved_cooldown{EVENTS::between_events_delay};
    test::s_saved_value saved_roll{EVENTS::event_roll};
    test::s_saved_value saved_override{EVENTS::force_event_type};
    EVENTS::all_events_delay = 0;
    EVENTS::between_events_delay = 7;
    EVENTS::event_roll.all_events = 1;
    EVENTS::force_event_type = EVENT_DONATION + 1; // Not the detached caller's override.

    auto world = std::make_unique<game::s_game_state>();
    auto& state = *world;
    state.player_count = 3;
    state.stardate = 35060;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.rules.random_events = 1;
    state.events.last_event_stardate = 35000;
    state.events.delay_count = 7;
    state.players[0].total_pop = 5;
    state.players[1].total_pop = 15;
    state.players[2].total_pop = 25;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    const auto keys = Add_Colony_(state, victim);

    auto cooling = std::make_unique<game::s_game_state>(state);
    cooling->events.delay_count = 0;
    auto sheltered = std::make_unique<game::s_game_state>(state);
    sheltered->colonies.at(keys.colony).buildings[BUILDING_CAPITOL] = 1;
    auto cooling_expected = std::make_unique<game::s_game_state>(*cooling);
    cooling_expected->events.delay_count = 1;
    cooling_expected->random_seed = 12345u;
    const auto sheltered_before = std::make_unique<game::s_game_state>(*sheltered);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    EVENTS::Determine_Event(state, comet);
    const auto& event = state.events.records[EVENT_COMET];
    DOCTEST_CHECK(event.player == victim);
    DOCTEST_CHECK(event.colony_target == keys.colony);
    DOCTEST_CHECK(event.status == 1);
    DOCTEST_CHECK(event.amount == 130);
    DOCTEST_CHECK(event.max_amount == 130);
    DOCTEST_CHECK(event.turn_count == 12);
    DOCTEST_CHECK(state.events.last_event_stardate == 35060);
    DOCTEST_CHECK(state.events.delay_count == 0);
    DOCTEST_CHECK(state.events.records[EVENT_EMPIRE_GROWN_IN_STRENGTH].player == victim);
    DOCTEST_CHECK(state.events.records[EVENT_EMPIRE_GROWN_IN_STRENGTH].status == 6);
    // Due roll, candidate roll, weighted victim, colony choice, size, ETA, ranking roll.
    DOCTEST_CHECK(state.random_seed == 1051550459u);
    DOCTEST_CHECK(*sheltered == *sheltered_before);

    EVENTS::Determine_Event(*cooling, comet);
    DOCTEST_CHECK(*cooling == *cooling_expected); // Still consumes the due roll.

    EVENTS::Determine_Event(*sheltered, comet);
    DOCTEST_CHECK(sheltered->events.records[EVENT_COMET].status == 0);
    DOCTEST_CHECK(sheltered->events.records[EVENT_COMET].player == game::NO_PLAYER);
    DOCTEST_CHECK(sheltered->events.last_event_stardate == 35060);
    DOCTEST_CHECK(sheltered->events.delay_count == 0); // Target failure follows cooldown reset.
    DOCTEST_CHECK(sheltered->random_seed == 3596950572u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "planetary impacts resolve disaster and orbital damage in the supplied world") {
    constexpr game::id_player owner{0}, attacker{1};
    auto quake = std::make_unique<game::s_game_state>();
    quake->player_count = 2;
    quake->next_star_id = 70000;
    quake->next_planet_id = 71000;
    quake->next_colony_id = 72000;
    quake->message_capacity[owner.id] = 4;
    const auto keys = Add_Colony_(*quake, owner);
    quake->players[owner.id].home_planet_id = keys.planet;
    quake->players[attacker.id].home_planet_id = game::NO_PLANET;
    auto& colony = quake->colonies.at(keys.colony);
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.buildings[BUILDING_RESEARCH_LAB] = 1;
    const s_colony_pop resident{.group = 0, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = owner};
    const s_colony_pop android{.group = POP::RACE_ANDROID, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = owner};
    colony.pop[0] = resident;
    auto accident = std::make_unique<game::s_game_state>(*quake);
    auto bombardment = std::make_unique<game::s_game_state>(*quake);
    quake->events.records[EVENT_EARTHQUAKE] = {.player = owner, .status = 1, .colony_target = keys.colony};

    auto& industrial_colony = accident->colonies.at(keys.colony);
    industrial_colony.buildings[BUILDING_RESEARCH_LAB] = 0;
    industrial_colony.n_pops = 5;
    std::fill_n(industrial_colony.pop + 1, 4, android);
    accident->events.records[EVENT_INDUSTRIAL_ACCIDENT] = {.player = owner, .status = 1, .planet_target = keys.planet};

    auto& defended = bombardment->colonies.at(keys.colony);
    defended.n_pops = 2;
    defended.pop[1] = android;
    defended.military[0] = 1;
    const auto orbital_before = std::make_unique<game::s_game_state>(*bombardment);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const game::s_tech_grant_context context{};
    const EVENTS::s_event_effects effects{}; // No monster events in these worlds.

    EVENTS::Event_Twiddle(*quake, context, effects);
    DOCTEST_CHECK(colony.buildings[BUILDING_RESEARCH_LAB] == 0);
    DOCTEST_CHECK(colony.n_pops == 1);
    DOCTEST_CHECK(quake->events.records[EVENT_EARTHQUAKE].status == 5);
    DOCTEST_CHECK(quake->events.records[EVENT_EARTHQUAKE].amount == 0);
    DOCTEST_CHECK(quake->events.records[EVENT_EARTHQUAKE].max_amount == 1);
    DOCTEST_CHECK(quake->random_seed == 2802067423u);

    EVENTS::Event_Twiddle(*accident, context, effects);
    DOCTEST_CHECK(industrial_colony.n_pops == 3);
    for (int i = 0; i < industrial_colony.n_pops; ++i) DOCTEST_CHECK(POP::Is_Android(industrial_colony.pop[i]));
    DOCTEST_CHECK(accident->events.records[EVENT_INDUSTRIAL_ACCIDENT].status == 5);
    DOCTEST_CHECK(accident->random_seed == 229283573u);
    DOCTEST_CHECK(*bombardment == *orbital_before);

    s_combat_bomb_result result{};
    result.attacker = factions::From_Player(attacker);
    result.colony_id = keys.colony;
    result.bio_hits_remaining = 2;
    result.bomb_hits_remaining = 2;
    BOMB::Apply_Bomb_Hits(*bombardment, result);
    DOCTEST_CHECK(int(result.infantry_killed) == 1);
    DOCTEST_CHECK(int(result.bio_pop_killed) == 1);
    DOCTEST_CHECK(int(result.population_killed) == 2);
    DOCTEST_CHECK(result.buildings_destroyed[BUILDING_RESEARCH_LAB] == 1);
    DOCTEST_CHECK(int(result.total_hits_processed) == 2);
    DOCTEST_CHECK(result.colony_wiped_out == 1);
    DOCTEST_CHECK(int(bombardment->players[owner.id].colony_war_losses[attacker.id]) == 11);
    DOCTEST_CHECK(bombardment->random_seed == 3256818826u);
    DOCTEST_REQUIRE(bombardment->colonies.contains(keys.colony));
    BOMB::Destroy_Colony(*bombardment, keys.colony, 1);
    DOCTEST_CHECK(!bombardment->colonies.contains(keys.colony));
    DOCTEST_CHECK(bombardment->planets.at(keys.planet).colony_id == game::NO_COLONY);
    DOCTEST_REQUIRE(bombardment->message_count[owner.id] == 1);
    const auto notice = bombardment->messages[0].View();
    DOCTEST_CHECK(notice.msg_type == MSG_TYPE_LOST_COLONY);
    DOCTEST_CHECK(notice.u.lost_colony.planet_id.get() == keys.planet);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(test::s_game_state, "event progression preserves effect timing and RNG in detached worlds") {
    constexpr game::id_player initial_victim{0}, next_victim{2};
    test::s_saved_value saved_virus{EVENTS::computer_virus};
    EVENTS::computer_virus = {1, 5};

    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 3;
    first->stardate = 35060;
    first->next_star_id = 70000;
    first->next_planet_id = 71000;
    first->next_colony_id = 72000;
    const auto keys = Add_Colony_(*first, initial_victim);
    first->players[0].home_planet_id = keys.planet;
    first->players[0].total_pop = 20;
    first->players[1].total_pop = 5;
    first->players[2].total_pop = 15;
    first->players[0].bc = 10;
    first->players[0].research_accumulated = 40;
    first->planets.at(keys.planet).mineral_class = MINERAL_RESOURCE_ABUNDANT;

    auto& events = first->events.records;
    events[EVENT_COMET] = {.player = initial_victim, .status = 1, .turn_count = 1,
        .amount = 10, .max_amount = 10, .colony_target = keys.colony};
    events[EVENT_COMPUTER_VIRUS] = {.player = initial_victim, .status = 1};
    events[EVENT_DONATION] = {.player = initial_victim, .status = 1, .target_id = 30};
    events[EVENT_MINERAL_DEPOSIT] = {.status = 1, .planet_target = keys.planet};
    events[EVENT_SPACE_EEL] = {.status = 1, .star_target = keys.star};
    events[EVENT_WARP_BEAST] = {.player = initial_victim, .status = 2};

    auto second = std::make_unique<game::s_game_state>(*first);
    const auto pending_comet = events[EVENT_COMET];
    second->events.records = {};
    second->events.records[EVENT_COMET] = pending_comet;
    second->events.records[EVENT_COMET].status = 4;
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    const EVENTS::s_event_effects effects{
        .spawn_monster = [](game::s_game_state& state, int16_t type, game::id_star target) {
            DOCTEST_CHECK(type == NONPLAYER_SHIP_TYPE_EEL);
            DOCTEST_CHECK(target == game::id_star{70000});
            DOCTEST_CHECK(state.events.records[EVENT_SPACE_EEL].status == 6);
            state.events.records[EVENT_SPACE_EEL].target_id = 44;
        },
        .attack_with_warp_beast = [](game::s_game_state& state, game::id_player victim) {
            DOCTEST_CHECK(victim == game::id_player{0});
            DOCTEST_CHECK(state.players[victim.id].bc == 40); // The donation has already run.
            state.players[victim.id].bc -= 7;
        },
    };
    const game::s_tech_grant_context tech_grant{first->rules.game_difficulty, 0, first->stardate, 0, false};
    EVENTS::Event_Twiddle(*first, tech_grant, effects);
    DOCTEST_CHECK(events[EVENT_COMET].status == 6);
    DOCTEST_CHECK(events[EVENT_COMET].turn_count == 1);
    DOCTEST_CHECK(first->colonies.at(keys.colony).n_pops == 1);
    DOCTEST_CHECK(first->players[0].bc == 33);
    DOCTEST_CHECK(first->players[0].research_accumulated == 34);
    DOCTEST_CHECK(int(first->planets.at(keys.planet).mineral_class) == MINERAL_RESOURCE_ULTRA_RICH);
    DOCTEST_CHECK(events[EVENT_DONATION].status == 5);
    DOCTEST_CHECK(events[EVENT_SPACE_EEL].target_id == 44);
    DOCTEST_CHECK(events[EVENT_WARP_BEAST].player == next_victim);
    DOCTEST_CHECK(events[EVENT_WARP_BEAST].turn_count == 1);
    DOCTEST_CHECK(first->random_seed == 3554416254u); // Virus and victim selection.
    DOCTEST_CHECK(*second == *second_before);

    const auto first_after = std::make_unique<game::s_game_state>(*first);
    EVENTS::Event_Twiddle(*second, tech_grant, effects);
    DOCTEST_CHECK(second->colonies.at(keys.colony).n_pops == 0);
    DOCTEST_CHECK(second->events.records[EVENT_COMET].status == 5);
    DOCTEST_CHECK(second->events.records[EVENT_COMET].turn_count == 0);
    DOCTEST_CHECK(second->random_seed == 2802067423u); // The reminder roll still runs after impact.
    EVENTS::Event_Twiddle(*second, tech_grant, effects);
    DOCTEST_CHECK(second->events.records[EVENT_COMET].status == 3);
    DOCTEST_CHECK(second->random_seed == 2802067423u);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(game::current_state == *live_before);
}
