#include "pch.h"

#include "doctest/doctest.h"
#include "game/combat1.h"
#include "../fixtures/game_state.h"

namespace TEST_COMBAT1 {
    void Reset_(game::s_combat_context& combat_state);
    int Retarget_Count_();
    void Set_Time_Warp_Facilitator_(game::s_combat_context& combat_state);
    void Set_In_Stasis_(game::s_combat_context& combat_state);
    void Set_Phasing_Cloak_(game::s_combat_context& combat_state, int16_t ship_idx, bool time_warp);
    uint8_t Phasing_Timer_(game::s_combat_context& combat_state, int16_t ship_idx);
    void Set_Ordinary_Cloak_(
        game::s_combat_context& combat_state, int16_t ship_idx,
        int16_t special_id,
        int8_t cloak_state,
        bool damaged = false);
    int8_t Cloak_State_(game::s_combat_context& combat_state, int16_t ship_idx);
    int Cloak_Draw_Count_();
    extern std::vector<std::array<int16_t, 3>> cloak_draws;
} // namespace TEST_COMBAT1

namespace TEST_STASIS_AREA_EFFECTS {
    void Reset_(game::s_combat_context& combat_state);
    void Set_Special_(game::s_combat_context& combat_state, int16_t ship_idx, int16_t special_id);
    void Set_In_Stasis_(game::s_combat_context& combat_state, int16_t ship_idx, bool in_stasis);
} // namespace TEST_STASIS_AREA_EFFECTS

DOCTEST_TEST_CASE("initiative missile pass retargets fighters from both sides") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    CMBTMIS::smarter_fighter_retargeting = true;
    MOX::combat_init = 1;
    for (int16_t i = 0; i < 2; ++i) {
        s_missile& fighter = owner.Combat().missile[i];
        fighter.type = WEAPON_INTERCEPTOR;
        fighter.quantity = 4;
        fighter.owner = game::owner_slot{static_cast<int>(i)};
        fighter.source_unit_idx = i;
        fighter.target_unit_idx = 1 - i;
        fighter.fighter_count = 2;
    }
    TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;

    COMBAT1::Seeking_Missiles(owner, game::owner_slot{0}, false);

    DOCTEST_CHECK(TEST_COMBAT1::Retarget_Count_() == 2);
    CMBTMIS::smarter_fighter_retargeting = false;
}

DOCTEST_TEST_CASE("fighter reaching a destroyed ship retargets instead of disappearing") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    CMBTMIS::smarter_fighter_retargeting = true;
    MOX::combat_init = 1;
    owner.Combat().combat_data[1].unit_status = 5;
    s_missile& fighter = owner.Combat().missile[0];
    fighter.type = WEAPON_INTERCEPTOR;
    fighter.quantity = 4;
    fighter.owner = game::owner_slot{0};
    fighter.target_unit_idx = 1;
    fighter.fighter_count = 2;
    fighter.travel_dist = 1;
    fighter.is_active = 1;
    TECHDATA::weapons[WEAPON_INTERCEPTOR].type = WEAPON_TYPE_FIGHTER;

    COMBAT1::Seeking_Missiles(owner, game::owner_slot{0}, false);

    DOCTEST_CHECK(TEST_COMBAT1::Retarget_Count_() == 2);
    DOCTEST_CHECK(fighter.type == WEAPON_INTERCEPTOR);
    CMBTMIS::smarter_fighter_retargeting = false;
}

DOCTEST_TEST_CASE("time warp pass includes only functional TWF ships") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    TEST_COMBAT1::Reset_(combat);

    DOCTEST_CHECK(COMBAT1::Combat_Ship_Participates_In_Pass(combat, 0, false));
    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Ship_Participates_In_Pass(combat, 0, true));

    TEST_COMBAT1::Set_Time_Warp_Facilitator_(combat);
    DOCTEST_CHECK(COMBAT1::Combat_Ship_Participates_In_Pass(combat, 0, true));

    TEST_COMBAT1::Set_In_Stasis_(combat);
    DOCTEST_CHECK_FALSE(COMBAT1::Combat_Ship_Participates_In_Pass(combat, 0, true));
}

