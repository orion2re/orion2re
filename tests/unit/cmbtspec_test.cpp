#include "pch.h"

#include "doctest/doctest.h"
#include "game/cmbtspec.h"

namespace TEST_CMBTSPEC {
    void Set_Frames_(uint16_t count);
    extern int draw_count, glass_count, flip_count, bounds_count;
    extern int16_t draw_x, draw_y, flip_mode;
    extern int16_t requested_width, requested_height;
    extern int32_t last_resource, last_string, last_allocation;
    extern int remaining_queries, grid_calls, recalculate_calls, full_draw_calls;
    extern int16_t grid_ship, recalculated_ship;
    extern bool reset_movement;
    extern int explosion_queries;
    extern int16_t explosion_ship;
    extern int replace_calls;
    extern int16_t replaced_start, replaced_count;
    extern uint8_t replaced_colors[32];
    extern int restore_window_calls, sound_calls, loop_calls;
    extern int16_t last_sound;
    extern int32_t loop_channel, faded_channel;
    extern int8_t loop_count;
    extern int16_t window[4];
    void Reset_(game::s_combat_context& combat_state);
    int32_t Random_Call_Count_();
    int32_t Cosmetic_Random_Call_Count_();
    int32_t Apply_Ship_Damage_Call_Count_();
    int32_t Applied_Ship_Damage_();
    int32_t Cloak_Frame_Count_();
    int16_t Damage_Indicator_Total_();
    int32_t Missile_Move_Call_Count_();
    int16_t Missile_Move_Distance_();
    void Set_Missile_Move_Result_(char result);
    int32_t Missile_Resolve_Call_Count_();
    void Set_Random_Result_(uint32_t value);
    int16_t Bitmap_Line_X1_();
    int16_t Bitmap_Line_Y1_();
    int16_t Bitmap_Line_X2_();
    int16_t Bitmap_Line_Y2_();
}

namespace CMBTSPEC {
    bool __cdecl Draw_Clipped_Tractor_Line(
        int16_t x1, int16_t y1, int16_t x2, int16_t y2, s_animation_header* bitmap);
}

DOCTEST_TEST_CASE("engine sound starts one loop and releases its handle") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    TEST_CMBTSPEC::Reset_(combat);
    CMBTSPEC::Start_Ship_Engine_SFX();
    CMBTSPEC::Start_Ship_Engine_SFX();
    DOCTEST_CHECK(TEST_CMBTSPEC::sound_calls == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_sound == 0x1f);
    DOCTEST_CHECK(TEST_CMBTSPEC::loop_calls == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::loop_channel == 7);
    DOCTEST_CHECK(TEST_CMBTSPEC::loop_count == -1);
    CMBTSPEC::End_Ship_Engine_SFX();
    DOCTEST_CHECK(TEST_CMBTSPEC::faded_channel == 7);
    DOCTEST_CHECK(CMBTSPEC::g_engine_sfx_handle == 0);
}

DOCTEST_TEST_CASE("stasis ball chooses the facing asset and centers its visible bounds") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    TEST_CMBTSPEC::Reset_(combat);
    combat.combat_data[1].x = 5;
    combat.combat_data[1].y = 6;
    combat.combat_data[1].facing_dir = 5;
    const game::s_game_state world;
    CMBTSPEC::Draw_Stasis_Ball(combat, world, 1, 100, 3, 4);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_string == 224);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_resource == 56);
    DOCTEST_CHECK(TEST_CMBTSPEC::flip_count == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::flip_mode == 0);
    DOCTEST_CHECK(TEST_CMBTSPEC::glass_count == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::bounds_count == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::draw_x == 88);
    DOCTEST_CHECK(TEST_CMBTSPEC::draw_y == 114);
}

DOCTEST_TEST_CASE("plasma web uses bitmap sizing and real frame metadata") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(2);
    MOX::ship_frame = 3;
    combat.combat_data[1].facing_dir = 5;
    const game::s_game_state world;
    CMBTSPEC::Draw_Plasma_Web(combat, world, 1, 20, 30);
    DOCTEST_CHECK(TEST_CMBTSPEC::requested_width == 80);
    DOCTEST_CHECK(TEST_CMBTSPEC::requested_height == 80);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_allocation == 512);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_resource == 34);
    DOCTEST_CHECK(TEST_CMBTSPEC::flip_mode == 0);
    DOCTEST_CHECK(TEST_CMBTSPEC::glass_count == 1);
    DOCTEST_CHECK((MOX::draw_ship_bitmap->current_frame == 1));
    DOCTEST_CHECK(TEST_CMBTSPEC::draw_x == -30);
    DOCTEST_CHECK(TEST_CMBTSPEC::draw_y == -20);
}

