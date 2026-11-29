#include "pch.h"

#include "doctest/doctest.h"
#include "../fixtures/game_state.h"

namespace {
    struct s_combat_state : test::s_game_state {
        test::s_saved_value<decltype(MOX::combat_data)> saved_combat{MOX::combat_data};
        test::s_saved_value<decltype(MOX::missile)> saved_missiles{MOX::missile};
        test::s_saved_value<decltype(MOX::combat_total_ship_count)> saved_count{MOX::combat_total_ship_count};
        test::s_saved_value<decltype(MOX::super_fast_flag)> saved_fast{MOX::super_fast_flag};
        test::s_saved_value<decltype(MOX::speedx2_flag)> saved_x2{MOX::speedx2_flag};
        test::s_saved_value<decltype(MOX::net_flag)> saved_net{MOX::net_flag};
        test::s_saved_value<decltype(MOX::apply_damage_to_planet)> saved_damage{MOX::apply_damage_to_planet};
        test::s_saved_value<decltype(MOX::cur_ship)> saved_current{MOX::cur_ship};
        test::s_saved_value<decltype(MOX::cur_combat_x)> saved_view_x{MOX::cur_combat_x};
        test::s_saved_value<decltype(MOX::cur_combat_y)> saved_view_y{MOX::cur_combat_y};
        test::s_saved_value<decltype(MOX::combat_grid_width)> saved_width{MOX::combat_grid_width};
        test::s_saved_value<decltype(MOX::combat_grid_height)> saved_height{MOX::combat_grid_height};
        test::s_saved_value<decltype(MOX::combat_attacker_player)> saved_attacker{MOX::combat_attacker_player};
        test::s_saved_value<decltype(MOX::combat_defender_player)> saved_defender{MOX::combat_defender_player};
        test::s_saved_value<decltype(MOX::combat_init)> saved_initiative{MOX::combat_init};
        test::s_saved_value<decltype(MOX::combat_turn)> saved_turn{MOX::combat_turn};
        test::s_saved_value<decltype(MOX::dont_draw_ship)> saved_hidden{MOX::dont_draw_ship};
        test::s_saved_value<decltype(MOX::shields_flag)> saved_shields{MOX::shields_flag};
        test::s_saved_value<decltype(MOX::missile_warning)> saved_warning{MOX::missile_warning};
        test::s_saved_value<decltype(MOX::auto_msl_warning_off)> saved_auto_warning{MOX::auto_msl_warning_off};
        test::s_saved_value<decltype(MOX::order_info_flag)> saved_orders{MOX::order_info_flag};
        test::s_saved_value<decltype(MOX::last_ship_status)> saved_status{MOX::last_ship_status};
        test::s_saved_value<decltype(COMBINIT::real_attack_flag)> saved_real_attack{COMBINIT::real_attack_flag};
        test::s_saved_value<decltype(CMBTFIR2::defensive_fire)> saved_defensive_fire{CMBTFIR2::defensive_fire};
        test::s_saved_value<decltype(CMBTSPEC::anti_missile_rocket_accuracy)> saved_rocket_accuracy{CMBTSPEC::anti_missile_rocket_accuracy};
        test::s_saved_array<s_tech_weapon_data, WEAPON_COUNT> saved_weapons{TECHDATA::weapons};
        test::s_saved_array<int16_t, 15> saved_ordnance{MOX::ordnance_bonus};
        test::s_saved_value<decltype(fields::draw_fields_flag)> saved_fields{fields::draw_fields_flag};
        std::vector<uint8_t> saved_grid = std::vector<uint8_t>(sizeof(MOX::combat_grid));
        s_combat_data combat[4] = {};
        std::vector<s_missile> missiles = std::vector<s_missile>(MAX_COMBAT_FLYERS);