DOCTEST_TEST_CASE("intermediate initiative cloak maintenance applies only to TWF ships") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    TEST_COMBAT1::Set_Phasing_Cloak_(owner.Combat(), 0, true);
    TEST_COMBAT1::Set_Phasing_Cloak_(owner.Combat(), 1, false);

    COMBAT1::Update_Phasing_Cloak_Timers(owner, owner.Combat(), true);

    DOCTEST_CHECK(TEST_COMBAT1::Phasing_Timer_(owner.Combat(), 0) == 1);
    DOCTEST_CHECK(TEST_COMBAT1::Phasing_Timer_(owner.Combat(), 1) == 2);
}

DOCTEST_TEST_CASE("phasing cloak expiry draws in legacy order before changing state") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    TEST_COMBAT1::Set_Phasing_Cloak_(owner.Combat(), 0, true);
    auto& live = owner.Combat();
    COMBAT1::Update_Phasing_Cloak_Timers(owner, live, true);
    DOCTEST_CHECK(TEST_COMBAT1::cloak_draws.empty());
    COMBAT1::Update_Phasing_Cloak_Timers(owner, live, true);
    DOCTEST_CHECK((TEST_COMBAT1::cloak_draws == std::vector<std::array<int16_t, 3>>{{0, 5, 4}, {0, 1, 4}}));
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(live, 0) == 1);
}

DOCTEST_TEST_CASE("ordinary recloaking accepts every enabled working cloak") {
    game::s_game owner;
    const int16_t cloak_types[] = {
        SPECIAL_CLOAKING_DEVICE,
        SPECIAL_PHASING_CLOAK,
        SPECIAL_STEALTH_FIELD,
    };

    for (int16_t special_id : cloak_types) {
        TEST_COMBAT1::Reset_(owner.Combat());
        CMBTFIR2::combat_bonus.stealth_field_beam_defense = 50;
        TEST_COMBAT1::Set_Ordinary_Cloak_(owner.Combat(), 0, special_id, 2);
        COMBAT1::recloak_next_turn = 1;

        COMBAT1::Update_Ordinary_Cloak(owner, 0);

        DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 1);
        DOCTEST_CHECK(TEST_COMBAT1::Cloak_Draw_Count_() == 1);
    }
}

DOCTEST_TEST_CASE("classic ordinary recloaking waits one start of turn") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    TEST_COMBAT1::Set_Ordinary_Cloak_(owner.Combat(),
        0, SPECIAL_PHASING_CLOAK, 2);

    COMBAT1::Update_Ordinary_Cloak(owner, 0);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 2);

    COMBAT1::Init_Ship_For_Start_Of_Turn(owner.world, owner.Combat(), 0);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 3);

    COMBAT1::Update_Ordinary_Cloak(owner, 0);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 1);
}

DOCTEST_TEST_CASE("ordinary recloaking rejects disabled or damaged cloaks") {
    game::s_game owner;
    TEST_COMBAT1::Reset_(owner.Combat());
    TEST_COMBAT1::Set_Ordinary_Cloak_(owner.Combat(),
        0, SPECIAL_STEALTH_FIELD, 2);
    COMBAT1::recloak_next_turn = 1;
    CMBTFIR2::combat_bonus.stealth_field_beam_defense = 0;
    COMBAT1::Update_Ordinary_Cloak(owner, 0);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 2);

    TEST_COMBAT1::Reset_(owner.Combat());
    TEST_COMBAT1::Set_Ordinary_Cloak_(owner.Combat(),
        0, SPECIAL_CLOAKING_DEVICE, 2, true);
    COMBAT1::recloak_next_turn = 1;
    COMBAT1::Update_Ordinary_Cloak(owner, 0);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_State_(owner.Combat(), 0) == 2);
    DOCTEST_CHECK(TEST_COMBAT1::Cloak_Draw_Count_() == 0);
}