DOCTEST_TEST_CASE("tractor attachment recalculates the target before continuing its beam") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(8);
    combat.combat_data[0].x = 5;
    combat.combat_data[0].y = 6;
    combat.combat_data[1].x = 7;
    combat.combat_data[1].y = 8;
    CMBTSPEC::Tractor_Beam(owner, 0, 1);
    DOCTEST_CHECK((owner.Combat().combat_data[0].special_cooldown == 1));
    DOCTEST_CHECK(TEST_CMBTSPEC::recalculate_calls == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::recalculated_ship == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::reset_movement);
    CMBTSPEC::Draw_Continuing_Tractor(owner.Combat(), owner.world, 0);
    DOCTEST_CHECK(TEST_CMBTSPEC::remaining_queries == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::last_allocation == 59900);
    DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_X1_() == 100);
    DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_Y1_() == 120);
    DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_X2_() == 140);
    DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_Y2_() == 160);
}

DOCTEST_TEST_CASE("transporter beam restores the saved drawing window") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(3);
    const int16_t expected[] = {3, 4, 100, 120};
    CMBTSPEC::Draw_Transporter_Bomb_Beam(owner, 0, 100, 40);
    DOCTEST_CHECK(TEST_CMBTSPEC::glass_count == 8);
    DOCTEST_CHECK(TEST_CMBTSPEC::restore_window_calls == 1);
    for (int i = 0; i < 4; ++i) DOCTEST_CHECK(TEST_CMBTSPEC::window[i] == expected[i]);
    DOCTEST_CHECK(MOX::dont_draw_ship == -1);
}

DOCTEST_TEST_CASE("ship destruction refreshes grids after the explosion animation") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(2);
    combat.combat_data[1].officer_id = game::NO_LEADER;
    CMBTSPEC::Destroy_Ship_FX(owner, 1, 100, 120, 1);
    DOCTEST_CHECK((owner.Combat().combat_data[1].unit_status == 5));
    DOCTEST_CHECK(TEST_CMBTSPEC::full_draw_calls == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::grid_calls == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::grid_ship == owner.Combat().cur_ship);
    DOCTEST_CHECK(TEST_CMBTSPEC::draw_count == 2);
    DOCTEST_CHECK(MOX::dont_draw_ship == -1);
}

DOCTEST_TEST_CASE("drive explosions use the supplied damage for their spherical effect") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    CMBTSPEC::Destroy_Ship_FX(owner, 0, 0, 0, 3);
    DOCTEST_CHECK(TEST_CMBTSPEC::explosion_queries == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::explosion_ship == 0);
    DOCTEST_CHECK(TEST_CMBTSPEC::Apply_Ship_Damage_Call_Count_() == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::Applied_Ship_Damage_() == 42);
    DOCTEST_CHECK((owner.Combat().combat_data[0].unit_status == 5));
}

DOCTEST_TEST_CASE("defending monster explosions remap each flipped animation frame") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(256);
    combat.combat_data[1].previous_owner = game::owner_slot{10};
    combat.combat_data[1].owner = combat.defending_faction;
    combat.combat_data[1].facing_dir = 5;
    CMBTSPEC::Destroy_Ship_FX(owner, 1, 100, 120, 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::flip_count == 16);
    DOCTEST_CHECK(TEST_CMBTSPEC::replace_calls == 16);
    DOCTEST_CHECK(TEST_CMBTSPEC::replaced_start == 32);
    DOCTEST_CHECK(TEST_CMBTSPEC::replaced_count == 32);
    DOCTEST_CHECK(TEST_CMBTSPEC::replaced_colors[0] == 96);
    DOCTEST_CHECK(TEST_CMBTSPEC::replaced_colors[31] == 127);
    DOCTEST_CHECK(TEST_CMBTSPEC::grid_calls == 1);
}

DOCTEST_TEST_CASE("tractor beam keeps emitter-to-target direction after clipping") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    s_animation_header bitmap = {};
    struct s_target {
        int16_t x;
        int16_t y;
    };
    const s_target targets[] = {
        {130, 140},
        {70, 140},
        {70, 60},
        {130, 60},
        {100, 140},
        {100, 60},
        {130, 100},
        {70, 100},
    };

    for (const s_target& target : targets) {
        TEST_CMBTSPEC::Reset_(combat);

        DOCTEST_REQUIRE(CMBTSPEC::Draw_Clipped_Tractor_Line(
            100, 100, target.x, target.y, &bitmap));

        DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_X1_() == 100);
        DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_Y1_() == 100);
        DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_X2_() == target.x);
        DOCTEST_CHECK(TEST_CMBTSPEC::Bitmap_Line_Y2_() == target.y);
    }
}

