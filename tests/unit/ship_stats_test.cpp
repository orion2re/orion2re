#include "pch.h"
#include "../fixtures/ship_rows.h"

#include "doctest/doctest.h"

namespace {
    struct s_ship_stats_fixture {
        game::s_game_state world;
        s_player& player = world.players.at(0);
        s_combat_data saved_display = MOX::global_combat_data;
        uint8_t saved_strategic_combat = MOX::settings.strategic_combat_flag;
        s_ratio16 saved_multiplier = SHIPMOVE::phase_shifter_speed_multiplier;

        s_ship_stats_fixture() {
            world.player_count = 1;
            ship_slots::Resize(world, 1);
            world.next_ship_id = 90001;
            test_ships::Rows(world).Replace_Row(0, s_ship_data{.id = game::id_ship{90000}});
            MOX::settings.strategic_combat_flag = 0;
            SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
            Ship().owner = game::owner_slot{0};
            Ship().d.ftl_type = DRIVE_NUCLEAR_DRIVE;
        }

        s_ship_data& Ship() { return ship_slots::At(world, 0); }

        ~s_ship_stats_fixture() {
            MOX::global_combat_data = saved_display;
            MOX::settings.strategic_combat_flag = saved_strategic_combat;
            SHIPMOVE::phase_shifter_speed_multiplier = saved_multiplier;
        }
    };
}

DOCTEST_TEST_CASE("Ship details show nuclear drive speed on support ships") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    s_ship_stats_fixture fixture;
    for (const auto type : {SHIP_TYPE_COLONY, SHIP_TYPE_OUTPOST, SHIP_TYPE_TRANSPORT}) {
        fixture.Ship().d.ship_type = type;
        COMBINIT::Load_Display_Combat_Ship(combat, fixture.world, fixture.Ship());
        DOCTEST_CHECK(MOX::global_combat_data.ship_id == game::id_ship{90000});
        DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, MOX::global_combat_data) == 2);
        DOCTEST_CHECK(static_cast<int>(MOX::global_combat_data.current_speed) == 0);
    }
}

DOCTEST_TEST_CASE("Ownerless design FTL speed excludes racial bonuses but retains equipment effects") {
    s_ship_stats_fixture fixture;
    SHIPMOVE::phase_shifter_speed_multiplier = {2, 1};

    for (const auto trans_dimensional : {0, 1}) {
        fixture.player.traits[TRAIT_TRANS_DIMENSIONAL] = trans_dimensional;
        DOCTEST_CHECK(SHIPMOVE::Effective_FTL_Speed(fixture.world, game::NO_OWNER, DRIVE_NUCLEAR_DRIVE, false) == 2);
        DOCTEST_CHECK(SHIPMOVE::Effective_FTL_Speed(fixture.world, game::NO_OWNER, DRIVE_NUCLEAR_DRIVE, true) == 4);
        DOCTEST_CHECK(SHIPMOVE::Effective_FTL_Speed(fixture.world, game::NO_OWNER, DRIVE_NO_DRIVE, true) == 0);
        DOCTEST_CHECK(SHIPMOVE::Effective_FTL_Speed(fixture.world, game::owner_slot{0}, DRIVE_NUCLEAR_DRIVE, false) ==
            2 + trans_dimensional * INITSHIP::td_ftl_bonus);
        DOCTEST_CHECK(SHIPMOVE::Effective_FTL_Speed(fixture.world, game::owner_slot{0}, DRIVE_NUCLEAR_DRIVE, true) ==
            2 * (2 + trans_dimensional * INITSHIP::td_ftl_bonus));
    }
}

DOCTEST_TEST_CASE("Ship details reflect the Phase Shifter strategic speed ratio") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    s_ship_stats_fixture fixture;
    fixture.Ship().d.ship_type = SHIP_TYPE_COMBAT;
    SHIPMOVE::phase_shifter_speed_multiplier = {2, 1};
    COMBINIT::Load_Display_Combat_Ship(combat, fixture.world, fixture.Ship());
    auto& display = MOX::global_combat_data;
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 2);

    struct_::Set_Bit_Field(fixture.Ship().d.special_device_flags, SPECIAL_PHASE_SHIFTER);
    COMBINIT::Load_Display_Combat_Ship(combat, fixture.world, fixture.Ship());
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 4);

    fixture.player.traits[TRAIT_TRANS_DIMENSIONAL] = 1;
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 2 * (2 + INITSHIP::td_ftl_bonus));
    fixture.player.traits[TRAIT_TRANS_DIMENSIONAL] = 0;

    SHIPMOVE::phase_shifter_speed_multiplier = {1, 2};
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 1);

    display.ftl_type = DRIVE_NO_DRIVE;
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 0);
    display.ftl_type = DRIVE_NUCLEAR_DRIVE;
    display.ship_id = game::NO_SHIP;
    DOCTEST_CHECK(CMBTDRW1::Ship_View_FTL_Speed(fixture.world, display) == 0);
}
