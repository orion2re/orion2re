#include "pch.h"

#include <memory>
#include "../fixtures/game_state.h"
#include "../fixtures/star_roster.h"

#include "doctest/doctest.h"
#include "game/council_queries.h"
#include "game/diplomac.h"

namespace TEST_DIPLOMAC {
    void Reset_();
}

namespace {
    struct s_diplomacy_scope {

        std::unique_ptr<game::s_game_state> state =
            std::make_unique<game::s_game_state>(game::current_state);
        int16_t player_count = game::current_state.player_count;
        int16_t ship_count = static_cast<int16_t>(game::current_state.ship_slots.size());
        int16_t star_count = std::ssize(game::current_state.stars);
        decltype(diplodef::personality_relation_modifiers) modifiers;
        uint32_t seed = game_random::Get_Random_Seed();
        decltype(diplomac::alternate_diplomacy) alternate = diplomac::alternate_diplomacy;

        s_diplomacy_scope() {
            memcpy(modifiers, diplodef::personality_relation_modifiers, sizeof(modifiers));
        }

        ~s_diplomacy_scope() {

            game::current_state = std::move(*state);
            game::current_state.player_count = player_count;
            ship_slots::Resize(game::current_state, ship_count);
            test_stars::Resize(star_count);
            memcpy(diplodef::personality_relation_modifiers, modifiers, sizeof(modifiers));
            game_random::Set_Random_Seed(seed);
            diplomac::alternate_diplomacy = alternate;
        }
    };