DOCTEST_TEST_CASE("Stellar Converter optionally uses Displacement Device beam miss chance") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        uint8_t enabled;
        bool has_device;
        bool damaged_device;
        uint8_t miss_percent;
        uint32_t roll;
        bool hits;
    };
    const s_case cases[] = {
        {0, true, false, 100, 100, true},
        {1, true, false, 100, 100, false},
        {1, false, false, 100, 100, true},
        {1, true, true, 100, 100, true},
        {1, true, false, 0, 1, true},
        {1, true, false, 30, 30, false},
        {1, true, false, 30, 31, true},
    };

    for (const s_case& value : cases) {
        DOCTEST_CAPTURE(value.enabled);
        DOCTEST_CAPTURE(value.has_device);
        DOCTEST_CAPTURE(value.damaged_device);
        DOCTEST_CAPTURE(value.miss_percent);
        DOCTEST_CAPTURE(value.roll);
        TEST_CMBTSPEC::Reset_(combat);
        TEST_CMBTSPEC::Set_Random_Result_(value.roll);
        CMBTFIR2::combat_bonus.displacement_device_affects_stellar_converter = value.enabled;
        CMBTFIR2::combat_bonus.displacement_device_beam_miss_percent = value.miss_percent;
        if (value.has_device) {
            combat.combat_data[1].special_device_flags[SPECIAL_DISPLACEMENT_DEVICE / 8] |=
                (uint8_t)(1u << (SPECIAL_DISPLACEMENT_DEVICE % 8));
        }
        if (value.damaged_device) {
            combat.combat_data[1].special_device_damage_flags[SPECIAL_DISPLACEMENT_DEVICE / 8] |=
                (uint8_t)(1u << (SPECIAL_DISPLACEMENT_DEVICE % 8));
        }
        combat.combat_data[1].tac_val_defense = 30000;
        TECHDATA::weapons[WEAPON_STELLAR_CONVERTER].type = WEAPON_TYPE_SPECIAL;
        TECHDATA::weapons[WEAPON_STELLAR_CONVERTER].max_damage = 100;

        CMBTSPEC::Stellar_Converter(owner, 0, 1, 2);

        DOCTEST_CHECK(TEST_CMBTSPEC::Applied_Ship_Damage_() == (value.hits ? 800 : 0));
        DOCTEST_CHECK(TEST_CMBTSPEC::Apply_Ship_Damage_Call_Count_() == (value.hits ? 4 : 0));
        DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() ==
            (value.enabled && value.has_device && !value.damaged_device ? 2 : 0));
        DOCTEST_CHECK(TECHDATA::weapons[WEAPON_STELLAR_CONVERTER].type == WEAPON_TYPE_SPECIAL);
    }
}

DOCTEST_TEST_CASE("Spatial Compressor damage scales with every ship size class") {
    game::s_game owner;
    auto& combat = owner.Combat();
    for (int16_t size_class = SHIP_SIZE_SMALL;
         size_class <= SHIP_SIZE_DOOM_STAR;
         ++size_class) {
        TEST_CMBTSPEC::Reset_(combat);
        CMBTSPEC::compressor_per_size_class_damage = 1;
        combat.combat_data[1].size_class = (int8_t)size_class;

        CMBTSPEC::Do_Spherical_SFX(owner, 0, 0, 0, 2, 1);

        DOCTEST_CHECK(
            owner.Combat().combat_data[1].structure_damage ==
            10 * (size_class + 1));
        DOCTEST_CHECK(
            TEST_CMBTSPEC::Random_Call_Count_() ==
            1 + 2 * (size_class + 1));
        DOCTEST_CHECK(
            TEST_CMBTSPEC::Apply_Ship_Damage_Call_Count_() == 0);
    }
}

DOCTEST_TEST_CASE("disabled Spatial Compressor scaling keeps classic damage") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    CMBTSPEC::compressor_per_size_class_damage = 0;
    combat.combat_data[1].size_class = SHIP_SIZE_DOOM_STAR;

    CMBTSPEC::Do_Spherical_SFX(owner, 0, 0, 0, 2, 1);

    DOCTEST_CHECK(owner.Combat().combat_data[1].structure_damage == 10);
    DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() == 13);
    DOCTEST_CHECK(TEST_CMBTSPEC::Apply_Ship_Damage_Call_Count_() == 0);
}

