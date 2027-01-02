#include "pch.h"
#include "../fixtures/ship_rows.h"

#include "doctest/doctest.h"
#include "game/flt1.h"
#include "game/ship_scrap.h"

namespace TEST_FLEET_SUMMARY {
    extern void (*on_confirmation)(game::s_game&);
    void Reset_Scroll_Draw_();
    void Reset_Tech_Plunder_(game::s_game_state& world);
    void Set_Best_Fuel_(int16_t fuel_id);
    void Set_Random_Percentage_(uint32_t value);
    int16_t Window_Left_();
    int16_t Window_Right_();
    int16_t Line_Count_();
    int16_t Animation_Draw_Count_();
    int16_t Animation_X_();
    uint32_t Candidate_Count_();
    int16_t Grant_Count_();
    int16_t Granted_Tech_(int16_t index);
}

DOCTEST_TEST_CASE("scrap confirmation follows a reordered ship but rejects its replacement") {
    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    TEST_FLEET_SUMMARY::Reset_Tech_Plunder_(state);
    state = {};
    const auto star = game::Create_Star(state, {.has_colony = game::player_bitmap::From_Byte(1)});
    DOCTEST_REQUIRE(star);
    state.next_ship_id = 90003;
    ship_slots::Resize(state, 2);
    test_ships::Rows(state).resize(2);
    const game::id_ship key{90000}, other{90001};
    s_ship_data ship{};
    ship.id = key;
    ship.officer_id = game::NO_LEADER;
    ship.d.cost = 100;
    test_ships::Rows(state).Replace_Row(0, ship);
    test_ships::Rows(state).Replace_Row(1, s_ship_data{.id = other});

    DOCTEST_SUBCASE("reordered selection") {
        TEST_FLEET_SUMMARY::on_confirmation = [](game::s_game& game) { test_ships::Rows(game.world).Swap_Rows(0, 1); };
        const game::id_ship keys[] = {key};
        DOCTEST_CHECK(FLT1::Scrap_Ships(*owner, game::id_player{0}, keys, true));
        DOCTEST_CHECK((state.players[0].bc == 50));
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 0));
        DOCTEST_CHECK((test_ships::Rows(state)[1].status == 5));
    }
    DOCTEST_SUBCASE("replacement selection") {
        TEST_FLEET_SUMMARY::on_confirmation = [](game::s_game& game) {
            test_ships::Rows(game.world).Set_Key_At_Row(0, game::id_ship{90002});
        };
        const game::id_ship keys[] = {key, other};
        DOCTEST_CHECK_FALSE(FLT1::Scrap_Ships(*owner, game::id_player{0}, keys, true));
        DOCTEST_CHECK((state.players[0].bc == 0));
        DOCTEST_CHECK((test_ships::Rows(state)[0].status == 0));
        DOCTEST_CHECK((test_ships::Rows(state)[1].status == 0));
    }
    TEST_FLEET_SUMMARY::on_confirmation = nullptr;
}

DOCTEST_TEST_CASE("current fleet summary follows the selected stack") {
    game::s_game_state world;
    MOX::ship_icon_count = 2;
    MOX::small_ship_stack_ptr = 1;
    test_ships::Rows(world).Set_Key_At_Row(0, game::id_ship{7});
    test_ships::Rows(world).Set_Key_At_Row(1, game::id_ship{42});
    test_ships::Add_Visible_Stack(world, {0});
    test_ships::Add_Visible_Stack(world, {1});
    MOX::ship_icon[0].node_idx = 0;
    MOX::ship_icon[1].node_idx = 1;
    MOX::scanned_small_ship = 0;
    MOX::galaxy_map_scanned_star = game::id_star{70000};

    FLT1::Restore_Current_Fleet_Summary(world);

    DOCTEST_CHECK(MOX::scanned_small_ship == 1);
    DOCTEST_CHECK(MOX::galaxy_map_scanned_star == game::NO_STAR);
}

DOCTEST_TEST_CASE("current fleet summary clears invalid stack state") {
    game::s_game_state world;
    MOX::ship_icon_count = 1;
    MOX::small_ship_stack_ptr = -1;
    MOX::scanned_small_ship = 0;
    MOX::galaxy_map_scanned_star = game::id_star{70000};

    FLT1::Restore_Current_Fleet_Summary(world);

    DOCTEST_CHECK(MOX::scanned_small_ship == -1);
    DOCTEST_CHECK(MOX::galaxy_map_scanned_star == game::NO_STAR);
}

DOCTEST_TEST_CASE("fleet scrollbar uses screen-specific geometry") {
    s_scroll_bar scroll_bar{};
    scroll_bar.thumb_height_px = 10;
    scroll_bar.track_len_px = 121;
    scroll_bar.thumb_center_y = 100;
    MOX::scroll_bar = &scroll_bar;

    MOX::current_screen = SCREEN_OFFICERS;
    TEST_FLEET_SUMMARY::Reset_Scroll_Draw_();
    FLT1::Fill_FltScrn_Scroll_Bar();

    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Window_Left_() == 0x267);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Window_Right_() == 0x26D);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Line_Count_() == 6);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Animation_Draw_Count_() == 0);

    MOX::current_screen = SCREEN_FLEET;
    TEST_FLEET_SUMMARY::Reset_Scroll_Draw_();
    FLT1::Fill_FltScrn_Scroll_Bar();

    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Window_Left_() == 0x25E);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Window_Right_() == 0x26A);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Line_Count_() == 12);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Animation_Draw_Count_() == 1);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Animation_X_() == 0x25D);
}

