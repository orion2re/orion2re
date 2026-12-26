#include "pch.h"

#include <doctest/doctest.h>

#include "game/tech.h"
#include "../fixtures/game_state.h"

TEST_CASE("technology selection ignores activation without a pointer selection") {
    s_player player = {};
    player.current_research_field = 11;
    player.current_research_application = 22;
    s_list_item_research entries[8] = {};

    s_list_item_research* selected = TECH::Get_Selected_Entry(entries);
    REQUIRE(selected == nullptr);
    CHECK_FALSE(TECH::Commit_Selected_Entry(&player, selected));
    CHECK(player.current_research_field == 11);
    CHECK(player.current_research_application == 22);
}

TEST_CASE("technology selection commits the selected application") {
    s_player player = {};
    s_list_item_research entries[8] = {};
    entries[3].current_app_index = 1;
    entries[3].tech_field_id = 17;
    entries[3].selected_app_index = 2;
    entries[3].app_ids[2] = 31;

    s_list_item_research* selected = TECH::Get_Selected_Entry(entries);
    REQUIRE(selected == &entries[3]);
    REQUIRE(TECH::Commit_Selected_Entry(&player, selected));
    CHECK(player.current_research_field == 17);
    CHECK(player.current_research_application == 31);
}

TEST_CASE("technology selection rejects an invalid application index") {
    s_player player = {};
    player.current_research_field = 11;
    player.current_research_application = 22;
    s_list_item_research entry = {};
    entry.tech_field_id = 17;
    entry.selected_app_index = -1;

    CHECK_FALSE(TECH::Commit_Selected_Entry(&player, &entry));
    CHECK(player.current_research_field == 11);
    CHECK(player.current_research_application == 22);
}

TEST_CASE("technology help lists selectable hyper-advanced applications for an Uncreative empire") {
    test::s_saved_value saved_player(game::current_state.players[0]);
    test::s_saved_value saved_local(MOX::local_player);
    MOX::local_player = game::id_player{0};
    auto& player = game::current_state.players[0];
    for (int16_t group = 1; group <= 8; ++group) {
        CAPTURE(group);
        player = {};
        player.traits[TRAIT_UNCREATIVE] = 1;

        int16_t field = MOX::first_field_in_group[group];
        while (field != TECH_FIELD_STARTING_TECH && field < TECH_FIELD_BIOLOGY) {
            player.tech_fields[field] = 3; // Completed regular tiers are not listed.
            field = TECHDATA::technology_fields[field].next_field_id;
        }
        REQUIRE(field >= TECH_FIELD_BIOLOGY);
        const int16_t app = TECH_APP_BIOLOGY + (field - TECH_FIELD_BIOLOGY);

        s_list_item items[TECH_FIELD_COUNT] = {};
        s_list_state list = {};
        list.items = items;
        const auto build_list = [&] {
            char hyper_title[] = "Hyper-advanced";
            char* saved_title = MOX::hyper_field_title;
            MOX::hyper_field_title = hyper_title;
            int16_t& app_slot = TECHDATA::technology_fields[field].tech[0];
            const int16_t saved_app = app_slot;
            app_slot = app;
            TECH::Get_Group_List(&list, group);
            app_slot = saved_app;
            MOX::hyper_field_title = saved_title;
        };

        player.tech_fields[field] = 1; // Not unlocked yet.
        build_list();
        CHECK(list.num_items == 0);

        player.tech_fields[field] = 2;
        build_list();
        REQUIRE(list.num_items == 1);
        CHECK(items[0].group_id == field);
        REQUIRE(items[0].app_count == 1);
        CHECK(items[0].tech_app_ids[0] == app);
        CHECK(items[0].tech_app_status[0] == 2);
        CHECK(player.tech_applications[app] == TECH_RESEARCH_STATUS_UNAVAILABLE);

        player.current_research_field = static_cast<char>(field);
        build_list();
        REQUIRE(list.num_items == 1);
        CHECK(items[0].tech_app_status[0] == 4);

        player.current_research_field = TECH_FIELD_STARTING_TECH;
        player.hyper_advanced_tech[field - TECH_FIELD_BIOLOGY] = 21;
        build_list();
        CHECK(list.num_items == 0);
    }
}
