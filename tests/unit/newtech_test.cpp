#include "pch.h"

#include "doctest/doctest.h"

namespace TEST_NEWTECH_CHOOSE {
void Reset_();
s_player* Player_();
uint32_t Selected_Weight_();
}

namespace {
constexpr int16_t kApplication = 1;
constexpr int16_t kField = TECH_FIELD_ADVANCED_ENGINEERING;

void Prepare_Choice_(int8_t category_modifier = 1) {
    TEST_NEWTECH_CHOOSE::Reset_();
    s_player* player = TEST_NEWTECH_CHOOSE::Player_();
    player->objectives = PLAYER_OBJECTIVE_MILITARIST;
    player->research_produced = 100;
    player->tech_applications[kApplication] = TECH_RESEARCH_STATUS_AVAILABLE;
    player->tech_fields[kField] = 2;
    player->tech_fields[TECH_FIELD_NUCLEAR_FISSION] = 3;
    player->tech_fields[TECH_FIELD_COLD_FUSION] = 3;
    player->tech_fields[TECH_FIELD_PHYSICS] = 3;
    player->tech_fields[TECH_FIELD_ENGINEERING] = 3;
    player->tech_fields[TECH_FIELD_CHEMISTRY] = 3;
    player->tech_fields[TECH_FIELD_ELECTRONICS] = 3;

    MOX::tech_categories[0][0] = category_modifier;
    MOX::tech_categories[0][1] = 1;
    TECHDATA::technology_applications[kApplication].tech_field_id = kField;
    TECHDATA::technology_applications[kApplication].ai_category = 0;
    TECHDATA::technology_applications[TECH_APP_ADAMANTIUM_ARMOR].tech_field_id =
        kField;
    TECHDATA::technology_fields[kField].ai_tier = 1;
    TECHDATA::technology_fields[kField].cost = 100;

    newtech::tech_priority = newtech::s_ai_tech_priority{
        TECH_FIELD_ADVANCED_BIOLOGY,
        TECH_FIELD_ADVANCED_CHEMISTRY,
        TECH_APP_ADAMANTIUM_ARMOR,
        TECH_APP_ANTI_GRAV_HARNESS,
    };
}

uint32_t Choose_Weight_() {
    DOCTEST_CHECK(newtech::Choose_Tech_Application(game::id_player{0}) == kApplication);
    return TEST_NEWTECH_CHOOSE::Selected_Weight_();
}
}