        s_combat_state() {
            memcpy(saved_grid.data(), MOX::combat_grid, saved_grid.size());
            MOX::combat_data = combat;
            MOX::missile = missiles.data();
            MOX::combat_total_ship_count = 3;
            MOX::super_fast_flag = 1;
            MOX::speedx2_flag = 0;
            MOX::net_flag = 0;
            MOX::apply_damage_to_planet = 1;
            MOX::cur_ship = 1;
            MOX::cur_combat_x = MOX::cur_combat_y = 0;
            MOX::combat_grid_width = ORIGINAL_COMBAT_GRID_WIDTH;
            MOX::combat_grid_height = ORIGINAL_COMBAT_GRID_HEIGHT;
            MOX::combat_attacker_player = 0;
            MOX::combat_defender_player = 1;
            MOX::combat_init = 0;
            MOX::combat_turn = 1;
            MOX::dont_draw_ship = -1;
            MOX::missile_warning = 0;
            MOX::auto_msl_warning_off = 1;
            MOX::order_info_flag = 0;
            MOX::NUM_PLAYERS = 2;
            memset(MOX::combat_grid, -1, sizeof(MOX::combat_grid));
            for (auto& ship : combat) {
                ship.x = ship.y = 10;
                ship.structure_max = 1000;
                ship.armor_remaining = 1000;
                ship.drive_current_hits = ship.drive_max_hits = 10;
                ship.combat_speed_base = ship.current_speed = 10;
                ship.ftl_type = DRIVE_NUCLEAR_DRIVE;
                ship.stasis_source_idx = COMBAT_SHIP_NONE;
                ship.black_hole_source_idx = COMBAT_SHIP_NONE;
                ship.special_cooldown = COMBAT_SHIP_NONE;
                ship.officer_idx = -1;
                ship.movement_left = 20;
            }
            combat[0].unit_status = 5;
            combat[1].owner = 0;
            combat[2].owner = 1;
            combat[2].x = 17;
            combat[2].ai_range_tactic = 8;
            CMBTFIR2::defensive_fire.maximum_range = 8;
            CMBTFIR2::defensive_fire.alternate_enabled = 1;
            memset(CMBTFIR2::defensive_fire.alternate_chance, 0, sizeof(CMBTFIR2::defensive_fire.alternate_chance));
            MOX::ordnance_bonus[0] = MOX::ordnance_bonus[1] = 100;
            game_random::Set_Random_Seed(42);
        }

        ~s_combat_state() {
            memcpy(MOX::combat_grid, saved_grid.data(), saved_grid.size());
        }

        void Set_Mode(int mode) {
            // Keep rendering off while exercising the real rules with every speed/network flag combination.
            MOX::speedx2_flag = mode & 1;
            MOX::net_flag = (mode >> 1) & 1;
        }

        uint32_t Seed_After_Rolls(int count) {
            const uint32_t seed = game_random::Get_Random_Seed();
            for (int i = 0; i < count; ++i) game_random::Random(100);
            const uint32_t expected = game_random::Get_Random_Seed();
            game_random::Set_Random_Seed(seed);
            return expected;
        }

        void Set_Beam(int slot, int shots) {
            TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
            TECHDATA::weapons[WEAPON_LASER_CANNON].min_damage = 20;
            TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 20;
            TECHDATA::weapons[WEAPON_LASER_CANNON].natural_mods = WEAPON_NATURAL_FLAG_ALWAYS_HITS;
            auto* weapon = &combat[1].weapons[slot];
            weapon->weapon_id = WEAPON_LASER_CANNON;
            weapon->active = 1;
            weapon->ammo = 1;
            weapon->shots_left = weapon->count = (uint8_t)shots;
            weapon->arc = WEAPON_FIRING_ARC_ALL_SECTORS;
            combat[1].tac_val_attack = 100;
        }

        void Set_Target_Stack(int quantity) {
            missiles[3].type = WEAPON_NUCLEAR_MISSILE;
            missiles[3].quantity = (int16_t)quantity;
            missiles[3].owner = 1;
            missiles[3].source_unit_idx = 2;
            missiles[3].target_unit_idx = 1;
            missiles[3].x = missiles[3].y = 210;
            missiles[3].is_active = 1;
        }
    };
} // namespace

DOCTEST_TEST_CASE("rotation rules ignore cached screen coordinates after a camera change") {
    for (int view : {0, 20, 40}) {
        s_combat_state state;
        const uint32_t expected_seed = state.Seed_After_Rolls(2);
        MOX::cur_combat_x = (int16_t)view;
        // These screen coordinates were captured before the camera changed.
        CMBTMOV1::Rotate_Ship(1, 2, 200, 200);
        DOCTEST_CHECK((state.combat[1].facing_dir == 2));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
    }
}