DOCTEST_TEST_CASE("Anti-Missile Rockets use the executable hit threshold") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        uint32_t roll;
        int16_t expected_quantity;
    };
    const s_case cases[] = {
        {64, 0},
        {65, 1},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        TEST_CMBTSPEC::Set_Random_Result_(test_case.roll);
        CMBTSPEC::anti_missile_rocket_accuracy = {70, 10, 3};
        combat.combat_data[0].weapons[0].shots_left = 1;
        combat.combat_data[0].weapons[0].ammo = 1;
        combat.missile[0].type = WEAPON_MERCULITE_MISSILE;
        combat.missile[0].quantity = 1;

        CMBTSPEC::Anti_Missile_Rockets(owner, 0, 0, 0, 0, 0, 0);

        DOCTEST_CHECK((owner.Combat().missile[0].quantity == test_case.expected_quantity));
        DOCTEST_CHECK(owner.Combat().combat_data[0].weapons[0].shots_left == 0);
        DOCTEST_CHECK(owner.Combat().combat_data[0].weapons[0].ammo == 0);
        DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() == 1);
    }
}

DOCTEST_TEST_CASE("Proton Torpedo launch distance follows speed-base mode") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        uint8_t apply_speed_base;
        int16_t super_fast;
        int16_t expected_travel_distance;
    };
    const s_case cases[] = {
        {0, 0, 10000},
        {1, 0, 37},
        {0, 1, 10000},
        {1, 1, 37},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        CMBTMIS::proton_torpedo_apply_speed_base =
            test_case.apply_speed_base;
        MOX::super_fast_flag = test_case.super_fast;
        combat.missile[0].type = WEAPON_PROTON_TORPEDO;
        combat.missile[0].travel_dist = 37;

        CMBTSPEC::Missile_Launch_FX(owner, 0, 0, 0, 0);

        DOCTEST_CHECK((owner.Combat().missile[0].travel_dist ==
            test_case.expected_travel_distance));
        DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Move_Call_Count_() == 1);
        DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Resolve_Call_Count_() == 1);
    }
}

DOCTEST_TEST_CASE("Dragon Breath keeps its independent instant launch distance") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    CMBTMIS::proton_torpedo_apply_speed_base = 1;
    combat.missile[0].type = WEAPON_DRAGON_BREATH;
    combat.missile[0].travel_dist = 37;

    CMBTSPEC::Missile_Launch_FX(owner, 0, 0, 0, 0);

    DOCTEST_CHECK((owner.Combat().missile[0].travel_dist == 10000));
    DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Move_Call_Count_() == 1);
    DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Resolve_Call_Count_() == 1);
}

DOCTEST_TEST_CASE("Spatial Compressor overkill reports the full rolled damage") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        uint8_t size_scaled;
        int16_t expected_damage;
    };
    const s_case cases[] = {
        {0, 10},
        {1, 60},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        CMBTSPEC::compressor_per_size_class_damage = test_case.size_scaled;
        combat.combat_data[1].size_class = SHIP_SIZE_DOOM_STAR;
        combat.combat_data[1].structure_damage = 2;
        combat.combat_data[1].structure_max = 3;
        MOX::apply_damage_to_planet = 1;
        MOX::super_fast_flag = 0;

        CMBTSPEC::Do_Spherical_SFX(owner, 0, 0, 0, 2, 1);

        DOCTEST_CHECK(owner.Combat().combat_data[1].structure_damage == 3);
        DOCTEST_CHECK(
            TEST_CMBTSPEC::Damage_Indicator_Total_() ==
            test_case.expected_damage);
    }
}

DOCTEST_TEST_CASE("cloak animation accepts the positive uint7 step domain") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        uint8_t normal;
        uint8_t fast;
        int16_t speedx2;
        int16_t network;
        int32_t expected_frames;
    };
    const s_case cases[] = {
        {1, 2, 0, 0, 24},
        {12, 2, 0, 0, 2},
        {1, 13, 1, 0, 2},
        {1, 127, 0, 1, 1},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        CMBTSPEC::animation.cloak_steps.normal = test_case.normal;
        CMBTSPEC::animation.cloak_steps.fast = test_case.fast;
        MOX::speedx2_flag = test_case.speedx2;
        MOX::net_flag = test_case.network;

        CMBTSPEC::Draw_Cloak(owner.Combat(), owner, 0, 1);

        DOCTEST_CHECK(
            TEST_CMBTSPEC::Cloak_Frame_Count_() == test_case.expected_frames);
        DOCTEST_CHECK(MOX::dont_draw_ship == -1);
    }
}

