#include "pch.h"
#include "../fixtures/game_state.h"

#include "doctest/doctest.h"

namespace {
    void Set_Agreement_(game::s_game_state& world, game::id_player partner,
        int16_t trade_pops, int16_t research_pops) {
        auto& first = world.players[0];
        auto& other = world.players[partner.id];
        first.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
        other.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
        first.trade_treaty[partner.id] = other.trade_treaty[0] = 1;
        first.research_treaty[partner.id] = other.research_treaty[0] = 1;
        first.n_trade_pops = trade_pops + 4;
        other.n_trade_pops = trade_pops;
        first.n_research_pops = research_pops + 4;
        other.n_research_pops = research_pops;
    }

    game::id_star Add_Colony_(game::s_game_state& world, game::id_player owner,
        std::initializer_list<s_colony_pop> pops) {
        const auto star = game::Create_Star(world);
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(world, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(world, {.owner = owner, .planet_id = *planet,
            .n_pops = static_cast<uint8_t>(pops.size())});
        DOCTEST_REQUIRE(colony);
        std::ranges::copy(pops, world.colonies.at(*colony).pop);
        world.planets.at(*planet).colony_id = *colony;
        world.stars.at(*star).orbit_planet_ids[0] = *planet;
        world.stars.at(*star).has_colony.set(owner);
        return *star;
    }
}

DOCTEST_TEST_CASE("agreement turns use their own partners, piracy, leaders, and RNG before recounting populations") {
    auto live_holder = std::make_unique<game::s_game_state>();
    auto& live = *live_holder;
    live.player_count = 3;
    live.random_seed = 42;
    Set_Agreement_(live, game::id_player{1}, 80, 90);
    live.leaders[0].employer = game::id_player{0};
    live.leaders[0].status = 0;
    live.leaders[0].xp = INT16_MAX;
    const auto live_before = std::make_unique<game::s_game_state>(live);

    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 2;
    first->random_seed = 3;
    first->next_star_id = 70000;
    Set_Agreement_(*first, game::id_player{1}, 28, 12);
    first->leaders[0].employer = game::id_player{0};
    first->leaders[0].id = game::id_leader{0};
    first->leaders[0].status = 0;
    first->leaders[0].general_skills = LEADER_GENERAL_SKILL_TRADER2;
    DOCTEST_REQUIRE(OFFICER::Owned_Officer_Level(*first, game::id_leader{0}) == 0);
    Add_Colony_(*first, game::id_player{0}, {{},
        {.group = POP::RACE_ANDROID, .profession = POP::PROF_SCIENTIST},
        {.group = POP::RACE_ANDROID, .profession = POP::PROF_WORKER},
        {.group = POP::RACE_NATIVE}});
    const auto raided = Add_Colony_(*first, game::id_player{1}, {{.group = 1}, {.group = 1}});
    first->events.records[EVENT_PIRATE_ACTIVITY] = {.status = 2, .star_target = raided};

    auto second = std::make_unique<game::s_game_state>();
    second->player_count = 3;
    second->random_seed = 1;
    Set_Agreement_(*second, game::id_player{2}, 16, 20);
    second->players[0].current_trade_agreement_level[2] = 11;
    second->players[0].current_research_agreement_level[2] = -2;
    second->players[2].current_trade_agreement_level[0] = 6;
    second->players[2].current_research_agreement_level[0] = 10;
    Add_Colony_(*second, game::id_player{2}, {{.group = 2}});
    const auto second_before = std::make_unique<game::s_game_state>(*second);

    TRADE::Process_Trade_And_Research_Agreements(*first);

    const auto& a = first->players[0];
    const auto& b = first->players[1];
    // Piracy halves the base goal to 7; the level-zero Trader II raises only A's goal to 8.
    DOCTEST_CHECK((a.trade_agreement_goal[1] == 8));
    DOCTEST_CHECK((b.trade_agreement_goal[0] == 7));
    DOCTEST_CHECK((a.research_agreement_goal[1] == 6));
    DOCTEST_CHECK((b.research_agreement_goal[0] == 6));
    // Seed 3 gives rolls 4, 1, 1, 4: A trade, A research, B trade, B research.
    DOCTEST_CHECK((a.current_trade_agreement_level[1] == 1));
    DOCTEST_CHECK((a.current_research_agreement_level[1] == 2));
    DOCTEST_CHECK((b.current_trade_agreement_level[0] == 2));
    DOCTEST_CHECK((b.current_research_agreement_level[0] == 1));
    DOCTEST_CHECK(first->random_seed == 2692258143u);
    DOCTEST_CHECK((a.n_trade_pops == 1));
    DOCTEST_CHECK((a.n_research_pops == 2));
    DOCTEST_CHECK((b.n_trade_pops == 2));
    DOCTEST_CHECK((b.n_research_pops == 2));
    DOCTEST_CHECK(*second == *second_before);
    DOCTEST_CHECK(live == *live_before);

    const auto first_after = std::make_unique<game::s_game_state>(*first);
    TRADE::Process_Trade_And_Research_Agreements(*second);

    const auto& c = second->players[0];
    const auto& d = second->players[2];
    DOCTEST_CHECK((c.trade_agreement_goal[2] == 8));
    DOCTEST_CHECK((d.trade_agreement_goal[0] == 8));
    DOCTEST_CHECK((c.research_agreement_goal[2] == 10));
    DOCTEST_CHECK((d.research_agreement_goal[0] == 10));
    DOCTEST_CHECK((c.current_trade_agreement_level[2] == 8));
    DOCTEST_CHECK((c.current_research_agreement_level[2] == 0));
    DOCTEST_CHECK((d.current_trade_agreement_level[0] == 8));
    DOCTEST_CHECK((d.current_research_agreement_level[0] == 10));
    DOCTEST_CHECK(second->random_seed == 1103527590u); // Only D's trade rollover drew.
    DOCTEST_CHECK((c.n_trade_pops == 0));
    DOCTEST_CHECK((d.n_research_pops == 1));
    DOCTEST_CHECK(*first == *first_after);
    DOCTEST_CHECK(live == *live_before);
}