DOCTEST_TEST_CASE("real movement makes the same defensive fire rolls at every animation speed") {
    for (int mode = 0; mode < 4; ++mode) {
        s_combat_state state;
        state.Set_Mode(mode);
        state.combat[2].x = 10;
        state.combat[2].y = 15;
        state.combat[1].facing_dir = (int8_t)CMBTMOV1::Get_Facing(10, 10, 16, 10);
        MOX::combat_grid[16][10] = 2000;
        const uint32_t expected_seed = state.Seed_After_Rolls(20);

        DOCTEST_CHECK(CMBTMOV1::Move_Ship(1, 16, 10, 0) == 6);
        DOCTEST_CHECK((state.combat[1].x == 16));
        DOCTEST_CHECK((state.combat[1].y == 10));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
    }
}

DOCTEST_TEST_CASE("real ship firing applies queued beam kills exactly once without rendering") {
    for (int mode = 0; mode < 4; ++mode) {
        s_combat_state state;
        state.Set_Mode(mode);
        state.Set_Target_Stack(3);
        state.Set_Beam(0, 1);
        state.Set_Beam(1, 1);

        CMBTFIRE::Fire_Ship(1, 200, 200, 3, 210, 210, 1);

        DOCTEST_CHECK((state.missiles[3].quantity == 1));
        DOCTEST_CHECK((state.missiles[3].type == WEAPON_NUCLEAR_MISSILE));
        DOCTEST_CHECK((state.combat[1].weapons[0].shots_left == 0));
        DOCTEST_CHECK((state.combat[1].weapons[1].shots_left == 0));
    }
}

