#include "pch.h"

#include <memory>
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
    for (const auto missing : {game::NO_PLAYER, game::id_player{65536}}) {
        diplomac::Change_Relations(-50, player, missing, 0, 0, 0);
        diplomac::Declare_War(missing, player);
        diplomac::Break_Treaties(player, missing);
        for (const auto cancel : {diplomac::Break_Trade, diplomac::Break_Research, diplomac::Break_Tribute}) {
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
