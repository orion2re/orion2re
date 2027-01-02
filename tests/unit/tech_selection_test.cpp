#include "pch.h"

#include <doctest/doctest.h>

#include "game/tech.h"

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

TEST_CASE("historical research replaces only the matching category card") {
    constexpr auto field = TECH_FIELD_ASTRO_BIOLOGY;
    constexpr auto application = TECH_APP_HYDROPONIC_FARM;
    s_list_item_research biology{};
    s_list_item_research other{};
    for (int16_t group = 1; group <= 8; ++group) {
        if (MOX::first_field_in_group[group] == field) biology.id = group;
        else other.id = group;
    }
    REQUIRE(biology.id != 0);
    REQUIRE(other.id != 0);
    other.tech_field_id = TECH_FIELD_PHYSICS;

    CHECK_FALSE(TECH::Init_Historical_Entry(other, field, application, 62));
    CHECK(other.tech_field_id == TECH_FIELD_PHYSICS);
    REQUIRE(TECH::Init_Historical_Entry(biology, field, application, 62));
    CHECK(biology.tech_field_id == field);
    CHECK(biology.research_cost_remaining == 62);
    CHECK(std::string(biology.buf) == "62 RP");
    REQUIRE(biology.visible_app_count == 1);
    CHECK(biology.app_ids[0] == application);
    CHECK(std::string(biology.field_name) == TECH::Technology_Fields_Name(field));
    CHECK(std::string(biology.app_names[0]) == TECH::Technology_Applications_Name(application, MOX::PLAYER_NUM));
}

TEST_CASE("technology help lists selectable hyper-advanced applications for an Uncreative empire") {
    for (int16_t group = 1; group <= 8; ++group) {
        CAPTURE(group);
        s_player player = {};
        player.traits[TRAIT_UNCREATIVE] = 1;

        int16_t field = MOX::first_field_in_group[group];
        while (field != TECH_FIELD_STARTING_TECH && field < TECH_FIELD_BIOLOGY) {
            player.tech_fields[field] = 3; // Completed regular tiers are not listed.
            field = TECHDATA::technology_fields[field].next_field_id;
        }
        REQUIRE(field >= TECH_FIELD_BIOLOGY);
        const int16_t app = TECH_APP_BIOLOGY + (field - TECH_FIELD_BIOLOGY);

        s_list_item items[TECH_FIELD_COUNT] = {};
        s_list_state list = TECH::g_tech_list_header;
        list.items = items;
        const auto build_list = [&] {
            char hyper_title[] = "Hyper-advanced";
            char* saved_title = MOX::hyper_field_title;
            s_player* saved_player = MOX::cur_plyr_ptr;
            MOX::hyper_field_title = hyper_title;
            MOX::cur_plyr_ptr = &player;
            int16_t& app_slot = TECHDATA::technology_fields[field].tech[0];
            const int16_t saved_app = app_slot;
            app_slot = app;
            TECH::Get_Group_List(&list, group);
            app_slot = saved_app;
            MOX::cur_plyr_ptr = saved_player;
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
        REQUIRE(items[0].app_count == 1);
        CHECK(items[0].group_color_index == 4);
        CHECK(items[0].tech_app_status[0] == 4);
        REQUIRE(items[0].group_color_index < std::size(list.group_colors));
        REQUIRE(items[0].tech_app_status[0] < std::size(list.group_colors));
        CHECK(list.group_colors[items[0].group_color_index] == &TECH::tech_color[2]);
        CHECK(list.group_colors[items[0].tech_app_status[0]] == &TECH::tech_color[2]);

        player.current_research_field = TECH_FIELD_STARTING_TECH;
        player.hyper_advanced_tech[field - TECH_FIELD_BIOLOGY] = 21;
        build_list();
        CHECK(list.num_items == 0);
    }
}
