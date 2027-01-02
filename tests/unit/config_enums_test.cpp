#include "config/generated/config_enums.h"

#include <doctest/doctest.h>

#include <cstring>

TEST_CASE("weapon firing arcs use back consistently with back_extended") {
    const config::s_generated_enum* arcs =
        config::Find_Generated_Enum("weapon_firing_arc");
    REQUIRE(arcs != nullptr);

    const config::s_generated_enum_symbol* back =
        config::Find_Generated_Enum_Symbol(arcs, "back");
    REQUIRE(back != nullptr);
    CHECK(back->value == 0x08);
    CHECK(config::Find_Generated_Enum_Value(arcs, 0x08) == back);
    CHECK(config::Find_Generated_Enum_Symbol(arcs, "rear") == nullptr);

    const config::s_generated_enum_symbol* extended =
        config::Find_Generated_Enum_Symbol(arcs, "back_extended");
    REQUIRE(extended != nullptr);
    CHECK(extended->value == 0x04);
}

TEST_CASE("technology AI categories preserve the stock numeric mapping") {
    const config::s_generated_enum* categories =
        config::Find_Generated_Enum("technology_ai_category");
    REQUIRE(categories != nullptr);

    const char* const names[] = {
        "food_and_farming", "industry", "research", "trade_and_economy",
        "pollution_control", "empire_infrastructure", "population_growth",
        "planetary_habitability", "barracks", "bases_and_system_defenses",
        "planetary_shields", "empire_advances", "espionage_and_psionics",
        "government_upgrades", "communications", "ground_combat_equipment",
        "ground_combat_rifles", "ship_and_logistics_advances", "ship_drives",
        "bombs", "biological_weapons", "missiles_and_torpedoes",
        "ship_construction_and_transport", "ship_maneuvering",
        "sensors_and_scanners", "ship_computers", "beam_weapons",
        "beam_weapon_support", "missile_defense_and_disruption",
        "missile_upgrades", "fighter_and_bomber_bays", "ship_durability",
        "ship_armor", "ship_shields", "ship_shield_upgrades",
        "boarding_and_capture", "ship_utility", "cloaking_and_stealth",
        "exotic_ship_specials", "fuel_cells", "morale_and_entertainment",
        "hyper_advanced_research",
    };
    REQUIRE(categories->value_count == std::size(names));
    for (int64_t id = 0; id < static_cast<int64_t>(std::size(names)); ++id) {
        CAPTURE(id);
        const auto* symbol =
            config::Find_Generated_Enum_Symbol(categories, names[id]);
        REQUIRE(symbol != nullptr);
        CHECK(symbol->value == id);
        CHECK(config::Find_Generated_Enum_Value(categories, id) == symbol);
    }
    CHECK(config::Find_Generated_Enum_Value(categories, 42) == nullptr);
    CHECK(config::Find_Generated_Enum_Value(categories, 59) == nullptr);
}

TEST_CASE("generated configuration enums provide canonical bidirectional lookup") {
    const config::s_generated_enum* applications =
        config::Find_Generated_Enum("technology_application");
    REQUIRE(applications != nullptr);
    CHECK(applications->value_count == 212);

    const config::s_generated_enum_symbol* plasma =
        config::Find_Generated_Enum_Symbol(applications, "plasma_cannon");
    REQUIRE(plasma != nullptr);
    CHECK(plasma->value == 137);
    CHECK(config::Find_Generated_Enum_Value(applications, 137) == plasma);

    const config::s_generated_enum* fields =
        config::Find_Generated_Enum("technology_field_index");
    REQUIRE(fields != nullptr);
    CHECK(fields->value_count == 83);
    REQUIRE(config::Find_Generated_Enum_Value(fields, 59) != nullptr);
    CHECK(std::strcmp(
              config::Find_Generated_Enum_Value(fields, 59)->name,
              "plasma_physics") == 0);

    const config::s_generated_enum* statuses =
        config::Find_Generated_Enum("technology_status");
    REQUIRE(statuses != nullptr);
    CHECK(statuses->value_count == 3);
    REQUIRE(config::Find_Generated_Enum_Value(statuses, 2) != nullptr);
    CHECK(std::strcmp(
              config::Find_Generated_Enum_Value(statuses, 2)->name,
              "researched") == 0);

    CHECK(config::Find_Generated_Enum(nullptr) == nullptr);
    CHECK(config::Find_Generated_Enum("missing") == nullptr);
    CHECK(config::Find_Generated_Enum_Symbol(nullptr, "missing") == nullptr);
    CHECK(config::Find_Generated_Enum_Symbol(fields, nullptr) == nullptr);
    CHECK(config::Find_Generated_Enum_Value(nullptr, 0) == nullptr);
    CHECK(config::Find_Generated_Enum_Value(fields, -1) == nullptr);

    const config::s_generated_enum missing_values = {
        "malformed",
        nullptr,
        1,
    };
    CHECK(config::Find_Generated_Enum_Symbol(
              &missing_values, "missing") == nullptr);
    CHECK(config::Find_Generated_Enum_Value(&missing_values, 0) == nullptr);

    const config::s_generated_enum_symbol unnamed[] = {
        {nullptr, 0},
    };
    const config::s_generated_enum unnamed_symbol = {
        "malformed",
        unnamed,
        std::size(unnamed),
    };
    CHECK(config::Find_Generated_Enum_Symbol(
              &unnamed_symbol, "missing") == nullptr);
}