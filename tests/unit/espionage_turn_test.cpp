#include "pch.h"
#include "game/game_runtime.h"

#include "doctest/doctest.h"
#include "../fixtures/game_state.h"

DOCTEST_TEST_CASE("strategic espionage allocates spies and resolves framed theft and sabotage in the supplied world") {
    constexpr game::id_player thief{0}, victim{1}, saboteur{2};
    constexpr auto app = TECH_APP_CONFEDERATION;
    constexpr auto field = TECH_FIELD_COLD_FUSION;
    constexpr auto building = BUILDING_AUTOMATED_FACTORY;
    test::s_saved_value saved_app{TECHDATA::technology_applications[app]};
    test::s_saved_value saved_field{TECHDATA::technology_fields[field]};
    test::s_saved_value saved_building{TECHDATA::buildings[building]};
    test::s_saved_value saved_random{spy::random_bonus};
    test::s_saved_value saved_guaranteed{spy::guaranteed_roll};
    test::s_saved_value saved_mode{spy::steal_mode};
    TECHDATA::technology_applications[app].tech_field_id = field;
    TECHDATA::technology_fields[field].cost = 50;
    TECHDATA::buildings[building].cost = 40;
    spy::random_bonus = {1, 1};
    spy::guaranteed_roll = {1, 1};
    spy::steal_mode = spy::STEAL_MODE_ANYTHING;

    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    state.player_count = 3;
    state.stardate = 35031;
    state.rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;
    state.rules.strategic_combat_flag = 1;
    state.random_seed = 0;
    for (auto& player : state.players) {
        player.personality = PLAYER_PERSONALITY_RUTHLESS;
        player.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_FEUDAL;
    }
    state.players[thief.id].objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    state.players[victim.id].objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    state.players[saboteur.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[thief.id].traits[TRAIT_SPYING_BONUS] = 1;
    state.players[thief.id].contact.set(victim);
    state.players[victim.id].contact.set(thief);
    state.players[saboteur.id].contact.set(victim);
    state.players[victim.id].contact.set(saboteur);
    state.players[saboteur.id].contact.set(thief);
    state.players[thief.id].contact.set(saboteur);
    state.players[victim.id].tech_applications[app] = TECH_RESEARCH_STATUS_RESEARCHED;
    BILL::Set_Their_Spy_Number(state, saboteur, victim, 2);
    BILL::Set_Their_Spy_Mission(state, saboteur, victim, 1);

    state.next_star_id = 70000;
    state.next_planet_id = 80000;
    const auto star = game::Create_Star(state, {});
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = victim, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    state.colonies.at(*colony).buildings[building] = 1;

    // Without the second world's foreign assignment or contact assessment,
    // neither mission can run even though the entity keys are identical.
    auto quiet_owner = std::make_unique<game::s_game>();
    auto* quiet = &quiet_owner->world;
    *quiet = state;
    BILL::Set_Their_Spy_Number(*quiet, saboteur, victim, 0);
    quiet->random_seed = 1;
    const auto quiet_before = std::make_unique<game::s_game_state>(*quiet);
    const auto sentinel = std::make_unique<game::s_game_state>();
    const auto live_before = std::make_unique<game::s_game_state>(*sentinel);
    auto& assessments = game::Ensure_Game_Runtime(*owner).ai.players;
    assessments[thief.id].empire.contact_count = 1;
    const game::s_tech_grant_context context{};
    spy::Resolve_Spies(*owner, context);

    DOCTEST_CHECK(BILL::Get_Their_Spy_Number(state, thief, victim) == 1);
    DOCTEST_CHECK(BILL::Get_Their_Spy_Mission(state, thief, victim) == 0);
    DOCTEST_CHECK(state.players[thief.id].tech_applications[app] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(state.players[thief.id].traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_CONFEDERATION);
    DOCTEST_CHECK(state.colonies.at(*colony).buildings[building] == 0);
    DOCTEST_REQUIRE(state.report_count == 4);
    DOCTEST_CHECK(state.reports[0] == Make_Report(thief, s_report_steal{saboteur, victim, app}));
    DOCTEST_CHECK(state.reports[1] == Make_Report(victim, s_report_enemy_steal{saboteur, app}));
    DOCTEST_CHECK(state.reports[2] == Make_Report(saboteur, s_report_sabotage{thief, victim, *planet, building}));
    DOCTEST_CHECK(state.reports[3] == Make_Report(victim, s_report_enemy_sabotage{thief, *planet, building}));
    DOCTEST_CHECK(state.players[victim.id].relations[saboteur.id] < 0);
    DOCTEST_CHECK(state.players[victim.id].relations[thief.id] < 0);

    const auto resolved = std::make_unique<game::s_game_state>(state);
    DOCTEST_CHECK(*quiet == *quiet_before);
    spy::Resolve_Spies(*quiet_owner, context);
    DOCTEST_CHECK(assessments[thief.id].empire.contact_count == 1);
    DOCTEST_CHECK(quiet->random_seed != quiet_before->random_seed); // Still performs both shuffles.
    quiet_before->random_seed = quiet->random_seed;
    DOCTEST_CHECK(*quiet == *quiet_before);
    DOCTEST_CHECK(state == *resolved);
    DOCTEST_CHECK(*sentinel == *live_before);
}