DOCTEST_TEST_CASE("generated Antaran ships retain tactical movement") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_STASIS_AREA_EFFECTS::Reset_(combat);
    s_combat_data& ship = combat.combat_data[0];
    ship.owner = game::owner_slot{MAX_PLAYERS};
    ship.previous_owner = game::owner_slot{MAX_PLAYERS};
    ship.ship_id = game::NO_SHIP;
    ship.ftl_type = DRIVE_HYPER_DRIVE;
    ship.combat_speed_base = 12;
    ship.drive_max_hits = 10;
    ship.drive_current_hits = 10;

    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 12);

    ship.ftl_type = DRIVE_NO_DRIVE;
    DOCTEST_CHECK(COMBAT1::Calc_Current_Speed(world, combat, 0) == 0);
}

DOCTEST_TEST_CASE("turn preparation uses supplied traits, stasis links and weapon counters") {
    auto live = std::make_unique<game::s_combat_context>();
    TEST_COMBAT1::Reset_(*live);
    test::s_saved_value bonus{COMBAT1::td_combat_speed_bonus};
    test::s_saved_value torpedo_type{TECHDATA::weapons[WEAPON_PROTON_TORPEDO].type};
    COMBAT1::td_combat_speed_bonus = 3;
    TECHDATA::weapons[WEAPON_PROTON_TORPEDO].type = WEAPON_TYPE_TORPEDO;
    auto world = std::make_unique<game::s_game_state>();
    world->players[0].traits[TRAIT_TRANS_DIMENSIONAL] = 1;
    auto combat = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 3> units{};
    combat->combat_data = units.data();
    combat->combat_total_ship_count = units.size();
    auto& ship = units[1];
    ship.owner = game::owner_slot{0};
    ship.ship_id = game::id_ship{90000};
    ship.ftl_type = DRIVE_HYPER_DRIVE;
    ship.combat_speed_base = 12;
    ship.drive_max_hits = 10;
    ship.drive_current_hits = 8;
    ship.black_hole_source_idx = COMBAT_SHIP_NONE;
    ship.stasis_source_idx = COMBAT_SHIP_NONE;
    ship.combat_status_flags = 0xff;
    ship.weapons[0].weapon_id = WEAPON_STASIS_FIELD;
    ship.weapons[0].count = 2;
    ship.weapons[1].weapon_id = WEAPON_PROTON_TORPEDO;
    ship.weapons[1].count = 1;
    ship.weapons[1].ammo = 2;
    units[2].stasis_source_idx = 1;
    const auto live_speed = live->combat_data[1].current_speed;
    const auto live_reserve = live->movement_reserve[1];

    COMBAT1::Init_Ship_For_Start_Of_Turn(*world, *combat, 1);
    DOCTEST_CHECK((ship.current_speed == 10)); // 12 * 3/5, plus the supplied trait.
    DOCTEST_CHECK((ship.movement_left == 10));
    DOCTEST_CHECK(combat->movement_reserve[1] == 5);
    DOCTEST_CHECK(ship.combat_status_flags == (1 << 4));
    DOCTEST_CHECK(ship.weapons[0].shots_left == 1);
    DOCTEST_CHECK(ship.weapons[1].shots_left == 1);
    DOCTEST_CHECK(ship.weapons[1].ammo == 1);
    DOCTEST_CHECK((live->combat_data[1].current_speed == live_speed));
    DOCTEST_CHECK(live->movement_reserve[1] == live_reserve);
}

DOCTEST_TEST_CASE("stasis disables warp dissipator") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    TEST_STASIS_AREA_EFFECTS::Reset_(combat);
    combat.combat_data[1].owner = game::owner_slot{1};
    TEST_STASIS_AREA_EFFECTS::Set_Special_(combat, 1, SPECIAL_WARP_DISSIPATOR);

    DOCTEST_CHECK(COMBAT1::Enemy_Dissipator_Exists(combat, game::owner_slot{0}) == 1);

    TEST_STASIS_AREA_EFFECTS::Set_In_Stasis_(combat, 1, true);
    DOCTEST_CHECK(COMBAT1::Enemy_Dissipator_Exists(combat, game::owner_slot{0}) == 0);
}

