#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/officer.h"
#include "game/report.h"

namespace TEST_REPORT {
    extern bool gnn_ready, interactive_diplomacy;
    extern int gnn_calls;
    extern int request_order, dialog_order, end_order, update_count;
    extern int16_t requested_player, dialog_player;
    extern int movie_calls, room_calls;
    extern int16_t room_message;
    extern int evolutionary_calls, discovery_calls;
    extern int16_t evolutionary_player, discovery_star;
    extern uint8_t discovery_special;
    extern int science_calls, science_kind;
    extern uint16_t science_tech;
    extern int16_t science_source;
    extern std::string message;
    extern int8_t level_report_result, level_report_show;
    extern int level_report_calls;
    extern int16_t level_report_player;
    extern int16_t relocation_destination;
    extern bool relocation_allowed;
    extern int move_attempts, move_calls, recalculation_calls, autosave_calls;
    extern int16_t moved_ship, moved_destination;
    extern int16_t colonizable_planet_count;
    extern int16_t confirmation_result;
    extern game::id_planet selected_planet;
    extern int scrapped_bases;
    extern void (*on_confirmation)(game::s_game&);
    extern bool accept_officer_offer;
    extern game::id_ship cleared_auto_colonization_ship;
    extern bool founding_succeeds;
    extern int founding_attempts;
    extern int colony_assets_consumed;
    extern game::id_planet colonized_planet;

    void Reset_(game::s_game_state& world);
    void Add_Colony_Ship_(game::s_game_state& world);
    void Add_Colony_Base_(game::s_game_state& world);
}

namespace {
    struct s_report_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& state = owner.world;
        test_ships::s_rows ships{state};
        test_stars::Slots<MAX_STARS> stars{state};
        test_colonies::Slots<MAX_COLONIES> colonies{state};