DOCTEST_TEST_CASE("scrap plunder includes shields and skips absent components") {
    auto owner = std::make_unique<game::s_game>();
    TEST_FLEET_SUMMARY::Reset_Tech_Plunder_(owner->world);

    s_ship_data ship{};
    ship.d.shield_type = SHIELD_CLASS_I_SHIELD;
    TECHDATA::shields[SHIELD_CLASS_I_SHIELD].tech_app_id = TECH_APP_CLASS_I_SHIELD;

    ship_scrap::Recover_Technology(*owner, ship, game::id_player{0}, MOX::Tech_Grant_Context());

    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Candidate_Count_() == 1);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Grant_Count_() == 1);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Granted_Tech_(0) == TECH_APP_CLASS_I_SHIELD);
}

DOCTEST_TEST_CASE("scrap plunder inspects all eight weapon slots") {
    for (int16_t slot = 0; slot < SCRAP_TECH_WEAPON_SLOT_COUNT; ++slot) {
        auto owner = std::make_unique<game::s_game>();
        TEST_FLEET_SUMMARY::Reset_Tech_Plunder_(owner->world);

        s_ship_data ship{};
        ship.d.ship_weapon[slot].type = WEAPON_MASS_DRIVER;
        TECHDATA::weapons[WEAPON_MASS_DRIVER].tech_app_id = TECH_APP_MASS_DRIVER;

        ship_scrap::Recover_Technology(*owner, ship, game::id_player{0}, MOX::Tech_Grant_Context());

        DOCTEST_INFO("weapon slot: " << slot);
        DOCTEST_CHECK(TEST_FLEET_SUMMARY::Candidate_Count_() == 1);
        DOCTEST_CHECK(TEST_FLEET_SUMMARY::Grant_Count_() == 1);
        DOCTEST_CHECK(TEST_FLEET_SUMMARY::Granted_Tech_(0) == TECH_APP_MASS_DRIVER);
    }
}

DOCTEST_TEST_CASE("scrap plunder grants duplicate applications once") {
    auto owner = std::make_unique<game::s_game>();
    TEST_FLEET_SUMMARY::Reset_Tech_Plunder_(owner->world);
    TEST_FLEET_SUMMARY::Set_Random_Percentage_(1);

    s_ship_data ship{};
    ship.d.ship_weapon[0].type = WEAPON_MASS_DRIVER;
    ship.d.ship_weapon[1].type = WEAPON_MASS_DRIVER;
    TECHDATA::weapons[WEAPON_MASS_DRIVER].tech_app_id = TECH_APP_MASS_DRIVER;

    ship_scrap::Recover_Technology(*owner, ship, game::id_player{0}, MOX::Tech_Grant_Context());

    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Candidate_Count_() == 2);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Grant_Count_() == 1);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Granted_Tech_(0) == TECH_APP_MASS_DRIVER);
}

DOCTEST_TEST_CASE("scrap plunder stores every accepted candidate safely") {
    auto owner = std::make_unique<game::s_game>();
    TEST_FLEET_SUMMARY::Reset_Tech_Plunder_(owner->world);
    TEST_FLEET_SUMMARY::Set_Best_Fuel_(FUEL_STANDARD_FUEL_CELLS);
    TEST_FLEET_SUMMARY::Set_Random_Percentage_(1);

    s_ship_data ship{};
    TECHDATA::fuel[FUEL_STANDARD_FUEL_CELLS].tech_app_id = 1;

    ship.d.shield_type = SHIELD_CLASS_I_SHIELD;
    TECHDATA::shields[SHIELD_CLASS_I_SHIELD].tech_app_id = 2;
    ship.d.ftl_type = DRIVE_NUCLEAR_DRIVE;
    TECHDATA::drives[DRIVE_NUCLEAR_DRIVE].tech_app_id = 3;
    ship.d.computer_type = COMPUTER_ELECTRONIC_COMPUTER;
    TECHDATA::computers[COMPUTER_ELECTRONIC_COMPUTER].tech_app_id = 4;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    TECHDATA::armor[ARMOR_TITANIUM_ARMOR].tech_app_id = 5;

    for (int16_t slot = 0; slot < SCRAP_TECH_WEAPON_SLOT_COUNT; ++slot) {
        int16_t weapon_type = slot + 1;
        ship.d.ship_weapon[slot].type = weapon_type;
        TECHDATA::weapons[weapon_type].tech_app_id = slot + 6;
    }

    for (int16_t special = 1; special < SPECIAL_REGENERATION; ++special) {
        ship.d.special_device_flags[special / 8] |= (int8_t)(1 << (special % 8));
        TECHDATA::specials[special].tech_app_id = special + 13;
    }

    ship_scrap::Recover_Technology(*owner, ship, game::id_player{0}, MOX::Tech_Grant_Context());

    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Candidate_Count_() == SCRAP_TECH_CANDIDATE_CAPACITY);
    DOCTEST_CHECK(TEST_FLEET_SUMMARY::Grant_Count_() == SCRAP_TECH_ACQUIRED_CAPACITY);
}