DOCTEST_TEST_CASE("retreat completes and clears continuing effects in its own arena") {
    auto live = std::make_unique<game::s_combat_context>();
    TEST_COMBAT1::Reset_(*live);
    const auto live_ship_status = live->combat_data[0].unit_status;
    auto combat = std::make_unique<game::s_combat_context>();
    std::array<s_combat_data, 4> units{};
    combat->combat_data = units.data();
    combat->combat_total_ship_count = units.size();
    units[1].is_retreating = 1;
    units[1].special_cooldown = 2;
    units[2].stasis_source_idx = units[2].black_hole_source_idx = units[2].special_cooldown = 1;
    units[2].black_hole_flag = 2;
    units[3].stasis_source_idx = 2;
    const auto world = std::make_unique<game::s_game_state>();
    int16_t ordnance[15]{};
    COMBAT1::Complete_Tactical_Retreat(*world, *combat, 1, ordnance);
    DOCTEST_CHECK(units[1].unit_status == 5);
    DOCTEST_CHECK(units[1].is_retreating == 2);
    DOCTEST_CHECK((units[1].special_cooldown == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((units[2].stasis_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((units[2].black_hole_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((units[2].special_cooldown == COMBAT_SHIP_NONE));
    DOCTEST_CHECK(units[2].black_hole_flag == 0);
    DOCTEST_CHECK((units[3].stasis_source_idx == 2));
    DOCTEST_CHECK(live->combat_data[0].unit_status == live_ship_status);
}

DOCTEST_TEST_CASE("continuing effect cleanup clears outgoing and incoming links") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_STASIS_AREA_EFFECTS::Reset_(combat);
    s_combat_data& source = combat.combat_data[0];
    s_combat_data& target = combat.combat_data[1];
    source.special_cooldown = 1;
    target.special_cooldown = 0;
    target.stasis_source_idx = 0;
    target.black_hole_flag = 1;
    target.black_hole_source_idx = 0;

    COMBAT1::Remove_Continuing_Effect_Specials(combat, world, 0);

    DOCTEST_CHECK((source.special_cooldown == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((target.special_cooldown == COMBAT_SHIP_NONE));
    DOCTEST_CHECK((target.stasis_source_idx == COMBAT_SHIP_NONE));
    DOCTEST_CHECK(target.black_hole_flag == 0);
    DOCTEST_CHECK((target.black_hole_source_idx == COMBAT_SHIP_NONE));
}

DOCTEST_TEST_CASE("continuous BHG keeps one shot committed to an active target") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_STASIS_AREA_EFFECTS::Reset_(combat);
    combat.combat_data[0].weapons[0].weapon_id = WEAPON_BLACK_HOLE_GENERATOR;
    combat.combat_data[0].weapons[0].count = 2;
    combat.combat_data[1].black_hole_source_idx = 0;

    COMBAT1::Init_Ship_For_Start_Of_Turn(world, combat, 0);
    DOCTEST_CHECK(combat.combat_data[0].weapons[0].shots_left == 2);

    COMBAT1::continuous_bhg = 1;
    COMBAT1::Init_Ship_For_Start_Of_Turn(world, combat, 0);
    DOCTEST_CHECK(combat.combat_data[0].weapons[0].shots_left == 1);
}

DOCTEST_TEST_CASE("start-of-turn initialization refreshes defensive-fire range") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state world;
    TEST_STASIS_AREA_EFFECTS::Reset_(combat);
    s_combat_data& attacker = combat.combat_data[0];
    attacker.owner = game::owner_slot{0};
    attacker.weapons[0].weapon_id = WEAPON_LASER_CANNON;
    attacker.weapons[0].count = 1;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;

    COMBAT1::Init_Ship_For_Start_Of_Turn(world, combat, 0);

    DOCTEST_CHECK(attacker.weapons[0].shots_left == 1);
    DOCTEST_CHECK(attacker.ai_range_tactic == 6);

    attacker.weapons[0].count = 0;
    COMBAT1::Init_Ship_For_Start_Of_Turn(world, combat, 0);
    DOCTEST_CHECK(attacker.ai_range_tactic == -1);
}