DOCTEST_TEST_SUITE("AI technology choice") {

DOCTEST_TEST_CASE("research ignores missing and unoccupied player IDs") {
    Prepare_Choice_();
    for (const auto id : {game::NO_PLAYER, game::id_player{1}, game::id_player{65536}}) {
        DOCTEST_CHECK(newtech::Choose_Tech_Application(id) == TECH_APP_NO_TECH);
        DOCTEST_CHECK(newtech::Calc_Tech_Value(id, kApplication) == 0);
    }
    DOCTEST_CHECK(TEST_NEWTECH_CHOOSE::Selected_Weight_() == 0);
    DOCTEST_CHECK(Choose_Weight_() == 15);
}

DOCTEST_TEST_CASE("AI research selects and scores technologies in the supplied world") {
    Prepare_Choice_();
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    world->random_seed = 0;
    const auto live_seed = game::current_state.random_seed;
    constexpr game::id_player player{0};
    auto& candidate = world->players[player.id];
    auto& live = game::current_state.players[player.id];
    constexpr int16_t live_app = 2;
    TECHDATA::technology_applications[live_app] = TECHDATA::technology_applications[kApplication];
    live.tech_applications[kApplication] = TECH_RESEARCH_STATUS_UNAVAILABLE;
    live.tech_applications[live_app] = TECH_RESEARCH_STATUS_AVAILABLE;
    live.research_produced = 1;

    DOCTEST_SUBCASE("conflicting live player") {}
    DOCTEST_SUBCASE("no live player") { game::current_state.player_count = 0; }

    candidate.got_new_app = 1;
    game::current_state.rules.strategic_combat_flag = 1;
    TECHDATA::technology_applications[kApplication].in_strategic = 0;
    const auto before = live;
    const auto context = newtech::Installed_Research_Context();
    world->rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    world->stardate = 35000;
    world->rules.xenons_exist = 1;
    aitech::AI_Tech_Select(*world, &candidate, context);
    DOCTEST_CHECK(candidate.current_research_application == kApplication);
    DOCTEST_CHECK(world->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state.random_seed == live_seed);
    DOCTEST_CHECK(candidate.current_research_field == kField);
    DOCTEST_CHECK(TEST_NEWTECH_CHOOSE::Selected_Weight_() == 0);
    DOCTEST_CHECK(live == before);
}

DOCTEST_TEST_CASE("detached research uses its own catalog instead of the live bindings") {
    Prepare_Choice_();
    constexpr int16_t other = 2;
    constexpr game::id_player player{0};
    TECHDATA::technology_applications[other] = TECHDATA::technology_applications[kApplication];
    auto first = std::make_unique<game::s_game_state>(game::current_state);
    first->players[0].tech_applications[other] = TECH_RESEARCH_STATUS_AVAILABLE;
    first->random_seed = 0;
    auto second = std::make_unique<game::s_game_state>(*first);
    s_tech_app_data first_apps[TECH_APP_COUNT];
    s_tech_app_data second_apps[TECH_APP_COUNT];
    std::ranges::copy(TECHDATA::technology_applications, first_apps);
    std::ranges::copy(TECHDATA::technology_applications, second_apps);
    first_apps[kApplication].in_strategic = 1;
    second_apps[other].in_strategic = 1;
    first->rules.strategic_combat_flag = second->rules.strategic_combat_flag = 1;
    auto first_rules = newtech::Installed_Research_Context();
    first_rules.applications = first_apps;
    auto second_rules = first_rules;
    second_rules.applications = second_apps;
    const auto live_seed = game::current_state.random_seed;

    DOCTEST_CHECK(newtech::Choose_Tech_Application(*first, player, first_rules) == kApplication);
    DOCTEST_CHECK(second->random_seed == 0);
    DOCTEST_CHECK(newtech::Choose_Tech_Application(*second, player, second_rules) == other);
    DOCTEST_CHECK(first->random_seed == 12345u);
    DOCTEST_CHECK(second->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state.random_seed == live_seed);
    DOCTEST_CHECK(TEST_NEWTECH_CHOOSE::Selected_Weight_() == 0);
}

DOCTEST_TEST_CASE("priority selectors apply independently and stack in runtime order") {
    Prepare_Choice_();
    DOCTEST_CHECK(Choose_Weight_() == 15);

    Prepare_Choice_();
    newtech::tech_priority.double_field_1 = kField;
    DOCTEST_CHECK(Choose_Weight_() == 30);

    Prepare_Choice_();
    newtech::tech_priority.double_application = kApplication;
    DOCTEST_CHECK(Choose_Weight_() == 30);

    Prepare_Choice_();
    newtech::tech_priority.quintuple_application = kApplication;
    DOCTEST_CHECK(Choose_Weight_() == 75);

    Prepare_Choice_();
    newtech::tech_priority.double_field_2 = kField;
    DOCTEST_CHECK(Choose_Weight_() == 30);

    Prepare_Choice_();
    newtech::tech_priority = {kField, kField, kApplication, kApplication};
    DOCTEST_CHECK(Choose_Weight_() == 600);
}

DOCTEST_TEST_CASE("zero technology value is normalized after priority comparisons") {
    Prepare_Choice_(0);
    newtech::tech_priority = {kField, kField, kApplication, kApplication};
    DOCTEST_CHECK(Choose_Weight_() == 15);
}

DOCTEST_TEST_CASE("out-of-table legacy AI categories have no default weight") {
    Prepare_Choice_();
    TECHDATA::technology_applications[kApplication].ai_category = 59;
    DOCTEST_CHECK(newtech::Calc_Tech_Value(game::id_player{0}, kApplication) == 0);
    DOCTEST_CHECK(Choose_Weight_() == 15);
}

}