    int16_t Check_Proposal_(int16_t proposal_type, int16_t* response, diplomac::s_conversation* conversation = nullptr) {
        int16_t demand_type = 0;
        int16_t demand_tech = 0;
        int16_t demand_gold = 0;
        int16_t demand_system = 0;
        int16_t demand_tribute = 0;
        return diplomac::Check_Treaty_Proposal(
            game::id_player{0}, game::id_player{1}, proposal_type, response, &demand_type, &demand_tech,
            &demand_gold, &demand_system, &demand_tribute, conversation);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "Meklar and Bulrathi starting relations are symmetric") {
    TEST_DIPLOMAC::Reset_();
    game::current_state.players[0].race = STOCK_RACE_BULRATHI;
    game::current_state.players[1].race = STOCK_RACE_MEKLAR;

    diplomac::Init_Diplomatic_Relations();

    DOCTEST_CHECK(game::current_state.players[0].relations[1] == -12);
    DOCTEST_CHECK(game::current_state.players[1].relations[0] == -12);
    DOCTEST_CHECK(game::current_state.players[0].base_relations[1] == -12);
    DOCTEST_CHECK(game::current_state.players[1].base_relations[0] == -12);
    DOCTEST_CHECK(game::current_state.council.phase == game::e_council_phase::not_convened);
    DOCTEST_CHECK(game::current_state.council.next_meeting_turn == 25);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "contact, treaty escalation and peace terms resolve in the supplied world") {
    constexpr game::id_player human{0}, newcomer{1}, bound_ally{2}, negotiator{3};
    auto world = std::make_unique<game::s_game_state>();
    auto& state = *world;
    state.player_count = 4;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.next_star_id = 70000;
    const auto contact_star = game::Create_Star(state);
    DOCTEST_REQUIRE(contact_star);
    std::ranges::fill(diplodef::personality_relation_modifiers, 0);

    auto& viewer = state.players[human.id];
    viewer.objectives = PLAYER_OBJECTIVE_HUMAN;
    auto& greeting = state.players[newcomer.id];
    auto& ally = state.players[bound_ally.id];
    auto& envoy = state.players[negotiator.id];
    for (const auto id : {newcomer, bound_ally, negotiator}) {
        viewer.contact[id.id] = 1;
        state.players[id.id].contact[human.id] = 1;
    }
    viewer.treaty[newcomer.id] = greeting.treaty[human.id] = 2;
    greeting.treaty_modifier[human.id] = 180;
    viewer.first_contact[bound_ally.id] = viewer.first_contact[negotiator.id] = 1;
    ally.personality = PLAYER_PERSONALITY_HONORABLE;
    viewer.treaty[bound_ally.id] = ally.treaty[human.id] = 1;
    viewer.trade_treaty[bound_ally.id] = ally.trade_treaty[human.id] = 1;
    viewer.research_treaty[bound_ally.id] = ally.research_treaty[human.id] = 1;
    viewer.tribute_treaty[bound_ally.id] = 40;
    ally.diplomacy_incident[human.id] = 10;
    ally.diplomacy_severity[human.id] = -1000;
    viewer.treaty[negotiator.id] = envoy.treaty[human.id] = 5;
    envoy.time_since_last_attack[human.id] = 40;
    envoy.trust_worthiness[human.id] = -5;

    auto council_war = std::make_unique<game::s_game_state>(state);
    council_war->council.phase = game::e_council_phase::other_nominee_won;
    const auto council_before = std::make_unique<game::s_game_state>(*council_war);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    diplomac::Determine_First_Contacts(state);
    DOCTEST_CHECK(viewer.first_contact[newcomer.id] == 1);
    DOCTEST_CHECK(viewer.treaty[newcomer.id] == 0);
    DOCTEST_CHECK(greeting.treaty[human.id] == 0);
    DOCTEST_CHECK(greeting.diplomacy_incident[human.id] == 17);
    DOCTEST_CHECK(greeting.diplomacy_system[human.id] == *contact_star);
    DOCTEST_CHECK(state.random_seed == 0);

    diplomac::Determine_Diplomacy_Messages(state);
    DOCTEST_CHECK(greeting.diplomacy_message[human.id] == greeting.personality + 1);
    DOCTEST_CHECK(int(greeting.treaty_modifier[human.id]) == 120);
    DOCTEST_CHECK(ally.diplomacy_message[human.id] == 'B');
    DOCTEST_CHECK(ally.dishonored_flag[human.id] == 1);
    DOCTEST_CHECK(viewer.dishonored_flag[bound_ally.id] == 1);
    DOCTEST_CHECK(viewer.treaty[bound_ally.id] == 5);
    DOCTEST_CHECK(ally.treaty[human.id] == 5);
    DOCTEST_CHECK(int(ally.relations[human.id]) == -93);
    DOCTEST_CHECK(ally.trade_treaty[human.id] == 0);
    DOCTEST_CHECK(ally.research_treaty[human.id] == 0);
    DOCTEST_CHECK(int(viewer.tribute_treaty[bound_ally.id]) == 0);
    DOCTEST_CHECK(int(envoy.trust_worthiness[human.id]) == -15);
    DOCTEST_CHECK(envoy.diplomacy_message[human.id] == 'U');
    DOCTEST_CHECK(envoy.time_since_last_attack[human.id] == 0);
    DOCTEST_CHECK(int(envoy.diplomacy_proposal_tribute_bribe[human.id]) == 2);
    DOCTEST_CHECK(int(viewer.diplomacy_proposal_tribute_bribe[negotiator.id]) == 2);
    DOCTEST_CHECK(state.random_seed == 2951033815u); // Treaty penalties, war, then peace and tribute rolls.
    DOCTEST_CHECK(*council_war == *council_before);

    diplomac::Determine_First_Contacts(*council_war);
    diplomac::Determine_Diplomacy_Messages(*council_war);
    DOCTEST_CHECK(council_war->players[newcomer.id].diplomacy_message[human.id] == 0);
    DOCTEST_CHECK(council_war->players[bound_ally.id].diplomacy_message[human.id] == '{');
    DOCTEST_CHECK(council_war->players[bound_ally.id].trade_treaty[human.id] == 1);
    DOCTEST_CHECK(council_war->players[negotiator.id].diplomacy_message[human.id] == 0);
    DOCTEST_CHECK(council_war->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "NPC treaty reactions use the supplied relations, difficulty, and RNG") {
    auto hard = std::make_unique<game::s_game_state>();
    hard->player_count = 5;
    hard->rules.game_difficulty = GAME_DIFFICULTY_HARD;
    hard->random_seed = 3;
    auto& human = hard->players[0];
    human.objectives = PLAYER_OBJECTIVE_HUMAN;
    for (int16_t slot = 1; slot < hard->player_count; ++slot) {
        hard->players[slot].objectives = PLAYER_OBJECTIVE_MILITARIST;
        hard->players[slot].personality = PLAYER_PERSONALITY_RUTHLESS;
        human.contact[slot] = 1;
        human.relations[slot] = 14;
        hard->players[slot].relations[0] = 10;
    }
    human.treaty[1] = 1;
    hard->players[4].personality = PLAYER_PERSONALITY_PACIFIST;

    auto impossible = std::make_unique<game::s_game_state>(*hard);
    impossible->rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;
    impossible->random_seed = 1;
    auto& other_human = impossible->players[0];
    other_human.treaty[1] = 2;
    other_human.trade_treaty[1] = other_human.research_treaty[1] = 1;
    other_human.tech_applications[TECH_APP_XENO_PSYCHOLOGY] = TECH_RESEARCH_STATUS_RESEARCHED;
    other_human.relations[2] = -99;
    other_human.contact[3] = 0;
    const auto impossible_before = std::make_unique<game::s_game_state>(*impossible);

    auto& live = game::current_state;
    live = *hard;
    live.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    live.random_seed = 42;
    const auto live_before = std::make_unique<game::s_game_state>(live);
    auto expected_hard = std::make_unique<game::s_game_state>(*hard);
    // Score 50: seed 3 misses the first roll and hits the second, in slot order.
    expected_hard->players[2].relations[0] = 14;
    expected_hard->players[0].relations[3] = expected_hard->players[3].relations[0] = 13;
    expected_hard->random_seed = 465823161u;

    npcdiplo::NPC_Treaty_Hatred(*hard);

    DOCTEST_CHECK(*hard == *expected_hard);
    DOCTEST_CHECK(*impossible == *impossible_before);
    DOCTEST_CHECK(live == *live_before);

    auto expected_impossible = std::make_unique<game::s_game_state>(*impossible);
    // Xeno Psychology turns 300 into 200. The one eligible NPC still consumes a roll.
    expected_impossible->players[0].relations[2] = expected_impossible->players[2].relations[0] = -100;
    expected_impossible->random_seed = 1103527590u;

    npcdiplo::NPC_Treaty_Hatred(*impossible);

    DOCTEST_CHECK(*impossible == *expected_impossible);
    DOCTEST_CHECK(*hard == *expected_hard);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "detached diplomacy preparation and growth retain turn and draw order") {
    auto draft = std::make_unique<game::s_game_state>();
    draft->player_count = 2;
    draft->stardate = 35000;
    draft->random_seed = 3;
    draft->next_star_id = 70000;
    const auto star = game::Create_Star(*draft);
    DOCTEST_REQUIRE(star);
    auto& first = draft->players[0];
    auto& second = draft->players[1];
    first.objectives = PLAYER_OBJECTIVE_HUMAN;
    second.objectives = PLAYER_OBJECTIVE_MILITARIST;
    second.personality = PLAYER_PERSONALITY_RUTHLESS;
    first.contact[1] = second.contact[0] = 1;
    first.treaty[1] = second.treaty[0] = 3;
    first.peace_duration[1] = 1;
    second.peace_duration[0] = 2;
    first.trade_treaty[1] = second.trade_treaty[0] = 1;
    second.diplomacy_severity[0] = -19;
    second.diplomacy_proposal_gold_bribe[0] = 10;
    second.stop_spying_duration[0] = 2;
    first.stop_blockading_duration[1] = 1;
    for (auto& player : draft->players) {
        std::ranges::fill(player.treaty_modifier, 50);
        std::ranges::fill(player.trade_modifier, 50);
        std::ranges::fill(player.tech_exchange_modifier, 50);
        std::ranges::fill(player.peace_modifier, 50);
    }
    first.treaty_modifier[1] = -5;

    auto& live = game::current_state;
    live = *draft;
    live.random_seed = 42;
    live.players[0].peace_duration[1] = 10;
    const auto live_before = std::make_unique<game::s_game_state>(live);

    diplomac::Clear_Diplomacy_Messages(*draft);

    DOCTEST_CHECK(first.treaty_modifier[1] == 0); // Recovery draws 4, then 1.
    DOCTEST_CHECK(draft->random_seed == 465823161u);
    DOCTEST_CHECK(int(first.treaty[1]) == 0);
    DOCTEST_CHECK(int(second.treaty[0]) == 0);
    DOCTEST_CHECK(int(first.peace_duration[1]) == 0);
    DOCTEST_CHECK(int(second.peace_duration[0]) == 1);
    DOCTEST_CHECK(second.last_turn_diplomacy_severity[0] == -19);
    DOCTEST_CHECK(second.diplomacy_severity[0] == 0);
    DOCTEST_CHECK(second.diplomacy_proposal_gold_bribe[0] == 0);

    auto ai = std::make_unique<AIDATA::s_state>();
    ai->planning.hyperspace_flux = true;
    diplomac::Diplomacy_Growth(*draft, *ai);

    DOCTEST_CHECK(ai->stars.empty()); // The supplied planning state suppresses threat checks.
    DOCTEST_CHECK(int(first.relations[1]) == 3);
    DOCTEST_CHECK(int(second.relations[0]) == 3);
    DOCTEST_CHECK(first.trade_modifier[1] == 53);
    DOCTEST_CHECK(second.trade_modifier[0] == 53);
    DOCTEST_CHECK(int(second.diplomacy_incident[0]) == 12);
    DOCTEST_CHECK(second.diplomacy_system[0] == *star);
    DOCTEST_CHECK(int(second.stop_spying_duration[0]) == 1);
    DOCTEST_CHECK(int(first.stop_blockading_duration[1]) == 0);
    DOCTEST_CHECK(draft->random_seed == 3239669037u);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "detached diplomacy finalization routes treaty changes before snapshotting them") {
    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 3;
    first->rules.game_difficulty = GAME_DIFFICULTY_HARD;
    first->random_seed = 0;
    auto& human = first->players[0];
    auto& ally = first->players[1];
    auto& observer = first->players[2];
    human.objectives = PLAYER_OBJECTIVE_HUMAN;
    ally.objectives = observer.objectives = PLAYER_OBJECTIVE_MILITARIST;
    human.contact[1] = human.contact[2] = ally.contact[0] = 1;
    // Delivery accepts nonzero contact, but this observer cannot open the viewer gate.
    observer.contact[0] = 2;
    human.treaty[1] = ally.treaty[0] = 1;
    observer.personality = PLAYER_PERSONALITY_RUTHLESS;
    human.relations[2] = 20;
    ally.trade_treaty[2] = ally.research_treaty[2] = 1; // Disconnected pair.
    ally.trade_modifier[2] = -33;
    ally.treaty_modifier[0] = -23;
    ally.war_buildup_duration = 2;
    ally.last_diplomacy_proposal_turn[0] = 249;
    ally.last_diplomacy_threat_turn[0] = 250;
    human.surplus_food = -1;
    human.food_shortage_duration = 4;
    for (int slot = 0; slot < first->player_count; ++slot) {
        first->first_message[slot] = 4 * slot;
        first->message_capacity[slot] = 4;
    }

    auto hidden = std::make_unique<game::s_game_state>(*first);
    hidden->players[2].contact[0] = 0; // This viewer knows neither treaty party.
    hidden->random_seed = 3;
    const auto hidden_before = std::make_unique<game::s_game_state>(*hidden);
    auto& live = game::current_state;
    live = *first;
    const auto live_before = std::make_unique<game::s_game_state>(live);
    const auto previous_viewer = MOX::local_player;
    MOX::local_player = game::id_player{2};

    diplomac::End_Of_Turn_Diplomacy_Adjustments(*first, game::id_player{0});

    MOX::local_player = previous_viewer;
    s_MSG change{};
    change.msg_type = MSG_TYPE_DIPLOMACY;
    change.u.diplomacy.message_kind = 3; // Non-aggression.
    change.u.diplomacy.first_player = game::id_player{0};
    change.u.diplomacy.second_player = game::id_player{1};
    for (int slot = 0; slot < first->player_count; ++slot) {
        DOCTEST_CHECK(int(first->message_count[slot]) == 1);
        DOCTEST_CHECK(first->messages[4 * slot] == s_message(change));
    }
    DOCTEST_CHECK(int(human.last_turn_treaty[1]) == 1);
    DOCTEST_CHECK(int(ally.last_turn_treaty[0]) == 1);
    DOCTEST_CHECK(int(human.food_shortage_duration) == 5);
    DOCTEST_CHECK(int(ally.war_buildup_duration) == 1);
    DOCTEST_CHECK(int(ally.last_diplomacy_proposal_turn[0]) == 250);
    DOCTEST_CHECK(int(ally.last_diplomacy_threat_turn[0]) == 250);
    DOCTEST_CHECK(int(ally.trade_treaty[2]) == 0);
    DOCTEST_CHECK(int(ally.research_treaty[2]) == 0);
    DOCTEST_CHECK(ally.trade_modifier[2] == 0);
    DOCTEST_CHECK(ally.treaty_modifier[0] == -13);
    DOCTEST_CHECK(int(human.relations[2]) == 19);
    DOCTEST_CHECK(int(observer.relations[0]) == 19);
    DOCTEST_CHECK(first->random_seed == 12345u);
    DOCTEST_CHECK(*hidden == *hidden_before);
    DOCTEST_CHECK(live == *live_before);
    const auto first_after = std::make_unique<game::s_game_state>(*first);

    diplomac::End_Of_Turn_Diplomacy_Adjustments(*hidden, game::id_player{2});

    DOCTEST_CHECK(std::ranges::all_of(hidden->message_count, [](uint8_t count) { return count == 0; }));
    DOCTEST_CHECK(int(hidden->players[0].last_turn_treaty[1]) == 1);
    DOCTEST_CHECK(int(hidden->players[0].relations[2]) == 20);
    DOCTEST_CHECK(hidden->random_seed == 3310558080u);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(live == *live_before);
}

DOCTEST_TEST_CASE("detached Council elections use their own schedule, votes, relations, and outcome") {
    using game::e_council_phase;
    constexpr game::id_player a{0}, b{1}, voter{2}, eliminated{3};
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 4;
    first->stardate = 35025;
    first->council.next_meeting_turn = 30;
    first->players[a.id].total_pop = 41;
    first->players[b.id].total_pop = 40;
    first->players[voter.id].total_pop = 35;
    first->players[eliminated.id].total_pop = 100;
    first->players[eliminated.id].eliminated = 1;
    for (const auto candidate : {a, b}) {
        first->players[candidate.id].objectives = PLAYER_OBJECTIVE_MILITARIST;
        first->players[candidate.id].personality = PLAYER_PERSONALITY_RUTHLESS;
        first->players[candidate.id].contact[voter.id] = 1;
        first->players[voter.id].contact[candidate.id] = 1;
    }
    first->next_star_id = 70000;
    const auto orion = game::Create_Star(*first, {.owner = factions::From_Player(a), .system_special = SYSTEM_SPECIAL_ORION_STAR});
    DOCTEST_REQUIRE(orion);
    DOCTEST_REQUIRE(game::Create_Star(*first, {.owner = game::NO_OWNER}));
    const auto planet = game::Create_Planet(*first, {.star_id = *orion, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*first, {.owner = a, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    first->planets.at(*planet).colony_id = *colony;
    first->stars.at(*orion).orbit_planet_ids[0] = *planet;

    auto second = std::make_unique<game::s_game_state>(*first);
    second->random_seed = 3;
    second->council.phase = e_council_phase::convened;
    second->colonies.at(*colony).owner = b;
    second->stars.at(*orion).owner = factions::From_Player(b);
    const council::s_meeting_schedule schedule{25, 10};
    DOCTEST_CHECK(council::Meeting_Is_Due(*first, schedule));
    DOCTEST_CHECK_FALSE(council::Meeting_Is_Due(*second, schedule));
    second->stardate = 35030;
    DOCTEST_CHECK(council::Meeting_Is_Due(*second, schedule));
    const auto second_before = std::make_unique<game::s_game_state>(*second);

    first->council.phase = e_council_phase::convened;
    const auto lead = council::Select_Nominee(*first, game::NO_PLAYER, game::NO_PLAYER);
    const std::array nominees{lead, council::Select_Nominee(*first, lead, game::NO_PLAYER)};
    DOCTEST_REQUIRE(nominees[0] == a);
    DOCTEST_REQUIRE(nominees[1] == b); // Equal vote counts favor the earlier slot.
    const auto weight = council::Get_Num_Votes(*first, voter);
    DOCTEST_CHECK(weight == 4);
    const int16_t eligible = weight + council::Get_Num_Votes(*first, a) + council::Get_Num_Votes(*first, b);
    DOCTEST_CHECK(eligible == 13);
    std::array<int16_t, 2> totals{};
    const auto choice = council::Choose_NPC_Ballot(*first, voter, nominees);
    DOCTEST_REQUIRE(int(choice) == 1); // Rolls 1 and 166; Orion supplies the deciding bonus.
    council::Record_Ballot(*first, voter, choice, weight, nominees, totals);
    DOCTEST_CHECK(first->random_seed == 3554416254u);
    DOCTEST_CHECK(first->players[voter.id].council_voted_for == a);
    DOCTEST_CHECK(int(first->players[a.id].relations[voter.id]) == 24);
    DOCTEST_CHECK(int(first->players[b.id].relations[voter.id]) == -12);
    council::Record_Ballot(*first, a, 1, council::Get_Num_Votes(*first, a), nominees, totals);
    council::Record_Ballot(*first, b, 2, council::Get_Num_Votes(*first, b), nominees, totals);
    DOCTEST_CHECK((totals == std::array<int16_t, 2>{9, 4}));
    DOCTEST_REQUIRE(int(council::Resolve_Ballots(*first, voter, eligible, nominees, totals)) == 0);
    DOCTEST_CHECK(first->council.phase == e_council_phase::other_nominee_won);
    DOCTEST_CHECK(council::Accepted_Winner(*first) == game::NO_PLAYER);
    council::Record_Accepted_Winner(*first, a);
    DOCTEST_CHECK(council::Accepted_Winner(*first) == a);
    DOCTEST_CHECK(*second == *second_before);

    const auto first_after = std::make_unique<game::s_game_state>(*first);
    totals = {5, 4}; // Nominees' own votes.
    const auto second_choice = council::Choose_NPC_Ballot(*second, voter, nominees);
    DOCTEST_REQUIRE(int(second_choice) == 2);
    council::Record_Ballot(*second, voter, second_choice, weight, nominees, totals);
    DOCTEST_CHECK(second->random_seed == 465823161u);
    DOCTEST_CHECK((totals == std::array<int16_t, 2>{5, 8}));
    DOCTEST_CHECK(int(council::Resolve_Ballots(*second, b, eligible, nominees, totals)) == -1);
    DOCTEST_CHECK(second->council.phase == e_council_phase::convened);
    DOCTEST_CHECK(council::Accepted_Winner(*second) == game::NO_PLAYER);
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("Only a unique accepted council ruling yields a winner") {
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 3;
    constexpr game::id_player nominee{1};
    world->council.phase = game::e_council_phase::other_nominee_won;
    world->players[0].council_voted_for = nominee;
    DOCTEST_CHECK(council::Accepted_Winner(*world) == game::NO_PLAYER);

    world->players[1].won_council_vote = 1;
    world->players[3].won_council_vote = 1; // Unused player slot.
    DOCTEST_CHECK(council::Accepted_Winner(*world) == nominee);
    world->council.phase = game::e_council_phase::local_nominee_won;
    DOCTEST_CHECK(council::Accepted_Winner(*world) == nominee);

    world->players[2].won_council_vote = 1;
    DOCTEST_CHECK(council::Accepted_Winner(*world) == game::NO_PLAYER);
    world->players[2].won_council_vote = 0;
    world->council.phase = game::e_council_phase::convened;
    DOCTEST_CHECK(council::Accepted_Winner(*world) == game::NO_PLAYER);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "diplomacy fixtures preserve deterministic proposal modifier rolls") {
    TEST_DIPLOMAC::Reset_();
    DOCTEST_CHECK(game_random::Random(100) == 1);
    DOCTEST_CHECK(game_random::Random(30) == 1);
    TEST_DIPLOMAC::Reset_();
    DOCTEST_CHECK(game_random::Random(100) == 1);
    DOCTEST_CHECK(game_random::Random(50) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "diplomacy does not resolve missing or out-of-roster player keys") {
    TEST_DIPLOMAC::Reset_();
    auto& state = game::current_state;
    const auto player = state.players.at(0).id;
    const auto before = state.players.at(0);
    const auto seed = game_random::Get_Random_Seed();
    void (__cdecl* const cancellations[])(game::id_player, game::id_player) = {
        diplomac::Break_Trade, diplomac::Break_Research, diplomac::Break_Tribute};
    for (const auto missing : {game::NO_PLAYER, game::id_player{65536}}) {
        diplomac::Change_Relations(-50, player, missing, 0, 0, 0);
        diplomac::Declare_War(missing, player);
        diplomac::Break_Treaties(player, missing);
        for (const auto cancel : cancellations) {
            cancel(player, missing);
            cancel(missing, player);
        }
    }
    DOCTEST_CHECK(state.players.at(0) == before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "accepted stop spying demand protects the requester instead of slot zero") {
    TEST_DIPLOMAC::Reset_();
    game::current_state.player_count = 3;
    const int16_t requester = 1;
    const int16_t responder = 2;
    game::current_state.players[requester].objectives = PLAYER_OBJECTIVE_HUMAN;
    game::current_state.players[responder].objectives = PLAYER_OBJECTIVE_MILITARIST;

    int16_t accepted = 0;
    int16_t response_code = 0;
    diplomac::Get_Demand_Response(legacy_world::Decode_Player_Slot(requester), legacy_world::Decode_Player_Slot(responder), 5, 0, &accepted, &response_code);

    DOCTEST_REQUIRE(accepted == 1);
    DOCTEST_CHECK(game::current_state.players[responder].stop_spying_duration[requester] > 0);
    DOCTEST_CHECK(game::current_state.players[responder].stop_spying_duration[0] == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "configured starting relations initialize current and base values") {
    TEST_DIPLOMAC::Reset_();
    game::current_state.players[0].race = STOCK_RACE_HUMAN;
    game::current_state.players[1].race = STOCK_RACE_TRILARIAN;
    const int16_t original =
        diplomac::starting_relations[STOCK_RACE_HUMAN][STOCK_RACE_TRILARIAN];
    diplomac::starting_relations[STOCK_RACE_HUMAN][STOCK_RACE_TRILARIAN] = -37;

    diplomac::Init_Diplomatic_Relations();

    DOCTEST_CHECK(game::current_state.players[0].relations[1] == -37);
    DOCTEST_CHECK(game::current_state.players[0].base_relations[1] == -37);
    diplomac::starting_relations[STOCK_RACE_HUMAN][STOCK_RACE_TRILARIAN] = original;
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "alternate diplomacy selects proposal-specific modifiers") {
    struct s_proposal_case {
        int16_t proposal_type;
        int16_t alternate_modifier_type;
    };
    const s_proposal_case cases[] = {
        {3, 3},
        {7, 1},
        {8, 1},
    };

    for (uint8_t enabled = 0; enabled <= 1; ++enabled) {
        for (const s_proposal_case& proposal : cases) {
            TEST_DIPLOMAC::Reset_();
            diplomac::alternate_diplomacy = enabled;
            game::current_state.players[0].time_since_last_attack[1] = 10;

            int16_t response = 0;
            Check_Proposal_(proposal.proposal_type, &response);

            const int16_t selected =
                enabled != 0 ? proposal.alternate_modifier_type : 0;
            DOCTEST_CHECK((game::current_state.players[0].treaty_modifier[1] ==
                          (selected == 0 ? -31 : -10)));
            DOCTEST_CHECK((game::current_state.players[0].trade_modifier[1] ==
                          (selected == 1 ? -31 : -10)));
            DOCTEST_CHECK((game::current_state.players[0].tech_exchange_modifier[1] == -10));
            DOCTEST_CHECK((game::current_state.players[0].peace_modifier[1] ==
                          (selected == 3 ? -61 : -10)));
        }
    }

    diplomac::alternate_diplomacy = 0;
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "NPC diplomacy chooses surrender or peace before exchanging technologies in the supplied world") {
    constexpr game::id_player weakened{0}, rival{1}, partner{2};
    test::s_saved_value surrender_delay{npcdiplo::ai_surrender_delay};
    test::s_saved_value jump_gate{TECHDATA::technology_applications[TECH_APP_JUMP_GATE]};
    test::s_saved_value star_gate{TECHDATA::technology_applications[TECH_APP_STAR_GATE]};
    test::s_saved_value physics{TECHDATA::technology_fields[TECH_FIELD_PHYSICS]};
    npcdiplo::ai_surrender_delay = 150;
    TECHDATA::technology_applications[TECH_APP_JUMP_GATE].tech_field_id = TECH_FIELD_PHYSICS;
    TECHDATA::technology_applications[TECH_APP_STAR_GATE].tech_field_id = TECH_FIELD_PHYSICS;
    TECHDATA::technology_fields[TECH_FIELD_PHYSICS].cost = 100;

    auto world = std::make_unique<game::s_game_state>();
    auto& state = *world;
    state.player_count = 3;
    state.stardate = 35151; // Slot zero is scheduled to exchange technology.
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.random_seed = 8;
    for (const auto player : {weakened, rival, partner}) {
        auto& record = state.players[player.id];
        record.personality = PLAYER_PERSONALITY_PACIFIST;
        record.objectives = PLAYER_OBJECTIVE_EXPANSIONIST;
        record.surrender_to = game::NO_PLAYER;
        record.sneak_attack_planet = game::NO_PLANET;
        record.home_planet_id = game::NO_PLANET;
    }
    auto& first = state.players[weakened.id];
    auto& second = state.players[rival.id];
    auto& third = state.players[partner.id];
    first.total_pop = 1;
    second.total_pop = 50;
    third.total_pop = 100;
    first.contact[rival.id] = second.contact[weakened.id] = 1;
    first.contact[partner.id] = third.contact[weakened.id] = 1;
    first.treaty[rival.id] = second.treaty[weakened.id] = 4;
    first.relations[rival.id] = second.relations[weakened.id] = -100;
    first.relations[partner.id] = third.relations[weakened.id] = 100;
    first.colony_war_losses[rival.id] = 20;
    first.time_since_last_attack[rival.id] = 80;
    first.diplomacy_incident[rival.id] = 1;
    first.diplomacy_severity[rival.id] = -200;
    first.tech_applications[TECH_APP_JUMP_GATE] = TECH_RESEARCH_STATUS_RESEARCHED;
    third.tech_applications[TECH_APP_STAR_GATE] = TECH_RESEARCH_STATUS_RESEARCHED;

    auto early = std::make_unique<game::s_game_state>(state);
    early->stardate = 35001; // Same calendar slot, but surrender is not available.
    const auto early_before = std::make_unique<game::s_game_state>(*early);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto run = [](game::s_game_state& world) {
        const game::s_tech_grant_context context{world.rules.game_difficulty, 0, world.stardate, 0, false};
        npcdiplo::NPC_Diplomacy(world, context);
    };

    run(state);
    DOCTEST_CHECK(first.threats[rival.id] == 1);
    DOCTEST_CHECK(second.threats[weakened.id] == 1);
    DOCTEST_CHECK(first.treaty[rival.id] == 4); // Surrender queues a transfer; it doesn't declare peace.
    DOCTEST_CHECK(first.surrender_to == partner);
    const auto& event = state.events.records[EVENT_EMPIRE_SURRENDERS];
    DOCTEST_CHECK(event.status == 1);
    DOCTEST_CHECK(event.player == weakened);
    DOCTEST_CHECK(event.target_id == 2);
    DOCTEST_CHECK(first.tech_applications[TECH_APP_STAR_GATE] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(third.tech_applications[TECH_APP_JUMP_GATE] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(state.random_seed == 1846584234u);
    DOCTEST_CHECK(*early == *early_before);

    run(*early);
    DOCTEST_CHECK(early->players[weakened.id].surrender_to == game::NO_PLAYER);
    DOCTEST_CHECK(early->players[weakened.id].treaty[rival.id] == 3);
    DOCTEST_CHECK(early->players[rival.id].treaty[weakened.id] == 3);
    DOCTEST_CHECK(early->players[weakened.id].threats[rival.id] == 0);
    DOCTEST_CHECK(early->players[weakened.id].colony_war_losses[rival.id] == 0);
    DOCTEST_CHECK(early->events.records[EVENT_EMPIRE_SURRENDERS].status == 0);
    DOCTEST_CHECK(early->players[weakened.id].tech_applications[TECH_APP_STAR_GATE] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(early->players[partner.id].tech_applications[TECH_APP_JUMP_GATE] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(early->random_seed == 18826901u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "demand drafts remain independent until explicitly published") {
    TEST_DIPLOMAC::Reset_();
    constexpr game::id_player requester{0};
    constexpr game::id_player target{1};
    auto& players = game::current_state.players;
    players[0].total_maintenance = 10;
    players[1].bc = 1000;
    diplomac::s_demand_draft first;
    diplomac::s_demand_draft second;

    DOCTEST_REQUIRE(diplomac::Get_Demands(requester, target, 2, 0, 0, 1, 0, first) == 1);
    DOCTEST_REQUIRE(diplomac::Get_Demands(requester, target, 4, 0, 0, 1, 0, second) == 1);
    DOCTEST_CHECK(first.gold == 200);
    DOCTEST_CHECK(second.gold == 400);
    DOCTEST_CHECK(players[0].diplomacy_proposal_gold_bribe[1] == 0);
    DOCTEST_CHECK(players[1].diplomacy_proposal_gold_bribe[0] == 0);

    diplomac::Set_Demands(requester, target, first);
    DOCTEST_CHECK(players[0].diplomacy_proposal_gold_bribe[1] == 200);
    DOCTEST_CHECK(players[1].diplomacy_proposal_gold_bribe[0] == 200);
    DOCTEST_CHECK(diplomac::Get_Demands(requester, target, 0, 0, 0, 1, 0, second) == 0);
    DOCTEST_CHECK(second.gold == 0);
    DOCTEST_CHECK(first.gold == 200);
    DOCTEST_CHECK(players[0].diplomacy_proposal_gold_bribe[1] == 200);
}

DOCTEST_TEST_CASE_FIXTURE(s_diplomacy_scope, "treaty replies thank the proposer for a gift once in the same conversation") {
    const struct {
        int16_t proposal_type;
        int16_t default_response;
        bool rolls_for_alliance;
    } cases[] = {
        {1, 0x83, true},
        {2, 0x84, false},
        {3, 0x87, false},
        {7, 0x85, true},
        {8, 0x86, true},
    };

    for (const auto& proposal : cases) {
        DOCTEST_CAPTURE(proposal.proposal_type);
        TEST_DIPLOMAC::Reset_();
        diplomac::s_conversation conversation;
        diplomac::alternate_diplomacy = 0;
        auto& players = game::current_state.players;
        players[0].objectives = PLAYER_OBJECTIVE_MILITARIST;
        players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
        players[0].time_since_last_attack[1] = 120;
        players[0].relations[1] = 100;
        players[1].relations[0] = 100;

        const uint32_t seed = 9;
        game_random::Set_Random_Seed(seed);
        game_random::Random(100);
        game_random::Random(30);
        if (proposal.rolls_for_alliance) {
            game_random::Random(3);
        }
        DOCTEST_REQUIRE(game_random::Random(4) == 1);
        const uint32_t expected_seed = game_random::Get_Random_Seed();

        const auto check_reply = [&](int16_t expected_response, diplomac::s_conversation& active) {
            players[0].treaty_modifier[1] = 0;
            game_random::Set_Random_Seed(seed);
            int16_t response = 0;
            DOCTEST_CHECK(Check_Proposal_(proposal.proposal_type, &response, &active) == 3);
            DOCTEST_CHECK(response == expected_response);
            DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
        };

        check_reply(proposal.default_response, conversation);

        int16_t gift_response = 0;
        diplomac::Get_Gift_Response(game::id_player{0}, game::id_player{1}, 2, 1, &gift_response, &conversation);
        check_reply(proposal.default_response, conversation);

        diplomac::Get_Gift_Response(game::id_player{1}, game::id_player{0}, 2, 1, &gift_response, &conversation);
        diplomac::s_conversation next_conversation;
        check_reply(proposal.default_response, next_conversation);
        check_reply(0x89, conversation);
        check_reply(proposal.default_response, conversation);

        diplomac::Get_Gift_Response(game::id_player{1}, game::id_player{0}, 2, 1, &gift_response, &conversation);
        check_reply(proposal.default_response, next_conversation);
        DOCTEST_CHECK(players[0].last_gift[1] == 2);
    }
}