DOCTEST_TEST_CASE("beam flush precedes anti missile rockets in the real firing path") {
    s_combat_state state;
    state.Set_Target_Stack(3);
    state.Set_Beam(0, 2);
    auto* rocket = &state.combat[1].weapons[1];
    rocket->weapon_id = WEAPON_ANTI_MISSILE_ROCKET;
    rocket->active = 1;
    rocket->shots_left = rocket->count = rocket->ammo = 3;
    rocket->arc = WEAPON_FIRING_ARC_ALL_SECTORS;
    TECHDATA::weapons[WEAPON_ANTI_MISSILE_ROCKET].type = WEAPON_TYPE_SPECIAL;
    CMBTSPEC::anti_missile_rocket_accuracy = {100, 0, 1};

    CMBTFIRE::Fire_Ship(1, 200, 200, 3, 210, 210, 1);

    DOCTEST_CHECK((state.missiles[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK((rocket->shots_left == 2));
    DOCTEST_CHECK((rocket->ammo == 2));
}

DOCTEST_TEST_CASE("real beam kills retarget missiles tracking the destroyed stack") {
    s_combat_state state;
    state.Set_Target_Stack(2);
    state.Set_Beam(0, 2);
    auto* tracker = &state.missiles[4];
    tracker->type = WEAPON_NUCLEAR_MISSILE;
    tracker->quantity = 1;
    tracker->owner = 1;
    tracker->source_unit_idx = 2;
    tracker->target_unit_idx = 3;
    tracker->target_is_missile = 1;
    tracker->is_active = 1;
    state.players[1].tech_applications[TECH_APP_DAUNTLESS_GUIDANCE_SYSTEM] = TECH_RESEARCH_STATUS_RESEARCHED;

    CMBTFIRE::Fire_Ship(1, 200, 200, 3, 210, 210, 1);

    DOCTEST_CHECK((state.missiles[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK((tracker->type == WEAPON_NUCLEAR_MISSILE));
    DOCTEST_CHECK((tracker->target_unit_idx == 1));
    DOCTEST_CHECK((tracker->target_is_missile == 0));
}

DOCTEST_TEST_CASE("real point defence destroys an incoming missile stack without animation") {
    s_combat_state state;
    state.Set_Target_Stack(2);
    state.Set_Beam(0, 2);
    state.combat[1].weapons[0].specials = WEAPON_MOD_FLAG_POINT_DEFENSE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[WEAPON_NUCLEAR_MISSILE].max_damage = 20;

    CMBTFIR2::Final_Fire(1, 210, 210, 3, false);

    DOCTEST_CHECK((state.missiles[3].type == WEAPON_NO_WEAPONS));
    DOCTEST_CHECK((state.combat[1].weapons[0].shots_left == 0));
    DOCTEST_CHECK((state.combat[1].weapons[0].active == 1));
}

DOCTEST_TEST_CASE("beam presentation does not apply missile damage") {
    s_combat_state state;
    state.Set_Target_Stack(3);
    s_beam_fx_entry volley[16] = {};
    volley[0].weapon_id = WEAPON_LASER_CANNON;
    volley[0].accum_hit_x = 2;

    BEAMS::Beam_SFX(1, 200, 200, 3, 210, 210, volley, 1);

    DOCTEST_CHECK((state.missiles[3].quantity == 3));
}

DOCTEST_TEST_CASE("super fast retreat turns and draws defensive fire before leaving") {
    s_combat_state state;
    state.combat[1].is_retreating = 1;
    const uint32_t expected_seed = state.Seed_After_Rolls(8);

    COMBAT1::Retreat_Ship(1);

    DOCTEST_CHECK((state.combat[1].facing_dir == 8));
    DOCTEST_CHECK((state.combat[1].unit_status == 5));
    DOCTEST_CHECK((state.combat[1].is_retreating == 2));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
}

DOCTEST_TEST_CASE("real missile launch flight is independent of fast and network flags") {
    for (int mode = 0; mode < 4; ++mode) {
        s_combat_state state;
        state.Set_Mode(mode);
        auto* weapon = &state.combat[1].weapons[0];
        weapon->weapon_id = WEAPON_MERCULITE_MISSILE;
        weapon->count = 2;
        TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].type = WEAPON_TYPE_MISSILE;
        const int32_t speed = CMBTMIS::Missile_Speed(WEAPON_MERCULITE_MISSILE, 0, 0);

        CMBTMIS::Fire_Missile(1, 2, 0, 0);

        DOCTEST_CHECK((state.missiles[0].type == WEAPON_MERCULITE_MISSILE));
        DOCTEST_CHECK((state.missiles[0].quantity == 2));
        DOCTEST_CHECK((state.missiles[0].x == 246));
        DOCTEST_CHECK((state.missiles[0].travel_dist == speed * 20 - 36));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
    }
}

DOCTEST_TEST_CASE("real gyro resolution preserves spin and damage RNG ordering without rendering") {
    s_combat_state state;
    TECHDATA::weapons[WEAPON_GYRO_DESTABILIZER].min_damage = 3;
    TECHDATA::weapons[WEAPON_GYRO_DESTABILIZER].max_damage = 7;
    int spin = 0;
    for (int i = 0; i < 19; ++i) spin += (int)game_random::Random(13);
    while (spin % 16 < 2 || spin % 16 == 15) spin += (int)game_random::Random(13);
    const int damage = 2 + (int)game_random::Random(5) + 2 + (int)game_random::Random(5);
    const uint32_t expected_seed = game_random::Get_Random_Seed();
    game_random::Set_Random_Seed(42);

    CMBTSPEC::Gyro_Destablizer(1, 2, 2);

    DOCTEST_CHECK((state.combat[2].facing_dir == (8 + spin) % 16));
    DOCTEST_CHECK((state.combat[2].structure_damage == damage));
    DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
}

DOCTEST_TEST_CASE("super fast dragon breath flies far enough to dissipate before impact") {
    for (int mode = 0; mode < 4; ++mode) {
        s_combat_state state;
        state.Set_Mode(mode);
        auto* weapon = &state.combat[1].weapons[0];
        weapon->weapon_id = WEAPON_DRAGON_BREATH;
        weapon->count = 1;
        TECHDATA::weapons[WEAPON_DRAGON_BREATH].type = WEAPON_TYPE_TORPEDO;
        TECHDATA::weapons[WEAPON_DRAGON_BREATH].max_damage = 30;
        TECHDATA::weapons[WEAPON_DRAGON_BREATH].natural_mods = 0;

        CMBTMIS::Fire_Missile(1, 2, 0, 0);

        DOCTEST_CHECK((state.missiles[0].type == WEAPON_NO_WEAPONS));
        DOCTEST_CHECK((state.combat[2].armor_remaining == 1000));
        DOCTEST_CHECK((state.combat[2].structure_damage == 0));
        DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
    }
}

DOCTEST_TEST_CASE("plasma web selects the damaged ship even when damage feedback is skipped") {
    s_combat_state state;
    state.combat[2].plasma_web_damage = 2;

    COMBINIT::Plasma_Web_Damage(1);

    DOCTEST_CHECK(MOX::cur_ship == 2);
    DOCTEST_CHECK((state.combat[2].armor_remaining == 992));
}

DOCTEST_TEST_CASE("real fighter beam rendering and skipped rendering preserve the same rules RNG") {
    s_combat_state state;
    test::s_saved_value saved_page{video::g_page_off};
    test::s_saved_value saved_width{video::g_screen_res_x};
    test::s_saved_value saved_height{video::g_screen_res_y};
    test::s_saved_value saved_video_page{video::current_video_page};
    test::s_saved_value saved_render_buffer{platform::g_render_buffer};
    test::s_saved_value saved_refresh{video::screen_refresh_flag};
    test::s_saved_value saved_window_x1{video::screen_window_x1};
    test::s_saved_value saved_window_x2{video::screen_window_x2};
    test::s_saved_value saved_window_y1{video::screen_window_y1};
    test::s_saved_value saved_window_y2{video::screen_window_y2};
    test::s_saved_value saved_clipping{animate::clipping_flag};
    test::s_saved_value saved_frames{BEAMS::max_frames};
    test::s_saved_value saved_pierced{BEAMS::g_pierced_shield_flag};
    test::s_saved_value saved_weapon{BEAMS::g_weapon_n};
    test::s_saved_value saved_sound{BEAMS::g_sfx_n};
    test::s_saved_array<s_palette_entry, 256> saved_palette{video::current_palette};
    test::s_saved_array<video::s_palette_color, 256> saved_palette_entries{video::g_palette_entries};
    test::s_saved_array<uint8_t, 2> saved_ship_hit{BEAMS::ship_hit_now_flag};
    test::s_saved_array<uint8_t, 2> saved_ship_firing{BEAMS::ship_firing_now_flag};
    test::s_saved_array<int32_t, 10> saved_sounds{BEAMS::g_beam_fire_sfx_handle};
    test::s_saved_array<uint8_t, 1023> saved_scratch{replace::graphics_buffer};
    std::vector<uint8_t> pixels(640 * 480);
    video::g_screen_res_x = 640;
    video::g_screen_res_y = 480;
    video::g_page_off = {pixels.data(), 640, 480};
    video::screen_refresh_flag = 0;
    video::Set_Page_Off();

    // Real eight-group formation approaching a large target. Its beam durations
    // differ (4, 3, 2, ...), so frame three takes the partial-draw early exit.
    int16_t coordinates[] = {60, 81, 70, 83, 82, 83, 80, 92, 78, 101, 68, 99, 56, 99, 58, 90};
    game_random::Set_Random_Seed(42);
    const uint32_t expected_roll = game_random::Random(100);

    for (int weapon : {WEAPON_MASS_DRIVER, WEAPON_GAUSS_CANNON}) {
        for (int mode = 0; mode < 4; ++mode) {
            for (int super_fast = 0; super_fast < 2; ++super_fast) {
                state.Set_Mode(mode);
                MOX::super_fast_flag = (int16_t)super_fast;
                game_random::Set_Random_Seed(42);
                std::fill(pixels.begin(), pixels.end(), 0);
                BEAMS::max_frames = 0;
                video::Clip_Off();
                int frames_drawn = 0;

                if (!super_fast) {
                    for (int16_t frame = 0; frame < 10; ++frame) {
                        const bool more = BEAMS::Draw_Fighter_Beam(coordinates, 8, 100, 100, (int16_t)weapon, frame) != 0;
                        ++frames_drawn;
                        DOCTEST_CHECK(game_random::Get_Random_Seed() == 42);
                        DOCTEST_CHECK(animate::clipping_flag == 0);
                        if (!more) break;
                    }
                }

                DOCTEST_CHECK(frames_drawn == (super_fast ? 0 : 4));
                const bool drew_pixels = std::any_of(pixels.begin(), pixels.end(), [](uint8_t value) { return value != 0; });
                DOCTEST_CHECK(drew_pixels == !super_fast);
                DOCTEST_CHECK(game_random::Random(100) == expected_roll);
            }
        }
    }
}
