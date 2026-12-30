#include "pch.h"

#include "doctest/doctest.h"

namespace TEST_NEWTECH_CHOOSE {
void Reset_(game::s_game_state& world);
uint32_t Selected_Weight_();
}

namespace {
constexpr int16_t kApplication = 1;
constexpr int16_t kField = TECH_FIELD_ADVANCED_ENGINEERING;

void Prepare_Choice_(game::s_game_state& world, int8_t category_modifier = 1) {
    TEST_NEWTECH_CHOOSE::Reset_(world);
    s_player* player = &world.players[0];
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

uint32_t Choose_Weight_(game::s_game_state& world) {
    DOCTEST_CHECK(newtech::Choose_Tech_Application(world, game::id_player{0}, newtech::Installed_Research_Context()) == kApplication);
    return TEST_NEWTECH_CHOOSE::Selected_Weight_();
}
}

DOCTEST_TEST_SUITE("AI technology choice") {

DOCTEST_TEST_CASE("research ignores missing and unoccupied player IDs") {
    game::s_game_state world;
    Prepare_Choice_(world);
    for (const auto id : {game::NO_PLAYER, game::id_player{1}, game::id_player{65536}}) {
        DOCTEST_CHECK(newtech::Choose_Tech_Application(world, id, newtech::Installed_Research_Context()) == TECH_APP_NO_TECH);
        DOCTEST_CHECK(newtech::Calc_Tech_Value(world, id, kApplication) == 0);
    }
    DOCTEST_CHECK(TEST_NEWTECH_CHOOSE::Selected_Weight_() == 0);
    DOCTEST_CHECK(Choose_Weight_(world) == 15);
}

DOCTEST_TEST_CASE("AI research uses the game's eligibility and scores the selected technology") {
    game::s_game_state world;
    Prepare_Choice_(world);
    world.random_seed = 0;
    auto& candidate = world.players[0];
    candidate.got_new_app = 1;
    world.rules.strategic_combat_flag = 0;
    TECHDATA::technology_applications[kApplication].in_strategic = 0;
    const auto context = newtech::Installed_Research_Context();
    world.rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    world.stardate = 35000;
    world.rules.xenons_exist = 1;
    aitech::AI_Tech_Select(world, &candidate, context);
    DOCTEST_CHECK(candidate.current_research_application == kApplication);
    DOCTEST_CHECK(world.random_seed == 12345u);
    DOCTEST_CHECK(candidate.current_research_field == kField);
    DOCTEST_CHECK(TEST_NEWTECH_CHOOSE::Selected_Weight_() == 15);
}

DOCTEST_TEST_CASE("strategic research obeys eligibility in the selected catalog") {
    game::s_game_state world;
    Prepare_Choice_(world);
    constexpr int16_t other = 2;
    constexpr game::id_player player{0};
    TECHDATA::technology_applications[other] = TECHDATA::technology_applications[kApplication];
    world.players[0].tech_applications[other] = TECH_RESEARCH_STATUS_AVAILABLE;
    world.random_seed = 0;
    world.rules.strategic_combat_flag = 1;
    s_tech_app_data apps[TECH_APP_COUNT];
    std::ranges::copy(TECHDATA::technology_applications, apps);
    apps[kApplication].in_strategic = 1;
    apps[other].in_strategic = 0;
    auto rules = newtech::Installed_Research_Context();
    rules.applications = apps;
    DOCTEST_CHECK(newtech::Choose_Tech_Application(world, player, rules) == kApplication);
    DOCTEST_CHECK(world.random_seed == 12345u);
    apps[kApplication].in_strategic = 0;
    apps[other].in_strategic = 1;
    world.random_seed = 0;
    DOCTEST_CHECK(newtech::Choose_Tech_Application(world, player, rules) == other);
    DOCTEST_CHECK(world.random_seed == 12345u);
}

DOCTEST_TEST_CASE("priority selectors apply independently and stack in runtime order") {
    game::s_game_state world;
    Prepare_Choice_(world);
    DOCTEST_CHECK(Choose_Weight_(world) == 15);

    Prepare_Choice_(world);
    newtech::tech_priority.double_field_1 = kField;
    DOCTEST_CHECK(Choose_Weight_(world) == 30);

    Prepare_Choice_(world);
    newtech::tech_priority.double_application = kApplication;
    DOCTEST_CHECK(Choose_Weight_(world) == 30);

    Prepare_Choice_(world);
    newtech::tech_priority.quintuple_application = kApplication;
    DOCTEST_CHECK(Choose_Weight_(world) == 75);

    Prepare_Choice_(world);
    newtech::tech_priority.double_field_2 = kField;
    DOCTEST_CHECK(Choose_Weight_(world) == 30);

    Prepare_Choice_(world);
    newtech::tech_priority = {kField, kField, kApplication, kApplication};
    DOCTEST_CHECK(Choose_Weight_(world) == 600);
}

DOCTEST_TEST_CASE("zero technology value is normalized after priority comparisons") {
    game::s_game_state world;
    Prepare_Choice_(world, 0);
    newtech::tech_priority = {kField, kField, kApplication, kApplication};
    DOCTEST_CHECK(Choose_Weight_(world) == 15);
}

DOCTEST_TEST_CASE("out-of-table legacy AI categories have no default weight") {
    game::s_game_state world;
    Prepare_Choice_(world);
    TECHDATA::technology_applications[kApplication].ai_category = 59;
    DOCTEST_CHECK(newtech::Calc_Tech_Value(world, game::id_player{0}, kApplication) == 0);
    DOCTEST_CHECK(Choose_Weight_(world) == 15);
}

}