        void Reset() { TEST_REPORT::Reset_(state); }
    };
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "GNN probes do not consume a notification and display happens once per player") {
    Reset();
    TEST_REPORT::gnn_ready = true;
    DOCTEST_CHECK(REPORT::Has_GNN(owner, game::id_player{0}, false) == 7);
    DOCTEST_CHECK(TEST_REPORT::gnn_calls == 0);
    DOCTEST_CHECK(REPORT::Has_GNN(owner, game::id_player{0}, true) == 7);
    DOCTEST_CHECK(TEST_REPORT::gnn_calls == 1);
    DOCTEST_CHECK(REPORT::Has_GNN(owner, game::id_player{0}, true) == 0);
    DOCTEST_CHECK(REPORT::Has_GNN(owner, game::id_player{1}, true) == 7);
    DOCTEST_CHECK(TEST_REPORT::gnn_calls == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "interactive diplomacy waits for network permission before consuming the message") {
    Reset();
    state.player_count = 2;
    MOX::game_type = 2;
    auto& message = state.players[1].diplomacy_message[0];
    message = 10;
    DOCTEST_CHECK(REPORT::Has_Diplomacy_Messages(owner, game::id_player{0}, false) == 5);
    DOCTEST_CHECK(TEST_REPORT::request_order == 0);
    DOCTEST_CHECK((message == 10));
    DOCTEST_CHECK(REPORT::Has_Diplomacy_Messages(owner, game::id_player{0}, true) == 5);
    DOCTEST_CHECK(TEST_REPORT::requested_player == 1);
    DOCTEST_CHECK(TEST_REPORT::dialog_player == 1);
    DOCTEST_CHECK(TEST_REPORT::request_order < TEST_REPORT::dialog_order);
    DOCTEST_CHECK(TEST_REPORT::dialog_order < TEST_REPORT::end_order);
    DOCTEST_CHECK(TEST_REPORT::update_count == 1);
    DOCTEST_CHECK((message == 0));
    Reset();
    state.player_count = 2;
    MOX::game_type = 2;
    message = 10;
    TEST_REPORT::interactive_diplomacy = false;
    DOCTEST_CHECK(REPORT::Has_Diplomacy_Messages(owner, game::id_player{0}, true) == 5);
    DOCTEST_CHECK(TEST_REPORT::dialog_player == 1);
    DOCTEST_CHECK(TEST_REPORT::request_order == 0);
    DOCTEST_CHECK(TEST_REPORT::end_order == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "Antaran notifications choose a movie or a targeted room only once") {
    Reset();
    state.stardate = 35001;
    state.antarans.invasion_stardate = 35000;
    DOCTEST_CHECK(REPORT::Antarans(owner, game::id_player{0}, 0) == 6);
    DOCTEST_CHECK(TEST_REPORT::movie_calls == 0);
    DOCTEST_CHECK(REPORT::Antarans(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(TEST_REPORT::movie_calls == 1);
    DOCTEST_CHECK(REPORT::Antarans(owner, game::id_player{0}, 1) == 0);
    Reset();
    state.stardate = 35001;
    state.antarans.invasion_stardate = 35000;
    ships[0].owner = factions::From_Legacy(MAX_PLAYERS);
    ships[0].status = 1;
    ships[0].position.Set({game::e_ship_location::in_flight, game::id_star{0}});
    ships[0].turns_left = 3;
    stars[0].has_colony = game::player_bitmap::From_Byte(1);
    state.random_seed = 650;
    DOCTEST_CHECK(REPORT::Antarans(owner, game::id_player{0}, 1) == 6);
    DOCTEST_CHECK(TEST_REPORT::room_calls == 1);
    DOCTEST_CHECK(TEST_REPORT::room_message == 0);
    DOCTEST_CHECK(TEST_REPORT::movie_calls == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "discovery and evolutionary prompts preserve query-only behavior") {
    Reset();
    state.players[0].tech_applications[TECH_APP_EVOLUTIONARY_MUTATION] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(REPORT::Has_Evolutionary_Upgrade(owner, game::id_player{0}, 0) == 1);
    DOCTEST_CHECK(TEST_REPORT::evolutionary_calls == 0);
    DOCTEST_CHECK(REPORT::Has_Evolutionary_Upgrade(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(TEST_REPORT::evolutionary_player == 0);
    DOCTEST_CHECK(TEST_REPORT::evolutionary_calls == 1);
    DOCTEST_CHECK(REPORT::Has_Evolutionary_Upgrade(owner, game::id_player{0}, 1) == 0);
    stars[0].just_visited = game::player_bitmap::From_Byte(1);
    stars[0].system_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
    DOCTEST_CHECK(REPORT::Explored_New_Star(owner, game::id_player{0}, 0) == 1);
    DOCTEST_CHECK(TEST_REPORT::discovery_calls == 0);
    DOCTEST_CHECK(REPORT::Explored_New_Star(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(TEST_REPORT::discovery_star == 0);
    DOCTEST_CHECK(TEST_REPORT::discovery_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS);
    DOCTEST_CHECK(TEST_REPORT::discovery_calls == 1);
    DOCTEST_CHECK((stars[0].just_visited.none()));
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "technology reports dispatch their payload before being consumed") {
    Reset();
    REPORT::Add_Report(state, Make_Report(game::id_player{0},
        s_report_steal{game::NO_PLAYER, game::id_player{1}, TECH_APP_NUCLEAR_DRIVE}));
    DOCTEST_CHECK(REPORT::Has_Report(owner, game::id_player{0}, false) == 1);
    DOCTEST_CHECK(TEST_REPORT::science_calls == 0);
    DOCTEST_CHECK(REPORT::Has_Report(owner, game::id_player{0}, true) == 2);
    DOCTEST_CHECK(TEST_REPORT::science_kind == 1);
    DOCTEST_CHECK(TEST_REPORT::science_tech == TECH_APP_NUCLEAR_DRIVE);
    DOCTEST_CHECK(TEST_REPORT::science_source == 1);
    DOCTEST_CHECK(state.reports[0].recipient == game::NO_PLAYER);
    REPORT::Add_Report(state, Make_Report(game::id_player{0},
        s_report_artifacts{game::id_planet{4}, TECH_APP_NUCLEAR_BOMB}));
    DOCTEST_CHECK(REPORT::Has_Report(owner, game::id_player{0}, true) == 2);
    DOCTEST_CHECK(TEST_REPORT::science_kind == 3);
    DOCTEST_CHECK(TEST_REPORT::science_tech == TECH_APP_NUCLEAR_BOMB);
    DOCTEST_CHECK(TEST_REPORT::science_source == 4);
    DOCTEST_CHECK(TEST_REPORT::science_calls == 2);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "ordinary spy reports format their message before consumption") {
    Reset();
    char race[] = "Bulrathi";
    char technology[] = "Nuclear drive";
    snprintf(state.players[1].race_name, sizeof(state.players[1].race_name), "%s", race);
    TECHDATA::technology_applications[TECH_APP_NUCLEAR_DRIVE].name = technology;
    REPORT::Add_Report(state, Make_Report(game::id_player{0},
        s_report_enemy_steal{game::id_player{1}, TECH_APP_NUCLEAR_DRIVE}));
    DOCTEST_CHECK(REPORT::Has_Report(owner, game::id_player{0}, true) == 1);
    DOCTEST_CHECK(TEST_REPORT::message == "Bulrathi from Nuclear drive");
    DOCTEST_CHECK(state.reports[0].recipient == game::NO_PLAYER);
    Reset();
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "relocation consumes new-ship markers but sends only feasible move orders") {
    for (bool allowed : {false, true}) {
        Reset();
        TEST_REPORT::relocation_destination = 3;
        TEST_REPORT::relocation_allowed = allowed;
        test_stars::Resize(4, state);
        state.next_ship_id = 90001;
        ships.Set_Key_At_Row(0, game::id_ship{90000});
        ships[0].just_built = 1;
        REPORT::Redirect_Newly_Built_Ships(owner, game::id_player{0});
        DOCTEST_CHECK((ships[0].just_built == 0));
        DOCTEST_CHECK(TEST_REPORT::move_attempts == 1);
        DOCTEST_CHECK(TEST_REPORT::move_calls == (allowed ? 1 : 0));
        DOCTEST_CHECK(TEST_REPORT::recalculation_calls == 1);
        if (allowed) {
            DOCTEST_CHECK(TEST_REPORT::moved_ship == 0);
            DOCTEST_CHECK(TEST_REPORT::moved_destination == 3);
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "officer-level reports defer multiplayer autosave until reporting finishes") {
    Reset();
    state.stardate = 35001;
    test_stars::Resize(0, state);
    MOX::game_type = 2;
    state.players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[0].officer_for_hire = game::NO_LEADER;
    TEST_REPORT::level_report_result = 3;
    DOCTEST_CHECK(REPORT::Must_Display_Reports(owner, game::id_player{0}) == 3);
    DOCTEST_CHECK(TEST_REPORT::level_report_calls == 1);
    DOCTEST_CHECK(TEST_REPORT::level_report_player == 0);
    DOCTEST_CHECK(TEST_REPORT::level_report_show == 0);
    DOCTEST_CHECK(TEST_REPORT::autosave_calls == 0);
    TEST_REPORT::level_report_result = 0;
    DOCTEST_CHECK(REPORT::Must_Display_Reports(owner, game::id_player{0}) == 0);
    DOCTEST_CHECK(TEST_REPORT::autosave_calls == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "native occupation reports follow the gameplay setting") {
    Reset();
    auto& colony = colonies[0];
    colony.owner = legacy_world::Decode_Player_Slot(0);
    colony.occupation_policy = 4;
    colony.n_pops = 1;
    colony.pop[0].group = POP::RACE_NATIVE;
    colony.pop[0].assigned = true;

    COLONY::allow_native_annihilation = 0;
    DOCTEST_CHECK(REPORT::Need_To_Set_Occupation_Policy(owner, game::id_player{0}, 0) == 0);

    COLONY::allow_native_annihilation = 1;
    DOCTEST_CHECK(REPORT::Need_To_Set_Occupation_Policy(owner, game::id_player{0}, 0) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "outpost prompt remains enabled by default") {
    Reset();

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 0) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "leader offers preserve classic decline behavior by default") {
    Reset();
    auto& player = state.players[0];
    player.officer_for_hire = game::id_leader{3};
    player.stardate_last_offered_hero = 35005;
    auto& leader = state.leaders[3];
    leader.employer = game::id_player{0};

    DOCTEST_CHECK(REPORT::Has_Officer_For_Hire(owner, game::id_player{0}, 0) == 1);
    DOCTEST_CHECK(player.officer_for_hire == game::id_leader{3});
    DOCTEST_CHECK(REPORT::Has_Officer_For_Hire(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(leader.status == 4);
    DOCTEST_CHECK(leader.employer == game::id_player{0});
    DOCTEST_CHECK(player.officer_for_hire == game::NO_LEADER);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "declining a leader popup leaves the leader hireable") {
    Reset();
    OFFICER::rejected_offer_keeps_timer = 1;
    auto& player = state.players[0];
    player.officer_for_hire = game::id_leader{3};
    player.stardate_last_offered_hero = 35001;
    auto& leader = state.leaders[3];
    leader.employer = game::id_player{0};
    leader.xp = 60;

    DOCTEST_CHECK(REPORT::Has_Officer_For_Hire(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(leader.status == 4);
    DOCTEST_CHECK(leader.employer == game::id_player{0});
    DOCTEST_CHECK(leader.xp == 60);
    DOCTEST_CHECK(leader.eta == 0);
    DOCTEST_CHECK(player.officer_for_hire == game::NO_LEADER);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "accepting a leader popup puts the leader in the pool") {
    Reset();
    OFFICER::rejected_offer_keeps_timer = 1;
    TEST_REPORT::accept_officer_offer = true;
    state.stardate = 35006;
    auto& player = state.players[0];
    player.officer_for_hire = game::id_leader{3};
    player.stardate_last_offered_hero = 35001;
    auto& leader = state.leaders[3];
    leader.employer = game::id_player{0};

    DOCTEST_CHECK(REPORT::Has_Officer_For_Hire(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(leader.status == 0);
    DOCTEST_CHECK(leader.employer == game::id_player{0});
    DOCTEST_CHECK(leader.xp == 0);
    DOCTEST_CHECK(player.officer_for_hire == game::NO_LEADER);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "outpost prompt can be skipped") {
    Reset();
    REPORT::no_outpost_prompt = 1;

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 0) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "initial research prompt can be suppressed") {
    Reset();
    state.stardate = 35001;
    state.players[0].current_research_field = TECH_FIELD_STARTING_TECH;
    state.players[0].tech_fields[TECH_FIELD_STARTING_TECH] = 3;

    REPORT::initial_tech_prompt = 1;
    DOCTEST_CHECK(REPORT::Set_Initial_Tech(owner, game::id_player{0}, 0) == 2);

    REPORT::initial_tech_prompt = 0;
    DOCTEST_CHECK(REPORT::Set_Initial_Tech(owner, game::id_player{0}, 0) == 0);

    REPORT::initial_tech_prompt = 1;
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "skipping outpost prompt retains valid colony prompt") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    TEST_REPORT::colonizable_planet_count = 1;
    REPORT::no_outpost_prompt = 1;

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 0) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "skipping outpost prompt suppresses unusable colony prompt") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    REPORT::no_outpost_prompt = 1;

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 0) == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "serious-first summary order preserves queue order within each group") {
    Reset();
    s_MSG draft{.msg_type = MSG_TYPE_COLONY};
    draft.u.colony.subtype = MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED;
    state.messages[5] = s_message(draft);
    state.messages[6] = s_message(s_MSG{.msg_type = MSG_TYPE_LOST_ATTACKING_SPY});
    draft.u.colony.subtype = MSG_COLONY_SUBTYPE_REBELLION;
    state.messages[7] = s_message(draft);
    state.messages[8] = s_message(s_MSG{.msg_type = MSG_TYPE_HYPERSPACE_FLUX});
    state.messages[9] = s_message(s_MSG{.msg_type = MSG_TYPE_LOST_DEFENDING_SPY});

    uint8_t order[5] = {};
    REPORT::Order_Turn_Summary_Messages(state, order, 5, 5, false);
    const uint8_t original[] = {5, 6, 7, 8, 9};
    for (int i = 0; i < 5; ++i) DOCTEST_CHECK(order[i] == original[i]);

    REPORT::Order_Turn_Summary_Messages(state, order, 5, 5, true);
    const uint8_t sorted[] = {6, 7, 9, 5, 8};
    for (int i = 0; i < 5; ++i) DOCTEST_CHECK(order[i] == sorted[i]);
}

DOCTEST_TEST_CASE("summary sorting uses serious-only trigger classification") {
    s_MSG msg = {};
    msg.msg_type = MSG_TYPE_COLONY;
    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_STARVATION;
    DOCTEST_CHECK(REPORT::Is_Serious_Msg(msg));
    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_PLAGUE;
    DOCTEST_CHECK_FALSE(REPORT::Is_Serious_Msg(msg));
    msg.msg_type = MSG_TYPE_HYPERSPACE_BEAST;
    msg.u.hyperspace_beast.ship_idx = -1;
    DOCTEST_CHECK_FALSE(REPORT::Is_Serious_Msg(msg));
    msg.u.hyperspace_beast.ship_idx = 1;
    msg.u.hyperspace_beast.victim_is_recipient = 1;
    DOCTEST_CHECK(REPORT::Is_Serious_Msg(msg));
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "summary sorting config does not change serious-only triggers") {
    Reset();
    state.first_message[0] = 0;
    state.message_count[0] = 1;
    s_MSG draft{.msg_type = MSG_TYPE_COLONY};
    draft.u.colony.subtype = MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED;
    state.messages[0] = s_message(draft);
    MOX::settings.end_of_turn_summary = 1;
    MOX::settings.only_show_serious_turn_summary_reports = 1;
    REPORT::sort_serious_turn_summary_first = true;
    state.report_progress.displayed_msgs.reset();
    DOCTEST_CHECK(REPORT::Has_Msg(state, game::id_player{0}, 0) == 0);

    state.messages[0] = s_message(s_MSG{.msg_type = MSG_TYPE_LOST_ATTACKING_SPY});
    DOCTEST_CHECK(REPORT::Has_Msg(state, game::id_player{0}, 0) == 4);
    draft.u.colony.subtype = MSG_COLONY_SUBTYPE_REBELLION;
    state.messages[0] = s_message(draft);
    DOCTEST_CHECK(REPORT::Has_Msg(state, game::id_player{0}, 0) == 4);
    REPORT::sort_serious_turn_summary_first = false;
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "enroute reports remain available when they do not trigger the summary popup") {
    Reset();
    const game::id_player player{0};
    s_MSG notice{.msg_type = MSG_TYPE_COLONY};
    notice.u.colony.subtype = MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE;
    state.messages[0] = s_message(notice);
    state.message_count[0] = 1;
    MOX::settings.end_of_turn_summary = 1;
    MOX::settings.only_show_serious_turn_summary_reports = 1;
    DOCTEST_CHECK_FALSE(REPORT::Is_Serious_Msg(notice));
    DOCTEST_CHECK(REPORT::Has_Msg(state, player, 1) == 0);

    uint8_t order[] = {0xff};
    const auto& world = state;
    REPORT::Order_Turn_Summary_Messages(world, order, MSG_::First_Msg_For_Player(world, player),
        MSG_::N_Msgs_For_Player(world, player), true);
    DOCTEST_CHECK(order[0] == 0);

    MOX::settings.only_show_serious_turn_summary_reports = 0;
    DOCTEST_CHECK(REPORT::Has_Msg(state, player, 1) == 4);
    DOCTEST_CHECK(MOX::current_screen == SCREEN_TURN_SUMMARY);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "filtered colony prompt retains its ship for assignment cleanup") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    TEST_REPORT::Add_Colony_Base_(state);
    TEST_REPORT::confirmation_result = 1;
    REPORT::no_outpost_prompt = 1;

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(TEST_REPORT::cleared_auto_colonization_ship == ships[1].id);
    DOCTEST_CHECK(TEST_REPORT::scrapped_bases == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "colony bases left with no planet after a colony base settles are scrapped with a message") {
    Reset();
    ship_slots::Resize(state, 0);
    TEST_REPORT::Add_Colony_Base_(state);
    stars[0].orbit_planet_ids[1] = game::id_planet{1};
    test_planets::Record(1, state).star_id = game::id_star{0};
    test_planets::Record(1, state).colony_id = game::id_colony{1};
    colonies[1].planet_id = game::id_planet{1};
    colonies[1].owner = game::id_player{0};
    colonies[1].buildings[BUILDING_COLONY_BASE] = 1;
    stars[0].orbit_planet_ids[2] = game::id_planet{2};
    test_planets::Record(2, state).star_id = game::id_star{0};
    test_planets::Record(2, state).colony_id = game::NO_COLONY;
    TEST_REPORT::selected_planet = game::id_planet{2};
    TEST_REPORT::colonizable_planet_count = 0; // the base took the last free planet

    REPORT::Colonization(owner, game::id_player{0}, 1);

    DOCTEST_CHECK((colonies[0].buildings[BUILDING_COLONY_BASE] == 0));
    DOCTEST_CHECK((colonies[1].buildings[BUILDING_COLONY_BASE] == 0));
    DOCTEST_CHECK(TEST_REPORT::scrapped_bases == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "arrived colony ship offers its wide planet target") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    constexpr game::id_planet target{70000};
    auto& planet = test_planets::Record(target.id, state);
    planet.star_id = game::id_star{static_cast<uint32_t>(0)};
    planet.colony_id = game::NO_COLONY;
    ships[1].colonization_target = target;
    TEST_REPORT::confirmation_result = 1;
    TEST_REPORT::colonizable_planet_count = 1;
    REPORT::no_outpost_prompt = 1;

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 1) == 1);
    DOCTEST_CHECK(TEST_REPORT::colonized_planet == target);
    DOCTEST_CHECK(ships[1].colonization_target == game::NO_PLANET);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "failed founding retains the arrived colony ship and its orders") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    constexpr game::id_planet target{70000};
    test_planets::Record(target.id, state).star_id = game::id_star{0};
    ships[1].colonization_target = target;
    TEST_REPORT::confirmation_result = 1;
    TEST_REPORT::colonizable_planet_count = 1;
    TEST_REPORT::founding_succeeds = false;
    REPORT::no_outpost_prompt = 1;

    REPORT::Colonization(owner, game::id_player{0}, 1);
    DOCTEST_CHECK(TEST_REPORT::founding_attempts == 1);
    DOCTEST_CHECK(TEST_REPORT::colony_assets_consumed == 0);
    DOCTEST_CHECK(ships[1].colonization_target == target);
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "supplied report choice marks a decline without consuming a hull") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    const auto key = state.ship_slots[1];
    DOCTEST_REQUIRE(key != game::NO_SHIP);
    const auto star = state.star_order.front();
    constexpr game::id_player player{0};
    const auto before = std::make_unique<game::s_game_state>(state);
    using result = REPORT::e_colonization_result;
    DOCTEST_CHECK(REPORT::Apply_Colonization_Decision(owner,
        {player, star, game::id_planet{71000}, game::NO_COLONY, key, game::NO_SHIP, false}) == result::stale);
    DOCTEST_CHECK(state == *before);
    DOCTEST_CHECK(REPORT::Apply_Colonization_Decision(owner,
        {player, star, game::NO_PLANET, game::NO_COLONY, key, game::NO_SHIP, false}) == result::declined);
    DOCTEST_CHECK(state.stars.at(star).ignore_colony_ships.test(player));
    DOCTEST_CHECK(struct_::Read_Bit_Field(state.report_progress.done_colonize_check, 0));
    DOCTEST_CHECK(TEST_REPORT::colony_assets_consumed == 0);
    DOCTEST_CHECK(state.ships.at(key) == before->ships.at(key));
}

DOCTEST_TEST_CASE_FIXTURE(s_report_fixture, "colonization confirmation cannot consume a replacement ship") {
    Reset();
    TEST_REPORT::Add_Colony_Ship_(state);
    constexpr game::id_planet target{70000};
    test_planets::Record(target.id, state).star_id = game::id_star{0};
    test_ships::Rows(state)[1].colonization_target = target;
    test_ships::Rows(state).Set_Key_At_Row(1, game::id_ship{90000});
    state.next_ship_id = 90001;
    TEST_REPORT::confirmation_result = 1;
    TEST_REPORT::colonizable_planet_count = 1;
    REPORT::no_outpost_prompt = 1;
    TEST_REPORT::on_confirmation = [](game::s_game& prompt_owner) {
        test_ships::Rows(prompt_owner.world).Set_Key_At_Row(1, game::id_ship{90001});
    };

    DOCTEST_CHECK(REPORT::Colonization(owner, game::id_player{0}, 1) == 1);
    TEST_REPORT::on_confirmation = nullptr;
    DOCTEST_CHECK(TEST_REPORT::founding_attempts == 0);
    DOCTEST_CHECK(TEST_REPORT::colony_assets_consumed == 0);
    DOCTEST_CHECK(test_ships::Rows(state)[1].id == game::id_ship{90001});
    DOCTEST_CHECK(test_ships::Rows(state)[1].colonization_target == target);
}