DOCTEST_TEST_CASE("Spatial Compressor damage saturates at remaining structure") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    CMBTSPEC::compressor_per_size_class_damage = 1;
    combat.combat_data[1].size_class = SHIP_SIZE_DOOM_STAR;
    combat.combat_data[1].structure_max = INT16_MAX;
    TECHDATA::weapons[WEAPON_SPATIAL_COMPRESSOR].min_damage = INT16_MAX;
    TECHDATA::weapons[WEAPON_SPATIAL_COMPRESSOR].max_damage = INT16_MAX;

    CMBTSPEC::Do_Spherical_SFX(owner, 0, 0, 0, 2, 1);

    DOCTEST_CHECK(owner.Combat().combat_data[1].structure_damage == INT16_MAX);
    DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() == 13);
    DOCTEST_CHECK(TEST_CMBTSPEC::Apply_Ship_Damage_Call_Count_() == 0);
}

DOCTEST_TEST_CASE("Gyro Destabilizer spin does not depend on the animation speed") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        int16_t super_fast;
        int16_t speedx2;
        int16_t net;
    };
    const s_case cases[] = {
        {1, 0, 0},
        {0, 0, 0},
        {0, 1, 0},
        {0, 0, 1},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        TEST_CMBTSPEC::Set_Frames_(3);
        MOX::apply_damage_to_planet = 1;
        MOX::super_fast_flag = test_case.super_fast;
        MOX::speedx2_flag = test_case.speedx2;
        MOX::net_flag = test_case.net;
        combat.combat_data[1].facing_dir = 3;

        CMBTSPEC::Gyro_Destablizer(owner, 0, 1, 0);

        // Nineteen rolls of 13 spin 247 facings after the beam effect's eight.
        DOCTEST_CHECK(owner.Combat().combat_data[1].facing_dir == (3 + 8 + 247) % 16);
        DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() == 19);
        DOCTEST_CHECK(MOX::dont_draw_ship == -1);
    }
}

DOCTEST_TEST_CASE("missile launch flight steps do not depend on the animation speed") {
    game::s_game owner;
    auto& combat = owner.Combat();
    struct s_case {
        int16_t super_fast;
        int16_t speedx2;
        int16_t net;
    };
    const s_case cases[] = {
        {1, 0, 0},
        {0, 0, 0},
        {0, 1, 0},
        {0, 0, 1},
    };

    for (const s_case& test_case : cases) {
        TEST_CMBTSPEC::Reset_(combat);
        TEST_CMBTSPEC::Set_Missile_Move_Result_(0);
        MOX::super_fast_flag = test_case.super_fast;
        MOX::speedx2_flag = test_case.speedx2;
        MOX::net_flag = test_case.net;
        combat.missile[0].type = WEAPON_MERCULITE_MISSILE;

        CMBTSPEC::Missile_Launch_FX(owner, 0, 0, 0, 0);

        DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Move_Call_Count_() == 3);
        DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Move_Distance_() == 12);
        DOCTEST_CHECK(TEST_CMBTSPEC::Missile_Resolve_Call_Count_() == 0);
    }
}

DOCTEST_TEST_CASE("ship explosion sound choice leaves the rules generator alone") {
    game::s_game owner;
    auto& combat = owner.Combat();
    TEST_CMBTSPEC::Reset_(combat);
    TEST_CMBTSPEC::Set_Frames_(2);
    combat.combat_data[1].officer_id = game::NO_LEADER;

    CMBTSPEC::Destroy_Ship_FX(owner, 1, 100, 120, 1);

    DOCTEST_CHECK(TEST_CMBTSPEC::Random_Call_Count_() == 0);
    DOCTEST_CHECK(TEST_CMBTSPEC::Cosmetic_Random_Call_Count_() == 1);
}

DOCTEST_TEST_CASE("drawing a spherical blast draws no rules random numbers") {
    game::s_game owner;
    auto& combat = owner.Combat();
    int32_t rules_draws[2] = {0, 0};
    int32_t cosmetic_draws[2] = {0, 0};
    for (int16_t super_fast = 0; super_fast < 2; ++super_fast) {
        TEST_CMBTSPEC::Reset_(combat);
        TEST_CMBTSPEC::Set_Frames_(12);
        MOX::apply_damage_to_planet = 1;
        MOX::super_fast_flag = super_fast;

        CMBTSPEC::Do_Spherical_SFX(owner, 0, 0, 0, 3, 42);

        rules_draws[super_fast] = TEST_CMBTSPEC::Random_Call_Count_();
        cosmetic_draws[super_fast] = TEST_CMBTSPEC::Cosmetic_Random_Call_Count_();
    }

    DOCTEST_CHECK(rules_draws[0] == rules_draws[1]);
    DOCTEST_CHECK(cosmetic_draws[0] > 0);
    DOCTEST_CHECK(cosmetic_draws[1] == 0);
}
